#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

inline bool storylandWaterVisibleInArea(int32_t area) {
    return area == 0 || area == 1 || area == 2;
}

// The LCS protagonist cannot swim, including when Extended + SA is enabled.
inline bool storylandPlayerSwimmingAllowed(bool vcs,bool playerCanSwim) {
    return vcs && playerCanSwim;
}

struct StorylandSwimmingParticleState {
    float previousX=0, previousY=0, previousZ=0;
    float strokeTime=0, rippleTime=0, wakeDistance=0,wakeTime=0;
    uint32_t strokeIndex=0,wakeIndex=0;
    std::array<std::array<float,3>,4> limbPositions{};
    uint8_t limbSampleMask=0,limbStateMask=0,limbUnderwaterMask=0;
    bool positioned=false;
};

struct StorylandCharacterWaterState {
    bool active=false, drowning=false;
    float air=30.0f, time=0, verticalSpeed=0;
    float surfaceAnimationTime=0;
    int32_t surfaceAnimationId=-1;
    bool diving=false, underwater=false, diveStroke=false;
    float diveTime=0, divePitch=0, diveAnimationTime=0;
    StorylandSwimmingParticleState particles;
};

struct StorylandWaterCharacterResult {
    float height=0, damage=0;
    bool entered=false;
};

struct StorylandCharacterWaterBody {
    float originOffset=0,minimumZ=0,maximumZ=0;
    std::array<float,9> surfaces{};
    bool valid=false;

    float immersion(float feet) const {
        if(!valid||!std::isfinite(feet)||!std::isfinite(originOffset)||
            !std::isfinite(minimumZ)||!std::isfinite(maximumZ)||!(maximumZ>minimumZ))return 0;
        float depth=0;
        for(float surface:surfaces) {
            if(!std::isfinite(surface))return 0;
            depth+=std::clamp(surface-feet-originOffset,minimumZ,maximumZ)-minimumZ;
        }
        return depth/(9.0f*(maximumZ-minimumZ));
    }
};

struct StorylandDiveStrokeInterval {
    float begin=0,end=0;
    bool active=false;
};

inline StorylandDiveStrokeInterval storylandAdvanceDiveStrokeClock(
    StorylandCharacterWaterState& state,float previousDiveTime,float currentDiveTime,
    float entryDuration,bool strokeRequested) {
    StorylandDiveStrokeInterval interval;
    if(!std::isfinite(previousDiveTime)||!std::isfinite(currentDiveTime)||
       !std::isfinite(entryDuration)||previousDiveTime<0||currentDiveTime<previousDiveTime||
       entryDuration<0) {
        state.diveStroke=false;
        return interval;
    }
    const bool stroke=strokeRequested&&currentDiveTime>=entryDuration;
    if(stroke&&!state.diveStroke)state.diveAnimationTime=0;
    state.diveStroke=stroke;
    if(!stroke)return interval;
    if(!std::isfinite(state.diveAnimationTime)||state.diveAnimationTime<0)
        state.diveAnimationTime=0;
    interval.begin=state.diveAnimationTime;
    const float activeSeconds=std::max(0.0f,currentDiveTime-std::max(previousDiveTime,entryDuration));
    state.diveAnimationTime+=activeSeconds;
    interval.end=state.diveAnimationTime;
    interval.active=true;
    return interval;
}

inline bool storylandWaterIsDeep(float feet, float surface, bool hasFloor, float floor) {
    return std::isfinite(feet)&&std::isfinite(surface)&&feet<=surface-0.65f&&
        (!hasFloor||floor<surface-0.7f);
}

inline StorylandWaterCharacterResult storylandStepWaterCharacter(
    StorylandCharacterWaterState& state, float feet, float surface, bool deep,
    bool canSwim, bool sprinting, bool pedestrian, float seconds,
    bool nativeVcs=false, float horizontalSpeed=0, int pedestrianType=0,
    bool canDrown=true, bool infiniteSwim=false, bool unlimitedStamina=false,
    const StorylandCharacterWaterBody* nativeBody=nullptr, bool alive=true) {
    StorylandWaterCharacterResult result{feet,0,false};
    if(!std::isfinite(seconds)||seconds<=0||!std::isfinite(feet))return result;
    const float duration=std::min(seconds,0.1f);
    if(!std::isfinite(state.air))state.air=30.0f;
    if(!std::isfinite(state.verticalSpeed))state.verticalSpeed=0;
    if(!deep||!std::isfinite(surface)) {
        if(nativeVcs) {
            state.active=false;state.drowning=false;state.verticalSpeed=0;
            state.surfaceAnimationTime=0;state.surfaceAnimationId=-1;
            state.diving=false;state.underwater=false;state.diveStroke=false;
            state.diveTime=0;state.divePitch=0;state.diveAnimationTime=0;
            state.particles={};
            state.air=std::min(30.0f,state.air+duration*50.0f*.002f*30.0f);
        } else state={};
        return result;
    }
    if(!state.active) {
        if(!nativeVcs) {state={};state.air=pedestrian?5.0f:30.0f;}
        state.active=true;state.time=0;
        state.surfaceAnimationTime=0;state.surfaceAnimationId=-1;
        result.entered=true;
    }
    const int steps=std::max(1,int(std::ceil(duration*60.0f)));
    const float dt=duration/float(steps);
    for(int index=0;index<steps;++index) {
        state.time+=dt;
        if(unlimitedStamina&&!pedestrian&&canSwim) {
            // Swimming fatigue and underwater air share the water meter.
            state.air=30.0f;
            state.drowning=false;
        } else if(nativeVcs) {
            if(!(infiniteSwim&&!pedestrian)) {
                const float nativeSpeed=std::isfinite(horizontalSpeed)?std::fabs(horizontalSpeed)/50.0f:0;
                state.air-=dt*50.0f*(nativeSpeed*.005f+.00005f)*30.0f*
                    (pedestrianType==6?3.0f:1.0f);
                if(state.air<=0)state.air=canDrown?0.0f:.03f;
                state.drowning=canDrown&&state.air<=0;
            }
        } else {
            state.air=std::max(0.0f,state.air-dt*(sprinting&&!pedestrian?2.0f:1.0f));
            state.drowning=(!canSwim&&!pedestrian)||state.air<=0;
        }
        if(!canDrown)state.drowning=false;
        if(nativeVcs&&nativeBody&&nativeBody->valid&&!state.diving) {
            const float nativeStep=dt*50.0f;
            const float gravity=.008f*nativeStep;
            const float coefficient=!alive?1.8f:state.drowning&&state.air<=0?1.0f:2.0f;
            const float buoyancy=gravity*coefficient*nativeBody->immersion(result.height);
            float velocity=state.verticalSpeed/50.0f-gravity;
            float impulse=buoyancy;
            if(velocity>4.0f*impulse)impulse=std::max(0.0f,impulse-velocity);
            velocity+=impulse;
            if(impulse>gravity||surface>result.height+nativeBody->originOffset+.6f)
                velocity*=std::pow(.9f,nativeStep);
            if(impulse>gravity*.25f) {
                if(velocity<-.1f)velocity=-.01f;
                else if(velocity<-.04f)velocity=-.02f;
            }
            state.verticalSpeed=velocity*50.0f;
        } else {
            if(nativeVcs&&result.entered&&index==0) {
                if(state.verticalSpeed<-5.0f)state.verticalSpeed=-.5f;
                else if(state.verticalSpeed<-2.0f)state.verticalSpeed=-1.0f;
            }
            const float target=surface-(state.drowning?2.0f:1.0f);
            state.verticalSpeed+=(target-result.height)*8.0f*dt;
            state.verticalSpeed*=std::exp(-4.0f*dt);
            state.verticalSpeed=std::clamp(state.verticalSpeed,-2.5f,2.0f);
        }
        result.height+=state.verticalSpeed*dt;
        if(state.drowning&&canDrown&&alive)
            result.damage+=dt*(nativeVcs?150.0f:pedestrian?25.0f:20.0f);
    }
    return result;
}

struct StorylandVehicleWaterState {
    float immersion=0;
    bool engineFlooded=false;
    bool buoyant=false; // Derived contact state; recomputed by the live water solver.
};

inline bool storylandStepWaterVehicle(StorylandVehicleWaterState& state,
    float& height, float& verticalSpeed, float& speed, float& lateralSpeed,
    float bodyHeight, float surface, bool hasWater, bool boat, bool destroyed,
    float gravity, float seconds, bool geometricBuoyancy=true,float integratedVerticalDistance=0) {
    if(!std::isfinite(seconds)||seconds<=0)return false;
    state.immersion=hasWater&&std::isfinite(surface)?
        std::clamp((surface-height)/std::max(0.3f,bodyHeight),0.0f,1.0f):0.0f;
    if(geometricBuoyancy)
        state.buoyant=boat&&hasWater&&std::isfinite(surface)&&height<=surface+.05f;
    if(!hasWater||!std::isfinite(surface)||(!boat&&height>surface+.05f))return false;
    const float duration=std::min(seconds,0.1f);
    const int steps=std::max(1,int(std::ceil(duration*60.0f)));
    const float dt=duration/float(steps);
    for(int index=0;index<steps;++index) {
        const float immersion=boat?1.0f:std::clamp((surface-height)/std::max(.3f,bodyHeight),0.0f,1.0f);
        speed*=std::exp(-(boat?.3f:2.5f)*immersion*dt);
        lateralSpeed*=std::exp(-4.0f*immersion*dt);
        if(boat&&!destroyed) {
            verticalSpeed+=(surface-height)*10.0f*dt;
            verticalSpeed*=std::exp(-4.5f*dt);
        } else {
            verticalSpeed-=std::max(0.0f,gravity)*(1.0f-.75f*immersion)*dt;
            verticalSpeed*=std::exp(-2.0f*immersion*dt);
        }
        verticalSpeed=std::clamp(verticalSpeed,-3.0f,3.0f);
        height+=verticalSpeed*dt-integratedVerticalDistance/float(steps);
    }
    state.immersion=std::clamp((surface-height)/std::max(.3f,bodyHeight),0.0f,1.0f);
    if(!boat&&state.immersion>.6f)state.engineFlooded=true;
    return true;
}

struct StorylandWaterGrid {
    int columns = 0, rows = 0;
    float west = 0, east = 0, south = 0, north = 0;
    float x(int column) const { return column == columns ? east : west + (east - west) * (float(column) / columns); }
    float y(int row) const { return row == rows ? north : south + (north - south) * (float(row) / rows); }
};

struct StorylandWaterGridRange {
    int firstColumn=0,lastColumn=0,firstRow=0,lastRow=0;
};

// Join successive water rows with degenerate vertices. Each source row has an
// even vertex count, so the added pair preserves the strip winding of the next
// row while allowing each region to use a small number of bounded strips.
struct StorylandPspWaterStrip {
    bool started = false;
    size_t vertexCount = 0;
    float lastX = 0.0f, lastY = 0.0f;
    bool lastWaves = false;

    template<class Emit, class Restart>
    void append(const StorylandWaterGrid& grid, bool waves, const Emit& emit, const Restart& restart) {
        if (grid.columns <= 0 || grid.rows <= 0) return;
        for (int row = 0; row < grid.rows; ++row) {
            const size_t rowVertices = size_t(grid.columns + 1) * 2u;
            // Keep submissions within conservative graphics-device limits.
            if (started && vertexCount + rowVertices + 2u > 8192u) {
                restart();
                started = false;
                vertexCount = 0;
            }
            const float firstX = grid.x(0);
            const float firstY = grid.y(row);
            if (started) {
                emit(lastX, lastY, lastWaves);
                emit(firstX, firstY, waves);
                vertexCount += 2u;
            }
            for (int column = 0; column <= grid.columns; ++column) {
                const float x = grid.x(column);
                emit(x, grid.y(row), waves);
                emit(x, grid.y(row + 1), waves);
            }
            vertexCount += rowVertices;
            lastX = grid.x(grid.columns);
            lastY = grid.y(row + 1);
            lastWaves = waves;
            started = true;
        }
    }
};

// Clip the cell indices so the grid does not swim along with the camera.
inline StorylandWaterGridRange storylandVisibleWaterGrid(const StorylandWaterGrid& grid,
    float cameraX,float cameraY,float distance) {
    StorylandWaterGridRange range;
    if(grid.columns<=0||grid.rows<=0||!std::isfinite(cameraX)||!std::isfinite(cameraY)||
        !std::isfinite(distance)||distance<=0)return range;
    const float west=std::max(grid.west,cameraX-distance),east=std::min(grid.east,cameraX+distance);
    const float south=std::max(grid.south,cameraY-distance),north=std::min(grid.north,cameraY+distance);
    if(west>=east||south>=north)return range;
    const float columnScale=grid.columns/(grid.east-grid.west),rowScale=grid.rows/(grid.north-grid.south);
    range.firstColumn=std::clamp(int(std::floor((west-grid.west)*columnScale)),0,grid.columns);
    range.lastColumn=std::clamp(int(std::ceil((east-grid.west)*columnScale)),0,grid.columns);
    range.firstRow=std::clamp(int(std::floor((south-grid.south)*rowScale)),0,grid.rows);
    range.lastRow=std::clamp(int(std::ceil((north-grid.south)*rowScale)),0,grid.rows);
    return range;
}

inline StorylandWaterGrid storylandWaterGrid(float west, float east, float south, float north) {
    StorylandWaterGrid grid;
    if (!std::isfinite(west) || !std::isfinite(east) || !std::isfinite(south) || !std::isfinite(north) ||
        west >= east || south >= north || !std::isfinite(east - west) || !std::isfinite(north - south)) return grid;
    grid.west = west; grid.east = east; grid.south = south; grid.north = north;
    grid.columns = int(std::clamp(std::ceil((east - west) / 20.0f), 1.0f, 128.0f));
    grid.rows = int(std::clamp(std::ceil((north - south) / 20.0f), 1.0f, 128.0f));
    return grid;
}

template<class Visit>
void storylandForEachPspWaterGrid(float west,float east,float south,float north,
    float cameraX,float cameraY,float distance,bool waterVehicle,const Visit& visit) {
    auto tiles=storylandWaterGrid(west,east,south,north);
    if(!tiles.columns||!tiles.rows)return;
    tiles.columns=int(std::clamp(std::ceil((east-west)/32.0f),1.0f,128.0f));
    tiles.rows=int(std::clamp(std::ceil((north-south)/32.0f),1.0f,128.0f));
    const auto range=storylandVisibleWaterGrid(tiles,cameraX,cameraY,distance);
    const float detailDistance=waterVehicle?120.0f:70.0f;
    for(int row=range.firstRow;row<range.lastRow;++row)
        for(int column=range.firstColumn;column<range.lastColumn;++column) {
            StorylandWaterGrid tile;
            tile.west=west+float(column)*32.0f;
            tile.east=std::min(east,tile.west+32.0f);
            tile.south=south+float(row)*32.0f;
            tile.north=std::min(north,tile.south+32.0f);
            const float x=(tile.west+tile.east)*.5f-cameraX;
            const float y=(tile.south+tile.north)*.5f-cameraY;
            const bool detailed=x*x+y*y<detailDistance*detailDistance;
            tile.columns=tile.rows=detailed?16:1;
            visit(tile,detailed);
        }
}
