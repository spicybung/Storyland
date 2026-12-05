#pragma once

#include "src/leeds/leeds_texture.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

inline bool storylandMakeLavaOpaque(RgbaImage& image) {
    if(image.width<=0||image.height<=0||image.width>2048||image.height>2048||
        image.rgba.size()!=size_t(image.width)*size_t(image.height)*4u)return false;
    for(size_t i=3;i<image.rgba.size();i+=4)image.rgba[i]=255;
    image.mipLevels.clear();image.ps2Alpha.clear();image.ps2FiveBitColor=false;
    return true;
}

inline RgbaImage storylandFallbackLavaSurface() {
    constexpr int side=256,cells=7;
    constexpr float tau=6.28318530718f;
    RgbaImage image;
    image.width=side;image.height=side;image.rgba.resize(side*side*4u);
    const auto random=[](int x,int y,uint32_t salt,int period) {
        x=(x%period+period)%period;y=(y%period+period)%period;
        uint32_t h=uint32_t(x+1)*0x9e3779b9u^uint32_t(y+1)*0x85ebca6bu^salt;
        h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;
        return float(h&65535u)/65535.0f;
    };
    for(int y=0;y<side;++y)for(int x=0;x<side;++x) {
        const float u=float(x)/side,v=float(y)/side;
        const float px=u*cells+.27f*std::sin(tau*(3*u+2*v))+.13f*std::sin(tau*(7*v-2*u));
        const float py=v*cells+.25f*std::sin(tau*(2*u-3*v))+.12f*std::sin(tau*(5*u+4*v));
        const int ix=int(std::floor(px)),iy=int(std::floor(py));
        float first=100,second=100,plate=0;
        for(int dy=-2;dy<=2;++dy)for(int dx=-2;dx<=2;++dx) {
            const int cx=ix+dx,cy=iy+dy;
            const float vx=px-(cx+.15f+.7f*random(cx,cy,19u,cells));
            const float vy=py-(cy+.15f+.7f*random(cx,cy,83u,cells));
            const float d=vx*vx+vy*vy;
            if(d<first){second=first;first=d;plate=random(cx,cy,217u,cells);}
            else if(d<second)second=d;
        }
        const float edge=std::sqrt(second)-std::sqrt(first);
        const float grain=.5f+.25f*std::sin(tau*(29*u+17*v))+.25f*std::sin(tau*(41*u-37*v));
        const float heat=std::pow(std::clamp(1.0f-edge/(.19f+.065f*grain),0.0f,1.0f),.7f);
        const float crust=12+plate*25+grain*14;
        const float red=crust+(255-crust)*heat;
        const float green=crust*.31f+225*heat*heat;
        const float blue=crust*.19f+66*std::pow(heat,6.0f);
        const size_t offset=(size_t(y)*side+x)*4u;
        image.rgba[offset]=uint8_t(std::clamp(red,0.0f,255.0f));
        image.rgba[offset+1]=uint8_t(std::clamp(green,0.0f,255.0f));
        image.rgba[offset+2]=uint8_t(std::clamp(blue,0.0f,255.0f));
        image.rgba[offset+3]=255;
    }
    return image;
}

inline uint32_t storylandSurfaceHash(uint32_t value) {
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    return value ^ (value >> 16);
}

class StorylandSnowClock {
public:
    float update(bool enabled, uint32_t gameMilliseconds) {
        if (!enabled) {
            reset();
            return 0.0f;
        }
        if (!active || uint32_t(gameMilliseconds-lastTime) > 0x7fffffffu) {
            active = true;
            lastTime = gameMilliseconds;
            seed = storylandSurfaceHash(gameMilliseconds ^ 0x6a09e667u);
            elapsed = 0;
            falling = false;
            duration = 5000u + nextRandom() % 7001u;
            return 0.0f;
        }
        elapsed += uint32_t(gameMilliseconds-lastTime);
        lastTime = gameMilliseconds;
        while (elapsed >= duration) {
            elapsed -= duration;
            falling = !falling;
            duration = falling ? 35000u + nextRandom()%40001u
                               : 18000u + nextRandom()%32001u;
        }
        if (!falling) return 0.0f;
        const float fadeIn = float(elapsed)/2000.0f;
        const float fadeOut = float(duration-elapsed)/2500.0f;
        return std::clamp(std::min(fadeIn,fadeOut),0.0f,1.0f);
    }
    void reset() { active=false; falling=false; elapsed=0; duration=0; lastTime=0; }
    bool snowing() const { return active && falling; }
private:
    uint32_t nextRandom() { seed=storylandSurfaceHash(seed+0x9e3779b9u); return seed; }
    bool active=false, falling=false;
    uint32_t lastTime=0, seed=0, duration=0;
    uint64_t elapsed=0;
};

inline RgbaImage storylandSnowflakeAtlas() {
    static constexpr uint8_t alpha[] = {
#include "src/storyland/storyland_snow_texture.inc"
    };
    static_assert(sizeof(alpha)==64*64,"Unexpected snow texture size");
    RgbaImage image;
    image.width=64;
    image.height=64;
    image.rgba.resize(sizeof(alpha)*4,255);
    for (size_t i=0;i<sizeof(alpha);++i) image.rgba[i*4+3]=alpha[i];
    return image;
}

struct StorylandSnowParticle {
    float x,y,z,radius,alpha,rotation;
    unsigned sprite;
    unsigned distanceLayer = 0;
};

struct StorylandSnowDistanceLayer {
    float minimumDistance, maximumDistance, fadeDistance;
    float cellSize, height;
    unsigned particlesPerCell;
    float minimumRadius, radiusVariation;
    float minimumAlpha, alphaVariation;
    float fallSpeed, fallVariation, driftScale;
};

inline constexpr std::array<StorylandSnowDistanceLayer,3> StorylandSnowDistanceLayers{{
    {.45f,18.0f,4.0f,2.4f,22.0f,6u,.045f,.110f,.52f,.46f,.55f,.90f,1.0f},
    {12.0f,42.0f,6.0f,4.8f,32.0f,6u,.070f,.140f,.40f,.40f,.45f,.75f,1.5f},
    {34.0f,84.0f,10.0f,9.6f,48.0f,6u,.120f,.200f,.25f,.35f,.32f,.55f,2.0f}
}};

inline float storylandSurfaceRandom01(uint32_t value) {
    return float(storylandSurfaceHash(value)&65535u)/65536.0f;
}

// World-aligned grid: moving the camera reveals new flakes rather than dragging the snow with it.
template<class Visit>
void storylandVisitSnowParticles(float eyeX,float eyeY,float eyeZ,uint32_t milliseconds,
    float strength,const Visit& visit) {
    if (!std::isfinite(eyeX)||!std::isfinite(eyeY)||!std::isfinite(eyeZ)||
        std::fabs(eyeX)>1000000.0f||std::fabs(eyeY)>1000000.0f||
        std::fabs(eyeZ)>1000000.0f||!(strength>0.0f)) return;
    strength=std::min(strength,1.0f);
    const double seconds=double(milliseconds)*0.001;
    std::array<float,71> driftX;
    std::array<float,97> driftY;
    for (size_t phase=0;phase<driftX.size();++phase)
        driftX[phase]=.55f*float(std::sin(seconds*.52+double(phase)));
    for (size_t phase=0;phase<driftY.size();++phase)
        driftY[phase]=.42f*float(std::sin(seconds*.38+double(phase)));
    for (unsigned distanceLayer=0;distanceLayer<StorylandSnowDistanceLayers.size();++distanceLayer) {
        const auto& settings=StorylandSnowDistanceLayers[distanceLayer];
        const float cell=settings.cellSize, height=settings.height;
        const float outerSquared=settings.maximumDistance*settings.maximumDistance;
        const float innerSquared=settings.minimumDistance*settings.minimumDistance;
        const int centerX=int(std::floor(eyeX/cell)),centerY=int(std::floor(eyeY/cell));
        const int extent=int(std::ceil((settings.maximumDistance+.55f*settings.driftScale)/cell));
        for (int y=centerY-extent;y<=centerY+extent;++y) {
            for (int x=centerX-extent;x<=centerX+extent;++x) {
                const float nearestX=std::max({float(x)*cell-.55f*settings.driftScale-eyeX,
                    0.0f,eyeX-(float(x+1)*cell+.55f*settings.driftScale)});
                const float nearestY=std::max({float(y)*cell-.42f*settings.driftScale-eyeY,
                    0.0f,eyeY-(float(y+1)*cell+.42f*settings.driftScale)});
                if (nearestX*nearestX+nearestY*nearestY>outerSquared) continue;
                for (unsigned layer=0;layer<settings.particlesPerCell;++layer) {
                    const uint32_t seed=storylandSurfaceHash(uint32_t(x)*0x9e3779b9u ^
                        uint32_t(y)*0x85ebca6bu ^ (layer+1u)*0xc2b2ae35u ^
                        distanceLayer*0x27d4eb2du);
                    const float variety=storylandSurfaceRandom01(seed+11u);
                    const double offset=seconds*(settings.fallSpeed+settings.fallVariation*variety);
                    const double base=height*storylandSurfaceRandom01(seed+17u)-offset;
                    const double position=base-(double(eyeZ)-height*.5);
                    const float z=eyeZ-height*.5f+float(position-height*std::floor(position/height));
                    const float px=(float(x)+storylandSurfaceRandom01(seed+23u))*cell+
                        driftX[seed%driftX.size()]*settings.driftScale;
                    const float py=(float(y)+storylandSurfaceRandom01(seed+31u))*cell+
                        driftY[seed%driftY.size()]*settings.driftScale;
                    const float dx=px-eyeX,dy=py-eyeY,dz=z-eyeZ;
                    const float distanceSquared=dx*dx+dy*dy+dz*dz;
                    if (distanceSquared>outerSquared||distanceSquared<innerSquared) continue;
                    const float distance=std::sqrt(distanceSquared);
                    const float fade=std::clamp((settings.maximumDistance-distance)/settings.fadeDistance,0.0f,1.0f)*
                        std::clamp((distance-settings.minimumDistance)/
                            (distanceLayer==0?.85f:settings.fadeDistance),0.0f,1.0f)*
                        std::clamp((height*.5f-std::fabs(z-eyeZ))/1.4f,0.0f,1.0f);
                    if (fade<=0.0f) continue;
                    const float radius=settings.minimumRadius+settings.radiusVariation*variety;
                    visit(StorylandSnowParticle{px,py,z,radius,
                        strength*fade*(settings.minimumAlpha+settings.alphaVariation*variety),
                        float(std::fmod(seconds*(.25+.3*variety)+double(seed%360u)*.01745329252,6.28318530718)),
                        seed%4u,distanceLayer});
                }
            }
        }
    }
}
