#pragma once

#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"

#include <cstdint>

// Retail units report no GPI switches and have no physical GPO LEDs. The last
// output value is retained solely as an observable debugger state; it does not
// manufacture consumer-hardware side effects.
class StorylandPspGpiGpo {
public:
    enum class Result { Unhandled, Completed };

    void reset() { output_ = 0; }
    std::uint32_t output() const { return output_; }
    std::uint8_t ledBits() const { return std::uint8_t(output_); }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu) {
        if (imported.library != "UtilsForUser") return Result::Unhandled;
        if (imported.nid == 0x6ad345d7u) {
            output_ = cpu.gpr[4];
            // The PSP function is void; its return register is unspecified.
            cpu.returnFromHostFunction(cpu.gpr[2]);
            return Result::Completed;
        }
        if (imported.nid == 0x37fb5c42u) {
            cpu.returnFromHostFunction(0);
            return Result::Completed;
        }
        return Result::Unhandled;
    }

private:
    std::uint32_t output_ = 0;
};
