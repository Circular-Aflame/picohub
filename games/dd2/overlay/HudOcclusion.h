#pragma once
#include "vrmath.h"
#include <algorithm>

namespace hudDepth {
constexpr float DialogueLimit=2.25f;

// A small depth bias keeps the ring visible when the target joint is inside
// the model. Moving along the projection ray preserves the eye's pixel.
inline Vec3 LockCenter(Vec3 anchor,Vec3 eye,float forward){
    const Vec3 ray=anchor-eye;
    const float depth=ray.z*forward;
    if(!(depth>.35f))return anchor;
    return eye+ray*(1.f-std::min(.16f,.04f*depth)/depth);
}
}
