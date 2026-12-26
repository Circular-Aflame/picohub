#pragma once
#include <cstdint>
// Called under the stereo metadata lock. Only a very specific transition
// pattern is recoverable. Do not reuse a good eye or invent an evaluation.
struct PairGuard49 {
    unsigned epoch=0;
    uint64_t first=0;
    unsigned drops=0;
    bool synced=false;
    uint64_t poisoned=0;
    void observe(unsigned current,uint64_t left){
        if(!first || epoch!=current){
            first=left; epoch=current; drops=0; synced=false; poisoned=0;
        }
    }
    bool retry(uint64_t seq,bool viewport,bool adjacent,bool same,unsigned tags,bool leftConstants,
               bool leftEvaluated,bool leftExp,bool rightExp,bool rightConstants,bool rightOptions) const{
        return !synced && drops<3 && first && seq>first && seq-first<=5 && ((seq-first)&1) &&
               viewport && adjacent && same && tags==15 && leftConstants && !leftEvaluated &&
               !leftExp && rightExp && rightConstants && !rightOptions;
    }
    void block(uint64_t right){if(poisoned!=right)++drops;poisoned=right;}
    void accepted(){synced=true;}
};