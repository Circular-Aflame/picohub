#pragma once
#include "vrmath.h"
namespace cinema {
enum Kind { Normal, Director, Video, Menu, Talk, Fallback };
struct Signals {
    bool known=false, cut=false, movie=false, cutMenu=false, menu=false, talk=false;
};
inline Kind classify(Signals s,bool enabled,bool picker,bool paused){
    if(picker || s.cutMenu || (s.menu && (s.cut || paused)))return Menu;
    if(s.movie)return Video;
    if(s.talk)return paused?Menu:Talk;
    if(s.cut)return enabled && s.known?Director:Fallback;
    return paused?Menu:Normal;
}
inline bool forceScreen(Kind k){return k==Menu || k==Video || k==Fallback;}
inline const char* label(Kind k){
    static const char* names[]={"world","director","video","menu","talk","fallback"};
    return names[k];
}
// Camera transform sampled once per game tick, never once per eye.
struct Sequence {
    Kind last=Normal;void* camera=nullptr;bool tracked=false;
    Vec3 position{},back{};
    bool update(Kind k,void* cam,bool valid,Vec3 pos,Vec3 axis){
        bool change=(k!=last && (k==Director || last==Director || forceScreen(k)!=forceScreen(last)));
        if(k==Director && last==Director){
            change|=cam!=camera || valid!=tracked;
            if(valid && tracked)change|=Len(pos-position)>1.5f || Dot(axis,back)<.70710678f;
        }
        last=k;camera=cam;tracked=valid;position=pos;back=axis;
        return change;
    }
};
inline Vec3 relativeEye(Vec3 eye, Vec3 midpoint,bool director){
    return director?eye-midpoint:eye;
}
}
