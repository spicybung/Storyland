#pragma once

#include "storyland_psp_av_codec.h"
#include "storyland_psp_bus.h"
#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"

#include <cstdint>
#include <string>

// Partial utility AV-module state. The AVCODEC registration is backed by
// the actual host ATRAC3plus/H.264 decoder availability; guest codec calls
// remain separate and stop until implemented. Timing is not yet modeled.
class StorylandPspUtility {
public:
    enum class Result { Unhandled, Completed, Failed };

    bool avCodecLoaded() const { return avCodecLoaded_; }
    bool sasCoreLoaded() const { return sasCoreLoaded_; }
    StorylandPspAvCodec& avCodec() { return avCodec_; }
    std::uint32_t systemLanguage() const { return systemLanguage_; }
    bool setSystemLanguage(std::uint32_t language) {
        if (language > 11) return false;
        systemLanguage_ = language;
        return true;
    }

    Result callSystemParameter(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                               StorylandPspBus& bus, std::string& error) {
        if (imported.library != "sceUtility" || imported.nid != 0xa5da2406u)
            return Result::Unhandled;
        const auto id = cpu.gpr[4];
        if (id < 2 || id > 9) {
            cpu.returnFromHostFunction(0x80110103u);
            error.clear();
            return Result::Completed;
        }
        if (id != 8) {
            error = "The requested PSP integer system parameter is not implemented.";
            return Result::Failed;
        }
        if (!bus.write32(cpu.gpr[5], systemLanguage_)) {
            error = "Cannot write PSP system language to the guest output pointer.";
            return Result::Failed;
        }
        cpu.returnFromHostFunction(0);
        error.clear();
        return Result::Completed;
    }

    void reset() {
        avCodec_.close();
        avCodecLoaded_ = false;
        sasCoreLoaded_ = false;
    }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu, std::string& error) {
        if (imported.library != "sceUtility") return Result::Unhandled;
        const bool load = imported.nid == 0xc629af26u;
        if (!load && imported.nid != 0xf7d8d092u) return Result::Unhandled;
        const auto id = cpu.gpr[4];
        if (id > 7) {
            cpu.returnFromHostFunction(0x80110f01u);
            error.clear();
            return Result::Completed;
        }
        if (id == 1) {
            if (load) {
                if (sasCoreLoaded_) cpu.returnFromHostFunction(0x80110f02u);
                else { sasCoreLoaded_ = true; cpu.returnFromHostFunction(0); }
            } else {
                if (!sasCoreLoaded_) cpu.returnFromHostFunction(0x80110f03u);
                else { sasCoreLoaded_ = false; cpu.returnFromHostFunction(0); }
            }
            error.clear();
            return Result::Completed;
        }
        if (id != 0) {
            error = "The requested PSP AV module is not implemented.";
            return Result::Failed;
        }
        if (load) {
            if (avCodecLoaded_) {
                cpu.returnFromHostFunction(0x80110f02u);
            } else {
                if (!StorylandPspAvCodec::available(error)) return Result::Failed;
                avCodecLoaded_ = true;
                cpu.returnFromHostFunction(0);
            }
        } else if (!avCodecLoaded_) {
            cpu.returnFromHostFunction(0x80110f03u);
        } else {
            avCodec_.close();
            avCodecLoaded_ = false;
            cpu.returnFromHostFunction(0);
        }
        error.clear();
        return Result::Completed;
    }

private:
    bool avCodecLoaded_ = false;
    bool sasCoreLoaded_ = false;
    std::uint32_t systemLanguage_ = 1;
    StorylandPspAvCodec avCodec_;
};
