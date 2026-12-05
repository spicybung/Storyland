#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "src/ps2/storyland_ps2_intc.h"

// Timers consume explicit bus-clock cycles and blanking edges supplied by a
// scheduler. An EE instruction is not assumed to take one hardware cycle.
class StorylandPs2Timers {
public:
    static constexpr std::uint32_t Base = 0x10000000u;
    static constexpr std::uint32_t Stride = 0x800u;

    void reset() {
        timers_ = {};
        hblank_ = false;
        vblank_ = false;
    }

    bool read32(std::uint32_t address, std::uint32_t& value) const {
        unsigned index = 0, reg = 0;
        if (!decode(address, index, reg)) return false;
        const Timer& timer = timers_[index];
        switch (reg) {
        case 0: value = timer.count; return true;
        case 1: value = timer.mode; return true;
        case 2: value = timer.compare; return true;
        case 3: value = timer.hold; return true;
        }
        return false;
    }

    bool write32(std::uint32_t address, std::uint32_t value) {
        unsigned index = 0, reg = 0;
        if (!decode(address, index, reg)) return false;
        Timer& timer = timers_[index];
        switch (reg) {
        case 0:
            timer.count = std::uint16_t(value);
            return true;
        case 1: {
            const std::uint16_t previous = timer.mode;
            const std::uint16_t flags = std::uint16_t(previous & 0x0c00u & ~(value & 0x0c00u));
            timer.mode = std::uint16_t(flags | (value & 0x03ffu));
            if ((previous & 0x83u) != (timer.mode & 0x83u)) timer.prescaler = 0;
            if (!(timer.mode & 4u)) timer.gateCounting = true;
            else if (!(timer.mode & 8u) && (timer.mode & 3u) == 3u)
                timer.gateCounting = true;
            else if (((timer.mode >> 4) & 3u) == 0)
                timer.gateCounting = !gateLevel(timer);
            else if (!(previous & 4u) || (previous & 0x38u) != (timer.mode & 0x38u))
                timer.gateCounting = false;
            return true;
        }
        case 2: timer.compare = std::uint16_t(value); return true;
        case 3: timer.hold = std::uint16_t(value); return true;
        }
        return false;
    }

    void advanceBusCycles(std::uint64_t cycles, StorylandPs2Intc& intc) {
        for (unsigned index = 0; index < timers_.size(); ++index) {
            Timer& timer = timers_[index];
            const unsigned clock = timer.mode & 3u;
            if (clock == 3u || !counting(timer)) continue;
            const unsigned divisor = clock == 0 ? 1u : clock == 1 ? 16u : 256u;
            const std::uint64_t whole = cycles / divisor;
            const std::uint64_t remainder = cycles % divisor + timer.prescaler;
            timer.prescaler = std::uint16_t(remainder % divisor);
            advanceTicks(index, whole + remainder / divisor, intc);
        }
    }

    void setHblank(bool active, StorylandPs2Intc& intc) {
        const bool previous = hblank_;
        hblank_ = active;
        updateGates(false, previous, active);
        if (!previous && active) {
            for (unsigned index = 0; index < timers_.size(); ++index) {
                Timer& timer = timers_[index];
                if ((timer.mode & 3u) == 3u && counting(timer)) advanceTicks(index, 1, intc);
            }
        }
    }

    void setVblank(bool active) {
        const bool previous = vblank_;
        vblank_ = active;
        updateGates(true, previous, active);
    }

    void latchSbus() {
        timers_[0].hold = timers_[0].count;
        timers_[1].hold = timers_[1].count;
    }

private:
    struct Timer {
        std::uint16_t count = 0;
        std::uint16_t mode = 0;
        std::uint16_t compare = 0;
        std::uint16_t hold = 0;
        std::uint16_t prescaler = 0;
        bool gateCounting = false;
    };

    static bool decode(std::uint32_t address, unsigned& index, unsigned& reg) {
        if (address < Base || address >= Base + 4u * Stride) return false;
        const auto relative = address - Base;
        index = relative / Stride;
        const auto offset = relative % Stride;
        if (offset == 0x00u) reg = 0;
        else if (offset == 0x10u) reg = 1;
        else if (offset == 0x20u) reg = 2;
        else if (offset == 0x30u && index < 2) reg = 3;
        else return false;
        return true;
    }

    bool gateLevel(const Timer& timer) const {
        return (timer.mode & 8u) ? vblank_ : hblank_;
    }

    static bool counting(const Timer& timer) {
        return (timer.mode & 0x80u) && (!(timer.mode & 4u) || timer.gateCounting);
    }

    void updateGates(bool vertical, bool previous, bool active) {
        if (previous == active) return;
        for (Timer& timer : timers_) {
            if (!(timer.mode & 4u) || bool(timer.mode & 8u) != vertical) continue;
            // HBLANK used as both the clock and gate is treated as a normal clock.
            if (!vertical && (timer.mode & 3u) == 3u) {
                timer.gateCounting = true;
                continue;
            }
            const unsigned mode = (timer.mode >> 4) & 3u;
            if (mode == 0) timer.gateCounting = !active;
            else if ((mode == 1 && active) || (mode == 2 && !active) || mode == 3) {
                timer.count = 0;
                timer.prescaler = 0;
                timer.gateCounting = true;
            }
        }
    }

    void advanceTicks(unsigned index, std::uint64_t ticks, StorylandPs2Intc& intc) {
        Timer& timer = timers_[index];
        while (ticks) {
            const std::uint32_t count = timer.count;
            const std::uint32_t toOverflow = 0x10000u - count;
            std::uint32_t toCompare = (std::uint32_t(timer.compare) - count) & 0xffffu;
            if (!toCompare) toCompare = 0x10000u;
            const std::uint32_t until = std::min(toOverflow, toCompare);
            if (ticks < until) {
                timer.count = std::uint16_t(count + std::uint32_t(ticks));
                return;
            }
            ticks -= until;
            timer.count = std::uint16_t(count + until);
            const bool compare = until == toCompare;
            const bool overflow = until == toOverflow;
            if (compare && (timer.mode & 0x100u)) {
                if (!(timer.mode & 0x400u)) intc.raise(9u + index);
                timer.mode |= 0x400u;
                if (timer.mode & 0x40u) timer.count = 0;
            }
            if (overflow && (timer.mode & 0x200u)) {
                if (!(timer.mode & 0x800u)) intc.raise(9u + index);
                timer.mode |= 0x800u;
            }
            // When zero-return is active, all subsequent periods have the
            // same length and their already-latched interrupt cannot re-fire.
            if ((timer.mode & 0x540u) == 0x540u && timer.compare && timer.count == 0 && ticks >= timer.compare) {
                ticks %= timer.compare;
            }
            // Once both relevant flags are latched, whole wraps are equivalent.
            if (!(timer.mode & 0x40u) && timer.count == 0 && ticks >= 0x10000u &&
                (!(timer.mode & 0x100u) || (timer.mode & 0x400u)) &&
                (!(timer.mode & 0x200u) || (timer.mode & 0x800u))) ticks %= 0x10000u;
        }
    }

    std::array<Timer, 4> timers_{};
    bool hblank_ = false;
    bool vblank_ = false;
};
