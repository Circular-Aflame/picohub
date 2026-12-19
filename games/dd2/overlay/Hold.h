#pragma once
#include "vrmath.h"
#include "Layout.h"
// The stick is sampled by the original input thread. A short neutral crossing
// (e.g. reversing direction) must not move the observer.
inline bool HoloStick(int x,int y,bool wasDown) {
    const long long edge=wasDown?6000:7850;
    return 1LL*x*x+1LL*y*y >= edge*edge;
}
struct Observation {
    bool active=false, valid=false, held=false, armed=false, settling=false;
    bool turnHeld=false, turnReady=false, turning=false, turnCut=false;
    bool hasRoot=false, stepCut=false, located=false;
    Vec3 startRoot{};
    double lastStep=0;
    layout::Item camera=layout::Profile{}.row[0];
    Vec3 root{}, anchor{}, native{}, lastBack{};
    Mat4 displayed{}, frozen{};
    double lastPush=0, lastTurn=0, previousTime=0, frameTime=0;
    // Decide before the FrameRecord is published. A single discontinuity
    // covers both axes so the AER compositor can wait for a matching pair.
    bool begin(bool available,int sticks,double now,bool found,Vec3 origin) {
        if(!available){
            bool release=held || turnHeld;
            *this=Observation{};
            return release;
        }
        active=true;
        camera=layout::read().values.row[layout::Camera];
        stepCut=false;
        if(!found)located=false;
        hasRoot=found;
        root=origin;
        frameTime=now;
        turnCut=false;
        const bool down=sticks&1, right=sticks&2;
        if(!down) armed=true;
        if(!right) turnReady=true;
        if(down && armed){
            lastPush=now;
            if(!held && valid){
                anchor=Col(displayed,3); held=true;
                startRoot=root;located=found;lastStep=now;
            }
        }
        if(right && turnReady){
            lastTurn=now;
            if(!turnHeld && valid){ frozen=displayed; turnHeld=true; }
        }
        if(turnHeld){
            if(right || now-lastTurn<.075 || (turning && now-lastTurn<.225)) return false;
            // If walking stopped at the same time, merge both releases.
            if(held && !down && now-lastPush<.160) return false;
            turnHeld=false;
            turnCut=true;
            held=down && armed;
            startRoot=root;located=found;lastStep=now;
            return true;
        }
        if(held && down && found){
            if(!located){startRoot=root;located=true;lastStep=now;}
            Vec3 d=root-startRoot, toEye=root-anchor;
            float travel=d.x*d.x+d.z*d.z;
            // Cut sooner on a return toward the observer or a steep change
            // in elevation. Do not synthesize stick release/repress events.
            bool approaching=toEye.x*toEye.x+toEye.z*toEye.z<3.24f && travel>2.25f;
            if((now-lastStep>=.45 || travel>100.f) &&
               (travel>=camera.size*camera.size || fabsf(d.y)>=2.1f || approaching)){
                startRoot=root;lastStep=now;stepCut=true;
                return true;
            }
        }
        if(held && now-lastPush>=.160 && (!settling || now-lastPush>=.480)){
            held=false;
            return true;
        }
        return false;
    }
    void limitPullback(Mat4& base) const {
        // Previous outdoor samples: 5.21 at rest, 5.99 on takeoff.
        // Preserve the native heading, never integrate another orbit.
        if(!hasRoot) return;
        const Vec3 p=Col(base,3), back=Col(base,2), delta=p-root;
        const float arm=Dot(delta,back);
        if(!(arm>-.20f && arm<9.f)) return;
        auto fade=[](float t){return t<0.f?0.f:(t>1.f?1.f:t);};
        // A high, steep initial view can have almost zero horizontal arm.
        // Lower the eye and put part of the freed radius behind the player.
        // Ignore low, shortened arms at walls and distant scripted views.
        float steep=fade((delta.y-2.85f)/1.15f)*fade((3.5f-arm)/1.65f);
        float horizontal=std::max(0.f,arm);
        const float weight=std::max(steep,fade((arm-1.25f)/1.55f))*fade((9.f-arm)/2.f)*fade((7.f-fabsf(delta.y))/1.40f)*
                           fade((2.6f-fabsf(delta.x*back.z-delta.z*back.x))/1.2f);
        const float pull=std::clamp(arm-5.25f,0.f,1.1f);
        // Reduce high angles while retaining DD2's yaw. Fade out shoulder
        // and positive distance offsets as a wall forces the camera in.
        float y=std::clamp(delta.y+camera.y,.95f,2.10f+camera.y)-delta.y;
        float z=camera.z>0?camera.z*fade((arm-3.8f)/1.2f):std::max(camera.z,std::min(0.f,1.7f-arm));
        if(steep>0.f){
            float remaining=horizontal*horizontal+delta.y*delta.y-(delta.y+y)*(delta.y+y)-camera.x*camera.x;
            float goal=std::min(4.25f+camera.z,sqrtf(std::max(0.f,remaining)));
            z+=steep*std::max(0.f,goal-arm-z);
        }
        Vec3 shift=Col(base,0)*camera.x+Vec3{0,y,0}+back*(z-pull);
        SetCol(base,3,p+shift*weight,1.f);
    }
    void apply(Mat4& base) {
        if(!active) return;
        limitPullback(base);
        double dt=frameTime-previousTime;
        settling=valid && dt>0 && Len(Col(base,3)-native)>.18*dt;
        turning=valid && dt>0 && Len(Col(base,2)-lastBack)>.05*dt;
        previousTime=frameTime;
        native=Col(base,3);
        lastBack=Col(base,2);
        // Keep the entire orbit together. The real head pose and both eye
        // offsets are still applied by DD2VR *after* this operation.
        if(turnHeld) base=frozen;
        else if(held){
            if(turnCut || stepCut) anchor=native;
            SetCol(base,3,anchor,1.f);
        }
        displayed=base;
        valid=true;
    }
};
inline bool HoloBetweenEyes(unsigned left,unsigned right,unsigned cut,
                            unsigned long long newestEye,unsigned long long other){
    return cut!=0 && left!=right && (left==cut||right==cut) && newestEye>other;
}
