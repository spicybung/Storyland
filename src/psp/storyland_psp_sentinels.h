#pragma once

#include "storyland_psp_thread.h"
#include "storyland_psp_callback.h"
#include "storyland_psp_guest_call.h"
#include "storyland_psp_ge_service.h"
#include "storyland_psp_subinterrupts.h"
#include "storyland_psp_savedata.h"
#include <array>
#include <cstddef>
#include <cstdint>

constexpr bool storylandPspSentinelsUnique() {
    constexpr std::array<std::uint32_t,7> addresses{{
        storylandPspThreadReturnAddress,
        StorylandPspCallbacks::ReturnAddress,
        StorylandPspGuestCall::ReturnAddress,
        StorylandPspExperimentalKernel::TimedWaitIdleAddress,
        StorylandPspGeService::InterruptReturnAddress,
        StorylandPspSubinterrupts::InterruptReturnAddress,
        StorylandPspSavedata::ShutdownWorkerAddress
    }};
    for(std::size_t i=0;i<addresses.size();++i)
        for(std::size_t j=i+1;j<addresses.size();++j)
            if(addresses[i]==addresses[j])return false;
    return true;
}
static_assert(storylandPspSentinelsUnique(),"PSP continuation addresses must be unique.");
