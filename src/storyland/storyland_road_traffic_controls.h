#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace StorylandRoadTraffic {

struct FollowingVehicle {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float yaw = 0.0f;
    float speed = 0.0f;
    float lateralSpeed = 0.0f;
    float halfLength = 0.0f;
    float halfWidth = 0.0f;
    bool water = false;
    bool craneCarried = false;
    bool convoy = false;
    bool collisionEnabled = true;
};

struct FollowingLimit {
    bool ahead = false;
    float speed = std::numeric_limits<float>::infinity();
};

inline FollowingLimit followingLimit(const FollowingVehicle& follower,
    const FollowingVehicle& lead, float brakingDistance, float braking) {
    if (!lead.collisionEnabled) return {};
    const float forwardX = std::cos(follower.yaw);
    const float forwardY = std::sin(follower.yaw);
    const float dx = lead.x - follower.x;
    const float dy = lead.y - follower.y;
    const float longitudinal = dx * forwardX + dy * forwardY;
    const float lateral = std::fabs(-dx * forwardY + dy * forwardX);
    const float relativeYaw = lead.yaw - follower.yaw;
    const float parallel = std::cos(relativeYaw);
    const float across = std::sin(relativeYaw);
    const float leadLength = std::fabs(parallel) * lead.halfLength +
        std::fabs(across) * lead.halfWidth;
    const float leadWidth = std::fabs(across) * lead.halfLength +
        std::fabs(parallel) * lead.halfWidth;
    const float clearance = std::max(0.0f, longitudinal - follower.halfLength - leadLength);
    if (std::fabs(lead.z - follower.z) >= 2.5f || longitudinal <= 0.0f ||
        lateral >= follower.halfWidth + leadWidth || clearance >= 1.5f + brakingDistance)
        return {};

    const float leadVelocity = std::max(0.0f,
        lead.speed * parallel - lead.lateralSpeed * across);
    const float gap = 1.0f + std::max(0.0f, follower.speed) * 0.22f;
    const float closing = std::sqrt(2.0f * std::max(0.5f, braking) *
        std::max(0.0f, clearance - gap));
    return {true, leadVelocity + closing};
}

struct Pedals {
    float accelerator = 0.0f;
    float brake = 0.0f;
};

// CarCtrl calculates the road-following pedal requests in native AI speed units.
inline Pedals roadPedals(float desired, float current) {
    const float difference = desired - current;
    if (desired < 0.05f && difference < 0.03f)
        return {0.0f, 1.0f};
    if (difference <= 0.0f)
        return {0.0f, std::min(0.5f, -difference * 0.05f)};
    const float gain = current < 2.0f ? 0.25f : 0.125f;
    return {std::min(1.0f, difference * gain), 0.0f};
}

inline bool lcsObeysLights(int8_t style) {
    return style == 0 || style == 1;
}

inline float lcsTrafficSpeedLimit(int8_t style, float cruise, float followingLimit, bool pedestrianAhead) {
    if (style != 0 && style != 1 && style != 4)
        return std::numeric_limits<float>::infinity();
    const float limited = pedestrianAhead && style != 4 ? 0.0f : followingLimit;
    if (limited >= cruise)
        return std::numeric_limits<float>::infinity();
    return style == 1 ? (limited + cruise) * 0.5f : limited;
}

}
