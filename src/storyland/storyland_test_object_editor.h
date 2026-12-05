#pragma once

#include "src/storyland/storyland_script_object.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string>

inline bool storylandTestObjectModelAvailable(const StorylandMissionEnvironment& world,int32_t model) {
    return world.objectWorld&&model>=0&&world.objectWorld->collisionModels.count(uint32_t(model));
}

inline bool storylandEditTestObject(StorylandMissionEnvironment& world,int32_t handle,int32_t model,
    const std::array<float,3>& position,const std::array<float,3>& rotation,std::string& error) {
    if(!storylandTestObjectModelAvailable(world,model)) {
        error="The selected model has no loaded collision shape.";return false;
    }
    if(!std::all_of(position.begin(),position.end(),[](float value){return std::isfinite(value);})||
       !std::all_of(rotation.begin(),rotation.end(),[](float value){return std::isfinite(value);})) {
        error="Enter valid numbers for the object's position and rotation.";return false;
    }
    const auto found=std::find_if(world.objects.begin(),world.objects.end(),
        [handle](const auto& object){return object.handle==handle;});
    if(found==world.objects.end()) {error="The selected object no longer exists.";return false;}
    if(found->attachedVehicle>=0||found->attachedCharacter>=0) {
        error="Detach the object before editing it.";return false;
    }
    if(found->model!=model) {
        found->model=model;
        found->damage={};
        storylandHydrateScriptObject(world,*found);
    }
    found->x=position[0];found->y=position[1];found->z=position[2];
    found->rotationX=rotation[0];found->rotationY=rotation[1];found->heading=rotation[2];
    found->velocity={};found->rotationVelocity={};
    error.clear();return true;
}

inline bool storylandPlaceTestObject(StorylandMissionEnvironment& world,int32_t model,
    const std::array<float,3>& position,int32_t& handle,std::string& error) {
    if(!storylandTestObjectModelAvailable(world,model)) {
        error="The selected model has no loaded collision shape.";return false;
    }
    if(world.objects.size()>=4096||world.nextObjectHandle<=0||
       world.nextObjectHandle==std::numeric_limits<int32_t>::max()) {
        error="The game has reached its object limit.";return false;
    }
    StorylandMissionEnvironment::Object object;
    object.handle=world.nextObjectHandle;object.model=model;object.area=world.area;
    object.x=position[0];object.y=position[1];object.z=position[2];
    if(!storylandPrepareScriptObject(world,object,false,error))return false;
    handle=object.handle;
    world.objects.push_back(std::move(object));
    ++world.nextObjectHandle;
    error.clear();return true;
}
