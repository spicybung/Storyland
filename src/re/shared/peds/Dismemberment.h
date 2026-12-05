#pragma once
#include "src/re/shared/peds/DismembermentMesh.h"
#include "src/leeds/leeds_native_world.h"
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

struct StorylandPlayTestAsset;

namespace StorylandDismemberment {

constexpr size_t MaximumFragments = 24;

struct HitSphere {
    StorylandNativePoint center{};
    float radius = 0;
    uint8_t piece = 0;
};

struct State {
    uint8_t removedMask = 0;
    uint8_t preparedMask = 0;
    int32_t modelId = -1;
    uint64_t lastAttack = 0;
    bool playerRollPassed = false;
    bool preparationFailed = false;
    float eventTime = 0;
    float poseTime = -1, poseYaw = 0;
    StorylandNativePoint posePosition{};
    const void* sourcePoints = nullptr;
    size_t sourcePointCount = 0;
    StorylandNativePoint impulse{0, 0, 2};
    std::shared_ptr<Surface> body;
    std::vector<HitSphere> hitSpheres;
};

struct Fragment {
    std::shared_ptr<const StorylandPlayTestAsset> asset;
    Mesh mesh;
    StorylandNativePoint position{}, velocity{};
    std::array<float, 3> angles{}, angularVelocity{};
    std::array<uint32_t, 6> clothingColors{};
    bool hasClothingColors = false;
    bool resting = false;
    int32_t area = 0;
    float remaining = 30;
    float radius = 0.1f;
};

inline uint8_t maskForPiece(uint8_t piece) {
    return piece >= 2 && piece <= 6 ? uint8_t(1u << (piece - 2u)) : 0;
}

inline bool currentHitPose(const State& state, float now, const StorylandNativePoint& position,
    float yaw) {
    return !state.hitSpheres.empty() && std::isfinite(now) && state.poseTime >= 0 &&
        now >= state.poseTime && now-state.poseTime <= 0.1f &&
        std::hypot(position.x-state.posePosition.x, position.y-state.posePosition.y,
            position.z-state.posePosition.z) <= 0.35f &&
        std::fabs(std::remainder(yaw-state.poseYaw, 360.0f)) <= 15.0f;
}

inline bool traceHit(const State& state, const StorylandNativePoint& start,
    const StorylandNativePoint& end, float& nearest, uint8_t& piece) {
    const float dx = end.x-start.x, dy = end.y-start.y, dz = end.z-start.z;
    const float a = dx*dx + dy*dy + dz*dz;
    if (!std::isfinite(a) || a <= 0.000001f) return false;
    bool found = false;
    for (const auto& sphere : state.hitSpheres) {
        if (state.removedMask & maskForPiece(sphere.piece)) continue;
        const float ox = start.x-sphere.center.x, oy = start.y-sphere.center.y, oz = start.z-sphere.center.z;
        const float b = ox*dx + oy*dy + oz*dz;
        const float c = ox*ox + oy*oy + oz*oz - sphere.radius*sphere.radius;
        const float discriminant = b*b-a*c;
        if (!std::isfinite(discriminant) || discriminant < 0) continue;
        const float fraction = c <= 0 ? 0.0f : (-b-std::sqrt(discriminant))/a;
        if (fraction >= 0 && fraction < nearest) {
            nearest = fraction;
            piece = sphere.piece;
            found = true;
        }
    }
    return found;
}

inline uint32_t randomValue(uint32_t& state) {
    state = state * 1664525u + 1013904223u;
    return state;
}

inline bool playerChance(uint32_t& random, State& state, uint64_t attack) {
    if (attack != 0 && state.lastAttack == attack) return state.playerRollPassed;
    state.lastAttack = attack;
    uint32_t value;
    do {
        value = randomValue(random);
    } while (value >= 4294967200u);
    state.playerRollPassed = value % 100u < 5u;
    return state.playerRollPassed;
}

inline bool eligibleFirearm(bool vcs, int32_t weapon) {
    if (vcs)
        return weapon == 19 || (weapon >= 21 && weapon <= 31) || weapon == 35 || weapon == 45;
    return weapon == 17 || (weapon >= 19 && weapon <= 29) || weapon == 33 || weapon == 42;
}

inline uint8_t damageMask(bool enabled, bool vcs, bool player, bool protectedActor,
    bool seated, uint8_t kind, int32_t weapon, uint8_t piece, bool critical,
    bool fatal, uint64_t attack, uint32_t& random, State& state) {
    if (!enabled || protectedActor || seated) return 0;
    uint8_t mask = 0;
    if (kind == 1 && eligibleFirearm(vcs, weapon)) {
        mask = maskForPiece(piece);
        if (!mask || (!player && !critical)) return 0;
    } else if (kind == 4 && fatal) {
        mask = uint8_t((randomValue(random) >> 16u) & AllParts);
        if (!mask) mask = uint8_t(1u << ((randomValue(random) >> 16u) % 5u));
    } else return 0;
    if (player && !playerChance(random, state, attack)) return 0;
    return uint8_t(mask & ~state.removedMask);
}

inline void record(State& state, uint8_t mask, float now,
    const StorylandNativePoint& position, const StorylandNativePoint* source) {
    if (!mask) return;
    state.removedMask |= uint8_t(mask & AllParts);
    state.eventTime = now;
    state.preparationFailed = false;
    state.impulse = {0, 0, 2.0f};
    if (source) {
        const float x = position.x - source->x;
        const float y = position.y - source->y;
        const float length = std::hypot(x, y);
        if (std::isfinite(length) && length > 0.001f) {
            state.impulse.x = x * 2.3f / length;
            state.impulse.y = y * 2.3f / length;
        }
    }
}

class AttackScope {
public:
    AttackScope(uint64_t& active, uint64_t& serial) : activeAttack(active), previous(active) {
        if (!activeAttack) {
            if (++serial == 0) ++serial;
            activeAttack = serial;
        }
    }
    ~AttackScope() { activeAttack = previous; }
    AttackScope(const AttackScope&) = delete;
    AttackScope& operator=(const AttackScope&) = delete;
private:
    uint64_t& activeAttack;
    uint64_t previous;
};

}
