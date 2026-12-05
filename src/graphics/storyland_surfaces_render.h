#pragma once

#include "src/storyland/storyland_surfaces.h"
#include "src/graphics/storyland_christmas_snow_box_render.h"
#include "src/graphics/storyland_particle_render.h"
#include "src/graphics/storyland_transparent_render.h"
#include <vector>

// Outdoor flakes and the original fitted-room shells use the same texture and clock.
template<class Visit>
void storylandVisitSceneSnow(const StorylandNativePoint& eye,const StorylandChristmasSnowBox& room,
    uint32_t milliseconds,float strength,const Visit& visit) {
    if (!(strength>0.0f)||!storylandChristmasSnowFinitePoint(eye)) return;
    strength=std::min(strength,1.0f);
    if (!room.interior) {
        storylandVisitSnowParticles(eye.x,eye.y,eye.z,milliseconds,strength,visit);
        return;
    }
    // Do not substitute camera-centered snowfall if the enclosing room cannot be fitted.
    storylandVisitChristmasSnowShells(room,milliseconds,eye,
        [&](const StorylandNativePoint& position,float radius,float alpha,uint32_t seed,unsigned,unsigned) {
            const float rotation=float(std::fmod(double(milliseconds)*.001*(.25+.3*storylandSurfaceRandom01(seed))+
                double(seed%360u)*.01745329252,6.28318530718));
            visit(StorylandSnowParticle{position.x,position.y,position.z,radius,alpha*strength,rotation,seed%4u});
        });
}

struct StorylandSnowDrawVertex {
    float x, y, z, u, v;
    float red, green, blue, alpha;
};

struct StorylandSnowViewPlane {
    std::array<double,4> coefficients{};
    double radiusScale = 0;
};

inline std::array<StorylandSnowViewPlane,6> storylandSnowViewPlanes(
    const float* view, const float* projection, const float* right, const float* up) {
    std::array<StorylandSnowViewPlane,6> planes;
    for (size_t index=0;index<planes.size();++index) {
        auto& plane=planes[index];
        const size_t row=index/2;
        const double sign=index%2==0?1.0:-1.0;
        for (size_t column=0;column<4;++column)
            for (size_t part=0;part<4;++part)
                plane.coefficients[column]+=(double(projection[part*4+3])+
                    sign*projection[part*4+row])*view[column*4+part];
        const double length=std::hypot(plane.coefficients[0],plane.coefficients[1],plane.coefficients[2]);
        if (!std::isfinite(length)||length<=1e-12||!std::isfinite(plane.coefficients[3])) {
            plane={};
            continue;
        }
        for (auto& coefficient:plane.coefficients) coefficient/=length;
        double horizontal=0,vertical=0;
        for (size_t axis=0;axis<3;++axis) {
            horizontal+=plane.coefficients[axis]*right[axis];
            vertical+=plane.coefficients[axis]*up[axis];
        }
        plane.radiusScale=std::sqrt(2.0)*std::hypot(horizontal,vertical);
    }
    return planes;
}

inline bool storylandSnowVisible(const StorylandSnowParticle& flake,
    const std::array<StorylandSnowViewPlane,6>& planes) {
    for (const auto& plane:planes) {
        const double distance=plane.coefficients[0]*flake.x+plane.coefficients[1]*flake.y+
            plane.coefficients[2]*flake.z+plane.coefficients[3];
        const double roundingMargin=.0001+1e-6*(std::fabs(plane.coefficients[0]*flake.x)+
            std::fabs(plane.coefficients[1]*flake.y)+std::fabs(plane.coefficients[2]*flake.z)+
            std::fabs(plane.coefficients[3]));
        if (distance < -double(flake.radius)*plane.radiusScale-roundingMargin) return false;
    }
    return true;
}

inline void storylandAppendSnowQuad(std::vector<StorylandSnowDrawVertex>& vertices,
    const StorylandSnowParticle& flake, const float* right, const float* up) {
    const float c=std::cos(flake.rotation),s=std::sin(flake.rotation);
    const float u=float(flake.sprite%2u)*.5f,v=float(flake.sprite/2u)*.5f;
    constexpr float inset=.5f/64.0f;
    constexpr float offsets[4][2]={{-1,-1},{1,-1},{1,1},{-1,1}};
    std::array<StorylandSnowDrawVertex,4> corners;
    for (size_t index=0;index<corners.size();++index) {
        const float dx=offsets[index][0],dy=offsets[index][1];
        const float rx=(dx*c-dy*s)*flake.radius;
        const float ry=(dx*s+dy*c)*flake.radius;
        corners[index]={flake.x+right[0]*rx+up[0]*ry,
            flake.y+right[1]*rx+up[1]*ry,flake.z+right[2]*rx+up[2]*ry,
            u+inset+(dx+1.0f)*(.25f-inset),v+inset+(dy+1.0f)*(.25f-inset),
            .93f,.97f,1.0f,flake.alpha};
    }
    for (unsigned corner:{0u,1u,2u,0u,2u,3u}) vertices.push_back(corners[corner]);
}

// Called with the scene camera matrices and the scene depth buffer still bound.
template<class SelectTexture>
void storylandDrawSnowScene(GLuint& texture,uint32_t milliseconds,float strength,
    const StorylandNativePoint& eye,const StorylandChristmasSnowBox& room,
    bool multitexture,const SelectTexture& selectTexture,bool queryClientBuffers=true) {
    if (!(strength>0.0f)||!storylandChristmasSnowFinitePoint(eye)||
        (room.interior&&!room.valid)) return;
    GLfloat view[16],projection[16];
    glGetFloatv(GL_MODELVIEW_MATRIX,view);
    glGetFloatv(GL_PROJECTION_MATRIX,projection);
    float right[3],up[3];
    if (!storylandParticleBillboardAxes(view,right,up)) return;
    const auto planes=storylandSnowViewPlanes(view,projection,right,up);
    const auto state=storylandBeginTransparentPass(multitexture,selectTexture);
    glDisable(GL_POLYGON_OFFSET_FILL);
    if (!texture) {
        const auto atlas=storylandSnowflakeAtlas();
        glGenTextures(1,&texture);
        if (texture) {
            glBindTexture(GL_TEXTURE_2D,texture);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
            GLint alignment=4;
            glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);
            glPixelStorei(GL_UNPACK_ALIGNMENT,1);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,atlas.width,atlas.height,0,
                GL_RGBA,GL_UNSIGNED_BYTE,atlas.rgba.data());
            glPixelStorei(GL_UNPACK_ALIGNMENT,alignment);
        }
    }
    if (texture) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D,texture);
        std::vector<StorylandSnowDrawVertex> vertices;
        vertices.reserve(room.interior?24576u:16384u);
        storylandVisitSceneSnow(eye,room,milliseconds,strength,
            [&](const StorylandSnowParticle& flake) {
                const float depth=view[2]*flake.x+view[6]*flake.y+view[10]*flake.z+view[14];
                if (depth>-.35f||!storylandSnowVisible(flake,planes)) return;
                storylandAppendSnowQuad(vertices,flake,right,up);
            });
        if (!vertices.empty()) {
            GLint arrayBuffer=0,clientTexture=GL_TEXTURE0;
            if (queryClientBuffers) {
                glGetIntegerv(0x8894,&arrayBuffer);
                if (multitexture) glGetIntegerv(0x84E1,&clientTexture);
            }
            if (arrayBuffer==0&&clientTexture==GL_TEXTURE0) {
                glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
                glDisableClientState(GL_NORMAL_ARRAY);
                glEnableClientState(GL_VERTEX_ARRAY);
                glEnableClientState(GL_TEXTURE_COORD_ARRAY);
                glEnableClientState(GL_COLOR_ARRAY);
                glVertexPointer(3,GL_FLOAT,sizeof(StorylandSnowDrawVertex),&vertices.front().x);
                glTexCoordPointer(2,GL_FLOAT,sizeof(StorylandSnowDrawVertex),&vertices.front().u);
                glColorPointer(4,GL_FLOAT,sizeof(StorylandSnowDrawVertex),&vertices.front().red);
                glDrawArrays(GL_TRIANGLES,0,GLsizei(vertices.size()));
                glPopClientAttrib();
            } else {
                glBegin(GL_TRIANGLES);
                for (const auto& vertex:vertices) {
                    glColor4f(vertex.red,vertex.green,vertex.blue,vertex.alpha);
                    glTexCoord2f(vertex.u,vertex.v);
                    glVertex3f(vertex.x,vertex.y,vertex.z);
                }
                glEnd();
            }
        }
    }
    storylandEndTransparentPass(state,selectTexture);
}
