#pragma once

#include "src/leeds/leeds_native_world.h"
#include "src/re/shared/frontend/PauseMap.h"
#include <cstdint>
#include <string>
#include <vector>

// A route follows directed native road links. Endpoints are projected onto
// those links; it never invents a straight road across unconnected terrain.
class StorylandGpsRoute {
public:
    void update(const StorylandNativePaths& paths, const StorylandNativePoint& player,
        const StorylandPauseMapWaypoint& waypoint, bool enabled,
        const std::vector<StorylandRoadChange>* roadChanges = nullptr);
    void clear();
    const std::vector<StorylandNativePoint>& points() const { return points_; }
    const std::string& status() const { return status_; }

private:
    std::vector<StorylandNativePoint> points_;
    std::string status_;
    StorylandNativePoint lastPlayer_{};
    float lastWaypointX_=0, lastWaypointY_=0;
    uint64_t lastRoadRevision_=0;
    const StorylandNativePaths* lastPaths_=nullptr;
    const StorylandNativePathNode* lastNodes_=nullptr;
    size_t lastNodeCount_=0;
    bool planned_=false;
};
