#pragma once

#include "src/leeds/leeds_vcs_psp_save.h"
#include "src/storyland/storyland_mission_vm.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <exception>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace storyland_vcs_psp_save {

// PSP opcode 044D records XY pairs in three 100-entry overlay layers.
inline bool prepareNativeOverlay(const Payload& payload,
    StorylandMissionEnvironment& environment, std::string& error) {
    try {
        const auto checked = decodePayload(payload.bytes);
        const auto& block = checked.blocks[5];
        std::array<std::vector<std::array<float, 2>>, 3> layers;
        constexpr uint32_t emptyBits = 0x7f7fffffu;
        for (size_t layer = 0; layer < layers.size(); ++layer) {
            bool emptySeen = false;
            for (size_t index = 0; index < 100; ++index) {
                const size_t offset = block.offset + (layer * 100 + index) * 8;
                const uint32_t xBits = readWord(checked.bytes, offset);
                const uint32_t yBits = readWord(checked.bytes, offset + 4);
                if (xBits == emptyBits && yBits == emptyBits) {
                    emptySeen = true;
                    continue;
                }
                if (emptySeen || xBits == emptyBits || yBits == emptyBits)
                    throw std::runtime_error("Invalid PSP collectible map layer.");
                std::array<float, 2> point{};
                std::memcpy(&point[0], &xBits, sizeof(float));
                std::memcpy(&point[1], &yBits, sizeof(float));
                if (!std::isfinite(point[0]) || !std::isfinite(point[1]))
                    throw std::runtime_error("Invalid PSP collectible map coordinates.");
                layers[layer].push_back(point);
            }
        }
        environment.toggleableRadarBlips = std::move(layers);
        error.clear();
        return true;
    } catch (const std::exception& exception) {
        error = exception.what();
        return false;
    }
}

}
