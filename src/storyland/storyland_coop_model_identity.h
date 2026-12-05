#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <utility>
#include <vector>

// Wire model identities are native name hashes, not edition-specific slots.
// Ambiguous hashes and unnamed slots are rejected instead of guessed.
class StorylandCoopModelIdentity {
public:
    bool load(const std::vector<uint8_t>& data) {
        clear();
        const auto word=[&](size_t offset,uint32_t& value) {
            if(offset>data.size()||data.size()-offset<4)return false;
            value=uint32_t(data[offset])|uint32_t(data[offset+1])<<8|
                uint32_t(data[offset+2])<<16|uint32_t(data[offset+3])<<24;
            return true;
        };
        uint32_t count=0,table=0;
        if(!word(0x38,count)||!word(0x3c,table)||!count||count>200000||table<0x20||
            uint64_t(table)+uint64_t(count)*4>data.size())return false;
        std::vector<uint32_t> names(count,0);
        std::vector<uint8_t> types(count,0);
        std::unordered_map<uint32_t,int32_t> unique;
        for(uint32_t index=0;index<count;++index) {
            uint32_t pointer=0,name=0;
            if(!word(size_t(table)+size_t(index)*4,pointer)||
                (pointer>=0x20&&(!word(size_t(pointer)+8,name) ||
                    size_t(pointer)>data.size() || data.size()-size_t(pointer)<=0x10)))return false;
            if(!name||name==UINT32_MAX)continue;
            names[index]=name;
            types[index]=data[size_t(pointer)+0x10];
            const auto result=unique.emplace(name,int32_t(index));
            if(!result.second)result.first->second=-1;
        }
        if(unique.empty())return false;
        names_=std::move(names);types_=std::move(types);unique_=std::move(unique);return true;
    }
    void clear() {names_.clear();types_.clear();unique_.clear();}
    bool available() const {return !names_.empty();}
    bool encode(int32_t local,int32_t& wire) const {
        if(local==-1) {wire=-1;return true;}
        if(local<0||size_t(local)>=names_.size())return false;
        const uint32_t name=names_[size_t(local)];
        const auto found=unique_.find(name);
        if(!name||found==unique_.end()||found->second!=local)return false;
        std::memcpy(&wire,&name,sizeof(wire));return true;
    }
    bool decode(int32_t wire,int32_t& local) const {
        if(wire==-1) {local=-1;return true;}
        uint32_t name=0;std::memcpy(&name,&wire,sizeof(name));
        const auto found=unique_.find(name);
        if(found==unique_.end()||found->second<0)return false;
        local=found->second;return true;
    }
    bool encode(int32_t local,int32_t& wire,uint32_t& type) const {
        if(!encode(local,wire))return false;
        type=local==-1?UINT32_MAX:uint32_t(types_[size_t(local)]);
        return true;
    }
    bool decode(int32_t wire,uint32_t type,int32_t& local) const {
        if(wire==-1) {if(type!=UINT32_MAX)return false;local=-1;return true;}
        if(type>255)return false;
        int32_t candidate=-1;
        if(!decode(wire,candidate)||types_[size_t(candidate)]!=type)return false;
        local=candidate;return true;
    }
private:
    std::vector<uint32_t> names_;
    std::vector<uint8_t> types_;
    std::unordered_map<uint32_t,int32_t> unique_;
};

// Model-info records identify native models by their stable name hashes.
// The fingerprint includes each slot and hash because snapshots currently
// carry numeric model slots, which differ across some PS2 and PSP game files.
inline uint64_t storylandCoopModelLayoutFingerprint(const std::vector<uint8_t>& data) {
    const auto word=[&](size_t offset,uint32_t& value) {
        if(offset>data.size()||data.size()-offset<4)return false;
        value=uint32_t(data[offset])|uint32_t(data[offset+1])<<8|
            uint32_t(data[offset+2])<<16|uint32_t(data[offset+3])<<24;
        return true;
    };
    uint32_t count=0,table=0;
    if(!word(0x38,count)||!word(0x3c,table)||!count||count>200000||table<0x20||
        uint64_t(table)+uint64_t(count)*4>data.size())return 0;
    uint64_t hash=14695981039346656037ull;
    for(uint32_t index=0;index<count;++index) {
        uint32_t pointer=0,name=0;
        if(!word(size_t(table)+size_t(index)*4,pointer))return 0;
        if(pointer>=0x20&&(!word(size_t(pointer)+8,name) ||
            size_t(pointer)>data.size() || data.size()-size_t(pointer)<=0x10))return 0;
        for(unsigned shift=0;shift<32;shift+=8) {hash^=uint8_t(name>>shift);hash*=1099511628211ull;}
        hash^=pointer>=0x20 ? data[size_t(pointer)+0x10] : uint8_t(0);
        hash*=1099511628211ull;
    }
    return hash?hash:1;
}
