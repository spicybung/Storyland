#pragma once

#include "src/storyland/storyland_scene_selection.h"
#include <array>
#include <cstdint>
#include <limits>
#include <vector>

namespace StorylandSceneSelection {

template<class Vertex, class Triangle>
struct EmittedActorTriangles {
    std::vector<Vertex> vertices;
    std::vector<Triangle> triangles;
    Point minimum{}, maximum{};

    template<class Float>
    void append(const std::array<Float,14>* stream, size_t count) {
        if (!stream || count % 3 != 0) return;
        for (size_t start = 0; start < count; start += 3) {
            bool visible = false, finite = true;
            for (size_t corner = 0; corner < 3; ++corner) {
                const auto& value = stream[start + corner];
                visible = visible || value[7] > 0;
                finite = finite && std::isfinite(value[7]) && std::isfinite(value[8]) &&
                    std::isfinite(value[9]) && std::isfinite(value[10]);
            }
            if (!visible || !finite) continue;
            if (vertices.size() > size_t(std::numeric_limits<uint32_t>::max()) - 3) return;
            const uint32_t first = uint32_t(vertices.size());
            for (size_t corner = 0; corner < 3; ++corner) {
                const auto& value = stream[start + corner];
                Vertex vertex{};
                vertex.x = value[8]; vertex.y = value[9]; vertex.z = value[10];
                const Point position{double(value[8]), double(value[9]), double(value[10])};
                if (vertices.empty()) minimum = maximum = position;
                else for (size_t axis = 0; axis < 3; ++axis) {
                    minimum[axis] = std::min(minimum[axis], position[axis]);
                    maximum[axis] = std::max(maximum[axis], position[axis]);
                }
                vertices.push_back(vertex);
            }
            Triangle triangle{};
            triangle.a = first; triangle.b = first + 1; triangle.c = first + 2;
            triangles.push_back(triangle);
        }
    }
};

}
