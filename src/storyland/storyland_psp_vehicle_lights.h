#pragma once

#include "src/storyland/storyland_c2d_lights.h"
#include "src/storyland/storyland_vehicle_lights.h"

template<class Actors>
inline void storylandRegisterPspVehiclePointLights(std::vector<StorylandC2dPointLight>& output,
    const StorylandPlayTestRuntime& runtime,const Actors& actors,const std::array<float,3>& camera,
    float trafficDensity=1,int occupiedVehicle=-1,float clockSeconds=0.0f) {
    StorylandPs2PointLights nearby;
    storylandRegisterVehiclePointLights(nearby,runtime,actors,camera,trafficDensity,occupiedVehicle,clockSeconds);
    for(size_t index=0;index<nearby.count;++index) {
        const auto& source=nearby.lights[index];
        StorylandC2dPointLight light;
        light.position={source.position[0],source.position[1],source.position[2]};
        light.color=source.color;
        light.radius=source.radius;
        light.emergencySiren=source.emergencySiren;
        light.direction=source.direction;
        light.directional=source.type==1;
        output.push_back(light);
    }
}
