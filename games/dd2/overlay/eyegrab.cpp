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
struct Group;
struct Capture {
    Group* owner=nullptr;
    volatile LONG busy=0;
    UINT64 stride=0;
    ID3D12Resource* rb=nullptr;
    UINT64 rbSize=0;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};
    DXGI_FORMAT fmt=DXGI_FORMAT_UNKNOWN;
    UINT w=0,h=0;
    ID3D12Fence* fence=nullptr;
    UINT64 value=0;
    LONG cs=0;
    bool pending=false;
    bool submittedImage=false;
    SYSTEMTIME stamp{};
};
// PNG encoding must not hold the next stereo pair hostage. Allow at most
// three readbacks (under 1 GiB combined at the Space Pro profile), fall back
// to one under memory pressure. Only the XR thread chooses or submits a slot.
struct Group {
    Capture source,finalEye;
    volatile LONG inFlight=0,failed=0,reserved=0;
};
Group slots[3],*recording=nullptr;
void Done(Capture& item,bool ok,bool keep=false){
    auto& group=*item.owner;
    if(!ok)InterlockedExchange(&group.failed,1);
    if(!keep){
        item.rb->Release();item.rb=nullptr;item.rbSize=0;
        InterlockedExchange(&item.busy,0);
    }
    if(InterlockedDecrement(&group.inFlight)==0){
        const bool success=InterlockedCompareExchange(&group.failed,0,0)==0;
        layout::tell(success?layout::Hint::Photo:layout::Hint::PhotoFailed,3000);
        LOGI("Space44: capture files finished success=%d",int(success));
        InterlockedExchange(&group.reserved,0);
    }
}
Group* FreeGroup(){
    for(int i=0;i<3;++i){
        auto& g=slots[i];
        if(InterlockedCompareExchange(&g.reserved,0,0) || InterlockedCompareExchange(&g.inFlight,0,0) ||
           InterlockedCompareExchange(&g.source.busy,0,0) ||
           InterlockedCompareExchange(&g.finalEye.busy,0,0))continue;
        if(i>0){
            MEMORYSTATUSEX status{sizeof(MEMORYSTATUSEX)};
            if(!GlobalMemoryStatusEx(&status) || status.ullAvailPhys<4096ull*1024*1024)return nullptr;
        }
        return &g;
    }
    return nullptr;
}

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

DWORD WINAPI Worker(LPVOID param) {
    auto& capture=*static_cast<Capture*>(param);
    ULONGLONG start=GetTickCount64();
    while(capture.fence->GetCompletedValue()<capture.value && GetTickCount64()-start<5000)Sleep(2);
    const UINT64 complete=capture.fence->GetCompletedValue();
    capture.fence->Release();
    if(complete<capture.value || complete==UINT64_MAX){
        LOGE("stereo readback unavailable, disabled until restart");
        Done(capture,false,true);
        return 0;
    }
    bool ok = false;
    std::vector<BYTE> rgb((size_t)capture.w * capture.h * 3);
    BYTE* p = nullptr; D3D12_RANGE rr{ 0, (SIZE_T)capture.rbSize };
    if (SUCCEEDED(capture.rb->Map(0, &rr, (void**)&p)) && p) {
        bool pq = capture.cs == 12;
        // HDR10: PQ / BT.2020 -> ~200 nits paper white, simple Reinhard shoulder, BT.709 primaries
        auto tone = [](float r, float g, float b, float out[3]) {
            float R = 1.6605f * r - 0.5876f * g - 0.0728f * b, G = -0.1246f * r + 1.1329f * g - 0.0083f * b, B = -0.0182f * r - 0.1006f * g + 1.1187f * b;
            float v[3] = { R * 50.f, G * 50.f, B * 50.f };   // 10000 / 200
            for (int i = 0; i < 3; i++) { float x = std::max(v[i], 0.f); out[i] = x / (1.f + x * 0.25f) * 1.25f; }
        };
        for (UINT y = 0; y < capture.h; y++) {
            BYTE* row = p + capture.fp.Offset + (size_t)y * capture.fp.Footprint.RowPitch;
            BYTE* o = rgb.data() + (size_t)y * capture.w * 3;
            for (UINT i = 0; i < capture.w; i++, o += 3) { if(i==capture.w/2) row+=capture.stride; UINT x=i%(capture.w/2);
                float c[3];
                if (capture.fmt == DXGI_FORMAT_R10G10B10A2_UNORM || capture.fmt == DXGI_FORMAT_R10G10B10A2_TYPELESS) {
                    uint32_t v = ((uint32_t*)row)[x];
                    float r = (v & 1023) / 1023.f, g = ((v >> 10) & 1023) / 1023.f, b = ((v >> 20) & 1023) / 1023.f;
                    if (pq) { tone(PqToLinear(r), PqToLinear(g), PqToLinear(b), c); o[0] = Srgb(c[2]); o[1] = Srgb(c[1]); o[2] = Srgb(c[0]); }
                    else { o[0] = (BYTE)(b * 255.f + 0.5f); o[1] = (BYTE)(g * 255.f + 0.5f); o[2] = (BYTE)(r * 255.f + 0.5f); }
                } else if (capture.fmt == DXGI_FORMAT_R16G16B16A16_FLOAT) {   // scRGB: 1.0 = 80 nits
                    uint16_t* h = (uint16_t*)row + x * 4;
                    float r = HalfToFloat(h[0]) * 0.4f, g = HalfToFloat(h[1]) * 0.4f, b = HalfToFloat(h[2]) * 0.4f;
                    auto sh = [](float v) { v = std::max(v, 0.f); return v / (1.f + v * 0.25f) * 1.25f; };
                    o[0] = Srgb(sh(b)); o[1] = Srgb(sh(g)); o[2] = Srgb(sh(r));
                } else if (capture.fmt == DXGI_FORMAT_B8G8R8A8_UNORM || capture.fmt == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB || capture.fmt == DXGI_FORMAT_B8G8R8A8_TYPELESS) {
                    BYTE* q = row + x * 4; o[0] = q[0]; o[1] = q[1]; o[2] = q[2];
                } else {   // R8G8B8A8
                    BYTE* q = row + x * 4; o[0] = q[2]; o[1] = q[1]; o[2] = q[0];
                }
            }
        }
        D3D12_RANGE none{ 0, 0 }; capture.rb->Unmap(0, &none);
        std::wstring dir = g_gameDir;   // next to DD2.exe
        SYSTEMTIME t=capture.stamp;
        wchar_t name[80]; swprintf(name, 80, L"\\dd2vr_%ls_%04u%02u%02u_%02u%02u%02u_%03u.png", capture.submittedImage?L"XR_LR":L"LR", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        std::wstring path = dir + name;
        // Publish only closed, complete PNG files. No replace on collision.
        std::wstring temp=path+L"."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetCurrentThreadId())+L".tmp";
        HRESULT ci = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        IWICImagingFactory* f = nullptr; IWICStream* st = nullptr; IWICBitmapEncoder* enc = nullptr; IWICBitmapFrameEncode* fr = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (void**)&f)) &&
            SUCCEEDED(f->CreateStream(&st)) && SUCCEEDED(st->InitializeFromFilename(temp.c_str(), GENERIC_WRITE)) &&
            SUCCEEDED(f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) && SUCCEEDED(enc->Initialize(st, WICBitmapEncoderNoCache)) &&
            SUCCEEDED(enc->CreateNewFrame(&fr, nullptr)) && SUCCEEDED(fr->Initialize(nullptr)) && SUCCEEDED(fr->SetSize(capture.w, capture.h))) {
            WICPixelFormatGUID pf = GUID_WICPixelFormat24bppBGR;
            ok = SUCCEEDED(fr->SetPixelFormat(&pf)) && IsEqualGUID(pf, GUID_WICPixelFormat24bppBGR) &&
                 SUCCEEDED(fr->WritePixels(capture.h, capture.w * 3, (UINT)rgb.size(), rgb.data())) && SUCCEEDED(fr->Commit()) && SUCCEEDED(enc->Commit());
        }
        if (fr) fr->Release();
        if (enc) enc->Release();
        if (st) st->Release();
        if (f) f->Release();
        if (SUCCEEDED(ci)) CoUninitialize();
        if(ok)ok=MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH)!=0;
        if(!ok)DeleteFileW(temp.c_str());
        if (ok) LOGI("screenshot: %ls (%u x %u%s)", path.c_str(), capture.w, capture.h, capture.cs == 12 ? ", HDR tone mapped" : "");
        else LOGE("screenshot: could not write %ls", path.c_str());
    } else LOGE("screenshot: readback failed");
    Done(capture,ok);
    return 0;
}
}  // namespace



// compositor, on the picture to save, with its copy list open and the back buffer in COPY_SOURCE
static bool RecordImage(Capture& capture, ID3D12GraphicsCommandList* l, ID3D12Resource* bb, ID3D12Resource* right, bool submittedImage) {
    if(InterlockedCompareExchange(&capture.busy,0,0))return false;
    D3D12_RESOURCE_DESC d = bb->GetDesc();
    auto r=right->GetDesc(); if(d.Width!=r.Width||d.Height!=r.Height||r.Format!=d.Format||d.Width>8192||d.Height>8192||d.SampleDesc.Count!=1||r.SampleDesc.Count!=1)return false;UINT64 total = 0;
    g_device->GetCopyableFootprints(&d, 0, 1, 0, &capture.fp, nullptr, nullptr, &total);capture.stride=(total+511u)&~511ULL;total=capture.stride*2;
    if (!capture.rb || capture.rbSize < total) {
        if (capture.rb) { capture.rb->Release(); capture.rb = nullptr; }
        D3D12_HEAP_PROPERTIES hp{ D3D12_HEAP_TYPE_READBACK };
        D3D12_RESOURCE_DESC rd{}; rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; rd.Width = total; rd.Height = 1; rd.DepthOrArraySize = 1;
        rd.MipLevels = 1; rd.SampleDesc = { 1, 0 }; rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (FAILED(g_device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource), (void**)&capture.rb))) {
            capture.rb = nullptr; LOGE("screenshot: no readback buffer"); return false;
        }
        capture.rbSize = total;
    }
    D3D12_TEXTURE_COPY_LOCATION dst{}; dst.pResource = capture.rb; dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT; dst.PlacedFootprint = capture.fp;
    D3D12_TEXTURE_COPY_LOCATION src{}; src.pResource = bb; src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX; src.SubresourceIndex = 0;
    l->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    dst.PlacedFootprint.Offset=capture.stride;src.pResource=right;l->CopyTextureRegion(&dst,0,0,0,&src,nullptr);capture.fmt=d.Format;capture.w=(UINT)d.Width*2; capture.h = d.Height; capture.cs = submittedImage?0:g_gameColorSpace;
    capture.submittedImage=submittedImage;capture.pending=true;
    // A movie or pause frame has no source eye. It must never inherit
    // the previous stereo capture's timestamp or overwrite its final eyes.
    capture.owner=recording;
    if(submittedImage && recording->source.pending)capture.stamp=recording->source.stamp;
    else GetLocalTime(&capture.stamp);
    InterlockedExchange(&capture.busy, 1);
    return true;
}
bool Record(ID3D12GraphicsCommandList* l, ID3D12Resource* left, ID3D12Resource* right) {
    recording=FreeGroup();
    if(!recording)return false;
    InterlockedExchange(&recording->failed,0);
    if(!RecordImage(recording->source,l,left,right,false)){recording=nullptr;return false;}
    return true;
}
bool RecordSubmitted(ID3D12GraphicsCommandList* l, ID3D12Resource* left, ID3D12Resource* right) {
    if(!recording){
        recording=FreeGroup();if(!recording)return false;
        InterlockedExchange(&recording->failed,0);
    }
    if(RecordImage(recording->finalEye,l,left,right,true))return true;
    InterlockedExchange(&recording->failed,1);
    if(!recording->source.pending)recording=nullptr;
    return false;
}
bool Ready() {return !recording && FreeGroup()!=nullptr;}
void Submitted(ID3D12Fence* f, UINT64 v) {
    auto group=recording;recording=nullptr;
    if(!group)return;
    InterlockedExchange(&group->reserved,1);
    InterlockedExchange(&group->inFlight,int(group->source.pending)+int(group->finalEye.pending));
    for(Capture* c:{&group->source,&group->finalEye}){
        if(!c->pending)continue;
        c->pending=false;
        f->AddRef();c->fence=f;c->value=v;
        HANDLE thread=CreateThread(nullptr,0,Worker,c,0,nullptr);
        if(thread)CloseHandle(thread);
        else {
            f->Release();Done(*c,false,true);
            LOGE("eye capture worker unavailable; slot suspended until restart");
        }
    }
}
} // namespace eyegrab
