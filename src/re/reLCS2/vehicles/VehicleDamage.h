#pragma once
#include "src/storyland/storyland_mission_vm.h"
#include "src/storyland/storyland_play_test_runtime.h"

inline bool storylandLcsVehicleDamageSourceAllowed(const StorylandPlayTestRuntime& runtime,
    size_t slot,bool playerAttack) {
    if(slot>=runtime.vehicles.size())return false;
    const auto& vehicle=runtime.vehicles[slot];
    bool restricted=vehicle.onlyDamagedByPlayer;
    bool playerStatus=int(slot)==runtime.occupiedVehicle;
    if(runtime.missionEnvironment) {
        const auto found=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
        if(found!=runtime.missionEnvironment->missionVehicles.end()) {
            restricted=found->second.onlyDamagedByPlayer;
            if(found->second.scriptStatus>=0)playerStatus=found->second.scriptStatus==0;
        }
    }
    // CVehicle::InflictDamage and CAutomobile::VehicleDamage exempt
    // STATUS_PLAYER. A scripted physics boat can carry the player without
    // having that status. Unlike the ped flag, explosions are not exempt.
    return !restricted||playerStatus||playerAttack;
}

// LCS PS2 0x329148 and PSP 0x9DAC4: these weapon classes do not
// damage a player-status vehicle which was already below 250 health.
inline bool storylandLcsVehicleWeaponDamageAdmitted(int32_t weapon,int32_t status,float health) {
    if(status!=0||!(health<250.0f))return true;
    switch(weapon) {
    case 12:case 15:case 16:
    case 17:case 18:case 19:case 20:case 21:case 22:case 23:case 24:
    case 25:case 26:case 27:case 28:case 29:case 32:case 33:case 35:
    case 41:case 42:
        return false;
    default:
        return true;
    }
}

inline int32_t storylandLiveVehicleDamageStatus(const StorylandPlayTestRuntime& runtime,size_t slot) {
    if(slot>=runtime.vehicles.size())return -1;
    const auto& vehicle=runtime.vehicles[slot];
    int32_t status=int(slot)==runtime.occupiedVehicle?0:3;
    if(runtime.missionEnvironment) {
        const auto found=runtime.missionEnvironment->missionVehicles.find(vehicle.scriptHandle);
        if(found!=runtime.missionEnvironment->missionVehicles.end()&&found->second.scriptStatus>=0)
            status=found->second.scriptStatus;
    }
    return status;
}
