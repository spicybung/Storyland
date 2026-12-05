#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>
#ifndef GL_TEXTURE_COMPARE_MODE
#define GL_TEXTURE_COMPARE_MODE 0x884C
#endif

// Per-actor depth map. Caster geometry is supplied in the posed model's local coordinates.
class StorylandAeroActorShadowGl {
public:
    GLuint texture() const {return depthTexture;}
    const std::array<float,16>& matrix() const {return shadowMatrix;}

    template<class Point,class Draw>
    bool render(const std::vector<Point>& points,const std::array<float,3>& eyeLight,
                GLuint shadowProgram,const void* context,const Draw& draw,bool fixedFunction=false) {
        if (!context || (!shadowProgram&&!fixedFunction) || points.empty()) return false;
        if (context!=currentContext) {
            currentContext=context;framebuffer=depthTexture=0;unavailable=false;
        }
        if (unavailable) return false;
        std::array<float,3> minimum{
            std::numeric_limits<float>::infinity(),std::numeric_limits<float>::infinity(),
            std::numeric_limits<float>::infinity()};
        std::array<float,3> maximum{-minimum[0],-minimum[1],-minimum[2]};
        for (const auto& point:points) {
            const std::array<float,3> p{point.x,point.y,point.z};
            if (!std::isfinite(p[0]) || !std::isfinite(p[1]) || !std::isfinite(p[2]))continue;
            for (unsigned axis=0;axis<3;++axis) {
                minimum[axis]=std::min(minimum[axis],p[axis]);
                maximum[axis]=std::max(maximum[axis],p[axis]);
            }
        }
        if (!std::isfinite(minimum[0]))return false;
        std::array<float,3> center{};
        float radiusSquared=0;
        for (unsigned axis=0;axis<3;++axis) {
            center[axis]=(minimum[axis]+maximum[axis])*.5f;
            const float half=(maximum[axis]-minimum[axis])*.5f;
            radiusSquared+=half*half;
        }
        const float radius=std::sqrt(radiusSquared)*1.08f+.05f;
        if (!std::isfinite(radius) || radius<.05f || radius>500.0f)return false;
        GLfloat modelView[16]{};
        glGetFloatv(GL_MODELVIEW_MATRIX,modelView);
        std::array<float,3> light{};
        for (unsigned axis=0;axis<3;++axis)
            light[axis]=modelView[axis*4]*eyeLight[0]+modelView[axis*4+1]*eyeLight[1]+
                modelView[axis*4+2]*eyeLight[2];
        const float length=std::hypot(light[0],light[1],light[2]);
        if (!std::isfinite(length) || length<1.e-6f)return false;
        for (auto& value:light)value/=length;
        std::array<float,3> right{light[1],-light[0],0};
        float side=std::hypot(right[0],right[1]);
        if(side<.001f){right={1,0,0};side=1;}
        for(auto& value:right)value/=side;
        const std::array<float,3> up{
            light[1]*right[2]-light[2]*right[1],
            light[2]*right[0]-light[0]*right[2],
            light[0]*right[1]-light[1]*right[0]};
        const float lightView[]{right[0],up[0],light[0],0,right[1],up[1],light[1],0,
            right[2],up[2],light[2],0,0,0,0,1};
        GLint oldFramebuffer=0,oldProgram=0,oldActive=0,oldMatrix=0,oldTexture=0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING,&oldFramebuffer);
        glGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);
        glGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);
        glGetIntegerv(GL_MATRIX_MODE,&oldMatrix);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTexture);
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        if (!depthTexture) {
            glGenTextures(1,&depthTexture);glBindTexture(GL_TEXTURE_2D,depthTexture);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_NONE);
            glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,256,256,0,
                GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
            glGenFramebuffers(1,&framebuffer);
        }
        glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,depthTexture,0);
#ifdef __ANDROID__
        const GLenum noColor=GL_NONE;
        glDrawBuffers(1,&noColor);glReadBuffer(GL_NONE);
#else
        glDrawBuffer(GL_NONE);glReadBuffer(GL_NONE);
#endif
        const bool complete=framebuffer && depthTexture &&
            glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
        if (complete) {
            glViewport(0,0,256,256);glDisable(GL_SCISSOR_TEST);glDisable(GL_BLEND);
            glDisable(GL_CULL_FACE);glDisable(GL_ALPHA_TEST);glDisable(GL_FOG);
            glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LESS);glDepthMask(GL_TRUE);
            glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
            glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(1.0f,1.0f);
#ifdef __ANDROID__
            glClearDepthf(1.0f);
#else
            glClearDepth(1.0);
#endif
            glClear(GL_DEPTH_BUFFER_BIT);
            glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
            glOrtho(-radius,radius,-radius,radius,-radius*2.0f,radius*2.0f);
            GLfloat projection[16]{},view[16]{};glGetFloatv(GL_PROJECTION_MATRIX,projection);
            glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadMatrixf(lightView);
            glTranslatef(-center[0],-center[1],-center[2]);
            glGetFloatv(GL_MODELVIEW_MATRIX,view);
            for(unsigned column=0;column<4;++column)for(unsigned row=0;row<4;++row) {
                float value=0;
                for(unsigned k=0;k<4;++k)value+=projection[k*4+row]*view[column*4+k];
                shadowMatrix[column*4+row]=value;
            }
            glUseProgram(shadowProgram);
            if(shadowProgram)glUniform1i(glGetUniformLocation(shadowProgram,"tex0"),0);
            else {
                glEnable(GL_ALPHA_TEST);glAlphaFunc(GL_GREATER,.5f);
                glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
                glMatrixMode(GL_TEXTURE);glPushMatrix();glLoadIdentity();
                glMatrixMode(GL_MODELVIEW);
            }
            glColor4f(1,1,1,1);
            draw();
            if(fixedFunction&&!shadowProgram) {
                glMatrixMode(GL_TEXTURE);glPopMatrix();glMatrixMode(GL_MODELVIEW);
            }
            glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();
        } else unavailable=true;
        glBindFramebuffer(GL_FRAMEBUFFER,GLuint(oldFramebuffer));
        glUseProgram(GLuint(oldProgram));glMatrixMode(GLenum(oldMatrix));
        glPopAttrib();
        glBindTexture(GL_TEXTURE_2D,GLuint(oldTexture));glActiveTexture(GLenum(oldActive));
        return complete;
    }

    void release(const void* context) {
        if(context&&context==currentContext) {
            if(framebuffer)glDeleteFramebuffers(1,&framebuffer);
            if(depthTexture)glDeleteTextures(1,&depthTexture);
        }
        currentContext=nullptr;framebuffer=depthTexture=0;unavailable=false;
    }
private:
    const void* currentContext=nullptr;
    GLuint framebuffer=0,depthTexture=0;
    bool unavailable=false;
    std::array<float,16> shadowMatrix{};
};
