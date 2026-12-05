#pragma once

#include <algorithm>
#include <cstdint>

#include "src/ps2/storyland_ps2_intc.h"
#include "src/ps2/storyland_ps2_timers.h"

// Deterministic analog-field scheduler. Rates are NTSC 60000/1001 and PAL 50
// fields/second at a 147456000 Hz EE bus clock. Vertical blank duration and
// horizontal duty follow the calibrated conventional emulator model, not an
// exact interpretation of the undocumented GS PLL and sync timing registers.
// Digital/VESA and nonstandard analog timing are not modeled by this class.
class StorylandPs2GsTiming {
public:
    enum class Mode { Disabled, Ntsc, Pal };
    static constexpr std::uint32_t CsrAddress = 0x12001000u;
    static constexpr std::uint32_t ImrAddress = 0x12001010u;

    void reset() {
        mode_ = Mode::Disabled;
        phase_ = 0;
        halfLine_ = 0;
        hblank_ = false;
        vblank_ = false;
        field_ = false;
        csr_ = 0;
        imr_ = 0x1f00u;
    }

    // Called on changes to SMODE1. CMOD=2/3 selects standard NTSC/PAL.
    // Callers must disable this model for known custom timings.
    void setMode(Mode mode, StorylandPs2Timers& timers, StorylandPs2Intc& intc) {
        if (mode == mode_) return;
        if (hblank_) timers.setHblank(false, intc);
        if (vblank_) timers.setVblank(false);
        mode_ = mode;
        phase_ = 0;
        halfLine_ = 0;
        hblank_ = vblank_ = field_ = false;
    }

    Mode mode() const { return mode_; }
    bool hblank() const { return hblank_; }
    bool vblank() const { return vblank_; }

    // Returns false for unsupported FLUSH/RESET, so the guest cannot mistake
    // an incomplete GS reset implementation for successful execution.
    bool writeCsr(std::uint32_t value) {
        if (value & 0x300u) return false;
        csr_ &= ~(value & 0x1fu);
        return true;
    }
    std::uint32_t readCsr() const {
        return csr_ | (std::uint32_t(field_) << 13);
    }
    void writeImr(std::uint32_t value, StorylandPs2Intc& intc) {
        imr_ = value & 0x1f00u;
        if ((csr_ & ~(imr_ >> 8) & 0x1fu) != 0) intc.raise(0);
    }
    std::uint32_t readImr() const { return imr_; }

    void advanceBusCycles(std::uint64_t cycles, StorylandPs2Timers& timers,
                          StorylandPs2Intc& intc) {
        if (mode_ == Mode::Disabled) {
            timers.advanceBusCycles(cycles, intc);
            return;
        }
        const std::uint64_t clock = 147456000u;
        const std::uint64_t numerator = mode_ == Mode::Ntsc ? 60000u : 50u;
        const std::uint64_t denominator = mode_ == Mode::Ntsc ? 1001u : 1u;
        const std::uint64_t halfLines = mode_ == Mode::Ntsc ? 525u : 625u;
        const std::uint64_t rate = numerator * halfLines;
        const std::uint64_t threshold = clock * denominator;
        while (cycles) {
            const std::uint64_t remaining = threshold - phase_;
            const std::uint64_t untilEdge = (remaining + rate - 1) / rate;
            const std::uint64_t step = std::min(cycles, untilEdge);
            timers.advanceBusCycles(step, intc);
            phase_ += step * rate;
            cycles -= step;
            if (phase_ < threshold) continue;
            phase_ -= threshold;
            horizontalEdge(timers, intc);
            ++halfLine_;
            const unsigned blankHalfLines = mode_ == Mode::Ntsc ? 52u : 44u;
            if (halfLine_ == halfLines - blankHalfLines) {
                vblank_ = true;
                timers.setVblank(true);
                signal(3u, intc);
                intc.raise(2);
            }
            if (halfLine_ == halfLines) {
                halfLine_ = 0;
                vblank_ = false;
                timers.setVblank(false);
                field_ = !field_;
                intc.raise(3);
            }
        }
    }

private:
    void signal(unsigned bit, StorylandPs2Intc& intc) {
        const std::uint32_t mask = 1u << bit;
        if (!(csr_ & mask)) {
            csr_ |= mask;
            if (!(imr_ & (mask << 8))) intc.raise(0);
        }
    }
    void horizontalEdge(StorylandPs2Timers& timers, StorylandPs2Intc& intc) {
        hblank_ = !hblank_;
        timers.setHblank(hblank_, intc);
        if (!hblank_) signal(2u, intc);
    }

    Mode mode_ = Mode::Disabled;
    std::uint64_t phase_ = 0;
    unsigned halfLine_ = 0;
    bool hblank_ = false;
    bool vblank_ = false;
    bool field_ = false;
    std::uint32_t csr_ = 0;
    std::uint32_t imr_ = 0x1f00u;
};
