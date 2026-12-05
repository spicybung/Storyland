#pragma once
#include "src/re/shared/world/AmbientPlanes.h"
#include "src/storyland/storyland_play_test.h"
#include "src/storyland/storyland_vehicle_occupants.h"

inline bool storylandAmbientPlaneModel(const StorylandPlayTestAsset& asset,
    StorylandAmbientPlanes::Model& result) {
    const auto& points = asset.model.previewPoints();
    if (points.empty() || asset.model.previewTriangles().empty()) return false;
    const auto& root = asset.vehicleDefinition.previewRoot;
    float radius = 0;
    for (const auto& point : points) {
        if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z)) return false;
        radius = std::max(radius, std::hypot(point.x - root[12], point.y - root[13], point.z - root[14]));
    }
    if (radius < 3.0f || radius > 35.0f) return false;
    result.radius = radius;
    result.speed = asset.name.find("learjet") != std::string::npos ? 68.0f : 48.0f;
    return true;
}

inline void storylandConfigureAmbientPlanes(StorylandAmbientPlanes::State& state,
    const std::vector<StorylandPlayTestAsset>& assets) {
    state = {};
    for (const auto& asset : assets) {
        StorylandAmbientPlanes::Model model;
        if (!storylandAmbientPlaneModel(asset, model)) {
            state.models.clear();
            return;
        }
        state.models.push_back(model);
    }
}

inline StorylandVehicleMatrix storylandAmbientPlaneFrame(const StorylandPlayTestAsset& asset,
    const StorylandAmbientPlanes::Flight& flight) {
    const auto& direction = flight.direction;
    const auto& position = flight.position;
    const StorylandVehicleMatrix entity{
        direction.y, -direction.x, 0, 0,
        direction.x, direction.y, 0, 0,
        0, 0, 1, 0,
        position.x, position.y, position.z, 1};
    return storylandVehicleMeshFrame(asset.vehicleDefinition, {position.x, position.y, position.z},
        flight.yaw, 0, 0, 0, 0, false, &entity);
}
