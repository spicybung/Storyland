#pragma once

#include "src/storyland/storyland_mission_vm.h"
#include "src/storyland/storyland_play_test_runtime.h"

inline bool storylandLcsDriverInDrivingState(const StorylandMissionEnvironment& world,
    int32_t vehicle, int32_t driver) {
    const auto found = world.missionCharacters.find(driver);
    if (found == world.missionCharacters.end()) return false;
    const auto& character = found->second;
    if (!character.alive || !std::isfinite(character.health) || character.health <= 0 ||
        character.vehicle != vehicle || character.passengerSeat >= 0 || character.attached ||
        character.passengerSideCarjack || character.removeFromWorld || character.psychicControlled ||
        world.vcsPedFalls.count(driver)) return false;
    const auto task = world.characterVehicleTasks.find(driver);
    return task == world.characterVehicleTasks.end() || !task->second.animating;
}

inline bool storylandLcsQuickJackEligible(const StorylandPlayTestRuntime& runtime,
    const StorylandRuntimeVehicle& vehicle, int32_t seat, bool rightHandSide) {
    const auto& definition = vehicle.nativeDefinition;
    if (definition.vcsModelLayout || definition.nativeType != 0 || definition.lowVehicle() ||
        definition.busVehicle() || seat >= 0 || rightHandSide || vehicle.coopControlled ||
        !runtime.missionEnvironment) return false;
    const float ratio = vehicle.doorOpenRatios[0];
    // CDoor 0x299F48 compares the angle with its open limit minus 0.5 radians.
    // Use the same 72-degree hinge limit as the host door transform.
    constexpr float openAngle = 1.2566370614359173f;
    if (vehicle.doorDamage[2] == 3 || !std::isfinite(ratio) ||
        std::clamp(ratio, 0.0f, 1.0f) * openAngle >= openAngle - .5f) return false;
    const auto& world = *runtime.missionEnvironment;
    const auto car = world.missionVehicles.find(vehicle.scriptHandle);
    if (car != world.missionVehicles.end() && car->second.driver >= 0) {
        const auto driver = world.missionCharacters.find(car->second.driver);
        return driver != world.missionCharacters.end() && driver->second.creationSource != 2 &&
            storylandLcsDriverInDrivingState(world, vehicle.scriptHandle, driver->first);
    }
    // Native population driver creation installs state 0x32 (SLUS_214.23 0x329E3C).
    return vehicle.hasDriver && !vehicle.missionDriver;
}

inline float storylandLcsQuickJackDuration(const StorylandMissionEnvironment& world) {
    if (!world.animationDuration || !world.animationAssociationFlags) return 0;
    float duration = 0;
    for (const int32_t association : {67, 68}) {
        const float seconds = world.animationDuration(0, association);
        uint16_t flags = 0;
        if (!std::isfinite(seconds) || seconds <= 0 ||
            !world.animationAssociationFlags(0, association, flags) || (flags & 2u)) return 0;
        if (association == 67) duration = seconds;
    }
    return duration;
}
