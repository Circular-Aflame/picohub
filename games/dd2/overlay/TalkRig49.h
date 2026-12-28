#pragma once
#include "Hold.h"

// The world rig belongs to the player. A TalkCameraController may change the
// game's native view, but never takes ownership of this rig or either eye.
namespace talk49 {
inline volatile LONG lastPrompt=-2000;
inline void prompt(){InterlockedExchange(&lastPrompt,LONG(GetTickCount()));}
inline bool promptLive(){return GetTickCount()-DWORD(InterlockedCompareExchange(&lastPrompt,0,0))<360u;}

struct Intent {
    double deadline=-1;
    bool wasDown=false;
    bool sample(bool active, bool pressed, bool nearPrompt, double t){
        if(!active) deadline=-1;
        else if(pressed && !wasDown && nearPrompt)deadline=t+.66;
        wasDown=pressed;
        return active && t<deadline;
    }
};

struct Rig {
    enum Action { Play, Hold, Resume, Abandon, Suspend };
    Observation saved{};
    bool valid=false;
    unsigned missing=0;
    Vec3 anchor{};
    // Unrelated camera modes (including a real director cut) must never read
    // an old conversational pose. No unmanaged game pointers are retained.
    Action clear(){
        const bool had=valid;
        valid=false;missing=0;
        return had?Abandon:Play;
    }
    static bool finite(Vec3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
    static bool eligible(const Observation& ob){
        // The actor pointer can go away one tick before the talking flag.
        return ob.rigValid && ob.valid && (ob.hasRoot || ob.haveSample) &&
            finite(ob.hasRoot?ob.root:ob.sampleRoot) && finite(ob.rigRoot) && finite(Col(ob.displayed,3)) &&
            finite(Col(ob.displayed,2)) && Len(Col(ob.displayed,2))>.85f;
    }
    bool followOrigin(Vec3 current){
        if(!finite(current))return false;
        Vec3 d=current-anchor;
        if(Len(d)>2.75f){
            // DD2 can rebase the level by 128 m without teleporting the player.
            // Shift the saved pose by whole cells and validate the remainder.
            auto cell=[](float a){return fabsf(fabsf(a)-128.f)<2.5f?copysignf(128.f,a):0.f;};
            const Vec3 shift{cell(d.x),cell(d.y),cell(d.z)};
            if(Len(shift)<1.f || Len(d-shift)>2.75f)return false;
            saved.rigRoot=saved.rigRoot+shift;
            SetCol(saved.displayed,3,Col(saved.displayed,3)+shift,1.f);
            anchor=anchor+shift;
        }
        return Len(saved.rigRoot-current)<=std::max(3.f,saved.camera.size+2.75f);
    }
    Action update(Observation& ob, bool talk, bool world, bool submenu, bool reset,
                  bool known, Vec3 current, int controls){
        if(reset)return clear();
        if(submenu && valid)return Suspend;
        if(!world && !talk)return clear();
        if(talk && !valid){
            if(!eligible(ob))return Play;
            saved=ob;anchor=ob.hasRoot?ob.root:ob.sampleRoot;valid=true;missing=0;
        }
        if(!valid)return Play;
        if(known && !followOrigin(current))return clear();
        if(talk){missing=0;return Hold;}
        // Keep the last valid rig for a few missing player samples; never
        // inherit the native close-up if the controller releases the actor late.
        if(!known)return ++missing<=6?Hold:clear();
        Observation clean{};
        clean.active=clean.valid=clean.hasRoot=clean.rigValid=true;
        clean.root=current;clean.rigRoot=saved.rigRoot;clean.startRoot=current;
        clean.haveSample=true;clean.sampleRoot=current;
        clean.roomAnchor=saved.roomAnchor;
        clean.rigArm=saved.rigArm;clean.rigBack=saved.rigBack;
        clean.behindActor=saved.behindActor;clean.displayed=saved.displayed;
        clean.camera=saved.camera;clean.tilt=saved.tilt;clean.centered=saved.centered;
        // Discard old releases. A continuously held recall is not a new press.
        clean.recallDown=(controls&8)!=0;
        ob=clean;
        valid=false;missing=0;
        return Resume;
    }
};
}
