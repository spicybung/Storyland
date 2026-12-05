#pragma once

#include "src/storyland/storyland_live_vehicle_control.h"
#include "src/storyland/storyland_live_vehicle_mutation.h"
#include "src/storyland/storyland_play_test_runtime.h"
#include "src/storyland/storyland_mission_vm.h"
#include "imgui.h"
#include <algorithm>
#include <cstdio>
#include <vector>

inline void storylandDrawLiveVehicleInspector(StorylandPlayTestRuntime& runtime,
    std::vector<StorylandNativeTrafficActor>& actors,const StorylandNativePaths& paths,
    size_t index,StorylandMissionEnvironment* world=nullptr) {
    if(index>=actors.size()||index>=runtime.vehicles.size()) {
        ImGui::TextDisabled("Vehicle is no longer available.");
        return;
    }
    auto& actor=actors[index];
    auto& vehicle=runtime.vehicles[index];
    ImGui::PushID(static_cast<int>(index));
    ImGui::Text("Vehicle %zu | model %zu",index,vehicle.model);
    ImGui::Text("Position: %.2f, %.2f, %.2f",actor.position.x,actor.position.y,actor.position.z);
    float health=vehicle.health;
    if(ImGui::DragFloat("Health",&health,1.0f,0.0f,10000.0f,"%.1f",ImGuiSliderFlags_AlwaysClamp))
        storylandSetLiveVehicleHealth(vehicle,world,health);
    bool collision=vehicle.collisionEnabled;
    if(ImGui::Checkbox("Collision enabled",&collision))storylandSetLiveVehicleCollision(vehicle,world,collision);
    float speed=vehicle.speed;
    if(ImGui::DragFloat("Forward speed (m/s)",&speed,0.1f,-100.0f,100.0f,"%.2f",ImGuiSliderFlags_AlwaysClamp))
        storylandSetLiveVehicleSpeed(vehicle,world,speed);
    ImGui::DragFloat("Sideways speed (m/s)",&vehicle.lateralSpeed,0.1f,-100.0f,100.0f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
    float& verticalSpeed=vehicle.nativeDefinition.hasNativeSuspension&&vehicle.grounded?
        vehicle.suspensionVelocity:vehicle.verticalSpeed;
    ImGui::DragFloat("Up/down speed (m/s)",&verticalSpeed,0.1f,-100.0f,100.0f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
    ImGui::Text("Steering angle: %.1f degrees",vehicle.steeringAngle);
    if(vehicle.editorAiTargetSpeedValid)ImGui::Text("Driver target speed: %.2f m/s",vehicle.editorAiTargetSpeed);
    else ImGui::TextDisabled("Driver target speed: not available yet");
    if(ImGui::Checkbox("Set target speed",&vehicle.editorSpeedOverride)&&vehicle.editorSpeedOverride)
        vehicle.editorDesiredSpeed=vehicle.editorAiTargetSpeedValid?
            std::max(0.0f,vehicle.editorAiTargetSpeed):std::max(0.0f,vehicle.speed);
    ImGui::BeginDisabled(!vehicle.editorSpeedOverride);
    ImGui::DragFloat("Target speed (m/s)",&vehicle.editorDesiredSpeed,0.1f,0.0f,100.0f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
    ImGui::EndDisabled();
    ImGui::TextDisabled("Traffic, traffic lights and road conditions can slow the vehicle down.");
    ImGui::BeginDisabled(!vehicle.editorSteeringSupported);
    if(ImGui::Checkbox("Set steering angle",&vehicle.editorSteeringOverride)&&vehicle.editorSteeringOverride)
        vehicle.editorSteeringAngle=vehicle.steeringAngle;
    ImGui::BeginDisabled(!vehicle.editorSteeringOverride);
    const float steerLimit=std::max(1.0f,std::fabs(vehicle.handlingSteerLock));
    ImGui::SliderFloat("Steering angle (degrees)",&vehicle.editorSteeringAngle,-steerLimit,steerLimit,"%.1f");
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    if(!vehicle.editorSteeringSupported)ImGui::TextDisabled("Steering cannot be changed while the vehicle is doing this.");
    if(index==static_cast<size_t>(std::max(runtime.occupiedVehicle,-1))&&runtime.occupiedVehicle>=0)
        ImGui::TextUnformatted("Control: player");
    else if(vehicle.coopControlled)ImGui::TextUnformatted("Control: other player");
    else if(vehicle.positionFrozen)ImGui::TextUnformatted("Control: frozen");
    else if(vehicle.parked||(!vehicle.hasDriver&&!vehicle.missionDriver))ImGui::TextUnformatted("Control: parked or no driver");
    else if(vehicle.waitingForSignal)ImGui::TextUnformatted("Driver: waiting at a traffic light");
    else if(vehicle.editorPedestrianAhead)ImGui::TextUnformatted("Driver: person ahead");
    else if(vehicle.editorTrafficAhead)ImGui::TextUnformatted("Driver: traffic ahead");
    else if(vehicle.policePursuing)ImGui::TextUnformatted("Driver: police pursuit");
    else if(vehicle.aiActive)ImGui::Text("Driver task %d | driving style %d",int(vehicle.aiMission),int(vehicle.drivingStyle));
    else ImGui::TextUnformatted("Driver: following the traffic route");
    ImGui::Text("Current path point: %u | next: %u | previous: %u",actor.node,actor.nextNode,actor.previousNode);
    if(actor.node<paths.nodes.size()) {
        char selected[48];std::snprintf(selected,sizeof(selected),"%u",actor.nextNode);
        ImGui::BeginDisabled(actor.destinationRouteValid);
        if(ImGui::BeginCombo("Next path point",selected)) {
            for(const auto& link:paths.nodes[actor.node].links) {
                if(link.target>=paths.nodes.size())continue;
                const auto& next=paths.nodes[link.target];
                if(!next.vehicle||next.disabled||next.water!=actor.water||
                    (link.nativeLanes&&!actor.water&&link.lanes==0))continue;
                char label[96];std::snprintf(label,sizeof(label),"%u (%.1f, %.1f, %.1f)",
                    link.target,next.position.x,next.position.y,next.position.z);
                if(ImGui::Selectable(label,link.target==actor.nextNode))
                    storylandSetLiveVehicleNextNode(actor,paths,link.target);
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        if(actor.destinationRouteValid)ImGui::TextDisabled("The mission controls the next path point.");
    }
    if(ImGui::TreeNode("Wheels and ground")) {
        if(!vehicle.contactsValid)ImGui::TextDisabled("Wheel ground checks are not available for this vehicle.");
        else for(size_t wheel=0;wheel<vehicle.wheelContacts.size();++wheel) {
            const auto& point=vehicle.wheelContactPoints[wheel];
            ImGui::Text("Wheel %zu: %s | surface %u | point %.2f, %.2f, %.2f | slip %.2f",
                wheel,vehicle.wheelContacts[wheel]?"on ground":"in air",unsigned(vehicle.wheelSurfaces[wheel]),
                point.x,point.y,point.z,vehicle.wheelTyreSlip[wheel]);
        }
        ImGui::TreePop();
    }
    ImGui::PopID();
}
