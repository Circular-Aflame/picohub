#pragma once
#include <cstdint>
// Only tolerate the exact first incomplete right pass after a scene discontinuity.
// The invalid pair never becomes eligible. Require a clean pair to rearm.
struct CutRetry {
    bool waiting=false;
    bool hold(bool mapped,int eye,unsigned tags,bool constants,bool options,
              bool adjacent,bool sameEpoch,bool leftEvaluated,bool leftExposure,bool rightExposure){
        if(waiting || !mapped || eye!=1 || tags!=15 || constants || options ||
           !adjacent || !sameEpoch || leftEvaluated || leftExposure || !rightExposure)return false;
        waiting=true;
        return true;
    }
};
