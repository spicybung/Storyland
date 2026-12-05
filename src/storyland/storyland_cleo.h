#pragma once

#include "src/storyland/storyland_mission_program.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <memory>
#include <set>
#include <string>
#include <vector>

class StorylandCleoRuntime {
public:
    struct Script {
        std::filesystem::path path;
        std::string name;
        bool automatic=false;
        std::unique_ptr<StorylandMissionVm> thread;
        std::string diagnostic;
    };

    bool initialized() const { return loaded; }
    const std::vector<Script>& scripts() const { return entries; }
    const std::string& status() const { return message; }
    StorylandCleoMenu* menu() { return shared ? &shared->menu : nullptr; }

    void clear() {
        for(auto& entry:entries)if(entry.thread)entry.thread->stop();
        entries.clear();shared.reset();world=nullptr;
        loaded=false;message.clear();
    }

    void initialize(const std::filesystem::path& gameDirectory,bool vcsGame,
        StorylandVcsOpcodePlatform gamePlatform,StorylandMissionEnvironment& environment) {
        clear();loaded=true;vcs=vcsGame;platform=gamePlatform;world=&environment;
        shared=std::make_shared<StorylandCleoSharedState>();
        const auto game=vcs?"vcs":"lcs";
        std::set<std::filesystem::path> seen;
        std::filesystem::path parent=gameDirectory;
        for(unsigned depth=0;depth<5&&!parent.empty();++depth) {
            for(const auto& directory:{parent/"cleo"/game,parent/"PLUGINS"/"cleo"/game,
                parent/"PSP"/"PLUGINS"/"cleo"/game}) {
                std::error_code error;
                if(!std::filesystem::is_directory(directory,error))continue;
                const auto identity=std::filesystem::weakly_canonical(directory,error);
                if(error||!seen.insert(identity).second)continue;
                std::filesystem::directory_iterator iterator(directory,error),end;
                for(;!error&&iterator!=end;iterator.increment(error)) {
                    if(entries.size()>=128)break;
                    std::error_code entryError;
                    if(!iterator->is_regular_file(entryError)||entryError)continue;
                    const auto path=iterator->path();
                    std::string extension=path.extension().u8string();
                    for(char& character:extension)character=char(std::tolower(static_cast<unsigned char>(character)));
                    if(extension!=".csa"&&extension!=".csi")continue;
                    Script script;script.path=path;script.automatic=extension==".csa";
                    script.name=path.stem().u8string();
                    const std::string prefix=vcs?"gtavcs.":"gtalcs.";
                    std::string lower=script.name;
                    for(char& character:lower)character=char(std::tolower(static_cast<unsigned char>(character)));
                    if(lower.compare(0,prefix.size(),prefix)==0)script.name.erase(0,prefix.size());
                    std::replace(script.name.begin(),script.name.end(),'_',' ');
                    std::replace(script.name.begin(),script.name.end(),'.',' ');
                    if(script.name.empty())script.name=path.filename().u8string();
                    entries.push_back(std::move(script));
                }
            }
            const auto next=parent.parent_path();
            if(next==parent)break;
            parent=next;
        }
        std::sort(entries.begin(),entries.end(),[](const Script& left,const Script& right) {
            return left.path.generic_u8string()<right.path.generic_u8string();
        });
        for(size_t index=0;index<entries.size();++index)if(entries[index].automatic)start(index);
        message=entries.empty()?"No CLEO scripts found.":"CLEO scripts loaded.";
    }

    bool start(size_t index) {
        if(index>=entries.size()||!world||!shared)return false;
        auto& entry=entries[index];
        std::error_code error;
        const auto length=std::filesystem::file_size(entry.path,error);
        if(error||length==0||length>16u*1024u*1024u) {
            entry.diagnostic="Cannot read script or script exceeds 16 MiB.";return false;
        }
        std::ifstream source(entry.path,std::ios::binary);
        std::vector<uint8_t> bytes(static_cast<size_t>(length));
        if(!source.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(bytes.size()))) {
            entry.diagnostic="Could not read the complete script.";return false;
        }
        auto thread=std::make_unique<StorylandMissionVm>();
        thread->environment=world;thread->vcsOpcodePlatform=platform;
        thread->start(std::move(bytes),0,vcs,false);
        if(thread->scriptStoppedWithError()) {entry.diagnostic=thread->diagnostic;return false;}
        thread->cleoScript=true;thread->cleoShared=shared;
        thread->isMissionThread=false;thread->isInternalMission=false;thread->scriptName=entry.name;
        if(entry.thread) {
            if(shared->menu.owner==entry.thread.get())shared->menu={};
            entry.thread->stop();
        }
        entry.thread=std::move(thread);entry.diagnostic.clear();return true;
    }

    void tick(uint32_t elapsed,StorylandMissionProgram& program,StorylandMissionVm& foreground) {
        for(auto& entry:entries) {
            if(!entry.thread)continue;
            auto& thread=*entry.thread;
            if(thread.state!=StorylandMissionState::Running&&thread.state!=StorylandMissionState::Waiting)continue;
            if(program.active()) {
                thread.globals=program.persistentSaveGlobals();
                thread.globalStrings=program.persistentGlobalStrings();
            } else {
                thread.globals=foreground.globals;
                thread.globalStrings=foreground.globalStrings;
            }
            if(thread.globals.empty())thread.globals.assign(6656,0);
            thread.tick(elapsed,false);
            if(!thread.pendingLaunches.empty()) {
                thread.pendingLaunches.clear();
                thread.state=StorylandMissionState::Unsupported;
                thread.diagnostic="Launching additional CLEO script threads is not supported yet.";
            }
            if(program.active())program.updateExternalGlobals(thread,foreground);
            else {foreground.globals=thread.globals;foreground.globalStrings=thread.globalStrings;}
            if(thread.scriptStoppedWithError())entry.diagnostic=thread.diagnostic;
            if((thread.state==StorylandMissionState::Finished||thread.scriptStoppedWithError())&&
                shared&&shared->menu.owner==&thread)shared->menu={};
        }
    }

private:
    bool loaded=false,vcs=false;
    StorylandVcsOpcodePlatform platform=StorylandVcsOpcodePlatform::Ps2;
    StorylandMissionEnvironment* world=nullptr;
    std::shared_ptr<StorylandCleoSharedState> shared;
    std::vector<Script> entries;
    std::string message;
};
