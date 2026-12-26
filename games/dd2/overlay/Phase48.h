#pragma once
#include <windows.h>
#include <cstdint>
#include "UiTick48.h"
#include "Layout.h"
namespace ui48 {
// Only bypass the VR camera hooks during the game's own UpdateBehavior,
// *between* completed render passes. No control of NPC processing or orders.
struct ProcessPhase {
    volatile LONG level=0, nativeViews=0,nativeProjs=0;
    void enter(){InterlockedIncrement(&level);}
    void leave(){InterlockedDecrement(&level);}
    bool gameplay(bool gap,bool stereo,bool gui,bool shadow,bool projection){
        if(!gap || !stereo || gui || shadow || InterlockedCompareExchange(&level,0,0)<=0)return false;
        InterlockedIncrement(projection?&nativeProjs:&nativeViews);
        return true;
    }
};
inline ProcessPhase phase{};
struct Mark {
    uint32_t at=0;
    Scene scene=Scene::Menu;
    layout::Widget last{};
    bool valid=false;
    bool sample(Context state,bool measured,layout::Widget& w){
        if(state.menu() || scene!=state.scene)valid=false;
        if(measured && !state.menu()){
            at=state.frame;scene=state.scene;last=w;valid=true;
            return false;
        }
        if(valid && state.frame>=at && state.frame-at<=2){
            w=last;
            return true;
        }
        valid=false;
        return false;
    }
};
// Scalar values only. The left and right projected pivots are not identical.
inline Mark marks[2][3]{};
inline SRWLOCK markLock=SRWLOCK_INIT;
inline bool reuse(int eye,int slot,bool measured,layout::Widget& w){
    if(unsigned(eye)>1 || unsigned(slot)>2)return false;
    AcquireSRWLockExclusive(&markLock);
    bool used=marks[eye][slot].sample(snapshot(),measured,w);
    ReleaseSRWLockExclusive(&markLock);
    return used;
}
}