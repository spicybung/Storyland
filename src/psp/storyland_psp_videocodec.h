#pragma once

#include "src/psp/storyland_psp_bus.h"
#include "src/psp/storyland_psp_cpu.h"
#include "src/psp/storyland_psp_elf.h"
#include "src/psp/storyland_psp_guest_reservations.h"
#include "src/psp/storyland_psp_pmf_video.h"

#include <cstdint>
#include <memory>
#include <string>

// Partial AVC setup for the guest MPEG module. The work-area values below
// follow Jpcsp's model and have not been verified against PSP hardware.
// Decode and EDRAM operations remain unsupported until their guest layout is
// implemented; opening this decoder does not claim that video is playing.
class StorylandPspVideocodec {
public:
    enum class Result { Unhandled, Completed, Failed };

    void reset() { decoder_.reset(); workArea_ = 0; edram_ = 0; initialized_ = false; }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspBus& bus, StorylandPspElfImage& image,
                const StorylandPspExperimentalKernel& kernel,
                StorylandPspGuestReservations& reservations, std::string& error) {
        if (imported.library != "sceVideocodec")
            return Result::Unhandled;
        if (imported.nid != 0xc01ec829u && imported.nid != 0x2d31f5b1u &&
            imported.nid != 0x17099f0au && imported.nid != 0x4f160bf4u)
            return Result::Unhandled;
        if (cpu.gpr[5] != 0) {
            error = "This PSP video codec type is not implemented.";
            return Result::Failed;
        }
        const auto workArea = cpu.gpr[4];
        if (!bus.canAccessRamRange(workArea, 96) || (workArea & 3u)) {
            error = "Invalid PSP video codec work area.";
            return Result::Failed;
        }
        if (imported.nid != 0xc01ec829u) {
            if (!decoder_ || workArea != workArea_) {
                error = "PSP video codec work area has not been opened.";
                return Result::Failed;
            }
            if (imported.nid == 0x2d31f5b1u) {
                std::uint32_t size = 0, address = 0;
                if (edram_ || !bus.read32(workArea + 24, size) || size != 0x3c2cu) {
                    error = "Unsupported PSP video codec EDRAM request.";
                    return Result::Failed;
                }
                const auto alignedSize = (size + 63u) & ~63u;
                if (!reservations.reserve(bus, image, kernel, alignedSize, 64,
                                          0x08800000u, 0x0a000000u, address, error))
                    return Result::Failed;
                edram_ = address;
                const auto physical = address & 0x03ffffffu;
                bus.write32(workArea + 20, physical);
                bus.write32(workArea + 92, physical);
            } else if (imported.nid == 0x17099f0au) {
                if (!edram_ || initialized_) {
                    error = "PSP video codec EDRAM is not ready for initialization.";
                    return Result::Failed;
                }
                bus.write32(workArea + 12, (edram_ & 0x03ffffffu) + 8u);
                initialized_ = true;
            } else {
                if (!edram_ || initialized_) {
                    error = "Releasing this PSP video codec EDRAM state is not implemented.";
                    return Result::Failed;
                }
                if (!reservations.release(bus, image, edram_, error)) return Result::Failed;
                edram_ = 0;
                bus.write32(workArea + 20, 0);
                bus.write32(workArea + 92, 0);
            }
            cpu.returnFromHostFunction(0);
            error.clear();
            return Result::Completed;
        }
        std::uint32_t secondary = 0;
        if (!bus.read32(workArea + 16, secondary) || (secondary & 3u) ||
            !bus.canAccessRamRange(secondary, 8)) {
            error = "Invalid PSP video codec work area.";
            return Result::Failed;
        }
        if (decoder_) {
            error = "Opening another PSP video codec is not implemented.";
            return Result::Failed;
        }
        auto decoder = std::make_unique<StorylandPspPmfH264Decoder>();
        if (!decoder->open(error)) return Result::Failed;
        if (!bus.write32(workArea, 0x05100601u) || !bus.write32(workArea + 8, 1) ||
            !bus.write32(workArea + 24, 0x3c2cu) || !bus.write32(workArea + 32, 0x15c00u) ||
            !bus.write32(secondary, 0x1f6400u) || !bus.write32(secondary + 4, 0x15c00u)) {
            error = "Cannot initialize PSP video codec work area.";
            return Result::Failed;
        }
        workArea_ = workArea;
        decoder_ = std::move(decoder);
        cpu.returnFromHostFunction(0);
        error.clear();
        return Result::Completed;
    }

private:
    std::unique_ptr<StorylandPspPmfH264Decoder> decoder_;
    std::uint32_t workArea_ = 0;
    std::uint32_t edram_ = 0;
    bool initialized_ = false;
};
