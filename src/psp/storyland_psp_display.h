#pragma once

#include "storyland_psp_bus.h"
#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

// PSP display state and software scanout. The caller must supply H/V sync
// events. The GE command processor and display wait scheduling are separate.
class StorylandPspDisplay {
public:
    enum class Result { Unhandled, Completed, Wait, Failed };
    struct Framebuffer {
        std::uint32_t address = 0;
        std::uint32_t stride = 0;
        std::uint32_t format = 0;
    };

    void reset() { *this = StorylandPspDisplay{}; }
    std::uint32_t width() const { return width_; }
    std::uint32_t height() const { return height_; }
    std::uint32_t vcount() const { return vcount_; }
    std::uint32_t currentLine() const { return line_; }
    bool inVblank() const { return line_ >= 272; }
    std::uint64_t waitDeadline() const { return waitDeadline_; }
    bool hasFramebuffer() const { return active_.address != 0; }
    bool hasOutput() const { return activeSet_; }
    Framebuffer framebuffer() const { return active_; }

    // Buffer changes become active at the requested synchronization event.
    void hsync() {
        if (pendingHsync_) { active_ = pendingH_; pendingHsync_ = false; activeSet_=true; }
    }
    void vblank() {
        if (pendingVsync_) { active_ = pendingV_; pendingVsync_ = false; activeSet_=true; }
        ++vcount_;
    }

    // The current interpreter estimates one CPU cycle per instruction at
    // 222 MHz. The real PSP clocks and instruction timing are not modeled.
    void advanceTo(std::uint64_t cycles) {
        if (cycles <= currentCycle_) return;
        currentCycle_=cycles;
        if (cycles < nextLineCycle_) return;
        constexpr std::uint64_t denominator=222000000ULL*1001ULL;
        constexpr std::uint64_t numerator=60000ULL*286ULL;
        const auto delta=cycles-lastCycle_;
        const auto whole=delta/denominator;
        const auto partial=delta%denominator;
        const auto scaled=phase_+partial*numerator;
        const auto lines=whole*numerator+scaled/denominator;
        phase_=scaled%denominator;
        lastCycle_=cycles;
        const auto toNext=(denominator-phase_+numerator-1)/numerator;
        nextLineCycle_=toNext>std::numeric_limits<std::uint64_t>::max()-cycles
            ?std::numeric_limits<std::uint64_t>::max():cycles+toNext;
        if (!lines) return;
        hsync();
        const auto previous=std::uint64_t(line_);
        const auto next=previous+lines;
        const auto starts=(next+14u)/286u-(previous+14u)/286u;
        if (starts) {
            if (pendingVsync_) {active_=pendingV_;pendingVsync_=false;activeSet_=true;}
            vcount_+=std::uint32_t(starts);
        }
        line_=std::uint32_t(next%286u);
    }

    std::uint64_t nextVblankStart() const {
        constexpr std::uint64_t denominator=222000000ULL*1001ULL;
        constexpr std::uint64_t numerator=60000ULL*286ULL;
        const auto lines=line_<272u?272u-line_:286u-line_+272u;
        const auto currentPhase=phase_+(currentCycle_-lastCycle_)*numerator;
        const auto scaled=std::uint64_t(lines)*denominator-currentPhase;
        const auto delta=(scaled+numerator-1)/numerator;
        return delta>std::numeric_limits<std::uint64_t>::max()-currentCycle_
            ?std::numeric_limits<std::uint64_t>::max():currentCycle_+delta;
    }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspBus& bus, std::string& error) {
        if (imported.library == "sceGe_user") {
            if (imported.nid == 0xe47e40e4u) return complete(cpu, StorylandPspBus::VramBase, error);
            if (imported.nid == 0x1f6752adu) return complete(cpu, StorylandPspBus::VramSize, error);
            return Result::Unhandled;
        }
        if (imported.library != "sceDisplay") return Result::Unhandled;
        if (imported.nid == 0x0e20f177u) {
            if (cpu.gpr[4] != 0 || !cpu.gpr[5] || cpu.gpr[5] > 480 ||
                !cpu.gpr[6] || cpu.gpr[6] > 272) {
                error = "Unsupported PSP display mode or dimensions."; return Result::Failed;
            }
            width_ = cpu.gpr[5]; height_ = cpu.gpr[6];
            return complete(cpu, 0, error);
        }
        if (imported.nid == 0x289d82feu) {
            const Framebuffer next{cpu.gpr[4],cpu.gpr[5],cpu.gpr[6]};
            const auto sync = cpu.gpr[7];
            if (sync > 1 || !validFramebuffer(next, bus, error)) return Result::Failed;
            if (sync==0 && active_.address && next.address &&
                (active_.stride!=next.stride || active_.format!=next.format)) {
                error="Changing PSP framebuffer format or stride requires vertical sync.";
                return Result::Failed;
            }
            if (sync == 0) { pendingH_ = next; pendingHsync_ = true; }
            else { pendingV_ = next; pendingVsync_ = true; }
            return complete(cpu, 0, error);
        }
        if (imported.nid == 0x9c6eaad7u) return complete(cpu, vcount_, error);
        if (imported.nid == 0x4d4e10ecu) return complete(cpu, inVblank()?1u:0u, error);
        if (imported.nid == 0x773dd3a3u) return complete(cpu, line_, error);
        if (imported.nid == 0x36cdfadeu && inVblank()) return complete(cpu, 0, error);
        if (imported.nid == 0x36cdfadeu || imported.nid == 0x984c27e7u) {
            waitDeadline_=nextVblankStart();error.clear();return Result::Wait;
        }
        return Result::Unhandled;
    }

    // Output is byte-ordered R,G,B,A for a host texture. LCD output is opaque;
    // framebuffer alpha is not used as host-window transparency.
    bool scanout(const StorylandPspBus& bus, std::vector<std::uint8_t>& rgba,
                 std::string& error) const {
        if (!activeSet_) {error="PSP framebuffer is not configured.";return false;}
        if (!active_.address) {
            std::vector<std::uint8_t> pixels(std::size_t(width_)*height_*4u,0);
            for (std::size_t i=3;i<pixels.size();i+=4)pixels[i]=255;
            rgba=std::move(pixels);error.clear();return true;
        }
        if (!validFramebuffer(active_, bus, error)) return false;
        std::vector<std::uint8_t> pixels(std::size_t(width_) * height_ * 4u);
        for (std::uint32_t y = 0; y < height_; ++y) {
            for (std::uint32_t x = 0; x < width_; ++x) {
                const auto pixel = std::uint64_t(y) * active_.stride + x;
                const auto address = active_.address + std::uint32_t(pixel * (active_.format == 3 ? 4 : 2));
                std::uint32_t value = 0;
                if (active_.format == 3) {
                    if (!bus.read32(address, value)) { error = "Cannot read PSP framebuffer."; return false; }
                } else {
                    std::uint16_t packed = 0;
                    if (!bus.read16(address, packed)) { error = "Cannot read PSP framebuffer."; return false; }
                    const auto expand5=[](std::uint32_t v) {return (v<<3)|(v>>2);};
                    const auto expand6=[](std::uint32_t v) {return (v<<2)|(v>>4);};
                    const auto expand4=[](std::uint32_t v) {return (v<<4)|v;};
                    std::uint32_t r=0,g=0,b=0;
                    if (active_.format == 0) {
                        r=expand5(packed&31u);g=expand6((packed>>5)&63u);b=expand5((packed>>11)&31u);
                    } else if (active_.format == 1) {
                        r=expand5(packed&31u);g=expand5((packed>>5)&31u);b=expand5((packed>>10)&31u);
                    } else {
                        r=expand4(packed&15u);g=expand4((packed>>4)&15u);b=expand4((packed>>8)&15u);
                    }
                    value=r|(g<<8)|(b<<16);
                }
                const auto index=(std::size_t(y)*width_+x)*4u;
                pixels[index]=std::uint8_t(value);
                pixels[index+1]=std::uint8_t(value>>8);
                pixels[index+2]=std::uint8_t(value>>16);
                pixels[index+3]=255;
            }
        }
        rgba=std::move(pixels);error.clear();return true;
    }

private:
    static Result complete(StorylandPspCpu& cpu, std::uint32_t value, std::string& error) {
        cpu.returnFromHostFunction(value);error.clear();return Result::Completed;
    }
    bool validFramebuffer(const Framebuffer& frame, const StorylandPspBus& bus,
                          std::string& error) const {
        if (!frame.address) {
            // A null top address blanks the LCD even when the caller keeps
            // the previous width and pixel format, as VCS does during boot.
            if ((frame.stride & 63u) || frame.format > 3u) {
                error = "Unsupported PSP framebuffer configuration."; return false;
            }
            error.clear(); return true;
        }
        if (!frame.address || (frame.address & 15u) || frame.stride<64 ||
            (frame.stride & (frame.stride-1)) || frame.stride < width_ ||
            frame.stride > 2048 || frame.format > 3) {
            error = "Unsupported PSP framebuffer configuration."; return false;
        }
        const auto size=(std::uint64_t(height_-1)*frame.stride+width_)*(frame.format==3?4u:2u);
        if (!size || size-1 > std::uint64_t(std::numeric_limits<std::uint32_t>::max()-frame.address)) {
            error = "PSP framebuffer range overflows the guest address space."; return false;
        }
        const auto physical=frame.address&0x1fffffffu;
        const bool videoMemory = physical >= StorylandPspBus::VramBase &&
            size <= StorylandPspBus::VramSize &&
            std::uint64_t(physical-StorylandPspBus::VramBase) <= StorylandPspBus::VramSize-size;
        const bool mainMemory = bus.canAccessRamRange(frame.address, static_cast<std::size_t>(size));
        if (!videoMemory && !mainMemory) {
            error="PSP framebuffer is outside supported video or main memory.";return false;
        }
        std::uint8_t value = 0;
        if (!bus.read8(frame.address,value) || !bus.read8(frame.address+std::uint32_t(size-1),value)) {
            error = "PSP framebuffer is outside supported guest memory."; return false;
        }
        return true;
    }
    std::uint32_t width_=480,height_=272,vcount_=0;
    std::uint32_t line_=0;
    std::uint64_t lastCycle_=0,currentCycle_=0,nextLineCycle_=1,phase_=0,waitDeadline_=0;
    Framebuffer active_{},pendingH_{},pendingV_{};
    bool pendingHsync_=false,pendingVsync_=false,activeSet_=false;
};
