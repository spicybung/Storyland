#pragma once

#include <algorithm>
#include <cstdint>
#include <string>

// EE DMAC channel 1. Time and arbitration are supplied by the caller.
// Chain tag priority, interleave, MFIFO and stall control are not implemented.
class StorylandPs2Vif1Dma {
public:
    enum class Result { Idle, Progress, Complete, Blocked, Unsupported, BusError };
    static constexpr std::uint32_t ChcrAddress=0x10009000u;
    static constexpr std::uint32_t MadrAddress=0x10009010u;
    static constexpr std::uint32_t QwcAddress=0x10009020u;
    static constexpr std::uint32_t TadrAddress=0x10009030u;
    static constexpr std::uint32_t Asr0Address=0x10009040u;
    static constexpr std::uint32_t Asr1Address=0x10009050u;

    void reset() { *this=StorylandPs2Vif1Dma{}; }
    const std::string& error() const { return error_; }
    bool pending() const { return (chcr_&0x100u)!=0; }
    bool read32(std::uint32_t address,std::uint32_t& value) const {
        switch(address) {
        case ChcrAddress:value=chcr_;return true;
        case MadrAddress:value=madr_;return true;
        case QwcAddress:value=qwc_;return true;
        case TadrAddress:value=tadr_;return true;
        case Asr0Address:value=asr0_;return true;
        case Asr1Address:value=asr1_;return true;
        default:return false;
        }
    }
    bool write32(std::uint32_t address,std::uint32_t value) {
        switch(address) {
        case ChcrAddress:
            if(!(chcr_&0x100u)&&(value&0x100u)) {
                chainStarted_=tagActive_=chainEnd_=tagPayloadPending_=false;
            }
            chcr_=value;return true;
        case MadrAddress:madr_=value&0xfffffff0u;return true;
        case QwcAddress:qwc_=value&0xffffu;return true;
        case TadrAddress:tadr_=value&0xfffffff0u;return true;
        case Asr0Address:asr0_=value&0xfffffff0u;return true;
        case Asr1Address:asr1_=value&0xfffffff0u;return true;
        default:return false;
        }
    }

    // read accesses EE RAM/scratchpad, tag sends the tag's upper 64 bits,
    // send writes a full payload quadword, complete raises channel 1 status.
    template<typename Read128,typename SendTag,typename Send128,typename Complete>
    Result pump(unsigned budget,std::uint32_t control,Read128 read,SendTag tag,
        Send128 send,Complete complete) {
        error_.clear();
        if(!pending())return Result::Idle;
        if(!(control&1u)||!budget)return Result::Blocked;
        const auto mode=chcr_&0xcu;
        if(!(chcr_&1u)) {
            error_="VIF1 DMA from device to memory is not implemented.";return Result::Unsupported;
        }
        if((mode!=0&&mode!=4)||(control&0xfcu)!=0) {
            error_="VIF1 DMA interleave, MFIFO and stall control are not implemented.";
            return Result::Unsupported;
        }
        if(mode==0) {
            if(!qwc_)return finish(complete);
            bool progressed=false;
            while(budget&&qwc_) {
                std::uint64_t low=0,high=0;
                if(!read(physical(madr_),low,high)) {
                    error_="VIF1 DMA source memory is unavailable.";return Result::BusError;
                }
                if(!send(low,high)) {error_="VIF1 DMA output was not accepted.";return Result::Blocked;}
                madr_=advance(madr_,16);--qwc_;--budget;progressed=true;
            }
            if(!qwc_)return finish(complete);
            return progressed?Result::Progress:Result::Blocked;
        }
        if(!chainStarted_) {
            chainStarted_=true;
            tagActive_=qwc_!=0;
            const unsigned id=(chcr_>>28)&7u;
            chainEnd_=tagActive_&&(id==0||id==7||((chcr_&0x80u)&&(chcr_&0x80000000u)));
        }
        bool progressed=false;
        while(budget) {
            if(tagPayloadPending_) {
                if(!tag(tagPayload_)) {error_="VIF1 DMA tag transfer was not accepted.";return Result::Blocked;}
                tagPayloadPending_=false;--budget;progressed=true;
                if(!qwc_&&chainEnd_)return finish(complete);
                continue;
            }
            if(tagActive_&&!qwc_) {
                if(chainEnd_)return finish(complete);
                tagActive_=false;
            }
            if(!tagActive_) {
                std::uint64_t low=0,high=0;
                if(!read(physical(tadr_),low,high)) {
                    error_="VIF1 DMA tag memory is unavailable.";return Result::BusError;
                }
                const unsigned id=unsigned((low>>28)&7u),asp=(chcr_>>4)&3u;
                if(((low>>26)&3u)!=0||(id==5&&asp>=2)) {
                    error_="VIF1 DMA tag priority or address-stack overflow is not implemented.";
                    return Result::Unsupported;
                }
                const auto tagAddress=std::uint32_t(low>>32)&0xfffffff0u;
                const auto next=advance(tadr_,16),count=std::uint32_t(low)&0xffffu;
                chcr_=(chcr_&0xffffu)|(std::uint32_t(low)&0xffff0000u);
                qwc_=count;
                chainEnd_=(id==0||id==7||((chcr_&0x80u)&&(low&0x80000000ull)));
                switch(id) {
                case 0:case 3:case 4:madr_=tagAddress;tadr_=next;break;
                case 1:madr_=tadr_=next;break;
                case 2:madr_=next;tadr_=tagAddress;break;
                case 5:
                    madr_=next;
                    if(asp==0)asr0_=advance(next,count*16u);else asr1_=advance(next,count*16u);
                    chcr_=(chcr_&~0x30u)|((asp+1u)<<4);tadr_=tagAddress;break;
                case 6:
                    madr_=next;
                    if(asp==1||asp==2) {
                        tadr_=asp==1?asr0_:asr1_;
                        chcr_=(chcr_&~0x30u)|((asp-1u)<<4);
                    } else chainEnd_=true;
                    break;
                case 7:madr_=next;break;
                }
                tagActive_=true;
                tagPayloadPending_=(chcr_&0x40u)!=0;
                tagPayload_=high;
                --budget;progressed=true;
                if(!qwc_&&chainEnd_&&!tagPayloadPending_)return finish(complete);
                continue;
            }
            std::uint64_t low=0,high=0;
            if(!read(physical(madr_),low,high)) {
                error_="VIF1 DMA source memory is unavailable.";return Result::BusError;
            }
            if(!send(low,high)) {error_="VIF1 DMA output was not accepted.";return Result::Blocked;}
            madr_=advance(madr_,16);
            if(((chcr_>>28)&7u)==1)tadr_=advance(tadr_,16);
            --qwc_;--budget;progressed=true;
            if(!qwc_&&chainEnd_)return finish(complete);
        }
        return progressed?Result::Progress:Result::Blocked;
    }
private:
    static std::uint32_t physical(std::uint32_t address) {
        return (address&0x80000000u)?0x70000000u|(address&0x3ff0u):address&0x1ffffff0u;
    }
    static std::uint32_t advance(std::uint32_t address,std::uint32_t bytes) {
        return (address&0x80000000u)|((address+bytes)&0x7ffffff0u);
    }
    template<typename Complete> Result finish(Complete complete) {
        chcr_&=~0x100u;
        chainStarted_=tagActive_=chainEnd_=tagPayloadPending_=false;
        complete();return Result::Complete;
    }
    std::uint32_t chcr_=0,madr_=0,qwc_=0,tadr_=0,asr0_=0,asr1_=0;
    std::uint64_t tagPayload_=0;
    bool chainStarted_=false,tagActive_=false,chainEnd_=false,tagPayloadPending_=false;
    std::string error_;
};
