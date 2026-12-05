#pragma once

#include "src/leeds/leeds_native_world.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

// Change a traffic actor's next edge without moving or teleporting its body.
// Scripted destination routes manage their own edges, so the editor rejects
// changes until the script has released the route.
inline bool storylandSetLiveVehicleNextNode(StorylandNativeTrafficActor& actor,
    const StorylandNativePaths& paths,uint32_t requested) {
    if(actor.destinationRouteValid||actor.node>=paths.nodes.size()||
        requested>=paths.nodes.size()||requested==actor.node)return false;
    const auto& next=paths.nodes[requested];
    if(!next.vehicle||next.disabled||next.water!=actor.water)return false;
    const auto& links=paths.nodes[actor.node].links;
    const auto found=std::find_if(links.begin(),links.end(),[&](const auto& link) {
        return link.target==requested&&(!link.nativeLanes||actor.water||link.lanes>0);
    });
    if(found==links.end())return false;
    actor.nextNode=requested;
    actor.previousNode=UINT32_MAX;
    actor.destinationRoute.clear();
    actor.destinationRouteCursor=0;
    actor.destinationRouteFinished=false;
    const auto& from=paths.nodes[actor.node].position;
    const auto& to=next.position;
    const float dx=to.x-from.x,dy=to.y-from.y,dz=to.z-from.z;
    const float length=std::sqrt(dx*dx+dy*dy+dz*dz);
    const float lengthSquared=length*length;
    actor.distance=lengthSquared>0.0001f?std::clamp(
        ((actor.position.x-from.x)*dx+(actor.position.y-from.y)*dy+
         (actor.position.z-from.z)*dz)/lengthSquared,0.0f,1.0f)*length:0.0f;
    return true;
}
