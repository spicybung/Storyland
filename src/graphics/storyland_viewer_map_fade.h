#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cwctype>
#include <filesystem>

inline bool storylandViewerWaterMatchesArchive(const std::filesystem::path& dtz,
    const std::filesystem::path& archive) {
    if(dtz.empty()||archive.empty())return false;
    const auto dataDirectory=dtz.lexically_normal().parent_path();
    const auto archiveDirectory=archive.lexically_normal().parent_path();
    if(dataDirectory.empty()||archiveDirectory.empty()||dataDirectory==dataDirectory.root_path())return false;
    auto platformName=dataDirectory.filename().wstring();
    for(auto& character:platformName)character=wchar_t(std::towlower(character));
    if((platformName==L"psp"||platformName==L"ps2")&&
        dataDirectory.parent_path()==archiveDirectory&&archiveDirectory!=archiveDirectory.root_path())return true;
    auto dataPart=dataDirectory.begin();
    auto archivePart=archiveDirectory.begin();
    while(dataPart!=dataDirectory.end()) {
        if(archivePart==archiveDirectory.end())return false;
        auto left=dataPart->wstring(),right=archivePart->wstring();
#ifdef _WIN32
        for(auto& character:left)character=wchar_t(std::towlower(character));
        for(auto& character:right)character=wchar_t(std::towlower(character));
#endif
        if(left!=right)return false;
        ++dataPart;++archivePart;
    }
    return true;
}

struct StorylandViewerWaterBounds {
    bool valid=false;
    float west=0,east=0,south=0,north=0,height=0,largestArea=0;
};

// The archive viewport can display native water when its companion game data
// is available. Limit it to this archive's board rather than the whole world.
template<class WaterRegions>
StorylandViewerWaterBounds storylandDrawViewerWater(const WaterRegions& water,
    float west,float east,float south,float north,bool smoothSurface=false) {
    StorylandViewerWaterBounds bounds;
    if(!std::isfinite(west)||!std::isfinite(east)||!std::isfinite(south)||
        !std::isfinite(north)||east<=west||north<=south)return bounds;
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_CURRENT_BIT|
        GL_POLYGON_BIT|GL_LIGHTING_BIT);
    glDisable(GL_TEXTURE_2D);glDisable(GL_LIGHTING);glDisable(GL_FOG);
    glDisable(GL_ALPHA_TEST);glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(.12f,.34f,.43f,.46f);
    for(const auto& region:water) {
        if(!std::isfinite(region.west)||!std::isfinite(region.east)||
            !std::isfinite(region.south)||!std::isfinite(region.north)||!std::isfinite(region.height))continue;
        const float left=std::max(west,region.west),right=std::min(east,region.east);
        const float bottom=std::max(south,region.south),top=std::min(north,region.north);
        if(right<=left||top<=bottom)continue;
        const float area=(right-left)*(top-bottom);
        if(!bounds.valid) {
            bounds.valid=true;bounds.west=left;bounds.east=right;
            bounds.south=bottom;bounds.north=top;
        } else {
            bounds.west=std::min(bounds.west,left);bounds.east=std::max(bounds.east,right);
            bounds.south=std::min(bounds.south,bottom);bounds.north=std::max(bounds.north,top);
        }
        if(area>bounds.largestArea) {bounds.largestArea=area;bounds.height=region.height;}
        // The shader displaces vertices to animate waves. A single quad per
        // water region creates large, visibly tilting triangles in the viewer.
        const int columns=smoothSurface?int(std::clamp(std::ceil((right-left)/32.0f),1.0f,128.0f)):1;
        const int rows=smoothSurface?int(std::clamp(std::ceil((top-bottom)/32.0f),1.0f,128.0f)):1;
        for(int row=0;row<rows;++row) {
            const float y0=bottom+(top-bottom)*float(row)/float(rows);
            const float y1=bottom+(top-bottom)*float(row+1)/float(rows);
            glBegin(GL_TRIANGLE_STRIP);
            for(int column=0;column<=columns;++column) {
                const float x=left+(right-left)*float(column)/float(columns);
                glVertex3f(x,y0,region.height);
                glVertex3f(x,y1,region.height);
            }
            glEnd();
        }
    }
    glPopAttrib();
    return bounds;
}

// A board-edge shadow in world space, so it follows the map when the viewer
// rotates or zooms. The interior is clear and the outside is darkest.
inline void storylandDrawViewerMapFade(float west,float east,float south,float north,float height) {
    if(!std::isfinite(west)||!std::isfinite(east)||!std::isfinite(south)||
        !std::isfinite(north)||!std::isfinite(height)||east<=west||north<=south)return;
    const float width=east-west,depth=north-south;
    const float inset=std::min(width,depth)*.18f;
    const std::array<float,4> x{west,west+inset,east-inset,east};
    const std::array<float,4> y{south,south+inset,north-inset,north};
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_CURRENT_BIT|
        GL_POLYGON_BIT|GL_LIGHTING_BIT);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glShadeModel(GL_SMOOTH);
    for(unsigned row=0;row<3;++row) {
        glBegin(GL_TRIANGLE_STRIP);
        for(unsigned column=0;column<4;++column) {
            for(unsigned offset=0;offset<2;++offset) {
                const unsigned yIndex=row+offset;
                const bool boundary=column==0||column==3||yIndex==0||yIndex==3;
                glColor4f(.005f,.01f,.015f,boundary?.72f:0.0f);
                glVertex3f(x[column],y[yIndex],height);
            }
        }
        glEnd();
    }
    glPopAttrib();
}
