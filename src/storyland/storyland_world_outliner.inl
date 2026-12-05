// The outliner lists loaded data; it does not imply that unloaded sectors exist.
static void drawStorylandWorldOutliner() {
    if(!ImGui::CollapsingHeader("Scene objects"))return;
    static int selectedArea=-1;
    static size_t selectedPlacement=SIZE_MAX;
    static ImGuiTextFilter filter;
    filter.Draw("Search###Filter outliner");
    ImGui::TextDisabled("Loaded areas and visible game objects");
    if(ImGui::TreeNode("World data (DTZ)###DTZ / IPL / IDE")) {
        ImGui::TextWrapped("Source: %s",narrow(gDtzArchive.sourcePath()).c_str());
        ImGui::Text("Placed objects: %zu",gDtzArchive.nativeWorld().instances.size());
        ImGui::TextDisabled("Object positions and model details come from GAME.DTZ.");
        ImGui::TreePop();
    }
    if(ImGui::TreeNode("World objects###LVZ / IMG and native model instances")) {
        for(size_t area=0;area<gAreaArchives.size();++area) {
            auto* browser=int(area)==gActiveAreaArchive?&gArchiveBrowser:gAreaArchives[area].browser.get();
            if(!browser)continue;
            ImGui::PushID(int(area));
            const std::string areaName=narrow(gAreaArchives[area].name);
            if(ImGui::TreeNode("area","%s (%zu)",areaName.c_str(),browser->placements().size())) {
                for(int category=0;category<3;++category) {
                    const char* title=category==0?"Objects###Model instances":category==1?"Distant objects###LOD":"Far distant objects###SLOD";
                    if(!ImGui::TreeNode(title))continue;
                    const auto& placements=browser->placements();
                    size_t displayed=0;
                    for(size_t index=0;index<placements.size();++index) {
                        const auto& placement=placements[index];
                        const int pass=placement.passName=="SUPERLOD"?2:placement.passName=="LOD"?1:0;
                        if(pass!=category)continue;
                        const auto name=browser->resourceDisplayName(placement.resourceIndex);
                        if(!filter.PassFilter(name.c_str()))continue;
                        if(displayed++>=512)continue;
                        ImGui::PushID(int(index));
                        if(ImGui::Selectable(name.c_str(),selectedArea==int(area)&&selectedPlacement==index)) {
                            selectedArea=int(area);selectedPlacement=index;
                            for(const auto& item:gTestSceneItems)
                                if(item.kind==StorylandTestSceneKind::Building&&item.area==int(area)&&item.index==int(index)) {
                                    gTestSceneSelection=item;break;
                                }
                        }
                        ImGui::PopID();
                    }
                    if(displayed>512)ImGui::TextDisabled("Showing 512 of %zu matches. Use Search to narrow the list.",displayed);
                    ImGui::TreePop();
                }
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
        ImGui::TreePop();
    }
    if(ImGui::TreeNode("Objects in the running game###Runtime-spawned entities")) {
        for(const auto& item:gTestSceneItems) {
            if(item.kind==StorylandTestSceneKind::Building||!filter.PassFilter(item.name.c_str()))continue;
            ImGui::PushID(int(item.kind));ImGui::PushID(item.index);
            if(ImGui::Selectable(item.name.c_str()))gTestSceneSelection=item;
            ImGui::PopID();ImGui::PopID();
        }
        ImGui::TextDisabled("Shows game objects currently in view.");
        ImGui::TreePop();
    }
    if(selectedArea<0||size_t(selectedArea)>=gAreaArchives.size())return;
    auto* browser=selectedArea==gActiveAreaArchive?&gArchiveBrowser:gAreaArchives[size_t(selectedArea)].browser.get();
    if(!browser||selectedPlacement>=browser->placements().size())return;
    const auto& placement=browser->placements()[selectedPlacement];
    const StorylandWorldMesh* mesh=nullptr;
    for(const auto& candidate:browser->worldMeshes())if(candidate.resourceIndex==placement.resourceIndex) {
        if(!mesh||candidate.sectorIndex==placement.sectorIndex)mesh=&candidate;
        if(candidate.sectorIndex==placement.sectorIndex)break;
    }
    ImGui::SeparatorText("Selected object");
    ImGui::TextWrapped("%s",browser->resourceDisplayName(placement.resourceIndex).c_str());
    if(mesh&&mesh->nativeModelInfoId>=0)ImGui::Text("Model ID: %d",mesh->nativeModelInfoId);
    else ImGui::TextDisabled("Model ID: unavailable");
    ImGui::Text("Source: %s",browser->hasNativeScenery()?"GAME.DTZ":"LVZ / IMG");
    ImGui::Text("Sector: %u (%u, %u)",placement.sectorIndex,placement.sectorX,placement.sectorY);
    ImGui::Text("Position: %.3f, %.3f, %.3f",placement.x,placement.y,placement.z);
    if(placement.nativeDrawDistance>0)ImGui::Text("Draw distance: %.2f",placement.nativeDrawDistance);
    else ImGui::TextDisabled("Draw distance: unavailable");
    if(mesh&&mesh->nativeModelInfoId>=0) {
        const auto collision=gDtzArchive.nativeWorld().collisionModels.find(uint32_t(mesh->nativeModelInfoId));
        if(collision!=gDtzArchive.nativeWorld().collisionModels.end())
            ImGui::Text("Collision: model %d, slot %u",mesh->nativeModelInfoId,unsigned(collision->second.collisionSlot));
        else ImGui::TextDisabled("Collision: not loaded for this model");
    } else ImGui::TextDisabled("Collision data: unavailable");
    if(ImGui::TreeNode("Source details")) {
        if(browser->hasLvzContext())ImGui::TextWrapped("LVZ: %s",narrow(browser->lvzPath()).c_str());
        if(browser->hasImgContext())ImGui::TextWrapped("IMG: %s",narrow(browser->imgPath()).c_str());
        ImGui::Text("Resource: %u  IPL placement: %u",placement.resourceIndex,placement.iplId);
        ImGui::Text("Drawing group: %s",placement.passName.c_str());
        ImGui::TreePop();
    }
    if(mesh&&ImGui::TreeNode("Textures###Associated texture material IDs")) {
        std::set<uint32_t> ids;
        for(const auto& triangle:mesh->triangles)if(triangle.textureId!=UINT32_MAX)ids.insert(triangle.textureId);
        if(ids.empty())ImGui::TextDisabled("No texture entries in this model.");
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
