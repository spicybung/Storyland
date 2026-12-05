#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

struct StorylandNativeShellEjection {
    bool emitted = false;
    std::array<float,3> position{};
    std::array<float,3> velocity{};
    float size = 0.0f;
};

// The LCS weapon code ejects cases for pistols, SMGs, rifles, sniper rifles
// and heavy automatic guns. Shotguns and projectile/area weapons do not use
// this particle in that path. VCS inserts two entries before its firearms.
inline StorylandNativeShellEjection storylandNativeShellEjection(
    bool vcs, int32_t weapon, int32_t fireType, const std::array<float,3>& muzzle,
    const std::array<float,3>& target, uint32_t shotSequence, uint32_t owner) {
    StorylandNativeShellEjection result;
    if(fireType!=1)return result;
    const int offset=vcs?2:0;
    const bool pistol=weapon==17+offset||weapon==18+offset;
    const bool automatic=weapon>=22+offset&&weapon<=27+offset;
    const bool sniper=weapon==28+offset||weapon==29+offset;
    const bool heavy=weapon==32+offset||weapon==33+offset||weapon==35+offset;
    if(!pistol&&!automatic&&!sniper&&!heavy)return result;
    for(float value:muzzle)if(!std::isfinite(value))return result;
    for(float value:target)if(!std::isfinite(value))return result;
    const float dx=target[0]-muzzle[0],dy=target[1]-muzzle[1];
    const float distance=std::hypot(dx,dy);
    if(!std::isfinite(distance)||distance<0.0001f)return result;
    const float x=dx/distance,y=dy/distance;
    const bool longGun=heavy||weapon==26+offset||weapon==27+offset;
    const float setback=longGun?.65f:.2f;
    result.emitted=true;
    result.position={muzzle[0]-setback*x,muzzle[1]-setback*y,muzzle[2]};
    uint32_t seed=shotSequence^(owner*0x9e3779b9u)^0x85ebca6bu;
    seed^=seed>>16;seed*=0x7feb352du;seed^=seed>>15;
    const float random=float(seed&0xffffu)/65535.0f;
    // ScriptParticle velocities use native 50 Hz units.
    result.velocity={y*.05f,-x*.05f,.02f+.06f*random};
    result.size=longGun?.02f:.015f;
    return result;
}
