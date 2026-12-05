#pragma once

#include "storyland_psp_ge_vertex.h"
#include "storyland_psp_ge_fog.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>

struct StorylandPspGeDirectionalLight {
    bool enabled = false;
    std::array<float, 3> direction{{0, 0, 1}};
    std::uint32_t ambient = 0, diffuse = 0;
};

// Matrix arrays use GE upload order: 4 columns of 3 or 4 components.
// The current host-float calculations are not bit-exact GE float24 math.
struct StorylandPspGeTransformState {
    std::array<float, 12> world{{1,0,0, 0,1,0, 0,0,1, 0,0,0}};
    std::array<float, 12> view{{1,0,0, 0,1,0, 0,0,1, 0,0,0}};
    std::array<float, 16> projection{{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}};
    std::array<float, 3> viewportScale{{1,1,1}};
    std::array<float, 3> viewportCenter{{0,0,0}};
    std::array<float, 2> drawingOffset{{0,0}};
    bool through = false;
    bool lighting = false;
    bool fogEnabled = false;
    float fogEnd = 0, fogSlope = 0;
    bool colorMaterialAmbient = false, colorMaterialDiffuse = false;
    std::uint32_t globalAmbient = 0xffffffffu;
    std::uint32_t materialAmbient = 0xffffffffu;
    std::uint32_t materialDiffuse = 0xffffffffu;
    std::uint32_t materialEmissive = 0;
    std::array<StorylandPspGeDirectionalLight, 4> lights{};
};

enum class StorylandPspGeTransformResult { Visible, NeedsClipping, Unsupported };

struct StorylandPspGeClipVertex {
    StorylandPspGeVertex attributes;
    std::array<float, 4> position{};
    float viewZ = 0;
};

// Transform to homogeneous coordinates before any clipping or viewport work.
// Lighting is applied to the vertex before this stage by the draw pipeline.
inline bool storylandPspGeTransformToClip(
    const StorylandPspGeTransformState& state, const StorylandPspGeVertex& input,
    StorylandPspGeClipVertex& output, std::string& error) {
    if (state.through || !std::isfinite(input.x) || !std::isfinite(input.y) ||
        !std::isfinite(input.z) || !std::isfinite(input.u) || !std::isfinite(input.v)) {
        error = "Unsupported PSP GE clip-space vertex.";
        return false;
    }
    const auto affine = [](const std::array<float, 12>& matrix, const std::array<float, 3>& point) {
        return std::array<float, 3>{{
            matrix[0]*point[0] + matrix[3]*point[1] + matrix[6]*point[2] + matrix[9],
            matrix[1]*point[0] + matrix[4]*point[1] + matrix[7]*point[2] + matrix[10],
            matrix[2]*point[0] + matrix[5]*point[1] + matrix[8]*point[2] + matrix[11]}};
    };
    const auto world = affine(state.world, {{input.x, input.y, input.z}});
    const auto view = affine(state.view, world);
    StorylandPspGeClipVertex result;
    result.attributes = input;
    result.viewZ = view[2];
    for (std::size_t row = 0; row < 4; ++row) {
        result.position[row] = state.projection[row]*view[0] + state.projection[row+4]*view[1] +
                               state.projection[row+8]*view[2] + state.projection[row+12];
        if (!std::isfinite(result.position[row])) {
            error = "Non-finite PSP GE transformed coordinates are not implemented.";
            return false;
        }
    }
    if (state.fogEnabled && !storylandPspGeFogFactor(result.viewZ, state.fogEnd, state.fogSlope,
                                                    result.attributes.fogFactor, error)) return false;
    output = result;
    error.clear();
    return true;
}

// A projected vertex outside the GE screen range discards its primitive.
inline StorylandPspGeTransformResult storylandPspGeProjectClipVertex(
    const StorylandPspGeTransformState& state, const StorylandPspGeClipVertex& input,
    bool depthClipping, StorylandPspGeVertex& output, std::string& error) {
    const auto& p = input.position;
    if (p[3] <= 0.0f) return StorylandPspGeTransformResult::NeedsClipping;
    const auto x = p[0] / p[3] * state.viewportScale[0] + state.viewportCenter[0];
    const auto y = p[1] / p[3] * state.viewportScale[1] + state.viewportCenter[1];
    const auto z = p[2] / p[3] * state.viewportScale[2] + state.viewportCenter[2];
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
        !std::isfinite(state.drawingOffset[0]) || !std::isfinite(state.drawingOffset[1])) {
        error = "Non-finite PSP GE viewport coordinates are not implemented.";
        return StorylandPspGeTransformResult::Unsupported;
    }
    if (x < 0 || x >= 4096 || y < 0 || y >= 4096 ||
        state.drawingOffset[0] < 0 || state.drawingOffset[0] >= 4096 ||
        state.drawingOffset[1] < 0 || state.drawingOffset[1] >= 4096 ||
        (!depthClipping && (z < 0 || z >= 65536)))
        return StorylandPspGeTransformResult::NeedsClipping;
    auto result = input.attributes;
    result.x = std::floor(x * 16) / 16 - state.drawingOffset[0];
    result.y = std::floor(y * 16) / 16 - state.drawingOffset[1];
    result.z = std::floor(depthClipping ? std::clamp(z, 0.0f, 65535.0f) : z);
    result.clipW = p[3];
    output = result;
    error.clear();
    return StorylandPspGeTransformResult::Visible;
}

inline StorylandPspGeTransformResult storylandPspGeTransformVertex(
    const StorylandPspGeTransformState& state, const StorylandPspGeVertex& input,
    StorylandPspGeVertex& output, std::string& error) {
    if (!std::isfinite(input.x) || !std::isfinite(input.y) || !std::isfinite(input.z) ||
        !std::isfinite(input.u) || !std::isfinite(input.v)) {
        error = "Non-finite PSP GE vertex attributes are not implemented.";
        return StorylandPspGeTransformResult::Unsupported;
    }
    if (state.through) {
        output = input;
        output.clipW = 1;
        error.clear();
        return StorylandPspGeTransformResult::Visible;
    }
    const auto affine = [](const std::array<float,12>& matrix, const std::array<float,3>& point) {
        return std::array<float,3>{{
            matrix[0]*point[0] + matrix[3]*point[1] + matrix[6]*point[2] + matrix[9],
            matrix[1]*point[0] + matrix[4]*point[1] + matrix[7]*point[2] + matrix[10],
            matrix[2]*point[0] + matrix[5]*point[1] + matrix[8]*point[2] + matrix[11]}};
    };
    const auto world = affine(state.world, {{input.x, input.y, input.z}});
    const auto view = affine(state.view, world);
    std::array<float,4> clip{};
    for (std::size_t row = 0; row < 4; ++row) {
        clip[row] = state.projection[row]*view[0] + state.projection[row+4]*view[1] +
                    state.projection[row+8]*view[2] + state.projection[row+12];
        if (!std::isfinite(clip[row])) {
            error = "Non-finite PSP GE transformed coordinates are not implemented.";
            return StorylandPspGeTransformResult::Unsupported;
        }
    }
    if (clip[3] <= 0 || clip[2] < -clip[3]) {
        error = "PSP GE near-plane clipping is not implemented.";
        return StorylandPspGeTransformResult::NeedsClipping;
    }
    StorylandPspGeVertex result = input;
    const auto x = clip[0] / clip[3] * state.viewportScale[0] + state.viewportCenter[0];
    const auto y = clip[1] / clip[3] * state.viewportScale[1] + state.viewportCenter[1];
    const auto z = clip[2] / clip[3] * state.viewportScale[2] + state.viewportCenter[2];
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
        x < 0 || x >= 4096 || y < 0 || y >= 4096 || z < 0 || z >= 65536 ||
        !std::isfinite(state.drawingOffset[0]) || !std::isfinite(state.drawingOffset[1]) ||
        state.drawingOffset[0] < 0 || state.drawingOffset[0] >= 4096 ||
        state.drawingOffset[1] < 0 || state.drawingOffset[1] >= 4096) {
        error = "PSP GE transformed vertex exceeds the supported screen range.";
        return StorylandPspGeTransformResult::NeedsClipping;
    }
    result.x = std::floor(x * 16) / 16 - state.drawingOffset[0];
    result.y = std::floor(y * 16) / 16 - state.drawingOffset[1];
    result.z = std::floor(z);
    result.clipW = clip[3];
    if (state.lighting) {
        if (!input.normalPresent || !std::isfinite(input.nx) || !std::isfinite(input.ny) || !std::isfinite(input.nz)) {
            error = "PSP GE lighting without a finite vertex normal is not implemented.";
            return StorylandPspGeTransformResult::Unsupported;
        }
        std::array<float,3> normal{{
            state.world[0]*input.nx + state.world[3]*input.ny + state.world[6]*input.nz,
            state.world[1]*input.nx + state.world[4]*input.ny + state.world[7]*input.nz,
            state.world[2]*input.nx + state.world[5]*input.ny + state.world[8]*input.nz}};
        const auto normalLength = std::sqrt(normal[0]*normal[0]+normal[1]*normal[1]+normal[2]*normal[2]);
        if (!std::isfinite(normalLength) || normalLength == 0) {
            error = "PSP GE zero or non-finite normal lighting is not implemented.";
            return StorylandPspGeTransformResult::Unsupported;
        }
        for (float& component : normal) component /= normalLength;
        const auto ambient = state.colorMaterialAmbient ? input.color : state.materialAmbient;
        const auto diffuse = state.colorMaterialDiffuse ? input.color : state.materialDiffuse;
        const auto product = [](unsigned a, unsigned b) { return ((2*a+1)*(2*b+1)) >> 10; };
        std::uint32_t color = product((state.globalAmbient >> 24)&255u, (ambient >> 24)&255u) << 24;
        for (unsigned channel = 0; channel < 3; ++channel) {
            const auto shift = 8u*channel;
            unsigned sum = (state.materialEmissive >> shift) & 255u;
            sum += product((state.globalAmbient >> shift)&255u, (ambient >> shift)&255u);
            for (const auto& light : state.lights) {
                if (!light.enabled) continue;
                const auto length = std::sqrt(light.direction[0]*light.direction[0] +
                    light.direction[1]*light.direction[1] + light.direction[2]*light.direction[2]);
                if (!std::isfinite(length)) {
                    error = "Non-finite PSP GE light direction is not implemented.";
                    return StorylandPspGeTransformResult::Unsupported;
                }
                sum += product((light.ambient >> shift)&255u, (ambient >> shift)&255u);
                float factor = 0;
                if (length != 0) factor = std::max(0.0f, std::min(1.0f,
                    (normal[0]*light.direction[0]+normal[1]*light.direction[1]+normal[2]*light.direction[2])/length));
                const auto quantized = unsigned(std::floor(factor * 256));
                const auto base = product((light.diffuse >> shift)&255u, (diffuse >> shift)&255u);
                sum += ((2*base+1)*(2*quantized+1)) >> 10;
            }
            color |= std::min(sum, 255u) << shift;
        }
        result.color = color;
    }
    output = result;
    error.clear();
    return StorylandPspGeTransformResult::Visible;
}
