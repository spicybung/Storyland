#pragma once

#include "src/storyland/storyland_mission_vm.h"
#include "src/storyland/storyland_play_test_runtime.h"
#include <algorithm>
#include <cmath>

inline StorylandMissionEnvironment::VehicleScriptState* storylandLiveVehicleScriptState(
    StorylandRuntimeVehicle& vehicle,StorylandMissionEnvironment* world) {
    if(!world||vehicle.scriptHandle<0)return nullptr;
    auto found=world->missionVehicles.find(vehicle.scriptHandle);
    return found==world->missionVehicles.end()?nullptr:&found->second;
}

inline bool storylandSetLiveVehicleHealth(StorylandRuntimeVehicle& vehicle,
    StorylandMissionEnvironment* world,float health) {
    if(!std::isfinite(health))return false;
    vehicle.health=std::clamp(health,0.0f,10000.0f);
    if(auto* scripted=storylandLiveVehicleScriptState(vehicle,world)) {
        scripted->health=vehicle.health;
        scripted->healthChangedByScript=true;
    }
    return true;
}

inline void storylandSetLiveVehicleCollision(StorylandRuntimeVehicle& vehicle,
    StorylandMissionEnvironment* world,bool enabled) {
    vehicle.collisionEnabled=enabled;
    if(auto* scripted=storylandLiveVehicleScriptState(vehicle,world))
        scripted->collisionEnabled=enabled;
}

inline bool storylandSetLiveVehicleSpeed(StorylandRuntimeVehicle& vehicle,
    StorylandMissionEnvironment* world,float speed) {
    if(!std::isfinite(speed))return false;
    vehicle.speed=std::clamp(speed,-100.0f,100.0f);
    if(auto* scripted=storylandLiveVehicleScriptState(vehicle,world))scripted->speed=vehicle.speed;
    return true;
}
