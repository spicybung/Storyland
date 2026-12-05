#pragma once
#include "src/storyland/storyland_pickup_ground_glow.h"
#include "src/storyland/storyland_script_corona.h"
#include "src/graphics/storyland_particle_render.h"

inline void storylandDrawSoftCoronaGlow(const std::array<float,3>& center,
    const std::array<float,3>& right,const std::array<float,3>& up,
    float width,float height,const std::array<float,3>& color,float opacity=1.0f) {
    if(!std::isfinite(width)||!std::isfinite(height)||width<=0||height<=0||
        !std::isfinite(opacity)||opacity<=0)return;
    glDisable(GL_TEXTURE_2D);
    glBlendFunc(GL_ONE,GL_ONE);
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(color[0]*opacity,color[1]*opacity,color[2]*opacity,1);
    glVertex3fv(center.data());
    glColor4f(0,0,0,1);
    for(int segment=0;segment<=24;++segment) {
        const float angle=float(segment)*6.28318530718f/24;
        const float x=std::cos(angle)*width,y=std::sin(angle)*height;
        glVertex3f(center[0]+right[0]*x+up[0]*y,center[1]+right[1]*x+up[1]*y,
            center[2]+right[2]*x+up[2]*y);
    }
    glEnd();
}

inline bool storylandDrawUltraLowLightParticle(StorylandParticleKind kind,bool enabled,
    const std::array<float,3>& center,const std::array<float,3>& right,
    const std::array<float,3>& up,float width,float height,
    const std::array<float,3>& color,float opacity) {
    if(!enabled||(kind!=StorylandParticleKind::PickupGlow&&
        kind!=StorylandParticleKind::Headlight&&kind!=StorylandParticleKind::Taillight))return false;
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_CURRENT_BIT|GL_LIGHTING_BIT);
    glShadeModel(GL_SMOOTH);
    storylandDrawSoftCoronaGlow(center,right,up,width*1.4f,height*1.4f,color,opacity*.7f);
    glPopAttrib();
    return true;
}

template<class Texture>
void storylandDrawVcsPickupVisuals(const std::vector<StorylandVcsPickupVisual>& visuals,
    const StorylandNativeWorld& world,const std::array<float,3>& camera,Texture textureFor,
    float fogginess=0,bool useTextureAlpha=false,bool softGlowOnly=false) {
    if(visuals.empty())return;
    GLfloat view[16],projection[16];
    glGetFloatv(GL_MODELVIEW_MATRIX,view);
    glGetFloatv(GL_PROJECTION_MATRIX,projection);
    float right[3],up[3];
    if(!storylandParticleBillboardAxes(view,right,up)||projection[5]==0)return;
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_CURRENT_BIT|GL_TEXTURE_BIT|GL_LIGHTING_BIT);
    glDisable(GL_LIGHTING);glDisable(GL_ALPHA_TEST);glDisable(GL_CULL_FACE);glDisable(GL_FOG);
    if(softGlowOnly)glShadeModel(GL_SMOOTH);
    glEnable(GL_BLEND);glEnable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_TEXTURE_2D);glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
    const GLuint shadow=textureFor("shad_exp");
    if(shadow) {
#ifndef __ANDROID__
        // Ground glows are projected onto collision triangles and can share
        // the ground's quantized depth. Bias only this surface overlay.
        glPushAttrib(GL_ENABLE_BIT|GL_POLYGON_BIT);
        glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(0.0f,-2.0f);
#endif
        glBindTexture(GL_TEXTURE_2D,shadow);
        glBlendFunc(useTextureAlpha?GL_SRC_ALPHA:GL_ONE,GL_ONE);
        for(const auto& visual:visuals) {
            const auto& glow=visual.groundGlow;
            if(!glow.visible)continue;
            glColor4f(float(glow.color[0])/255.0f,float(glow.color[1])/255.0f,
                float(glow.color[2])/255.0f,1);
            glBegin(GL_TRIANGLES);
            storylandVisitPickupGroundGlow(world,glow,camera,[](const StorylandPickupGlowVertex& vertex) {
                glTexCoord2f(vertex.u,vertex.v);
                glVertex3fv(vertex.position.data());
            });
            glEnd();
        }
#ifndef __ANDROID__
        glPopAttrib();
#endif
    }
    glBlendFunc(useTextureAlpha?GL_SRC_ALPHA:GL_ONE,GL_ONE);
    for(const auto& visual:visuals)for(size_t index=0;index<visual.coronaCount;++index) {
        const auto& corona=visual.coronas[index];
        if(!(corona.color[0]||corona.color[1]||corona.color[2])||
            !storylandCoronaInRegistrationRange(corona.position,view,corona.range))continue;
        StorylandCoronaProjection projected;
        if(!storylandProjectCorona(corona.position,view,projection,projected,
            corona.range,corona.pullAway))continue;
        const float fog=storylandCoronaFogScale(projected.depth,fogginess);
        const auto tint=storylandCoronaFogColor(corona.color,fog);
        const auto alpha=storylandCoronaFadedAlpha(corona.alpha,projected.depth,corona.range);
        const auto color=storylandCoronaSpriteColor(tint,alpha,projected.biasedDepth);
        const float radius=std::abs(corona.radius)*fog*projected.depthScale*
            (2.0f/std::abs(projection[5]));
        if(softGlowOnly) {
            storylandDrawSoftCoronaGlow(projected.center,
                {right[0],right[1],right[2]},{up[0],up[1],up[2]},
                radius*1.4f,radius*1.4f,{color[0],color[1],color[2]},.55f);
            continue;
        }
        const GLuint texture=textureFor(storylandCoronaTextureName(corona.texture));
        if(!texture)continue;
        glBindTexture(GL_TEXTURE_2D,texture);
        glColor4f(color[0],color[1],color[2],1);
        glBegin(GL_QUADS);
        for(const auto& corner:std::array<std::array<float,2>,4>{{{-1,-1},{1,-1},{1,1},{-1,1}}}) {
            glTexCoord2f((corner[0]+1)*.5f,(1-corner[1])*.5f);
            std::array<float,3> point{};
            for(size_t axis=0;axis<3;++axis)point[axis]=projected.center[axis]+
                right[axis]*corner[0]*radius+up[axis]*corner[1]*radius;
            glVertex3fv(point.data());
        }
        glEnd();
    }
    glPopAttrib();
}
