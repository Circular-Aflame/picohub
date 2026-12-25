#pragma once
#include <windows.h>
#include <xinput.h>
#include <algorithm>
#include <cmath>

namespace picopad {
struct Sample {
    float x=0,y=0,trigger=0,grip=0;
    bool a=false,b=false,click=false,active=false;
};

inline SHORT Axis(float v) {
    if(!std::isfinite(v))return 0;
    return SHORT(std::lround(std::clamp(v,-1.f,1.f)*32767.f));
}
inline BYTE Trigger(float v) {
    if(!std::isfinite(v))return 0;
    return BYTE(std::lround(std::clamp(v,0.f,1.f)*255.f));
}
struct Mapper {
    bool shifted=false,neutralNeeded=true,triggerNeutral=true,armed=false;
    bool prevA=false,prevB=false,prevClick=false;
    bool editorMode=false,clickUsed=false;
    WORD aMap=0,bMap=0,clickMap=0;
    XINPUT_GAMEPAD map(const Sample& s,bool editing=false) {
        XINPUT_GAMEPAD g{};
        if(!s.active){*this={};return g;}
        if(editorMode!=editing){*this={};editorMode=editing;}
        if(!armed){
            if(s.a||s.b||s.click||s.grip>.35f||s.trigger>.15f||std::hypot(s.x,s.y)>.22f)return g;
            armed=true;
        }
        const bool next=shifted?s.grip>.35f:s.grip>.55f;
        if(next!=shifted){shifted=next;neutralNeeded=true;triggerNeutral=true;}
        if(std::isfinite(s.x) && std::isfinite(s.y) && std::hypot(s.x,s.y)<.22f)neutralNeeded=false;
        if(!neutralNeeded && !(editing && s.click)){
            if(shifted){g.sThumbRX=Axis(s.x);g.sThumbRY=Axis(s.y);}
            else {g.sThumbLX=Axis(s.x);g.sThumbLY=Axis(s.y);}
        }
        if(s.click&&!prevClick){
            clickUsed=editing && shifted;
            clickMap=editing?(shifted?XINPUT_GAMEPAD_LEFT_THUMB:0):
                (shifted?(XINPUT_GAMEPAD_LEFT_THUMB|XINPUT_GAMEPAD_RIGHT_THUMB):XINPUT_GAMEPAD_START);
        }
        if(s.a&&!prevA){
            aMap=editing && s.click && !shifted?XINPUT_GAMEPAD_BACK:(shifted?XINPUT_GAMEPAD_X:XINPUT_GAMEPAD_A);
            if(editing && s.click)clickUsed=true;
        }
        if(s.b&&!prevB){
            bMap=editing && s.click && !shifted?(XINPUT_GAMEPAD_BACK|XINPUT_GAMEPAD_Y):(shifted?XINPUT_GAMEPAD_Y:XINPUT_GAMEPAD_B);
            if(editing && s.click)clickUsed=true;
        }
        if(editing && s.click && !clickMap && !s.a && !s.b && !neutralNeeded){
            if(std::abs(s.x)>.55f && std::abs(s.x)>=std::abs(s.y)){
                g.wButtons|=s.x<0?XINPUT_GAMEPAD_DPAD_LEFT:XINPUT_GAMEPAD_DPAD_RIGHT;
                clickUsed=true;
            }else if(std::abs(s.y)>.55f){
                g.wButtons|=s.y>0?XINPUT_GAMEPAD_LEFT_SHOULDER:XINPUT_GAMEPAD_RIGHT_SHOULDER;
                clickUsed=true;
            }
        }
        if(editing && s.click && !shifted && !s.a && !s.b && !triggerNeutral &&
            s.trigger>.8f && std::hypot(s.x,s.y)<.22f){
            clickUsed=true; // consume old mode chord without opening the exit prompt
        }
        if(editing && !s.click && prevClick){
            if(!clickUsed)g.wButtons|=XINPUT_GAMEPAD_START;
            neutralNeeded=true;
            g.sThumbLX=g.sThumbLY=g.sThumbRX=g.sThumbRY=0;
        }
        if(s.a)g.wButtons|=aMap;
        if(s.b)g.wButtons|=bMap;
        if(s.click)g.wButtons|=clickMap;
        prevA=s.a;prevB=s.b;prevClick=s.click;
        if(s.trigger<.15f)triggerNeutral=false;
        if(!triggerNeutral && !(editing && s.click)){if(shifted)g.bLeftTrigger=Trigger(s.trigger);else g.bRightTrigger=Trigger(s.trigger);}
        return g;
    }
};
void Publish(const Sample&);
bool Available();
}
