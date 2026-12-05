#pragma once
#include "src/re/shared/peds/RagdollCollision.h"
#include "src/re/shared/peds/RagdollMath.h"
#include "src/storyland/storyland_play_test_camera.h"
#include <array>
#include <limits>

namespace StorylandRagdoll {

inline uint32_t nodeForTag(const State& state, uint32_t tag) {
    for (uint32_t index = 0; index < state.nodes.size(); ++index)
        if (state.nodes[index].tag == tag) return index;
    return UINT32_MAX;
}

inline Matrix torsoBasis(const State& state, bool reference) {
    const auto point = [&](uint32_t tag, Point fallback) {
        const auto index = nodeForTag(state, tag);
        return index < state.nodes.size() ?
            (reference ? state.nodes[index].rest : state.nodes[index].position) : fallback;
    };
    const auto pelvis = point(1, {});
    const auto chest = point(3, add(pelvis, {0, 0, .5f}));
    const auto left = point(32, add(chest, {-.2f, 0, 0}));
    const auto right = point(22, add(chest, {.2f, 0, 0}));
    const auto leftHip = point(41, add(pelvis, {-.1f, 0, 0}));
    const auto rightHip = point(51, add(pelvis, {.1f, 0, 0}));
    Point side = subtract(right, left);
    const auto leftNode = nodeForTag(state, 32), rightNode = nodeForTag(state, 22);
    if (length(side) < .05f || leftNode >= state.nodes.size() || rightNode >= state.nodes.size() ||
        !state.nodes[leftNode].enabled || !state.nodes[rightNode].enabled)
        side = subtract(rightHip, leftHip);
    return basis(side, subtract(chest, pelvis));
}

inline Matrix torsoRotation(const State& state) {
    Matrix inverseReference;
    return inverse(torsoBasis(state, true), inverseReference) ?
        product(torsoBasis(state, false), inverseReference) : identity();
}

inline void removeParts(State& state, uint8_t mask) {
    if (state.removedMask == mask) return;
    state.removedMask = mask;
    for (auto& node : state.nodes) node.enabled = (node.partMask & mask) == 0;
    state.sleeping = false;
    state.quietSeconds = 0;
}

inline void startRecovery(State& state, float duration = .45f) {
    if (!state.active || state.fatal || state.held) return;
    state.recovering = true;
    state.recovered = false;
    state.recoverySeconds = 0;
    state.recoveryDuration = std::isfinite(duration) ? std::clamp(duration, .2f, 2.0f) : .45f;
    state.accumulator = 0;
}

inline float nodeWeight(const State& state, uint32_t index, uint32_t pinned) {
    return index < state.nodes.size() && index != pinned && state.nodes[index].enabled ?
        state.nodes[index].inverseMass : 0;
}

inline float stretchedLength(const State& state, const Link& link) {
    const auto direction = normalized(subtract(state.nodes[link.second].rest,
        state.nodes[link.first].rest));
    const float alignment = std::abs(dot(vector(torsoRotation(state), direction), state.stretchAxis));
    return link.length * (1 + (state.stretch - 1) * link.stretchWeight * (.3f + .7f * alignment));
}

inline void solveLink(State& state, Link& link, uint32_t pinned, float step) {
    if (!state.nodes[link.first].enabled || !state.nodes[link.second].enabled) return;
    const float firstWeight = nodeWeight(state, link.first, pinned);
    const float secondWeight = nodeWeight(state, link.second, pinned);
    if (firstWeight + secondWeight == 0) return;
    auto& first = state.nodes[link.first].position;
    auto& second = state.nodes[link.second].position;
    const auto delta = subtract(second, first);
    const float distance = length(delta);
    if (!(distance > .000001f)) return;
    const float compliance = link.compliance / (step * step);
    const float constraint = distance - stretchedLength(state, link);
    const float change = (-constraint - compliance * link.lambda) /
        (firstWeight + secondWeight + compliance);
    link.lambda += change;
    const auto impulse = multiply(delta, change / distance);
    first = subtract(first, multiply(impulse, firstWeight));
    second = add(second, multiply(impulse, secondWeight));
}

inline void solveJoint(State& state, const Joint& joint, uint32_t pinned) {
    if (!state.nodes[joint.first].enabled || !state.nodes[joint.middle].enabled ||
        !state.nodes[joint.last].enabled) return;
    auto& first = state.nodes[joint.first].position;
    auto& middle = state.nodes[joint.middle].position;
    auto& last = state.nodes[joint.last].position;
    const auto firstArm = subtract(first, middle), lastArm = subtract(last, middle);
    const float firstLength = length(firstArm), lastLength = length(lastArm);
    if (firstLength < .0001f || lastLength < .0001f) return;
    const float cosine = dot(firstArm, lastArm) / (firstLength * lastLength);
    const float clamped = std::clamp(cosine, joint.minimumCosine, joint.maximumCosine);
    if (cosine != clamped) {
        const auto delta = subtract(last, first);
        const float distance = length(delta);
        const float desired = std::sqrt(std::max(.000001f, firstLength*firstLength +
            lastLength*lastLength - 2*firstLength*lastLength*clamped));
        const float firstWeight = nodeWeight(state, joint.first, pinned);
        const float lastWeight = nodeWeight(state, joint.last, pinned);
        const float total = firstWeight + lastWeight;
        if (distance > .0001f && total > 0) {
            const auto correction = multiply(delta, (distance - desired) / (distance * total));
            first = add(first, multiply(correction, firstWeight));
            last = subtract(last, multiply(correction, lastWeight));
        }
    }
    // A transported bend plane prevents knees and elbows flipping through their hinge.
    const auto axis = normalized(subtract(last, first));
    const auto pole = vector(torsoRotation(state), joint.pole);
    const auto bend = normalized(subtract(pole, multiply(axis, dot(pole, axis))),
        normalized(cross(axis, {0, 0, 1}), {0, 1, 0}));
    const auto projection = add(first, multiply(axis, dot(subtract(middle, first), axis)));
    const auto lateral = subtract(middle, projection);
    const float amount = dot(lateral, bend);
    if (amount < 0 && joint.middle != pinned) {
        middle = add(middle, multiply(bend, -amount * .6f));
        const auto reaction = multiply(bend, amount * .3f);
        if (joint.first != pinned) first = add(first, reaction);
        if (joint.last != pinned) last = add(last, reaction);
    }
}

inline void solveSelfContacts(State& state, uint32_t pinned) {
    for (uint32_t first = 0; first < state.nodes.size(); ++first) {
        if (!state.nodes[first].enabled) continue;
        for (uint32_t second = first + 1; second < state.nodes.size(); ++second) {
            if (!state.nodes[second].enabled) continue;
            bool adjacent = false;
            for (const auto& link : state.links)
                if ((link.first == first && link.second == second) ||
                    (link.first == second && link.second == first)) { adjacent = true; break; }
            if (adjacent) continue;
            auto& a = state.nodes[first];
            auto& b = state.nodes[second];
            const float separation = std::min((a.radius + b.radius) * .82f,
                length(subtract(a.rest, b.rest))*.88f) / std::sqrt(std::max(1.0f, state.stretch));
            const auto delta = subtract(b.position, a.position);
            const float distance = length(delta);
            if (distance >= separation || distance < .00001f) continue;
            const float aw = nodeWeight(state, first, pinned), bw = nodeWeight(state, second, pinned);
            if (aw + bw == 0) continue;
            const auto correction = multiply(delta, (separation - distance) / (distance * (aw + bw)));
            a.position = subtract(a.position, multiply(correction, aw));
            b.position = add(b.position, multiply(correction, bw));
        }
    }
}

inline void recordContact(State& state, uint32_t index, const StorylandNativeMoveResult& contact,
    std::array<Point, maximumNodes>& normals, std::array<bool, maximumNodes>& touching) {
    if (!contact.contact.valid) return;
    const auto normal = normalized(contact.contact.normal);
    if (!finite(normal)) return;
    if (!touching[index] || normal.z > normals[index].z) normals[index] = normal;
    touching[index] = true;
    if (normal.z > .55f) state.grounded = true;
    state.peakImpactSpeed = std::max(state.peakImpactSpeed,
        std::max(0.0f, -dot(state.nodes[index].velocity, normal)));
}

inline void projectContacts(State& state, const StorylandNativeWorld* world,
    const std::array<Point, maximumNodes>& origins, const AdditionalSweep& additional,
    std::array<Point, maximumNodes>& normals, std::array<bool, maximumNodes>& touching,
    uint32_t pinned, bool segments) {
    for (uint32_t index = 0; index < state.nodes.size(); ++index) {
        auto& node = state.nodes[index];
        if (!node.enabled) continue;
        const float radius = node.radius / std::sqrt(std::max(1.0f, state.stretch));
        const auto contact = sweepSphere(world, origins[index], node.position, radius, additional);
        node.position = contact.position;
        recordContact(state, index, contact, normals, touching);
    }
    if (!segments) return;
    for (const auto& link : state.links) {
        if (!link.structural || !state.nodes[link.first].enabled || !state.nodes[link.second].enabled) continue;
        auto& first = state.nodes[link.first];
        auto& second = state.nodes[link.second];
        const float radius = std::min(first.radius, second.radius) /
            std::sqrt(std::max(1.0f, state.stretch));
        const float distance = length(subtract(second.position, first.position));
        const unsigned samples = unsigned(std::clamp(std::ceil(distance / std::max(.04f, radius*1.4f)), 1.0f, 18.0f));
        for (unsigned sample = 1; sample < samples; ++sample) {
            const float weight = float(sample) / float(samples);
            const auto from = add(multiply(origins[link.first], 1-weight), multiply(origins[link.second], weight));
            const auto to = add(multiply(first.position, 1-weight), multiply(second.position, weight));
            const auto contact = sweepSphere(world, from, to, radius, additional);
            const auto offset = subtract(contact.position, to);
            if (length(offset) < .000001f) continue;
            const float aw = nodeWeight(state, link.first, pinned) * (1-weight);
            const float bw = nodeWeight(state, link.second, pinned) * weight;
            const float total = aw*(1-weight) + bw*weight;
            if (total <= 0) continue;
            const auto moveEnd = [&](Node& node, uint32_t index, float amount) {
                if (amount == 0) return;
                const auto destination = add(node.position, limited(multiply(offset, amount / total), .2f));
                const auto corrected = sweepSphere(world, node.position, destination,
                    node.radius/std::sqrt(std::max(1.0f, state.stretch)), additional);
                node.position = corrected.position;
                recordContact(state, index, contact, normals, touching);
                recordContact(state, index, corrected, normals, touching);
            };
            moveEnd(first, link.first, aw);
            moveEnd(second, link.second, bw);
        }
    }
}

inline bool recoverySpace(State& state, const StorylandNativeWorld* world,
    const AdditionalSweep& additional) {
    if (!world || state.pelvisNode >= state.nodes.size()) return false;
    const auto pelvis = state.nodes[state.pelvisNode].position;
    float low = pelvis.z, high = pelvis.z;
    for (const auto& node : state.nodes) if (node.enabled) {
        low = std::min(low, node.position.z-node.radius);
        high = std::max(high, node.position.z+node.radius);
    }
    for (float radius : {0.0f, .25f, .5f, .75f}) {
        const unsigned directions = radius == 0 ? 1 : 8;
        for (unsigned direction = 0; direction < directions; ++direction) {
            const float angle = float(direction)*.7853981633974483f;
            const float x = pelvis.x+std::cos(angle)*radius;
            const float y = pelvis.y+std::sin(angle)*radius;
            uint8_t surface = 0;
            Point normal;
            const Point top{x, y, high+.25f}, bottom{x, y, low-1.5f};
            const float fraction = storylandTraceNativeGround(*world, top, bottom, surface, &normal);
            if (!(fraction >= 0 && fraction < 1) || normal.z < .55f) continue;
            const Point standing{x, y, top.z+(bottom.z-top.z)*fraction+.015f};
            if (!storylandNativeBodyClear(*world, standing, storylandNativeCharacterBody())) continue;
            if (radius > 0) {
                const Point raised{x, y, pelvis.z};
                const auto passage = sweepSphere(world, pelvis, raised, .18f, additional);
                if (!passage.clear || !finite(passage.position) ||
                    length(subtract(passage.position, raised)) > .025f) continue;
            }
            bool clear = true;
            if (additional) for (float height : {.35f, .8f, 1.25f, 1.55f}) {
                const Point center{x, y, standing.z+height};
                const auto contact = additional(center, center, .28f);
                if (!contact.clear || contact.blocked || contact.recovered ||
                    !finite(contact.position) || length(subtract(contact.position, center)) > .005f) {
                    clear = false;
                    break;
                }
            }
            if (!clear) continue;
            state.recoveryPosition = standing;
            return true;
        }
    }
    return false;
}

inline AdvanceResult advance(State& state, const StorylandNativeWorld* world,
    float seconds, const Control& control, const AdditionalSweep& additional = {}) {
    AdvanceResult output;
    output.entityPosition = state.entityPosition;
    output.recoveryPosition = state.recoveryPosition;
    output.active = state.active;
    output.failed = state.failed;
    if (!state.active || state.failed || !std::isfinite(seconds) || seconds <= 0) return output;
    if (state.nodes.empty() || state.nodes.size() > maximumNodes || state.pelvisNode >= state.nodes.size()) {
        state.active = false; state.failed = true;
        output.active = false; output.failed = true;
        return output;
    }
    const float frame = std::min(seconds, .1f);
    const bool held = control.held && finite(control.target);
    if (held && state.recovering) {
        state.recovering = false;
        state.recoverySeconds = 0;
        state.sleeping = false;
    }
    state.held = held;
    state.akira = held && control.akira;
    state.peakImpactSpeed = 0;
    if (state.recovering) {
        state.recoverySeconds += frame;
        if (state.recoverySeconds >= state.recoveryDuration) {
            state.active = state.requested = state.recovering = false;
            state.recovered = true;
            state.entityPosition = state.recoveryPosition;
        }
        output.entityPosition = state.entityPosition;
        output.active = state.active;
        return output;
    }
    uint32_t pinned = held ? nodeForTag(state, control.grabBoneId) : UINT32_MAX;
    if (held && (pinned >= state.nodes.size() || !state.nodes[pinned].enabled)) pinned = state.pelvisNode;
    if (held) { state.sleeping = false; state.quietSeconds = 0; state.releasedSeconds = 0; }
    if (state.sleeping) {
        for (const auto& node : state.nodes) if (node.enabled) {
            const auto contact = sweepSphere(world, node.position, node.position, node.radius, additional);
            if (!finite(contact.position) || length(subtract(contact.position, node.position)) > .001f) {
                state.sleeping = false;
                break;
            }
        }
    }
    state.accumulator = std::min(state.accumulator + frame, double(simulationStep*maximumSubsteps));
    unsigned steps = std::min(maximumSubsteps, unsigned(state.accumulator / simulationStep));
    if (steps == 0) return output;
    const Point anchorStart = state.lastTargetValid ? state.lastTarget :
        held ? state.nodes[pinned].position : Point{};
    const float speed = std::isfinite(control.motionSpeed) ? std::clamp(control.motionSpeed, 0.0f, 80.0f) : 0;
    for (unsigned stepIndex = 0; stepIndex < steps; ++stepIndex) {
        state.accumulator -= simulationStep;
        state.age += simulationStep;
        if (!held) state.releasedSeconds += simulationStep;
        const float targetStretch = state.akira ? 1 + (maximumStretch-1)*std::clamp((speed-1.5f)/20.0f, 0.0f, 1.0f) : 1;
        state.stretch += (targetStretch-state.stretch) * (1-std::exp(-6.0f*simulationStep));
        state.stretch = std::clamp(state.stretch, 1.0f, maximumStretch);
        if (state.akira) {
            const auto motion = subtract(control.target, anchorStart);
            if (length(motion) > .02f) state.stretchAxis = normalized(add(
                multiply(state.stretchAxis, .92f), multiply(normalized(motion), .08f)));
        }
        state.strain = state.akira ? std::clamp((state.stretch-1.7f)/(maximumStretch-1.7f), 0.0f, 1.0f) *
            std::clamp(speed/18.0f, 0.0f, 1.0f) : 0;
        if (state.sleeping) continue;
        state.grounded = false;
        std::array<Point, maximumNodes> accepted{}, normals{};
        std::array<bool, maximumNodes> touching{};
        for (uint32_t index = 0; index < state.nodes.size(); ++index) {
            auto& node = state.nodes[index];
            accepted[index] = node.previous = node.position;
            if (!node.enabled || index == pinned) continue;
            node.velocity.z -= 9.81f*simulationStep;
            node.velocity = limited(multiply(node.velocity, std::exp(-.45f*simulationStep)), 35.0f);
            node.position = add(node.position, multiply(node.velocity, simulationStep));
        }
        if (held) {
            const float weight = float(stepIndex+1)/float(steps);
            const Point target = add(anchorStart, multiply(subtract(control.target, anchorStart), weight));
            auto& node = state.nodes[pinned];
            const Point desired = add(node.position,
                limited(subtract(target, node.position), (state.akira ? 28.0f : 18.0f)*simulationStep));
            const auto contact = sweepSphere(world, node.position, desired,
                node.radius/std::sqrt(state.stretch), additional);
            node.position = contact.position;
            recordContact(state, pinned, contact, normals, touching);
        }
        projectContacts(state, world, accepted, additional, normals, touching, pinned, false);
        for (auto& link : state.links) link.lambda = 0;
        for (unsigned iteration = 0; iteration < 8; ++iteration) {
            for (uint32_t index = 0; index < state.nodes.size(); ++index) accepted[index] = state.nodes[index].position;
            for (auto& link : state.links) solveLink(state, link, pinned, simulationStep);
            for (const auto& joint : state.joints) solveJoint(state, joint, pinned);
            solveSelfContacts(state, pinned);
            projectContacts(state, world, accepted, additional, normals, touching, pinned, iteration >= 6);
        }
        float fastest = 0;
        bool valid = true;
        for (uint32_t index = 0; index < state.nodes.size(); ++index) {
            auto& node = state.nodes[index];
            if (!node.enabled) continue;
            if (!finite(node.position) || length(subtract(node.position, node.previous)) > 2.0f) {
                node.position = node.previous;
                node.velocity = {};
                valid = false;
                continue;
            }
            node.velocity = limited(multiply(subtract(node.position, node.previous), 1/simulationStep), 35.0f);
            if (touching[index]) {
                const float inward = std::min(0.0f, dot(node.velocity, normals[index]));
                node.velocity = subtract(node.velocity, multiply(normals[index], inward));
                node.velocity = multiply(node.velocity, normals[index].z > .55f ? .78f : .92f);
            }
            fastest = std::max(fastest, length(node.velocity));
        }
        if (!valid) { state.quietSeconds = 0; state.strain = 0; }
        if (!held && state.grounded && fastest < .22f && state.stretch < 1.05f)
            state.quietSeconds += simulationStep;
        else state.quietSeconds = 0;
        if (!held && state.quietSeconds > .75f) {
            state.sleeping = true;
            for (auto& node : state.nodes) node.velocity = {};
        }
    }
    state.lastTargetValid = held;
    if (held) state.lastTarget = control.target;
    state.entityPosition = add(state.initialEntityPosition,
        subtract(state.nodes[state.pelvisNode].position, state.initialPelvis));
    output.entityPosition = state.entityPosition;
    output.strain = state.strain;
    output.impactSpeed = state.peakImpactSpeed;
    output.settled = state.sleeping || state.quietSeconds > .3f;
    output.recoveryReady = !state.fatal && !held && state.releasedSeconds > .65f &&
        output.settled && state.stretch < 1.08f && recoverySpace(state, world, additional);
    output.recoveryPosition = state.recoveryPosition;
    return output;
}

}
