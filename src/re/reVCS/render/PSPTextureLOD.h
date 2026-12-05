#pragma once

#include "src/re/reVCS/render/PSPLighting.h"

#include <algorithm>
#include <cmath>

inline std::array<float,2> storylandPspTextureRasterScale(int viewportWidth,int viewportHeight) {
    // Gameplay initializes a 512x320 target at 0x1DD838 / 0x5CC34.
    // 0x20442C restores its GE viewport after the 480x272 display blit.
    return {viewportWidth>0?float(viewportWidth)/512.0f:1.0f,
            viewportHeight>0?float(viewportHeight)/320.0f:1.0f};
}

inline float storylandPspTextureCameraFactor(float projectionX) {
    const float viewWindow=1.0f/std::max(std::abs(projectionX),0.000001f);
    const float viewportScale=viewWindow/512.0f;
    return viewportScale*0.6f;
}

inline float storylandPspModelTextureLodSlope(float authoredSlope,float textureWidth,
    float cameraFactor) {
    const float scaledByWidth=authoredSlope*textureWidth;
    return storylandPspFloat24(scaledByWidth*cameraFactor);
}

inline float storylandPspWorldTextureLodSlope(float authoredSlope) {
    return storylandPspFloat24(authoredSlope*0.0008f);
}
