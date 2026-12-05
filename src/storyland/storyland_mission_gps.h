#pragma once

#include "src/re/shared/frontend/PauseMap.h"
#include "src/storyland/storyland_mission_marker_priority.h"
#include "src/storyland/storyland_mission_radar.h"

#include <array>
#include <cmath>
#include <limits>
#include <string_view>

// A user waypoint always takes precedence. Mission routes use only authored
// mission checkpoints and recognizable mission blips, not arbitrary shops,
// taxis, pickups, or other background radar icons.
inline StorylandPauseMapWaypoint storylandResolveMissionGpsDestination(
    const StorylandPauseMapWaypoint& userWaypoint,
    const StorylandMissionEnvironment* mission,
    const StorylandNativePoint& player, bool missionRoutesEnabled, bool vcs) {
    if (userWaypoint.active) return userWaypoint;
    StorylandPauseMapWaypoint result{};
    if (!missionRoutesEnabled || !mission || !storylandRadarFinitePoint(player)) return result;

    double nearest = std::numeric_limits<double>::infinity();
    int bestPriority = std::numeric_limits<int>::max();
    const auto consider = [&](float x, float y, float z, int priority) {
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return;
        const double dx = double(x) - player.x;
        const double dy = double(y) - player.y;
        const double distance = dx * dx + dy * dy;
        if (!std::isfinite(distance) || priority > bestPriority ||
            (priority == bestPriority && distance >= nearest)) return;
        bestPriority = priority;
        nearest = distance;
        result.active = true;
        result.x = x;
        result.y = y;
    };

    for (const auto& entry : mission->frameScriptCheckpoints) {
        const auto& marker = entry.second;
        if (marker.area != mission->area || marker.type == 3 || marker.type == 7 ||
            !std::isfinite(marker.radius) || marker.radius <= 0) continue;
        consider(marker.position[0], marker.position[1], marker.position[2], 0);
    }
    for (const auto& marker : mission->markers) {
        if (!storylandMissionMarkerVisibleInArea(marker, mission->area, vcs) || marker.type == 7 ||
            !std::isfinite(marker.radius) || marker.radius <= 0) continue;
        consider(marker.x, marker.y, marker.z, 1);
    }

    const bool activeMission = mission->activeMissionScriptName &&
        !mission->activeMissionScriptName().empty();
    for (const auto& blip : mission->radarBlips) {
        if (!storylandMissionRadarTraceDisplayed(*mission, blip, vcs, false)) continue;
        using Entity = StorylandMissionEnvironment::BlipEntity;
        if (blip.entity == Entity::Character &&
            (blip.entityHandle == 0 || (!vcs && blip.entityHandle == 1))) continue;

        const std::string_view sprite = storylandRadarSpriteName(vcs, blip.sprite);
        const bool contact = blip.entity == Entity::Coordinate || blip.entity == Entity::ContactPoint;
        const bool missionContact = contact && (
            sprite == "radar_bryan" || sprite == "radar_gonz" || sprite == "radar_lance" ||
            sprite == "radar_louise" || sprite == "radar_marty" || sprite == "radar_phil" ||
            sprite == "radar_reni" || sprite == "radar_diaz" || sprite == "radar_jerry" ||
            sprite == "radar_mendez" || sprite == "radar_umberto" || sprite == "radar_cipriani" ||
            sprite == "radar_donald" || sprite == "radar_joseph" || sprite == "radar_leone" ||
            sprite == "radar_maria" || sprite == "radar_mcray" || sprite == "radar_toshiko" ||
            sprite == "radar_vincenzo");
        const bool missionObjective = activeMission && (blip.sprite == 0 || sprite == "mp_objective");
        if (!missionContact && !missionObjective) continue;
        StorylandNativePoint point;
        if (storylandMissionBlipPosition(*mission, blip, point, vcs))
            consider(point.x, point.y, point.z, missionObjective ? 0 : 2);
    }
    return result;
}
