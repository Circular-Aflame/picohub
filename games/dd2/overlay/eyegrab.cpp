#include <windows.h>
#include <d3d12.h>
#include <wincodec.h>
#include <string>
#include <vector>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <algorithm>
#include "log.h"
#include "Layout.h"

extern std::wstring g_modDir, g_gameDir;
extern volatile LONG g_gameColorSpace;
extern ID3D12Device* g_device;

namespace eyegrab {
namespace {
volatile LONG g_busy=0; UINT64 stride=0;
ID3D12Resource* g_rb = nullptr; UINT64 g_rbSize = 0;
D3D12_PLACED_SUBRESOURCE_FOOTPRINT g_fp{}; DXGI_FORMAT g_fmt = DXGI_FORMAT_UNKNOWN; UINT g_w = 0, g_h = 0;
ID3D12Fence* g_fence = nullptr; UINT64 g_value = 0; LONG g_cs = 0;

float PqToLinear(float e) {   // ST 2084 -> nits / 10000
    const float m1 = 0.1593017578125f, m2 = 78.84375f, c1 = 0.8359375f, c2 = 18.8515625f, c3 = 18.6875f;
    float p = powf(std::max(e, 0.f), 1.f / m2);
    return powf(std::max(p - c1, 0.f) / (c2 - c3 * p), 1.f / m1);
}
BYTE Srgb(float l) {
    l = std::min(std::max(l, 0.f), 1.f);
    float s = l <= 0.0031308f ? 12.92f * l : 1.055f * powf(l, 1.f / 2.4f) - 0.055f;
    return (BYTE)(s * 255.f + 0.5f);
}
float HalfToFloat(uint16_t h) {
    uint32_t s = (h >> 15) & 1, e = (h >> 10) & 31, m = h & 1023, f;
    if (e == 0) f = m ? 0 : (s << 31); else if (e == 31) f = (s << 31) | 0x7f800000 | (m << 13);
    else f = (s << 31) | ((e + 112) << 23) | (m << 13);
    if (e == 0 && m) { float v = ldexpf((float)m, -24); return s ? -v : v; }
    float r; memcpy(&r, &f, 4); return r;
}

DWORD WINAPI Worker(LPVOID) {
    ULONGLONG start=GetTickCount64();
    while(g_fence->GetCompletedValue()<g_value && GetTickCount64()-start<5000)Sleep(2);
    const UINT64 complete=g_fence->GetCompletedValue();
    g_fence->Release();
    if(complete<g_value || complete==UINT64_MAX){
        LOGE("stereo readback unavailable, disabled until restart");
        layout::tell(layout::Hint::PhotoFailed,3200);
        return 0;
    }
    bool ok = false;
    std::vector<BYTE> rgb((size_t)g_w * g_h * 3);
    BYTE* p = nullptr; D3D12_RANGE rr{ 0, (SIZE_T)g_rbSize };
    if (SUCCEEDED(g_rb->Map(0, &rr, (void**)&p)) && p) {
        bool pq = g_cs == 12;
        // HDR10: PQ / BT.2020 -> ~200 nits paper white, simple Reinhard shoulder, BT.709 primaries
        auto tone = [](float r, float g, float b, float out[3]) {
            float R = 1.6605f * r - 0.5876f * g - 0.0728f * b, G = -0.1246f * r + 1.1329f * g - 0.0083f * b, B = -0.0182f * r - 0.1006f * g + 1.1187f * b;
            float v[3] = { R * 50.f, G * 50.f, B * 50.f };   // 10000 / 200
            for (int i = 0; i < 3; i++) { float x = std::max(v[i], 0.f); out[i] = x / (1.f + x * 0.25f) * 1.25f; }
        };
        for (UINT y = 0; y < g_h; y++) {
            BYTE* row = p + g_fp.Offset + (size_t)y * g_fp.Footprint.RowPitch;
            BYTE* o = rgb.data() + (size_t)y * g_w * 3;
            for (UINT i = 0; i < g_w; i++, o += 3) { if(i==g_w/2) row+=stride; UINT x=i%(g_w/2);
                float c[3];
                if (g_fmt == DXGI_FORMAT_R10G10B10A2_UNORM || g_fmt == DXGI_FORMAT_R10G10B10A2_TYPELESS) {
                    uint32_t v = ((uint32_t*)row)[x];
                    float r = (v & 1023) / 1023.f, g = ((v >> 10) & 1023) / 1023.f, b = ((v >> 20) & 1023) / 1023.f;
                    if (pq) { tone(PqToLinear(r), PqToLinear(g), PqToLinear(b), c); o[0] = Srgb(c[2]); o[1] = Srgb(c[1]); o[2] = Srgb(c[0]); }
                    else { o[0] = (BYTE)(b * 255.f + 0.5f); o[1] = (BYTE)(g * 255.f + 0.5f); o[2] = (BYTE)(r * 255.f + 0.5f); }
                } else if (g_fmt == DXGI_FORMAT_R16G16B16A16_FLOAT) {   // scRGB: 1.0 = 80 nits
                    uint16_t* h = (uint16_t*)row + x * 4;
                    float r = HalfToFloat(h[0]) * 0.4f, g = HalfToFloat(h[1]) * 0.4f, b = HalfToFloat(h[2]) * 0.4f;
                    auto sh = [](float v) { v = std::max(v, 0.f); return v / (1.f + v * 0.25f) * 1.25f; };
                    o[0] = Srgb(sh(b)); o[1] = Srgb(sh(g)); o[2] = Srgb(sh(r));
                } else if (g_fmt == DXGI_FORMAT_B8G8R8A8_UNORM || g_fmt == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB || g_fmt == DXGI_FORMAT_B8G8R8A8_TYPELESS) {
                    BYTE* q = row + x * 4; o[0] = q[0]; o[1] = q[1]; o[2] = q[2];
                } else {   // R8G8B8A8
                    BYTE* q = row + x * 4; o[0] = q[2]; o[1] = q[1]; o[2] = q[0];
                }
            }
        }
        D3D12_RANGE none{ 0, 0 }; g_rb->Unmap(0, &none);
        std::wstring dir = g_gameDir;   // next to DD2.exe
        SYSTEMTIME t; GetLocalTime(&t);
        wchar_t name[80]; swprintf(name, 80, L"\\dd2vr_LR_%04u%02u%02u_%02u%02u%02u_%03u.png", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        std::wstring path = dir + name;
        HRESULT ci = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        IWICImagingFactory* f = nullptr; IWICStream* st = nullptr; IWICBitmapEncoder* enc = nullptr; IWICBitmapFrameEncode* fr = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (void**)&f)) &&
            SUCCEEDED(f->CreateStream(&st)) && SUCCEEDED(st->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
            SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) && SUCCEEDED(enc->Initialize(st, WICBitmapEncoderNoCache)) &&
            SUCCEEDED(enc->CreateNewFrame(&fr, nullptr)) && SUCCEEDED(fr->Initialize(nullptr)) && SUCCEEDED(fr->SetSize(g_w, g_h))) {
            WICPixelFormatGUID pf = GUID_WICPixelFormat24bppBGR;
            ok = SUCCEEDED(fr->SetPixelFormat(&pf)) && IsEqualGUID(pf, GUID_WICPixelFormat24bppBGR) &&
                 SUCCEEDED(fr->WritePixels(g_h, g_w * 3, (UINT)rgb.size(), rgb.data())) && SUCCEEDED(fr->Commit()) && SUCCEEDED(enc->Commit());
        }
        if (fr) fr->Release();
        if (enc) enc->Release();
        if (st) st->Release();
        if (f) f->Release();
        if (SUCCEEDED(ci)) CoUninitialize();
        if (ok) LOGI("screenshot: %ls (%u x %u%s)", path.c_str(), g_w, g_h, g_cs == 12 ? ", HDR tone mapped" : "");
        else LOGE("screenshot: could not write %ls", path.c_str());
    } else LOGE("screenshot: readback failed");
    layout::tell(ok?layout::Hint::Photo:layout::Hint::PhotoFailed,3000);
    g_rb->Release();g_rb=nullptr;g_rbSize=0;InterlockedExchange(&g_busy,0);
    return 0;
}
}  // namespace



// compositor, on the picture to save, with its copy list open and the back buffer in COPY_SOURCE
bool Record(ID3D12GraphicsCommandList* l, ID3D12Resource* bb, ID3D12Resource* right) {
    if(InterlockedCompareExchange(&g_busy,0,0))return false;
    D3D12_RESOURCE_DESC d = bb->GetDesc();
    auto r=right->GetDesc(); if(d.Width!=r.Width||d.Height!=r.Height||r.Format!=d.Format||d.Width>8192||d.Height>8192||d.SampleDesc.Count!=1||r.SampleDesc.Count!=1)return false;UINT64 total = 0;
    g_device->GetCopyableFootprints(&d, 0, 1, 0, &g_fp, nullptr, nullptr, &total);stride=(total+511u)&~511ULL;total=stride*2;
    if (!g_rb || g_rbSize < total) {
        if (g_rb) { g_rb->Release(); g_rb = nullptr; }
        D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_READBACK };
        D3D12_RESOURCE_DESC rd{}; rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; rd.Width = total; rd.Height = 1; rd.DepthOrArraySize = 1;
        rd.MipLevels = 1; rd.SampleDesc = { 1, 0 }; rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (FAILED(g_device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource), (void**)&g_rb))) {
            g_rb = nullptr; LOGE("screenshot: no readback buffer"); return false;
        }
        g_rbSize = total;
    }
    D3D12_TEXTURE_COPY_LOCATION dst{}; dst.pResource = g_rb; dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT; dst.PlacedFootprint = g_fp;
    D3D12_TEXTURE_COPY_LOCATION src{}; src.pResource = bb; src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX; src.SubresourceIndex = 0;
    l->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    dst.PlacedFootprint.Offset=stride;src.pResource=right;l->CopyTextureRegion(&dst,0,0,0,&src,nullptr);g_fmt=d.Format;g_w=(UINT)d.Width*2; g_h = d.Height; g_cs = g_gameColorSpace;
    InterlockedExchange(&g_busy, 1);
    return true;
}
// after the copy list was submitted and signalled
void Submitted(ID3D12Fence* f, UINT64 v) {
    f->AddRef();g_fence = f; g_value = v;
    HANDLE t = CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr);
    if(t)CloseHandle(t);else{f->Release();layout::tell(layout::Hint::PhotoFailed,3200);}
}
}  // namespace eyegrab
