#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <tuple>
#include <utility>
#include <vector>

struct StorylandNativeWater {
    float west=0, east=0, south=0, north=0, height=0;
};

// Leeds stores water coverage as x-major 128 x 128, 32-unit cells. The
// rectangle table describes water levels, not the shape of the rendered sea.
struct StorylandNativeWaterGrid {
    static constexpr size_t Side=128;
    static constexpr size_t CellCount=Side*Side;
    static constexpr float CellSize=32.0f;

    std::array<uint8_t,CellCount> cells{};
    std::array<float,48> heights{};
    uint32_t heightCount=0;
    float originX=0.0f,originY=0.0f;
    bool valid=false;
    bool vcs=false;

    bool heightAt(float x,float y,float& height) const {
        if(!valid||!std::isfinite(x)||!std::isfinite(y))return false;
        const float localX=(x-originX)/CellSize;
        const float localY=(y-originY)/CellSize;
        if(localX<0.0f||localY<0.0f||localX>=float(Side)||localY>=float(Side))return false;
        const auto ix=size_t(localX),iy=size_t(localY);
        const uint8_t index=cells[ix*Side+iy];
        if((index&0x80u)||index>=heightCount)return false;
        height=heights[index];
        return true;
    }
};

inline bool storylandMakeNativeWaterGrid(const uint8_t* cells,const float* heights,
    uint32_t heightCount,bool vcs,StorylandNativeWaterGrid& grid,
    std::vector<StorylandNativeWater>& regions) {
    if(!cells||!heights||heightCount==0||heightCount>grid.heights.size())return false;
    for(uint32_t index=0;index<heightCount;++index)
        if(!std::isfinite(heights[index]))return false;
    for(size_t index=0;index<StorylandNativeWaterGrid::CellCount;++index)
        if(!(cells[index]&0x80u)&&cells[index]>=heightCount)return false;

    StorylandNativeWaterGrid result;
    std::copy_n(cells,result.cells.size(),result.cells.begin());
    std::copy_n(heights,heightCount,result.heights.begin());
    result.heightCount=heightCount;
    result.originX=vcs?-2448.0f:-2048.0f;
    result.originY=-2048.0f;
    result.valid=true;
    result.vcs=vcs;

    // Compact adjacent same-level cells for rendering and segment queries.
    // This retains the exact grid footprint without drawing 16,384 quads.
    using Run=std::tuple<size_t,size_t,uint8_t>;
    std::map<Run,size_t> active;
    std::vector<StorylandNativeWater> compact;
    const auto finish=[&](const Run& run,size_t firstX,size_t lastX) {
        const auto [firstY,lastY,level]=run;
        compact.push_back({result.originX+float(firstX)*result.CellSize,
            result.originX+float(lastX)*result.CellSize,
            result.originY+float(firstY)*result.CellSize,
            result.originY+float(lastY)*result.CellSize,result.heights[level]});
    };
    for(size_t x=0;x<result.Side;++x) {
        std::map<Run,size_t> next;
        for(size_t y=0;y<result.Side;) {
            const uint8_t level=result.cells[x*result.Side+y];
            if(level&0x80u) {++y;continue;}
            const size_t start=y++;
            while(y<result.Side&&result.cells[x*result.Side+y]==level)++y;
            const Run run{start,y,level};
            const auto found=active.find(run);
            if(found!=active.end()) {next.emplace(run,found->second);active.erase(found);}
            else next.emplace(run,x);
        }
        for(const auto& entry:active)finish(entry.first,entry.second,x);
        active=std::move(next);
    }
    for(const auto& entry:active)finish(entry.first,entry.second,result.Side);
    grid=std::move(result);
    regions=std::move(compact);
    return true;
}
