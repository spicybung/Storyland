#pragma once

#include "src/graphics/storyland_underwater.h"
#include <string>

#ifndef APIENTRY
#define APIENTRY
#endif

inline constexpr const char* StorylandUnderwaterVertexGl=R"GLSL(#version 120
varying vec2 uv;
void main(){gl_Position=gl_Vertex;uv=gl_MultiTexCoord0.xy;}
)GLSL";

inline constexpr const char* StorylandUnderwaterFragmentGl=R"GLSL(#version 120
uniform sampler2D sceneTexture,depthTexture;
uniform mat4 inverseViewProjection;
uniform vec3 cameraPosition,fogColor,extinction;
uniform vec4 waterColorGain,parameters;
uniform int volumeCount,maskPass,halloweenSeabedGlow,lavaMode;
uniform vec4 waterRectangle[16];
uniform vec2 waterHeight[16];
varying vec2 uv;
vec3 worldPosition(vec2 point,float depth) {
 vec4 world=inverseViewProjection*vec4(point*2.0-1.0,depth*2.0-1.0,1.0);
 return world.xyz/world.w;
}
float waterDistance(vec3 endpoint) {
 vec3 direction=endpoint-cameraPosition;
 vec3 reciprocal=1.0/(sign(direction)*max(abs(direction),vec3(.000001))+vec3(equal(direction,vec3(0.0)))*.000001);
 float covered=0.0;
 for(int volume=0;volume<16;++volume) {
  if(volume>=volumeCount)break;
  vec4 rectangle=waterRectangle[volume];
  vec3 lower=vec3(rectangle.x,rectangle.z,waterHeight[volume].y);
  vec3 upper=vec3(rectangle.y,rectangle.w,waterHeight[volume].x);
  vec3 first=(lower-cameraPosition)*reciprocal,last=(upper-cameraPosition)*reciprocal;
  vec3 nearPoint=min(first,last),farPoint=max(first,last);
  float enter=max(0.0,max(nearPoint.x,max(nearPoint.y,nearPoint.z)));
  float leave=min(1.0,min(farPoint.x,min(farPoint.y,farPoint.z)));
  covered+=max(0.0,leave-enter);
 }
 return min(covered,1.0)*length(direction);
}
void main() {
 float depth=texture2D(depthTexture,uv).r;
 // A clear depth sample above water is sky, not a distant submerged object.
 // The transparent surface has no depth write, so treating it as seafloor
 // applies a second, opaque water tint to the whole horizon.
 if(depth>=.999999&&parameters.y<=0.0) {
  if(maskPass!=0)discard;
  gl_FragColor=texture2D(sceneTexture,uv);
  return;
 }
 vec3 endpoint=worldPosition(uv,depth);
 float distance=waterDistance(endpoint);
 if(maskPass!=0) {
  if(distance<=.00001)discard;
  gl_FragColor=vec4(0.0);
  return;
 }
 float wet=1.0-exp(-distance*.16);
 // SA 0x7039C0: interpolate sine displacement at each 24-pixel reference strip.
 float rasterY=(1.0-uv.y)*448.0,strip=floor(rasterY/24.0)*24.0;
 float wave=mix(sin(strip*.04+parameters.x*1.5),sin((strip+24.0)*.04+parameters.x*1.5),fract(rasterY/24.0));
 vec2 displacement=vec2(wave*(4.0/640.0),0.0);
 float moltenFlow=0.0;
 if(lavaMode!=0) {
  // Slow, viscous motion rather than the short water ripple strips.
  float t=parameters.x;
  vec2 flow=uv*vec2(7.0,5.0);
  float first=sin(flow.x+1.2*sin(flow.y*.8-t*.24)+t*.18);
  float second=cos(flow.y+sin(flow.x*.65+t*.16)-t*.21);
  moltenFlow=.5+.5*first*second;
  displacement=vec2(first*.0035,second*.0025);
 }
 vec2 shifted=clamp(uv+displacement*parameters.y*wet,parameters.zw*.5,vec2(1.0)-parameters.zw*.5);
 vec4 source=texture2D(sceneTexture,shifted);
 float shiftedDistance=waterDistance(worldPosition(shifted,texture2D(depthTexture,shifted).r));
 if(abs(shiftedDistance-distance)>max(1.0,distance*.2))source=texture2D(sceneTexture,uv);
 vec3 transmission=exp(-extinction*distance);
 vec3 color=source.rgb*mix(vec3(1.0),waterColorGain.rgb,wet)*mix(1.0,waterColorGain.w,parameters.y);
 vec3 result=color*transmission+fogColor*(1.0-transmission);
 if(lavaMode!=0)result+=vec3(.10,.017,.0015)*moltenFlow*parameters.y*wet;
 if(halloweenSeabedGlow!=0&&lavaMode==0&&depth<.999999&&distance>.01) {
  float submerged=0.0;
  for(int volume=0;volume<16;++volume) {
   if(volume>=volumeCount)break;
   vec4 rectangle=waterRectangle[volume];
   if(endpoint.x>=rectangle.x&&endpoint.x<=rectangle.y&&endpoint.y>=rectangle.z&&endpoint.y<=rectangle.w &&
      endpoint.z<waterHeight[volume].x-.3&&endpoint.z>=waterHeight[volume].y)
    submerged=1.0;
  }
  vec2 right=min(uv+vec2(parameters.z,0.0),vec2(1.0));
  vec2 above=min(uv+vec2(0.0,parameters.w),vec2(1.0));
  vec3 dx=worldPosition(right,texture2D(depthTexture,right).r)-endpoint;
  vec3 dy=worldPosition(above,texture2D(depthTexture,above).r)-endpoint;
  vec3 surfaceNormal=cross(dx,dy);
  float normalLength=length(surfaceNormal);
  float horizontal=normalLength>.000001?abs(surfaceNormal.z)/normalLength:0.0;
  float glow=submerged*smoothstep(.65,.93,horizontal)*(1.0-exp(-distance*.3));
  result+=vec3(.018,.065,.010)*glow;
 }
 gl_FragColor=vec4(result,source.a);
}
)GLSL";

template<class SelectPass,class Draw>
void storylandDrawUnderwaterStencil(const StorylandUnderwaterFrame& frame,
    SelectPass selectPass,Draw draw) {
    selectPass(false);
    GLint bits=0;
    glGetIntegerv(GL_STENCIL_BITS,&bits);
    if(frame.immersion>.535f&&bits>=2) {
        const GLuint bit=GLuint(1u)<<unsigned(bits>8?6:bits-2);
        glEnable(GL_STENCIL_TEST);
        glStencilMask(bit);glClearStencil(0);glClear(GL_STENCIL_BUFFER_BIT);
        glStencilFunc(GL_ALWAYS,GLint(bit),bit);
        glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);
        glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
        selectPass(true);draw();selectPass(false);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glStencilMask(0);glStencilFunc(GL_EQUAL,GLint(bit),bit);
        glStencilOp(GL_KEEP,GL_KEEP,GL_KEEP);
    }
    draw();
}

#ifdef __ANDROID__
#include "src/graphics/storyland_aero_depth_capture_gles.h"

class StorylandUnderwaterGl {
public:
    std::string diagnostic;
    template<class GetProc>
    bool draw(const StorylandUnderwaterFrame& frame,const void* context,GetProc) {
        if(!frame.enabled||!context)return false;
        if(context!=currentContext) {currentContext=context;program=sceneTexture=0;width=height=0;}
        if(!program)program=makeProgram();
        if(!program||!depth.capture(context))return false;
        GLint viewport[4]{},oldProgram=0,oldActive=0,oldTextures[2]{},unpack=0;
        glGetIntegerv(GL_VIEWPORT,viewport);
        if(viewport[2]<=0||viewport[3]<=0)return false;
        glGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);glGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);
        glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&unpack);
        const GLboolean dither=glIsEnabled(GL_DITHER);
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        for(unsigned unit=0;unit<2;++unit){glActiveTexture(GL_TEXTURE0+unit);glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTextures[unit]);}
        glActiveTexture(GL_TEXTURE0);if(!sceneTexture)glGenTextures(1,&sceneTexture);glBindTexture(GL_TEXTURE_2D,sceneTexture);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        if(width!=viewport[2]||height!=viewport[3]) {
            width=viewport[2];height=viewport[3];
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        }
        glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],width,height);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,GLuint(unpack));
        glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,depth.depthTexture());
        glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_ALPHA_TEST);glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);glDisable(GL_LIGHTING);glDisable(GL_FOG);glDisable(GL_SCISSOR_TEST);
        glDisable(GL_STENCIL_TEST);glDisable(GL_DITHER);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program,"sceneTexture"),0);glUniform1i(glGetUniformLocation(program,"depthTexture"),1);
        glUniform1i(glGetUniformLocation(program,"volumeCount"),GLint(frame.volumeCount));
        glUniform1i(glGetUniformLocation(program,"halloweenSeabedGlow"),frame.halloweenSeabedGlow?1:0);
        glUniform1i(glGetUniformLocation(program,"lavaMode"),frame.lava?1:0);
        glUniform3fv(glGetUniformLocation(program,"cameraPosition"),1,frame.camera.data());
        glUniform3fv(glGetUniformLocation(program,"fogColor"),1,frame.fogColor.data());
        glUniform3fv(glGetUniformLocation(program,"extinction"),1,frame.extinction.data());
        glUniform4f(glGetUniformLocation(program,"waterColorGain"),frame.colorGain[0],frame.colorGain[1],frame.colorGain[2],std::max(.04f,1.0f-frame.cameraDepth/90.0f));
        glUniformMatrix4fv(glGetUniformLocation(program,"inverseViewProjection"),1,GL_FALSE,frame.inverseViewProjection.data());
        glUniform4f(glGetUniformLocation(program,"parameters"),frame.gameSeconds,std::clamp((frame.immersion-.535f)/.465f,0.0f,1.0f),1.0f/width,1.0f/height);
        std::array<float,64> rectangles{};std::array<float,32> heights{};
        for(unsigned index=0;index<frame.volumeCount&&index<frame.MaximumVolumes;++index) {
            const auto& volume=frame.volumes[index];rectangles[index*4]=volume.west;rectangles[index*4+1]=volume.east;
            rectangles[index*4+2]=volume.south;rectangles[index*4+3]=volume.north;
            heights[index*2]=volume.surface;heights[index*2+1]=volume.bottom;
        }
        glUniform4fv(glGetUniformLocation(program,"waterRectangle[0]"),GLsizei(std::min<size_t>(frame.volumeCount,frame.MaximumVolumes)),rectangles.data());
        glUniform2fv(glGetUniformLocation(program,"waterHeight[0]"),GLsizei(std::min<size_t>(frame.volumeCount,frame.MaximumVolumes)),heights.data());
        storylandDrawUnderwaterStencil(frame,[&](bool mask) {
            glUniform1i(glGetUniformLocation(program,"maskPass"),mask?1:0);
        },[] {
            glBegin(GL_QUADS);glTexCoord2f(0,0);glVertex2f(-1,-1);glTexCoord2f(1,0);glVertex2f(1,-1);
            glTexCoord2f(1,1);glVertex2f(1,1);glTexCoord2f(0,1);glVertex2f(-1,1);glEnd();
        });
        glUseProgram(GLuint(oldProgram));glPopAttrib();
        if(dither)glEnable(GL_DITHER);else glDisable(GL_DITHER);
        for(unsigned unit=0;unit<2;++unit){glActiveTexture(GL_TEXTURE0+unit);glBindTexture(GL_TEXTURE_2D,GLuint(oldTextures[unit]));}
        glActiveTexture(GLenum(oldActive));return true;
    }
    void release(const void* context) {
        if(context&&context==currentContext){if(program)glDeleteProgram(program);if(sceneTexture)glDeleteTextures(1,&sceneTexture);}
        depth.release(context);currentContext=nullptr;program=sceneTexture=0;width=height=0;
    }
private:
    const void* currentContext=nullptr;
    GLuint program=0,sceneTexture=0;
    int width=0,height=0;
    StorylandAeroDepthCaptureGles depth;
    static GLuint compile(GLenum type,const char* source) {
        const std::string text=storylandAndroidShader(source,type==GL_VERTEX_SHADER);const char* p=text.c_str();
        const GLuint shader=glCreateShader(type);glShaderSource(shader,1,&p,nullptr);glCompileShader(shader);
        GLint ok=0;glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);if(!ok){glDeleteShader(shader);return 0;}return shader;
    }
    GLuint makeProgram() {
        const GLuint vertex=compile(GL_VERTEX_SHADER,StorylandUnderwaterVertexGl),fragment=compile(GL_FRAGMENT_SHADER,StorylandUnderwaterFragmentGl);
        if(!vertex||!fragment){if(vertex)glDeleteShader(vertex);if(fragment)glDeleteShader(fragment);diagnostic="Underwater GLES shader compilation failed";return 0;}
        const GLuint p=glCreateProgram();glAttachShader(p,vertex);glAttachShader(p,fragment);glLinkProgram(p);
        glDeleteShader(vertex);glDeleteShader(fragment);GLint ok=0;glGetProgramiv(p,GL_LINK_STATUS,&ok);
        if(!ok){glDeleteProgram(p);diagnostic="Underwater GLES shader link failed";return 0;}diagnostic.clear();return p;
    }
};
#else
class StorylandUnderwaterGl {
public:
    std::string diagnostic;

    template<class GetProc>
    bool draw(const StorylandUnderwaterFrame& frame,const void* context,GetProc getProc) {
        if(!frame.enabled||!context)return false;
        if(context!=currentContext) {
            currentContext=context;program=0;textures={};width=height=0;
            if(!load(getProc))return false;
        }
        if(!program)return false;
        GLint viewport[4]{},oldProgram=0,oldActive=0,oldMatrix=0,oldTextures[2]{};
        glGetIntegerv(GL_VIEWPORT,viewport);
        if(viewport[2]<=0||viewport[3]<=0)return false;
        glGetIntegerv(0x8B8D,&oldProgram);glGetIntegerv(0x84E0,&oldActive);
        glGetIntegerv(GL_MATRIX_MODE,&oldMatrix);
        glPushAttrib(GL_ALL_ATTRIB_BITS);glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
        GLint unpackBuffer=0;glGetIntegerv(0x88EF,&unpackBuffer);bindBuffer(0x88EC,0);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);glPixelStorei(GL_UNPACK_SKIP_ROWS,0);
        for(unsigned unit=0;unit<2;++unit) {
            activeTexture(0x84C0+unit);glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTextures[unit]);
        }
        if(!textures[0])glGenTextures(2,textures.data());
        if(width!=viewport[2]||height!=viewport[3]) {
            width=viewport[2];height=viewport[3];
            for(unsigned index=0;index<2;++index) {
                glBindTexture(GL_TEXTURE_2D,textures[index]);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,index?GL_NEAREST:GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,index?GL_NEAREST:GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
                if(index)glTexParameteri(GL_TEXTURE_2D,0x884C,GL_NONE);
                glTexImage2D(GL_TEXTURE_2D,0,index?0x81A6:0x8058,width,height,0,
                    index?GL_DEPTH_COMPONENT:GL_RGBA,index?GL_UNSIGNED_INT:GL_UNSIGNED_BYTE,nullptr);
            }
        }
        for(unsigned unit=0;unit<2;++unit) {
            activeTexture(0x84C0+unit);glBindTexture(GL_TEXTURE_2D,textures[unit]);
            glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],width,height);
        }
        bindBuffer(0x88EC,GLuint(unpackBuffer));glPopClientAttrib();
        glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_ALPHA_TEST);
        glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glDisable(GL_LIGHTING);glDisable(GL_FOG);
        glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_DITHER);glDisable(0x8DB9);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        useProgram(program);
        uniform1i(location("sceneTexture"),0);uniform1i(location("depthTexture"),1);
        uniform1i(location("volumeCount"),GLint(frame.volumeCount));
        uniform1i(location("halloweenSeabedGlow"),frame.halloweenSeabedGlow?1:0);
        uniform1i(location("lavaMode"),frame.lava?1:0);
        uniform3fv(location("cameraPosition"),1,frame.camera.data());
        uniform3fv(location("fogColor"),1,frame.fogColor.data());
        uniform3fv(location("extinction"),1,frame.extinction.data());
        uniform4f(location("waterColorGain"),frame.colorGain[0],frame.colorGain[1],frame.colorGain[2],
            std::max(.04f,1.0f-frame.cameraDepth/90.0f));
        uniformMatrix4fv(location("inverseViewProjection"),1,GL_FALSE,frame.inverseViewProjection.data());
        uniform4f(location("parameters"),frame.gameSeconds,std::clamp((frame.immersion-.535f)/.465f,0.0f,1.0f),1.0f/width,1.0f/height);
        std::array<float,64> rectangles{};std::array<float,32> heights{};
        for(unsigned index=0;index<frame.volumeCount;++index) {
            const auto& volume=frame.volumes[index];
            rectangles[index*4]=volume.west;rectangles[index*4+1]=volume.east;
            rectangles[index*4+2]=volume.south;rectangles[index*4+3]=volume.north;
            heights[index*2]=volume.surface;heights[index*2+1]=volume.bottom;
        }
        uniform4fv(location("waterRectangle[0]"),GLsizei(frame.volumeCount),rectangles.data());
        uniform2fv(location("waterHeight[0]"),GLsizei(frame.volumeCount),heights.data());
        storylandDrawUnderwaterStencil(frame,[&](bool mask) {
            uniform1i(location("maskPass"),mask?1:0);
        },[] {
            glBegin(GL_QUADS);
            glTexCoord2f(0,0);glVertex2f(-1,-1);glTexCoord2f(1,0);glVertex2f(1,-1);
            glTexCoord2f(1,1);glVertex2f(1,1);glTexCoord2f(0,1);glVertex2f(-1,1);
            glEnd();
        });
        useProgram(GLuint(oldProgram));glPopAttrib();
        for(unsigned unit=0;unit<2;++unit) {
            activeTexture(0x84C0+unit);glBindTexture(GL_TEXTURE_2D,GLuint(oldTextures[unit]));
        }
        activeTexture(GLenum(oldActive));glMatrixMode(GLenum(oldMatrix));
        return true;
    }

    void release(const void* context) {
        if(context&&context==currentContext) {
            if(program)deleteProgram(program);
            if(textures[0])glDeleteTextures(2,textures.data());
        }
        currentContext=nullptr;program=0;textures={};width=height=0;
    }

private:
    const void* currentContext=nullptr;
    GLuint program=0;
    std::array<GLuint,2> textures{};
    int width=0,height=0;
    GLuint (APIENTRY* createShader)(GLenum)=nullptr;
    void (APIENTRY* shaderSource)(GLuint,GLsizei,const char* const*,const GLint*)=nullptr;
    void (APIENTRY* compileShader)(GLuint)=nullptr;
    void (APIENTRY* getShaderiv)(GLuint,GLenum,GLint*)=nullptr;
    void (APIENTRY* getShaderInfoLog)(GLuint,GLsizei,GLsizei*,char*)=nullptr;
    GLuint (APIENTRY* createProgram)()=nullptr;
    void (APIENTRY* attachShader)(GLuint,GLuint)=nullptr;
    void (APIENTRY* linkProgram)(GLuint)=nullptr;
    void (APIENTRY* getProgramiv)(GLuint,GLenum,GLint*)=nullptr;
    void (APIENTRY* deleteShader)(GLuint)=nullptr;
    void (APIENTRY* deleteProgram)(GLuint)=nullptr;
    void (APIENTRY* useProgram)(GLuint)=nullptr;
    GLint (APIENTRY* getUniformLocation)(GLuint,const char*)=nullptr;
    void (APIENTRY* uniform1i)(GLint,GLint)=nullptr;
    void (APIENTRY* uniform2fv)(GLint,GLsizei,const GLfloat*)=nullptr;
    void (APIENTRY* uniform3fv)(GLint,GLsizei,const GLfloat*)=nullptr;
    void (APIENTRY* uniform4fv)(GLint,GLsizei,const GLfloat*)=nullptr;
    void (APIENTRY* uniform4f)(GLint,GLfloat,GLfloat,GLfloat,GLfloat)=nullptr;
    void (APIENTRY* uniformMatrix4fv)(GLint,GLsizei,GLboolean,const GLfloat*)=nullptr;
    void (APIENTRY* activeTexture)(GLenum)=nullptr;
    void (APIENTRY* bindBuffer)(GLenum,GLuint)=nullptr;

    GLint location(const char* name)const{return getUniformLocation(program,name);}

    template<class GetProc>
    bool load(GetProc getProc) {
#define STORYLAND_UNDERWATER_PROC(member,name) member=reinterpret_cast<decltype(member)>(getProc(name));if(!member){diagnostic="Underwater OpenGL entry point unavailable: " name;return false;}
        STORYLAND_UNDERWATER_PROC(createShader,"glCreateShader");
        STORYLAND_UNDERWATER_PROC(shaderSource,"glShaderSource");
        STORYLAND_UNDERWATER_PROC(compileShader,"glCompileShader");
        STORYLAND_UNDERWATER_PROC(getShaderiv,"glGetShaderiv");
        STORYLAND_UNDERWATER_PROC(getShaderInfoLog,"glGetShaderInfoLog");
        STORYLAND_UNDERWATER_PROC(createProgram,"glCreateProgram");
        STORYLAND_UNDERWATER_PROC(attachShader,"glAttachShader");
        STORYLAND_UNDERWATER_PROC(linkProgram,"glLinkProgram");
        STORYLAND_UNDERWATER_PROC(getProgramiv,"glGetProgramiv");
        STORYLAND_UNDERWATER_PROC(deleteShader,"glDeleteShader");
        STORYLAND_UNDERWATER_PROC(deleteProgram,"glDeleteProgram");
        STORYLAND_UNDERWATER_PROC(useProgram,"glUseProgram");
        STORYLAND_UNDERWATER_PROC(getUniformLocation,"glGetUniformLocation");
        STORYLAND_UNDERWATER_PROC(uniform1i,"glUniform1i");
        STORYLAND_UNDERWATER_PROC(uniform2fv,"glUniform2fv");
        STORYLAND_UNDERWATER_PROC(uniform3fv,"glUniform3fv");
        STORYLAND_UNDERWATER_PROC(uniform4fv,"glUniform4fv");
        STORYLAND_UNDERWATER_PROC(uniform4f,"glUniform4f");
        STORYLAND_UNDERWATER_PROC(uniformMatrix4fv,"glUniformMatrix4fv");
        STORYLAND_UNDERWATER_PROC(activeTexture,"glActiveTexture");
        STORYLAND_UNDERWATER_PROC(bindBuffer,"glBindBuffer");
#undef STORYLAND_UNDERWATER_PROC
        const GLuint vertex=createShader(0x8B31),fragment=createShader(0x8B30);
        shaderSource(vertex,1,&StorylandUnderwaterVertexGl,nullptr);
        shaderSource(fragment,1,&StorylandUnderwaterFragmentGl,nullptr);
        compileShader(vertex);compileShader(fragment);
        GLint vertexValid=0,fragmentValid=0;
        getShaderiv(vertex,0x8B81,&vertexValid);getShaderiv(fragment,0x8B81,&fragmentValid);
        if(vertexValid&&fragmentValid) {
            program=createProgram();attachShader(program,vertex);attachShader(program,fragment);linkProgram(program);
            GLint linked=0;getProgramiv(program,0x8B82,&linked);
            if(!linked){deleteProgram(program);program=0;diagnostic="Underwater shader link failed.";}
        } else {
            std::array<char,2048> log{};
            getShaderInfoLog(fragmentValid?vertex:fragment,GLsizei(log.size()),nullptr,log.data());
            diagnostic=std::string("Underwater shader compilation failed: ")+log.data();
        }
        deleteShader(vertex);deleteShader(fragment);
        return program!=0;
    }
};
#endif
