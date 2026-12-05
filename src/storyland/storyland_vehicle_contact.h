#pragma once

#include "src/leeds/leeds_native_world.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace StorylandVehicleContact {
using Point = StorylandNativePoint;

inline Point add(Point a, Point b) {
    return {a.x+b.x,a.y+b.y,a.z+b.z};
}
inline Point subtract(Point a, Point b) {
    return {a.x-b.x,a.y-b.y,a.z-b.z};
}
inline Point scale(Point a, float factor) {
    return {a.x*factor,a.y*factor,a.z*factor};
}
inline float dot(Point a, Point b) {
    return a.x*b.x+a.y*b.y+a.z*b.z;
}
inline Point cross(Point a, Point b) {
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
inline Point unit(Point a) {
    const float length=std::sqrt(dot(a,a));
    return std::isfinite(length)&&length>1e-6f?scale(a,1/length):Point{};
}

inline Point angularVelocityFromEulerRates(Point rates,float headingRadians,float pitchRadians) {
    const float cosine=std::cos(headingRadians),sine=std::sin(headingRadians);
    const float pitchCosine=std::cos(pitchRadians),pitchSine=std::sin(pitchRadians);
    // Rates are pitch, roll, yaw for Rz(heading-pi/2) * Rx(pitch) * Ry(roll).
    return {sine*rates.x+cosine*pitchCosine*rates.y,
        -cosine*rates.x+sine*pitchCosine*rates.y,rates.z+pitchSine*rates.y};
}

inline Point eulerRatesFromAngularVelocity(Point angularVelocity,float headingRadians,
    float pitchRadians) {
    const float cosine=std::cos(headingRadians),sine=std::sin(headingRadians);
    const float pitchCosine=std::cos(pitchRadians),pitchSine=std::sin(pitchRadians);
    const float pitchRate=sine*angularVelocity.x-cosine*angularVelocity.y;
    const float horizontalRoll=cosine*angularVelocity.x+sine*angularVelocity.y;
    // Euler roll and yaw coincide at vertical pitch. The host's continuous
    // damped inverse is exact outside |cos(pitch)|<0.1 and bounds amplification
    // to 10 within that singular region, while preserving world-Z rotation.
    const float inverseCosine=pitchCosine/std::max(pitchCosine*pitchCosine,.01f);
    const float rollRate=horizontalRoll*inverseCosine;
    return {pitchRate,rollRate,angularVelocity.z-pitchSine*rollRate};
}

struct WheelBasis {
    Point forward, left;
    bool valid = false;
};

inline WheelBasis wheelBasis(Point vehicleForward, Point groundNormal, float steeringRadians) {
    WheelBasis result;
    if (!std::isfinite(steeringRadians)) return result;
    const Point normal = unit(groundNormal);
    if (dot(normal, normal) < 0.5f) return result;
    const Point forward = unit(subtract(vehicleForward,
        scale(normal, dot(vehicleForward, normal))));
    if (dot(forward, forward) < 0.5f) return result;
    const Point left = unit(cross(normal, forward));
    const float cosine = std::cos(steeringRadians);
    const float sine = std::sin(steeringRadians);
    // reLCS projects the chassis forward axis onto the contact plane, then
    // steers in that plane. Rotating around world Z first changes the
    // requested steering angle on slopes and banked roads.
    result.forward = add(scale(forward, cosine), scale(left, sine));
    result.left = subtract(scale(left, cosine), scale(forward, sine));
    result.valid = true;
    return result;
}

struct Body {
    Point velocity, angularVelocity, arm;
    float inverseMass=0, inverseTurnMass=0;
    // VCS PS2 constructors: automobile 0x133F34, motorcycle 0x335610.
    float elasticity=.05f;
    Point originArm{};
    bool useOriginArm=false;

    Point pointVelocity() const {
        return add(velocity,cross(angularVelocity,useOriginArm?originArm:arm));
    }

    float inverseContactMass(Point direction) const {
        const auto lever=cross(arm,direction);
        return inverseMass+dot(lever,lever)*inverseTurnMass;
    }
};

struct Impact {
    float impulse=0;
    float closingSpeed=0;
    Point normal{};
    Point point{};
};

inline Point contactAxisAwayFromSecond(Point axis, float projectedDisplacement) {
    // Keep the whole separating axis together; changing each component's sign
    // independently rotates normals for oblique vehicle orientations. The
    // native sphere contact convention points away from the second body.
    return projectedDisplacement < 0.0f ? axis : scale(axis, -1.0f);
}

inline Point orientedPairNormal(Point firstPosition, Point secondPosition, Point suppliedNormal) {
    const Point displacement = subtract(firstPosition, secondPosition);
    Point normal = unit(suppliedNormal);
    if (dot(normal, normal) < 0.5f) normal = unit(displacement);
    if (dot(normal, normal) < 0.5f) normal = {1.0f, 0.0f, 0.0f};
    if (dot(normal, displacement) < 0.0f) normal = scale(normal, -1.0f);
    return normal;
}

inline Impact impact(const Body& first, const Body& second, Point normal) {
    // Contact mass and mean elasticity: LCS 0x2C0974, VCS 0x34C734.
    // The static branch uses only the moving body's elasticity (LCS 0x2BF33C).
    normal=unit(normal);
    if(dot(normal,normal)<.5f)return {};
    const float closing=dot(subtract(second.pointVelocity(),first.pointVelocity()),normal);
    const float inverseMass=first.inverseContactMass(normal)+second.inverseContactMass(normal);
    if(!(closing>0&&inverseMass>0)||!std::isfinite(closing)||!std::isfinite(inverseMass))return {};
    const float elasticity=second.inverseMass==0?first.elasticity:
        first.inverseMass==0?second.elasticity:(first.elasticity+second.elasticity)*.5f;
    const float impulse=(1+elasticity)*closing/inverseMass;
    if(!std::isfinite(impulse)||impulse<=0)return {};
    return {impulse,closing,normal};
}

// Both bodies are finite moving road vehicles. Native ApplyCollision computes
// each body's restitution independently, then applies vehicle-specific force
// and origin-arm changes. LCS Physical.cpp and VCS PS2 0x34D144-0x34D3CC.
struct DynamicRoadResponse {
    float firstImpulse=0,secondImpulse=0,closingSpeed=0;
    Point firstForce{},secondForce{},firstArm{},secondArm{};
};

inline DynamicRoadResponse dynamicRoadResponse(const Body& first,const Body& second,
    Point normal,bool firstHitWall,bool secondHitWall,bool firstPlayer,bool secondPlayer) {
    DynamicRoadResponse result;
    normal=unit(normal);
    if(dot(normal,normal)<.5f||first.inverseMass<=0||second.inverseMass<=0)return result;
    const float inverseMass=first.inverseContactMass(normal)+second.inverseContactMass(normal);
    const float closing=dot(subtract(second.pointVelocity(),first.pointVelocity()),normal);
    if(!(closing>0&&inverseMass>0)||!std::isfinite(closing)||!std::isfinite(inverseMass))return result;
    const float base=closing/inverseMass;
    const float elasticity=(first.elasticity+second.elasticity)*.5f;
    result.closingSpeed=closing;
    result.firstImpulse=base*(firstHitWall?1.0f:1.0f+elasticity);
    result.secondImpulse=base*(secondHitWall?1.0f:1.0f+elasticity);
    result.firstForce=scale(normal,result.firstImpulse);
    result.secondForce=scale(normal,-result.secondImpulse);
    result.firstArm=first.arm;result.secondArm=second.arm;
    if(!firstHitWall) {
        if(normal.z<.7f)result.firstForce.z*=.3f;
        if(firstPlayer)result.firstArm=subtract(first.arm,scale(first.originArm,.2f));
    }
    if(!secondHitWall) {
        if(-normal.z<.7f)result.secondForce.z*=.3f;
        if(secondPlayer)result.secondArm=subtract(second.arm,scale(second.originArm,.2f));
    }
    return result;
}

struct StaticRoadImpactParameters {
    float seconds=0,upZ=1;
    bool twoWheels=false,abandonedOrWrecked=false,inWater=false;
    bool hasHitWall=false,staticBuildingOrInfinite=true;
};

struct StaticRoadImpact {
    Impact hit;
    Point linear{},turn{};
};

inline StaticRoadImpact staticRoadImpact(const Body& body,Point normal,
    const StaticRoadImpactParameters& parameters) {
    StaticRoadImpact result;
    if(!std::isfinite(parameters.seconds)||parameters.seconds<0||
        !std::isfinite(parameters.upZ)||!std::isfinite(body.elasticity)||body.elasticity<0)return result;
    normal=unit(normal);
    if(dot(normal,normal)<.5f)return result;
    result.hit=impact(body,{},normal);
    if(!std::isfinite(result.hit.impulse)||result.hit.impulse<=0)return {};
    // Static scene contacts use ApplyCollisionAlt, VCS 0x34D670.
    // The native caller averages successful contacts; this is one response.
    constexpr float nativeRate=50.0f;
    float minimumSpeed=.008f*parameters.seconds*nativeRate*nativeRate;
    float settlingFactor=0;
    if(!parameters.inWater) {
        if(parameters.twoWheels&&parameters.abandonedOrWrecked) {
            minimumSpeed*=1.3f;
            settlingFactor=.8f;
        } else if(parameters.upZ<-.3f) {
            minimumSpeed*=1.1f;
            settlingFactor=.92f;
        }
    }
    if(settlingFactor>0&&std::fabs(body.velocity.x)<minimumSpeed&&
        std::fabs(body.velocity.y)<minimumSpeed&&std::fabs(body.velocity.z)<minimumSpeed*2)
        result.hit.impulse=settlingFactor*result.hit.closingSpeed/body.inverseContactMass(normal);
    const bool reducedMove=parameters.hasHitWall&&
        (dot(body.velocity,body.velocity)>.1f*nativeRate*nativeRate||
            !parameters.staticBuildingOrInfinite);
    result.linear=scale(normal,result.hit.impulse*(reducedMove?1.0f:1.2f));
    result.turn=scale(normal,result.hit.impulse*.8f);
    return result;
}

struct RoadImpactAccumulator {
    Point linearVelocity{}, angularVelocity{};
    Impact strongest{};
    Point strongestNormal{};
    unsigned successful=0;

    void addContact(const Body& body, Point normal, const StaticRoadImpact& response) {
        if(response.hit.impulse<=0)return;
        linearVelocity=add(linearVelocity,scale(response.linear,body.inverseMass));
        angularVelocity=add(angularVelocity,scale(cross(body.arm,response.turn),body.inverseTurnMass));
        ++successful;
        if(response.hit.impulse>strongest.impulse) {
            strongest=response.hit;strongestNormal=normal;
        }
    }
    Point averageLinear() const {
        return successful?scale(linearVelocity,1.0f/float(successful)):Point{};
    }
    Point averageAngular() const {
        return successful?scale(angularVelocity,1.0f/float(successful)):Point{};
    }
};

enum class TyreState : uint8_t { Rolling, Spinning, Sliding, Locked };

struct TyreForce {
    float forward=0, lateral=0, slip=0;
    TyreState state=TyreState::Rolling;
};

inline TyreForce tyre(float forwardSpeed,float lateralSpeed,float thrust,float brake,
    float adhesion,float tractionLoss,unsigned wheelCount,TyreState previous,float lateralDisturbance=0) {
    // Common ProcessBikeWheel force calculation: LCS 0x3286BC, VCS 0x3E7750.
    // Speeds and velocity changes here are scaled from the native 50 Hz units.
    TyreForce result;
    if(!wheelCount||!(adhesion>0))return result;
    const bool driving=brake<=0&&thrust!=0;
    const bool wasSlipping=previous!=TyreState::Rolling;
    if(wasSlipping)adhesion*=tractionLoss;
    result.lateral=-lateralSpeed/float(wheelCount)+lateralDisturbance;
    if(driving) {
        result.forward=thrust;
        result.lateral=std::clamp(result.lateral,-adhesion,adhesion);
    } else {
        result.forward=-forwardSpeed/float(wheelCount);
        if(brake<=adhesion)result.forward=std::clamp(result.forward,-brake,brake);
        else if(std::fabs(forwardSpeed)>.005f*50)result.state=TyreState::Locked;
    }
    const float requested=std::hypot(result.forward,result.lateral);
    if(requested>adhesion) {
        if(result.state!=TyreState::Locked)
            result.state=driving&&forwardSpeed<.2f*50?TyreState::Spinning:TyreState::Sliding;
        const float force=adhesion*(wasSlipping?1.0f:tractionLoss)/requested;
        result.forward*=force;result.lateral*=force;
        result.slip=std::clamp(1-adhesion/requested,.05f,1.0f);
    }
    return result;
}

struct RetailTyreParameters {
    bool automobile=false;
    bool front=false;
    bool playerControlled=false;
    float throttle=0;
    int32_t modelId=-1;
    float lateralDisturbance=0;
};

inline TyreForce retailTyre(float forwardSpeed,float lateralSpeed,float thrust,float brake,
    float adhesion,float tractionLoss,unsigned wheelCount,TyreState previous,
    const RetailTyreParameters& parameters) {
    // VCS PS2 ProcessWheel 0x3E6C18 and ProcessBikeWheel 0x3E7618.
    TyreForce result;
    if(!wheelCount||!std::isfinite(forwardSpeed)||!std::isfinite(lateralSpeed)||
        !std::isfinite(thrust)||!std::isfinite(brake)||!std::isfinite(adhesion)||
        !std::isfinite(tractionLoss)||adhesion<0||brake<0||tractionLoss<0)return result;
    const bool driving=brake==0&&thrust!=0;
    const bool wasSlipping=previous!=TyreState::Rolling;
    const float spinGrip=1-.2f*std::fabs(parameters.throttle);
    if(wasSlipping) {
        adhesion*=tractionLoss;
        if(parameters.automobile&&parameters.playerControlled&&previous==TyreState::Spinning)
            adhesion*=spinGrip;
    }
    result.lateral=-lateralSpeed/float(wheelCount)+parameters.lateralDisturbance;
    if(driving) {
        result.forward=thrust;
        result.lateral=std::clamp(result.lateral,-adhesion,adhesion);
    } else {
        result.forward=-forwardSpeed/float(wheelCount);
        if(brake<=adhesion)result.forward=std::clamp(result.forward,-brake,brake);
        else if(std::fabs(forwardSpeed)>.005f*50)result.state=TyreState::Locked;
    }
    const float requestedSquared=result.forward*result.forward+result.lateral*result.lateral;
    if(requestedSquared>adhesion*adhesion) {
        if(result.state!=TyreState::Locked) {
            if(parameters.automobile) {
                const float spinThreshold=parameters.front&&forwardSpeed>.15f*50?.6f:.3f;
                result.state=driving&&std::fabs(result.forward)>spinThreshold*adhesion?
                    TyreState::Spinning:TyreState::Sliding;
            } else if(driving&&forwardSpeed<.2f*50) {
                if(parameters.modelId!=178&&parameters.modelId!=179)result.state=TyreState::Spinning;
            } else result.state=TyreState::Sliding;
        }
        float loss=wasSlipping?1.0f:tractionLoss;
        if(!wasSlipping&&parameters.automobile&&parameters.playerControlled&&
            result.state==TyreState::Spinning)loss*=spinGrip;
        const float requested=std::sqrt(requestedSquared);
        const float factor=adhesion/requested*loss;
        result.forward*=factor;
        result.lateral*=factor;
        result.slip=std::clamp(1-adhesion/requested,.05f,1.0f);
    }
    return result;
}

inline float retailTyreLoad(float springRatio,float suspensionForce,float axleBias) {
    // VCS PS2 CAutomobile::ProcessWheelPair, 0x1534E0-0x153528.
    return std::clamp((1-springRatio)*suspensionForce*4*axleBias,0.0f,2.0f);
}

inline bool retailHandbrakeActive(float forwardSpeed,bool bike,unsigned padMode=0) {
    // CAutomobile 0x152F18, CBike 0x33AE18. Alternate bike pad modes lock at rest.
    return (bike&&(padMode==2||padMode==3))||std::fabs(forwardSpeed)>.01f*50;
}

// Host stationary-contact tolerance, not a new retail handbrake rule.
// The 0.01 native speed boundary is the existing retail handbrake cutoff.
inline bool parkedRoadAngularRest(Point angularVelocity,float springPitch,float springRoll,float radius) {
    constexpr float stopSpeed=.01f*50.0f;
    if(!std::isfinite(radius)||radius<=0||!std::isfinite(angularVelocity.x)||
        !std::isfinite(angularVelocity.y)||!std::isfinite(angularVelocity.z)||
        !std::isfinite(springPitch)||!std::isfinite(springRoll))return false;
    const float residual=std::hypot(angularVelocity.x,angularVelocity.y,angularVelocity.z)*radius;
    const float spring=std::hypot(springPitch,springRoll)*radius;
    return std::isfinite(residual)&&residual<stopSpeed&&std::isfinite(spring)&&spring<stopSpeed;
}

inline bool parkedRoadRest(Point velocity,float yawEdgeSpeed,float impactDeltaSpeed,
    bool currentAxleSupport,bool gentleSupport) {
    constexpr float stopSpeed=.01f*50.0f;
    return currentAxleSupport&&gentleSupport&&
        std::hypot(velocity.x,velocity.y)<stopSpeed&&
        std::fabs(velocity.z)<stopSpeed&&std::fabs(yawEdgeSpeed)<stopSpeed&&
        impactDeltaSpeed>=0&&impactDeltaSpeed<.1f;
}

inline float retailCoastingBrake(float mass,bool bike) {
    if(!(mass>0)||!std::isfinite(mass))return 0;
    return bike?.54f/(mass+200):(mass<500?.09f:.9f)/mass;
}

inline Point retailTyreTurnDelta(const TyreForce& force,Point forward,Point left,
    float antiDive,bool braking,bool driving) {
    // VCS PS2 0x3E71B0-0x3E728C changes turn force without changing move force.
    if(!std::isfinite(antiDive)||antiDive<=0)antiDive=0;
    const float forwardFactor=braking?1-antiDive:driving?1-.5f*antiDive:1;
    return add(scale(forward,force.forward*forwardFactor),scale(left,force.lateral));
}

inline unsigned adhesionGroup(uint8_t surface) {
    // LCS 0x3B5690 and VCS 0x4B8DD0.
    constexpr uint8_t group[]={2,2,3,3,1,2,1,1,1,1,1,1,1,1,1,1,1,0,4,5,2,2,2,0,1,3,3,1,1,0,3,1,1,4,2};
    return surface<sizeof(group)?group[surface]:2;
}

struct BodyFriction {
    Point impulse{};
    Point sparkVelocity{};
    float tangentialSpeed=0;
    unsigned sparkCount=0;
};

inline float roadBodyAdhesiveLimit(const std::array<float,36>& coefficients,
    uint8_t surfaceA,uint8_t surfaceB,float upZ,bool wrecked,float normalImpulse,
    bool smallRemoteCar=false) {
    const float coefficient=coefficients[adhesionGroup(surfaceB)*6+adhesionGroup(surfaceA)];
    if(!std::isfinite(coefficient)||coefficient<0||!std::isfinite(upZ)||
        !std::isfinite(normalImpulse)||normalImpulse<0)return 0;
    // Static road-body collision branch: VCS 0x351B08..0x351B7C.
    if(smallRemoteCar)return coefficient*.2f;
    if(wrecked)return coefficient*3;
    if(upZ>.3f)return 0;
    return coefficient*std::min(5.0f,.03f*(normalImpulse/50.0f)+1);
}

inline BodyFriction staticBodyFriction(const Body& body,Point normal,float nativeAdhesiveLimit,
    float seconds,uint8_t surfaceA,uint8_t surfaceB) {
    BodyFriction result;
    if(!std::isfinite(body.inverseMass)||body.inverseMass<=0||
        !std::isfinite(nativeAdhesiveLimit)||nativeAdhesiveLimit<0||
        !std::isfinite(seconds)||seconds<=0)return result;
    normal=unit(normal);
    if(dot(normal,normal)<.5f)return result;
    const auto velocity=body.pointVelocity();
    const auto tangent=subtract(velocity,scale(normal,dot(velocity,normal)));
    const float speed=std::sqrt(dot(tangent,tangent));
    if(!std::isfinite(speed)||speed<=0)return result;
    // Static ApplyFriction: reLCS Physical.cpp; VCS SLUS 0x34E770.
    constexpr float nativeRate=50.0f;
    const float nativeStep=seconds*nativeRate;
    const float limit=nativeAdhesiveLimit*nativeStep*1.5f*nativeRate;
    const float impulse=std::min(speed/body.inverseMass,limit);
    result.impulse=scale(tangent,-impulse/speed);
    result.tangentialSpeed=speed;
    if(speed>.1f*nativeRate&&surfaceB!=2&&surfaceB!=4&&adhesionGroup(surfaceA)==1) {
        result.sparkVelocity=scale(tangent,.25f);
        result.sparkCount=4;
    }
    return result;
}

struct DynamicBodyFriction {
    Point firstImpulse{},secondImpulse{};
    bool contacted=false;
};

inline DynamicBodyFriction dynamicBodyFriction(const Body& first,const Body& second,
    Point normal,float nativeAdhesiveLimit,float seconds) {
    DynamicBodyFriction result;
    if(!(first.inverseMass>0&&second.inverseMass>0&&nativeAdhesiveLimit>=0&&seconds>0)||
        !std::isfinite(nativeAdhesiveLimit)||!std::isfinite(seconds))return result;
    normal=unit(normal);
    if(dot(normal,normal)<.5f)return result;
    const auto speedA=first.pointVelocity(),speedB=second.pointVelocity();
    const auto tangentA=subtract(speedA,scale(normal,dot(speedA,normal)));
    const auto tangentB=subtract(speedB,scale(normal,dot(speedB,normal)));
    const float magnitudeA=std::sqrt(dot(tangentA,tangentA)),magnitudeB=std::sqrt(dot(tangentB,tangentB));
    if(!(magnitudeA>0)||!std::isfinite(magnitudeA)||!std::isfinite(magnitudeB))return result;
    const auto direction=scale(tangentA,1/magnitudeA);
    const auto leverA=cross(first.useOriginArm?first.originArm:first.arm,direction);
    const auto leverB=cross(second.useOriginArm?second.originArm:second.arm,direction);
    const float massA=1/(first.inverseMass+dot(leverA,leverA)*first.inverseTurnMass);
    const float massB=1/(second.inverseMass+dot(leverB,leverB)*second.inverseTurnMass);
    const float mean=(massB*magnitudeB+massA*magnitudeA)/(massB+massA);
    if(!(magnitudeA>mean))return result;
    // Native CPhysical::ApplyFriction(CPhysical*,float,CColPoint&): no 1.5 multiplier.
    const float limit=nativeAdhesiveLimit*(seconds*50.0f)*50.0f;
    result.firstImpulse=scale(direction,std::max(-limit,(mean-magnitudeA)*massA));
    result.secondImpulse=scale(direction,std::min(limit,(mean-magnitudeB)*massB));
    result.contacted=true;
    return result;
}

inline float wetGrip(uint8_t surface,float wetRoads) {
    // The wet-road switch tables in LCS 0x3B5720 and VCS 0x4B8E60.
    constexpr int8_t tenths[]={-2,-2,-3,0,-2,-2,-3,-3,-2,-3,-3,-3,-3,-3,-3,-3,-3,-3,5,0,
        -2,-2,-2,-3,-3,-2,-3,-3,-3,-3,-2,-2,-3,5,-2};
    return 1+(surface<sizeof(tenths)?tenths[surface]*.1f*wetRoads:0);
}

inline float christmasRoadGrip(uint8_t surface,bool christmas) {
    // Native surface 1 is tarmac. Keep sidewalks and every other material unchanged.
    return christmas&&surface==1?0.92f:1.0f;
}
}
