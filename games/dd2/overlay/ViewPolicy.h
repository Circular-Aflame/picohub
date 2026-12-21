#pragma once
#include <cstdint>
#include "recon.h"
namespace optics {
struct Stream {
 uint32_t epoch=0;
 uint64_t seq=0;
 unsigned pw=0,ph=0,dw=0,dh=0;
 int colour=-1;
 bool changed(uint32_t id,const recon::EyeIn& a){
   // A camera cut changes the relation between the world and the tracked head,
   // which is absent from the reconstruction's headset-local history transform.
   bool invalid=epoch!=id || seq>=a.seq || a.seq-seq>3 ||
       pw!=a.picW || ph!=a.picH || dw!=a.depW || dh!=a.depH || colour!=a.colourMode;
   epoch=id;seq=a.seq;pw=a.picW;ph=a.picH;dw=a.depW;dh=a.depH;colour=a.colourMode;
   return invalid;
 }
};
struct Gap {
 uint32_t last=0;
 bool valid=false;
 int held=0;
 void submitted(bool depthPair,uint32_t epoch){valid=depthPair;last=epoch;held=0;}
 // At most one refresh with the previous tracked pair. Never borrow a menu
 // or the last viewpoint across a reposition, stale swap chain, or switch.
 bool reuse(bool currentRecon,bool sameChains,bool matchingDepth,uint32_t epoch) {
    if(!currentRecon || !sameChains || matchingDepth || !valid || last!=epoch || held)return false;
    held=1;return true;
 }
};
}
namespace recon {
 void BeginView(uint32_t epoch,const EyeIn& in);
 using Recorder=bool(*)(ID3D12GraphicsCommandList*,ID3D12Resource*,ID3D12Resource*);
 bool CaptureView(ID3D12GraphicsCommandList*,uint64_t seq,Recorder);
}
