#pragma once

#include <cstddef>
#include <cstdint>

struct StorylandAudioLoopRegion {
    size_t firstFrame = 0;
    size_t endFrame = 0;
};

inline StorylandAudioLoopRegion storylandAudioLoopRegion(size_t frameCount,
    int64_t loopStartFrame, int64_t loopEndFrame, bool looping) {
    if (looping && loopStartFrame >= 0 && loopEndFrame > loopStartFrame &&
        uint64_t(loopEndFrame) <= frameCount)
        return {size_t(loopStartFrame), size_t(loopEndFrame)};
    return {0, frameCount};
}
