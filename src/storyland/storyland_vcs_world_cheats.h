#pragma once

#include "src/storyland/storyland_cheats.h"
#include "src/storyland/storyland_play_test_runtime.h"
#include "src/storyland/storyland_mission_vm.h"
#include <algorithm>

inline void storylandSetVcsCheatWanted(StorylandPlayTestRuntime& runtime,int level) {
    auto& world=*runtime.missionEnvironment;
    runtime.wanted=std::clamp(level,0,std::clamp(world.maxWanted,0,6));
    runtime.crime.events.clear();
    runtime.crime.setWantedLevel(runtime.wanted);
    world.wanted=runtime.wanted;
    world.wantedResetRequested=false;
}

inline void storylandMaintainNeverWanted(StorylandPlayTestRuntime& runtime) {
    if(!runtime.missionEnvironment||!runtime.cheats.neverWanted)return;
    storylandSetVcsCheatWanted(runtime,0);
}

inline bool storylandApplyVcsWorldCheat(StorylandPlayTestRuntime& runtime,StorylandCheatAction action) {
    if(!runtime.crime.vcs||!runtime.missionEnvironment)return false;
    auto& world=*runtime.missionEnvironment;
    if(action==StorylandCheatAction::ClearWanted) {
        storylandSetVcsCheatWanted(runtime,0);
        return true;
    }
    if(action==StorylandCheatAction::RaiseWanted) {
        if(runtime.cheats.neverWanted)return false;
        storylandSetVcsCheatWanted(runtime,runtime.wanted+2);
        return true;
    }
    int weather=-1;
    switch(action) {
        case StorylandCheatAction::WeatherSunny: weather=4;break;
        case StorylandCheatAction::WeatherClear: weather=0;break;
        case StorylandCheatAction::WeatherOvercast: weather=1;break;
        case StorylandCheatAction::WeatherRainy: weather=2;break;
        case StorylandCheatAction::WeatherFoggy: weather=3;break;
        default:return false;
    }
    world.forcedWeather=weather;
    world.weatherChanged=true;
    world.weatherRestoreRequested=false;
    world.weatherState.previous=int16_t(weather);
    world.weatherState.current=int16_t(weather);
    world.weatherState.interpolation=0;
    world.weatherState.rain=weather==2?1.0f:0.0f;
    return true;
}
