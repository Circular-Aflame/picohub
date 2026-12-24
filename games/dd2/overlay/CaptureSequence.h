#pragma once
#include <windows.h>

namespace captureSequence {
constexpr LONG Count=6;
constexpr ULONGLONG Interval=200,Timeout=10000;
inline volatile LONG request=0, remaining=0;

struct Burst {
    ULONGLONG started=0,next=0,lastLeft=0,lastRight=0;
    LONG captured=0;
    bool active=false;
    bool begin(ULONGLONG now){
        if(active)return false;
        started=next=now;lastLeft=lastRight=0;captured=0;active=true;
        InterlockedExchange(&remaining,Count);
        return true;
    }
    bool due(ULONGLONG now,ULONGLONG left,ULONGLONG right,bool available) const{
        return active && now>=next && now-started<Timeout && available &&
               left!=0 && right!=0 && left!=lastLeft && right!=lastRight;
    }
    bool record(ULONGLONG now,ULONGLONG left,ULONGLONG right){
        if(!active)return false;
        lastLeft=left;lastRight=right;next=now+Interval;++captured;
        InterlockedExchange(&remaining,Count-captured);
        if(captured==Count)active=false;
        return !active;
    }
    bool expire(ULONGLONG now){
        if(!active || now-started<Timeout)return false;
        active=false;InterlockedExchange(&remaining,0);return true;
    }
};
}
