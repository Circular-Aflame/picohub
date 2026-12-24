#pragma once
#include <cstdint>
#include <cstring>
#include <algorithm>

namespace twin {
// A timestamp alone is not a pair identifier: two ticks may use one XR prediction.
template<class Slot> bool matches(const Slot& l,const Slot& r,int mode,int eyeKind){
    const auto& a=l.rec; const auto& b=r.rec;
    return l.tex && r.tex && l.w && l.h && l.w==r.w && l.h==r.h && l.fmt==r.fmt &&
        l.copyValue && r.copyValue>l.copyValue && a.kind==eyeKind && b.kind==eyeKind &&
        a.mode==mode && b.mode==mode && a.eye==0 && b.eye==1 &&
        a.tick && a.tick==a.seq && a.tick==b.tick && b.seq==a.seq+1 &&
        a.epoch==b.epoch && a.poseTime>0 && a.poseTime==b.poseTime;
}
// Called under the compositor slot lock. Never move half a pair or wait on an incomplete copy.
template<class Stamp,class Fetch>
int take(int* front,int* candidate,uint64_t done,Stamp stamp,Fetch fetch){
    if(done==UINT64_MAX)return 0;
    auto promote=[&](){
        auto value=stamp(candidate);
        if(value>stamp(front) && value<=done)
            for(int i=0;i<2;i++)std::swap(front[i],candidate[i]);
    };
    auto last=stamp(front);
    promote();
    if(stamp(candidate)<=stamp(front) && fetch(candidate)) promote();
    auto current=stamp(front);
    return !current || current>done ? 0 : (last==current?1:2);
}
struct Pass {
    uint64_t seq=0;
    uint32_t epoch=0;
    int eye=-1;
    bool valid()const{return seq && eye>=0 && eye<2;}
    bool same(Pass b)const{return seq==b.seq && epoch==b.epoch && eye==b.eye;}
};
// Keep an independent previous transform per scene block AND eye. Repeated
// updates of a block in one pass must not turn current into previous.
struct History {
    struct Lane{Pass pass{};float current[16]{},previous[16]{};bool continuous=false;};
    Lane lanes[2]{};
    bool resolve(Pass p,const float* now,float* previous){
        if(!p.valid())return false;
        auto& l=lanes[p.eye];
        if(!p.same(l.pass)){
            l.continuous=l.pass.valid() && l.pass.epoch==p.epoch && p.seq==l.pass.seq+2;
            std::memcpy(l.previous,l.continuous?l.current:now,64);
            l.pass=p;
        }
        std::memcpy(l.current,now,64);
        std::memcpy(previous,l.previous,64);
        return l.continuous;
    }
};
}
