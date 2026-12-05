#pragma once

#include "src/storyland/storyland_play_test_camera.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

struct StorylandChristmasSnowBounds {
    StorylandNativePoint minimum, maximum;
    bool valid = false;
    bool cameraCovered = false;
    float roofHeight = std::numeric_limits<float>::infinity();
    float floorHeight = -std::numeric_limits<float>::infinity();
    std::array<float, 4> sideDistance{
        std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity()};
};

struct StorylandChristmasSnowBox {
    StorylandNativePoint minimum, maximum;
    bool interior = false;
    bool valid = false;
};

inline bool storylandChristmasSnowFinitePoint(const StorylandNativePoint& point) {
    return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
}

inline StorylandNativePoint storylandChristmasSnowTransformPoint(
    const StorylandNativePoint& point, const float* matrix) {
    if (!matrix) return point;
    return {
        matrix[0] * point.x + matrix[4] * point.y + matrix[8] * point.z + matrix[12],
        matrix[1] * point.x + matrix[5] * point.y + matrix[9] * point.z + matrix[13],
        matrix[2] * point.x + matrix[6] * point.y + matrix[10] * point.z + matrix[14]
    };
}

inline void storylandChristmasSnowIncludePoint(StorylandChristmasSnowBounds& bounds,
    const StorylandNativePoint& point) {
    if (!bounds.valid) {
        bounds.minimum = bounds.maximum = point;
        bounds.valid = true;
        return;
    }
    bounds.minimum.x = std::min(bounds.minimum.x, point.x);
    bounds.minimum.y = std::min(bounds.minimum.y, point.y);
    bounds.minimum.z = std::min(bounds.minimum.z, point.z);
    bounds.maximum.x = std::max(bounds.maximum.x, point.x);
    bounds.maximum.y = std::max(bounds.maximum.y, point.y);
    bounds.maximum.z = std::max(bounds.maximum.z, point.z);
}

inline StorylandChristmasSnowBounds storylandTransformChristmasSnowBounds(
    const StorylandNativePoint& minimum, const StorylandNativePoint& maximum,
    const float* matrix) {
    StorylandChristmasSnowBounds bounds;
    if (!storylandChristmasSnowFinitePoint(minimum) ||
        !storylandChristmasSnowFinitePoint(maximum) || minimum.x > maximum.x ||
        minimum.y > maximum.y || minimum.z > maximum.z) return bounds;
    for (unsigned corner = 0; corner < 8; ++corner) {
        const StorylandNativePoint point{
            corner & 1u ? maximum.x : minimum.x,
            corner & 2u ? maximum.y : minimum.y,
            corner & 4u ? maximum.z : minimum.z
        };
        const auto transformed = storylandChristmasSnowTransformPoint(point, matrix);
        if (!storylandChristmasSnowFinitePoint(transformed)) return {};
        storylandChristmasSnowIncludePoint(bounds, transformed);
    }
    return bounds;
}

inline bool storylandChristmasSnowBoundsContainXY(const StorylandChristmasSnowBounds& bounds,
    const StorylandNativePoint& point) {
    return bounds.valid && point.x >= bounds.minimum.x && point.x <= bounds.maximum.x &&
        point.y >= bounds.minimum.y && point.y <= bounds.maximum.y;
}

inline bool storylandChristmasSnowBoundsRelevant(const StorylandChristmasSnowBounds& bounds,
    const StorylandNativePoint& cameraEye) {
    if (!bounds.valid || !storylandChristmasSnowFinitePoint(bounds.minimum) ||
        !storylandChristmasSnowFinitePoint(bounds.maximum) ||
        !storylandChristmasSnowFinitePoint(cameraEye)) return false;
    const float x = std::max({bounds.minimum.x-cameraEye.x, 0.0f, cameraEye.x-bounds.maximum.x});
    const float y = std::max({bounds.minimum.y-cameraEye.y, 0.0f, cameraEye.y-bounds.maximum.y});
    const float z = std::max({bounds.minimum.z-cameraEye.z, 0.0f, cameraEye.z-bounds.maximum.z});
    return std::hypot(x, y, z) <= 128.0f && (x <= .025f || y <= .025f);
}

inline float storylandChristmasSnowTriangleDistance(const StorylandNativePoint& point,
    unsigned axis, float direction, const StorylandNativePoint& a,
    const StorylandNativePoint& b, const StorylandNativePoint& c) {
    if (!storylandChristmasSnowFinitePoint(a) || !storylandChristmasSnowFinitePoint(b) ||
        !storylandChristmasSnowFinitePoint(c)) return std::numeric_limits<float>::infinity();
    const auto coordinates = [axis](const StorylandNativePoint& value) {
        if (axis == 0) return std::array<double, 3>{value.y, value.z, value.x};
        if (axis == 1) return std::array<double, 3>{value.x, value.z, value.y};
        return std::array<double, 3>{value.x, value.y, value.z};
    };
    const auto p = coordinates(point), aa = coordinates(a), bb = coordinates(b), cc = coordinates(c);
    const double denominator = (bb[1]-cc[1])*(aa[0]-cc[0]) + (cc[0]-bb[0])*(aa[1]-cc[1]);
    if (std::fabs(denominator) < 1e-8) return std::numeric_limits<float>::infinity();
    const double first = ((bb[1]-cc[1])*(p[0]-cc[0]) + (cc[0]-bb[0])*(p[1]-cc[1]))/denominator;
    const double second = ((cc[1]-aa[1])*(p[0]-cc[0]) + (aa[0]-cc[0])*(p[1]-cc[1]))/denominator;
    const double third = 1.0-first-second;
    if (first < -1e-6 || second < -1e-6 || third < -1e-6)
        return std::numeric_limits<float>::infinity();
    const double distance = (first*aa[2]+second*bb[2]+third*cc[2]-p[2])*direction;
    return distance > .05 && distance <= 128.0 ? float(distance) : std::numeric_limits<float>::infinity();
}

inline bool storylandChristmasSnowTriangleAbove(const StorylandNativePoint& point,
    const StorylandNativePoint& a, const StorylandNativePoint& b, const StorylandNativePoint& c) {
    return std::isfinite(storylandChristmasSnowTriangleDistance(point, 2, 1, a, b, c));
}

struct StorylandChristmasSnowTriangleProjection {
    std::array<double, 3> first, second, third;
    double denominator;
    double minimumX, maximumX, minimumY, maximumY;

    StorylandChristmasSnowTriangleProjection(const StorylandNativePoint& a,
        const StorylandNativePoint& b, const StorylandNativePoint& c, unsigned axis) {
        const auto coordinates = [axis](const StorylandNativePoint& value) {
            if (axis == 0) return std::array<double, 3>{value.y, value.z, value.x};
            if (axis == 1) return std::array<double, 3>{value.x, value.z, value.y};
            return std::array<double, 3>{value.x, value.y, value.z};
        };
        first = coordinates(a);
        second = coordinates(b);
        third = coordinates(c);
        denominator = (second[1]-third[1])*(first[0]-third[0]) +
            (third[0]-second[0])*(first[1]-third[1]);
        minimumX = std::min({first[0], second[0], third[0]});
        maximumX = std::max({first[0], second[0], third[0]});
        minimumY = std::min({first[1], second[1], third[1]});
        maximumY = std::max({first[1], second[1], third[1]});
        const double marginX = (maximumX-minimumX)*2e-6 + 1e-6;
        const double marginY = (maximumY-minimumY)*2e-6 + 1e-6;
        minimumX -= marginX;
        maximumX += marginX;
        minimumY -= marginY;
        maximumY += marginY;
    }

    double offset(double x, double y, double origin) const {
        if (std::fabs(denominator) < 1e-8 || x < minimumX || x > maximumX ||
            y < minimumY || y > maximumY) return std::numeric_limits<double>::infinity();
        const double a = ((second[1]-third[1])*(x-third[0]) +
            (third[0]-second[0])*(y-third[1]))/denominator;
        const double b = ((third[1]-first[1])*(x-third[0]) +
            (first[0]-third[0])*(y-third[1]))/denominator;
        const double c = 1.0-a-b;
        if (a < -1e-6 || b < -1e-6 || c < -1e-6)
            return std::numeric_limits<double>::infinity();
        return a*first[2]+b*second[2]+c*third[2]-origin;
    }
};

template<class Vertices, class Triangles>
StorylandChristmasSnowBounds storylandChristmasSnowGeometryBounds(const Vertices& vertices,
    const Triangles& triangles, const float* matrix, const StorylandNativePoint& cameraEye,
    StorylandChristmasSnowBounds bounds = {}) {
    bounds.cameraCovered = false;
    bounds.roofHeight = std::numeric_limits<float>::infinity();
    bounds.floorHeight = -std::numeric_limits<float>::infinity();
    bounds.sideDistance.fill(std::numeric_limits<float>::infinity());
    if (!bounds.valid) {
        for (const auto& vertex : vertices) {
            const auto point = storylandChristmasSnowTransformPoint({vertex.x, vertex.y, vertex.z}, matrix);
            if (!storylandChristmasSnowFinitePoint(point)) return {};
            storylandChristmasSnowIncludePoint(bounds, point);
        }
    }
    if (!storylandChristmasSnowBoundsRelevant(bounds, cameraEye)) return bounds;
    const std::array<float, 3> probeHeights{cameraEye.z,
        std::clamp(bounds.minimum.z+.2f, cameraEye.z-4.0f, cameraEye.z+4.0f),
        std::clamp(bounds.maximum.z-.2f, cameraEye.z-4.0f, cameraEye.z+4.0f)};
    for (const auto& triangle : triangles) {
        if (triangle.a >= vertices.size() || triangle.b >= vertices.size() ||
            triangle.c >= vertices.size()) continue;
        const auto point = [&](uint32_t index) {
            const auto& vertex = vertices[index];
            return storylandChristmasSnowTransformPoint({vertex.x, vertex.y, vertex.z}, matrix);
        };
        const auto a = point(triangle.a), b = point(triangle.b), c = point(triangle.c);
        if (!storylandChristmasSnowFinitePoint(a) || !storylandChristmasSnowFinitePoint(b) ||
            !storylandChristmasSnowFinitePoint(c)) continue;
        const StorylandChristmasSnowTriangleProjection vertical(a, b, c, 2);
        const double height = vertical.offset(cameraEye.x, cameraEye.y, cameraEye.z);
        if (height > .05 && height <= 128.0)
            bounds.roofHeight = std::min(bounds.roofHeight, cameraEye.z+float(height));
        if (height < -.05 && height >= -128.0)
            bounds.floorHeight = std::max(bounds.floorHeight, cameraEye.z-float(-height));
        for (unsigned axis = 0; axis < 2; ++axis) {
            const StorylandChristmasSnowTriangleProjection side(a, b, c, axis);
            for (float height : probeHeights) {
                const double distance = side.offset(axis == 0 ? cameraEye.y : cameraEye.x,
                    height, axis == 0 ? cameraEye.x : cameraEye.y);
                if (distance < -.05 && distance >= -128.0)
                    bounds.sideDistance[axis*2] = std::min(bounds.sideDistance[axis*2], float(-distance));
                if (distance > .05 && distance <= 128.0)
                    bounds.sideDistance[axis*2+1] = std::min(bounds.sideDistance[axis*2+1], float(distance));
            }
        }
    }
    bounds.cameraCovered = std::isfinite(bounds.roofHeight);
    return bounds;
}

inline bool storylandChristmasSnowCollisionContains(const StorylandNativeCollisionModel& model,
    const std::array<float, 16>& matrix, const StorylandNativePoint& worldPoint) {
    const StorylandNativePoint x{matrix[0], matrix[1], matrix[2]};
    const StorylandNativePoint y{matrix[4], matrix[5], matrix[6]};
    const StorylandNativePoint z{matrix[8], matrix[9], matrix[10]};
    const auto cross = [](const StorylandNativePoint& a, const StorylandNativePoint& b) {
        return StorylandNativePoint{a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
    };
    const auto dot = [](const StorylandNativePoint& a, const StorylandNativePoint& b) {
        return double(a.x)*b.x + double(a.y)*b.y + double(a.z)*b.z;
    };
    const auto subtract = [](const StorylandNativePoint& a, const StorylandNativePoint& b) {
        return StorylandNativePoint{a.x-b.x, a.y-b.y, a.z-b.z};
    };
    const auto yz = cross(y, z), zx = cross(z, x), xy = cross(x, y);
    const double determinant = dot(x, yz);
    if (!std::isfinite(determinant) || std::fabs(determinant) < 1e-8) return false;
    const auto relative = subtract(worldPoint, {matrix[12], matrix[13], matrix[14]});
    const StorylandNativePoint point{float(dot(relative, yz)/determinant),
        float(dot(relative, zx)/determinant), float(dot(relative, xy)/determinant)};
    constexpr float tolerance = .025f;
    for (const auto& box : model.boxes) {
        if (point.x >= box.minimum.x-tolerance && point.x <= box.maximum.x+tolerance &&
            point.y >= box.minimum.y-tolerance && point.y <= box.maximum.y+tolerance &&
            point.z >= box.minimum.z-tolerance && point.z <= box.maximum.z+tolerance) return true;
    }
    for (const auto& sphere : model.spheres) {
        const auto difference = subtract(point, sphere.center);
        if (dot(difference, difference) <=
            double(sphere.radius+tolerance)*(sphere.radius+tolerance)) return true;
    }
    for (const auto& triangle : model.triangles) {
        const auto& indices = triangle.vertices;
        if (indices[0] >= model.vertices.size() ||
            indices[1] >= model.vertices.size() || indices[2] >= model.vertices.size()) continue;
        const auto& a = model.vertices[indices[0]];
        const auto edgeA = subtract(model.vertices[indices[1]], a);
        const auto edgeB = subtract(model.vertices[indices[2]], a);
        const auto offset = subtract(point, a);
        const auto normal = cross(edgeA, edgeB);
        const double normalLength = std::sqrt(dot(normal, normal));
        if (normalLength < 1e-8 || std::fabs(dot(offset, normal)) > tolerance*normalLength) continue;
        const double aa = dot(edgeA, edgeA), ab = dot(edgeA, edgeB), bb = dot(edgeB, edgeB);
        const double denominator = aa*bb-ab*ab;
        if (std::fabs(denominator) < 1e-12) continue;
        const double first = (dot(offset, edgeA)*bb-dot(offset, edgeB)*ab)/denominator;
        const double second = (dot(offset, edgeB)*aa-dot(offset, edgeA)*ab)/denominator;
        if (first >= -1e-5 && second >= -1e-5 && first+second <= 1.0+1e-5) return true;
    }
    return false;
}

inline StorylandChristmasSnowBounds storylandChristmasSnowNativeHitBounds(
    const StorylandNativeWorld& world, const StorylandNativePoint& hit) {
    StorylandChristmasSnowBounds result;
    const auto include = [&](uint32_t index) {
        if (index >= world.instances.size()) return;
        const auto& instance = world.instances[index];
        const auto found = world.collisionModels.find(instance.modelId);
        if (found == world.collisionModels.end() || !world.collisionModelEnabled(found->second)) return;
        const auto& model = found->second;
        const auto bounds = storylandTransformChristmasSnowBounds(model.minimum, model.maximum, instance.matrix.data());
        if (!bounds.valid || hit.x < bounds.minimum.x-.025f || hit.x > bounds.maximum.x+.025f ||
            hit.y < bounds.minimum.y-.025f || hit.y > bounds.maximum.y+.025f ||
            hit.z < bounds.minimum.z-.025f || hit.z > bounds.maximum.z+.025f ||
            !storylandChristmasSnowCollisionContains(model, instance.matrix, hit)) return;
        storylandChristmasSnowIncludePoint(result, bounds.minimum);
        storylandChristmasSnowIncludePoint(result, bounds.maximum);
    };
    const bool indexed = world.collisionIndexOwner == world.instances.data() &&
        world.collisionIndexCount == world.instances.size() &&
        world.collisionIndexModels == world.collisionModels.size() &&
        std::fabs(hit.x) < 1e8f && std::fabs(hit.y) < 1e8f;
    if (indexed) {
        const auto cell = world.collisionCells.find({int32_t(std::floor(hit.x/StorylandCollisionCellSize)),
            int32_t(std::floor(hit.y/StorylandCollisionCellSize))});
        if (cell != world.collisionCells.end())
            for (uint32_t index : cell->second) include(index);
        for (uint32_t index : world.collisionLargeInstances) include(index);
    } else {
        for (size_t index = 0; index < world.instances.size(); ++index) include(uint32_t(index));
    }
    return result;
}

inline StorylandChristmasSnowBox storylandFitChristmasSnowBox(const StorylandNativeWorld& world,
    int playerArea, int sceneArea, bool playerUnderwater,
    const StorylandNativePoint& playerPosition, const StorylandNativePoint& cameraEye,
    const std::vector<StorylandChristmasSnowBounds>& authoredBounds = {}) {
    StorylandChristmasSnowBox result;
    result.interior = playerArea != 0 || sceneArea != 0;
    if (playerUnderwater || !storylandChristmasSnowFinitePoint(cameraEye)) return result;
    float waterHeight = 0;
    if (storylandNativeWaterHeight(world, cameraEye.x, cameraEye.y, waterHeight) &&
        std::isfinite(waterHeight) && cameraEye.z < waterHeight) return result;

    std::vector<StorylandChristmasSnowBounds> evidence;
    evidence.reserve(authoredBounds.size()+14);
    for (const auto& bounds : authoredBounds) {
        if (!storylandChristmasSnowBoundsRelevant(bounds, cameraEye)) continue;
        evidence.push_back(bounds);
        result.interior = result.interior || bounds.cameraCovered;
    }

    const auto collisionEvidence = [&](const StorylandNativePoint& from,
        const StorylandNativePoint& to, float fraction) {
        if (!(fraction > .00001f && fraction < 1.0f)) return StorylandChristmasSnowBounds{};
        const StorylandNativePoint hit{from.x+(to.x-from.x)*fraction,
            from.y+(to.y-from.y)*fraction, from.z+(to.z-from.z)*fraction};
        return storylandChristmasSnowNativeHitBounds(world, hit);
    };
    const StorylandNativePoint above{cameraEye.x, cameraEye.y, cameraEye.z+1000.0f};
    const float roofFraction = storylandTraceNativeSegment(world, cameraEye, above);
    result.interior = result.interior || roofFraction < 1.0f;
    if (roofFraction > .00001f && roofFraction*1000.0f <= 128.0f) {
        auto roof = collisionEvidence(cameraEye, above, roofFraction);
        if (roof.valid) {
            roof.cameraCovered = true;
            roof.roofHeight = cameraEye.z+1000.0f*roofFraction;
            evidence.push_back(roof);
        }
    }
    if (!result.interior) return result;

    const StorylandNativePoint below{cameraEye.x, cameraEye.y, cameraEye.z-128.0f};
    const float floorFraction = storylandTraceNativeSegment(world, cameraEye, below);
    auto floor = collisionEvidence(cameraEye, below, floorFraction);
    if (floor.valid) {
        floor.floorHeight = cameraEye.z-128.0f*floorFraction;
        evidence.push_back(floor);
    }

    StorylandChristmasSnowBounds room;
    float roofHeight = -std::numeric_limits<float>::infinity();
    float floorHeight = -std::numeric_limits<float>::infinity();
    float lowestFloor = std::numeric_limits<float>::infinity();
    for (const auto& bounds : evidence) {
        if (bounds.cameraCovered && std::isfinite(bounds.roofHeight)) {
            roofHeight = std::max(roofHeight, bounds.roofHeight);
            storylandChristmasSnowIncludePoint(room, bounds.minimum);
            storylandChristmasSnowIncludePoint(room, bounds.maximum);
        }
        if (std::isfinite(bounds.floorHeight)) {
            floorHeight = std::max(floorHeight, bounds.floorHeight);
            lowestFloor = std::min(lowestFloor, bounds.minimum.z);
        }
    }
    if (!room.valid || !std::isfinite(floorHeight) || !std::isfinite(roofHeight) ||
        roofHeight-floorHeight < 1.0f) return result;

    // Adjacent ceiling pieces belong to the same enclosing shell even when
    // only one of them lies directly above the current camera position.
    for (size_t pass = 0; pass < authoredBounds.size(); ++pass) {
        bool expanded = false;
        for (const auto& bounds : authoredBounds) {
            if (!storylandChristmasSnowBoundsRelevant(bounds, cameraEye) ||
                bounds.minimum.z < roofHeight-.25f || bounds.minimum.z > roofHeight+.25f ||
                bounds.maximum.x < room.minimum.x-.025f || bounds.minimum.x > room.maximum.x+.025f ||
                bounds.maximum.y < room.minimum.y-.025f || bounds.minimum.y > room.maximum.y+.025f) continue;
            const auto previousMinimum = room.minimum, previousMaximum = room.maximum;
            storylandChristmasSnowIncludePoint(room, bounds.minimum);
            storylandChristmasSnowIncludePoint(room, bounds.maximum);
            expanded = expanded || room.minimum.x != previousMinimum.x || room.minimum.y != previousMinimum.y ||
                room.minimum.z != previousMinimum.z || room.maximum.x != previousMaximum.x ||
                room.maximum.y != previousMaximum.y || room.maximum.z != previousMaximum.z;
        }
        if (!expanded) break;
    }

    // Low and high wall probes find the frame around an open window. Their
    // collision-model bounds also stop a small ceiling panel becoming a room.
    const std::array<float, 3> heights{cameraEye.z, floorHeight+.2f, roofHeight-.2f};
    for (unsigned side = 0; side < 4; ++side) {
        for (float height : heights) {
            const StorylandNativePoint from{cameraEye.x, cameraEye.y, height};
            auto to = from;
            const float distance = side & 1u ? 128.0f : -128.0f;
            if (side < 2) to.x += distance;
            else to.y += distance;
            const float fraction = storylandTraceNativeSegment(world, from, to);
            auto bounds = collisionEvidence(from, to, fraction);
            if (!bounds.valid) continue;
            bounds.sideDistance[side] = std::fabs(distance)*fraction;
            evidence.push_back(bounds);
        }
    }

    for (unsigned side = 0; side < 4; ++side) {
        const StorylandChristmasSnowBounds* lower = nullptr;
        const StorylandChristmasSnowBounds* upper = nullptr;
        for (const auto& bounds : evidence) {
            if (!std::isfinite(bounds.sideDistance[side])) continue;
            if (bounds.minimum.z <= floorHeight+.25f &&
                (!lower || bounds.sideDistance[side] < lower->sideDistance[side])) lower = &bounds;
            if (bounds.maximum.z >= roofHeight-.25f &&
                (!upper || bounds.sideDistance[side] < upper->sideDistance[side])) upper = &bounds;
        }
        if (!lower || !upper) return result;
        storylandChristmasSnowIncludePoint(room, lower->minimum);
        storylandChristmasSnowIncludePoint(room, lower->maximum);
        storylandChristmasSnowIncludePoint(room, upper->minimum);
        storylandChristmasSnowIncludePoint(room, upper->maximum);
    }
    room.minimum.z = std::min(room.minimum.z, lowestFloor);
    if (room.maximum.x-room.minimum.x < 1.0f || room.maximum.y-room.minimum.y < 1.0f ||
        room.maximum.z-room.minimum.z < 1.0f || !storylandChristmasSnowBoundsContainXY(room, cameraEye) ||
        cameraEye.z <= room.minimum.z || cameraEye.z >= room.maximum.z) return result;

    // These are bounds of the current room's geometry, never a moving cube
    // around the camera or a union with the distant cutscene player.
    (void)playerPosition;
    constexpr float outsideMargin = 2.0f;
    result.minimum = {room.minimum.x-outsideMargin, room.minimum.y-outsideMargin,
        room.minimum.z-outsideMargin};
    result.maximum = {room.maximum.x+outsideMargin, room.maximum.y+outsideMargin,
        room.maximum.z+outsideMargin};
    result.valid = true;
    return result;
}
