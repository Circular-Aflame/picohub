#pragma once
#include <cstdint>
namespace space44 {
// A sample belongs to a successful, visible projection, not a Present,
// a completed game copy or a "shouldRender == false" refresh.
struct Frame {
    std::uint64_t tick=0;
    unsigned epoch=0;
    bool valid() const {return tick!=0;}
};
struct Meter {
    Frame shown{};
    std::int64_t lastDisplay=0;
    double start=-1,reportAt=-1;
    int count=0,fresh=0,reuse=0,cuts=0,shortGap=0,normalGap=0,longGap=0,unknown=0;
    float rate=0;
    void reset(){*this=Meter{};}
    bool submit(Frame frame,bool accepted,double now,std::int64_t display,std::int64_t period){
        if(!accepted)return false;
        if(!frame.valid()){reset();return false;}
        if(!shown.tick || now<start){
            reset();start=reportAt=now;
        }
        const bool cut=shown.tick && shown.epoch!=frame.epoch;
        if(cut)++cuts;
        const bool isNew=cut || shown.tick!=frame.tick;
        if(isNew){
            if(shown.tick && lastDisplay>0 && display>lastDisplay && period>0){
                auto cycles=(display-lastDisplay+period/2)/period;
                if(cycles<2)++shortGap;else if(cycles==2)++normalGap;else ++longGap;
            }else ++unknown;
            shown=frame;lastDisplay=display;
            ++fresh;++count;
        }else ++reuse;
        if(now-start>=1.0){
            rate=float(count/(now-start));start=now;count=0;
        }
        return isNew;
    }
    void restartLog(double now){reportAt=now;fresh=reuse=cuts=shortGap=normalGap=longGap=unknown=0;}
};
}
