#pragma once
#include "Layout.h"
namespace layout {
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
    WORD prev=0;
    Editor(){publish(s);}
    void finish(){
        InterlockedExchange(&capture,0);
        s={saved,-1,false};publish(s);drain=true;chord=false;
    }
    bool poll(bool eligible,bool connected,DWORD slot,const XINPUT_GAMEPAD& g,ULONGLONG now){
        const WORD both=XINPUT_GAMEPAD_LEFT_THUMB|XINPUT_GAMEPAD_RIGHT_THUMB;
        WORD w=g.wButtons,pressed=w & ~prev;prev=w;
        float lx=axis(g.sThumbLX),ly=axis(g.sThumbLY),rx=axis(g.sThumbRX),ry=axis(g.sThumbRY);
        bool neutral=!lx && !ly && !rx && !ry && g.bLeftTrigger<32 && g.bRightTrigger<32;
        bool allowed=eligible && connected && InterlockedCompareExchange(&ready,0,0);
        if(s.selected>=0 && (!allowed || owner!=slot || now-idle>90000))finish();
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
            if(slot!=owner || now-start<65 || now-start>=480)return false;
            InterlockedExchange(&blocked,(LONG)slot);
            s={saved,Camera,false};tick=idle=now;center=false;
            InterlockedIncrement(&serial);publish(s);return true;
        }
        float dt=std::min(.035f,(float)(now-tick)*.001f);tick=now;
        if(!center){center=!w && neutral;return true;}
        if(pressed || !neutral)idle=now;
        if(pressed&XINPUT_GAMEPAD_B){finish();return true;}
        if(pressed&XINPUT_GAMEPAD_A){
            if(save(s.values)){saved=s.values;finish();}
            else{s.error=true;publish(s);}
            return true;
        }
        if(pressed&(XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_LEFT))s.selected=(s.selected+Count-1)%Count;
        else if(pressed&(XINPUT_GAMEPAD_DPAD_DOWN|XINPUT_GAMEPAD_DPAD_RIGHT))s.selected=(s.selected+1)%Count;
        else if(pressed&XINPUT_GAMEPAD_Y)InterlockedExchange(&capture,1);
        auto& r=s.values.row[s.selected];
        if(pressed&XINPUT_GAMEPAD_X)r=Profile{}.row[s.selected];
        else if(pressed&(XINPUT_GAMEPAD_Y|15)){center=false;}
        else{
            bool cam=s.selected==Camera;
            r.x+=lx*dt*(cam?.70f:.50f); r.y+=ly*dt*(cam?.70f:.65f);
            r.z-=ry*dt*1.2f; r.size+=rx*dt*(cam?2.f:.40f);
        }
        bound(r,s.selected);publish(s);return true;
    }
};
}
