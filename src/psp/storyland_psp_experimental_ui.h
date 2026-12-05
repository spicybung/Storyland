#pragma once

#include "src/psp/storyland_psp_cpu.h"
#include "src/psp/storyland_psp_controller.h"
#include "src/psp/storyland_psp_atrac.h"
#include "src/psp/storyland_psp_audio.h"
#include "src/psp/storyland_psp_audiocodec.h"
#include "src/psp/storyland_psp_callback.h"
#include "src/psp/storyland_psp_cache.h"
#include "src/psp/storyland_psp_display.h"
#include "src/psp/storyland_psp_exit.h"
#include "src/psp/storyland_psp_event_flags.h"
#include "src/psp/storyland_psp_fpl.h"
#include "src/psp/storyland_psp_elf.h"
#include "src/psp/storyland_psp_io.h"
#include "src/psp/storyland_psp_interrupt.h"
#include "src/psp/storyland_psp_guest_call.h"
#include "src/psp/storyland_psp_guest_reservations.h"
#include "src/psp/storyland_psp_ge_service.h"
#include "src/psp/storyland_psp_gpi_gpo.h"
#include "src/psp/storyland_psp_mpeg.h"
#include "src/psp/storyland_psp_mpeg_context.h"
#include "src/psp/storyland_psp_native_modules.h"
#include "src/psp/storyland_psp_prx.h"
#include "src/psp/storyland_psp_prx_decrypt.h"
#include "src/psp/storyland_psp_power.h"
#include "src/psp/storyland_psp_power_tick.h"
#include "src/psp/storyland_psp_semaphore.h"
#include "src/psp/storyland_psp_sas.h"
#include "src/psp/storyland_psp_savedata.h"
#include "src/psp/storyland_psp_message_dialog.h"
#include "src/psp/storyland_psp_thread.h"
#include "src/psp/storyland_psp_sysmem.h"
#include "src/psp/storyland_psp_subinterrupts.h"
#include "src/psp/storyland_psp_sentinels.h"
#include "src/psp/storyland_psp_umd_device.h"
#include "src/psp/storyland_psp_utility.h"
#include "src/psp/storyland_psp_volatile_memory.h"
#include "src/psp/storyland_psp_videocodec.h"
#include "src/psp/storyland_psp_wlan.h"
#include "src/storyland/storyland_ui_utf8.h"
#include "imgui.h"
#include "imgui_internal.h"
#ifdef STORYLAND_PSP_AUDIO_SDL
#include "src/psp/storyland_psp_audio_sdl.h"
#endif
#ifdef STORYLAND_PSP_DISPLAY_OPENGL
#include "src/psp/storyland_psp_display_gl.h"
#endif
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <set>
#include <string>
#include <vector>

// The native PSP interpreter is a debugger foundation, not a PSP console.
// Kernel, display, graphics, audio, and media services are partial. Retail
// game boot is not established; only supported authenticated PRX tags load.
struct StorylandPspExperimentalUi {
    StorylandPspBus bus;
    StorylandPspCpu cpu;
    StorylandPspExperimentalKernel kernel;
    StorylandPspIo io;
    StorylandPspUmdDevice umd;
    StorylandPspWlan wlan;
    StorylandPspUtility utility;
    StorylandPspAtrac atrac;
    StorylandPspCallbacks callbacks;
    StorylandPspCache cache;
    StorylandPspGuestCall guestCall;
    StorylandPspGuestReservations reservations;
    StorylandPspMpeg mpeg;
    StorylandPspMpegContexts mpegContexts;
    StorylandPspNativeModules modules;
    StorylandPspGeService ge;
    StorylandPspInterrupts interrupts;
    StorylandPspSubinterrupts subinterrupts;
    StorylandPspController controller;
    StorylandPspGpiGpo gpiGpo;
    StorylandPspSysMem sysmem;
    StorylandPspFpl fpl;
    StorylandPspEventFlags eventFlags;
    StorylandPspVolatileMemory volatileMemory;
    StorylandPspDisplay display;
    StorylandPspExit exit;
    StorylandPspPower power;
    StorylandPspPowerTick powerTick;
    StorylandPspSemaphores semaphores;
    StorylandPspAudio audio;
    StorylandPspAudiocodec audioCodec;
    StorylandPspVideocodec videoCodec;
    StorylandPspSas sas;
    StorylandPspSavedata savedata;
    StorylandPspMessageDialog messageDialog;
#ifdef STORYLAND_PSP_AUDIO_SDL
    StorylandPspAudioSdl audioOutput;
#endif
    StorylandPspElfImage image;
    std::array<char, 4096> path{};
    std::array<char, 4096> umdPath{};
    std::array<char, 4096> memoryStickPath{};
    std::filesystem::path mountedUmdPath;
    std::filesystem::path configuredMemoryStickDirectory;
    std::filesystem::path activeMemoryStickDirectory;
    std::array<char, 9> breakpointText{};
    std::set<std::uint32_t> breakpoints;
    std::string status;
    bool loaded = false;
    bool running = false;
    bool skipBreakpoint = false;
    bool umdMounted = false;
    bool geIdleDeadlineArmed = false;
    std::uint64_t geIdleDeadline = 0;

    void setMemoryStickDirectory(const std::filesystem::path& directory) {
        configuredMemoryStickDirectory = directory;
    }

    bool resolveMemoryStickDirectory(std::filesystem::path& directory) {
        if (!configuredMemoryStickDirectory.empty()) {
            directory = configuredMemoryStickDirectory;
            return true;
        }
#ifdef STORYLAND_PSP_AUDIO_SDL
        char* preferences = SDL_GetPrefPath("Reigns Studios", "Storyland");
        if (!preferences) {
            status = "Could not find the Storyland user data directory for the PSP Memory Stick.";
            return false;
        }
        directory = std::filesystem::u8path(preferences) / "PSP" / "MemoryStick";
        SDL_free(preferences);
#else
        directory.clear();
#endif
        return true;
    }

    bool mountUmd(const std::filesystem::path& filePath) {
        if (running) { status = "Pause emulation before changing the UMD."; return false; }
        if (!umd.canChangeMedia(callbacks, status)) return false;
        if (!io.mount(filePath, status)) return false;
        if (!umd.insert(callbacks, status)) return false;
        mountedUmdPath = filePath;
        umdMounted = true;
        status = "UMD image mounted for read-only disc0: file access.";
        return true;
    }

    void unmountUmd() {
        if (running) { status = "Pause emulation before changing the UMD."; return; }
        if (!umd.canChangeMedia(callbacks, status)) return;
        io.unmount();
        if (!umd.remove(callbacks, status)) return;
        mountedUmdPath.clear();
        umdMounted = false;
        status = "UMD image unmounted.";
    }

    bool load(const std::filesystem::path& filePath) {
        std::error_code ec;
        const auto size = std::filesystem::file_size(filePath, ec);
        if (ec || size == 0 || size > 256u * 1024u * 1024u) {
            status = "Select a readable ELF, PRX, or PBP file no larger than 256 MiB.";
            return false;
        }
        std::ifstream input(filePath, std::ios::binary);
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
        if (!input || !input.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()))) {
            status = "Could not read the executable file.";
            return false;
        }
        return loadProgramBytes(bytes);
    }

    bool loadMountedUmdProgram() {
        if (running) { status = "Pause emulation before loading a UMD program."; return false; }
        if (!umdMounted) { status = "Mount a UMD ISO before loading its program."; return false; }
        StorylandPs2Disc disc;
        if (!disc.open(mountedUmdPath, status)) return false;
        StorylandPs2Disc::Entry executable;
        bool missing = false;
        if (!disc.find("PSP_GAME/SYSDIR/EBOOT.BIN", executable, status, &missing)) {
            if (missing) status = "The UMD does not contain PSP_GAME/SYSDIR/EBOOT.BIN.";
            return false;
        }
        if (executable.directory || executable.size == 0 || executable.size > 256u * 1024u * 1024u) {
            status = "The UMD executable is empty, invalid, or larger than 256 MiB.";
            return false;
        }
        std::vector<std::uint8_t> bytes;
        if (!disc.readFileRange(executable, 0, executable.size, bytes, status)) return false;
        return loadProgramBytes(bytes);
    }

    bool loadProgramBytes(const std::vector<std::uint8_t>& bytes) {
        StorylandPspElfImage validated;
        StorylandPspBus staged;
        std::vector<std::uint8_t> decrypted;
        const bool encrypted = bytes.size() >= 4 && bytes[0] == '~' &&
            ((bytes[1] == 'P' && bytes[2] == 'S' && bytes[3] == 'P') ||
             (bytes[1] == 'S' && bytes[2] == 'C' && bytes[3] == 'E'));
        if (encrypted && !storylandPspDecryptPrxType1(bytes, decrypted, status)) return false;
        const auto& executable = encrypted ? decrypted : bytes;
        const bool relocatable = executable.size() >= 18 && executable[0] == 0x7f &&
            executable[1] == 'E' && executable[2] == 'L' && executable[3] == 'F' &&
            executable[16] == 0xa0 && executable[17] == 0xff;
        if (relocatable) {
            if (!storylandPspLoadRelocatable(executable, staged, validated, status)) return false;
        } else if (!storylandPspLoadExecutable(executable, staged, validated, status)) return false;
        StorylandPspCpu nextCpu;
        if (!storylandPspPrepareExperimentalThread(validated, nextCpu, staged, status)) return false;
        StorylandPspIo nextIo;
        if (umdMounted && !nextIo.mount(mountedUmdPath, status)) return false;
        std::filesystem::path memoryStickDirectory;
        if (!resolveMemoryStickDirectory(memoryStickDirectory)) return false;
        if (!memoryStickDirectory.empty() && !nextIo.mountMemoryStick(memoryStickDirectory, status)) return false;
        loaded = running = false;
        bus = std::move(staged);
        image = std::move(validated);
        cpu = std::move(nextCpu);
        kernel = {};
        kernel.initialize(cpu);
#ifdef STORYLAND_PSP_AUDIO_SDL
        audioOutput.close();
#endif
        audio.reset();
        audioCodec.reset();
        videoCodec.reset();
        sas.reset();
        savedata.reset();
        savedata.setMemoryStickPresent(!memoryStickDirectory.empty());
        messageDialog.reset();
        utility.reset();
        atrac.reset();
        callbacks.reset();
        guestCall.reset();
        reservations.reset();
        sysmem.reset();
        fpl.reset();
        eventFlags.reset();
        volatileMemory.reset();
        mpegContexts.reset(mpeg);
        mpeg.reset();
        modules.reset();
        display.reset();
        controller.reset();
        gpiGpo.reset();
        ge.reset();
        geIdleDeadlineArmed = false;
        geIdleDeadline = 0;
        subinterrupts.reset();
        exit.reset();
        power.reset();
        powerTick.reset();
        semaphores.reset();
        io = std::move(nextIo);
        savedata.setMemoryStick(&io.memoryStick());
        activeMemoryStickDirectory = std::move(memoryStickDirectory);
        umd.reset(umdMounted);
        breakpoints.clear();
        loaded = true;
        status = "Program loaded. PSP execution and system functions are incomplete.";
        return true;
    }

    void resume() {
        if (!loaded || cpu.halted) return;
#ifdef STORYLAND_PSP_AUDIO_SDL
        audioOutput.pause(false);
#endif
        running = true;
        skipBreakpoint = true;
        status = "Running the PSP program.";
    }

    bool stepOne() {
        if (!loaded || cpu.halted) return false;
        const auto geReturn = ge.returned(cpu, kernel.currentThreadId, kernel.interruptsEnabled, status);
        if (geReturn == StorylandPspGeService::InterruptResult::Completed) return true;
        if (geReturn == StorylandPspGeService::InterruptResult::Failed) {
            cpu.halted = true; cpu.error = status; running = false; return false;
        }
        const auto subReturn = subinterrupts.returned(cpu, kernel.currentThreadId, kernel.interruptsEnabled, status);
        if (subReturn == StorylandPspSubinterrupts::InterruptResult::Completed) return true;
        if (subReturn == StorylandPspSubinterrupts::InterruptResult::Failed) {
            cpu.halted = true; cpu.error = status; running = false; return false;
        }
        if (!savedata.tick(kernel.virtualCycles, bus, image, kernel, volatileMemory, status)) {
            cpu.halted = true; cpu.error = status; running = false; return false;
        }
        if (!messageDialog.tick(kernel.virtualCycles, bus, image, kernel, volatileMemory, status)) {
            cpu.halted = true; cpu.error = status; running = false; return false;
        }
        if (!controller.serviceWaiters(bus, kernel, status)) {
            cpu.halted = true; cpu.error = status; running = false; return false;
        }
        if (!audio.serviceWaiters(bus, kernel, status)) {
            cpu.halted = true; cpu.error = status; running = false; return false;
        }
        if (!kernel.blockedDeadlines.empty()) {
            if (!kernel.expireThreadEndWaits(bus)) {
                cpu.halted = true; cpu.error = status = kernel.error; running = false; return false;
            }
            if (!eventFlags.expire(bus, kernel, status) || !semaphores.expire(bus, kernel, status)) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            if (!kernel.expiredBlockedDeadlines().empty()) {
                cpu.halted = true; cpu.error = status = "A PSP blocked wait has no deadline owner.";
                running = false; return false;
            }
        }
        display.advanceTo(kernel.virtualCycles);
        subinterrupts.observeVblank(display.vcount());
        const bool vblankDeadline = subinterrupts.hasEnabledHandler() && kernel.interruptsEnabled &&
            !ge.inInterrupt() && !subinterrupts.inInterrupt();
        const bool geDeadline = ge.hasRunnableWork();
        if (!geDeadline) geIdleDeadlineArmed = false;
        if (geDeadline && !geIdleDeadlineArmed) {
            const auto maximum = std::numeric_limits<std::uint64_t>::max();
            geIdleDeadline = kernel.virtualCycles > maximum - 64u ? maximum : kernel.virtualCycles + 64u;
            geIdleDeadlineArmed = true;
        }
        const bool controllerDeadline = controller.hasWaiters();
        const bool audioDeadline = audio.hasWaiters();
        if (vblankDeadline || geDeadline || controllerDeadline || audioDeadline) {
            auto deadline = std::numeric_limits<std::uint64_t>::max();
            if (vblankDeadline) deadline = std::min(deadline, display.nextVblankStart());
            if (geDeadline) deadline = std::min(deadline, geIdleDeadline);
            if (controllerDeadline) deadline = std::min(deadline, controller.nextSampleCycle());
            if (audioDeadline) deadline = std::min(deadline, audio.nextWaitPollCycle());
            kernel.setExternalDeadline(deadline);
        } else
            kernel.clearExternalDeadline();
        const bool guestCallExecuting = guestCall.activeOn(kernel.currentThreadId) &&
            cpu.pc != StorylandPspExperimentalKernel::TimedWaitIdleAddress;
        const auto geInterrupt = ge.dispatchInterrupt(cpu, bus, kernel.currentThreadId,
            kernel.interruptsEnabled, callbacks.active() || guestCallExecuting || subinterrupts.inInterrupt(), kernel.compiledSdkVersion, status);
        if (geInterrupt == StorylandPspGeService::InterruptResult::Started ||
            geInterrupt == StorylandPspGeService::InterruptResult::Completed) return true;
        if (geInterrupt == StorylandPspGeService::InterruptResult::Failed) {
            cpu.halted = true; cpu.error = status; running = false; return false;
        }
        const auto subInterrupt = subinterrupts.dispatchInterrupt(cpu, bus, kernel.currentThreadId,
            kernel.interruptsEnabled, callbacks.active() || guestCallExecuting || ge.inInterrupt(), status);
        if (subInterrupt == StorylandPspSubinterrupts::InterruptResult::Started ||
            subInterrupt == StorylandPspSubinterrupts::InterruptResult::Completed) return true;
        if (subInterrupt == StorylandPspSubinterrupts::InterruptResult::Failed) {
            cpu.halted = true; cpu.error = status; running = false; return false;
        }
        const auto shutdownWorker = savedata.serviceShutdownWorker(cpu, bus, image, kernel, volatileMemory,
            ge.inInterrupt() || subinterrupts.inInterrupt() || guestCallExecuting || callbacks.active(), status);
        if (shutdownWorker == StorylandPspSavedata::WorkerResult::Worked) return true;
        if (shutdownWorker == StorylandPspSavedata::WorkerResult::Failed) {
            cpu.halted = true; cpu.error = status; running = false; return false;
        }
        if (cpu.pc == StorylandPspExperimentalKernel::TimedWaitIdleAddress) {
            // GE runs independently of the CPU. In particular, a thread may
            // be asleep until a GE completion handler signals its event.
            if (geDeadline && geIdleDeadlineArmed && kernel.virtualCycles >= geIdleDeadline) {
                if (!ge.advance(bus, 64, status, kernel.interruptsEnabled)) {
                    cpu.halted = true; cpu.error = status; running = false; return false;
                }
                geIdleDeadlineArmed = false;
            }
            if (!kernel.schedule(cpu) || cpu.halted) {
                cpu.halted = true; if (!kernel.error.empty()) cpu.error = kernel.error;
                status = cpu.error.empty() ? "PSP scheduler stopped." : cpu.error; running = false; return false;
            }
            return true;
        }
        kernel.refreshCallbackReady([&](std::uint32_t id) { return callbacks.hasPending(id); });
        std::uint32_t guestResult = 0;
        const auto guestReturn = guestCall.returned(cpu, kernel.currentThreadId, guestResult, status);
        if (guestReturn == StorylandPspGuestCall::Result::Completed) {
            if (modules.pending() ? modules.complete(cpu, bus, guestResult, status) :
                                    mpeg.complete(cpu, bus, guestResult, status)) return true;
            cpu.halted = true; cpu.error = status; running = false; return false;
        }
        if (guestReturn == StorylandPspGuestCall::Result::Failed) {
            cpu.halted = true; cpu.error = status; running = false; return false;
        }
        const auto callbackReturn = callbacks.returned(cpu, kernel.currentThreadId, status);
        if (callbackReturn == StorylandPspCallbacks::Result::Completed) {
            if (!callbacks.active() && kernel.callbackWaitDispatching()) {
                if (!kernel.resumeCallbackWait(cpu, callbacks.hasPending(kernel.currentThreadId)) || cpu.halted) {
                    cpu.halted = true; if (!kernel.error.empty()) cpu.error = kernel.error;
                    status = cpu.error.empty() ? "PSP scheduler stopped." : cpu.error; running = false; return false;
                }
            }
            return true;
        }
        if (callbackReturn == StorylandPspCallbacks::Result::Failed) {
            cpu.halted = true;
            cpu.error = status;
            running = false;
            return false;
        }
        if (!callbacks.active() && !guestCall.activeOn(kernel.currentThreadId) &&
            !ge.inInterrupt() && !subinterrupts.inInterrupt() && kernel.callbackWaitDispatching()) {
            const auto result = callbacks.startForWait(cpu, kernel.currentThreadId, status);
            if (result == StorylandPspCallbacks::Result::Completed) return true;
            cpu.halted = true; cpu.error = status; running = false; return false;
        }
        if (cpu.pc == storylandPspThreadReturnAddress && (callbacks.active() || guestCall.activeOn(kernel.currentThreadId) || ge.inInterrupt() || subinterrupts.inInterrupt())) {
            cpu.halted = true;
            cpu.error = status = "Ending a thread inside a PSP callback is not implemented.";
            running = false;
            return false;
        }
        if (cpu.pc == storylandPspThreadReturnAddress && callbacks.hasOwner(kernel.currentThreadId)) {
            cpu.halted = true;
            cpu.error = status = "PSP callback lifetime after owner thread return is not implemented.";
            running = false;
            return false;
        }
        if (cpu.pc == storylandPspThreadReturnAddress) {
            if (!kernel.threadReturned(cpu, bus)) {
                cpu.halted = true; cpu.error = status = kernel.error; running = false; return false;
            }
            if (cpu.halted) { running = false; status = cpu.error; return false; }
            return true;
        }
        if (const auto* imported = storylandPspFindImport(image, cpu.pc)) {
            if (ge.inInterrupt() || subinterrupts.inInterrupt()) {
                bool forbidden = imported->library == "ModuleMgrForUser" || imported->library == "sceMpeg";
                if (imported->library == "ThreadManForUser") {
                    switch (imported->nid) {
                    case 0xceadeb47u: case 0x68da9e36u: case 0x278c0df5u: case 0x840e8133u:
                    case 0x9ace131eu: case 0x82826f70u: case 0x4e3a1105u: case 0x6d212bacu:
                    case 0x402fcf22u: case 0x328c546au: case 0xd979e9bfu: case 0xe7282cb6u:
                    case 0xaa73c935u: case 0x809ce29bu: case 0x349d6d6cu: forbidden = true; break;
                    default: break;
                    }
                }
                if (imported->library == "Kernel_Library" &&
                    (imported->nid == 0x5f10d406u || imported->nid == 0x3b84732du)) forbidden = true;
                if (imported->library == "sceDisplay" &&
                    (imported->nid == 0x36cdfadeu || imported->nid == 0x8eb9ec49u ||
                     imported->nid == 0x984c27e7u || imported->nid == 0x46f186c3u)) forbidden = true;
                if (forbidden) {
                    cpu.halted = true; cpu.error = status = "Blocking, nesting, or changing interrupt state in a PSP hardware interrupt is not implemented.";
                    running = false; return false;
                }
            }
            const bool immediateGuestWait = guestCall.active() &&
                guestCall.owner() == kernel.currentThreadId &&
                (semaphores.canWaitImmediately(*imported, cpu, bus) ||
                 eventFlags.canWaitImmediately(*imported, cpu, bus));
            // A host service invokes this guest function as part of its
            // caller's thread, not as a hardware interrupt. An ordinary event
            // wait can therefore suspend that thread: blockCurrent saves its
            // callback PC/registers and the guest-call continuation remains
            // owned by the same thread until it returns.
            const bool guestEventWait = guestCall.activeOn(kernel.currentThreadId) &&
                imported->library == "ThreadManForUser" && imported->nid == 0x402fcf22u;
            if (callbacks.forbids(*imported) ||
                (guestCall.activeOn(kernel.currentThreadId) && guestCall.forbids(*imported) &&
                 !immediateGuestWait && !guestEventWait)) {
                cpu.halted = true;
                cpu.error = status = "Blocking or terminating a thread inside a PSP callback is not implemented.";
                running = false;
                return false;
            }
            if (imported->library == "ThreadManForUser" && imported->nid == 0x82826f70u) {
                if (!kernel.sleepThread(cpu, true, callbacks.hasPending(kernel.currentThreadId)) || cpu.halted) {
                    cpu.halted = true; if (!kernel.error.empty()) cpu.error = kernel.error;
                    status = cpu.error.empty() ? "PSP scheduler stopped." : cpu.error; running = false; return false;
                }
                return true;
            }
            if (imported->library == "ThreadManForUser" && imported->nid == 0x68da9e36u) {
                if (!kernel.delayThreadCallback(cpu, callbacks.hasPending(kernel.currentThreadId)) || cpu.halted) {
                    cpu.halted = true; if (!kernel.error.empty()) cpu.error = kernel.error;
                    status = cpu.error.empty() ? "PSP scheduler stopped." : cpu.error; running = false; return false;
                }
                return true;
            }
            if (guestCall.active() && imported->library == "sceMpeg") {
                cpu.halted = true; cpu.error = status = "Nested PSP MPEG calls during a ring callback are not implemented.";
                running = false; return false;
            }
            const auto contextResult = mpegContexts.call(*imported, cpu, bus, mpeg, status);
            if (contextResult == StorylandPspMpegContexts::Result::Completed) return true;
            if (contextResult == StorylandPspMpegContexts::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto mpegResult = mpeg.call(*imported, cpu, bus, guestCall, kernel.currentThreadId, callbacks.active(), status);
            if (mpegResult == StorylandPspMpeg::Result::Completed || mpegResult == StorylandPspMpeg::Result::GuestCall) return true;
            if (mpegResult == StorylandPspMpeg::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto volatileResult = volatileMemory.call(*imported, cpu, bus, image, kernel, status);
            if (volatileResult == StorylandPspVolatileMemory::Result::Completed) return true;
            if (volatileResult == StorylandPspVolatileMemory::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto sysmemResult = sysmem.call(*imported, cpu, bus, image, kernel, status);
            if (sysmemResult == StorylandPspSysMem::Result::Completed) return true;
            if (sysmemResult == StorylandPspSysMem::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto cacheResult = cache.call(*imported, cpu, bus, status);
            if (cacheResult == StorylandPspCache::Result::Completed) return true;
            if (cacheResult == StorylandPspCache::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto gpiGpoResult = gpiGpo.call(*imported, cpu);
            if (gpiGpoResult == StorylandPspGpiGpo::Result::Completed) return true;
            const auto controllerResult = controller.call(*imported, cpu, bus, kernel.virtualCycles, status);
            if (controllerResult == StorylandPspController::Result::Completed) return true;
            if (controllerResult == StorylandPspController::Result::Wait) {
                if (ge.inInterrupt() || subinterrupts.inInterrupt() || callbacks.active()) {
                    cpu.halted = true;
                    cpu.error = status = "A PSP controller read cannot block in this interrupt or callback.";
                    running = false;
                    return false;
                }
                if (!controller.wait(*imported, cpu, kernel, status)) {
                    cpu.halted = true; cpu.error = status; running = false; return false;
                }
                return true;
            }
            if (controllerResult == StorylandPspController::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto subResult = subinterrupts.call(*imported, cpu, bus, status);
            if (subResult == StorylandPspSubinterrupts::Result::Completed) return true;
            if (subResult == StorylandPspSubinterrupts::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto interruptResult = interrupts.call(*imported, cpu, kernel, status);
            if (interruptResult == StorylandPspInterrupts::Result::Completed) return true;
            if (interruptResult == StorylandPspInterrupts::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto eventResult = eventFlags.call(*imported, cpu, bus, kernel, status);
            if (eventResult == StorylandPspEventFlags::Result::Completed) {
                if (cpu.halted) { running = false; status = cpu.error; return false; }
                return true;
            }
            if (eventResult == StorylandPspEventFlags::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto fplResult = fpl.call(*imported, cpu, bus, image, kernel, reservations, status);
            if (fplResult == StorylandPspFpl::Result::Completed) return true;
            if (fplResult == StorylandPspFpl::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto semaphoreResult = semaphores.call(*imported, cpu, bus, kernel, status,
                                                         callbacks.hasPending(kernel.currentThreadId));
            if (semaphoreResult == StorylandPspSemaphores::Result::Completed) {
                if (cpu.halted) { running = false; status = cpu.error; return false; }
                return true;
            }
            if (semaphoreResult == StorylandPspSemaphores::Result::Failed) {
                cpu.halted = true;
                cpu.error = status;
                running = false;
                return false;
            }
            const auto exitResult = exit.call(*imported, cpu, callbacks, status);
            if (exitResult == StorylandPspExit::Result::Completed) return true;
            if (exitResult == StorylandPspExit::Result::Failed) {
                cpu.halted = true;
                cpu.error = status;
                running = false;
                return false;
            }
            if (audio.needsHostOutput(*imported)) {
#ifdef STORYLAND_PSP_AUDIO_SDL
                if (!audioOutput.open(audio, status, !running)) {
                    cpu.halted = true;
                    cpu.error = status;
                    running = false;
                    return false;
                }
#else
                cpu.halted = true;
                cpu.error = status = "This build has no PSP audio output device.";
                running = false;
                return false;
#endif
            }
            if (imported->library == "sceSasCore" && !utility.sasCoreLoaded()) {
                cpu.halted = true; cpu.error = status = "PSP SAS core is not loaded."; running = false; return false;
            }
            const auto sasResult = sas.call(*imported, cpu, bus, status);
            if (sasResult == StorylandPspSas::Result::Completed) return true;
            if (sasResult == StorylandPspSas::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto videoCodecResult = videoCodec.call(*imported, cpu, bus, image, kernel, reservations, status);
            if (videoCodecResult == StorylandPspVideocodec::Result::Completed) return true;
            if (videoCodecResult == StorylandPspVideocodec::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto audioCodecResult = audioCodec.call(*imported, cpu, bus, image, kernel, reservations, status);
            if (audioCodecResult == StorylandPspAudiocodec::Result::Completed) return true;
            if (audioCodecResult == StorylandPspAudiocodec::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto audioResult = audio.call(*imported, cpu, bus, status);
            if (audioResult == StorylandPspAudio::Result::Completed) return true;
            if (audioResult == StorylandPspAudio::Result::WouldBlock) {
                if (ge.inInterrupt() || subinterrupts.inInterrupt() || callbacks.active()) {
                    cpu.halted = true;
                    cpu.error = status = "A PSP audio output cannot block in this interrupt or callback.";
                    running = false;
                    return false;
                }
                if (!audio.wait(*imported, cpu, kernel, status)) {
                    cpu.halted = true; cpu.error = status; running = false; return false;
                }
                return true;
            }
            if (audioResult == StorylandPspAudio::Result::Failed) {
                cpu.halted = true;
                cpu.error = status;
                running = false;
                return false;
            }
            const auto tickResult = powerTick.call(*imported, cpu, kernel.virtualCycles, status);
            if (tickResult == StorylandPspPowerTick::Result::Completed) return true;
            if (tickResult == StorylandPspPowerTick::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto powerResult = power.call(*imported, cpu, callbacks, status);
            if (powerResult == StorylandPspPower::Result::Completed) return true;
            if (powerResult == StorylandPspPower::Result::Failed) {
                cpu.halted = true;
                cpu.error = status;
                running = false;
                return false;
            }
            const auto geResult = ge.call(*imported, cpu, bus, status);
            if (geResult == StorylandPspGeService::Result::Completed) return true;
            if (geResult == StorylandPspGeService::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto displayResult = display.call(*imported, cpu, bus, status);
            if (displayResult == StorylandPspDisplay::Result::Completed) return true;
            if (displayResult == StorylandPspDisplay::Result::Wait) {
                if (callbacks.active()) {
                    cpu.halted = true;
                    cpu.error = status = "PSP vblank wait inside a callback is not implemented.";
                    running = false;
                    return false;
                }
                if (!kernel.waitUntil(cpu, display.waitDeadline(), 0)) {
                    cpu.halted = true;
                    cpu.error = status = kernel.error;
                    running = false;
                    return false;
                }
                display.advanceTo(kernel.virtualCycles);
                if (cpu.halted) { running = false; status = cpu.error; return false; }
                return true;
            }
            if (displayResult == StorylandPspDisplay::Result::Failed) {
                cpu.halted = true;
                cpu.error = status;
                running = false;
                return false;
            }
            const auto callbackResult = callbacks.call(*imported, cpu, bus, kernel.currentThreadId, status);
            if (callbackResult == StorylandPspCallbacks::Result::Completed) return true;
            if (callbackResult == StorylandPspCallbacks::Result::Failed) {
                cpu.halted = true;
                cpu.error = status;
                running = false;
                return false;
            }
            const auto atracResult = atrac.call(*imported, cpu, bus, utility.avCodecLoaded(), status);
            if (atracResult == StorylandPspAtrac::Result::Completed) return true;
            if (atracResult == StorylandPspAtrac::Result::Failed) {
                cpu.halted = true;
                cpu.error = status;
                running = false;
                return false;
            }
            if (imported->library == "sceUtility" && imported->nid == 0xf7d8d092u &&
                cpu.gpr[4] == 1 && sas.active()) {
                cpu.halted = true; cpu.error = status = "Unloading PSP SASCORE while a core is active is not implemented.";
                running = false; return false;
            }
            if (imported->library == "sceUtility" && imported->nid == 0xf7d8d092u &&
                cpu.gpr[4] == 0 && atrac.active()) {
                cpu.halted = true;
                cpu.error = status = "Unloading PSP AVCODEC while ATRAC handles are active is not implemented.";
                running = false;
                return false;
            }
            if (imported->library == "sceUtility" && imported->nid == 0x50c4cd57u && messageDialog.active()) {
                cpu.returnFromHostFunction(0x80110001u);
                return true;
            }
            const auto messageDialogResult = messageDialog.call(*imported, cpu, bus, image, kernel, volatileMemory,
                controller, kernel.virtualCycles, savedata.active(), status);
            if (messageDialogResult == StorylandPspMessageDialog::Result::Completed) return true;
            if (messageDialogResult == StorylandPspMessageDialog::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto savedataResult = savedata.call(*imported, cpu, bus, image, kernel, volatileMemory, kernel.virtualCycles, status);
            if (savedataResult == StorylandPspSavedata::Result::Completed) return true;
            if (savedataResult == StorylandPspSavedata::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto systemParameterResult = utility.callSystemParameter(*imported, cpu, bus, status);
            if (systemParameterResult == StorylandPspUtility::Result::Completed) return true;
            if (systemParameterResult == StorylandPspUtility::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto utilityResult = utility.call(*imported, cpu, status);
            if (utilityResult == StorylandPspUtility::Result::Completed) return true;
            if (utilityResult == StorylandPspUtility::Result::Failed) {
                cpu.halted = true;
                cpu.error = status;
                running = false;
                return false;
            }
            const auto umdResult = umd.call(*imported, cpu, bus, callbacks, status);
            if (umdResult == StorylandPspUmdDevice::Result::Completed) return true;
            if (umdResult == StorylandPspUmdDevice::Result::Failed) {
                cpu.halted = true;
                cpu.error = status;
                running = false;
                return false;
            }
            if (wlan.call(*imported, cpu)) return true;
            if (imported->library == "IoFileMgrForUser" &&
                (imported->nid == 0xace946e8u || imported->nid == 0xb29ddf9cu || imported->nid == 0xe3eb004cu || imported->nid == 0x109f50bcu || imported->nid == 0x6a638d83u ||
                 imported->nid == 0x27eb27b8u || imported->nid == 0x68963324u) && !umd.active()) {
                cpu.halted = true;
                cpu.error = status = "The current PSP file service supports an activated UMD image only.";
                running = false;
                return false;
            }
            const auto externalModuleReferences = [&](std::uint32_t, std::uint32_t) {
                return !mpeg.isIdle() || !mpegContexts.isIdle();
            };
            const auto moduleResult = modules.call(*imported, cpu, bus, io, image, kernel, guestCall,
                                                   callbacks.active(), status, externalModuleReferences);
            if (moduleResult == StorylandPspNativeModules::Result::Completed ||
                moduleResult == StorylandPspNativeModules::Result::GuestCall) return true;
            if (moduleResult == StorylandPspNativeModules::Result::Failed) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            const auto ioResult = io.call(*imported, cpu, bus, status);
            if (ioResult == StorylandPspIo::Result::Completed) return true;
            if (ioResult == StorylandPspIo::Result::Failed) {
                cpu.halted = true;
                cpu.error = status;
                running = false;
                return false;
            }
            const auto callingThread = kernel.currentThreadId;
            const auto threadTarget = cpu.gpr[4];
            if (kernel.call(*imported, cpu, bus, image)) {
                if (imported->library == "ThreadManForUser" && imported->nid == 0x809ce29bu)
                    callbacks.retireOwner(callingThread);
                if (imported->library == "ThreadManForUser" && imported->nid == 0x383f7bccu && cpu.gpr[2] == 0)
                    callbacks.retireOwner(threadTarget);
                if (cpu.halted) { running = false; status = cpu.error; return false; }
                return true;
            }
            char nid[16]{};
            std::snprintf(nid, sizeof(nid), "%08X", imported->nid);
            status = kernel.error.empty() ? "PSP system function is not implemented: " + imported->library + " (NID " + nid + ")." : kernel.error;
            cpu.halted = true;
            cpu.error = status;
            running = false;
            return false;
        }
        if (!cpu.step(bus)) {
            running = false;
            status = cpu.error.empty() ? "The PSP program stopped." : cpu.error;
            return false;
        }
        kernel.instructionCompleted();
        // GE execution is bounded and tied to interpreter progress; hardware
        // timing and asynchronous interrupts are not modeled yet.
        if ((cpu.instructions & 63u) == 0) {
            if (!ge.advance(bus, 64, status, kernel.interruptsEnabled)) {
                cpu.halted = true; cpu.error = status; running = false; return false;
            }
            geIdleDeadlineArmed = false;
        }
        return true;
    }

    void runFrame() {
        if (!running) return;
        for (unsigned i = 0; i < 4096; ++i) {
            const bool skip = skipBreakpoint;
            skipBreakpoint = false;
            if (!skip && breakpoints.count(cpu.pc)) {
                running = false;
                status = "Paused at the selected PSP address.";
                return;
            }
            if (!stepOne()) return;
            // The host audio callback progresses independently. Yield only
            // when the audio poll is due and no guest thread or other device
            // can make progress; controller, GE, vblank and timed waits must
            // not be throttled just because another thread is waiting on audio.
            if (audio.hasWaiters() && cpu.pc == StorylandPspExperimentalKernel::TimedWaitIdleAddress &&
                kernel.virtualCycles >= audio.nextWaitPollCycle() && !audio.waitCanProgressNow() &&
                !kernel.hasRunnableThread() && kernel.expiredBlockedDeadlines().empty() &&
                !(controller.hasWaiters() && controller.nextSampleCycle() <= kernel.virtualCycles) &&
                !(ge.hasRunnableWork() && geIdleDeadlineArmed && geIdleDeadline <= kernel.virtualCycles) &&
                !(subinterrupts.hasEnabledHandler() && kernel.interruptsEnabled && !ge.inInterrupt() &&
                  !subinterrupts.inInterrupt() && display.nextVblankStart() <= kernel.virtualCycles))
                return;
        }
    }
};

inline const char* storylandPspInstructionName(std::uint32_t word) {
    switch (word >> 26) {
    case 0:
        switch (word & 63u) {
        case 0: return word == 0 ? "nop" : "sll";
        case 2: return "srl";
        case 3: return "sra";
        case 8: return "jr";
        case 9: return "jalr";
        case 12: return "syscall";
        case 13: return "break";
        case 0x20: return "add";
        case 0x21: return "addu";
        case 0x22: return "sub";
        case 0x23: return "subu";
        case 0x24: return "and";
        case 0x25: return "or";
        default: return "special";
        }
    case 2: return "j";
    case 3: return "jal";
    case 4: return "beq";
    case 5: return "bne";
    case 8: return "addi";
    case 9: return "addiu";
    case 0x0a: return "slti";
    case 0x0b: return "sltiu";
    case 0x0c: return "andi";
    case 0x0d: return "ori";
    case 0x0e: return "xori";
    case 0x0f: return "lui";
    case 0x20: return "lb";
    case 0x21: return "lh";
    case 0x23: return "lw";
    case 0x24: return "lbu";
    case 0x25: return "lhu";
    case 0x28: return "sb";
    case 0x29: return "sh";
    case 0x2b: return "sw";
    default: return ".word";
    }
}

inline void storylandDrawPspExperimental(bool& open) {
    static StorylandPspExperimentalUi runtime;
#ifdef STORYLAND_PSP_DISPLAY_OPENGL
    static StorylandPspDisplayGl presenter;
#endif
    if (!open) {
        runtime.controller.advanceTo(runtime.kernel.virtualCycles);
        runtime.controller.setHostState(0, 128, 128);
#ifdef STORYLAND_PSP_DISPLAY_OPENGL
        presenter.release();
#endif
#ifdef STORYLAND_PSP_AUDIO_SDL
        runtime.audioOutput.pause(true);
#endif
        if (runtime.running) {
            runtime.running = false;
            runtime.status = "Emulation paused because its window was closed.";
        }
        return;
    }
    if (runtime.running) runtime.runFrame();
#ifdef STORYLAND_PSP_AUDIO_SDL
    if (!runtime.running) runtime.audioOutput.pause(true);
#endif
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowSize(ImVec2(std::max(1.0f, std::min(720.0f, display.x - 16.0f)),
        std::max(1.0f, std::min(580.0f, display.y - 16.0f))), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("PSP emulation (in development)###StorylandPspExperimental", &open)) {
        runtime.controller.advanceTo(runtime.kernel.virtualCycles);
        std::uint32_t buttons = 0;
        std::uint8_t analogX = 128, analogY = 128;
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::GetIO().WantTextInput) {
            auto held = [](ImGuiKey keyboard, ImGuiKey gamepad) {
                return ImGui::IsKeyDown(keyboard) || ImGui::IsKeyDown(gamepad);
            };
            if (held(ImGuiKey_Backspace, ImGuiKey_GamepadBack)) buttons |= 0x0001;
            if (held(ImGuiKey_Enter, ImGuiKey_GamepadStart)) buttons |= 0x0008;
            if (held(ImGuiKey_UpArrow, ImGuiKey_GamepadDpadUp)) buttons |= 0x0010;
            if (held(ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight)) buttons |= 0x0020;
            if (held(ImGuiKey_DownArrow, ImGuiKey_GamepadDpadDown)) buttons |= 0x0040;
            if (held(ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft)) buttons |= 0x0080;
            if (held(ImGuiKey_Q, ImGuiKey_GamepadL1)) buttons |= 0x0100;
            if (held(ImGuiKey_E, ImGuiKey_GamepadR1)) buttons |= 0x0200;
            if (held(ImGuiKey_I, ImGuiKey_GamepadFaceUp)) buttons |= 0x1000;
            if (held(ImGuiKey_L, ImGuiKey_GamepadFaceRight)) buttons |= 0x2000;
            if (held(ImGuiKey_K, ImGuiKey_GamepadFaceDown)) buttons |= 0x4000;
            if (held(ImGuiKey_J, ImGuiKey_GamepadFaceLeft)) buttons |= 0x8000;
            auto axis = [](ImGuiKey negative, ImGuiKey positive) {
                const float amount = ImGui::GetKeyData(positive)->AnalogValue - ImGui::GetKeyData(negative)->AnalogValue;
                return static_cast<std::uint8_t>(std::clamp(int(128.0f + amount * (amount < 0 ? 128.0f : 127.0f)), 0, 255));
            };
            analogX = axis(ImGuiKey_GamepadLStickLeft, ImGuiKey_GamepadLStickRight);
            analogY = axis(ImGuiKey_GamepadLStickUp, ImGuiKey_GamepadLStickDown);
            const bool left = ImGui::IsKeyDown(ImGuiKey_A), right = ImGui::IsKeyDown(ImGuiKey_D);
            const bool up = ImGui::IsKeyDown(ImGuiKey_W), down = ImGui::IsKeyDown(ImGuiKey_S);
            if (left != right) analogX = left ? 0 : 255;
            if (up != down) analogY = up ? 0 : 255;
        }
        if (runtime.messageDialog.visible()) {
            ImGui::Separator();
            ImGui::TextWrapped("%s", runtime.messageDialog.message().c_str());
            if (!runtime.messageDialog.timedMessage() && runtime.messageDialog.yesNo()) {
                ImGui::TextUnformatted(runtime.messageDialog.selectedYes() ? "> Yes     No" : "  Yes   > No");
                if (ImGui::Button("Select Yes")) buttons |= 0x0080;
                ImGui::SameLine();
                if (ImGui::Button("Select No")) buttons |= 0x0020;
                ImGui::SameLine();
            }
            if (!runtime.messageDialog.timedMessage() && ImGui::Button("Confirm")) buttons |= runtime.messageDialog.crossConfirms() ? 0x4000u : 0x2000u;
            if (!runtime.messageDialog.timedMessage() && runtime.messageDialog.cancelAllowed()) {
                ImGui::SameLine();
                if (ImGui::Button("Back")) buttons |= runtime.messageDialog.crossConfirms() ? 0x2000u : 0x4000u;
                ImGui::TextUnformatted(runtime.messageDialog.crossConfirms() ? "K: confirm   L: back" : "L: confirm   K: back");
            } else if (!runtime.messageDialog.timedMessage()) ImGui::TextUnformatted(runtime.messageDialog.crossConfirms() ? "K: confirm" : "L: confirm");
            ImGui::Separator();
        }
        runtime.controller.setHostState(buttons, analogX, analogY);
#ifdef STORYLAND_PSP_DISPLAY_OPENGL
        if (runtime.loaded && runtime.display.hasOutput()) {
            std::string displayError;
            if (presenter.update(runtime.display, runtime.bus, displayError))
                presenter.drawImage(ImGui::GetContentRegionAvail().x);
            else if (!displayError.empty()) ImGui::TextWrapped("%s", displayError.c_str());
        }
#endif
        ImGui::TextWrapped("Controls: arrows = D-pad, WASD = analog, IJKL = buttons, Q/E = shoulders, Enter = Start, Backspace = Select.");
        ImGui::TextWrapped("PSP emulation is in development; game compatibility and performance remain incomplete.");
        ImGui::TextWrapped("Load a PSP ELF or PRX, a supported PBP, or the program from a mounted UMD ISO. Some encrypted programs are supported.");
        ImGui::InputText("PSP program file (ELF or PBP)", runtime.path.data(), runtime.path.size());
        if (ImGui::Button("Load program")) runtime.load(std::filesystem::u8path(runtime.path.data()));
        ImGui::SameLine();
        ImGui::BeginDisabled(!runtime.loaded || runtime.cpu.halted);
        if (ImGui::Button("Request PSP exit")) {
            if (runtime.exit.requestExit(runtime.callbacks, runtime.status))
                runtime.status = "PSP exit callback queued.";
        }
        ImGui::EndDisabled();
        ImGui::InputText("UMD ISO file", runtime.umdPath.data(), runtime.umdPath.size());
        ImGui::BeginDisabled(runtime.running);
        if (ImGui::InputText("PSP Memory Stick folder (optional)", runtime.memoryStickPath.data(), runtime.memoryStickPath.size()))
            runtime.setMemoryStickDirectory(std::filesystem::u8path(runtime.memoryStickPath.data()));
        if (!runtime.activeMemoryStickDirectory.empty()) {
            const auto memoryStickDirectory = runtime.activeMemoryStickDirectory.u8string();
            ImGui::TextWrapped("Memory Stick: %s", memoryStickDirectory.c_str());
        }
        if (runtime.savedata.hasCompletedSave() && !runtime.savedata.lastSaveDirectoryDurable())
            ImGui::TextWrapped("Save written; directory crash durability could not be verified on this filesystem.");
        const char* languageNames[] = {"Japanese", "English", "French", "Spanish", "German", "Italian",
                                       "Dutch", "Portuguese", "Russian", "Korean", "Traditional Chinese", "Simplified Chinese"};
        int language = static_cast<int>(runtime.utility.systemLanguage());
        if (ImGui::Combo("PSP system language", &language, languageNames, IM_ARRAYSIZE(languageNames)))
            runtime.utility.setSystemLanguage(static_cast<std::uint32_t>(language));
        if (ImGui::Button("Mount UMD")) runtime.mountUmd(std::filesystem::u8path(runtime.umdPath.data()));
        ImGui::SameLine();
        ImGui::BeginDisabled(!runtime.umdMounted);
        if (ImGui::Button("Load UMD program")) runtime.loadMountedUmdProgram();
        ImGui::SameLine();
        if (ImGui::Button("Unmount UMD")) runtime.unmountUmd();
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::BeginDisabled(!runtime.loaded || runtime.cpu.halted);
        if (runtime.running) {
            if (ImGui::Button(storylandUiUtf8Id("Pause").c_str())) {
                runtime.running = false;
                runtime.status = "PSP emulation paused.";
#ifdef STORYLAND_PSP_AUDIO_SDL
                runtime.audioOutput.pause(true);
#endif
            }
        } else if (ImGui::Button(storylandUiUtf8Id("Run").c_str())) runtime.resume();
        ImGui::SameLine();
        if (ImGui::Button(storylandUiUtf8Id("Step").c_str())) {
            runtime.running = false;
            if (runtime.stepOne()) runtime.status = "Executed one PSP instruction.";
        }
        ImGui::EndDisabled();
        ImGui::InputText("Pause at address (hex)", runtime.breakpointText.data(), runtime.breakpointText.size(),
            ImGuiInputTextFlags_CharsHexadecimal);
        ImGui::SameLine();
        if (ImGui::Button("Add or remove pause point") && runtime.breakpointText[0]) {
            const auto address = std::uint32_t(std::strtoul(runtime.breakpointText.data(), nullptr, 16));
            if (!runtime.breakpoints.erase(address)) runtime.breakpoints.insert(address);
        }
        if (!runtime.status.empty()) ImGui::TextWrapped("%s", runtime.status.c_str());
        if (runtime.loaded) {
            ImGui::Text("Developer LED bits: %02X", unsigned(runtime.gpiGpo.ledBits()));
            ImGui::Text("PC %08X  |  Instructions %llu", runtime.cpu.pc,
                static_cast<unsigned long long>(runtime.cpu.instructions));
            ImGui::Columns(2, "PspCpuColumns", false);
            ImGui::TextUnformatted(storylandUiUtf8("Instructions (click to add or remove a pause point)").c_str());
            ImGui::BeginChild("PspInstructions", ImVec2(0, 0), true, ImGuiWindowFlags_HorizontalScrollbar);
            const std::uint32_t first = runtime.cpu.pc >= 32 ? runtime.cpu.pc - 32 : 0;
            for (unsigned i = 0; i < 17; ++i) {
                const std::uint32_t address = first + i * 4u;
                std::uint32_t word = 0;
                char label[96];
                if (runtime.bus.read32(address, word))
                    std::snprintf(label, sizeof(label), "%c %08X  %08X  %s", runtime.breakpoints.count(address) ? '*' : ' ',
                        address, word, storylandPspInstructionName(word));
                else std::snprintf(label, sizeof(label), "%c %08X  [no memory]", runtime.breakpoints.count(address) ? '*' : ' ', address);
                if (ImGui::Selectable(label, address == runtime.cpu.pc)) {
                    if (!runtime.breakpoints.erase(address)) runtime.breakpoints.insert(address);
                }
            }
            ImGui::EndChild();
            ImGui::NextColumn();
            ImGui::TextUnformatted(storylandUiUtf8("Registers").c_str());
            ImGui::BeginChild("PspRegisters", ImVec2(0, 0), true);
            for (unsigned i = 0; i < runtime.cpu.gpr.size(); ++i)
                ImGui::Text("r%-2u  %08X", i, runtime.cpu.gpr[i]);
            ImGui::Text("HI   %08X", runtime.cpu.hi);
            ImGui::Text("LO   %08X", runtime.cpu.lo);
            ImGui::EndChild();
            ImGui::Columns(1);
        }
    } else {
        runtime.controller.advanceTo(runtime.kernel.virtualCycles);
        runtime.controller.setHostState(0, 128, 128);
    }
    ImGui::End();
}
