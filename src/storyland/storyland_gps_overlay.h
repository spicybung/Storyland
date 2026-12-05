#pragma once

#include "imgui.h"
#include "src/storyland/storyland_vehicle_transition.h"
#include <algorithm>
#include <cmath>

// Vehicle entry and hijacking count as being in the vehicle for navigation;
// the route can appear as soon as the transition starts.
inline bool storylandGpsVehicleVisible(int occupiedVehicle, StorylandVehicleAction action,
    int transitionVehicle, bool prepared, StorylandVehiclePhase phase) {
    if (occupiedVehicle >= 0) return true;
    if (transitionVehicle < 0 || !prepared ||
        (action != StorylandVehicleAction::Enter && action != StorylandVehicleAction::Hijack)) return false;
    return phase != StorylandVehiclePhase::Approach && phase != StorylandVehiclePhase::Done;
}

inline ImU32 storylandGpsRouteColor(bool vcs) {
    return vcs ? IM_COL32(252,142,172,255) : IM_COL32(18,38,112,255);
}

inline ImU32 storylandGpsOutlineColor(bool vcs) {
    return vcs ? IM_COL32(100,20,65,230) : IM_COL32(2,10,38,230);
}

// Clip a screen-space route segment to the radar ellipse. Both endpoints may
// lie outside while the segment passes through the visible radar.
inline bool storylandClipGpsRadarSegment(ImVec2 center, ImVec2 radius, ImVec2& start, ImVec2& end) {
    if (!std::isfinite(center.x) || !std::isfinite(center.y) ||
        !std::isfinite(radius.x) || !std::isfinite(radius.y) || radius.x <= 0 || radius.y <= 0 ||
        !std::isfinite(start.x) || !std::isfinite(start.y) ||
        !std::isfinite(end.x) || !std::isfinite(end.y)) return false;
    const double x = (double(start.x) - center.x) / radius.x;
    const double y = (double(start.y) - center.y) / radius.y;
    const double dx = (double(end.x) - start.x) / radius.x;
    const double dy = (double(end.y) - start.y) / radius.y;
    const double a = dx*dx + dy*dy;
    const double c = x*x + y*y - 1.0;
    if (a <= 1.0e-20) return c <= 0.0;
    const double b = 2.0 * (x*dx + y*dy);
    const double discriminant = b*b - 4.0*a*c;
    if (discriminant < 0.0) return false;
    const double root = std::sqrt(std::max(0.0, discriminant));
    const double first = std::max(0.0, (-b - root) / (2.0*a));
    const double last = std::min(1.0, (-b + root) / (2.0*a));
    if (first > last) return false;
    const ImVec2 original = start;
    const double differenceX = double(end.x) - start.x;
    const double differenceY = double(end.y) - start.y;
    start = ImVec2(float(original.x + differenceX*first), float(original.y + differenceY*first));
    end = ImVec2(float(original.x + differenceX*last), float(original.y + differenceY*last));
    return true;
}
