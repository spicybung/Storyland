#pragma once

#include "src/storyland/storyland_mission_vm.h"
#include "src/re/reVCS/vehicles/CarjackRecovery.h"

inline bool storylandApplyLcsOrdinaryCarjackReaction(StorylandMissionEnvironment& world,
    int32_t handle, int32_t vehicle, bool playerTakingVehicle, float pairedElapsed = -1) {
    const auto found = world.missionCharacters.find(handle);
    const auto car = world.missionVehicles.find(vehicle);
    if (found == world.missionCharacters.end() || car == world.missionVehicles.end() ||
        !found->second.alive || found->second.health <= 0 || car->second.deleted) return false;
    auto& character = found->second;
    const bool onMission = world.lcsMissionFlagSet && world.lcsMissionFlagSet();
    const bool reclaim = int8_t(character.pedStats.fear) < int8_t(character.pedStats.temper) &&
        character.creationSource != 2 && !car->second.persistent && playerTakingVehicle && !onMission;
    StorylandLcsEntityExtensionState::Task task;
    // LCS PS2 0x316ED0–0x317008: ordinary victims reclaim from the player
    // or flee the vehicle's position for ten seconds, then finish getting up.
    task.objective = reclaim ? 18 : 3;
    task.target = reclaim ? vehicle : -1;
    if (!reclaim) {
        task.destination = {car->second.x, car->second.y, car->second.z};
        task.actionStartedAt = world.gameMilliseconds;
        task.actionDuration = 10;
        const auto fall = world.vcsPedFalls.find(handle);
        if (fall != world.vcsPedFalls.end() && storylandCarjackedAnimation(fall->second, false) &&
            std::isfinite(pairedElapsed) && pairedElapsed >= 0) {
            const double offset = (double(fall->second.fallDuration) - double(pairedElapsed)) * 1000.0;
            const int32_t milliseconds = int32_t(std::clamp(std::round(offset),
                double(INT32_MIN + 1), double(INT32_MAX)));
            task.actionStartedAt += uint32_t(milliseconds);
        }
    }
    world.lcsEntityExtension.tasks[handle] = task;
    character.objective = reclaim ? 0x01DA : 0x0198;
    character.objectiveTarget = task.target;
    character.objectiveCompleted = false;
    character.walkingToTarget = false;
    character.seekRoute.clear();
    character.seekRouteCursor = 0;
    return true;
}
