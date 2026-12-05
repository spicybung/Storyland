#pragma once

#include <cmath>

// reLCS CPlayerPed::EvaluateNeighbouringTarget: target directions use
// GetATanOfXY and then LimitAngle, whose threshold is 180 in that source.
inline float storylandLcsTargetBearing(float x,float y) {
    constexpr float twoPi=6.2831853071795864769f;
    float angle=std::atan2(y,x);
    if(angle<0.0f)angle+=twoPi;
    return angle;
}

inline bool storylandLcsTargetCycleScore(float reference,float candidate,
    bool lookLeft,float& score) {
    float difference=candidate-reference;
    while(difference>=180.0f)difference-=360.0f;
    while(difference< -180.0f)difference+=360.0f;
    if(lookLeft?difference<=0.0f:difference>0.0f)return false;
    score=-std::fabs(difference);
    return true;
}
