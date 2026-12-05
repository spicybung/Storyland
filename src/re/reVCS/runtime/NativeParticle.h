#pragma once

#include "src/storyland/storyland_weapon_types.h"
#include "src/storyland/storyland_native_random.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

inline float storylandNativeParticleRandomTable(uint32_t random) {
    const unsigned index=(random&0xffffu)%20u;
    float value=-1.0f;
    for(unsigned entry=0;entry<index;++entry)value+=.1f;
    return value;
}

template<class Random>
void storylandRandomizeNativeParticle(StorylandRuntimeParticle& particle,
    const StorylandNativeParticleDescriptor& descriptor,bool descriptorColor,
    uint32_t lifetimeMilliseconds,Random nextRandom) {
    auto& presentation=particle.nativePresentation;
    if(descriptorColor&&descriptor.initialColorVariation) {
        const int variation=int(storylandNativeRandomRangeFromValue(nextRandom(),
            uint32_t(descriptor.initialColorVariation)*2u))-descriptor.initialColorVariation;
        const float scale=float(variation)/100.0f;
        for(unsigned channel=0;channel<3;++channel) {
            const int value=particle.nativeColor[channel];
            particle.nativeColor[channel]=uint8_t(std::clamp(value+int(float(value)*scale),0,255));
        }
    }
    if(nextRandom()&1u)presentation.rotationStep=int16_t(-presentation.rotationStep);
    const auto sample=[&]() {return storylandNativeParticleRandomTable(nextRandom());};
    const bool vertical=(presentation.flags&0x20u)!=0;
    if(descriptor.positionRandomError!=0) {
        particle.position.x+=descriptor.positionRandomError*sample();
        particle.position.y+=descriptor.positionRandomError*sample();
        if(vertical)particle.position.z+=descriptor.positionRandomError*sample();
    }
    if(descriptor.velocityRandomError!=0) {
        particle.velocity.x+=descriptor.velocityRandomError*sample()*50.0f;
        particle.velocity.y+=descriptor.velocityRandomError*sample()*50.0f;
        if(vertical)particle.velocity.z+=descriptor.velocityRandomError*sample()*50.0f;
    }
    if(descriptor.expansionRandomError!=0&&!(presentation.flags&0x08u))
        particle.nativeExpansion+=descriptor.expansionRandomError*sample()+descriptor.expansionRandomError;
    if(presentation.rotationError) {
        const int error=presentation.rotationError;
        const int adjustment=int((nextRandom()&0xffffu)%uint32_t(error*2))-error;
        presentation.rotationStep=int16_t(uint16_t(int(presentation.rotationStep)+adjustment));
    }
    if(descriptor.lifetimeErrorShape) {
        const float value=sample();
        const float adjustment=value>0?float(descriptor.lifetime)*value*float(descriptor.lifetimeErrorShape):
            float(descriptor.lifetime)*value/float(descriptor.lifetimeErrorShape);
        const float duration=std::max(0.0f,std::trunc(float(lifetimeMilliseconds)+adjustment));
        particle.remaining=particle.lifetime=duration*.001f;
    }
}

template<class Random>
void storylandInitializeNativeParticleType(StorylandRuntimeParticle& particle,
    const StorylandNativeParticleDescriptor& descriptor,float requestedSize,Random nextRandom) {
    const auto between=[&](float low,float high) {
        return low+(high-low)*(float(nextRandom())/2147483648.0f);
    };
    if(particle.nativeType==9)particle.velocity.z*=between(.5f,3.0f);
    else if(particle.nativeType==40||particle.nativeType==41) {
        particle.nativePresentation.intensity=uint8_t(particle.nativePresentation.intensity-
            30u*(nextRandom()&1u));
        particle.animationCounter=uint16_t(nextRandom()&7u);
        const bool large=particle.nativeType==41;
        particle.size=large?between(.8f,1.4f):between(.3f,.8f);
        particle.position.z-=large?between(-.3f,.3f):between(-.1f,.1f);
    } else if(particle.nativeType==47)
        particle.position.z+=20.0f*descriptor.positionRandomError*
            storylandNativeParticleRandomTable(nextRandom());
    if(requestedSize!=0)particle.size=requestedSize;
}

inline float storylandNativeParticleFriction(uint32_t friction,float nativeTimeStep) {
    switch(friction) {
    case 50:case 80:case 90:case 95:case 96:case 99:
        return std::pow(float(friction)*.01f,nativeTimeStep);
    default:return 1.0f;
    }
}

inline void storylandAdvanceNativeParticleOrbit(StorylandRuntimeParticle& particle) {
    if(particle.nativeVcs)return;
    auto& orbit=particle.nativeOrbit;
    if(orbit.angleStep) {
        if(orbit.angleCounter>=orbit.angleTime) {
            orbit.angleCounter=0;orbit.angle=uint16_t(int(orbit.angle)+orbit.angleStep);
        } else ++orbit.angleCounter;
    }
    if(orbit.radiusStep!=0) {
        if(orbit.radiusCounter>=orbit.radiusTime) {
            orbit.radiusCounter=0;orbit.radius+=orbit.radiusStep;
        } else ++orbit.radiusCounter;
    }
    if(orbit.radius!=0) {
        const float angle=float(orbit.angle%1023u)*(6.283185307179586f/1024.0f);
        const float sine=std::sin(angle),cosine=std::cos(angle);
        const StorylandNativePoint offset{(cosine-sine)*orbit.radius,(sine+cosine)*orbit.radius,0};
        particle.position.x+=offset.x-orbit.previousOffset.x;
        particle.position.y+=offset.y-orbit.previousOffset.y;
        orbit.previousOffset=offset;
    }
}

template<class Random>
bool storylandAdvanceNativeParticleMotion(StorylandRuntimeParticle& particle,float seconds,
    float weatherWind,const std::array<float,2>& viewport,Random nextRandom) {
    if(!particle.nativePhysics||!std::isfinite(seconds)||seconds<=0)return false;
    const auto& presentation=particle.nativePresentation;
    if((presentation.flags&0x800u)&&
        (particle.position.x< -10.0f||particle.position.y< -10.0f||
         particle.position.x>viewport[0]+10.0f||particle.position.y>viewport[1]+10.0f)) {
        particle.remaining=0;return false;
    }
    const StorylandNativePoint displacement{particle.velocity.x*seconds,
        particle.velocity.y*seconds,particle.velocity.z*seconds};
    particle.position.x+=displacement.x;
    particle.position.y+=displacement.y;
    particle.position.z+=displacement.z;
    const float nativeStep=seconds*50.0f;
    StorylandNativePoint windChange{};
    if(std::isfinite(weatherWind)&&weatherWind>0&&
        (displacement.x!=0||displacement.y!=0||displacement.z!=0)) {
        const auto gust=[&]() {return .75f+.5f*(float(nextRandom())/2147483648.0f);};
        windChange.x=-weatherWind*gust()*particle.nativeWindFactor*.002f*nativeStep;
        windChange.y=-weatherWind*gust()*particle.nativeWindFactor*.002f*nativeStep;
        particle.velocity.x+=windChange.x*50.0f;
        particle.velocity.y+=windChange.y*50.0f;
    }
    if(!(presentation.flags&0x08u)) {
        float change=particle.nativeExpansion;
        if(particle.nativeVcs&&change>0) {
            float motion=std::max(std::hypot(displacement.x,displacement.y,displacement.z),
                std::hypot(windChange.x,windChange.y));
            if(particle.nativeType==33||particle.nativeType==65)motion*=2.0f;
            change*=1.0f+motion;
            if((particle.nativeType==44||particle.nativeType==45)&&particle.size>1.2f) {
                change=-change;
                particle.velocity.z-=.15f*50.0f;
            }
        }
        particle.size+=change;
        if(particle.size<0) {particle.remaining=0;return false;}
    }
    const float friction=storylandNativeParticleFriction(particle.nativeFriction,nativeStep);
    particle.velocity.x*=friction;
    particle.velocity.y*=friction;
    particle.velocity.z*=friction;
    if((particle.nativeGravity>0&&particle.velocity.z> -particle.nativeGravity*2500.0f)||
        (particle.nativeGravity<0&&particle.velocity.z< -particle.nativeGravity*250.0f))
        particle.velocity.z-=particle.nativeGravity*2500.0f*seconds;
    return true;
}

struct StorylandNativeParticleImpact {
    int32_t childType=-1;
    StorylandNativePoint position{},velocity{};
    float size=0;
    bool shell=false,blood=false;
};

template<class Ground,class Random>
StorylandNativeParticleImpact storylandCollideNativeParticle(StorylandRuntimeParticle& particle,
    const StorylandNativePoint& previous,Ground ground,Random nextRandom) {
    StorylandNativeParticleImpact impact;
    const uint32_t flags=particle.nativePresentation.flags;
    if(particle.nativeGravity>0) {
        if(flags&1u) {
            if(!particle.nativeGroundValid||previous.z>=particle.nativeGroundZ)return impact;
            if(particle.nativeType==34||particle.nativeType==35) {
                impact.childType=(nextRandom()&1u)?36:38;
                particle.remaining=0;
            } else if(particle.nativeType==5) {
                const unsigned random=nextRandom()&0xffffu;
                if(random&1u)impact.childType=random%5u==0?36:38;
                particle.remaining=0;
            } else if(particle.nativeType==6||particle.nativeType==7)impact.blood=true;
            impact.position={previous.x,previous.y,particle.nativeGroundZ+.05f};
        } else if(flags&2u) {
            float height=0;
            if(ground(previous,particle.position.z,true,height)&&particle.position.z<=height) {
                particle.position.z=height;
                if(particle.nativeType==10) {
                    particle.velocity.x*=.8f;particle.velocity.y*=.8f;
                    particle.velocity.z*= -.4f;
                    if(particle.velocity.z<.005f*50.0f)particle.velocity.z=0;
                }
            }
        } else if((flags&0x1000u)&&particle.nativeGroundValid&&previous.z<particle.nativeGroundZ) {
            if(particle.nativeType>=69&&particle.nativeType<=72)impact.shell=true;
            impact.position={previous.x,previous.y,particle.nativeGroundZ+.05f};
        }
    } else if(particle.nativeGravity==0&&(flags&2u)) {
        float height=0;
        if(ground(previous,particle.position.z,false,height)&&particle.position.z<=height) {
            particle.position.z=height;
            if(particle.nativeType==54) {
                impact.childType=28;impact.position=particle.position;
                impact.velocity={0,0,.05f};impact.size=.2f;
                particle.remaining=0;
            }
        }
    }
    return impact;
}
