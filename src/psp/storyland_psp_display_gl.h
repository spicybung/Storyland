#pragma once

#include "storyland_psp_display.h"
#include <imgui.h>
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#if defined(__ANDROID__)
#include <GLES3/gl3.h>
#elif defined(_WIN32)
#include <windows.h>
#include <GL/gl.h>
#else
#include <GL/gl.h>
#endif

// OpenGL display of the PSP scanout. The owning window must call release()
// while its OpenGL context is still alive.
class StorylandPspDisplayGl {
public:
    bool update(const StorylandPspDisplay& display, const StorylandPspBus& bus,
                std::string& error) {
        std::vector<std::uint8_t> rgba;
        if (!display.scanout(bus,rgba,error)) return false;
        GLint previousTexture=0,previousAlignment=4,previousRowLength=0;
        GLint previousSkipRows=0,previousSkipPixels=0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D,&previousTexture);
        glGetIntegerv(GL_UNPACK_ALIGNMENT,&previousAlignment);
        glGetIntegerv(GL_UNPACK_ROW_LENGTH,&previousRowLength);
        glGetIntegerv(GL_UNPACK_SKIP_ROWS,&previousSkipRows);
        glGetIntegerv(GL_UNPACK_SKIP_PIXELS,&previousSkipPixels);
        if (!texture_) glGenTextures(1,&texture_);
        if (!texture_) {error="Could not create a PSP display texture.";return false;}
        glBindTexture(GL_TEXTURE_2D,texture_);
        glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS,0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        if (width_!=display.width() || height_!=display.height()) {
            width_=display.width();height_=display.height();
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,GLsizei(width_),GLsizei(height_),0,
                         GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
        } else {
            glTexSubImage2D(GL_TEXTURE_2D,0,0,0,GLsizei(width_),GLsizei(height_),
                            GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT,previousAlignment);
        glPixelStorei(GL_UNPACK_ROW_LENGTH,previousRowLength);
        glPixelStorei(GL_UNPACK_SKIP_ROWS,previousSkipRows);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS,previousSkipPixels);
        glBindTexture(GL_TEXTURE_2D,GLuint(previousTexture));
        error.clear();return true;
    }

    void drawImage(float availableWidth) const {
        if (!texture_ || !width_ || !height_ || availableWidth<=0) return;
        const float shownWidth=std::min(availableWidth,float(width_)*2.0f);
        const float shownHeight=shownWidth*float(height_)/float(width_);
        ImGui::Image((ImTextureID)(intptr_t)texture_,ImVec2(shownWidth,shownHeight));
    }

    void release() {
        if (texture_) glDeleteTextures(1,&texture_);
        texture_=0;width_=height_=0;
    }

private:
    GLuint texture_=0;
    std::uint32_t width_=0,height_=0;
};
