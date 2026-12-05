#pragma once

#include "src/leeds/leeds_model.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

struct StorylandSkinBoneBinding {
    std::vector<uint32_t> paletteBones;
    bool nativeRawIndices = false;
    bool pspRawIndices = false;

    uint32_t paletteIndex(const StorylandModelSkinInfluence& influence) const {
        if (!nativeRawIndices) return influence.boneIndex;
        if (pspRawIndices) return influence.rawMatrixIndex;
        if (influence.rawMatrixIndex == UINT32_MAX || (influence.rawMatrixIndex & 3u))
            return UINT32_MAX;
        return influence.rawMatrixIndex / 4u;
    }

    uint32_t boneIndex(const StorylandModelSkinInfluence& influence) const {
        const uint32_t index = paletteIndex(influence);
        return index < paletteBones.size() ? paletteBones[index] : UINT32_MAX;
    }
};

inline bool storylandResolveSkinBoneBinding(const StorylandModelFile& model,
    StorylandSkinBoneBinding& binding, std::string& error,
    bool strictNative = false, size_t paletteCount = 0) {
    binding = {};
    const auto& bones = model.armatureBones();
    if (bones.empty() || (strictNative && (paletteCount == 0 || paletteCount != bones.size()))) {
        error = "The model's skin has no complete bone hierarchy.";
        return false;
    }
    const bool direct = model.skinWeightsUseBoneIndices();
    const bool jaw = std::any_of(bones.begin(), bones.end(), [](const auto& bone) {
        std::string name;
        for (char letter : bone.name) {
            if (letter >= 'A' && letter <= 'Z') letter = char(letter - 'A' + 'a');
            if (letter != ' ' && letter != '_' && letter != '-' && letter != '~') name += letter;
        }
        if (name.compare(0, 5, "bip01") == 0) name.erase(0, 5);
        return name == "jaw";
    });
    static constexpr std::array<uint32_t, 25> withJaw{
        0, 1, 2, 3, 4, 5, 8, 31, 32, 33, 34, 35, 21, 22, 23, 24, 25, 41, 42, 43, 54, 51, 52, 53, 55};
    static constexpr std::array<uint32_t, 24> withoutJaw{
        0, 1, 2, 3, 4, 5, 31, 32, 33, 34, 35, 21, 22, 23, 24, 25, 41, 42, 43, 54, 51, 52, 53, 55};
    const size_t fallbackCount = model.modelKind() == StorylandModelKind::CutsceneModel ?
        bones.size() : jaw ? withJaw.size() : withoutJaw.size();
    const size_t count = strictNative ? paletteCount : direct ? bones.size() :
        paletteCount ? paletteCount : fallbackCount;
    binding.nativeRawIndices = strictNative;
    binding.pspRawIndices = model.hasNativePspSkinPalette();
    binding.paletteBones.assign(count, UINT32_MAX);
    if (!strictNative && direct) {
        for (size_t index = 0; index < count; ++index)
            binding.paletteBones[index] = uint32_t(index);
    } else {
        for (size_t bone = 0; bone < bones.size(); ++bone) {
            const uint32_t ordinal = strictNative ? bones[bone].retailHierarchyOrdinal : bones[bone].nodeId;
            if (ordinal < count && binding.paletteBones[ordinal] == UINT32_MAX)
                binding.paletteBones[ordinal] = uint32_t(bone);
        }
    }
    for (size_t index = 0; index < count; ++index) {
        if (binding.paletteBones[index] != UINT32_MAX) continue;
        if (strictNative) {
            error = "The model's skin matrix ordinal is unresolved.";
            binding = {};
            return false;
        }
        if (index >= (jaw ? withJaw.size() : withoutJaw.size())) continue;
        const uint32_t id = jaw ? withJaw[index] : withoutJaw[index];
        for (size_t bone = 0; bone < bones.size(); ++bone) {
            if (bones[bone].boneId == id) {
                binding.paletteBones[index] = uint32_t(bone);
                break;
            }
        }
    }
    error.clear();
    return true;
}
