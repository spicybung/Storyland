#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

enum class StorylandHudFadeDirection { WithScreenOverlay, AgainstScreenOverlay };

// Presentation-only cue for a scripted camera takeover immediately following
// a mission launch. It never pauses the mission or camera; ordinary camera
// changes outside the short launch window do not start a cue.
struct StorylandMissionHudCameraFade {
    bool initialized=false,wasCameraOwned=false;
    int previousMission=-1;
    float armedUntil=-1.0f,startedAt=-1.0f,lastTime=0.0f,current=1.0f;

    float update(bool enabled,int mission,bool cameraOwned,float now) {
        if(!enabled||!std::isfinite(now)) { *this={}; return 1.0f; }
        if(!initialized||now<lastTime) {
            *this={}; initialized=true;previousMission=mission;wasCameraOwned=cameraOwned;lastTime=now;
            return 1.0f;
        }
        if(mission>=0&&mission!=previousMission) {
            armedUntil=now+1.5f;
            if(cameraOwned&&!wasCameraOwned) {startedAt=now;armedUntil=-1.0f;}
        } else if(armedUntil>=now&&mission>=0&&cameraOwned&&!wasCameraOwned) {
            startedAt=now;armedUntil=-1.0f;
        }
        if(mission<0||now>armedUntil)armedUntil=-1.0f;
        previousMission=mission;wasCameraOwned=cameraOwned;lastTime=now;
        if(startedAt<0.0f)return current=1.0f;
        const float age=now-startedAt;
        if(age<0.0f||age>=.4f) {startedAt=-1.0f;return current=1.0f;}
        if(age<.15f)return current=std::clamp(1.0f-age/.15f,0.0f,1.0f);
        return current=std::clamp((age-.15f)/.25f,0.0f,1.0f);
    }
};

// The screen fade's alpha is 0 for a clear screen and 1 for fully covered.
inline float storylandMissionHudFadeOpacity(bool extendedSa,bool pauseMenu,bool missionAvailable,
    float screenFadeAlpha,StorylandHudFadeDirection direction) {
    if(!extendedSa||pauseMenu||!missionAvailable||!std::isfinite(screenFadeAlpha))return 1.0f;
    const float fade=std::clamp(screenFadeAlpha,0.0f,1.0f);
    return direction==StorylandHudFadeDirection::WithScreenOverlay?fade:1.0f-fade;
}

inline uint32_t storylandMissionHudFadeColor(uint32_t color,float opacity,unsigned alphaShift=24) {
    if(alphaShift>24||!std::isfinite(opacity))return color;
    const auto mask=uint32_t(0xffu)<<alphaShift;
    const auto alpha=(color&mask)>>alphaShift;
    const auto scaled=uint32_t(std::lround(float(alpha)*std::clamp(opacity,0.0f,1.0f)));
    return (color&~mask)|(scaled<<alphaShift);
}
