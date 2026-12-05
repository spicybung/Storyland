#pragma once

#include "src/leeds/leeds_native_world.h"

#include <cmath>
#include <limits>

namespace StorylandTrafficSignals {

inline float remainingDistance(const StorylandNativePathNode& from,
    const StorylandNativePathNode& to, const StorylandNativePathLink& link,
    const StorylandNativePoint& position) {
    if (link.nativeStopLine) {
        return (link.stopPosition.x - position.x) * link.stopDirection.x +
            (link.stopPosition.y - position.y) * link.stopDirection.y;
    }

    const float x = to.position.x - from.position.x;
    const float y = to.position.y - from.position.y;
    const float length = std::hypot(x, y);
    if (!std::isfinite(length) || length < 0.001f)
        return std::numeric_limits<float>::infinity();
    return ((0.5f * (from.position.x + to.position.x) - position.x) * x +
        (0.5f * (from.position.y + to.position.y) - position.y) * y) / length;
}

template <typename Callback>
inline void forApproachingLinks(const StorylandNativePaths& paths,
    const StorylandNativeTrafficActor& actor, Callback callback) {
    const auto visit = [&](uint32_t from, uint32_t to) {
        if (from >= paths.nodes.size() || to >= paths.nodes.size() || from == to) return;
        const auto& node = paths.nodes[from];
        for (const auto& link : node.links) {
            if (link.target == to && link.signalApplies)
                callback(link, remainingDistance(node, paths.nodes[to], link, actor.position));
        }
    };
    visit(actor.node, actor.nextNode);
    visit(actor.previousNode, actor.node);
}

}
