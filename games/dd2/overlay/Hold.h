#pragma once
#include "vrmath.h"
#include "Layout.h"
// The stick is sampled by the original input thread. A short neutral crossing
// (e.g. reversing direction) must not move the observer.
inline bool HoloStick(int x,int y,bool wasDown) {
    const long long edge=wasDown?6000:7850;
    return 1LL*x*x+1LL*y*y >= edge*edge;
}
namespace walkview {
inline volatile LONG stick=0;
inline LONG packed(short x,short y){return LONG(unsigned(WORD(x))|(unsigned(WORD(y))<<16));}
struct Continuous {
    float correction=0;
    LONG previous=0;
    LONG sample(LONG raw,bool interval,bool clear,Vec3 before,Vec3 after) {
        int x=short(raw&65535),y=short(unsigned(raw)>>16);
        int a=short(previous&65535),b=short(unsigned(previous)>>16);
        // Only preserve the currently held direction. Re-aiming, releasing
        // or explicitly rotating the rig returns control to the new view.
        if(clear || !HoloStick(x,y,true)){previous=0;correction=0;return 0;}
        float dot=float(x)*a+float(y)*b,cross=float(x)*b-float(y)*a;
        if(previous && (dot<=0.f || fabsf(cross)>.14f*dot)){previous=0;correction=0;}
        if(interval){
            float d=atan2f(before.x*after.z-before.z*after.x,before.x*after.x+before.z*after.z);
            if(std::isfinite(d)){correction=remainderf(correction+d,6.283185307f);previous=raw;}
        }
        return lroundf(correction*100000.f);
    }
};
}
struct Observation {
    walkview::Continuous travel{};
    LONG offset=0;
    bool active=false, valid=false, held=false, armed=false, settling=false;
    bool turnHeld=false, turnReady=false, turning=false, turnCut=false;
    bool hasRoot=false, stepCut=false, located=false;
    bool airborne=false, pinned=false, guarded=false, repin=false;
    Mat4 stable{};
    double shoulderUntil=-1;
    double groundedAt=-1,offSince=-1;
    bool sustained=false, checkLanding=false;
    Vec3 landed{};
    Vec3 startRoot{};
    double lastStep=0;
    layout::Item camera=layout::Profile{}.row[0];
    float tilt=0;
    bool centered=false,zoomCut=false,recallDown=false;
    bool recallCut=false,behindActor=false;
    bool cellShift=false,haveSample=false;
    Vec3 sampleRoot{};
    // A world origin change is not a teleport. Translate EVERY stored world
    // position in the same camera tick, with the heading and pin unchanged.
    bool shiftCell(Vec3 origin){
        Vec3 prev=sampleRoot; sampleRoot=origin;
        bool had=haveSample; haveSample=true;
        if(!had || !valid || !rigValid)return false;
        Vec3 d=origin-prev;
        auto cell=[](float x){return fabsf(fabsf(x)-128.f)<2.5f?copysignf(128.f,x):0.f;};
        Vec3 shift{cell(d.x),cell(d.y),cell(d.z)};
        if(Len(shift)==0 || Len(d-shift)>3.f)return false;
        landed=landed+shift; startRoot=startRoot+shift; rigRoot=rigRoot+shift;native=native+shift;
        SetCol(displayed,3,Col(displayed,3)+shift,1);
        if(pinned)SetCol(stable,3,Col(stable,3)+shift,1);
        return true;
    }
    float actorYaw=NAN;
    Vec3 root{}, native{}, lastBack{}, turnFrom{};
    // Calibrate the level rig once. Never integrate drift from the game's follow camera.
    bool rigValid=false, releaseCut=false, refresh=false;
    Vec3 rigBack{}, rigArm{}, rigRoot{};
    Mat4 displayed{};
    double lastPush=0, lastTurn=0, previousTime=0, frameTime=0;
    // Decide before the FrameRecord is published. A single discontinuity
    // covers both axes so the AER compositor can wait for a matching pair.
    bool begin(bool available,int sticks,double now,bool found,Vec3 origin,int ground=-1,
               float heading=NAN,bool recenter=false,bool interacting=false) {
        if(!available){
            bool release=held || turnHeld || airborne;
            *this=Observation{};
            return release;
        }
        active=true;
        auto config=layout::read();
        auto next=config.values.row[layout::Camera];
        releaseCut=false;
        zoomCut=valid && !held && !airborne && !turnHeld &&
            (fabsf(camera.z-next.z)>.0001f || fabsf(camera.x-next.x)>.0001f || fabsf(camera.y-next.y)>.0001f || centered!=config.values.centered ||
             fabsf(tilt-config.values.tilt)>.0001f);
        if(fabsf(camera.x-next.x)>.0001f || centered!=config.values.centered)behindActor=false;
        camera=next;tilt=config.values.tilt;centered=config.values.centered;
        stepCut=false;
        if(!found)located=false;
        cellShift=found && shiftCell(origin);
        hasRoot=found;
        root=origin;
        actorYaw=heading;
        frameTime=now;
        turnCut=false;
        const bool down=sticks&1, right=sticks&2;
        const bool recall=recenter || ((sticks&8) && !recallDown);
        recallCut=false;
        recallDown=(sticks&8)!=0;
        // Use the actor's ground contact, not the jump button. A tap in a
        // menu or a remapped button must never freeze the scene.
        if(sticks&4)shoulderUntil=now+.35;
        const bool wasGuarded=guarded;
        if(found && valid && ground==0){
            if(!airborne)sustained=false;
            if(offSince<0)offSince=now;
            sustained=sustained || now-offSince>=.095;
            airborne=true; groundedAt=-1;
        }else if(airborne){
            offSince=-1;
            if(groundedAt<0)groundedAt=now;
            if(now-groundedAt>=.16 && (!settling || now-groundedAt>=.48)){
                airborne=false;
            }
        }
        guarded=airborne || now<shoulderUntil;
        // Pin the game rig, never the tracked head or the individual eyes.
        // Discard releases during actions rather than queueing a landing cut.
        if((guarded || wasGuarded) && valid){
            if(!wasGuarded){stable=displayed;pinned=true;}
            if(!down && (sustained || now<shoulderUntil || !found)){held=false;located=false;}
            if(!guarded && held && found){
                // Preserve the last landing point while the stick stays down on slopes.
                if(!located)startRoot=root;
                landed=root;checkLanding=true;
                located=true;
            }
        }
        if(layout::open() || zoomCut)pinned=false;
        if(!down) armed=true;
        if(!right) turnReady=true;
        if(down && armed){
            lastPush=now;
            if(!held && valid){
                checkLanding=false;
                held=true;
                startRoot=root;located=found;lastStep=now;
            }
        }
        if(right && turnReady){
            lastTurn=now;
            if(!turnHeld && valid){ turnFrom=lastBack; turnHeld=true; }
        }
        if(recall && valid && found && !layout::open()){
            turnHeld=false;turnReady=!right;
            pinned=false;repin=guarded;rigRoot=startRoot=root;
            located=true;lastStep=now;recallCut=true;return true;
        }
        // A press near an interaction prompt can acknowledge a talk BEFORE
        // DD2 installs the controller. Do not fire a pending stop or turn
        // while this short request is in flight. Do not swallow the button.
        if(interacting && !down && !right && (held || turnHeld))return false;
        if(turnHeld){
            if(right || now-lastTurn<.075 || (turning && now-lastTurn<.225)) return false;
            // If walking stopped at the same time, merge both releases.
            if(held && !down && now-lastPush<.160) return false;
            turnHeld=false;
            turnCut=true;
            pinned=false;repin=guarded;
            if(!guarded){
                held=down && armed;
                startRoot=root;located=found;lastStep=now;
            }
            return true;
        }
        if(guarded || wasGuarded)return false;
        if(pinned && found && Len(root-Col(stable,3))>camera.size+12.f)pinned=false;
        if(held && down && found){
            if(!located){startRoot=root;located=true;lastStep=now;}
            if(checkLanding){
                Vec3 run=root-landed;
                if(run.x*run.x+run.z*run.z<.0225f)return false;
                checkLanding=false;
            }
            Vec3 d=root-startRoot;
            float travel=d.x*d.x+d.z*d.z;
            if(travel>=camera.size*camera.size){
                pinned=false;startRoot=root;lastStep=now;stepCut=true;
                return true;
            }
        }
        if(held && now-lastPush>=.160 && (!settling || now-lastPush>=.480)){
            held=false;pinned=false;releaseCut=true;
            return true;
        }
        return zoomCut;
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
        float z=camera.z>0?camera.z*fade((arm-3.8f)/1.2f):std::max(camera.z,std::min(0.f,.75f-arm+pull));
        if(steep>0.f){
            float remaining=horizontal*horizontal+delta.y*delta.y-(delta.y+y)*(delta.y+y)-camera.x*camera.x;
            float goal=std::min(4.25f+camera.z,sqrtf(std::max(0.f,remaining)));
            z+=steep*std::max(0.f,goal-arm-z);
        }
        Vec3 right=Col(base,0);
        float side=behindActor?0.f:centered?-Dot(delta,right):camera.x;
        Vec3 shift=right*side+Vec3{0,y,0}+back*(z-pull);
        Vec3 eye=p+shift*weight;
        SetCol(base,3,eye,1.f);
    }
    void orbit(Mat4& base)const{
        if(!hasRoot || tilt==0.f)return;
        // Fixed user-selected elevation, never driven by character pitch.
        // Rotate the arm and the virtual rig together about torso height.
        Vec3 p=Col(base,3),u=Col(base,1),b=Col(base,2);
        Vec3 delta=p-(root+Vec3{0,1.40f,0});
        float z=Dot(delta,b),y=Dot(delta,u);
        // The user's close-up rig can be only 0.75 m behind the root. A
        // fade ending at 2.5 m made the selected tilt vanish at this range.
        // Keep the near plane behind the player, even on a steep close orbit.
        float fade=std::clamp((z-.25f)/.49f,0.f,1.f)*std::clamp((10.f-z)/2.f,0.f,1.f);
        float t=tilt*.01745329252f*fade;
        if(t<0 && z>0){
            float radius=hypotf(z,y);
            float floorAngle=asinf(std::clamp(-.55f/radius,-1.f,1.f));
            t=std::min(0.f,std::max(t,floorAngle-atan2f(y,z)));
        }
        Vec3 up=u*cosf(t)-b*sinf(t),back=b*cosf(t)+u*sinf(t);
        Vec3 shift=(up-u)*y+(back-b)*z;
        if(z>=.7499f)shift=shift+b*std::max(0.f,.75f-z-Dot(shift,b));
        SetCol(base,3,p+shift,1.f);
        SetCol(base,1,up,0.f);SetCol(base,2,back,0.f);
    }
    // Capture the horizontal centre ONCE at the cut. Both eyes still use
    // their own tracked pose, including height, tilt, roll and subsequent motion.
    Mat4 roomAnchor=Identity();
    void anchor(const Mat4& head) {
        const Vec3 up{0,1,0};
        Vec3 b=Col(head,2), p=Col(head,3);
        b.y=p.y=0;
        if(Len(b)<.12f) b=Cross(Col(head,0),up);
        if(!(Len(b)>.01f && std::isfinite(Len(b)) && std::isfinite(Len(p))))return;
        b=Norm(b);
        Mat4 room=Identity();
        SetCol(room,0,Cross(up,b),0);SetCol(room,2,b,0);SetCol(room,3,p,1);
        roomAnchor=RigidInverse(room);
    }
    void apply(Mat4& base,const Mat4* head=nullptr) {
        if(!active) return;

        double dt=frameTime-previousTime;
        settling=valid && dt>0 && Len(Col(base,3)-native)>.18*dt;
        turning=valid && dt>0 && Len(Col(base,2)-lastBack)>.05*dt;
        previousTime=frameTime;
        native=Col(base,3);
        lastBack=Col(base,2);
        // A release/interval moves the rig exactly once. A snap turn applies
        // only the heading delta since right-stick engagement. Tracked pose
        // and eye separation are composed downstream of this level rig.
        if(!hasRoot){
            if(rigValid)base=displayed;
            return;
        }
        if(!rigValid){
            rigBack=lastBack;
            Vec3 arm=native-root;
            rigArm={std::clamp(Dot(arm,Col(base,0)),-1.f,1.f),
                    std::clamp(arm.y,1.4f,2.6f),
                    std::clamp(Dot(arm,lastBack),3.8f,5.25f)};
            rigRoot=root;
            rigValid=true;
            refresh=true;
        }
        if(turnCut){
            float a=atan2f(lastBack.x,lastBack.z)-atan2f(turnFrom.x,turnFrom.z)
                    +atan2f(rigBack.x,rigBack.z);
            rigBack={sinf(a),0,cosf(a)};
        }
        // Actor facing is sampled with the root. Rotate both the arm and the
        // camera on a reset; don't chase changes to facing between cuts.
        Vec3 beforeHop=rigBack;
        if(head && stepCut && valid){
            Vec3 gaze=Col(Mul(displayed,*head),2);gaze.y=0;
            if(Len(gaze)>.12f)beforeHop=Norm(gaze);
        }
        if((refresh || recallCut || stepCut || releaseCut) && std::isfinite(actorYaw)){
            rigBack={-sinf(actorYaw),0,-cosf(actorYaw)};
            if(head)anchor(*head);
            behindActor=true;
        }
        offset=travel.sample(InterlockedCompareExchange(&walkview::stick,0,0),stepCut,
            !held || turnCut || refresh || recallCut || zoomCut || releaseCut,beforeHop,rigBack);
        if((turnCut || stepCut || releaseCut || zoomCut) && !guarded)rigRoot=root;
        if(refresh || turnCut || recallCut || stepCut || releaseCut || zoomCut){
            refresh=false;
            Vec3 up{0,1,0},right=Cross(up,rigBack);
            base=Identity();
            SetCol(base,0,right,0.f);SetCol(base,2,rigBack,0.f);
            SetCol(base,3,rigRoot+right*(behindActor?0.f:rigArm.x)+up*rigArm.y+rigBack*rigArm.z,1.f);
            Vec3 current=root;
            root=rigRoot;
            limitPullback(base);
            orbit(base);
            base=Mul(base,roomAnchor);
            root=current;
        }else base=displayed;
        if(repin){stable=base;pinned=true;repin=false;}
        displayed=base;
        valid=true;
    }
};
inline bool HoloBetweenEyes(unsigned left,unsigned right,unsigned cut,
                            unsigned long long newestEye,unsigned long long other){
    return cut!=0 && left!=right && (left==cut||right==cut) && newestEye>other;
}

// DD2 resolves the left stick relative to the original camera, not our pinned view.
namespace walkview {
inline volatile LONG angle=0,slot=-1;
inline LONG delta(Vec3 native,Vec3 shown,Vec3 level){
    if(shown.x*shown.x+shown.z*shown.z<.01f)shown=level;
    if(!(native.x*native.x+native.z*native.z>.0001f) ||
       !(shown.x*shown.x+shown.z*shown.z>.0001f))return 0;
    float yaw=atan2f(shown.x*native.z-shown.z*native.x,shown.x*native.x+shown.z*native.z);
    return std::isfinite(yaw)?lroundf(yaw*100000.f):0;
}
inline void rotate(short& x,short& y,LONG units){
    if(!units || (!x && !y))return;
    float a=units*.00001f,c=cosf(a),s=sinf(a);
    float u=x*c-y*s,v=x*s+y*c;
    float scale=32767.f/std::max(32767.f,std::max(fabsf(u),fabsf(v)));
    x=short(lroundf(u*scale));y=short(lroundf(v*scale));
}
struct Packet {
    DWORD raw=0,serial=0;short x=0,y=0;bool valid=false;
    DWORD update(DWORD input,short lx,short ly){
        if(!valid){serial=input;valid=true;}
        else if(raw!=input || lx!=x || ly!=y)++serial;
        raw=input;x=lx;y=ly;return serial;
    }
};
}
