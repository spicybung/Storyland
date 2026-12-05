#pragma once

#include <cstdint>

// A failed resource cannot eventually load or play. Preserve the failure
// diagnostic in the host, but let script waits finish silently instead of
// keeping the mission blocked forever. Loading resources are never skipped.
template<class Slot>
inline void storylandUpdateMissionAudioSlot(Slot& slot, bool backendLoaded,
    bool backendFailed, bool backendFinished, bool backendStarted,
    bool backendLoading, uint32_t durationMilliseconds) {
    slot.loaded = backendFailed || backendLoaded;
    slot.finished = backendFailed ? slot.play : backendFinished;
    slot.playbackStarted = !backendFailed && backendStarted;
    slot.vcsBackendLoading = !backendFailed && backendLoading;
    slot.durationMilliseconds = backendFailed ? 0 : durationMilliseconds;
}
