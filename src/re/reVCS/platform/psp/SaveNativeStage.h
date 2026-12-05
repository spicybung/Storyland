#pragma once

#include "src/re/reVCS/platform/psp/SaveNativeCars.h"
#include "src/re/reVCS/platform/psp/SaveNativeGarages.h"
#include "src/re/reVCS/platform/psp/SaveOverlay.h"
#include "src/re/reVCS/platform/psp/SavePlayer.h"
#include "src/re/reVCS/platform/psp/SaveScript.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <exception>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace storyland_vcs_psp_save {

// This is a preparation result, not a playable save. Unverified portions
// of the world and statistics are not restored here.
// Keep State at a stable address: script threads refer to its environment.
struct PartialNativeProgress {
    AuthenticatedProgress authenticated;
    GarageSnapshot garages;
    std::unique_ptr<storyland_save::State> state;
};

// initialEnvironment must be a freshly initialized, unpublished native world
// with the current game's callbacks. This function never ticks its scripts or
// writes a PSP or Storyland save file. Callers must not publish this partial
// result as a loaded game.
inline bool prepareVerifiedPartialNativeProgress(
    const std::vector<uint8_t>& paramSfo, const std::vector<uint8_t>& dataBin,
    const std::vector<uint8_t>& eboot, const StorylandScmFile& script,
    const std::vector<StorylandWeaponDefinition>& weapons,
    const std::vector<StorylandVehicleDefinition>& vehicles,
    const std::vector<std::array<uint8_t, 3>>& palette,
    const std::vector<std::string>& radioStationKeys,
    const StorylandMissionEnvironment& initialEnvironment,
    std::unique_ptr<PartialNativeProgress>& output, std::string& error) {
    try {
        auto staged = std::make_unique<PartialNativeProgress>();
        if (!readVerifiedEncryptedProgress(paramSfo, dataBin, eboot, script.rawBytes(),
            staged->authenticated, error)) return false;
        staged->state = std::make_unique<storyland_save::State>();
        staged->state->environment = initialEnvironment;
        staged->garages = readGarageSnapshot(staged->authenticated.payload);
        if (!prepareNativePlayer(staged->authenticated, weapons, *staged->state, error) ||
            !prepareNativeGarageDefinitions(staged->garages,
                staged->state->environment.garages, error)) return false;
        auto& world = staged->state->environment;
        world.importedGarageHandles.clear();
        world.nextGarageHandle = 1;
        for (const auto& garage : world.garages) {
            world.importedGarageHandles.insert(garage.handle);
            world.nextGarageHandle = std::max(world.nextGarageHandle, garage.handle + 1);
        }
        const auto resolveRadio = [&](uint8_t selection, int32_t& station) {
            return !radioStationKeys.empty() && resolveSavedRadioSelection(selection,
                staged->authenticated.currentRadioChannel, radioStationKeys, station);
        };
        if (!prepareNativeGarageVehicles(staged->garages, vehicles, palette, resolveRadio,
                staged->state->vehicles, error) ||
            !prepareNativeOverlay(staged->authenticated.payload,
                staged->state->environment, error) ||
            !prepareNativeScript(staged->authenticated, script, *staged->state, error)) {
            return false;
        }
        output = std::move(staged);
        error.clear();
        return true;
    } catch (const std::exception& exception) {
        error = exception.what();
        return false;
    }
}

}
