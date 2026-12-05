#pragma once

#include "storyland_psp_callback.h"

#include <cstdint>
#include <string>

// PSP HOME/exit callback registration. Returning to the PSP system menu
// and the sceKernelExitGame process lifecycle are not implemented here.
class StorylandPspExit {
public:
    enum class Result { Unhandled, Completed, Failed };

    void reset() { callbackId_ = 0; }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspCallbacks& callbacks, std::string& error) {
        if (imported.library != "LoadExecForUser" || imported.nid != 0x4ac57943u)
            return Result::Unhandled;
        if (!callbacks.exists(cpu.gpr[4])) {
            error = "Invalid PSP exit callback ID.";
            return Result::Failed;
        }
        callbackId_ = cpu.gpr[4];
        cpu.returnFromHostFunction(0);
        error.clear();
        return Result::Completed;
    }

    bool requestExit(StorylandPspCallbacks& callbacks, std::string& error) {
        if (!callbackId_ || !callbacks.exists(callbackId_)) {
            callbackId_ = 0;
            error = "No PSP exit callback is registered.";
            return false;
        }
        return callbacks.notifyCallback(callbackId_, 0, error);
    }

private:
    std::uint32_t callbackId_ = 0;
};
