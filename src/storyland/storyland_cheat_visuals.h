#pragma once

#include "src/storyland/storyland_play_test_runtime.h"
#include <algorithm>
#include <array>
#include <cstdint>

inline bool storylandCheatAmbientVehicle(const StorylandPlayTestRuntime& runtime,
    const StorylandRuntimeVehicle& vehicle,size_t slot) {
    return vehicle.scriptHandle<0&&vehicle.generator<0&&vehicle.savedGarage<0&&
        !vehicle.coopControlled&&int(slot)!=runtime.occupiedVehicle;
}

inline StorylandTrafficPaint storylandCheatTrafficPaint(const StorylandPlayTestRuntime& runtime,
    const StorylandRuntimeVehicle& vehicle,size_t slot) {
    if(vehicle.charred||vehicle.wrecked||!storylandCheatAmbientVehicle(runtime,vehicle,slot))
        return StorylandTrafficPaint::Original;
    return runtime.cheats.trafficPaint;
}

inline bool storylandCheatHideVehicle(const StorylandPlayTestRuntime& runtime,
    const StorylandRuntimeVehicle& vehicle,size_t slot) {
    return runtime.cheats.invisibleTraffic&&storylandCheatAmbientVehicle(runtime,vehicle,slot);
}

inline bool storylandCheatHideAmbientPed(const StorylandPlayTestRuntime& runtime,
    const StorylandRuntimePed& ped) {
    return runtime.cheats.invisiblePeds&&ped.scriptHandle<0;
}

inline std::array<uint8_t,3> storylandCheatRainbowColor(uint32_t milliseconds,size_t slot) {
    return storylandTrafficPaintColor(StorylandTrafficPaint::Rainbow,milliseconds,slot);
}
