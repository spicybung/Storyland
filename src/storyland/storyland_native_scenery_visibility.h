#pragma once

#include "src/leeds/leeds_archive.h"
#include "src/leeds/leeds_dtz.h"
#include "src/re/reLCS2/core/ObjectVisibility.h"
#include "src/re/reLCS2/core/StaticPlacement.h"
#include <set>

struct StorylandNativeRenderNormalization {
    std::array<float,3> scale{}, offset{};
};

inline std::map<uint32_t,std::vector<StorylandNativeRenderNormalization>>
storylandNativeRenderNormalizations(const StorylandArchiveBrowser& scenery) {
    struct Bounds {
        std::array<float,3> minimum{INFINITY,INFINITY,INFINITY};
        std::array<float,3> maximum{-INFINITY,-INFINITY,-INFINITY};
    };
    std::map<std::pair<uint32_t,uint32_t>,Bounds> bounds;
    std::set<uint32_t> processed;
    const auto& meshes=scenery.worldMeshes();
    for(const auto& placement:scenery.placements()) {
        if(placement.nativeInstanceIndex==UINT32_MAX||placement.resourceIndex>=meshes.size()||
            !processed.insert(placement.resourceIndex).second)continue;
        const auto& mesh=scenery.originalSceneryMesh(placement.resourceIndex);
        if(mesh.nativeModelInfoId<0||mesh.vertices.empty())continue;
        auto& bound=bounds[{uint32_t(mesh.nativeModelInfoId),placement.nativeAtomicIndex}];
        for(const auto& vertex:mesh.vertices) {
            const float values[]={vertex.x,vertex.y,vertex.z};
            for(size_t axis=0;axis<3;++axis) {
                bound.minimum[axis]=std::min(bound.minimum[axis],values[axis]);
                bound.maximum[axis]=std::max(bound.maximum[axis],values[axis]);
            }
        }
    }
    std::map<uint32_t,std::vector<StorylandNativeRenderNormalization>> result;
    for(const auto& entry:bounds) {
        StorylandNativeRenderNormalization normalization;
        bool valid=true;
        for(size_t axis=0;axis<3;++axis) {
            const float minimum=entry.second.minimum[axis],maximum=entry.second.maximum[axis];
            const float extent=(maximum-minimum)*0.5f;
            if(!std::isfinite(extent)||extent<=0) {valid=false;break;}
            normalization.offset[axis]=(minimum+maximum)*0.5f;
            normalization.scale[axis]=std::exp2(std::ceil(std::log2(extent)));
            if(!std::isfinite(normalization.scale[axis])) {valid=false;break;}
        }
        if(valid)result[entry.first.first].push_back(normalization);
    }
    return result;
}

inline bool storylandFindNativeObjectRenderPlacements(const StorylandArchiveBrowser& browser,
    const StorylandDtzArchive& archive,const StorylandNativeCollisionInstance& instance,
    std::vector<size_t>& result,std::string& error,
    const std::map<uint32_t,std::vector<StorylandNativeRenderNormalization>>* normalizations=nullptr) {
    result.clear();
    error.clear();
    if(browser.hasNativeScenery()) {
        const auto& placements=browser.placements();
        const auto& meshes=browser.worldMeshes();
        for(size_t index=0;index<placements.size();++index) {
            const auto& placement=placements[index];
            if(placement.nativeInstanceIndex!=UINT32_MAX&&
                placement.nativePoolHeader==instance.poolHeader&&placement.nativePoolIndex==instance.poolIndex&&
                placement.resourceIndex<meshes.size()&&
                meshes[placement.resourceIndex].nativeModelInfoId==int32_t(instance.modelId))
                result.push_back(index);
        }
        return true;
    }
    const auto& world=archive.nativeWorld();
    const uint64_t owner=(uint64_t(instance.poolHeader)<<32)|instance.poolIndex;
    const auto saved=world.originalScriptInstanceMatrices.find(owner);
    const auto& original=saved==world.originalScriptInstanceMatrices.end()?instance.matrix:saved->second;
    std::vector<StorylandLcsDynamicBinding> bindings;
    if(!storylandFindLcsDynamicPlacements(browser,instance.modelId,original,
        bindings,error,&instance.matrix))return false;
    if(!bindings.empty()) {
        for(const auto& binding:bindings)result.push_back(binding.placement);
        return true;
    }
    if(browser.nativeWorldMasterOffset()==UINT32_MAX)return true;
    // A missing source asset cannot establish a safe compiled-world binding.
    // Leave the area placement alone while allowing the script to continue.
    if(!normalizations)return true;
    const auto definitions=normalizations->find(instance.originalModelId);
    if(definitions==normalizations->end())return true;
    if(instance.modelId!=instance.originalModelId)return true;
    std::set<uint32_t> identities;
    for(const auto& definition:definitions->second) {
        const auto expected=storylandLcsNormalizedPlacement(original,definition.scale,definition.offset);
        const auto current=storylandLcsNormalizedPlacement(instance.matrix,definition.scale,definition.offset);
        for(size_t index=0;index<browser.placements().size();++index) {
            const auto& placement=browser.placements()[index];
            if(placement.imgOffset==UINT64_MAX)continue;
            if(storylandLcsStaticAffineEqual(placement.matrix,expected,definition.scale)||
                storylandLcsStaticAffineEqual(placement.matrix,current,definition.scale)) {
                result.push_back(index);identities.insert(placement.iplId);
            }
        }
    }
    std::sort(result.begin(),result.end());result.erase(std::unique(result.begin(),result.end()),result.end());
    if(identities.size()>1) {result.clear();return true;}
    if(result.empty())return true;
    for(const auto& other:world.instances) {
        const uint64_t otherKey=(uint64_t(other.poolHeader)<<32)|other.poolIndex;
        if(otherKey==owner)continue;
        const auto alternatives=normalizations->find(other.originalModelId);
        const auto previous=world.originalScriptInstanceMatrices.find(otherKey);
        const auto& before=previous==world.originalScriptInstanceMatrices.end()?other.matrix:previous->second;
        if(alternatives==normalizations->end()) {
            std::array<float,3> scale{},offset{};
            if(storylandDecodeLcsStaticNormalization(archive.unpackedBytes(),other.originalModelId,scale,offset)) {
                const auto expected=storylandLcsNormalizedPlacement(before,scale,offset);
                const auto current=storylandLcsNormalizedPlacement(other.matrix,scale,offset);
                for(size_t index:result)if(storylandLcsStaticAffineEqual(browser.placements()[index].matrix,expected,scale)||
                    storylandLcsStaticAffineEqual(browser.placements()[index].matrix,current,scale)) {
                    result.clear();return true;
                }
            }
            continue;
        }
        for(const auto& definition:alternatives->second) {
            const auto expected=storylandLcsNormalizedPlacement(before,definition.scale,definition.offset);
            const auto current=storylandLcsNormalizedPlacement(other.matrix,definition.scale,definition.offset);
            for(size_t index:result)if(storylandLcsStaticAffineEqual(browser.placements()[index].matrix,expected,definition.scale)||
                storylandLcsStaticAffineEqual(browser.placements()[index].matrix,current,definition.scale)) {
                result.clear();return true;
            }
        }
    }
    for(size_t index:result) {
        const auto& placement=browser.placements()[index];
        if(std::none_of(browser.worldMeshes().begin(),browser.worldMeshes().end(),[&](const auto& mesh) {
            return mesh.sectorIndex==placement.sectorIndex&&mesh.resourceIndex==placement.resourceIndex&&
                (mesh.emptyGeometry||(!mesh.vertices.empty()&&!mesh.triangles.empty()));
        })) {result.clear();return true;}
    }
    return true;
}

inline bool storylandApplyNativeObjectVisibility(StorylandArchiveBrowser& browser,
    const StorylandDtzArchive& archive,const std::set<uint64_t>& invisible,std::string& error,
    const StorylandArchiveBrowser* scenery=nullptr) {
    error.clear();
    std::vector<size_t> hidden;
    if(browser.hasNativeScenery()) {
        const auto& placements=browser.placements();
        for(size_t index=0;index<placements.size();++index) {
            const auto& placement=placements[index];
            if(placement.nativeInstanceIndex==UINT32_MAX)continue;
            const uint64_t owner=(uint64_t(placement.nativePoolHeader)<<32)|placement.nativePoolIndex;
            if(invisible.count(owner))hidden.push_back(index);
        }
    } else {
        const auto& world=archive.nativeWorld();
        const auto normalizations=scenery?storylandNativeRenderNormalizations(*scenery):
            std::map<uint32_t,std::vector<StorylandNativeRenderNormalization>>{};
        for(const auto& instance:world.instances) {
            const uint64_t owner=(uint64_t(instance.poolHeader)<<32)|instance.poolIndex;
            if(!invisible.count(owner))continue;
            std::vector<size_t> bindings;
            if(!storylandFindNativeObjectRenderPlacements(browser,archive,instance,bindings,error,
                scenery?&normalizations:nullptr))return false;
            hidden.insert(hidden.end(),bindings.begin(),bindings.end());
        }
    }
    browser.clearScriptPlacementVisibility();
    for(size_t index:hidden) {
        if(!browser.setPlacementVisibility(index,false)) {
            error="Native object visibility references an unavailable render placement.";
            return false;
        }
    }
    return true;
}

inline bool storylandSetClosestNativeObjectVisibility(StorylandMissionEnvironment& world,
    const StorylandDtzArchive& archive,const std::vector<StorylandArchiveBrowser*>& browsers,
    const std::array<float,3>& point,float radius,int32_t requestedModel,bool visible,std::string& error) {
    error.clear();
    if(!std::isfinite(radius)||radius<0||
        !std::all_of(point.begin(),point.end(),[](float value) {return std::isfinite(value);})) {
        error="Closest-object visibility received an invalid search range.";
        return false;
    }
    const int32_t model=requestedModel<0&&world.resolveObjectModel?
        world.resolveObjectModel(requestedModel):requestedModel;
    if(model<0) {
        error="Closest-object visibility has an unresolved native model.";
        return false;
    }
    const bool vcs=archive.gameVariant()==StorylandDtzGameVariant::Vcs;
    StorylandLcsObjectSelection selected;
    if(!vcs)selected=storylandFindLcsClosestObject(world,archive.nativeWorld(),point,radius,model,requestedModel);
    else {
        float nearest=2*radius;
        const auto candidate=[&](float x,float y,float z,int32_t handle,uint64_t owner) {
            if(std::hypot(x-point[0],y-point[1])>=radius)return;
            const float distance=std::hypot(x-point[0],y-point[1],z-point[2]);
            if(distance<nearest) {nearest=distance;selected={handle,owner};}
        };
        for(const auto& object:world.objects)if(object.model==model||object.model==requestedModel)
            candidate(object.x,object.y,object.z,object.handle,UINT64_MAX);
        for(const auto& instance:archive.nativeWorld().instances)if(instance.modelId==uint32_t(model))
            candidate(instance.matrix[12],instance.matrix[13],instance.matrix[14],-1,
                (uint64_t(instance.poolHeader)<<32)|instance.poolIndex);
    }
    if(!selected.found())return true;
    if(selected.scriptHandle>=0) {
        if(vcs) {
            const auto object=std::find_if(world.objects.begin(),world.objects.end(),
                [&](const auto& item) {return item.handle==selected.scriptHandle;});
            if(object!=world.objects.end())object->damage.visible=visible;
        } else if(visible)world.invisibleScriptObjects.erase(selected.scriptHandle);
        else world.invisibleScriptObjects.insert(selected.scriptHandle);
        return true;
    }
    const auto& instances=archive.nativeWorld().instances;
    const auto instance=std::find_if(instances.begin(),instances.end(),[&](const auto& item) {
        return ((uint64_t(item.poolHeader)<<32)|item.poolIndex)==selected.nativeKey;
    });
    if(instance==instances.end()) {
        error="Native visibility target disappeared.";
        return false;
    }
    if(vcs) {
        bool bound=false;
        for(const auto* browser:browsers)if(browser) {
            std::vector<size_t> bindings;
            if(!storylandFindNativeObjectRenderPlacements(*browser,archive,*instance,bindings,error))return false;
            bound=bound||!bindings.empty();
        }
        if(!bound) {
            error="Native object "+std::to_string(model)+" has no decoded render binding in the loaded area.";
            return false;
        }
    }
    if(visible)world.invisibleNativeObjects.erase(selected.nativeKey);
    else world.invisibleNativeObjects.insert(selected.nativeKey);
    world.nativeObjectVisibilityChanged=true;
    return true;
}
