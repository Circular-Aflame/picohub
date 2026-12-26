#pragma once
#include <windows.h>
#include <cstdint>
#include <cmath>
#include <algorithm>

// State is published once per real simulation tick, not by independent
// GUI jobs. No managed pointers or controller samples survive a draw.
namespace ui48 {
enum class Scene : unsigned { World, Talk, Menu, Director };
struct Context {
    uint32_t frame;
    Scene scene;
    bool menu() const {return scene==Scene::Menu;}
    bool talk() const {return scene==Scene::Talk;}
};
inline LONG publishToken(uint32_t tick,Scene scene){
    return (LONG)((tick<<2)|static_cast<unsigned>(scene));
}
inline Context decode(LONG token){
    return {uint32_t(token)>>2,Scene(uint32_t(token)&3)};
}
inline volatile LONG current=0;
inline Context snapshot(){return decode(InterlockedCompareExchange(&current,0,0));}
inline bool talking(){return snapshot().talk();}
inline void publish(bool menu,bool talk,bool director){
    auto prior=snapshot();
    auto scene=menu?Scene::Menu:talk?Scene::Talk:director?Scene::Director:Scene::World;
    InterlockedExchange(&current,publishToken(prior.frame+1,scene));
}
// The native cursor interpolates from an unrelated panel on its first
// draw, and a newly created interaction panel may not have a pivot yet.
// Admit the next pair for BOTH eyes. Neither draw order nor elapsed wall
// time can publish one eye of the transition by itself.
struct Entrance {
    uint32_t first=0,last=0;
    Scene scene=Scene::Menu;
    bool initialized=false;
    bool pending(Context st) {
        const unsigned dt=(st.frame-last)&0x3fffffffu;
        if(!initialized || st.scene!=scene || dt>6){
            first=st.frame;
            initialized=true;
        }
        last=st.frame;
        scene=st.scene;
        return st.frame==first;
    }
};
inline SRWLOCK entranceLock=SRWLOCK_INIT;
inline Entrance entries[2]{};
inline bool firstDraw(bool cursor){
    AcquireSRWLockExclusive(&entranceLock);
    const bool wait=entries[cursor?1:0].pending(snapshot());
    ReleaseSRWLockExclusive(&entranceLock);
    return wait;
}
inline float cursorY(float y,float scale,bool talk){return talk?y:y/scale;}
// Do not discard the preview of the selected control. In a conversation,
// reserve the reading area for live text and keep the other samples off it.
inline bool preview(bool talk,int item,int selected,int dialogue,int interact){
    return !talk || item==selected || (item!=dialogue && item!=interact);
}
}