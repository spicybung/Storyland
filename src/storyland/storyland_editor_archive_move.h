#pragma once

#include "src/leeds/storyland_dtz_vcs_dummy_move.h"
#include "src/storyland/storyland_editor_transform.h"
#include "src/storyland/storyland_native_dummy_owner.h"

inline bool storylandEditorStageArchiveMove(StorylandArchiveBrowser& browser,StorylandDtzArchive& archive,
    bool vcs,size_t placementIndex,const StorylandArchiveBrowser* scenery,
    const std::vector<const StorylandArchiveBrowser*>& otherAreas,const std::array<float,3>& position,
    std::vector<uint8_t>& staged,std::string& error) {
    if(browser.hasNativeScenery()) {error="Live archive movement currently requires a compiled LVZ/IMG placement.";return false;}
    if(placementIndex>=browser.placements().size()) {error="The selected placement no longer exists.";return false;}
    const auto placement=browser.placements()[placementIndex];
    uint32_t pool=UINT32_MAX,index=UINT32_MAX;
    if(!storylandFindNativeWorldOwner(browser,archive,placementIndex,scenery,pool,index,error))return false;
    auto& world=archive.nativeWorld();
    const auto owner=std::find_if(world.instances.begin(),world.instances.end(),[&](const auto& instance) {
        return instance.poolHeader==pool&&instance.poolIndex==index;
    });
    if(owner==world.instances.end()) {error="This object's collision shape is no longer available.";return false;}
    const auto collision=world.collisionModels.find(owner->modelId);
    if(collision==world.collisionModels.end()) {error="The selected model has no loaded collision shape.";return false;}
    const auto normalizations=scenery?storylandNativeRenderNormalizations(*scenery):
        std::map<uint32_t,std::vector<StorylandNativeRenderNormalization>>{};
    size_t totalBindings=0;
    const auto verify=[&](const StorylandArchiveBrowser& area) {
        if(area.hasNativeScenery())return true;
        std::vector<size_t> bindings;
        if(!storylandFindNativeObjectRenderPlacements(area,archive,*owner,bindings,error,
            scenery?&normalizations:nullptr))return false;
        if(&area==&browser&&std::find(bindings.begin(),bindings.end(),placementIndex)==bindings.end()) {
            error="The selected render placement could not be verified.";return false;
        }
        totalBindings+=bindings.size();return true;
    };
    if(!verify(browser))return false;
    for(const auto* area:otherAreas)
        if(area&&area!=&browser&&!verify(*area))return false;
    if(totalBindings!=1) {error="This object has multiple or missing render placements; moving all linked LODs is not yet supported.";return false;}
    auto matrix=owner->matrix;
    matrix[12]+=position[0]-placement.x;matrix[13]+=position[1]-placement.y;matrix[14]+=position[2]-placement.z;
    if(!std::all_of(matrix.begin(),matrix.end(),[](float value){return std::isfinite(value);})) {
        error="Enter valid numbers for the position.";return false;
    }
    const std::array<float,3> nativePosition{matrix[12],matrix[13],matrix[14]};
    const auto& source=staged.empty()?archive.unpackedBytes():staged;
    std::vector<uint8_t> linked;
    const bool ok=pool==0x2c?storylandMoveDtzDummy(source,vcs,index,nativePosition,collision->second,linked,error):
        storylandMoveDtzBuilding(source,vcs,index,nativePosition,collision->second,linked,error);
    if(!ok)return false;
    const size_t liveIndex=size_t(owner-world.instances.begin());
    std::string report;
    if(!browser.moveWorldPlacement(placementIndex,position[0],position[1],position[2],report,error))return false;
    if(!storylandSetNativeInstanceMatrix(world,liveIndex,matrix)) {
        error="The live collision instance could not be updated.";return false;
    }
    staged=std::move(linked);error.clear();return true;
}
