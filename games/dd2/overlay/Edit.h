#pragma once
#include "Layout.h"
#include "CaptureSequence.h"
#include "HudOcclusion.h"
namespace layout {
// One distance step per vertical gesture. A horizontal gesture keeps
// ownership until neutral so a diagonal turn can't also move the camera.
struct ZoomStick {
    int gesture=0; bool recall=false;
    bool neutral=false;
    int sample(bool enabled,int x,int y,bool walking=false){
        if(!enabled){recall=false;gesture=0;neutral=false;return 0;}
        if(abs(x)<5500 && abs(y)<5500){
            int click=!recall && abs(gesture)==1?gesture:0;recall=false;
            gesture=0;neutral=true;return click;
        }
        if(neutral && !gesture){
            if(abs(x)>8500 && abs(x)*3>=abs(y)*2)gesture=2;
            else if(abs(y)>=16500 && abs(y)*2>abs(x)*3){gesture=y>0?-1:1;recall=walking;}
        }
        return 0;
    }
    static bool mask(int x,int y){return abs(y)*2>abs(x)*3;}
    // A diagonal sweep may cross the vertical sector without passing
    // through neutral. Keep a single turn pending for that whole gesture.
    bool ownsTurn() const{return gesture==2;}
};
inline volatile LONG zoomSlot=-1, zoomHeld=0;
inline float axis(int value){
    int m=value<0?-value:value;
    if(m<8500)return 0.f;
    float t=(m-8500)/24268.f;
    return value<0?-t*t:t*t;
}
struct Editor {
    Profile saved=load();
    State s{saved,-1,false};
    bool chord=false,drain=false,center=false;
    ULONGLONG start=0,tick=0,idle=0;
    DWORD owner=0;
    bool introduced=false;
    ULONGLONG available=0,requested=0;
    ULONGLONG confirmAt=0,heldAt=0,lastSample=0;
    bool exitArmed=false;
    bool (*requestExit)()=nullptr;
    WORD prev=0,pendingButton=0;
    Editor(){publish(s);}
    void stepZoom(int click){
        if(!click || s.selected>=0 || drain)return;
        auto& r=saved.row[Camera];
        float before=r.z;
        r.z+=click*.45f;bound(r,Camera);
        s.values=saved;publish(s);
        tell(before==r.z?Hint::Limit:click>0?Hint::Far:Hint::Near,1500);
    }
    void finish(){
        InterlockedExchange(&capture,0);
        pendingButton=0;
        s={saved,-1,false};publish(s);drain=true;chord=false;
    }
    bool poll(bool eligible,bool connected,DWORD slot,const XINPUT_GAMEPAD& g,ULONGLONG now){
        const WORD both=XINPUT_GAMEPAD_LEFT_THUMB|XINPUT_GAMEPAD_RIGHT_THUMB;
        WORD w=g.wButtons,pressed=w & ~prev;prev=w;
        float lx=axis(g.sThumbLX),ly=axis(g.sThumbLY),rx=axis(g.sThumbRX),ry=axis(g.sThumbRY);
        bool neutral=!lx && !ly && !rx && !ry && g.bLeftTrigger<32 && g.bRightTrigger<32;
        bool allowed=eligible && connected;
        if(!allowed)available=0;
        else if(!introduced && s.selected<0){
            if(!available)available=now;
            if(now-available>2000 && neutral && !w){
                introduced=true;tell(Hint::Welcome,5600);
            }
        }
        if(requested && !InterlockedCompareExchange(&capture,0,0))requested=0;
        if(requested && now-requested>3500 && InterlockedExchange(&capture,0)){
            requested=0;tell(Hint::PhotoFailed,3000);
        }
        if(s.selected>=0 && (!allowed || owner!=slot || now-idle>90000)){
            tell(now-idle>90000?Hint::TimedOut:Hint::Cancel);finish();
        }
        if(drain){
            if(!connected || owner!=slot || (!w && neutral)){
                InterlockedExchange(&blocked,-1);drain=false;
            }
            return true;
        }
        if(s.selected<0){
            if(!allowed || (w & ~both) || g.bLeftTrigger>32 || g.bRightTrigger>32 ||
               abs(g.sThumbLX)>15000 || abs(g.sThumbLY)>15000 ||
               abs(g.sThumbRX)>15000 || abs(g.sThumbRY)>15000){chord=false;return false;}
            if(w==both){
                if(!chord){start=now;owner=slot;chord=true;}
                return false; // existing 500 ms hold still opens DD2VR
            }
            if(!chord)return false;
            chord=false;
            if(slot!=owner || now-start<65 || now-start>=480){
                if(slot==owner && now-start<500)tell(Hint::Welcome,3400);
                return false;
            }
            introduced=true;tell(Hint::None);
            InterlockedExchange(&blocked,(LONG)slot);
            s={saved,Camera,false};tick=idle=now;center=false;
            InterlockedIncrement(&serial);publish(s);return true;
        }
        float dt=std::min(.035f,(float)(now-tick)*.001f);tick=now;
        if(s.confirmExit){
            if(!neutral || (w&~XINPUT_GAMEPAD_A) || now-lastSample>180){
                heldAt=0;exitArmed=false;
            }
            lastSample=now;
            if((pressed&XINPUT_GAMEPAD_B) || now-confirmAt>=12000){
                s.confirmExit=false;s.holdPct=0;center=false;publish(s);return true;
            }
            // Require complete release before a fresh, uninterrupted hold.
            if(!w && neutral){exitArmed=true;heldAt=0;}
            if(exitArmed && w==XINPUT_GAMEPAD_A && neutral){
                if(!heldAt && (pressed&XINPUT_GAMEPAD_A))heldAt=now;
                if(heldAt && now-heldAt>=1200){
                    bool sent=requestExit && requestExit();
                    if(sent){finish();tell(Hint::Closing,4000);}
                    else{s.confirmExit=false;s.holdPct=0;center=false;publish(s);tell(Hint::ExitFailed,4000);}
                    return true;
                }
            }
            int progress=heldAt?int((now-heldAt)/12):0;
            if(s.holdPct!=progress){s.holdPct=progress;publish(s);}
            return true;
        }
        if(!center){
            center=!w && neutral;
            if(!center && (!neutral || now-idle>500))tell(Hint::Release,450);
            return true;
        }
        if(pressed || !neutral)idle=now;
        if(w==XINPUT_GAMEPAD_RIGHT_THUMB && (pressed&w) && neutral){
            return true;
        }
        // View and Y are also standalone commands. Commit those on release
        // so a staggered two-button press can never change picture quality
        // or steal the first exposure from a requested burst.
        const WORD sequenceKeys=XINPUT_GAMEPAD_BACK|XINPUT_GAMEPAD_Y;
        if(w==sequenceKeys && (pressed&sequenceKeys) && neutral){
            pendingButton=0;
            InterlockedExchange(&captureSequence::request,1);
            tell(Hint::Waiting,6500);
            center=false;
            return true;
        }
        if(pendingButton){
            if(w==pendingButton && neutral)return true;
            if(!w && neutral)w=pressed=pendingButton;
            pendingButton=0;
        }else if(neutral && (w==XINPUT_GAMEPAD_BACK || w==XINPUT_GAMEPAD_Y) && (pressed&w)){
            pendingButton=w;
            return true;
        }
        if(pressed&XINPUT_GAMEPAD_START){
            if(w==XINPUT_GAMEPAD_START && neutral){
                if(!InterlockedCompareExchange(&ready,0,0)){
                    tell(Hint::ExitFailed,3000);
                    return true;
                }
                s.confirmExit=true;s.holdPct=0;exitArmed=false;heldAt=0;
                confirmAt=lastSample=now;tell(Hint::None);publish(s);
            }
            return true;
        }
        if(pressed&XINPUT_GAMEPAD_BACK){
            if(w==XINPUT_GAMEPAD_BACK && neutral){
                s.values.clear=(s.values.clear+1)%3;publish(s);tell(Hint::Picture,2200);
            }
            return true;
        }
        if(pressed&XINPUT_GAMEPAD_B){finish();tell(Hint::Cancel);return true;}
        if(pressed&XINPUT_GAMEPAD_A){
            if(save(s.values)){saved=s.values;finish();tell(Hint::Saved);}
            else{s.error=true;publish(s);}
            return true;
        }
        if(pressed&(XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_LEFT))s.selected=(s.selected+Count-1)%Count;
        else if(pressed&(XINPUT_GAMEPAD_DPAD_DOWN|XINPUT_GAMEPAD_DPAD_RIGHT))s.selected=(s.selected+1)%Count;
        else if(pressed&XINPUT_GAMEPAD_Y){
            requested=now;tell(Hint::Waiting,3600);InterlockedExchange(&capture,1);
        }
        if(pressed&15)tell(Hint::None);
        auto& r=s.values.row[s.selected];
        if(pressed&XINPUT_GAMEPAD_X){
            r=Profile{}.row[s.selected];
            if(s.selected==Camera){s.values.tilt=0;s.values.centered=false;s.values.cinema=0;}
            tell(Hint::Reset);
        }
        else if(s.selected==Camera && (pressed&XINPUT_GAMEPAD_LEFT_THUMB)){
            s.values.centered=!s.values.centered;
            tell(s.values.centered?Hint::Centered:Hint::Shoulder);
            center=false;
        }
        else if(s.selected==Camera && (pressed&(XINPUT_GAMEPAD_LEFT_SHOULDER|XINPUT_GAMEPAD_RIGHT_SHOULDER))){
            float previous=s.values.tilt;
            s.values.tilt=std::clamp(previous+((pressed&XINPUT_GAMEPAD_RIGHT_SHOULDER)?1.f:-1.f),-12.f,15.f);
            tell(previous==s.values.tilt?Hint::Limit:Hint::Tilt,1500);
        }
        else if((pressed&XINPUT_GAMEPAD_RIGHT_SHOULDER) && s.selected!=Camera && !plate(s.selected)){
            auto cur=getRoom();
            auto displayed=presented(s.selected,r);
            bool ok=cur.valid && cur.generation==InterlockedCompareExchange(&serial,0,0) &&
               GetTickCount64()-cur.time<300 && focus(displayed,cur);
            if(ok){r.x=displayed.x;r.y=displayed.y;}
            tell(ok?Hint::Located:Hint::NoPose);
            center=false;
        }
        else if(pressed&(XINPUT_GAMEPAD_Y|15)){center=!g.wButtons && neutral;}
        else{
            bool cam=s.selected==Camera;
            if(cam && !w && !lx && !ly && !rx && !ry){
                int push=int(g.bRightTrigger)-int(g.bLeftTrigger);
                if(abs(push)>36) s.values.cinema=std::clamp(s.values.distance(screenDefault())+dt*2.f*push/255.f,1.f,10.f);
            }
            if(cam && lx!=0.f)s.values.centered=false;
            r.x+=lx*dt*(cam?.70f:plate(s.selected)?.5f:1.2f); r.y+=ly*dt*(cam?.70f:.65f);
            if(nearHud(s.selected) && ry)r=presented(s.selected,r);
            r.z-=ry*dt*1.2f; r.size+=rx*dt*(cam?4.f:.5f);
            if(nearHud(s.selected) && ry)r=presented(s.selected,r);
        }
        bound(r,s.selected);publish(s);return true;
    }
};
}
