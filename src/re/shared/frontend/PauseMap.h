#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

inline void storylandUpdatePauseMap(float& zoom, float& panX, float& panY,
    float worldSpan, float seconds, float horizontal, float vertical,
    float zoomSteps, bool invertedMap) {
    if (!std::isfinite(zoom)) zoom = 1.0f;
    if (!std::isfinite(panX)) panX = 0.0f;
    if (!std::isfinite(panY)) panY = 0.0f;
    zoom = std::clamp(zoom, 1.0f, 8.0f);
    if (std::isfinite(zoomSteps))
        zoom = std::clamp(zoom * std::pow(1.2f, std::clamp(zoomSteps, -20.0f, 20.0f)), 1.0f, 8.0f);
    if (!std::isfinite(worldSpan) || worldSpan <= 0.0f) {
        panX = panY = 0.0f;
        return;
    }
    if (std::isfinite(seconds) && seconds > 0.0f) {
        const float speed = worldSpan * std::min(seconds, 0.1f) * 0.5f / zoom;
        if (std::isfinite(horizontal)) panX += std::clamp(horizontal, -1.0f, 1.0f) * speed * (invertedMap ? -1.0f : 1.0f);
        if (std::isfinite(vertical)) panY += std::clamp(vertical, -1.0f, 1.0f) * speed;
    }
    const float limit = worldSpan * 0.5f * (1.0f - 1.0f / zoom);
    panX = std::clamp(panX, -limit, limit);
    panY = std::clamp(panY, -limit, limit);
}

inline void storylandCyclePauseMapLayer(int32_t& layer) {
    layer = layer < -1 || layer >= 2 ? -1 : layer + 1;
}

struct StorylandPauseMapWaypoint {
    bool active = false;
    bool legend = false;
    float x = 0.0f, y = 0.0f;
    float cursorX = 0.0f, cursorY = 0.0f;
};

inline void storylandMovePauseMapCursor(StorylandPauseMapWaypoint& waypoint,
    float horizontal, float vertical, float seconds) {
    if (!std::isfinite(waypoint.cursorX)) waypoint.cursorX = 0.0f;
    if (!std::isfinite(waypoint.cursorY)) waypoint.cursorY = 0.0f;
    if (std::isfinite(seconds) && seconds > 0.0f) {
        const float step = std::min(seconds, 0.1f) * 1.2f;
        if (std::isfinite(horizontal)) waypoint.cursorX += std::clamp(horizontal,-1.0f,1.0f)*step;
        if (std::isfinite(vertical)) waypoint.cursorY += std::clamp(vertical,-1.0f,1.0f)*step;
    }
    waypoint.cursorX = std::clamp(waypoint.cursorX,-1.0f,1.0f);
    waypoint.cursorY = std::clamp(waypoint.cursorY,-1.0f,1.0f);
}

inline std::array<float,2> storylandPauseMapCursorWorld(const StorylandPauseMapWaypoint& waypoint,
    float worldMinimum, float worldSpan, float zoom, float panX, float panY, bool invertedMap) {
    if (!std::isfinite(worldMinimum) || !std::isfinite(worldSpan) || worldSpan <= 0.0f)
        return {0.0f,0.0f};
    if (!std::isfinite(zoom)) zoom = 1.0f;
    zoom = std::clamp(zoom,1.0f,8.0f);
    if (!std::isfinite(panX)) panX = 0.0f;
    if (!std::isfinite(panY)) panY = 0.0f;
    const float x = std::isfinite(waypoint.cursorX) ? std::clamp(waypoint.cursorX,-1.0f,1.0f) : 0.0f;
    const float y = std::isfinite(waypoint.cursorY) ? std::clamp(waypoint.cursorY,-1.0f,1.0f) : 0.0f;
    const float center = worldMinimum + worldSpan*0.5f;
    return {std::clamp(center+panX+x*worldSpan*0.5f/zoom*(invertedMap?-1.0f:1.0f),worldMinimum,worldMinimum+worldSpan),
        std::clamp(center+panY-y*worldSpan*0.5f/zoom,worldMinimum,worldMinimum+worldSpan)};
}

inline void storylandTogglePauseMapWaypoint(StorylandPauseMapWaypoint& waypoint,
    float worldMinimum,float worldSpan,float zoom,float panX,float panY,bool invertedMap) {
    if (!std::isfinite(worldMinimum) || !std::isfinite(worldSpan) || worldSpan <= 0.0f) return;
    if (!std::isfinite(zoom)) zoom = 1.0f;
    zoom = std::clamp(zoom, 1.0f, 8.0f);
    const auto point=storylandPauseMapCursorWorld(waypoint,worldMinimum,worldSpan,zoom,panX,panY,invertedMap);
    const float clearRadius = worldSpan / zoom * 0.035f;
    if (waypoint.active && std::isfinite(waypoint.x) && std::isfinite(waypoint.y) &&
        std::hypot(waypoint.x - point[0], waypoint.y - point[1]) <= clearRadius) {
        waypoint.active = false;
        return;
    }
    waypoint.x=point[0]; waypoint.y=point[1]; waypoint.active=true;
}
