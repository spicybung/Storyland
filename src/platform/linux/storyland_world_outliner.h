#pragma once

#include "storyland_linux_session.h"
#include <imgui.h>
#include <set>

inline void storylandDrawPortableWorldOutliner(StorylandLinuxSession& session) {
    if(!ImGui::CollapsingHeader("Scene objects")||!session.loaded())return;
    static int selectedArea=-1;
    static size_t selectedPlacement=SIZE_MAX;
    static ImGuiTextFilter filter;
    filter.Draw("Search###Filter outliner");
    if(ImGui::TreeNode("Game world (DTZ)###DTZ / IPL / IDE")) {
        ImGui::TextWrapped("DTZ: %s",std::filesystem::path(session.archive.sourcePath()).string().c_str());
        ImGui::Text("Placed objects: %zu",session.archive.nativeWorld().instances.size());
        ImGui::TextDisabled("Shows object positions and model details read from the game files.");
        ImGui::TreePop();
    }
    if(ImGui::TreeNode("World objects###LVZ / IMG and native model instances")) {
        for(size_t area=0;area<session.areas.size();++area) {
            const auto* browser=session.areas[area].get();if(!browser)continue;
            ImGui::PushID(int(area));
            const std::string label=browser->hasNativeScenery()?"DTZ map objects":
                std::filesystem::path(browser->lvzPath()).filename().string();
            if(ImGui::TreeNode("area","%s (%zu)",label.c_str(),browser->placements().size())) {
                for(int category=0;category<3;++category) {
                    if(!ImGui::TreeNode(category==0?"Objects###Model instances":category==1?"Distant objects###LOD":"Far-distance objects###SLOD"))continue;
                    size_t displayed=0;
                    const auto& placements=browser->placements();
                    for(size_t index=0;index<placements.size();++index) {
                        const auto& p=placements[index];
                        const int pass=p.passName=="SUPERLOD"?2:p.passName=="Distant objects###LOD"?1:0;
                        if(pass!=category)continue;
                        const auto name=browser->resourceDisplayName(p.resourceIndex);
                        if(!filter.PassFilter(name.c_str()))continue;
                        if(displayed++>=512)continue;
                        ImGui::PushID(int(index));
                        if(ImGui::Selectable(name.c_str(),selectedArea==int(area)&&selectedPlacement==index)) {
                            selectedArea=int(area);selectedPlacement=index;
                        }
                        ImGui::PopID();
                    }
                    if(displayed>512)ImGui::TextDisabled("Showing 512 of %zu matches; use Filter.",displayed);
                    ImGui::TreePop();
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
        ImGui::TreePop();
    }
    if(ImGui::TreeNode("Live game objects###Runtime-spawned entities")) {
        ImGui::Text("Vehicles: %zu",session.runtime.vehicles.size());
        ImGui::Text("Pedestrians: %zu",session.runtime.pedestrians.size());
        ImGui::Text("Mission characters: %zu",session.environment.missionCharacters.size());
        ImGui::Text("Script objects: %zu",session.environment.objects.size());
        ImGui::TreePop();
    }
    if(selectedArea<0||size_t(selectedArea)>=session.areas.size())return;
    const auto* browser=session.areas[size_t(selectedArea)].get();
    if(!browser||selectedPlacement>=browser->placements().size())return;
    const auto& p=browser->placements()[selectedPlacement];
    const StorylandWorldMesh* mesh=nullptr;
    for(const auto& candidate:browser->worldMeshes())if(candidate.resourceIndex==p.resourceIndex) {
        if(!mesh||candidate.sectorIndex==p.sectorIndex)mesh=&candidate;
        if(candidate.sectorIndex==p.sectorIndex)break;
    }
    ImGui::SeparatorText("Selected object");
    ImGui::TextWrapped("%s",browser->resourceDisplayName(p.resourceIndex).c_str());
    if(mesh&&mesh->nativeModelInfoId>=0)ImGui::Text("Model ID: %d",mesh->nativeModelInfoId);
    else ImGui::TextDisabled("Model ID: unavailable");
    ImGui::Text("Source: %s",browser->hasNativeScenery()?"DTZ map objects":"LVZ / IMG");
    ImGui::Text("Sector: %u (%u, %u)",p.sectorIndex,p.sectorX,p.sectorY);
    ImGui::Text("Position: %.3f, %.3f, %.3f",p.x,p.y,p.z);
    if(p.nativeDrawDistance>0)ImGui::Text("Draw distance: %.2f",p.nativeDrawDistance);
    else ImGui::TextDisabled("Draw distance: unavailable");
    if(mesh&&mesh->nativeModelInfoId>=0) {
        const auto found=session.archive.nativeWorld().collisionModels.find(uint32_t(mesh->nativeModelInfoId));
        if(found!=session.archive.nativeWorld().collisionModels.end())
            ImGui::Text("Collision: model %d, slot %u",mesh->nativeModelInfoId,unsigned(found->second.collisionSlot));
        else ImGui::TextDisabled("Collision: not loaded for this model");
    } else ImGui::TextDisabled("Collision reference: unavailable");
    if(ImGui::TreeNode("Source details")) {
        if(browser->hasLvzContext())ImGui::TextWrapped("LVZ: %s",std::filesystem::path(browser->lvzPath()).string().c_str());
        if(browser->hasImgContext())ImGui::TextWrapped("IMG: %s",std::filesystem::path(browser->imgPath()).string().c_str());
        ImGui::Text("Resource: %u  IPL placement: %u",p.resourceIndex,p.iplId);
        ImGui::Text("Draw pass: %s",p.passName.c_str());
        ImGui::TreePop();
    }
    if(mesh&&ImGui::TreeNode("Textures###Associated texture material IDs")) {
        std::set<uint32_t> ids;
        for(const auto& triangle:mesh->triangles)if(triangle.textureId!=UINT32_MAX)ids.insert(triangle.textureId);
        if(ids.empty())ImGui::TextDisabled("No texture IDs were found in this model.");
        for(const auto id:ids) {
            bool found=false;
            for(const auto& texture:browser->directTextures())if(texture.materialId>=0&&uint32_t(texture.materialId)==id) {
                ImGui::Text("%u: %s",id,texture.name.c_str());found=true;
            }
            if(!found)ImGui::Text("%u (name unavailable)",id);
        }
        ImGui::TreePop();
    }
}
