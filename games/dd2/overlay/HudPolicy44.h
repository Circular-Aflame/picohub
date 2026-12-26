#pragma once
#include "Layout.h"

// Rules for screen-space DD2 GUI views only. Physical meshes, textures,
// fades, flat screens and movies are filtered before world placement.
namespace hud44 {
constexpr int Shared=-1, Visor=-2, Boss=-3;
inline int actor(const std::string& n){
    if(n=="ui022601")return layout::Pawn;
    if(n=="ui020601")return layout::Enemy;
    if(n=="ui020801" || n=="ui020802" || n=="ui020806")return layout::TargetRing;
    return Shared;
}
inline bool selection(const std::string& n){
    // Picker, generic selection cursor, answer list and death/reload menu.
    return n=="ui011601" || n=="ui01310301" || n=="ui021601" || n=="ui023401";
}
inline int route(const std::string& n,bool paused){
    if(n=="ui021101")return layout::Dialogue; // subtitle only, also in a live cut
    if(paused || selection(n))return Shared;
    const int target=actor(n);
    if(target!=Shared)return target;
    if(n=="ui020301")return layout::Map;
    if(n=="ui010201")return layout::Skills;
    if(n=="ui020401")return layout::Orders;
    if(n=="ui022901")return layout::Dialogue;
    if(n=="ui021301" || n=="ui020701")return layout::Interact;
    if(layout::statusHud(n))return layout::Other;
    if(n=="ui020501")return Boss;
    if(n=="ui012301" || n.rfind("ui02",0)==0)return Visor;
    return Shared;
}
inline bool omit(const std::string& n,bool vr,bool safe,unsigned version,bool director){
    // A dialogue choice can set the menu hint during a live stereo draw.
    // Do not make a 16:9 mask reappear in one eye on that transition.
    return vr && !safe && version==83 &&
        (n=="ui022401" || (n=="ui012203" && director));
}
}
