#pragma once
#ifdef __ANDROID__
#include <cstdint>
#include <cmath>
#include <algorithm>

// Copies the rendered scene depth for subsequent GLES3 screen passes.
class StorylandAeroDepthCaptureGles {
public:
    GLuint depthTexture() const {return texture;}
    int textureWidth() const {return width;}
    int textureHeight() const {return height;}

    bool drawOcclusion(const float* projection,const void* context,float strength,int directions=4,
                       std::uint64_t maximumPixels=4194304u) {
        if(!projection||!std::isfinite(strength)||strength<=0||
            !std::isfinite(projection[0])||!std::isfinite(projection[5])||
            !std::isfinite(projection[10])||!std::isfinite(projection[14])||
            std::fabs(projection[0])<1e-6f||std::fabs(projection[5])<1e-6f||
            std::fabs(projection[14])<1e-6f)return false;
        if(!capture(context,maximumPixels))return false;
        if(!program&&!attempted)createProgram();
        if(!program)return false;
        GLint oldProgram=0,oldMatrix=0;
        glGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);
        glGetIntegerv(GL_MATRIX_MODE,&oldMatrix);
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture);
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program,"depthTexture"),0);
        glUniform2f(glGetUniformLocation(program,"viewportSize"),float(width),float(height));
        glUniform4f(glGetUniformLocation(program,"projection"),projection[0],projection[5],projection[10],projection[14]);
        glUniform1f(glGetUniformLocation(program,"strength"),std::clamp(strength,0.0f,1.0f));
        glUniform1i(glGetUniformLocation(program,"directions"),std::clamp(directions,1,8));
        glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_ALPHA_TEST);
        glDisable(GL_SCISSOR_TEST);glDisable(GL_CULL_FACE);glDisable(GL_STENCIL_TEST);
        glEnable(GL_BLEND);glBlendEquation(GL_FUNC_ADD);glBlendFunc(GL_ZERO,GL_SRC_COLOR);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);
        glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
        glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
        glBegin(GL_TRIANGLE_STRIP);
        glTexCoord2f(0,0);glVertex2f(-1,-1);glTexCoord2f(1,0);glVertex2f(1,-1);
        glTexCoord2f(0,1);glVertex2f(-1,1);glTexCoord2f(1,1);glVertex2f(1,1);
        glEnd();
        glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GLenum(oldMatrix));
        glUseProgram(GLuint(oldProgram));glPopAttrib();
        return true;
    }

    bool capture(const void* context,std::uint64_t maximumPixels=4194304u) {
        if(!context)return false;
        if(context!=currentContext) {currentContext=context;framebuffer=texture=program=0;width=height=0;attempted=false;}
        GLint viewport[4]{},depthBits=0,samples=0,oldRead=0,oldDraw=0,oldTexture=0,oldActive=0,oldUnpack=0;
        glGetIntegerv(GL_VIEWPORT,viewport);glGetIntegerv(GL_DEPTH_BITS,&depthBits);glGetIntegerv(GL_SAMPLES,&samples);
        const int w=viewport[2],h=viewport[3];
        if(w<=0||h<=0||depthBits<16||samples>0||std::uint64_t(w)*std::uint64_t(h)>maximumPixels)return false;
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&oldRead);glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&oldDraw);
        glGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);glActiveTexture(GL_TEXTURE0);glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTexture);
        glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&oldUnpack);glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        const GLboolean scissor=glIsEnabled(GL_SCISSOR_TEST);glDisable(GL_SCISSOR_TEST);
        if(!framebuffer)glGenFramebuffers(1,&framebuffer);
        if(!texture)glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D,texture);
        if(width!=w||height!=h) {
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_NONE);
            glTexImage2D(GL_TEXTURE_2D,0,depthBits>24?GL_DEPTH_COMPONENT32F:depthBits>=24?GL_DEPTH_COMPONENT24:GL_DEPTH_COMPONENT16,w,h,0,
                GL_DEPTH_COMPONENT,depthBits>24?GL_FLOAT:depthBits>=24?GL_UNSIGNED_INT:GL_UNSIGNED_SHORT,nullptr);
            width=w;height=h;
        }
        glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,texture,0);
        const GLenum noColor=GL_NONE;glDrawBuffers(1,&noColor);glReadBuffer(GL_NONE);
        const bool ready=framebuffer&&texture&&glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
        if(ready) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(oldRead));
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER,framebuffer);
            glBlitFramebuffer(viewport[0],viewport[1],viewport[0]+w,viewport[1]+h,0,0,w,h,GL_DEPTH_BUFFER_BIT,GL_NEAREST);
        }
        glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(oldRead));glBindFramebuffer(GL_DRAW_FRAMEBUFFER,GLuint(oldDraw));
        if(scissor)glEnable(GL_SCISSOR_TEST);glBindBuffer(GL_PIXEL_UNPACK_BUFFER,GLuint(oldUnpack));
        glBindTexture(GL_TEXTURE_2D,GLuint(oldTexture));glActiveTexture(GLenum(oldActive));
        return ready;
    }
    void release(const void* context) {
        if(context&&context==currentContext){if(program)glDeleteProgram(program);if(texture)glDeleteTextures(1,&texture);if(framebuffer)glDeleteFramebuffers(1,&framebuffer);}
        currentContext=nullptr;framebuffer=texture=program=0;width=height=0;attempted=false;
    }
private:
    const void* currentContext=nullptr;
    GLuint framebuffer=0,texture=0,program=0;
    int width=0,height=0;
    bool attempted=false;

    void createProgram() {
        attempted=true;
        static const char* vertex=R"GLSL(#version 120
varying vec2 uv;
void main(){gl_Position=gl_Vertex;uv=gl_MultiTexCoord0.xy;}
)GLSL";
        static const char* fragment=R"GLSL(#version 120
uniform sampler2D depthTexture;
uniform vec2 viewportSize;
uniform vec4 projection;
uniform float strength;
uniform int directions;
varying vec2 uv;
vec3 positionAt(vec2 at,float depth){
 float denominator=depth*2.0-1.0+projection.z;
 if(abs(denominator)<1.e-6)denominator=denominator<=0.0?-1.e-6:1.e-6;
 float z=-projection.w/denominator;
 return vec3(-z*(at*2.0-1.0)/projection.xy,z);
}
// GTAO integrates cosine-weighted visibility analytically within each view slice.
// The finite depth field is sampled symmetrically; missing and out-of-range
// samples leave the horizon open. See Jimenez et al., ATVI-TR-16-01, Eq. 7-8.
float gtaoHalfIntegral(float horizon,float normalAngle){
 return .25*(-cos(2.0*horizon-normalAngle)+cos(normalAngle)+2.0*horizon*sin(normalAngle));
}
vec2 gtaoHalfSlice(vec3 normal,vec3 view,vec2 axis,vec2 projectionScale,float horizonCos){
 vec3 screenAxis=vec3(axis.x/max(abs(projectionScale.x),.00001),
                      axis.y/max(abs(projectionScale.y),.00001),0.0);
 vec3 tangent=screenAxis-view*dot(screenAxis,view);
 float tangentLength=dot(tangent,tangent);
 if(tangentLength<=1.e-12)return vec2(0.0);
 tangent*=inversesqrt(tangentLength);
 float along=dot(normal,tangent),toward=max(dot(normal,view),0.0);
 float projectedLength=sqrt(along*along+toward*toward);
 if(projectedLength<=1.e-6)return vec2(0.0);
 float normalAngle=atan(along,toward);
 float openHorizon=clamp(normalAngle+1.57079632679,0.0,3.14159265359);
 float horizon=min(acos(clamp(horizonCos,-1.0,1.0)),openHorizon);
 float visible=max(gtaoHalfIntegral(horizon,normalAngle),0.0)*projectedLength;
 float open=max(gtaoHalfIntegral(openHorizon,normalAngle),0.0)*projectedLength;
 return vec2(visible,open);
}
void main(){
 float depth=texture2D(depthTexture,uv).r;
 if(depth>=.999995){gl_FragColor=vec4(1.0);return;}
 vec3 position=positionAt(uv,depth);
 vec2 pixel=1.0/viewportSize;
 vec2 left=clamp(uv-vec2(pixel.x,0.0),vec2(0.0),vec2(1.0));
 vec2 right=clamp(uv+vec2(pixel.x,0.0),vec2(0.0),vec2(1.0));
 vec2 down=clamp(uv-vec2(0.0,pixel.y),vec2(0.0),vec2(1.0));
 vec2 up=clamp(uv+vec2(0.0,pixel.y),vec2(0.0),vec2(1.0));
 vec3 l=positionAt(left,texture2D(depthTexture,left).r);
 vec3 r=positionAt(right,texture2D(depthTexture,right).r);
 vec3 d=positionAt(down,texture2D(depthTexture,down).r);
 vec3 u=positionAt(up,texture2D(depthTexture,up).r);
 vec3 dx=abs(l.z-position.z)<abs(r.z-position.z)?position-l:r-position;
 vec3 dy=abs(d.z-position.z)<abs(u.z-position.z)?position-d:u-position;
 vec3 normal=cross(dx,dy);
 float normalLength=dot(normal,normal);
 normal=normalLength>1.e-12&&normalLength<1.e20?normal*inversesqrt(normalLength):vec3(0.0,0.0,1.0);
 if(normal.z<0.0)normal=-normal;
 float radius=2.5;
 float pixels=clamp(radius*abs(projection.y)*viewportSize.y*.5/max(-position.z,radius),2.0,36.0);
 float viewLengthSquared=dot(position,position);
 vec3 view=viewLengthSquared>1.e-12&&viewLengthSquared<1.e20?
     -position*inversesqrt(viewLengthSquared):vec3(0.0,0.0,1.0);
 if(dot(normal,view)<0.0)normal=-normal;
 vec2 gtaoTotal=vec2(0.0);
 for(int direction=0;direction<8;direction++){
  if(direction>=directions)break;
  float angle=float(direction)*(6.28318530718/float(directions));
  vec2 axis=vec2(cos(angle),sin(angle));
  float horizonCos=-1.0;
  for(int ring=1;ring<=3;ring++){
   vec2 at=uv+axis*pixels*(float(ring)/3.0)/viewportSize;
   if(all(greaterThan(at,vec2(0.0)))&&all(lessThan(at,vec2(1.0)))){
    float nearby=texture2D(depthTexture,at).r;
    if(nearby<.999995){
     vec3 delta=positionAt(at,nearby)-position;
     float distanceSquared=dot(delta,delta);
     if(distanceSquared>radius*radius*.000225&&distanceSquared<radius*radius){
      float distance=sqrt(distanceSquared);
      float attenuation=1.0-smoothstep(radius*.18,radius,distance);
      horizonCos=max(horizonCos,mix(-1.0,dot(view,delta/distance),attenuation));
     }
    }
   }
  }
  gtaoTotal+=gtaoHalfSlice(normal,view,axis,projection.xy,horizonCos);
 }
 float visibility=gtaoTotal.y>1.e-6?clamp(gtaoTotal.x/gtaoTotal.y,0.0,1.0):1.0;
 float occlusion=clamp(mix(1.0,visibility,clamp(strength,0.0,1.0)),.62,1.0);
 gl_FragColor=vec4(vec3(occlusion),1.0);
}
)GLSL";
        const std::string vsText=storylandAndroidShader(vertex,true);
        const std::string fsText=storylandAndroidShader(fragment,false);
        const char* vsSource=vsText.c_str();const char* fsSource=fsText.c_str();
        const GLuint vs=glCreateShader(GL_VERTEX_SHADER),fs=glCreateShader(GL_FRAGMENT_SHADER);
        if(!vs||!fs){if(vs)glDeleteShader(vs);if(fs)glDeleteShader(fs);return;}
        glShaderSource(vs,1,&vsSource,nullptr);glCompileShader(vs);
        glShaderSource(fs,1,&fsSource,nullptr);glCompileShader(fs);
        GLint vertexOk=0,fragmentOk=0;glGetShaderiv(vs,GL_COMPILE_STATUS,&vertexOk);glGetShaderiv(fs,GL_COMPILE_STATUS,&fragmentOk);
        if(vertexOk&&fragmentOk){program=glCreateProgram();glAttachShader(program,vs);glAttachShader(program,fs);glLinkProgram(program);
            GLint linked=0;glGetProgramiv(program,GL_LINK_STATUS,&linked);if(!linked){glDeleteProgram(program);program=0;}}
        glDeleteShader(vs);glDeleteShader(fs);
    }
};
#endif
