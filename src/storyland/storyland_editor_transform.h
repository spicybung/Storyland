#pragma once

#include "src/storyland/storyland_script_object.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string>

struct StorylandEditorTransformFrame {
    std::array<float,3> origin{};
    std::array<float,3> rotation{};
};

inline std::array<float,3> storylandEditorLocalToWorld(const StorylandEditorTransformFrame& frame,
    const std::array<float,3>& local) {
    const auto matrix=storylandScriptObjectMatrix(0,0,0,frame.rotation[0],frame.rotation[1],frame.rotation[2]);
    return {frame.origin[0]+matrix[0]*local[0]+matrix[4]*local[1]+matrix[8]*local[2],
        frame.origin[1]+matrix[1]*local[0]+matrix[5]*local[1]+matrix[9]*local[2],
        frame.origin[2]+matrix[2]*local[0]+matrix[6]*local[1]+matrix[10]*local[2]};
}

inline std::array<float,3> storylandEditorWorldToLocal(const StorylandEditorTransformFrame& frame,
    const std::array<float,3>& world) {
    const auto matrix=storylandScriptObjectMatrix(0,0,0,frame.rotation[0],frame.rotation[1],frame.rotation[2]);
    const std::array<float,3> delta{world[0]-frame.origin[0],world[1]-frame.origin[1],world[2]-frame.origin[2]};
    return {matrix[0]*delta[0]+matrix[1]*delta[1]+matrix[2]*delta[2],
        matrix[4]*delta[0]+matrix[5]*delta[1]+matrix[6]*delta[2],
        matrix[8]*delta[0]+matrix[9]*delta[1]+matrix[10]*delta[2]};
}

inline bool storylandEditorSnapGrid(std::array<float,3>& coordinates,float spacing) {
    if(!std::isfinite(spacing)||spacing<=0||!std::all_of(coordinates.begin(),coordinates.end(),
        [](float value){return std::isfinite(value);}))return false;
    auto snapped=coordinates;
    for(float& value:snapped) {
        const double result=std::round(double(value)/double(spacing))*double(spacing);
        if(!std::isfinite(result)||std::fabs(result)>double(std::numeric_limits<float>::max()))return false;
        value=float(result);
    }
    coordinates=snapped;
    return true;
}

// Determine the object's lowest actual collision point after its rotation.
inline bool storylandEditorCollisionBottomMatrix(const StorylandNativeCollisionModel& model,
    const std::array<float,16>& matrix,float& bottom) {
    if(!std::all_of(matrix.begin(),matrix.end(),[](float value){return std::isfinite(value);}))return false;
    float lowest=std::numeric_limits<float>::infinity();
    const auto include=[&](float x,float y,float z,float radius=0.0f) {
        const float value=matrix[2]*x+matrix[6]*y+matrix[10]*z-radius;
        if(std::isfinite(value))lowest=std::min(lowest,value);
    };
    const float radiusScale=std::hypot(matrix[2],matrix[6],matrix[10]);
    for(const auto& sphere:model.spheres)
        if(std::isfinite(sphere.radius)&&sphere.radius>=0)include(sphere.center.x,sphere.center.y,sphere.center.z,sphere.radius*radiusScale);
    for(const auto& box:model.boxes)
        for(int i=0;i<8;++i)include(i&1?box.maximum.x:box.minimum.x,
            i&2?box.maximum.y:box.minimum.y,i&4?box.maximum.z:box.minimum.z);
    for(const auto& vertex:model.vertices)include(vertex.x,vertex.y,vertex.z);
    if(!std::isfinite(lowest))return false;
    bottom=lowest;
    return true;
}

inline bool storylandEditorCollisionBottom(const StorylandNativeCollisionModel& model,
    const std::array<float,3>& rotation,float& bottom) {
    if(!std::all_of(rotation.begin(),rotation.end(),[](float value){return std::isfinite(value);}))return false;
    return storylandEditorCollisionBottomMatrix(model,
        storylandScriptObjectMatrix(0,0,0,rotation[0],rotation[1],rotation[2]),bottom);
}

inline bool storylandEditorSnapSurface(const StorylandMissionEnvironment& world,int32_t model,
    const std::array<float,3>& rotation,std::array<float,3>& position,std::string& error) {
    if(!world.objectWorld||!world.groundHeightAt) {error="Ground collision is unavailable.";return false;}
    const auto found=world.objectWorld->collisionModels.find(uint32_t(model));
    if(model<0||found==world.objectWorld->collisionModels.end()) {error="The model has no loaded collision shape.";return false;}
    if(!std::all_of(position.begin(),position.end(),[](float value){return std::isfinite(value);})) {
        error="Enter valid numbers for the position.";return false;
    }
    float bottom=0;
    if(!storylandEditorCollisionBottom(found->second,rotation,bottom)) {
        error="The model has no usable collision geometry.";return false;
    }
    const float start=position[2]+std::max(1.0f,-bottom+0.25f);
    if(!std::isfinite(start)) {error="The position is outside the supported range.";return false;}
    float height=0;
    if(!world.groundHeightAt({position[0],position[1],start},height)||!std::isfinite(height)) {
        error="No road or terrain collision was found below this position.";return false;
    }
    position[2]=height-bottom;
    error.clear();return true;
}
