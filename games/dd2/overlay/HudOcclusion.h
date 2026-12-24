#pragma once
#include "vrmath.h"
#include <algorithm>

namespace hudDepth {
constexpr float DialogueLimit=2.25f;

// Evaluate in the shared centre view. Include a margin for the two eye positions
// and the currently animated silhouette of a third-person character.
inline bool BehindAvatar(Vec3 foot,Vec3 head,Vec3 label,float labelWidth,float labelHeight,float forward){
    const float dz=label.z*forward, fz=foot.z*forward, hz=head.z*forward;
    const float nearDepth=std::min(fz,hz), farDepth=std::max(fz,hz);
    if(nearDepth<0.35f || dz<=farDepth+0.10f)return false;
    const float playerWidth=0.46f/nearDepth, playerHeight=0.14f/nearDepth;
    const float labelHalfX=labelWidth/dz, labelHalfY=labelHeight/dz;
    const float lx=label.x/dz, ly=label.y/dz;
    const float fx=foot.x/fz, hx=head.x/hz, fy=foot.y/fz, hy=head.y/hz;
    return lx+labelHalfX>=std::min(fx,hx)-playerWidth &&
           lx-labelHalfX<=std::max(fx,hx)+playerWidth &&
           ly+labelHalfY>=std::min(fy,hy)-playerHeight &&
           ly-labelHalfY<=std::max(fy,hy)+playerHeight;
}
}
