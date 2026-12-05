#pragma once

#include "storyland_psp_thread.h"

#include <cstdint>
#include <deque>
#include <map>
#include <limits>
#include <string>
#include <vector>

// Cooperative FIFO event flags. Timeout timing uses the scheduler's
// approximation of 222 cycles per microsecond. Callback-enabled waits and
// priority queues remain explicit unsupported cases.
class StorylandPspEventFlags {
public:
    enum class Result { Unhandled, Completed, Failed };
    void reset() { flags_.clear(); nextId_ = 0x60000000u; }

    bool canWaitImmediately(const StorylandPspImport& imported, const StorylandPspCpu& cpu,
                            const StorylandPspBus& bus) const {
        if (imported.library != "ThreadManForUser" || imported.nid != 0x402fcf22u) return false;
        const auto flag = flags_.find(cpu.gpr[4]);
        if (flag == flags_.end()) return false;
        const auto bits = cpu.gpr[5], mode = cpu.gpr[6], output = cpu.gpr[7], timeout = cpu.gpr[8];
        if (!bits || (mode & ~0x31u) || (mode & 0x30u) == 0x30u ||
            !validOutput(bus, output) || !validOutput(bus, timeout) ||
            (timeout && output && (timeout & 0x1fffffffu) == (output & 0x1fffffffu)) ||
            (!(flag->second.attr & 0x200u) && !flag->second.waiters.empty())) return false;
        return matches(flag->second.pattern, bits, mode);
    }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspBus& bus, StorylandPspExperimentalKernel& kernel,
                std::string& error) {
        if (imported.library != "ThreadManForUser") return Result::Unhandled;
        if (!kernel.expiredBlockedDeadlines().empty() && !expire(bus, kernel, error))
            return Result::Failed;
        switch (imported.nid) {
        case 0x55c20a00u: return create(cpu, bus, error);
        case 0x1fb15a32u: return set(cpu, bus, kernel, error);
        case 0x812346e4u: return clear(cpu, error);
        case 0x30fd48f0u: return wait(cpu, bus, kernel, true, error);
        case 0x402fcf22u: return wait(cpu, bus, kernel, false, error);
        case 0x328c546au: error = "Callback-enabled PSP event flag waits are not implemented."; return Result::Failed;
        case 0xef9e4c70u: return remove(cpu, bus, kernel, error, false);
        case 0xcd203292u: return remove(cpu, bus, kernel, error, true);
        default: return Result::Unhandled;
        }
    }

    // Run before every guest instruction, including the scheduler's idle
    // sentinel, so expired event waiters never resume with stale ownership.
    bool expire(StorylandPspBus& bus, StorylandPspExperimentalKernel& kernel, std::string& error) {
        const auto expired = kernel.expiredBlockedDeadlines();
        for (const auto id : expired) {
            const Waiter* found = nullptr;
            for (const auto& flag : flags_)
                for (const auto& waiter : flag.second.waiters)
                    if (waiter.thread == id && waiter.timed) found = &waiter;
            if (found && (!kernel.canWakeThread(id) || !validOutput(bus, found->output) ||
                !validOutput(bus, found->timeout))) {
                error = "An expired PSP event wait or its outputs are invalid."; return false;
            }
        }
        for (const auto id : expired) {
            for (auto& flag : flags_) {
                for (auto waiter = flag.second.waiters.begin(); waiter != flag.second.waiters.end(); ++waiter) {
                    if (waiter->thread != id || !waiter->timed) continue;
                    if (waiter->output) bus.write32(waiter->output, flag.second.pattern);
                    bus.write32(waiter->timeout, 0);
                    if (!kernel.wakeThread(id, 0x800201a8u)) {
                        error = "Cannot wake an expired PSP event waiter."; return false;
                    }
                    flag.second.waiters.erase(waiter);
                    break;
                }
            }
        }
        error.clear(); return true;
    }

private:
    struct Waiter {
        std::uint32_t thread, bits, mode, output, timeout;
        std::uint64_t deadline;
        bool timed;
    };
    struct Flag {
        std::uint32_t pattern = 0, attr = 0;
        std::deque<Waiter> waiters;
    };
    struct Wake { std::uint32_t thread, output, pattern, timeout, remaining; };
    static std::uint32_t remaining(const Waiter& waiter, std::uint64_t now) {
        return waiter.deadline > now ? static_cast<std::uint32_t>((waiter.deadline - now) / 222u) : 0u;
    }
    static Result done(StorylandPspCpu& cpu, std::uint32_t value, std::string& error) {
        cpu.returnFromHostFunction(value); error.clear(); return Result::Completed;
    }
    static bool matches(std::uint32_t pattern, std::uint32_t bits, std::uint32_t mode) {
        return (mode & 1u) ? (pattern & bits) != 0 : (pattern & bits) == bits;
    }
    static std::uint32_t cleared(std::uint32_t pattern, std::uint32_t bits, std::uint32_t mode) {
        return (mode & 0x10u) ? 0u : (mode & 0x20u) ? pattern & ~bits : pattern;
    }
    static bool validOutput(const StorylandPspBus& bus, std::uint32_t address) {
        return !address || (!(address & 3u) && bus.canAccessRamRange(address, 4));
    }
    Result create(StorylandPspCpu& cpu, const StorylandPspBus& bus, std::string& error) {
        if ((cpu.gpr[5] != 0 && cpu.gpr[5] != 0x200u) || cpu.gpr[7] ||
            flags_.size() >= 1024 || nextId_ >= 0x70000000u) {
            error = "Unsupported PSP event flag attributes, options, or object limit."; return Result::Failed;
        }
        bool terminated = false;
        for (unsigned i = 0; i < 32; ++i) {
            if (cpu.gpr[4] > 0xffffffffu - i) break;
            std::uint8_t character = 0;
            if (!bus.read8(cpu.gpr[4] + i, character)) break;
            if (!character) { terminated = true; break; }
        }
        if (!terminated) { error = "Cannot read PSP event flag name."; return Result::Failed; }
        Flag flag;
        flag.attr = cpu.gpr[5];
        flag.pattern = cpu.gpr[6];
        const auto id = nextId_++;
        flags_.emplace(id, std::move(flag));
        return done(cpu, id, error);
    }
    Result wait(StorylandPspCpu& cpu, StorylandPspBus& bus,
                StorylandPspExperimentalKernel& kernel, bool poll, std::string& error) {
        auto it = flags_.find(cpu.gpr[4]);
        if (it == flags_.end()) return done(cpu, 0x8002019au, error);
        const auto bits = cpu.gpr[5], mode = cpu.gpr[6], output = cpu.gpr[7];
        if (!bits) return done(cpu, 0x800201b1u, error);
        if ((mode & ~0x31u) || (mode & 0x30u) == 0x30u) return done(cpu, 0x80020195u, error);
        if (!validOutput(bus, output)) { error = "Invalid PSP event flag output pointer."; return Result::Failed; }
        const auto timeout = poll ? 0u : cpu.gpr[8];
        std::uint32_t timeoutUs = 0;
        if (timeout && (!validOutput(bus, timeout) || !bus.read32(timeout, timeoutUs))) {
            error = "Invalid PSP event flag timeout pointer."; return Result::Failed;
        }
        if (timeout && output && (timeout & 0x1fffffffu) == (output & 0x1fffffffu)) {
            error = "Aliased PSP event flag output and timeout are not supported."; return Result::Failed;
        }
        auto& flag = it->second;
        if (!poll && !(flag.attr & 0x200u) && !flag.waiters.empty())
            return done(cpu, 0x800201b0u, error);
        if (matches(flag.pattern, bits, mode)) {
            if (output && !bus.write32(output, flag.pattern)) { error = "Cannot write PSP event flag output."; return Result::Failed; }
            flag.pattern = cleared(flag.pattern, bits, mode);
            return done(cpu, 0, error);
        }
        if (poll) {
            if (output && !bus.write32(output, flag.pattern)) { error = "Cannot write PSP event flag output."; return Result::Failed; }
            return done(cpu, 0x800201afu, error);
        }
        if (timeout && !timeoutUs) {
            if (output) bus.write32(output, flag.pattern);
            bus.write32(timeout, 0);
            return done(cpu, 0x800201a8u, error);
        }
        const auto thread = kernel.currentThreadId;
        for (const auto& waiter : flag.waiters)
            if (waiter.thread == thread) { error = "PSP thread already waits on this event flag."; return Result::Failed; }
        const std::uint64_t duration = std::uint64_t(timeoutUs) * 222u;
        if (timeout && duration > std::numeric_limits<std::uint64_t>::max() - kernel.virtualCycles) {
            error = "PSP event flag deadline overflow."; return Result::Failed;
        }
        const std::uint64_t deadline = timeout ? kernel.virtualCycles + duration : 0;
        flag.waiters.push_back({thread, bits, mode, output, timeout, deadline, timeout != 0});
        if (!kernel.blockCurrent(cpu, timeout != 0, deadline)) {
            flag.waiters.pop_back(); error = kernel.error; return Result::Failed;
        }
        error.clear(); return Result::Completed;
    }
    Result set(StorylandPspCpu& cpu, StorylandPspBus& bus,
               StorylandPspExperimentalKernel& kernel, std::string& error) {
        auto it = flags_.find(cpu.gpr[4]);
        if (it == flags_.end()) return done(cpu, 0x8002019au, error);
        auto& flag = it->second;
        std::uint32_t pattern = flag.pattern | cpu.gpr[5];
        std::vector<Wake> wakes;
        for (const auto& waiter : flag.waiters) {
            if (!matches(pattern, waiter.bits, waiter.mode)) continue;
            if (!kernel.canWakeThread(waiter.thread) || !validOutput(bus, waiter.output) ||
                (waiter.timed && !validOutput(bus, waiter.timeout))) {
                error = "A PSP event flag waiter or its output is invalid."; return Result::Failed;
            }
            wakes.push_back({waiter.thread, waiter.output, pattern, waiter.timeout,
                             waiter.timed ? remaining(waiter, kernel.virtualCycles) : 0});
            pattern = cleared(pattern, waiter.bits, waiter.mode);
        }
        for (const auto& wake : wakes) {
            if (wake.output && !bus.write32(wake.output, wake.pattern)) {
                error = "Cannot write PSP event flag waiter output."; return Result::Failed;
            }
            if (wake.timeout) bus.write32(wake.timeout, wake.remaining);
            if (!kernel.wakeThread(wake.thread, 0)) { error = "Cannot wake a PSP event flag waiter."; return Result::Failed; }
            for (auto waiter = flag.waiters.begin(); waiter != flag.waiters.end(); ++waiter) {
                if (waiter->thread == wake.thread) { flag.waiters.erase(waiter); break; }
            }
        }
        flag.pattern = pattern;
        return done(cpu, 0, error);
    }
    Result clear(StorylandPspCpu& cpu, std::string& error) {
        auto it = flags_.find(cpu.gpr[4]);
        if (it == flags_.end()) return done(cpu, 0x8002019au, error);
        it->second.pattern &= cpu.gpr[5];
        return done(cpu, 0, error);
    }
    Result remove(StorylandPspCpu& cpu, StorylandPspBus& bus,
                  StorylandPspExperimentalKernel& kernel, std::string& error, bool cancel) {
        auto it = flags_.find(cpu.gpr[4]);
        if (it == flags_.end()) return done(cpu, 0x8002019au, error);
        const auto countOutput = cancel ? cpu.gpr[6] : 0u;
        if (!validOutput(bus, countOutput)) { error = "Invalid PSP event flag cancel output."; return Result::Failed; }
        for (const auto& waiter : it->second.waiters)
            if (!kernel.canWakeThread(waiter.thread) || (waiter.timed && !validOutput(bus, waiter.timeout))) {
                error = "A PSP event flag waiter is invalid."; return Result::Failed;
            }
        const auto count = static_cast<std::uint32_t>(it->second.waiters.size());
        for (const auto& waiter : it->second.waiters) {
            if (waiter.timed) bus.write32(waiter.timeout, remaining(waiter, kernel.virtualCycles));
            if (!kernel.wakeThread(waiter.thread, cancel ? 0x800201a9u : 0x800201b5u)) {
                error = "Cannot wake a PSP event flag waiter."; return Result::Failed;
            }
        }
        if (countOutput) bus.write32(countOutput, count);
        if (cancel) { it->second.waiters.clear(); it->second.pattern = cpu.gpr[5]; }
        else flags_.erase(it);
        return done(cpu, 0, error);
    }
    std::map<std::uint32_t, Flag> flags_;
    std::uint32_t nextId_ = 0x60000000u;
};
