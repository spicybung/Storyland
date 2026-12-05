#pragma once

#include "src/re/shared/control/RestartScmProfile.h"
#include <cstddef>
#include <cstdint>
#include <vector>

struct StorylandRestartScmOperand {
    int32_t bits = 0;
    bool immediate = false;
};

inline bool storylandReadRestartScmOperand(const std::vector<uint8_t>& scm,
    std::size_t& cursor, std::size_t end, const StorylandRestartScmProfile& profile,
    StorylandRestartScmOperand& operand, bool textOperand = false) {
    operand = {};
    if (end > scm.size() || cursor >= end) return false;
    const uint8_t kind = scm[cursor++];
    if (kind == 0) return false;
    if (kind == 10 && (profile.zeroTerminatedText || textOperand)) {
        unsigned consumed = 0;
        while (consumed < profile.maximumTextBytes && cursor < end) {
            ++consumed;
            if (scm[cursor++] == 0) return true;
        }
        return !profile.zeroTerminatedText && consumed == profile.maximumTextBytes;
    }
    std::size_t count = 0;
    if (kind <= 9) {
        operand.immediate = true;
        if (kind >= 3 && kind <= 5) count = kind - 2;
        else if (kind == 6 || kind == 9) count = 4;
        else if (kind == 7) count = 1;
        else if (kind == 8) count = 2;
        if (end - cursor < count) return false;
        uint32_t bits = 0;
        for (std::size_t index = 0; index < count; ++index)
            bits |= uint32_t(scm[cursor++]) << (index * 8);
        if (kind >= 3 && kind <= 5) bits <<= (4 - count) * 8;
        operand.bits = kind == 7 ? int8_t(bits) : kind == 8 ? int16_t(bits) : int32_t(bits);
        return true;
    }
    if (kind < profile.localOperand) return kind >= profile.minimumVariableOperand;
    count = kind >= 230 ? 3 : kind >= profile.globalOperand ? 1 :
        kind >= profile.localArrayOperand ? 2 : 0;
    if (end - cursor < count) return false;
    cursor += count;
    return true;
}

inline bool storylandRestartScmTextArgument(const char* description, unsigned argument) {
    for (const char* cursor = description; *cursor; ++cursor) {
        if (*cursor != '%') continue;
        unsigned number = 0;
        const char* position = cursor + 1;
        while (*position >= '0' && *position <= '9')
            number = number * 10 + unsigned(*position++ - '0');
        if (number == argument && (*position == 's' || *position == 'g' || *position == 'z'))
            return true;
    }
    return false;
}
