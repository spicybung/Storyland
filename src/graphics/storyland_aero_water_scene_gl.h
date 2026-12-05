#pragma once

#include <array>
#include <cstdint>

#ifndef GL_SAMPLES
#define GL_SAMPLES 0x80A9
#endif
#ifndef GL_DEPTH_COMPONENT16
#define GL_DEPTH_COMPONENT16 0x81A5
#endif
#ifndef GL_DEPTH_COMPONENT24
#define GL_DEPTH_COMPONENT24 0x81A6
#endif
#ifndef GL_TEXTURE_COMPARE_MODE
#define GL_TEXTURE_COMPARE_MODE 0x884C
#endif

class StorylandAeroWaterSceneGl {
public:
    GLuint colorTexture() const { return textures[0]; }
    GLuint depthTexture() const { return textures[1]; }
    const std::array<GLint, 4>& viewport() const { return capturedViewport; }

    template<class SelectTexture>
    bool capture(const void* context, const SelectTexture& selectTexture) {
        if (!context) return false;
        if (context != currentContext) {
            currentContext = context;
            textures = {};
            width = height = depthFormat = 0;
        }
        std::array<GLint, 4> currentViewport{};
        GLint depthBits = 0, samples = 0, maximumSize = 0;
        glGetIntegerv(GL_VIEWPORT, currentViewport.data());
        glGetIntegerv(GL_DEPTH_BITS, &depthBits);
        glGetIntegerv(GL_SAMPLES, &samples);
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maximumSize);
        const int w = currentViewport[2], h = currentViewport[3];
        if (w <= 0 || h <= 0 || depthBits < 16 || samples != 0 ||
            w > maximumSize || h > maximumSize ||
            std::uint64_t(w) * std::uint64_t(h) > 16777216u) return false;

        GLint oldActive = 0, oldTexture = 0;
        glGetIntegerv(GL_ACTIVE_TEXTURE, &oldActive);
        selectTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &oldTexture);
        if (!textures[0] || !textures[1]) {
            glDeleteTextures(GLsizei(textures.size()), textures.data());
            glGenTextures(GLsizei(textures.size()), textures.data());
        }
        const GLint newDepthFormat = depthBits >= 24 ? GL_DEPTH_COMPONENT24 : GL_DEPTH_COMPONENT16;
        bool success = textures[0] != 0 && textures[1] != 0;
        for (unsigned index = 0; index < textures.size() && success; ++index) {
            glBindTexture(GL_TEXTURE_2D, textures[index]);
            if (width != w || height != h || depthFormat != newDepthFormat) {
                const GLint filter = index == 0 ? GL_LINEAR : GL_NEAREST;
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                if (index == 1) glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);
                glCopyTexImage2D(GL_TEXTURE_2D, 0, index == 0 ? GL_RGBA8 : newDepthFormat,
                    currentViewport[0], currentViewport[1], w, h, 0);
            } else {
                glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0,
                    currentViewport[0], currentViewport[1], w, h);
            }
            GLint allocatedWidth = 0, allocatedHeight = 0;
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &allocatedWidth);
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &allocatedHeight);
            success = allocatedWidth == w && allocatedHeight == h;
        }
        success = glGetError() == GL_NO_ERROR && success;
        glBindTexture(GL_TEXTURE_2D, GLuint(oldTexture));
        selectTexture(GLenum(oldActive));
        if (!success) {
            width = height = depthFormat = 0;
            return false;
        }
        width = w;
        height = h;
        depthFormat = newDepthFormat;
        capturedViewport = currentViewport;
        return true;
    }

    void release(const void* context) {
        if (context && context == currentContext)
            glDeleteTextures(GLsizei(textures.size()), textures.data());
        currentContext = nullptr;
        textures = {};
        capturedViewport = {};
        width = height = depthFormat = 0;
    }

private:
    const void* currentContext = nullptr;
    std::array<GLuint, 2> textures{};
    std::array<GLint, 4> capturedViewport{};
    int width = 0, height = 0, depthFormat = 0;
};
