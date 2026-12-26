#pragma once
#include <windows.h>
#include <xinput.h>
namespace space44 {
// A connected, inactive virtual controller must not permanently own camera
// controls. Never remap Windows slots and never hand an active dialog to a
// different player. Scan missing hardware rarely, known alternatives at 40 Hz.
struct PadSlot {
    ULONGLONG retry[4]{},idleSince=0;
    bool neutral[4]{};
    static bool moved(const XINPUT_GAMEPAD& g,int limit,int trig){
        return g.wButtons || g.bLeftTrigger>=trig || g.bRightTrigger>=trig ||
            g.sThumbLX>limit || g.sThumbLX<-limit || g.sThumbLY>limit || g.sThumbLY<-limit ||
            g.sThumbRX>limit || g.sThumbRX<-limit || g.sThumbRY>limit || g.sThumbRY<-limit;
    }
    template<class Read>bool choose(ULONGLONG now,bool protectedView,DWORD& slot,XINPUT_STATE& pad,Read read){
        if(protectedView || moved(pad.Gamepad,11000,36)){
            idleSince=0;return false;
        }
        if(!idleSince)idleSince=now;
        for(DWORD n=0;n<4;++n){
            if(n==slot || now<retry[n])continue;
            XINPUT_STATE alt{};
            if(read(n,&alt)!=ERROR_SUCCESS){
                neutral[n]=false;retry[n]=now+1000;continue;
            }
            retry[n]=now+25;
            if(!moved(alt.Gamepad,11000,36)){neutral[n]=true;continue;}
            if(!neutral[n] || !moved(alt.Gamepad,19000,110))continue;
            neutral[n]=false;
            if(now-idleSince<240)continue;
            neutral[slot]=false;
            slot=n;pad=alt;idleSince=0;return true;
        }
        return false;
    }
};
}
