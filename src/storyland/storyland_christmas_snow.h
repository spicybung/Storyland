#pragma once

#include "src/leeds/leeds_archive.h"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <map>
#include <string>
#include <cmath>

inline float storylandSnowNeutralAmount(bool vcs, float greySkyAmount, bool snowSelected) {
    if (vcs || !snowSelected || !std::isfinite(greySkyAmount)) return 0.0f;
    return std::clamp(greySkyAmount, 0.0f, 1.0f);
}

inline bool storylandSnowGrassTexture(const std::string& original) {
    std::string name=original;
    std::transform(name.begin(),name.end(),name.begin(),[](unsigned char value){return char(std::tolower(value));});
    return name.find("grass")!=std::string::npos||name.find("lawn")!=std::string::npos||
        name.find("turf")!=std::string::npos;
}

inline bool storylandSnowVegetationTexture(const std::string& original) {
    std::string name=original;
    std::transform(name.begin(),name.end(),name.begin(),[](unsigned char value){return char(std::tolower(value));});
    // Also handle named opaque trunks and foliage without a vegetation flag.
    for(const char* token:{"foliage","leaves","leaf","palm","bush","hedge","shrub","fern","pine","tree","bark","cactus","plant"})
        if(name.find(token)!=std::string::npos)return true;
    return false;
}

inline bool storylandSnowGreenTexture(const StorylandDirectTextureResource& source) {
    if(source.name.rfind("texture",0)!=0||source.rgba.size()<4)return false;
    const size_t count=source.rgba.size()/4,step=std::max<size_t>(1,count/512);
    size_t visible=0,green=0;
    for(size_t pixel=0;pixel<count;pixel+=step) {
        const size_t index=pixel*4;
        if(source.rgba[index+3]<32)continue;
        ++visible;
        const unsigned r=source.rgba[index],g=source.rgba[index+1],b=source.rgba[index+2];
        if(g>r+5&&g>b+5&&g>30)++green;
    }
    return visible>=8&&green*100>=visible*35;
}

inline bool storylandSnowHorizontalTriangle(const StorylandWorldMesh& mesh,uint32_t a,uint32_t b,
    uint32_t c,const float* matrix) {
    if(!matrix||a>=mesh.vertices.size()||b>=mesh.vertices.size()||c>=mesh.vertices.size())return false;
    const auto& first=mesh.vertices[a];const auto& second=mesh.vertices[b];const auto& third=mesh.vertices[c];
    const auto vector=[&](float x,float y,float z) {
        return std::array<float,3>{matrix[0]*x+matrix[4]*y+matrix[8]*z,
            matrix[1]*x+matrix[5]*y+matrix[9]*z,matrix[2]*x+matrix[6]*y+matrix[10]*z};
    };
    const auto p=vector(second.x-first.x,second.y-first.y,second.z-first.z);
    const auto q=vector(third.x-first.x,third.y-first.y,third.z-first.z);
    const float x=p[1]*q[2]-p[2]*q[1],y=p[2]*q[0]-p[0]*q[2],z=p[0]*q[1]-p[1]*q[0];
    const float length=std::hypot(x,y,z);
    return std::isfinite(length)&&length>1e-7f&&std::fabs(z)>=length*.8f;
}

template<class Pixels>
void storylandSnowTintGrassPixels(Pixels& pixels) {
    for(size_t index=0;index+3<pixels.size();index+=4) {
        const unsigned luminance=(unsigned(pixels[index])*54u+unsigned(pixels[index+1])*183u+
            unsigned(pixels[index+2])*19u)/256u;
        const auto value=uint8_t(std::min(255u,150u+luminance*105u/255u));
        pixels[index]=value;pixels[index+1]=uint8_t(std::min(255u,unsigned(value)+2u));
        pixels[index+2]=uint8_t(std::min(255u,unsigned(value)+5u));
    }
}

template<class Pixels>
void storylandSnowTintVegetationPixels(Pixels& pixels) {
    for(size_t index=0;index+3<pixels.size();index+=4) {
        if(pixels[index+3]==0)continue;
        const float r=pixels[index],g=pixels[index+1],b=pixels[index+2];
        const float brightness=(r*54+g*183+b*19)/256.0f;
        const float green=std::clamp((g-std::max(r,b)+5.0f)/35.0f,0.0f,1.0f);
        // Snow clings to leaf highlights; trunks and dark crevices retain their colour.
        const float coverage=std::clamp((brightness-25.0f)/115.0f,0.0f,1.0f)*
            (0.20f+0.80f*green);
        const float amount=std::clamp(coverage*1.10f,0.0f,0.94f);
        const float snow=185.0f+brightness*0.25f;
        pixels[index]=uint8_t(std::clamp(r+(snow-r)*amount,0.0f,255.0f));
        pixels[index+1]=uint8_t(std::clamp(g+(snow+3.0f-g)*amount,0.0f,255.0f));
        pixels[index+2]=uint8_t(std::clamp(b+(snow+8.0f-b)*amount,0.0f,255.0f));
    }
}

// Preserve the original textures and alpha, including authored mipmaps. The
// replacement is selected only while the Xmas visual setting is active.
class StorylandSnowTextures {
public:
    const StorylandDirectTextureResource* select(const StorylandDirectTextureResource* source,bool horizontal=false,bool vegetation=false) {
        if(!source||source->rgba.empty())return source;
        const auto* identity=source->rgba.data();
        const bool named=storylandSnowGrassTexture(source->name);
        const bool foliage=!named&&(vegetation||storylandSnowVegetationTexture(source->name));
        if(!named&&!foliage) {
            if(!horizontal)return source;
            auto green=greenTextures.find(identity);
            if(green==greenTextures.end())green=greenTextures.emplace(identity,storylandSnowGreenTexture(*source)).first;
            if(!green->second)return source;
        }
        auto& variants=foliage?vegetationTextures:textures;
        auto found=variants.find(identity);
        if(found!=variants.end())return &found->second;
        auto result=*source;
        if(foliage) {
            storylandSnowTintVegetationPixels(result.rgba);
            for(auto& mip:result.mipLevels)storylandSnowTintVegetationPixels(mip.rgba);
        } else {
            storylandSnowTintGrassPixels(result.rgba);
            for(auto& mip:result.mipLevels)storylandSnowTintGrassPixels(mip.rgba);
        }
        return &variants.emplace(identity,std::move(result)).first->second;
    }
    void clear() {textures.clear();vegetationTextures.clear();greenTextures.clear();}
private:
    std::map<const uint8_t*,StorylandDirectTextureResource> textures,vegetationTextures;
    std::map<const uint8_t*,bool> greenTextures;
};
