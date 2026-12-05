#pragma once

#include "src/leeds/leeds_native_world.h"
#include "src/storyland/storyland_psychic_controls.h"
#include <cstdint>
#include <string>
#include <vector>

enum class StorylandPsychicTargetKind : uint8_t {
    None, AmbientPed, MissionPed, Vehicle, Object
};

struct StorylandPsychicTarget {
    StorylandPsychicTargetKind kind = StorylandPsychicTargetKind::None;
    int32_t handle = -1, model = -1;
    uint64_t identity = 0;
    StorylandNativePoint point{};
    float radius = .4f;
    bool valid() const { return kind != StorylandPsychicTargetKind::None && handle >= 0; }
};

struct StorylandPsychicState {
    StorylandPsychicTarget focused, held;
    StorylandPsychicMode previousMode = StorylandPsychicMode::None;
    StorylandNativePoint desired{}, previousDesired{}, releaseVelocity{};
    StorylandNativePoint previousPlayerPosition{};
    float distance = 8, motionSpeed = 0, actionCooldown = 0, strainClock = 0;
    float initializationWait = 0;
    int32_t area = 0;
    uint32_t life = 0;
    bool holding = false, observed = false, objectGravity = true;
    std::string status;
};

struct StorylandPlayTestRuntime;
bool storylandPsychicInputConsumesCombat(const StorylandPlayTestRuntime& runtime);
void storylandAdvancePsychicPowers(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,
    std::vector<StorylandNativeTrafficActor>& pedestrians,
    std::vector<StorylandNativeTrafficActor>& vehicles,
    const StorylandPsychicInput& input, float seconds);
void storylandReleasePsychicTarget(StorylandPlayTestRuntime& runtime);

