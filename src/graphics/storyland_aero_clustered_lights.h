#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

struct StorylandAeroClusterLight {
    std::array<float,3> position{};
    std::array<float,3> color{};
    float radius=0.0f;
    std::array<float,3> direction{};
    bool directional=false;
};

struct StorylandAeroClusterCell {
    std::vector<uint32_t> lights;
};

struct StorylandAeroClusterGrid {
    static constexpr int TileSize=64;
    static constexpr int DepthSlices=8;
    static constexpr std::size_t MaxLights=96;
    static constexpr std::array<float,DepthSlices+1> DepthEdges{
        0.0f,8.0f,16.0f,32.0f,64.0f,128.0f,256.0f,512.0f,
        1000000.0f
    };
    int columns=0,rows=0,width=0,height=0;
    float viewScale=1.0f;
    std::vector<StorylandAeroClusterLight> eyeLights;
    std::vector<StorylandAeroClusterCell> cells;

    std::size_t cellIndex(int column,int row,int slice) const {
        return (std::size_t(slice)*std::size_t(rows)+std::size_t(row))*std::size_t(columns)+std::size_t(column);
    }
};

inline StorylandAeroClusterGrid storylandBuildAeroClusterGrid(
    const std::vector<StorylandAeroClusterLight>& lights,const float* view,const float* projection,
    int width,int height) {
    StorylandAeroClusterGrid grid;
    if(!view||!projection||width<=0||height<=0||width>8192||height>8192)return grid;
    for(int i=0;i<16;++i)if(!std::isfinite(view[i])||!std::isfinite(projection[i]))return grid;
    const float sx=std::hypot(view[0],view[1],view[2]);
    const float sy=std::hypot(view[4],view[5],view[6]);
    const float sz=std::hypot(view[8],view[9],view[10]);
    grid.viewScale=std::max({sx,sy,sz});
    if(!std::isfinite(grid.viewScale)||grid.viewScale<.0001f)return {};
    grid.width=width;grid.height=height;
    grid.columns=(width+StorylandAeroClusterGrid::TileSize-1)/StorylandAeroClusterGrid::TileSize;
    grid.rows=(height+StorylandAeroClusterGrid::TileSize-1)/StorylandAeroClusterGrid::TileSize;
    grid.cells.resize(std::size_t(grid.columns)*grid.rows*StorylandAeroClusterGrid::DepthSlices);
    for(const auto& source:lights) {
        if(grid.eyeLights.size()>=StorylandAeroClusterGrid::MaxLights)break;
        bool valid=std::isfinite(source.radius)&&source.radius>0.0f;
        for(float component:source.position)valid=valid&&std::isfinite(component);
        for(float component:source.color)valid=valid&&std::isfinite(component);
        if(source.directional)for(float component:source.direction)valid=valid&&std::isfinite(component);
        if(!valid)continue;
        StorylandAeroClusterLight eye=source;
        for(int axis=0;axis<3;++axis)eye.position[axis]=view[axis]*source.position[0]+
            view[4+axis]*source.position[1]+view[8+axis]*source.position[2]+view[12+axis];
        if(source.directional) {
            for(int axis=0;axis<3;++axis)eye.direction[axis]=view[axis]*source.direction[0]+
                view[4+axis]*source.direction[1]+view[8+axis]*source.direction[2];
            const float length=std::hypot(eye.direction[0],eye.direction[1],eye.direction[2]);
            if(!std::isfinite(length)||length<.000001f)continue;
            for(float& component:eye.direction)component/=length;
        }
        eye.radius*=grid.viewScale;
        const float nearDepth=-eye.position[2]-eye.radius,farDepth=-eye.position[2]+eye.radius;
        if(farDepth<=0.0f)continue;
        float left=std::numeric_limits<float>::max(),right=-left;
        float bottom=left,top=-left;
        bool fullScreen=nearDepth<=0.0f;
        for(int z=-1;z<=1&&!fullScreen;z+=2)for(int y=-1;y<=1&&!fullScreen;y+=2)
            for(int x=-1;x<=1;++x) {
                const float px=eye.position[0]+x*eye.radius,py=eye.position[1]+y*eye.radius;
                const float pz=eye.position[2]+z*eye.radius;
                const float clipX=projection[0]*px+projection[4]*py+projection[8]*pz+projection[12];
                const float clipY=projection[1]*px+projection[5]*py+projection[9]*pz+projection[13];
                const float clipW=projection[3]*px+projection[7]*py+projection[11]*pz+projection[15];
                if(!std::isfinite(clipW)||clipW<=.000001f) {fullScreen=true;break;}
                const float screenX=clipX/clipW,screenY=clipY/clipW;
                if(!std::isfinite(screenX)||!std::isfinite(screenY)) {fullScreen=true;break;}
                left=std::min(left,screenX);right=std::max(right,screenX);
                bottom=std::min(bottom,screenY);top=std::max(top,screenY);
            }
        if(fullScreen) {left=bottom=-1.0f;right=top=1.0f;}
        if(right<-1.0f||left>1.0f||top<-1.0f||bottom>1.0f)continue;
        auto column=[&](float coordinate) {
            coordinate=std::clamp(coordinate,-1.0f,1.0f);
            return std::clamp(int(std::floor((coordinate*.5f+.5f)*width/StorylandAeroClusterGrid::TileSize)),0,grid.columns-1);
        };
        auto row=[&](float coordinate) {
            coordinate=std::clamp(coordinate,-1.0f,1.0f);
            return std::clamp(int(std::floor((coordinate*.5f+.5f)*height/StorylandAeroClusterGrid::TileSize)),0,grid.rows-1);
        };
        const int firstColumn=column(left),lastColumn=column(right),firstRow=row(bottom),lastRow=row(top);
        const auto lightIndex=uint32_t(grid.eyeLights.size());
        grid.eyeLights.push_back(eye);
        for(int slice=0;slice<StorylandAeroClusterGrid::DepthSlices;++slice) {
            const float sliceNear=StorylandAeroClusterGrid::DepthEdges[slice]*grid.viewScale;
            const float sliceFar=StorylandAeroClusterGrid::DepthEdges[slice+1]*grid.viewScale;
            if(farDepth<sliceNear||nearDepth>sliceFar)continue;
            for(int rowIndex=firstRow;rowIndex<=lastRow;++rowIndex)
                for(int columnIndex=firstColumn;columnIndex<=lastColumn;++columnIndex)
                    grid.cells[grid.cellIndex(columnIndex,rowIndex,slice)].lights.push_back(lightIndex);
        }
    }
    return grid;
}
