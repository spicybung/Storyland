#pragma once

#include <array>
#include <cstdint>

// A limited system-clock timer model. Gate, alternate clock, prescaler and
// interrupt-toggle modes must stop until implemented.
// The caller supplies elapsed IOP clock cycles explicitly.
class StorylandPs2IopTimers {
public:
    void reset() { timers_ = {}; }

    bool read(std::uint32_t address, std::uint32_t& value, bool clockAvailable) {
        unsigned index = 0, reg = 0;
        if (!decode(address, index, reg)) return false;
        auto& timer = timers_[index];
        if (reg == 0) {
            if (!clockAvailable || !timer.countKnown || !timer.modeKnown) return false;
            value = timer.count;
            return true;
        }
        if (reg == 1) {
            if (!clockAvailable || !timer.modeKnown || !timer.compareKnown) return false;
            value = timer.mode | (timer.irqArmed ? 0x400u : 0u) | timer.flags;
            timer.flags = 0;
            return true;
        }
        if (!timer.targetKnown) return false;
        value = timer.target;
        return true;
    }

    bool write(std::uint32_t address, std::uint32_t value) {
        unsigned index = 0, reg = 0;
        if (!decode(address, index, reg)) return false;
        auto& timer = timers_[index];
        const std::uint32_t mask = index < 3 ? 0xffffu : 0xffffffffu;
        if (reg == 0) {
            timer.count = value & mask;
            timer.countKnown = true;
            return true;
        }
        if (reg == 1) {
            // Supported: target/overflow IRQ and repeat. Reset-on-target is
            // unsupported: its delayed counter reset needs PS2 verification.
            if ((value & ~0x70u) || ((value & 0x10u) && !timer.targetKnown)) return false;
            timer.count = 0;
            timer.countKnown = true;
            timer.modeKnown = true;
            timer.compareKnown = true;
            timer.mode = value;
            timer.irqArmed = true;
            timer.flags = 0;
            return true;
        }
        timer.target = value & mask;
        timer.targetKnown = true;
        if (timer.modeKnown) timer.irqArmed = true;
        return true;
    }

    std::uint32_t tick(std::uint32_t cycles) {
        std::uint32_t interrupts = 0;
        for (unsigned index = 0; index < timers_.size(); ++index) {
            auto& timer = timers_[index];
            if (!timer.modeKnown || !timer.countKnown || !cycles) continue;
            const std::uint64_t modulus = index < 3 ? 0x10000ull : 0x100000000ull;
            const std::uint64_t before = timer.count;
            const std::uint64_t after = before + cycles;
            const std::uint64_t distance = timer.targetKnown
                ? (std::uint64_t(timer.target) + modulus - before) % modulus : 0;
            const std::uint64_t untilTarget = distance ? distance : modulus;
            const bool compare = timer.targetKnown && std::uint64_t(cycles) >= untilTarget;
            const bool overflow = after >= modulus;
            timer.count = static_cast<std::uint32_t>(after % modulus);
            if (overflow) timer.flags |= 0x1000u;
            if (!timer.targetKnown) {
                timer.compareKnown = false;
            } else if (compare) timer.flags |= 0x800u;
            if (timer.irqArmed && ((compare && (timer.mode & 0x10u)) ||
                                  (overflow && (timer.mode & 0x20u)))) {
                const unsigned irq = index < 3 ? 4u + index : 11u + index;
                interrupts |= std::uint32_t(1) << irq;
                if (!(timer.mode & 0x40u)) timer.irqArmed = false;
            }
        }
        return interrupts;
    }

private:
    struct Timer {
        std::uint32_t count = 0, target = 0, flags = 0, mode = 0;
        bool countKnown = false, targetKnown = false, modeKnown = false, compareKnown = false;
        bool irqArmed = false;
    };

    static bool decode(std::uint32_t address, unsigned& index, unsigned& reg) {
        std::uint32_t offset = 0;
        if (address >= 0x1f801100u && address < 0x1f801130u) {
            offset = address - 0x1f801100u;
            index = offset >> 4;
        } else if (address >= 0x1f801480u && address < 0x1f8014b0u) {
            offset = address - 0x1f801480u;
            index = 3u + (offset >> 4);
        } else return false;
        const unsigned part = offset & 15u;
        if (part != 0 && part != 4 && part != 8) return false;
        reg = part / 4u;
        return true;
    }

    std::array<Timer, 6> timers_{};
};
