#pragma once

#include "src/leeds/leeds_native_world.h"
#include <algorithm>
#include <cstddef>
#include <cmath>
#include <cstdint>
#include <limits>

enum class StorylandFreeAimLockKind : uint8_t {
    None,
    Pedestrian,
    MissionCharacter,
    Driver,
    Object
};

struct StorylandFreeAimLock {
    StorylandFreeAimLockKind kind = StorylandFreeAimLockKind::None;
    int32_t index = -1;
    uint64_t identity = 0;
    size_t weapon = SIZE_MAX;
    StorylandNativePoint position{};
    float healthRatio = 1.0f;

    bool active() const { return kind != StorylandFreeAimLockKind::None; }
    void clear() { *this = {}; }
};

inline bool storylandFreeAimLockMetric(const StorylandNativePoint& eye,
    const StorylandNativePoint& rayEnd, const StorylandNativePoint& player,
    const StorylandNativePoint& point, float weaponRange, float radius,
    bool retained, float& metric, float& depth) {
    const float dx = rayEnd.x - eye.x, dy = rayEnd.y - eye.y, dz = rayEnd.z - eye.z;
    const float x = point.x - eye.x, y = point.y - eye.y, z = point.z - eye.z;
    const float length = std::hypot(dx, dy, dz);
    const float distance = std::hypot(point.x - player.x, point.y - player.y, point.z - player.z);
    if (!std::isfinite(length) || length <= 0.0001f || !std::isfinite(distance) ||
        !std::isfinite(weaponRange) || weaponRange <= 0 || distance > weaponRange ||
        !std::isfinite(radius) || radius < 0) return false;
    depth = (x * dx + y * dy + z * dz) / length;
    if (!std::isfinite(depth) || depth <= 0 || depth > length + radius) return false;
    const float perpendicular = std::sqrt(std::max(0.0f, x*x + y*y + z*z - depth*depth));
    metric = std::max(0.0f, perpendicular - radius) / depth;
    return std::isfinite(metric) && metric <= (retained ? 0.070f : 0.044f);
}
