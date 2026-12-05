#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace StorylandLawTask {
enum class Phase : uint8_t { None, Seek, Aim, Fire, Arrest };

struct Task {
    Phase phase=Phase::None;
    uint32_t shootUntil=0,attackUntil=0;
    size_t weapon=SIZE_MAX;
};
struct Input {
    uint32_t now=0;
    float distance=0,range=0;
    bool visible=false,targetGettingUp=false,targetEntering=false,arrest=false;
};
inline float seekRange(const Input& input) {
    return input.targetEntering&&input.distance<3.0f?2.0f:input.range*(1.0f/3.0f);
}
inline float arrestDistance(bool vcs) {return vcs?2.0f:1.5f;}
inline bool releaseVehiclePursuit(float distance,float nativeSpeed) {
    return distance*nativeSpeed>4.0f;
}
// LCS TurnBody; VCS 0x203D18/0x203E30, angles converted to host degrees.
inline float turn(float current,float target,bool vcs,bool aimOrAttack) {
    constexpr float radians=0.01745329251994329577f;
    const float difference=std::remainder(target-current,360.0f);
    if(std::fabs(difference*radians)<=.05f)return current;
    return std::remainder(current+difference*(vcs&&aimOrAttack?1.0f:.2f),360.0f);
}
// Normal standing armed objective; no duck-and-cover, mounted weapons,
// special per-ped timer overrides or vehicle-target objective in this adapter.
// LCS CPed::KillCharOnFootArmed and VCS PS2 0x100EA0–0x101808.
template<class Random> void update(Task& task,const Input& input,Random randomRange) {
    if(input.arrest) {task.phase=Phase::Arrest;task.shootUntil=0;return;}
    if(!input.visible||input.targetGettingUp||(input.targetEntering&&input.distance<3.0f)) {
        task.phase=Phase::Seek;return;
    }
    if(task.phase==Phase::Fire&&input.now<=task.shootUntil&&input.distance<input.range)return;
    if(input.distance>input.range) {task.phase=Phase::Seek;return;}
    if(task.attackUntil<input.now&&task.shootUntil<input.now&&input.distance<input.range) {
        task.shootUntil=input.now+600u+randomRange(900u);
        const uint32_t delay=input.distance<=seekRange(input)?100u+randomRange(400u):1500u+randomRange(1500u);
        task.attackUntil=std::max(input.now,task.shootUntil)+delay;
        task.phase=Phase::Fire;
        return;
    }
    // After a firing window, an expired shoot timer does not erase the
    // attack timer. The ordinary seek/aim branch uses one third weapon range.
    if(input.distance<=seekRange(input)) {
        if(task.phase==Phase::Seek)task.attackUntil=input.now;
        task.phase=Phase::Aim;
    } else task.phase=Phase::Seek;
}
} // namespace StorylandLawTask
