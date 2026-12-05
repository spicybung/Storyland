#pragma once

inline constexpr const char* StorylandUltraDropletHlsl=R"HLSL(
sampler2D sceneTexture : register(s1);

float4 PSMain(float2 maskUv : TEXCOORD0, float2 sceneUv : TEXCOORD1,
              float4 tint : COLOR0) : COLOR0 {
    float2 p=maskUv*2.0-1.0;
    float radiusSquared=dot(p,p);
    float coverage=1.0-smoothstep(.86,1.0,radiusSquared);
    float height=sqrt(saturate(1.0-radiusSquared));
    float2 bend=-p*(.0065*height);
    float3 refracted=tex2D(sceneTexture,saturate(sceneUv+bend)).rgb;
    float edge=pow(1.0-height,3.0);
    float glint=pow(saturate(1.0-length((p-float2(-.32,-.42))*float2(1.3,1.8))),5.0);
    float reflection=pow(saturate(1.0-length((p-float2(-.25,-.35))*float2(1.0,1.4))),2.0);
    float3 color=refracted*(1.0-.20*edge)+float3(.28,.30,.31)*glint+
                 float3(.035,.043,.05)*reflection+float3(.018,.023,.025)*edge;
    return float4(saturate(color),tint.a*coverage);
}
)HLSL";
