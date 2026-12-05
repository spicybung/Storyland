#pragma once
#include "src/leeds/leeds_native_world.h"
#include "src/storyland/storyland_vehicle_contact.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

struct StorylandRoadSkid {
    StorylandNativePoint start, end, normal;
    float width = .18f, remaining = 25, lifetime = 25, opacity = 1;
    int area = 0;
    bool blood = false;
    float textureStart=0,textureEnd=1;
    float fadeSeconds=5;
};

enum class StorylandRoadSkidType : uint8_t { Normal, Mud, Sand, Blood };

struct StorylandRoadSkidTrail {
    std::array<StorylandNativePoint,16> points{},sides{};
    uint64_t identity=0;
    uint32_t lastSample=0,fadeStart=0,fadeEnd=0;
    unsigned count=0;
    int area=0;
    StorylandRoadSkidType type=StorylandRoadSkidType::Normal;
    bool active=true,updated=true,vcs=true;
};

inline StorylandRoadSkidType storylandRoadSkidType(uint8_t surface) {
    if(surface==2||surface==4)return StorylandRoadSkidType::Mud;
    if(surface==18||surface==33)return StorylandRoadSkidType::Sand;
    return StorylandRoadSkidType::Normal;
}

inline void storylandFinishRoadSkidTrail(StorylandRoadSkidTrail& trail,uint32_t now,
    bool fullLength=false) {
    if(!trail.active)return;
    trail.active=false;
    const unsigned last=trail.count?trail.count-1:0;
    const uint32_t rest=fullLength||last>=9?10000:last>=4?5000:2500;
    trail.fadeStart=now+rest;
    trail.fadeEnd=now+rest*2;
}

inline void storylandFinishRoadSkidTrail(std::vector<StorylandRoadSkidTrail>& trails,
    uint64_t identity,uint32_t now) {
    for(auto& trail:trails)
        if(trail.identity==identity&&trail.active)storylandFinishRoadSkidTrail(trail,now);
}

inline void storylandUpdateRoadSkidTrails(std::vector<StorylandRoadSkidTrail>& trails,uint32_t now) {
    for(auto& trail:trails) {
        if(trail.active&&!trail.updated)storylandFinishRoadSkidTrail(trail,now);
        trail.updated=false;
    }
    trails.erase(std::remove_if(trails.begin(),trails.end(),[&](const auto& trail) {
        return !trail.active&&int32_t(now-trail.fadeEnd)>0;
    }),trails.end());
}

inline bool storylandRegisterRoadSkidTrail(std::vector<StorylandRoadSkidTrail>& trails,
    uint64_t identity,const StorylandNativePoint& position,float forwardX,float forwardY,
    StorylandRoadSkidType type,int area,uint32_t now,bool vcs) {
    if(!identity||!std::isfinite(position.x)||!std::isfinite(position.y)||!std::isfinite(position.z)||
        !std::isfinite(forwardX)||!std::isfinite(forwardY))return false;
    for(auto& trail:trails) {
        if(!trail.active||trail.identity!=identity)continue;
        if(trail.area!=area||((trail.type==StorylandRoadSkidType::Blood)!=(type==StorylandRoadSkidType::Blood))) {
            storylandFinishRoadSkidTrail(trail,now,true);
            return false;
        }
        trail.updated=true;
        if(uint32_t(now-trail.lastSample)<=100) {
            trail.points[trail.count-1]=position;
            return true;
        }
        trail.lastSample=now;
        if(trail.count==trail.points.size()) {
            storylandFinishRoadSkidTrail(trail,now,true);
            return false;
        }
        const unsigned index=trail.count++;
        trail.points[index]=position;
        float rightX=position.y-trail.points[index-1].y;
        float rightY=trail.points[index-1].x-position.x;
        const float distance=std::hypot(rightX,rightY);
        if(distance>0) {rightX/=distance;rightY/=distance;}
        else {rightX=1;rightY=0;}
        const float forwardLength=std::hypot(forwardX,forwardY);
        if(forwardLength>0) {forwardX/=forwardLength;forwardY/=forwardLength;}
        else {forwardX=1;forwardY=0;}
        const float halfWidth=.125f*(1+std::fabs(forwardX*rightX+forwardY*rightY));
        trail.sides[index]={rightX*halfWidth,rightY*halfWidth,0};
        if(index==1)trail.sides[0]=trail.sides[1];
        return true;
    }
    if(trails.size()>=32)return false;
    StorylandRoadSkidTrail trail;
    trail.identity=identity;trail.points[0]=position;trail.count=1;
    trail.lastSample=now-1000;trail.area=area;trail.type=type;trail.vcs=vcs;
    trails.push_back(trail);
    return true;
}

inline unsigned storylandVehicleEffectTicks(float& remainder,float seconds) {
    if(!std::isfinite(seconds)||seconds<=0)return 0;
    remainder+=std::min(seconds,.1f)*30.0f;
    const unsigned ticks=std::min(3u,unsigned(remainder+.00001f));
    remainder=std::max(0.0f,remainder-float(ticks));
    return ticks;
}

inline bool storylandAutomobileSkidState(
    const std::array<StorylandVehicleContact::TyreState,4>& states,size_t wheel) {
    using State=StorylandVehicleContact::TyreState;
    if(wheel>=states.size())return false;
    if(states[wheel]==State::Spinning||states[wheel]==State::Locked)return true;
    return states[wheel]==State::Sliding&&((wheel&1u)!=0||
        states[1]==State::Sliding||states[3]==State::Sliding);
}

inline bool storylandVcsAutomobileRubberSmoke(
    const std::array<StorylandVehicleContact::TyreState,4>& states,
    size_t wheel,float forwardSpeed) {
    using State=StorylandVehicleContact::TyreState;
    if(wheel>=states.size()||!std::isfinite(forwardSpeed))return false;
    const auto state=states[wheel];
    if(state==State::Spinning)return true;
    // 0x142DA0 and 0x142E84 use a strict 5 km/h forward-speed threshold.
    if(std::fabs(forwardSpeed)*3.6f<=5.0f)return false;
    if(state==State::Locked)return true;
    if(state!=State::Sliding)return false;
    // Sliding front wheels emit only if either rear wheel is also sliding.
    return (wheel&1u)!=0||states[1]==State::Sliding||states[3]==State::Sliding;
}

inline float storylandVehicleTyreSlip(float speed, float lateralSpeed, float steeringDegrees,
    float yawDegrees, float wheelbase, bool handbrake, bool braking, bool grounded) {
    if (!grounded || !std::isfinite(speed) || !std::isfinite(lateralSpeed) ||
        !std::isfinite(steeringDegrees) || !std::isfinite(yawDegrees)) return 0;
    const float velocity = std::fabs(speed);
    if (velocity < 1) return 0;
    constexpr float radians = .0174532925199433f;
    const float requestedYaw = speed / std::max(.5f, wheelbase) *
        std::tan(std::clamp(steeringDegrees, -65.0f, 65.0f) * radians);
    const float scrub = std::fabs(requestedYaw - yawDegrees * radians) * velocity;
    const float lateral = std::clamp((std::fabs(lateralSpeed) - .8f) / 4.0f, 0.0f, 1.0f);
    const float understeer = std::clamp((scrub - 3.0f) / 12.0f, 0.0f, 1.0f);
    const float locked = handbrake ? std::clamp((velocity - 2.0f) / 8.0f, 0.0f, 1.0f) : 0;
    const float brakingSlip = braking ? std::clamp((velocity - 16.0f) / 20.0f, 0.0f, .35f) : 0;
    return std::max({lateral, understeer, locked, brakingSlip});
}

inline bool storylandTyreLeavesRoadMark(uint8_t surface) {
    switch(surface) {
    case 2:case 3:case 4:case 8:case 17:case 18:case 19:case 23:case 25:case 33:return false;
    default:return true;
    }
}

inline bool storylandSkidCanJoin(const StorylandNativePoint& previous,
    const StorylandNativePoint& current, float seconds, float speed) {
    const float length = std::hypot(current.x - previous.x, current.y - previous.y);
    return std::isfinite(length) && length >= .06f &&
        length <= std::max(.8f, std::fabs(speed) * std::min(seconds, .1f) * 3 + .4f) &&
        std::fabs(current.z - previous.z) < .65f;
}

inline bool storylandGeneratorMatchesMission(int32_t generatorModel,
    const StorylandNativePoint& generator, float generatorHeading, int32_t missionModel,
    const StorylandNativePoint& mission, float missionHeading, bool headingKnown=true) {
    return generatorModel == missionModel &&
        std::hypot(generator.x - mission.x, generator.y - mission.y) <= .25f &&
        std::fabs(generator.z - mission.z) <= 2 &&
        (!headingKnown || std::fabs(std::remainder(generatorHeading - missionHeading, 360.0f)) <= 5);
}
