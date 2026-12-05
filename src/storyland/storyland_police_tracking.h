#pragma once

#include "src/leeds/leeds_native_world.h"
#include <cmath>
#include <cstdint>
#include <limits>

enum class StorylandPoliceTargetKind : uint8_t { None, Player, Ambient, Mission };

struct StorylandPoliceTargetMemory {
    StorylandPoliceTargetKind kind=StorylandPoliceTargetKind::None;
    uint64_t identity=0;
    int32_t handle=-1;
    StorylandNativePoint position{};
    float observedAt=0;
    bool valid=false;

    bool select(StorylandPoliceTargetKind nextKind,uint64_t nextIdentity,int32_t nextHandle=-1) {
        if(kind==nextKind&&identity==nextIdentity&&handle==nextHandle)return false;
        *this={};
        kind=nextKind;identity=nextIdentity;handle=nextHandle;
        return true;
    }

    void observe(const StorylandNativePoint& next,float now) {
        if(!std::isfinite(next.x)||!std::isfinite(next.y)||!std::isfinite(next.z)||
            !std::isfinite(now))return;
        position=next;observedAt=now;valid=true;
    }

    bool remembered(float now,float lifetime) const {
        return valid&&std::isfinite(now)&&std::isfinite(lifetime)&&
            now>=observedAt&&now-observedAt<=lifetime;
    }
};

inline float storylandPoliceObservedDistance(const StorylandNativePoint& observer,
    const StorylandNativePoint& observed,bool valid) {
    if(!valid)return std::numeric_limits<float>::infinity();
    const float distance=std::hypot(observed.x-observer.x,observed.y-observer.y,
        observed.z-observer.z);
    return std::isfinite(distance)?distance:std::numeric_limits<float>::infinity();
}
