#pragma once
#include "src/leeds/leeds_vehicle.h"
#include "src/storyland/storyland_native_random.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace StorylandVehicleTyres {

constexpr uint8_t Healthy=0,Burst=1,Missing=2;
constexpr float NativeVelocityRate=50.0f;
constexpr float NativeControlRate=30.0f;

struct State {
    uint32_t random=1;
    float suspensionSeconds=0,lateralSeconds=0,soundSeconds=0;
    std::array<float,4> lateralNoise{},previousSpring{1,1,1,1};
    std::array<bool,4> reducedRadius{};
    uint8_t pendingBursts=0,pendingForces=0;
    bool suspensionInitialized=false,lateralInitialized=false;
};

inline size_t count(const StorylandVehicleDefinition& definition) {
    return definition.twoWheels()?2u:4u;
}

inline bool supported(const StorylandVehicleDefinition& definition) {
    return definition.domain==StorylandVehicleDomain::Road&&
        (definition.nativeType==0||definition.twoWheels()||
         (definition.vcsModelLayout&&definition.nativeType==9));
}

inline bool immune(const StorylandVehicleDefinition& definition,bool canBurst) {
    return !canBurst||!supported(definition)||
        definition.modelId==(definition.vcsModelLayout?246u:162u);
}

inline float grip(bool vcs,bool bike,uint8_t status) {
    if(status==Missing)return 0;
    if(status!=Burst)return 1;
    return bike?(vcs?.6f:.4f):.65f;
}

inline bool burst(std::array<uint8_t,4>& status,State& state,
    const StorylandVehicleDefinition& definition,bool canBurst,size_t wheel,bool applyForces) {
    if(immune(definition,canBurst)||wheel>=count(definition)||status[wheel]!=Healthy)return false;
    status[wheel]=Burst;
    const uint8_t bit=uint8_t(1u<<wheel);
    state.pendingBursts|=bit;
    if(applyForces)state.pendingForces|=bit;
    state.suspensionInitialized=state.lateralInitialized=false;
    return true;
}

inline unsigned samples(float& accumulated,float seconds,bool initialized) {
    if(!std::isfinite(seconds)||seconds<=0)return 0;
    accumulated+=seconds*NativeControlRate;
    const unsigned ticks=unsigned(std::floor(std::min(accumulated,8.0f)+.00001f));
    accumulated=std::max(0.0f,accumulated-float(ticks));
    if(!initialized&&!ticks)accumulated=0;
    return std::max(ticks,initialized?0u:1u);
}

inline bool reducedSuspensionRadius(float forwardSpeed,uint32_t random) {
    if(!std::isfinite(forwardSpeed))return false;
    const uint32_t speedRange=uint16_t(std::min(65535.0f,
        40.0f*std::fabs(forwardSpeed)/NativeVelocityRate));
    return storylandNativeRandomRangeFromValue(random,speedRange+98u)<100u;
}

inline void advanceSuspension(State& state,const std::array<uint8_t,4>& status,
    bool bike,float forwardSpeed,float seconds) {
    const unsigned ticks=samples(state.suspensionSeconds,seconds,state.suspensionInitialized);
    if(!ticks)return;
    state.suspensionInitialized=true;
    for(unsigned tick=0;tick<ticks;++tick)
        for(size_t wheel=0;wheel<(bike?2u:4u);++wheel)
            state.reducedRadius[wheel]=status[wheel]==Burst&&
                reducedSuspensionRadius(forwardSpeed,storylandNativeRandom(state.random));
}

inline void advanceLateral(State& state,const std::array<uint8_t,4>& status,
    bool bike,float seconds) {
    const unsigned ticks=samples(state.lateralSeconds,seconds,state.lateralInitialized);
    if(!ticks)return;
    state.lateralInitialized=true;
    for(unsigned tick=0;tick<ticks;++tick)
        for(size_t wheel=0;wheel<(bike?2u:4u);++wheel)
            state.lateralNoise[wheel]=status[wheel]==Burst?
                (2.0f*storylandNativeRandomUnit(state.random)-1.0f)*(bike?.05f:.13f):0;
}

inline float springRatio(float ratio,const StorylandVehicleWheelDefinition& wheel,
    uint8_t status,bool reducedRadius) {
    if(status==Missing)return 1;
    if(status!=Burst||!reducedRadius||ratio>=1||wheel.springLength<=0)return ratio;
    return std::min(1.0f,ratio+.3f*(wheel.lineLength-wheel.springLength)/wheel.springLength);
}

inline float lateralDisturbance(bool bike,uint8_t status,float forwardSpeed,
    float lateralSpeed,float randomNoise) {
    if(status!=Burst||lateralSpeed==0||!std::isfinite(forwardSpeed)||
        !std::isfinite(lateralSpeed)||!std::isfinite(randomNoise))return 0;
    return std::min(forwardSpeed,(bike?.08f:.2f)*NativeVelocityRate)*randomNoise;
}

inline float steeringWobble(bool bike,bool front,uint8_t status,float rollingAngle) {
    if(status!=Burst||!std::isfinite(rollingAngle))return 0;
    return std::sin(rollingAngle)*(bike?(front?.05f:.07f):.3f)*57.29577951308232f;
}

inline unsigned sparks(bool bike,uint8_t status,float springRatio,uint8_t surface,
    float speedSquared) {
    if(status!=Burst||springRatio>=1||!std::isfinite(speedSquared)||speedSquared<=25||
        surface==2||surface==4||surface==18||surface==33||(!bike&&surface==19))return 0;
    return 1u+(speedSquared>100?1u:0u)+(speedSquared>400?2u:0u);
}

inline bool suspensionBump(bool vcs,bool bike,size_t ray,float previous,float current,
    float speedSquared,bool drivingInSand,int32_t status) {
    if(!std::isfinite(previous)||!std::isfinite(current)||!std::isfinite(speedSquared))return false;
    const float change=previous-current;
    if(bike)return (ray==0||ray==2)&&(status==0||status==3)&&change>.3f&&speedSquared>100;
    return !drivingInSand&&change>(vcs?.2f:.1f)&&speedSquared>(vcs?225.0f:100.0f);
}

inline size_t nearest(bool bike,float forward,float right) {
    return bike?(forward>0?0u:1u):right>0?(forward>0?2u:3u):(forward>0?0u:1u);
}

inline unsigned gunfireChance(bool vcs,int32_t weapon,bool player) {
    if(vcs) {
        switch(weapon) {
        case 19:return 10;
        case 20:return 64;
        case 21:case 23:case 34:case 37:return 25;
        case 24:case 25:case 26:case 27:case 45:return 15;
        case 28:case 29:return player?0:15;
        default:return 0;
        }
    }
    switch(weapon) {
    case 17:return 10;
    case 18:return 64;
    case 19:case 21:case 32:case 35:return 25;
    case 22:case 23:case 24:case 25:case 42:return 15;
    case 26:case 27:return player?0:15;
    default:return 0;
    }
}

inline bool gunfireBursts(bool vcs,int32_t weapon,bool player,uint32_t random) {
    const unsigned chance=gunfireChance(vcs,weapon,player);
    const uint32_t roll=vcs?storylandNativeRandomRangeFromValue(random,player?127u:319u):
        random&(player?127u:255u);
    return chance&&roll<chance;
}

inline void wreck(const StorylandVehicleDefinition& definition,std::array<uint8_t,4>& status) {
    if(definition.nativeType!=0&&!(definition.vcsModelLayout&&definition.nativeType==9))return;
    if(definition.vcsModelLayout)status.fill(Missing);
    else status[0]=Missing;
}

inline bool spikeContact(float wheelScale,float springRatio,StorylandNativePoint contact,
    StorylandNativePoint segment) {
    if(!std::isfinite(wheelScale)||wheelScale<=0||springRatio>=1)return false;
    const float reach=(wheelScale+.1f)*(wheelScale+.1f);
    return std::hypot(contact.x-segment.x,contact.y-segment.y,contact.z-segment.z)<reach;
}

struct Hit {
    int tyre=-1;
    float fraction=1;
    StorylandNativePoint normal{};
};

inline Hit trace(const StorylandVehicleDefinition& definition,
    const std::array<float,4>& wheelPositions,const std::array<float,16>& nativeFrame,
    StorylandNativePoint start,StorylandNativePoint end,float maximumFraction) {
    Hit result;
    result.fraction=maximumFraction;
    if(!supported(definition)||!std::isfinite(maximumFraction)||maximumFraction<=0||
        !std::all_of(nativeFrame.begin(),nativeFrame.end(),[](float value){return std::isfinite(value);}))return result;
    const std::array<double,3> direction{end.x-start.x,end.y-start.y,end.z-start.z};
    const double length=direction[0]*direction[0]+direction[1]*direction[1]+direction[2]*direction[2];
    if(!(length>0)||!std::isfinite(length))return result;
    const auto test=[&](const StorylandVehicleWheelDefinition& wheel,size_t suspension,size_t tyre) {
        if(suspension>=wheelPositions.size())return;
        const float radius=definition.wheelRadius(!wheel.front,wheel.radius);
        if(!(radius>0)||!std::isfinite(radius))return;
        auto preview=wheel.previewPivot;
        preview[2]+=wheelPositions[suspension]-definition.wheels[suspension].nativeZ;
        std::array<float,3> delta{},local{},center{};
        for(size_t axis=0;axis<3;++axis)delta[axis]=preview[axis]-definition.previewRoot[12+axis];
        for(size_t axis=0;axis<3;++axis)
            for(size_t k=0;k<3;++k)local[axis]+=delta[k]*definition.previewRoot[axis*4+k];
        for(size_t axis=0;axis<3;++axis) {
            center[axis]=nativeFrame[12+axis];
            for(size_t k=0;k<3;++k)center[axis]+=local[k]*nativeFrame[k*4+axis];
        }
        const std::array<double,3> offset{start.x-center[0],start.y-center[1],start.z-center[2]};
        double projection=0,square=-double(radius)*radius;
        for(size_t axis=0;axis<3;++axis) {
            projection+=offset[axis]*direction[axis];square+=offset[axis]*offset[axis];
        }
        const double discriminant=projection*projection-length*square;
        if(discriminant<0||!std::isfinite(discriminant))return;
        const double fraction=square<=0?0:(-projection-std::sqrt(discriminant))/length;
        if(fraction<0||fraction>=result.fraction)return;
        std::array<double,3> normal{};
        for(size_t axis=0;axis<3;++axis)normal[axis]=offset[axis]+fraction*direction[axis];
        double magnitude=std::hypot(normal[0],normal[1],normal[2]);
        if(magnitude<=0) {
            for(size_t axis=0;axis<3;++axis)normal[axis]=-direction[axis];
            magnitude=std::sqrt(length);
        }
        result={int(tyre),float(fraction),{float(normal[0]/magnitude),
            float(normal[1]/magnitude),float(normal[2]/magnitude)}};
    };
    for(size_t wheel=0;wheel<definition.wheels.size()&&wheel<count(definition);++wheel)
        test(definition.wheels[wheel],wheel,wheel);
    for(const auto& wheel:definition.auxiliaryWheels) {
        const bool left=wheel.previewPivot[0]<definition.previewRoot[12];
        const size_t tyre=left?1u:3u;
        if(tyre<definition.wheels.size())test(wheel,tyre,tyre);
    }
    return result;
}

}
