#pragma once

#include <cstdint>

enum class StorylandVcsOpcodePlatform : uint8_t {
    Psp,
    Ps2
};

inline constexpr uint32_t StorylandVcsCoopOpcodeCompatibilityRevision = 2;
