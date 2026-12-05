#pragma once

// The opaque pass stores unlit material color, eye-space normals, authored
// emission and shadow visibility. Lighting is applied in the later resolve.
inline constexpr const char* StorylandAeroLowGBufferFragment=R"GLSL(#version 120
uniform sampler2D tex0,uShadowMap;
uniform int uUseTexture,uShadowEnabled;
uniform int uPrelightMode,uRenderMode;
uniform float uChristmasNeutralAmount;
uniform float uShadowTexel,uEmissiveStrength;
uniform vec3 uLightEye;
varying vec4 vColor,vShadow;
varying vec2 vTex0;
varying vec3 vEye,vNormal;
void main() {
 vec4 color=(uUseTexture!=0?texture2D(tex0,vTex0):vec4(1.0))*vColor;
 vec3 n=normalize(vNormal);
 float ndl=max(dot(n,normalize(uLightEye)),0.0);
 float shadow=1.0;
 if(uShadowEnabled!=0&&ndl>.001&&vShadow.w>0.0) {
  vec3 coord=vShadow.xyz/vShadow.w*.5+.5;
  if(coord.x>.001&&coord.y>.001&&coord.x<.999&&coord.y<.999&&coord.z<.999) {
   float visibility=0.0;
   float bias=.0015+uShadowTexel*(1.0-ndl)*.85;
   for(int y=-1;y<=0;++y)for(int x=-1;x<=0;++x) {
    vec3 encoded=texture2D(uShadowMap,coord.xy+vec2(float(x),float(y))*uShadowTexel).rgb;
    float depth=dot(encoded,vec3(1.0,1.0/255.0,1.0/65025.0));
    visibility+=step(coord.z-bias,depth);
   }
   shadow=.38+.62*visibility*.25;
  }
 }
 gl_FragData[0]=color;
 gl_FragData[1]=vec4(n*.5+.5,clamp(uEmissiveStrength/1.1,0.0,1.0));
 float neutral=uPrelightMode==0&&(uRenderMode==0||uRenderMode==2)?
     clamp(uChristmasNeutralAmount,0.0,1.0):0.0;
 gl_FragData[2]=vec4(shadow,neutral,0.0,1.0);
})GLSL";

inline constexpr const char* StorylandAeroLowResolveVertex=R"GLSL(#version 120
varying vec2 uv;
void main(){gl_Position=gl_Vertex;uv=gl_MultiTexCoord0.xy;}
)GLSL";

inline constexpr const char* StorylandAeroLowResolveFragment=R"GLSL(#version 120
uniform sampler2D albedoBuffer,normalBuffer,shadowBuffer,depthBuffer;
uniform vec4 projection;
uniform vec3 uAmbientColor,uDirectionalColor,uFogColor,uLightEye;
uniform float uNightStrength,uFogStart,uFarClip;
varying vec2 uv;
void main() {
 float depth=texture2D(depthBuffer,uv).r;
 if(depth>=.999999)discard;
 vec4 albedo=texture2D(albedoBuffer,uv);
 vec4 encoded=texture2D(normalBuffer,uv);
 vec3 normal=normalize(encoded.xyz*2.0-1.0);
 vec2 shadowAndNeutral=texture2D(shadowBuffer,uv).rg;
 float shadow=shadowAndNeutral.r;
 vec2 ndc=uv*2.0-1.0;
 float z=-projection.w/(depth*2.0-1.0+projection.z);
 vec3 eye=vec3(-z*ndc.x/projection.x,-z*ndc.y/projection.y,z);
 vec3 ambient=max(max(uAmbientColor,vec3(.018)),uNightStrength*vec3(.07,.085,.128));
 float ndl=max(dot(normal,normalize(uLightEye)),0.0);
 vec3 color=albedo.rgb*(ambient+uDirectionalColor*(ndl*shadow*.82+.10));
 float emissive=encoded.a*1.1;
 color+=albedo.rgb*emissive*(.38+.62*max(max(albedo.r,albedo.g),albedo.b));
 float fog=smoothstep(uFogStart,max(uFogStart+.001,uFarClip),length(eye));
 vec3 finalColor=clamp(mix(color,uFogColor,fog),0.0,1.0);
 if(shadowAndNeutral.g>0.0) {
  float luminance=dot(finalColor,vec3(.2126,.7152,.0722));
  finalColor=mix(finalColor,vec3(luminance),clamp(shadowAndNeutral.g,0.0,1.0));
 }
 gl_FragColor=vec4(finalColor,1.0);
})GLSL";
