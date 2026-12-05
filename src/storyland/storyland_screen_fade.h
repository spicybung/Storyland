#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

template<class World>
inline uint64_t storylandBeginScreenFade(World& world, uint32_t milliseconds, bool inward) {
    if (++world.screenFadeRevision == 0) ++world.screenFadeRevision;
    world.fadeStartAlpha = std::isfinite(world.fadeAlpha) ?
        std::clamp(world.fadeAlpha, 0.0f, 1.0f) : 0.0f;
    world.fadeAlpha = world.fadeStartAlpha;
    world.fadeDuration = world.fadeTotal = float(milliseconds);
    world.fadeDirection = inward ? 1 : 0;
    world.fadeTargetAlpha = inward ? 0.0f : 1.0f;
    world.fading = milliseconds != 0;
    if (!world.fading) world.fadeAlpha = world.fadeTargetAlpha;
    return world.screenFadeRevision;
}

template<class World>
inline void storylandAdvanceScreenFade(World& world, uint32_t elapsedMilliseconds) {
    if (!world.fading) return;
    world.fadeDuration = std::max(0.0f, world.fadeDuration - float(elapsedMilliseconds));
    const float progress = world.fadeTotal > 0.0f ?
        std::clamp(1.0f - world.fadeDuration / world.fadeTotal, 0.0f, 1.0f) : 1.0f;
    world.fadeAlpha = world.fadeStartAlpha +
        (world.fadeTargetAlpha - world.fadeStartAlpha) * progress;
    if (world.fadeDuration <= 0.0f) {
        world.fadeAlpha = world.fadeTargetAlpha;
        world.fading = false;
    }
}

template<class World>
inline void storylandClearScreenFade(World& world) {
    storylandBeginScreenFade(world, 0, true);
    world.fadeStartAlpha = 0.0f;
}

template<class World>
inline void storylandReleaseFailedMissionPresentation(World& world) {
    storylandClearScreenFade(world);
    world.restorePlayerAfterCutscene();
    world.cutscene.playing = world.cutscene.loaded = world.cutscene.finished = false;
    world.cutscene.actors.clear();
    world.cutscene.subtitleKey.clear();
    world.cutscene.subtitleText.clear();
    ++world.cutscene.clearRequest;
    if (world.camera.cutsceneOwned) {
        world.camera.active = world.camera.cutsceneOwned = false;
        world.camera.restoreRequested = true;
        world.camera.fieldOfView = 70;
        world.camera.roll = 0;
    }
    world.widescreen = false;
}
