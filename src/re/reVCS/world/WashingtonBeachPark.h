#pragma once

#include "src/leeds/leeds_native_world.h"

#include <algorithm>
#include <array>
#include <cstdint>

namespace StorylandVcsWashingtonBeachPark {

// Both retail VCS path files contain this isolated loop in the road-node
// partition, even though it follows the park's pedestrian path. Coordinates
// use the exact one-eighth-unit representation stored in the game data.
inline bool moveWalkingLoopToPedestrians(StorylandNativePaths& paths) {
    if (!paths.vcs || paths.vcsSearchGrid.size() != 2500) return false;
    constexpr std::array<std::array<int16_t, 2>, 11> coordinates{{
        {{1431, -3441}}, {{1499, -2465}}, {{1268, -2434}},
        {{1060, -2464}}, {{948, -2573}}, {{897, -2677}},
        {{735, -2782}}, {{715, -3274}}, {{883, -3383}},
        {{1140, -3378}}, {{1453, -3003}}
    }};
    std::array<uint32_t, coordinates.size()> indices{};
    indices.fill(UINT32_MAX);
    for (uint32_t index = 0; index < paths.nodes.size(); ++index) {
        const auto& node = paths.nodes[index];
        if (!node.vehicle || node.water || node.links.size() != 2) continue;
        for (size_t location = 0; location < coordinates.size(); ++location) {
            if (node.position.x * 8.0f != coordinates[location][0] ||
                node.position.y * 8.0f != coordinates[location][1]) continue;
            if (indices[location] != UINT32_MAX) return false;
            indices[location] = index;
        }
    }
    if (std::find(indices.begin(), indices.end(), UINT32_MAX) != indices.end()) return false;
    if (paths.vehicleNodeCount < indices.size()) return false;
    // Require the complete original closed loop before changing any node.
    for (uint32_t index : indices) {
        const auto& links = paths.nodes[index].links;
        if (links[0].target == links[1].target) return false;
        for (const auto& link : links) {
            if (std::find(indices.begin(), indices.end(), link.target) == indices.end()) return false;
            const auto& reverse = paths.nodes[link.target].links;
            if (std::none_of(reverse.begin(), reverse.end(),
                [index](const StorylandNativePathLink& item) { return item.target == index; })) return false;
        }
    }
    uint32_t previous = UINT32_MAX;
    uint32_t current = indices[0];
    for (size_t step = 0; step < indices.size(); ++step) {
        const auto& links = paths.nodes[current].links;
        const uint32_t next = links[0].target == previous ? links[1].target : links[0].target;
        if (next == indices[0] && step + 1 != indices.size()) return false;
        previous = current;
        current = next;
    }
    if (current != indices[0]) return false;
    for (uint32_t index : indices) {
        auto& node = paths.nodes[index];
        node.vehicle = false;
        for (auto& link : node.links) {
            link.trafficLight = false;
            link.crossesRoad = false;
            link.nativeLanes = false;
            link.signalApplies = false;
        }
    }
    for (auto& cell : paths.vcsSearchGrid) {
        auto& roads = cell[0];
        auto& pedestrians = cell[1];
        for (auto current = roads.begin(); current != roads.end();) {
            if (std::find(indices.begin(), indices.end(), *current) != indices.end()) {
                pedestrians.push_back(*current);
                current = roads.erase(current);
            } else ++current;
        }
    }
    paths.vehicleNodeCount -= uint32_t(indices.size());
    paths.pedestrianNodeCount += uint32_t(indices.size());
    return true;
}

}
