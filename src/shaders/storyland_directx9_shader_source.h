#pragma once

#include "src/shaders/storyland_shaders.h"
#include "src/re/reVCS/shaders/PSPDX.h"
#include "src/re/reLCS2/shaders/PspDirectX.h"
#include "src/shaders/storyland_ps2_dx.h"

#include <string>

inline void storylandReplaceShaderText(std::string& text, const std::string& from,
    const std::string& to) {
    size_t position = 0;
    while ((position = text.find(from, position)) != std::string::npos) {
        text.replace(position, from.size(), to);
        position += to.size();
    }
}

// This is the same shader-model-3 source used by Storyland's D3D9 renderer.
// Console profiles follow the OpenGL program table (LCS PS2, LCS PSP, VCS PS2, VCS PSP).
inline bool storylandDirectX9ShaderSource(bool vcs, StorylandShaderKind kind,
    int consoleProfile, std::string& source) {
    if (consoleProfile == 1) {
        source = storylandLcsPspShaderSource(kind);
        return true;
    }
    if (consoleProfile == 3) {
        source = storylandVcsPspShaderSource(kind);
        return true;
    }
    if (consoleProfile == 0 || consoleProfile == 2) {
        source = storylandPs2ShaderSource(consoleProfile == 2, kind);
        return true;
    }
    const char* original = storylandStoriesHlslSource(vcs, kind);
    if (!original) return false;
    source = original;
    const auto start = source.find("cbuffer StoriesFrame");
    const auto end = source.find("struct VertexInput");
    if (start == std::string::npos || end == std::string::npos || end <= start)
        return false;
    source.replace(start, end - start, R"HLSL(
row_major float4x4 modelView : register(c0);
row_major float4x4 modelViewProjection : register(c4);
float4 ambientColor : register(c8);
float4 directionalColor : register(c9);
float4 fogColor : register(c10);
float4 frameParameters : register(c11);
float4 surfaceParameters : register(c12);
float4 sunDirection : register(c13);
float4 dualParameters : register(c14);
float4 environmentParameters : register(c15);
float4 environmentViewRight : register(c16);
float4 environmentViewUp : register(c17);
float4 environmentViewBack : register(c18);
float4 christmasParameters : register(c34);
#define fogStart frameParameters.x
#define farClip frameParameters.y
#define useTexture frameParameters.z
#define renderMode frameParameters.w
#define prelightMode surfaceParameters.x
#define prelightScale surfaceParameters.y
#define alphaReference surfaceParameters.z
#define alphaTest surfaceParameters.w
sampler2D diffuseSampler : register(s0);
sampler2D environmentSampler : register(s1);
        )HLSL");
    storylandReplaceShaderText(source, "SV_POSITION", "POSITION");
    storylandReplaceShaderText(source, "SV_TARGET", "COLOR0");
    storylandReplaceShaderText(source, "diffuseTexture.Sample(diffuseSampler, input.uv)",
        "tex2D(diffuseSampler, input.uv)");
    storylandReplaceShaderText(source, "environmentTexture.Sample(environmentSampler, secondaryUv)",
        "tex2D(environmentSampler, secondaryUv)");
    storylandReplaceShaderText(source, "return float4(saturate(lit), alpha);", R"HLSL(if (christmasParameters.z > 0.0 && prelightMode == 0 &&
            (renderMode == 0 || renderMode == 2)) {
        float3 finalColor = saturate(lit);
        float luminance = dot(finalColor, float3(0.2126, 0.7152, 0.0722));
        lit = lerp(finalColor, float3(luminance, luminance, luminance),
            saturate(christmasParameters.z));
    }
    return float4(saturate(lit), alpha);)HLSL");
    return true;
}
