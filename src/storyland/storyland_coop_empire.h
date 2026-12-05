#pragma once

#include "src/re/reVCS/gangs/Empire.h"
#include "src/storyland/storyland_mission_vm.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <vector>

// Retail BUILD.SCM uses these messages for an attack on an empire site.
// Reinforcements remain host-owned mission characters, so the existing co-op
// character snapshots and hit authority also cover them.
class StorylandCoopEmpireReinforcements {
public:
    template<class Removed>
    void clear(StorylandMissionEnvironment& world,Removed removed) {
        for(const auto handle:spawned_) {
            world.missionCleanupCharacters.erase(handle);
            if(world.missionCharacters.erase(handle))removed(handle);
        }
        spawned_.clear();sources_.clear();active_=false;site_=-1;
    }

    template<class Clear,class Removed>
    void update(StorylandMissionEnvironment& world,bool vcs,bool host,bool peer,
        const StorylandNativePoint& player,Clear clearPosition,Removed removed) {
        if(!vcs||!host||!peer) {clear(world,removed);return;}
        if(hasMessage(world,"EM_PASS")||hasMessage(world,"EM_FAIL")||hasMessage(world,"EA_LEAV")) {
            clear(world,removed);return;
        }
        if(!active_&&hasMessage(world,"EA_TAK")) {
            float nearest=45.0f;
            for(size_t i=0;i<StorylandVcsEmpireSites.size();++i) {
                const auto& location=StorylandVcsEmpireSites[i];
                const float distance=std::hypot(player.x-location[0],player.y-location[1]);
                if(distance<nearest){nearest=distance;site_=int(i);}
            }
            active_=site_>=0;
        }
        if(!active_)return;
        const auto& site=StorylandVcsEmpireSites[size_t(site_)];
        if(std::hypot(player.x-site[0],player.y-site[1])>100.0f) {clear(world,removed);return;}
        std::vector<int32_t> sources;
        for(const auto& entry:world.missionCharacters) {
            const auto& character=entry.second;
            if(spawned_.count(entry.first)||sources_.count(entry.first)||entry.first<=0||
                !character.alive||character.health<=0||!character.visible||character.networkControlled||
                character.vehicle>=0||character.attached||character.type<7||character.type>15||
                (character.objective!=0x00E4&&character.objective!=0x00E5)||character.objectiveTarget!=0||
                character.currentWeapon<=0||std::hypot(character.x-site[0],character.y-site[1])>45.0f)continue;
            sources.push_back(entry.first);
        }
        for(const auto source:sources) {
            if(spawned_.size()>=8||world.missionCharacters.size()>=128||
                world.nextMissionCharacterHandle==std::numeric_limits<int32_t>::max())break;
            const auto found=world.missionCharacters.find(source);
            if(found==world.missionCharacters.end())continue;
            const auto& original=found->second;
            bool placed=false;StorylandNativePoint point{};
            static constexpr std::array<std::array<float,2>,8> offsets{{
                {{2.0f,0}},{{-2.0f,0}},{{0,2.0f}},{{0,-2.0f}},
                {{2.0f,2.0f}},{{-2.0f,2.0f}},{{2.0f,-2.0f}},{{-2.0f,-2.0f}}
            }};
            for(const auto& offset:offsets) {
                point={original.x+offset[0],original.y+offset[1],original.z};
                float ground=0;
                if(!world.groundHeightAt||!world.groundHeightAt({point.x,point.y,point.z},ground)||!std::isfinite(ground))continue;
                point.z=ground;
                if(std::hypot(point.x-player.x,point.y-player.y)<2.0f||!clearPosition(point))continue;
                bool overlaps=false;
                for(const auto& other:world.missionCharacters) {
                    if(!other.second.alive||other.second.health<=0)continue;
                    if(std::hypot(point.x-other.second.x,point.y-other.second.y)<1.0f&&
                        std::fabs(point.z-other.second.z)<2.0f){overlaps=true;break;}
                }
                if(!overlaps){placed=true;break;}
            }
            if(!placed)continue;
            auto extra=original;
            extra.x=point.x;extra.y=point.y;extra.z=point.z;
            extra.speechIdentity=0;extra.networkControlled=false;extra.nativePedRandomSeedInitialized=false;
            extra.attackTimers={};extra.movementSpeed=0;extra.walkedDistance=0;
            extra.deathStartedAt=0;extra.deathRecorded=false;extra.lastWeaponDamage=-1;
            while(world.nextMissionCharacterHandle<std::numeric_limits<int32_t>::max()&&
                world.missionCharacters.count(world.nextMissionCharacterHandle))++world.nextMissionCharacterHandle;
            if(world.nextMissionCharacterHandle==std::numeric_limits<int32_t>::max())break;
            const int32_t handle=world.nextMissionCharacterHandle++;
            if(!world.missionCharacters.emplace(handle,std::move(extra)).second)continue;
            world.missionCleanupCharacters.insert(handle);
            sources_.insert(source);spawned_.insert(handle);
        }
    }

    bool active() const {return active_;}
    size_t count() const {return spawned_.size();}

private:
    static bool hasMessage(const StorylandMissionEnvironment& world,const char* key) {
        if(world.helpMessage==key)return true;
        const auto contains=[&](const auto& messages) {
            return std::any_of(messages.begin(),messages.end(),[&](const auto& message) {
                return message.key==key&&message.remaining>0;
            });
        };
        if(contains(world.subtitleQueue))return true;
        for(const auto& queue:world.bigMessageQueues)if(contains(queue))return true;
        return false;
    }
    bool active_=false;
    int site_=-1;
    std::set<int32_t> sources_,spawned_;
};
