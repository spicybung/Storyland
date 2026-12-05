#pragma once

#include "src/leeds/leeds_vcs_psp_save_import.h"
#include "src/re/reVCS/platform/psp/SaveWeapons.h"
#include "src/storyland/storyland_save.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace storyland_vcs_psp_save {

// Apply only the verified player and mission fields to a staged native state.
// Garage, world, position, other statistics and script setup require separate
// conversion before the caller may publish that state as a loaded game.
inline bool prepareNativePlayer(const AuthenticatedProgress& saved,
    const std::vector<StorylandWeaponDefinition>& definitions,
    storyland_save::State& state, std::string& error) {
    RestoredWeapons weapons;
    if (!prepareWeapons(saved.weapons, definitions, weapons, error)) return false;
    const auto& player = saved.player;
    const auto& mission = saved.missions;
    const auto& simple = saved.simple;
    const auto representable = [](float value) {
        return std::isfinite(value) && value >= 0 &&
            double(value) <= double(std::numeric_limits<int32_t>::max()) &&
            std::floor(value) == value;
    };
    if (!player.maximumHealth || saved.weapons.armour < 0 ||
        saved.weapons.armour > player.maximumArmour ||
        !representable(mission.progressMade) || !representable(mission.progressTotal) ||
        mission.uniqueJumpsFound < 0 || mission.uniqueJumpsTotal < 0 ||
        mission.missionsGiven < 0 || mission.killFrenziesPassed < 0 || mission.necksSnapped < 0 ||
        mission.taxiPassengers < 0 || mission.outfitChanges < 0 ||
        mission.shopliftersApprehended < 0 ||
        !std::isfinite(mission.maximumJumpDistance) || !std::isfinite(mission.maximumJumpHeight) ||
        !std::isfinite(mission.longestFacePlantDistance) ||
        simple.currentWorldLevel > 255 || simple.area < 0 || simple.area > 255 ||
        simple.hour > 23 || simple.minute > 59 ||
        simple.previousWeather < 0 || simple.previousWeather > 7 ||
        simple.currentWeather < 0 || simple.currentWeather > 7 ||
        simple.forcedWeather < -1 || simple.forcedWeather > 7 ||
        !std::isfinite(simple.weatherInterpolation) || simple.weatherInterpolation < 0 ||
        simple.weatherInterpolation > 1) {
        error = "The PSP player or mission statistics cannot be represented safely.";
        return false;
    }
    auto world = state.environment;
    world.money = player.money;
    world.currentWorldLevel = simple.currentWorldLevel;
    world.area = simple.area;
    world.hour = float(simple.hour) + float(simple.minute) / 60.0f;
    world.weatherState.previous = simple.previousWeather;
    world.weatherState.current = simple.currentWeather;
    world.weatherState.interpolation = simple.weatherInterpolation;
    const bool previousRain = simple.previousWeather == 2 || simple.previousWeather == 5;
    const bool currentRain = simple.currentWeather == 2 || simple.currentWeather == 5;
    world.weatherState.rain = previousRain && currentRain ? 1.0f : previousRain ?
        1.0f - simple.weatherInterpolation : currentRain ? simple.weatherInterpolation : 0.0f;
    world.forcedWeather = simple.forcedWeather;
    world.weatherRestoreRequested = true;
    world.armour = float(saved.weapons.armour);
    world.playerHealthLimit = player.maximumHealth;
    world.playerArmourLimit = player.maximumArmour;
    world.playerMaximumHealth = player.maximumHealth;
    world.playerNeverTired = player.neverTired;
    world.playerFastReload = player.fastReload;
    world.playerFireproofReward = player.fireproof;
    world.getOutOfJailFree = player.freePolice;
    world.freeHealthCare = player.freeHospital;
    world.playerCanDoDriveBy = player.canDriveBy;
    world.progressMade = int32_t(mission.progressMade);
    world.progressTotal = int32_t(mission.progressTotal);
    world.uniqueJumpsFound = uint32_t(mission.uniqueJumpsFound);
    world.totalUniqueJumps = mission.uniqueJumpsTotal;
    world.missionsGiven = mission.missionsGiven;
    world.taxiPassengersDroppedOff = uint32_t(mission.taxiPassengers);
    world.lastMissionPassedName = mission.lastMissionPassed;
    if (!mission.lastMissionPassed.empty())
        world.passedMissions.insert(mission.lastMissionPassed);
    world.statistics["ProgressMade"] = mission.progressMade;
    world.statistics["TotalProgressInGame"] = mission.progressTotal;
    world.statistics["NumberOfUniqueJumpsFound"] = mission.uniqueJumpsFound;
    world.statistics["TotalNumberOfUniqueJumps"] = mission.uniqueJumpsTotal;
    world.statistics["MissionsGiven"] = mission.missionsGiven;
    world.statistics["NumberKillFrenziesPassed"] = mission.killFrenziesPassed;
    world.statistics["NecksSnapped"] = mission.necksSnapped;
    for (size_t index = 0; index < mission.empireJobs.size(); ++index)
        world.statistics["EmpireJobsCompletedType" + std::to_string(index + 1)] = mission.empireJobs[index];
    world.statistics["EmpireAttacksSuccessful"] = mission.empireAttacksSuccessful;
    world.statistics["EmpireAttacksUnsuccessful"] = mission.empireAttacksUnsuccessful;
    world.statistics["EmpireDefensesSuccessful"] = mission.empireDefensesSuccessful;
    world.statistics["EmpireDefensesUnsuccessful"] = mission.empireDefensesUnsuccessful;
    world.statistics["EmpireMoneySpentOnDevelopment"] = mission.empireDevelopmentSpending;
    world.statistics["EmpireMoneySpentOnRepair"] = mission.empireRepairSpending;
    world.statistics["EmpireLargestBuildingEarning"] = mission.empireLargestEarning;
    world.statistics["EmpireMoneyEarnedFromBuildings"] = mission.empireTotalEarnings;
    world.statistics["MaximumJumpDistance"] = mission.maximumJumpDistance;
    world.statistics["MaximumJumpHeight"] = mission.maximumJumpHeight;
    world.statistics["MaximumJumpFlips"] = mission.maximumJumpFlips;
    world.statistics["MaximumJumpSpins"] = mission.maximumJumpSpins;
    world.statistics["BestStuntJump"] = mission.bestStuntJump;
    world.statistics["PassengersDroppedOffWithTaxi"] = mission.taxiPassengers;
    world.statistics["MoneyMadeWithTaxi"] = mission.taxiMoney;
    world.statistics["LongestFacePlantDistance"] = mission.longestFacePlantDistance;
    world.statistics["TimesOutfitChanged"] = mission.outfitChanges;
    world.statistics["ShopliftersApprehended"] = mission.shopliftersApprehended;
    world.statistics["DaysPassed"] = mission.daysPassed;
    for (const auto& entry : mission.basicCounters)
        world.statistics[entry.first] = entry.second;
    state.environment = std::move(world);
    state.inventory = std::move(weapons.inventory);
    state.weaponIds = std::move(weapons.weaponIds);
    state.equipped = weapons.equipped;
    error.clear();
    return true;
}

}
