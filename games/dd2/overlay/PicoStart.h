#pragma once
#include <cmath>
// Only used by the host thread. A PICO session can announce VALID/TRACKED
// while publishing a standing dummy head for minutes before the stream joins.
struct PicoStart {
    bool enabled=false,waiting=false;
    unsigned consecutive=0;
    enum Status { Direct, BeginWait, StillWaiting, Acquired };
    void reset(bool match){enabled=match;waiting=false;consecutive=0;}
    template<class View> Status sample(const View* eyes, bool positionValid) {
        if(!enabled)return Direct;
        const auto& a=eyes[0].pose;
        const auto& b=eyes[1].pose;
        float x=.5f*(a.position.x+b.position.x),y=.5f*(a.position.y+b.position.y),z=.5f*(a.position.z+b.position.z);
        float dx=b.position.x-a.position.x,dy=b.position.y-a.position.y,dz=b.position.z-a.position.z;
        float ipd2=dx*dx+dy*dy+dz*dz;
        bool valid=positionValid && std::isfinite(x+y+z) && ipd2>.035f*.035f && ipd2<.10f*.10f;
        bool neutral=std::fabs(x)<.0006f && std::fabs(z)<.0006f;
        for(int i=0;i<2;i++){
            const auto& q=eyes[i].pose.orientation;
            float norm=q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w;
            valid=valid && norm>.98f && norm<1.02f;
            neutral=neutral && std::fabs(q.x)+std::fabs(q.y)+std::fabs(q.z)<.0006f;
        }
        if(!waiting){
            // No delay when a real, even motionless, headset is already present.
            if(valid && !(neutral && std::fabs(y-1.65f)<.001f && std::fabs(dx-.068f)<.002f)){
                enabled=false;return Direct;
            }
            waiting=true;return BeginWait;
        }
        // Bridge frames can have a different eye separation, zero quaternion
        // or a shifted local origin, but still have no actual head pose.
        if(!valid||neutral){consecutive=0;return StillWaiting;}
        if(++consecutive<6)return StillWaiting;
        enabled=waiting=false;return Acquired;
    }
};
