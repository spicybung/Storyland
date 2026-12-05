#pragma once

#include "src/storyland/storyland_vehicle_contact.h"
#include <cmath>

namespace StorylandVehicleRest {
using Point=StorylandNativePoint;
constexpr float NativeRate=50.0f;
constexpr float RetailFramesPerSecond=30.0f;

struct State {
    Point averageMove{},averageTurn{};
    Point pendingMove{},pendingTurn{},pendingDisplacement{};
    Point previousOrigin{},previousRotation{};
    float pendingSeconds=0,staticFrames=0;
    bool poseValid=false,sleeping=false;
};

inline bool finite(Point point) {
    return std::isfinite(point.x)&&std::isfinite(point.y)&&std::isfinite(point.z);
}

inline bool hasMotion(Point move,Point turn) {
    return !finite(move)||!finite(turn)||move.x!=0||move.y!=0||move.z!=0||
        turn.x!=0||turn.y!=0||turn.z!=0;
}

inline bool advance(State& state,Point move,Point turn,Point displacement,float seconds,bool wrecked) {
    using namespace StorylandVehicleContact;
    if(!finite(move)||!finite(turn)||!finite(displacement)||
        !std::isfinite(seconds)||seconds<=0) {
        state={};
        return false;
    }
    constexpr float sampleSeconds=1.0f/RetailFramesPerSecond;
    if(state.pendingSeconds+seconds<sampleSeconds-1.0e-7f) {
        state.pendingMove=add(state.pendingMove,scale(move,seconds));
        state.pendingTurn=add(state.pendingTurn,scale(turn,seconds));
        state.pendingDisplacement=add(state.pendingDisplacement,displacement);
        state.pendingSeconds+=seconds;
        return false;
    }
    // One observed policy sample at most. A slow host frame cannot invent a
    // sequence of identical native ProcessControl observations.
    const float used=seconds>sampleSeconds?seconds:
        std::min(seconds,std::max(0.0f,sampleSeconds-state.pendingSeconds));
    const float interval=state.pendingSeconds+used;
    const auto sampledMove=scale(add(state.pendingMove,scale(move,used)),1/interval);
    const auto sampledTurn=scale(add(state.pendingTurn,scale(turn,used)),1/interval);
    const auto sampledDisplacement=add(state.pendingDisplacement,scale(displacement,used/seconds));
    state.averageMove=scale(add(state.averageMove,sampledMove),.5f);
    state.averageTurn=scale(add(state.averageTurn,sampledTurn),.5f);
    const float remainder=std::max(0.0f,seconds-used);
    state.pendingMove=scale(move,remainder);
    state.pendingTurn=scale(turn,remainder);
    state.pendingDisplacement=scale(displacement,remainder/seconds);
    state.pendingSeconds=remainder;
    // Preserve the original per-ProcessControl limits and average formula at
    // the retail reference cadence. Distance is the sample's net displacement.
    const float conversion=NativeRate*NativeRate/RetailFramesPerSecond;
    const float moveLimit=(wrecked?.006f:.003f)*conversion;
    const float turnLimit=(wrecked?.0015f:.0009f)*conversion;
    const float distanceLimit=wrecked?.015f:.005f;
    if(dot(state.averageMove,state.averageMove)<=moveLimit*moveLimit&&
        dot(state.averageTurn,state.averageTurn)<=turnLimit*turnLimit&&
        dot(sampledDisplacement,sampledDisplacement)<distanceLimit*distanceLimit) {
        state.staticFrames+=1;
        if(state.staticFrames>10.0f) {
            state.staticFrames=10.0f;
            state.sleeping=true;
        }
    } else {
        state.staticFrames=0;
        state.sleeping=false;
    }
    return state.sleeping;
}

inline bool advance(State& state,Point move,Point turn,float distance,float seconds,bool wrecked) {
    if(!std::isfinite(distance)||distance<0) {
        state={};
        return false;
    }
    return advance(state,move,turn,Point{distance,0,0},seconds,wrecked);
}
}
