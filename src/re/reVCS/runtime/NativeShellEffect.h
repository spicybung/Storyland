#pragma once

#include "src/storyland/storyland_weapon_types.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

// Both Leeds Stories particle tables use 69..72 for the four shell stages.
// The reLCS particle update replaces an impact with BUMP1, then BUMP2,
// and removes BUMP2 on the following ground contact.
struct StorylandNativeShellBounce {
    bool shell = false;
    bool remove = false;
    int32_t nextType = -1;
    float velocityX = 0;
    float velocityY = 0;
    float velocityZ = 0;
};

inline StorylandNativeShellBounce storylandNativeShellBounce(
    int32_t type, float randomX, float randomY, float randomZ) {
    StorylandNativeShellBounce result;
    if (type < 69 || type > 72) return result;
    result.shell = true;
    if (type == 72) {
        result.remove = true;
        return result;
    }
    const auto unit = [](float value) {
        return std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : 0.5f;
    };
    result.nextType = type == 71 ? 72 : 71;
    if (type != 71) {
        result.velocityX = (-0.02f + unit(randomX) * 0.04f) * 50.0f;
        result.velocityY = (-0.02f + unit(randomY) * 0.04f) * 50.0f;
        result.velocityZ = (0.05f + unit(randomZ) * 0.05f) * 50.0f;
    } else {
        result.velocityZ = (0.03f + unit(randomZ) * 0.03f) * 50.0f;
    }
    return result;
}

// Apply the next stage without appending to the particle vector being iterated.
// Position and velocity are in Storyland's world units and seconds.
inline void storylandApplyNativeShellBounce(StorylandRuntimeParticle& particle,
    const StorylandNativePoint& previous,float hit,const StorylandNativeShellBounce& bounce,
    const StorylandNativeParticleDescriptor* descriptor) {
    if(!bounce.shell)return;
    if(bounce.remove||!descriptor||descriptor->type!=bounce.nextType||
        !std::isfinite(hit)||hit<0||hit>=1||descriptor->lifetime==0) {
        particle.remaining=0;
        return;
    }
    particle.position={previous.x+(particle.position.x-previous.x)*hit,
        previous.y+(particle.position.y-previous.y)*hit,
        previous.z+(particle.position.z-previous.z)*hit+.05f};
    particle.velocity={bounce.velocityX,bounce.velocityY,bounce.velocityZ};
    particle.nativeType=bounce.nextType;particle.kind=descriptor->kind;
    particle.remaining=particle.lifetime=float(descriptor->lifetime)*.001f;
    particle.nativeExpansion=descriptor->expansion;particle.nativeGravity=descriptor->gravity;
    particle.nativeWindFactor=descriptor->windFactor;
    particle.nativeFriction=descriptor->friction;particle.nativeFrame=descriptor->firstFrame;
    particle.nativeFirstFrame=descriptor->firstFrame;particle.nativeLastFrame=descriptor->lastFrame;
    particle.nativeFrameThreshold=descriptor->frameThreshold;particle.nativeFrameLoop=descriptor->frameLoop;
    particle.nativeAnimationTicks=0;particle.animationCounter=0;
    storylandInitializeNativeParticlePresentation(particle,*descriptor);
}
