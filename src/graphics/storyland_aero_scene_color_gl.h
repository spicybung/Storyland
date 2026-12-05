#pragma once

#include <array>
#include <cstdint>

class StorylandAeroSceneColorGl {
public:
    GLuint colorTexture() const {return texture;}
    const std::array<GLint,4>& viewport() const {return capturedViewport;}

    bool capture(const void* context) {
        if(!context)return false;
        if(glGetError()!=GL_NO_ERROR)return false;
        if(context!=currentContext) {
            currentContext=context;
            texture=0;
            width=height=0;
        }
        std::array<GLint,4> currentViewport{};
        GLint samples=0,maximumSize=0;
        glGetIntegerv(GL_VIEWPORT,currentViewport.data());
        glGetIntegerv(GL_SAMPLES,&samples);
        glGetIntegerv(GL_MAX_TEXTURE_SIZE,&maximumSize);
        const int w=currentViewport[2],h=currentViewport[3];
        if(w<=0||h<=0||samples>0||w>maximumSize||h>maximumSize||
            std::uint64_t(w)*std::uint64_t(h)>16777216u)return false;
        GLint oldActive=0,oldTexture=0,oldUnpack=0;
        glGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTexture);
        glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&oldUnpack);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        if(!texture)glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D,texture);
        if(width!=w||height!=h) {
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glCopyTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,currentViewport[0],currentViewport[1],w,h,0);
            width=w;
            height=h;
        } else {
            glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,currentViewport[0],currentViewport[1],w,h);
        }
        const bool ready=texture!=0&&glGetError()==GL_NO_ERROR;
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,GLuint(oldUnpack));
        glBindTexture(GL_TEXTURE_2D,GLuint(oldTexture));
        glActiveTexture(GLenum(oldActive));
        if(ready)capturedViewport=currentViewport;
        else width=height=0;
        return ready;
    }

    void release(const void* context) {
        if(context&&context==currentContext&&texture)glDeleteTextures(1,&texture);
        currentContext=nullptr;
        texture=0;
        width=height=0;
        capturedViewport={};
    }

private:
    const void* currentContext=nullptr;
    GLuint texture=0;
    int width=0,height=0;
    std::array<GLint,4> capturedViewport{};
};
