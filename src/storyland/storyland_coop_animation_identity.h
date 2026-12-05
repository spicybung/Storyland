#pragma once

#include "src/leeds/leeds_animation_groups.h"
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <utility>

// Platform-local association slots are translated through the names that
// GAME.DTZ uses to bind groups, animation banks, and individual clips.
class StorylandCoopAnimationIdentity {
public:
    bool load(const std::vector<uint8_t>& bytes, bool vcs) {
        StorylandAnimationGroups source;
        if (!source.load(bytes, vcs)) return false;
        return load(source);
    }

    bool load(const StorylandAnimationGroups& source) {
        std::map<int32_t, uint32_t> groupIds;
        std::map<uint32_t, int32_t> groups;
        std::map<std::pair<int32_t,int32_t>, uint32_t> animationIds;
        std::map<std::pair<uint32_t,uint32_t>, int32_t> animations;
        uint64_t layout = 14695981039346656037ull;
        const auto feed = [&](uint8_t value) { layout ^= value; layout *= 1099511628211ull; };
        const auto integer = [&](uint32_t value) { for (unsigned shift=0; shift<32; shift+=8) feed(uint8_t(value>>shift)); };
        const auto text = [&](const std::string& value) { integer(uint32_t(value.size())); for (const unsigned char c:value) feed(c); };
        integer(uint32_t(source.groups.size()));
        for (const auto& groupEntry : source.groups) {
            integer(groupEntry.first);
            text(StorylandAnimationGroups::key(groupEntry.second.name));
            text(StorylandAnimationGroups::key(groupEntry.second.bank));
            integer(uint32_t(groupEntry.second.associations.size()));
            for (const auto& association : groupEntry.second.associations) {
                integer(association.first);
                text(StorylandAnimationGroups::key(association.second.name));
                integer(association.second.flags);
            }
            if (groupEntry.first > INT32_MAX || groupEntry.second.name.empty() || groupEntry.second.bank.empty()) continue;
            const auto groupName = StorylandAnimationGroups::key(groupEntry.second.name);
            const auto bankName = StorylandAnimationGroups::key(groupEntry.second.bank);
            const uint32_t groupHash = hash(groupName + std::string(1,'\0') + bankName);
            if (groupHash == UINT32_MAX) continue;
            const int32_t groupId = int32_t(groupEntry.first);
            groupIds.emplace(groupId, groupHash);
            auto group = groups.emplace(groupHash, groupId);
            if (!group.second) group.first->second = -1;
            for (const auto& animationEntry : groupEntry.second.associations) {
                if (animationEntry.first > INT32_MAX || animationEntry.second.name.empty()) continue;
                const auto clipName = StorylandAnimationGroups::key(animationEntry.second.name);
                std::string key = clipName;
                key.push_back('\0');
                key.push_back(char(animationEntry.second.flags & 0xffu));
                key.push_back(char(animationEntry.second.flags >> 8));
                const uint32_t animationHash = hash(key);
                if (animationHash == UINT32_MAX) continue;
                const int32_t animationId = int32_t(animationEntry.first);
                animationIds.emplace(std::make_pair(groupId, animationId), animationHash);
                auto animation = animations.emplace(std::make_pair(groupHash, animationHash), animationId);
                if (!animation.second) animation.first->second = -1;
            }
        }
        if (groups.empty()) return false;
        groupIds_ = std::move(groupIds);
        groups_ = std::move(groups);
        animationIds_ = std::move(animationIds);
        animations_ = std::move(animations);
        fingerprint_ = layout ? layout : 1;
        return true;
    }

    bool available() const { return !groups_.empty(); }
    uint64_t layoutFingerprint() const { return fingerprint_; }

    bool encode(int32_t group, int32_t animation, int32_t& wireGroup, int32_t& wireAnimation) const {
        if (group == -1 && animation == -1) { wireGroup = wireAnimation = -1; return true; }
        if (group < 0 || animation < -1) return false;
        const auto groupId = groupIds_.find(group);
        if (groupId == groupIds_.end()) return false;
        const auto uniqueGroup = groups_.find(groupId->second);
        if (uniqueGroup == groups_.end() || uniqueGroup->second != group) return false;
        uint32_t clip = UINT32_MAX;
        if (animation >= 0) {
            const auto id = animationIds_.find({group, animation});
            if (id == animationIds_.end()) return false;
            const auto unique = animations_.find({groupId->second, id->second});
            if (unique == animations_.end() || unique->second != animation) return false;
            clip = id->second;
        }
        std::memcpy(&wireGroup, &groupId->second, sizeof(wireGroup));
        std::memcpy(&wireAnimation, &clip, sizeof(wireAnimation));
        return true;
    }

    bool decode(int32_t wireGroup, int32_t wireAnimation, int32_t& group, int32_t& animation) const {
        if (wireGroup == -1 && wireAnimation == -1) { group = animation = -1; return true; }
        uint32_t groupHash = 0, animationHash = 0;
        std::memcpy(&groupHash, &wireGroup, sizeof(groupHash));
        std::memcpy(&animationHash, &wireAnimation, sizeof(animationHash));
        const auto foundGroup = groups_.find(groupHash);
        if (foundGroup == groups_.end() || foundGroup->second < 0) return false;
        int32_t foundAnimation = -1;
        if (animationHash != UINT32_MAX) {
            const auto found = animations_.find({groupHash, animationHash});
            if (found == animations_.end() || found->second < 0) return false;
            foundAnimation = found->second;
        }
        group = foundGroup->second;
        animation = foundAnimation;
        return true;
    }

private:
    static uint32_t hash(const std::string& name) {
        uint32_t result = 2166136261u;
        for (const unsigned char c : name) { result ^= c; result *= 16777619u; }
        return result;
    }
    std::map<int32_t,uint32_t> groupIds_;
    std::map<uint32_t,int32_t> groups_;
    std::map<std::pair<int32_t,int32_t>,uint32_t> animationIds_;
    std::map<std::pair<uint32_t,uint32_t>,int32_t> animations_;
    uint64_t fingerprint_=0;
};
