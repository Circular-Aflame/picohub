#pragma once
#include <cstdint>

namespace depthid {
struct Stamp {
    uint64_t pass=0;
    uint32_t epoch=0;
    uint32_t generation=0;
    bool valid() const { return pass && epoch && generation; }
    bool same(const Stamp& b) const {
        return valid() && b.valid() && pass==b.pass && epoch==b.epoch && generation==b.generation;
    }
};
struct Item {
    Stamp stamp{};
    uintptr_t resource=0;  // depth source or actual swap-chain buffer
    uintptr_t capture=0;   // destination of the depth copy
    bool valid() const { return resource && stamp.valid(); }
    bool same(const Item& b) const {
        return valid() && b.valid() && resource==b.resource && capture==b.capture && stamp.same(b.stamp);
    }
};
struct Events {
    Item depth{}, color{};
    bool ambiguous=false;
    void add(const Item& item,bool isDepth) {
        if(!item.valid()){ambiguous=true;return;}
        if(isDepth && color.valid())ambiguous=true;
        auto& slot=isDepth?depth:color;
        if(slot.valid() && !slot.same(item))ambiguous=true;
        slot=item;
        if(depth.valid() && color.valid() && !depth.stamp.same(color.stamp))ambiguous=true;
    }
    void append(const Events& list) {
        ambiguous|=list.ambiguous;
        if(list.depth.valid())add(list.depth,true);
        if(list.color.valid())add(list.color,false);
    }
    bool matches(Stamp expected,uintptr_t source,uintptr_t back,uintptr_t capture) const {
        return !ambiguous && depth.valid() && color.valid() &&
            depth.stamp.same(expected) && color.stamp.same(expected) &&
            depth.resource==source && color.resource==back && depth.capture==capture;
    }
};
struct QueueWindow {
    Events active{}, sealed{};
    uint64_t depthWrites=0, sealedWrites=0;
    uint64_t lastAccepted=0;
    uint32_t generation=1, sealedGeneration=0;
    void submit(const Events& events,bool gameQueue){
        if(events.depth.valid())++depthWrites;
        if(gameQueue)active.append(events);
        else if(events.depth.valid() || events.ambiguous)active.ambiguous=true;
    }
    void seal(){
        sealed=active;active={};sealedWrites=depthWrites;sealedGeneration=generation;
    }
    void reset(){
        ++generation;if(!generation)++generation;
        active={};sealed={};sealedGeneration=0;
    }
    bool accept(uint64_t pass,uint32_t epoch,uintptr_t source,uintptr_t back,uintptr_t cap){
        const Stamp expected{pass,epoch,generation};
        if(sealedGeneration!=generation || sealedWrites!=depthWrites || pass<=lastAccepted ||
           !sealed.matches(expected,source,back,cap))return false;
        lastAccepted=pass;sealed={};return true;
    }
};
}
