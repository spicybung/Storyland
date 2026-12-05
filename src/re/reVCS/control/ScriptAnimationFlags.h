#pragma once

#include <cstdint>

inline bool storylandVcsPspScriptForcesPartial(uint16_t opcode, int32_t group, bool psp) {
    if (!psp) return false;
    if (opcode == 0x0414u) return true;
    if (opcode == 0x04B4u) return group != 90 && group != 120 && group != 121;
    return false;
}
