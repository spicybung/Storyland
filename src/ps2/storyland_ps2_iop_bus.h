#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>
#include "src/ps2/storyland_ps2_sif.h"
#include "src/ps2/storyland_ps2_iop_intc.h"
#include "src/ps2/storyland_ps2_spu2.h"
#include "src/ps2/storyland_ps2_iop_cache.h"
#include "src/ps2/storyland_ps2_iop_timers.h"
#include "src/ps2/storyland_ps2_cdvd_diagnostic.h"

// The IOP has a separate 2 MiB RAM; it is not the EE's 32 MiB main RAM.
// Device ranges are deliberately left unsupported until their hardware exists.
class StorylandPs2IopBus {
public:
    static constexpr std::size_t RamSize = 2u * 1024u * 1024u;
    static constexpr std::size_t BiosSize = 4u * 1024u * 1024u;

    StorylandPs2IopBus() : ram_(RamSize, 0), bios_(BiosSize, 0) {}
    void attachSif(StorylandPs2Sif* sif) { sif_ = sif; }
    void setCxd9611Enabled(bool enabled) { cxd9611Enabled_ = enabled; }

    void reset() {
        std::fill(ram_.begin(), ram_.end(), std::uint8_t(0));
        spu2_.reset();
        cdvdDiagnostic_.reset();
        intc_.reset();
        post2Value_ = 0;
        post2Writes_ = 0;
        deviceBase_ = {0x1e000000u, 0, 0x1e000000u, 0x1e000000u, 0x14000000u};
        deviceDelay_.fill(0);
        commonDelay_ = 0;
        expansionBase_ = 0x1e000000u;
        scratchpad_.fill(0);
        scratchpadEnabled_.fill(false);
        dmaPriority_ = 0x07777777u;
        dmaPriority2_ = 0;
        dmaPriority2Written_ = false;
        dmaGlobalEnableKnown_ = false;
        dmaGlobalEnable_ = false;
        psxCacheReadbackDiagnostics_ = false;
        dmaInterruptControlCleared_ = false;
        dmaInterruptControl2Cleared_ = false;
        firewireDmaPrioritiesDisabled_ = false;
        dmaChannels_.fill(DmaChannel{});
        dmaTagBlockCount_.fill(0);
        dmaTagBlockCountKnown_.fill(false);
        timers_.reset();
        timerClockDiagnostics_ = false;
        dev9RevisionKnown_ = false;
        dev9Revision_ = 0;
        cache_.reset();
        ramConfigurationSet_ = false;
    }
    bool loadBios(const std::vector<std::uint8_t>& image) {
        if (image.size() != BiosSize) return false;
        bios_ = image;
        biosLoaded_ = true;
        return true;
    }
    bool biosLoaded() const { return biosLoaded_; }
    // The EE bridge maps the same IOP RAM allocation, not a shadow copy.
    // Only a range entirely within the physical 2 MiB is exposed.
    const std::uint8_t* ramForEe(std::size_t offset,std::size_t count) const {
        if(offset>RamSize || count>RamSize-offset)return nullptr;
        return ram_.data()+offset;
    }
    std::uint8_t* ramForEe(std::size_t offset,std::size_t count) {
        if(offset>RamSize || count>RamSize-offset)return nullptr;
        return ram_.data()+offset;
    }
    // POST2 is write-only. Its full hardware purpose is uncertain; expose the
    // observed value for diagnostics without inventing a readback or side effect.
    std::uint8_t post2Value() const { return post2Value_; }
    std::uint64_t post2Writes() const { return post2Writes_; }
    StorylandPs2IopIntc& intc() { return intc_; }
    const StorylandPs2IopIntc& intc() const { return intc_; }
    StorylandPs2Spu2& spu2() { return spu2_; }
    const StorylandPs2Spu2& spu2() const { return spu2_; }
    StorylandPs2IopCache& cache() { return cache_; }
    const StorylandPs2IopCache& cache() const { return cache_; }
    void setCdvdIdleDiagnosticEnabled(bool enabled) { cdvdIdleDiagnosticEnabled_ = enabled; }

    // The cold-reset value of DMACEN has not been verified on PS2 hardware.
    // This explicit override is intended for diagnostic runs after reset.
    // It does not implement any DMA channel or transfer.
    void setDmaGlobalEnableForDiagnostics(bool enabled) {
        dmaGlobalEnable_ = enabled;
        dmaGlobalEnableKnown_ = true;
    }
    void setPsxCacheReadbackForDiagnostics(bool enabled) { psxCacheReadbackDiagnostics_ = enabled; }
    bool dmaInterruptControlDisabled() const { return dmaInterruptControlCleared_; }
    bool dmaInterruptControl2Disabled() const { return dmaInterruptControl2Cleared_; }
    bool firewireDmaPrioritiesDisabled() const { return firewireDmaPrioritiesDisabled_; }
    // Board selection is external to the BIOS. High-byte readback is a
    // diagnostic zero; only the low eight revision/type bits are documented.
    bool setDev9RevisionForDiagnostics(std::uint8_t revision) {
        if (revision != 0x30u && revision != 0x31u) return false;
        dev9Revision_ = revision;
        dev9RevisionKnown_ = true;
        return true;
    }
    // One tick per interpreted instruction is diagnostic, not PS2 timing.
    void setTimerClockForDiagnostics(bool enabled) { timerClockDiagnostics_ = enabled; }
    void tickTimersForDiagnostics(std::uint32_t cycles) {
        if (!timerClockDiagnostics_) return;
        const auto interrupts = timers_.tick(cycles);
        if (!interrupts) return;
        for (unsigned irq = 0; irq < 32; ++irq)
            if (interrupts & (std::uint32_t(1) << irq)) intc_.raise(irq);
    }

    // An unaligned DEV8 base has undocumented decoding and is not claimed.
    // Recognition of its address range does not implement a peripheral there.
    bool isExpansionAddress(std::uint32_t address) const {
        if (address >= 0xc0000000u || (address >= 0x20000000u && address < 0x80000000u)) return false;
        const unsigned sizeLog2 = (deviceDelay_[5] >> 16u) & 31u;
        if (sizeLog2 > 27u) return false;
        const std::uint64_t size = std::uint64_t(1) << sizeLog2;
        if ((std::uint64_t(expansionBase_) & (size - 1u)) != 0) return false;
        const std::uint64_t physical = physicalAddress(address);
        return physical >= expansionBase_ && physical < std::uint64_t(expansionBase_) + size;
    }

    bool isUnsupportedDeviceAddress(std::uint32_t address) const {
        // IOP cache and scratchpad control are not ordinary unmapped memory.
        // Report their lack of emulation rather than silently looping in an
        // emulated bus-error exception during BIOS startup.
        if (address >= 0xfffe0130u && address < 0xfffe0148u) return true;
        if (address >= 0xc0000000u) return false;
        const std::uint32_t physical = physicalAddress(address);
        if (ramConfigurationSet_ && physical >= RamSize && physical < 0x00800000u) return true;
        return (physical >= 0x1d000000u && physical < 0x1d010000u) ||
               (physical >= 0x1f000000u && physical < 0x1fc00000u);
    }
    bool read8(std::uint32_t address, std::uint8_t& value) const {
        if (address < 0xc0000000u && dev9RevisionKnown_) {
            const auto physical = physicalAddress(address);
            if (physical == 0x1f80146eu) { value = dev9Revision_; return true; }
            if (physical == 0x1f80146fu) { value = 0; return true; }
        }
        if (cdvdIdleDiagnosticEnabled_ && address < 0xc0000000u &&
            cdvdDiagnostic_.read8(physicalAddress(address), value)) return true;
        return read(address, value);
    }
    bool read16(std::uint32_t address, std::uint16_t& value) const {
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f80146eu && dev9RevisionKnown_) {
            value = dev9Revision_;
            return true;
        }
        if (address < 0xc0000000u && isTimerAddress(physicalAddress(address))) {
            std::uint32_t next = 0;
            if (!timers_.read(physicalAddress(address), next, timerClockDiagnostics_)) return false;
            value = static_cast<std::uint16_t>(next);
            return true;
        }
        if (address < 0xc0000000u && spu2_.read16(physicalAddress(address), value)) return true;
        return read(address, value);
    }
    bool read32(std::uint32_t address, std::uint32_t& value) const {
        if (address < 0xc0000000u && isTimerAddress(physicalAddress(address)))
            return timers_.read(physicalAddress(address), value, timerClockDiagnostics_);
        if (address == 0xfffe0130u) {
            return psxCacheReadbackDiagnostics_ && cache_.psxStyleControlReadForDiagnostics(value);
        }
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f801578u) {
            if (!dmaGlobalEnableKnown_) return false;
            value = dmaGlobalEnable_ ? 1u : 0u;
            return true;
        }
        if (address < 0xc0000000u) {
            const auto physical = physicalAddress(address);
            if (physical >= 0x1f801560u && physical <= 0x1f801568u && !(physical & 3u)) {
                const auto index = (physical - 0x1f801560u) / 4u;
                if (!dmaTagBlockCountKnown_[index]) return false;
                value = dmaTagBlockCount_[index];
                return true;
            }
        }
        if (address < 0xc0000000u) {
            unsigned index = 0, reg = 0;
            if (dmaChannelAddress(physicalAddress(address), index, reg)) {
                const auto& channel = dmaChannels_[index];
                if (!(channel.known & (1u << reg))) return false;
                value = channel.registers[reg];
                return true;
            }
        }
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f8010f0u) {
            value = dmaPriority_;
            return true;
        }
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f801570u && dmaPriority2Written_) {
            value = dmaPriority2_;
            return true;
        }
        const int baseIndex = address < 0xc0000000u ? ssbusBaseIndex(physicalAddress(address)) : -1;
        if (baseIndex >= 0) {
            value = deviceBase_[std::size_t(baseIndex)];
            return true;
        }
        if (address < 0xc0000000u && intc_.read32(physicalAddress(address), value)) return true;
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f801004u) {
            value = expansionBase_;
            return true;
        }
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f801020u) {
            value = commonDelay_;
            return true;
        }
        const int delayIndex = address < 0xc0000000u ? ssbusDelayIndex(physicalAddress(address)) : -1;
        if (delayIndex >= 0) {
            value = deviceDelay_[std::size_t(delayIndex)];
            return true;
        }
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f801450u) {
            // ICFG bit 3 reports PS1 mode; this backend starts in PS2 mode.
            // Other bits follow PCSX2's zeroed reset backing and are not yet
            // established as hardware-accurate.
            value = 0;
            return true;
        }
        if (address < 0xc0000000u && sif_ && sif_->readIop32(physicalAddress(address), value)) return true;
        return read(address, value);
    }
    bool write8(std::uint32_t address, std::uint8_t value) {
        if (cdvdIdleDiagnosticEnabled_ && address < 0xc0000000u &&
            cdvdDiagnostic_.write8(physicalAddress(address), value)) return true;
        if (address < 0xc0000000u && isExpansionAddress(address) && physicalAddress(address) == expansionBase_ + 0x70u) {
            post2Value_ = value;
            ++post2Writes_;
            return true;
        }
        return write(address, value);
    }
    bool write16(std::uint32_t address, std::uint16_t value) {
        if (address < 0xc0000000u && isTimerAddress(physicalAddress(address))) {
            const auto physical = physicalAddress(address);
            // Halfword writes to the 32-bit timer count/target need further study.
            if (physical >= 0x1f801480u && (physical & 15u) != 4u) return false;
            return timers_.write(physical, value);
        }
        if (address < 0xc0000000u && spu2_.write16(physicalAddress(address), value)) return true;
        if(cxd9611Enabled_ && !(address&1u) && address<0xc0000000u &&
           physicalAddress(address)>=0x1f801470u && physicalAddress(address)<=0x1f80147eu)return true;
        return write(address, value);
    }
    bool write32(std::uint32_t address, std::uint32_t value) {
        if (address < 0xc0000000u && isTimerAddress(physicalAddress(address)))
            return timers_.write(physicalAddress(address), value);
        if (address == 0xfffe0130u) return cache_.configure(value, psxCacheReadbackDiagnostics_);
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f801578u) {
            // Bits 31:1 are read-only zero. Channel execution remains unsupported.
            dmaGlobalEnable_ = (value & 1u) != 0;
            dmaGlobalEnableKnown_ = true;
            return true;
        }
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f8010f4u) {
            // A zero write disables per-channel and master enables and clears
            // the force/bus-error bit; it does not clear latched completion
            // flags. Those flags and DMA transfers are not implemented yet, so
            // reads and nonzero writes still stop rather than inventing them.
            if (value != 0) return false;
            dmaInterruptControlCleared_ = true;
            return true;
        }
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f801574u) {
            // Disable the documented tag and channel interrupt enables.
            // Completion flags persist and remain unimplemented.
            if (value != 0) return false;
            dmaInterruptControl2Cleared_ = true;
            return true;
        }
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f8015f0u) {
            // IOPBOOT configures the three i.Link DMA priorities to 7 with
            // their channel enables clear. Actual i.Link DMA is unsupported.
            if (value != 0x777u) return false;
            firewireDmaPrioritiesDisabled_ = true;
            return true;
        }
        if (address < 0xc0000000u) {
            const auto physical = physicalAddress(address);
            if (physical >= 0x1f801560u && physical <= 0x1f801568u && !(physical & 3u)) {
                const auto index = (physical - 0x1f801560u) / 4u;
                dmaTagBlockCount_[index] = value & 0x00ffffffu;
                dmaTagBlockCountKnown_[index] = true;
                return true;
            }
        }
        if (address < 0xc0000000u) {
            unsigned index = 0, reg = 0;
            if (dmaChannelAddress(physicalAddress(address), index, reg)) {
                // No transfer is claimed: only stopped CHCR can be written.
                if (reg == 2 && value != 0) return false;
                if (reg == 0 || reg == 3) value &= 0x00ffffffu;
                auto& channel = dmaChannels_[index];
                channel.registers[reg] = value;
                channel.known |= 1u << reg;
                return true;
            }
        }
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f801450u) {
            // The experimental PS2-mode control state currently reads zero.
            // A zero write preserves that state; nonzero control/reset changes
            // need the missing SIF reset and mode behavior and are rejected.
            return value == 0;
        }
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f801060u) {
            // The retail SCPH-39001 configures its 2 MiB RAM this way. Other
            // controller modes, timing and mirror behavior remain unknown.
            if (value != 0x8000283du) return false;
            ramConfigurationSet_ = true;
            return true;
        }
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f8010f0u) {
            // Priority and enable settings are retained; channel registers and
            // actual DMA transfers remain unsupported and still stop the CPU.
            dmaPriority_ = value;
            return true;
        }
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f801570u) {
            // High nibble and reset value are undocumented; stop rather than
            // manufacture behavior when those bits or the power-on state matter.
            if (value & 0xf0000000u) return false;
            dmaPriority2_ = value;
            dmaPriority2Written_ = true;
            return true;
        }
        if (address == 0xfffe0140u || address == 0xfffe0144u) {
            // Only the two mappings configured by the retail SCPH-39001 BIOS
            // are understood. Reject other settings until remapping and cache
            // mode interactions can be implemented rather than guessed.
            const std::size_t bank = address == 0xfffe0144u ? 0 : 1;
            if (value != 0x1f800000u + std::uint32_t(bank * ScratchpadBankSize)) return false;
            scratchpadEnabled_[bank] = true;
            return true;
        }
        const int baseIndex = address < 0xc0000000u ? ssbusBaseIndex(physicalAddress(address)) : -1;
        if (baseIndex >= 0) {
            // Device remapping and timings are not yet connected to these
            // registers. Configured but unsupported peripherals still fault.
            const std::uint32_t bits = value & 0x1fffffffu;
            deviceBase_[std::size_t(baseIndex)] = baseIndex == 1 ? bits :
                (baseIndex == 4 ? (0x14000000u | (value & 0x03ffffffu)) : (bits | 0x1e000000u));
            return true;
        }
        if (address < 0xc0000000u && isExpansionAddress(address) && physicalAddress(address) == expansionBase_ + 0x70u) {
            post2Value_ = std::uint8_t(value);
            ++post2Writes_;
            return true;
        }
        if (address < 0xc0000000u && intc_.write32(physicalAddress(address), value)) return true;
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f801004u) {
            // PS2 SSBUS DEV8 expansion base: bits 28-25 are fixed to 0xF.
            // The expansion peripheral itself has not yet been implemented.
            expansionBase_ = 0x1e000000u | (value & 0x01ffffffu);
            return true;
        }
        if (address < 0xc0000000u && physicalAddress(address) == 0x1f801020u) {
            // Common SSBUS delay fields occupy bits 0-17. This stores the
            // settings but does not yet apply them to bus timing.
            commonDelay_ = value & 0x0003ffffu;
            return true;
        }
        const int delayIndex = address < 0xc0000000u ? ssbusDelayIndex(physicalAddress(address)) : -1;
        if (delayIndex >= 0) {
            // PS2 IOP SSBUS configuration storage only. Reserved bits 21-23
            // read zero; bit 28 is a status bit, not ordinary writable state.
            // Bus timings, device range changes and status events are not modeled.
            deviceDelay_[std::size_t(delayIndex)] = value & 0xef1fffffu;
            return true;
        }
        if (address < 0xc0000000u && sif_ && sif_->writeIop32(physicalAddress(address), value)) return true;
        return write(address, value);
    }

private:
    static bool isTimerAddress(std::uint32_t address) {
        return (address >= 0x1f801100u && address < 0x1f801130u) ||
               (address >= 0x1f801480u && address < 0x1f8014b0u);
    }
    struct DmaChannel {
        std::array<std::uint32_t, 4> registers{};
        unsigned known = 0;
    };

    static bool dmaChannelAddress(std::uint32_t address, unsigned& channel, unsigned& reg) {
        std::uint32_t offset = 0;
        if (address >= 0x1f801080u && address < 0x1f8010f0u) {
            offset = address - 0x1f801080u;
            channel = offset >> 4;
        } else if (address >= 0x1f801500u && address < 0x1f801560u) {
            offset = address - 0x1f801500u;
            channel = 7u + (offset >> 4);
        } else return false;
        const unsigned part = offset & 15u;
        if (part & 3u) return false;
        reg = part >> 2;
        // Only SPU1 and SIF0 have documented tag address registers.
        return reg < 3 || (reg == 3 && (channel == 4 || channel == 9));
    }

    static int ssbusBaseIndex(std::uint32_t address) {
        switch (address) {
        case 0x1f801400u: return 0; // Dev1: DVD ROM
        case 0x1f801404u: return 1; // Dev4: SPU1
        case 0x1f801408u: return 2; // Dev5: CDVD
        case 0x1f80140cu: return 3; // Dev8: SPU2
        case 0x1f801410u: return 4; // Dev9 I/O
        default: return -1;
        }
    }
    static int ssbusDelayIndex(std::uint32_t address) {
        switch (address) {
        case 0x1f801008u: case 0x1f80141cu: return 0; // DEV0 mirrors DEV9 I/O on PS2.
        case 0x1f80100cu: return 1;
        case 0x1f801010u: return 2;
        case 0x1f801014u: return 3;
        case 0x1f801018u: return 4;
        case 0x1f80101cu: return 5;
        case 0x1f801414u: return 6;
        case 0x1f801418u: return 7;
        case 0x1f801420u: return 8;
        default: return -1;
        }
    }
    static std::uint32_t physicalAddress(std::uint32_t address) {
        if (address >= 0x80000000u && address < 0xc0000000u) return address & 0x1fffffffu;
        return address;
    }
    bool scratchpadOffset(std::uint32_t address, std::size_t count, std::size_t& offset) const {
        // Cache-backed scratchpad is accessible through KUSEG and KSEG0,
        // not the uncached KSEG1 alias or the EE's IOP RAM bridge.
        if (address >= 0xa0000000u) return false;
        const std::uint32_t physical = physicalAddress(address);
        if (physical < 0x1f800000u || physical >= 0x1f800800u) return false;
        offset = physical - 0x1f800000u;
        const std::size_t bank = offset / ScratchpadBankSize;
        return cache_.scratchpadModeEnabled() && scratchpadEnabled_[bank] &&
            count <= ScratchpadBankSize - (offset % ScratchpadBankSize);
    }
    const std::uint8_t* dataFor(std::uint32_t address, std::size_t count) const {
        if (address >= 0x20000000u && address < 0x80000000u) return nullptr;
        if (address >= 0xc0000000u) return nullptr;
        std::size_t scratchpadIndex = 0;
        if (scratchpadOffset(address, count, scratchpadIndex)) return scratchpad_.data() + scratchpadIndex;
        const std::uint32_t physical = physicalAddress(address);
        if (ramConfigurationSet_ && physical >= RamSize && physical < 0x00800000u) return nullptr;
        if (physical < 0x00800000u) {
            const std::size_t offset = physical & (RamSize - 1u);
            if (count <= RamSize - offset) return ram_.data() + offset;
        }
        if (biosLoaded_ && physical >= 0x1fc00000u && physical < 0x20000000u) {
            const std::size_t offset = physical - 0x1fc00000u;
            if (count <= BiosSize - offset) return bios_.data() + offset;
        }
        return nullptr;
    }
    template<typename T> bool read(std::uint32_t address, T& value) const {
        if ((address & (sizeof(T) - 1u)) != 0) return false;
        const auto* bytes = dataFor(address, sizeof(T));
        if (!bytes) return false;
        T result = 0;
        for (std::size_t i = 0; i < sizeof(T); ++i) result |= T(bytes[i]) << (8u * i);
        value = result;
        return true;
    }
    template<typename T> bool write(std::uint32_t address, T value) {
        if ((address & (sizeof(T) - 1u)) != 0) return false;
        if ((address >= 0x20000000u && address < 0x80000000u) || address >= 0xc0000000u) return false;
        std::size_t scratchpadIndex = 0;
        if (scratchpadOffset(address, sizeof(T), scratchpadIndex)) {
            for (std::size_t i = 0; i < sizeof(T); ++i) scratchpad_[scratchpadIndex + i] = std::uint8_t(value >> (8u * i));
            return true;
        }
        const std::uint32_t physical = physicalAddress(address);
        if (ramConfigurationSet_ && physical >= RamSize && physical < 0x00800000u) return false;
        if (physical >= 0x00800000u) return false;
        const std::size_t offset = physical & (RamSize - 1u);
        if (sizeof(T) > RamSize - offset) return false;
        for (std::size_t i = 0; i < sizeof(T); ++i) ram_[offset + i] = std::uint8_t(value >> (8u * i));
        return true;
    }
    std::array<std::uint32_t, 5> deviceBase_{{0x1e000000u, 0, 0x1e000000u, 0x1e000000u, 0x14000000u}};
    static constexpr std::size_t ScratchpadBankSize = 1024;
    std::array<std::uint8_t, ScratchpadBankSize * 2> scratchpad_{};
    std::array<bool, 2> scratchpadEnabled_{};
    StorylandPs2IopCache cache_;
    std::uint32_t dmaPriority_ = 0x07777777u;
    std::uint32_t dmaPriority2_ = 0;
    bool dmaPriority2Written_ = false;
    bool dmaGlobalEnable_ = false;
    bool dmaGlobalEnableKnown_ = false;
    bool psxCacheReadbackDiagnostics_ = false;
    bool dmaInterruptControlCleared_ = false;
    bool dmaInterruptControl2Cleared_ = false;
    bool firewireDmaPrioritiesDisabled_ = false;
    std::array<DmaChannel, 13> dmaChannels_{};
    std::array<std::uint32_t, 3> dmaTagBlockCount_{};
    std::array<bool, 3> dmaTagBlockCountKnown_{};
    mutable StorylandPs2IopTimers timers_;
    bool timerClockDiagnostics_ = false;
    std::uint8_t dev9Revision_ = 0;
    bool dev9RevisionKnown_ = false;
    bool ramConfigurationSet_ = false;
    StorylandPs2CdvdDiagnostic cdvdDiagnostic_{};
    bool cdvdIdleDiagnosticEnabled_ = false;
    std::uint8_t post2Value_ = 0;
    std::uint64_t post2Writes_ = 0;
    mutable StorylandPs2IopIntc intc_;
    StorylandPs2Spu2 spu2_;
    std::vector<std::uint8_t> ram_;
    std::vector<std::uint8_t> bios_;
    // PCSX2 initializes its IOP hardware-register backing to zero on reset.
    // Hardware-specific power-on values are not yet established here.
    std::array<std::uint32_t, 9> deviceDelay_{};
    std::uint32_t commonDelay_ = 0;
    // Writable bits are initialized to zero; the cold-reset value is unverified.
    std::uint32_t expansionBase_ = 0x1e000000u;
    bool cxd9611Enabled_ = false;
    bool biosLoaded_ = false;
    StorylandPs2Sif* sif_ = nullptr;
};
