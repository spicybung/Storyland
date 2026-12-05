#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

struct StorylandVcsPspCloudMotion {
    float rotation=0;
    uint32_t spriteRotation=0;
};

inline void storylandVcsPspAdvanceCloudMotion(StorylandVcsPspCloudMotion& state,
    float previousCameraHeading,float wind,float nativeTimeStep) {
    if(!std::isfinite(previousCameraHeading)||!std::isfinite(wind)||wind<0||
        !std::isfinite(nativeTimeStep)||nativeTimeStep<0)return;
    // CClouds::Update 0x88d6c executes before Camera::Process. The orbit
    // increment has no timestep multiplier; sprite spin does use the timestep.
    volatile float turn=std::sin(previousCameraHeading-.85f)*.001f;
    turn=turn*wind;
    state.rotation=state.rotation+turn;
    int32_t signedRotation=0;
    std::memcpy(&signedRotation,&state.spriteRotation,sizeof(signedRotation));
    volatile float oldRotation=float(signedRotation);
    if(signedRotation<0)oldRotation=oldRotation+4294967296.0f;
    volatile float spin=nativeTimeStep*wind;
    spin=spin*.5f;
    spin=spin+.3f;
    spin=spin*60.0f;
    const volatile float next=oldRotation+spin;
    if(!std::isfinite(next))return;
    // Keep conversion defined if an editor leaves this visual state running
    // beyond the native unsigned counter's range.
    if(next>=4294967296.0f||next<0)
        state.spriteRotation=uint32_t(std::fmod(double(next)+4294967296.0,4294967296.0));
    else if(next>=2147483648.0f)
        state.spriteRotation=uint32_t(int32_t(next-2147483648.0f))+0x80000000u;
    else state.spriteRotation=uint32_t(int32_t(next));
}
