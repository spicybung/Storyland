#pragma once

// Buffered Im2D 0x2fb690 halves nominal RGBA before GS interpolation.
inline constexpr const char* StorylandVcsPs2CloudVertexShader=R"GLSL(#version 120
varying vec4 vCloudGsColor;
varying vec2 vCloudUv;
void main() {
    gl_Position=ftransform();
    vec4 bytes=floor(clamp(gl_Color,0.0,1.0)*255.0+0.5);
    vCloudGsColor=floor(bytes*0.5);
    vCloudUv=(gl_TextureMatrix[0]*gl_MultiTexCoord0).xy;
}
)GLSL";

inline constexpr const char* StorylandVcsPs2CloudFragmentShader=R"GLSL(#version 120
uniform sampler2D tex0;
varying vec4 vCloudGsColor;
varying vec2 vCloudUv;
void main() {
    vec4 texel=floor(texture2D(tex0,vCloudUv)*255.0+0.5);
    vec4 primary=floor(clamp(vCloudGsColor,0.0,127.0)+0.0001);
    vec4 color=clamp(floor(texel*primary/128.0),0.0,255.0);
    gl_FragColor=vec4(color.rgb/255.0,clamp(color.a/128.0,0.0,1.0));
}
)GLSL";

inline constexpr const char* StorylandVcsPs2CloudHlsl=R"HLSL(
row_major float4x4 modelViewProjection : register(c4);
sampler2D diffuseSampler : register(s0);

struct CloudVertexInput {
    float3 position : POSITION;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
};

struct CloudVertexOutput {
    float4 position : POSITION;
    float4 color : TEXCOORD0;
    float2 uv : TEXCOORD1;
};

CloudVertexOutput VSMain(CloudVertexInput input) {
    CloudVertexOutput output;
    output.position=mul(float4(input.position,1.0),modelViewProjection);
    float4 bytes=floor(saturate(input.color)*255.0+0.5);
    output.color=floor(bytes*0.5);
    output.uv=input.uv;
    return output;
}

float4 PSMain(CloudVertexOutput input) : COLOR0 {
    float4 texel=floor(tex2D(diffuseSampler,input.uv)*255.0+0.5);
    float4 primary=floor(clamp(input.color,0.0,127.0)+0.0001);
    float4 color=clamp(floor(texel*primary/128.0),0.0,255.0);
    return float4(color.rgb/255.0,saturate(color.a/128.0));
}
)HLSL";
