#pragma once

#include "src/storyland/storyland_native_body.h"
#include "src/storyland/storyland_play_test_runtime.h"
#include "src/storyland/storyland_script_object.h"
#include <algorithm>
#include <cmath>
#include <limits>

inline bool storylandPlayerKnockHalloweenPumpkin(StorylandPlayTestRuntime& runtime,
    const StorylandNativeWorld& world,const StorylandNativePoint& from,
    const StorylandNativePoint& destination,float seconds) {
    auto* environment=runtime.missionEnvironment;
    if(!runtime.cheats.halloween||!environment||world.scriptEnvironment!=environment||
        !environment->playerCollisionEnabled||!environment->modelIdByName||
        !environment->nativeObjectProperties||!std::isfinite(seconds)||seconds<=0)return false;
    const float velocityX=(destination.x-from.x)/seconds;
    const float velocityY=(destination.y-from.y)/seconds;
    const float speed=std::hypot(velocityX,velocityY);
    if(!std::isfinite(speed)||speed<1.0f)return false;
    auto probeBody=storylandNativeCharacterBody();
    probeBody.reportBoxContact=true;
    const auto probe=storylandMoveNativeBody(world,from,destination,probeBody);
    const auto& contact=probe.contact;
    if(!probe.blocked||!contact.valid||contact.nativeInstance>=world.instances.size())return false;
    const int32_t model=int32_t(world.instances[contact.nativeInstance].modelId);
    if(!storylandHalloweenPumpkinModel(environment->modelIdByName,model))return false;
    const float closing=-(velocityX*contact.normal.x+velocityY*contact.normal.y);
    if(!std::isfinite(closing)||closing<1.0f)return false;
    StorylandMissionEnvironment::Object::DamageState properties;
    if(!environment->nativeObjectProperties(model,properties)||!properties.propertiesLoaded||
        !std::isfinite(properties.uprootLimit)||properties.uprootLimit<0||
        !std::isfinite(properties.mass)||properties.mass<=0||
        !std::isfinite(properties.turnMass)||properties.turnMass<=0)return false;
    // The displayed pumpkin is a light prop, even though its original hydrant
    // collision model has a vehicle-strength uproot threshold.
    const float uprootImpulse=std::nextafter(properties.uprootLimit,std::numeric_limits<float>::infinity());
    auto* object=storylandUprootNativeObject(*environment,world,contact.nativeInstance,
        uprootImpulse,-1,true);
    if(!object)return false;
    const float mass=std::isfinite(runtime.playerMass)?std::clamp(runtime.playerMass,1.0f,200.0f):70.0f;
    const float impulse=mass*std::min(closing,5.0f)*.5f;
    const float impulseX=-contact.normal.x*impulse;
    const float impulseY=-contact.normal.y*impulse;
    object->velocity[0]=impulseX/object->damage.mass;
    object->velocity[1]=impulseY/object->damage.mass;
    if(!object->damage.disableTurnForce) {
        const float height=std::clamp(contact.point.z-object->z,.15f,1.0f);
        object->rotationVelocity[0]=-height*impulseY/object->damage.turnMass;
        object->rotationVelocity[1]=height*impulseX/object->damage.turnMass;
    }
    return true;
}
