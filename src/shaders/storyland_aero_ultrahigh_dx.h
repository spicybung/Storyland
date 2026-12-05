#pragma once

// Shader model 3 fallback for the Direct3D 9 renderer. Direct3D 9 does not
// provide hull/domain shaders, so geometry subdivision is handled by the host.
inline constexpr const char* StorylandAeroUltraHighHlsl = R"HLSL(
row_major float4x4 modelView : register(c0);
row_major float4x4 modelViewProjection : register(c4);
float4 ambientColor : register(c8);
float4 directionalColor : register(c9);
float4 fogColor : register(c10);
float4 frameParameters : register(c11);
float4 surfaceParameters : register(c12);
float4 sunDirection : register(c13);
float4 characterParameters : register(c33);
float4 christmasParameters : register(c34);
sampler2D diffuseSampler : register(s0);

struct VertexInput {
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
};
struct VertexOutput {
    float4 position : POSITION;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
    float3 eye : TEXCOORD1;
    float3 normal : TEXCOORD2;
};
float3 safeNormal(float3 value, float3 fallback) {
    float lengthSquared = dot(value, value);
    return lengthSquared > 0.00000001 && lengthSquared < 1.0e20 ?
        value * rsqrt(lengthSquared) : fallback;
}
VertexOutput VSMain(VertexInput input) {
    VertexOutput output;
    float4 position = float4(input.position, 1.0);
    output.position = mul(position, modelViewProjection);
    output.eye = mul(position, modelView).xyz;
    output.normal = mul(float4(input.normal, 0.0), modelView).xyz;
    output.color = input.color;
    output.uv = input.uv;
    return output;
}
float3 ultraDirect(float3 albedo, float3 normal, float3 view, float3 light,
    float roughness, float coverage) {
    float ndl = saturate(dot(normal, light));
    float ndv = saturate(dot(normal, view));
    float3 halfVector = light + view;
    float halfLengthSquared = dot(halfVector, halfVector);
    if (ndl <= 0.0 || ndv <= 0.0 || halfLengthSquared <= 0.00000001)
        return float3(0.0, 0.0, 0.0);
    halfVector *= rsqrt(halfLengthSquared);
    roughness = clamp(roughness, 0.18, 1.0);
    float exponent = max(2.0 / (roughness * roughness) - 2.0, 0.0);
    float cosine = saturate(dot(view, halfVector));
    float fresnel = 0.04 + 0.96 * pow(1.0 - cosine, 5.0);
    float k = (roughness + 1.0) * (roughness + 1.0) * 0.125;
    float masking = (ndl / (ndl * (1.0 - k) + k)) *
        (ndv / (ndv * (1.0 - k) + k));
    float specular = (exponent + 8.0) * 0.125 *
        pow(saturate(dot(normal, halfVector)), exponent) * fresnel * masking;
    float diffuse90 = 0.5 + 2.0 * roughness * cosine * cosine;
    float lightScatter = 1.0 + (diffuse90 - 1.0) * pow(1.0 - ndl, 5.0);
    float viewScatter = 1.0 + (diffuse90 - 1.0) * pow(1.0 - ndv, 5.0);
    return ndl * (max(albedo, 0.0) * (1.0 - fresnel * coverage) *
        lightScatter * viewScatter + specular * coverage);
}
float3 characterDirect(float3 albedo, float3 normal, float3 view, float3 light,
    float roughness, float coverage) {
    float facingLight = dot(normal, light);
    float diffuse = saturate(facingLight);
    float facing = saturate(dot(normal, view));
    if (facing <= 0.0) return float3(0.0, 0.0, 0.0);
    float smoothness = 1.0 - saturate(roughness);
    float power = lerp(8.0, 96.0, smoothness * smoothness);
    float angle = saturate(dot(reflect(-light, normal), view));
    float opaque = saturate(coverage);
    int material = (int)characterParameters.y;
    if (material == 1 || material == 2) {
        float broad = pow(angle, max(power * 0.42, 4.0));
        float narrow = pow(angle, min(power * 2.1, 180.0));
        float highlight = (broad * lerp(0.035, 0.075, smoothness) +
            narrow * lerp(0.018, 0.085, smoothness)) * diffuse * opaque;
        float wrappedDiffuse = saturate((facingLight + 0.18) / 1.18);
        float fresnel = 0.028 + 0.972 * pow(1.0 - facing, 5.0);
        float rim = fresnel * saturate((facingLight + 0.25) * 0.8) * 0.045 * opaque;
        float3 result = max(albedo, 0.0) * wrappedDiffuse + highlight + rim;
        if (material == 2) {
            float backlight = max(-facingLight, 0.0) * pow(saturate(dot(view, -light)), 2.0);
            result += max(albedo, 0.0) * float3(0.14, 0.038, 0.018) * backlight * opaque;
        }
        return result;
    }
    if (diffuse <= 0.0) return float3(0.0, 0.0, 0.0);
    float strength = lerp(0.05, 0.20, smoothness) * opaque;
    if (material == 5) strength *= 0.45;
    return max(albedo, 0.0) * diffuse + pow(angle, power) * strength * diffuse;
}
float4 PSMain(VertexOutput input) : COLOR0 {
    float3 normal = safeNormal(input.normal, float3(0.0, 0.0, 1.0));
    float3 normalDx = ddx(normal);
    float3 normalDy = ddy(normal);
    float4 texel = frameParameters.z != 0.0 ? tex2D(diffuseSampler, input.uv) : float4(1, 1, 1, 1);
    float alpha = texel.a * saturate(input.color.a);
    if (surfaceParameters.w != 0.0 && alpha <= surfaceParameters.z) discard;
    float3 vertexColor = saturate(input.color.rgb);
    float3 lit = texel.rgb;
    if (surfaceParameters.x == 1.0) {
        lit *= vertexColor;
    } else if (surfaceParameters.x == 2.0) {
        lit = texel.rgb;
    } else if (frameParameters.w == 0.0 || frameParameters.w == 2.0) {
        float3 view = safeNormal(-input.eye, float3(0.0, 0.0, 1.0));
        float3 light = safeNormal(-sunDirection.xyz, float3(0.0, 0.0, 1.0));
        float variance = min(0.5 * (dot(normalDx, normalDx) + dot(normalDy, normalDy)), 0.25);
        float roughness = sqrt(saturate(0.72 * 0.72 + variance));
        float coverage = alpha >= 0.985 ? 1.0 : 0.0;
        float3 albedo = texel.rgb * saturate(input.color.rgb * surfaceParameters.y);
        float3 direct = characterParameters.x > 0.5 ?
            characterDirect(albedo, normal, view, light, roughness, coverage) :
            ultraDirect(albedo, normal, view, light, roughness, coverage);
        lit = albedo * (max(ambientColor.rgb, 0.018) + directionalColor.rgb * 0.10) +
            directionalColor.rgb * direct * 0.82;
    } else {
        lit *= vertexColor;
    }
    if (surfaceParameters.x != 1.0) {
        float distanceFromCamera = length(input.eye);
        float fog = saturate((distanceFromCamera - frameParameters.x) /
            max(frameParameters.y - frameParameters.x, 0.001));
        fog = fog * fog * (3.0 - 2.0 * fog);
        lit = lerp(lit, fogColor.rgb, fog);
    }
    if (christmasParameters.z > 0.0 && surfaceParameters.x == 0.0 &&
        (frameParameters.w == 0.0 || frameParameters.w == 2.0)) {
        float luminance = dot(saturate(lit), float3(0.2126, 0.7152, 0.0722));
        lit = lerp(saturate(lit), luminance.xxx, saturate(christmasParameters.z));
    }
    return float4(saturate(lit), alpha);
}
)HLSL";
