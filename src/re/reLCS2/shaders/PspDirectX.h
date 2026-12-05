#pragma once

#include "src/shaders/storyland_shaders.h"
#include <string>

inline std::string storylandLcsPspShaderSource(StorylandShaderKind kind) {
    std::string source;
    switch (kind) {
    case StorylandShaderKind::World: source = "#define LCS_WORLD 1\n"; break;
    case StorylandShaderKind::Vehicle: source = "#define LCS_VEHICLE 1\n"; break;
    case StorylandShaderKind::Pedestrian: source = "#define LCS_PEDESTRIAN 1\n"; break;
    case StorylandShaderKind::Vegetation: source = "#define LCS_VEGETATION 1\n"; break;
    case StorylandShaderKind::Generic: source = "#define LCS_GENERIC 1\n"; break;
    }
    source += R"HLSL(
row_major float4x4 modelView : register(c0);
row_major float4x4 modelViewProjection : register(c4);
float4 objectAmbient : register(c8);
float4 directional : register(c9);
float4 fogColor : register(c10);
float4 frame : register(c11);     // fog start, far clip, textured, render mode
float4 surface : register(c12);   // prelight inspection mode
float4 eyeLight : register(c13);  // direction, material reflection strength
float4 dual : register(c14);      // mode, strength, UV scale
float4 environment : register(c15);
float4 viewRight : register(c16);
float4 viewUp : register(c17);
float4 viewBack : register(c18);
float4 worldAmbient : register(c20);
float4 worldEmissive : register(c21);
float4 christmas : register(c34);
sampler2D diffuseSampler : register(s0);
sampler2D secondarySampler : register(s1);

struct VertexInput {
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
};
struct VertexOutput {
    float4 position : POSITION;
    float4 color : TEXCOORD0;
    float2 fogAndW : TEXCOORD1;
    float4 uvSets : TEXCOORD2;
    float2 environmentUv : TEXCOORD3;
#if LCS_VEHICLE
    float3 environmentDirection : TEXCOORD4;
#endif
#if !LCS_WORLD && !LCS_VEGETATION
    float3 lighting : TEXCOORD5;
    float3 specular : TEXCOORD6;
#endif
#if LCS_GENERIC || LCS_VEHICLE
    float3 materialReflection : TEXCOORD7;
#endif
};
float3 unitVector(float3 value, float3 fallback) {
    return dot(value,value) > 0.000001 ? normalize(value) : fallback;
}
VertexOutput VSMain(VertexInput input) {
    VertexOutput output;
    float4 position = float4(input.position,1.0);
    float3 eye = mul(position,modelView).xyz;
    output.position = mul(position,modelViewProjection);
    float w = output.position.w;
    float depth = max(-eye.z,0.0);
    output.color = input.color * w;
    output.fogAndW = float2(saturate((frame.y-depth)/max(frame.y-frame.x,0.001)),1.0) * w;
    output.uvSets = float4(input.uv,input.uv1);

    // Cofactors reproduce the OpenGL inverse-transpose normal matrix under nonuniform scale.
    float3 x = modelView[0].xyz, y = modelView[1].xyz, z = modelView[2].xyz;
    float3 cofactorX = cross(y,z);
    float3 normal = input.normal.x * cofactorX + input.normal.y * cross(z,x) + input.normal.z * cross(x,y);
    if (dot(x,cofactorX) < 0.0) normal = -normal;
    normal = unitVector(normal,float3(0,0,1));
    float3 view = unitVector(-eye,float3(0,0,1));
    float3 reflected = reflect(-view,normal);
    output.environmentUv = saturate(reflected.xy/max(2.0*length(reflected+float3(0,0,1)),0.00001)+0.5);
#if LCS_VEHICLE
    output.environmentDirection = reflected;
#endif
#if !LCS_WORLD && !LCS_VEGETATION
    float3 light = unitVector(eyeLight.xyz,float3(0,0,1));
    float ndl = max(dot(normal,light),0.0);
    float wrapped = saturate(ndl*0.72+0.28);
#if LCS_VEHICLE
    float4 diffuse = float4(1.080,0.720,0.080,0.200);
    float4 highlight = float4(26.0,0.130,4.0,0.040);
    float fade = 1.0/(1.0+depth*0.0010);
#elif LCS_PEDESTRIAN
    float4 diffuse = float4(1.120,0.640,0.100,0.240);
    float4 highlight = float4(18.0,0.025,3.5,0.024);
    float fade = 1.0/(1.0+depth*0.0015);
#else
    float4 diffuse = float4(1.100,0.620,0.100,0.220);
    float4 highlight = float4(16.0,0.015,3.5,0.020);
    float fade = 1.0/(1.0+depth*0.0013);
#endif
    float3 lighting = objectAmbient.rgb*diffuse.x + directional.rgb*(wrapped*diffuse.y+(1.0-ndl)*diffuse.z)+0.055;
    output.lighting = clamp(lighting,diffuse.w,1.18)*w;
    float facing = saturate(dot(normal,view));
    float specular = pow(max(dot(normal,unitVector(light+view,light)),0.0),highlight.x)*highlight.y*fade;
    float rim = pow(1.0-facing,highlight.z)*highlight.w*fade;
    output.specular = (directional.rgb*specular*saturate(ndl*3.0)+objectAmbient.rgb*rim)*w;
#if LCS_GENERIC || LCS_VEHICLE
    float reflectedSun = max(dot(reflected,light),0.0);
    output.materialReflection = (objectAmbient.rgb*0.30+directional.rgb*(0.10+0.80*pow(reflectedSun,12.0)))*
        (0.25+0.75*pow(1.0-facing,2.0))*w;
#endif
#endif
    return output;
}
#if LCS_VEHICLE
float2 atlasUv(float3 eyeDirection) {
    float3 d = viewRight.xyz*eyeDirection.x+viewUp.xyz*eyeDirection.y+viewBack.xyz*eyeDirection.z;
    float3 a = abs(d);
    float2 uv;
    float face;
    if (a.x>=a.y && a.x>=a.z) {
        face = d.x>=0.0 ? 0.0 : 1.0;
        uv = float2(d.x>=0.0 ? -d.z : d.z,-d.y)/max(a.x,0.00001);
    } else if (a.y>=a.z) {
        face = d.y>=0.0 ? 2.0 : 3.0;
        uv = float2(d.x,d.y>=0.0 ? d.z : -d.z)/max(a.y,0.00001);
    } else {
        face = d.z>=0.0 ? 4.0 : 5.0;
        uv = float2(d.z>=0.0 ? d.x : -d.x,-d.y)/max(a.z,0.00001);
    }
    float inset = 0.5/max(environment.y,1.0);
    return (float2(fmod(face,3.0),floor(face/3.0))+clamp(uv*0.5+0.5,inset,1.0-inset))/float2(3.0,2.0);
}
#endif
float4 PSMain(VertexOutput input) : COLOR0 {
    float4 texel = frame.z!=0.0 ? tex2D(diffuseSampler,input.uvSets.xy) : float4(1,1,1,1);
#if LCS_VEHICLE
    float3 environmentReflection = float3(0,0,0);
    if (dual.x!=0.0) {
#else
    if (frame.z!=0.0 && dual.x!=0.0) {
#endif
        float2 uv = (dual.x==2.0 ? input.environmentUv :
            (environment.x!=0.0 ? input.uvSets.zw : input.uvSets.xy))*dual.zw;
#if LCS_VEHICLE
        if (dual.x==4.0) uv = atlasUv(input.environmentDirection);
#endif
        float4 second = tex2D(secondarySampler,uv);
        float amount = saturate(dual.y);
        if (dual.x==1.0) texel.rgb *= lerp(float3(1,1,1),second.rgb,amount);
        else if (dual.x==3.0) texel.rgb = lerp(texel.rgb,second.rgb,amount*second.a);
#if LCS_VEHICLE
        else if (dual.x==2.0 || dual.x==4.0) environmentReflection = second.rgb*second.a*amount;
#else
        else if (dual.x==2.0) texel.rgb += second.rgb*second.a*amount;
#endif
    }
    float reciprocalW = 1.0/input.fogAndW.y;
    float4 color = saturate(input.color*reciprocalW);
    float alpha = texel.a*color.a;
#if LCS_VEGETATION
    if (alpha<=0.08) discard;
#endif
    float3 lit = surface.x==2.0 ? texel.rgb : texel.rgb*color.rgb;
    bool materialEnabled = surface.x==0.0 && (frame.w==0.0 || frame.w==2.0);
    if (materialEnabled) {
#if LCS_WORLD || LCS_VEGETATION
        lit = texel.rgb*saturate(color.rgb*worldAmbient.rgb+worldEmissive.rgb);
#else
#if LCS_VEHICLE
        float2 mixFactors = float2(0.140,0.20);
#elif LCS_PEDESTRIAN
        float2 mixFactors = float2(0.180,0.08);
#else
        float2 mixFactors = float2(0.200,0.10);
#endif
        lit *= lerp(float3(1,1,1),clamp(input.lighting*reciprocalW,0.0,1.18),mixFactors.x);
        lit += input.specular*reciprocalW*lerp(float3(1,1,1),texel.rgb,mixFactors.y)*texel.a;
#if LCS_VEHICLE
        lit += environmentReflection;
        if (dual.x!=2.0 && dual.x!=4.0)
            lit += input.materialReflection*reciprocalW*saturate(eyeLight.w)*texel.a;
#elif LCS_GENERIC
        if (dual.x!=2.0)
            lit += input.materialReflection*reciprocalW*saturate(eyeLight.w)*texel.a;
#endif
#endif
    }
    if (surface.x!=1.0) lit = lerp(fogColor.rgb,saturate(lit),input.fogAndW.x*reciprocalW);
#if LCS_WORLD || LCS_VEGETATION || LCS_GENERIC
    if (materialEnabled && christmas.z>0.0)
        lit = lerp(saturate(lit),dot(saturate(lit),float3(0.2126,0.7152,0.0722)),saturate(christmas.z));
#endif
    return float4(saturate(lit),alpha);
}
)HLSL";
    return source;
}
