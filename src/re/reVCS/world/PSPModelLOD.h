#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

struct StorylandVcsPspModelLodState {
    float nativeFieldOfView = 70.0f;
    float cameraHeight = 0.0f;
    float distanceScale = 1.0f;
    uint32_t occupiedVehicleHandlingFlags = 0;
    int32_t cameraMode = 0;
    bool cutscenePlaying = false;
    bool scaleDuringCutscene = false;
    bool playerAttached = false;
    bool multiplayer = false;
};

inline float storylandVcsPspModelLodMultiplier(const StorylandVcsPspModelLodState& state) {
    if (!std::isfinite(state.distanceScale) || state.distanceScale <= 0.0f) return 0.0f;

    // Original PSP 21FF70..220168; SimpleModel 2AA058 uses this camera value.
    float multiplier = 1.0f;
    if (!state.cutscenePlaying || state.scaleDuringCutscene) {
        if (!std::isfinite(state.nativeFieldOfView) || state.nativeFieldOfView <= 0.0f ||
            state.nativeFieldOfView >= 180.0f) return 0.0f;
        multiplier = 70.0f / state.nativeFieldOfView;
        const bool aircraft = (state.occupiedVehicleHandlingFlags & 0x06000000u) != 0;
        if ((aircraft && state.cameraHeight > 55.0f) || state.playerAttached) {
            if (!std::isfinite(state.cameraHeight)) return 0.0f;
            const float altitude = (state.cameraHeight - 55.0f) / 60.0f;
            multiplier *= 1.0f + std::max(altitude, 0.0f);
        }
        multiplier = std::min(multiplier, 2.0f);
    }
    multiplier *= state.distanceScale;

    if (state.multiplayer) {
        switch (state.cameraMode) {
        case 7:
        case 8:
        case 34:
        case 45:
        case 46:
        case 47:
            multiplier = 5.0f;
            break;
        default:
            break;
        }
    }
    return multiplier;
}
