#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// VIF1 FIFO command decoding and VU1 memory uploads. The VU1 microprogram
// executor and GIF path arbitration are separate hardware and not provided by
// this class; commands which require them fail instead of being ignored.
class StorylandPs2Vif1 {
public:
    static constexpr std::uint32_t FifoAddress=0x10005000u;
    static constexpr std::size_t VectorWords=1024u*4u;
    static constexpr std::size_t MicroWords=2048u*2u;
    const std::array<std::uint32_t,VectorWords>& dataMemory() const {return data_;}
    const std::array<std::uint32_t,MicroWords>& microMemory() const {return micro_;}
    std::uint16_t cycle() const {return cycle_;}
    std::uint16_t base() const {return base_;}
    std::uint16_t offset() const {return offset_;}
    std::uint16_t tops() const {return tops_;}
    std::uint16_t mark() const {return mark_;}
    const std::string& error() const {return error_;}
    void reset() { *this=StorylandPs2Vif1{}; }

    // Atomic per FIFO write: decoding and GIF sink acceptance must both
    // succeed before the command stream advances. Each input quadword can
    // contain at most one completed DIRECT output quadword.
    template<typename GifSink>
    bool write128(std::uint64_t low,std::uint64_t high,GifSink sink) {
        const std::array<std::uint32_t,4> words={std::uint32_t(low),std::uint32_t(low>>32),
            std::uint32_t(high),std::uint32_t(high>>32)};
        return writeWords(words.data(),words.size(),sink);
    }

    // DMA tag-transfer mode sends only the tag's high 64 bits to VIF1.
    // Do not pad this with NOP words: that changes VIF command alignment.
    template<typename GifSink>
    bool write64(std::uint64_t data,GifSink sink) {
        const std::array<std::uint32_t,2> words={std::uint32_t(data),std::uint32_t(data>>32)};
        return writeWords(words.data(),words.size(),sink);
    }

private:
    template<typename GifSink>
    bool writeWords(const std::uint32_t* words,std::size_t count,GifSink sink) {
        StorylandPs2Vif1 next=*this;
        std::vector<std::array<std::uint64_t,2>> output;
        for(std::size_t i=0;i<count;++i) {
            if(!next.acceptWord(words[i],output)) {error_=next.error_;return false;}
        }
        if(output.size()>1) {error_="VIF1 output exceeds atomic FIFO capacity.";return false;}
        if(!output.empty()&&!sink(output[0][0],output[0][1])) {
            error_="VIF1 PATH2 output was not accepted by GIF.";return false;
        }
        *this=std::move(next);error_.clear();return true;
    }

    enum class Pending {None,Mask,Row,Column,Micro,Unpack,Direct};

    bool acceptWord(std::uint32_t word,std::vector<std::array<std::uint64_t,2>>& output) {
        const unsigned currentPhase=phase_;
        phase_=(phase_+1u)&3u;
        if(pending_==Pending::Direct) {
            directWords_[directCount_++]=word;
            if(directCount_==4) {
                output.push_back({std::uint64_t(directWords_[0])|(std::uint64_t(directWords_[1])<<32),
                                  std::uint64_t(directWords_[2])|(std::uint64_t(directWords_[3])<<32)});
                directCount_=0;
                if(--remaining_==0)pending_=Pending::None;
            }
            return true;
        }
        if(pending_!=Pending::None) {
            payload_.push_back(word);
            if(--remaining_==0) {
                const auto completed=pending_;
                pending_=Pending::None;
                if(completed==Pending::Mask)mask_=payload_[0];
                else if(completed==Pending::Row)std::copy_n(payload_.begin(),4,row_.begin());
                else if(completed==Pending::Column)std::copy_n(payload_.begin(),4,column_.begin());
                else if(completed==Pending::Micro) {
                    for(std::size_t i=0;i<payload_.size();++i)micro_[(destination_*2u+i)%MicroWords]=payload_[i];
                } else if(completed==Pending::Unpack) {
                    if(!unpack())return false;
                }
                payload_.clear();
            }
            return true;
        }
        const auto command=std::uint8_t((word>>24)&0x7fu);
        const auto immediate=std::uint16_t(word);
        const unsigned count=std::uint8_t(word>>16);
        if(word&0x80000000u) {error_="VIF1 interrupt/stall handling is not implemented.";return false;}
        switch(command) {
        case 0x00:return true;
        case 0x01:cycle_=immediate;return true;
        case 0x02:offset_=immediate&0x3ffu;tops_=base_;return true;
        case 0x03:base_=immediate&0x3ffu;return true;
        case 0x04:itops_=immediate&0x3ffu;return true;
        case 0x05:mode_=std::uint8_t(immediate&3u);return true;
        case 0x07:mark_=immediate;return true;
        case 0x20:begin(Pending::Mask,1);return true;
        case 0x30:begin(Pending::Row,4);return true;
        case 0x31:begin(Pending::Column,4);return true;
        case 0x4a:destination_=immediate&0x7ffu;begin(Pending::Micro,(count?count:256u)*2u);return true;
        case 0x50:pending_=Pending::Direct;remaining_=immediate?immediate:65536u;directCount_=0;return true;
        case 0x51:error_="VIF1 DIRECTHL requires GIF path arbitration, which is not implemented.";return false;
        default:break;
        }
        if((command&0x60u)==0x60u) {
            static constexpr std::array<unsigned,16> bytes={4,2,1,0,8,4,2,0,12,6,3,0,16,8,4,2};
            const unsigned size=bytes[command&15u];
            if(!size)return true; // Reserved formats consume no VIF data.
            const unsigned cl=(cycle_&255u)?cycle_&255u:256u;
            const unsigned wl=(cycle_>>8)?cycle_>>8:256u;
            const unsigned vectors=count?count:256u;
            const unsigned sources=cl<wl?(vectors/wl)*cl+std::min(vectors%wl,cl):vectors;
            const unsigned byteCount=sources*size;
            unpackCommand_=command;unpackImmediate_=immediate;unpackVectors_=vectors;
            unpackBytes_=byteCount;unpackSourcePhase_=((currentPhase+1u)&3u)*4u;
            begin(Pending::Unpack,(byteCount+3u)/4u);
            return true;
        }
        error_="Unsupported VIF1 command 0x"+hexByte(command)+" (VU1 execution, stalls and path arbitration are incomplete).";
        return false;
    }
    static std::string hexByte(unsigned byte) {
        constexpr char digits[]="0123456789ABCDEF";
        return {digits[(byte>>4)&15u],digits[byte&15u]};
    }
    void begin(Pending kind,unsigned words) {pending_=kind;remaining_=words;payload_.clear();payload_.reserve(words);}
    static std::uint32_t readLittle(const std::vector<std::uint32_t>& words,std::size_t offset,unsigned size) {
        std::uint32_t value=0;
        for(unsigned i=0;i<size;++i) {
            const auto byte=(words[(offset+i)/4]>>(8*((offset+i)%4)))&255u;
            value|=byte<<(8*i);
        }
        return value;
    }
    bool unpack() {
        static constexpr std::array<unsigned,16> bytes={4,2,1,0,8,4,2,0,12,6,3,0,16,8,4,2};
        const unsigned format=unpackCommand_&15u,components=(format>>2)+1,vl=format&3u;
        const unsigned size=bytes[format];
        const unsigned cl=(cycle_&255u)?cycle_&255u:256u;
        const unsigned wl=(cycle_>>8)?cycle_>>8:256u;
        const bool unsignedData=(unpackImmediate_&0x4000u)!=0;
        const bool masked=(unpackCommand_&0x10u)!=0;
        const unsigned first=((unpackImmediate_&0x3ffu)+((unpackImmediate_&0x8000u)?tops_:0u))&0x3ffu;
        const auto expand=[&](std::uint32_t raw,unsigned width) {
            if(unsignedData||width==4)return raw;
            if(width==1)return std::uint32_t(std::int32_t(std::int8_t(raw)));
            return std::uint32_t(std::int32_t(std::int16_t(raw)));
        };
        std::size_t source=0;
        for(unsigned index=0;index<unpackVectors_;++index) {
            const unsigned cycle=index%wl;
            const bool hasInput=cl>=wl||cycle<cl;
            const unsigned target=(first+(cl>=wl?(index/wl)*cl+cycle:index))&0x3ffu;
            std::array<std::uint32_t,4> value{};
            for(unsigned lane=0;lane<4;++lane)value[lane]=data_[target*4u+lane];
            if(hasInput) {
                if(vl==3) {
                    const auto packed=readLittle(payload_,source,2);
                    value={((packed>>0)&31u)<<3,((packed>>5)&31u)<<3,((packed>>10)&31u)<<3,((packed>>15)&1u)<<7};
                } else {
                    const unsigned width=4u>>vl;
                    for(unsigned lane=0;lane<components;++lane)value[lane]=expand(readLittle(payload_,source+lane*width,width),width);
                    if(components==1)value.fill(value[0]);
                    if(components==2) {value[2]=value[0];value[3]=value[1];}
                    if(components==3) {
                        const auto end=source+4u*width;
                        const unsigned sourcePhase=(unpackSourcePhase_+unsigned(source))&15u;
                        const bool hasFourth=end<=payload_.size()*4u &&
                            (vl==0||sourcePhase+4u*width<=16u);
                        value[3]=hasFourth?expand(readLittle(payload_,source+3u*width,width),width):0u;
                    }
                }
                source+=size;
            }
            const unsigned table=std::min(cycle,3u);
            for(unsigned lane=0;lane<4;++lane) {
                unsigned selector=masked?((mask_>>((table*4u+lane)*2u))&3u):0u;
                if(!hasInput&&selector==0)selector=1;
                if(selector==3)continue;
                auto result=selector==1?row_[lane]:selector==2?column_[table]:value[lane];
                if(selector==0&&vl!=3) {
                    if(mode_==1||mode_==2) {result+=row_[lane];if(mode_==2)row_[lane]=result;}
                    else if(mode_==3)row_[lane]=result;
                }
                data_[target*4u+lane]=result;
            }
        }
        return source==unpackBytes_;
    }
    Pending pending_=Pending::None;
    unsigned remaining_=0,destination_=0,phase_=0,directCount_=0;
    std::uint16_t cycle_=0,base_=0,offset_=0,tops_=0,itops_=0,mark_=0,unpackImmediate_=0;
    std::uint8_t mode_=0,unpackCommand_=0;
    unsigned unpackVectors_=0,unpackBytes_=0,unpackSourcePhase_=0;
    std::uint32_t mask_=0;
    std::array<std::uint32_t,4> row_{},column_{},directWords_{};
    std::vector<std::uint32_t> payload_;
    std::array<std::uint32_t,VectorWords> data_{};
    std::array<std::uint32_t,MicroWords> micro_{};
    std::string error_;
};
