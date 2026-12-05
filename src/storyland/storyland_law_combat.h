#pragma once
#include <algorithm>
#include <cmath>

namespace StorylandLawCombat {

// Host control adapter. The locomotion speed and rotation rate are supplied
// by the native pedestrian stats and authored locomotion associations.
inline float turn(float current,float target,float nativeRate,float seconds) {
    if(!std::isfinite(current)||!std::isfinite(target)||!std::isfinite(nativeRate)||
        !std::isfinite(seconds)||seconds<=0||nativeRate<=0)return current;
    const float difference=std::remainder(target-current,360.0f);
    const float maximum=std::min(180.0f,nativeRate*50.0f*seconds);
    return std::remainder(current+std::clamp(difference,-maximum,maximum),360.0f);
}

inline float travel(float distance,float stopDistance,float speed,float seconds) {
    if(!std::isfinite(distance)||!std::isfinite(stopDistance)||!std::isfinite(speed)||
        !std::isfinite(seconds)||speed<=0||seconds<=0)return 0;
    return std::min(std::max(0.0f,distance-std::max(0.0f,stopDistance)),speed*seconds);
}

inline bool canAim(bool visible,bool arresting,float travelled,float seconds,
    float distance,float range,float facingError) {
    return visible&&!arresting&&std::isfinite(distance)&&distance>=0&&distance<=range&&
        std::isfinite(travelled)&&travelled>=0&&std::isfinite(seconds)&&seconds>0&&
        travelled<=.12f*seconds&&std::isfinite(facingError)&&std::fabs(facingError)<=12.0f;
}

} // namespace StorylandLawCombat
