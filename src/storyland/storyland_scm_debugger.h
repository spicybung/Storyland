#pragma once

#include <cstddef>
#include <set>

struct StorylandMissionVm;

// Breakpoints use byte offsets in the loaded SCM. The interpreter calls this
// before decoding an opcode, so stopping does not consume the instruction.
struct StorylandScmDebugger {
    std::set<size_t> breakpoints;
    bool trace = false;
    bool paused = false;
    bool stepPending = false;
    bool skipOnce = false;
    const StorylandMissionVm* stoppedThread = nullptr;
    size_t stoppedOffset = 0;

    bool beforeInstruction(const StorylandMissionVm* thread, size_t offset) {
        if (paused) {
            if (stepPending && thread == stoppedThread) {
                stepPending = false;
                stoppedOffset = offset;
                return true;
            }
            return false;
        }
        if (skipOnce && thread == stoppedThread) {
            skipOnce = false;
            if (offset == stoppedOffset) return true;
        }
        if (breakpoints.count(offset)) {
            paused = true;
            stoppedThread = thread;
            stoppedOffset = offset;
            return false;
        }
        return true;
    }

    void pause(const StorylandMissionVm* thread, size_t offset) {
        paused = true;
        stepPending = false;
        skipOnce = false;
        stoppedThread = thread;
        stoppedOffset = offset;
    }

    void resume() {
        skipOnce = paused && stoppedThread;
        paused = false;
        stepPending = false;
    }

    void resetSession() {
        paused = stepPending = skipOnce = false;
        stoppedThread = nullptr;
        stoppedOffset = 0;
    }
};

inline StorylandScmDebugger storylandScmDebugger;
