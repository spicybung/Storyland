#pragma once
#include "src/leeds/leeds_native_world.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <string>
#include <vector>

namespace StorylandAmbientPlanes {

constexpr size_t maximumFlights = 2;
constexpr float forbiddenZoneClearance = 120.0f;
constexpr float buildingClearance = 100.0f;
constexpr float minimumAltitude = 220.0f;
constexpr float maximumHeightAboveFocus = 650.0f;
constexpr float approachDistance = 1400.0f;
constexpr float retirementDistance = 1600.0f;

struct Model {
    float radius = 12.0f;
    float speed = 48.0f;
};

struct Flight {
    size_t model = 0;
    StorylandNativePoint origin;
    StorylandNativePoint direction;
    StorylandNativePoint position;
    double travelled = 0;
    double age = 0;
    float speed = 0;
    float yaw = 0;
    float rotorAngle = 0;
    uint8_t alpha = 0;
    bool active = false;
};

struct State {
    std::vector<Model> models;
    std::array<Flight, maximumFlights> flights{};
    uint32_t random = 0x41A7B31Du;
    double untilNextFlight = 12.0;
    bool exterior = false;

    void stop() {
        flights = {};
        untilNextFlight = 12.0;
        exterior = false;
    }
};

using Visibility = std::function<bool(const StorylandNativePoint&, float)>;

inline float randomUnit(uint32_t& state) {
    state = state * 1664525u + 1013904223u;
    return float(state >> 8) / 16777216.0f;
}

inline bool finite(const StorylandNativePoint& point) {
    return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
}

inline bool fortBaxterZone(const StorylandNativeZone& zone) {
    return zone.name == "ARMYBAS" || zone.name == "ARMYB" || zone.name == "FORTBAX";
}

inline bool validBounds(const StorylandNativePoint& minimum, const StorylandNativePoint& maximum) {
    return finite(minimum) && finite(maximum) && minimum.x < maximum.x && minimum.y < maximum.y;
}

inline std::array<float, 2> lineProjection(const StorylandNativePoint& minimum,
    const StorylandNativePoint& maximum, const StorylandNativePoint& normal) {
    const float x0 = normal.x * minimum.x;
    const float x1 = normal.x * maximum.x;
    const float y0 = normal.y * minimum.y;
    const float y1 = normal.y * maximum.y;
    return {std::min(x0, x1) + std::min(y0, y1), std::max(x0, x1) + std::max(y0, y1)};
}

inline bool routeAvoidsFortBaxter(const StorylandNativeWorld& world,
    const StorylandNativePoint& origin, const StorylandNativePoint& direction, float radius) {
    if (!world.zones.vcs) return true;
    const StorylandNativePoint normal{-direction.y, direction.x, 0};
    const float offset = origin.x * normal.x + origin.y * normal.y;
    bool found = false;
    for (const auto* zones : {&world.zones.navigation, &world.zones.information, &world.zones.map}) {
        for (const auto& zone : *zones) {
            if (!fortBaxterZone(zone) || !validBounds(zone.minimum, zone.maximum)) continue;
            found = true;
            const auto interval = lineProjection(zone.minimum, zone.maximum, normal);
            const float margin = forbiddenZoneClearance + radius;
            if (offset >= interval[0] - margin && offset <= interval[1] + margin) return false;
        }
    }
    return found;
}

inline bool instanceBounds(const StorylandNativeCollisionInstance& instance,
    const StorylandNativeCollisionModel& model, StorylandNativePoint& minimum,
    StorylandNativePoint& maximum) {
    minimum = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max()};
    maximum = {-minimum.x, -minimum.y, -minimum.z};
    for (unsigned corner = 0; corner < 8; ++corner) {
        const float x = corner & 1 ? model.maximum.x : model.minimum.x;
        const float y = corner & 2 ? model.maximum.y : model.minimum.y;
        const float z = corner & 4 ? model.maximum.z : model.minimum.z;
        const auto& matrix = instance.matrix;
        const StorylandNativePoint point{
            matrix[0] * x + matrix[4] * y + matrix[8] * z + matrix[12],
            matrix[1] * x + matrix[5] * y + matrix[9] * z + matrix[13],
            matrix[2] * x + matrix[6] * y + matrix[10] * z + matrix[14]};
        if (!finite(point)) return false;
        minimum.x = std::min(minimum.x, point.x);
        minimum.y = std::min(minimum.y, point.y);
        minimum.z = std::min(minimum.z, point.z);
        maximum.x = std::max(maximum.x, point.x);
        maximum.y = std::max(maximum.y, point.y);
        maximum.z = std::max(maximum.z, point.z);
    }
    return true;
}

inline bool routeAltitude(const StorylandNativeWorld& world, const StorylandNativePoint& origin,
    const StorylandNativePoint& direction, float radius, float& altitude) {
    if (world.instances.empty() || world.collisionModels.empty()) return false;
    const StorylandNativePoint normal{-direction.y, direction.x, 0};
    const float offset = origin.x * normal.x + origin.y * normal.y;
    altitude = std::max(minimumAltitude, origin.z + 140.0f);
    for (const auto& instance : world.instances) {
        const auto found = world.collisionModels.find(instance.modelId);
        if (found == world.collisionModels.end()) continue;
        StorylandNativePoint minimum, maximum;
        if (!instanceBounds(instance, found->second, minimum, maximum)) return false;
        const auto interval = lineProjection(minimum, maximum, normal);
        const float corridor = radius + 35.0f;
        if (offset < interval[0] - corridor || offset > interval[1] + corridor) continue;
        altitude = std::max(altitude, maximum.z + buildingClearance + radius);
    }
    return std::isfinite(altitude);
}

inline bool createFlight(State& state, const StorylandNativeWorld& world,
    const StorylandNativePoint& focus, const Visibility& visible, Flight& result) {
    if (state.models.empty() || !visible || !finite(focus)) return false;
    for (unsigned attempt = 0; attempt < 24; ++attempt) {
        const size_t modelIndex = std::min(state.models.size() - 1,
            size_t(randomUnit(state.random) * float(state.models.size())));
        const auto& model = state.models[modelIndex];
        if (!std::isfinite(model.radius) || model.radius <= 0 || model.radius > 35 ||
            !std::isfinite(model.speed) || model.speed < 20 || model.speed > 100) continue;
        const float angle = randomUnit(state.random) * 6.28318530718f;
        const StorylandNativePoint direction{std::cos(angle), std::sin(angle), 0};
        const StorylandNativePoint normal{-direction.y, direction.x, 0};
        const float side = (randomUnit(state.random) - .5f) * 600.0f;
        StorylandNativePoint center{focus.x + normal.x * side, focus.y + normal.y * side, focus.z};
        if (!routeAvoidsFortBaxter(world, center, direction, model.radius)) continue;
        float altitude = 0;
        if (!routeAltitude(world, center, direction, model.radius, altitude)) continue;
        for (const auto& flight : state.flights) {
            if (!flight.active || flight.model >= state.models.size()) continue;
            const float separation = model.radius + state.models[flight.model].radius + 60.0f;
            if (std::abs(altitude - flight.position.z) < separation)
                altitude = flight.position.z + separation;
        }
        if (altitude > focus.z + maximumHeightAboveFocus) continue;
        center.z = altitude;
        StorylandNativePoint origin{center.x - direction.x * approachDistance,
            center.y - direction.y * approachDistance, altitude};
        if (visible(origin, model.radius + 10.0f)) {
            origin.x = center.x + direction.x * approachDistance;
            origin.y = center.y + direction.y * approachDistance;
            if (visible(origin, model.radius + 10.0f)) continue;
            result.direction = {-direction.x, -direction.y, 0};
        } else result.direction = direction;
        result.model = modelIndex;
        result.origin = result.position = origin;
        result.speed = model.speed;
        result.yaw = std::atan2(result.direction.y, result.direction.x) * 57.2957795131f;
        result.active = true;
        return true;
    }
    return false;
}

inline void advance(State& state, const StorylandNativeWorld* world,
    const StorylandNativePoint& focus, double seconds, bool allowed, const Visibility& visible) {
    if (!allowed || !world || state.models.empty()) {
        state.stop();
        return;
    }
    state.exterior = true;
    if (!std::isfinite(seconds) || seconds <= 0 || !finite(focus)) return;
    for (auto& flight : state.flights) {
        if (!flight.active || flight.model >= state.models.size()) continue;
        flight.age += seconds;
        flight.travelled += double(flight.speed) * seconds;
        flight.position.x = flight.origin.x + flight.direction.x * float(flight.travelled);
        flight.position.y = flight.origin.y + flight.direction.y * float(flight.travelled);
        flight.rotorAngle = float(std::fmod(flight.age * 105.0, 6.283185307179586));
        flight.alpha = uint8_t(std::clamp(flight.age / 2.0, 0.0, 1.0) * 255.0);
        const float distance = std::hypot(flight.position.x - focus.x, flight.position.y - focus.y);
        if (flight.travelled >= approachDistance && distance > retirementDistance && visible &&
            !visible(flight.position, state.models[flight.model].radius + 10.0f)) flight = {};
    }
    state.untilNextFlight -= seconds;
    if (state.untilNextFlight > 0) return;
    auto available = std::find_if(state.flights.begin(), state.flights.end(),
        [](const Flight& flight) { return !flight.active; });
    if (available == state.flights.end()) return;
    Flight flight;
    if (createFlight(state, *world, focus, visible, flight)) {
        *available = flight;
        state.untilNextFlight = 34.0 + randomUnit(state.random) * 16.0;
    } else state.untilNextFlight = 8.0;
}

}
