#pragma once
#include "src/re/shared/peds/RagdollSolver.h"
#include "src/leeds/leeds_model.h"
#include "src/leeds/leeds_skin_binding.h"
#include "src/storyland/storyland_mobile_animation.h"
#include "src/storyland/storyland_play_test.h"
#include <string>

namespace StorylandRagdoll {

inline uint8_t partForBone(const std::vector<StorylandModelBone>& bones, uint32_t bone) {
    constexpr std::array<uint32_t, 5> roots{32, 22, 41, 51, 5};
    for (size_t depth = 0; bone < bones.size() && depth < bones.size(); ++depth) {
        for (uint32_t part = 0; part < roots.size(); ++part)
            if (bones[bone].boneId == roots[part]) return uint8_t(1u << part);
        bone = bones[bone].parentIndex;
    }
    return 0;
}

inline uint32_t primaryChildTag(uint32_t tag) {
    switch (tag) {
    case 1: return 2;
    case 2: return 3;
    case 3: return 4;
    case 4: return 5;
    case 32: return 33;
    case 33: return 34;
    case 22: return 23;
    case 23: return 24;
    case 41: return 42;
    case 42: return 43;
    case 51: return 52;
    case 52: return 53;
    default: return UINT32_MAX;
    }
}

inline void addLink(State& state, uint32_t firstTag, uint32_t secondTag,
    bool structural, float compliance, float stretchWeight) {
    const auto first = nodeForTag(state, firstTag), second = nodeForTag(state, secondTag);
    if (first >= state.nodes.size() || second >= state.nodes.size() || first == second) return;
    for (const auto& link : state.links)
        if ((link.first == first && link.second == second) ||
            (link.first == second && link.second == first)) return;
    const float distance = length(subtract(state.nodes[second].rest, state.nodes[first].rest));
    if (!std::isfinite(distance) || distance < .003f || distance > 2.5f) return;
    Link link;
    link.first = uint16_t(first); link.second = uint16_t(second);
    link.length = distance;
    link.structural = structural;
    link.compliance = compliance;
    link.stretchWeight = stretchWeight;
    state.links.push_back(link);
}

inline bool begin(State& state, const StorylandModelFile& model,
    const std::vector<StorylandModelPoint>& points, const std::vector<Matrix>& frames,
    const Matrix& actorRoot, const Point& entityPosition, uint8_t removedMask,
    std::string& error) {
    const auto reject = [&](const char* reason) {
        state.active = state.requested = false;
        state.failed = true;
        error = reason;
        return false;
    };
    const auto& bones = model.armatureBones();
    if (bones.empty() || frames.size() != bones.size() ||
        points.size() != model.previewPoints().size() || points.empty() ||
        !finite(entityPosition) || !finite(actorRoot))
        return reject("Ragdoll needs a complete native skinned pedestrian pose.");
    Matrix inverseRoot;
    if (!inverse(actorRoot, inverseRoot)) return reject("Ragdoll actor transform is singular.");
    StorylandSkinBoneBinding binding;
    if (!storylandResolveSkinBoneBinding(model, binding, error)) {
        state.active = state.requested = false; state.failed = true;
        return false;
    }
    State initial;
    initial.requested = true;
    initial.fatal = state.fatal;
    initial.modelId = state.modelId;
    initial.area = state.area;
    initial.initialVelocity = finite(state.initialVelocity) ? limited(state.initialVelocity, 25) : Point{};
    initial.removedMask = removedMask;
    initial.sourcePoints = model.previewPoints().data();
    initial.sourcePointCount = model.previewPoints().size();
    initial.initialEntityPosition = initial.entityPosition = entityPosition;
    initial.restFrames.reserve(frames.size());
    for (const auto& frame : frames) {
        const auto worldFrame = product(actorRoot, frame);
        Matrix inverseFrame;
        if (!finite(worldFrame) || !inverse(worldFrame, inverseFrame))
            return reject("Ragdoll native bone pose contains an invalid transform.");
        initial.restFrames.push_back(worldFrame);
    }
    constexpr std::array<uint32_t, 17> simulated{1, 2, 3, 4, 5, 32, 33, 34, 22, 23, 24, 41, 42, 43, 51, 52, 53};
    for (uint32_t tag : simulated) {
        uint32_t bone = UINT32_MAX;
        for (uint32_t index = 0; index < bones.size(); ++index)
            if (bones[index].boneId == tag) { bone = index; break; }
        if (bone >= bones.size()) return reject("Ragdoll native pedestrian is missing a required joint.");
        Node node;
        node.bone = bone; node.tag = tag;
        node.rest = node.position = node.previous = position(initial.restFrames[bone]);
        node.velocity = initial.initialVelocity;
        node.partMask = partForBone(bones, bone);
        node.enabled = (node.partMask & removedMask) == 0;
        if (tag == 1 || tag == 2 || tag == 3) { node.radius = .20f; node.inverseMass = .18f; }
        else if (tag == 4) { node.radius = .105f; node.inverseMass = .6f; }
        else if (tag == 5) { node.radius = .16f; node.inverseMass = .4f; }
        else if (tag == 41 || tag == 51) { node.radius = .125f; node.inverseMass = .33f; }
        else if (tag == 42 || tag == 52) { node.radius = .10f; node.inverseMass = .5f; }
        else if (tag == 43 || tag == 53) { node.radius = .095f; node.inverseMass = .8f; }
        else if (tag == 34 || tag == 24) { node.radius = .075f; node.inverseMass = 1.2f; }
        else { node.radius = .095f; node.inverseMass = .8f; }
        initial.nodes.push_back(node);
    }
    initial.pelvisNode = nodeForTag(initial, 1);
    initial.initialPelvis = initial.nodes[initial.pelvisNode].position;
    for (const auto& node : initial.nodes)
        if (!finite(node.position) || length(subtract(node.position, initial.initialPelvis)) > 3.5f)
            return reject("Ragdoll native pedestrian has invalid joint proportions.");
    initial.boneNodes.assign(bones.size(), UINT32_MAX);
    for (uint32_t bone = 0; bone < bones.size(); ++bone) {
        uint32_t ancestor = bone;
        for (size_t depth = 0; ancestor < bones.size() && depth < bones.size(); ++depth) {
            for (uint32_t index = 0; index < initial.nodes.size(); ++index)
                if (initial.nodes[index].bone == ancestor) { initial.boneNodes[bone] = index; break; }
            if (initial.boneNodes[bone] != UINT32_MAX) break;
            ancestor = bones[ancestor].parentIndex;
        }
        if (initial.boneNodes[bone] == UINT32_MAX) initial.boneNodes[bone] = initial.pelvisNode;
    }
    for (const auto& node : initial.nodes) {
        uint32_t parent = bones[node.bone].parentIndex;
        for (size_t depth = 0; parent < bones.size() && depth < bones.size(); ++depth) {
            const auto parentNode = initial.boneNodes[parent];
            if (parentNode < initial.nodes.size() && initial.nodes[parentNode].bone == parent) {
                const bool torso = node.tag <= 5;
                addLink(initial, initial.nodes[parentNode].tag, node.tag, true,
                    torso ? .0000002f : .0000008f, torso ? .55f : 1.0f);
                break;
            }
            parent = bones[parent].parentIndex;
        }
    }
    // Leeds attaches the thighs to the hierarchy root rather than the pelvis.
    // Their physical hip joints still belong to the pelvis body.
    addLink(initial, 1, 41, true, .0000002f, .55f);
    addLink(initial, 1, 51, true, .0000002f, .55f);
    for (const auto& pair : std::array<std::array<uint32_t, 2>, 12>{{
        {32,22},{41,51},{1,3},{2,32},{2,22},{4,32},{4,22},
        {3,41},{3,51},{32,51},{22,41},{1,4}}})
        addLink(initial, pair[0], pair[1], false, .0000004f, .55f);
    for (const auto& tags : std::array<std::array<uint32_t, 3>, 4>{{
        {32,33,34},{22,23,24},{41,42,43},{51,52,53}}}) {
        Joint joint;
        joint.first = uint16_t(nodeForTag(initial, tags[0]));
        joint.middle = uint16_t(nodeForTag(initial, tags[1]));
        joint.last = uint16_t(nodeForTag(initial, tags[2]));
        const auto first = initial.nodes[joint.first].rest;
        const auto middle = initial.nodes[joint.middle].rest;
        const auto last = initial.nodes[joint.last].rest;
        joint.firstLength = length(subtract(first, middle));
        joint.lastLength = length(subtract(last, middle));
        const auto axis = normalized(subtract(last, first));
        const auto projected = add(first, multiply(axis, dot(subtract(middle, first), axis)));
        const auto natural = subtract(middle, projected);
        const auto forward = vector(torsoBasis(initial, true), {0, 1, 0});
        joint.pole = normalized(natural, tags[0] >= 41 ? forward : multiply(forward, -1));
        joint.maximumCosine = tags[0] >= 41 ? .78f : .88f;
        initial.joints.push_back(joint);
    }
    std::array<std::vector<float>, maximumNodes> radii;
    const auto& weights = model.previewSkinWeights();
    for (size_t vertex = 0; vertex < points.size() && vertex < weights.size(); ++vertex) {
        if (!weights[vertex].valid) continue;
        uint32_t dominant = UINT32_MAX;
        float greatest = 0;
        for (uint32_t influence = 0; influence < std::min(weights[vertex].influenceCount,
            StorylandModelSkinWeights::MaxInfluences); ++influence) {
            const auto& item = weights[vertex].influences[influence];
            if (item.weight > greatest) { greatest = item.weight; dominant = binding.boneIndex(item); }
        }
        if (dominant >= initial.boneNodes.size()) continue;
        const auto index = initial.boneNodes[dominant];
        const auto& node = initial.nodes[index];
        const auto child = nodeForTag(initial, primaryChildTag(node.tag));
        const auto end = child < initial.nodes.size() ? initial.nodes[child].rest : node.rest;
        const auto segment = subtract(end, node.rest);
        const auto posed = transform(actorRoot, {points[vertex].x, points[vertex].y, points[vertex].z});
        const float size = dot(segment, segment);
        const float fraction = size > .000001f ?
            std::clamp(dot(subtract(posed, node.rest), segment)/size, 0.0f, 1.0f) : 0;
        const float distance = length(subtract(posed, add(node.rest, multiply(segment, fraction))));
        if (std::isfinite(distance) && distance < .7f) radii[index].push_back(distance);
    }
    for (size_t index = 0; index < initial.nodes.size(); ++index) {
        auto& samples = radii[index];
        if (samples.empty()) continue;
        const size_t percentile = (samples.size()-1)*95/100;
        std::nth_element(samples.begin(), samples.begin()+percentile, samples.end());
        auto& node = initial.nodes[index];
        const float maximum = node.tag <= 3 ? .38f : node.tag == 5 ? .23f : .22f;
        node.radius = std::clamp(std::max(node.radius, samples[percentile]+.01f), .06f, maximum);
    }
    if (initial.fatal && length(initial.initialVelocity) < .5f) {
        const auto forward = vector(torsoBasis(initial, true), {0, 1, 0});
        for (auto& node : initial.nodes)
            if (node.tag <= 5) node.velocity = add(node.velocity,
                multiply(forward, .18f+std::max(0.0f, node.rest.z-initial.initialPelvis.z)*.4f));
    }
    initial.active = true;
    state = std::move(initial);
    error.clear();
    return true;
}

inline bool sample(State& state, const StorylandModelFile& model, const Matrix& actorRoot,
    std::vector<StorylandModelPoint>& points, std::vector<Matrix>& frames, std::string& error) {
    if (!state.active || state.failed) return false;
    const auto& bones = model.armatureBones();
    if (state.sourcePoints != model.previewPoints().data() || state.sourcePointCount != model.previewPoints().size() ||
        state.restFrames.size() != bones.size() || state.boneNodes.size() != bones.size()) {
        state.active = false; state.failed = true;
        error = "Ragdoll model changed before its native pose was released.";
        return false;
    }
    Matrix inverseRoot;
    if (!inverse(actorRoot, inverseRoot)) { error = "Ragdoll render transform is singular."; return false; }
    const auto core = torsoRotation(state);
    std::array<Matrix, maximumNodes> orientations;
    for (uint32_t index = 0; index < state.nodes.size(); ++index) {
        const auto& node = state.nodes[index];
        Matrix rotation = core;
        auto child = nodeForTag(state, primaryChildTag(node.tag));
        if (child < state.nodes.size() && state.nodes[child].enabled && node.enabled) {
            const auto original = subtract(state.nodes[child].rest, node.rest);
            const auto current = subtract(state.nodes[child].position, node.position);
            const auto correction = rotationBetween(vector(core, original), current);
            rotation = product(correction, core);
            if (state.stretch > 1.005f && length(original) > .01f) {
                const float stretch = std::clamp(length(current)/length(original), 1.0f, maximumStretch);
                rotation = product(axisStretch(current, stretch, 1/std::sqrt(stretch)), rotation);
            }
        } else {
            const uint32_t parent = bones[node.bone].parentIndex;
            if (parent < state.boneNodes.size()) {
                const uint32_t parentNode = state.boneNodes[parent];
                if (parentNode < index) rotation = orientations[parentNode];
            }
        }
        orientations[index] = rotation;
    }
    std::vector<Matrix> output(bones.size());
    const float fraction = state.recovering ? std::clamp(state.recoverySeconds /
        std::max(.001f, std::min(.35f, state.recoveryDuration*.35f)), 0.0f, 1.0f) : 0;
    const float recoveryWeight = fraction*fraction*(3-2*fraction);
    for (uint32_t bone = 0; bone < bones.size(); ++bone) {
        const uint32_t index = state.boneNodes[bone];
        const auto& node = state.nodes[index];
        const auto& orientation = orientations[index];
        Matrix world = product(orientation, state.restFrames[bone]);
        const auto origin = add(node.position, vector(orientation,
            subtract(position(state.restFrames[bone]), node.rest)));
        world[12] = origin.x; world[13] = origin.y; world[14] = origin.z;
        if (state.recovering && frames.size() == bones.size())
            world = blendFrame(world, product(actorRoot, frames[bone]), recoveryWeight);
        output[bone] = product(inverseRoot, world);
        if (!finite(output[bone])) { error = "Ragdoll generated an invalid native bone frame."; return false; }
    }
    std::vector<StorylandModelPoint> skinned;
    if (!storylandSkinSampledBoneFrames(model, output, skinned, error)) return false;
    points = std::move(skinned);
    frames = std::move(output);
    error.clear();
    return true;
}

inline bool sampleRecoveryPose(State& state, StorylandPlayTestAnimation& animation,
    const StorylandModelFile& model, std::vector<StorylandModelPoint>& points,
    std::vector<Matrix>& frames, std::string& error) {
    if (!state.recovering || state.fatal) return false;
    const auto forward = vector(torsoBasis(state, false), {0, 1, 0});
    int32_t association = forward.z < 0 ? 135 : 132;
    float duration = animation.retailAnimationDuration(association, 0);
    if (!std::isfinite(duration) || duration <= 0) {
        association = association == 132 ? 135 : 132;
        duration = animation.retailAnimationDuration(association, 0);
    }
    if (!std::isfinite(duration) || duration <= 0) return false;
    state.recoveryDuration = std::clamp(duration+.08f, .65f, 5.0f);
    return animation.sampleRetailAnimationId(model, association,
        std::clamp(state.recoverySeconds, 0.0f, std::max(0.0f, duration-.001f)),
        points, error, 0, &frames);
}

inline bool apply(State& state, const StorylandModelFile& model, const Matrix& actorRoot,
    const Point& entityPosition, uint8_t removedMask, std::vector<StorylandModelPoint>& points,
    std::vector<Matrix>& frames, std::string& error) {
    if ((!state.requested && !state.active) || state.failed || state.recovered) return false;
    if (!state.active && !begin(state, model, points, frames, actorRoot, entityPosition, removedMask, error)) return false;
    removeParts(state, removedMask);
    return sample(state, model, actorRoot, points, frames, error);
}

}
