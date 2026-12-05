#pragma once

#include "src/graphics/storyland_aero_clustered_lights.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>

#ifndef GL_DEPTH_COMPONENT24
#define GL_DEPTH_COMPONENT24 0x81A6
#endif
#ifndef GL_CURRENT_PROGRAM
#define GL_CURRENT_PROGRAM 0x8B8D
#endif
#ifndef GL_ACTIVE_TEXTURE
#define GL_ACTIVE_TEXTURE 0x84E0
#endif
#ifndef GL_SAMPLE_BUFFERS
#define GL_SAMPLE_BUFFERS 0x80A8
#endif
#ifndef GL_READ_FRAMEBUFFER
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_READ_FRAMEBUFFER_BINDING 0x8CAA
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#endif

inline constexpr const char* StorylandAeroClusterVertex=R"GLSL(#version 120
void main(){gl_Position=gl_Vertex;}
)GLSL";

inline constexpr const char* StorylandAeroClusterFragment=R"GLSL(#version 120
uniform sampler2D sceneColor,sceneDepth;
uniform mat4 inverseProjection;
uniform vec3 viewportOrigin,viewportSize,depthBounds;
uniform int lightCount;
uniform vec3 lightPosition[8],lightColor[8],lightRadius[8],lightDirection[8];
vec3 eyePosition(vec2 uv,float depth) {
 vec4 point=inverseProjection*vec4(uv*2.0-1.0,depth*2.0-1.0,1.0);
 return point.xyz/max(abs(point.w),.000001)*sign(point.w);
}
void main() {
 vec2 uv=(gl_FragCoord.xy-viewportOrigin.xy)/viewportSize.xy;
 float depth=texture2D(sceneDepth,uv).r;
 if(depth<=0.0||depth>=.999999)discard;
 vec3 position=eyePosition(uv,depth);
 float distanceFromEye=-position.z;
 if(distanceFromEye<depthBounds.x||distanceFromEye>=depthBounds.y)discard;
 vec3 normal=cross(dFdx(position),dFdy(position));
 float normalSquared=dot(normal,normal);
 if(normalSquared<.0000000001)discard;
 normal*=inversesqrt(normalSquared);
 if(dot(normal,-position)<0.0)normal=-normal;
 vec3 reflectance=max(texture2D(sceneColor,uv).rgb,vec3(.035));
 vec3 lightSum=vec3(0.0);
 for(int index=0;index<8;++index) {
  if(index>=lightCount)break;
  vec3 offset=lightPosition[index]-position;
  float radius=lightRadius[index].x;
  float squared=dot(offset,offset);
  if(radius<=.0001||squared>=radius*radius)continue;
  float distance=sqrt(max(squared,.0000001));
  float attenuation=max(1.0-distance/radius,0.0);
  if(lightRadius[index].y>.5)
   attenuation*=clamp(2.0*dot(-offset/distance,lightDirection[index])-1.0,0.0,1.0);
  float diffuse=max(dot(normal,offset/distance),0.0);
  lightSum+=max(lightColor[index],vec3(0.0))*attenuation*attenuation*diffuse;
 }
 gl_FragColor=vec4(reflectance*lightSum*.5,0.0);
}
)GLSL";

inline bool storylandAeroClusterInverse(const float* input,float* output) {
    double matrix[4][8]{};
    for(int row=0;row<4;++row)for(int column=0;column<4;++column) {
        matrix[row][column]=input[column*4+row];
        matrix[row][column+4]=row==column?1.0:0.0;
    }
    for(int column=0;column<4;++column) {
        int pivot=column;
        for(int row=column+1;row<4;++row)
            if(std::abs(matrix[row][column])>std::abs(matrix[pivot][column]))pivot=row;
        if(std::abs(matrix[pivot][column])<1.0e-15)return false;
        for(int index=0;index<8;++index)std::swap(matrix[pivot][index],matrix[column][index]);
        const double divisor=matrix[column][column];
        for(double& value:matrix[column])value/=divisor;
        for(int row=0;row<4;++row)if(row!=column) {
            const double factor=matrix[row][column];
            for(int index=0;index<8;++index)matrix[row][index]-=factor*matrix[column][index];
        }
    }
    for(int row=0;row<4;++row)for(int column=0;column<4;++column)
        output[column*4+row]=float(matrix[row][column+4]);
    return true;
}

class StorylandAeroClusteredGl {
public:
    bool draw(const std::vector<StorylandAeroClusterLight>& sources,const float* view,
        const float* projection,const void* context) {
        if(!context||sources.empty()||!view||!projection)return false;
        GLint viewport[4]{},depthBits=0,sampleBuffers=0;
        glGetIntegerv(GL_VIEWPORT,viewport);
        glGetIntegerv(GL_DEPTH_BITS,&depthBits);
        glGetIntegerv(GL_SAMPLE_BUFFERS,&sampleBuffers);
        if(viewport[2]<=0||viewport[3]<=0||depthBits<16||sampleBuffers>0||
            std::uint64_t(viewport[2])*std::uint64_t(viewport[3])>4194304u)return false;
        const auto grid=storylandBuildAeroClusterGrid(sources,view,projection,viewport[2],viewport[3]);
        if(grid.eyeLights.empty())return false;
        float inverse[16]{};
        if(!storylandAeroClusterInverse(projection,inverse))return false;
        if(context!=owner) {
            owner=context;program=colorTexture=depthTexture=0;width=height=0;
        }
        if(!program)program=compileProgram();
        if(!program)return false;
        GLint oldProgram=0,oldActive=0,oldTextures[2]{},oldScissor[4]{};
        GLint oldReadFramebuffer=0,oldDrawFramebuffer=0;
        glGetIntegerv(GL_CURRENT_PROGRAM,&oldProgram);glGetIntegerv(GL_ACTIVE_TEXTURE,&oldActive);
        const char* version=reinterpret_cast<const char*>(glGetString(GL_VERSION));
        int major=0,minor=0;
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
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&oldDrawFramebuffer);
        }
        const bool hadScissor=glIsEnabled(GL_SCISSOR_TEST)==GL_TRUE;
        if(hadScissor)glGetIntegerv(GL_SCISSOR_BOX,oldScissor);
        for(int unit=0;unit<2;++unit) {
            glActiveTexture(GL_TEXTURE0+unit);
            glGetIntegerv(GL_TEXTURE_BINDING_2D,&oldTextures[unit]);
        }
        glPushAttrib(GL_ALL_ATTRIB_BITS);
        const bool restoreReadFramebuffer=splitFramebuffer&&oldReadFramebuffer!=oldDrawFramebuffer;
        if(restoreReadFramebuffer)glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(oldDrawFramebuffer));
        GLint oldReadBuffer=GL_NONE,drawBuffer=GL_NONE;
        glGetIntegerv(GL_READ_BUFFER,&oldReadBuffer);
        glGetIntegerv(GL_DRAW_BUFFER,&drawBuffer);
        const bool restoreReadBuffer=drawBuffer!=GL_NONE&&oldReadBuffer!=drawBuffer;
        if(restoreReadBuffer)glReadBuffer(GLenum(drawBuffer));
        if(!colorTexture)glGenTextures(1,&colorTexture);
        if(!depthTexture)glGenTextures(1,&depthTexture);
        bool ready=colorTexture&&depthTexture&&drawBuffer!=GL_NONE;
        for(int index=0;index<2&&ready;++index) {
            glActiveTexture(GL_TEXTURE0+index);
            glBindTexture(GL_TEXTURE_2D,index==0?colorTexture:depthTexture);
            if(width!=viewport[2]||height!=viewport[3]) {
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
                glCopyTexImage2D(GL_TEXTURE_2D,0,index==0?GL_RGBA8:GL_DEPTH_COMPONENT24,
                    viewport[0],viewport[1],viewport[2],viewport[3],0);
            } else glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,viewport[0],viewport[1],viewport[2],viewport[3]);
            GLint allocatedWidth=0,allocatedHeight=0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&allocatedWidth);
            glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&allocatedHeight);
            ready=allocatedWidth==viewport[2]&&allocatedHeight==viewport[3];
        }
        if(restoreReadBuffer)glReadBuffer(GLenum(oldReadBuffer));
        if(restoreReadFramebuffer)glBindFramebuffer(GL_READ_FRAMEBUFFER,GLuint(oldReadFramebuffer));
        if(ready) {
            width=viewport[2];height=viewport[3];
            glUseProgram(program);
            glUniform1i(glGetUniformLocation(program,"sceneColor"),0);
            glUniform1i(glGetUniformLocation(program,"sceneDepth"),1);
            glUniformMatrix4fv(glGetUniformLocation(program,"inverseProjection"),1,GL_FALSE,inverse);
            const float origin[3]{float(viewport[0]),float(viewport[1]),0.0f};
            const float size[3]{float(width),float(height),0.0f};
            glUniform3fv(glGetUniformLocation(program,"viewportOrigin"),1,origin);
            glUniform3fv(glGetUniformLocation(program,"viewportSize"),1,size);
            glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_ALPHA_TEST);glDisable(GL_CULL_FACE);
            glDisable(GL_STENCIL_TEST);glEnable(GL_SCISSOR_TEST);glEnable(GL_BLEND);
            glBlendFunc(GL_ONE,GL_ONE);glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_FALSE);
            const GLint countLocation=glGetUniformLocation(program,"lightCount");
            const GLint positionLocation=glGetUniformLocation(program,"lightPosition[0]");
            const GLint colorLocation=glGetUniformLocation(program,"lightColor[0]");
            const GLint radiusLocation=glGetUniformLocation(program,"lightRadius[0]");
            const GLint directionLocation=glGetUniformLocation(program,"lightDirection[0]");
            const GLint boundsLocation=glGetUniformLocation(program,"depthBounds");
            for(int slice=0;slice<StorylandAeroClusterGrid::DepthSlices;++slice) {
                const float bounds[3]{StorylandAeroClusterGrid::DepthEdges[slice]*grid.viewScale,
                    StorylandAeroClusterGrid::DepthEdges[slice+1]*grid.viewScale,0.0f};
                glUniform3fv(boundsLocation,1,bounds);
                for(int row=0;row<grid.rows;++row)for(int column=0;column<grid.columns;++column) {
                    const auto& cell=grid.cells[grid.cellIndex(column,row,slice)];
                    if(cell.lights.empty())continue;
                    int lastColumn=column;
                    while(lastColumn+1<grid.columns&&
                        grid.cells[grid.cellIndex(lastColumn+1,row,slice)].lights==cell.lights)++lastColumn;
                    const int x=column*StorylandAeroClusterGrid::TileSize,y=row*StorylandAeroClusterGrid::TileSize;
                    int scissorLeft=viewport[0]+x,scissorBottom=viewport[1]+y;
                    int scissorRight=viewport[0]+std::min((lastColumn+1)*StorylandAeroClusterGrid::TileSize,width);
                    int scissorTop=scissorBottom+std::min(StorylandAeroClusterGrid::TileSize,height-y);
                    column=lastColumn;
                    if(hadScissor) {
                        scissorLeft=std::max(scissorLeft,oldScissor[0]);
                        scissorBottom=std::max(scissorBottom,oldScissor[1]);
                        scissorRight=std::min(scissorRight,oldScissor[0]+oldScissor[2]);
                        scissorTop=std::min(scissorTop,oldScissor[1]+oldScissor[3]);
                    }
                    if(scissorRight<=scissorLeft||scissorTop<=scissorBottom)continue;
                    glScissor(scissorLeft,scissorBottom,scissorRight-scissorLeft,scissorTop-scissorBottom);
                    for(std::size_t first=0;first<cell.lights.size();first+=8) {
                        const auto count=std::min<std::size_t>(8,cell.lights.size()-first);
                        std::array<float,24> positions{},colors{},radii{},directions{};
                        for(std::size_t index=0;index<count;++index) {
                            const auto& light=grid.eyeLights[cell.lights[first+index]];
                            for(int axis=0;axis<3;++axis) {
                                positions[index*3+axis]=light.position[axis];
                                colors[index*3+axis]=light.color[axis];
                                directions[index*3+axis]=light.direction[axis];
                            }
                            radii[index*3]=light.radius;
                            radii[index*3+1]=light.directional?1.0f:0.0f;
                        }
                        glUniform1i(countLocation,int(count));
                        glUniform3fv(positionLocation,GLsizei(count),positions.data());
                        glUniform3fv(colorLocation,GLsizei(count),colors.data());
                        glUniform3fv(radiusLocation,GLsizei(count),radii.data());
                        glUniform3fv(directionLocation,GLsizei(count),directions.data());
                        glBegin(GL_QUADS);
                        glVertex2f(-1.0f,-1.0f);glVertex2f(1.0f,-1.0f);
                        glVertex2f(1.0f,1.0f);glVertex2f(-1.0f,1.0f);
                        glEnd();
                    }
                }
            }
        } else width=height=0;
        glUseProgram(GLuint(oldProgram));glPopAttrib();
        for(int unit=0;unit<2;++unit) {
            glActiveTexture(GL_TEXTURE0+unit);glBindTexture(GL_TEXTURE_2D,GLuint(oldTextures[unit]));
        }
        glActiveTexture(GLenum(oldActive));
        return ready;
    }
    void release(const void* context) {
        if(context&&context==owner) {
            if(program)glDeleteProgram(program);
            if(colorTexture)glDeleteTextures(1,&colorTexture);
            if(depthTexture)glDeleteTextures(1,&depthTexture);
        }
        owner=nullptr;program=colorTexture=depthTexture=0;width=height=0;
    }
private:
    const void* owner=nullptr;
    GLuint program=0,colorTexture=0,depthTexture=0;
    int width=0,height=0;
    static GLuint compileProgram() {
        const auto shader=[](GLenum type,const char* source) {
            const GLuint object=glCreateShader(type);
            if(!object)return GLuint(0);
            glShaderSource(object,1,&source,nullptr);glCompileShader(object);
            GLint compiled=0;glGetShaderiv(object,GL_COMPILE_STATUS,&compiled);
            if(!compiled){glDeleteShader(object);return GLuint(0);}
            return object;
        };
        const GLuint vertex=shader(GL_VERTEX_SHADER,StorylandAeroClusterVertex);
        const GLuint fragment=shader(GL_FRAGMENT_SHADER,StorylandAeroClusterFragment);
        if(!vertex||!fragment) {
            if(vertex)glDeleteShader(vertex);
            if(fragment)glDeleteShader(fragment);
            return 0;
        }
        const GLuint result=glCreateProgram();
        glAttachShader(result,vertex);glAttachShader(result,fragment);glLinkProgram(result);
        glDeleteShader(vertex);glDeleteShader(fragment);
        GLint linked=0;glGetProgramiv(result,GL_LINK_STATUS,&linked);
        if(!linked){glDeleteProgram(result);return 0;}
        return result;
    }
};
