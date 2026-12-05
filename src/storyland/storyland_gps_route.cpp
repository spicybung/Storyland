#include "src/re/shared/control/GpsRoute.h"
#include "src/storyland/storyland_vehicle_route.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <utility>

namespace {
struct GpsEdge {
    uint32_t from=0, to=0;
    float length=0, playerFraction=0, playerDistance=0;
    StorylandNativePoint playerProjection{};
};
bool finitePoint(const StorylandNativePoint& point) {
    return std::isfinite(point.x)&&std::isfinite(point.y)&&std::isfinite(point.z);
}
StorylandNativePoint projectPoint(const StorylandNativePoint& a,const StorylandNativePoint& b,
    const StorylandNativePoint& p,bool useHeight,float& fraction) {
    const float dx=b.x-a.x,dy=b.y-a.y,dz=b.z-a.z;
    const float heightWeight=useHeight?4.0f:0.0f;
    const float denominator=dx*dx+dy*dy+heightWeight*dz*dz;
    fraction=denominator>0.000001f?std::clamp(((p.x-a.x)*dx+(p.y-a.y)*dy+
        heightWeight*(p.z-a.z)*dz)/denominator,0.0f,1.0f):0.0f;
    return {a.x+dx*fraction,a.y+dy*fraction,a.z+dz*fraction};
}
float horizontalDistance(const StorylandNativePoint& a,const StorylandNativePoint& b) {
    return std::hypot(a.x-b.x,a.y-b.y);
}
void appendDistinct(std::vector<StorylandNativePoint>& points,const StorylandNativePoint& point) {
    if(!points.empty() && horizontalDistance(points.back(),point)<0.001f &&
        std::fabs(points.back().z-point.z)<0.001f)return;
    points.push_back(point);
}
}

void StorylandGpsRoute::clear() {
    points_.clear();status_.clear();planned_=false;lastPaths_=nullptr;lastNodes_=nullptr;lastNodeCount_=0;
}

void StorylandGpsRoute::update(const StorylandNativePaths& paths,const StorylandNativePoint& player,
    const StorylandPauseMapWaypoint& waypoint,bool enabled,const std::vector<StorylandRoadChange>* changes) {
    if(!enabled||!waypoint.active) {clear();return;}
    if(!finitePoint(player)||!std::isfinite(waypoint.x)||!std::isfinite(waypoint.y)) {
        clear();status_="No drivable road route";return;
    }
    const uint64_t revision=storylandVehicleRoadRevision(changes);
    if(planned_ && lastPaths_==&paths && lastNodes_==paths.nodes.data() &&
        lastNodeCount_==paths.nodes.size() && lastRoadRevision_==revision &&
        waypoint.x==lastWaypointX_ && waypoint.y==lastWaypointY_ &&
        horizontalDistance(lastPlayer_,player)<10.0f && std::fabs(lastPlayer_.z-player.z)<5.0f)return;
    planned_=true;lastPaths_=&paths;lastNodes_=paths.nodes.data();lastNodeCount_=paths.nodes.size();
    lastRoadRevision_=revision;lastPlayer_=player;lastWaypointX_=waypoint.x;lastWaypointY_=waypoint.y;
    points_.clear();status_="No drivable road route";
    if(paths.nodes.empty()||paths.nodes.size()>UINT32_MAX)return;

    std::vector<uint16_t> flags;
    if(changes&&!changes->empty())flags=storylandNativeRoadNodeFlags(paths,*changes);
    const auto* roadFlags=flags.empty()?nullptr:&flags;
    const StorylandNativePoint destination{waypoint.x,waypoint.y,0.0f};
    std::vector<GpsEdge> edges;
    float closestStart=std::numeric_limits<float>::infinity();
    float closestDestination=std::numeric_limits<float>::infinity();
    for(uint32_t from=0;from<paths.nodes.size();++from) {
        const auto& node=paths.nodes[from];
        if(!finitePoint(node.position))continue;
        for(const auto& link:node.links) {
            if(!storylandVehicleRouteEdgeAllowed(paths,from,link.target,nullptr,false,roadFlags))continue;
            const auto& end=paths.nodes[link.target].position;
            if(!finitePoint(end))continue;
            const float length=std::hypot(std::hypot(end.x-node.position.x,end.y-node.position.y),end.z-node.position.z);
            if(!std::isfinite(length)||length<0.001f)continue;
            GpsEdge edge;edge.from=from;edge.to=link.target;edge.length=length;
            edge.playerProjection=projectPoint(node.position,end,player,true,edge.playerFraction);
            edge.playerDistance=std::hypot(horizontalDistance(edge.playerProjection,player),
                2.0f*(edge.playerProjection.z-player.z));
            float fraction=0;
            const auto target=projectPoint(node.position,end,destination,false,fraction);
            closestDestination=std::min(closestDestination,horizontalDistance(target,destination));
            closestStart=std::min(closestStart,edge.playerDistance);
            edges.push_back(edge);
        }
    }
    if(edges.empty()||edges.size()>UINT32_MAX||!std::isfinite(closestStart))return;
    // Nearby roads can overlap in map space without sharing a junction. Snap
    // to one native road segment, plus its reverse direction if present;
    // do not jump between disconnected roads merely because they cross.
    uint32_t startEdge=0;
    for(uint32_t index=1;index<edges.size();++index)
        if(edges[index].playerDistance<edges[startEdge].playerDistance)startEdge=index;
    const auto isStartSegment=[&](const GpsEdge& edge) {
        const auto& first=edges[startEdge];
        return edge.playerDistance<=closestStart+0.25f &&
            ((edge.from==first.from&&edge.to==first.to) ||
             (edge.from==first.to&&edge.to==first.from));
    };

    const float infinity=std::numeric_limits<float>::infinity();
    const size_t count=paths.nodes.size();
    std::vector<float> distance(count,infinity);
    std::vector<uint32_t> previous(count,UINT32_MAX),rootEdge(count,UINT32_MAX);
    std::vector<std::vector<uint32_t>> outgoing(count);
    using Item=std::pair<float,uint32_t>;
    std::priority_queue<Item,std::vector<Item>,std::greater<Item>> queue;
    for(uint32_t index=0;index<edges.size();++index) {
        const auto& edge=edges[index];outgoing[edge.from].push_back(index);
        if(!isStartSegment(edge))continue;
        const float cost=(1.0f-edge.playerFraction)*edge.length;
        if(cost<distance[edge.to]) {
            distance[edge.to]=cost;rootEdge[edge.to]=index;queue.push({cost,edge.to});
        }
        if(edge.playerFraction<=0.0001f && distance[edge.from]>0.0f) {
            distance[edge.from]=0.0f;rootEdge[edge.from]=index;queue.push({0.0f,edge.from});
        }
    }
    while(!queue.empty()) {
        const auto item=queue.top();queue.pop();
        if(item.first>distance[item.second])continue;
        for(uint32_t edgeIndex:outgoing[item.second]) {
            const auto& edge=edges[edgeIndex];
            const float candidate=item.first+edge.length;
            if(candidate>=distance[edge.to])continue;
            distance[edge.to]=candidate;previous[edge.to]=item.second;
            rootEdge[edge.to]=rootEdge[item.second];queue.push({candidate,edge.to});
        }
    }
    float bestSeparation=infinity,bestCost=infinity;
    uint32_t bestEdge=UINT32_MAX,bestRoot=UINT32_MAX,bestNode=UINT32_MAX;
    StorylandNativePoint bestPoint{};
    bool direct=false;
    for(uint32_t index=0;index<edges.size();++index) {
        const auto& edge=edges[index];float fraction=0;
        const auto endpoint=projectPoint(paths.nodes[edge.from].position,paths.nodes[edge.to].position,
            destination,false,fraction);
        const auto consider=[&](const StorylandNativePoint& candidatePoint,float cost,
            uint32_t root,uint32_t node,bool sameEdge) {
            if(!std::isfinite(cost)||root==UINT32_MAX)return;
            const float separation=horizontalDistance(candidatePoint,destination);
            if(separation<bestSeparation-0.001f ||
                (std::fabs(separation-bestSeparation)<=0.001f&&cost<bestCost)) {
                bestSeparation=separation;bestCost=cost;bestEdge=index;bestRoot=root;
                bestNode=node;bestPoint=candidatePoint;direct=sameEdge;
            }
        };
        if(isStartSegment(edge)) {
            const float reachableFraction=std::max(fraction,edge.playerFraction);
            const auto& first=paths.nodes[edge.from].position;
            const auto& last=paths.nodes[edge.to].position;
            const StorylandNativePoint reachable{first.x+(last.x-first.x)*reachableFraction,
                first.y+(last.y-first.y)*reachableFraction,first.z+(last.z-first.z)*reachableFraction};
            consider(reachable,(reachableFraction-edge.playerFraction)*edge.length,index,UINT32_MAX,true);
        }
        if(std::isfinite(distance[edge.from]))
            consider(endpoint,distance[edge.from]+fraction*edge.length,rootEdge[edge.from],edge.from,false);
    }
    if(bestEdge==UINT32_MAX||bestRoot==UINT32_MAX)return;
    appendDistinct(points_,edges[bestRoot].playerProjection);
    if(!direct) {
        std::vector<uint32_t> reverse;
        for(uint32_t node=bestNode;node!=UINT32_MAX;node=previous[node]) {
            reverse.push_back(node);
            if(reverse.size()>count) {points_.clear();return;}
        }
        for(auto it=reverse.rbegin();it!=reverse.rend();++it)appendDistinct(points_,paths.nodes[*it].position);
    }
    appendDistinct(points_,bestPoint);
    if(points_.size()<2) {
        points_.clear();
        status_=bestSeparation<=1.0f?"At destination":"No drivable road route";
        return;
    }
    if(bestSeparation>closestDestination+0.25f)status_="Route to closest reachable road";
    else if(bestSeparation>1.0f)status_="Route to nearest road";
    else status_="Route ready";
}
