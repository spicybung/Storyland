#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// Transient presentation state; it is deliberately not part of a save game.
struct StorylandBoatScreenSpray {
    struct PreviousBoat {
        float x=0.0f,y=0.0f,z=0.0f;
        std::size_t model=0;
        std::int32_t scriptHandle=-1;
        std::uint32_t coopIdentity=0;
        bool valid=false;
    };
    float remaining=0.0f;
    float strength=0.0f;
    float cooldown=0.0f;
    std::vector<PreviousBoat> previousBoats;

    void reset() { remaining=strength=cooldown=0.0f;previousBoats.clear(); }
    float activeStrength() const { return remaining>0.0f?strength:0.0f; }
};

// The player's state, not the camera's position, controls boat spray.
inline bool storylandBoatSprayPlayerAtSurface(bool inWater,bool underwater) {
    return inWater&&!underwater;
}

// Compare the actual swept boat path, not the vehicle's scalar speed: a
// parked, anchored or teleported boat must not spray a swimmer. WaterQuery
// returns whether the boat is actually at a water surface.
template<class Point,class Actors,class Vehicles,class WaterQuery>
inline void storylandAdvanceBoatScreenSpray(StorylandBoatScreenSpray& state,
    bool enabled,bool playerInWater,const Point& player,float seconds,
    const Actors& previous,const Actors& current,const Vehicles& vehicles,
    WaterQuery waterQuery) {
    if(!enabled||!playerInWater) {state.reset();return;}
    if(!std::isfinite(seconds)||seconds<=0.0f||seconds>0.1f||
       !std::isfinite(player.x)||!std::isfinite(player.y)||!std::isfinite(player.z))return;
    state.remaining=std::max(0.0f,state.remaining-seconds);
    state.cooldown=std::max(0.0f,state.cooldown-seconds);
    if(state.remaining<=0.0f)state.strength=0.0f;
    const std::size_t count=std::min({previous.size(),current.size(),vehicles.size()});
    state.previousBoats.resize(count);
    float best=0.0f;
    for(std::size_t i=0;i<count;++i) {
        const auto& before=previous[i];const auto& after=current[i];const auto& vehicle=vehicles[i];
        const auto prior=state.previousBoats[i];
        auto& recorded=state.previousBoats[i];
        recorded={after.position.x,after.position.y,after.position.z,vehicle.model,
            vehicle.scriptHandle,vehicle.coopIdentity,
            after.water&&std::isfinite(after.position.x)&&std::isfinite(after.position.y)&&
                std::isfinite(after.position.z)};
        if(state.cooldown>0.0f)continue;
        if(!before.water||!after.water||!vehicle.visible||!vehicle.clumpVisible||
           !vehicle.renderAlpha||vehicle.craneCarried)continue;
        // Replicated and scripted boats can move before the traffic update
        // begins. Compare with their prior tick when the slot identity is the
        // same, so those genuine world movements are not silently missed.
        const bool same=prior.valid&&prior.model==vehicle.model&&
            prior.scriptHandle==vehicle.scriptHandle&&prior.coopIdentity==vehicle.coopIdentity;
        const float previousX=same?prior.x:before.position.x;
        const float previousY=same?prior.y:before.position.y;
        const float previousZ=same?prior.z:before.position.z;
        const float dx=after.position.x-previousX;
        const float dy=after.position.y-previousY;
        const float dz=after.position.z-previousZ;
        if(!std::isfinite(dx)||!std::isfinite(dy)||!std::isfinite(dz)||
           !std::isfinite(after.position.x)||!std::isfinite(after.position.y)||
           !std::isfinite(after.position.z)||!std::isfinite(vehicle.halfWidth)||
           !std::isfinite(vehicle.bodyHeight))continue;
        const float travelSquared=dx*dx+dy*dy;
        const float travel=std::sqrt(travelSquared);
        const float speed=travel/seconds;
        if(!std::isfinite(speed)||speed<3.0f||speed>80.0f||travelSquared<1.0e-8f)continue;
        float surface=0.0f;
        if(!waterQuery(after.position.x,after.position.y,surface)||!std::isfinite(surface)||
           std::fabs(after.position.z-surface)>std::max(3.0f,2.0f*vehicle.bodyHeight))continue;

        const float px=player.x-previousX,py=player.y-previousY;
        const float along=(px*dx+py*dy)/travelSquared;
        // Crossing closest approach ensures an approaching boat or one merely
        // moving nearby does not repeatedly spray the camera.
        if(along<=0.0f||along>1.0f)continue;
        const float closestX=previousX+dx*along-player.x;
        const float closestY=previousY+dy*along-player.y;
        const float radius=5.0f+std::clamp(vehicle.halfWidth,0.0f,3.0f);
        // The boat's proximity is measured across the water surface. The
        // caller separately checks Victor's actual underwater state.
        const float distanceSquared=closestX*closestX+closestY*closestY;
        if(!std::isfinite(distanceSquared)||distanceSquared>=radius*radius)continue;
        const float proximity=1.0f-std::sqrt(std::max(0.0f,distanceSquared))/radius;
        const float speedFactor=std::clamp((speed-3.0f)/15.0f,0.0f,1.0f);
        best=std::max(best,0.25f+0.30f*proximity+0.25f*speedFactor);
    }
    if(best>0.0f) {
        state.strength=best;
        state.remaining=0.25f;
        state.cooldown=0.35f;
    }
}
