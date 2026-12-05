#pragma once

#include <algorithm>
#include <cstdint>
#include <string>

// EE DMA channel 2 in normal and source-chain modes. A caller supplies an explicit transfer
// budget; no CPU or bus-cycle timing or DMA arbitration is inferred here.
// Interleave, MFIFO, stall control, tag transfer and tag priority are rejected explicitly.
class StorylandPs2GifDma {
public:
    enum class Result { Idle, Progress, Complete, Blocked, Unsupported, BusError };
    static constexpr std::uint32_t ChcrAddress=0x1000a000u;
    static constexpr std::uint32_t MadrAddress=0x1000a010u;
    static constexpr std::uint32_t QwcAddress=0x1000a020u;
    static constexpr std::uint32_t TadrAddress=0x1000a030u;
    static constexpr std::uint32_t Asr0Address=0x1000a040u;
    static constexpr std::uint32_t Asr1Address=0x1000a050u;
    static constexpr std::uint32_t CtrlAddress=0x1000e000u;
    static constexpr std::uint32_t StatAddress=0x1000e010u;

    void reset() {chcr_=madr_=qwc_=tadr_=asr0_=asr1_=ctrl_=stat_=0;chainStarted_=tagActive_=chainEnd_=false;error_.clear();}
    const std::string& error() const {return error_;}
    bool pending() const {return (chcr_&0x100u)!=0;}
    bool interruptPending() const {return ((stat_&0x3ffu)&((stat_>>16)&0x3ffu))!=0;}
    std::uint32_t control() const {return ctrl_;}
    void signalChannelComplete(unsigned channel) {if(channel<10)stat_|=1u<<channel;}

    bool read32(std::uint32_t address,std::uint32_t& value) const {
        switch(address) {
        case ChcrAddress:value=chcr_;return true;
        case MadrAddress:value=madr_;return true;
        case QwcAddress:value=qwc_;return true;
        case TadrAddress:value=tadr_;return true;
        case Asr0Address:value=asr0_;return true;
        case Asr1Address:value=asr1_;return true;
        case CtrlAddress:value=ctrl_;return true;
        case StatAddress:value=stat_;return true;
        default:return false;
        }
    }
    bool write32(std::uint32_t address,std::uint32_t value) {
        switch(address) {
        case ChcrAddress:
            if (!(chcr_&0x100u) && (value&0x100u)) chainStarted_=false;
            chcr_=value;return true;
        case MadrAddress:madr_=value&0xfffffff0u;return true;
        case QwcAddress:qwc_=value&0xffffu;return true;
        case TadrAddress:tadr_=value&0xfffffff0u;return true;
        case Asr0Address:asr0_=value&0xfffffff0u;return true;
        case Asr1Address:asr1_=value&0xfffffff0u;return true;
        case CtrlAddress:ctrl_=value;return true;
        case StatAddress:
            stat_&=~(value&0x0000ffffu);
            stat_^=value&0x7fff0000u;
            return true;
        default:return false;
        }
    }

    template<typename Read128,typename Send128>
    Result pump(unsigned maxQuadwords,Read128 read,Send128 send) {
        error_.clear();
        if(!pending())return Result::Idle;
        if(!(ctrl_&1u)||!maxQuadwords)return Result::Blocked;
        const auto mode=chcr_&0x0cu;
        if((mode!=0 && mode!=4) || (ctrl_&0xfcu)!=0 || (mode==4 && (chcr_&0x40u))) {
            error_="GIF DMA interleave, MFIFO, stall control and tag transfer are not implemented.";
            return Result::Unsupported;
        }
        if(mode==4) return pumpChain(maxQuadwords,read,send);
        if(!qwc_)return complete();
        const unsigned count=std::min<unsigned>(maxQuadwords,qwc_);
        unsigned sent=0;
        for(;sent<count;++sent) {
            const std::uint32_t address=(madr_&0x80000000u)?
                0x70000000u|(madr_&0x3ff0u):(madr_&0x1ffffff0u);
            std::uint64_t low=0,high=0;
            if(!read(address,low,high)) {
                error_="GIF DMA source memory is unavailable.";
                return Result::BusError;
            }
            if(!send(low,high)) {
                error_="GIF DMA output was not accepted by the graphics interface.";
                return Result::Blocked;
            }
            const auto next=(madr_+16u)&0x7ffffff0u;
            madr_=(madr_&0x80000000u)|next;
            --qwc_;
        }
        return qwc_?Result::Progress:complete();
    }

private:
    static std::uint32_t physical(std::uint32_t address) {
        return (address&0x80000000u) ? 0x70000000u|(address&0x3ff0u) : address&0x1ffffff0u;
    }
    static std::uint32_t advance(std::uint32_t address,std::uint32_t bytes) {
        return (address&0x80000000u)|((address+bytes)&0x7ffffff0u);
    }
    template<typename Read128,typename Send128>
    Result pumpChain(unsigned budget,Read128 read,Send128 send) {
        if(!chainStarted_) {
            chainStarted_=true;
            tagActive_=qwc_!=0;
            const unsigned id=(chcr_>>28)&7u;
            chainEnd_=tagActive_ && (id==0 || id==7 || ((chcr_&0x80u)&&(chcr_&0x80000000u)));
        }
        bool progressed=false;
        while(budget) {
            if(tagActive_ && !qwc_) {
                if(chainEnd_)return complete();
                tagActive_=false;
            }
            if(!tagActive_) {
                std::uint64_t low=0,high=0;
                if(!read(physical(tadr_),low,high)) {error_="GIF DMA tag memory is unavailable.";return Result::BusError;}
                const unsigned id=unsigned((low>>28)&7u);
                const unsigned asp=(chcr_>>4)&3u;
                if(((low>>26)&3u)!=0 || (id==5 && asp>=2)) {
                    error_="GIF DMA tag priority or address-stack overflow is not implemented.";
                    return Result::Unsupported;
                }
                const auto tagAddress=std::uint32_t(low>>32)&0xfffffff0u;
                const auto next=advance(tadr_,16);
                const auto count=std::uint32_t(low)&0xffffu;
                chcr_=(chcr_&0x0000ffffu)|(std::uint32_t(low)&0xffff0000u);
                qwc_=count;
                chainEnd_=(id==0 || id==7 || ((chcr_&0x80u)&&(low&0x80000000ull)));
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
                    if(asp==1 || asp==2) {
                        tadr_=asp==1?asr0_:asr1_;
                        chcr_=(chcr_&~0x30u)|((asp-1u)<<4);
                    } else chainEnd_=true;
                    break;
                case 7:madr_=next;break;
                }
                tagActive_=true;--budget;progressed=true;
                if(!qwc_ && chainEnd_)return complete();
                continue;
            }
            std::uint64_t low=0,high=0;
            if(!read(physical(madr_),low,high)) {error_="GIF DMA source memory is unavailable.";return Result::BusError;}
            if(!send(low,high)) {error_="GIF DMA output was not accepted by the graphics interface.";return Result::Blocked;}
            madr_=advance(madr_,16);
            if(((chcr_>>28)&7u)==1)tadr_=advance(tadr_,16);
            --qwc_;--budget;progressed=true;
            if(!qwc_ && chainEnd_)return complete();
        }
        return progressed?Result::Progress:Result::Blocked;
    }
    Result complete() {
        chcr_&=~0x100u;
        stat_|=1u<<2;
        chainStarted_=tagActive_=chainEnd_=false;
        return Result::Complete;
    }
    std::uint32_t chcr_=0,madr_=0,qwc_=0,tadr_=0,asr0_=0,asr1_=0,ctrl_=0,stat_=0;
    bool chainStarted_=false,tagActive_=false,chainEnd_=false;
    std::string error_;
};
