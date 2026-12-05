#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#ifndef GL_READ_FRAMEBUFFER
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#endif
#ifndef GL_READ_FRAMEBUFFER_BINDING
#define GL_READ_FRAMEBUFFER_BINDING 0x8CAA
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#endif

struct StorylandAeroLocalVolumeLight {
    std::array<float,3> position{},color{};
    float radius=0;
};

struct StorylandAeroLocalVolumeSelection {
    static constexpr unsigned Maximum=8;
    std::array<StorylandAeroLocalVolumeLight,Maximum> lights{};
    std::array<float,Maximum> scores{};
    unsigned count=0;

    void add(const std::array<float,3>& position,const std::array<float,3>& color,
        float radius,const std::array<float,3>& camera) {
        if(!std::isfinite(radius)||radius<=0)return;
        for(unsigned axis=0;axis<3;++axis)
            if(!std::isfinite(position[axis])||!std::isfinite(color[axis])||!std::isfinite(camera[axis]))return;
        const float luminance=.299f*std::max(color[0],0.0f)+.587f*std::max(color[1],0.0f)+
            .114f*std::max(color[2],0.0f);
        if(luminance<=0)return;
        const float x=position[0]-camera[0],y=position[1]-camera[1],z=position[2]-camera[2];
        const float range=radius*radius;
        const float score=luminance*range/std::max(range*.16f,x*x+y*y+z*z);
        if(!std::isfinite(score))return;
        unsigned index=count;
        if(count<Maximum)++count;
        else {
            index=unsigned(std::min_element(scores.begin(),scores.end())-scores.begin());
            if(score<=scores[index])return;
        }
        lights[index]={position,color,radius};scores[index]=score;
    }
};

inline constexpr const char* StorylandAeroLocalVolumeVertex=R"GLSL(#version 120
varying vec2 uv;
void main(){gl_Position=gl_Vertex;uv=gl_MultiTexCoord0.xy;}
)GLSL";

// Sixteen depth slices are stored as a four-by-four atlas. Each texel is one
// frustum voxel containing illumination from nearby sources at its center.
inline constexpr const char* StorylandAeroLocalVolumeFroxel=R"GLSL(#version 120
uniform mat4 inverseProjection;
uniform int lightCount;
uniform vec3 lightPosition[8],lightColor[8],lightRange[8];
uniform vec2 gridSize;
uniform float nearDistance,farDistance;
void main(){
 vec2 pixel=floor(gl_FragCoord.xy);
 vec2 tile=floor(pixel/gridSize);
 float slice=tile.x+tile.y*4.0;
 vec2 cell=mod(pixel,gridSize);
 vec2 uv=(cell+vec2(.5))/gridSize;
 vec4 projected=inverseProjection*vec4(uv*2.0-1.0,1.0,1.0);
 if(abs(projected.w)<.000001){gl_FragColor=vec4(0.0);return;}
 vec3 endpoint=projected.xyz/projected.w;
 float endpointLength=length(endpoint);
 if(endpointLength<.000001){gl_FragColor=vec4(0.0);return;}
 float distance=nearDistance*pow(farDistance/nearDistance,(slice+.5)/16.0);
 vec3 position=endpoint*(distance/endpointLength);
 vec3 radiance=vec3(0.0);
 for(int light=0;light<8;++light){
  if(light>=lightCount)break;
  float radius=lightRange[light].x;
  if(radius<=.0001)continue;
  float attenuation=max(1.0-length(position-lightPosition[light])/radius,0.0);
  radiance+=max(lightColor[light],vec3(0.0))*attenuation*attenuation*.125;
 }
 gl_FragColor=vec4(radiance,1.0);
}
)GLSL";

inline constexpr const char* StorylandAeroLocalVolumeIntegrate=R"GLSL(#version 120
uniform sampler2D volumeTexture,sceneDepth;
uniform mat4 inverseProjection;
uniform vec2 gridSize;
uniform float nearDistance,farDistance,worldPerEye;
varying vec2 uv;
void main(){
 float depth=texture2D(sceneDepth,uv).r;
 vec4 endpoint=inverseProjection*vec4(uv*2.0-1.0,depth*2.0-1.0,1.0);
 if(abs(endpoint.w)<.000001){gl_FragColor=vec4(0.0);return;}
 float sceneDistance=length(endpoint.xyz/endpoint.w);
 if(sceneDistance<=nearDistance){gl_FragColor=vec4(0.0);return;}
 vec3 total=vec3(0.0);
 float ratio=farDistance/nearDistance;
 vec2 inner=clamp(uv,.5/gridSize,vec2(1.0)-.5/gridSize);
 for(int index=0;index<16;++index){
  float slice=float(index);
  float first=nearDistance*pow(ratio,slice/16.0);
  float last=min(sceneDistance,nearDistance*pow(ratio,(slice+1.0)/16.0));
  if(last<=first)break;
  vec2 tile=vec2(mod(slice,4.0),floor(slice/4.0));
  vec2 sampleUv=(tile+inner)*.25;
  vec3 radiance=texture2D(volumeTexture,sampleUv).rgb*8.0;
  float lengthWorld=(last-first)*worldPerEye;
  float transmittance=exp(-.02*first*worldPerEye);
  total+=radiance*(lengthWorld*.035*transmittance);
 }
 gl_FragColor=vec4(total,0.0);
}
)GLSL";

inline constexpr const char* StorylandAeroLocalVolumeComposite=R"GLSL(#version 120
uniform sampler2D volumeTexture;
varying vec2 uv;
void main(){gl_FragColor=vec4(texture2D(volumeTexture,uv).rgb,0.0);}
)GLSL";

class StorylandAeroLocalVolumeGl {
public:
    static constexpr unsigned MaxLights=StorylandAeroLocalVolumeSelection::Maximum;
    bool draw(const std::array<StorylandAeroLocalVolumeLight,MaxLights>& lights,unsigned count,
        GLuint depth,int width,int height,const float* projection,const float* view,const void* context) {
        if(!count||count>MaxLights||!depth||width<=0||height<=0||!projection||!view||!context)return false;
#ifdef _WIN32
        // Windows exposes only OpenGL 1.1 symbols directly. The host loads the
        // shader entry points for the active context before this pass runs.
        if(!pglUniform2f)return false;
#endif
        if(context!=currentContext){
            currentContext=context;
            froxelProgram=compile(StorylandAeroLocalVolumeFroxel);
            integrateProgram=compile(StorylandAeroLocalVolumeIntegrate);
            compositeProgram=compile(StorylandAeroLocalVolumeComposite);
            framebuffer=texture=atlas=0;targetWidth=targetHeight=gridWidth=gridHeight=0;
        }
        if(!froxelProgram||!integrateProgram||!compositeProgram)return false;
        float inverseProjection[16];
        if(!inverseMatrix(projection,inverseProjection))return false;
        const float scale=std::hypot(view[0],view[1],view[2]);
        if(!std::isfinite(scale)||scale<.0001f)return false;
        GLint viewport[4]{};glGetIntegerv(GL_VIEWPORT,viewport);
        if(viewport[2]!=width||viewport[3]!=height)return false;
        GLint oldProgram=0,oldActive=0,oldTextures[2]{},oldUnpack=0,scissor[4]{};
        glGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);glGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);
#ifdef __ANDROID__
        GLint oldFramebuffer=0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING,&oldFramebuffer);
#else
        GLint oldReadFramebuffer=0,oldDrawFramebuffer=0;
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&oldReadFramebuffer);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&oldDrawFramebuffer);
#endif
        const auto restoreFramebuffer=[&](){
#ifdef __ANDROID__
            glBindFramebuffer(GL_FRAMEBUFFER,GLuint(oldFramebuffer));
#else
            glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(oldReadFramebuffer));
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER,GLuint(oldDrawFramebuffer));
#endif
        };
        glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&oldUnpack);
        const bool scissorEnabled=glIsEnabled(GL_SCISSOR_TEST)==GL_TRUE;
        if(scissorEnabled)glGetIntegerv(GL_SCISSOR_BOX,scissor);
        for(unsigned unit=0;unit<2;++unit){
            glActiveTexture(GL_TEXTURE0+unit);glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTextures[unit]);
        }
        glActiveTexture(GL_TEXTURE0);
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        glBindTexture(GL_TEXTURE_2D,depth);
#ifndef __ANDROID__
        glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(oldDrawFramebuffer));
        glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],width,height);
#endif
        if(!framebuffer)glGenFramebuffers(1,&framebuffer);
        if(!texture)glGenTextures(1,&texture);
        if(!atlas)glGenTextures(1,&atlas);
        const int newWidth=std::max(1,(width+1)/2),newHeight=std::max(1,(height+1)/2);
        const int newGridWidth=std::clamp((width+15)/16,24,80);
        const int newGridHeight=std::clamp((height+15)/16,14,45);
        bool ready=framebuffer&&texture&&atlas;
        const auto allocate=[&](GLuint image,int w,int h){
            glBindTexture(GL_TEXTURE_2D,image);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
            glBindBuffer(GL_PIXEL_UNPACK_BUFFER,GLuint(oldUnpack));
        };
        if(ready){
            if(newWidth!=targetWidth||newHeight!=targetHeight){
                allocate(texture,newWidth,newHeight);targetWidth=newWidth;targetHeight=newHeight;
            }
            if(newGridWidth!=gridWidth||newGridHeight!=gridHeight){
                allocate(atlas,newGridWidth*4,newGridHeight*4);gridWidth=newGridWidth;gridHeight=newGridHeight;
            }
            glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
            glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,atlas,0);
            ready=glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
        }
        const auto restore=[&](){
            restoreFramebuffer();glUseProgram(GLuint(oldProgram));glPopAttrib();
            for(unsigned unit=0;unit<2;++unit){
                glActiveTexture(GL_TEXTURE0+unit);glBindTexture(GL_TEXTURE_2D,GLuint(oldTextures[unit]));
            }
            glActiveTexture(GLenum(oldActive));
        };
        if(!ready){restore();return false;}
        glViewport(0,0,gridWidth*4,gridHeight*4);
        glDisable(GL_SCISSOR_TEST);glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_ALPHA_TEST);
        glDisable(GL_CULL_FACE);glDisable(GL_STENCIL_TEST);glDisable(GL_BLEND);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);
        const float nearDistance=.5f*scale;
        float farDistance=20.0f*scale;
        std::array<std::array<float,3>,MaxLights> positions{};
        for(unsigned index=0;index<count;++index){
            for(unsigned axis=0;axis<3;++axis)
                positions[index][axis]=view[axis]*lights[index].position[0]+view[4+axis]*lights[index].position[1]+
                    view[8+axis]*lights[index].position[2]+view[12+axis];
            farDistance=std::max(farDistance,std::hypot(positions[index][0],positions[index][1],positions[index][2])+
                std::max(0.0f,lights[index].radius)*scale);
        }
        farDistance=std::min(farDistance,200.0f*scale);
        glUseProgram(froxelProgram);
        glUniform1i(glGetUniformLocation(froxelProgram,"lightCount"),int(count));
        setGridSize(froxelProgram,gridWidth,gridHeight);
        glUniform1f(glGetUniformLocation(froxelProgram,"nearDistance"),nearDistance);
        glUniform1f(glGetUniformLocation(froxelProgram,"farDistance"),farDistance);
        glUniformMatrix4fv(glGetUniformLocation(froxelProgram,"inverseProjection"),1,GL_FALSE,inverseProjection);
        for(unsigned index=0;index<count;++index){
            const float range[]={std::max(0.0f,lights[index].radius)*scale,0,0};
            const std::string suffix="["+std::to_string(index)+"]";
            glUniform3fv(glGetUniformLocation(froxelProgram,("lightPosition"+suffix).c_str()),1,positions[index].data());
            glUniform3fv(glGetUniformLocation(froxelProgram,("lightColor"+suffix).c_str()),1,lights[index].color.data());
            glUniform3fv(glGetUniformLocation(froxelProgram,("lightRange"+suffix).c_str()),1,range);
        }
        quad();
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture,0);
        if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){restore();return false;}
        glViewport(0,0,targetWidth,targetHeight);
        glUseProgram(integrateProgram);
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,atlas);
        glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,depth);
        glUniform1i(glGetUniformLocation(integrateProgram,"volumeTexture"),0);
        glUniform1i(glGetUniformLocation(integrateProgram,"sceneDepth"),1);
        setGridSize(integrateProgram,gridWidth,gridHeight);
        glUniform1f(glGetUniformLocation(integrateProgram,"nearDistance"),nearDistance);
        glUniform1f(glGetUniformLocation(integrateProgram,"farDistance"),farDistance);
        glUniform1f(glGetUniformLocation(integrateProgram,"worldPerEye"),1.0f/scale);
        glUniformMatrix4fv(glGetUniformLocation(integrateProgram,"inverseProjection"),1,GL_FALSE,inverseProjection);
        quad();
        restoreFramebuffer();glViewport(viewport[0],viewport[1],width,height);
        if(scissorEnabled){glEnable(GL_SCISSOR_TEST);glScissor(scissor[0],scissor[1],scissor[2],scissor[3]);}
        else glDisable(GL_SCISSOR_TEST);
        glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);
        glUseProgram(compositeProgram);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture);
        glUniform1i(glGetUniformLocation(compositeProgram,"volumeTexture"),0);
        quad();
        restore();
        return true;
    }
    void release(const void* context){
        if(context&&context==currentContext){
            if(froxelProgram)glDeleteProgram(froxelProgram);if(integrateProgram)glDeleteProgram(integrateProgram);
            if(compositeProgram)glDeleteProgram(compositeProgram);
            if(texture)glDeleteTextures(1,&texture);if(atlas)glDeleteTextures(1,&atlas);
            if(framebuffer)glDeleteFramebuffers(1,&framebuffer);
        }
        currentContext=nullptr;froxelProgram=integrateProgram=compositeProgram=framebuffer=texture=atlas=0;
        targetWidth=targetHeight=gridWidth=gridHeight=0;
    }
private:
    const void* currentContext=nullptr;
    GLuint froxelProgram=0,integrateProgram=0,compositeProgram=0,framebuffer=0,texture=0,atlas=0;
    int targetWidth=0,targetHeight=0,gridWidth=0,gridHeight=0;
    static void setGridSize(GLuint program,int width,int height){
        const GLint location=glGetUniformLocation(program,"gridSize");
#ifdef _WIN32
        pglUniform2f(location,float(width),float(height));
#else
        glUniform2f(location,float(width),float(height));
#endif
    }
    static void quad(){glBegin(GL_QUADS);glTexCoord2f(0,0);glVertex2f(-1,-1);glTexCoord2f(1,0);glVertex2f(1,-1);
        glTexCoord2f(1,1);glVertex2f(1,1);glTexCoord2f(0,1);glVertex2f(-1,1);glEnd();}
    static GLuint shader(GLenum type,const char* source){
#ifdef __ANDROID__
        const std::string translated=storylandAndroidShader(source,type==GL_VERTEX_SHADER);
        source=translated.c_str();
#endif
        GLuint object=glCreateShader(type);glShaderSource(object,1,&source,nullptr);glCompileShader(object);
        GLint ok=0;glGetShaderiv(object,GL_COMPILE_STATUS,&ok);if(!ok){glDeleteShader(object);return 0;}return object;
    }
    static GLuint compile(const char* fragmentSource){
        const GLuint vertex=shader(GL_VERTEX_SHADER,StorylandAeroLocalVolumeVertex);
        const GLuint fragment=shader(GL_FRAGMENT_SHADER,fragmentSource);
        if(!vertex||!fragment){if(vertex)glDeleteShader(vertex);if(fragment)glDeleteShader(fragment);return 0;}
        const GLuint result=glCreateProgram();glAttachShader(result,vertex);glAttachShader(result,fragment);glLinkProgram(result);
        glDeleteShader(vertex);glDeleteShader(fragment);GLint ok=0;glGetProgramiv(result,GL_LINK_STATUS,&ok);
        if(!ok){glDeleteProgram(result);return 0;}return result;
    }
};
