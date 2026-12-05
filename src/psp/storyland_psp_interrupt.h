#pragma once

#include "storyland_psp_thread.h"
#include <cstdint>
#include <string>

// Cooperative CPU interrupt mask for Kernel_Library. The return tokens model
// the interrupt-enable state as 0/1; COP0 and hardware interrupt dispatch are
// not yet emulated. Nested suspend/restore must use the saved prior token.
class StorylandPspInterrupts {
public:
    enum class Result { Unhandled, Completed, Failed };

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspExperimentalKernel& kernel, std::string& error) const {
        if (imported.library != "Kernel_Library") return Result::Unhandled;
        std::uint32_t result = cpu.gpr[2];
        switch (imported.nid) {
        case 0x092968f4u:
            result = kernel.interruptsEnabled ? 1u : 0u;
            kernel.interruptsEnabled = false;
            break;
        case 0x5f10d406u:
        case 0x3b84732du:
            if (cpu.gpr[4] > 1u) {
                error = "Unsupported PSP interrupt restore token.";
                return Result::Failed;
            }
            kernel.interruptsEnabled = cpu.gpr[4] != 0;
            break;
        case 0x47a0b729u:
            if (cpu.gpr[4] > 1u) {
                error = "Unsupported PSP interrupt query token.";
                return Result::Failed;
            }
            result = cpu.gpr[4] == 0 ? 1u : 0u;
            break;
        case 0xb55249d2u:
            result = kernel.interruptsEnabled ? 1u : 0u;
            break;
        default: return Result::Unhandled;
        }
        cpu.returnFromHostFunction(result);
        error.clear();
        return Result::Completed;
    }
};
