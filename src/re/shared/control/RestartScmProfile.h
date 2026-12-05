#pragma once

#include <array>
#include <cstdint>

struct StorylandRestartScmProfile {
    uint8_t localOperand;
    uint8_t localArrayOperand;
    uint8_t globalOperand;
    uint8_t minimumVariableOperand;
    uint8_t maximumTextBytes;
    bool zeroTerminatedText;
    uint16_t yieldOpcode;
    uint16_t threadNameOpcode;
    uint16_t hospitalOpcode;
    uint16_t policeOpcode;
    uint16_t taxiOpcode;
    uint16_t startMissionOpcode;
    uint16_t unconditionalJumpOpcode;
    uint16_t terminateOpcode;
    std::array<uint16_t, 2> functionOpcodes;
    std::array<uint16_t, 6> conditionalBranchOpcodes;
    std::array<uint16_t, 3> returnOpcodes;
};
