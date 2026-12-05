#pragma once

#include <cstdint>

// Match the LCS VM's 0x0621 implementation, which returns false on its current
// native-runtime path. Do not assume a result for VCS or a condition group.
enum class StorylandRestartCondition : int8_t { Unknown = -1, False = 0, True = 1 };

inline StorylandRestartCondition storylandLcsRestartCondition(
    bool vcs, uint16_t rawOpcode, bool afterConditionalBranch, bool possibleConditionGroup) {
    if (vcs || !afterConditionalBranch || possibleConditionGroup ||
        (rawOpcode & 0x7FFFu) != 0x0621u)
        return StorylandRestartCondition::Unknown;
    return (rawOpcode & 0x8000u) ? StorylandRestartCondition::True :
        StorylandRestartCondition::False;
}

struct StorylandRestartBranchPaths {
    bool target = true;
    bool fallthrough = true;
};

inline StorylandRestartBranchPaths storylandLcsRestartBranchPaths(
    bool vcs, uint16_t opcode, StorylandRestartCondition condition) {
    if (vcs || (opcode != 0x004Cu && opcode != 0x004Du) ||
        condition == StorylandRestartCondition::Unknown) return {};
    const bool value = condition == StorylandRestartCondition::True;
    const bool takeTarget = (opcode == 0x004Cu) == value;
    return {takeTarget, !takeTarget};
}
