#pragma once
#include "src/graphics/storyland_particle_render.h"
#include "src/graphics/storyland_ultra_fire_mesh.h"

inline void storylandDrawNativeParticle(const StorylandRuntimeParticle& particle,GLuint texture,
    const float* view,const float* projection,float nativeFieldOfView,
    const StorylandNativeParticleRenderContext& context={},
    const StorylandUltraFireMotion* fireMotion=nullptr) {
    StorylandNativeParticleQuad quad;
    if(!storylandNativeParticleQuad(particle,view,projection,nativeFieldOfView,quad,context))return;
    const auto blend=storylandNativeParticleBlend(particle);
    glBlendFunc(blend==StorylandNativeParticleBlend::Additive?GL_ONE:GL_SRC_ALPHA,
        blend==StorylandNativeParticleBlend::Alpha?GL_ONE_MINUS_SRC_ALPHA:GL_ONE);
    if(texture) {glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,texture);}
    else glDisable(GL_TEXTURE_2D);
    const auto color=storylandNativeParticleColor(particle);
    glColor4ub(color[0],color[1],color[2],color[3]);
    if(fireMotion&&fireMotion->enabled&&
        (particle.kind==StorylandParticleKind::Flame||particle.kind==StorylandParticleKind::Explosion)) {
        glBegin(GL_TRIANGLE_STRIP);
        storylandVisitUltraFireMesh(quad,*fireMotion,[](const auto& point,const auto& uv) {
            glTexCoord2fv(uv.data());glVertex3f(point.x,point.y,point.z);
        });
        glEnd();
        return;
    }
    glBegin(GL_QUADS);
    for(size_t index=0;index<quad.vertices.size();++index) {
        glTexCoord2fv(quad.uv[index].data());
        const auto& point=quad.vertices[index];glVertex3f(point.x,point.y,point.z);
    }
    glEnd();
}

inline bool storylandDrawNativeScreenParticle(const StorylandRuntimeParticle& particle,GLuint texture,
    const StorylandNativeParticleRenderContext& context={}) {
    GLint viewport[4]{};
    GLint savedMode=GL_MODELVIEW;
    glGetIntegerv(GL_VIEWPORT,viewport);
    glGetIntegerv(GL_MATRIX_MODE,&savedMode);
    if(viewport[2]<=0||viewport[3]<=0)return false;
    StorylandScreenParticleQuad quad;
    if(!storylandNativeScreenParticleQuad(particle,quad,context))return false;
    const GLboolean depthEnabled=glIsEnabled(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
    glOrtho(0,viewport[2],viewport[3],0,-1,1);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    if(texture) {glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,texture);}
    else glDisable(GL_TEXTURE_2D);
    const auto blend=storylandNativeParticleBlend(particle);
    glBlendFunc(blend==StorylandNativeParticleBlend::Additive?GL_ONE:GL_SRC_ALPHA,
        blend==StorylandNativeParticleBlend::Alpha?GL_ONE_MINUS_SRC_ALPHA:GL_ONE);
    const auto color=storylandNativeParticleColor(particle);
    glColor4ub(color[0],color[1],color[2],color[3]);
    glBegin(GL_QUADS);
    for(size_t index=0;index<quad.vertices.size();++index) {
        glTexCoord2fv(quad.uv[index].data());
        glVertex3f(quad.vertices[index][0],quad.vertices[index][1],0);
    }
    glEnd();
    glMatrixMode(GL_MODELVIEW);glPopMatrix();
    glMatrixMode(GL_PROJECTION);glPopMatrix();
    glMatrixMode(GLenum(savedMode));
    if(depthEnabled)glEnable(GL_DEPTH_TEST);
    return true;
}

template<class TextureFor>
inline bool storylandDrawNativeScreenParticle(const StorylandRuntimeParticle& particle,
    bool vcs,const TextureFor& textureFor,bool psp=false,
    const StorylandNativeParticleRenderContext& context={}) {
    if(!storylandNativeParticleScreenSpace(particle))return false;
    GLuint texture=0;
    for(const auto* name:storylandParticleTextureCandidates(particle.kind,particle.nativeFrame,
        particle.nativeType,vcs,psp))
        if((texture=textureFor(name,true))!=0)break;
    return storylandDrawNativeScreenParticle(particle,texture,context);
}

template<class TextureFor>
inline void storylandDrawNativeScreenParticles(const std::vector<StorylandRuntimeParticle>& particles,
    bool vcs,const TextureFor& textureFor,bool psp=false,
    const StorylandNativeParticleRenderContext& context={}) {
    for(size_t index:storylandParticleDrawOrder(particles,nullptr))
        storylandDrawNativeScreenParticle(particles[index],vcs,textureFor,psp,context);
}
