#pragma once

#include "storyland_psp_cpu.h"
#include "storyland_psp_elf.h"
#include "storyland_psp_thread.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <limits>
#include <string>
#include <vector>

// PSP controller sampling modeled against the experimental virtual clock.
// One CPU instruction currently counts as one 222 MHz cycle; cycle=0 uses a
// fixed 60000/1001 Hz vblank estimate. Input changes must be fed only after
// advanceTo(currentCycles); sampling and thread waits use the virtual clock.
class StorylandPspController {
public:
    enum class Result { Unhandled, Completed, Wait, Failed };

    StorylandPspController() { reset(); }
    void reset() {
        mode_ = cycle_ = unread_ = 0;
        buttons_ = 0; lx_ = ly_ = 128;
        nextCycle_ = vblankCycles;
        lastCycle_ = 0;
        clockExhausted_ = false;
        history_.assign(64, Sample{});
        waiters_.clear();
    }
    void setHostState(std::uint32_t buttons, std::uint8_t lx, std::uint8_t ly) {
        buttons_ = buttons & 0x0000f3f9u;
        lx_ = lx; ly_ = ly;
    }
    std::uint32_t hostButtons() const { return buttons_; }
    bool hasWaiters() const { return !waiters_.empty(); }
    std::uint64_t nextSampleCycle() const { return nextCycle_; }
    void advanceTo(std::uint64_t cycles) {
        if (cycles < lastCycle_ || clockExhausted_) return;
        lastCycle_ = cycles;
        const auto interval = cycle_ ? std::uint64_t(cycle_) * 222u : vblankCycles;
        if (cycles < nextCycle_) return;
        const auto count = (cycles - nextCycle_) / interval + 1u;
        const auto keep = std::min<std::uint64_t>(count, 64u);
        const auto skipped = count - keep;
        const auto first = nextCycle_ + skipped * interval;
        for (std::uint64_t i = 0; i < keep; ++i) {
            Sample sample;
            sample.time = static_cast<std::uint32_t>((first + i * interval) / 222u);
            sample.buttons = buttons_;
            sample.lx = mode_ ? lx_ : 128;
            sample.ly = mode_ ? ly_ : 128;
            history_.pop_front();
            history_.push_back(sample);
        }
        unread_ = static_cast<unsigned>(std::min<std::uint64_t>(64, unread_ + std::min<std::uint64_t>(count, 64)));
        const auto last = first + (keep - 1u) * interval;
        if (last > std::numeric_limits<std::uint64_t>::max() - interval) {
            clockExhausted_ = true;
            nextCycle_ = std::numeric_limits<std::uint64_t>::max();
        } else nextCycle_ = last + interval;
    }
    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspBus& bus, std::uint64_t cycles, std::string& error) {
        if (imported.library != "sceCtrl") return Result::Unhandled;
        const auto nid = imported.nid;
        switch (nid) {
        case 0x1f4011e6u: case 0x6a2774f3u: case 0x02baad91u: case 0xda6b76a1u:
        case 0x1f803938u: case 0x60b81f86u: case 0x3a622550u: case 0xc152080au: break;
        default: return Result::Unhandled;
        }
        advanceTo(cycles);
        if (nid == 0x1f4011e6u) {
            if (cpu.gpr[4] > 1) return complete(cpu, 0x80000107u, error);
            const auto previous = mode_; mode_ = cpu.gpr[4];
            return complete(cpu, previous, error);
        }
        if (nid == 0x6a2774f3u) {
            const auto next = cpu.gpr[4];
            if (next && (next < 5555 || next > 20000)) return complete(cpu, 0x800001feu, error);
            const auto previous = cycle_; cycle_ = next;
            const auto period = next ? std::uint64_t(next)*222u : vblankCycles;
            clockExhausted_ = cycles > std::numeric_limits<std::uint64_t>::max() - period;
            nextCycle_ = clockExhausted_ ? std::numeric_limits<std::uint64_t>::max() : cycles + period;
            return complete(cpu, previous, error);
        }
        if (nid == 0x02baad91u || nid == 0xda6b76a1u) {
            const auto destination = cpu.gpr[4];
            if ((destination & 3u) || !bus.canAccessRamRange(destination, 4))
                return complete(cpu, 0x80000103u, error);
            if (!bus.write32(destination, nid == 0x02baad91u ? cycle_ : mode_)) {
                error = "Cannot write PSP controller configuration."; return Result::Failed;
            }
            return complete(cpu, 0, error);
        }
        const bool peek = nid == 0x3a622550u || nid == 0xc152080au;
        const bool negative = nid == 0x60b81f86u || nid == 0xc152080au;
        const auto requested = cpu.gpr[5];
        if (requested > 64) return complete(cpu, 0x80000104u, error);
        if (!requested) {
            error = "Zero-count PSP controller requests are not implemented.";
            return Result::Failed;
        }
        const auto count = peek ? requested : std::min(requested, unread_);
        if (!count) {
            const auto destination = cpu.gpr[4];
            if ((destination & 3u) || !bus.canAccessRamRange(destination, 16))
                return complete(cpu, 0x80000103u, error);
            if (clockExhausted_) {
                error = "PSP controller sampling clock is exhausted.";
                return Result::Failed;
            }
            error.clear();
            return Result::Wait;
        }
        const auto destination = cpu.gpr[4];
        if ((destination & 3u) || !bus.canAccessRamRange(destination, count * 16u))
            return complete(cpu, 0x80000103u, error);
        std::array<std::uint8_t, 64*16> bytes{};
        const auto put32 = [&bytes](unsigned pos, std::uint32_t value) {
            for (unsigned n=0; n<4; ++n) bytes[pos+n] = std::uint8_t(value >> (8*n));
        };
        for (unsigned i=0; i<count; ++i) {
            const auto& sample = history_[history_.size()-count+i];
            put32(i*16, sample.time);
            put32(i*16+4, negative ? ~sample.buttons : sample.buttons);
            bytes[i*16+8] = sample.lx; bytes[i*16+9] = sample.ly;
        }
        if (!bus.loadBytes(destination, bytes.data(), count*16u)) {
            error = "Cannot write PSP controller samples."; return Result::Failed;
        }
        if (!peek) unread_ = 0;
        return complete(cpu, count, error);
    }

    bool wait(const StorylandPspImport& imported, StorylandPspCpu& cpu,
              StorylandPspExperimentalKernel& kernel, std::string& error) {
        const auto thread = kernel.currentThreadId;
        if (!thread || !kernel.interruptsEnabled || clockExhausted_) {
            error = "Cannot wait for a PSP controller sample in the current context.";
            return false;
        }
        if (std::any_of(waiters_.begin(), waiters_.end(),
                        [thread](const Waiter& waiter) { return waiter.thread == thread; })) {
            error = "PSP thread is already waiting for controller input.";
            return false;
        }
        waiters_.push_back({thread, cpu.gpr[4], imported.nid == 0x60b81f86u});
        if (!kernel.externalDeadlineActive || nextCycle_ < kernel.externalDeadline)
            kernel.setExternalDeadline(nextCycle_);
        if (!kernel.blockCurrent(cpu)) {
            waiters_.pop_back();
            error = kernel.error.empty() ? "Cannot block PSP controller reader." : kernel.error;
            return false;
        }
        if (cpu.halted) {
            waiters_.pop_back();
            error = cpu.error.empty() ? "PSP scheduler stopped while waiting for controller input." : cpu.error;
            return false;
        }
        error.clear();
        return true;
    }

    bool serviceWaiters(StorylandPspBus& bus, StorylandPspExperimentalKernel& kernel,
                        std::string& error) {
        if (waiters_.empty()) return true;
        advanceTo(kernel.virtualCycles);
        while (!waiters_.empty() && unread_) {
            const auto waiter = waiters_.front();
            if (!kernel.canWakeThread(waiter.thread)) {
                waiters_.pop_front();
                continue;
            }
            if ((waiter.destination & 3u) || !bus.canAccessRamRange(waiter.destination, 16)) {
                error = "A waiting PSP controller output is no longer valid.";
                return false;
            }
            const auto& sample = history_[history_.size() - unread_];
            std::array<std::uint8_t, 16> bytes{};
            const auto put32 = [&bytes](unsigned offset, std::uint32_t value) {
                for (unsigned byte = 0; byte < 4; ++byte)
                    bytes[offset + byte] = std::uint8_t(value >> (8u * byte));
            };
            put32(0, sample.time);
            put32(4, waiter.negative ? ~sample.buttons : sample.buttons);
            bytes[8] = sample.lx;
            bytes[9] = sample.ly;
            if (!bus.loadBytes(waiter.destination, bytes.data(), bytes.size()) ||
                !kernel.wakeThread(waiter.thread, 1)) {
                error = "Cannot complete a waiting PSP controller read.";
                return false;
            }
            --unread_;
            waiters_.pop_front();
        }
        if (!waiters_.empty() && clockExhausted_) {
            error = "PSP controller sampling clock is exhausted.";
            return false;
        }
        error.clear();
        return true;
    }

private:
    struct Sample { std::uint32_t time = 0, buttons = 0; std::uint8_t lx = 128, ly = 128; };
    struct Waiter { std::uint32_t thread, destination; bool negative; };
    static constexpr std::uint64_t vblankCycles = 3703700u;
    static Result complete(StorylandPspCpu& cpu, std::uint32_t value, std::string& error) {
        cpu.returnFromHostFunction(value); error.clear(); return Result::Completed;
    }
    std::uint32_t mode_ = 0, cycle_ = 0, buttons_ = 0;
    unsigned unread_ = 0;
    std::uint8_t lx_ = 128, ly_ = 128;
    bool clockExhausted_ = false;
    std::uint64_t nextCycle_ = vblankCycles, lastCycle_ = 0;
    std::deque<Sample> history_;
    std::deque<Waiter> waiters_;
};
