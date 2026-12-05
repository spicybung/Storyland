#pragma once

#include "src/storyland/storyland_native_scenery_visibility.h"
#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

// Return an owner only when the native model and the full compiled transform
// identify one entity. Nearby entities or coincident LODs are never guessed.
inline bool storylandFindNativeWorldOwner(const StorylandArchiveBrowser& browser,
    const StorylandDtzArchive& archive,size_t placementIndex,
    const StorylandArchiveBrowser* nativeScenery,uint32_t& poolHeader,uint32_t& poolIndex,std::string& error) {
    error.clear();
    poolHeader=UINT32_MAX;poolIndex=UINT32_MAX;
    if(placementIndex>=browser.placements().size()) {
        error="Selected world placement does not exist.";return false;
    }
    const auto& placement=browser.placements()[placementIndex];
    if(browser.hasNativeScenery()) {
        if(placement.nativeInstanceIndex==UINT32_MAX||(placement.nativePoolHeader!=0x2c&&placement.nativePoolHeader!=0x24)) {
            error="Selected placement has no supported native entity identity.";return false;
        }
        const auto& instances=archive.nativeWorld().instances;
        const auto owner=std::find_if(instances.begin(),instances.end(),[&](const auto& item) {
            return item.poolHeader==placement.nativePoolHeader&&item.poolIndex==placement.nativePoolIndex;
        });
        if(owner==instances.end()||placement.resourceIndex>=browser.worldMeshes().size()||
            browser.worldMeshes()[placement.resourceIndex].nativeModelInfoId!=int32_t(owner->modelId)) {
            error="Native scenery owner or model identity is invalid.";return false;
        }
        poolHeader=placement.nativePoolHeader;poolIndex=placement.nativePoolIndex;return true;
    }
    if(placement.imgOffset==UINT64_MAX) {
        error="Selected placement is not an editable compiled-world instance.";return false;
    }
    std::vector<StorylandLcsDynamicModel> dynamicModels;
    if(!storylandDecodeLcsDynamicModels(browser,dynamicModels,error))return false;
    std::map<uint32_t,std::vector<StorylandLcsDynamicModel>> byModel;
    for(const auto& model:dynamicModels) {
        if((model.resource>0&&placement.resourceIndex==uint32_t(model.resource))||
            (model.transparentResource>0&&placement.resourceIndex==uint32_t(model.transparentResource)))
            byModel[model.model].push_back(model);
    }
    const auto normalizations=nativeScenery?storylandNativeRenderNormalizations(*nativeScenery):
        std::map<uint32_t,std::vector<StorylandNativeRenderNormalization>>{};
    std::set<uint64_t> candidates;
    const auto& world=archive.nativeWorld();
    for(const auto& instance:world.instances) {
        if(instance.modelId!=instance.originalModelId)continue;
        const uint64_t key=(uint64_t(instance.poolHeader)<<32)|instance.poolIndex;
        const auto saved=world.originalScriptInstanceMatrices.find(key);
        const auto& original=saved==world.originalScriptInstanceMatrices.end()?instance.matrix:saved->second;
        const auto matches=[&](const std::array<float,3>& scale,const std::array<float,3>& offset) {
            const auto expected=storylandLcsNormalizedPlacement(original,scale,offset);
            return storylandLcsStaticAffineEqual(placement.matrix,expected,scale);
        };
        const auto dynamic=byModel.find(instance.originalModelId);
        if(dynamic!=byModel.end())for(const auto& model:dynamic->second)
            if(matches(model.scale,model.offset))candidates.insert(key);
        // The static model normalization is established from its decoded native
        // render geometry; collision bounds alone do not establish a mesh pivot.
        const auto geometry=normalizations.find(instance.originalModelId);
        if(geometry!=normalizations.end())for(const auto& model:geometry->second)
            if(matches(model.scale,model.offset))candidates.insert(key);
    }
    if(candidates.size()!=1||(uint32_t(*candidates.begin()>>32)!=0x2c&&uint32_t(*candidates.begin()>>32)!=0x24)) {
        error=candidates.empty()?"No verified native entity owns this compiled placement.":
            "The compiled placement has ambiguous or unsupported native ownership.";
        return false;
    }
    const uint64_t key=*candidates.begin();
    const auto instance=std::find_if(world.instances.begin(),world.instances.end(),[&](const auto& item) {
        return item.poolHeader==uint32_t(key>>32)&&item.poolIndex==uint32_t(key);
    });
    if(instance==world.instances.end()) {error="Native dummy disappeared.";return false;}
    std::vector<size_t> bindings;
    if(!storylandFindNativeObjectRenderPlacements(browser,archive,*instance,bindings,error,
        nativeScenery?&normalizations:nullptr))return false;
    if(std::find(bindings.begin(),bindings.end(),placementIndex)==bindings.end()) {
        error="Native-to-compiled binding could not be independently verified.";return false;
    }
    poolHeader=instance->poolHeader;poolIndex=instance->poolIndex;return true;
}

inline bool storylandFindNativeDummyOwner(const StorylandArchiveBrowser& browser,
    const StorylandDtzArchive& archive,size_t placementIndex,
    const StorylandArchiveBrowser* nativeScenery,uint32_t& poolIndex,std::string& error) {
    uint32_t poolHeader=UINT32_MAX;
    if(!storylandFindNativeWorldOwner(browser,archive,placementIndex,nativeScenery,poolHeader,poolIndex,error))
        return false;
    if(poolHeader!=0x2c) {poolIndex=UINT32_MAX;error="Selected native owner is not a dummy.";return false;}
    return true;
}
