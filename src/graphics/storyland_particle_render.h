#pragma once
#include "src/leeds/leeds_texture.h"
#include "src/storyland/storyland_weapon_types.h"
#include "src/storyland/storyland_native_random.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>

struct StorylandNativeParticleRenderContext {
    std::function<uint32_t()> nextRandom;
    uint32_t milliseconds=1;
    uint8_t lookDirection=0;
    bool psp=false;
};

struct StorylandNativeParticleRenderRandom {
    const StorylandNativeParticleRenderContext& context;
    uint32_t fallback=180371;
    float between(float low,float high) {
        const uint32_t value=context.nextRandom?context.nextRandom():storylandNativeRandom(fallback);
        return low+(high-low)*(float(value)/2147483648.0f);
    }
};

inline std::vector<size_t> storylandParticleDrawOrder(
    const std::vector<StorylandRuntimeParticle>& particles,const float* view) {
    std::vector<size_t> order(particles.size());
    for(size_t index=0;index<order.size();++index)order[index]=index;
    const auto depth=[&](size_t index) {
        if(!view)return 0.0f;
        const auto& point=particles[index].position;
        const float value=view[2]*point.x+view[6]*point.y+view[10]*point.z+view[14];
        return std::isfinite(value)?value:0.0f;
    };
    std::sort(order.begin(),order.end(),[&](size_t first,size_t second) {
        const auto& a=particles[first];const auto& b=particles[second];
        const bool nativeA=a.nativePhysics&&a.nativeType>=0;
        const bool nativeB=b.nativePhysics&&b.nativeType>=0;
        if(nativeA!=nativeB)return nativeA;
        if(nativeA)return a.nativeType!=b.nativeType?a.nativeType<b.nativeType:first>second;
        const float aDepth=depth(first),bDepth=depth(second);
        return aDepth!=bDepth?aDepth<bDepth:first<second;
    });
    return order;
}

// These sprites lie on a supporting surface; other particles are billboards
// and must retain their ordinary depth relationship to scenery and actors.
inline bool storylandParticleUsesSurfaceDepthOffset(const StorylandRuntimeParticle& particle) {
    if(particle.nativePresentation.enabled)return false;
    return particle.waterSurface || particle.kind == StorylandParticleKind::BloodPool ||
        (particle.nativePhysics && particle.nativeVcs &&
            (particle.nativeType == 76 || particle.nativeType == 77));
}

inline StorylandNativePoint storylandSwimmingSurfaceVertex(const StorylandRuntimeParticle& particle,
    float horizontal,float vertical) {
    const float cosine=std::cos(particle.waterHeading),sine=std::sin(particle.waterHeading);
    return {particle.position.x-sine*horizontal+cosine*vertical,
        particle.position.y+cosine*horizontal+sine*vertical,particle.position.z};
}

inline StorylandNativePoint storylandBloodPoolVertex(const StorylandRuntimeParticle& particle,
    float horizontal,float vertical) {
    auto normal=particle.bloodSurfaceNormal;
    const float normalLength=std::hypot(normal.x,normal.y,normal.z);
    if(!std::isfinite(normalLength)||normalLength<.0001f)normal={0,0,1};
    else {normal.x/=normalLength;normal.y/=normalLength;normal.z/=normalLength;}
    StorylandNativePoint tangent{normal.z,0,-normal.x};
    const float tangentLength=std::hypot(tangent.x,tangent.z);
    if(tangentLength<.0001f)tangent={1,0,0};
    else {tangent.x/=tangentLength;tangent.z/=tangentLength;}
    const StorylandNativePoint bitangent{normal.y*tangent.z-normal.z*tangent.y,
        normal.z*tangent.x-normal.x*tangent.z,normal.x*tangent.y-normal.y*tangent.x};
    const float cosine=std::cos(particle.bloodSurfaceRotation),sine=std::sin(particle.bloodSurfaceRotation);
    const float x=horizontal*cosine-vertical*sine,y=horizontal*sine+vertical*cosine;
    return {particle.position.x+tangent.x*x+bitangent.x*y,
        particle.position.y+tangent.y*x+bitangent.y*y,
        particle.position.z+tangent.z*x+bitangent.z*y};
}

inline bool storylandParticleSmokeTexture(const std::string& name) {
    return name=="smoke1"||name=="smoke2"||name=="smoke3"||
        name=="smoke4"||name=="smoke5"||name=="smokeii_3";
}

inline std::string storylandParticleTextureKey(const char* name,bool nativePixels=false) {
    if(!name)return {};
    return nativePixels&&storylandParticleSmokeTexture(name)?"native:"+std::string(name):std::string(name);
}

inline bool storylandPrepareSmokeTexture(const std::string& name, RgbaImage& image) {
    if(!storylandParticleSmokeTexture(name)||image.width<=0||image.height<=0||
        image.rgba.size()!=size_t(image.width)*size_t(image.height)*4)return false;
    for(size_t offset=3;offset<image.rgba.size();offset+=4)
        if(image.rgba[offset]!=255)return false;
    for(size_t offset=0;offset<image.rgba.size();offset+=4) {
        const unsigned coverage=std::max({image.rgba[offset],image.rgba[offset+1],image.rgba[offset+2]});
        for(size_t channel=0;channel<3;++channel)
            image.rgba[offset+channel]=coverage?uint8_t(unsigned(image.rgba[offset+channel])*255u/coverage):255;
        image.rgba[offset+3]=uint8_t(coverage);
    }
    return true;
}

inline bool storylandParticleBillboardAxes(const float* view,float* right,float* up) {
    float rightLength=0.0f;
    for(int axis=0;axis<3;++axis) {
        right[axis]=view[axis*4];
        up[axis]=view[axis*4+1];
        rightLength+=right[axis]*right[axis];
    }
    if(!std::isfinite(rightLength)||rightLength<1e-12f)return false;
    rightLength=std::sqrt(rightLength);
    float projection=0.0f;
    for(int axis=0;axis<3;++axis) {
        right[axis]/=rightLength;
        projection+=right[axis]*up[axis];
    }
    float upLength=0.0f;
    for(int axis=0;axis<3;++axis) {
        up[axis]-=right[axis]*projection;
        upLength+=up[axis]*up[axis];
    }
    if(!std::isfinite(upLength)||upLength<1e-12f)return false;
    upLength=std::sqrt(upLength);
    for(int axis=0;axis<3;++axis)up[axis]/=upLength;
    return true;
}

enum class StorylandNativeParticleBlend { Additive, AlphaAdditive, Alpha };

inline StorylandNativeParticleBlend storylandNativeParticleBlend(const StorylandRuntimeParticle& particle) {
    if(particle.nativePresentation.flags&0x04u)return StorylandNativeParticleBlend::Alpha;
    if(particle.nativePresentation.flags&0x80u)return StorylandNativeParticleBlend::AlphaAdditive;
    return StorylandNativeParticleBlend::Additive;
}

inline std::array<uint8_t,4> storylandNativeParticleColor(const StorylandRuntimeParticle& particle) {
    std::array<uint8_t,4> color;
    for(size_t channel=0;channel<3;++channel)
        color[channel]=uint8_t((unsigned(particle.nativeColor[channel])*particle.nativePresentation.intensity)>>8);
    color[3]=particle.nativePresentation.alpha;
    return color;
}

inline bool storylandNativeParticleScreenSpace(const StorylandRuntimeParticle& particle) {
    return particle.nativePresentation.enabled && (particle.nativePresentation.flags & 0x400u) != 0;
}

struct StorylandScreenParticleQuad {
    std::array<std::array<float,2>,4> vertices{};
    std::array<std::array<float,2>,4> uv{{{0,0},{0,1},{1,1},{1,0}}};
};

inline bool storylandNativeScreenParticleQuad(const StorylandRuntimeParticle& particle,
    StorylandScreenParticleQuad& quad,const StorylandNativeParticleRenderContext& context={}) {
    const auto& presentation=particle.nativePresentation;
    if(!storylandNativeParticleScreenSpace(particle)||presentation.alpha==0||
        !std::isfinite(particle.remaining)||particle.remaining<=0||
        !std::isfinite(particle.size)||particle.size<=0||
        !std::isfinite(particle.position.x)||!std::isfinite(particle.position.y)||
        !std::isfinite(presentation.textureStretch[0])||!std::isfinite(presentation.textureStretch[1]))
        return false;
    // Native DRAWTOP2D uses screen-pixel coordinates and a 63-pixel base;
    // its rain stretch scales by the current raster frame.
    const bool rain=particle.nativePhysics&&
        ((particle.nativeVcs&&particle.nativeType==85)||(!particle.nativeVcs&&particle.nativeType==78)||
         particle.nativeType==34||particle.nativeType==35);
    const float stretchScale=rain?float(particle.nativeFrame):1.0f;
    StorylandNativeParticleRenderRandom random{context};
    const float halfWidth=particle.size*std::max(0.0f,
        63.0f+random.between(.1f,1.0f)*presentation.textureStretch[0]*stretchScale);
    const float halfHeight=particle.size*std::max(0.0f,
        63.0f+random.between(.1f,1.0f)*presentation.textureStretch[1]*stretchScale);
    if(!std::isfinite(halfWidth)||!std::isfinite(halfHeight)||halfWidth<=0||halfHeight<=0)return false;
    const float radians=float(presentation.rotation)*0.017453292519943295f;
    const float cosine=std::cos(radians),sine=std::sin(radians);
    const std::array<std::array<float,2>,4> corners{{{-1,-1},{-1,1},{1,1},{1,-1}}};
    for(size_t index=0;index<corners.size();++index) {
        const float x=corners[index][0]*halfWidth,y=corners[index][1]*halfHeight;
        quad.vertices[index]={particle.position.x+cosine*x-sine*y,
            particle.position.y+sine*x+cosine*y};
    }
    return true;
}

struct StorylandNativeParticleQuad {
    std::array<StorylandNativePoint,4> vertices{};
    std::array<std::array<float,2>,4> uv{{{0,0},{0,1},{1,1},{1,0}}};
};

inline bool storylandNativeParticleQuad(const StorylandRuntimeParticle& particle,
    const float* view,const float* projection,float nativeFieldOfView,StorylandNativeParticleQuad& quad,
    const StorylandNativeParticleRenderContext& context={}) {
    const auto& presentation=particle.nativePresentation;
    if(!presentation.enabled||!presentation.alpha||!std::isfinite(particle.size)||particle.size<=0||
        !std::isfinite(nativeFieldOfView)||nativeFieldOfView<=0||nativeFieldOfView>=180||
        !std::isfinite(projection[0])||!std::isfinite(projection[5])||
        std::fabs(projection[0])<.000001f||projection[5]<=0)return false;
    float right[3],up[3];
    if(!storylandParticleBillboardAxes(view,right,up))return false;
    const auto project=[&](const StorylandNativePoint& point,std::array<float,3>& screen) {
        const float x=view[0]*point.x+view[4]*point.y+view[8]*point.z+view[12];
        const float y=view[1]*point.x+view[5]*point.y+view[9]*point.z+view[13];
        const float z=view[2]*point.x+view[6]*point.y+view[10]*point.z+view[14];
        const float w=projection[3]*x+projection[7]*y+projection[11]*z+projection[15];
        if(!std::isfinite(w)||w<=.000001f)return false;
        const float clipZ=projection[2]*x+projection[6]*y+projection[10]*z+projection[14];
        if(clipZ<-w||clipZ>w)return false;
        screen={(projection[0]*x+projection[4]*y+projection[8]*z+projection[12])/w*320.0f,
            -(projection[1]*x+projection[5]*y+projection[9]*z+projection[13])/w*224.0f,-z};
        return std::isfinite(screen[0])&&std::isfinite(screen[1])&&screen[2]>.000001f;
    };
    const bool vcsPsp=particle.nativeVcs&&context.psp;
    // The PSP hydrant marker updates its projected bounds without submitting a sprite.
    if(vcsPsp&&particle.nativeType==47)return false;
    StorylandNativePoint center=particle.position;
    if(vcsPsp&&particle.nativeType==89)center.z+=particle.size;
    std::array<float,3> screen;
    if(!project(center,screen))return false;
    const float aspect=std::fabs(projection[5]/projection[0]);
    float width=640.0f/(aspect*screen[2]),height=448.0f/screen[2];
    if(presentation.flags&0x4000u) {
        const StorylandNativePoint eye{
            -(view[0]*view[12]+view[1]*view[13]+view[2]*view[14]),
            -(view[4]*view[12]+view[5]*view[13]+view[6]*view[14]),
            -(view[8]*view[12]+view[9]*view[13]+view[10]*view[14])};
        const float dx=particle.position.x-eye.x,dy=particle.position.y-eye.y,dz=particle.position.z-eye.z;
        const float length=std::hypot(dx,dy,dz);
        const float horizontal=length>.000001f?std::hypot(dx,dy)/length:0;
        if(horizontal>.001f)height*=std::max(0.0f,
            std::cos(float(unsigned(horizontal*256.0f))*(6.283185307179586f/1024.0f)));
    }
    if(vcsPsp&&particle.nativeType==11) {
        width=std::max(12.0f,width+presentation.textureStretch[0]);
        height=std::max(12.0f,height+presentation.textureStretch[1]);
    } else {
        const bool smoke=particle.nativeType==33||particle.nativeType==55||particle.nativeType==56||
            particle.nativeType==57||particle.nativeType==61||particle.nativeType==65||
            particle.nativeType==66||particle.nativeType==67;
        const bool side=smoke&&vcsPsp&&(context.lookDirection==1||context.lookDirection==2);
        StorylandNativeParticleRenderRandom random{context};
        width+=random.between(side?1.0f:.1f,side?7.5f:1.0f)*presentation.textureStretch[0];
        height+=random.between(.1f,1.0f)*presentation.textureStretch[1];
    }
    // BEASTIE uses rotation to steer its motion, but its native sprite is upright.
    const bool beastie=particle.nativePhysics&&
        ((particle.nativeVcs&&particle.nativeType==84)||(!particle.nativeVcs&&particle.nativeType==77));
    const int16_t spriteRotation=beastie?0:presentation.rotation;
    if(vcsPsp&&particle.nativeType==74&&spriteRotation!=0&&presentation.alpha==255)return false;
    float rotation=float(spriteRotation)*.017453292519943295f;
    float halfWidth=particle.size*width,halfHeight=particle.size*height;
    if(spriteRotation==0&&(presentation.flags&0x08u)) {
        if(presentation.screenTrailValid) {
            const float dx=screen[0]-presentation.previousScreen[0];
            const float dy=screen[1]-presentation.previousScreen[1];
            const float length=std::hypot(dx,dy);
            const float maximumLength=std::hypot(particle.velocity.x,particle.velocity.y,particle.velocity.z)*
                presentation.updateSeconds*width*2;
            if(length>.000001f&&std::isfinite(maximumLength)) {
                rotation=std::atan2(dx,dy);
                halfHeight+=std::min(length,std::max(0.0f,maximumLength))*presentation.trailLength;
            }
        }
        presentation.previousScreen={screen[0],screen[1]};
        presentation.screenTrailValid=true;
    } else if(spriteRotation==0&&(presentation.flags&0x10u)) {
        const StorylandNativePoint previous{particle.position.x-particle.velocity.x*.02f,
            particle.position.y-particle.velocity.y*.02f,particle.position.z-particle.velocity.z*.02f};
        std::array<float,3> previousScreen;
        if(project(previous,previousScreen)) {
            const float dx=screen[0]-previousScreen[0],dy=screen[1]-previousScreen[1];
            const float length=std::hypot(dx,dy);
            if(length>.000001f) {
                rotation=std::atan2(dx,dy);
                halfHeight+=length*presentation.trailLength;
            }
        }
    } else if(spriteRotation==0&&(presentation.flags&0x100u))
        halfHeight=(particle.size+std::fabs(particle.velocity.z*.2f)*presentation.trailLength)*height;
    else if(spriteRotation==0&&particle.nativeType==35)halfWidth*=.05f;
    else if(spriteRotation==0&&vcsPsp&&particle.nativeType==89)halfWidth=width*.01f;
    const float cameraScale=particle.nativeVcs?
        .7002065181732178f/std::tan(nativeFieldOfView*.008726646259971648f):1.0f;
    halfWidth*=cameraScale;halfHeight*=cameraScale;
    if(!std::isfinite(halfWidth)||!std::isfinite(halfHeight)||halfWidth<=0||halfHeight<=0)return false;
    const float cosine=std::cos(rotation),sine=std::sin(rotation);
    const float horizontalScale=screen[2]/(320.0f*projection[0]);
    const float verticalScale=-screen[2]/(224.0f*projection[5]);
    const std::array<std::array<float,2>,4> corners{{{-1,-1},{-1,1},{1,1},{1,-1}}};
    for(size_t index=0;index<corners.size();++index) {
        const float x=corners[index][0]*halfWidth,y=corners[index][1]*halfHeight;
        const float horizontal=(cosine*x+sine*y)*horizontalScale;
        const float vertical=(-sine*x+cosine*y)*verticalScale;
        quad.vertices[index]={center.x+right[0]*horizontal+up[0]*vertical,
            center.y+right[1]*horizontal+up[1]*vertical,
            center.z+right[2]*horizontal+up[2]*vertical};
    }
    return true;
}
