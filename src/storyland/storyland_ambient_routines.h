#pragma once

#include "src/storyland/storyland_play_test_runtime.h"
#include "src/storyland/storyland_pedestrian_route.h"
#include "src/storyland/storyland_native_speech.h"
#include "src/storyland/storyland_character_audio.h"

inline bool storylandAmbientRoutineAvailable(const StorylandRuntimePed& ped) {
    return ped.health>0&&ped.renderAlpha>0&&!ped.populationFadeOut&&ped.scriptHandle<0&&
        !ped.serviceVehicleIdentity&&!ped.emergencyScriptOwned&&!ped.emergencyTreating&&
        !ped.emergencyExtinguishing&&!ped.water.active&&!ped.hostile&&!ped.fleeActive&&
        !ped.policePursuing&&!ped.zombie.active&&!ped.melee.active&&!ped.ranged.active&&
        ped.coughTime<=0&&!ped.threatWaiting&&!ped.bulletReaction.knockdown&&!ped.contact.active();
}

inline const StorylandNativePathLink* storylandAmbientPedestrianLink(
    const StorylandNativePaths& paths,const StorylandNativeTrafficActor& actor) {
    if(actor.node>=paths.nodes.size()||actor.nextNode>=paths.nodes.size()||actor.node==actor.nextNode)
        return nullptr;
    const auto& first=paths.nodes[actor.node];const auto& second=paths.nodes[actor.nextNode];
    if(first.disabled||second.disabled||first.vehicle||second.vehicle||first.water||second.water)return nullptr;
    const auto found=std::find_if(first.links.begin(),first.links.end(),
        [&](const auto& link){return link.target==actor.nextNode;});
    return found==first.links.end()?nullptr:&*found;
}

inline bool storylandPedCrossingVehicleApproaches(const StorylandNativePoint& pedestrian,
    const StorylandNativePoint& destination,const StorylandNativePoint& vehicle,float heading,
    float signedSpeed,float halfLength,float halfWidth) {
    if(!std::isfinite(heading)||!std::isfinite(signedSpeed)||
        !std::isfinite(halfLength)||!std::isfinite(halfWidth)||halfLength<0||halfWidth<0||
        std::fabs(pedestrian.z-vehicle.z)>1.5f)return false;
    const float angle=heading*.01745329251994329577f;
    const float cosine=std::cos(angle),sine=std::sin(angle);
    const float dx=(pedestrian.x+destination.x)*.5f-vehicle.x;
    const float dy=(pedestrian.y+destination.y)*.5f-vehicle.y;
    const float along=(dx*cosine+dy*sine)*(signedSpeed<0?-1.0f:1.0f);
    const float lateral=std::fabs(-dx*sine+dy*cosine);
    return along>-halfLength&&along<std::fabs(signedSpeed)*2.0f+4&&lateral<halfWidth+1.5f;
}

inline int32_t storylandAmbientChatPartner(const StorylandPlayTestRuntime& runtime,
    const StorylandPedRoutineState& routine,size_t actorCount) {
    if(!routine.chatPartnerIdentity)return -1;
    const size_t count=std::min(actorCount,runtime.pedestrians.size());
    if(routine.chatPartner>=0&&size_t(routine.chatPartner)<count&&
        runtime.pedestrians[size_t(routine.chatPartner)].speechIdentity==routine.chatPartnerIdentity)
        return routine.chatPartner;
    for(size_t index=0;index<count;++index)
        if(runtime.pedestrians[index].speechIdentity==routine.chatPartnerIdentity)return int32_t(index);
    return -1;
}

inline void storylandEndAmbientChat(StorylandPlayTestRuntime& runtime,size_t index) {
    auto& ped=runtime.pedestrians[index];
    const int32_t partner=storylandAmbientChatPartner(runtime,ped.routine,runtime.pedestrians.size());
    const uint64_t identity=ped.routine.chatPartnerIdentity;
    if(partner>=0&&size_t(partner)<runtime.pedestrians.size()) {
        auto& other=runtime.pedestrians[size_t(partner)];
        if(other.speechIdentity==identity&&
            other.routine.chatPartnerIdentity==ped.speechIdentity) {
            other.routine.clear();other.routine.rejoinRoute=true;
            if(other.state==StorylandPedState::Idle&&storylandAmbientRoutineAvailable(other))
                other.state=StorylandPedState::Walk;
        }
    }
    ped.routine.clear();ped.routine.rejoinRoute=true;
    if(ped.state==StorylandPedState::Idle&&storylandAmbientRoutineAvailable(ped))
        ped.state=StorylandPedState::Walk;
}

inline void storylandInterruptAmbientRoutine(StorylandPlayTestRuntime& runtime,size_t index) {
    auto& routine=runtime.pedestrians[index].routine;
    if(routine.chatting())storylandEndAmbientChat(runtime,index);
    else routine.clear();
    routine.rejoinRoute=true;
}

inline bool storylandAmbientChatCandidate(const StorylandRuntimePed& ped,
    const StorylandNativePaths& paths,const StorylandNativeTrafficActor& actor) {
    if(!storylandAmbientRoutineAvailable(ped)||!ped.stats.valid||ped.timer>0||
        ped.routine.active()||ped.routine.chatCooldown>0||ped.patrol.group||
        ped.fortBaxterSoldier||ped.turfWarActorId||ped.extendedCrouch||ped.contact.active()||
        ped.state!=StorylandPedState::Walk||actor.crossingCommitted)return false;
    if(paths.vcs&&ped.stats.pedType==10)return false;
    const auto* link=storylandAmbientPedestrianLink(paths,actor);
    return link&&!link->crossesRoad;
}

inline bool storylandAdvanceAmbientChat(StorylandPlayTestRuntime& runtime,
    const StorylandNativePaths& paths,const StorylandNativeWorld* world,
    std::vector<StorylandNativeTrafficActor>& actors,size_t index,float seconds) {
    auto& ped=runtime.pedestrians[index];auto& actor=actors[index];auto& routine=ped.routine;
    if(routine.chatting()) {
        const int32_t partner=storylandAmbientChatPartner(runtime,routine,actors.size());
        if(!storylandAmbientRoutineAvailable(ped)||routine.remaining<=0||partner<0||
            size_t(partner)>=actors.size()||size_t(partner)>=runtime.pedestrians.size()) {
            storylandEndAmbientChat(runtime,index);return false;
        }
        auto& other=runtime.pedestrians[size_t(partner)];
        const auto& target=actors[size_t(partner)].position;
        if(!other.routine.chatting()||
            other.speechIdentity!=routine.chatPartnerIdentity||
            other.routine.chatPartnerIdentity!=ped.speechIdentity||!storylandAmbientRoutineAvailable(other)||
            std::hypot(target.x-actor.position.x,target.y-actor.position.y,target.z-actor.position.z)>5.0f) {
            storylandEndAmbientChat(runtime,index);return false;
        }
        routine.chatPartner=partner;other.routine.chatPartner=int32_t(index);
        const float desired=std::atan2(target.y-actor.position.y,target.x-actor.position.x)*57.2957795131f;
        const float rate=ped.stats.valid&&std::isfinite(ped.stats.headingChangeRate)?
            std::max(0.0f,ped.stats.headingChangeRate)*50.0f:375.0f;
        actor.yaw=StorylandPedNavigation::turn(actor.yaw,desired,rate,seconds);
        ped.state=StorylandPedState::Idle;ped.combatSpeed=0;
        if(routine.chatScratching) {
            const float duration=runtime.reactionBindings.duration?runtime.reactionBindings.duration(148,0):0;
            if(!std::isfinite(duration)||duration<=0||routine.animationTime>=duration) {
                routine.chatScratching=false;routine.animationTime=0;
            }
        }
        bool speaking=false;
        for(unsigned step=0;routine.speechDelay<=0&&step<6;++step) {
            routine.speechDelay+=.02f;
            if(routine.chatTalking) {
                if((routine.nextRandom()&0xFFFFu)<512u) {
                    routine.chatTalking=false;routine.animationTime=0;
                } else speaking=true;
            } else if(!routine.chatScratching) {
                if((routine.nextRandom()&0xFFFFu)<20u) {
                    routine.chatScratching=true;routine.animationTime=0;
                } else if(!paths.vcs||!other.routine.chatTalking) {
                    routine.chatTalking=true;
                    routine.animationTime=float(routine.nextRandom())*(3.0f/2147483648.0f);
                    speaking=true;
                }
            }
        }
        if(paths.vcs&&speaking) {
            StorylandPlayTestSoundEvent speech(StorylandPlayTestSound::Damage);
            speech.speaker=int(index);speech.speakerIdentity=ped.speechIdentity;
            speech.position=actor.position;speech.positioned=true;
            speech.nativeSpeech=int(StorylandSpeechEvent::Chat);
            runtime.soundEvents.push_back(speech);
        }
        return true;
    }
    if(routine.chatCheck>0||!storylandAmbientChatCandidate(ped,paths,actor))return false;
    routine.chatCheck=.2f;
    if(routine.nextRandom()>=1073741824u)return false;
    if(world) {
        uint8_t surface=0;
        const float hit=storylandTraceNativeGround(*world,
            {actor.position.x,actor.position.y,actor.position.z+.2f},
            {actor.position.x,actor.position.y,actor.position.z-.3f},surface);
        if(hit<1&&surface==1)return false;
    }
    for(size_t other=index+1;other<actors.size()&&other<runtime.pedestrians.size();++other) {
        auto& partner=runtime.pedestrians[other];const auto& candidate=actors[other];
        if(!storylandAmbientChatCandidate(partner,paths,candidate)||
            !storylandPedRoutineChatTypes(ped.stats.pedType,partner.stats.pedType))continue;
        if(paths.vcs&&(partner.stats.modelId==54||partner.stats.modelId==66||
            partner.stats.modelId==67||partner.stats.modelId==68))continue;
        const float dx=candidate.position.x-actor.position.x,dy=candidate.position.y-actor.position.y;
        const float separation=std::hypot(dx,dy,candidate.position.z-actor.position.z);
        if(separation<.65f||separation>=1.8f)continue;
        constexpr float radians=.01745329251994329577f;
        const float forwardMinimum=std::hypot(dx,dy)*.5f;
        if(dx*std::cos(actor.yaw*radians)+dy*std::sin(actor.yaw*radians)<=forwardMinimum||
            dx*std::cos(candidate.yaw*radians)+dy*std::sin(candidate.yaw*radians)>=-forwardMinimum)continue;
        if(world&&storylandTraceNativeSegment(*world,
            {actor.position.x,actor.position.y,actor.position.z+1.0f},
            {candidate.position.x,candidate.position.y,candidate.position.z+1.0f})<.99f)continue;
        if(!ped.speechIdentity)ped.speechIdentity=storylandNewCharacterSpeechIdentity();
        if(!partner.speechIdentity)partner.speechIdentity=storylandNewCharacterSpeechIdentity();
        const float duration=10.0f+float((routine.nextRandom()&0xFFFFu)%4000u)*.001f;
        routine.begin(StorylandPedRoutinePhase::Chat,duration);
        partner.routine.begin(StorylandPedRoutinePhase::Chat,duration);
        routine.chatPartner=int32_t(other);routine.chatPartnerIdentity=partner.speechIdentity;
        partner.routine.chatPartner=int32_t(index);partner.routine.chatPartnerIdentity=ped.speechIdentity;
        ped.state=partner.state=StorylandPedState::Idle;
        ped.combatSpeed=partner.combatSpeed=0;
        return storylandAdvanceAmbientChat(runtime,paths,world,actors,index,seconds);
    }
    return false;
}
