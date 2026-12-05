#pragma once

#include "src/storyland/storyland_mission_vm.h"
#include "src/storyland/storyland_native_body.h"
#include "src/storyland/storyland_play_test_runtime.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace StorylandPsychicActorCollision {

using Point = StorylandNativePoint;

inline bool finite(const Point& point) {
    return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
}

inline bool ignoredActor(const StorylandPsychicTarget& ignored,
    StorylandPsychicTargetKind kind, uint64_t identity, int32_t model) {
    return ignored.kind == kind && ignored.identity != 0 &&
        ignored.identity == identity && ignored.model == model;
}

template<class Visitor>
inline void visitBody(const StorylandRagdoll::State* ragdoll, const Point& position,
    int32_t model, int32_t area, Visitor& visit) {
    bool validPose = ragdoll && ragdoll->active && !ragdoll->nodes.empty() &&
        ragdoll->nodes.size() <= StorylandRagdoll::maximumNodes &&
        ragdoll->area == uint32_t(area) && (model < 0 || ragdoll->modelId == model);
    if (validPose) {
        for (const auto& node : ragdoll->nodes) {
            if (node.enabled && (!finite(node.position) || !std::isfinite(node.radius) ||
                node.radius <= 0 || node.radius > 2)) {
                validPose = false;
                break;
            }
        }
    }
    if (validPose) {
        for (const auto& node : ragdoll->nodes) {
            if (node.enabled) visit(node.position.x, node.position.y,
                node.position.z, node.position.z, node.radius, position);
        }
    } else if (finite(position)) {
        visit(position.x, position.y, double(position.z) + .36,
            double(position.z) + 1.40, .30, position);
    }
}

template<class Visitor>
inline void visitActors(const StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& pedestrians,
    const StorylandPsychicTarget& ignored, bool ignorePlayer, Visitor& visit) {
    const auto* environment = runtime.missionEnvironment;
    if (!ignorePlayer && runtime.occupiedVehicle < 0 &&
        (!environment || (!environment->inVehicle && environment->playerVisible &&
            environment->playerCollisionEnabled)) &&
        (runtime.health > 0 || runtime.playerRagdoll.active)) {
        visitBody(&runtime.playerRagdoll, runtime.playerPosition, -1, runtime.visibleArea, visit);
    }
    if (runtime.coopConnected && runtime.coopRemoteAlive && runtime.coopRemoteVehicle < 0)
        visitBody(&runtime.remoteRagdoll, runtime.coopRemotePosition, -1, runtime.visibleArea, visit);
    if (runtime.cheats.invisiblePeds) return;
    const size_t count = std::min(runtime.pedestrians.size(), pedestrians.size());
    for (size_t index = 0; index < count; ++index) {
        const auto& ped = runtime.pedestrians[index];
        if (ped.scriptHandle >= 0 || ped.serviceVehicleIdentity || !ped.renderAlpha ||
            ped.bloodBurst || (ped.health <= 0 && !ped.ragdoll.active) ||
            ignoredActor(ignored, StorylandPsychicTargetKind::AmbientPed,
                ped.speechIdentity, int32_t(ped.stats.modelId))) continue;
        visitBody(&ped.ragdoll, pedestrians[index].position, int32_t(ped.stats.modelId),
            runtime.visibleArea, visit);
    }
    if (!environment || environment->area != runtime.visibleArea) return;
    for (const auto& entry : environment->missionCharacters) {
        const auto& character = entry.second;
        if (!character.visible || !character.renderAlpha || character.removeFromWorld ||
            character.vehicle >= 0 || character.attached || !character.collisionEnabled ||
            !character.loadCollision || ignoredActor(ignored,
                StorylandPsychicTargetKind::MissionPed, character.speechIdentity, character.model)) continue;
        const auto combat = runtime.missionCombat.find(entry.first);
        const auto* state = combat == runtime.missionCombat.end() ? nullptr : &combat->second;
        if ((state && state->bloodBurst) ||
            ((!character.alive || character.health <= 0) && (!state || !state->ragdoll.active))) continue;
        visitBody(state ? &state->ragdoll : nullptr, {character.x, character.y, character.z},
            character.model, runtime.visibleArea, visit);
    }
}

}

inline StorylandNativeMoveResult storylandSweepPsychicActors(
    const StorylandPlayTestRuntime& runtime,
    const std::vector<StorylandNativeTrafficActor>& pedestrians,
    const StorylandNativePoint& from, const StorylandNativePoint& to, float radius,
    const StorylandPsychicTarget& ignored = {}, bool ignorePlayer = false) {
    using namespace StorylandPsychicActorCollision;
    StorylandNativeMoveResult result;
    result.position = finite(from) ? from : Point{};
    if (!finite(from) || !finite(to) || !std::isfinite(radius) || radius <= 0 || radius > 20) {
        result.blocked = true;
        return result;
    }
    const double dx = double(to.x) - from.x;
    const double dy = double(to.y) - from.y;
    const double dz = double(to.z) - from.z;
    const double distanceSquared = dx * dx + dy * dy + dz * dz;
    if (!std::isfinite(distanceSquared) || distanceSquared > 64.0 * 64.0) {
        result.blocked = true;
        return result;
    }
    const double distance = std::sqrt(distanceSquared);
    double earliest = 1;
    bool hit = false;
    auto visit = [&](double x, double y, double lower, double upper,
        double obstacleRadius, const Point& bodyPosition) {
        const double expanded = obstacleRadius + radius;
        if (std::max(from.x, to.x) < x - expanded || std::min(from.x, to.x) > x + expanded ||
            std::max(from.y, to.y) < y - expanded || std::min(from.y, to.y) > y + expanded ||
            std::max(from.z, to.z) < lower - expanded || std::min(from.z, to.z) > upper + expanded) return;
        const double mx = double(from.x) - x;
        const double my = double(from.y) - y;
        const double mz = double(from.z) - std::clamp(double(from.z), lower, upper);
        const double initialDistance = std::sqrt(mx * mx + my * my + mz * mz);
        double time = 2;
        if (initialDistance <= expanded + 1e-7) {
            const double outward = mx * dx + my * dy + mz * dz;
            if (distanceSquared > 1e-16 && outward >= -1e-10) {
                if (initialDistance < expanded - 1e-7) result.recovered = true;
                return;
            }
            if (initialDistance >= expanded - 1e-7 && distanceSquared <= 1e-16) return;
            time = 0;
        } else if (distanceSquared > 1e-16) {
            auto sphere = [&](double centerZ) {
                const double relativeZ = double(from.z) - centerZ;
                const double b = mx * dx + my * dy + relativeZ * dz;
                const double c = mx * mx + my * my + relativeZ * relativeZ - expanded * expanded;
                const double discriminant = b * b - distanceSquared * c;
                if (discriminant <= distanceSquared * expanded * 2e-7) return;
                const double entry = (-b - std::sqrt(discriminant)) / distanceSquared;
                if (entry >= 0 && entry <= 1) time = std::min(time, entry);
            };
            sphere(lower);
            if (upper != lower) {
                sphere(upper);
                const double a = dx * dx + dy * dy;
                const double b = mx * dx + my * dy;
                const double c = mx * mx + my * my - expanded * expanded;
                const double discriminant = b * b - a * c;
                if (a > 1e-16 && discriminant > a * expanded * 2e-7) {
                    const double entry = (-b - std::sqrt(discriminant)) / a;
                    const double z = double(from.z) + dz * entry;
                    if (entry >= 0 && entry <= 1 && z >= lower && z <= upper)
                        time = std::min(time, entry);
                }
            }
        }
        if (time > earliest || time > 1 || (hit && time == earliest)) return;
        earliest = time;
        hit = true;
        const double px = double(from.x) + dx * time;
        const double py = double(from.y) + dy * time;
        const double pz = double(from.z) + dz * time;
        const double axisZ = std::clamp(pz, lower, upper);
        double nx = px - x, ny = py - y, nz = pz - axisZ;
        const double normalLength = std::sqrt(nx * nx + ny * ny + nz * nz);
        if (normalLength > 1e-12) {
            nx /= normalLength; ny /= normalLength; nz /= normalLength;
        } else if (distance > 1e-12) {
            nx = -dx / distance; ny = -dy / distance; nz = -dz / distance;
        } else {
            nx = 1; ny = 0; nz = 0;
        }
        auto& contact = result.contact;
        contact.valid = true;
        contact.normal = {float(nx), float(ny), float(nz)};
        contact.point = {float(x + nx * obstacleRadius), float(y + ny * obstacleRadius),
            float(axisZ + nz * obstacleRadius)};
        contact.penetration = time == 0 ? float(std::max(0.0, expanded - initialDistance)) : 0;
        contact.bodyPosition = bodyPosition;
        contact.bodyPositionValid = finite(bodyPosition);
        contact.staticBuildingOrInfinite = false;
        contact.approximate = true;
    };
    visitActors(runtime, pedestrians, ignored, ignorePlayer, visit);
    result.clear = !hit;
    result.blocked = hit;
    const double accepted = hit ? std::max(0.0, earliest - (distance > 0 ? .001 / distance : 0)) : 1;
    result.position = {float(double(from.x) + dx * accepted), float(double(from.y) + dy * accepted),
        float(double(from.z) + dz * accepted)};
    return result;
}
