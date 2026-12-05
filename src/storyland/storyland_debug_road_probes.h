#pragma once

#include "src/leeds/leeds_native_world.h"
#include <cmath>
#include <vector>

// The simulation records actual wheel/ground traces only while the overlay is on.
struct StorylandDebugRoadProbe {
    StorylandNativePoint start, end;
    float fraction = 1.0f;
};

struct StorylandDebugRoadProbes {
    static constexpr size_t Maximum = 4096;
    bool enabled = false;
    std::vector<StorylandDebugRoadProbe> probes;

    void record(const StorylandNativePoint& start,const StorylandNativePoint& end,float fraction) {
        if(!enabled || probes.size()>=Maximum || !std::isfinite(fraction) || fraction<0 || fraction>1 ||
           !std::isfinite(start.x)||!std::isfinite(start.y)||!std::isfinite(start.z)||
           !std::isfinite(end.x)||!std::isfinite(end.y)||!std::isfinite(end.z))return;
        probes.push_back({start,end,fraction});
    }
    void clear() { probes.clear(); }
};

inline StorylandDebugRoadProbes& storylandDebugRoadProbes() {
    static thread_local StorylandDebugRoadProbes result;
    return result;
}
