#pragma once

#include <algorithm>
#include <cmath>

struct StorylandAeroCelestial {
    float sun = 0.0f;
    float moon = 0.0f;
    float night = 0.0f;
};

struct StorylandAeroCelestialVolume {
    bool moon = false;
    float intensity = 0.0f;
};

inline StorylandAeroCelestialVolume storylandAeroCelestialVolume(
    float sun,float moon,bool ultraHigh) {
    if(!std::isfinite(sun)||!std::isfinite(moon))return {};
    sun=std::clamp(sun,0.0f,1.0f);
    moon=std::clamp(moon,0.0f,1.0f);
    if(ultraHigh&&moon>sun)return {true,.38f*moon};
    if(sun>moon)return {false,sun};
    return {};
}

inline float storylandAeroSmoothUnit(float value) {
    value=std::clamp(value,0.0f,1.0f);
    return value*value*(3.0f-2.0f*value);
}

inline StorylandAeroCelestial storylandAeroCelestial(float sunHeight,float moonHeight,
    float moonAlpha,float rain) {
    if(!std::isfinite(sunHeight)||!std::isfinite(moonHeight)||
       !std::isfinite(moonAlpha)||!std::isfinite(rain))return {};
    const float weather=std::clamp(rain,0.0f,1.0f);
    StorylandAeroCelestial result;
    result.sun=storylandAeroSmoothUnit((sunHeight-.025f)/.16f)*(1.0f-.55f*weather);
    result.night=1.0f-storylandAeroSmoothUnit((sunHeight+.10f)/.30f);
    result.moon=storylandAeroSmoothUnit((moonHeight-.035f)/.20f)*
        std::clamp(moonAlpha,0.0f,1.0f)*(1.0f-.6f*weather)*result.night;
    return result;
}
