#pragma once

#include <array>
#include <cctype>
#include <string>
#include <vector>

struct StorylandBoatWaterQuad {
    std::array<std::array<float,3>,4> vertices{};
};

struct StorylandBoatWaterMask {
    std::array<float,16> frame{};
    StorylandBoatWaterQuad quad{};
};

// Water-out quads from reLCS CBoat::RenderWaterOutPolys.
inline std::vector<StorylandBoatWaterQuad> storylandBoatWaterQuads(std::string name) {
    for(char& character:name)
        character=char(std::tolower(static_cast<unsigned char>(character)));
    const auto quad=[](float frontWidth,float frontY,float frontZ,
                       float rearWidth,float rearY,float rearZ) {
        return StorylandBoatWaterQuad{{{{-frontWidth,frontY,frontZ},
            {frontWidth,frontY,frontZ},{-rearWidth,rearY,rearZ},
            {rearWidth,rearY,rearZ}}}};
    };
    if(name=="rio") return {quad(1.3f,-1.016f,.51f,1.3f,-2.832f,.51f)};
    if(name=="squalo") return {quad(1.222f,2.004f,1.409f,1.24f,-1.367f,.846f)};
    if(name=="speeder") return {quad(1.15f,3.61f,1.03f,1.15f,.06f,1.03f)};
    if(name=="reefer") return {quad(1.9f,2.83f,1.0f,1.66f,-4.48f,.83f)};
    if(name=="predator") return {quad(1.45f,1.9f,.96f,1.45f,-3.75f,.96f)};
    if(name=="tropic") return {quad(1.886f,-2.347f,.787f,1.886f,-4.67f,.842f)};
    if(name=="coastg") return {quad(.663f,3.565f,.382f,1.087f,.83f,.381f),
        quad(1.087f,.831f,.381f,1.097f,-2.977f,.381f)};
    if(name=="dinghy") return {quad(.797f,1.641f,.573f,.865f,-1.444f,.509f)};
    if(name=="marquis") return {quad(1.246f,-1.373f,.787f,1.023f,-5.322f,.787f)};
    return {};
}

// VCS PS2 SLUS_215.90 CBoat::Render water-out geometry, 0x19ED80–0x19F6FC.
// PSP remains separate until its own executable verifies these coordinates.
inline std::vector<StorylandBoatWaterQuad> storylandVcsPs2BoatWaterQuads(int modelId) {
    const auto quad=[](float firstWidth,float firstY,float firstZ,
                       float secondWidth,float secondY,float secondZ) {
        return StorylandBoatWaterQuad{{{{-firstWidth,firstY,firstZ},
            {firstWidth,firstY,firstZ},{-secondWidth,secondY,secondZ},
            {secondWidth,secondY,secondZ}}}};
    };
    switch(modelId) {
    case 185:return {quad(1.222f,3.7f,1.0f,1.2f,-1.3f,1.0f)}; // speeder2
    case 214:return {quad(1.66f,-4.48f,.83f,1.9f,2.83f,1.0f)}; // reefer
    case 215:return {quad(1.0f,3.5f,1.0f,1.24f,-1.367f,1.0f)}; // speeder
    case 219:return {quad(1.45f,1.9f,.96f,1.45f,-3.75f,.96f)}; // predator
    case 225:return {quad(1.4f,-5.7f,.6f,1.7f,1.0f,.6f)}; // yola
    case 247:return {quad(.8f,1.5f,.8f,1.0f,-1.367f,.65f)}; // dinghy
    case 248:return {quad(1.246f,-1.373f,.787f,1.023f,-5.322f,.787f)}; // marquis
    case 249:return {quad(1.3f,-1.016f,.51f,1.3f,-2.832f,.51f)}; // rio
    case 250:return {quad(1.886f,-2.347f,-.3f,1.886f,-4.67f,-.2f)}; // tropic
    case 257:return {quad(1.2f,1.0f,1.6f,1.24f,-2.5f,1.2f)}; // squalo
    case 258:return {quad(1.8f,2.5f,.9f,1.8f,-2.0f,.9f)}; // jetmax
    case 264:return {quad(1.4f,0.0f,.7f,1.5f,-3.8f,.4f)}; // scarab
    case 277:return {quad(1.22f,-3.0f,1.0f,1.24f,2.0f,.846f),
        quad(1.087f,.831f,.381f,1.097f,-2.977f,.381f)}; // coastg
    case -997:return {quad(.797f,1.641f,.573f,.865f,-1.444f,.509f)};
    default:return {};
    }
}

// The caller must end the stencil pass before restoring its transparent state.
inline bool storylandBeginBoatWaterStencil(const std::vector<StorylandBoatWaterMask>& masks) {
    if(masks.empty())return false;
    GLint bits=0;
    glGetIntegerv(GL_STENCIL_BITS,&bits);
    if(bits<=0)return false;
    const GLuint bit=GLuint(1u)<<unsigned(bits>8?7:bits-1);
    glPushAttrib(GL_ENABLE_BIT|GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_STENCIL_TEST);
    glStencilMask(bit);
    glStencilFunc(GL_ALWAYS,0,bit);
    glStencilOp(GL_KEEP,GL_KEEP,GL_REPLACE);
    glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
    glDepthMask(GL_FALSE);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    // Clear only our reserved stencil bit. A draw, rather than glClear, also
    // honors the write mask on Direct3D 9 and preserves the remaining bits.
    glDisable(GL_DEPTH_TEST);
    GLint matrixMode=GL_MODELVIEW;
    glGetIntegerv(GL_MATRIX_MODE,&matrixMode);
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();
    glBegin(GL_TRIANGLE_STRIP);
    glVertex3f(-1,-1,0);glVertex3f(1,-1,0);
    glVertex3f(-1,1,0);glVertex3f(1,1,0);
    glEnd();
    glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
    glStencilFunc(GL_ALWAYS,GLint(bit),bit);
    for(const auto& mask:masks) {
        glPushMatrix();
        glMultMatrixf(mask.frame.data());
        glBegin(GL_TRIANGLE_STRIP);
        for(const auto index:{0,1,2,3}) {
            const auto& point=mask.quad.vertices[size_t(index)];
            glVertex3f(point[0],point[1],point[2]);
        }
        glEnd();
        glPopMatrix();
    }
    glMatrixMode(GLenum(matrixMode));
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    glStencilMask(0);
    glStencilFunc(GL_EQUAL,0,bit);
    glStencilOp(GL_KEEP,GL_KEEP,GL_KEEP);
    return true;
}

inline void storylandEndBoatWaterStencil(bool active) {
    if(active)glPopAttrib();
}
