#pragma once

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "src/leeds/leeds_native_world.h"

// Physical steering for AI road vehicles. Angles are expressed in degrees.
namespace StorylandVehicleRoadFollow {

constexpr float DegreesToRadians = 0.01745329251994329577f;
constexpr float RadiansToDegrees = 57.295779513082320876f;
constexpr float HalfPi = 1.57079632679489661923f;

inline float pursuitError(float headingError) {
    // Pure pursuit normally uses sin(error). Behind the vehicle this tends
    // back to zero, so a waypoint directly behind produces no steering at
    // all. Keep the closest left/right turn until it comes alongside again.
    return std::clamp(headingError, -HalfPi, HalfPi);
}

inline bool lookAhead(const StorylandNativePaths& paths,
    const StorylandNativeTrafficActor& actor, float distance,
    const StorylandNativeZones* zones, bool avoidLevelTransitions,
    bool fastLane, bool ignoreDisabledRoads, StorylandNativePoint& target) {
    if (actor.node >= paths.nodes.size() || actor.nextNode >= paths.nodes.size() ||
        actor.node == actor.nextNode || !std::isfinite(distance)) return false;
    auto route = actor;
    if (fastLane && route.vehicle && !route.water) route.lane = 0;
    storylandAdvanceNativeTrafficRoute(paths, route, std::clamp(distance, 0.0f, 32.0f),
        zones, avoidLevelTransitions, fastLane, ignoreDisabledRoads);
    return storylandNativeTrafficRoutePosition(paths, route, target, zones,
        avoidLevelTransitions, ignoreDisabledRoads);
}

template <typename Point>
float cornerSpeedLimit(float desiredSpeed, float yaw, const Point& position,
                       const Point& target, float grip, float wheelbase) {
    const float dx = target.x-position.x;
    const float dy = target.y-position.y;
    const float distance = std::max(std::max(0.5f,wheelbase)*0.5f,std::hypot(dx,dy));
    const float desiredYaw = std::atan2(dy,dx)*RadiansToDegrees;
    const float delta = std::remainder(desiredYaw-yaw,360.0f)*DegreesToRadians;
    const float curvature = 2.0f*std::abs(std::sin(pursuitError(delta)))/distance;
    const float cornerLimit = std::sqrt(std::max(0.1f,grip)*9.81f /
                                        std::max(curvature,0.0001f));
    return std::min(std::max(0.0f,desiredSpeed),
                    std::max(2.0f,cornerLimit));
}

template <typename Point>
void updateSteering(float& steeringAngle, float heading, const Point& position,
                   const Point& target, float speed, float wheelbase, float steerLock,
                   float dt, bool twoWheels,
                   float steeringOverride = std::numeric_limits<float>::quiet_NaN()) {
    if (!std::isfinite(dt) || dt <= 0.0f) return;
    const float dx = target.x-position.x;
    const float dy = target.y-position.y;
    const float distance = std::max(0.5f,std::hypot(dx,dy));
    const float targetYaw = std::atan2(dy,dx);
    const float direction = speed < -0.1f ? -1.0f : 1.0f;
    const float yaw = heading*DegreesToRadians+(direction<0.0f?2.0f*HalfPi:0.0f);
    const float error = std::remainder(targetYaw-yaw,6.2831853071795864769f);
    const float curvature = direction*2.0f*std::sin(pursuitError(error))/distance;
    const float requestedSteer = std::atan(curvature*std::max(0.5f,wheelbase)) *
                                 RadiansToDegrees;
    const float steerLimit = std::clamp(std::fabs(steerLock),0.0f,80.0f);
    const float steerResponse = (twoWheels ? 150.0f : 100.0f)*dt;
    const float requested = std::clamp(std::isfinite(steeringOverride) ? steeringOverride : requestedSteer,
        -steerLimit,steerLimit);
    steeringAngle += std::clamp(requested-steeringAngle,-steerResponse,steerResponse);
}

template <typename Actor>
void advanceBody(Actor& actor, float& speed, float& lateralSpeed, float yawVelocity, float dt) {
    if (!std::isfinite(dt) || dt <= 0.0f) return;
    const float yaw = actor.yaw*DegreesToRadians;
    actor.position.x += (std::cos(yaw)*speed-std::sin(yaw)*lateralSpeed)*dt;
    actor.position.y += (std::sin(yaw)*speed+std::cos(yaw)*lateralSpeed)*dt;
    const float rotation = yawVelocity*DegreesToRadians*dt;
    const float cosine = std::cos(rotation), sine = std::sin(rotation);
    const float forward = speed, sideways = lateralSpeed;
    speed = cosine*forward+sine*sideways;
    lateralSpeed = cosine*sideways-sine*forward;
    actor.yaw = std::remainder(actor.yaw+yawVelocity*dt,360.0f);
}

template <typename Actor>
void integrate(Actor& actor, float& steeringAngle, float& yawVelocity,
               float& speed, float& lateralSpeed, float wheelbase,
               float steerLock, float dt, const decltype(actor.position)& target,
               bool twoWheels, float steeringOverride = std::numeric_limits<float>::quiet_NaN(),
               float traction = 1.0f, float contactGrip = 1.0f, float turnMassMultiplier = 1.0f) {
    // The native tyre solver supplies these forces when handling data is available.
    if (!std::isfinite(dt) || dt <= 0.0f) return;
    const float halfWheelbase = std::max(0.5f,wheelbase)*0.5f;
    const float inertia = halfWheelbase*halfWheelbase*std::max(0.1f,turnMassMultiplier);
    const float availableGrip = std::max(0.0f,traction)*std::clamp(contactGrip,0.0f,1.0f)*9.81f;
    const unsigned steps = std::max(1u,unsigned(std::ceil(std::min(dt,1.0f)/0.02f)));
    const float step = dt/float(steps);
    for (unsigned index=0;index<steps;++index) {
        updateSteering(steeringAngle,actor.yaw,actor.position,target,speed,wheelbase,
            steerLock,step,twoWheels,steeringOverride);
        const float angle = steeringAngle*DegreesToRadians;
        const float sine = std::sin(angle), cosine = std::cos(angle);
        const float rotation = yawVelocity*DegreesToRadians;
        const float frontArm = halfWheelbase*cosine;
        const float frontSlip = -sine*speed+cosine*lateralSpeed+frontArm*rotation;
        const float rearSlip = lateralSpeed-halfWheelbase*rotation;
        const float response = 1.0f-std::exp(-step*12.0f);
        const float axleGrip = availableGrip*step*0.5f;
        const float frontImpulse = std::clamp(-frontSlip*response/
            (1.0f+frontArm*frontArm/inertia),-axleGrip,axleGrip);
        const float rearImpulse = std::clamp(-rearSlip*response/
            (1.0f+halfWheelbase*halfWheelbase/inertia),-axleGrip,axleGrip);
        speed -= sine*frontImpulse;
        lateralSpeed += cosine*frontImpulse+rearImpulse;
        yawVelocity += (frontArm*frontImpulse-halfWheelbase*rearImpulse)/inertia*RadiansToDegrees;
        advanceBody(actor,speed,lateralSpeed,yawVelocity,step);
    }
}

inline void updateProgress(const StorylandNativePaths& paths,
    StorylandNativeTrafficActor& actor, const StorylandNativeZones* zones,
    bool avoidLevelTransitions, bool fastLane, bool ignoreDisabledRoads) {
    if (fastLane && actor.vehicle && !actor.water) actor.lane = 0;
    for (unsigned transition = 0; transition < 4; ++transition) {
        if (actor.node >= paths.nodes.size() || actor.nextNode >= paths.nodes.size() ||
            actor.node == actor.nextNode) return;
        const auto& from = paths.nodes[actor.node].position;
        const auto& to = paths.nodes[actor.nextNode].position;
        const float dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
        const float planarSquared = dx * dx + dy * dy;
        const float length = std::sqrt(planarSquared + dz * dz);
        if (planarSquared < .0001f || length < .001f) return;
        const float fraction = ((actor.position.x - from.x) * dx +
            (actor.position.y - from.y) * dy) / planarSquared;
        actor.distance = std::clamp(fraction, 0.0f, 1.0f) * length;
        auto endpoint = actor;
        endpoint.distance = length;
        StorylandNativePoint junction;
        if (!storylandNativeTrafficRoutePosition(paths,endpoint,junction,zones,
            avoidLevelTransitions,ignoreDisabledRoads)) return;
        const float distanceToJunction = std::hypot(actor.position.x-junction.x,
            actor.position.y-junction.y);
        // Crossing the junction's perpendicular plane is not sufficient:
        // a car that missed the turn may be far onto a pavement or park.
        // Keep seeking this lane's junction until the body is near it.
        if (distanceToJunction > 7.0f) return;
        const float beforeJunction = ((junction.x-actor.position.x)*dx+
            (junction.y-actor.position.y)*dy)/std::sqrt(planarSquared);
        if (fraction < 1.0f && beforeJunction > 3.0f)
            return;
        auto progress = actor;
        progress.distance = length;
        storylandAdvanceNativeTrafficRoute(paths, progress, .01f, zones,
            avoidLevelTransitions, fastLane, ignoreDisabledRoads);
        if (progress.node == actor.node && progress.nextNode == actor.nextNode) return;
        if (fraction < 1.0f) {
            if (progress.nextNode >= paths.nodes.size() || progress.node == progress.nextNode)
                return;
            auto outgoing = progress;
            outgoing.distance = std::min(3.0f,std::hypot(
                paths.nodes[outgoing.nextNode].position.x-to.x,
                paths.nodes[outgoing.nextNode].position.y-to.y));
            StorylandNativePoint following;
            if (!storylandNativeTrafficRoutePosition(paths,outgoing,following,zones,
                avoidLevelTransitions,ignoreDisabledRoads)) return;
            const float nextX = following.x-junction.x;
            const float nextY = following.y-junction.y;
            const float nextLength = std::hypot(nextX, nextY);
            if (nextLength < .001f) return;
            const float travelled = ((actor.position.x-junction.x)*nextX+
                (actor.position.y-junction.y)*nextY)/nextLength;
            const float heading = actor.yaw * DegreesToRadians;
            const float direction = (std::cos(heading) * nextX +
                std::sin(heading) * nextY) / nextLength;
            if (travelled < .15f || direction <= 0.0f) return;
        }
        actor = std::move(progress);
    }
}

} // namespace StorylandVehicleRoadFollow
