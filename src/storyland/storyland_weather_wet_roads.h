#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

inline float storylandNativeWetRoads(int32_t previous,int32_t current,float interpolation) {
    const bool previouslyWet=previous==2||previous==5;
    const bool currentlyWet=current==2||current==5;
    if(previouslyWet==currentlyWet)return currentlyWet?1.0f:0.0f;
    const float blend=std::isfinite(interpolation)?std::clamp(interpolation,0.0f,1.0f):0;
    return currentlyWet?blend:1.0f-blend;
}

template<class WeatherState>
inline float storylandNativeWetRoads(const WeatherState& weather) {
    return storylandNativeWetRoads(weather.previous,weather.current,weather.interpolation);
}
