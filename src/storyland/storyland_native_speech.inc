#include "src/storyland/storyland_zombie_audio.h"

static void clearStorylandPendingCharacterSpeech() {
    for(auto& state:gPlayTestSpeechStates) {
        state.queue.pending=StorylandNoCharacterSpeech;state.pendingAudioSample=-1;
        state.lcsQueue.pending=StorylandLcsNoSpeechEvent;
    }
    for(auto& entry:gPlayTestMissionSpeechStates) {
        entry.second.queue.pending=StorylandNoCharacterSpeech;entry.second.pendingAudioSample=-1;
        entry.second.lcsQueue.pending=StorylandLcsNoSpeechEvent;
    }
}

static void ensureStorylandCharacterSpeechStorage() {
    storylandEnsureCharacterSpeechIdentities(gPlayTestRuntime,gPlayTestMissionEnvironment);
    const size_t required=gPlayTestRuntime.pedestrians.size()+1;
    std::vector<uint64_t> identities(required);
    identities[0]=StorylandPlayerSpeechIdentity;
    for(size_t index=0;index<gPlayTestRuntime.pedestrians.size();++index) {
        const auto actor=storylandResolveCharacterSpeechActor(gPlayTestRuntime,gPlayTestMissionEnvironment,
            gNativePedestrians,{gPlayerWorldX,gPlayerWorldY,gPlayerWorldZ},int(index));
        if(actor.valid)identities[index+1]=actor.identity;
    }
    std::map<int32_t,uint64_t> missionIdentities;
    for(const auto& entry:gPlayTestMissionEnvironment.missionCharacters) {
        const auto actor=storylandResolveCharacterSpeechActor(gPlayTestRuntime,gPlayTestMissionEnvironment,
            gNativePedestrians,{gPlayerWorldX,gPlayerWorldY,gPlayerWorldZ},
            int(gPlayTestRuntime.pedestrians.size())+entry.first);
        if(actor.valid)missionIdentities.emplace(entry.first,actor.identity);
    }
    if(identities==gPlayTestSpeechIdentities&&missionIdentities==gPlayTestMissionSpeechIdentities&&
        gPlayTestSpeechStates.size()==required&&gPlayTestSpeechTickets.size()==required)return;
    struct StoredSpeech {
        StorylandCharacterSpeechState state;
        std::shared_ptr<StorylandGameAudioTicket> ticket;
    };
    std::map<uint64_t,StoredSpeech> retained;
    const auto preserve=[&](uint64_t identity,StorylandCharacterSpeechState state,
        std::shared_ptr<StorylandGameAudioTicket> ticket) {
        if(!identity) {if(ticket)ticket->cancelled=true;return;}
        const auto found=retained.find(identity);
        if(found==retained.end())retained.emplace(identity,StoredSpeech{std::move(state),std::move(ticket)});
        else if(ticket&&ticket!=found->second.ticket)ticket->cancelled=true;
    };
    for(size_t index=0;index<gPlayTestSpeechStates.size();++index)
        preserve(index<gPlayTestSpeechIdentities.size()?gPlayTestSpeechIdentities[index]:0,
            std::move(gPlayTestSpeechStates[index]),
            index<gPlayTestSpeechTickets.size()?std::move(gPlayTestSpeechTickets[index]):nullptr);
    for(size_t index=gPlayTestSpeechStates.size();index<gPlayTestSpeechTickets.size();++index)
        if(gPlayTestSpeechTickets[index])gPlayTestSpeechTickets[index]->cancelled=true;
    for(auto& entry:gPlayTestMissionSpeechStates) {
        const auto identity=gPlayTestMissionSpeechIdentities.find(entry.first);
        const auto ticket=gPlayTestMissionSpeechTickets.find(entry.first);
        preserve(identity==gPlayTestMissionSpeechIdentities.end()?0:identity->second,
            std::move(entry.second),ticket==gPlayTestMissionSpeechTickets.end()?nullptr:std::move(ticket->second));
    }
    for(auto& entry:gPlayTestMissionSpeechTickets)
        if(entry.second)entry.second->cancelled=true;
    gPlayTestSpeechStates.assign(required,{});
    gPlayTestSpeechTickets.assign(required,{});
    gPlayTestMissionSpeechStates.clear();gPlayTestMissionSpeechTickets.clear();
    for(size_t index=0;index<identities.size();++index) {
        const auto found=retained.find(identities[index]);
        if(found==retained.end())continue;
        gPlayTestSpeechStates[index]=std::move(found->second.state);
        gPlayTestSpeechTickets[index]=std::move(found->second.ticket);
        retained.erase(found);
    }
    for(const auto& entry:missionIdentities) {
        const auto found=retained.find(entry.second);
        if(found==retained.end())continue;
        gPlayTestMissionSpeechStates.emplace(entry.first,std::move(found->second.state));
        if(found->second.ticket)gPlayTestMissionSpeechTickets.emplace(entry.first,std::move(found->second.ticket));
        retained.erase(found);
    }
    for(auto& entry:retained)if(entry.second.ticket)entry.second.ticket->cancelled=true;
    gPlayTestSpeechIdentities=std::move(identities);
    gPlayTestMissionSpeechIdentities=std::move(missionIdentities);

}

static void interruptStorylandCharacterSpeech(uint64_t identity) {
    if(!identity||identity==UINT64_MAX)return;
    for(size_t index=0;index<gPlayTestSpeechIdentities.size();++index) {
        if(gPlayTestSpeechIdentities[index]!=identity)continue;
        if(index<gPlayTestSpeechStates.size())gPlayTestSpeechStates[index]={};
        if(index<gPlayTestSpeechTickets.size()&&gPlayTestSpeechTickets[index]) {
            gPlayTestSpeechTickets[index]->cancelled=true;
            gPlayTestSpeechTickets[index].reset();
        }
    }
    for(const auto& entry:gPlayTestMissionSpeechIdentities) {
        if(entry.second!=identity)continue;
        gPlayTestMissionSpeechStates.erase(entry.first);
        const auto ticket=gPlayTestMissionSpeechTickets.find(entry.first);
        if(ticket!=gPlayTestMissionSpeechTickets.end()) {
            if(ticket->second)ticket->second->cancelled=true;
            gPlayTestMissionSpeechTickets.erase(ticket);
        }
    }
}

static bool playStorylandNativeSpeech(int speaker,uint16_t event,uint64_t expectedIdentity=0) {
    if((gPlayTestMissionVm.vcs&&gPlayTestSpeechBank.empty())||gPlayTestRuntime.paused||
        gPlayTestRuntime.pauseMenu||gPlayTestDebugMenuOpen||gPlayTestCutsceneActive||
        gPlayTestMissionEnvironment.cutscene.playing)return false;
    ensureStorylandCharacterSpeechStorage();
    const auto actor=storylandResolveCharacterSpeechActor(gPlayTestRuntime,gPlayTestMissionEnvironment,
        gNativePedestrians,{gPlayerWorldX,gPlayerWorldY,gPlayerWorldZ},speaker,expectedIdentity);
    if(!actor.valid)return false;
    if(storylandHalloweenZombieSpeaker(gPlayTestRuntime,actor.speaker))return false;
    if(storylandCarjackSpeechEvent(gPlayTestMissionVm.vcs,event)&&(!actor.alive||
        !gPlayTestMissionEnvironment.audioSubsystemEnabled||
        (gPlayTestMissionVm.vcs&&gPlayTestMissionEnvironment.vcsAudioServiceSuppressed)))return false;
    auto& state=actor.mission?gPlayTestMissionSpeechStates[actor.handle]:
        gPlayTestSpeechStates[actor.player?0:size_t(actor.speaker)+1];
    if(!gPlayTestMissionVm.vcs) {
        if((!actor.player&&!storylandLcsCarjackSpeechEvent(event))||
            (storylandLcsCarjackSpeechEvent(event)&&gDtzArchive.isPsp()))return false;
        return storylandQueueLcsPlayerSpeech(state.lcsQueue,event,
            gPlayTestMissionEnvironment.gameMilliseconds,actor.position.z,gPlayTestCamera.eye.z,
            gPlayTestCharacterSpeechCamera.averageDisplacement,
            []{return gPlayTestCharacterSpeechGlobal.nextRandom();});
    }
    return storylandQueueVcsCharacterSpeech(state.queue,event,
        gPlayTestMissionEnvironment.gameMilliseconds,actor.position.z,gPlayTestCamera.eye.z,
        gPlayTestCharacterSpeechCamera.averageDisplacement,
        []{return gPlayTestCharacterSpeechGlobal.nextRandom();});
}

static void serviceStorylandCharacterSpeech() {
    static StorylandVcsSpeechAudio nativeSpeechAudio;
    static StorylandLcsSpeechAudio nativeLcsSpeechAudio;
    if((gPlayTestMissionVm.vcs&&gPlayTestSpeechBank.empty())||gPlayTestRuntime.paused||
        gPlayTestRuntime.pauseMenu||gPlayTestDebugMenuOpen||gPlayTestCutsceneActive||
        gPlayTestMissionEnvironment.cutscene.playing)return;
    ensureStorylandCharacterSpeechStorage();
    bool servicedNativeComment=false;
    const auto service=[&](int speaker) {
        const auto actor=storylandResolveCharacterSpeechActor(gPlayTestRuntime,gPlayTestMissionEnvironment,
            gNativePedestrians,{gPlayerWorldX,gPlayerWorldY,gPlayerWorldZ},speaker);
        if(!actor.valid)return;
        if(storylandHalloweenZombieSpeaker(gPlayTestRuntime,speaker)) {
            const size_t slot=size_t(speaker)+1;
            if(slot<gPlayTestSpeechStates.size())gPlayTestSpeechStates[slot]={};
            if(slot<gPlayTestSpeechTickets.size()&&gPlayTestSpeechTickets[slot]) {
                gPlayTestSpeechTickets[slot]->cancelled=true;
                gPlayTestSpeechTickets[slot].reset();
            }
            return;
        }
        const bool burning=storylandCharacterHasActiveFire(gPlayTestRuntime,gPlayTestMissionEnvironment,
            gDtzArchive.nativeWorld(),actor);
        if(actor.mission&&!burning&&!gPlayTestMissionSpeechStates.count(actor.handle))return;
        auto& state=actor.mission?gPlayTestMissionSpeechStates[actor.handle]:
            gPlayTestSpeechStates[actor.player?0:size_t(speaker)+1];
        auto& ticket=actor.mission?gPlayTestMissionSpeechTickets[actor.handle]:
            gPlayTestSpeechTickets[actor.player?0:size_t(speaker)+1];
        const uint16_t pendingEvent=state.pendingAudioSample>=0?state.pendingAudioEvent:
            gPlayTestMissionVm.vcs?state.queue.pending:state.lcsQueue.pending;
        if(!actor.alive&&storylandCarjackSpeechEvent(gPlayTestMissionVm.vcs,pendingEvent)) {
            if(ticket)ticket->cancelled=true;
            state.pendingAudioSample=-1;
            state.queue.pending=StorylandNoCharacterSpeech;
            state.lcsQueue.pending=StorylandLcsNoSpeechEvent;
            return;
        }
        if(state.pendingAudioSample>=0) {
            if(!ticket||ticket->failed||ticket->cancelled)state.pendingAudioSample=-1;
            else if(ticket->loaded&&!gPlayTestMissionEnvironment.vcsAudioServiceSuppressed) {
                if(servicedNativeComment)return;
                servicedNativeComment=true;
                float pitch=1;
                const bool accepted=gPlayTestMissionVm.vcs?
                    nativeSpeechAudio.admit(state.pendingAudioSample,state.pendingAudioEvent,
                        state.pendingAudioFrequency,true,false,gPlayTestVcsAudioRandom,pitch):
                    nativeLcsSpeechAudio.admit(state.pendingAudioSample,state.pendingAudioEvent,
                        state.pendingAudioFrequency,true,false,gPlayTestLcsAudioRandom,pitch);
                state.pendingAudioSample=-1;
                if(accepted) {ticket->pitch=pitch;ticket->requested=true;}
                else ticket->cancelled=true;
            }
            return;
        }
        StorylandCharacterSpeechService context;
        context.player=actor.player;context.burning=burning;
        context.suppressedAnimation=actor.suppressedAnimation;
        const int admitted=gPlayTestMissionVm.vcs?
            storylandServiceVcsCharacterSpeech(state.queue,gPlayTestCharacterSpeechGlobal,
                gPlayTestMissionEnvironment.gameMilliseconds,context,
                []{return gPlayTestCharacterSpeechGlobal.nextRandom();}):
            storylandServiceLcsPlayerSpeech(state.lcsQueue,gPlayTestCharacterSpeechGlobal,
                gPlayTestMissionEnvironment.gameMilliseconds,context,
                []{return gPlayTestCharacterSpeechGlobal.nextRandom();});
        if(admitted<0)return;
        if(!actor.enabled)return;
        const auto* range=gPlayTestMissionVm.vcs?storylandCharacterSpeechRange(actor,uint16_t(admitted)):
            actor.player?storylandLcsPlayerSpeechRange(uint16_t(admitted)):
                storylandLcsCarjackSpeechRange(actor.model,uint16_t(admitted));
        if(!range||!range->count)return;
        if(gPlayTestMissionVm.vcs&&actor.player&&!state.playerGate(uint16_t(admitted)))return;
        const float gain=actor.player?1.0f:std::clamp(1-std::hypot(actor.position.x-gPlayerWorldX,
            actor.position.y-gPlayerWorldY,actor.position.z-gPlayerWorldZ)/50.0f,0.0f,1.0f);
        if(gain<.02f)return;
        const int sample=state.choose(*range,gPlayTestCharacterSpeechGlobal.nextRandom());
        if(sample<0)return;
        const auto* nativeSample=gPlayTestMissionVm.vcs?
            gPlayTestNativeAudio.vcsSample(2,size_t(sample),gDtzArchive.isPsp()):
            gPlayTestNativeAudio.lcsSample(uint32_t(sample));
        const bool blocked=gPlayTestMissionVm.vcs?nativeSpeechAudio.blocked(sample,uint16_t(admitted)):
            nativeLcsSpeechAudio.blocked(sample,uint16_t(admitted));
        if(!nativeSample||!nativeSample->frequency||blocked)return;
        if(ticket)ticket->cancelled=true;
        ticket=gPlayTestGameAudio.submit(nativeSample->bankPath,nativeSample->slot,true,
            gain*gStorylandSfxVolume,false,false,actor.player);
        state.pendingAudioSample=sample;state.pendingAudioEvent=uint16_t(admitted);
        state.pendingAudioFrequency=nativeSample->frequency;
    };
    service(-1);
    for(size_t index=0;index<gPlayTestRuntime.pedestrians.size();++index)service(int(index));
    for(const auto& entry:gPlayTestMissionEnvironment.missionCharacters)
        service(int(gPlayTestRuntime.pedestrians.size())+entry.first);
}

static void updateStorylandSpeechTickets() {
    if(!gPlayTestMissionVm.vcs||!gPlayTestSpeechBank.empty())ensureStorylandCharacterSpeechStorage();
    const bool paused=gPlayTestRuntime.paused||gPlayTestRuntime.pauseMenu||gPlayTestDebugMenuOpen;
    for(auto& ticket:gPlayTestSpeechTickets)if(ticket) {
        ticket->paused=paused;
        if(ticket->failed)gPlayTestSoundStatus="Pedestrian/player speech: "+ticket->diagnostic;
    }
    for(auto& entry:gPlayTestMissionSpeechTickets)if(entry.second) {
        entry.second->paused=paused;
        if(entry.second->failed)gPlayTestSoundStatus="Mission pedestrian speech: "+entry.second->diagnostic;
    }
    if(!gPlayTestSpeechTickets.empty()&&gPlayTestSpeechTickets[0])
        gPlayTestSpeechTickets[0]->gain=gStorylandSfxVolume;
    const auto separation=[](const auto& a,const auto& b) {return std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);};
    for(size_t index=1;index<gPlayTestSpeechTickets.size();++index) {
        if(!gPlayTestSpeechTickets[index]||gPlayTestSpeechTickets[index]->finished||index-1>=gNativePedestrians.size())continue;
        const auto& position=gNativePedestrians[index-1].position;
        gPlayTestSpeechTickets[index]->gain=std::clamp(1-separation(position,StorylandNativePoint{gPlayerWorldX,gPlayerWorldY,gPlayerWorldZ})/50.0f,0.0f,1.0f)*gStorylandSfxVolume;
    }
    for(auto it=gPlayTestMissionSpeechTickets.begin();it!=gPlayTestMissionSpeechTickets.end();) {
        const auto actor=gPlayTestMissionEnvironment.missionCharacters.find(it->first);
        if(actor==gPlayTestMissionEnvironment.missionCharacters.end()) {
            if(it->second)it->second->cancelled=true;
            gPlayTestMissionSpeechStates.erase(it->first);
            it=gPlayTestMissionSpeechTickets.erase(it);
            continue;
        }
        if(it->second&&!it->second->finished) {
            const auto& character=actor->second;
            it->second->gain=std::clamp(1-std::hypot(character.x-gPlayerWorldX,
                character.y-gPlayerWorldY,character.z-gPlayerWorldZ)/50.0f,0.0f,1.0f)*gStorylandSfxVolume;
        }
        ++it;
    }

}
