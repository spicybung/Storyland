#pragma once

#include "src/leeds/leeds_native_world.h"
#include "src/storyland/storyland_ped_navigation.h"
#include <limits>

struct StorylandPedestrianRouteProjection {
    bool found = false;
    float separation = std::numeric_limits<float>::infinity();
};

inline StorylandNativeTrafficActor storylandPreviewPedestrianRoute(
    const StorylandNativePaths& paths,const StorylandNativeTrafficActor& actor,float travel) {
    auto result=actor;
    if(!std::isfinite(travel)||travel<=0||actor.node>=paths.nodes.size()||
        actor.nextNode>=paths.nodes.size()||!std::isfinite(actor.distance))return result;
    const auto& from=paths.nodes[actor.node].position;
    const auto& to=paths.nodes[actor.nextNode].position;
    const float length=std::hypot(to.x-from.x,to.y-from.y,to.z-from.z);
    if(!std::isfinite(length)||length<=.00001f)return result;
    const float remaining=std::max(0.0f,length-actor.distance);
    if(remaining<=.00001f) {
        result.position={to.x,to.y,to.z+actor.groundOffset};
        return result;
    }
    // Finish the current edge before previewing the next turn or crossing.
    storylandAdvanceNativeTraffic(paths,result,std::min(travel,remaining)/1.25f);
    return result;
}

inline StorylandPedestrianRouteProjection storylandRejoinPedestrianRoute(
    const StorylandNativePaths& paths, StorylandNativeTrafficActor& actor,
    float maximumDistance = 4.0f, float maximumHeightDifference = 2.0f) {
    StorylandPedestrianRouteProjection result;
    if (actor.vehicle || actor.water || !std::isfinite(actor.yaw) ||
        !StorylandPedNavigation::finite({actor.position.x,actor.position.y,actor.position.z}) ||
        !std::isfinite(maximumDistance) || maximumDistance < 0 ||
        !std::isfinite(maximumHeightDifference) || maximumHeightDifference < 0) return result;
    const float radians = actor.yaw * .01745329251994329577f;
    const float headingX = std::cos(radians), headingY = std::sin(radians);
    uint32_t bestFrom = UINT32_MAX, bestTo = UINT32_MAX;
    float bestFraction = 0, bestLength = 0, bestHeight = 0;
    float bestHeading = -2, bestDistanceSquared = maximumDistance * maximumDistance;
    bool bestCrossing = false;
    const auto usable = [&](uint32_t node) {
        return node < paths.nodes.size() && !paths.nodes[node].vehicle &&
            !paths.nodes[node].water && !paths.nodes[node].disabled;
    };
    for (uint32_t from = 0; from < paths.nodes.size(); ++from) {
        if (!usable(from)) continue;
        const auto& start = paths.nodes[from].position;
        if (!StorylandPedNavigation::finite({start.x,start.y,start.z})) continue;
        for (const auto& link : paths.nodes[from].links) {
            const uint32_t to = link.target;
            if (to == from || !usable(to)) continue;
            const auto& end = paths.nodes[to].position;
            if (!StorylandPedNavigation::finite({end.x,end.y,end.z})) continue;
            const float x = end.x-start.x, y = end.y-start.y, z = end.z-start.z;
            const float horizontalSquared = x*x+y*y;
            if (!std::isfinite(horizontalSquared) || horizontalSquared <= .000001f) continue;
            const float fraction = std::clamp(((actor.position.x-start.x)*x+
                (actor.position.y-start.y)*y)/horizontalSquared,0.0f,1.0f);
            const float dx = actor.position.x-(start.x+x*fraction);
            const float dy = actor.position.y-(start.y+y*fraction);
            const float dz = actor.position.z-(start.z+z*fraction);
            if (std::fabs(dz) > maximumHeightDifference) continue;
            const float distanceSquared = dx*dx+dy*dy+dz*dz;
            if (!std::isfinite(distanceSquared) || distanceSquared > maximumDistance*maximumDistance)
                continue;
            const float alignment = (headingX*x+headingY*y)/std::sqrt(horizontalSquared);
            const bool tiedDistance = std::fabs(distanceSquared-bestDistanceSquared) <= .0001f;
            const bool currentEdge = from == actor.node && to == actor.nextNode;
            if (bestFrom != UINT32_MAX && distanceSquared >= bestDistanceSquared-.0001f &&
                (!tiedDistance || alignment < bestHeading+.0001f) &&
                !(tiedDistance && std::fabs(alignment-bestHeading) <= .0001f && currentEdge)) continue;
            bestFrom = from;
            bestTo = to;
            bestFraction = fraction;
            bestLength = std::hypot(x,y,z);
            bestHeight = dz;
            bestHeading = alignment;
            bestDistanceSquared = distanceSquared;
            bestCrossing = link.crossesRoad;
        }
    }
    if (bestFrom == UINT32_MAX) return result;
    const bool sameEdge = bestFrom == actor.node && bestTo == actor.nextNode;
    const bool reversedEdge = bestFrom == actor.nextNode && bestTo == actor.node;
    if (!sameEdge) {
        actor.previousNode = UINT32_MAX;
        if (!reversedEdge) {
            // A follower already inside a crossing must finish crossing,
            // even if its formation has only now joined this path edge.
            actor.crossingCommitted = bestCrossing && bestDistanceSquared < 1.0f &&
                bestFraction*bestLength > .5f && (1-bestFraction)*bestLength > .5f;
        }
    }
    // Reconcile route bookkeeping with the body; never snap the body onto a path.
    actor.node = bestFrom;
    actor.nextNode = bestTo;
    actor.distance = bestFraction*bestLength;
    actor.groundOffset = bestHeight;
    result.found = true;
    result.separation = std::sqrt(bestDistanceSquared);
    return result;
}

inline StorylandNativeTrafficActor storylandCommitPedestrianRoute(
    const StorylandNativePaths& paths, const StorylandNativeTrafficActor& previous,
    const StorylandNativePoint& position, float heading) {
    using StorylandPedNavigation::Point;
    const Point resolved{position.x,position.y,position.z};
    if (!StorylandPedNavigation::finite(resolved) || !std::isfinite(heading)) return previous;
    StorylandNativeTrafficActor result = previous;
    result.position = position;
    result.yaw = heading;
    if (previous.vehicle || previous.water || previous.node >= paths.nodes.size() ||
        previous.nextNode >= paths.nodes.size() || previous.node == previous.nextNode ||
        !std::isfinite(previous.distance) || !std::isfinite(previous.groundOffset)) return result;
    const auto& from = paths.nodes[previous.node].position;
    const auto& to = paths.nodes[previous.nextNode].position;
    const float x = to.x - from.x, y = to.y - from.y, z = to.z - from.z;
    const float length = std::hypot(x,y,z);
    if (!std::isfinite(length) || length <= .00001f) return result;
    result.distance = StorylandPedNavigation::edgeDistance(
        {from.x,from.y,from.z}, {to.x,to.y,to.z},
        {previous.position.x,previous.position.y,previous.position.z}, resolved, previous.distance);
    const float reached = ((position.x-from.x)*x + (position.y-from.y)*y +
        (position.z-previous.groundOffset-from.z)*z) / length;
    if (result.distance >= length - .0001f && reached >= length - .05f) {
        // Route previews may already have crossed a corner; only committed
        // body travel is allowed to consume the actual junction here.
        result.distance = std::min(std::clamp(previous.distance,0.0f,length),
            std::nextafter(length,0.0f));
        storylandAdvanceNativeTrafficRoute(paths,result,length-result.distance);
        if (result.node < paths.nodes.size() && result.nextNode < paths.nodes.size() &&
            result.node != result.nextNode) {
            const auto& start = paths.nodes[result.node].position;
            const auto& end = paths.nodes[result.nextNode].position;
            const float dx = end.x-start.x, dy = end.y-start.y, dz = end.z-start.z;
            const float edge = std::hypot(dx,dy,dz);
            if (edge > .00001f) result.distance = std::clamp(
                ((position.x-start.x)*dx + (position.y-start.y)*dy +
                    (position.z-previous.groundOffset-start.z)*dz)/edge,0.0f,edge);
        }
    }
    if (result.node < paths.nodes.size() && result.nextNode < paths.nodes.size()) {
        const auto& start = paths.nodes[result.node].position;
        const auto& end = paths.nodes[result.nextNode].position;
        const float edge = std::hypot(end.x-start.x,end.y-start.y,end.z-start.z);
        const float fraction = edge > .00001f ? std::clamp(result.distance/edge,0.0f,1.0f) : 0;
        result.groundOffset = position.z - (start.z+(end.z-start.z)*fraction);
    }
    result.position = position;
    result.yaw = heading;
    return result;
}
