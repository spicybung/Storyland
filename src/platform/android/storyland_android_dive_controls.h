#pragma once

struct StorylandAndroidDiveControls {
    bool dive=false;
    bool surface=false;
};

inline bool storylandAndroidDiveControlsAvailable(bool inputEnabled,bool vcs,
    bool extendedAndSa,bool animationsAvailable,bool inWater,bool inVehicle) {
    return inputEnabled&&vcs&&extendedAndSa&&animationsAvailable&&inWater&&!inVehicle;
}

inline StorylandAndroidDiveControls storylandAndroidDiveControls(bool available,bool diving,
    bool touchDive,bool touchSurface,bool keyboardDive,bool keyboardSurface,
    bool controllerDive,bool controllerSurface) {
    if(!available)return {};
    return {touchDive||keyboardDive||controllerDive,
        diving&&(touchSurface||keyboardSurface||controllerSurface)};
}
