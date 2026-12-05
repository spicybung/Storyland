#include "src/graphics/storyland_aero_celestial.h"
#include "src/graphics/storyland_aero_water_scene_gl.h"
#include "src/shaders/storyland_aero_portable.h"

using StorylandWaterMatrix4fv=void (APIENTRY*)(GLint,GLsizei,GLboolean,const GLfloat*);
using StorylandWaterUniform4f=void (APIENTRY*)(GLint,GLfloat,GLfloat,GLfloat,GLfloat);
static StorylandWaterMatrix4fv gAeroWaterMatrix4fv=nullptr;
static StorylandWaterUniform4f gAeroWaterUniform4f=nullptr;
static StorylandAeroWaterSceneGl gAeroWaterScene;
static std::array<float,16> gAeroWaterInverseProjection{};
static std::array<GLint,2> gAeroWaterPreviousTextures{};
static GLuint gAeroWaterProgram=0;
static HGLRC gAeroWaterOwner=nullptr;
static bool gAeroWaterSceneReady=false,gAeroWaterSceneBound=false;

static GLuint prepareAeroWaterProgram() {
    if(!gAeroEnabled||storylandDx::active()||!loadStoriesShaderFunctions())return 0;
    const HGLRC context=wglGetCurrentContext();
    if(!context)return 0;
    if(gAeroWaterOwner!=context) {
        gAeroWaterOwner=context;
        gAeroWaterProgram=0;
        gAeroWaterMatrix4fv=nullptr;
        gAeroWaterUniform4f=nullptr;
        gAeroWaterSceneReady=gAeroWaterSceneBound=false;
    }
    if(gAeroWaterProgram)return gAeroWaterProgram;
    const char* vertex=StorylandPortableWaterVertex;
    const char* fragment=StorylandPortableWaterFragment;
    std::string error;
    const GLuint vs=compileStoriesShader(GL_VERTEX_SHADER,vertex,error);
    if(!vs){gStoriesShaderStatus="Aero water vertex shader: "+error;return 0;}
    const GLuint fs=compileStoriesShader(GL_FRAGMENT_SHADER,fragment,error);
    if(!fs){pglDeleteShader(vs);gStoriesShaderStatus="Aero water fragment shader: "+error;return 0;}
    const GLuint program=pglCreateProgram();
    pglAttachShader(program,vs);pglAttachShader(program,fs);pglLinkProgram(program);
    pglDeleteShader(vs);pglDeleteShader(fs);
    GLint linked=0;pglGetProgramiv(program,GL_LINK_STATUS,&linked);
    if(!linked){pglDeleteProgram(program);gStoriesShaderStatus="Aero water shader link failed.";return 0;}
    gAeroWaterProgram=program;
    return program;
}

static bool prepareAeroHighWaterScene() {
    gAeroWaterSceneReady=false;
    if(!gAeroEnabled||gAeroQuality!=4||gMafia2Enabled||storylandDx::active()||
        (gPlayTestActive&&gPlayTestRuntime.waterIsLava)||
        gPlayTestUnderwaterFrame.immersion>0.0f||gPlayTestUnderwaterRendered||
        !prepareAeroWaterProgram()||!pglActiveTexture)return false;
    if(!gAeroWaterMatrix4fv)gAeroWaterMatrix4fv=
        reinterpret_cast<StorylandWaterMatrix4fv>(getOpenGlProcAddress("glUniformMatrix4fv"));
    if(!gAeroWaterUniform4f)gAeroWaterUniform4f=
        reinterpret_cast<StorylandWaterUniform4f>(getOpenGlProcAddress("glUniform4f"));
    if(!gAeroWaterMatrix4fv||!gAeroWaterUniform4f)return false;
    float projection[16],view[16],inverseView[16];
    glGetFloatv(GL_PROJECTION_MATRIX,projection);
    glGetFloatv(GL_MODELVIEW_MATRIX,view);
    const float scale=std::sqrt(view[0]*view[0]+view[1]*view[1]+view[2]*view[2]);
    if(!std::isfinite(scale)||scale<=.0001f||!aeroInverse(view,inverseView)||
        !aeroInverse(projection,gAeroWaterInverseProjection.data()))return false;
    gAeroWaterSceneReady=gAeroWaterScene.capture(wglGetCurrentContext(),
        [](GLenum unit){pglActiveTexture(unit);});
    return gAeroWaterSceneReady;
}

static bool beginAeroWater(float time,bool textured,const StorylandWaterReaction* reaction,GLuint reactionTexture) {
    const GLuint program=prepareAeroWaterProgram();
    if(!program)return false;
    float view[16],inverse[16];glGetFloatv(GL_MODELVIEW_MATRIX,view);
    if(!aeroInverse(view,inverse))return false;
    pglUseProgram(program);
    auto scalar=[&](const char* name,float value){pglUniform1f(pglGetUniformLocation(program,name),value);};
    auto color=[&](const char* name,const StorylandSkyColor& value){pglUniform3f(pglGetUniformLocation(program,name),value.r,value.g,value.b);};
    const auto& sky=gStoriesSky.state();
    scalar("time",time);scalar("wind",gPlayTestMissionVm.vcs?
        gPlayTestMissionEnvironment.vcsSwimmingBoundary.waterWind(sky.windStrength):std::clamp(sky.windStrength,0.0f,1.0f));
    scalar("lavaMode",gPlayTestActive&&gPlayTestRuntime.waterIsLava?1.0f:0.0f);
    pglUniform1i(pglGetUniformLocation(program,"halloweenSeabedGlow"),
        gPlayTestUnderwaterFrame.halloweenSeabedGlow?1:0);
    scalar("lavaEmission",gPlayTestActive&&gPlayTestRuntime.waterIsLava&&gAeroQuality>=2&&!gMafia2Enabled?1.0f:0.0f);
    scalar("lavaUltra",gPlayTestActive&&gPlayTestRuntime.waterIsLava&&gAeroQuality>=3&&!gMafia2Enabled?1.0f:0.0f);
    const auto celestial=storylandAeroCelestial(sky.sunDirectionZ,sky.moonDirectionZ,sky.moon.a,sky.rainIntensity);
    scalar("rain",std::clamp(sky.rainIntensity,0.0f,1.0f));
    scalar("sunVisibility",celestial.sun);scalar("moonVisibility",celestial.moon);
    const float scale=std::sqrt(view[0]*view[0]+view[1]*view[1]+view[2]*view[2]);
    scalar("fogStart",sky.worldFogStart*scale);scalar("fogEnd",sky.worldFarClip*scale);
    color("skyHorizon",sky.horizon);color("skyZenith",sky.zenith);
    color("skyLower",sky.lower);color("sunColor",sky.sunCore);color("moonColor",sky.moon);color("fogColor",sky.fog);
    pglUniform3f(pglGetUniformLocation(program,"sunDirection"),sky.sunDirectionX,sky.sunDirectionY,sky.sunDirectionZ);
    pglUniform3f(pglGetUniformLocation(program,"moonDirection"),sky.moonDirectionX,sky.moonDirectionY,sky.moonDirectionZ);
    pglUniform3f(pglGetUniformLocation(program,"cameraPosition"),inverse[12],inverse[13],inverse[14]);
    pglUniform1i(pglGetUniformLocation(program,"waterTexture"),0);
    pglUniform1i(pglGetUniformLocation(program,"textured"),textured?1:0);
    const bool high=gAeroQuality==4&&!gMafia2Enabled;
    pglUniform1i(pglGetUniformLocation(program,"ultraHigh"),high?1:0);
    const bool sceneReady=high&&gAeroWaterSceneReady&&pglActiveTexture;
    pglUniform1i(pglGetUniformLocation(program,"sceneAvailable"),sceneReady?1:0);
    pglUniform1i(pglGetUniformLocation(program,"sceneColor"),2);
    pglUniform1i(pglGetUniformLocation(program,"sceneDepth"),3);
    gAeroWaterSceneBound=false;
    if(sceneReady) {
        gAeroWaterMatrix4fv(pglGetUniformLocation(program,"inverseProjection"),1,GL_FALSE,
            gAeroWaterInverseProjection.data());
        gAeroWaterMatrix4fv(pglGetUniformLocation(program,"worldToEye"),1,GL_FALSE,view);
        const auto& viewport=gAeroWaterScene.viewport();
        gAeroWaterUniform4f(pglGetUniformLocation(program,"sceneViewport"),
            float(viewport[0]),float(viewport[1]),float(viewport[2]),float(viewport[3]));
        scalar("worldPerEye",1.0f/scale);
        for(unsigned index=0;index<2;++index) {
            pglActiveTexture(GL_TEXTURE0+2+index);
            glGetIntegerv(GL_TEXTURE_BINDING_2D,&gAeroWaterPreviousTextures[index]);
            glBindTexture(GL_TEXTURE_2D,index==0?gAeroWaterScene.colorTexture():gAeroWaterScene.depthTexture());
        }
        pglActiveTexture(GL_TEXTURE0);
        gAeroWaterSceneBound=true;
    }
    const size_t lightCount=std::min<size_t>(8,gAeroPointLights.size());
    pglUniform1i(pglGetUniformLocation(program,"localLightCount"),int(lightCount));
    for(size_t index=0;index<lightCount;++index) {
        const auto& light=gAeroPointLights[index];
        const std::string suffix="["+std::to_string(index)+"]";
        pglUniform3f(pglGetUniformLocation(program,("localLightPosition"+suffix).c_str()),
            light.position.x,light.position.y,light.position.z);
        pglUniform3f(pglGetUniformLocation(program,("localLightColor"+suffix).c_str()),
            light.color[0],light.color[1],light.color[2]);
        pglUniform1f(pglGetUniformLocation(program,("localLightRadius"+suffix).c_str()),light.radius);
    }
    const bool reactions=gAeroQuality>=3&&reaction&&reaction->ready()&&reactionTexture&&pglActiveTexture;
    pglUniform1i(pglGetUniformLocation(program,"reactionEnabled"),reactions?1:0);
    pglUniform1i(pglGetUniformLocation(program,"reactionTexture"),1);
    if(reactions) {
        pglUniform3f(pglGetUniformLocation(program,"reactionOrigin"),reaction->west(),reaction->south(),0.0f);
        const float inverseSize=1.0f/reaction->extent();
        pglUniform3f(pglGetUniformLocation(program,"reactionInvExtent"),inverseSize,inverseSize,0.0f);
        pglUniform3f(pglGetUniformLocation(program,"reactionTexel"),
            1.0f/StorylandWaterReaction::Width,1.0f/StorylandWaterReaction::Height,0.0f);
        pglActiveTexture(GL_TEXTURE1);
        glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,reactionTexture);
        pglActiveTexture(GL_TEXTURE0);
    }
    return true;
}

static void endAeroWater() {
    pglUseProgram(0);
    if(gAeroWaterSceneBound&&pglActiveTexture) {
        for(unsigned index=0;index<2;++index) {
            pglActiveTexture(GL_TEXTURE0+2+index);
            glBindTexture(GL_TEXTURE_2D,GLuint(gAeroWaterPreviousTextures[index]));
        }
        pglActiveTexture(GL_TEXTURE0);
    }
    gAeroWaterSceneBound=gAeroWaterSceneReady=false;
}

static void releaseAeroWater(HGLRC context) {
    gAeroWaterScene.release(context);
    if(context&&context==gAeroWaterOwner&&gAeroWaterProgram&&pglDeleteProgram)
        pglDeleteProgram(gAeroWaterProgram);
    gAeroWaterProgram=0;
    gAeroWaterOwner=nullptr;
    gAeroWaterMatrix4fv=nullptr;
    gAeroWaterUniform4f=nullptr;
    gAeroWaterSceneReady=gAeroWaterSceneBound=false;
}
