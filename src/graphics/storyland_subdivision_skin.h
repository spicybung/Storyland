#pragma once

#include "src/leeds/leeds_model.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>

// Vertices duplicated for UVs can share a position only when they will also
// follow the same bones. Otherwise a posed joint is pulled toward its seam.
struct StorylandSubdivisionSkinKey {
    using Influence = std::pair<uint64_t, uint32_t>;
    std::array<Influence, StorylandModelSkinWeights::MaxInfluences> influences{};
    uint32_t influenceCount = 0;
    size_t unresolvedVertex = 0;

    bool operator<(const StorylandSubdivisionSkinKey& other) const {
        if (unresolvedVertex != other.unresolvedVertex)
            return unresolvedVertex < other.unresolvedVertex;
        if (influenceCount != other.influenceCount)
            return influenceCount < other.influenceCount;
        return influences < other.influences;
    }
};

inline StorylandSubdivisionSkinKey storylandSubdivisionSkinKey(
    const StorylandModelSkinWeights* weights, size_t vertexIndex) {
    StorylandSubdivisionSkinKey result;
    if (!weights || !weights->valid || weights->influenceCount == 0) return result;
    if (weights->influenceCount > StorylandModelSkinWeights::MaxInfluences) {
        result.unresolvedVertex = vertexIndex + 1;
        return result;
    }
    std::array<std::pair<uint64_t, double>, StorylandModelSkinWeights::MaxInfluences> combined{};
    uint32_t count = 0;
    double total = 0.0;
    for (uint32_t index = 0; index < weights->influenceCount; ++index) {
        const auto& influence = weights->influences[index];
        if (!std::isfinite(influence.weight) || influence.weight < 0.0f) {
            result.unresolvedVertex = vertexIndex + 1;
            return result;
        }
        if (influence.weight == 0.0f) continue;
        if (influence.boneIndex == UINT32_MAX && influence.rawMatrixIndex == UINT32_MAX) {
            result.unresolvedVertex = vertexIndex + 1;
            return result;
        }
        // Native PSP/PS2 pose evaluation can use the raw palette rather than
        // boneIndex. Both must match before duplicate controls can be welded.
        const uint64_t bone = (uint64_t(influence.boneIndex) << 32) | influence.rawMatrixIndex;
        uint32_t slot = 0;
        while (slot < count && combined[slot].first != bone) ++slot;
        if (slot == count) combined[count++] = {bone, 0.0};
        combined[slot].second += double(influence.weight);
        total += double(influence.weight);
    }
    if (!(total > 0.0) || !std::isfinite(total)) {
        result.unresolvedVertex = vertexIndex + 1;
        return result;
    }
    std::sort(combined.begin(), combined.begin() + count,
        [](const auto& left, const auto& right) { return left.first < right.first; });
    for (uint32_t index = 0; index < count; ++index) {
        const auto quantized = uint32_t(std::llround(combined[index].second / total * 1000000.0));
        if (quantized) result.influences[result.influenceCount++] = {combined[index].first, quantized};
    }
    return result;
}
