#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

struct StorylandVcsPs2ModelLodState {
    float nativeFieldOfView = 70.0f;
    float cameraHeight = 0.0f;
    float distanceScale = 1.0f;
    uint32_t occupiedVehicleHandlingFlags = 0;
    bool cutscenePlaying = false;
    bool scaleDuringCutscene = false;
    bool playerAttached = false;
};

inline float storylandVcsPs2ModelLodMultiplier(const StorylandVcsPs2ModelLodState& state) {
    if (!std::isfinite(state.distanceScale) || state.distanceScale <= 0.0f) return 0.0f;

    // SLUS_215.90 37AE8C..37B078; SimpleModel 3A52F8 reads Camera+7DC.
    float multiplier = 1.0f;
    if (!state.cutscenePlaying || state.scaleDuringCutscene) {
        if (!std::isfinite(state.nativeFieldOfView) || state.nativeFieldOfView <= 0.0f ||
            state.nativeFieldOfView >= 180.0f) return 0.0f;
        multiplier = 70.0f / state.nativeFieldOfView;
        const bool aircraft = (state.occupiedVehicleHandlingFlags & 0x06000000u) != 0;
        if ((aircraft && state.cameraHeight > 55.0f) || state.playerAttached) {
            if (!std::isfinite(state.cameraHeight)) return 0.0f;
            // The PS2 executable multiplies by float32 3C888889 here.
            const float altitude = (state.cameraHeight - 55.0f) * (1.0f / 60.0f);
            multiplier *= 1.0f + std::max(altitude, 0.0f);
        }
        multiplier = std::min(multiplier, 2.0f);
    }
    return multiplier * state.distanceScale;
}
