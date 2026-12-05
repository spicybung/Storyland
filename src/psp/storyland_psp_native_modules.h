#pragma once

#include "storyland_psp_guest_call.h"
#include "storyland_psp_module.h"
#include "storyland_psp_module_exports.h"
#include "storyland_psp_prx_compression.h"
#include "storyland_psp_prx_decrypt.h"
#include "storyland_psp_thread.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

// Experimental user-partition module loading. The reservations cover image
// segments and modeled thread stacks; arbitrary guest-managed heap ranges are
// not known. Never treats unknown encryption, linking or lifecycle as success.
class StorylandPspNativeModules {
public:
    enum class Result { Unhandled, Completed, GuestCall, Failed };

    void reset() { modules_.clear(); nextId_ = 0x20000000u; pendingId_ = pendingStatus_ = 0; pendingStop_ = false; }
    bool pending() const { return pendingId_ != 0; }

    template<class Io>
    Result call(const StorylandPspImport& imported, StorylandPspCpu& cpu, StorylandPspBus& bus,
                const Io& io, StorylandPspElfImage& image, const StorylandPspExperimentalKernel& kernel,
                StorylandPspGuestCall& guestCall, bool callbackActive, std::string& error,
                const std::function<bool(std::uint32_t, std::uint32_t)>& externalRefs = {}) {
        if (imported.library != "ModuleMgrForUser") return Result::Unhandled;
        if (imported.nid == 0xb7f46618u) return load(cpu, bus, io, image, kernel, error);
        if (imported.nid == 0x50f0c1ecu) return lifecycle(cpu, bus, kernel, guestCall, callbackActive, false, error);
        if (imported.nid == 0xd1ff982au) return lifecycle(cpu, bus, kernel, guestCall, callbackActive, true, error);
        if (imported.nid == 0x2e0911aau) return unload(cpu, bus, image, kernel, guestCall, callbackActive, externalRefs, error);
        return Result::Unhandled;
    }

    bool complete(StorylandPspCpu& cpu, StorylandPspBus& bus, std::uint32_t result, std::string& error) {
        if (!pending()) { error = "Unexpected PSP module lifecycle return."; return false; }
        auto* module = find(pendingId_);
        if (!module || (pendingStatus_ && !bus.write32(pendingStatus_, result))) {
            error = "Cannot complete PSP module lifecycle call."; return false;
        }
        if (pendingStop_) {
            if (result & 0x80000000u) {
                error = "Negative PSP module stop return is not implemented."; return false;
            }
            if (result == 0) {
                module->started = false;
                module->stopped = true;
            }
            cpu.gpr[2] = result == 1 ? 0x80020136u : result;
        } else {
            if (result != 0) {
                error = "PSP module start returned a nonresident or failure status; unload is not implemented."; return false;
            }
            module->started = true;
            cpu.gpr[2] = pendingId_;
        }
        pendingId_ = pendingStatus_ = 0;
        pendingStop_ = false;
        error.clear();
        return true;
    }

private:
    struct Module {
        std::uint32_t id = 0, start = 0, stop = 0, gp = 0;
        bool started = false, stopped = false;
        bool passiveHleOnly = false;
        std::vector<StorylandPspElfSegment> segments;
        std::vector<StorylandPspModuleExport> exports;
    };
    Module* find(std::uint32_t id) {
        for (auto& module : modules_) if (module.id == id) return &module;
        return nullptr;
    }

    template<class Io>
    Result load(StorylandPspCpu& cpu, StorylandPspBus& bus, const Io& io,
                StorylandPspElfImage& image, const StorylandPspExperimentalKernel& kernel,
                std::string& error) {
        if (pending() || modules_.size() >= 32 || nextId_ >= 0x30000000u || cpu.gpr[5]) {
            error = "Unsupported PSP module load flags or state."; return Result::Failed;
        }
        if (cpu.gpr[6]) {
            std::uint32_t size = 0, text = 0, data = 0, flags = 0, positionAndAccess = 0;
            const auto options = cpu.gpr[6];
            if (options > 0xffffffebu || !bus.read32(options, size) || !bus.read32(options + 4, text) ||
                !bus.read32(options + 8, data) || !bus.read32(options + 12, flags) ||
                !bus.read32(options + 16, positionAndAccess) || size != 20 || text != 2 || data != 2 ||
                (positionAndAccess & 0xffffu) != 0x0100u) {
                error = "Unsupported PSP module load options."; return Result::Failed;
            }
            // Commercial software can leave the option flags and reserved bytes
            // uninitialized. The supported low-position user allocation does not
            // depend on them; this is also how established PSP emulators load it.
            (void)flags;
        }
        std::vector<std::uint8_t> headerBytes;
        if (!io.peek(cpu.gpr[4], 0x190u, headerBytes, error)) return Result::Failed;
        StorylandPspModuleHeader header;
        if (!storylandPspInspectModuleHeader(headerBytes, header, error)) return Result::Failed;
        const std::uint64_t size = std::uint64_t(header.encodedSize) + (header.sceWrapper ? 0x40u : 0u);
        if (size > 32u * 1024u * 1024u) { error = "PSP module exceeds the file size limit."; return Result::Failed; }
        std::vector<std::uint8_t> encrypted;
        if (!io.peek(cpu.gpr[4], std::size_t(size), encrypted, error)) return Result::Failed;
        if (encrypted.size() != size) { error = "PSP module file is truncated."; return Result::Failed; }
        std::vector<std::uint8_t> compressed, elf;
        if (!storylandPspDecryptPrx3Ace4Dce(encrypted, compressed, error) ||
            !storylandPspInflatePrxGzip(compressed, header.decodedSize, elf, error)) return Result::Failed;

        // Stage once at the conventional base to discover the segment ranges.
        StorylandPspBus probe;
        StorylandPspElfImage layout;
        constexpr std::uint32_t origin = 0x08804000u;
        if (!storylandPspLoadRelocatable(elf, probe, layout, error, origin, true)) return Result::Failed;
        std::vector<StorylandPspElfSegment> occupied = image.segments;
        if (kernel.rootStackTop > kernel.rootStackBottom)
            occupied.push_back({kernel.rootStackBottom, 0, kernel.rootStackTop - kernel.rootStackBottom, 0, 0});
        for (const auto& thread : kernel.threads)
            if (!thread.deleted && thread.stackTop > thread.stackBottom)
                occupied.push_back({thread.stackBottom, 0, thread.stackTop - thread.stackBottom, 0, 0});
        const auto ramEnd = std::uint64_t(StorylandPspBus::RamBase) + StorylandPspBus::RamSize;
        std::uint32_t selected = 0;
        for (std::uint64_t base = origin; base < ramEnd; base += 0x1000u) {
            bool free = true;
            for (const auto& segment : layout.segments) {
                if (segment.address < origin) { free = false; break; }
                const std::uint64_t begin = base + (segment.address - origin);
                const std::uint64_t end = begin + segment.memorySize;
                if (end > ramEnd) { free = false; break; }
                for (const auto& used : occupied) {
                    const auto usedBegin = std::uint64_t(used.address & 0x1fffffffu);
                    if (begin < usedBegin + used.memorySize && usedBegin < end) { free = false; break; }
                }
                if (!free) break;
                for (std::uint64_t at = begin; at < end; ++at) {
                    std::uint8_t byte = 0;
                    if (!bus.read8(std::uint32_t(at), byte) || byte) { free = false; break; }
                }
                if (!free) break;
            }
            if (free) { selected = std::uint32_t(base); break; }
        }
        if (!selected) { error = "No known-unused PSP RAM can hold the module."; return Result::Failed; }
        StorylandPspBus staged = bus;
        StorylandPspElfImage stagedImage = image, moduleImage;
        if (!storylandPspLoadAdditionalModule(elf, staged, selected, occupied, moduleImage, error)) return Result::Failed;
        if (!moduleImage.moduleInfoAddress || moduleImage.moduleInfoAddress > 0xffffffdfu) {
            error = "PSP module has no supported module information."; return Result::Failed;
        }
        std::vector<StorylandPspModuleExport> exports;
        if (!storylandPspReadModuleExports(staged, moduleImage, moduleImage.moduleInfoAddress + 32u, exports, error))
            return Result::Failed;
        Module module;
        module.id = nextId_;
        module.gp = moduleImage.initialGp;
        for (const auto& entry : exports) {
            if (entry.library != "syslib" || entry.variable) continue;
            if (entry.nid == 0xd632acdbu) module.start = entry.address;
            if (entry.nid == 0xcee8593cu) module.stop = entry.address;
        }
        for (const auto address : {module.start, module.stop}) {
            if (!address) continue;
            bool executable = false;
            for (const auto& segment : moduleImage.segments) {
                if ((segment.flags & 1u) && address >= segment.address &&
                    std::uint64_t(address) + 4u <= std::uint64_t(segment.address) + segment.fileSize)
                    executable = true;
            }
            if (!executable) {
                error = "PSP module lifecycle entry is outside file-backed executable code."; return Result::Failed;
            }
        }
        if (!module.start && moduleImage.entryPoint) {
            error = "PSP module has an entry point without a supported module_start export."; return Result::Failed;
        }
        module.passiveHleOnly = !module.start && !module.stop;
        for (const auto& entry : exports)
            if (!entry.variable && entry.library != "sceMpeg") module.passiveHleOnly = false;
        module.segments = moduleImage.segments;
        // All sceMpeg calls must share one implementation: HLE context handles
        // and ring state cannot be consumed by the native module's exports.
        // Preserve even unsupported NIDs so the dispatcher reports them rather
        // than crossing into the native module with incompatible state.
        const auto bindGuestExports = [&](StorylandPspElfImage& target,
                                          const std::vector<StorylandPspModuleExport>& candidates) {
            std::vector<StorylandPspModuleExport> guestExports;
            for (const auto& entry : candidates)
                if (entry.library != "sceMpeg") guestExports.push_back(entry);
            return storylandPspBindModuleExports(staged, target, guestExports, error);
        };
        for (const auto& earlier : modules_)
            if (!bindGuestExports(moduleImage, earlier.exports)) return Result::Failed;
        if (!bindGuestExports(stagedImage, exports)) return Result::Failed;
        stagedImage.imports.insert(stagedImage.imports.end(), moduleImage.imports.begin(), moduleImage.imports.end());
        stagedImage.segments.insert(stagedImage.segments.end(), moduleImage.segments.begin(), moduleImage.segments.end());
        module.exports = std::move(exports);
        modules_.push_back(std::move(module));
        ++nextId_;
        bus = std::move(staged);
        image = std::move(stagedImage);
        cpu.returnFromHostFunction(modules_.back().id);
        error.clear();
        return Result::Completed;
    }

    Result unload(StorylandPspCpu& cpu, StorylandPspBus& bus, StorylandPspElfImage& image,
                  const StorylandPspExperimentalKernel& kernel, const StorylandPspGuestCall& guestCall,
                  bool callbackActive, const std::function<bool(std::uint32_t, std::uint32_t)>& externalRefs,
                  std::string& error) {
        const auto id = cpu.gpr[4];
        auto module = std::find_if(modules_.begin(), modules_.end(),
                                   [id](const Module& candidate) { return candidate.id == id; });
        if (module == modules_.end()) { error = "Unknown PSP module unload ID."; return Result::Failed; }
        if (!module->stopped) { error = "Unloading a PSP module before stopping it is not implemented."; return Result::Failed; }
        // Only support modules whose native entry points and exports were never
        // linked. sceMpeg exports use the independently managed HLE service.
        if (!module->passiveHleOnly || pending() || guestCall.active() || callbackActive || !externalRefs) {
            error = "Unloading a linked or active PSP module is not implemented."; return Result::Failed;
        }
        const auto inModule = [&](std::uint32_t address) {
            const auto physical = std::uint64_t(address & 0x1fffffffu);
            for (const auto& segment : module->segments) {
                const auto begin = std::uint64_t(segment.address & 0x1fffffffu);
                if (physical >= begin && physical < begin + segment.memorySize) return true;
            }
            return false;
        };
        const auto contextReferencesModule = [&](const StorylandPspCpu& context) {
            if (inModule(context.pc)) return true;
            for (const auto value : context.gpr) if (inModule(value)) return true;
            return false;
        };
        if (contextReferencesModule(cpu) ||
            (kernel.rootContextAvailable && !kernel.rootFinished &&
             kernel.currentThreadId != kernel.rootThreadId && contextReferencesModule(kernel.rootContext))) {
            error = "A live PSP thread still references the module."; return Result::Failed;
        }
        for (const auto& thread : kernel.threads) {
            if (thread.started && !thread.finished && !thread.deleted && thread.id != kernel.currentThreadId &&
                contextReferencesModule(thread.context)) {
                error = "A live PSP thread still references the module."; return Result::Failed;
            }
        }
        for (const auto& segment : module->segments) {
            if (!bus.canAccessRamRange(segment.address, segment.memorySize) ||
                externalRefs(segment.address, segment.memorySize)) {
                error = "A PSP device or callback may still reference the module."; return Result::Failed;
            }
        }
        // Do not reclaim, unmap or overwrite the guest module's segments yet.
        // Host-side callbacks and other guest pointers may outlive its module
        // ID; retaining both the image reservations and bytes until reset
        // prevents reuse and dangling references. Native linked modules remain
        // unsupported by this bounded deferred-reclamation path.
        (void)image;
        modules_.erase(module);
        cpu.returnFromHostFunction(0);
        error.clear();
        return Result::Completed;
    }

    Result lifecycle(StorylandPspCpu& cpu, StorylandPspBus& bus, const StorylandPspExperimentalKernel& kernel,
                     StorylandPspGuestCall& guestCall, bool callbackActive, bool stopping, std::string& error) {
        auto* module = find(cpu.gpr[4]);
        const auto options = cpu.gpr[8];
        if (!module || pending() || callbackActive || guestCall.active() ||
            (cpu.gpr[5] && !bus.canAccessRamRange(cpu.gpr[6], cpu.gpr[5])) ||
            (cpu.gpr[7] && ((cpu.gpr[7] & 3u) || !bus.canAccessRamRange(cpu.gpr[7], 4)))) {
            error = "Unsupported PSP module lifecycle arguments or state."; return Result::Failed;
        }
        if (stopping && !module->started) {
            cpu.returnFromHostFunction(module->stopped ? 0x80020135u : 0x80020134u);
            error.clear(); return Result::Completed;
        }
        if (!stopping && (module->started || module->stopped)) {
            error = "Restarting an already started PSP module is not implemented."; return Result::Failed;
        }
        std::uint32_t stackSize = 4096;
        if (options) {
            std::uint32_t size = 0, partition = 0, priority = 0, attributes = 0;
            if (options > 0xffffffebu || !bus.read32(options, size) || !bus.read32(options + 4, partition) ||
                !bus.read32(options + 8, stackSize) || !bus.read32(options + 12, priority) ||
                !bus.read32(options + 16, attributes) || size != 20 || (partition != 0 && partition != 2) ||
                stackSize < 512 || stackSize > StorylandPspBus::RamSize ||
                (priority && (priority < 8 || priority > 119)) || attributes) {
                error = "Unsupported PSP module start options."; return Result::Failed;
            }
        }
        const auto entry = stopping ? module->stop : module->start;
        if (!entry) {
            if (cpu.gpr[7] && !bus.write32(cpu.gpr[7], 0)) {
                error = "Cannot write PSP module lifecycle status."; return Result::Failed;
            }
            module->started = !stopping;
            module->stopped = stopping;
            cpu.returnFromHostFunction(stopping ? 0 : module->id);
            error.clear();
            return Result::Completed;
        }
        std::uint32_t stackBottom = 0, stackTop = 0;
        if (kernel.currentThreadId == kernel.rootThreadId) {
            stackBottom = kernel.rootStackBottom; stackTop = kernel.rootStackTop;
        } else {
            for (const auto& thread : kernel.threads)
                if (thread.id == kernel.currentThreadId && !thread.deleted) {
                    stackBottom = thread.stackBottom; stackTop = thread.stackTop; break;
                }
        }
        const std::uint32_t callerStack = cpu.gpr[29];
        if (callerStack < 16 || callerStack > stackTop) {
            error = "The cooperative PSP module start stack is too small."; return Result::Failed;
        }
        const std::uint32_t callbackStack = (callerStack - 16u) & ~15u;
        if (callbackStack < stackBottom || callbackStack - stackBottom < stackSize ||
            !bus.canAccessRamRange(callbackStack - stackSize, stackSize)) {
            error = "The cooperative PSP module start stack is too small."; return Result::Failed;
        }
        const auto id = module->id, status = cpu.gpr[7];
        if (!guestCall.start(cpu, bus, kernel.currentThreadId, entry,
                             {cpu.gpr[5], cpu.gpr[6], 0}, error)) return Result::Failed;
        cpu.gpr[28] = module->gp;
        cpu.gpr[29] = callbackStack;
        pendingId_ = id;
        pendingStatus_ = status;
        pendingStop_ = stopping;
        error.clear();
        return Result::GuestCall;
    }

    std::vector<Module> modules_;
    std::uint32_t nextId_ = 0x20000000u, pendingId_ = 0, pendingStatus_ = 0;
    bool pendingStop_ = false;
};
