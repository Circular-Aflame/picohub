#pragma once
#include <cmath>
#include <cstdint>
// Space46. Only used at startup on the PC PICO 1.1.46 bridge. The bridge
// advertises VALID + TRACKED even before the remote device has joined.
struct PicoStart {
    static bool allowCopy(bool ready,bool waiting,bool flat){
        return waiting ? flat : ready;
    }
    enum Status {Direct,BeginWait,StillWaiting,Acquired};
    struct Sample {
        float x=0,y=0,z=0,qx=0,qy=0,qz=0,qw=1,ipd=0,yaw=0,width=0,height=0;
        bool dummy=false;
    };
    bool enabled=false,waiting=false;
    int consecutive=0,failures=0;
    int64_t since=0,last=0;
    Sample anchor{},prev{},pose{};
    void reset(bool match){*this={};enabled=match;}
    void interrupt(){consecutive=0;since=last=0;}
    static float dist(const Sample& a,const Sample& b){
        float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;return std::sqrt(x*x+y*y+z*z);
    }
    static float dot(const Sample& a,const Sample& b){
        return std::fabs(a.qx*b.qx+a.qy*b.qy+a.qz*b.qz+a.qw*b.qw);
    }
    template<class V> static bool inspect(const V* v,Sample& h,bool needHeading=true){
        const auto& a=v[0].pose; const auto& b=v[1].pose;
        h.x=(a.position.x+b.position.x)*.5f;h.y=(a.position.y+b.position.y)*.5f;h.z=(a.position.z+b.position.z)*.5f;
        float x=b.position.x-a.position.x,y=b.position.y-a.position.y,z=b.position.z-a.position.z;
        h.ipd=std::sqrt(x*x+y*y+z*z);
        if(!(h.ipd>.035f && h.ipd<.10f && std::isfinite(h.x+h.y+h.z)))return false;
        for(int i=0;i<2;i++){
            const auto& q=v[i].pose.orientation;const auto& f=v[i].fov;
            float norm=q.x*q.x+q.y*q.y+q.z*q.z+q.w*q.w;
            float horiz=f.angleRight-f.angleLeft,vert=f.angleUp-f.angleDown;
            if(!(norm>.98f && norm<1.02f && horiz>.6f && horiz<3.14f && vert>.6f && vert<3.14f))return false;
        }
        const auto& l=a.orientation;const auto& r=b.orientation;
        float d=l.x*r.x+l.y*r.y+l.z*r.z+l.w*r.w;
        if(std::fabs(d)<.96f)return false;
        float k=d<0?-1.f:1.f;
        float qx=l.x+k*r.x,qy=l.y+k*r.y,qz=l.z+k*r.z,qw=l.w+k*r.w;
        float n=std::sqrt(qx*qx+qy*qy+qz*qz+qw*qw);
        h.qx=qx/=n;h.qy=qy/=n;h.qz=qz/=n;h.qw=qw/=n;
        float fx=2.f*(qx*qz+qw*qy),fz=1.f-2.f*(qx*qx+qy*qy);
        if(needHeading && fx*fx+fz*fz<.03f)return false; // do not learn the heading from a headset lying face up
        h.yaw=std::atan2(fx,fz);
        h.width=v[0].fov.angleRight-v[0].fov.angleLeft;
        h.height=v[0].fov.angleUp-v[0].fov.angleDown;
        h.dummy=std::fabs(h.x)+std::fabs(h.z)<.0012f && std::fabs(qx)+std::fabs(qy)+std::fabs(qz)<.0008f;
        return true;
    }
    template<class V> static bool usable(const V* v,uint64_t flags){
        Sample h;
        // A centered, motionless real headset is valid. A tall, rigid identity
        // pose is the known disconnected signature. Permit looking straight up.
        return (flags&7)==7 && inspect(v,h,false) && !(h.dummy && std::fabs(h.y)>.80f);
    }
    Status sampleWait(){bool first=!waiting;waiting=true;interrupt();return first?BeginWait:StillWaiting;}
    template<class V> Status sample(const V* eyes,bool positionValid,int64_t t,bool tracked){
        if(!enabled)return Direct;
        if(!positionValid || !inspect(eyes,pose))return sampleWait();
        if(!waiting && !pose.dummy && tracked){enabled=false;return Direct;}
        if(pose.dummy || !tracked || t<=0)return sampleWait();
        waiting=true;
        // Reset the settling window on a clock change, pose jump, FOV/IPD renegotiation,
        // or if the user is still lifting the headset. Both eyes share this decision.
        if(!consecutive || t<=last || t-last>90000000LL || dot(pose,prev)<.998f ||
           dist(pose,prev)>.04f || dot(pose,anchor)<.9962f || dist(pose,anchor)>.08f ||
           std::fabs(pose.ipd-anchor.ipd)>.0015f || std::fabs(pose.width-anchor.width)>.01f ||
           std::fabs(pose.height-anchor.height)>.01f){
            since=t;anchor=pose;consecutive=0;
        }
        last=t;prev=pose;++consecutive;
        return consecutive>=12 && t-since>=300000000LL ? Acquired : StillWaiting;
    }
    static bool matches(const Sample& from,const Sample& to){
        if(!(to.x*to.x+to.y*to.y+to.z*to.z<.025f*.025f && std::fabs(to.yaw)<.035f &&
             std::fabs(from.ipd-to.ipd)<.0015f && std::fabs(from.width-to.width)<.01f &&
             std::fabs(from.height-to.height)<.01f))return false;
        // q_local = inverse(q_yaw) * q_raw. Pitch and roll must survive.
        float c=std::cos(from.yaw*.5f),s=std::sin(from.yaw*.5f);
        Sample q{};
        q.qx=c*from.qx-s*from.qz;q.qy=c*from.qy-s*from.qw;
        q.qz=c*from.qz+s*from.qx;q.qw=c*from.qw+s*from.qy;
        return dot(q,to)>.9998f;
    }
};
