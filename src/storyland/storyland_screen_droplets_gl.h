#pragma once

#include "src/storyland/storyland_screen_droplets.h"
#include "src/graphics/storyland_ultra_droplet_geometry.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef GL_TEXTURE0
#define GL_TEXTURE0 0x84C0
#endif
#ifndef GL_TEXTURE1
#define GL_TEXTURE1 0x84C1
#endif
#ifndef GL_ACTIVE_TEXTURE
#define GL_ACTIVE_TEXTURE 0x84E0
#endif
#ifndef GL_MAX_TEXTURE_UNITS
#define GL_MAX_TEXTURE_UNITS 0x84E2
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_CURRENT_PROGRAM
#define GL_CURRENT_PROGRAM 0x8B8D
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#endif
#ifndef GL_READ_FRAMEBUFFER
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_READ_FRAMEBUFFER_BINDING 0x8CAA
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#endif
#ifndef GL_SAMPLES
#define GL_SAMPLES 0x80A9
#endif

class StorylandScreenDropletsGl {
public:
    void reset() {playback_.reset();}

    template<class ActiveTexture,class MultiTexCoord>
    void draw(bool enabled,float gameSeconds,std::uint32_t waterSerial,
        std::uint32_t bloodSerial,float waterStrength,float bloodStrength,
        const StorylandScreenDropletCamera& camera,const void* context,
        ActiveTexture activeTexture,MultiTexCoord multiTexCoord,bool lightweight=false,
        void* (*getProc)(const char*)=nullptr) {
        if(context!=context_) {
            context_=context;sceneTexture_=maskTexture_=0;
            program_=sceneFramebuffer_=0;api_={};attempted_=false;
            textureWidth_=textureHeight_=0;
            reset();
        }
        if(!enabled) {
            playback_.advance(false,gameSeconds,waterSerial,bloodSerial,waterStrength,
                bloodStrength,camera,1,1);
            return;
        }
        if(!std::isfinite(gameSeconds)||!context||!activeTexture||!multiTexCoord)return;
        GLint viewport[4]{};
        glGetIntegerv(GL_VIEWPORT,viewport);
        const int width=viewport[2],height=viewport[3];
        if(width<=0||height<=0||width>8192||height>8192)return;
        playback_.advance(true,gameSeconds,waterSerial,bloodSerial,waterStrength,
            bloodStrength,camera,width,height);
        const auto& simulation=playback_.simulation();
        if(simulation.count()==0)return;

        bool optical=camera.ultraHigh&&!lightweight&&getProc&&ensureProgram(getProc);
        GLint oldProgram=0;
        if(optical)glGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);

        GLint previousActive=GL_TEXTURE0,previousMatrix=GL_MODELVIEW,textureUnits=0;
        glGetIntegerv(GL_ACTIVE_TEXTURE,&previousActive);
        glGetIntegerv(GL_MATRIX_MODE,&previousMatrix);
        glGetIntegerv(GL_MAX_TEXTURE_UNITS,&textureUnits);
        if(textureUnits<(lightweight?1:2))return;
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        for(int unit=0;unit<std::min(textureUnits,32);++unit) {
            activeTexture(GL_TEXTURE0+unit);
            glDisable(GL_TEXTURE_1D);glDisable(GL_TEXTURE_2D);
            glDisable(GL_TEXTURE_GEN_S);glDisable(GL_TEXTURE_GEN_T);
            glDisable(GL_TEXTURE_GEN_R);glDisable(GL_TEXTURE_GEN_Q);
#ifdef GL_TEXTURE_3D
            glDisable(GL_TEXTURE_3D);
#endif
#ifdef GL_TEXTURE_CUBE_MAP
            glDisable(GL_TEXTURE_CUBE_MAP);
#endif
#ifdef GL_TEXTURE_RECTANGLE
            glDisable(GL_TEXTURE_RECTANGLE);
#endif
        }
        activeTexture(GL_TEXTURE0);
        glEnable(GL_TEXTURE_2D);
        if(!maskTexture_||!glIsTexture(maskTexture_)) {
            const auto pixels=storylandScreenDropletMask();
            glGenTextures(1,&maskTexture_);glBindTexture(GL_TEXTURE_2D,maskTexture_);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
            glPixelStorei(GL_UNPACK_ALIGNMENT,1);
            glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
            glPixelStorei(GL_UNPACK_SKIP_ROWS,0);
            glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,64,64,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            glPopClientAttrib();
        } else glBindTexture(GL_TEXTURE_2D,maskTexture_);
        glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
        glMatrixMode(GL_TEXTURE);glPushMatrix();glLoadIdentity();

        if(!lightweight) {
            activeTexture(GL_TEXTURE1);
            glEnable(GL_TEXTURE_2D);
            if(!sceneTexture_||!glIsTexture(sceneTexture_)) {
                glGenTextures(1,&sceneTexture_);textureWidth_=textureHeight_=0;
            }
            glBindTexture(GL_TEXTURE_2D,sceneTexture_);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            if(width!=textureWidth_||height!=textureHeight_) {
                glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
                textureWidth_=width;textureHeight_=height;
            }
            if(optical&&!captureScene(viewport,width,height)) {
                // A failed resolve must not draw a stale or unrelated scene.
                activeTexture(GL_TEXTURE0);glMatrixMode(GL_TEXTURE);glPopMatrix();
                glPopAttrib();activeTexture(GLenum(previousActive));glMatrixMode(GLenum(previousMatrix));
                return;
            } else if(!optical) glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],width,height);
            glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE);
            glMatrixMode(GL_TEXTURE);glPushMatrix();glLoadIdentity();
        }

        glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);glDisable(GL_LIGHTING);glDisable(GL_FOG);
        glDisable(GL_ALPHA_TEST);glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
        glOrtho(0.0,width,height,0.0,-1.0,1.0);
        glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
        constexpr int order[6]={0,1,2,2,3,0};
        if(optical) {
            api_.useProgram(program_);
            api_.uniform1i(api_.getUniformLocation(program_,"sceneTexture"),1);
            glBegin(GL_TRIANGLES);
            for(const auto& drop:simulation.droplets())if(drop.active&&drop.color[3]&&!drop.blood) {
                const float scale=float(height)/480.0f;
                const float half=std::max(.5f,.5f*drop.size*scale);
                const float alpha=float(drop.color[3])/255.0f;
                const float length=std::hypot(drop.velocityX,drop.velocityY);
                const float flowX=length>.001f?drop.velocityX/length:0.0f;
                const float flowY=length>.001f?drop.velocityY/length:1.0f;
                // The tail is a thinner, softer lens behind the moving bead.
                std::array<StorylandScreenDropletVertex,4> tail{};
                if(storylandUltraDropletTrailQuad(drop,width,height,tail)) {
                    glColor4f(std::min(1.0f,half*.2f/float(width)),
                        std::min(1.0f,half*.2f/float(height)),0.0f,alpha*.24f);
                    for(int index:order) {
                        const auto& point=tail[size_t(index)];
                        multiTexCoord(GL_TEXTURE0,point.maskU,point.maskV);
                        multiTexCoord(GL_TEXTURE1,point.sceneU,point.sceneV);
                        glVertex2f(point.x,point.y);
                    }
                }
                emitOpticalQuad(drop.x,drop.y,half,half*(1.0f+std::min(length/450.0f,.5f)),
                    flowX,flowY,width,height,alpha,multiTexCoord);
            }
            glEnd();
            api_.useProgram(0);
        }
        glBegin(GL_TRIANGLES);
        for(const auto& drop:simulation.droplets())if(drop.active&&drop.color[3]&&(!optical||drop.blood)) {
            const auto vertices=storylandScreenDropletQuad(drop,width,height);
            if(lightweight) {
                const auto color=storylandScreenDropletOverlayColor(drop);
                glColor4f(color[0],color[1],color[2],color[3]);
            } else glColor4ub(drop.color[0],drop.color[1],drop.color[2],drop.color[3]);
            for(int index:order) {
                const auto& vertex=vertices[std::size_t(index)];
                multiTexCoord(GL_TEXTURE0,vertex.maskU,vertex.maskV);
                if(!lightweight)multiTexCoord(GL_TEXTURE1,vertex.sceneU,vertex.sceneV);
                glVertex2f(vertex.x,vertex.y);
            }
        }
        glEnd();
        if(optical)api_.useProgram(GLuint(oldProgram));
        glMatrixMode(GL_MODELVIEW);glPopMatrix();
        glMatrixMode(GL_PROJECTION);glPopMatrix();
        if(!lightweight) {activeTexture(GL_TEXTURE1);glMatrixMode(GL_TEXTURE);glPopMatrix();}
        activeTexture(GL_TEXTURE0);glMatrixMode(GL_TEXTURE);glPopMatrix();
        glPopAttrib();
        activeTexture(GLenum(previousActive));glMatrixMode(GLenum(previousMatrix));
    }

    void release(const void* currentContext) {
        if(currentContext&&currentContext==context_) {
            if(sceneTexture_)glDeleteTextures(1,&sceneTexture_);
            if(maskTexture_)glDeleteTextures(1,&maskTexture_);
            if(program_&&api_.deleteProgram)api_.deleteProgram(program_);
            if(sceneFramebuffer_&&api_.deleteFramebuffers)api_.deleteFramebuffers(1,&sceneFramebuffer_);
        }
        sceneTexture_=maskTexture_=0;textureWidth_=textureHeight_=0;
        program_=sceneFramebuffer_=0;api_={};attempted_=false;context_=nullptr;reset();
    }

    std::size_t count() const {return playback_.simulation().count();}

private:
    struct Api {
        GLuint (APIENTRY *createShader)(GLenum)=nullptr;
        void (APIENTRY *shaderSource)(GLuint,GLsizei,const char* const*,const GLint*)=nullptr;
        void (APIENTRY *compileShader)(GLuint)=nullptr;
        void (APIENTRY *getShaderiv)(GLuint,GLenum,GLint*)=nullptr;
        void (APIENTRY *deleteShader)(GLuint)=nullptr;
        GLuint (APIENTRY *createProgram)()=nullptr;
        void (APIENTRY *attachShader)(GLuint,GLuint)=nullptr;
        void (APIENTRY *linkProgram)(GLuint)=nullptr;
        void (APIENTRY *getProgramiv)(GLuint,GLenum,GLint*)=nullptr;
        void (APIENTRY *deleteProgram)(GLuint)=nullptr;
        void (APIENTRY *useProgram)(GLuint)=nullptr;
        GLint (APIENTRY *getUniformLocation)(GLuint,const char*)=nullptr;
        void (APIENTRY *uniform1i)(GLint,GLint)=nullptr;
        void (APIENTRY *bindFramebuffer)(GLenum,GLuint)=nullptr;
        void (APIENTRY *genFramebuffers)(GLsizei,GLuint*)=nullptr;
        void (APIENTRY *deleteFramebuffers)(GLsizei,const GLuint*)=nullptr;
        void (APIENTRY *framebufferTexture2D)(GLenum,GLenum,GLenum,GLuint,GLint)=nullptr;
        GLenum (APIENTRY *checkFramebufferStatus)(GLenum)=nullptr;
        void (APIENTRY *blitFramebuffer)(GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLbitfield,GLenum)=nullptr;
    };

    bool ensureProgram(void* (*getProc)(const char*)) {
        if(program_)return true;
        if(attempted_||!getProc)return false;
        attempted_=true;
#define STORYLAND_DROP_PROC(member,name) api_.member=reinterpret_cast<decltype(api_.member)>(getProc(name))
        STORYLAND_DROP_PROC(createShader,"glCreateShader");
        STORYLAND_DROP_PROC(shaderSource,"glShaderSource");
        STORYLAND_DROP_PROC(compileShader,"glCompileShader");
        STORYLAND_DROP_PROC(getShaderiv,"glGetShaderiv");
        STORYLAND_DROP_PROC(deleteShader,"glDeleteShader");
        STORYLAND_DROP_PROC(createProgram,"glCreateProgram");
        STORYLAND_DROP_PROC(attachShader,"glAttachShader");
        STORYLAND_DROP_PROC(linkProgram,"glLinkProgram");
        STORYLAND_DROP_PROC(getProgramiv,"glGetProgramiv");
        STORYLAND_DROP_PROC(deleteProgram,"glDeleteProgram");
        STORYLAND_DROP_PROC(useProgram,"glUseProgram");
        STORYLAND_DROP_PROC(getUniformLocation,"glGetUniformLocation");
        STORYLAND_DROP_PROC(uniform1i,"glUniform1i");
        STORYLAND_DROP_PROC(bindFramebuffer,"glBindFramebuffer");
        STORYLAND_DROP_PROC(genFramebuffers,"glGenFramebuffers");
        STORYLAND_DROP_PROC(deleteFramebuffers,"glDeleteFramebuffers");
        STORYLAND_DROP_PROC(framebufferTexture2D,"glFramebufferTexture2D");
        STORYLAND_DROP_PROC(checkFramebufferStatus,"glCheckFramebufferStatus");
        STORYLAND_DROP_PROC(blitFramebuffer,"glBlitFramebuffer");
#undef STORYLAND_DROP_PROC
        if(!api_.createShader||!api_.shaderSource||!api_.compileShader||!api_.getShaderiv||
           !api_.deleteShader||!api_.createProgram||!api_.attachShader||!api_.linkProgram||
           !api_.getProgramiv||!api_.deleteProgram||!api_.useProgram||
           !api_.getUniformLocation||!api_.uniform1i)return false;
        constexpr const char* vertex=R"GLSL(#version 120
varying vec2 dropletUv,sceneUv;
varying vec4 optical;
void main() {
 gl_Position=gl_ModelViewProjectionMatrix*gl_Vertex;
 dropletUv=gl_MultiTexCoord0.xy;
 sceneUv=gl_MultiTexCoord1.xy;
 optical=gl_Color;
}
)GLSL";
        constexpr const char* fragment=R"GLSL(#version 120
uniform sampler2D sceneTexture;
varying vec2 dropletUv,sceneUv;
varying vec4 optical;
void main() {
 vec2 p=dropletUv*2.0-1.0;
 float squared=dot(p,p);
 float coverage=1.0-smoothstep(.86,1.0,squared);
 if(coverage<=0.0)discard;
 float height=sqrt(max(1.0-squared,0.0));
 // A rounded water bead bends the scene toward its center; the scene copy
 // is distinct from the active framebuffer so sampling never feeds back.
 // Derivatives transform the bead's local coordinates into framebuffer space,
 // including the direction of motion and OpenGL's upward-pointing Y axis.
 vec2 gradient=vec2(dot(p,dFdx(dropletUv)),dot(p,dFdy(dropletUv)));
 vec2 direction=gradient*inversesqrt(max(dot(gradient,gradient),1e-12));
 vec2 refraction=-direction*optical.rg*sqrt(squared)*(.30+.30*(1.0-height));
 vec3 scene=texture2D(sceneTexture,clamp(sceneUv+refraction,vec2(.00001),vec2(.99999))).rgb;
 float edge=pow(1.0-height,3.0);
 float glint=pow(max(0.0,1.0-length((p-vec2(-.32+optical.b*.10,-.42))*vec2(1.3,1.8))),5.0);
 float softReflection=pow(max(0.0,1.0-length((p-vec2(-.25,-.35))*vec2(1.0,1.4))),2.0);
 vec3 color=scene*(1.0-.20*edge)+vec3(.28,.30,.31)*glint+
            vec3(.035,.043,.05)*softReflection+vec3(.018,.023,.025)*edge;
 gl_FragColor=vec4(clamp(color,0.0,1.0),optical.a*coverage);
}
)GLSL";
        const auto compile=[&](GLenum type,const char* text) {
            const GLuint shader=api_.createShader(type);
            if(!shader)return GLuint(0);
            api_.shaderSource(shader,1,&text,nullptr);api_.compileShader(shader);
            GLint ok=0;api_.getShaderiv(shader,GL_COMPILE_STATUS,&ok);
            if(!ok){api_.deleteShader(shader);return GLuint(0);}return shader;
        };
        const GLuint vs=compile(GL_VERTEX_SHADER,vertex),fs=compile(GL_FRAGMENT_SHADER,fragment);
        if(!vs||!fs){if(vs)api_.deleteShader(vs);if(fs)api_.deleteShader(fs);return false;}
        program_=api_.createProgram();
        if(program_){api_.attachShader(program_,vs);api_.attachShader(program_,fs);api_.linkProgram(program_);}
        api_.deleteShader(vs);api_.deleteShader(fs);
        GLint linked=0;if(program_)api_.getProgramiv(program_,GL_LINK_STATUS,&linked);
        if(!linked){if(program_)api_.deleteProgram(program_);program_=0;}
        return program_!=0;
    }

    bool captureScene(const GLint* viewport,int width,int height) {
        const char* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
        int major=0,minor=0;if(version)std::sscanf(version,"%d.%d",&major,&minor);
        bool split=major>=3;
        if(!split){
            const char* extensions=reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
            const char* found=extensions?std::strstr(extensions,"GL_ARB_framebuffer_object"):nullptr;
            constexpr size_t length=sizeof("GL_ARB_framebuffer_object")-1;
            split=found&&(found==extensions||found[-1]==' ')&&(found[length]=='\0'||found[length]==' ');
        }
        split=split&&api_.bindFramebuffer;
        GLint readFramebuffer=0,drawFramebuffer=0,oldReadBuffer=GL_NONE,drawBuffer=GL_NONE,samples=0;
        if(split){
            glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&readFramebuffer);
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&drawFramebuffer);
            api_.bindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(drawFramebuffer));
        }
        glGetIntegerv(GL_READ_BUFFER,&oldReadBuffer);glGetIntegerv(GL_DRAW_BUFFER,&drawBuffer);
        if(drawBuffer!=GL_NONE&&oldReadBuffer!=drawBuffer)glReadBuffer(GLenum(drawBuffer));
        glGetIntegerv(GL_SAMPLES,&samples);
        bool copied=drawBuffer!=GL_NONE;
        if(copied&&samples>1){
            copied=split&&api_.genFramebuffers&&api_.framebufferTexture2D&&api_.checkFramebufferStatus&&
                api_.blitFramebuffer&&api_.deleteFramebuffers;
            if(copied){
                if(!sceneFramebuffer_)api_.genFramebuffers(1,&sceneFramebuffer_);
                api_.bindFramebuffer(GL_DRAW_FRAMEBUFFER,sceneFramebuffer_);
                api_.framebufferTexture2D(GL_DRAW_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,sceneTexture_,0);
                copied=sceneFramebuffer_&&api_.checkFramebufferStatus(GL_DRAW_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
                if(copied){
                    glDisable(GL_SCISSOR_TEST);
                    api_.blitFramebuffer(viewport[0],viewport[1],viewport[0]+width,viewport[1]+height,
                        0,0,width,height,GL_COLOR_BUFFER_BIT,GL_NEAREST);
                }
                api_.bindFramebuffer(GL_DRAW_FRAMEBUFFER,GLuint(drawFramebuffer));
            }
        } else if(copied)glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],width,height);
        if(drawBuffer!=GL_NONE&&oldReadBuffer!=drawBuffer)glReadBuffer(GLenum(oldReadBuffer));
        if(split)api_.bindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(readFramebuffer));
        return copied&&glGetError()==GL_NO_ERROR;
    }

    template<class MultiTexCoord>
    static void emitOpticalQuad(float x,float y,float halfWidth,float halfLength,float flowX,float flowY,
        int width,int height,float alpha,MultiTexCoord multiTexCoord) {
        constexpr float corners[4][2]={{-1,-1},{-1,1},{1,1},{1,-1}};
        constexpr int order[6]={0,1,2,2,3,0};
        const float acrossX=flowY,acrossY=-flowX;
        // Encode normalized lens extent in RGB; alpha remains the bead opacity.
        const float glintVariation=std::fmod(std::abs(x*.618f+y*.381f),1.0f);
        glColor4f(std::min(1.0f,halfWidth/float(width)),std::min(1.0f,halfLength/float(height)),glintVariation,alpha);
        for(int index:order){
            const float u=corners[index][0],v=corners[index][1];
            const float px=x+acrossX*halfWidth*u+flowX*halfLength*v;
            const float py=y+acrossY*halfWidth*u+flowY*halfLength*v;
            multiTexCoord(GL_TEXTURE0,(u+1.0f)*.5f,(v+1.0f)*.5f);
            multiTexCoord(GL_TEXTURE1,px/float(width),1.0f-py/float(height));
            glVertex2f(px,py);
        }
    }

    StorylandScreenDropletPlayback playback_;
    const void* context_=nullptr;
    GLuint sceneTexture_=0,maskTexture_=0;
    GLuint program_=0,sceneFramebuffer_=0;
    Api api_{};
    bool attempted_=false;
    int textureWidth_=0,textureHeight_=0;
};
