#pragma once

#include "src/storyland/storyland_native_body.h"
#include "src/storyland/storyland_vehicle_contact.h"

// Called from the scripted-object substep after the candidate transform has
// been computed. The collision normal returned by the native query points
// away from the other object, toward the moving object.
inline bool storylandResolveScriptDynamicPair(StorylandMissionEnvironment& world,
    StorylandMissionEnvironment::Object& moving,const std::array<float,16>& candidate) {
    if(!world.objectWorld||!moving.dynamic||!moving.collisionEnabled||moving.model<0)return false;
    const auto& models=world.objectWorld->collisionModels;
    const auto movingModel=models.find(uint32_t(moving.model));
    if(movingModel==models.end())return false;
    StorylandNativeBody firstBody;
    firstBody.collision=&movingModel->second;
    firstBody.collisionTransform=candidate;
    firstBody.collisionTransform[12]=firstBody.collisionTransform[13]=firstBody.collisionTransform[14]=0;
    using namespace StorylandVehicleContact;
    const Point firstPosition{candidate[12],candidate[13],candidate[14]};
    const auto inverse=[](float value,bool disabled) {
        return !disabled&&std::isfinite(value)&&value>1e-6f?1.0f/value:0.0f;
    };
    const auto radius=[](const StorylandNativeCollisionModel& model) {
        return std::hypot(std::max(std::fabs(model.minimum.x),std::fabs(model.maximum.x)),
            std::max(std::fabs(model.minimum.y),std::fabs(model.maximum.y)),
            std::max(std::fabs(model.minimum.z),std::fabs(model.maximum.z)));
    };
    const float movingRadius=radius(movingModel->second);
    for(auto& target:world.objects) {
        if(target.handle==moving.handle||!target.dynamic||!target.collisionEnabled||
            target.positionFrozen||target.damage.disableMoveForce||
            target.model<0||target.area!=moving.area||target.attachedCharacter>=0||
            target.attachedVehicle>=0)continue;
        const auto targetModel=models.find(uint32_t(target.model));
        if(targetModel==models.end())continue;
        const float reach=movingRadius+radius(targetModel->second);
        const Point separation{subtract(firstPosition,{target.x,target.y,target.z})};
        if(std::isfinite(reach)&&dot(separation,separation)>reach*reach)continue;
        const auto targetFrame=storylandScriptObjectMatrix(target.x,target.y,target.z,
            target.rotationX,target.rotationY,target.heading);
        StorylandNativeBody secondBody;
        secondBody.collision=&targetModel->second;
        secondBody.collisionTransform=targetFrame;
        secondBody.collisionTransform[12]=secondBody.collisionTransform[13]=secondBody.collisionTransform[14]=0;
        const Point secondPosition{target.x,target.y,target.z};
        StorylandNativeContact contact;
        if(!storylandNativeVehicleBodiesOverlap(firstPosition,firstBody,secondPosition,secondBody,&contact))continue;
        if(moving.recordsCollisions)moving.collided=true;
        if(target.recordsCollisions)target.collided=true;
        // Do not manufacture a force when an unavailable or degenerate
        // primitive cannot supply a meaningful native contact normal.
        if(!contact.valid)return true;
        const Point normal=unit(contact.normal);
        if(dot(normal,normal)<.5f)return true;
        Body first,second;
        first.velocity={moving.velocity[0],moving.velocity[1],moving.velocity[2]};
        first.angularVelocity={moving.rotationVelocity[0],moving.rotationVelocity[1],moving.rotationVelocity[2]};
        first.arm=subtract(contact.point,firstPosition);
        first.inverseMass=inverse(moving.damage.mass,moving.positionFrozen||moving.damage.disableMoveForce);
        first.inverseTurnMass=inverse(moving.damage.turnMass,moving.positionFrozen||moving.damage.disableTurnForce);
        first.elasticity=std::clamp(moving.damage.elasticity,0.0f,1.0f);
        second.velocity={target.velocity[0],target.velocity[1],target.velocity[2]};
        second.angularVelocity={target.rotationVelocity[0],target.rotationVelocity[1],target.rotationVelocity[2]};
        second.arm=subtract(contact.point,secondPosition);
        second.inverseMass=inverse(target.damage.mass,target.positionFrozen||target.damage.disableMoveForce);
        second.inverseTurnMass=inverse(target.damage.turnMass,target.positionFrozen||target.damage.disableTurnForce);
        second.elasticity=std::clamp(target.damage.elasticity,0.0f,1.0f);
        const Impact response=impact(first,second,normal);
        if(response.impulse>0&&std::isfinite(response.impulse)) {
            const Point impulse=scale(normal,response.impulse);
            first.velocity=add(first.velocity,scale(impulse,first.inverseMass));
            first.angularVelocity=add(first.angularVelocity,scale(cross(first.arm,impulse),first.inverseTurnMass));
            second.velocity=subtract(second.velocity,scale(impulse,second.inverseMass));
            second.angularVelocity=subtract(second.angularVelocity,scale(cross(second.arm,impulse),second.inverseTurnMass));
            moving.velocity={first.velocity.x,first.velocity.y,first.velocity.z};
            moving.rotationVelocity={first.angularVelocity.x,first.angularVelocity.y,first.angularVelocity.z};
            target.velocity={second.velocity.x,second.velocity.y,second.velocity.z};
            target.rotationVelocity={second.angularVelocity.x,second.angularVelocity.y,second.angularVelocity.z};
            return true;
        }
        // Bodies already moving apart must be allowed to separate.
    }
    return false;
}
