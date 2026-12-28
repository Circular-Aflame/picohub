#include <windows.h>
#include <dxgi1_4.h>
#include <d3d12sdklayers.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "Velocity51.h"
using namespace velocity51;
#define C(t) do{if(!(t)){printf("FAIL L%d: %s\n",__LINE__,#t);exit(2);}}while(0)
#define HR(x) C(SUCCEEDED(x))
#include "Twin.h"
#include <limits>
static void regression52(){
    twin::DepthRows52 rows;
    float m[16]{},out[3]{};
    m[10]=-1;m[11]=-1;m[14]=-.30f;
    rows.capture({10,1,0},m);
    m[14]=-.01f;rows.capture({11,1,1},m);
    C(rows.resolve({10,1,0},out) && out[1]==-.30f);
    C(rows.resolve({11,1,1},out) && out[1]==-.01f);
    C(!rows.resolve({11,1,0},out) && out[1]==0);
    C(!rows.resolve({10,2,0},out));
    C(!rows.resolve({18,1,0},out));
    m[10]=std::numeric_limits<float>::quiet_NaN();rows.capture({18,1,0},m);
    C(!rows.resolve({18,1,0},out));
    C(!rows.resolve({10,1,0},out));
    struct Frame{uint64_t seq,tick,poseTime;int epoch,eye;};
    struct Slot{bool tex;int copyValue;Frame rec;};
    Slot l{true,321,{10,10,100,8,0}},h=l;
    C(twin::sameHud52(l,h));
    h.rec.tick=12;C(!twin::sameHud52(l,h));
    h=l;h.rec.seq=8;C(!twin::sameHud52(l,h));
    h=l;h.copyValue++;C(!twin::sameHud52(l,h));
    h=l;h.rec.epoch++;C(!twin::sameHud52(l,h));
    h=l;h.rec.poseTime++;C(!twin::sameHud52(l,h));
    Pool pool;
    for(unsigned i=0;i<4;i++){
       auto& entry=pool.maps[i][0];
       entry.seq=8+2*i;entry.epoch=8;entry.pose.scale=557;
       pool.submitted(entry.seq-1,101+i);
       C(!entry.fence);
       pool.submitted(entry.seq,UINT64_MAX);
       C(!entry.fence);
       pool.submitted(entry.seq+1,102+i);
       C(entry.fence==102+i && !entry.epoch && !entry.pose.ok());
    }
    Plan plan;Pose a{557,0,0,0},b=a,ca=a,cb=b;
    std::vector<float> left(CW*CH,.08f),right=left;
    ca.y=.48f;cb.y=-.48f;
    // Previous samples agree at dy=0. Current velocities use dy=1.
    C(plan.make(left.data(),right.data(),a,b,ca,cb));
    C(plan.rect[0].dy==1);
    // A hole visible only to the previous depth convention must veto
    // the entire proposal even when the other offset appears safe.
    left[519*CW+645]=.001f;
    C(plan.make(left.data(),right.data(),a,b,ca,cb));
    for(unsigned i=0;i<plan.count;i++){
        auto r=plan.rect[i];
        C(!(r.y==int(Y+520) && r.x<=int(X+600) && r.end>int(X+600)));
    }
    ca=a;ca.ry=.04f;cb=ca;
    C(!plan.make(left.data(),right.data(),a,b,ca,cb));
    ca=a;cb=a;ca.ox=.02f;
    C(!plan.make(left.data(),right.data(),a,b,ca,cb));
    ca=a;cb=a;ca.sy=.3f;
    C(!plan.make(left.data(),right.data(),a,b,ca,cb));
    puts("PASS Audit52 rejected stale projection, mismatched HUD, reused skipped slot only after retirement, old/new jitter, roll and asymmetric projections");
}
int main(){
 regression52();
 {
    std::vector<float> surface(CW*CH,.08f);
    Plan plan;Pose pose{556.9f,0,0,0};
    C(plan.make(surface.data(),surface.data(),pose,pose));
    C(plan.px>CW*CH/2 && plan.count<=Budget);
    std::vector<bool> overlap(CW*CH);
    bool small=false;
    for(unsigned j=0;j<plan.count;j++){
        auto r=plan.rect[j];small |= r.h==4;
        C(r.y>=int(Y) && r.y+r.h<=int(Y+CH) && r.x>=int(X) && r.end<=int(X+CW));
        for(int y=r.y;y<r.y+r.h;y++)for(int x=r.x;x<r.end;x++){
            auto k=(y-Y)*CW+x-X;C(!overlap[k]);overlap[k]=true;
        }
    }
    C(small);
    for(unsigned j=0;j<plan.count;j++){
      auto r=plan.rect[j]; C(r.x>=0 && r.y>=0 && r.end+r.dx<=int(W) && r.y+r.dy+r.h<=H);
    }
    std::fill(surface.begin(),surface.end(),0.f);
    C(!plan.make(surface.data(),surface.data(),pose,pose));
 }
 ID3D12Debug* debug=nullptr;if(SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debug))))debug->EnableDebugLayer();
 IDXGIFactory4* f;HR(CreateDXGIFactory1(IID_PPV_ARGS(&f)));
 IDXGIAdapter* a;HR(f->EnumWarpAdapter(IID_PPV_ARGS(&a)));
 Dev* dev;HR(D3D12CreateDevice(a,D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&dev)));
 ID3D12InfoQueue* iq=nullptr;dev->QueryInterface(IID_PPV_ARGS(&iq));
 ID3D12CommandQueue* q;D3D12_COMMAND_QUEUE_DESC qd{};HR(dev->CreateCommandQueue(&qd,IID_PPV_ARGS(&q)));
 ID3D12CommandAllocator* alloc;HR(dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&alloc)));
 List* l;HR(dev->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,alloc,nullptr,IID_PPV_ARGS(&l)));
 ID3D12Fence* fence;HR(dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));
 auto evt=CreateEvent(nullptr,0,0,nullptr);
 auto flush=[&](int i){HR(l->Close());ID3D12CommandList* ls[]={l};q->ExecuteCommandLists(1,ls);HR(q->Signal(fence,i));HR(fence->SetEventOnCompletion(i,evt));C(WaitForSingleObject(evt,8000)==WAIT_OBJECT_0);HR(alloc->Reset());HR(l->Reset(alloc,nullptr));};
 auto create=[&](D3D12_RESOURCE_DESC d,D3D12_HEAP_TYPE t,unsigned state){
    D3D12_HEAP_PROPERTIES h{};h.Type=t;h.CreationNodeMask=h.VisibleNodeMask=1;
    Tex* v=nullptr;HR(dev->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&d,D3D12_RESOURCE_STATES(state),nullptr,IID_PPV_ARGS(&v)));return v;};
 auto buffer=[&](UINT64 n,bool upload){
  D3D12_RESOURCE_DESC d{};d.Width=n;d.Height=d.DepthOrArraySize=d.SampleDesc.Count=d.MipLevels=1;d.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;d.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  return create(d,upload?D3D12_HEAP_TYPE_UPLOAD:D3D12_HEAP_TYPE_READBACK,upload?D3D12_RESOURCE_STATE_GENERIC_READ:dst);};
 Input in[2]{};
 for(int i=0;i<2;i++){
   in[i].p={557,0,0,0};in[i].ms=192;in[i].ds=224;
   for(int j=0;j<2;j++){
    D3D12_RESOURCE_DESC d{};d.Width=W;d.Height=H;d.DepthOrArraySize=d.SampleDesc.Count=d.MipLevels=1;d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    d.Format=j?DXGI_FORMAT_R32G8X24_TYPELESS:DXGI_FORMAT_R16G16_FLOAT;
    if(j)d.Flags=D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    Tex* v=create(d,D3D12_HEAP_TYPE_DEFAULT,dst);
    D3D12_TEXTURE_COPY_LOCATION to{},from{};to.pResource=v;from.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    UINT64 size;dev->GetCopyableFootprints(&d,0,1,0,&from.PlacedFootprint,nullptr,nullptr,&size);
    auto u=buffer(size,true);from.pResource=u;void* data=nullptr;HR(u->Map(0,nullptr,&data));memset(data,0,size);
    for(int y=Y+96;y<Y+512;y++)for(int x=X+144;x<X+512;x++){
       auto p=(char*)data+from.PlacedFootprint.Footprint.RowPitch*y+x*4;
       if(j)*(float*)p=(i==0 && x<X+220)?.01f:.08f;
       else if(i==0)*(unsigned*)p=0x11223344;
    }
    u->Unmap(0,nullptr);l->CopyTextureRegion(&to,0,0,0,&from,nullptr);transition(l,v,dst,j?224:192);
    (j?in[i].depth:in[i].mv)=v;
   }
 }
 auto report=[&](){
  if(!iq)return;
  unsigned nerr=0;
  for(unsigned i=0;i<iq->GetNumStoredMessages();i++){
    SIZE_T bytes=0;iq->GetMessage(i,nullptr,&bytes);std::vector<char> b(bytes);
    auto m=(D3D12_MESSAGE*)b.data();iq->GetMessage(i,m,&bytes);
    if(m->Severity<=D3D12_MESSAGE_SEVERITY_WARNING){if(nerr<4)puts(m->pDescription);nerr++;}
  }
  C(nerr==0);
 };
 flush(1);report();Pool pool;
 for(int k=2;k<11;k++){
    int e=k%2;
    auto t=pool.record(l,in[e],k,e,k>=8?2:1,fence->GetCompletedValue());
    C(pool.owner);
    if(t){
       C(k==5||k==7);C(t!=in[1].mv);
       auto rb=buffer(8192ull*H,false);
       D3D12_TEXTURE_COPY_LOCATION from{},to{};from.pResource=t;to.pResource=rb;to.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;auto d=t->GetDesc();dev->GetCopyableFootprints(&d,0,1,0,&to.PlacedFootprint,nullptr,nullptr,nullptr);
       transition(l,t,read,src);l->CopyTextureRegion(&to,0,0,0,&from,nullptr);transition(l,t,src,read);
       flush(k);
       void* data;HR(rb->Map(0,nullptr,&data));
       auto row=(unsigned*)((char*)data+to.PlacedFootprint.Footprint.RowPitch*(Y+120));
       C(row[X+240]==0x11223344 && row[X+150]==0 && row[X+520]==0);
       rb->Unmap(0,nullptr);rb->Release();
    }else{C(k!=5&&k!=7);flush(k);}
    pool.submitted(k,k);
    if(k==8)in[1].p.fx=.2f;
    report();
 }
 // Run real command lists across a full ring of lost present notifications.
 for(int k=11;k<=31;k++){
    int eye=k%2;in[eye].p={557,0,0,0};
    auto r=pool.record(l,in[eye],k,eye,3,fence->GetCompletedValue());
    flush(k);
    if(k>=12 && k<20 && eye==0)continue;
    pool.submitted(k,k);
    if(k>=15 && k<21 && eye==1)C(!r);
    if(k>=23 && eye==1)C(r && r!=in[1].mv);
    report();
 }
 pool.clear();printf("WARP PASS debug=%d, depth holes, dynamic interior, guard, pose cut, original isolated\n",!!iq);
}