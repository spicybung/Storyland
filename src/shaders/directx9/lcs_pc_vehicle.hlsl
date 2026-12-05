// LCS desktop shader. Native timecycle values are supplied by the host.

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
        struct VertexInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
    float2 uv1 : TEXCOORD1;
};
struct VertexOutput
{
    float4 position : POSITION;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
    float3 lighting : TEXCOORD1;
    float fog : TEXCOORD2;
    float3 specular : TEXCOORD3;
    float3 materialReflection : TEXCOORD4;
    float2 uv1 : TEXCOORD5;
    float3 environmentDirection : TEXCOORD6;
};
VertexOutput VSMain(VertexInput input)
{
    VertexOutput output;
    float4 position = float4(input.position, 1.0);
    float4 eye = mul(position, modelView);
    output.position = mul(position, modelViewProjection);
    output.color = input.color;
    output.uv = input.uv;
    output.uv1 = input.uv1;

    float3 transformedNormal = mul(float4(input.normal, 0.0), modelView).xyz;
    float3 normal = dot(transformedNormal, transformedNormal) > 0.000001 ? normalize(transformedNormal) : float3(0.0, 0.0, 1.0);
    float3 lightDir = dot(sunDirection.xyz, sunDirection.xyz) > 0.000001 ?
        normalize(sunDirection.xyz) : float3(0.0, 0.0, 1.0);
    float distanceFromCamera = length(eye.xyz);
    float3 viewVector = -eye.xyz;
    float3 viewDir = dot(viewVector, viewVector) > 0.000001 ? normalize(viewVector) : float3(0.0, 0.0, 1.0);
    output.environmentDirection = reflect(-viewDir, normal);
    float ndl = max(dot(normal, lightDir), 0.0);
    float wrapped = saturate(ndl * 0.72 + 0.28);
    float shadowFill = 1.0 - ndl;
    float3 baseLight = ambientColor.rgb * 1.080
        + directionalColor.rgb * (wrapped * 0.720 + shadowFill * 0.080)
        + 0.055;
    output.lighting = clamp(baseLight, 0.200, 1.18);

    float3 halfVector = lightDir + viewDir;
    float3 halfDir = dot(halfVector, halfVector) > 0.000001 ? normalize(halfVector) : lightDir;
    float highlightFade = 1.0 / (1.0 + distanceFromCamera * 0.0010);
    float specular = pow(max(dot(normal, halfDir), 0.0), 26.0) * 0.130 * highlightFade;
    float fresnel = pow(1.0 - max(dot(normal, viewDir), 0.0), 4.0);
    float rim = fresnel * 0.040 * highlightFade;
    float lightFacing = saturate(ndl * 3.0);
    output.specular = directionalColor.rgb * (specular * lightFacing) + ambientColor.rgb * rim;

    float materialFacing = saturate(dot(normal, viewDir));
    float reflectedSun = max(dot(reflect(-viewDir, normal), lightDir), 0.0);
    output.materialReflection = (ambientColor.rgb * 0.30 + directionalColor.rgb *
        (0.10 + 0.80 * pow(reflectedSun, 12.0))) * (0.25 + 0.75 * pow(1.0 - materialFacing, 2.0));

    float fogLinear = saturate((farClip - distanceFromCamera) / max(farClip - fogStart, 0.001));
    output.fog = fogLinear * fogLinear * (3.0 - 2.0 * fogLinear);
    return output;
}
float2 vehicleEnvironmentAtlasUv(float3 eyeDirection)
{
    float3 d=environmentViewRight.xyz*eyeDirection.x+
        environmentViewUp.xyz*eyeDirection.y+environmentViewBack.xyz*eyeDirection.z;
    float3 a=abs(d);
    float face;
    float2 uv;
    if(a.x>=a.y&&a.x>=a.z) {
        face=d.x>=0.0?0.0:1.0;
        uv=float2(d.x>=0.0?-d.z:d.z,-d.y)/max(a.x,0.00001);
    } else if(a.y>=a.z) {
        face=d.y>=0.0?2.0:3.0;
        uv=float2(d.x,d.y>=0.0?d.z:-d.z)/max(a.y,0.00001);
    } else {
        face=d.z>=0.0?4.0:5.0;
        uv=float2(d.z>=0.0?d.x:-d.x,-d.y)/max(a.z,0.00001);
    }
    float inset=0.5/max(environmentParameters.y,1.0);
    uv=clamp(uv*0.5+0.5,inset,1.0-inset);
    uv=(float2(fmod(face,3.0),floor(face/3.0))+uv)/float2(3.0,2.0);
    uv.y=1.0-uv.y;
    return uv;
}
float4 PSMain(VertexOutput input) : COLOR0
{
    float4 texel = useTexture != 0 ? tex2D(diffuseSampler, input.uv) : float4(1, 1, 1, 1);
    float3 environmentReflection=float3(0,0,0);
    if(dualParameters.x!=0.0) {
        float2 secondaryUv=(environmentParameters.x!=0.0?input.uv1:input.uv)*dualParameters.zw;
        if(dualParameters.x==4.0)secondaryUv=vehicleEnvironmentAtlasUv(input.environmentDirection);
        else if(dualParameters.x==2.0) {
            float3 reflected=normalize(input.environmentDirection);
            float denominator=2.0*sqrt(dot(reflected.xy,reflected.xy)+(reflected.z+1.0)*(reflected.z+1.0));
            secondaryUv=saturate(reflected.xy/max(denominator,0.00001)+0.5)*dualParameters.zw;
        }
        float4 second=tex2D(environmentSampler, secondaryUv);
        float amount=saturate(dualParameters.y);
        if(dualParameters.x==1.0)texel.rgb*=lerp(float3(1,1,1),second.rgb,amount);
        else if(dualParameters.x==3.0)texel.rgb=lerp(texel.rgb,second.rgb,second.a*amount);
        else environmentReflection=second.rgb*second.a*amount;
    }
    float alpha = texel.a * saturate(input.color.a);
    if (alphaTest != 0 && alpha <= alphaReference) discard;
    float3 vertexColor = saturate(input.color.rgb);
    float3 lit = texel.rgb;
    if (prelightMode == 1)
        lit = texel.rgb * vertexColor;
    else if (prelightMode == 2)
        lit = texel.rgb;
    else if (renderMode == 0 || renderMode == 2)
    {
        float3 authored = texel.rgb * vertexColor;
        lit = authored * lerp(float3(1, 1, 1), clamp(input.lighting, 0.0, 1.18), 0.140) + input.specular * lerp(float3(1, 1, 1), texel.rgb, 0.20) * texel.a;
    }
    else
        lit = texel.rgb * vertexColor;
    if (prelightMode == 0 && (renderMode == 0 || renderMode == 2))
        lit += environmentReflection+input.materialReflection *
            ((dualParameters.x==2.0||dualParameters.x==4.0)?0.0:saturate(sunDirection.w)) * texel.a;
    if (prelightMode == 0 && (renderMode == 0 || renderMode == 2))
    {
        float luminance = dot(lit, float3(0.2126, 0.7152, 0.0722));
        lit = lerp(float3(luminance, luminance, luminance), lit, 1.010);
        float3 excess = max(lit - 1.0, 0.0);
        lit = lit / (1.0 + excess * 0.55);
    }
    if (prelightMode != 1)
        lit = lerp(fogColor.rgb, clamp(lit, 0.0, 1.12), input.fog);
    if (christmasParameters.z > 0.0 && prelightMode == 0 &&
            (renderMode == 0 || renderMode == 2)) {
        float3 finalColor = saturate(lit);
        float luminance = dot(finalColor, float3(0.2126, 0.7152, 0.0722));
        lit = lerp(finalColor, float3(luminance, luminance, luminance),
            saturate(christmasParameters.z));
    }
    return float4(saturate(lit), alpha);
}
