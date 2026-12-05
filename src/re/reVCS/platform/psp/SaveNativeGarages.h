#pragma once

#include "src/re/reVCS/platform/psp/SaveGarages.h"
#include "src/storyland/storyland_mission_vm.h"

#include <cmath>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace storyland_vcs_psp_save {

// Stages the verified garage definition fields only. Converting stored cars,
// remaining garage flags and the rest of the saved world is a separate step.
inline bool prepareNativeGarageDefinitions(const GarageSnapshot& saved,
    std::vector<StorylandMissionEnvironment::Garage>& output, std::string& error) {
    if (saved.reportedCount != saved.garages.size()) {
        error = "The PSP garage count needs an unsupported layout.";
        return false;
    }
    std::vector<StorylandMissionEnvironment::Garage> staged;
    staged.reserve(saved.garages.size());
    std::set<uint32_t> handles;
    for (const auto& source : saved.garages) {
        const auto& b = source.bounds;
        bool finite = std::isfinite(source.doorPosition) && std::isfinite(source.doorTravel);
        for (float value : b) finite = finite && std::isfinite(value);
        const float ax = b[3] - b[0], ay = b[4] - b[1];
        const float bx = b[5] - b[0], by = b[6] - b[1];
        const float determinant = ax * by - ay * bx;
        if (source.index >= 32 || !handles.insert(source.index).second || !source.type ||
            source.maximumCars > 4 || source.state > 5 || !finite || !std::isfinite(determinant) ||
            std::abs(determinant) < 0.0001f || b[7] < b[2] ||
            source.doorPosition < 0 || source.doorTravel < 0 ||
            source.doorPosition > source.doorTravel) {
            error = "A PSP garage cannot be represented safely in the native game.";
            return false;
        }
        StorylandMissionEnvironment::Garage garage;
        garage.handle = int32_t(source.index);
        garage.type = source.type;
        garage.state = source.state;
        garage.maximumCars = source.maximumCars;
        garage.swingDoor = source.swingDoor;
        garage.cameraFollowsPlayer = source.cameraFollowsPlayer;
        garage.locked = source.locked;
        // Retail stores movement in world units; Storyland's VCS garage state
        // uses a 0..1 fraction of the complete travel.
        garage.doorPosition = source.doorTravel > 0 ? source.doorPosition / source.doorTravel : 0;
        garage.bounds = source.bounds;
        staged.push_back(garage);
    }
    output = std::move(staged);
    error.clear();
    return true;
}

}
