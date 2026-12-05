#pragma once

#include <GLES3/gl3.h>
#include <algorithm>

// A separate framebuffer keeps the game view framed inside the editor instead
// of cropping a full-screen render underneath the resource panel.
class StorylandAndroidLiveViewport {
public:
    StorylandAndroidLiveViewport() = default;
    StorylandAndroidLiveViewport(const StorylandAndroidLiveViewport&) = delete;
    StorylandAndroidLiveViewport& operator=(const StorylandAndroidLiveViewport&) = delete;

    bool prepare(int width, int height) {
        GLint limit=0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE,&limit);
        if(limit<=0 || width<=0 || height<=0)return false;
        const int maximum=std::min(limit,2048);
        const float scale=std::min({1.0f,float(maximum)/float(width),float(maximum)/float(height)});
        width=std::max(1,int(float(width)*scale));
        height=std::max(1,int(float(height)*scale));
        if(framebuffer && width==frameWidth && height==frameHeight)return true;
        release();
        GLint draw=0,read=0,texture=0,renderbuffer=0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture);
        glGetIntegerv(GL_RENDERBUFFER_BINDING,&renderbuffer);
        glGenFramebuffers(1,&framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
        glGenTextures(1,&colour);
        glBindTexture(GL_TEXTURE_2D,colour);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,colour,0);
        glGenRenderbuffers(1,&depthStencil);
        glBindRenderbuffer(GL_RENDERBUFFER,depthStencil);
        glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH24_STENCIL8,width,height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,depthStencil);
        const bool complete=framebuffer && colour && depthStencil &&
            glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
        glBindRenderbuffer(GL_RENDERBUFFER,GLuint(renderbuffer));
        glBindTexture(GL_TEXTURE_2D,GLuint(texture));
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,GLuint(draw));
        glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(read));
        if(!complete) {release();return false;}
        frameWidth=width;frameHeight=height;
        return true;
    }

    bool begin() {
        if(!framebuffer)return false;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&previousDraw);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&previousRead);
        glGetIntegerv(GL_VIEWPORT,previousViewport);
        glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
        glViewport(0,0,frameWidth,frameHeight);
        return true;
    }

    void end() {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,GLuint(previousDraw));
        glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(previousRead));
        glViewport(previousViewport[0],previousViewport[1],previousViewport[2],previousViewport[3]);
    }

    void release() {
        if(framebuffer)glDeleteFramebuffers(1,&framebuffer);
        if(colour)glDeleteTextures(1,&colour);
        if(depthStencil)glDeleteRenderbuffers(1,&depthStencil);
        framebuffer=colour=depthStencil=0;
        frameWidth=frameHeight=0;
    }

    GLuint texture() const {return colour;}
    int width() const {return frameWidth;}
    int height() const {return frameHeight;}

private:
    GLuint framebuffer=0,colour=0,depthStencil=0;
    int frameWidth=0,frameHeight=0;
    GLint previousDraw=0,previousRead=0,previousViewport[4]{};
};
