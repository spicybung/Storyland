#pragma once

#include <array>
#include <cmath>
#include <cstdint>

// These ambient producers follow the LCS weather and sea-bird conditions.
// VCS uses corresponding native particle types but its spawn schedule here is
// an approximation based on the LCS implementation.
struct StorylandAmbientParticleState {
    bool initialized = false;
    uint32_t lastCameraMove = 0;
    uint32_t lastBird = 0;
    uint32_t lastBeastie = 0;
    uint32_t randomState = 0x93b0475du;
    std::array<float,3> lastCamera{};
};

struct StorylandAmbientParticle {
    int32_t type = -1;
    std::array<float,3> position{};
    std::array<float,3> velocity{};
};

struct StorylandAmbientParticleBatch {
    std::array<StorylandAmbientParticle,2> particles{};
    unsigned count = 0;
};

inline uint32_t storylandAmbientParticleRandom(StorylandAmbientParticleState& state) {
    state.randomState = state.randomState * 1664525u + 1013904223u;
    return state.randomState;
}

inline float storylandAmbientParticleUnit(StorylandAmbientParticleState& state) {
    return float(storylandAmbientParticleRandom(state) >> 8) * (1.0f / 16777216.0f);
}

inline StorylandAmbientParticleBatch storylandUpdateAmbientParticles(
    StorylandAmbientParticleState& state,uint32_t milliseconds,
    const std::array<float,3>& camera,int weather,float rain,float hour,
    bool inVehicle,bool outdoor,bool cutscene,bool vcs) {
    StorylandAmbientParticleBatch result;
    for(const float component:camera) {
        if(!std::isfinite(component)) {state.initialized=false;return result;}
    }
    if(!std::isfinite(rain)||!std::isfinite(hour)||!outdoor||cutscene||
        (weather!=0&&weather!=4)||rain>.1f) {
        state.initialized=false;
        return result;
    }
    if(!state.initialized) {
        state.initialized=true;
        state.lastCamera=camera;
        state.lastCameraMove=state.lastBird=state.lastBeastie=milliseconds;
        return result;
    }
    const float movement=std::fabs(camera[0]-state.lastCamera[0])+
        std::fabs(camera[1]-state.lastCamera[1])+std::fabs(camera[2]-state.lastCamera[2]);
    if(movement>1.5f) {
        state.lastCamera=camera;
        state.lastCameraMove=milliseconds;
    }
    const auto point=[&](float minimumDistance,float maximumDistance,float minimumHeight) {
        const float angle=storylandAmbientParticleUnit(state)*6.283185307179586f;
        const float distance=minimumDistance+(maximumDistance-minimumDistance)*storylandAmbientParticleUnit(state);
        const float cosine=std::cos(angle),sine=std::sin(angle);
        return std::array<float,3>{camera[0]+distance*(cosine-sine),
            camera[1]+distance*(sine+cosine),
            camera[2]+minimumHeight+(30.0f-minimumHeight)*storylandAmbientParticleUnit(state)};
    };
    if(!inVehicle&&uint32_t(milliseconds-state.lastBeastie)>=200u) {
        state.lastBeastie=milliseconds;
        if((storylandAmbientParticleRandom(state)&5u)!=0) {
            auto& beastie=result.particles[result.count++];
            beastie.type=vcs?84:77;
            beastie.position=point(60.0f,90.0f,7.5f);
        }
    }
    if(hour>6.0f&&hour<20.0f&&uint32_t(milliseconds-state.lastCameraMove)>5000u&&
        uint32_t(milliseconds-state.lastBird)>1000u) {
        state.lastBird=milliseconds;
        auto& bird=result.particles[result.count++];
        bird.type=vcs?82:75;
        bird.position=point(90.0f,150.0f,10.0f);
        bird.velocity={storylandAmbientParticleUnit(state)*2.0f-1.0f,
            storylandAmbientParticleUnit(state)*2.0f-1.0f,0.0f};
    }
    return result;
}
