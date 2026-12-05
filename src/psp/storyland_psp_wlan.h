#pragma once

#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"

// The experimental runtime currently models the WLAN switch as off. Network
// connectivity and the remaining WLAN operations are not implemented.
struct StorylandPspWlan {
    bool call(const StorylandPspImport& imported, StorylandPspCpu& cpu) const {
        if (imported.library != "sceWlanDrv" || imported.nid != 0xd7763699u)
            return false;
        cpu.returnFromHostFunction(0);
        return true;
    }
};
