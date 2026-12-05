#pragma once

#include <algorithm>
#include <string>

// Medium uses a small bright-pass halo, without adding lights to the world.
// OpenGL declarations and the Android compatibility layer are supplied by the
// renderer that includes this header.
class StorylandAeroMediumGlow {
public:
    bool draw(const void* context) {
        if(!context)return false;
        if(context!=context_) {
            context_=context;
            program_=texture_=framebuffer_=0;
            width_=height_=0;
        }
        GLint viewport[4]{},program=0,active=0,readFramebuffer=0,drawFramebuffer=0;
        GLint texture=0,samples=0,matrixMode=0,pixelBuffer=0;
        GLint alignment=4,rowLength=0,skipRows=0,skipPixels=0;
        glGetIntegerv(GL_VIEWPORT,viewport);
        if(viewport[2]<=0||viewport[3]<=0||viewport[2]>8192||viewport[3]>8192)return false;
        if(!program_)program_=makeProgram();
        if(!program_)return false;
        glGetIntegerv(GL_CURRENT_PROGRAM,&program);
        glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&readFramebuffer);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&drawFramebuffer);
        glGetIntegerv(GL_SAMPLES,&samples);
        glGetIntegerv(GL_MATRIX_MODE,&matrixMode);
        glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&pixelBuffer);
        glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);glGetIntegerv(GL_UNPACK_ROW_LENGTH,&rowLength);
        glGetIntegerv(GL_UNPACK_SKIP_ROWS,&skipRows);glGetIntegerv(GL_UNPACK_SKIP_PIXELS,&skipPixels);
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS,0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
        if(!texture_)glGenTextures(1,&texture_);
        glBindTexture(GL_TEXTURE_2D,texture_);
        if(width_!=viewport[2]||height_!=viewport[3]) {
            width_=viewport[2];height_=viewport[3];
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width_,height_,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        }
        bool ready=texture_!=0;
        if(ready&&samples>1) {
            if(!framebuffer_)glGenFramebuffers(1,&framebuffer_);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER,framebuffer_);
            glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture_,0);
            ready=framebuffer_&&glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
            if(ready) {
                glDisable(GL_SCISSOR_TEST);
                glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(drawFramebuffer));
                glBlitFramebuffer(viewport[0],viewport[1],viewport[0]+width_,viewport[1]+height_,
                    0,0,width_,height_,GL_COLOR_BUFFER_BIT,GL_NEAREST);
            }
        } else if(ready) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(drawFramebuffer));
            glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],width_,height_);
        }
        glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(readFramebuffer));
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,GLuint(drawFramebuffer));
        glPixelStorei(GL_UNPACK_ALIGNMENT,alignment);glPixelStorei(GL_UNPACK_ROW_LENGTH,rowLength);
        glPixelStorei(GL_UNPACK_SKIP_ROWS,skipRows);glPixelStorei(GL_UNPACK_SKIP_PIXELS,skipPixels);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER,GLuint(pixelBuffer));
        if(ready) {
            glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);
            glDisable(GL_CULL_FACE);glDisable(GL_LIGHTING);glDisable(GL_FOG);
            glDisable(GL_ALPHA_TEST);glDisable(GL_SCISSOR_TEST);glDisable(GL_STENCIL_TEST);
            glEnable(GL_BLEND);glBlendEquation(GL_FUNC_ADD);glBlendFunc(GL_ONE,GL_ONE);
            glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);
            glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
            glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
            glUseProgram(program_);
            glUniform1i(glGetUniformLocation(program_,"scene"),0);
            glUniform2f(glGetUniformLocation(program_,"pixel"),1.0f/width_,1.0f/height_);
            glBegin(GL_QUADS);
            glTexCoord2f(0,0);glVertex2f(-1,-1);
            glTexCoord2f(1,0);glVertex2f(1,-1);
            glTexCoord2f(1,1);glVertex2f(1,1);
            glTexCoord2f(0,1);glVertex2f(-1,1);
            glEnd();
            glMatrixMode(GL_MODELVIEW);glPopMatrix();
            glMatrixMode(GL_PROJECTION);glPopMatrix();
        }
        glUseProgram(GLuint(program));
        glBindTexture(GL_TEXTURE_2D,GLuint(texture));
        glPopAttrib();
        glActiveTexture(GLenum(active));glMatrixMode(GLenum(matrixMode));
        return ready;
    }

    void release(const void* context) {
        if(context&&context==context_) {
            if(program_)glDeleteProgram(program_);
            if(texture_)glDeleteTextures(1,&texture_);
            if(framebuffer_)glDeleteFramebuffers(1,&framebuffer_);
        }
        context_=nullptr;program_=texture_=framebuffer_=0;width_=height_=0;
    }

private:
    static GLuint compile(GLenum kind,const char* source) {
#ifdef __ANDROID__
        const std::string translated=storylandAndroidShader(source,kind==GL_VERTEX_SHADER);
        source=translated.c_str();
#endif
        const GLuint shader=glCreateShader(kind);
        if(!shader)return 0;
        glShaderSource(shader,1,&source,nullptr);glCompileShader(shader);
        GLint valid=0;glGetShaderiv(shader,GL_COMPILE_STATUS,&valid);
        if(!valid){glDeleteShader(shader);return 0;}
        return shader;
    }

    static GLuint makeProgram() {
        static constexpr const char* vertex=R"GLSL(#version 120
varying vec2 uv;
void main(){gl_Position=gl_Vertex;uv=gl_MultiTexCoord0.xy;}
)GLSL";
        static constexpr const char* fragment=R"GLSL(#version 120
uniform sampler2D scene;
uniform vec2 pixel;
varying vec2 uv;
vec3 bright(vec2 offset){return max(texture2D(scene,uv+offset).rgb-vec3(0.74),vec3(0.0));}
void main(){
 vec3 glow=bright(pixel*vec2(-3.0,-3.0))+bright(pixel*vec2(3.0,-3.0));
 glow+=bright(pixel*vec2(-3.0,3.0))+bright(pixel*vec2(3.0,3.0));
 gl_FragColor=vec4(glow*0.12,0.0);
}
)GLSL";
        const GLuint vs=compile(GL_VERTEX_SHADER,vertex),fs=compile(GL_FRAGMENT_SHADER,fragment);
        if(!vs||!fs){if(vs)glDeleteShader(vs);if(fs)glDeleteShader(fs);return 0;}
        const GLuint program=glCreateProgram();
        if(program){glAttachShader(program,vs);glAttachShader(program,fs);glLinkProgram(program);}
        glDeleteShader(vs);glDeleteShader(fs);
        GLint valid=0;if(program)glGetProgramiv(program,GL_LINK_STATUS,&valid);
        if(!valid){if(program)glDeleteProgram(program);return 0;}
        return program;
    }

    const void* context_=nullptr;
    GLuint program_=0,texture_=0,framebuffer_=0;
    int width_=0,height_=0;
};
