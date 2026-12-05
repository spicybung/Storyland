#pragma once

#include "storyland_psp_thread.h"

#include <cstdint>
#include <deque>
#include <map>
#include <limits>
#include <string>

// Cooperative FIFO semaphores. Timing uses the scheduler's approximate
// virtual clock; priority wait queues and preemptive dispatch are unsupported.
class StorylandPspSemaphores {
public:
    enum class Result { Unhandled, Completed, Failed };
    static constexpr std::uint32_t IllegalCount = 0x800201bdu;
    static constexpr std::uint32_t SemaZero = 0x800201adu;
    static constexpr std::uint32_t SemaOverflow = 0x800201aeu;
    static constexpr std::uint32_t WaitDeleted = 0x800201b5u;

    void reset() { semaphores_.clear(); nextId_ = 0x30000000u; }

    bool canWaitImmediately(const StorylandPspImport& imported, const StorylandPspCpu& cpu,
                            const StorylandPspBus& bus) const {
        if (imported.library != "ThreadManForUser" || imported.nid != 0x4e3a1105u) return false;
        const auto semaphore = semaphores_.find(cpu.gpr[4]);
        if (semaphore == semaphores_.end() || !semaphore->second.waiters.empty()) return false;
        const auto amount = cpu.gpr[5];
        return amount && amount <= semaphore->second.maximum &&
               amount <= semaphore->second.count && validTimeout(bus, cpu.gpr[6]);
    }

    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
                StorylandPspBus& bus, StorylandPspExperimentalKernel& kernel,
                std::string& error, bool callbackPending = false) {
        if (imported.library != "ThreadManForUser") return Result::Unhandled;
        if (!expire(bus, kernel, error)) return Result::Failed;
        switch (imported.nid) {
        case 0xd6da4ba1u: return create(cpu, bus, error);
        case 0x28b6489cu: return remove(cpu, bus, kernel, error);
        case 0x3f53e640u: return signal(cpu, bus, kernel, error);
        case 0x4e3a1105u: return wait(cpu, bus, kernel, error, false, false, false);
        case 0x58b1f937u: return wait(cpu, bus, kernel, error, true, false, false);
        case 0x6d212bacu: return wait(cpu, bus, kernel, error, false, true, callbackPending);
        default: return Result::Unhandled;
        }
    }

    bool expire(StorylandPspBus& bus, StorylandPspExperimentalKernel& kernel, std::string& error) {
        const auto expired = kernel.expiredBlockedDeadlines();
        for (const auto id : expired) for (const auto& entry : semaphores_)
            for (const auto& waiter : entry.second.waiters) if (waiter.thread == id && waiter.timeout) {
                if (!kernel.canWakeThread(id) || !validTimeout(bus, waiter.timeout)) {
                    error = "An expired PSP semaphore wait is invalid."; return false;
                }
            }
        for (const auto id : expired) for (auto& entry : semaphores_) {
            for (auto waiter = entry.second.waiters.begin(); waiter != entry.second.waiters.end(); ++waiter) {
                if (waiter->thread != id || !waiter->timeout) continue;
                if (!bus.write32(waiter->timeout, 0) || !kernel.wakeThread(id, 0x800201a8u)) {
                    error = "Cannot complete an expired PSP semaphore wait."; return false;
                }
                entry.second.waiters.erase(waiter);
                break;
            }
        }
        // Removing an expired head waiter can make a later FIFO waiter eligible
        // for tokens already present; do not wait for an unrelated signal.
        for (auto& entry : semaphores_) {
            auto& semaphore = entry.second;
            while (!semaphore.waiters.empty() && semaphore.waiters.front().count <= semaphore.count) {
                const auto waiter = semaphore.waiters.front();
                if (!kernel.canWakeThread(waiter.thread) || !validTimeout(bus, waiter.timeout)) {
                    error = "A PSP semaphore waiter is invalid after timeout."; return false;
                }
                if (waiter.timeout && !bus.write32(waiter.timeout, remaining(waiter, kernel.virtualCycles))) {
                    error = "Cannot update PSP semaphore timeout."; return false;
                }
                if (!kernel.wakeThread(waiter.thread, 0)) {
                    error = "Cannot wake a PSP semaphore waiter after timeout."; return false;
                }
                semaphore.count -= waiter.count;
                semaphore.waiters.pop_front();
            }
        }
        error.clear(); return true;
    }

private:
    struct Waiter { std::uint32_t thread, count, timeout; std::uint64_t deadline; };
    struct Semaphore {
        std::string name;
        std::uint32_t count = 0, maximum = 0;
        std::deque<Waiter> waiters;
    };

    static Result complete(StorylandPspCpu& cpu, std::uint32_t value, std::string& error) {
        cpu.returnFromHostFunction(value);
        error.clear();
        return Result::Completed;
    }
    static bool validTimeout(const StorylandPspBus& bus, std::uint32_t address) {
        return !address || (!(address & 3u) && bus.canAccessRamRange(address, 4));
    }
    static std::uint32_t remaining(const Waiter& waiter, std::uint64_t now) {
        return waiter.deadline > now ? std::uint32_t((waiter.deadline - now) / 222u) : 0u;
    }

    Result create(StorylandPspCpu& cpu, const StorylandPspBus& bus, std::string& error) {
        const auto options = cpu.gpr[8];
        if (cpu.gpr[5] != 0 || options != 0 || semaphores_.size() >= 1024 || nextId_ >= 0x40000000u) {
            error = "Unsupported PSP semaphore attributes, options or allocation limit."; return Result::Failed;
        }
        if (cpu.gpr[7] == 0 || cpu.gpr[7] > 0x7fffffffu || cpu.gpr[6] > cpu.gpr[7])
            return complete(cpu, IllegalCount, error);
        std::string name;
        bool terminated = false;
        for (std::uint32_t i = 0; i < 32; ++i) {
            if (cpu.gpr[4] > 0xffffffffu - i) break;
            std::uint8_t ch = 0;
            if (!bus.read8(cpu.gpr[4] + i, ch)) break;
            if (!ch) { terminated = true; break; }
            name.push_back(char(ch));
        }
        if (!terminated) { error = "Cannot read PSP semaphore name."; return Result::Failed; }
        Semaphore semaphore;
        semaphore.name = std::move(name);
        semaphore.count = cpu.gpr[6];
        semaphore.maximum = cpu.gpr[7];
        const auto id = nextId_++;
        semaphores_.emplace(id, std::move(semaphore));
        return complete(cpu, id, error);
    }

    Result wait(StorylandPspCpu& cpu, StorylandPspBus& bus, StorylandPspExperimentalKernel& kernel,
                std::string& error, bool poll, bool callbackAware, bool callbackPending) {
        auto semaphore = semaphores_.find(cpu.gpr[4]);
        if (semaphore == semaphores_.end()) { error = "Invalid PSP semaphore ID."; return Result::Failed; }
        const auto amount = cpu.gpr[5];
        if (!amount || amount > semaphore->second.maximum) return complete(cpu, IllegalCount, error);
        const auto timeout = poll ? 0u : cpu.gpr[6];
        std::uint32_t timeoutUs = 0;
        if (timeout && (!validTimeout(bus, timeout) || !bus.read32(timeout, timeoutUs))) {
            error = "Invalid PSP semaphore timeout pointer."; return Result::Failed;
        }
        if (semaphore->second.count >= amount) {
            if (callbackAware && callbackPending) {
                error = "A pending callback on an immediately available PSP semaphore is not implemented.";
                return Result::Failed;
            }
            semaphore->second.count -= amount;
            return complete(cpu, 0, error);
        }
        if (poll) return complete(cpu, SemaZero, error);
        if (timeout && !timeoutUs) return complete(cpu, 0x800201a8u, error);
        const auto thread = kernel.currentThreadId;
        for (const auto& waiting : semaphore->second.waiters) {
            if (waiting.thread == thread) { error = "PSP thread already waits on this semaphore."; return Result::Failed; }
        }
        const auto duration = std::uint64_t(timeoutUs) * 222u;
        if (timeout && duration > std::numeric_limits<std::uint64_t>::max() - kernel.virtualCycles) {
            error = "PSP semaphore deadline overflow."; return Result::Failed;
        }
        const auto deadline = timeout ? kernel.virtualCycles + duration : 0;
        semaphore->second.waiters.push_back({thread, amount, timeout, deadline});
        if (!kernel.blockCurrent(cpu, timeout != 0, deadline, callbackAware, callbackPending)) {
            semaphore->second.waiters.pop_back();
            error = kernel.error;
            return Result::Failed;
        }
        error.clear();
        return Result::Completed;
    }

    Result signal(StorylandPspCpu& cpu, StorylandPspBus& bus, StorylandPspExperimentalKernel& kernel,
                  std::string& error) {
        auto semaphore = semaphores_.find(cpu.gpr[4]);
        if (semaphore == semaphores_.end()) { error = "Invalid PSP semaphore ID."; return Result::Failed; }
        const auto amount = cpu.gpr[5];
        if (!amount || amount > 0x7fffffffu) return complete(cpu, IllegalCount, error);
        std::uint64_t available = std::uint64_t(semaphore->second.count) + amount;
        std::size_t release = 0;
        for (const auto& waiting : semaphore->second.waiters) {
            if (waiting.count > available) break;
            if (!kernel.canWakeThread(waiting.thread) || !validTimeout(bus, waiting.timeout)) {
                error = "A PSP semaphore waiter is no longer blocked."; return Result::Failed;
            }
            available -= waiting.count;
            ++release;
        }
        if (available > semaphore->second.maximum) return complete(cpu, SemaOverflow, error);
        for (std::size_t i = 0; i < release; ++i) {
            const auto waiting = semaphore->second.waiters.front();
            if (waiting.timeout && !bus.write32(waiting.timeout, remaining(waiting, kernel.virtualCycles))) {
                error = "Cannot update PSP semaphore timeout."; return Result::Failed;
            }
            if (!kernel.wakeThread(waiting.thread, 0)) {
                error = "Cannot wake a PSP semaphore waiter."; return Result::Failed;
            }
            semaphore->second.waiters.pop_front();
        }
        semaphore->second.count = static_cast<std::uint32_t>(available);
        return complete(cpu, 0, error);
    }

    Result remove(StorylandPspCpu& cpu, StorylandPspBus& bus, StorylandPspExperimentalKernel& kernel,
                  std::string& error) {
        auto semaphore = semaphores_.find(cpu.gpr[4]);
        if (semaphore == semaphores_.end()) { error = "Invalid PSP semaphore ID."; return Result::Failed; }
        for (const auto& waiting : semaphore->second.waiters) {
            if (!kernel.canWakeThread(waiting.thread) || !validTimeout(bus, waiting.timeout)) {
                error = "A PSP semaphore waiter is no longer blocked."; return Result::Failed;
            }
        }
        for (const auto& waiting : semaphore->second.waiters) {
            if (waiting.timeout && !bus.write32(waiting.timeout, remaining(waiting, kernel.virtualCycles))) {
                error = "Cannot update PSP semaphore timeout."; return Result::Failed;
            }
            if (!kernel.wakeThread(waiting.thread, WaitDeleted)) {
                error = "Cannot wake a PSP semaphore waiter."; return Result::Failed;
            }
        }
        semaphores_.erase(semaphore);
        return complete(cpu, 0, error);
    }

    std::map<std::uint32_t, Semaphore> semaphores_;
    std::uint32_t nextId_ = 0x30000000u;
};
