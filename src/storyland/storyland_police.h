#pragma once
#include "src/storyland/storyland_service_roles.h"
#include "src/re/shared/core/WantedRulesDispatch.h"
#include "src/leeds/leeds_native_world.h"
#include <algorithm>
#include <cstdint>
#include <vector>

inline StorylandPoliceBudget storylandPoliceBudget(int wanted,bool vcs=true) {
    return storylandWantedRules(vcs).policeBudget(wanted);
}
inline StorylandServiceRole storylandWantedPoliceRole(int wanted) {
    return wanted==4?StorylandServiceRole::Swat:wanted==5?StorylandServiceRole::Fbi:
        wanted==6?StorylandServiceRole::Army:StorylandServiceRole::Police;
}
// CCopPed constructors: LCS 0x352D08, VCS 0x324D08. The supplied reLCS
// PC source reduces these values; the PS2 games retain the table below.
inline uint8_t storylandPoliceWeaponAccuracy(StorylandServiceRole role) {
    switch(role) {
    case StorylandServiceRole::Swat:return 85;
    case StorylandServiceRole::Fbi:case StorylandServiceRole::Vice:return 95;
    case StorylandServiceRole::Army:return 100;
    default:return 75;
    }
}
struct StorylandPlayTestRuntime;
struct StorylandRuntimePed;
StorylandNativePoint storylandPoliceInstantHitEnd(StorylandPlayTestRuntime& runtime,
    const StorylandRuntimePed& officer,const StorylandNativePoint& origin,
    const StorylandNativePoint& target,float range,bool playerTarget,float spreadScale);
bool storylandPoliceOfficerInControl(const StorylandPlayTestRuntime& runtime,const StorylandRuntimePed& officer);
bool storylandPoliceReloadPose(const StorylandRuntimePed& officer);
bool storylandPoliceLineOfSight(const StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,const StorylandNativePoint& origin,
    const StorylandNativePoint& target,int ignoredVehicle=-1,int targetVehicle=-1);
bool storylandPoliceOfficerCanArrest(const StorylandPlayTestRuntime& runtime,size_t officerIndex);
void storylandInitializePoliceLoadout(const StorylandPlayTestRuntime& runtime,StorylandRuntimePed& officer);
void storylandChoosePolicePursuitWeapon(const StorylandPlayTestRuntime& runtime,StorylandRuntimePed& officer);
void storylandUpdatePoliceVehicleRoutine(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld* world,const std::vector<StorylandNativeTrafficActor>& cars,
    std::vector<StorylandNativeTrafficActor>& pedestrians,size_t index,
    const StorylandNativePoint& player,float seconds,bool controlled);
bool storylandPolicePresence(const StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& pedestrians,const StorylandNativePoint& position,float radius);
void storylandUpdatePoliceCrime(StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    const std::vector<StorylandNativeTrafficActor>& pedestrians,const StorylandNativePoint& player,float seconds);
void storylandDispatchPolice(StorylandPlayTestRuntime& runtime,const StorylandNativeWorld& world,
    std::vector<StorylandNativeTrafficActor>& pedestrians,const StorylandNativePoint& player,float cameraYaw,float seconds);
