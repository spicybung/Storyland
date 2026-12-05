#pragma once

#include "src/ps2/storyland_ps2_bus.h"
#include <array>
#include <cstdint>
#include <string>

// Optional direct-ELF startup support. This is not an EE kernel or a thread
// scheduler: blocking semaphore waits still stop explicitly.
class StorylandPs2ElfStartup {
public:
    bool enabled = false;

    template<typename Registers>
    bool call(Registers& registers, const StorylandPs2Bus& bus, std::string& error,
              std::uint32_t* guestHandler = nullptr) {
        const auto number = std::uint32_t(registers[3].lo);
        if (guestHandler) *guestHandler = 0;
        if (number < handlers_.size() && handlers_[number]) {
            if (!guestHandler) { error = "PS2 guest syscall requires a CPU execution context"; return false; }
            *guestHandler = handlers_[number];
            error.clear(); return true;
        }
        if (number == 0x74u) {
            const auto index = std::uint32_t(registers[4].lo);
            const auto handler = std::uint32_t(registers[5].lo);
            std::uint32_t instruction = 0;
            if (index >= handlers_.size() || !handler || (handler & 3u) ||
                !bus.fetch32(handler, instruction)) {
                error = "PS2 SetSyscall has an invalid number or handler address"; return false;
            }
            handlers_[index] = handler;
            error.clear(); return true;
        }
        if (number == 0x3cu) {
            if (threadReady_) { error = "Repeated PS2 SetupThread is not supported"; return false; }
            const auto base = std::uint32_t(registers[5].lo);
            const auto size = std::uint32_t(registers[6].lo);
            const auto top = std::uint64_t(base) + size;
            // Automatic stack allocation and thread scheduling need a kernel.
            if (base == 0xffffffffu || !size || (base & 15u) || (size & 15u) ||
                top > StorylandPs2Bus::MainRamSize || !bus.canAccessRamRange(base, size)) {
                error = "PS2 SetupThread requires an explicit aligned main-RAM stack"; return false;
            }
            stackBase_ = base;
            stackTop_ = std::uint32_t(top);
            threadReady_ = true;
            registers[2].lo = stackTop_;
            error.clear(); return true;
        }
        if (number == 0x3du) {
            if (!threadReady_ || heapReady_) {
                error = "PS2 SetupHeap requires the initial thread and cannot be repeated"; return false;
            }
            const auto start = std::uint32_t(registers[4].lo);
            const auto size = std::uint32_t(registers[5].lo);
            const std::uint64_t end = size == 0xffffffffu ? stackBase_ : std::uint64_t(start) + size;
            if (start > end || end > stackBase_ || end > StorylandPs2Bus::MainRamSize ||
                !bus.canAccessRamRange(start, std::size_t(end - start))) {
                error = "PS2 SetupHeap is outside available main RAM or overlaps the stack"; return false;
            }
            heapEnd_ = std::uint32_t(end);
            heapReady_ = true;
            registers[2].lo = heapEnd_;
            error.clear(); return true;
        }
        if (number == 0x3eu) {
            if (!heapReady_) { error = "PS2 EndOfHeap requires SetupHeap"; return false; }
            registers[2].lo = heapEnd_;
            error.clear(); return true;
        }
        if (number == 0x64u) {
            // No EE instruction/data cache is modeled by this interpreter.
            error.clear(); return true;
        }
        if (number == 0x40u) {
            const auto address = std::uint32_t(registers[4].lo);
            std::uint32_t maximum = 0, initial = 0;
            if (!threadReady_ || (address & 3u) || !bus.canAccessRamRange(address, 24) ||
                !bus.read32(address + 4, maximum) || !bus.read32(address + 8, initial)) {
                error = "PS2 CreateSema has an invalid parameter block or no initial thread"; return false;
            }
            if (!maximum || maximum > 0x7fffffffu || initial > maximum) {
                registers[2].lo = ~std::uint64_t(0); error.clear(); return true;
            }
            for (std::size_t id = 0; id < semaphores_.size(); ++id) {
                auto& semaphore = semaphores_[id];
                if (semaphore.active) continue;
                semaphore = {initial, maximum, true};
                registers[2].lo = id; error.clear(); return true;
            }
            registers[2].lo = ~std::uint64_t(0); error.clear(); return true;
        }
        if (number == 0x41u || number == 0x42u || number == 0x44u || number == 0x45u ||
            number == std::uint32_t(-0x43) || number == std::uint32_t(-0x46)) {
            const auto id = std::uint32_t(registers[4].lo);
            if (id >= semaphores_.size() || !semaphores_[id].active) {
                registers[2].lo = ~std::uint64_t(0); error.clear(); return true;
            }
            auto& semaphore = semaphores_[id];
            if (number == 0x41u) {
                semaphore = {};
            } else if (number == 0x42u || number == std::uint32_t(-0x43)) {
                if (semaphore.count == semaphore.maximum) {
                    registers[2].lo = ~std::uint64_t(0); error.clear(); return true;
                }
                ++semaphore.count;
            } else if (semaphore.count) {
                --semaphore.count;
            } else if (number == 0x44u) {
                error = "PS2 WaitSema would block; EE thread scheduling is not implemented"; return false;
            } else {
                registers[2].lo = ~std::uint64_t(0); error.clear(); return true;
            }
            registers[2].lo = 0; error.clear(); return true;
        }
        error = "Direct ELF startup does not implement PS2 syscall " + std::to_string(number);
        return false;
    }

private:
    struct Semaphore { std::uint32_t count = 0, maximum = 0; bool active = false; };
    std::array<Semaphore, 256> semaphores_{};
    std::array<std::uint32_t, 256> handlers_{};
    std::uint32_t stackBase_ = 0, stackTop_ = 0, heapEnd_ = 0;
    bool threadReady_ = false, heapReady_ = false;
};
