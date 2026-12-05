#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

struct StorylandBikeFallDecision {
    bool eject = false;
    float damage = 0;
    int32_t animation = -1;
    uint8_t direction = 0;
    float nativeImpulsePerMass = 0;
    std::array<float,3> contactNormal{};
    bool nativeAngularFall = false;
    bool nativeReverseFall = false;
    bool nativeWaterFall = false;
};

inline int32_t storylandBikeRammedAnimation(bool vcs, uint8_t direction) {
    // LCS 156768..1567CC; VCS 3F0F58..3F0FA4.
    constexpr std::array<int32_t,4> lcs{27,24,25,23};
    constexpr std::array<int32_t,4> vice{30,27,28,26};
    return (vcs ? vice : lcs)[direction & 3];
}

inline StorylandBikeFallDecision storylandBikeCollisionFall(bool vcs, uint32_t model,
    float nativeImpulsePerMass, bool playerDriven, bool missionVehicle,
    float normalForward, float normalRight, float normalUp, float normalWorldZ,
    uint8_t direction, const std::array<float,3>& contactNormal) {
    // CBike::VehicleDamage, SLUS-21423 155964..155DA8; SLUS-21590 33647C..336C70.
    StorylandBikeFallDecision result;
    if (!std::isfinite(nativeImpulsePerMass) || nativeImpulsePerMass <= 0 ||
        !std::isfinite(normalForward) || !std::isfinite(normalRight) ||
        !std::isfinite(normalUp) || !std::isfinite(normalWorldZ)) return result;
    for (float component : contactNormal)
        if (!std::isfinite(component)) return result;
    const float collisionSpeed = 800.0f * nativeImpulsePerMass *
        (playerDriven ? .65f : missionVehicle ? .4f : 1.0f);
    if (!(collisionSpeed > 10.0f)) return result;
    float frontWeight = .6f, upWeight = .05f;
    if (std::fabs(normalForward) > .85f && normalWorldZ >= .85f)
        frontWeight += 7.0f * normalWorldZ * normalWorldZ;
    const bool protectedModel = vcs ? (model == 205 || model == 231 || model == 232) :
        (model == 202 || model == 207 || model == 208 || model == 209 || model == 210);
    if (protectedModel) {
        frontWeight *= .65f;
        upWeight *= .75f;
    }
    const float score = collisionSpeed * (frontWeight * std::fabs(normalForward) +
        .45f * std::fabs(normalRight) + upWeight * std::max(0.0f, normalUp) -
        1.5f * std::min(0.0f, normalUp));
    if (!(score > 75.0f)) return result;
    result.eject = true;
    result.damage = .05f * score;
    result.direction = direction & 3;
    result.animation = storylandBikeRammedAnimation(vcs, result.direction);
    result.nativeImpulsePerMass = nativeImpulsePerMass;
    result.contactNormal = contactNormal;
    return result;
}

inline StorylandBikeFallDecision storylandBikeMotionFall(bool vcs,
    const std::array<float,3>& nativeTurnSpeed, float nativeForwardSpeed,
    float handlingReverseVelocity, float upZ, bool wheelsOnGround,
    uint32_t now, uint32_t lastCollisionAt, bool collisionTimeValid) {
    StorylandBikeFallDecision result;
    for (float value : nativeTurnSpeed)
        if (!std::isfinite(value)) return result;
    if (!std::isfinite(nativeForwardSpeed) || !std::isfinite(handlingReverseVelocity) ||
        !std::isfinite(upZ)) return result;
    const float squaredTurnSpeed = nativeTurnSpeed[0] * nativeTurnSpeed[0] +
        nativeTurnSpeed[1] * nativeTurnSpeed[1] + nativeTurnSpeed[2] * nativeTurnSpeed[2];
    // LCS 1C57BC..1C5828; VCS 33E3FC..33E49C.
    const bool angularFall = squaredTurnSpeed > (vcs ? .3f * .3f : .09f);
    // LCS 1C58BC..1C5950; VCS 33E564..33E650.
    const bool recentCollision = collisionTimeValid && uint32_t(now - lastCollisionAt) < 100u;
    const bool reverseFall = nativeForwardSpeed < 0.0f &&
        nativeForwardSpeed < 3.5f * handlingReverseVelocity &&
        (wheelsOnGround || (upZ < -.5f && (!vcs || recentCollision)));
    if (!angularFall && !reverseFall) return result;
    result.eject = true;
    result.nativeAngularFall = angularFall;
    result.nativeReverseFall = !angularFall && reverseFall;
    result.direction = vcs ? 0 : 2;
    result.animation = vcs ? 30 : 121;
    return result;
}

inline bool storylandBikeRiderVelocity(bool /*vcs*/, const StorylandBikeFallDecision& decision,
    float pedestrianMass, const std::array<float,3>& nativeVehicleVelocity,
    float nativeRandom, std::array<float,3>& output) {
    if (!decision.eject || !std::isfinite(pedestrianMass) || pedestrianMass <= 0 ||
        !std::isfinite(nativeRandom) || nativeRandom < 0 || nativeRandom > 1 ||
        !std::isfinite(decision.nativeImpulsePerMass) || decision.nativeImpulsePerMass < 0)
        return false;
    for (size_t axis = 0; axis < 3; ++axis)
        if (!std::isfinite(nativeVehicleVelocity[axis]) ||
            !std::isfinite(decision.contactNormal[axis])) return false;
    if (decision.nativeWaterFall) {
        output = {nativeVehicleVelocity[0] * .2f, nativeVehicleVelocity[1] * .2f, 0};
        return true;
    }
    // Native ApplyMoveForce: inherited vehicle velocity, -0.6 * contact
    // impulse * pedMass / bikeMass in XY; cause-dependent vertical force.
    const float horizontalForce = -.6f * decision.nativeImpulsePerMass * pedestrianMass;
    const bool motionFall = decision.nativeAngularFall || decision.nativeReverseFall;
    const float liftForce = motionFall ? 3.0f + 4.0f * nativeRandom : 8.0f + 7.0f * nativeRandom;
    const std::array<float,3> force{horizontalForce * decision.contactNormal[0],
        horizontalForce * decision.contactNormal[1], liftForce};
    for (size_t axis = 0; axis < 3; ++axis) {
        const float value = nativeVehicleVelocity[axis] + force[axis] / pedestrianMass;
        if (!std::isfinite(value)) return false;
        // Both retail PS2 ApplyMoveForce functions clamp each move-speed component.
        output[axis] = std::clamp(value, -4.0f, 4.0f);
    }
    return true;
}
