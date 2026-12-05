#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

struct StorylandVcsPauseFooterLayout {
    std::vector<float> offsets;
    float scale = 0.0f;
};

inline StorylandVcsPauseFooterLayout storylandVcsPauseFooterLayout(
    float availableWidth, const std::vector<float>& widths, float preferredSpacing) {
    StorylandVcsPauseFooterLayout result;
    result.offsets.resize(widths.size());
    if (!std::isfinite(availableWidth) || availableWidth <= 0.0f || widths.empty()) return result;
    if (!std::isfinite(preferredSpacing) || preferredSpacing < 0.0f) preferredSpacing = 0.0f;
    float contentWidth = preferredSpacing * float(widths.size() - 1);
    for (const float width : widths) {
        if (!std::isfinite(width) || width < 0.0f) return result;
        contentWidth += width;
    }
    if (!std::isfinite(contentWidth) || contentWidth <= 0.0f) return result;
    result.scale = std::min(1.0f, availableWidth / contentWidth);
    float position = (availableWidth - contentWidth * result.scale) * 0.5f;
    for (std::size_t index = 0; index < widths.size(); ++index) {
        result.offsets[index] = position;
        position += (widths[index] + preferredSpacing) * result.scale;
    }
    return result;
}
