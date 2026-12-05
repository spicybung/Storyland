#pragma once

#include <cmath>
#include <cstdint>

// The LCS player animation uses two foot contacts per locomotion cycle.
inline unsigned storylandLcsFootstepCrossing(float previousPhase, float phaseAdvance) {
    if (!std::isfinite(previousPhase) || !std::isfinite(phaseAdvance) || phaseAdvance <= 0.0f)
        return 0;
    previousPhase = std::fmod(previousPhase, 1.0f);
    if (previousPhase < 0.0f) previousPhase += 1.0f;
    const float nextContact = previousPhase < 0.5f ? 0.5f : 1.0f;
    if (phaseAdvance < nextContact - previousPhase) return 0;
    return nextContact == 0.5f ? 1u : 2u;
}

// Surface selection follows reLCS ProcessPedOneShots' SOUND_STEP cases.
inline const char* storylandLcsFootstepMaterial(uint8_t surface) {
    switch (surface) {
    case 2: return "grass";
    case 3: case 4: return "gravel";
    case 6: case 9: case 10: case 11: case 12: case 13: case 14:
    case 15: case 16: case 27: case 28: return "metal";
    case 18: return "sand";
    case 19: return "water";
    case 20: case 21: case 22: return "wood";
    case 25: return "hedge";
    default: return "concrete";
    }
}

struct StorylandLcsFootstepMix {
    uint8_t volume = 0;
    float pitch = 1.0f;
};

inline StorylandLcsFootstepMix storylandLcsFootstepMix(uint32_t baseFrequency,
    int32_t frequencyDisplacement, uint32_t randomVolume, bool player, uint8_t movementState) {
    StorylandLcsFootstepMix mix;
    unsigned volume = 45u + randomVolume % 15u;
    if (!player) volume >>= 1;
    int64_t frequency = int64_t(baseFrequency) + frequencyDisplacement;
    switch (movementState) {
    case 2: volume >>= 2; frequency = frequency * 9 / 10; break;
    case 4: volume >>= 1; frequency = frequency * 11 / 10; break;
    case 5: frequency = frequency * 12 / 10; break;
    default: break;
    }
    mix.volume = uint8_t(volume);
    if (baseFrequency && frequency > 0)
        mix.pitch = float(frequency) / float(baseFrequency);
    return mix;
}
