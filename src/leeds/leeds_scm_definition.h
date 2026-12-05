#pragma once

#include <cstdint>

struct StorylandScmDefinition {
    uint16_t opcode;
    int parameters;
    const char* text;
};
