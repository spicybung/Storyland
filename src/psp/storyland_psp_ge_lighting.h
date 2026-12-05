#pragma once

#include "storyland_psp_ge_vertex.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>

// Directional diffuse and ambient lighting use host float arithmetic. The GE
// uses float24 arithmetic, so intermediate lighting factors are approximate.
inline bool storylandPspGeApplyLighting(
    const std::array<std::uint32_t, 256>& registers,
    std::uint32_t materialAmbientRgba,
    bool vertexHasColor,
    const std::array<float, 12>& world,
    StorylandPspGeVertex& vertex,
    std::string& error) {
    const auto product = [](unsigned light, unsigned material) {
        return ((2u * light + 1u) * (2u * material + 1u)) >> 10;
    };
    const auto colorChannel = [](std::uint32_t color, unsigned channel) {
        return unsigned((color >> (channel * 8u)) & 0xffu);
    };
    const auto hasContribution = [&](std::uint32_t light, std::uint32_t material) {
        for (unsigned channel = 0; channel < 3; ++channel)
            if (product(colorChannel(light, channel), colorChannel(material, channel))) return true;
        return false;
    };
    const auto fromFloat24 = [](std::uint32_t bits) {
        bits <<= 8;
        float value = 0;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    };
    const auto update = vertexHasColor ? registers[0x53] & 7u : 0u;
    const auto ambient = (update & 1u) ? vertex.color : materialAmbientRgba;
    const auto diffuse = (update & 2u) ? vertex.color : registers[0x56];
    const auto specular = (update & 4u) ? vertex.color : registers[0x57];
    const auto globalAmbient = (registers[0x5c] & 0x00ffffffu) |
                               ((registers[0x5d] & 0xffu) << 24);

    bool needNormal = false;
    for (unsigned index = 0; index < 4; ++index) {
        if (!(registers[0x18 + index] & 1u)) continue;
        const auto type = (registers[0x5f + index] >> 8) & 3u;
        const auto computation = registers[0x5f + index] & 3u;
        const auto lightAmbient = registers[0x8f + 3 * index];
        const auto lightDiffuse = registers[0x90 + 3 * index];
        const auto lightSpecular = registers[0x91 + 3 * index];
        const bool ambientUsed = hasContribution(lightAmbient, ambient);
        const bool diffuseUsed = hasContribution(lightDiffuse, diffuse);
        const bool specularUsed = computation == 1u && hasContribution(lightSpecular, specular);
        if (!ambientUsed && !diffuseUsed && !specularUsed) continue;
        if (type != 0u || specularUsed || (computation > 1u && diffuseUsed)) {
            error = "PSP GE point, spot, powered diffuse or specular lighting is not implemented.";
            return false;
        }
        needNormal = needNormal || diffuseUsed;
    }

    std::array<float, 3> normal{};
    if (needNormal) {
        if (!vertex.normalPresent || !std::isfinite(vertex.nx) || !std::isfinite(vertex.ny) ||
            !std::isfinite(vertex.nz)) {
            error = "PSP GE lighting requires the last finite vertex normal.";
            return false;
        }
        // No supported draw changes the power-on zero-normal sign.
        const bool zeroNormal = vertex.nx == 0 && vertex.ny == 0 && vertex.nz == 0;
        const float nx = zeroNormal ? 1.0f : vertex.nx;
        const float ny = zeroNormal ? 1.0f : vertex.ny;
        const float nz = zeroNormal ? 1.0f : vertex.nz;
        const float sign = (registers[0x51] & 1u) ? -1.0f : 1.0f;
        normal = {{sign * (world[0] * nx + world[3] * ny + world[6] * nz),
                   sign * (world[1] * nx + world[4] * ny + world[7] * nz),
                   sign * (world[2] * nx + world[5] * ny + world[8] * nz)}};
        const float length = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] +
                                       normal[2] * normal[2]);
        if (!std::isfinite(length)) {
            error = "Non-finite PSP GE transformed normal is not implemented.";
            return false;
        }
        if (length > 0) for (float& component : normal) component /= length;
    }

    std::array<unsigned, 4> channels{};
    for (unsigned channel = 0; channel < 4; ++channel) {
        channels[channel] = product(colorChannel(globalAmbient, channel), colorChannel(ambient, channel));
        if (channel < 3) channels[channel] += colorChannel(registers[0x54], channel);
    }
    for (unsigned index = 0; index < 4; ++index) {
        if (!(registers[0x18 + index] & 1u)) continue;
        const auto lightAmbient = registers[0x8f + 3 * index];
        const auto lightDiffuse = registers[0x90 + 3 * index];
        if (!hasContribution(lightAmbient, ambient) && !hasContribution(lightDiffuse, diffuse)) continue;
        float factor = 0;
        if (hasContribution(lightDiffuse, diffuse)) {
            const std::array<float, 3> direction{{fromFloat24(registers[0x63 + 3 * index]),
                                                   fromFloat24(registers[0x64 + 3 * index]),
                                                   fromFloat24(registers[0x65 + 3 * index])}};
            const float length = std::sqrt(direction[0] * direction[0] + direction[1] * direction[1] +
                                           direction[2] * direction[2]);
            if (!std::isfinite(length)) {
                error = "Non-finite PSP GE light direction is not implemented.";
                return false;
            }
            if (length > 0) factor = std::max(0.0f, std::min(1.0f,
                (normal[0] * direction[0] + normal[1] * direction[1] + normal[2] * direction[2]) / length));
        }
        const unsigned factor8 = static_cast<unsigned>(std::floor(factor * 256.0f));
        for (unsigned channel = 0; channel < 3; ++channel) {
            channels[channel] += product(colorChannel(lightAmbient, channel), colorChannel(ambient, channel));
            const unsigned value = product(colorChannel(lightDiffuse, channel), colorChannel(diffuse, channel));
            channels[channel] += ((2u * value + 1u) * (2u * factor8 + 1u)) >> 10;
        }
    }
    std::uint32_t result = 0;
    for (unsigned channel = 0; channel < 4; ++channel)
        result |= std::min(channels[channel], 255u) << (channel * 8u);
    vertex.color = result;
    error.clear();
    return true;
}
