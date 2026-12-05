#include "src/shaders/storyland_lava_glow.h"
#ifndef GL_SAMPLES
#define GL_SAMPLES 0x80A9
#endif
#ifndef GL_FUNC_ADD
#define GL_FUNC_ADD 0x8006
#endif

// A small additive bright pass for the molten surface. The pass reads the
// rendered scene after water; it does not alter standard shader profiles.
static void storylandDrawWindowsLavaGlow() {
    if(!gStorylandDisplaySettings.showWater||!gPlayTestActive||!gPlayTestRuntime.waterIsLava||
        !gDtzArchive.nativeWorld().waterEnabled||
        !gAeroEnabled||gAeroQuality<2||gMafia2Enabled||storylandDx::active()||
        !pglActiveTexture||!pglCreateShader||!pglUseProgram||!pglGetUniformLocation||
        !pglUniform1i||!pglUniform2f||!pglCreateProgram||!pglAttachShader||!pglLinkProgram||
        !pglGetProgramiv||!pglDeleteShader||!pglDeleteProgram)return;
    const HGLRC context=wglGetCurrentContext();if(!context)return;
    static HGLRC owner=nullptr;static GLuint program=0,texture=0;static int width=0,height=0;
    if(owner!=context) {owner=context;program=texture=0;width=height=0;}
    GLint viewport[4]{},samples=0;
    glGetIntegerv(GL_VIEWPORT,viewport);glGetIntegerv(GL_SAMPLES,&samples);
    if(samples||viewport[2]<=0||viewport[3]<=0)return;
    if(!program) {
        std::string error;
        const GLuint vertex=compileStoriesShader(GL_VERTEX_SHADER,StorylandLavaGlowVertex,error);
        if(!vertex)return;
        const GLuint fragment=compileStoriesShader(GL_FRAGMENT_SHADER,StorylandLavaGlowFragment,error);
        if(!fragment) {pglDeleteShader(vertex);return;}
        program=pglCreateProgram();
        if(program) {pglAttachShader(program,vertex);pglAttachShader(program,fragment);pglLinkProgram(program);}
        pglDeleteShader(vertex);pglDeleteShader(fragment);
        GLint linked=0;if(program)pglGetProgramiv(program,GL_LINK_STATUS,&linked);
        if(!linked) {if(program)pglDeleteProgram(program);program=0;return;}
    }
    GLint oldProgram=0,oldActive=0,oldTexture=0,oldMatrix=0;
    glGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);glGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);
    glGetIntegerv(GL_MATRIX_MODE,&oldMatrix);pglActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTexture);glPushAttrib(GL_ALL_ATTRIB_BITS);
    if(!texture)glGenTextures(1,&texture);glBindTexture(GL_TEXTURE_2D,texture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    if(width!=viewport[2]||height!=viewport[3]) {
        glCopyTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,viewport[0],viewport[1],viewport[2],viewport[3],0);
        width=viewport[2];height=viewport[3];
    } else glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],width,height);
    pglUseProgram(program);pglUniform1i(pglGetUniformLocation(program,"scene"),0);
    pglUniform2f(pglGetUniformLocation(program,"pixel"),1.0f/float(width),1.0f/float(height));
    glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_BLEND);glDisable(GL_ALPHA_TEST);
    glDisable(GL_SCISSOR_TEST);glDisable(GL_CULL_FACE);glDisable(GL_LIGHTING);glDisable(GL_FOG);
    glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);
    using BlendEquation=void (APIENTRY*)(GLenum);
    const auto blendEquation=reinterpret_cast<BlendEquation>(getOpenGlProcAddress("glBlendEquation"));
    if(blendEquation)blendEquation(GL_FUNC_ADD);
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    glBegin(GL_TRIANGLE_STRIP);
    glTexCoord2f(0,0);glVertex2f(-1,-1);glTexCoord2f(1,0);glVertex2f(1,-1);
    glTexCoord2f(0,1);glVertex2f(-1,1);glTexCoord2f(1,1);glVertex2f(1,1);
    glEnd();
    glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GLenum(oldMatrix));
    pglUseProgram(GLuint(oldProgram));glPopAttrib();glBindTexture(GL_TEXTURE_2D,GLuint(oldTexture));
    pglActiveTexture(GLenum(oldActive));
}
