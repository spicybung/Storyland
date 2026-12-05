#pragma once

#include "src/re/reVCS/platform/psp/SaveGarages.h"
#include "src/storyland/storyland_radio_stations.h"
#include "src/storyland/storyland_save.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace storyland_vcs_psp_save {

// Resolve the PSP radio number against the actual loaded station list. This
// callback must not mutate live state; return false if it cannot represent it.
using SavedRadioResolver = std::function<bool(uint8_t, int32_t&)>;

inline bool resolveSavedRadioSelection(uint8_t selection, int32_t currentChannel,
    const std::vector<std::string>& stationKeys, int32_t& output) {
    if (stationKeys.size() > size_t(std::numeric_limits<int32_t>::max())) return false;
    int32_t channel = selection;
    if (channel == 111) channel = currentChannel;
    // PSP 0..8 select stations in this native order; 9 means radio off.
    if (channel == 9) {
        output = int32_t(stationKeys.size());
        return true;
    }
    const char* key = storylandRadioChannelKey(channel, true);
    if (!key) return false;
    const auto found = std::find(stationKeys.begin(), stationKeys.end(), key);
    if (found == stationKeys.end() || std::find(found + 1, stationKeys.end(), key) != stationKeys.end())
        return false;
    output = int32_t(found - stationKeys.begin());
    return true;
}

inline bool prepareNativeGarageVehicles(const GarageSnapshot& saved,
    const std::vector<StorylandVehicleDefinition>& definitions,
    const std::vector<std::array<uint8_t,3>>& palette,
    const SavedRadioResolver& resolveRadio,
    std::vector<storyland_save::Vehicle>& output, std::string& error) {
    std::vector<GarageCarBinding> bindings;
    if (!bindSavedGarageCars(saved, bindings, error)) return false;
    if ((!bindings.empty() && (!resolveRadio || palette.empty())) || palette.size() > 256) {
        error = "The loaded vehicle palette or radio stations are unavailable.";
        return false;
    }
    std::array<size_t, 32> counts{};
    std::vector<storyland_save::Vehicle> staged;
    staged.reserve(bindings.size());
    for (const auto& binding : bindings) {
        const auto& car = binding.car;
        const auto garage = std::find_if(saved.garages.begin(), saved.garages.end(),
            [&](const auto& entry) { return entry.index == binding.garageIndex; });
        if (garage == saved.garages.end() || binding.garageIndex >= counts.size() ||
            ++counts[binding.garageIndex] > garage->maximumCars) {
            error = "A PSP safehouse contains more vehicles than its supported capacity.";
            return false;
        }
        const auto model = std::find_if(definitions.begin(), definitions.end(),
            [&](const auto& definition) { return definition.modelId == uint32_t(car.model); });
        if (model == definitions.end() || std::find_if(model + 1, definitions.end(),
            [&](const auto& definition) { return definition.modelId == uint32_t(car.model); }) != definitions.end()) {
            error = "A PSP stored-vehicle model is missing or ambiguous.";
            return false;
        }
        SavedGarageVehicleProofs proofs;
        if (!readSavedGarageVehicleProofs(car, proofs, error)) return false;
        const auto componentValid = [&](int8_t component) {
            if (component == -1) return true;
            return component >= 0 && !model->skipExtraComponentSelection &&
                int(component) < std::min(int(model->extraComponentCount), 8);
        };
        if (!componentValid(car.componentOne) || !componentValid(car.componentTwo)) {
            error = "A PSP stored vehicle has unsupported model components.";
            return false;
        }
        if (!std::isfinite(car.scale) || car.scale != 1.0f ||
            !std::all_of(car.position.begin(), car.position.end(), [](float value) { return std::isfinite(value); }) ||
            !std::all_of(car.forward.begin(), car.forward.end(), [](float value) { return std::isfinite(value); })) {
            error = "A PSP stored vehicle has invalid position or orientation.";
            return false;
        }
        const float horizontal = std::hypot(car.forward[0], car.forward[1]);
        if (!std::isfinite(horizontal) || horizontal < 0.0001f) {
            error = "A PSP stored vehicle has an invalid forward direction.";
            return false;
        }
        const auto paletteIndex = [&](size_t base) -> int32_t {
            if (car.colours[base + 3] != 255) return -1;
            const std::array<uint8_t,3> colour{{car.colours[base], car.colours[base + 1], car.colours[base + 2]}};
            const auto found = std::find(palette.begin(), palette.end(), colour);
            return found == palette.end() ? -1 : int32_t(found - palette.begin());
        };
        const int32_t primary = paletteIndex(0), secondary = paletteIndex(4);
        int32_t station = -1;
        if (primary < 0 || secondary < 0 || !resolveRadio(car.radioSelection, station)) {
            error = "A PSP stored vehicle's colours or radio cannot be represented.";
            return false;
        }
        storyland_save::Vehicle native;
        native.model = uint32_t(car.model);
        native.garage = int32_t(binding.garageIndex);
        native.garageOwner = 0;
        native.actor.vehicle = true;
        native.actor.position = {car.position[0], car.position[1], car.position[2]};
        native.actor.yaw = std::atan2(-car.forward[0], car.forward[1]) * 57.2957795131f + 90.0f;
        native.bodyPitch = std::atan2(car.forward[2], horizontal) * 57.2957795131f;
        native.primaryColor = primary;
        native.secondaryColor = secondary;
        native.radioStation = station;
        native.damageProofs = proofs.damageProofs;
        native.canBurstTyres = proofs.canBurstTyres;
        native.strong = proofs.strong;
        native.heavy = proofs.heavy;
        native.components = {car.componentOne, car.componentTwo};
        native.explicitComponents = true;
        if (!native.validComponentsFor(*model)) {
            error = "A PSP stored vehicle's components do not match its loaded model.";
            return false;
        }
        native.visible = false;
        native.collisionEnabled = false;
        native.positionFrozen = true;
        staged.push_back(native);
    }
    output = std::move(staged);
    error.clear();
    return true;
}

}
