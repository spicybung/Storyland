#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

struct StorylandPoliceBudget {
    uint8_t cars = 0;
    uint8_t officers = 0;
    uint8_t roadblockDensity = 0;
};

// Game rules operate on values supplied by the host and need no engine state.
struct StorylandWantedRules {
    std::array<float, 7> thresholds;
    std::array<float, 7> assignedChaos;
    std::array<float, 7> maximumChaos;
    std::array<float, 20> crimeWeights;
    std::array<StorylandPoliceBudget, 7> responseBudgets;

    float threshold(int stars) const {
        return thresholds[std::clamp(stars, 0, 6)];
    }

    float chaosForLevel(int stars) const {
        return assignedChaos[std::clamp(stars, 0, 6)];
    }

    bool addCrime(float& chaos, uint8_t type, float multiplier, bool policeDoesntCare) const {
        if (type >= crimeWeights.size() || !std::isfinite(multiplier) || multiplier <= 0.0f)
            return false;
        const float sensitivity = multiplier * (policeDoesntCare ? 0.333f : 1.0f);
        chaos = std::min(10000.0f, std::trunc(chaos + crimeWeights[type] * sensitivity));
        return true;
    }

    int levelForChaos(float& chaos, int maximum) const {
        const int cap = std::clamp(maximum, 0, 6);
        chaos = std::clamp(chaos, 0.0f, maximumChaos[cap]);
        int level = 0;
        for (int candidate = 1; candidate <= cap; ++candidate)
            if (chaos >= thresholds[candidate]) level = candidate;
        return level;
    }

    StorylandPoliceBudget policeBudget(int wanted) const {
        return responseBudgets[std::clamp(wanted, 0, 6)];
    }
};
