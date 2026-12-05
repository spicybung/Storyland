#pragma once

#ifndef __ANDROID__
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>

#ifndef GL_READ_FRAMEBUFFER
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#define GL_READ_FRAMEBUFFER_BINDING 0x8CAA
#endif

// Depth-derived screen-space ambient occlusion for the portable OpenGL renderer.
// It runs after opaque geometry and before screen overlays; no game assets are required.
class StorylandAeroSsaoGl {
public:
    GLuint depthTexture() const {return texture;}
    int textureWidth() const {return width;}
    int textureHeight() const {return height;}
    bool draw(const float* projection, const void* context, float strength=1.0f,int directions=8,
              std::uint64_t maximumPixels=4194304u, bool indirect=false) {
        if (!context || !projection || !std::isfinite(projection[0]) ||
            !std::isfinite(projection[5]) || !std::isfinite(projection[10]) ||
            !std::isfinite(projection[14]) || std::abs(projection[0]) < 1.e-6f ||
            std::abs(projection[5]) < 1.e-6f || std::abs(projection[14]) < 1.e-6f)
            return false;
        if (context != currentContext) {
            currentContext = context;
            program = texture = colorTexture = 0;
            width = height = colorWidth = colorHeight = 0;
            attempted = false;
        }
        // A zero-strength call is a depth-only capture used by sun rays.
        // It must not compile or execute the screen-space occlusion shader.
        const bool shade=std::isfinite(strength)&&strength>0.0f;
        if (shade && !program && !attempted) createProgram();
        if (shade && !program) return false;
        GLint viewport[4]{}, depthBits=0, samples=0;
        glGetIntegerv(GL_VIEWPORT,viewport);
        glGetIntegerv(GL_DEPTH_BITS,&depthBits);
        glGetIntegerv(GL_SAMPLES,&samples);
        const int w=viewport[2], h=viewport[3];
        // Multisampled depth requires a separate resolved depth target. Avoid
        // an invalid copy until that backend supplies one.
        if (w<=0 || h<=0 || depthBits<16 || samples>0 ||
            std::uint64_t(w)*std::uint64_t(h)>maximumPixels)
            return false;
        GLint oldProgram=0, oldActive=0, oldTexture=0, oldColorTexture=0, oldMatrix=0;
        glGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);
        glGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTexture);
        glActiveTexture(GL_TEXTURE1);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldColorTexture);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_MATRIX_MODE,&oldMatrix);
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        // A host may render to one framebuffer while leaving a different one
        // bound for reading. Capture the scene that is being drawn, then put
        // its independent read binding back before returning to the host.
        GLint oldReadFramebuffer=0, drawFramebuffer=0;
        bool restoreReadFramebuffer=false;
        const char* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
        int major=0, minor=0;
        if(version)std::sscanf(version,"%d.%d",&major,&minor);
        bool splitFramebuffer=major>=3;
        if(!splitFramebuffer) {
            const char* extensions=reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
            const char* found=extensions?std::strstr(extensions,"GL_ARB_framebuffer_object"):nullptr;
            if(found) {
                constexpr size_t length=sizeof("GL_ARB_framebuffer_object")-1;
                splitFramebuffer=(found==extensions||found[-1]==' ')&&
                    (found[length]=='\0'||found[length]==' ');
            }
        }
        if(splitFramebuffer) {
            glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&oldReadFramebuffer);
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&drawFramebuffer);
            if(oldReadFramebuffer!=drawFramebuffer) {
                glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(drawFramebuffer));
                restoreReadFramebuffer=true;
            }
        }
        GLint oldReadBuffer=GL_NONE, drawBuffer=GL_NONE;
        glGetIntegerv(GL_READ_BUFFER,&oldReadBuffer);
        glGetIntegerv(GL_DRAW_BUFFER,&drawBuffer);
        const bool restoreReadBuffer=drawBuffer!=GL_NONE&&oldReadBuffer!=drawBuffer;
        if(restoreReadBuffer)glReadBuffer(GLenum(drawBuffer));
        if (!texture) glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D,texture);
        if (width!=w || height!=h) {
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_NONE);
            glCopyTexImage2D(GL_TEXTURE_2D,0,depthBits>=24?GL_DEPTH_COMPONENT24:GL_DEPTH_COMPONENT16,
                viewport[0],viewport[1],w,h,0);
            GLint allocated=0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&allocated);
            if (allocated==w) {width=w;height=h;}
        } else {
            glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],w,h);
        }
        bool success=texture && width==w && height==h;
        if (success && shade) {
            bool useIndirect=indirect&&drawBuffer!=GL_NONE;
            if (useIndirect) {
                glActiveTexture(GL_TEXTURE1);
                if (!colorTexture) glGenTextures(1,&colorTexture);
                glBindTexture(GL_TEXTURE_2D,colorTexture);
                if (colorWidth!=w || colorHeight!=h) {
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
                    glCopyTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,viewport[0],viewport[1],w,h,0);
                    GLint allocated=0;
                    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&allocated);
                    if (allocated==w) {colorWidth=w;colorHeight=h;}
                } else {
                    glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],w,h);
                }
                useIndirect=colorTexture && colorWidth==w && colorHeight==h && glGetError()==GL_NO_ERROR;
                glActiveTexture(GL_TEXTURE0);
            }
            glUseProgram(program);
            glUniform1i(glGetUniformLocation(program,"depthTexture"),0);
            glUniform1i(glGetUniformLocation(program,"sceneTexture"),1);
            glUniform1i(glGetUniformLocation(program,"indirectEnabled"),useIndirect?1:0);
            glUniform2f(glGetUniformLocation(program,"viewportSize"),float(w),float(h));
            glUniform4f(glGetUniformLocation(program,"projection"),
                projection[0],projection[5],projection[10],projection[14]);
            glUniform1f(glGetUniformLocation(program,"strength"),
                std::isfinite(strength)?std::clamp(strength,0.0f,1.0f):0.0f);
            glUniform1i(glGetUniformLocation(program,"directions"),std::clamp(directions,1,8));
            glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
            glDisable(GL_ALPHA_TEST);glDisable(GL_SCISSOR_TEST);glDisable(GL_CULL_FACE);
            glDisable(GL_STENCIL_TEST);glDisable(GL_FOG);glDisable(GL_LIGHTING);
            glDisable(GL_COLOR_LOGIC_OP);glDisable(GL_DITHER);
            for(unsigned index=0;index<6;++index)glDisable(GL_CLIP_PLANE0+index);
            if(useIndirect) glDisable(GL_BLEND);
            else {glEnable(GL_BLEND);glBlendEquation(GL_FUNC_ADD);glBlendFunc(GL_ZERO,GL_SRC_COLOR);}
            glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);
            glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
            glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
            glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
            glBegin(GL_TRIANGLE_STRIP);
            glTexCoord2f(0,0);glVertex2f(-1,-1);
            glTexCoord2f(1,0);glVertex2f(1,-1);
            glTexCoord2f(0,1);glVertex2f(-1,1);
            glTexCoord2f(1,1);glVertex2f(1,1);
            glEnd();
            glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();
        }
        if(restoreReadBuffer)glReadBuffer(GLenum(oldReadBuffer));
        if(restoreReadFramebuffer)glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(oldReadFramebuffer));
        glMatrixMode(GLenum(oldMatrix));
        glUseProgram(GLuint(oldProgram));
        glPopAttrib();
        glBindTexture(GL_TEXTURE_2D,GLuint(oldTexture));
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D,GLuint(oldColorTexture));
        glActiveTexture(GLenum(oldActive));
        return success;
    }

    void release(const void* context) {
        if (context && context==currentContext) {
            if (program) glDeleteProgram(program);
            if (texture) glDeleteTextures(1,&texture);
            if (colorTexture) glDeleteTextures(1,&colorTexture);
        }
        currentContext=nullptr;program=texture=colorTexture=0;width=height=colorWidth=colorHeight=0;attempted=false;
    }

private:
    const void* currentContext=nullptr;
    GLuint program=0,texture=0,colorTexture=0;
    int width=0,height=0,colorWidth=0,colorHeight=0;
    bool attempted=false;

    void createProgram() {
        attempted=true;
        static const char* vertex=R"GLSL(#version 120
varying vec2 uv;
void main(){gl_Position=gl_Vertex;uv=gl_MultiTexCoord0.xy;}
)GLSL";
        static const char* fragment=R"GLSL(#version 120
uniform sampler2D depthTexture;
uniform sampler2D sceneTexture;
uniform vec2 viewportSize;
uniform vec4 projection;
uniform float strength;
uniform int directions;
uniform int indirectEnabled;
varying vec2 uv;
vec3 positionAt(vec2 at,float depth){
 float denominator=depth*2.0-1.0+projection.z;
 if(abs(denominator)<1.e-6)denominator=denominator<=0.0?-1.e-6:1.e-6;
 float z=-projection.w/denominator;
 return vec3(-z*(at*2.0-1.0)/projection.xy,z);
}
vec3 normalAt(vec2 centerUv,vec3 center){
 vec2 pixel=1.0/viewportSize;
 vec2 left=clamp(centerUv-vec2(pixel.x,0.0),vec2(0.0),vec2(1.0));
 vec2 right=clamp(centerUv+vec2(pixel.x,0.0),vec2(0.0),vec2(1.0));
 vec2 down=clamp(centerUv-vec2(0.0,pixel.y),vec2(0.0),vec2(1.0));
 vec2 up=clamp(centerUv+vec2(0.0,pixel.y),vec2(0.0),vec2(1.0));
 vec3 l=positionAt(left,texture2D(depthTexture,left).r);
 vec3 r=positionAt(right,texture2D(depthTexture,right).r);
 vec3 d=positionAt(down,texture2D(depthTexture,down).r);
 vec3 u=positionAt(up,texture2D(depthTexture,up).r);
 vec3 dx=abs(l.z-center.z)<abs(r.z-center.z)?center-l:r-center;
 vec3 dy=abs(d.z-center.z)<abs(u.z-center.z)?center-d:u-center;
 vec3 normal=cross(dx,dy);
 float normalLength=dot(normal,normal);
 normal=normalLength>1.e-12&&normalLength<1.e20?normal*inversesqrt(normalLength):vec3(0.0,0.0,1.0);
 return normal.z<0.0?-normal:normal;
}
vec3 sourceNormalAt(vec2 at,vec3 center){
 vec2 pixel=1.0/viewportSize;
 vec2 right=at+vec2(pixel.x,0.0),up=at+vec2(0.0,pixel.y);
 if(right.x>=1.0||up.y>=1.0)return vec3(0.0);
 float rightDepth=texture2D(depthTexture,right).r,upDepth=texture2D(depthTexture,up).r;
 if(rightDepth>=.999995||upDepth>=.999995)return vec3(0.0);
 vec3 dx=positionAt(right,rightDepth)-center,dy=positionAt(up,upDepth)-center;
 // A discontinuity is not a usable tangent; avoid gathering light across it.
 float maximumStep=max(.25,abs(center.z)*.05);
 if(abs(dx.z)>maximumStep||abs(dy.z)>maximumStep)return vec3(0.0);
 vec3 normal=cross(dx,dy);
 float lengthSquared=dot(normal,normal);
 if(lengthSquared<=1.e-12||lengthSquared>=1.e20)return vec3(0.0);
 normal*=inversesqrt(lengthSquared);
 return normal.z<0.0?-normal:normal;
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
 if(strength<=0.0){gl_FragColor=vec4(1.0);return;}
 float depth=texture2D(depthTexture,uv).r;
 if(depth>=.999995){gl_FragColor=indirectEnabled!=0?texture2D(sceneTexture,uv):vec4(1.0);return;}
 vec3 position=positionAt(uv,depth), normal=normalAt(uv,position);
 float radius=2.5;
 float pixels=clamp(radius*abs(projection.y)*viewportSize.y*.5/max(-position.z,radius),2.0,36.0);
 float viewLengthSquared=dot(position,position);
 vec3 view=viewLengthSquared>1.e-12&&viewLengthSquared<1.e20?
     -position*inversesqrt(viewLengthSquared):vec3(0.0,0.0,1.0);
 if(dot(normal,view)<0.0)normal=-normal;
 vec2 gtaoTotal=vec2(0.0);
 vec3 indirect=vec3(0.0);
 for(int direction=0;direction<8;direction++){
  if(direction>=directions)break;
  float angle=float(direction)*6.28318530718/float(directions);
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
      float horizon=max(dot(normal,delta/distance)-.075,0.0);
      float attenuation=1.0-smoothstep(radius*.18,radius,distance);
      // The finite radius is conservatively faded to an open horizon.
      horizonCos=max(horizonCos,mix(-1.0,dot(view,delta/distance),attenuation));
      if(indirectEnabled!=0&&ring==3&&mod(float(direction),2.0)<.5&&distanceSquared>radius*radius*.0025){
       vec3 sourceNormal=sourceNormalAt(at,position+delta);
       float emitter=max(dot(sourceNormal,-delta/distance)-.035,0.0);
       float edge=smoothstep(.002,.035,min(min(at.x,at.y),min(1.0-at.x,1.0-at.y)));
       indirect+=clamp(texture2D(sceneTexture,at).rgb,0.0,1.0)*horizon*emitter*attenuation*edge;
      }
     }
    }
   }
  }
  gtaoTotal+=gtaoHalfSlice(normal,view,axis,projection.xy,horizonCos);
 }
 float visibility=gtaoTotal.y>1.e-6?clamp(gtaoTotal.x/gtaoTotal.y,0.0,1.0):1.0;
 float occlusion=clamp(mix(1.0,visibility,clamp(strength,0.0,1.0)),.62,1.0);
 if(indirectEnabled!=0){
  vec4 scene=texture2D(sceneTexture,uv);
  vec3 approximateAlbedo=clamp(scene.rgb,vec3(.04),vec3(.85));
  vec3 bounce=min(indirect*(.28/max(ceil(float(directions)*.5),1.0))*approximateAlbedo,vec3(.10));
  gl_FragColor=vec4(clamp(scene.rgb*occlusion+bounce,0.0,1.0),scene.a);
 }else gl_FragColor=vec4(vec3(occlusion),1.0);
}
)GLSL";
        const GLuint vs=glCreateShader(GL_VERTEX_SHADER), fs=glCreateShader(GL_FRAGMENT_SHADER);
        if (!vs || !fs) {if(vs)glDeleteShader(vs);if(fs)glDeleteShader(fs);return;}
        glShaderSource(vs,1,&vertex,nullptr);glCompileShader(vs);
        glShaderSource(fs,1,&fragment,nullptr);glCompileShader(fs);
        GLint a=0,b=0;glGetShaderiv(vs,GL_COMPILE_STATUS,&a);glGetShaderiv(fs,GL_COMPILE_STATUS,&b);
        if (a && b) {
            program=glCreateProgram();
            glAttachShader(program,vs);glAttachShader(program,fs);glLinkProgram(program);
            GLint linked=0;glGetProgramiv(program,GL_LINK_STATUS,&linked);
            if (!linked) {glDeleteProgram(program);program=0;}
        }
        glDeleteShader(vs);glDeleteShader(fs);
    }
};
#endif
