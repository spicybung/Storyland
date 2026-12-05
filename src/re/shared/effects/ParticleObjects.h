#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

inline bool storylandParticleObjectExpired(bool finite,uint32_t deadline,uint32_t now) {
    const uint32_t elapsed=now-deadline;
    return finite&&elapsed!=0&&elapsed<0x80000000u;
}

inline bool storylandParticleObjectFar(bool cameraKnown,const std::array<float,3>& position,
    const std::array<float,3>& camera) {
    if(!cameraKnown)return false;
    const float dx=position[0]-camera[0],dy=position[1]-camera[1];
    return dx*dx+dy*dy>10000.0f;
}

// reLCS CParticleObject and VCS PSP UpdateClose at 0x13E68C.
inline int32_t storylandAdditionalParticleObjectPrimary(int32_t subtype) {
    switch (subtype) {
    case 5: return 47; // WATER_HYDRANT
    case 7: return 44; // CAR_SPLASH
    case 9: return 36; // RAIN_SPLASH
    case 10: case 11: return 13; // FLAME
    case 14: return 26; // SPLASH
    case 15: return 44; // CAR_SPLASH
    case 16: return 40; // EXPLOSION_MEDIUM
    case 19: return 40; // ROCKET_TRAIL root
    case 20: return 41; // EXPLOSION_LARGE
    default: return -1;
    }
}

inline bool storylandParticleObjectAdditional(int32_t subtype) {
    return storylandAdditionalParticleObjectPrimary(subtype) >= 0;
}

inline unsigned storylandAdditionalParticleObjectPeriod(int32_t subtype) {
    switch (subtype) {
    case 9: case 10: case 11: case 19: return 2;
    case 16: return 3;
    default: return 1;
    }
}

inline unsigned storylandAdditionalParticleObjectSkipDivisor(int32_t subtype) {
    switch (subtype) {
    case 10: case 16: return 2;
    case 11: return 4;
    case 19: return 8;
    default: return 0;
    }
}

template<class Runtime, class Emitter, class Create>
void storylandAdvanceRocketParticleObject(Runtime& runtime,Emitter& emitter,Create create) {
    // Particle storage is compacted, so follow its identity rather than an address.
    if(emitter.liveParticleIdentity==0) {
        static std::atomic<uint64_t> nextIdentity{1};
        emitter.liveParticleIdentity=nextIdentity.fetch_add(1,std::memory_order_relaxed);
        if(!emitter.liveParticleIdentity)
            emitter.liveParticleIdentity=nextIdentity.fetch_add(1,std::memory_order_relaxed);
        // A saved emitter has no live particle link; reconstruct it after load.
        emitter.burstStarted=false;
    }
    if(!emitter.burstStarted) {
        auto particle=emitter.particle;particle.type=40;
        particle.color={};
        const std::size_t before=runtime.particles.size();
        std::string error;
        if(create(particle,error)&&runtime.particles.size()>before) {
            runtime.particles.back().emitterIdentity=emitter.liveParticleIdentity;
            emitter.burstStarted=true;
        }
        return;
    }
    const auto root=std::find_if(runtime.particles.begin(),runtime.particles.end(),[&](const auto& item) {
        return item.emitterIdentity==emitter.liveParticleIdentity&&item.remaining>0;
    });
    if(root==runtime.particles.end())return;
    auto particle=emitter.particle;particle.type=58;
    particle.color={};
    particle.position={root->position.x,root->position.y,root->position.z};
    for(float& value:particle.velocity)value*=-.8f;
    particle.size*=1.5f;
    std::string error;create(particle,error);
}

struct StorylandIgnoreParticleEmission {
    template<class Particle> void operator()(const Particle&) const {}
};

template<class Particle, class Random,class Emit=StorylandIgnoreParticleEmission>
std::vector<Particle> storylandAdditionalParticleObjectEmit(const Particle& source,
    bool cameraKnown, const std::array<float,3>& camera, Random random,bool vcsPs2=false,
    bool vcs=false,Emit emitted={},const std::function<uint32_t()>& randomBits={}) {
    std::vector<Particle> result;
    const int subtype = source.type;
    const auto between = [&](float low, float high) { return low + (high-low)*random(); };
    auto emit = [&](int type, const std::array<float,3>& position,
        const std::array<float,3>& velocity, float size, std::array<uint8_t,4> color,
        uint32_t lifetime = 0,int16_t rotationSpeed=0) {
        Particle particle = source;
        particle.type=type;
        particle.position=position;
        particle.velocity=velocity;
        particle.size=size;
        particle.color=color;
        particle.lifetimeMilliseconds=lifetime;
        particle.rotationSpeed=rotationSpeed;
        result.push_back(particle);
        emitted(particle);
    };
    auto pos = source.position;
    auto vel = source.velocity;
    if (subtype == 5) {
        if (cameraKnown && std::hypot(camera[0]-pos[0], camera[1]-pos[1], camera[2]-pos[2]) <= 5.0f)
            return result;
        vel={0,0,.3f};
        for(int ring=0;ring<(vcsPs2?3:1);++ring) {
            const float angle=float(ring*180)*(6.2831853071795864769f/1024.0f);
            const float cosine=std::cos(angle),sine=std::sin(angle);
            for(int quadrant=0;quadrant<4;++quadrant) {
                auto position=pos;
                position[0]+=.01f*(quadrant<2?cosine:-cosine);
                position[1]+=.01f*((quadrant&1)?-sine:sine);
                auto velocity=vel;
                velocity[2]+=between(.004f,.008f);
                emit(44,position,velocity,between(.005f,.0075f),source.color,300);
            }
        }
        emit(47,pos,vel,0,source.color);
    } else if (subtype == 7) {
        const float smokeSize=between(1.0f,2.5f);
        for (int ring=0;ring<3;++ring) {
            const float angle=float(ring*90)*.3515625f*.017453292519943295f;
            const float c=std::cos(angle),s=std::sin(angle);
            for(int q=0;q<4;++q) {
                const float x=q<2?c:-c, y=(q&1)?-s:s;
                auto position=pos; position[0]+=2*x; position[1]+=2*y;
                auto velocity=vel; velocity[0]+=between(-.5f,.5f)*x;
                velocity[1]+=between(-.5f,.5f)*y; velocity[2]+=between(.01f,.03f);
                emit(66,position,velocity,smokeSize,{255,255,255,196});
                emit(44,position,velocity,0,source.color);
            }
        }
        const float angle=180*.3515625f*.017453292519943295f;
        const float c=std::cos(angle),s=std::sin(angle);
        for(int q=0;q<4;++q) {
            const float x=q<2?c:-c, y=(q&1)?-s:s;
            auto position=pos;position[0]+=1.25f*x;position[1]+=1.25f*y;
            auto velocity=vel;velocity[0]+=between(-.1f,.1f)*x;
            velocity[1]+=between(-.1f,.1f)*y;velocity[2]+=between(.26f,.53f);
            emit(44,position,velocity,0,source.color);
        }
    } else if(subtype==9) {
        for(int i=0;i<15;++i) {
            auto position=pos;
            position[0]+=between(-source.size,source.size);
            position[1]+=between(-source.size,source.size);
            const bool splash=randomBits?(randomBits()&1u)!=0:random()>=.5f;
            emit(splash?36:38,position,{},splash?.1f:.12f,source.color);
        }
    } else if (subtype==10 || subtype==11) {
        const float scale=source.size;
        const float flameSize=subtype==10?scale:.8f*scale;
        const float speedScale=subtype==10?scale:.7f*scale;
        const std::array<float,3> flameVelocity{0,0,between(.0125f*speedScale,.1f*speedScale)};
        emit(13,pos,flameVelocity,flameSize,{});
        for(int i=0;i<(subtype==10?1:4);++i) {
            auto position=pos;
            position[0]+=between(-.625f*scale,.625f*scale);
            position[1]+=between(-.625f*scale,.625f*scale);
            position[2]+=between(.625f*scale,(subtype==10?2.5f:3.5f)*scale);
            emit(57,position,{},0,{});
        }
    } else if (subtype==14) {
        vel={0,0,.1f};
        for(int ring=0;ring<2;++ring) {
            const float angle=float(ring*180)*.3515625f*.017453292519943295f;
            const float c=std::cos(angle),s=std::sin(angle);
            for(int q=0;q<4;++q) {
                const float x=q<2?c:-c, y=(q&1)?-s:s;
                auto position=pos; position[0]+=.015f*x;position[1]+=.015f*y;
                auto velocity=vel;velocity[0]+=.015f*x;velocity[1]+=.015f*y;
                velocity[2]+=between(.004f,.008f);
                emit(26,position,velocity,between(.001f,.005f),source.color,1000);
            }
        }
    } else if (subtype==15) {
        for(int i=0;i<3;++i) emit(44,pos,vel,.001f,source.color,1000);
    } else if (subtype==16) {
        for(float& value:vel) if(value!=0) value+=between(-.01f,.01f);
        const int16_t rotation=randomBits&&vcs?
            int16_t(int((uint64_t(randomBits())*12u)>>31)-6):int16_t(between(-6.0f,6.0f));
        emit(40,pos,vel,source.size,{},0,rotation);
    } else if (subtype==20) {
        emit(41,pos,vel,source.size,source.color);
    }
    return result;
}
