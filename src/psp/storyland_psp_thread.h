#pragma once

#include "src/psp/storyland_psp_cpu.h"
#include "src/psp/storyland_psp_elf.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

constexpr std::uint32_t storylandPspThreadReturnAddress = 0x01000000u;
constexpr std::uint32_t storylandPspThreadLocalSize = 256u;
constexpr std::uint32_t storylandPspThreadStackMargin = 64u;
constexpr std::uint32_t storylandPspUserPartitionBase = 0x08800000u;

// Reserve the experimental root thread stack without overlapping the image.
inline bool storylandPspPrepareExperimentalThread(const StorylandPspElfImage& image,
    StorylandPspCpu& cpu, StorylandPspBus& bus, std::string& error) {
    constexpr std::uint32_t stackSize = 64u * 1024u;
    constexpr std::uint32_t ramEnd = StorylandPspBus::RamBase + StorylandPspBus::RamSize;
    for (std::uint32_t top = ramEnd - 4096u; top >= storylandPspUserPartitionBase + stackSize; top -= 4096u) {
        const std::uint32_t bottom = top - stackSize;
        bool occupied = false;
        for (const auto& segment : image.segments) {
            const std::uint32_t start = segment.address & 0x1fffffffu;
            const std::uint64_t end = std::uint64_t(start) + segment.memorySize;
            if (bottom < end && start < top) { occupied = true; break; }
        }
        if (occupied) continue;
        const auto threadLocal = top - storylandPspThreadLocalSize;
        const std::array<std::uint8_t, storylandPspThreadLocalSize> zero{};
        if (!bus.loadBytes(threadLocal, zero.data(), zero.size())) {
            error = "Cannot initialize the PSP root thread storage.";
            return false;
        }
        cpu.reset(image.entryPoint);
        cpu.gpr[28] = image.initialGp;
        cpu.gpr[26] = threadLocal;
        cpu.gpr[29] = threadLocal - storylandPspThreadStackMargin;
        cpu.gpr[31] = storylandPspThreadReturnAddress;
        error.clear();
        return true;
    }
    error = "No room for an experimental PSP thread stack.";
    return false;
}

inline const StorylandPspImport* storylandPspFindImport(const StorylandPspElfImage& image,
    std::uint32_t address) {
    for (const auto& imported : image.imports)
        if (imported.address == address) return &imported;
    return nullptr;
}

// Cooperative thread support for the experimental interpreter. Delay timing
// estimates one cycle per instruction at 222 MHz; priorities, preemption,
// callbacks and other wait queues are not implemented.
struct StorylandPspExperimentalKernel {
    static constexpr std::uint32_t ThreadReturnAddress = storylandPspThreadReturnAddress;
    static constexpr std::uint32_t TimedWaitIdleAddress = 0x01000030u;
    struct Thread {
        std::uint32_t id = 0;
        std::string name;
        std::uint32_t entry = 0, priority = 0, attributes = 0, initialGp = 0;
        std::uint32_t exitStatus = 0;
        std::uint32_t wakeupCount = 0;
        std::uint32_t stackBottom = 0, stackTop = 0;
        bool started = false, finished = false, deleted = false;
        bool delayed = false, blocked = false, sleeping = false;
        bool callbackWait = false, callbackReady = false, callbackRunning = false;
        bool callbackObjectWait = false;
        std::uint64_t wakeCycle = 0;
        StorylandPspCpu context;
    };

    std::uint32_t compiledSdkVersion = 0;
    std::uint32_t compilerVersion = 0;
    std::uint32_t rootStackBottom = 0, rootStackTop = 0;
    std::uint32_t rootThreadId = 1;
    std::uint32_t rootPriority = 32;
    std::uint32_t rootAttributes = 0;
    std::uint32_t rootWakeupCount = 0;
    std::uint32_t rootExitStatus = 0;
    std::uint32_t nextThreadId = 2;
    std::uint32_t currentThreadId = 1;
    std::uint64_t virtualCycles = 0;
    // PSP interrupt state belongs to the emulated CPU, not a guest thread.
    // Hardware interrupt sources and preemption are not implemented yet.
    bool interruptsEnabled = true;
    StorylandPspCpu rootContext;
    bool rootContextAvailable = false, rootFinished = false, rootDelayed = false, rootBlocked = false, rootSleeping = false;
    bool rootCallbackWait = false, rootCallbackReady = false, rootCallbackRunning = false;
    bool rootCallbackObjectWait = false;
    std::uint64_t rootWakeCycle = 0;
    std::vector<Thread> threads;
    struct ThreadEndWaiter {
        std::uint32_t thread, target, timeout;
        std::uint64_t deadline;
    };
    std::vector<ThreadEndWaiter> threadEndWaiters;
    std::string error;

    void initialize(const StorylandPspCpu& cpu) {
        rootStackTop = cpu.gpr[26] + storylandPspThreadLocalSize;
        rootStackBottom = rootStackTop - 64u * 1024u;
    }

    void instructionCompleted() {
        if (virtualCycles != std::numeric_limits<std::uint64_t>::max()) ++virtualCycles;
    }

    bool call(const StorylandPspImport& imported, StorylandPspCpu& cpu) {
        if (imported.library != "SysMemUserForUser") return false;
        if (imported.nid == 0x7591c7dbu) {
            compiledSdkVersion = cpu.gpr[4];
            cpu.returnFromHostFunction(0);
            return true;
        }
        if (imported.nid == 0xfc114573u) {
            cpu.returnFromHostFunction(compiledSdkVersion);
            return true;
        }
        if (imported.nid == 0xf77d77cbu) {
            compilerVersion = cpu.gpr[4];
            cpu.returnFromHostFunction(0);
            return true;
        }
        return false;
    }

    bool call(const StorylandPspImport& imported, StorylandPspCpu& cpu,
              StorylandPspBus& bus, const StorylandPspElfImage& image) {
        error.clear();
        if (call(imported, cpu)) return true;
        if ((imported.library == "ThreadManForUser" || imported.library == "Kernel_Library") &&
            imported.nid == 0xd13bde95u) {
            std::uint32_t stackBottom = 0;
            if (currentThreadId == rootThreadId && !rootFinished) stackBottom = rootStackBottom;
            else for (const auto& thread : threads) {
                if (thread.id == currentThreadId && thread.started && !thread.finished && !thread.deleted) {
                    stackBottom = thread.stackBottom;
                    break;
                }
            }
            if (!stackBottom) {
                error = "Cannot determine the current PSP thread stack.";
                return false;
            }
            const std::uint32_t stackPointer = cpu.gpr[29] & 0x1fffffffu;
            cpu.returnFromHostFunction(stackPointer > stackBottom ? stackPointer - stackBottom : 0);
            return true;
        }
        if (imported.library != "ThreadManForUser") return false;
        if (imported.nid == 0x64d4540eu || imported.nid == 0x8218b4ddu) {
            // No profiler register blocks are modeled. Both SDK calls specify
            // a null pointer when the profiler registers are unavailable.
            cpu.returnFromHostFunction(0);
            return true;
        }
        if (imported.nid == 0xdb738f35u || imported.nid == 0x369ed59du || imported.nid == 0x82bc5777u)
            return getSystemTime(imported.nid, cpu, bus);
        if (imported.nid == 0xba6b92e2u || imported.nid == 0xe1619d7cu ||
            imported.nid == 0x110dec9au || imported.nid == 0xc8cd158cu)
            return convertSystemTime(imported.nid, cpu, bus);
        if (imported.nid == 0xea748e31u) return changeCurrentThreadAttributes(cpu);
        if (imported.nid == 0x71bc9871u) return changeThreadPriority(cpu);
        if (imported.nid == 0xd59ead2fu) return wakeupThread(cpu);
        if (imported.nid == 0xfccfad26u) return cancelWakeupThread(cpu);
        if (imported.nid == 0x9ace131eu) return sleepThread(cpu, false, false);
        if (imported.nid == 0x446d8de6u) return createThread(cpu, bus, image);
        if (imported.nid == 0xf475845du) return startThread(cpu, bus, image);
        if (imported.nid == 0x9944f31fu || imported.nid == 0x75156e8fu) {
            const auto id = cpu.gpr[4];
            bool exists = false;
            for (const auto& thread : threads) {
                if (thread.id != id) continue;
                exists = true;
                if (thread.deleted) {
                    cpu.returnFromHostFunction(0x80020198u);
                    return true;
                }
                break;
            }
            // Issued thread IDs are never reused; an absent issued ID was
            // deleted and its scheduler storage subsequently reclaimed.
            if (!exists && id != currentThreadId && id >= 2 && (!nextThreadId || id < nextThreadId)) {
                cpu.returnFromHostFunction(0x80020198u);
                return true;
            }
            error = "Suspending or resuming this PSP thread is not implemented.";
            return false;
        }
        if (imported.nid == 0xaa73c935u) return finishThread(cpu, bus, false, cpu.gpr[4]);
        if (imported.nid == 0x809ce29bu) return finishThread(cpu, bus, true, cpu.gpr[4]);
        if (imported.nid == 0x383f7bccu) {
            for (auto& thread : threads) if (thread.id == cpu.gpr[4] && !thread.deleted) {
                if (thread.started && !thread.finished) {
                    error = "Terminating an active PSP thread is not implemented."; return false;
                }
                thread.deleted = true;
                cpu.returnFromHostFunction(0);
                return true;
            }
            if (cpu.gpr[4] >= 2 && (!nextThreadId || cpu.gpr[4] < nextThreadId)) {
                cpu.returnFromHostFunction(0x80020198u); return true;
            }
            error = "Terminating this PSP thread is not implemented."; return false;
        }
        if (imported.nid == 0xceadeb47u) return delayThread(cpu);
        if (imported.nid == 0x278c0df5u) return waitThreadEnd(cpu, bus);
        if (imported.nid == 0x293b45b8u) {
            cpu.returnFromHostFunction(currentThreadId);
            return true;
        }
        return false;
    }

    bool changeThreadPriority(StorylandPspCpu& cpu) {
        std::uint32_t* currentPriority = nullptr;
        if (currentThreadId == rootThreadId && !rootFinished) currentPriority = &rootPriority;
        else for (auto& thread : threads) {
            if (thread.id == currentThreadId && thread.started && !thread.finished && !thread.deleted) {
                currentPriority = &thread.priority;
                break;
            }
        }
        if (!currentPriority) {error = "Cannot determine the current PSP thread priority.";return false;}
        const auto requested = cpu.gpr[5] ? cpu.gpr[5] : *currentPriority;
        if (requested < 8 || requested > 119) {
            cpu.returnFromHostFunction(0x80020193u);
            return true;
        }
        const auto target = cpu.gpr[4] ? cpu.gpr[4] : currentThreadId;
        std::uint32_t* targetPriority = nullptr;
        if (target == rootThreadId && !rootFinished) targetPriority = &rootPriority;
        else for (auto& thread : threads) {
            if (thread.id == target && thread.started && !thread.finished && !thread.deleted) {
                targetPriority = &thread.priority;
                break;
            }
        }
        if (!targetPriority) {error = "Changing priority of an unavailable PSP thread is not implemented.";return false;}
        *targetPriority = requested;
        cpu.returnFromHostFunction(0);
        // Priority is applied at the next cooperative scheduling point.
        return true;
    }

    bool changeCurrentThreadAttributes(StorylandPspCpu& cpu) {
        constexpr std::uint32_t vfpuAttribute = 0x00004000u;
        // This is the documented PSP SDK form. Clearing flags and modifying
        // unrelated attributes stop until their behavior is verified.
        if (cpu.gpr[4] != 0 || cpu.gpr[5] != vfpuAttribute) {
            error = "Unsupported PSP current-thread attribute change.";
            return false;
        }
        if (currentThreadId == rootThreadId && !rootFinished) {
            rootAttributes |= vfpuAttribute;
        } else {
            bool found = false;
            for (auto& thread : threads) {
                if (thread.id == currentThreadId && thread.started && !thread.finished && !thread.deleted) {
                    thread.attributes |= vfpuAttribute;
                    found = true;
                    break;
                }
            }
            if (!found) {
                error = "The PSP current thread is not available.";
                return false;
            }
        }
        // Thread scheduling snapshots the complete CPU, including VFPU scalar
        // registers, for every thread. Hardware lazy-save timing is not modeled.
        cpu.returnFromHostFunction(0);
        return true;
    }

    bool wakeupThread(StorylandPspCpu& cpu) {
        const auto id = cpu.gpr[4];
        if (id == rootThreadId && !rootFinished) {
            if (rootSleeping && rootBlocked) {
                rootSleeping = false;
                rootBlocked = false;
                rootCallbackReady = false;
                rootContext.gpr[2] = 0;
            } else {
                if (rootWakeupCount == 0x7fffffffu) { error = "PSP wakeup counter overflow is not modeled."; return false; }
                ++rootWakeupCount;
            }
        } else {
            Thread* target = nullptr;
            for (auto& thread : threads) if (thread.id == id) target = &thread;
            if (!target || !target->started || target->finished || target->deleted) {
                error = "Cannot wake an unavailable PSP thread."; return false;
            }
            if (target->sleeping && target->blocked) {
                target->sleeping = false;
                target->blocked = false;
                target->callbackReady = false;
                target->context.gpr[2] = 0;
            } else {
                if (target->wakeupCount == 0x7fffffffu) { error = "PSP wakeup counter overflow is not modeled."; return false; }
                ++target->wakeupCount;
            }
        }
        cpu.returnFromHostFunction(0);
        return true;
    }

    bool cancelWakeupThread(StorylandPspCpu& cpu) {
        const auto id = cpu.gpr[4] ? cpu.gpr[4] : currentThreadId;
        std::uint32_t count = 0;
        if (id == rootThreadId && !rootFinished) {
            count = rootWakeupCount;
            rootWakeupCount = 0;
        } else {
            Thread* target = nullptr;
            for (auto& thread : threads) if (thread.id == id) target = &thread;
            if (!target || !target->started || target->finished || target->deleted) {
                error = "Cannot cancel wakeups for an unavailable PSP thread."; return false;
            }
            count = target->wakeupCount;
            target->wakeupCount = 0;
        }
        cpu.returnFromHostFunction(count);
        return true;
    }

    bool sleepThread(StorylandPspCpu& cpu, bool callbackAware, bool alreadyPending) {
        if (!interruptsEnabled) { error = "PSP sleep with suspended interrupts is not implemented."; return false; }
        Thread* current = nullptr;
        if (currentThreadId != rootThreadId) {
            for (auto& thread : threads) if (thread.id == currentThreadId) current = &thread;
            if (!current || !current->started || current->finished || current->deleted) {
                error = "Cannot sleep an unavailable PSP thread."; return false;
            }
        } else if (rootFinished) { error = "Cannot sleep a finished PSP root thread."; return false; }
        auto& count = current ? current->wakeupCount : rootWakeupCount;
        if (count) {
            if (callbackAware && alreadyPending) {
                error = "PSP sleep callback processing with a queued wakeup is not implemented."; return false;
            }
            --count;
            cpu.returnFromHostFunction(0);
            return true;
        }
        cpu.returnFromHostFunction(0);
        if (current) {
            current->context = cpu;
            current->blocked = current->sleeping = true;
            current->delayed = false;
            current->wakeCycle = 0;
            current->callbackWait = callbackAware;
            current->callbackReady = callbackAware && alreadyPending;
            current->callbackRunning = false;
            current->callbackObjectWait = false;
        } else {
            rootContext = cpu;
            rootContextAvailable = true;
            rootBlocked = rootSleeping = true;
            rootDelayed = false;
            rootWakeCycle = 0;
            rootCallbackWait = callbackAware;
            rootCallbackReady = callbackAware && alreadyPending;
            rootCallbackRunning = false;
            rootCallbackObjectWait = false;
        }
        return schedule(cpu);
    }

    bool getSystemTime(std::uint32_t nid, StorylandPspCpu& cpu, StorylandPspBus& bus) {
        // The scheduler estimates one CPU cycle per interpreted instruction
        // at 222 MHz and can advance to wake deadlines. This is a consistent
        // virtual clock, not hardware-accurate elapsed time.
        const std::uint64_t microseconds = virtualCycles / 222u;
        const auto low = std::uint32_t(microseconds);
        const auto high = std::uint32_t(microseconds >> 32u);
        if (nid == 0xdb738f35u) {
            const auto address = cpu.gpr[4];
            if ((address & 3u) || !bus.canAccessRamRange(address, 8) ||
                !bus.write32(address, low) || !bus.write32(address + 4u, high)) {
                error = "Invalid PSP system time output pointer.";
                return false;
            }
            cpu.returnFromHostFunction(0);
        } else {
            cpu.returnFromHostFunction(low);
            if (nid == 0x82bc5777u) cpu.gpr[3] = high;
        }
        return true;
    }

    bool convertSystemTime(std::uint32_t nid, StorylandPspCpu& cpu, StorylandPspBus& bus) {
        const auto validWord = [&bus](std::uint32_t address) {
            return !(address & 3u) && bus.canAccessRamRange(address, 4);
        };
        if (nid == 0xc8cd158cu) {
            const auto microseconds = cpu.gpr[4];
            cpu.returnFromHostFunction(microseconds);
            cpu.gpr[3] = 0;
            return true;
        }
        if (nid == 0x110dec9au) {
            const auto value = cpu.gpr[4], address = cpu.gpr[5];
            if ((address & 3u) || !bus.canAccessRamRange(address, 8) ||
                !bus.write32(address, value) || !bus.write32(address + 4u, 0)) {
                error = "Invalid PSP system clock output pointer."; return false;
            }
            cpu.returnFromHostFunction(0);
            return true;
        }
        std::uint32_t low = 0, high = 0, secondsAddress = 0, microsecondsAddress = 0;
        if (nid == 0xba6b92e2u) {
            const auto address = cpu.gpr[4];
            if ((address & 3u) || !bus.canAccessRamRange(address, 8) ||
                !bus.read32(address, low) || !bus.read32(address + 4u, high)) {
                error = "Invalid PSP system clock input pointer."; return false;
            }
            secondsAddress = cpu.gpr[5];
            microsecondsAddress = cpu.gpr[6];
        } else {
            low = cpu.gpr[4]; high = cpu.gpr[5];
            secondsAddress = cpu.gpr[6];
            microsecondsAddress = cpu.gpr[7];
        }
        if ((high & 0x80000000u) || !microsecondsAddress || !validWord(microsecondsAddress) ||
            (secondsAddress && !validWord(secondsAddress))) {
            error = "Unsupported PSP system clock value or output pointer."; return false;
        }
        const std::uint64_t clock = (std::uint64_t(high) << 32u) | low;
        const auto seconds = std::uint32_t(clock / 1000000u);
        const auto microseconds = secondsAddress ? std::uint32_t(clock % 1000000u) : low;
        if ((secondsAddress && !bus.write32(secondsAddress, seconds)) ||
            !bus.write32(microsecondsAddress, microseconds)) {
            error = "Cannot write PSP system clock conversion."; return false;
        }
        cpu.returnFromHostFunction(0);
        return true;
    }

    bool threadReturned(StorylandPspCpu& cpu, StorylandPspBus& bus) {
        if (cpu.pc != ThreadReturnAddress) return false;
        return finishThread(cpu, bus, false, cpu.gpr[2]);
    }

    bool createThread(StorylandPspCpu& cpu, StorylandPspBus& bus,
                      const StorylandPspElfImage& image) {
        // PSP EABI passes arguments five and six in $t0 and $t1.
        const std::uint32_t attributes = cpu.gpr[8];
        const std::uint32_t options = cpu.gpr[9];
        if (!rootStackTop) {
            error = "The PSP root thread has not been initialized.";
            return false;
        }
        constexpr std::uint32_t supportedAttributes = 0x80004000u; // USER and VFPU.
        if (options || (attributes & ~supportedAttributes) || cpu.gpr[6] < 8 || cpu.gpr[6] > 119 ||
            cpu.gpr[7] < 512 || cpu.gpr[7] > StorylandPspBus::RamSize ||
            (cpu.gpr[5] & 3u) || !bus.canAccessRamRange(cpu.gpr[5], 4)) {
            error = "Unsupported or invalid PSP thread creation arguments.";
            return false;
        }
        std::string name;
        bool terminated = false;
        for (std::uint32_t i = 0; i < 32; ++i) {
            std::uint8_t ch = 0;
            if (cpu.gpr[4] > 0xffffffffu - i || !bus.read8(cpu.gpr[4] + i, ch)) break;
            if (!ch) { terminated = true; break; }
            name.push_back(char(ch));
        }
        if (!terminated) { error = "Cannot read the PSP thread name."; return false; }
        if (threads.size() >= 1024) {
            threads.erase(std::remove_if(threads.begin(),threads.end(),
                [](const Thread& thread) { return thread.deleted; }),threads.end());
            if (threads.size() >= 1024) {
                error = "Too many PSP threads are allocated.";
                return false;
            }
        }
        const std::uint32_t size = (cpu.gpr[7] + 255u) & ~255u;
        constexpr std::uint32_t ramEnd = StorylandPspBus::RamBase + StorylandPspBus::RamSize;
        std::uint32_t chosen = 0;
        for (std::uint32_t top = ramEnd - 4096u; top >= storylandPspUserPartitionBase + size; top -= 4096u) {
            const auto bottom = top - size;
            bool occupied = bottom < rootStackTop && rootStackBottom < top;
            for (const auto& segment : image.segments) {
                const std::uint32_t start = segment.address & 0x1fffffffu;
                if (bottom < std::uint64_t(start) + segment.memorySize && start < top) occupied = true;
            }
            for (const auto& thread : threads) {
                if (!thread.deleted && bottom < thread.stackTop && thread.stackBottom < top) occupied = true;
            }
            if (!occupied && bus.canAccessRamRange(bottom, size)) { chosen = top; break; }
        }
        if (!chosen || !nextThreadId) { error = "No space for a PSP thread stack."; return false; }
        Thread thread;
        thread.id = nextThreadId++;
        thread.name = name;
        thread.entry = cpu.gpr[5];
        // JPCSP models the creator's live GP as inherited at creation.
        // This behavior has not yet been independently checked on hardware.
        thread.initialGp = cpu.gpr[28];
        thread.priority = cpu.gpr[6];
        thread.attributes = attributes;
        thread.stackTop = chosen;
        thread.stackBottom = chosen - size;
        threads.push_back(thread);
        cpu.returnFromHostFunction(thread.id);
        return true;
    }

    bool startThread(StorylandPspCpu& cpu, StorylandPspBus& bus,
                     const StorylandPspElfImage& image) {
        (void)image;
        Thread* thread = nullptr;
        for (auto& item : threads) if (item.id == cpu.gpr[4]) thread = &item;
        if (!thread || thread->started || thread->finished) {
            error = "Cannot start this PSP thread."; return false;
        }
        const auto length = cpu.gpr[5];
        const auto source = cpu.gpr[6];
        const auto capacity = thread->stackTop - thread->stackBottom;
        if (length > capacity - storylandPspThreadLocalSize - storylandPspThreadStackMargin ||
            (length && !bus.canAccessRamRange(source, length))) {
            error = "Invalid PSP thread startup arguments."; return false;
        }
        std::vector<std::uint8_t> arguments(length);
        for (std::uint32_t i = 0; i < length; ++i) {
            if (!bus.read8(source + i, arguments[i])) {
                error = "Cannot read PSP thread startup arguments."; return false;
            }
        }
        const auto threadLocal = thread->stackTop - storylandPspThreadLocalSize;
        const auto address = (threadLocal - length) & ~15u;
        if (address < thread->stackBottom + storylandPspThreadStackMargin) {
            error = "PSP thread startup arguments leave no stack space."; return false;
        }
        const std::array<std::uint8_t, storylandPspThreadLocalSize> zero{};
        if (!bus.loadBytes(threadLocal, zero.data(), zero.size())) {
            error = "Cannot initialize PSP thread storage."; return false;
        }
        if (length && !bus.loadBytes(address, arguments.data(), length)) {
            error = "Cannot write PSP thread startup arguments."; return false;
        }
        thread->context.reset(thread->entry);
        thread->context.gpr[4] = length;
        thread->context.gpr[5] = length ? address : 0;
        thread->context.gpr[26] = threadLocal;
        thread->context.gpr[28] = thread->initialGp;
        thread->context.gpr[29] = address - storylandPspThreadStackMargin;
        thread->context.gpr[31] = ThreadReturnAddress;
        thread->started = true;
        cpu.returnFromHostFunction(0);
        return true;
    }

    bool finishThread(StorylandPspCpu& cpu, StorylandPspBus& bus, bool deleteOnExit, std::uint32_t exitStatus) {
        if (!interruptsEnabled) {
            error = "PSP thread exit with suspended CPU interrupts is not implemented.";
            return false;
        }
        for (const auto& waiter : threadEndWaiters) {
            if (waiter.target != currentThreadId) continue;
            if (deleteOnExit) {
                error = "PSP thread-end waiters on exit-and-delete are not implemented.";
                return false;
            }
            if (!canWakeThread(waiter.thread) || (waiter.timeout &&
                ((waiter.timeout & 3u) || !bus.canAccessRamRange(waiter.timeout, 4)))) {
                error = "Invalid PSP thread-end waiter.";
                return false;
            }
        }
        for (auto waiter = threadEndWaiters.begin(); waiter != threadEndWaiters.end();) {
            if (waiter->target != currentThreadId) { ++waiter; continue; }
            if (waiter->timeout) {
                const auto left = waiter->deadline > virtualCycles ?
                    std::uint32_t((waiter->deadline - virtualCycles) / 222u) : 0u;
                bus.write32(waiter->timeout, left);
            }
            // Non-delete negative results were measured as ILLEGAL_ARGUMENT on
            // PSP-3001/6.61; other firmware and deletion remain unverified.
            const auto result = (exitStatus & 0x80000000u) ? 0x800200d2u : exitStatus;
            wakeThread(waiter->thread, result);
            waiter = threadEndWaiters.erase(waiter);
        }
        if (currentThreadId == rootThreadId) {
            rootFinished = true;
            rootContextAvailable = false;
            rootExitStatus = exitStatus;
        } else {
            for (auto& thread : threads) if (thread.id == currentThreadId) {
                thread.finished = true;
                thread.deleted = deleteOnExit;
                thread.exitStatus = exitStatus;
            }
        }
        return schedule(cpu);
    }

    bool waitThreadEnd(StorylandPspCpu& cpu, StorylandPspBus& bus) {
        const auto target = cpu.gpr[4], timeout = cpu.gpr[5];
        if (timeout && ((timeout & 3u) || !bus.canAccessRamRange(timeout, 4))) {
            error = "Invalid PSP thread-end timeout pointer."; return false;
        }
        if (target == currentThreadId || target == rootThreadId) {
            error = "Waiting for this PSP thread is not implemented yet."; return false;
        }
        const Thread* found = nullptr;
        for (const auto& thread : threads) if (thread.id == target) { found = &thread; break; }
        if (!found || found->deleted) {
            if ((found && found->deleted) || (target >= 2 && (!nextThreadId || target < nextThreadId))) {
                cpu.returnFromHostFunction(0x80020198u); return true;
            }
            error = "Waiting for an unknown PSP thread is not implemented yet."; return false;
        }
        if (!found->started) {
            error = "Waiting for an unstarted PSP thread is not implemented yet."; return false;
        }
        if (found->finished) {
            cpu.returnFromHostFunction((found->exitStatus & 0x80000000u) ? 0x800200d2u : found->exitStatus);
            return true;
        }
        std::uint32_t timeoutUs = 0;
        if (timeout && !bus.read32(timeout, timeoutUs)) { error = "Cannot read PSP thread-end timeout."; return false; }
        if (timeout && !timeoutUs) { cpu.returnFromHostFunction(0x800201a8u); return true; }
        const auto duration = std::uint64_t(timeoutUs) * 222u;
        if (timeout && duration > std::numeric_limits<std::uint64_t>::max() - virtualCycles) {
            error = "PSP thread-end deadline overflow."; return false;
        }
        const auto deadline = timeout ? virtualCycles + duration : 0;
        threadEndWaiters.push_back({currentThreadId, target, timeout, deadline});
        if (!blockCurrent(cpu, timeout != 0, deadline)) {
            threadEndWaiters.pop_back(); return false;
        }
        return true;
    }

    bool expireThreadEndWaits(StorylandPspBus& bus) {
        for (auto waiter = threadEndWaiters.begin(); waiter != threadEndWaiters.end();) {
            if (!waiter->timeout || waiter->deadline > virtualCycles) { ++waiter; continue; }
            if (!canWakeThread(waiter->thread) || (waiter->timeout & 3u) ||
                !bus.canAccessRamRange(waiter->timeout, 4)) {
                error = "Invalid PSP thread-end waiter after timeout."; return false;
            }
            bus.write32(waiter->timeout, 0);
            wakeThread(waiter->thread, 0x800201a8u);
            waiter = threadEndWaiters.erase(waiter);
        }
        return true;
    }

    bool delayThread(StorylandPspCpu& cpu) {
        const std::uint64_t delay = std::uint64_t(cpu.gpr[4]) * 222u;
        const auto maximum = std::numeric_limits<std::uint64_t>::max();
        const auto deadline = delay > maximum - virtualCycles ? maximum : virtualCycles + delay;
        return waitUntil(cpu, deadline, 0);
    }

    bool delayThreadCallback(StorylandPspCpu& cpu, bool alreadyPending) {
        const std::uint64_t delay = std::uint64_t(cpu.gpr[4]) * 222u;
        const auto maximum = std::numeric_limits<std::uint64_t>::max();
        const auto deadline = delay > maximum - virtualCycles ? maximum : virtualCycles + delay;
        return waitUntil(cpu, deadline, 0, true, alreadyPending);
    }

    // Timed waits use this cooperative clock. The caller supplies the guest
    // result to be returned when the deadline has passed.
    bool waitUntil(StorylandPspCpu& cpu, std::uint64_t deadline, std::uint32_t result,
                   bool callbackAware = false, bool alreadyPending = false) {
        if (!interruptsEnabled) {
            error = "PSP timed wait with suspended CPU interrupts is not implemented.";
            return false;
        }
        Thread* current = nullptr;
        if (currentThreadId != rootThreadId) {
            for (auto& thread : threads) if (thread.id == currentThreadId) current = &thread;
            if (!current || !current->started || current->finished) {
                error = "Cannot delay an unknown PSP thread.";
                return false;
            }
        } else if (rootFinished) {
            error = "Cannot delay a finished PSP root thread.";
            return false;
        }
        deadline = std::max(deadline, virtualCycles);
        cpu.returnFromHostFunction(result);
        if (current) {
            current->context = cpu;
            current->delayed = true;
            current->blocked = false;
            current->sleeping = false;
            current->wakeCycle = deadline;
            current->callbackWait = callbackAware;
            current->callbackReady = callbackAware && alreadyPending;
            current->callbackRunning = false;
            current->callbackObjectWait = false;
        } else {
            rootContext = cpu;
            rootContextAvailable = true;
            rootDelayed = true;
            rootBlocked = false;
            rootSleeping = false;
            rootWakeCycle = deadline;
            rootCallbackWait = callbackAware;
            rootCallbackReady = callbackAware && alreadyPending;
            rootCallbackRunning = false;
            rootCallbackObjectWait = false;
        }
        return schedule(cpu);
    }

    template<class IsPending>
    void refreshCallbackReady(IsPending isPending) {
        if ((rootDelayed || rootBlocked) && rootCallbackWait) rootCallbackReady = isPending(rootThreadId);
        for (auto& thread : threads) {
            if ((thread.delayed || thread.blocked) && thread.callbackWait) thread.callbackReady = isPending(thread.id);
        }
    }

    bool callbackWaitDispatching() const {
        if (currentThreadId == rootThreadId) return rootCallbackRunning;
        for (const auto& thread : threads) if (thread.id == currentThreadId) return thread.callbackRunning;
        return false;
    }

    bool resumeCallbackWait(StorylandPspCpu& cpu, bool alreadyPending = false) {
        if (currentThreadId == rootThreadId) {
            if (!rootCallbackRunning) { error = "PSP root thread is not dispatching a wait callback."; return false; }
            rootCallbackRunning = false;
            if (rootCallbackObjectWait) {
                if (!rootBlocked) {
                    cpu.gpr[2] = rootContext.gpr[2];
                    rootCallbackObjectWait = rootCallbackWait = false;
                    rootCallbackReady = false;
                    return true;
                }
                rootContext = cpu;
                rootContextAvailable = true;
                rootCallbackReady = alreadyPending;
                return schedule(cpu);
            }
            if (rootSleeping && rootBlocked) {
                rootContext = cpu;
                rootContextAvailable = true;
                rootCallbackReady = alreadyPending;
                return schedule(cpu);
            }
            if (virtualCycles >= rootWakeCycle) { rootCallbackWait = false; return true; }
            rootContext = cpu;
            rootContextAvailable = true;
            rootDelayed = true;
            rootCallbackReady = alreadyPending;
            return schedule(cpu);
        }
        for (auto& thread : threads) {
            if (thread.id != currentThreadId) continue;
            if (!thread.callbackRunning) { error = "PSP thread is not dispatching a wait callback."; return false; }
            thread.callbackRunning = false;
            if (thread.callbackObjectWait) {
                if (!thread.blocked) {
                    cpu.gpr[2] = thread.context.gpr[2];
                    thread.callbackObjectWait = thread.callbackWait = false;
                    thread.callbackReady = false;
                    return true;
                }
                thread.context = cpu;
                thread.callbackReady = alreadyPending;
                return schedule(cpu);
            }
            if (thread.sleeping && thread.blocked) {
                thread.context = cpu;
                thread.callbackReady = alreadyPending;
                return schedule(cpu);
            }
            if (virtualCycles >= thread.wakeCycle) { thread.callbackWait = false; return true; }
            thread.context = cpu;
            thread.delayed = true;
            thread.callbackReady = alreadyPending;
            return schedule(cpu);
        }
        error = "Cannot resume an unknown PSP wait callback thread.";
        return false;
    }

    struct BlockedDeadline { std::uint32_t thread; std::uint64_t cycle; };
    std::vector<BlockedDeadline> blockedDeadlines;

    // One-shot device deadline. The runtime services the device before asking
    // the scheduler to run again, and then supplies its next deadline.
    bool externalDeadlineActive = false;
    std::uint64_t externalDeadline = 0;
    void setExternalDeadline(std::uint64_t deadline) {
        externalDeadline = std::max(deadline, virtualCycles);
        externalDeadlineActive = true;
    }
    void clearExternalDeadline() { externalDeadlineActive = false; }

    std::vector<std::uint32_t> expiredBlockedDeadlines() const {
        std::vector<std::uint32_t> expired;
        for (const auto& item : blockedDeadlines)
            if (item.cycle <= virtualCycles && canWakeThread(item.thread)) expired.push_back(item.thread);
        return expired;
    }
    void cancelBlockedDeadline(std::uint32_t id) {
        blockedDeadlines.erase(std::remove_if(blockedDeadlines.begin(), blockedDeadlines.end(),
            [id](const BlockedDeadline& item) { return item.thread == id; }), blockedDeadlines.end());
    }

    // A timed blocked thread stays blocked until its owning wait service handles
    // expiry and calls wakeThread. The runtime must process expired deadlines
    // before the next guest instruction, including the idle sentinel path.
    bool blockCurrent(StorylandPspCpu& cpu, bool timed = false, std::uint64_t deadline = 0,
                      bool callbackAware = false, bool alreadyPending = false) {
        if (!interruptsEnabled) {
            error = "PSP blocking wait with suspended CPU interrupts is not implemented.";
            return false;
        }
        Thread* current = nullptr;
        if (currentThreadId != rootThreadId) {
            for (auto& thread : threads) if (thread.id == currentThreadId) current = &thread;
            if (!current || !current->started || current->finished) {
                error = "Cannot block an unknown PSP thread."; return false;
            }
        } else if (rootFinished) {
            error = "Cannot block a finished PSP root thread."; return false;
        }
        for (const auto& item : blockedDeadlines) if (item.thread == currentThreadId) {
            error = "PSP thread already has a blocked deadline."; return false;
        }
        if (timed) blockedDeadlines.push_back({currentThreadId, std::max(deadline, virtualCycles)});
        cpu.returnFromHostFunction(0);
        if (current) {
            current->context = cpu;
            current->blocked = true;
            current->delayed = false;
            current->sleeping = false;
            current->callbackWait = current->callbackObjectWait = callbackAware;
            current->callbackReady = callbackAware && alreadyPending;
            current->callbackRunning = false;
        } else {
            rootContext = cpu;
            rootContextAvailable = true;
            rootBlocked = true;
            rootDelayed = false;
            rootSleeping = false;
            rootCallbackWait = rootCallbackObjectWait = callbackAware;
            rootCallbackReady = callbackAware && alreadyPending;
            rootCallbackRunning = false;
        }
        return schedule(cpu);
    }

    bool canWakeThread(std::uint32_t id) const {
        if (id == rootThreadId) return rootContextAvailable && !rootFinished && rootBlocked;
        for (const auto& thread : threads) {
            if (thread.id == id) return thread.started && !thread.finished && thread.blocked;
        }
        return false;
    }

    bool wakeThread(std::uint32_t id, std::uint32_t result) {
        if (!canWakeThread(id)) return false;
        cancelBlockedDeadline(id);
        if (id == rootThreadId) {
            rootContext.gpr[2] = result;
            rootBlocked = false;
            return true;
        }
        for (auto& thread : threads) {
            if (thread.id == id) {
                thread.context.gpr[2] = result;
                thread.blocked = false;
                return true;
            }
        }
        return false;
    }

    bool hasRunnableThread() const {
        if (rootContextAvailable && !rootFinished &&
            (!rootBlocked || (rootCallbackWait && rootCallbackReady)) &&
            (!rootDelayed || rootWakeCycle <= virtualCycles || rootCallbackReady)) return true;
        for (const auto& thread : threads) {
            if (thread.started && !thread.finished && !thread.deleted &&
                (!thread.blocked || (thread.callbackWait && thread.callbackReady)) &&
                (!thread.delayed || thread.wakeCycle <= virtualCycles || thread.callbackReady)) return true;
        }
        return false;
    }

    // Internal utility workers participate in the same priority scheduler as
    // guest threads, with a reserved stack for guest interrupt handlers.
    bool createUtilityWorker(std::uint32_t entry, std::uint32_t priority,
                             const StorylandPspBus& bus, const StorylandPspElfImage& image,
                             std::uint32_t& id) {
        if (priority < 8 || priority > 119 || !nextThreadId || threads.size() >= 1024) {
            error = "Cannot allocate PSP utility worker."; return false;
        }
        constexpr std::uint32_t size = 4096u;
        constexpr std::uint32_t ramEnd = StorylandPspBus::RamBase + StorylandPspBus::RamSize;
        std::uint32_t chosen = 0;
        for (std::uint32_t top = ramEnd - 4096u; top >= storylandPspUserPartitionBase + size; top -= 4096u) {
            const auto bottom = top - size;
            bool occupied = bottom < rootStackTop && rootStackBottom < top;
            for (const auto& segment : image.segments) {
                const auto start = segment.address & 0x1fffffffu;
                if (bottom < std::uint64_t(start) + segment.memorySize && start < top) occupied = true;
            }
            for (const auto& thread : threads)
                if (!thread.deleted && bottom < thread.stackTop && thread.stackBottom < top) occupied = true;
            if (!occupied && bus.canAccessRamRange(bottom, size)) { chosen = top; break; }
        }
        if (!chosen) { error = "No stack space for PSP utility worker."; return false; }
        Thread thread;
        thread.id = nextThreadId++;
        thread.name = "SceUtilityShutdown";
        thread.entry = entry; thread.priority = priority;
        thread.stackTop = chosen; thread.stackBottom = chosen - size;
        thread.started = true;
        thread.context.reset(entry);
        thread.context.gpr[29] = chosen - 256u;
        id = thread.id;
        threads.push_back(std::move(thread));
        return true;
    }

    bool saveCurrentAndSchedule(StorylandPspCpu& cpu) {
        if (currentThreadId == rootThreadId && !rootFinished) {
            rootContext = cpu; rootContextAvailable = true;
        } else {
            bool found = false;
            for (auto& thread : threads) if (thread.id == currentThreadId && thread.started &&
                !thread.finished && !thread.deleted) { thread.context = cpu; found = true; break; }
            if (!found) { error = "Cannot save current PSP thread context."; return false; }
        }
        return schedule(cpu);
    }

    std::uint32_t currentPriority() const {
        if (currentThreadId == rootThreadId && !rootFinished) return rootPriority;
        for (const auto& thread : threads)
            if (thread.id == currentThreadId && thread.started && !thread.finished && !thread.deleted)
                return thread.priority;
        return std::numeric_limits<std::uint32_t>::max();
    }

    bool runnableAtOrAbove(std::uint32_t priority, std::uint32_t except) const {
        if (rootThreadId != except && rootContextAvailable && !rootFinished && rootPriority <= priority &&
            (!rootBlocked || (rootCallbackWait && rootCallbackReady)) &&
            (!rootDelayed || rootWakeCycle <= virtualCycles || rootCallbackReady)) return true;
        for (const auto& thread : threads)
            if (thread.id != except && thread.started && !thread.finished && !thread.deleted &&
                thread.priority <= priority && (!thread.blocked || (thread.callbackWait && thread.callbackReady)) &&
                (!thread.delayed || thread.wakeCycle <= virtualCycles || thread.callbackReady)) return true;
        return false;
    }

    bool schedule(StorylandPspCpu& cpu) {
        if (!interruptsEnabled) {
            error = "PSP thread switching with suspended CPU interrupts is not implemented.";
            return false;
        }
        const std::size_t count = threads.size() + 1;
        std::size_t current = 0;
        for (std::size_t i = 0; i < threads.size(); ++i) {
            if (threads[i].id == currentThreadId) { current = i + 1; break; }
        }
        for (;;) {
            if (!expiredBlockedDeadlines().empty()) {
                cpu.pc = TimedWaitIdleAddress;
                cpu.halted = false;
                return true;
            }
            std::uint32_t bestPriority = std::numeric_limits<std::uint32_t>::max();
            if (rootContextAvailable && !rootFinished &&
                (!rootBlocked || (rootCallbackWait && rootCallbackReady)) &&
                (!rootDelayed || rootWakeCycle <= virtualCycles || rootCallbackReady)) bestPriority = rootPriority;
            for (const auto& thread : threads) {
                if (thread.started && !thread.finished && !thread.deleted &&
                    (!thread.blocked || (thread.callbackWait && thread.callbackReady)) &&
                    (!thread.delayed || thread.wakeCycle <= virtualCycles || thread.callbackReady))
                    bestPriority = std::min(bestPriority, thread.priority);
            }
            for (std::size_t step = 1; step <= count; ++step) {
                const auto index = (current + step) % count;
                if (index == 0) {
                    if (rootPriority != bestPriority || !rootContextAvailable || rootFinished ||
                        (rootBlocked && !(rootCallbackWait && rootCallbackReady)) ||
                        (rootDelayed && rootWakeCycle > virtualCycles && !rootCallbackReady)) continue;
                    rootCallbackRunning = (rootDelayed || rootBlocked) && rootCallbackWait && rootCallbackReady;
                    if (!rootCallbackRunning) rootCallbackWait = rootCallbackObjectWait = false;
                    rootCallbackReady = false;
                    rootDelayed = false;
                    currentThreadId = rootThreadId;
                    cpu = rootContext;
                    return true;
                }
                auto& thread = threads[index - 1];
                if (thread.priority != bestPriority || !thread.started || thread.finished || thread.deleted ||
                    (thread.blocked && !(thread.callbackWait && thread.callbackReady)) ||
                    (thread.delayed && thread.wakeCycle > virtualCycles && !thread.callbackReady)) continue;
                thread.callbackRunning = (thread.delayed || thread.blocked) && thread.callbackWait && thread.callbackReady;
                if (!thread.callbackRunning) thread.callbackWait = thread.callbackObjectWait = false;
                thread.callbackReady = false;
                thread.delayed = false;
                currentThreadId = thread.id;
                cpu = thread.context;
                return true;
            }
            bool hasDeadline = false;
            auto next = std::numeric_limits<std::uint64_t>::max();
            if (rootContextAvailable && !rootFinished && rootDelayed) {
                next = rootWakeCycle;
                hasDeadline = true;
            }
            for (const auto& thread : threads) {
                if (thread.started && !thread.finished && thread.delayed) {
                    next = std::min(next, thread.wakeCycle);
                    hasDeadline = true;
                }
            }
            for (const auto& item : blockedDeadlines) {
                if (canWakeThread(item.thread)) {
                    next = std::min(next, item.cycle);
                    hasDeadline = true;
                }
            }
            if (externalDeadlineActive && (!hasDeadline || externalDeadline <= next)) {
                virtualCycles = std::max(virtualCycles, externalDeadline);
                externalDeadlineActive = false;
                cpu.pc = TimedWaitIdleAddress;
                cpu.halted = false;
                return true;
            }
            if (!hasDeadline) break;
            virtualCycles = std::max(virtualCycles, next);
        }
        cpu.halted = true;
        bool blocked = rootContextAvailable && !rootFinished && rootBlocked;
        for (const auto& thread : threads) if (thread.started && !thread.finished && thread.blocked) blocked = true;
        cpu.error = blocked ? "All PSP threads are blocked without a runnable signaller." :
                              "No runnable PSP threads remain.";
        return true;
    }
};
