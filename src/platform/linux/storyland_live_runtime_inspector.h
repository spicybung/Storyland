#pragma once

#include "src/platform/linux/storyland_linux_session.h"
#include "src/storyland/storyland_live_entity_inspector.h"
#include "src/storyland/storyland_live_vehicle_inspector.h"
#include "imgui.h"

inline void storylandDrawPortableLiveRuntimeInspector(StorylandLinuxSession& session) {
    if(!session.active()||session.isPlayingGame())return;
    if(!ImGui::CollapsingHeader("Edit running game"))return;
    ImGui::TextWrapped("Changes affect the current game only. They are not saved to the game files.");
    storylandDrawLivePlayerProperties(session.runtime,session.environment);
    if(ImGui::TreeNode("Vehicles")) {
        static uint64_t selectedIdentity=0,nextIdentity=1;
        const size_t count=std::min(session.vehicles.size(),session.runtime.vehicles.size());
        size_t selected=count;
        for(size_t i=0;i<count;++i) {
            auto& vehicle=session.runtime.vehicles[i];
            if(!vehicle.editorInspectionIdentity)vehicle.editorInspectionIdentity=nextIdentity++;
            if(vehicle.editorInspectionIdentity==selectedIdentity)selected=i;
        }
        if(selected==count)selectedIdentity=0;
        if(ImGui::BeginCombo("Vehicle",selected==count?"Select vehicle":std::to_string(selected).c_str())) {
            for(size_t i=0;i<count;++i) {
                const auto& v=session.runtime.vehicles[i];
                char label[80];std::snprintf(label,sizeof(label),"%zu: model asset %zu%s",i,v.model,
                    int(i)==session.runtime.occupiedVehicle?" (player)":"");
                if(ImGui::Selectable(label,selected==i)) {selected=i;selectedIdentity=v.editorInspectionIdentity;}
            }
            ImGui::EndCombo();
        }
        if(selected<count)storylandDrawLiveVehicleInspector(session.runtime,session.vehicles,
            session.runtime.livePaths,selected,&session.environment);
        ImGui::TreePop();
    }
    if(ImGui::TreeNode("Pedestrians")) {
        static int selected=-1;
        if(selected<0||size_t(selected)>=session.pedestrians.size()||
            size_t(selected)>=session.runtime.pedestrians.size())selected=-1;
        if(ImGui::BeginCombo("Pedestrian",selected<0?"Select pedestrian":std::to_string(selected).c_str())) {
            const size_t count=std::min(session.pedestrians.size(),session.runtime.pedestrians.size());
            for(size_t i=0;i<count;++i) {
                char label[64];std::snprintf(label,sizeof(label),"Pedestrian %zu",i);
                if(ImGui::Selectable(label,selected==int(i)))selected=int(i);
            }
            ImGui::EndCombo();
        }
        if(selected>=0)storylandDrawLivePedestrianProperties(session.runtime,session.pedestrians,size_t(selected));
        ImGui::TreePop();
    }
    if(ImGui::TreeNode("Mission characters")) {
        static int32_t selected=-1;
        if(session.environment.missionCharacters.find(selected)==session.environment.missionCharacters.end())selected=-1;
        if(ImGui::BeginCombo("Character",selected<0?"Select character":std::to_string(selected).c_str())) {
            for(const auto& entry:session.environment.missionCharacters) {
                char label[64];std::snprintf(label,sizeof(label),"Character %d",entry.first);
                if(ImGui::Selectable(label,selected==entry.first))selected=entry.first;
            }
            ImGui::EndCombo();
        }
        if(selected>=0) {
            storylandDrawLiveMissionPedestrianProperties(session.environment,selected);
            const auto character=session.environment.missionCharacters.find(selected);
            if(character!=session.environment.missionCharacters.end()&&character->second.vehicle>=0) {
                const auto car=session.environment.missionVehicles.find(character->second.vehicle);
                if(car!=session.environment.missionVehicles.end()&&car->second.spawnedSlot>=0&&
                    ImGui::TreeNode("Character's vehicle")) {
                    storylandDrawLiveVehicleInspector(session.runtime,session.vehicles,session.runtime.livePaths,
                        size_t(car->second.spawnedSlot),&session.environment);
                    ImGui::TreePop();
                }
            }
        }
        ImGui::TreePop();
    }
    if(ImGui::TreeNode("Script objects")) {
        static int32_t selected=-1;
        const auto& objects=session.environment.objects;
        if(std::none_of(objects.begin(),objects.end(),[&](const auto& object){return object.handle==selected;}))selected=-1;
        if(ImGui::BeginCombo("Object",selected<0?"Select object":std::to_string(selected).c_str())) {
            for(const auto& object:objects) {
                char label[80];std::snprintf(label,sizeof(label),"Object %d: model %d",object.handle,object.model);
                if(ImGui::Selectable(label,selected==object.handle))selected=object.handle;
            }
            ImGui::EndCombo();
        }
        if(selected>=0)storylandDrawLiveObjectProperties(session.environment,selected);
        ImGui::TreePop();
    }
}
