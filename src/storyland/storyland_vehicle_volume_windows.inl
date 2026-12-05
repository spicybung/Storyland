#include "src/graphics/storyland_aero_vehicle_volume_budget.h"
#include "src/shaders/storyland_aero_portable.h"

#ifndef GL_PIXEL_UNPACK_BUFFER
#define GL_PIXEL_UNPACK_BUFFER 0x88EC
#define GL_PIXEL_UNPACK_BUFFER_BINDING 0x88EF
#endif
#ifndef GL_SAMPLE_BUFFERS
#define GL_SAMPLE_BUFFERS 0x80A8
#endif

using StorylandVolumeGenRenderbuffers=void (APIENTRY*)(GLsizei,GLuint*);
using StorylandVolumeBindRenderbuffer=void (APIENTRY*)(GLenum,GLuint);
using StorylandVolumeRenderbufferStorage=void (APIENTRY*)(GLenum,GLenum,GLsizei,GLsizei);
using StorylandVolumeFramebufferRenderbuffer=void (APIENTRY*)(GLenum,GLenum,GLenum,GLuint);
using StorylandVolumeDeleteRenderbuffers=void (APIENTRY*)(GLsizei,const GLuint*);
using StorylandVolumeBindBuffer=void (APIENTRY*)(GLenum,GLuint);
using StorylandVolumeUniform3fv=void (APIENTRY*)(GLint,GLsizei,const GLfloat*);
using StorylandVolumeUniformMatrix4fv=void (APIENTRY*)(GLint,GLsizei,GLboolean,const GLfloat*);
static StorylandVolumeGenRenderbuffers volumeGenRenderbuffers=nullptr;
static StorylandVolumeBindRenderbuffer volumeBindRenderbuffer=nullptr;
static StorylandVolumeRenderbufferStorage volumeRenderbufferStorage=nullptr;
static StorylandVolumeFramebufferRenderbuffer volumeFramebufferRenderbuffer=nullptr;
static StorylandVolumeDeleteRenderbuffers volumeDeleteRenderbuffers=nullptr;
static StorylandVolumeBindBuffer volumeBindBuffer=nullptr;
static StorylandVolumeUniform3fv volumeUniform3fv=nullptr;
static StorylandVolumeUniformMatrix4fv volumeUniformMatrix4fv=nullptr;

static bool inverseMatrix(const float* input,float* output) {return aeroInverse(input,output);}
static void multiplyMatrices(const float* first,const float* second,float* output) {
    for(unsigned column=0;column<4;++column)for(unsigned row=0;row<4;++row) {
        float value=0;
        for(unsigned index=0;index<4;++index)value+=first[index*4+row]*second[column*4+index];
        output[column*4+row]=value;
    }
}
static void lookAt(const StorylandNativePoint& eye,const StorylandNativePoint& target,StorylandNativePoint up) {
    const auto normal=[](StorylandNativePoint point) {
        const float length=std::hypot(point.x,point.y,point.z);
        return length>0.00001f?StorylandNativePoint{point.x/length,point.y/length,point.z/length}:
            StorylandNativePoint{0,1,0};
    };
    const auto cross=[](const StorylandNativePoint& a,const StorylandNativePoint& b) {
        return StorylandNativePoint{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
    };
    const auto forward=normal({target.x-eye.x,target.y-eye.y,target.z-eye.z});
    auto right=cross(forward,up);
    if(std::hypot(right.x,right.y,right.z)<0.00001f)right=cross(forward,{0,1,0});
    right=normal(right);up=cross(right,forward);
    const float matrix[]={right.x,up.x,-forward.x,0,right.y,up.y,-forward.y,0,
        right.z,up.z,-forward.z,0,0,0,0,1};
    glMultMatrixf(matrix);glTranslatef(-eye.x,-eye.y,-eye.z);
}

#define glActiveTexture pglActiveTexture
#define glCreateShader pglCreateShader
#define glShaderSource pglShaderSource
#define glCompileShader pglCompileShader
#define glGetShaderiv pglGetShaderiv
#define glDeleteShader pglDeleteShader
#define glCreateProgram pglCreateProgram
#define glAttachShader pglAttachShader
#define glLinkProgram pglLinkProgram
#define glGetProgramiv pglGetProgramiv
#define glDeleteProgram pglDeleteProgram
#define glUseProgram pglUseProgram
#define glGetUniformLocation pglGetUniformLocation
#define glUniform1i pglUniform1i
#define glUniform1f pglUniform1f
#define glUniform3fv volumeUniform3fv
#define glUniformMatrix4fv volumeUniformMatrix4fv
#define glGenFramebuffers aeroGenFramebuffers
#define glBindFramebuffer aeroBindFramebuffer
#define glFramebufferTexture2D aeroFramebufferTexture2D
#define glCheckFramebufferStatus aeroCheckFramebufferStatus
#define glDeleteFramebuffers aeroDeleteFramebuffers
#define glGenRenderbuffers volumeGenRenderbuffers
#define glBindRenderbuffer volumeBindRenderbuffer
#define glRenderbufferStorage volumeRenderbufferStorage
#define glFramebufferRenderbuffer volumeFramebufferRenderbuffer
#define glDeleteRenderbuffers volumeDeleteRenderbuffers
#define glBindBuffer volumeBindBuffer
#include "src/graphics/storyland_aero_vehicle_volume_gl.h"
#include "src/graphics/storyland_aero_local_volume_gl.h"
#include "src/graphics/storyland_aero_clustered_gl.h"
#undef glBindBuffer
#undef glDeleteRenderbuffers
#undef glFramebufferRenderbuffer
#undef glRenderbufferStorage
#undef glBindRenderbuffer
#undef glGenRenderbuffers
#undef glDeleteFramebuffers
#undef glCheckFramebufferStatus
#undef glFramebufferTexture2D
#undef glBindFramebuffer
#undef glGenFramebuffers
#undef glUniformMatrix4fv
#undef glUniform3fv
#undef glUniform1f
#undef glUniform1i
#undef glGetUniformLocation
#undef glUseProgram
#undef glDeleteProgram
#undef glGetProgramiv
#undef glLinkProgram
#undef glAttachShader
#undef glCreateProgram
#undef glDeleteShader
#undef glGetShaderiv
#undef glCompileShader
#undef glShaderSource
#undef glCreateShader
#undef glActiveTexture

static StorylandAeroVehicleVolumeGl gStorylandVehicleVolumes;
static StorylandAeroLocalVolumeGl gStorylandLocalVolumes;
static StorylandAeroLocalVolumeSelection gStorylandFroxelSources;
static StorylandAeroClusteredGl gStorylandClusteredLights;
static std::vector<StorylandAeroClusterLight> gStorylandClusterSources;
static StorylandAeroVehicleVolumeBudget gStorylandVehicleVolumeBudget;
static GLuint gStorylandVolumeDepth=0,gStorylandVolumeShadowProgram=0;
static HGLRC gStorylandVolumeContext=nullptr;
static int gStorylandVolumeWidth=0,gStorylandVolumeHeight=0;

static void releaseStorylandVehicleVolumes() {
    const HGLRC context=wglGetCurrentContext();
    gStorylandVehicleVolumes.release(context);
    gStorylandLocalVolumes.release(context);
    gStorylandClusteredLights.release(context);
    if(context&&context==gStorylandVolumeContext) {
        if(gStorylandVolumeDepth)glDeleteTextures(1,&gStorylandVolumeDepth);
        if(gStorylandVolumeShadowProgram&&pglDeleteProgram)pglDeleteProgram(gStorylandVolumeShadowProgram);
    }
    gStorylandVolumeDepth=gStorylandVolumeShadowProgram=0;
    gStorylandVolumeWidth=gStorylandVolumeHeight=0;gStorylandVolumeContext=nullptr;
}

static bool prepareStorylandVehicleVolumeResources(int width,int height) {
    const HGLRC context=wglGetCurrentContext();
    if(!context||width<=0||height<=0||uint64_t(width)*height>4194304)return false;
    if(context!=gStorylandVolumeContext) {
        releaseStorylandVehicleVolumes();gStorylandVolumeContext=context;
    }
    if(!loadStoriesShaderFunctions()||!pglActiveTexture||!pglClientActiveTexture||!aeroGenFramebuffers||
       !aeroBindFramebuffer||!aeroFramebufferTexture2D||!aeroCheckFramebufferStatus||!aeroDeleteFramebuffers)return false;
    if(!volumeGenRenderbuffers||!volumeBindRenderbuffer||!volumeRenderbufferStorage||
       !volumeFramebufferRenderbuffer||!volumeDeleteRenderbuffers||!volumeBindBuffer||
       !volumeUniform3fv||!volumeUniformMatrix4fv) {
        volumeGenRenderbuffers=reinterpret_cast<StorylandVolumeGenRenderbuffers>(getOpenGlProcAddress("glGenRenderbuffers"));
        volumeBindRenderbuffer=reinterpret_cast<StorylandVolumeBindRenderbuffer>(getOpenGlProcAddress("glBindRenderbuffer"));
        volumeRenderbufferStorage=reinterpret_cast<StorylandVolumeRenderbufferStorage>(getOpenGlProcAddress("glRenderbufferStorage"));
        volumeFramebufferRenderbuffer=reinterpret_cast<StorylandVolumeFramebufferRenderbuffer>(getOpenGlProcAddress("glFramebufferRenderbuffer"));
        volumeDeleteRenderbuffers=reinterpret_cast<StorylandVolumeDeleteRenderbuffers>(getOpenGlProcAddress("glDeleteRenderbuffers"));
        volumeBindBuffer=reinterpret_cast<StorylandVolumeBindBuffer>(getOpenGlProcAddress("glBindBuffer"));
        volumeUniform3fv=reinterpret_cast<StorylandVolumeUniform3fv>(getOpenGlProcAddress("glUniform3fv"));
        volumeUniformMatrix4fv=reinterpret_cast<StorylandVolumeUniformMatrix4fv>(getOpenGlProcAddress("glUniformMatrix4fv"));
    }
    if(!volumeGenRenderbuffers||!volumeBindRenderbuffer||!volumeRenderbufferStorage||
       !volumeFramebufferRenderbuffer||!volumeDeleteRenderbuffers||!volumeBindBuffer||
       !volumeUniform3fv||!volumeUniformMatrix4fv)return false;
    GLint sampleBuffers=0;glGetIntegerv(GL_SAMPLE_BUFFERS,&sampleBuffers);
    if(sampleBuffers>0)return false;
    if(!gStorylandVolumeShadowProgram) {
        std::string error;
        const GLuint vertex=compileStoriesShader(GL_VERTEX_SHADER,StorylandPortableShadowVertex,error);
        const GLuint fragment=compileStoriesShader(GL_FRAGMENT_SHADER,StorylandPortableShadowFragment,error);
        if(!vertex||!fragment) {if(vertex)pglDeleteShader(vertex);if(fragment)pglDeleteShader(fragment);return false;}
        gStorylandVolumeShadowProgram=pglCreateProgram();
        pglAttachShader(gStorylandVolumeShadowProgram,vertex);pglAttachShader(gStorylandVolumeShadowProgram,fragment);
        pglLinkProgram(gStorylandVolumeShadowProgram);pglDeleteShader(vertex);pglDeleteShader(fragment);
        GLint linked=0;pglGetProgramiv(gStorylandVolumeShadowProgram,GL_LINK_STATUS,&linked);
        if(!linked){pglDeleteProgram(gStorylandVolumeShadowProgram);gStorylandVolumeShadowProgram=0;return false;}
    }
    if(!gStorylandVolumeDepth)glGenTextures(1,&gStorylandVolumeDepth);
    if(!gStorylandVolumeDepth)return false;
    if(width!=gStorylandVolumeWidth||height!=gStorylandVolumeHeight) {
        GLint active=0,bound=0,unpack=0;glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
        pglActiveTexture(GL_TEXTURE0);glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);
        glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&unpack);volumeBindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        glBindTexture(GL_TEXTURE_2D,gStorylandVolumeDepth);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,width,height,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
        GLint allocatedWidth=0,allocatedHeight=0;
        glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&allocatedWidth);
        glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&allocatedHeight);
        volumeBindBuffer(GL_PIXEL_UNPACK_BUFFER,GLuint(unpack));glBindTexture(GL_TEXTURE_2D,GLuint(bound));
        pglActiveTexture(GLenum(active));
        if(allocatedWidth!=width||allocatedHeight!=height)return false;
        gStorylandVolumeWidth=width;gStorylandVolumeHeight=height;
    }
    return true;
}

static void drawStorylandVehicleVolumes(const std::vector<const StorylandArchiveBrowser*>& browsers,
    const StorylandWorldDetailPlan& details,const std::vector<uint8_t>& selected,const StorylandNativePoint& eye,
    const StorylandC2dWorldLightState& frameLightState) {
    const bool allowed=gStorylandVehicleVolumeBudget.update(std::chrono::steady_clock::now());
    if(!allowed||!gAeroEnabled||gAeroQuality<3||storylandDx::active()||!gPlayTestActive||!gNativeVehiclesEnabled||
       !gPlayerCameraEnabled||gPlayTestUnderwaterFrame.immersion>.535f)return;
    size_t nearest=SIZE_MAX;float nearestSquared=35.0f*35.0f;
    const size_t count=std::min(gNativeVehicles.size(),gPlayTestRuntime.vehicles.size());
    for(size_t index=0;index<count;++index) {
        const auto& vehicle=gPlayTestRuntime.vehicles[index];const auto& actor=gNativeVehicles[index];
        if(storylandCheatHideVehicle(gPlayTestRuntime,vehicle,index))continue;
        if(actor.water||!vehicle.visible||!vehicle.clumpVisible||!vehicle.renderAlpha||vehicle.health<=0||vehicle.charred||
           vehicle.nativeDefinition.domain!=StorylandVehicleDomain::Road||!vehicle.nativeDefinition.hasNativeDummies)continue;
        if(gPlayTestMissionEnvironment.carDensityMultiplier<=0&&vehicle.scriptHandle<0&&vehicle.generator<0&&
           vehicle.savedGarage<0&&!vehicle.coopControlled&&int(index)!=gPlayTestRuntime.occupiedVehicle)continue;
        const bool headlights=vehicle.headlightsOn&&(vehicle.engineOn||
            (vehicle.alarmMilliseconds!=0&&vehicle.alarmMilliseconds!=UINT16_MAX));
        const bool frontIntact=!vehicle.lightDamage[0]||(!vehicle.nativeDefinition.twoWheels()&&!vehicle.lightDamage[1]);
        const bool rearIntact=!vehicle.lightDamage[2]||(!vehicle.nativeDefinition.twoWheels()&&!vehicle.lightDamage[3]);
        if(!(headlights&&frontIntact)&&!((headlights||vehicle.braking||storylandVehicleReversing(vehicle))&&rearIntact))continue;
        const float dx=actor.position.x-eye.x,dy=actor.position.y-eye.y,dz=actor.position.z-eye.z;
        const float distance=dx*dx+dy*dy+dz*dz;
        if(distance<nearestSquared){nearest=index;nearestSquared=distance;}
    }
    if(nearest==SIZE_MAX)return;
    const auto& vehicle=gPlayTestRuntime.vehicles[nearest];const auto& actor=gNativeVehicles[nearest];
    const auto& definition=vehicle.nativeDefinition;
    const auto frame=storylandVehicleRenderFrame(definition,{actor.position.x,actor.position.y,actor.position.z},
        actor.yaw,definition.previewMinimumZ,vehicle.suspension,vehicle.bodyRoll-vehicle.roadRoll,
        vehicle.bodyPitch+vehicle.roadPitch,false,vehicle.craneCarried?&vehicle.craneFrame:nullptr,vehicle.bikeVisualLean);
    const auto nativeFrame=storylandVehicleMatrixProduct(frame,definition.previewRoot);
    const float length=std::hypot(nativeFrame[4],nativeFrame[5],nativeFrame[6]);
    if(!std::isfinite(length)||length<=.0001f)return;
    std::array<StorylandAeroVehicleVolumeLamp,StorylandAeroVehicleVolumeGl::MaxLamps> lamps{};
    unsigned lampCount=0;
    for(unsigned rear=0;rear<2;++rear) {
        const bool headlights=vehicle.headlightsOn&&(vehicle.engineOn||
            (vehicle.alarmMilliseconds!=0&&vehicle.alarmMilliseconds!=UINT16_MAX));
        if(!(rear?(headlights||vehicle.braking||storylandVehicleReversing(vehicle)):headlights))continue;
        const auto& dummy=definition.dummyPositions[rear?1:0];
        if(!std::all_of(dummy.begin(),dummy.end(),[](float v){return std::isfinite(v);})||
           std::all_of(dummy.begin(),dummy.end(),[](float v){return v==0.0f;}))continue;
        const bool motorcycle=definition.twoWheels();
        for(unsigned side=0;side<(motorcycle?1u:2u);++side) {
            if(vehicle.lightDamage[side+rear*2])continue;
            auto local=dummy;if(!motorcycle)local[0]=side?dummy[0]:-dummy[0];
            const auto position=storylandVehicleTransformPoint(nativeFrame,local);
            auto& lamp=lamps[lampCount++];
            for(unsigned axis=0;axis<3;++axis) {
                lamp.direction[axis]=nativeFrame[4+axis]/length*(rear?-1.0f:1.0f);
                lamp.position[axis]=position[axis]+lamp.direction[axis]*.12f;
            }
            const bool reversing=rear&&storylandVehicleReversing(vehicle)&&!motorcycle;
            lamp.color=rear&&!reversing?std::array<float,3>{1.0f,.025f,.008f}:
                std::array<float,3>{1.0f,.92f,.78f};
            lamp.range=rear?6.0f:20.0f;lamp.halfAngleTan=rear?.9f:.42f;
            lamp.intensity=rear?(vehicle.braking?2.0f:1.0f):3.0f;
        }
    }
    if(!lampCount)return;
    GLint viewport[4]{};glGetIntegerv(GL_VIEWPORT,viewport);
    if(!prepareStorylandVehicleVolumeResources(viewport[2],viewport[3]))return;
    GLfloat projection[16]{},view[16]{};glGetFloatv(GL_PROJECTION_MATRIX,projection);glGetFloatv(GL_MODELVIEW_MATRIX,view);
    stopStoriesShaderProgram();
    gStorylandVehicleVolumes.draw(lamps,lampCount,gStorylandVolumeDepth,viewport[2],viewport[3],projection,view,
        wglGetCurrentContext(),[&](const double*,const double*) {
            pglUseProgram(gStorylandVolumeShadowProgram);
            pglUniform1i(pglGetUniformLocation(gStorylandVolumeShadowProgram,"tex0"),0);
            const GLint textureFlag=pglGetUniformLocation(gStorylandVolumeShadowProgram,"uUseTexture");
            pglActiveTexture(GL_TEXTURE0);pglClientActiveTexture(GL_TEXTURE0);
            drawAeroWorldCasters(browsers,&details,&selected,textureFlag,&frameLightState);
        });
}

static void drawStorylandLocalVolumes() {
    if(!gAeroEnabled||gAeroQuality<3||gMafia2Enabled||gIvShaderEnabled||storylandDx::active()||
       !gPlayTestActive||!gPlayerCameraEnabled||gPlayTestUnderwaterFrame.immersion>.535f||
       !gStorylandFroxelSources.count)return;
    GLint viewport[4]{};glGetIntegerv(GL_VIEWPORT,viewport);
    if(!prepareStorylandVehicleVolumeResources(viewport[2],viewport[3]))return;
    GLfloat projection[16]{},view[16]{};glGetFloatv(GL_PROJECTION_MATRIX,projection);glGetFloatv(GL_MODELVIEW_MATRIX,view);
    stopStoriesShaderProgram();
    gStorylandLocalVolumes.draw(gStorylandFroxelSources.lights,gStorylandFroxelSources.count,
        gStorylandVolumeDepth,viewport[2],viewport[3],projection,view,wglGetCurrentContext());
}

static void drawStorylandClusteredLights() {
    if(!gAeroEnabled||gAeroQuality!=4||gMafia2Enabled||storylandDx::active()||
        !gPlayTestActive||gStorylandClusterSources.empty())return;
    GLint viewport[4]{};glGetIntegerv(GL_VIEWPORT,viewport);
    if(!prepareStorylandVehicleVolumeResources(viewport[2],viewport[3]))return;
    GLfloat projection[16]{},view[16]{};
    glGetFloatv(GL_PROJECTION_MATRIX,projection);glGetFloatv(GL_MODELVIEW_MATRIX,view);
    gStorylandClusteredLights.draw(gStorylandClusterSources,view,projection,wglGetCurrentContext());
}
