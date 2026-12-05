#pragma once

#include "storyland_psp_ge_transform.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// The GE clips transformed triangles and lines only at z = -w. Its actual
// float24 arithmetic and edge rounding are approximated with host floats.
inline StorylandPspGeClipVertex storylandPspGeNearIntersection(
    const StorylandPspGeClipVertex& inside, const StorylandPspGeClipVertex& outside) {
    const float inDistance = inside.position[2] + inside.position[3];
    const float outDistance = outside.position[2] + outside.position[3];
    const float t = std::clamp(inDistance / (inDistance - outDistance), 0.0f, 1.0f);
    const auto interpolate = [t](float a, float b) { return a + (b-a)*t; };
    StorylandPspGeClipVertex result = inside;
    for (unsigned i = 0; i < 4; ++i)
        result.position[i] = interpolate(inside.position[i], outside.position[i]);
    result.viewZ = interpolate(inside.viewZ, outside.viewZ);
    result.attributes.u = interpolate(inside.attributes.u, outside.attributes.u);
    result.attributes.v = interpolate(inside.attributes.v, outside.attributes.v);
    // The GE interpolates already quantized colors and fog with an 8-bit t.
    const unsigned t8 = unsigned(std::clamp(std::lround(double(t)*256.0), 0L, 256L));
    std::uint32_t color = 0;
    for (unsigned shift = 0; shift < 32; shift += 8) {
        const unsigned a = (inside.attributes.color >> shift) & 255u;
        const unsigned b = (outside.attributes.color >> shift) & 255u;
        color |= ((a * (256u-t8) + b * t8) >> 8) << shift;
    }
    result.attributes.color = color;
    const auto fogA = unsigned(std::clamp(inside.attributes.fogFactor, 0.0f, 255.0f));
    const auto fogB = unsigned(std::clamp(outside.attributes.fogFactor, 0.0f, 255.0f));
    result.attributes.fogFactor = float((fogA * (256u-t8) + fogB * t8) >> 8);
    return result;
}

// Convert strips and fans to lists before clipping so each primitive retains
// its original winding and provoking vertex. Output is committed atomically.
inline bool storylandPspGeClipPrimitives(
    const StorylandPspGeTransformState& state,
    const std::vector<StorylandPspGeClipVertex>& input,
    unsigned primitive, bool clipping, bool smooth,
    std::vector<StorylandPspGeVertex>& output, unsigned& outputPrimitive,
    std::string& error) {
    if (primitive > 6 || input.size() > 4096) {
        error = "Unsupported PSP GE clipping primitive.";
        return false;
    }
    for (const auto& vertex : input) {
        for (const auto value : vertex.position) {
            if (!std::isfinite(value) || std::abs(value) > 1.0e30f) {
                error = "Unsupported PSP GE clipping coordinates.";
                return false;
            }
        }
        if (!std::isfinite(vertex.viewZ) || std::abs(vertex.viewZ) > 1.0e30f ||
            !std::isfinite(vertex.attributes.u) || std::abs(vertex.attributes.u) > 1.0e30f ||
            !std::isfinite(vertex.attributes.v) || std::abs(vertex.attributes.v) > 1.0e30f ||
            !std::isfinite(vertex.attributes.fogFactor)) {
            error = "Unsupported PSP GE clipping attributes.";
            return false;
        }
    }
    std::vector<StorylandPspGeVertex> result;
    unsigned listPrimitive = primitive;
    if (primitive == 2) listPrimitive = 1;
    if (primitive == 4 || primitive == 5) listPrimitive = 3;
    // Culling is performed before the near clipper, on homogeneous positions.
    const auto culled = [](const std::vector<StorylandPspGeClipVertex>& points) {
        for (unsigned axis = 0; axis < 3; ++axis) {
            for (unsigned side = 0; side < 2; ++side) {
                bool allOutside = true;
                for (const auto& point : points) {
                    const auto p = point.position[axis], w = point.position[3];
                    const bool outside = side ? p > w : p < -w;
                    if (!outside) { allOutside = false; break; }
                }
                if (allOutside) return true;
            }
        }
        return false;
    };
    const auto append = [&](std::vector<StorylandPspGeClipVertex> points,
                            unsigned kind, std::uint32_t flatColor) {
        if (culled(points)) return true;
        if (!smooth && kind != 0) for (auto& point : points) point.attributes.color = flatColor;
        if (clipping && (kind == 1 || kind == 3)) {
            if (kind == 1) {
                const bool firstInside = points[0].position[2] >= -points[0].position[3];
                const bool lastInside = points[1].position[2] >= -points[1].position[3];
                if (!firstInside && !lastInside) return true;
                if (firstInside && !lastInside) points[1] = storylandPspGeNearIntersection(points[0], points[1]);
                else if (!firstInside && lastInside) points[0] = storylandPspGeNearIntersection(points[1], points[0]);
            } else {
                unsigned outsideCount = 0, outsideIndex = 0;
                for (unsigned i = 0; i < 3; ++i) {
                    if (points[i].position[2] < -points[i].position[3]) {
                        ++outsideCount;
                        outsideIndex = i;
                    }
                }
                // For one outside vertex the GE splits the quad along the
                // diagonal from the preceding original vertex to the second
                // intersection. The other diagonal changes quantized color
                // and fog interpolation even when the geometry is identical.
                if (outsideCount == 1) {
                    const auto outside = points[outsideIndex];
                    const auto previous = points[(outsideIndex+2u)%3u];
                    const auto next = points[(outsideIndex+1u)%3u];
                    points = {previous, storylandPspGeNearIntersection(previous, outside),
                              storylandPspGeNearIntersection(next, outside), next};
                } else {
                std::vector<StorylandPspGeClipVertex> polygon;
                polygon.reserve(4);
                auto previous = points.back();
                bool previousInside = previous.position[2] >= -previous.position[3];
                for (const auto& point : points) {
                    const bool inside = point.position[2] >= -point.position[3];
                    if (inside != previousInside)
                        polygon.push_back(inside ? storylandPspGeNearIntersection(point, previous)
                                                 : storylandPspGeNearIntersection(previous, point));
                    if (inside) polygon.push_back(point);
                    previous = point;
                    previousInside = inside;
                }
                if (polygon.size() < 3) return true;
                points = std::move(polygon);
                }
            }
        }
        std::vector<StorylandPspGeVertex> projected;
        projected.reserve(points.size());
        for (const auto& point : points) {
            StorylandPspGeVertex vertex;
            const auto status = storylandPspGeProjectClipVertex(state, point, clipping, vertex, error);
            if (status == StorylandPspGeTransformResult::NeedsClipping) return true;
            if (status != StorylandPspGeTransformResult::Visible) return false;
            projected.push_back(vertex);
        }
        if (kind == 3 && projected.size() == 4) {
            result.insert(result.end(), {projected[0], projected[1], projected[2],
                                         projected[0], projected[2], projected[3]});
        } else result.insert(result.end(), projected.begin(), projected.end());
        return true;
    };
    if (primitive == 0) {
        for (const auto& point : input) if (!append({point}, 0, point.attributes.color)) return false;
    } else if (primitive == 1 || primitive == 2) {
        const std::size_t step = primitive == 1 ? 2 : 1;
        for (std::size_t i = 1; i < input.size(); i += step)
            if (!append({input[i-1], input[i]}, 1, input[i].attributes.color)) return false;
    } else if (primitive == 3) {
        for (std::size_t i = 2; i < input.size(); i += 3)
            if (!append({input[i-2], input[i-1], input[i]}, 3, input[i].attributes.color)) return false;
    } else if (primitive == 4) {
        for (std::size_t i = 2; i < input.size(); ++i) {
            const auto a = (i & 1u) ? i-1 : i-2, b = (i & 1u) ? i-2 : i-1;
            if (!append({input[a], input[b], input[i]}, 3, input[i].attributes.color)) return false;
        }
    } else if (primitive == 5) {
        for (std::size_t i = 2; i < input.size(); ++i)
            if (!append({input[0], input[i-1], input[i]}, 3, input[i].attributes.color)) return false;
    } else {
        for (std::size_t i = 1; i < input.size(); i += 2)
            if (!append({input[i-1], input[i]}, 6, input[i].attributes.color)) return false;
    }
    output = std::move(result);
    outputPrimitive = listPrimitive;
    error.clear();
    return true;
}
