#pragma once

#include "src/storyland/storyland_play_test_runtime.h"
#include "src/storyland/storyland_mission_vm.h"
#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <vector>

// These controls edit the active simulation; no archive or save is modified.
inline void storylandDrawLivePlayerProperties(StorylandPlayTestRuntime& runtime,
    StorylandMissionEnvironment& world) {
    if(!ImGui::TreeNode("Player")) return;
    if(ImGui::DragFloat("Health##livePlayer",&runtime.health,0.5f,0.0f,runtime.maximumHealth(),"%.1f"))
        world.health=runtime.health;
    if(ImGui::DragFloat("Armour##livePlayer",&runtime.armour,0.5f,0.0f,runtime.maximumArmour(),"%.1f"))
        world.armour=runtime.armour;
    ImGui::DragFloat("Movement speed##livePlayer",&runtime.movementSpeed,0.05f,0.0f,100.0f,"%.2f");
    ImGui::DragFloat("Up/down speed##livePlayer",&runtime.verticalSpeed,0.05f,-100.0f,100.0f,"%.2f");
    ImGui::TextDisabled("Moving the player may change this speed again.");
    ImGui::TreePop();
}

inline void storylandDrawLivePedestrianProperties(StorylandPlayTestRuntime& runtime,
    std::vector<StorylandNativeTrafficActor>& actors,size_t index) {
    if(index>=runtime.pedestrians.size()||index>=actors.size()) {
        ImGui::TextDisabled("This person is no longer in the game."); return;
    }
    auto& ped=runtime.pedestrians[index];
    auto& actor=actors[index];
    ImGui::DragFloat("Health##livePed",&ped.health,0.5f,0.0f,10000.0f,"%.1f");
    ImGui::DragFloat("Armour##livePed",&ped.armour,0.5f,0.0f,10000.0f,"%.1f");
    ImGui::Checkbox("Hostile##livePed",&ped.hostile);
    static const char* states[]={"Walk","Idle","Flee","Combat","Dead"};
    int state=int(ped.state);
    if(state>=0&&state<int(std::size(states))&&ImGui::Combo("Behavior##livePed",&state,states,int(std::size(states))))
        ped.state=static_cast<StorylandPedState>(state);
    ImGui::Text("Current path point: %u",actor.node);
    ImGui::Text("Next path point: %u",actor.nextNode);
    ImGui::Text("Animation group: %d",ped.stats.animationGroup);
    float target[3]={ped.fleePosition.x,ped.fleePosition.y,ped.fleePosition.z};
    if(ImGui::DragFloat3("Escape destination##livePed",target,0.1f)&&
        std::isfinite(target[0])&&std::isfinite(target[1])&&std::isfinite(target[2]))
        ped.fleePosition={target[0],target[1],target[2]};
    ImGui::TextDisabled("The game may change this person's behavior or destination while running.");
}

inline void storylandDrawLiveMissionPedestrianProperties(StorylandMissionEnvironment& world,int32_t handle) {
    auto found=world.missionCharacters.find(handle);
    if(found==world.missionCharacters.end()) {ImGui::TextDisabled("This mission character is no longer active.");return;}
    auto& ped=found->second;
    ImGui::DragFloat("Health##liveMissionPed",&ped.health,0.5f,0.0f,10000.0f,"%.1f");
    ImGui::DragFloat("Armour##liveMissionPed",&ped.armour,0.5f,0.0f,10000.0f,"%.1f");
    ImGui::Checkbox("Collision##liveMissionPed",&ped.collisionEnabled);
    ImGui::Checkbox("Freeze position##liveMissionPed",&ped.positionFrozen);
    ImGui::Checkbox("Visible##liveMissionPed",&ped.visible);
    ImGui::InputInt("Task ID##liveMissionPed",&ped.objective);
    ImGui::InputInt("Target ID##liveMissionPed",&ped.objectiveTarget);
    float target[2]={ped.targetX,ped.targetY};
    if(ImGui::DragFloat2("Walk destination XY##liveMissionPed",target,0.1f)&&
        std::isfinite(target[0])&&std::isfinite(target[1])) {
        ped.targetX=target[0];ped.targetY=target[1];
    }
    ImGui::DragFloat("Walk speed##liveMissionPed",&ped.walkSpeed,0.05f,0.0f,100.0f);
    ImGui::Checkbox("Walk to target##liveMissionPed",&ped.walkingToTarget);
    bool changed=ImGui::InputInt("Animation group##liveMissionPed",&ped.animationGroup);
    changed=ImGui::InputInt("Animation ID##liveMissionPed",&ped.animationId)||changed;
    if(changed) {
        ped.animationStartedAt=world.gameMilliseconds;
        world.scriptedCharacterAnimations.erase(handle);
        world.pedAnimationRequests.erase(handle);
    }
    ImGui::Checkbox("Animation loop##liveMissionPed",&ped.animationLoop);
    ImGui::TextDisabled("Animation IDs and AI objectives must exist in this game's loaded data.");
}

inline void storylandDrawLiveObjectProperties(StorylandMissionEnvironment& world,int32_t handle) {
    auto found=std::find_if(world.objects.begin(),world.objects.end(),[&](const auto& item){return item.handle==handle;});
    if(found==world.objects.end()) {ImGui::TextDisabled("This object is no longer active.");return;}
    auto& object=*found;
    ImGui::Checkbox("Dynamic##liveObject",&object.dynamic);
    ImGui::Checkbox("Gravity##liveObject",&object.gravity);
    ImGui::Checkbox("Collision##liveObject",&object.collisionEnabled);
    ImGui::Checkbox("Freeze position##liveObject",&object.positionFrozen);
    ImGui::DragFloat3("Velocity##liveObject",object.velocity.data(),0.05f,-200.0f,200.0f);
    ImGui::DragFloat3("Angular velocity##liveObject",object.rotationVelocity.data(),0.05f,-100.0f,100.0f);
    ImGui::TextDisabled("Velocity applies when the object is dynamic and not frozen.");
}
