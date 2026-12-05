#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace StorylandPedNavigation {

using Point = std::array<float,3>;

inline bool finite(const Point& point) {
    return std::all_of(point.begin(), point.end(), [](float value) { return std::isfinite(value); });
}

inline float turn(float heading, float target, float degreesPerSecond, float seconds) {
    if (!std::isfinite(heading) || !std::isfinite(target) ||
        !std::isfinite(degreesPerSecond) || !std::isfinite(seconds) ||
        degreesPerSecond < 0 || seconds <= 0) return heading;
    const float maximum = std::min(180.0f, degreesPerSecond * std::min(seconds, 0.1f));
    const float difference = std::remainder(target - heading, 360.0f);
    return std::remainder(heading + std::clamp(difference, -maximum, maximum), 360.0f);
}

struct Step {
    Point position{};
    float heading = 0;
    float travelled = 0;
};

// Host movement adapter. Angles use east-facing degrees; callers provide the
// authored locomotion speed and convert native heading rates before stepping.
inline Step step(const Point& position, float heading, const Point& target,
    float speed, float degreesPerSecond, float seconds, float stopDistance = 0) {
    Step result{position, heading, 0};
    if (!finite(position) || !finite(target) || !std::isfinite(heading) ||
        !std::isfinite(speed) || !std::isfinite(degreesPerSecond) ||
        !std::isfinite(seconds) || !std::isfinite(stopDistance) ||
        speed < 0 || degreesPerSecond < 0 || seconds <= 0) return result;
    const float dx = target[0] - position[0], dy = target[1] - position[1];
    const float distance = std::hypot(dx, dy);
    stopDistance = std::max(0.0f, stopDistance);
    if (distance <= stopDistance || distance <= 0.00001f) return result;
    constexpr float radians = 0.01745329251994329577f;
    const float wanted = std::atan2(dy, dx) / radians;
    result.heading = turn(heading, wanted, degreesPerSecond, seconds);
    const float forwardX = std::cos(result.heading * radians);
    const float forwardY = std::sin(result.heading * radians);
    const float forwardDistance = std::max(0.0f, dx * forwardX + dy * forwardY);
    const float alignment = forwardDistance / distance;
    result.travelled = std::min({distance - stopDistance, forwardDistance,
        speed * std::min(seconds, 0.1f) * alignment});
    if (result.travelled <= 0.000001f) {
        result.travelled = 0;
        return result;
    }
    result.position[0] += forwardX * result.travelled;
    result.position[1] += forwardY * result.travelled;
    return result;
}

inline float edgeDistance(const Point& from, const Point& to, const Point& before,
    const Point& resolved, float previousDistance) {
    if (!std::isfinite(previousDistance)) return 0;
    if (!finite(from) || !finite(to) || !finite(before) || !finite(resolved))
        return previousDistance;
    const float x = to[0] - from[0], y = to[1] - from[1], z = to[2] - from[2];
    const float length = std::hypot(x, y, z);
    if (length <= 0.00001f) return 0;
    const float progress = ((resolved[0] - before[0]) * x +
        (resolved[1] - before[1]) * y + (resolved[2] - before[2]) * z) / length;
    return std::clamp(previousDistance + progress, 0.0f, length);
}

} // namespace StorylandPedNavigation
