#pragma once

#include "src/leeds/leeds_skin_binding.h"
#include "src/storyland/storyland_cheats.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

inline float storylandHeadCheatScale(const StorylandCheatSettings& cheats) {
    if (cheats.bobblehead) return 1.8f;
    if (cheats.tinyHeads) return 0.45f;
    return 1.0f;
}

inline std::string storylandHeadBoneName(const std::string& input) {
    std::string name;
    for (unsigned char letter : input) {
        if (letter >= 'A' && letter <= 'Z') letter = static_cast<unsigned char>(letter - 'A' + 'a');
        if (letter != ' ' && letter != '_' && letter != '-' && letter != '~') name.push_back(char(letter));
    }
    if (name.compare(0, 5, "bip01") == 0) name.erase(0, 5);
    return name;
}

inline bool storylandScaleHeadGeometry(const std::vector<StorylandModelBone>& bones,
    const std::vector<StorylandModelSkinWeights>& skin, const StorylandSkinBoneBinding& binding,
    const std::vector<StorylandModelPoint>& source, float scale,
    std::vector<StorylandModelPoint>& output) {
    if (scale == 1.0f || !std::isfinite(scale) || scale <= 0.0f ||
        source.empty() || skin.size() != source.size() || bones.empty()) return false;

    size_t head = bones.size();
    for (size_t index = 0; index < bones.size(); ++index) {
        if (storylandHeadBoneName(bones[index].name) == "head") { head = index; break; }
    }
    if (head == bones.size()) {
        bool torso = false, neck = false;
        for (const auto& bone : bones) {
            torso |= bone.boneId == 3;
            neck |= bone.boneId == 4;
        }
        if (torso && neck) for (size_t index = 0; index < bones.size(); ++index) {
            if (bones[index].boneId == 5) { head = index; break; }
        }
    }
    if (head == bones.size()) return false;

    std::vector<bool> headBones(bones.size(), false);
    headBones[head] = true;
    for (size_t index = 0; index < bones.size(); ++index) {
        size_t current = index;
        for (size_t depth = 0; depth < bones.size() && current < bones.size(); ++depth) {
            if (current == head) { headBones[index] = true; break; }
            const uint32_t parent = bones[current].parentIndex;
            if (parent == current || parent == UINT32_MAX) break;
            current = parent;
        }
        if (storylandHeadBoneName(bones[index].name) == "jaw") headBones[index] = true;
    }

    std::vector<float> influence(source.size(), 0.0f);
    double x = 0.0, y = 0.0, z = 0.0, count = 0.0;
    for (size_t index = 0; index < source.size(); ++index) {
        if (!skin[index].valid) continue;
        float total = 0.0f, headWeight = 0.0f;
        for (uint32_t item = 0; item < std::min(skin[index].influenceCount,
            StorylandModelSkinWeights::MaxInfluences); ++item) {
            const auto& weight = skin[index].influences[item];
            if (!std::isfinite(weight.weight) || weight.weight <= 0.0f) continue;
            total += weight.weight;
            const uint32_t bone = binding.boneIndex(weight);
            if (bone < headBones.size() && headBones[bone]) headWeight += weight.weight;
        }
        if (total <= 0.0f) continue;
        const float amount = std::clamp(headWeight / total, 0.0f, 1.0f);
        influence[index] = amount;
        if (amount <= 0.0f) continue;
        const auto& point = source[index];
        if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z)) return false;
        x += point.x * amount; y += point.y * amount; z += point.z * amount; count += amount;
    }
    if (count <= 0.0) return false;
    x /= count; y /= count; z /= count;
    output = source;
    for (size_t index = 0; index < output.size(); ++index) {
        const float amount = influence[index] * (scale - 1.0f);
        output[index].x += float((source[index].x - x) * amount);
        output[index].y += float((source[index].y - y) * amount);
        output[index].z += float((source[index].z - z) * amount);
    }
    return true;
}

inline bool storylandApplyHeadCheat(const StorylandModelFile& model,
    const std::vector<StorylandModelPoint>& source, float scale,
    std::vector<StorylandModelPoint>& output) {
    if (scale == 1.0f || (model.modelKind() != StorylandModelKind::PedModel &&
        model.modelKind() != StorylandModelKind::CutsceneModel)) return false;
    StorylandSkinBoneBinding binding;
    std::string error;
    if (!storylandResolveSkinBoneBinding(model, binding, error)) return false;
    return storylandScaleHeadGeometry(model.armatureBones(), model.previewSkinWeights(),
        binding, source, scale, output);
}
