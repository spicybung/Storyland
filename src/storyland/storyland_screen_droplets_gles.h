#pragma once

#include "src/storyland/storyland_screen_droplets.h"
#include "src/graphics/storyland_ultra_droplet_geometry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class StorylandScreenDropletsGles {
public:
    void reset() { playback_.reset(); }

    void draw(bool enabled,float gameSeconds,std::uint32_t waterSerial,
        std::uint32_t bloodSerial,float waterStrength,float bloodStrength,
        const StorylandScreenDropletCamera& camera,const void* context,bool lightweight) {
        if(context!=context_) {
            context_=context;sceneTexture_=maskTexture_=program_=overlayProgram_=ultraProgram_=sceneFramebuffer_=0;
            textureWidth_=textureHeight_=0;
            reset();
        }
        if(!enabled) {
            playback_.advance(false,gameSeconds,waterSerial,bloodSerial,waterStrength,
                bloodStrength,camera,1,1);
            return;
        }
        if(!std::isfinite(gameSeconds)||!context)return;
        GLint viewport[4]{};
        glGetIntegerv(GL_VIEWPORT,viewport);
        const int width=viewport[2],height=viewport[3];
        if(width<=0||height<=0||width>8192||height>8192)return;
        playback_.advance(true,gameSeconds,waterSerial,bloodSerial,waterStrength,
            bloodStrength,camera,width,height);
        const auto& simulation=playback_.simulation();
        if(simulation.count()==0)return;

        const bool ultra=camera.ultraHigh&&!lightweight;
        GLuint& selectedProgram=lightweight?overlayProgram_:program_;
        if(!selectedProgram)selectedProgram=makeProgram(lightweight,false);
        if(!selectedProgram)return;
        if(ultra&&!ultraProgram_)ultraProgram_=makeProgram(false,true);

        struct Vertex {
            std::array<float,2> position,mask,scene;
            std::array<float,4> color;
        };
        std::vector<Vertex> vertices,waterVertices;
        vertices.reserve(simulation.count()*6);
        if(ultra&&ultraProgram_)waterVertices.reserve(simulation.count()*6);
        constexpr int order[6]={0,1,2,2,3,0};
        for(const auto& drop:simulation.droplets())if(drop.active&&drop.color[3]) {
            const auto quad=storylandScreenDropletQuad(drop,width,height);
            const std::array<float,4> color=lightweight?storylandScreenDropletOverlayColor(drop):
                std::array<float,4>{drop.color[0]/255.0f,drop.color[1]/255.0f,
                    drop.color[2]/255.0f,drop.color[3]/255.0f};
            const bool optical=ultra&&ultraProgram_&&!drop.blood;
            auto& destination=optical?waterVertices:vertices;
            std::array<StorylandScreenDropletVertex,4> trail{};
            if(optical&&storylandUltraDropletTrailQuad(drop,width,height,trail)) {
                auto trailColor=color;
                trailColor[3]*=.48f;
                for(const int index:order) {
                    const auto& point=trail[std::size_t(index)];
                    destination.push_back({{point.x,point.y},{point.maskU,point.maskV},
                        {point.sceneU,point.sceneV},trailColor});
                }
            }
            for(const int index:order) {
                const auto& point=quad[std::size_t(index)];
                destination.push_back({{point.x,point.y},{point.maskU,point.maskV},
                    optical?std::array<float,2>{point.x/float(width),1.0f-point.y/float(height)}:
                        std::array<float,2>{point.sceneU,point.sceneV},color});
            }
        }
        if(vertices.empty()&&waterVertices.empty())return;

        GLint oldProgram=0,oldActive=GL_TEXTURE0,unpackBuffer=0,samples=0;
        GLint oldReadFramebuffer=0,oldDrawFramebuffer=0,drawBuffer=GL_BACK;
        GLint unpackAlignment=4,unpackRowLength=0,unpackSkipRows=0,unpackSkipPixels=0;
        glGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);
        glGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);
        glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&unpackBuffer);
        glGetIntegerv(GL_SAMPLES,&samples);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&oldReadFramebuffer);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&oldDrawFramebuffer);
        glGetIntegerv(GL_DRAW_BUFFER0,&drawBuffer);
        glGetIntegerv(GL_UNPACK_ALIGNMENT,&unpackAlignment);
        glGetIntegerv(GL_UNPACK_ROW_LENGTH,&unpackRowLength);
        glGetIntegerv(GL_UNPACK_SKIP_ROWS,&unpackSkipRows);
        glGetIntegerv(GL_UNPACK_SKIP_PIXELS,&unpackSkipPixels);
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        glPushClientAttrib(GL_CLIENT_VERTEX_ARRAY_BIT);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS,0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);

        glActiveTexture(GL_TEXTURE0);
        if(!maskTexture_||!glIsTexture(maskTexture_)) {
            const auto pixels=storylandScreenDropletMask();
            glGenTextures(1,&maskTexture_);glBindTexture(GL_TEXTURE_2D,maskTexture_);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,64,64,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        } else glBindTexture(GL_TEXTURE_2D,maskTexture_);

        bool sceneReady=true;
        if(!lightweight) {
            // Read the color attachment that is actually being drawn, even
            // when the caller has a different read framebuffer/attachment.
            glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(oldDrawFramebuffer));
            GLint previousDrawReadBuffer=GL_NONE;
            glGetIntegerv(GL_READ_BUFFER,&previousDrawReadBuffer);
            if(drawBuffer==GL_NONE)sceneReady=false;
            else if(drawBuffer!=previousDrawReadBuffer)glReadBuffer(GLenum(drawBuffer));
            glActiveTexture(GL_TEXTURE1);
            if(!sceneTexture_||!glIsTexture(sceneTexture_)) {
                glGenTextures(1,&sceneTexture_);textureWidth_=textureHeight_=0;
            }
            glBindTexture(GL_TEXTURE_2D,sceneTexture_);
            if(width!=textureWidth_||height!=textureHeight_) {
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
                glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
                textureWidth_=width;textureHeight_=height;
            }
            if(samples>1) {
                if(!sceneFramebuffer_)glGenFramebuffers(1,&sceneFramebuffer_);
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER,sceneFramebuffer_);
                glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,
                    GL_TEXTURE_2D,sceneTexture_,0);
                sceneReady=sceneReady&&sceneFramebuffer_&&
                    glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
                if(sceneReady) {
                    glDisable(GL_SCISSOR_TEST);
                    glBlitFramebuffer(viewport[0],viewport[1],viewport[0]+width,viewport[1]+height,
                        0,0,width,height,GL_COLOR_BUFFER_BIT,GL_NEAREST);
                }
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER,GLuint(oldDrawFramebuffer));
            } else {
                if(sceneReady)glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],width,height);
            }
            if(drawBuffer!=previousDrawReadBuffer&&drawBuffer!=GL_NONE)
                glReadBuffer(GLenum(previousDrawReadBuffer));
            glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(oldReadFramebuffer));
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT,unpackAlignment);
        glPixelStorei(GL_UNPACK_ROW_LENGTH,unpackRowLength);
        glPixelStorei(GL_UNPACK_SKIP_ROWS,unpackSkipRows);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS,unpackSkipPixels);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,GLuint(unpackBuffer));

        if(!sceneReady) {
            glPopClientAttrib();glPopAttrib();glActiveTexture(GLenum(oldActive));
            return;
        }

        glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);glDisable(GL_LIGHTING);glDisable(GL_FOG);
        glDisable(GL_ALPHA_TEST);glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glEnable(GL_BLEND);glBlendEquation(GL_FUNC_ADD);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
        glOrtho(0.0,width,height,0.0,-1.0,1.0);
        glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
        const auto drawVertices=[&](GLuint activeProgram,const std::vector<Vertex>& batch,bool overlay) {
            if(batch.empty())return;
            glUseProgram(activeProgram);
            glUniform1i(glGetUniformLocation(activeProgram,"dropletMask"),0);
            if(!overlay)glUniform1i(glGetUniformLocation(activeProgram,"sceneTexture"),1);
            glDisableClientState(GL_NORMAL_ARRAY);
            glEnableClientState(GL_VERTEX_ARRAY);
            glVertexPointer(2,GL_FLOAT,sizeof(Vertex),&batch[0].position);
            glEnableClientState(GL_COLOR_ARRAY);
            glColorPointer(4,GL_FLOAT,sizeof(Vertex),&batch[0].color);
            glClientActiveTexture(GL_TEXTURE0);glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            glTexCoordPointer(2,GL_FLOAT,sizeof(Vertex),&batch[0].mask);
            glClientActiveTexture(GL_TEXTURE1);
            if(overlay)glDisableClientState(GL_TEXTURE_COORD_ARRAY);
            else {glEnableClientState(GL_TEXTURE_COORD_ARRAY);
                glTexCoordPointer(2,GL_FLOAT,sizeof(Vertex),&batch[0].scene);}
            glClientActiveTexture(GL_TEXTURE2);glDisableClientState(GL_TEXTURE_COORD_ARRAY);
            glDrawArrays(GL_TRIANGLES,0,GLsizei(batch.size()));
        };
        // Water samples a captured copy of the scene; blood keeps its original texture path.
        drawVertices(ultraProgram_,waterVertices,false);
        drawVertices(selectedProgram,vertices,lightweight);
        glMatrixMode(GL_MODELVIEW);glPopMatrix();
        glMatrixMode(GL_PROJECTION);glPopMatrix();
        glUseProgram(GLuint(oldProgram));
        glPopClientAttrib();
        glPopAttrib();
        glActiveTexture(GLenum(oldActive));
    }

    void release(const void* currentContext) {
        if(currentContext&&currentContext==context_) {
            if(sceneTexture_)glDeleteTextures(1,&sceneTexture_);
            if(maskTexture_)glDeleteTextures(1,&maskTexture_);
            if(program_)glDeleteProgram(program_);
            if(overlayProgram_)glDeleteProgram(overlayProgram_);
            if(ultraProgram_)glDeleteProgram(ultraProgram_);
            if(sceneFramebuffer_)glDeleteFramebuffers(1,&sceneFramebuffer_);
        }
        sceneTexture_=maskTexture_=program_=overlayProgram_=ultraProgram_=sceneFramebuffer_=0;
        textureWidth_=textureHeight_=0;context_=nullptr;reset();
    }

    std::size_t count() const { return playback_.simulation().count(); }

private:
    static GLuint compile(GLenum type,const char* source) {
        const std::string translated=storylandAndroidShader(source,type==GL_VERTEX_SHADER);
        const char* text=translated.c_str();
        const GLuint shader=glCreateShader(type);
        if(!shader)return 0;
        glShaderSource(shader,1,&text,nullptr);glCompileShader(shader);
        GLint valid=0;glGetShaderiv(shader,GL_COMPILE_STATUS,&valid);
        if(!valid){glDeleteShader(shader);return 0;}
        return shader;
    }

    static GLuint makeProgram(bool lightweight,bool ultra) {
        constexpr const char* vertex=R"GLSL(#version 120
varying vec2 maskUv,sceneUv;
varying vec4 tint;
void main(){gl_Position=gl_ModelViewProjectionMatrix*gl_Vertex;
    maskUv=gl_MultiTexCoord0.xy;sceneUv=gl_MultiTexCoord1.xy;tint=gl_Color;}
)GLSL";
        constexpr const char* fragment=R"GLSL(#version 120
uniform sampler2D dropletMask,sceneTexture;
varying vec2 maskUv,sceneUv;
varying vec4 tint;
void main(){gl_FragColor=texture2D(dropletMask,maskUv)*texture2D(sceneTexture,sceneUv)*tint;}
)GLSL";
        constexpr const char* overlayFragment=R"GLSL(#version 120
uniform sampler2D dropletMask;
varying vec2 maskUv;
varying vec4 tint;
void main(){gl_FragColor=texture2D(dropletMask,maskUv)*tint;}
)GLSL";
        constexpr const char* ultraFragment=R"GLSL(#version 120
uniform sampler2D sceneTexture;
varying vec2 maskUv,sceneUv;
varying vec4 tint;
void main() {
 vec2 p=maskUv*2.0-1.0;
 float radiusSquared=dot(p,p);
 float coverage=1.0-smoothstep(.86,1.0,radiusSquared);
 if(coverage<=0.0)discard;
 float height=sqrt(max(0.0,1.0-radiusSquared));
 vec2 bend=vec2(-p.x,p.y)*(.0065*height);
 vec3 refracted=texture2D(sceneTexture,clamp(sceneUv+bend,vec2(.001),vec2(.999))).rgb;
 float edge=pow(1.0-height,3.0);
 float glint=pow(max(0.0,1.0-length((p-vec2(-.32,-.42))*vec2(1.3,1.8))),5.0);
 float reflection=pow(max(0.0,1.0-length((p-vec2(-.25,-.35))*vec2(1.0,1.4))),2.0);
 vec3 color=refracted*(1.0-.20*edge)+vec3(.28,.30,.31)*glint+
            vec3(.035,.043,.05)*reflection+vec3(.018,.023,.025)*edge;
 gl_FragColor=vec4(clamp(color,0.0,1.0),tint.a*coverage);
}
)GLSL";
        const GLuint vs=compile(GL_VERTEX_SHADER,vertex),
            fs=compile(GL_FRAGMENT_SHADER,lightweight?overlayFragment:ultra?ultraFragment:fragment);
        if(!vs||!fs){if(vs)glDeleteShader(vs);if(fs)glDeleteShader(fs);return 0;}
        const GLuint program=glCreateProgram();
        if(!program){glDeleteShader(vs);glDeleteShader(fs);return 0;}
        glAttachShader(program,vs);glAttachShader(program,fs);glLinkProgram(program);
        glDeleteShader(vs);glDeleteShader(fs);
        GLint valid=0;glGetProgramiv(program,GL_LINK_STATUS,&valid);
        if(!valid){glDeleteProgram(program);return 0;}
        return program;
    }

    StorylandScreenDropletPlayback playback_;
    const void* context_=nullptr;
    GLuint sceneTexture_=0,maskTexture_=0,program_=0,overlayProgram_=0,ultraProgram_=0,sceneFramebuffer_=0;
    int textureWidth_=0,textureHeight_=0;
};
