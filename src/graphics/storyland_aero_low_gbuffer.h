#pragma once

#include <array>
#include <cstdint>

// Opaque-world G-buffer. Translucent geometry and actors continue in their
// normal forward passes after the color and depth have been resolved.
class StorylandAeroLowGBuffer {
public:
    bool begin(const void* context) {
        if(!context)return false;
        if(context!=owner) {owner=context;framebuffer=depth=0;color={};width=height=0;}
        GLint samples=0,maximum=0,attachments=0,depthBits=0;
        glGetIntegerv(GL_SAMPLES,&samples);
        glGetIntegerv(GL_DEPTH_BITS,&depthBits);
        glGetIntegerv(GL_MAX_DRAW_BUFFERS,&maximum);
        glGetIntegerv(GL_MAX_COLOR_ATTACHMENTS,&attachments);
        glGetIntegerv(GL_VIEWPORT,viewport.data());
        const int w=viewport[2],h=viewport[3];
        // Blitting single-sample depth into a multisample target is invalid.
        if(samples||depthBits<16||depthBits>24||maximum<3||attachments<3||w<=0||h<=0||
            uint64_t(w)*uint64_t(h)>4194304u)return false;
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&oldRead);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&oldDraw);
        GLint oldActive=0,oldTexture=0,oldUnpack=0;
        glGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTexture);
        glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&oldUnpack);glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        if(!framebuffer)glGenFramebuffers(1,&framebuffer);
        if(!depth)glGenTextures(1,&depth);
        if(!color[0])glGenTextures(3,color.data());
        glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
        if(width!=w||height!=h) {
            for(unsigned i=0;i<3;++i) {
                glBindTexture(GL_TEXTURE_2D,color[i]);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
                glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
                glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0+i,GL_TEXTURE_2D,color[i],0);
            }
            glBindTexture(GL_TEXTURE_2D,depth);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_NONE);
            glTexImage2D(GL_TEXTURE_2D,0,depthBits>=24?GL_DEPTH_COMPONENT24:GL_DEPTH_COMPONENT16,w,h,0,
                GL_DEPTH_COMPONENT,depthBits>=24?GL_UNSIGNED_INT:GL_UNSIGNED_SHORT,nullptr);
            glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,depth,0);
            width=w;height=h;
        }
        const GLenum buffers[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1,GL_COLOR_ATTACHMENT2};
        glDrawBuffers(3,buffers);
        const bool ready=framebuffer&&depth&&color[0]&&color[1]&&color[2]&&
            glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,GLuint(oldUnpack));
        glBindTexture(GL_TEXTURE_2D,GLuint(oldTexture));glActiveTexture(GLenum(oldActive));
        if(!ready) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(oldRead));
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER,GLuint(oldDraw));
            width=height=0;return false;
        }
        glViewport(0,0,w,h);
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        glDisable(GL_SCISSOR_TEST);glDepthMask(GL_TRUE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glPopAttrib();
        return true;
    }

    void resolve(GLuint program,const float* projection) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER,framebuffer);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,GLuint(oldDraw));
        glBlitFramebuffer(0,0,width,height,viewport[0],viewport[1],viewport[0]+width,viewport[1]+height,
            GL_DEPTH_BUFFER_BIT,GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER,GLuint(oldDraw));
        glViewport(viewport[0],viewport[1],width,height);
        GLint oldActive=0,oldMatrix=0,bindings[4]{};
        glGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);glGetIntegerv(GL_MATRIX_MODE,&oldMatrix);
        for(unsigned i=0;i<4;++i) {
            glActiveTexture(GL_TEXTURE0+i);glGetIntegerv(GL_TEXTURE_BINDING_2D,&bindings[i]);
            glBindTexture(GL_TEXTURE_2D,i<3?color[i]:depth);
        }
        glUseProgram(program);
        const char* names[]={"albedoBuffer","normalBuffer","shadowBuffer","depthBuffer"};
        for(int i=0;i<4;++i)glUniform1i(glGetUniformLocation(program,names[i]),i);
        glUniform4f(glGetUniformLocation(program,"projection"),projection[0],projection[5],projection[10],projection[14]);
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_BLEND);
        glDisable(GL_ALPHA_TEST);glDisable(GL_SCISSOR_TEST);glDisable(GL_CULL_FACE);
        glDisable(GL_STENCIL_TEST);glDisable(GL_FOG);glDisable(GL_LIGHTING);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
        glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
        glBegin(GL_TRIANGLE_STRIP);
        glTexCoord2f(0,0);glVertex2f(-1,-1);glTexCoord2f(1,0);glVertex2f(1,-1);
        glTexCoord2f(0,1);glVertex2f(-1,1);glTexCoord2f(1,1);glVertex2f(1,1);
        glEnd();
        glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GLenum(oldMatrix));
        glPopAttrib();
        for(unsigned i=0;i<4;++i) {glActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,GLuint(bindings[i]));}
        glActiveTexture(GLenum(oldActive));
        glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(oldRead));
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,GLuint(oldDraw));
    }

    void release(const void* context) {
        if(context&&context==owner) {
            if(framebuffer)glDeleteFramebuffers(1,&framebuffer);
            if(depth)glDeleteTextures(1,&depth);
            if(color[0])glDeleteTextures(3,color.data());
        }
        owner=nullptr;framebuffer=depth=0;color={};width=height=0;
    }
private:
    const void* owner=nullptr;
    GLuint framebuffer=0,depth=0;
    std::array<GLuint,3> color{};
    std::array<GLint,4> viewport{};
    GLint oldRead=0,oldDraw=0;
    int width=0,height=0;
};
