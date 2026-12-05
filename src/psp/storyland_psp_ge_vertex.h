#pragma once

#include <cstdint>

struct StorylandPspGeVertex {
    float x = 0, y = 0, z = 0;
    float u = 0, v = 0;
    std::uint32_t color = 0xffffffffu;
    float nx = 0, ny = 0, nz = 0;
    bool normalPresent = false;
    float clipW = 1;
    float fogFactor = 255;
};
