#pragma once

#include "src/leeds/leeds_scm_definition.h"
#include "src/re/reVCS/control/OpcodePlatform.h"

#include <cstddef>
#include <cstdint>

#include "src/re/reVCS/control/OpcodeDefinitions.inc"

enum class StorylandVcsOpcodeDispatch : uint8_t {
    Missing,
    Handler,
    NoOperation
};

struct StorylandVcsNativeOpcode {
    int16_t thisAdjustment;
    uint16_t memberSelector;
    uint32_t handlerAddress;
    uint16_t firstSharedHandlerOpcode;
    StorylandVcsOpcodeDispatch dispatch;
};

struct StorylandVcsOpcodeMaster {
    StorylandVcsOpcodePlatform platform;
    const char* name;
    const char* executableSha256;
    uint32_t dispatcherAddress;
    uint32_t tableAddress;
    const StorylandVcsNativeOpcode* slots;
    size_t slotCount;

    constexpr uint16_t lastOpcode() const {
        return uint16_t(slotCount - 1);
    }

    constexpr const StorylandVcsNativeOpcode* entry(uint16_t rawOpcode) const {
        const size_t opcode = rawOpcode & 0x7FFFu;
        return opcode < slotCount ? &slots[opcode] : nullptr;
    }

    constexpr bool accepts(uint16_t rawOpcode) const {
        const auto* native = entry(rawOpcode);
        return native && native->dispatch != StorylandVcsOpcodeDispatch::Missing;
    }

    const StorylandScmDefinition* definition(uint16_t rawOpcode) const {
        if (!accepts(rawOpcode)) {
            return nullptr;
        }
        const uint16_t opcode = rawOpcode & 0x7FFFu;
        size_t first = 0;
        size_t last = sizeof(storylandVcsOpcodeDefinitions) / sizeof(storylandVcsOpcodeDefinitions[0]);
        while (first < last) {
            const size_t middle = first + (last - first) / 2;
            const auto& candidate = storylandVcsOpcodeDefinitions[middle];
            if (candidate.opcode < opcode) {
                first = middle + 1;
            } else if (candidate.opcode > opcode) {
                last = middle;
            } else {
                return &candidate;
            }
        }
        return nullptr;
    }
};

#include "src/re/reVCS/control/PSPOpcodeMaster.inc"
#include "src/re/reVCS/control/PS2OpcodeMaster.inc"

inline constexpr const StorylandVcsOpcodeMaster& storylandVcsOpcodeMaster(
    StorylandVcsOpcodePlatform platform) {
    return platform == StorylandVcsOpcodePlatform::Psp ?
        StorylandVcsPspOpcodeMaster : StorylandVcsPs2OpcodeMaster;
}

inline constexpr int storylandVcsInertOperandCount(uint16_t opcode) {
    switch (opcode & 0x7FFFu) {
    case 0x0027: return 6;
    case 0x0239: case 0x023A: case 0x0296: case 0x03A0: case 0x03AD:
    case 0x03C5: case 0x041E: case 0x041F: case 0x0420: case 0x04DB:
        return 1;
    case 0x03C7: return 4;
    case 0x0415: return 10;
    case 0x0416: return 6;
    case 0x04FE: return 3;
    default: return -1;
    }
}
