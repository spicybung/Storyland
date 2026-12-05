#pragma once

#include "src/leeds/leeds_native_world.h"
#include "src/storyland/storyland_play_test_camera.h"
#include <algorithm>
#include <array>
#include <cmath>

struct StorylandExteriorAmbience {
    float water = 0.0f;
    float exterior = 1.0f;
};

inline StorylandExteriorAmbience storylandProbeExteriorAmbience(const StorylandNativeWorld& world,
    const StorylandNativePoint& position) {
    StorylandExteriorAmbience result;
    const StorylandNativePoint listener{position.x, position.y, position.z + 1.0f};
    const StorylandNativePoint ceiling{listener.x, listener.y, listener.z + 10.0f};
    result.exterior = storylandTraceNativeSegment(world, listener, ceiling) < 0.999f ? 0.15f : 1.0f;
    for (float radius : {0.0f, 16.0f, 48.0f, 96.0f}) {
        for (int direction = 0; direction < 4; ++direction) {
            const float x = position.x + (direction == 0 ? radius : direction == 1 ? -radius : 0.0f);
            const float y = position.y + (direction == 2 ? radius : direction == 3 ? -radius : 0.0f);
            float height = 0.0f;
            if (!storylandNativeWaterHeight(world, x, y, height)) continue;
            const StorylandNativePoint top{x, y, std::max(position.z + 3.0f, height + 3.0f)};
            const StorylandNativePoint bottom{x, y, height + 0.15f};
            if (storylandTraceNativeSegment(world, top, bottom) < 0.999f) continue;
            result.water = std::max(result.water, 1.0f - radius / 120.0f);
        }
    }
    return result;
}

inline std::array<float, 2> storylandExteriorAmbienceGains(const StorylandExteriorAmbience& ambience,
    bool audible, bool occupiedVehicle) {
    const float exterior = audible ? std::clamp(ambience.exterior, 0.0f, 1.0f) *
        (occupiedVehicle ? 0.45f : 1.0f) : 0.0f;
    const float water = std::clamp(ambience.water, 0.0f, 1.0f);
    return {exterior * 0.32f * (1.0f - water), exterior * 0.55f * water};
}

inline float storylandVcsRainAmbienceGain(float rain,bool audible,bool sheltered) {
    if(!audible||sheltered||!std::isfinite(rain))return 0.0f;
    // PSP 0xD6364 truncates CWeather::Rain*25 into the native volume byte.
    return float(int(std::clamp(rain,0.0f,1.0f)*25.0f))/127.0f;
}
