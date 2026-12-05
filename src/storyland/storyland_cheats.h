#pragma once

#include "src/storyland/storyland_vehicle_options.h"

struct StorylandPlayTestRuntime;

struct StorylandCheatSettings {
    bool unlimitedHealth=false;
    bool unlimitedSprint=false;
    bool unlimitedAmmo=false;
    bool neverWanted=false;
    bool invisiblePeds=false;
    bool bobblehead=false;
    bool tinyHeads=false;
    bool invisibleTraffic=false;
    StorylandTrafficPaint trafficPaint=StorylandTrafficPaint::Original;
    bool dragRacing=false;
    bool ivHandling=false;
    bool halloween=false;
    bool christmas=false;
};

enum class StorylandCheatAction {
    RestoreHealth,
    RestoreArmour,
    AddMoney,
    RaiseWanted,
    ClearWanted,
    WeaponSet1,
    WeaponSet2,
    WeaponSet3,
    WeatherSunny,
    WeatherClear,
    WeatherOvercast,
    WeatherRainy,
    WeatherFoggy
};

// Returns false when the action is unavailable in the active game/session.
bool storylandApplyCheat(StorylandPlayTestRuntime& runtime,StorylandCheatAction action);
bool storylandCheatAvailable(const StorylandPlayTestRuntime& runtime,StorylandCheatAction action);
