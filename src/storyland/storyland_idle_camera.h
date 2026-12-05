#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace StorylandIdleCamera {

constexpr float idleDelay = 30.0f;
constexpr float viewDuration = 14.0f;
constexpr float transitionDuration = 4.0f;
constexpr float orbitDegreesPerSecond = 3.5f;

struct View {
    float radius = 3.5f;
    float eyeHeight = 1.9f;
    float targetHeight = 1.0f;
    float fieldOfView = 58.0f;
};

inline constexpr std::array<View,4> views{{
    {3.5f, 1.9f, 1.00f, 58.0f},
    {5.3f, 2.6f, 0.95f, 62.0f},
    {2.4f, 1.5f, 1.15f, 48.0f},
    {4.2f, 3.8f, 0.85f, 55.0f}
}};

struct State {
    bool active = false;
    bool observed = false;
    double quietSeconds = 0.0;
    float viewSeconds = 0.0f;
    float entrySeconds = 0.0f;
    float yaw = 0.0f;
    unsigned viewIndex = 0;
    View previousView;
    View view;
    std::array<float,3> anchor{};
    float health = 100.0f;
    float armour = 0.0f;
    uint32_t life = 0;
};

struct Input {
    bool allowed = false;
    bool activity = false;
    float seconds = 0.0f;
    std::array<float,3> position{};
    float health = 100.0f;
    float armour = 0.0f;
    uint32_t life = 0;
};

enum class Update { Inactive, Started, Active, Stopped };

inline float blend(float seconds) {
    const float fraction = std::clamp(seconds / transitionDuration, 0.0f, 1.0f);
    return fraction * fraction * (3.0f - 2.0f * fraction);
}

inline Update advance(State& state, const Input& input, const View& currentView, float currentYaw) {
    const bool wasActive = state.active;
    const bool valid = std::all_of(input.position.begin(), input.position.end(),
        [](float value) { return std::isfinite(value); }) &&
        std::isfinite(input.health) && std::isfinite(input.armour) &&
        std::isfinite(input.seconds) && input.seconds >= 0.0f && std::isfinite(currentYaw) &&
        std::isfinite(currentView.radius) && currentView.radius > 0.0f &&
        std::isfinite(currentView.eyeHeight) && std::isfinite(currentView.targetHeight) &&
        std::isfinite(currentView.fieldOfView) && currentView.fieldOfView > 0.0f &&
        currentView.fieldOfView < 179.0f;
    float distanceSquared = 0.0f;
    if (state.observed && valid) {
        for (std::size_t axis = 0; axis < input.position.size(); ++axis) {
            const float delta = input.position[axis] - state.anchor[axis];
            distanceSquared += delta * delta;
        }
    }
    const bool interrupted = input.activity || (state.observed &&
        (distanceSquared > 0.025f * 0.025f || input.health < state.health ||
         input.armour < state.armour || input.life != state.life));
    state.health = input.health;
    state.armour = input.armour;
    state.life = input.life;
    if (!state.observed || interrupted || !input.allowed || !valid) {
        state.anchor = input.position;
        state.observed = valid;
    }
    if (!valid || !input.allowed || interrupted) {
        state.active = false;
        state.quietSeconds = 0.0f;
        state.viewSeconds = 0.0f;
        state.entrySeconds = 0.0f;
        return wasActive ? Update::Stopped : Update::Inactive;
    }
    if (input.seconds == 0.0f) return wasActive ? Update::Active : Update::Inactive;
    const float seconds = std::min(input.seconds, 0.1f);
    if (!state.active) {
        state.quietSeconds = std::min(double(idleDelay), state.quietSeconds + double(seconds));
        if (state.quietSeconds + 0.000001 < double(idleDelay)) return Update::Inactive;
        state.active = true;
        state.viewIndex = 0;
        state.viewSeconds = 0.0f;
        state.entrySeconds = 0.0f;
        state.yaw = std::remainder(currentYaw, 360.0f);
        state.previousView = currentView;
        state.view = currentView;
        return Update::Started;
    }
    state.entrySeconds = std::min(transitionDuration, state.entrySeconds + seconds);
    state.viewSeconds += seconds;
    if (state.viewSeconds >= viewDuration) {
        state.previousView = views[state.viewIndex];
        state.viewIndex = (state.viewIndex + 1) % views.size();
        state.viewSeconds -= viewDuration;
    }
    state.yaw = std::remainder(state.yaw + orbitDegreesPerSecond * seconds, 360.0f);
    const float amount = blend(state.viewSeconds);
    const auto& wanted = views[state.viewIndex];
    state.view.radius = state.previousView.radius + (wanted.radius - state.previousView.radius) * amount;
    state.view.eyeHeight = state.previousView.eyeHeight + (wanted.eyeHeight - state.previousView.eyeHeight) * amount;
    state.view.targetHeight = state.previousView.targetHeight + (wanted.targetHeight - state.previousView.targetHeight) * amount;
    state.view.fieldOfView = state.previousView.fieldOfView + (wanted.fieldOfView - state.previousView.fieldOfView) * amount;
    return Update::Active;
}

}
