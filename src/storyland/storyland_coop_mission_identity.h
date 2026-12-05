#pragma once
#include "src/storyland/storyland_scm.h"
#include "src/re/reVCS/control/OpcodePlatform.h"
#include <cstdint>
#include <string>

inline uint64_t storylandCoopScriptFingerprint(const StorylandScmFile& script) {
    uint64_t hash=14695981039346656037ull;
    for(const auto byte:script.rawBytes()) {hash^=byte;hash*=1099511628211ull;}
    return hash?hash:1;
}

inline uint64_t storylandCoopMissionExecutionFingerprint(const StorylandScmFile& script,
    bool vcs, StorylandVcsOpcodePlatform platform) {
    uint64_t hash = storylandCoopScriptFingerprint(script);
    if (!vcs) return hash;
    const auto append = [&](uint8_t value) {
        hash ^= value;
        hash *= 1099511628211ull;
    };
    for (unsigned char character : std::string("Storyland.VCS.OpcodeCompatibility")) append(character);
    for (unsigned byte = 0; byte < 4; ++byte)
        append(uint8_t(StorylandVcsCoopOpcodeCompatibilityRevision >> (byte * 8)));
    append(platform == StorylandVcsOpcodePlatform::Psp ? 0 : 1);
    return hash ? hash : 1;
}

// Name-based mapping identifies equivalent mission names, but running both
// scripts also requires matching executable data and global layout.
inline bool storylandCoopMissionExecutionCompatible(uint64_t localFingerprint,uint64_t remoteFingerprint) {
    return localFingerprint != 0 && localFingerprint == remoteFingerprint;
}

inline std::string storylandCoopMissionIdentity(const StorylandScmFile& script,int32_t index) {
    if(index<0||size_t(index)>=script.missions().size())return {};
    const auto& row=script.missions()[size_t(index)];
    if(row.scriptName.empty()&&row.textTable.empty())return {};
    const auto id=row.scriptName+"|"+row.textTable;
    return id.size()<=64?id:std::string{};
}

inline std::string storylandCoopUniqueMissionIdentity(const StorylandScmFile& script,int32_t index) {
    const auto identity=storylandCoopMissionIdentity(script,index);
    if(identity.empty())return {};
    unsigned count=0;
    for(size_t slot=0;slot<script.missions().size();++slot)
        if(storylandCoopMissionIdentity(script,int32_t(slot))==identity&&++count>1)return {};
    return identity;
}

// Exact scripts may use the numeric slot. Different scripts must have a
// uniquely identifiable local mission; missing and ambiguous names fail closed.
inline int32_t storylandCoopMapMission(const StorylandScmFile& local,uint64_t localFingerprint,
    int32_t remoteSlot,const std::string& identity,uint64_t remoteFingerprint) {
    if(remoteSlot<0)return remoteSlot==-1?-1:-2;
    if(remoteSlot>=0x40000000)
        return remoteFingerprint&&remoteFingerprint==localFingerprint?remoteSlot:-2;
    if(remoteFingerprint&&remoteFingerprint==localFingerprint&&size_t(remoteSlot)<local.missions().size())return remoteSlot;
    if(identity.empty())return -2;
    int32_t match=-1;
    for(size_t index=0;index<local.missions().size();++index) {
        if(storylandCoopMissionIdentity(local,int32_t(index))!=identity)continue;
        if(match>=0)return -2;
        match=int32_t(index);
    }
    return match<0?-2:match;
}
