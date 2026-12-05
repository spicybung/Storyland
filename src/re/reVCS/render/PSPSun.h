#pragma once

#include "src/re/reVCS/render/PSPSky.h"
#include "src/storyland/storyland_script_corona.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

inline std::array<StorylandVcsSunRegistration,2> storylandVcsPspSunRegistrations(
    const std::array<float,3>& direction,const std::array<float,3>& camera,
    const std::array<uint8_t,3>& core,const std::array<uint8_t,3>& corona,
    float sunSize,float spriteSize,bool extraColour,bool interior,bool sceneSuppressed,
    uint32_t& randomState,size_t& count) {
    std::array<StorylandVcsSunRegistration,2> result{};
    count=0;
    if(extraColour||sceneSuppressed||direction[2]<=-.2f||
        !std::isfinite(sunSize)||!std::isfinite(spriteSize))return result;
    for(size_t axis=0;axis<3;++axis)
        if(!std::isfinite(direction[axis])||!std::isfinite(camera[axis]))return result;
    const uint32_t random=storylandVcsPspNextRandom(randomState);
    const volatile float jitter=float(random&255u)*.005f;
    const volatile float coreScale=10.0f+jitter;
    for(size_t index=0;index<result.size();++index) {
        if(index==1&&(direction[2]<=0||interior))break;
        auto& registration=result[count++];
        registration.id=unsigned(index+1);
        for(size_t axis=0;axis<3;++axis) {
            const volatile float offset=direction[axis]*150.0f;
            registration.position[axis]=camera[axis]+offset;
        }
        registration.color=index?corona:core;
        registration.registrationSize=sunSize*(index?25.0f:coreScale);
        registration.size=registration.registrationSize>0?
            registration.registrationSize*spriteSize:-registration.registrationSize;
        registration.flare=uint8_t(index);
        registration.checkObstacles=index!=0;
    }
    return result;
}

struct StorylandVcsPspSunState {
    std::array<StorylandVcsSunRegistration,2> registrations{};
    std::array<uint8_t,2> alpha{};
    std::array<float,2> fadeAlpha{};
    std::array<bool,2> active{};
    std::array<bool,2> offscreen{true,true};
};

inline bool storylandVcsPspSunInMap(const std::array<float,3>& position) {
    return position[0]>-2400.0f&&position[0]<1600.0f&&
        position[1]>-2000.0f&&position[1]<2000.0f;
}

inline void storylandVcsPspUpdateSun(StorylandVcsPspSunState& state,
    const std::array<StorylandVcsSunRegistration,2>& registrations,size_t count,
    const std::array<float,3>& camera,bool clearLine,float timeStep,bool instantFadeIn=false) {
    const float change=std::isfinite(timeStep)?std::max(0.0f,timeStep)*15.0f:0.0f;
    for(size_t index=0;index<state.registrations.size();++index) {
        const bool registered=index<count&&registrations[index].id==index+1;
        const bool created=registered&&!state.active[index];
        if(registered) {
            state.registrations[index]=registrations[index];
            state.active[index]=true;
            if(created) {
                state.alpha[index]=0;
                state.fadeAlpha[index]=0.0f;
                state.offscreen[index]=true;
            }
        } else state.registrations[index].alpha=0;
        if(!state.active[index])continue;
        const auto& registration=state.registrations[index];
        const bool obstructed=registration.checkObstacles&&
            (!clearLine||!storylandVcsPspSunInMap(camera)||
                !storylandVcsPspSunInMap(registration.position));
        const float target=obstructed||state.offscreen[index]?0.0f:float(registration.alpha);
        float& fadeAlpha=state.fadeAlpha[index];
        if(fadeAlpha<target) {
            fadeAlpha=instantFadeIn?target:std::min(target,fadeAlpha+change);
        } else if(fadeAlpha>target) {
            fadeAlpha=std::max(target,fadeAlpha-change);
        }
        state.alpha[index]=uint8_t(fadeAlpha);
        if(fadeAlpha<=0.0f&&!created) {
            state.active[index]=false;
            state.registrations[index].id=0;
        }
    }
}

inline void storylandVcsPspObserveSun(StorylandVcsPspSunState& state,size_t index,
    const StorylandVcsPspProjection& point) {
    if(index>=state.registrations.size()||!state.active[index]||
        (!state.alpha[index]&&!state.registrations[index].alpha))return;
    state.offscreen[index]=!point.projected||point.x<0||point.x>480||point.y<0||point.y>272;
}
