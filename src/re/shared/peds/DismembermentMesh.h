#pragma once

#include "src/leeds/leeds_model.h"
#include "src/leeds/leeds_skin_binding.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace StorylandDismemberment {

inline constexpr uint8_t AllParts = 31u;
inline constexpr uint32_t CapMaterial = UINT32_MAX;
inline constexpr std::array<uint32_t, 5> PartBoneTags{32u, 22u, 41u, 51u, 5u};

struct Mesh {
    std::vector<StorylandModelPoint> points;
    std::vector<StorylandModelTriangle> triangles;
    std::vector<StorylandModelTexcoord> texcoords;
    std::vector<StorylandModelPrelight> prelights;
};

struct SourceVertex {
    std::array<uint32_t, 3> indices{};
    std::array<float, 3> weights{1.0f, 0.0f, 0.0f};
    bool cap = false;
};

struct Surface {
    std::vector<SourceVertex> vertices;
    std::vector<StorylandModelTriangle> triangles;
    std::vector<StorylandModelTexcoord> texcoords;
    std::vector<StorylandModelPrelight> prelights;
    uint32_t closedCutLoops = 0;
    uint32_t cappedOpenContours = 0;
    uint32_t stitchedCutSeams = 0;
    uint32_t openSurfaceEdges = 0;
    uint32_t openCutContours = 0;
};

using PartWeights = std::array<float, 5>;

namespace Detail {

struct Position {
    double x = 0.0, y = 0.0, z = 0.0;
};

inline Position subtract(const Position& a, const Position& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

inline Position cross(const Position& a, const Position& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x};
}

inline double squareLength(const Position& p) {
    return p.x * p.x + p.y * p.y + p.z * p.z;
}

inline Position position(const SourceVertex& vertex, const std::vector<StorylandModelPoint>& points) {
    Position output;
    for (size_t index = 0; index < 3; ++index) {
        if (vertex.weights[index] == 0.0f) continue;
        const auto& point = points[vertex.indices[index]];
        output.x += point.x * double(vertex.weights[index]);
        output.y += point.y * double(vertex.weights[index]);
        output.z += point.z * double(vertex.weights[index]);
    }
    return output;
}

inline SourceVertex canonicalReference(SourceVertex vertex) {
    std::array<std::pair<uint32_t, double>, 3> values{};
    size_t count = 0;
    for (size_t index = 0; index < 3; ++index) {
        if (vertex.weights[index] <= 1.0e-8f) continue;
        size_t output = 0;
        while (output < count && values[output].first != vertex.indices[index]) ++output;
        if (output == count) values[count++] = {vertex.indices[index], 0.0};
        values[output].second += vertex.weights[index];
    }
    for (size_t index = 1; index < count; ++index) {
        size_t destination = index;
        while (destination > 0 && values[destination].first < values[destination - 1].first) {
            std::swap(values[destination], values[destination - 1]);
            --destination;
        }
    }
    double total = 0.0;
    for (size_t index = 0; index < count; ++index) total += values[index].second;
    if (total <= 0.0) throw std::runtime_error("Dismemberment produced an empty vertex reference.");
    vertex.indices = {};
    vertex.weights = {};
    for (size_t index = 0; index < count; ++index) {
        vertex.indices[index] = values[index].first;
        vertex.weights[index] = float(values[index].second / total);
    }
    return vertex;
}

struct ReferenceKey {
    std::array<uint32_t, 3> indices{};
    std::array<int32_t, 3> weights{};
    bool cap = false;

    bool operator<(const ReferenceKey& other) const {
        if (indices != other.indices) return indices < other.indices;
        if (weights != other.weights) return weights < other.weights;
        return cap < other.cap;
    }
};

inline StorylandModelTexcoord interpolateTexcoord(const SourceVertex& vertex,
    const std::vector<StorylandModelTexcoord>& source) {
    StorylandModelTexcoord output;
    output.hasSecondary = true;
    bool any = false;
    for (size_t index = 0; index < 3; ++index) {
        const float weight = vertex.weights[index];
        if (weight == 0.0f) continue;
        if (vertex.indices[index] >= source.size()) {
            output.hasSecondary = false;
            continue;
        }
        any = true;
        const auto& uv = source[vertex.indices[index]];
        output.u += uv.u * weight;
        output.v += uv.v * weight;
        output.secondaryU += uv.secondaryU * weight;
        output.secondaryV += uv.secondaryV * weight;
        output.hasSecondary = output.hasSecondary && uv.hasSecondary;
    }
    output.hasSecondary = output.hasSecondary && any;
    return output;
}

inline StorylandModelPrelight interpolatePrelight(const SourceVertex& vertex,
    const std::vector<StorylandModelPrelight>& source) {
    StorylandModelPrelight output;
    std::array<double, 4> channels{};
    bool first = true;
    output.valid = true;
    for (size_t index = 0; index < 3; ++index) {
        const double weight = vertex.weights[index];
        if (weight == 0.0) continue;
        if (vertex.indices[index] >= source.size() || !source[vertex.indices[index]].valid) {
            output.valid = false;
            for (double& channel : channels) channel += 255.0 * weight;
            continue;
        }
        const auto& color = source[vertex.indices[index]];
        channels[0] += color.red * weight;
        channels[1] += color.green * weight;
        channels[2] += color.blue * weight;
        channels[3] += color.alpha * weight;
        if (first) output.encoding = color.encoding;
        else if (output.encoding != color.encoding) output.encoding = StorylandPrelightEncoding::Rgba8888;
        first = false;
    }
    output.red = uint8_t(std::clamp(std::lround(channels[0]), 0l, 255l));
    output.green = uint8_t(std::clamp(std::lround(channels[1]), 0l, 255l));
    output.blue = uint8_t(std::clamp(std::lround(channels[2]), 0l, 255l));
    output.alpha = uint8_t(std::clamp(std::lround(channels[3]), 0l, 255l));
    return output;
}

struct SurfaceBuilder {
    Surface surface;
    std::map<ReferenceKey, uint32_t> references;
    const std::vector<StorylandModelPoint>& points;
    const std::vector<StorylandModelTexcoord>& texcoords;
    const std::vector<StorylandModelPrelight>& prelights;

    uint32_t addVertex(SourceVertex vertex) {
        vertex = canonicalReference(vertex);
        ReferenceKey key;
        key.indices = vertex.indices;
        key.cap = vertex.cap;
        for (size_t index = 0; index < 3; ++index)
            key.weights[index] = int32_t(std::lround(vertex.weights[index] * 1048576.0));
        const auto found = references.find(key);
        if (found != references.end()) return found->second;
        if (surface.vertices.size() >= UINT32_MAX) throw std::runtime_error("Dismembered geometry has too many vertices.");
        const uint32_t index = uint32_t(surface.vertices.size());
        references.emplace(key, index);
        surface.vertices.push_back(vertex);
        if (vertex.cap) {
            surface.texcoords.push_back({});
            StorylandModelPrelight color;
            color.red = 100u;
            color.green = 10u;
            color.blue = 12u;
            color.alpha = 255u;
            color.valid = true;
            color.encoding = StorylandPrelightEncoding::Rgba8888;
            surface.prelights.push_back(color);
        } else {
            surface.texcoords.push_back(interpolateTexcoord(vertex, texcoords));
            surface.prelights.push_back(interpolatePrelight(vertex, prelights));
        }
        return index;
    }

    void addTriangle(SourceVertex a, SourceVertex b, SourceVertex c,
        const StorylandModelTriangle& original) {
        const auto pa = position(a, points);
        const auto pb = position(b, points);
        const auto pc = position(c, points);
        if (squareLength(cross(subtract(pb, pa), subtract(pc, pa))) <= 1.0e-22) return;
        auto triangle = original;
        triangle.a = addVertex(a);
        triangle.b = addVertex(b);
        triangle.c = addVertex(c);
        if (triangle.a != triangle.b && triangle.b != triangle.c && triangle.a != triangle.c)
            surface.triangles.push_back(std::move(triangle));
    }
};

struct PolygonVertex {
    std::array<double, 3> barycentric{};
};

using Polygon = std::vector<PolygonVertex>;

inline double field(const PolygonVertex& vertex, const std::array<float, 3>& values) {
    return vertex.barycentric[0] * values[0] + vertex.barycentric[1] * values[1] +
        vertex.barycentric[2] * values[2] - 0.5;
}

inline Polygon clip(const Polygon& input, const std::array<float, 3>& values, bool positive) {
    Polygon output;
    if (input.empty()) return output;
    output.reserve(input.size() + 1);
    PolygonVertex previous = input.back();
    double previousValue = field(previous, values) * (positive ? 1.0 : -1.0);
    for (const auto& current : input) {
        const double currentValue = field(current, values) * (positive ? 1.0 : -1.0);
        const bool previousInside = previousValue >= 0.0;
        const bool currentInside = currentValue >= 0.0;
        if (previousInside != currentInside) {
            const double amount = previousValue / (previousValue - currentValue);
            PolygonVertex intersection;
            for (size_t index = 0; index < 3; ++index)
                intersection.barycentric[index] = previous.barycentric[index] +
                    (current.barycentric[index] - previous.barycentric[index]) * amount;
            output.push_back(intersection);
        }
        if (currentInside) output.push_back(current);
        previous = current;
        previousValue = currentValue;
    }
    return output;
}

inline SourceVertex reference(const PolygonVertex& vertex, const StorylandModelTriangle& triangle) {
    SourceVertex output;
    output.indices = {triangle.a, triangle.b, triangle.c};
    for (size_t index = 0; index < 3; ++index) output.weights[index] = float(vertex.barycentric[index]);
    return canonicalReference(output);
}

inline void addPolygon(SurfaceBuilder& output, const Polygon& polygon,
    const StorylandModelTriangle& original) {
    for (size_t index = 1; index + 1 < polygon.size(); ++index)
        output.addTriangle(reference(polygon[0], original), reference(polygon[index], original),
            reference(polygon[index + 1], original), original);
}

struct Segment {
    SourceVertex a, b;
};

inline void collectBoundary(const Polygon& polygon, const std::array<float, 3>& values,
    const StorylandModelTriangle& original, std::vector<Segment>& segments) {
    if (polygon.size() < 3) return;
    for (size_t index = 0; index < polygon.size(); ++index) {
        const auto& a = polygon[index];
        const auto& b = polygon[(index + 1) % polygon.size()];
        if (std::abs(field(a, values)) <= 1.0e-7 && std::abs(field(b, values)) <= 1.0e-7)
            segments.push_back({reference(a, original), reference(b, original)});
    }
}

struct ContourNode {
    SourceVertex reference;
    Position position;
    std::vector<uint32_t> neighbours;
};

using Cell = std::array<int64_t, 3>;

inline uint32_t weldNode(const SourceVertex& reference, const std::vector<StorylandModelPoint>& points,
    double tolerance, std::vector<ContourNode>& nodes, std::map<Cell, std::vector<uint32_t>>& cells) {
    const Position point = position(reference, points);
    const Cell cell{int64_t(std::floor(point.x / tolerance)), int64_t(std::floor(point.y / tolerance)),
        int64_t(std::floor(point.z / tolerance))};
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            for (int z = -1; z <= 1; ++z) {
                const auto found = cells.find(Cell{cell[0] + x, cell[1] + y, cell[2] + z});
                if (found == cells.end()) continue;
                for (const uint32_t candidate : found->second)
                    if (squareLength(subtract(nodes[candidate].position, point)) <= tolerance * tolerance)
                        return candidate;
            }
        }
    }
    const uint32_t index = uint32_t(nodes.size());
    nodes.push_back({reference, point, {}});
    cells[cell].push_back(index);
    return index;
}

struct PlanePoint { double x = 0.0, y = 0.0; };

inline double signedArea(const PlanePoint& a, const PlanePoint& b, const PlanePoint& c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

inline bool segmentsCross(const PlanePoint& a, const PlanePoint& b,
    const PlanePoint& c, const PlanePoint& d, double epsilon) {
    const double abC = signedArea(a, b, c), abD = signedArea(a, b, d);
    const double cdA = signedArea(c, d, a), cdB = signedArea(c, d, b);
    if (((abC > epsilon && abD < -epsilon) || (abC < -epsilon && abD > epsilon)) &&
        ((cdA > epsilon && cdB < -epsilon) || (cdA < -epsilon && cdB > epsilon))) return true;
    const auto onSegment = [&](const PlanePoint& start, const PlanePoint& end,
        const PlanePoint& point, double area) {
        return std::abs(area) <= epsilon &&
            point.x >= std::min(start.x, end.x) - epsilon && point.x <= std::max(start.x, end.x) + epsilon &&
            point.y >= std::min(start.y, end.y) - epsilon && point.y <= std::max(start.y, end.y) + epsilon;
    };
    return onSegment(a, b, c, abC) || onSegment(a, b, d, abD) ||
        onSegment(c, d, a, cdA) || onSegment(c, d, b, cdB);
}

inline bool triangulateLoopProjection(const std::vector<uint32_t>& loop, const std::vector<ContourNode>& nodes,
    std::vector<std::array<uint32_t, 3>>& triangles, unsigned projection) {
    if (loop.size() < 3 || loop.size() > 4096) return false;
    Position normal;
    for (size_t index = 0; index < loop.size(); ++index) {
        const auto& a = nodes[loop[index]].position;
        const auto& b = nodes[loop[(index + 1) % loop.size()]].position;
        normal.x += (a.y - b.y) * (a.z + b.z);
        normal.y += (a.z - b.z) * (a.x + b.x);
        normal.z += (a.x - b.x) * (a.y + b.y);
    }
    if (projection == 1u) normal = {1.0, 0.0, 0.0};
    if (projection == 2u) normal = {0.0, 1.0, 0.0};
    if (projection == 3u) normal = {0.0, 0.0, 1.0};
    const double normalLength = std::sqrt(squareLength(normal));
    if (normalLength <= 1.0e-14) return false;
    normal.x /= normalLength; normal.y /= normalLength; normal.z /= normalLength;
    Position horizontal = std::abs(normal.z) < 0.9 ? Position{-normal.y, normal.x, 0.0} :
        Position{0.0, -normal.z, normal.y};
    const double horizontalLength = std::sqrt(squareLength(horizontal));
    horizontal.x /= horizontalLength; horizontal.y /= horizontalLength; horizontal.z /= horizontalLength;
    const Position vertical = cross(normal, horizontal);
    const Position origin = nodes[loop[0]].position;
    std::vector<PlanePoint> projected;
    projected.reserve(loop.size());
    for (uint32_t index : loop) {
        const auto p = subtract(nodes[index].position, origin);
        projected.push_back({p.x * horizontal.x + p.y * horizontal.y + p.z * horizontal.z,
            p.x * vertical.x + p.y * vertical.y + p.z * vertical.z});
    }
    double area = 0.0;
    double magnitude = 0.0;
    for (size_t index = 0; index < projected.size(); ++index) {
        const auto& a = projected[index];
        const auto& b = projected[(index + 1) % projected.size()];
        area += a.x * b.y - b.x * a.y;
        magnitude = std::max(magnitude, std::abs(a.x - b.x) + std::abs(a.y - b.y));
    }
    const double epsilon = std::max(1.0e-16, magnitude * magnitude * 1.0e-10);
    if (std::abs(area) <= epsilon) return false;
    for (size_t first = 0; first < projected.size(); ++first) {
        const size_t firstEnd = (first + 1) % projected.size();
        for (size_t second = first + 1; second < projected.size(); ++second) {
            const size_t secondEnd = (second + 1) % projected.size();
            if (firstEnd == second || secondEnd == first) continue;
            if (segmentsCross(projected[first], projected[firstEnd], projected[second], projected[secondEnd], epsilon))
                return false;
        }
    }
    const double orientation = area > 0.0 ? 1.0 : -1.0;
    std::vector<uint32_t> remaining(loop.size());
    for (size_t index = 0; index < loop.size(); ++index) remaining[index] = uint32_t(index);
    triangles.clear();
    triangles.reserve(loop.size() - 2);
    while (remaining.size() > 3) {
        bool found = false;
        for (size_t index = 0; index < remaining.size(); ++index) {
            const uint32_t a = remaining[(index + remaining.size() - 1) % remaining.size()];
            const uint32_t b = remaining[index];
            const uint32_t c = remaining[(index + 1) % remaining.size()];
            if (orientation * signedArea(projected[a], projected[b], projected[c]) <= epsilon) continue;
            bool contains = false;
            for (uint32_t candidate : remaining) {
                if (candidate == a || candidate == b || candidate == c) continue;
                const auto& p = projected[candidate];
                if (orientation * signedArea(projected[a], projected[b], p) >= -epsilon &&
                    orientation * signedArea(projected[b], projected[c], p) >= -epsilon &&
                    orientation * signedArea(projected[c], projected[a], p) >= -epsilon) {
                    contains = true;
                    break;
                }
            }
            if (contains) continue;
            triangles.push_back({loop[a], loop[b], loop[c]});
            remaining.erase(remaining.begin() + index);
            found = true;
            break;
        }
        if (!found) return false;
    }
    if (remaining.size() == 3)
        triangles.push_back({loop[remaining[0]], loop[remaining[1]], loop[remaining[2]]});
    return !triangles.empty();
}

inline bool triangulateLoop(const std::vector<uint32_t>& loop, const std::vector<ContourNode>& nodes,
    std::vector<std::array<uint32_t, 3>>& triangles) {
    for (unsigned projection = 0; projection < 4; ++projection)
        if (triangulateLoopProjection(loop, nodes, triangles, projection)) return true;
    triangles.clear();
    return false;
}

inline void capContours(const std::vector<Segment>& segments, SurfaceBuilder& body,
    SurfaceBuilder& part, double tolerance) {
    std::vector<ContourNode> nodes;
    std::map<Cell, std::vector<uint32_t>> cells;
    std::map<std::pair<uint32_t, uint32_t>, int> edges;
    for (const auto& segment : segments) {
        const uint32_t a = weldNode(segment.a, body.points, tolerance, nodes, cells);
        const uint32_t b = weldNode(segment.b, body.points, tolerance, nodes, cells);
        if (a == b) continue;
        edges[{std::min(a, b), std::max(a, b)}] += a < b ? 1 : -1;
    }
    for (const auto& edge : edges) {
        if (edge.second == 0) continue;
        nodes[edge.first.first].neighbours.push_back(edge.first.second);
        nodes[edge.first.second].neighbours.push_back(edge.first.first);
    }
    std::vector<uint32_t> closest(nodes.size(), UINT32_MAX);
    const double seamDistanceSquared = tolerance * tolerance * 2048.0 * 2048.0;
    for (uint32_t first = 0; first < nodes.size(); ++first) {
        if (nodes[first].neighbours.size() != 1) continue;
        double nearest = seamDistanceSquared;
        for (uint32_t second = 0; second < nodes.size(); ++second) {
            if (first == second || nodes[second].neighbours.size() != 1 ||
                nodes[first].neighbours[0] == second) continue;
            const double distance = squareLength(subtract(nodes[first].position, nodes[second].position));
            if (distance < nearest) { nearest = distance; closest[first] = second; }
        }
    }
    for (uint32_t first = 0; first < nodes.size(); ++first) {
        const uint32_t second = closest[first];
        if (second <= first || second >= nodes.size() || closest[second] != first) continue;
        nodes[first].neighbours.push_back(second);
        nodes[second].neighbours.push_back(first);
        edges[{first, second}] = 1;
        ++body.surface.stitchedCutSeams;
        ++part.surface.stitchedCutSeams;
    }
    std::vector<uint8_t> visited(nodes.size(), 0u);
    for (uint32_t first = 0; first < nodes.size(); ++first) {
        if (visited[first] || nodes[first].neighbours.empty()) continue;
        std::vector<uint32_t> component{first};
        visited[first] = 1u;
        bool closed = true;
        bool simple = true;
        uint32_t endpoint = UINT32_MAX;
        size_t endpoints = 0;
        for (size_t cursor = 0; cursor < component.size(); ++cursor) {
            const auto& node = nodes[component[cursor]];
            if (node.neighbours.size() != 2) closed = false;
            if (node.neighbours.size() > 2) simple = false;
            if (node.neighbours.size() == 1) { endpoint = component[cursor]; ++endpoints; }
            for (uint32_t neighbour : node.neighbours) {
                if (visited[neighbour]) continue;
                visited[neighbour] = 1u;
                component.push_back(neighbour);
            }
        }
        std::vector<uint32_t> loop;
        if (component.size() == 2 && endpoints == 2) {
            ++body.surface.openSurfaceEdges;
            ++part.surface.openSurfaceEdges;
            continue;
        }
        if (simple && (closed || endpoints == 2) && component.size() >= 3) {
            const uint32_t start = closed ? first : endpoint;
            uint32_t current = start;
            uint32_t previous = UINT32_MAX;
            do {
                loop.push_back(current);
                const auto& adjacent = nodes[current].neighbours;
                if (adjacent.size() == 1 && previous != UINT32_MAX) break;
                const uint32_t next = adjacent[0] != previous ? adjacent[0] : adjacent[1];
                previous = current;
                current = next;
            } while (current != start && loop.size() <= component.size());
            simple = loop.size() == component.size() && (!closed || current == start);
        } else {
            simple = false;
        }
        if (simple && !loop.empty()) {
            const uint32_t a = loop[0], b = loop[1];
            const int direction = edges[{std::min(a, b), std::max(a, b)}];
            if ((a < b && direction < 0) || (a > b && direction > 0))
                std::reverse(loop.begin(), loop.end());
        }
        std::vector<std::array<uint32_t, 3>> triangles;
        if (!simple || !triangulateLoop(loop, nodes, triangles)) {
            ++body.surface.openCutContours;
            ++part.surface.openCutContours;
            continue;
        }
        StorylandModelTriangle cap;
        cap.materialIndex = CapMaterial;
        for (const auto& triangle : triangles) {
            auto a = nodes[triangle[0]].reference;
            auto b = nodes[triangle[1]].reference;
            auto c = nodes[triangle[2]].reference;
            a.cap = b.cap = c.cap = true;
            body.addTriangle(a, b, c, cap);
            part.addTriangle(c, b, a, cap);
        }
        if (closed) {
            ++body.surface.closedCutLoops;
            ++part.surface.closedCutLoops;
        } else {
            ++body.surface.cappedOpenContours;
            ++part.surface.cappedOpenContours;
        }
    }
}

} // namespace Detail

inline bool prepareWeighted(const std::vector<StorylandModelPoint>& points,
    const std::vector<StorylandModelTriangle>& triangles,
    const std::vector<StorylandModelTexcoord>& texcoords,
    const std::vector<StorylandModelPrelight>& prelights,
    const std::vector<PartWeights>& weights, uint8_t removedMask,
    Surface& body, std::array<Surface, 5>& parts, std::string& error) {
    try {
        if ((removedMask & ~AllParts) != 0u || points.empty() || weights.size() != points.size())
            throw std::runtime_error("Dismemberment requires valid skin weights for the whole pedestrian.");
        Detail::Position minimum{points[0].x, points[0].y, points[0].z};
        Detail::Position maximum = minimum;
        for (size_t index = 0; index < points.size(); ++index) {
            const auto& point = points[index];
            if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z))
                throw std::runtime_error("Dismemberment encountered an invalid model vertex.");
            minimum.x = std::min(minimum.x, double(point.x)); maximum.x = std::max(maximum.x, double(point.x));
            minimum.y = std::min(minimum.y, double(point.y)); maximum.y = std::max(maximum.y, double(point.y));
            minimum.z = std::min(minimum.z, double(point.z)); maximum.z = std::max(maximum.z, double(point.z));
            double total = 0.0;
            for (float value : weights[index]) {
                if (!std::isfinite(value) || value < 0.0f || value > 1.00001f)
                    throw std::runtime_error("Dismemberment encountered invalid limb weights.");
                total += value;
            }
            if (total > 1.00001) throw std::runtime_error("Dismemberment limb groups overlap in the skeleton.");
        }
        Detail::SurfaceBuilder bodyBuilder{{}, {}, points, texcoords, prelights};
        std::array<Detail::SurfaceBuilder, 5> partBuilders{{
            {{}, {}, points, texcoords, prelights}, {{}, {}, points, texcoords, prelights},
            {{}, {}, points, texcoords, prelights}, {{}, {}, points, texcoords, prelights},
            {{}, {}, points, texcoords, prelights}}};
        std::array<std::vector<Detail::Segment>, 5> boundaries;
        const Detail::Polygon original{{{{1.0, 0.0, 0.0}}}, {{{0.0, 1.0, 0.0}}}, {{{0.0, 0.0, 1.0}}}};
        for (const auto& triangle : triangles) {
            if (triangle.a >= points.size() || triangle.b >= points.size() || triangle.c >= points.size())
                throw std::runtime_error("Dismemberment encountered an invalid triangle index.");
            const auto& a = points[triangle.a];
            const auto& b = points[triangle.b];
            const auto& c = points[triangle.c];
            if (Detail::squareLength(Detail::cross({b.x - a.x, b.y - a.y, b.z - a.z},
                {c.x - a.x, c.y - a.y, c.z - a.z})) <= 1.0e-22) continue;
            Detail::Polygon retained = original;
            for (size_t part = 0; part < 5; ++part) {
                if ((removedMask & (1u << part)) == 0u) continue;
                const std::array<float, 3> values{
                    weights[triangle.a][part], weights[triangle.b][part], weights[triangle.c][part]};
                if (std::max({values[0], values[1], values[2]}) <= 0.5f) continue;
                const auto detached = Detail::clip(original, values, true);
                Detail::addPolygon(partBuilders[part], detached, triangle);
                Detail::collectBoundary(detached, values, triangle, boundaries[part]);
                retained = Detail::clip(retained, values, false);
            }
            Detail::addPolygon(bodyBuilder, retained, triangle);
        }
        const double tolerance = std::max(1.0e-7,
            std::sqrt(Detail::squareLength(Detail::subtract(maximum, minimum))) * 1.0e-6);
        for (size_t part = 0; part < 5; ++part) {
            if ((removedMask & (1u << part)) == 0u) continue;
            if (partBuilders[part].surface.triangles.empty())
                throw std::runtime_error("The selected pedestrian limb has no detachable weighted surface.");
            Detail::capContours(boundaries[part], bodyBuilder, partBuilders[part], tolerance);
        }
        body = std::move(bodyBuilder.surface);
        for (size_t part = 0; part < 5; ++part) parts[part] = std::move(partBuilders[part].surface);
        error.clear();
        return true;
    } catch (const std::exception& exception) {
        error = exception.what();
        return false;
    }
}

inline bool prepare(const StorylandModelFile& model, uint8_t removedMask,
    Surface& body, std::array<Surface, 5>& parts, std::string& error) {
    const auto& points = model.previewPoints();
    const auto& bones = model.armatureBones();
    const auto& skin = model.previewSkinWeights();
    if (model.modelKind() != StorylandModelKind::PedModel || skin.size() != points.size()) {
        error = "Dismemberment requires a pedestrian with complete native skin weights.";
        return false;
    }
    StorylandSkinBoneBinding binding;
    if (!storylandResolveSkinBoneBinding(model, binding, error)) return false;
    std::vector<int8_t> groups(bones.size(), -1);
    std::array<bool, 5> roots{};
    for (size_t index = 0; index < bones.size(); ++index) {
        uint32_t ancestor = uint32_t(index);
        size_t depth = 0;
        while (ancestor != UINT32_MAX) {
            if (ancestor >= bones.size() || ++depth > bones.size()) {
                error = "Dismemberment encountered an invalid skeleton parent chain.";
                return false;
            }
            const auto found = std::find(PartBoneTags.begin(), PartBoneTags.end(), bones[ancestor].boneId);
            if (found != PartBoneTags.end()) {
                const auto group = size_t(found - PartBoneTags.begin());
                groups[index] = int8_t(group);
                roots[group] = true;
                break;
            }
            ancestor = bones[ancestor].parentIndex;
        }
    }
    for (size_t part = 0; part < 5; ++part) {
        if ((removedMask & (1u << part)) && !roots[part]) {
            error = "The pedestrian skeleton is missing the selected limb root.";
            return false;
        }
    }
    std::vector<PartWeights> weights(points.size());
    for (size_t index = 0; index < points.size(); ++index) {
        const auto& vertex = skin[index];
        if (!vertex.valid || vertex.influenceCount > StorylandModelSkinWeights::MaxInfluences) {
            error = "Dismemberment encountered an unweighted pedestrian vertex.";
            return false;
        }
        double total = 0.0;
        for (size_t influence = 0; influence < vertex.influenceCount; ++influence) {
            const auto& value = vertex.influences[influence];
            if (!std::isfinite(value.weight) || value.weight < 0.0f) {
                error = "Dismemberment encountered an invalid native skin influence.";
                return false;
            }
            if (value.weight == 0.0f) continue;
            const uint32_t bone = binding.boneIndex(value);
            if (bone >= bones.size()) {
                error = "Dismemberment cannot resolve a native skin palette entry.";
                return false;
            }
            total += value.weight;
            if (groups[bone] >= 0) weights[index][size_t(groups[bone])] += value.weight;
        }
        if (total <= 1.0e-8 || !std::isfinite(total)) {
            error = "Dismemberment encountered an empty native skin influence set.";
            return false;
        }
        for (float& value : weights[index]) value = float(value / total);
    }
    return prepareWeighted(points, model.previewTriangles(), model.previewTexcoords(), model.previewPrelights(),
        weights, removedMask, body, parts, error);
}

inline bool sample(const Surface& surface, const std::vector<StorylandModelPoint>& posed,
    Mesh& output, std::string* error = nullptr) {
    output.points.resize(surface.vertices.size());
    output.triangles = surface.triangles;
    output.texcoords = surface.texcoords;
    output.prelights = surface.prelights;
    for (size_t index = 0; index < surface.vertices.size(); ++index) {
        const auto& reference = surface.vertices[index];
        StorylandModelPoint point;
        point.hasNormal = !reference.cap;
        point.hasPs2Normal = !reference.cap;
        for (size_t source = 0; source < 3; ++source) {
            const float weight = reference.weights[source];
            if (weight == 0.0f) continue;
            if (reference.indices[source] >= posed.size()) {
                output = {};
                if (error) *error = "Dismembered geometry does not match the sampled pedestrian pose.";
                return false;
            }
            const auto& value = posed[reference.indices[source]];
            point.x += value.x * weight; point.y += value.y * weight; point.z += value.z * weight;
            if (!reference.cap) {
                point.nx += value.nx * weight; point.ny += value.ny * weight; point.nz += value.nz * weight;
                point.ps2Nx += value.ps2Nx * weight; point.ps2Ny += value.ps2Ny * weight;
                point.ps2Nz += value.ps2Nz * weight;
                point.hasNormal = point.hasNormal && value.hasNormal;
                point.hasPs2Normal = point.hasPs2Normal && value.hasPs2Normal;
            }
        }
        if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z)) {
            output = {};
            if (error) *error = "Dismembered geometry produced an invalid posed vertex.";
            return false;
        }
        const float length = std::hypot(point.nx, point.ny, point.nz);
        point.hasNormal = point.hasNormal && std::isfinite(length) && length > 1.0e-8f;
        if (point.hasNormal) { point.nx /= length; point.ny /= length; point.nz /= length; }
        output.points[index] = point;
    }
    for (const auto& triangle : surface.triangles) {
        if (triangle.a >= surface.vertices.size() || triangle.b >= surface.vertices.size() ||
            triangle.c >= surface.vertices.size()) {
            output = {};
            if (error) *error = "Dismembered geometry contains an invalid sampled triangle.";
            return false;
        }
        if (!surface.vertices[triangle.a].cap) continue;
        const auto& a = output.points[triangle.a];
        const auto& b = output.points[triangle.b];
        const auto& c = output.points[triangle.c];
        const auto normal = Detail::cross({b.x - a.x, b.y - a.y, b.z - a.z},
            {c.x - a.x, c.y - a.y, c.z - a.z});
        for (uint32_t index : {triangle.a, triangle.b, triangle.c}) {
            auto& point = output.points[index];
            point.nx += float(normal.x); point.ny += float(normal.y); point.nz += float(normal.z);
        }
    }
    for (size_t index = 0; index < surface.vertices.size(); ++index) {
        if (!surface.vertices[index].cap) continue;
        auto& point = output.points[index];
        const float length = std::hypot(point.nx, point.ny, point.nz);
        point.hasNormal = std::isfinite(length) && length > 1.0e-8f;
        if (point.hasNormal) {
            point.nx /= length; point.ny /= length; point.nz /= length;
            point.ps2Nx = point.nx; point.ps2Ny = point.ny; point.ps2Nz = point.nz;
            point.hasPs2Normal = true;
        }
    }
    if (error) error->clear();
    return true;
}

} // namespace StorylandDismemberment
