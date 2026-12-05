#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <utility>
#include <vector>

#include "src/ps2/storyland_ps2_intc.h"
#include "src/ps2/storyland_ps2_timers.h"
#include "src/ps2/storyland_ps2_gs_timing.h"
#include "src/ps2/storyland_ps2_gs.h"
#include "src/ps2/storyland_ps2_gif_dma.h"
#include "src/ps2/storyland_ps2_vif1_dma.h"
#include "src/ps2/storyland_ps2_vif1.h"
#include "src/ps2/storyland_ps2_sif.h"
#include "src/ps2/storyland_ps2_sio.h"
#include "src/ps2/storyland_ps2_iop_bus.h"
#include "src/ps2/storyland_ps2_rdram_compat.h"
#include "src/ps2/storyland_ps2_dve_compat.h"

// This bus implements the memory regions needed by the initial EE
// interpreter. Unmapped addresses and devices fail explicitly; except for the
// EE interrupt controller it does not simulate PS2 memory-mapped hardware.
class StorylandPs2Bus {
public:
    static constexpr std::size_t MainRamSize = 32u * 1024u * 1024u;
    static constexpr std::size_t ScratchpadSize = 16u * 1024u;
    static constexpr std::size_t BiosSize = 4u * 1024u * 1024u;
    static constexpr std::uint32_t ScratchpadBase = 0x70000000u;
    static constexpr std::uint32_t BiosPhysicalBase = 0x1fc00000u;

    StorylandPs2Bus() : mainRam_(MainRamSize, 0), bios_(BiosSize, 0) {}
    void attachSif(StorylandPs2Sif* sif) { sif_ = sif; }
    void attachIopBus(StorylandPs2IopBus* bus) { iopBus_ = bus; }
    void setCxd9611Enabled(bool enabled) { cxd9611Enabled_ = enabled; }
    void setRdramCompatEnabled(bool enabled) { rdramCompatEnabled_ = enabled; }
    void setDveCompatEnabled(bool enabled) { dveCompatEnabled_ = enabled; }

    // A reset clears volatile RAM but retains the loaded ROM image.
    void reset() {
        std::fill(mainRam_.begin(), mainRam_.end(), std::uint8_t(0));
        scratchpad_.fill(0);
        controlF500_ = 0;
        dmacEnable_ = 0x1201u;
        gsDisplayRegisters_.fill(0);
        sio_.reset();
        rdramCompat_.reset();
        dveCompat_.reset();
        intc_.reset();
        timers_.reset();
        gsTiming_.reset();
        gifFifo_.reset();
        gifDma_.reset();
        vif1Dma_.reset();
        vif1_.reset();
    }

    // Host diagnostics only. Guest reads mirror CSR, which is not implemented.
    bool inspectGsDisplayRegister(std::uint32_t physical,std::uint64_t& value) const {
        if(physical<0x12000000u || physical>0x120000e0u || (physical&15u))return false;
        value=gsDisplayRegisters_[(physical-0x12000000u)>>4];
        return true;
    }

    bool raiseInterrupt(unsigned source) { return intc_.raise(source); }
    bool intcInterruptPending() const { return intc_.pending(); }
    void advanceBusCycles(std::uint64_t cycles) { gsTiming_.advanceBusCycles(cycles,timers_,intc_); }
    void setGsTimingMode(StorylandPs2GsTiming::Mode mode) { gsTiming_.setMode(mode,timers_,intc_); }
    StorylandPs2GsTiming::Mode gsTimingMode() const { return gsTiming_.mode(); }
    void setHblank(bool active) { timers_.setHblank(active,intc_); }
    void setVblank(bool active) { timers_.setVblank(active); }
    void latchSbusTimerValues() { timers_.latchSbus(); }
    StorylandPs2Sio& sio() { return sio_; }
    const StorylandPs2Sio& sio() const { return sio_; }
    StorylandPs2GifFifo& gifFifo() { return gifFifo_; }
    void setGsResetHandler(std::function<void()> handler) {gsResetHandler_=std::move(handler);}
    StorylandPs2Vif1& vif1() { return vif1_; }
    const StorylandPs2Vif1& vif1() const { return vif1_; }
    bool dmacInterruptPending() const {return gifDma_.interruptPending();}
    const std::string& gifDmaError() const {return gifDma_.error();}
    const std::string& vif1DmaError() const {return vif1Dma_.error();}
    StorylandPs2Vif1Dma::Result pumpVif1Dma(unsigned budget) {
        if(dmacEnable_ & 0x10000u)
            return vif1Dma_.pending()?StorylandPs2Vif1Dma::Result::Blocked:StorylandPs2Vif1Dma::Result::Idle;
        const auto sendGif=[this](std::uint64_t first,std::uint64_t second) {
            return gifFifo_.writePath128(StorylandPs2GifFifo::Path::Path2,
                StorylandPs2GifFifo::Address,first,second);
        };
        return vif1Dma_.pump(budget,gifDma_.control(),
            [this](std::uint32_t address,std::uint64_t& low,std::uint64_t& high) {
                return read128(address,low,high);
            },
            [this,&sendGif](std::uint64_t high) {return vif1_.write64(high,sendGif);},
            [this,&sendGif](std::uint64_t low,std::uint64_t high) {return vif1_.write128(low,high,sendGif);},
            [this]() {gifDma_.signalChannelComplete(1);});
    }
    StorylandPs2GifDma::Result pumpGifDma(unsigned maxQuadwords) {
        if(dmacEnable_ & 0x10000u)
            return gifDma_.pending()?StorylandPs2GifDma::Result::Blocked:StorylandPs2GifDma::Result::Idle;
        return gifDma_.pump(maxQuadwords,
            [this](std::uint32_t address,std::uint64_t& low,std::uint64_t& high) {
                return read128(address,low,high);
            },
            [this](std::uint64_t low,std::uint64_t high) {
                return gifFifo_.write128(StorylandPs2GifFifo::Address,low,high);
            });
    }

    bool loadBios(const std::vector<std::uint8_t>& image) {
        if(image.size()!=BiosSize)return false;
        bios_=image;
        biosLoaded_=true;
        return true;
    }

    void clearBios() {
        std::fill(bios_.begin(),bios_.end(),std::uint8_t(0));
        biosLoaded_=false;
    }

    bool biosLoaded() const {return biosLoaded_;}

    // These physical ranges contain EE/IOP devices, IOP memory and related
    // hardware. This bus does not emulate them; reporting a normal bus error
    // would make unsupported devices look like real hardware exceptions.
    bool isUnsupportedDeviceAddress(std::uint32_t address) const {
        if(address>=0xc0000000u)return false;
        const std::uint32_t physical=directPhysical(address);
        return physical>=0x10000000u&&physical<BiosPhysicalBase;
    }

    // ELF load segments are restricted to main RAM, including its direct
    // kernel aliases. Validate all segments before applying any writes.
    bool canAccessRamRange(std::uint32_t address,std::size_t size) const {
        std::size_t offset=0;
        return mainRamOffset(address,size,offset);
    }

    bool loadBytes(std::uint32_t address,const std::uint8_t* bytes,std::size_t size) {
        std::size_t offset=0;
        if(!mainRamOffset(address,size,offset)||(size!=0&&!bytes))return false;
        if(size!=0)std::memcpy(mainRam_.data()+offset,bytes,size);
        return true;
    }

    bool read8(std::uint32_t address,std::uint8_t& value) const {
        if(cxd9611Enabled_ && iopBus_ && address<0xc0000000u &&
           (directPhysical(address)==0x1f80146eu || directPhysical(address)==0x1f80146fu))
            return iopBus_->read8(address,value);
        // Retail configuration has no TOOL board. Match PCSX2 1.6's reset
        // value at this byte; the physical open-bus value is unverified.
        if(address < 0xc0000000u && directPhysical(address)==0x1f803204u) {value=0;return true;}
        std::uint32_t reg=0;
        if(readHardwareWord(address,reg)) {value=std::uint8_t(reg>>(8u*(address&3u)));return true;}
        return readLittle(address,value);
    }
    bool read16(std::uint32_t address,std::uint16_t& value) const {
        if(address&1u)return false;
        if(cxd9611Enabled_ && iopBus_ && address<0xc0000000u && directPhysical(address)==0x1f80146eu)
            return iopBus_->read16(address,value);
        if(dveCompatEnabled_ && address<0xc0000000u && dveCompat_.read16(directPhysical(address),value))return true;
        std::uint32_t reg=0;
        if(readHardwareWord(address,reg)) {value=std::uint16_t(reg>>(8u*(address&3u)));return true;}
        return readLittle(address,value);
    }
    bool read32(std::uint32_t address,std::uint32_t& value) const {
        if(address < 0xc0000000u && directPhysical(address)==StorylandPs2GifFifo::StatusAddress) {value=gifFifo_.status();return true;}
        if(address < 0xc0000000u && directPhysical(address)==0x1000f520u) {value=dmacEnable_;return true;}
        if(rdramCompatEnabled_ && address < 0xc0000000u && rdramCompat_.read32(directPhysical(address),value))return true;
        if(address < 0xc0000000u && sio_.read32(directPhysical(address),value))return true;
        if(address < 0xc0000000u && directPhysical(address)==StorylandPs2GsTiming::CsrAddress) {value=gsTiming_.readCsr();return true;}
        if(address < 0xc0000000u && directPhysical(address)==0x1000f500u) {value=controlF500_;return true;}
        if(address < 0xc0000000u && sif_ && sif_->readEe32(directPhysical(address),value))return true;
        if (address < 0xc0000000u &&
            (intc_.read32(directPhysical(address),value) || timers_.read32(directPhysical(address),value) ||
             gifDma_.read32(directPhysical(address),value) || vif1Dma_.read32(directPhysical(address),value))) return true;
        return readLittle(address,value);
    }
    bool fetch32(std::uint32_t address,std::uint32_t& value) const {return readLittle(address,value);}
    bool read64(std::uint32_t address,std::uint64_t& value) const {
        if(address < 0xc0000000u && directPhysical(address)==StorylandPs2GsTiming::CsrAddress) {value=gsTiming_.readCsr();return true;}
        return readLittle(address,value);
    }
    bool read128(std::uint32_t address,std::uint64_t& low,std::uint64_t& high) const {
        if((address&15u)!=0)return false;
        const std::uint8_t* bytes=readable(address,16);
        if(!bytes)return false;
        std::uint64_t first=0,second=0;
        for(std::size_t i=0;i<8;++i) {
            first|=std::uint64_t(bytes[i])<<(8*i);
            second|=std::uint64_t(bytes[i+8])<<(8*i);
        }
        low=first;high=second;return true;
    }
    bool write8(std::uint32_t address,std::uint8_t value) {
        if(address < 0xc0000000u && directPhysical(address)==StorylandPs2Sio::TransmitFifo)
            return sio_.write32(StorylandPs2Sio::TransmitFifo,value);
        if(writeGsDisplay(address,value,1))return true;
        if(writeHardwarePartial(address,value,0xffu))return true;
        return writeLittle(address,value);
    }
    bool write16(std::uint32_t address,std::uint16_t value) {
        if(address&1u)return false;
        if(dveCompatEnabled_ && address<0xc0000000u && dveCompat_.write16(directPhysical(address),value))return true;
        // CXD9611 hardware notes identify this 16-bit range as unimplemented.
        // Reads remain unsupported because they depend on controller power.
        if(cxd9611Enabled_ && address<0xc0000000u &&
           directPhysical(address)>=0x1f801470u && directPhysical(address)<=0x1f80147eu)return true;
        if(writeGsDisplay(address,value,2))return true;
        if(writeHardwarePartial(address,value,0xffffu))return true;
        return writeLittle(address,value);
    }
    bool write32(std::uint32_t address,std::uint32_t value) {
        if(address < 0xc0000000u && directPhysical(address)==StorylandPs2GifFifo::ControlAddress) {
            gifFifo_.writeControl(value);return true;
        }
        if(address < 0xc0000000u && directPhysical(address)==0x1000f590u) {dmacEnable_=value;return true;}
        if(rdramCompatEnabled_ && address < 0xc0000000u && rdramCompat_.write32(directPhysical(address),value))return true;
        if(address < 0xc0000000u && sio_.write32(directPhysical(address),value))return true;
        if(address < 0xc0000000u && directPhysical(address)==StorylandPs2GsTiming::CsrAddress)return writeGsCsr(value);
        if(address < 0xc0000000u && directPhysical(address)==StorylandPs2GsTiming::ImrAddress) {gsTiming_.writeImr(value,intc_);return true;}
        if(writeGsDisplay(address,value,4))return true;
        if(address < 0xc0000000u && directPhysical(address)==0x1000f500u) {controlF500_=value&3u;return true;}
        if(address < 0xc0000000u && sif_ && sif_->writeEe32(directPhysical(address),value))return true;
        if (address < 0xc0000000u &&
            (intc_.write32(directPhysical(address),value) || timers_.write32(directPhysical(address),value) ||
             gifDma_.write32(directPhysical(address),value) || vif1Dma_.write32(directPhysical(address),value))) return true;
        return writeLittle(address,value);
    }
    bool write64(std::uint32_t address,std::uint64_t value) {
        if(address < 0xc0000000u && directPhysical(address)==StorylandPs2GsTiming::CsrAddress)return writeGsCsr(std::uint32_t(value));
        if(address < 0xc0000000u && directPhysical(address)==StorylandPs2GsTiming::ImrAddress) {gsTiming_.writeImr(std::uint32_t(value),intc_);return true;}
        if(writeGsDisplay(address,value,8))return true;
        return writeLittle(address,value);
    }
    bool write128(std::uint32_t address,std::uint64_t low,std::uint64_t high) {
        if((address&15u)!=0)return false;
        if(address<0xc0000000u && directPhysical(address)==StorylandPs2GifFifo::Address)
            return gifFifo_.write128(StorylandPs2GifFifo::Address,low,high);
        if(address<0xc0000000u && directPhysical(address)==StorylandPs2Vif1::FifoAddress)
            return vif1_.write128(low,high,[this](std::uint64_t first,std::uint64_t second) {
                return gifFifo_.writePath128(StorylandPs2GifFifo::Path::Path2,
                    StorylandPs2GifFifo::Address,first,second);
            });
        std::uint8_t* bytes=writable(address,16);
        if(!bytes)return false;
        for(std::size_t i=0;i<8;++i) {
            bytes[i]=std::uint8_t(low>>(8*i));
            bytes[i+8]=std::uint8_t(high>>(8*i));
        }
        return true;
    }

private:
    bool writeGsCsr(std::uint32_t value) {
        if(!(value&0x200u))return gsTiming_.writeCsr(value);
        if((value&0x100u)||!gsResetHandler_)return false;
        // The render target must participate; otherwise claiming a GS reset
        // would leave drawing registers and partial transfers intact.
        gsResetHandler_();
        gsTiming_.setMode(StorylandPs2GsTiming::Mode::Disabled,timers_,intc_);
        gsTiming_.reset();
        gsDisplayRegisters_.fill(0);
        return true;
    }
    bool writeGsDisplay(std::uint32_t address,std::uint64_t value,unsigned size) {
        if(address>=0xc0000000u || (address&(size-1u)))return false;
        const auto physical=directPhysical(address);
        if(physical<0x12000000u || physical>=0x120000e8u)return false;
        const auto offset=(physical-0x12000000u)&15u;
        if(offset+size>8)return false;
        const auto index=(physical-0x12000000u)>>4;
        const unsigned shift=offset*8u;
        const auto mask=(size==8?~std::uint64_t(0):(std::uint64_t(1)<<(size*8u))-1u)<<shift;
        const auto updated=(gsDisplayRegisters_[index]&~mask)|((value<<shift)&mask);
        // External writeback requires a transfer engine, which is not available.
        if(index==13 && (updated&1u))return false;
        // Register values are stored but CRT timing, output and external
        // capture are not yet emulated.
        gsDisplayRegisters_[index]=updated;
        return true;
    }

    bool readHardwareWord(std::uint32_t address,std::uint32_t& value) const {
        if(address>=0xc0000000u)return false;
        const auto physical=directPhysical(address)&~3u;
        // Diagnostic profile uses the emulator's little-endian backing for
        // these two registers. Subword command/data side effects are unknown.
        if(rdramCompatEnabled_ && (physical==0x1000f480u || physical==0x1000f490u))
            return rdramCompat_.read32(physical,value);
        return intc_.read32(physical,value)||timers_.read32(physical,value)||gifDma_.read32(physical,value)||
            vif1Dma_.read32(physical,value);
    }

    bool writeHardwarePartial(std::uint32_t address,std::uint32_t value,std::uint32_t mask) {
        if(address>=0xc0000000u)return false;
        const auto physical=directPhysical(address)&~3u;
        const unsigned shift=8u*(address&3u);
        if(intc_.write32(physical,(value&mask)<<shift))return true;
        if(physical==StorylandPs2GifDma::StatAddress)
            return gifDma_.write32(physical,(value&mask)<<shift);
        std::uint32_t previous=0;
        const auto writeMask=mask<<shift;
        if(rdramCompatEnabled_ && (physical==0x1000f480u || physical==0x1000f490u)) {
            if(!rdramCompat_.read32(physical,previous))return false;
            return rdramCompat_.write32(physical,(previous&~writeMask)|((value&mask)<<shift));
        }
        if(gifDma_.read32(physical,previous))
            return gifDma_.write32(physical,(previous&~writeMask)|((value&mask)<<shift));
        if(vif1Dma_.read32(physical,previous))
            return vif1Dma_.write32(physical,(previous&~writeMask)|((value&mask)<<shift));
        if(!timers_.read32(physical,previous))return false;
        // Mode's upper status bits are write-one-to-clear; don't accidentally
        // acknowledge flags in a byte/halfword that wasn't written.
        if((physical&0x7ffu)==0x10u)previous &= ~0xc00u;
        return timers_.write32(physical,(previous&~writeMask)|((value&mask)<<shift));
    }

    static std::uint32_t directPhysical(std::uint32_t address) {
        // KSEG0 and KSEG1 directly address the low 512 MiB physical space.
        if(address>=0x80000000u&&address<0xc0000000u)return address&0x1fffffffu;
        return address;
    }

    static bool fits(std::uint32_t offset,std::size_t length,std::size_t regionSize) {
        return std::size_t(offset)<=regionSize&&length<=regionSize-std::size_t(offset);
    }

    static bool mainRamOffset(std::uint32_t address,std::size_t length,std::size_t& offset) {
        const std::uint32_t physical=directPhysical(address);
        if(!fits(physical,length,MainRamSize))return false;
        // Only the 32 MiB direct RAM regions and their KSEG aliases are valid.
        if(address>=0x20000000u&&address<0x80000000u)return false;
        if(address>=0xc0000000u)return false;
        offset=std::size_t(physical);
        return true;
    }

    const std::uint8_t* readable(std::uint32_t address,std::size_t length) const {
        std::size_t offset=0;
        if(mainRamOffset(address,length,offset))return mainRam_.data()+offset;
        if(address>=ScratchpadBase&&address<ScratchpadBase+ScratchpadSize) {
            const std::uint32_t index=address-ScratchpadBase;
            if(fits(index,length,ScratchpadSize))return scratchpad_.data()+index;
        }
        const std::uint32_t physical=directPhysical(address);
        if(iopBus_ && address<0xc0000000u && physical>=0x1c000000u && physical<0x1c200000u)
            return iopBus_->ramForEe(physical-0x1c000000u,length);
        if(biosLoaded_&&physical>=BiosPhysicalBase) {
            const std::uint32_t index=physical-BiosPhysicalBase;
            if(fits(index,length,BiosSize))return bios_.data()+index;
        }
        return nullptr;
    }

    std::uint8_t* writable(std::uint32_t address,std::size_t length) {
        std::size_t offset=0;
        if(mainRamOffset(address,length,offset))return mainRam_.data()+offset;
        if(address>=ScratchpadBase&&address<ScratchpadBase+ScratchpadSize) {
            const std::uint32_t index=address-ScratchpadBase;
            if(fits(index,length,ScratchpadSize))return scratchpad_.data()+index;
        }
        const std::uint32_t physical=directPhysical(address);
        if(iopBus_ && address<0xc0000000u && physical>=0x1c000000u && physical<0x1c200000u)
            return iopBus_->ramForEe(physical-0x1c000000u,length);
        return nullptr;
    }

    template<typename T> bool readLittle(std::uint32_t address,T& value) const {
        if((address&(sizeof(T)-1))!=0)return false;
        const std::uint8_t* bytes=readable(address,sizeof(T));
        if(!bytes)return false;
        T result=0;
        for(std::size_t i=0;i<sizeof(T);++i)result|=T(bytes[i])<<(8*i);
        value=result;
        return true;
    }

    template<typename T> bool writeLittle(std::uint32_t address,T value) {
        if((address&(sizeof(T)-1))!=0)return false;
        std::uint8_t* bytes=writable(address,sizeof(T));
        if(!bytes)return false;
        for(std::size_t i=0;i<sizeof(T);++i)bytes[i]=std::uint8_t(value>>(8*i));
        return true;
    }

    std::vector<std::uint8_t> mainRam_;
    std::array<std::uint8_t,ScratchpadSize> scratchpad_{};
    std::vector<std::uint8_t> bios_;
    // Hardware tests report bits 0 and 1 as read/write. Reset to zero is an
    // emulator default; the hardware reset value and side effects are unknown.
    std::uint32_t controlF500_=0;
    // Bit 16 suspends DMAC. Other bits use the common retail boot default;
    // their purpose and reset state are not fully documented.
    std::uint32_t dmacEnable_=0x1201u;
    std::array<std::uint64_t,15> gsDisplayRegisters_{};
    StorylandPs2Sio sio_{};
    StorylandPs2RdramCompat rdramCompat_{};
    StorylandPs2DveCompat dveCompat_{};
    StorylandPs2Intc intc_;
    StorylandPs2Timers timers_;
    StorylandPs2GsTiming gsTiming_;
    std::function<void()> gsResetHandler_;
    StorylandPs2GifFifo gifFifo_;
    StorylandPs2GifDma gifDma_;
    StorylandPs2Vif1Dma vif1Dma_;
    StorylandPs2Vif1 vif1_;
    StorylandPs2Sif* sif_=nullptr;
    // Accesses are coherent, but EE/IOP bus arbitration and latency are not modeled.
    StorylandPs2IopBus* iopBus_=nullptr;
    bool rdramCompatEnabled_=false;
    bool dveCompatEnabled_=false;
    bool cxd9611Enabled_=false;
    bool biosLoaded_=false;
};
