#pragma once

#include <algorithm>
#include "src/storyland/storyland_sun_flare.h"

#ifndef GL_READ_FRAMEBUFFER
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_READ_FRAMEBUFFER_BINDING 0x8CAA
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#endif

inline constexpr const char* StorylandAeroSunRaysVertexGl=R"GLSL(#version 120
varying vec2 uv;
void main(){ gl_Position=gl_Vertex; uv=gl_MultiTexCoord0.xy; }
)GLSL";

inline constexpr const char* StorylandAeroSunRaysFragmentGl=R"GLSL(#version 120
uniform sampler2D sceneDepth,shadowMap;
uniform mat4 inverseProjection,eyeToShadow;
uniform vec3 sunDirection,sunColor;
uniform float sunIntensity,maximumDistance,worldPerEye;
uniform int raySamples;
varying vec2 uv;
void main(){
 float depth=texture2D(sceneDepth,uv).r;
 vec4 endpoint=inverseProjection*vec4(uv*2.0-1.0,depth*2.0-1.0,1.0);
 if(abs(endpoint.w)<.000001){gl_FragColor=vec4(0.0);return;}
 vec3 eyePosition=endpoint.xyz/endpoint.w;
 float distance=min(length(eyePosition),maximumDistance);
 if(distance<=.001){gl_FragColor=vec4(0.0);return;}
 vec3 ray=normalize(eyePosition);
 int samples=raySamples>0?raySamples:24;
 float stepLength=distance/float(samples);
 float worldStep=stepLength*worldPerEye;
 float transmittance=1.0,scattered=0.0;
 float absorption=exp(-.025*worldStep);
 for(int sampleIndex=0;sampleIndex<32;sampleIndex++){
  if(sampleIndex>=samples)break;
  vec3 point=ray*(float(sampleIndex)+.5)*stepLength;
  vec4 projected=eyeToShadow*vec4(point,1.0);
  if(projected.w>0.0){
   vec3 coord=projected.xyz/projected.w*.5+.5;
   if(all(greaterThan(coord,vec3(0.0)))&&all(lessThan(coord,vec3(1.0)))){
    vec3 encodedDepth=texture2D(shadowMap,coord.xy).rgb;
    float blocker=dot(encodedDepth,vec3(1.0,1.0/255.0,1.0/65025.0));
    float visible=step(coord.z-.0015,blocker);
    scattered+=transmittance*(1.0-absorption)*visible;
   }
  }
  transmittance*=absorption;
 }
 float g=.60;
 float cosine=clamp(dot(ray,normalize(sunDirection)),-1.0,1.0);
 float phase=.07957747155*(1.0-g*g)/pow(max(1.0+g*g-2.0*g*cosine,.001),1.5);
 gl_FragColor=vec4(sunColor*sunIntensity*scattered*phase,0.0);
}
)GLSL";

class StorylandAeroSunRaysGl {
public:
    bool draw(GLuint depth,int width,int height,GLuint shadow,const float* inverseProjection,
        const float* eyeToShadow,const std::array<float,3>& sunDirection,
        const std::array<float,3>& sunColor,float sunIntensity,float maximumDistance,
        float viewScale,const void* context,int samples=24) {
        if(!depth||!shadow||width<=0||height<=0||!context||!inverseProjection||!eyeToShadow||
            !std::isfinite(sunIntensity)||sunIntensity<=0||!std::isfinite(maximumDistance)||
            maximumDistance<=0||!std::isfinite(viewScale)||viewScale<=.0001f)return false;
        if(context!=currentContext){currentContext=context;program=0;program=compile();}
        if(!program)return false;
        GLint oldProgram=0,oldActive=0,oldTexture0=0,oldTexture1=0,viewport[4]{};
        glGetIntegerv(GL_VIEWPORT,viewport);
        if(viewport[2]!=width||viewport[3]!=height)return false;
        glGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);
        glGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);
        glActiveTexture(GL_TEXTURE0);glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTexture0);
        glActiveTexture(GL_TEXTURE1);glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTexture1);
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_ALPHA_TEST);
        glDisable(GL_CULL_FACE);glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);
        glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,depth);
#ifndef __ANDROID__
        // Copy the depth of the framebuffer receiving this pass. The caller
        // may have a different read framebuffer bound for an earlier blit.
        GLint oldReadFramebuffer=0,drawFramebuffer=0;
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&oldReadFramebuffer);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&drawFramebuffer);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(drawFramebuffer));
        glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],width,height);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(oldReadFramebuffer));
#endif
        glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,shadow);
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program,"sceneDepth"),0);
        glUniform1i(glGetUniformLocation(program,"shadowMap"),1);
        glUniformMatrix4fv(glGetUniformLocation(program,"inverseProjection"),1,GL_FALSE,inverseProjection);
        glUniformMatrix4fv(glGetUniformLocation(program,"eyeToShadow"),1,GL_FALSE,eyeToShadow);
        glUniform3fv(glGetUniformLocation(program,"sunDirection"),1,sunDirection.data());
        glUniform3fv(glGetUniformLocation(program,"sunColor"),1,sunColor.data());
        glUniform1f(glGetUniformLocation(program,"sunIntensity"),sunIntensity);
        glUniform1f(glGetUniformLocation(program,"maximumDistance"),maximumDistance*viewScale);
        glUniform1f(glGetUniformLocation(program,"worldPerEye"),1.0f/viewScale);
        glUniform1i(glGetUniformLocation(program,"raySamples"),std::clamp(samples,1,32));
        glBegin(GL_QUADS);
        glTexCoord2f(0,0);glVertex2f(-1,-1);glTexCoord2f(1,0);glVertex2f(1,-1);
        glTexCoord2f(1,1);glVertex2f(1,1);glTexCoord2f(0,1);glVertex2f(-1,1);
        glEnd();
        glUseProgram(GLuint(oldProgram));glPopAttrib();
        glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,GLuint(oldTexture1));
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,GLuint(oldTexture0));
        glActiveTexture(GLenum(oldActive));
        return true;
    }
    void release(const void* context) {
        if(context&&context==currentContext&&program)glDeleteProgram(program);
        currentContext=nullptr;program=0;
    }
private:
    const void* currentContext=nullptr;
    GLuint program=0;
    static GLuint shader(GLenum type,const char* source) {
#ifdef __ANDROID__
        const std::string translated=storylandAndroidShader(source,type==GL_VERTEX_SHADER);
        source=translated.c_str();
#endif
        const GLuint object=glCreateShader(type);
        glShaderSource(object,1,&source,nullptr);glCompileShader(object);
        GLint success=0;glGetShaderiv(object,GL_COMPILE_STATUS,&success);
        if(!success){glDeleteShader(object);return 0;}
        return object;
    }
    static GLuint compile() {
        const GLuint vertex=shader(GL_VERTEX_SHADER,StorylandAeroSunRaysVertexGl);
        const GLuint fragment=shader(GL_FRAGMENT_SHADER,StorylandAeroSunRaysFragmentGl);
        if(!vertex||!fragment){if(vertex)glDeleteShader(vertex);if(fragment)glDeleteShader(fragment);return 0;}
        const GLuint object=glCreateProgram();glAttachShader(object,vertex);glAttachShader(object,fragment);
        glLinkProgram(object);glDeleteShader(vertex);glDeleteShader(fragment);
        GLint success=0;glGetProgramiv(object,GL_LINK_STATUS,&success);
        if(!success){glDeleteProgram(object);return 0;}
        return object;
    }
};
