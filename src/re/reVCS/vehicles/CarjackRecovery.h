#pragma once

#include "src/storyland/storyland_mission_vm.h"
#include "src/storyland/storyland_vehicle_transition.h"
#include <limits>

inline bool storylandCarjackedAnimation(const StorylandVcsPedFallState& state,bool vcs) {
    const int32_t first=vcs?59:63;
    return (state.fallAnimation>=first&&state.fallAnimation<first+4)||(!vcs&&state.fallAnimation==68);
}

inline bool storylandCarjackedContinuation(const StorylandVcsPedFallState& state,bool vcs) {
    return !state.recovering&&storylandCarjackedAnimation(state,vcs);
}

inline bool storylandVcsCarjackedContinuation(const StorylandVcsPedFallState& state) {
    return storylandCarjackedContinuation(state,true);
}

inline bool storylandVehicleFallSupported(const StorylandVcsPedFallState& state,bool vcs) {
    return vcs||storylandCarjackedAnimation(state,false)||
        state.fallAnimation==120||state.fallAnimation==121;
}

inline bool storylandPrepareCarjackedRecovery(StorylandMissionEnvironment& world,
    int32_t vehicle,bool low,bool right,bool vcs,float elapsed,StorylandVcsPedFallState& recovery,bool quick=false) {
    if(!world.animationDuration||!world.animationAssociationFlags||std::isnan(elapsed))return false;
    if(quick&&(vcs||low||right))return false;
    recovery={};
    recovery.sourceVehicle=vehicle;
    recovery.fallAnimation=quick?68:int32_t(storylandVehicleAssociation("jacked",low,right,vcs));
    recovery.fallDuration=world.animationDuration(0,recovery.fallAnimation);
    recovery.getUpAnimation=132;
    recovery.getUpDuration=world.animationDuration(0,recovery.getUpAnimation);
    recovery.getUpAfter=world.gameMilliseconds;
    uint16_t fallFlags=0,getUpFlags=0;
    if(!world.animationAssociationFlags(0,recovery.fallAnimation,fallFlags)||(fallFlags&2u)||
        !world.animationAssociationFlags(0,recovery.getUpAnimation,getUpFlags)||(getUpFlags&2u)||
        !std::isfinite(recovery.fallDuration)||recovery.fallDuration<=0||
        !std::isfinite(recovery.getUpDuration)||recovery.getUpDuration<=0)return false;
    const float clock=std::isfinite(elapsed)?std::max(0.0f,elapsed):recovery.fallDuration;
    recovery.recovering=clock>=recovery.fallDuration;
    recovery.time=recovery.recovering?std::min(clock-recovery.fallDuration,recovery.getUpDuration):clock;
    recovery.grounded=true;
    return storylandValidVcsPedFall(recovery);
}

inline bool storylandBeginCarjackedGetUp(StorylandMissionEnvironment& world,
    int32_t handle,int32_t vehicle,bool low,bool right,bool vcs,
    float elapsed=std::numeric_limits<float>::infinity(),bool quick=false) {
    const auto found=world.missionCharacters.find(handle);
    if(found==world.missionCharacters.end()||!world.animationDuration||
        !world.animationAssociationFlags||world.vcsPedFalls.count(handle))return false;
    auto& character=found->second;
    if(character.vehicle>=0||character.attached||!character.alive||character.health<=0)return false;
    StorylandVcsPedFallState recovery;
    if(!storylandPrepareCarjackedRecovery(world,vehicle,low,right,vcs,elapsed,recovery,quick))return false;
    if(!character.nativePedRandomSeedInitialized) {
        character.nativePedRandomSeed=uint8_t(world.nextNativeRandom());
        character.nativePedRandomSeedInitialized=true;
    }
    character.animationId=-1;character.movementSpeed=0;character.walkingToTarget=false;
    world.scriptedCharacterAnimations.erase(handle);
    world.characterWanderTasks.erase(handle);world.characterTargets.erase(handle);
    storylandClearCrouch(character.crouch,world.gameMilliseconds);
    world.vcsPedFalls.emplace(handle,recovery);
    return true;
}

inline bool storylandBeginVcsCarjackedGetUp(StorylandMissionEnvironment& world,
    int32_t handle,int32_t vehicle,bool low,bool right,
    float elapsed=std::numeric_limits<float>::infinity()) {
    return storylandBeginCarjackedGetUp(world,handle,vehicle,low,right,true,elapsed);
}

inline bool storylandCarjackBikeFall(StorylandMissionEnvironment& world,uint8_t seed,
    const std::array<float,3>& velocity,int32_t sourceVehicle,
    float elapsedAfterHit,StorylandVcsPedFallState& fall) {
    if(!world.animationDuration||!world.animationAssociationFlags||
        !std::isfinite(elapsedAfterHit)||elapsedAfterHit<0)return false;
    StorylandVcsPedFallState result;
    result.sourceVehicle=sourceVehicle;
    // Both front door components hand the driver from bike_hit to bike_fall_off.
    result.fallAnimation=120;
    uint16_t flags=0,getUpFlags=0;
    if(!world.animationAssociationFlags(0,result.fallAnimation,flags)||(flags&2u))return false;
    result.getUpAnimation=storylandVcsPedGetUpAnimation(flags);
    if(!world.animationAssociationFlags(0,result.getUpAnimation,getUpFlags)||(getUpFlags&2u))return false;
    result.fallDuration=world.animationDuration(0,result.fallAnimation);
    result.getUpDuration=world.animationDuration(0,result.getUpAnimation);
    result.time=std::min(elapsedAfterHit,result.fallDuration);
    const uint32_t delay=2000u+(uint32_t(seed)+world.nativeFrameCounter)%1000u;
    const uint32_t carried=uint32_t(std::min(elapsedAfterHit*1000.0f,float(delay)));
    result.getUpAfter=world.gameMilliseconds+delay-carried;
    result.velocity=velocity;
    if(!storylandValidVcsPedFall(result))return false;
    fall=result;
    return true;
}
