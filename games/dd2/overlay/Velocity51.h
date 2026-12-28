#pragma once
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <d3d12.h>
// Animation-only stereo repair. The original eye textures, render state and
// command queue are owned by the game. Only record copies and transitions.
// Depth already retired by the normal present fence chooses rectangles;
// velocity samples always come from this same tick, never from an old frame.
namespace velocity51 {
using Tex=ID3D12Resource;
using List=ID3D12GraphicsCommandList;
using Dev=ID3D12Device;
constexpr unsigned W=2030,H=1728, CW=1152,CH=1024,X=(W-CW)/2,Y=H/4;
constexpr unsigned Cell=8, Budget=1350;
constexpr auto dst=D3D12_RESOURCE_STATE_COPY_DEST,src=D3D12_RESOURCE_STATE_COPY_SOURCE,read=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
struct Pose {
    float scale=0,farZ=0,x=0,y=0,px=0,py=0,pz=0,fx=0,fy=0,fz=0;
    float rx=1,ry=0,rz=0,ox=0,oy=0,sy=1;
    bool ok()const{return scale>130 && scale<1500 && fabsf(farZ)<.01f &&
        fabsf(x)<=.51f && fabsf(y)<=.51f && std::isfinite(px+py+pz+fx+fy+fz+rx+ry+rz+ox+oy+sy);}
    bool aligned(const Pose& o)const{
        auto sq=[](float v){return v*v;};
        return fabsf(scale-o.scale)<.1f && fabsf(farZ-o.farZ)<.0001f &&
          fabsf(ox-o.ox)<.00015f && fabsf(oy-o.oy)<.00015f && fabsf(sy-o.sy)<.00015f &&
          sq(rx-o.rx)+sq(ry-o.ry)+sq(rz-o.rz)<.000001f &&
          sq(fx-o.fx)+sq(fy-o.fy)+sq(fz-o.fz)<.000001f;}
    bool compatible(const Pose& o)const{
        auto sq=[](float v){return v*v;};
        return fabsf(scale-o.scale)<.1f && fabsf(farZ-o.farZ)<.0001f &&
          fabsf(ox-o.ox)<.00015f && fabsf(oy-o.oy)<.00015f && fabsf(sy-o.sy)<.00015f &&
          sq(rx-o.rx)+sq(ry-o.ry)+sq(rz-o.rz)<.000625f &&
          sq(px-o.px)+sq(py-o.py)+sq(pz-o.pz)<.0025f &&
          sq(fx-o.fx)+sq(fy-o.fy)+sq(fz-o.fz)<.000625f;
    }
};
struct Input{Tex* mv=nullptr;Tex* depth=nullptr;unsigned ms=0,ds=0;Pose p{};};
struct Region{int x,y,end,dx,dy,h;};
struct Plan{
    Region rect[Budget]{};
    unsigned count=0,px=0;
    bool make(const float* l,const float* r,Pose a,Pose b){
        return make(l,r,a,b,a,b);
    }
    bool make(const float* l,const float* r,Pose a,Pose b,Pose curL,Pose curR){
        count=px=0;
        if(!l||!r||!a.ok()||!b.ok()||!curL.ok()||!curR.ok()||
           !a.aligned(b)||!curL.aligned(curR)||!curL.compatible(a)||!curR.compatible(b))return false;
        // Reject seams and silhouettes. Only use blocks with similar metric
        // depth on both sides. Forward is -Z, depth is reversed on this build.
        // Only the stored jitter can validate the old depth. Use today's
        // jitter to address today's motion, and require support for both.
        const int oldY=int(roundf(a.y-b.y));
        const int dy=int(roundf(curL.y-curR.y));
        // Dense ground must not switch off the entire actor. Spend the
        // bounded copy list from the middle out, retaining completed rows.
        // Narrower cells in the central foreground. Never cross a depth
        // boundary just to cover the last pixels of a hair silhouette.
        for(int pass=0;pass<2;pass++){
        const unsigned side=pass?Cell:4;
        const unsigned y0=pass?Cell:448,y1=pass?CH-Cell:768;
        const unsigned x0=pass?Cell:384,x1=pass?CW-Cell:768;
        const int rows=(y1-y0)/side;
        for(int n=0;n<rows;n++){
            unsigned y=y0+(rows/2-1 + ((n&1)?(n+1)/2:-n/2))*side;
            for(unsigned x=x0;x<x1;x+=side){
                if(pass && x>=384 && x<768 && y>=448 && y<768)continue;
                const float d=r[(y+side/2)*CW+x+side/2]-b.farZ;
                if(!(d>.014f && d<.205f))continue;
                float disp=d*b.scale;
                const int oldX=int(roundf(disp+a.x-b.x));
                const int dx=int(roundf(d*curR.scale+curL.x-curR.x));
                if(std::min(dx,oldX)<1||x+side+std::max(dx,oldX)+2>=CW)continue;
                int u=int(X+x),v=int(Y+y);
                // Reuse a neighbouring translation only if this entire cell
                // also supports that address. Otherwise keep its own offset.
                bool merge=count && rect[count-1].h==int(side) && rect[count-1].y==v &&
                  rect[count-1].end==u && abs(rect[count-1].dx-dx)<=1;
                const int prior=merge?rect[count-1].dx:dx;
                bool ok=true;
                for(int j=-1;j<=int(side) && ok;j+=pass?3:1){
                    for(int i=-1;i<=int(side);i+=pass?3:1){
                        int k=int(y+j)*CW+int(x+i);
                        float dr=r[k]-b.farZ,dl=l[k+oldX+oldY*int(CW)]-a.farZ;
                        float support=l[k+dx+dy*int(CW)]-a.farZ;
                        if(merge && prior!=dx && !(fabsf(dr-(l[k+prior+dy*int(CW)]-a.farZ))<d*.045f))merge=false;
                        if(!(fabsf(dr-d)<d*.085f && fabsf(dr-dl)<d*.045f &&
                             fabsf(dr-support)<d*.045f)){ok=false;break;}
                    }
                }
                if(!ok)continue;
                if(merge)
                    rect[count-1].end+=side;
                else {
                    if(count==Budget)return true;
                    rect[count++]={u,v,u+int(side),dx,dy,int(side)};
                }
                px+=side*side;
            }
        }
        }
        return count && px>=512;
    }
};
inline void transition(List* l,Tex* t,unsigned a,unsigned b){
    D3D12_RESOURCE_BARRIER bar{};bar.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    bar.Transition.pResource=t;bar.Transition.StateBefore=D3D12_RESOURCE_STATES(a);
    bar.Transition.StateAfter=D3D12_RESOURCE_STATES(b);
    l->ResourceBarrier(1,&bar);
}
struct Map{
    Tex* depth=nullptr;
    uint64_t seq=0,fence=0;
    uint32_t epoch=0;
    Pose pose{};
};
struct Pool{
    Tex* motion[2]{};
    Map maps[4][2]{};
    Dev* owner=nullptr;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};
    uint64_t last=0;
    uint32_t epoch=0;
    Pose lp{};
    Plan plan{};
    int age=0;
    bool attempted=false;
    void clear(){
        for(auto& pair:maps)for(auto& m:pair){if(m.depth)m.depth->Release();m={};}
        for(auto& m:motion){if(m)m->Release();m=nullptr;}
        owner=nullptr;
    }
    bool allocate(Dev* dev,D3D12_RESOURCE_DESC z){
        attempted=true;
        z.Width=CW;z.Height=CH;
        UINT64 size=0,row=0;
        dev->GetCopyableFootprints(&z,0,1,0,&fp,nullptr,&row,&size);
        if(row!=CW*4||fp.Footprint.RowPitch!=row||size!=row*CH||fp.Footprint.Depth!=1)return false;
        D3D12_RESOURCE_DESC d={};d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        d.Width=W;d.Height=H;d.MipLevels=d.DepthOrArraySize=d.SampleDesc.Count=1;
        d.Format=DXGI_FORMAT_R16G16_FLOAT;
        D3D12_HEAP_PROPERTIES h{};h.Type=D3D12_HEAP_TYPE_DEFAULT;h.CreationNodeMask=h.VisibleNodeMask=1;
        for(auto& m:motion)if(FAILED(dev->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&d,read,nullptr,IID_PPV_ARGS(&m))))return false;
        h.Type=D3D12_HEAP_TYPE_READBACK;d.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
        d.Width=size;d.Height=1;d.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;d.Format=DXGI_FORMAT_UNKNOWN;
        for(auto& pair:maps)for(auto& m:pair)if(FAILED(dev->CreateCommittedResource(&h,D3D12_HEAP_FLAG_NONE,&d,dst,nullptr,IID_PPV_ARGS(&m.depth))))return false;
        owner=dev;return true;
    }
    void submitted(uint64_t seq,uint64_t value){
        for(auto& pair:maps)for(auto& m:pair)if(m.seq && !m.fence && m.seq<=seq && value && value!=UINT64_MAX){
            // Same ordered present queue. A later signal retires a skipped
            // pass for reuse, but must not make its depth eligible as history.
            if(m.seq!=seq){m.epoch=0;m.pose={};}
            m.fence=value;
        }
    }
    void sample(List* cmd,const Input& in,uint64_t seq,unsigned e,uint32_t ep,uint64_t done){
        auto& m=maps[((seq-e)/2)%4][e];
        if(m.seq && (m.seq>=seq || !m.fence || m.fence>done))return;
        D3D12_TEXTURE_COPY_LOCATION loc{},to{};
        loc.pResource=in.depth;loc.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        to.pResource=m.depth;to.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;to.PlacedFootprint=fp;
        D3D12_BOX box{X,Y,0,X+CW,Y+CH,1};
        transition(cmd,in.depth,in.ds,src);
        cmd->CopyTextureRegion(&to,0,0,0,&loc,&box);
        transition(cmd,in.depth,src,in.ds);
        m.seq=seq;m.fence=0;m.epoch=ep;m.pose=in.p;
    }
    bool prepare(uint64_t seq,uint32_t ep,uint64_t done,Pose rp){
        for(int gap=1;gap<=2;gap++){
            if(seq<=2u*gap+1)continue;
            auto& p=maps[((seq-1)/2-gap)%4];
            auto& l=p[0];auto& r=p[1];
            if(r.seq+2*gap!=seq||l.seq+1!=r.seq||l.epoch!=ep||r.epoch!=ep||
               !l.fence||!r.fence||l.fence>done||r.fence>done||!lp.compatible(l.pose)||!rp.compatible(r.pose))continue;
            void *ld=nullptr,*rd=nullptr;
            D3D12_RANGE empty{0,0};
            if(FAILED(l.depth->Map(0,nullptr,&ld)))return false;
            bool ok=false;
            if(SUCCEEDED(r.depth->Map(0,nullptr,&rd))){
                ok=plan.make((float*)ld,(float*)rd,l.pose,r.pose,lp,rp);
                r.depth->Unmap(0,&empty);
            }
            l.depth->Unmap(0,&empty);age=gap;return ok;
        }
        return false;
    }
    Tex* record(List* cmd,Input in,uint64_t seq,unsigned e,uint32_t ep,uint64_t done){
        const auto prev=last;last=0;
        if(!cmd || e>1 || !seq || done==UINT64_MAX || !in.mv || !in.depth ||
            in.ms!=192 || in.ds!=224 || !in.p.ok() || cmd->GetType()!=D3D12_COMMAND_LIST_TYPE_DIRECT)return nullptr;
        auto m=in.mv->GetDesc(),z=in.depth->GetDesc();
        auto dim=[](D3D12_RESOURCE_DESC d){return d.Dimension==D3D12_RESOURCE_DIMENSION_TEXTURE2D && d.Width==W && d.Height==H &&
            d.DepthOrArraySize==1 && d.SampleDesc.Count==1 && d.MipLevels==1;};
        if(!dim(m)||!dim(z)||m.Format!=DXGI_FORMAT_R16G16_FLOAT||z.Format!=DXGI_FORMAT_R32G8X24_TYPELESS)return nullptr;
        Dev* dev=nullptr;
        if(FAILED(cmd->GetDevice(IID_PPV_ARGS(&dev))))return nullptr;
        if(!attempted&&!allocate(dev,z))clear();
        bool ready=dev==owner;dev->Release();
        if(!ready)return nullptr;
        sample(cmd,in,seq,e,ep,done);
        if(e==1 && (!prev || prev+1!=seq || epoch!=ep || !prepare(seq,ep,done,in.p)))return nullptr;
        Tex* t=motion[e];
        transition(cmd,in.mv,in.ms,src);transition(cmd,t,read,dst);
        cmd->CopyResource(t,in.mv);
        transition(cmd,in.mv,src,in.ms);
        if(!e){
            transition(cmd,t,dst,read);last=seq;epoch=ep;lp=in.p;return nullptr;
        }
        // No application resource ever becomes a copy destination.
        D3D12_TEXTURE_COPY_LOCATION f{},to{};
        f.pResource=motion[0];to.pResource=t;
        f.Type=to.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        transition(cmd,motion[0],read,src);
        for(unsigned j=0;j<plan.count;j++){
            auto b=plan.rect[j];
            D3D12_BOX box{UINT(b.x+b.dx),UINT(b.y+b.dy),0,UINT(b.end+b.dx),UINT(b.y+b.dy+b.h),1};
            cmd->CopyTextureRegion(&to,b.x,b.y,0,&f,&box);
        }
        transition(cmd,motion[0],src,read);transition(cmd,t,dst,read);
        return t;
    }
};
}
