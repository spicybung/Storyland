#pragma once

#include "src/re/reVCS/render/PSPEnvironment.h"

#include <array>
#include <cmath>
#include <cstdint>

using StorylandPspEnvironmentCoordinatePixels = std::array<uint8_t, 128 * 19 * 4>;

inline bool storylandPspEnvironmentCoordinates(
    const StorylandPspEnvironmentCapturePlan& plan, int width, int height,
    StorylandPspEnvironmentCoordinatePixels& output) {
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384 ||
        plan.count > plan.strips.size()) return false;
    output.fill(0);
    for (size_t index = 0; index < plan.count; ++index) {
        const auto& strip = plan.strips[index];
        const auto& source = strip.source;
        const auto& target = strip.target;
        const int size = strip.corona ? 64 : 512;
        const auto plane = StorylandPspBlitUvPlane::fromRects(
            {source.left, source.top, source.right, source.bottom},
            {target.left, target.top, target.right, target.bottom}, size, size);
        if (!plane.valid()) return false;
        for (int axis = 0; axis < 2; ++axis) {
            const int first = std::max(0, axis ? target.top : target.left);
            const int last = std::min(64, axis ? target.bottom : target.right);
            const double scale = strip.corona ? 1.0 : axis ?
                double(height) / StorylandPspFrameHeight : double(width) / StorylandPspFrameWidth;
            for (int point = first; point < last; ++point) {
                const auto uv = plane.sample(axis ? 0 : point, axis ? point : 0);
                const double coordinate = uv[size_t(axis)] * scale - 0.5;
                const int corner = int(std::floor(coordinate));
                const unsigned weight = unsigned(std::floor((coordinate - corner) * 16.0));
                const int fixed = corner * 16 + int(weight) + 16;
                if (fixed < 0 || fixed > 0xFFFFFF) return false;
                const size_t pixel = (index * 128 + size_t(axis * 64 + point)) * 4;
                output[pixel] = uint8_t(fixed);
                output[pixel + 1] = uint8_t(unsigned(fixed) >> 8);
                output[pixel + 2] = uint8_t(unsigned(fixed) >> 16);
                output[pixel + 3] = 255;
            }
        }
    }
    return true;
}

inline constexpr const char* StorylandPspEnvironmentFragmentGl = R"GLSL(
#version 120
uniform sampler2D framebufferTexture;
uniform sampler2D coronaTexture;
uniform sampler2D coordinateTexture;
uniform vec4 imageSizes;
uniform vec4 stripRects[19];
uniform int frameStripCount;

float fixedCoordinate(float point, int strip, bool vertical) {
    vec2 lookup = vec2((point + (vertical ? 64.0 : 0.0) + 0.5) / 128.0,
        (float(strip) + 0.5) / 19.0);
    vec3 bytes = floor(texture2D(coordinateTexture, lookup).rgb * 255.0 + vec3(0.5));
    return bytes.r + bytes.g * 256.0 + bytes.b * 65536.0 - 16.0;
}

vec3 pixelAt(sampler2D image, vec2 point, vec2 size, bool bottomUp) {
    point = clamp(point, vec2(0.0), size - vec2(1.0));
    if (bottomUp) point.y = size.y - 1.0 - point.y;
    return floor(texture2D(image, (point + vec2(0.5)) / size).rgb * 255.0 + vec3(0.5));
}

vec3 filteredAt(sampler2D image, vec2 fixedPoint, vec2 size, bool bottomUp) {
    vec2 corner = floor(fixedPoint / 16.0);
    vec2 weight = fixedPoint - corner * 16.0;
    vec3 a = pixelAt(image, corner, size, bottomUp);
    vec3 b = pixelAt(image, corner + vec2(1.0, 0.0), size, bottomUp);
    vec3 c = pixelAt(image, corner + vec2(0.0, 1.0), size, bottomUp);
    vec3 d = pixelAt(image, corner + vec2(1.0, 1.0), size, bottomUp);
    vec3 upper = floor((a * (16.0 - weight.x) + b * weight.x) / 16.0);
    vec3 lower = floor((c * (16.0 - weight.x) + d * weight.x) / 16.0);
    return floor((upper * (16.0 - weight.y) + lower * weight.y) / 16.0);
}

vec3 quantize565(vec3 color) {
    vec3 quantized = floor(clamp(color, 0.0, 255.0) / vec3(8.0, 4.0, 8.0));
    return quantized * vec3(8.0, 4.0, 8.0) + floor(quantized / vec3(4.0, 16.0, 4.0));
}

void main() {
    vec2 point = floor(gl_FragCoord.xy);
    vec3 color = vec3(0.0);
    for (int strip = 0; strip < 19; ++strip) {
        vec4 rect = stripRects[strip];
        if (point.x >= rect.x && point.y >= rect.y && point.x < rect.z && point.y < rect.w) {
            vec2 coordinate = vec2(fixedCoordinate(point.x, strip, false),
                fixedCoordinate(point.y, strip, true));
            if (strip < frameStripCount)
                color = quantize565(filteredAt(framebufferTexture, coordinate, imageSizes.xy, true));
            else
                color = quantize565(color + filteredAt(coronaTexture, coordinate, imageSizes.zw, false));
        }
    }
    gl_FragColor = vec4(color / 255.0, 1.0);
}
)GLSL";
