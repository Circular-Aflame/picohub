// Standalone D3D12 fixture. No Steam, OpenXR, DLL loading from the game or process access.
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <vector>
#include <cstdio>
#include <cmath>
#include <cstdarg>
#include <algorithm>
#include "recon.h"
#include "ViewPolicy.h"
#include "log.h"
namespace setup {double VramFreeGB(){return 8.0;}}
bool GraphicsChanging(){return false;}
void LogFlushDisk(){fflush(stdout);}
void LogWrite(char level,const char* fmt,...){
 va_list a; va_start(a,fmt);printf("%c ",level);vprintf(fmt,a);puts("");va_end(a);
}
#define OK(x) do {HRESULT res_=(x);if(FAILED(res_)){fprintf(stderr,"D3D failure %lx at %d\n",(unsigned long)res_,__LINE__);exit(2);}}while(0)
using R=ID3D12Resource;
ID3D12Device* dev;ID3D12GraphicsCommandList* cl;
constexpr auto rgba=DXGI_FORMAT_R8G8B8A8_UNORM;
constexpr auto dep=DXGI_FORMAT_R32_FLOAT;
constexpr auto shader=(D3D12_RESOURCE_STATES)(D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE|D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
UINT pitch(UINT w){return (w*4+255)&~255u;}
R* create(UINT w,UINT h,DXGI_FORMAT fmt,D3D12_HEAP_TYPE heap,D3D12_RESOURCE_STATES st){
 D3D12_HEAP_PROPERTIES p{};p.Type=heap;p.CreationNodeMask=p.VisibleNodeMask=1;
 D3D12_RESOURCE_DESC d{};d.DepthOrArraySize=d.MipLevels=d.SampleDesc.Count=1;
 if(heap==D3D12_HEAP_TYPE_DEFAULT){
 d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;d.Format=fmt;d.Width=w;d.Height=h;
 if(st==D3D12_RESOURCE_STATE_RENDER_TARGET)d.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
 }else{d.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;d.Width=UINT64(pitch(w))*h;d.Height=1;d.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;}
 R* r;OK(dev->CreateCommittedResource(&p,D3D12_HEAP_FLAG_NONE,&d,st,nullptr,IID_PPV_ARGS(&r)));return r;
}
void barrier(R* r,D3D12_RESOURCE_STATES a,D3D12_RESOURCE_STATES b){
 D3D12_RESOURCE_BARRIER t{};t.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;t.Transition={r,0,a,b};cl->ResourceBarrier(1,&t);
}
void transfer(R* tex,R* buf,UINT w,UINT h,DXGI_FORMAT f,bool upload){
 D3D12_TEXTURE_COPY_LOCATION t{},b{};t.pResource=tex;t.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
 b.pResource=buf;b.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;b.PlacedFootprint.Footprint={f,w,h,1,pitch(w)};
 cl->CopyTextureRegion(upload?&t:&b,0,0,0,upload?&b:&t,nullptr);
}
void data(R* r,UINT w,UINT h,const char* name,bool read){
 FILE* f=fopen(name,read?"rb":"wb");if(!f){perror(name);exit(3);}
 unsigned char* p;OK(r->Map(0,nullptr,(void**)&p));
 for(UINT i=0;i<h;++i)if((read?fread(p+i*pitch(w),4,w,f):fwrite(p+i*pitch(w),4,w,f))!=w)exit(4);
 fclose(f);r->Unmap(0,nullptr);
}
int main(int argc,char** argv){
 if(argc!=6&&argc!=7)return 1;
 const bool cut=argc==7 && !strcmp(argv[6],"cut");
 const bool move=argc==7 && !strcmp(argv[6],"move");
 const UINT W=atoi(argv[1]),H=W,X=atoi(argv[2]),Y=H,S=atoi(argv[3]);
 if(S!=1&&S!=2)return 1;
 const UINT D=X/S,T=Y/S;
 const int preset=atoi(argv[4]);const float sharp=atof(argv[5]);
 if(W<640||W>3000||X<W||X>3800||S>2||preset<0||preset>2)return 1;
 IDXGIFactory4 *fac;OK(CreateDXGIFactory1(IID_PPV_ARGS(&fac)));
 IDXGIAdapter1 *gpu=nullptr;
 for(UINT i=0;fac->EnumAdapters1(i,&gpu)==S_OK;++i){
  DXGI_ADAPTER_DESC1 desc{};gpu->GetDesc1(&desc);
  if(desc.VendorId==0x10de&&!(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)){
    printf("GPU %ls %u x %u depth %u x %u\n",desc.Description,W,H,D,T);break;}
  gpu->Release();gpu=nullptr;
 }
 if(!gpu)return 2;
 OK(D3D12CreateDevice(gpu,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&dev)));
 ID3D12CommandQueue* q;D3D12_COMMAND_QUEUE_DESC qd{};
 OK(dev->CreateCommandQueue(&qd,IID_PPV_ARGS(&q)));
 ID3D12Fence* fence;OK(dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));
 HANDLE event=CreateEvent(nullptr,false,false,nullptr);
 ID3D12CommandAllocator* ca;OK(dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&ca)));
 OK(dev->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,ca,nullptr,IID_PPV_ARGS(&cl)));
 ID3D12DescriptorHeap* heap;D3D12_DESCRIPTOR_HEAP_DESC hd{};hd.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV;hd.NumDescriptors=2;
 OK(dev->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&heap)));
 auto color=create(X,Y,rgba,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
 auto z=create(D,T,dep,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
 auto buf=create(X,Y,rgba,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
 auto zb=create(D,T,dep,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
 data(buf,X,Y,"color.bin",true);data(zb,D,T,"depth.bin",true);
 transfer(color,buf,X,Y,rgba,true);transfer(z,zb,D,T,dep,true);
 barrier(color,D3D12_RESOURCE_STATE_COPY_DEST,shader);barrier(z,D3D12_RESOURCE_STATE_COPY_DEST,shader);
 R* dst[2],*out[2]; D3D12_CPU_DESCRIPTOR_HANDLE handles[2];recon::EyeIn eyes[2]{};
 for(int e=0;e<2;++e){
   dst[e]=create(W,H,rgba,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_RENDER_TARGET);
   out[e]=create(W,H,rgba,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
   auto& h=handles[e];h=heap->GetCPUDescriptorHandleForHeapStart();h.ptr+=e*dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
   dev->CreateRenderTargetView(dst[e],nullptr,h);
   auto& a=eyes[e];a.eye=e;a.pic=color;a.picFmt=rgba;a.picW=X;a.picH=Y;a.dep=z;a.depFmt=dep;a.depW=D;a.depH=T;
   // Symmetric middle frustum. These are controlled test values, not measured optics.
   float shift=(e?1:-1)*.1745f;float side=1.f/.901f;
   a.eyeTan[0]=(-1+shift)*side;a.eyeTan[1]=(1+shift)*side;
   a.imgTan[0]=-side*X/W;a.imgTan[1]=-a.imgTan[0];
   a.imgTan[2]=a.eyeTan[2]=1.f/1.068f;a.imgTan[3]=a.eyeTan[3]=-a.eyeTan[2];
   for(int i=0;i<3;i++)a.rot[i][i]=1.f;
   a.rot[0][3]=a.eyeE[12]=(e?1:-1)*.032f;
   a.eyeE[0]=a.eyeE[5]=a.eyeE[10]=a.eyeE[15]=1;
   a.depthRow[0]=-1.f;a.depthRow[1]=-.1f;a.depthRow[2]=-1.f;
 }
 recon::Prepare(L".");recon::Init(dev,rgba);
 ULONGLONG start=GetTickCount64();
 while(true){
   recon::Ready();
   if(recon::ResizeAsync(W,H,preset,false)&&recon::Ready())break;
   if(GetTickCount64()-start>30000){puts("NOT READY");return 5;}
   Sleep(8);
 }
 ID3D12QueryHeap* timers;D3D12_QUERY_HEAP_DESC td{};td.Count=2;td.Type=D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
 OK(dev->CreateQueryHeap(&td,IID_PPV_ARGS(&timers)));
 R* times=create(4,1,rgba,D3D12_HEAP_TYPE_READBACK,D3D12_RESOURCE_STATE_COPY_DEST);
 UINT64 freq;OK(q->GetTimestampFrequency(&freq));
 recon::Options opt;opt.preset=preset;
 D3D12_VIEWPORT view{0,0,(float)W,(float)H,0,1};D3D12_RECT rect{0,0,(LONG)W,(LONG)H};
 for(int i=0;i<18;++i){
   if(i){OK(ca->Reset());OK(cl->Reset(ca,nullptr));}
   eyes[0].seq=eyes[1].seq=i+1;
   if(move && i==9){
    data(zb,D,T,"moved.bin",true);
    barrier(z,shader,D3D12_RESOURCE_STATE_COPY_DEST);
    transfer(z,zb,D,T,dep,true);
    barrier(z,D3D12_RESOURCE_STATE_COPY_DEST,shader);
   }
   if((cut||move) && i==9){
    data(buf,X,Y,"after.bin",true);
    barrier(color,shader,D3D12_RESOURCE_STATE_COPY_DEST);
    transfer(color,buf,X,Y,rgba,true);
    barrier(color,D3D12_RESOURCE_STATE_COPY_DEST,shader);
   }
#ifdef CUT_FIX
   recon::BeginView(cut&&i>=9?8:7,eyes[0]);
#endif
   cl->EndQuery(timers,D3D12_QUERY_TYPE_TIMESTAMP,0);
   recon::Build(cl,i%3,eyes,opt);
   for(int e=0;e<2;++e){
     cl->OMSetRenderTargets(1,&handles[e],false,nullptr);
     cl->RSSetViewports(1,&view);cl->RSSetScissorRects(1,&rect);
     recon::Blit(cl,e,sharp,0,false);
   }
   cl->EndQuery(timers,D3D12_QUERY_TYPE_TIMESTAMP,1);
   cl->ResolveQueryData(timers,D3D12_QUERY_TYPE_TIMESTAMP,0,2,times,0);
   const bool output=i==0||i==17||((cut||move)&&i==9);
   if(output) for(int e=0;e<2;++e){
    barrier(dst[e],D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE);
    transfer(dst[e],out[e],W,H,rgba,false);
    barrier(dst[e],D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_RENDER_TARGET);
   }
   OK(cl->Close());ID3D12CommandList* lists[]={cl};q->ExecuteCommandLists(1,lists);OK(q->Signal(fence,i+1));
   OK(fence->SetEventOnCompletion(i+1,event));if(WaitForSingleObject(event,8000)!=WAIT_OBJECT_0)return 6;
   OK(dev->GetDeviceRemovedReason());UINT64 *v;OK(times->Map(0,nullptr,(void**)&v));
   printf("ms %d %.4f\n",i,1000.*(v[1]-v[0])/freq);times->Unmap(0,nullptr);
   if(output){
    data(out[0],W,H,i?(i==9?"cutL.bin":"left.bin"):"firstL.bin",false);
    data(out[1],W,H,i?(i==9?"cutR.bin":"right.bin"):"firstR.bin",false);
   }
 }
 auto c=recon::TakeCounters();
 printf("recon built %ld blit %ld preset %d flip %d\n",c.builds,c.blits,recon::ActivePreset(),recon::DepthFlipInUse());
 return (c.builds==18 && c.blits==36 && recon::DepthFlipInUse() && recon::ActivePreset()==preset)?0:7;
}
