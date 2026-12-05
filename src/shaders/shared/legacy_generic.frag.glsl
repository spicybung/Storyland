#version 120
varying vec2 vNativeEnvironmentUV;
uniform float uNativeMaterialEffect;
varying vec3 vMaterialReflection;
uniform sampler2D tex0;
uniform sampler2D tex1;
uniform int uDualTextureUvSet;
uniform int uDualTextureMode;
uniform float uDualTextureStrength;
uniform vec3 uDualTextureScale;
uniform int uUseTexture;
uniform int uRenderMode;
uniform vec3 uFogColor;
uniform int uPrelightMode;
uniform float uChristmasNeutralAmount;

varying vec4 vColor;
varying vec2 vTex0;
varying vec2 vTex1;
varying vec3 vLighting;
varying vec3 vSpecular;
varying float vFog;
void main(){
  vec4 texel = (uUseTexture != 0) ? texture2D(tex0, vTex0) : vec4(1.0);
  if (uUseTexture != 0 && uDualTextureMode != 0) {
    vec4 second = texture2D(tex1, (uDualTextureMode == 2 ? vNativeEnvironmentUV : (uDualTextureUvSet != 0 ? vTex1 : vTex0)) * uDualTextureScale.xy);
    float amount = clamp(uDualTextureStrength, 0.0, 1.0);
    if (uDualTextureMode == 1) texel.rgb *= mix(vec3(1.0), second.rgb, amount);
    else if (uDualTextureMode == 2) texel.rgb += second.rgb * second.a * amount;
    else if (uDualTextureMode == 3) texel.rgb = mix(texel.rgb, second.rgb, second.a * amount);
  }
  vec3 runtime = clamp(vLighting, 0.0, 1.18);
  vec3 vertexColor = clamp(vColor.rgb, 0.0, 1.0);
  vec3 lit = texel.rgb;
  float outAlpha = texel.a * clamp(vColor.a, 0.0, 1.0);

  if(uPrelightMode == 1){
    lit = texel.rgb * vertexColor;
  } else if(uPrelightMode == 2){
    lit = texel.rgb;
  } else if(uRenderMode == 0 || uRenderMode == 2){
    vec3 authored = texel.rgb * vertexColor;
    lit = authored * mix(vec3(1.0), runtime, 0.200) + vSpecular * mix(vec3(1.0), texel.rgb, 0.10) * texel.a;
  } else {
    lit = texel.rgb * vertexColor;
  }

  if (uPrelightMode == 0 && (uRenderMode == 0 || uRenderMode == 2))
    lit += vMaterialReflection * (uDualTextureMode == 2 ? 0.0 : clamp(uNativeMaterialEffect, 0.0, 1.0)) * texel.a;

  if (uPrelightMode == 0 && (uRenderMode == 0 || uRenderMode == 2)) {
    float luminance = dot(lit, vec3(0.2126, 0.7152, 0.0722));
    lit = mix(vec3(luminance), lit, 1.010);
    vec3 excess = max(lit - vec3(1.0), vec3(0.0));
    lit = lit / (vec3(1.0) + excess * 0.55);
  }
  if(uPrelightMode != 1){
    lit = mix(uFogColor, clamp(lit, 0.0, 1.12), vFog);
  }
  if(uChristmasNeutralAmount > 0.0 && uPrelightMode == 0 &&
      (uRenderMode == 0 || uRenderMode == 2)) {
    vec3 finalColor = clamp(lit, 0.0, 1.0);
    float luminance = dot(finalColor, vec3(0.2126, 0.7152, 0.0722));
    lit = mix(finalColor, vec3(luminance), clamp(uChristmasNeutralAmount, 0.0, 1.0));
  }
  gl_FragColor = vec4(clamp(lit, 0.0, 1.0), outAlpha);
}
