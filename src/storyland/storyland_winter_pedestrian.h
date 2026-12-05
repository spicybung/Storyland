#pragma once

#include "src/storyland/storyland_bullet_reaction.h"
#include "src/leeds/leeds_ped_stats.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

inline bool storylandWinterElderly(const StorylandPedStats& stats) {
    return stats.valid && (stats.pedType == 4 || stats.pedType == 5) &&
        (stats.name == "STAT_OLD_GUY" || stats.name == "STAT_OLD_GIRL" ||
         stats.name == "STAT_OLDSHOPPER");
}

inline float storylandWinterRandom(uint32_t& state) {
    if (!state) state = 0x534E4F57u;
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return (float(state >> 9) + .5f) / 8388608.0f;
}

inline float storylandWinterSlipInterval(uint32_t& random, float minimum) {
    return minimum - 45.0f * std::log(storylandWinterRandom(random));
}

inline bool storylandWinterSlipDue(float& wait, uint32_t& random,
    bool christmas, bool walking, float seconds) {
    if (!christmas) { wait = -1.0f; return false; }
    if (!walking || !std::isfinite(seconds) || seconds <= 0.0f) return false;
    if (!std::isfinite(wait) || wait < 0.0f)
        wait = storylandWinterSlipInterval(random, 5.0f);
    wait = std::max(0.0f, wait - seconds);
    if (wait > 0.0f) return false;
    wait = storylandWinterSlipInterval(random, 25.0f);
    return true;
}

template<class Duration, class Flags>
bool storylandBeginWinterSlip(StorylandBulletReaction& reaction, bool vcs,
    bool faceDown, float elapsed, uint32_t now, Duration duration, Flags flags) {
    if (reaction.knockdown || reaction.active(elapsed) || !std::isfinite(elapsed)) return false;
    StorylandVcsPedFallState fall;
    // Both retail groups use KO_skid_front / KO_skid_back with matching get-up clips.
    fall.fallAnimation = (vcs ? 28 : 25) + (faceDown ? 2 : 0);
    uint16_t fallFlags = 0, getUpFlags = 0;
    if (!flags(fall.fallAnimation, fallFlags) || (fallFlags & 2u)) return false;
    fall.getUpAnimation = storylandVcsPedGetUpAnimation(fallFlags);
    if (!flags(fall.getUpAnimation, getUpFlags) || (getUpFlags & 2u)) return false;
    fall.fallDuration = duration(fall.fallAnimation);
    fall.getUpDuration = duration(fall.getUpAnimation);
    if (!std::isfinite(fall.fallDuration) || fall.fallDuration <= 0.0f ||
        !std::isfinite(fall.getUpDuration) || fall.getUpDuration <= 0.0f) return false;
    fall.getUpAfter = storylandVcsPedGetUpDeadline(now, fall.fallDuration, 0, 0, 1200);
    fall.grounded = true;
    reaction = {};
    reaction.fall = fall;
    reaction.knockdown = true;
    reaction.winterSlip = true;
    reaction.animation = fall.fallAnimation;
    reaction.startedAt = elapsed;
    reaction.duration = fall.fallDuration;
    return true;
}
