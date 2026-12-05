#pragma once

#include <string>

inline constexpr const char* StorylandPortableAeroVertex=R"GLSL(#version 120
varying vec4 vColor;
varying vec2 vTex0;
uniform mat4 uEyeToShadow;
uniform mat4 uActorShadowMatrix;
uniform int uUltraHigh;
varying vec4 vShadow;
varying vec4 vActorShadow;
varying vec3 vEye,vNormal;
varying float vGeometryAo;
void main() {
 vec4 eye=gl_ModelViewMatrix*gl_Vertex;
 vShadow=uEyeToShadow*eye;
 vActorShadow=uActorShadowMatrix*gl_Vertex;
 gl_Position=gl_ModelViewProjectionMatrix*gl_Vertex;
 vEye=eye.xyz;
 vec3 normal=gl_NormalMatrix*gl_Normal;
 if(uUltraHigh!=0) {
  float lengthSquared=dot(normal,normal);
  vNormal=lengthSquared>.00000001&&lengthSquared<1.0e20?
      normal*inversesqrt(lengthSquared):vec3(0.0);
 } else vNormal=normalize(normal);
 vColor=gl_Color;
 vTex0=gl_MultiTexCoord0.xy;
 vGeometryAo=clamp(gl_MultiTexCoord2.x,0.0,1.0);
})GLSL";

inline constexpr char StorylandPortableAeroFragmentPart1[]=R"GLSL(#version 120
uniform sampler2D tex0,tex1;
uniform sampler2D uNormalMap,uAeroMicroNormal;
uniform int uHasNormalMap,uAeroHasMicroNormal;
uniform int uPrelightMode,uRenderMode;
uniform float uChristmasNeutralAmount;
uniform int uUseTexture,uLightingModel,uShadowEnabled,uDualTextureMode,uActorShadowEnabled,uGeometryAoEnabled;
uniform int uUltraHigh,uAeroMaterialKind,uAeroWorld;
uniform int uAeroCharacterMaterial;
uniform vec3 uUpEye;
uniform float uAeroWet;
uniform float uDualTextureStrength,uNativeMaterialEffect,uEnvironmentFaceSize;
uniform vec3 uEnvironmentViewRight,uEnvironmentViewUp,uEnvironmentViewBack;
uniform sampler2D uShadowMap;
uniform sampler2D uActorShadowMap;
uniform float uShadowTexel;
varying vec4 vShadow;
varying vec4 vActorShadow;
uniform float uHeightScale,uEmissiveStrength,uMafia2Tone,uNightStrength;
uniform float uIvTone;
uniform vec3 uIvTint,uIvParams;
uniform vec3 uAmbientColor,uDirectionalColor,uFogColor,uLightEye;
uniform float uFogStart,uFarClip;
uniform int uEmissionPointCount;
uniform vec3 uEmissionPointPosition[8],uEmissionPointColor[8];
uniform float uEmissionPointRange[8];
varying vec4 vColor;
varying vec2 vTex0;
varying vec3 vEye,vNormal;
varying float vGeometryAo;
vec2 aeroEnvironmentAtlasUv(vec3 eyeDirection) {
 vec3 direction=uEnvironmentViewRight*eyeDirection.x+
     uEnvironmentViewUp*eyeDirection.y+uEnvironmentViewBack*eyeDirection.z;
 vec3 magnitude=abs(direction);
 vec2 faceUv;
 float face;
 if(magnitude.x>=magnitude.y&&magnitude.x>=magnitude.z) {
  face=direction.x>=0.0?0.0:1.0;
  faceUv=vec2(direction.x>=0.0?-direction.z:direction.z,-direction.y)/max(magnitude.x,.00001);
 } else if(magnitude.y>=magnitude.z) {
  face=direction.y>=0.0?2.0:3.0;
  faceUv=vec2(direction.x,direction.y>=0.0?direction.z:-direction.z)/max(magnitude.y,.00001);
 } else {
  face=direction.z>=0.0?4.0:5.0;
  faceUv=vec2(direction.z>=0.0?direction.x:-direction.x,-direction.y)/max(magnitude.z,.00001);
 }
 float inset=.5/max(uEnvironmentFaceSize,1.0);
 faceUv=clamp(faceUv*.5+.5,vec2(inset),vec2(1.0-inset));
 return (vec2(mod(face,3.0),floor(face/3.0))+faceUv)/vec2(3.0,2.0);
}
// First-order spherical harmonics from six samples of the live scene atlas.
// The directional term includes the cosine convolution for diffuse response.
vec3 aeroSafeProbeDirection(vec3 direction) {
 float squared=dot(direction,direction);
 return squared>.00000001?direction*inversesqrt(squared):vec3(0.0,0.0,1.0);
}
vec3 aeroSceneProbeDiffuse(vec3 eyeNormal) {
 vec3 direction=aeroSafeProbeDirection(uEnvironmentViewRight*eyeNormal.x+
     uEnvironmentViewUp*eyeNormal.y+uEnvironmentViewBack*eyeNormal.z);
 vec3 xp=texture2D(tex1,vec2(1.0/6.0,1.0/4.0)).rgb;
 vec3 xn=texture2D(tex1,vec2(1.0/2.0,1.0/4.0)).rgb;
 vec3 yp=texture2D(tex1,vec2(5.0/6.0,1.0/4.0)).rgb;
 vec3 yn=texture2D(tex1,vec2(1.0/6.0,3.0/4.0)).rgb;
 vec3 zp=texture2D(tex1,vec2(1.0/2.0,3.0/4.0)).rgb;
 vec3 zn=texture2D(tex1,vec2(5.0/6.0,3.0/4.0)).rgb;
 vec3 constantTerm=(xp+xn+yp+yn+zp+zn)/6.0;
 vec3 linearTerm=((xp-xn)*direction.x+(yp-yn)*direction.y+(zp-zn)*direction.z)/3.0;
 return max(constantTerm+linearTerm,vec3(0.0));
}
// The decoded H/V kernel is independent of Aero's atlas and gloss policy.
vec4 aeroAmbientSkyTexel(vec2 face,vec2 pixel,float size) {
 vec2 coordinate=face*size+clamp(pixel,vec2(0.0),vec2(size-1.0));
 return texture2D(tex1,(coordinate+.5)/(vec2(3.0,2.0)*size));
}
vec4 aeroAmbientSkyHorizontal(vec2 face,vec2 pixel,float size) {
 vec4 center=aeroAmbientSkyTexel(face,pixel,size);
 vec4 minus=aeroAmbientSkyTexel(face,pixel-vec2(1.0,0.0),size);
 vec4 plus=aeroAmbientSkyTexel(face,pixel+vec2(1.0,0.0),size);
 return (minus+plus)*.25+center*.5;
}
vec4 aeroAmbientSkyBlur(vec2 atlasUv) {
 float size=max(floor(uEnvironmentFaceSize+.5),1.0);
 vec2 atlasPixel=atlasUv*vec2(3.0,2.0)*size-.5;
 vec2 face=clamp(floor(atlasUv*vec2(3.0,2.0)),vec2(0.0),vec2(2.0,1.0));
 vec2 pixel=atlasPixel-face*size;
 vec4 center=aeroAmbientSkyHorizontal(face,pixel,size);
 vec4 minus=aeroAmbientSkyHorizontal(face,pixel-vec2(0.0,1.0),size);
 vec4 plus=aeroAmbientSkyHorizontal(face,pixel+vec2(0.0,1.0),size);
 return (minus+plus)*.25+center*.5;
}
vec3 aeroCompositeLocalLight(vec3 scene,vec3 light){
 vec3 headroom=max(vec3(1.0)-clamp(scene,0.0,1.0),vec3(0.0));
 vec3 gain=max(light,vec3(0.0));
 return scene+headroom*gain/(vec3(1.0)+gain);
}
vec3 aeroSafeNormal(vec3 value,vec3 fallback) {
 float lengthSquared=dot(value,value);
 return lengthSquared>.00000001&&lengthSquared<1.0e20?
     value*inversesqrt(lengthSquared):fallback;
}
float aeroUltraRoughness(vec3 normal,float gloss,float reflectivity,float wet) {
 float roughness=1.0-clamp(gloss,0.0,1.0);
 float minimum=uAeroMaterialKind==2?.48:mix(mix(.62,.24,reflectivity),.18,wet);
 roughness=max(roughness,minimum);
 vec3 dx=dFdx(normal),dy=dFdy(normal);
 float variance=min(.5*(dot(dx,dx)+dot(dy,dy)),.25);
 return sqrt(clamp(roughness*roughness+variance,roughness*roughness,1.0));
}
vec3 aeroUltraDirect(vec3 albedo,vec3 normal,vec3 view,vec3 direction,float roughness,float coverage) {
 float ndl=clamp(dot(normal,direction),0.0,1.0);
 float ndv=clamp(dot(normal,view),0.0,1.0);
 if(uAeroMaterialKind==2) {
  if(ndv<=0.0)return vec3(0.0);
  float smoothness=1.0-clamp(roughness,0.0,1.0);
  float exponent=mix(8.0,96.0,smoothness*smoothness);
  float angle=clamp(dot(reflect(-direction,normal),view),0.0,1.0);
  float opaque=clamp(coverage,0.0,1.0);
  float facingLight=dot(normal,direction);
  if(uAeroCharacterMaterial==1||uAeroCharacterMaterial==2) {
   float broad=pow(angle,max(exponent*.42,4.0));
   float narrow=pow(angle,min(exponent*2.1,180.0));
   float highlight=(broad*mix(.035,.075,smoothness)+
       narrow*mix(.018,.085,smoothness))*ndl*opaque;
   float wrappedDiffuse=clamp((facingLight+.18)/1.18,0.0,1.0);
   float fresnel=.028+.972*pow(1.0-ndv,5.0);
   float rim=fresnel*clamp((facingLight+.25)*.8,0.0,1.0)*.045*opaque;
   vec3 result=max(albedo,vec3(0.0))*wrappedDiffuse+vec3(highlight+rim);
   if(uAeroCharacterMaterial==2) {
    float backlight=max(-facingLight,0.0)*pow(clamp(dot(view,-direction),0.0,1.0),2.0);
    result+=max(albedo,vec3(0.0))*vec3(.14,.038,.018)*backlight*opaque;
   }
   return result;
  }
  if(ndl<=0.0)return vec3(0.0);
  float highlight=pow(angle,exponent);
  float strength=mix(.05,.20,smoothness)*opaque;
  if(uAeroCharacterMaterial==5)strength*=.45;
  return max(albedo,vec3(0.0))*ndl+vec3(highlight*strength*ndl);
 }
 vec3 halfVector=direction+view;
 float halfLengthSquared=dot(halfVector,halfVector);
 if(ndl<=0.0||ndv<=0.0||halfLengthSquared<=.00000001)return vec3(0.0);
 halfVector*=inversesqrt(halfLengthSquared);
 roughness=clamp(roughness,.18,1.0);
 float exponent=max(2.0/(roughness*roughness)-2.0,0.0);
 float cosine=clamp(dot(view,halfVector),0.0,1.0);
 float fresnel=.04+.96*pow(1.0-cosine,5.0);
 float k=(roughness+1.0)*(roughness+1.0)*.125;
 float masking=(ndl/(ndl*(1.0-k)+k))*(ndv/(ndv*(1.0-k)+k));
 float specular=(exponent+8.0)*.125*pow(max(dot(normal,halfVector),0.0),exponent)*fresnel*masking;
 float diffuse90=.5+2.0*roughness*cosine*cosine;
 float lightScatter=1.0+(diffuse90-1.0)*pow(1.0-ndl,5.0);
 float viewScatter=1.0+(diffuse90-1.0)*pow(1.0-ndv,5.0);
 return ndl*(max(albedo,vec3(0.0))*(1.0-fresnel*coverage)*lightScatter*viewScatter+
     vec3(specular*coverage));
}
float aeroUltraReliefVisibility(vec2 uv,vec3 direction,float strength) {
 if(direction.z<=.08||strength<=.001)return 1.0;
 vec4 start=texture2D(tex0,uv);
 float height=dot(start.rgb,vec3(.2126,.7152,.0722));
 vec2 stepUv=direction.xy/max(direction.z,.3)*uHeightScale*.2;
 float occlusion=0.0;
 for(int tap=1;tap<=4;tap++) {
  vec4 sampleValue=texture2D(tex0,uv+stepUv*float(tap));
  float blocker=dot(sampleValue.rgb,vec3(.2126,.7152,.0722))-height-float(tap)*.2;
  occlusion=max(occlusion,smoothstep(.025,.13,blocker)*step(.985,sampleValue.a));
 }
 return 1.0-.5*occlusion*strength*smoothstep(.08,.3,direction.z);
}
void main() {
 vec3 view=uUltraHigh!=0?aeroSafeNormal(-vEye,vec3(0.0,0.0,1.0)):normalize(-vEye);
 vec3 n=uUltraHigh!=0?aeroSafeNormal(vNormal,vec3(0.0,0.0,1.0)):normalize(vNormal);
 bool highSurface=uUltraHigh!=0&&uLightingModel==2&&(uAeroMaterialKind==0||uAeroMaterialKind==2);
 vec3 dpdx=vec3(0.0),dpdy=vec3(0.0);
 vec2 dtdx=vec2(0.0),dtdy=vec2(0.0);
 vec3 geometricNormal=n;
 if(uUltraHigh!=0) {
  dpdx=dFdx(vEye);dpdy=dFdy(vEye);
  dtdx=dFdx(vTex0);dtdy=dFdy(vTex0);
  geometricNormal=aeroSafeNormal(cross(dpdx,dpdy),n);
  if(dot(geometricNormal,n)<0.0)geometricNormal=-geometricNormal;
  n=aeroSafeNormal(vNormal,geometricNormal);
 }
 vec4 originalSample=uUseTexture!=0?texture2D(tex0,vTex0):vec4(1.0);
 float coverage=step(.985,originalSample.a*vColor.a);
 if(highSurface&&uAeroMaterialKind==2&&uUseTexture!=0&&(uHasNormalMap!=0||uAeroHasMicroNormal!=0)){
  float determinant=dtdx.x*dtdy.y-dtdx.y*dtdy.x;
  float derivativeArea=length(dtdx)*length(dtdy);
  if(abs(determinant)>max(derivativeArea*.0001,.000000000001)){
   vec3 tangent=(dpdx*dtdy.y-dpdy*dtdx.y)/determinant;
   vec3 rawBitangent=(dpdy*dtdx.x-dpdx*dtdy.x)/determinant;
   tangent-=n*dot(n,tangent);
   float tangentLength=dot(tangent,tangent);
   if(tangentLength>.00000001&&tangentLength<1.0e20){
    tangent*=inversesqrt(tangentLength);
    vec3 bitangent=cross(n,tangent)*(dot(cross(n,tangent),rawBitangent)<0.0?-1.0:1.0);
    vec3 detail=uHasNormalMap!=0?texture2D(uNormalMap,vTex0).xyz*2.0-1.0:vec3(0.0,0.0,1.0);
    vec3 mapped=aeroSafeNormal(tangent*detail.x+bitangent*detail.y+n*max(detail.z,.05),n);
    n=aeroSafeNormal(mapped+geometricNormal*max(.05-dot(mapped,geometricNormal),0.0),n);
    if(uAeroHasMicroNormal!=0&&(uAeroCharacterMaterial==1||uAeroCharacterMaterial==2)) {
     vec2 microUv=vTex0*4.0;
     float footprint=max(length(dFdx(microUv)),length(dFdy(microUv)));
     float detailFade=1.0-smoothstep(.2,.8,footprint);
     vec3 micro=texture2D(uAeroMicroNormal,microUv).xyz*2.0-1.0;
     vec3 microTangent=aeroSafeNormal(tangent-n*dot(n,tangent),vec3(0.0));
     vec3 microBitangent=cross(n,microTangent)*(dot(cross(n,tangent),rawBitangent)<0.0?-1.0:1.0);
     n=aeroSafeNormal(n+(microTangent*micro.x+microBitangent*micro.y)*(.25*detailFade),n);
    }
   }
  }
 }
 float wet=0.0;
 if(highSurface&&uAeroWorld!=0&&uAeroMaterialKind==0) {
  vec3 up=aeroSafeNormal(uUpEye,vec3(0.0,0.0,1.0));
  wet=clamp(uAeroWet,0.0,1.0)*smoothstep(.48,.93,dot(geometricNormal,up))*coverage;
  n=aeroSafeNormal(mix(n,geometricNormal,wet*.55),geometricNormal);
 }
 float reflectivity=uDualTextureMode==2||uDualTextureMode==4?clamp(uNativeMaterialEffect,0.0,1.0):0.0;
 float roughness=1.0;
 if(highSurface)roughness=aeroUltraRoughness(n,.28+reflectivity*.57+wet*.59,reflectivity,wet);
 vec2 uv=vTex0;
 float reliefStrength=0.0;
 vec3 reliefLight=vec3(0.0);
 bool worldRelief=uAeroMaterialKind==0&&coverage>.5&&uPrelightMode==0;
 if(uUseTexture!=0&&uHeightScale>.001&&(uUltraHigh==0||worldRelief)) {
  // Source-dependent relief: derive height from texture luminance.
  // Never change transparent edges, as that would pull alpha-tested cut-outs apart.
  vec4 sampleHeight=originalSample;
)GLSL";
inline constexpr char StorylandPortableAeroFragmentPart2[]=R"GLSL(  if(sampleHeight.a>.985) {
   if(uUltraHigh!=0) {
    float determinant=dtdx.x*dtdy.y-dtdx.y*dtdy.x;
    float derivativeArea=length(dtdx)*length(dtdy);
    if(abs(determinant)>max(derivativeArea*.0001,.000000000001)) {
     vec3 tangent=(dpdx*dtdy.y-dpdy*dtdx.y)/determinant;
     vec3 bitangent=(dpdy*dtdx.x-dpdx*dtdy.x)/determinant;
     tangent-=n*dot(n,tangent);
     bitangent-=n*dot(n,bitangent);
     if(dot(tangent,tangent)>.00000001&&dot(bitangent,bitangent)>.00000001) {
      vec3 tangentView=vec3(dot(view,aeroSafeNormal(tangent,vec3(1.0,0.0,0.0))),
          dot(view,aeroSafeNormal(bitangent,vec3(0.0,1.0,0.0))),dot(view,n));
      float grazingFade=smoothstep(.12,.35,tangentView.z);
      float footprint=max(length(dtdx),length(dtdy));
      float minificationFade=1.0-smoothstep(.025,.08,footprint);
      float reliefFade=grazingFade*minificationFade;
      // A fully faded or exactly head-on view has a zero UV step. In that
      // case every ray-march sample is identical and cannot move the UV.
      if(reliefFade>0.0&&dot(tangentView.xy,tangentView.xy)>0.0) {
       float layers=mix(24.0,12.0,clamp(tangentView.z,0.0,1.0));
       float layerStep=1.0/layers;
       vec2 uvStep=tangentView.xy/max(tangentView.z,.2)*uHeightScale*reliefFade*layerStep;
       vec2 currentUv=uv,previousUv=uv;
       float depth=0.0,previousHeight=1.0-dot(sampleHeight.rgb,vec3(.2126,.7152,.0722));
       float height=previousHeight;
       for(int layer=0;layer<24;layer++) {
        if(depth>=height)break;
        previousUv=currentUv;previousHeight=height;
        currentUv-=uvStep;
        depth+=layerStep;
        height=1.0-dot(texture2D(tex0,currentUv).rgb,vec3(.2126,.7152,.0722));
       }
       float after=height-depth;
       float before=previousHeight-depth+layerStep;
       float weight=clamp(after/min(after-before,-.000001),0.0,1.0);
       vec2 displaced=mix(currentUv,previousUv,weight);
       if(texture2D(tex0,displaced).a>.985) {
        uv=displaced;
        reliefStrength=reliefFade;
        vec3 sourceLight=aeroSafeNormal(uLightEye,vec3(0.0));
        reliefLight=vec3(dot(sourceLight,aeroSafeNormal(tangent,vec3(1.0,0.0,0.0))),
            dot(sourceLight,aeroSafeNormal(bitangent,vec3(0.0,1.0,0.0))),dot(sourceLight,geometricNormal));
       }
      }
     }
    }
   } else {
    float height=dot(sampleHeight.rgb,vec3(.2126,.7152,.0722));
    float oblique=(1.0-max(dot(n,view),0.0));
    uv+=normalize(vEye.xy+vec2(.001))*(.5-height)*uHeightScale*oblique;
   }
  }
 }
 vec4 sampled=uUseTexture!=0?texture2D(tex0,uv):vec4(1.0);
 if(uUltraHigh!=0)sampled.a=originalSample.a;
 vec3 environmentReflection=vec3(0.0);
 if(uUseTexture!=0&&uDualTextureMode==2){
  vec3 reflection=reflect(normalize(vEye+vec3(0.000001)),n);
  float denominator=2.0*sqrt(dot(reflection.xy,reflection.xy)+
      (reflection.z+1.0)*(reflection.z+1.0));
  vec2 uvEnvironment=clamp(reflection.xy/max(denominator,0.00001)+vec2(.5),0.0,1.0);
  vec4 environment=texture2D(tex1,uvEnvironment);
  vec3 reflected=environment.rgb*environment.a*clamp(uDualTextureStrength,0.0,1.0);
  if(uUltraHigh!=0)environmentReflection=reflected;
  else sampled.rgb+=reflected;
 }
 if(uUltraHigh!=0&&uDualTextureMode==4&&uEnvironmentFaceSize>0.0) {
  vec3 reflection=reflect(normalize(vEye+vec3(.000001)),n);
  vec2 atlasUv=aeroEnvironmentAtlasUv(reflection);
  vec4 environment=texture2D(tex1,atlasUv);
  vec4 filtered=aeroAmbientSkyBlur(atlasUv);
  float gloss=clamp(.12+max(.42,clamp(uNativeMaterialEffect,0.0,1.0))*.57,0.0,1.0);
  vec3 radiance=mix(environment.rgb*environment.a,filtered.rgb*filtered.a,1.0-gloss);
  environmentReflection=radiance*clamp(uDualTextureStrength,0.0,1.0);
 }
 vec3 light=uUltraHigh!=0?aeroSafeNormal(uLightEye,vec3(0.0)):normalize(uLightEye);
 float ndl=max(dot(n,light),0.0);
 float shadow=1.0;
 if(uShadowEnabled!=0&&ndl>.001&&vShadow.w>.0){
  vec3 coord=vShadow.xyz/vShadow.w*.5+.5;
  if(coord.x>.001&&coord.y>.001&&coord.x<.999&&coord.y<.999&&coord.z<.999){
   float visibility=0.0;
   float bias=.0015+uShadowTexel*(1.0-ndl)*.85;
   for(int y=-1;y<=1;++y){
    for(int x=-1;x<=1;++x){
     if(uLightingModel<2&&(x>0||y>0))continue;
     vec3 encoded=texture2D(uShadowMap,coord.xy+vec2(float(x),float(y))*uShadowTexel).rgb;
     float depth=dot(encoded,vec3(1.0,1.0/255.0,1.0/65025.0));
     visibility+=step(coord.z-bias,depth);
    }
   }
   shadow=.38+.62*(visibility/(uLightingModel<2?4.0:9.0));
  }
 }
 if(uActorShadowEnabled!=0&&ndl>.001&&vActorShadow.w>0.0){
  vec3 coord=vActorShadow.xyz/vActorShadow.w*.5+.5;
  if(coord.x>.002&&coord.y>.002&&coord.x<.998&&coord.y<.998&&coord.z>0.0&&coord.z<1.0){
   float visibility=0.0;
   float bias=.0016+.0018*(1.0-ndl);
   for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
    float depth=texture2D(uActorShadowMap,coord.xy+vec2(float(x),float(y))/256.0).r;
    visibility+=step(coord.z-bias,depth);
   }
   shadow*=.42+.58*(visibility/9.0);
  }
 }
 if(highSurface&&worldRelief&&reliefStrength>.001)
  shadow*=aeroUltraReliefVisibility(uv,reliefLight,reliefStrength);
 vec3 ambient=max(uAmbientColor,vec3(.018));
 ambient=max(ambient,uNightStrength*vec3(.07,.085,.128));
 float geometryAo=uGeometryAoEnabled!=0?clamp(vGeometryAo,0.0,1.0):1.0;
 vec3 color=sampled.rgb*vColor.rgb*(ambient*geometryAo+uDirectionalColor*(ndl*shadow*.82+.10));
 if(highSurface) {
  vec3 albedo=sampled.rgb*vColor.rgb;
  color=albedo*(ambient*geometryAo+uDirectionalColor*.10)+
      uDirectionalColor*aeroUltraDirect(albedo,n,view,light,roughness,coverage)*(shadow*.82);
 }
 if(uUltraHigh!=0&&uDualTextureMode==4&&uEnvironmentFaceSize>0.0)
  color+=sampled.rgb*vColor.rgb*aeroSceneProbeDiffuse(n)*(.16*geometryAo);
 // UV direction is a conservative approximation when a hair strand map is absent.
 if(highSurface&&uAeroMaterialKind==2&&uAeroCharacterMaterial==3&&uUseTexture!=0) {
  float determinant=dtdx.x*dtdy.y-dtdx.y*dtdy.x;
  float derivativeArea=length(dtdx)*length(dtdy);
  vec3 halfVector=light+view;
  float halfLengthSquared=dot(halfVector,halfVector);
  if(abs(determinant)>max(derivativeArea*.0001,.000000000001)&&halfLengthSquared>1e-8&&ndl>0.0) {
   vec3 tangent=(dpdx*dtdy.y-dpdy*dtdx.y)/determinant;
   tangent-=n*dot(n,tangent);
   if(dot(tangent,tangent)>.00000001) {
    tangent=aeroSafeNormal(tangent,vec3(0.0));
    halfVector*=inversesqrt(halfLengthSquared);
    float along=clamp(dot(tangent,halfVector),-1.0,1.0);
    float strandLobe=pow(sqrt(max(1.0-along*along,0.0)),48.0);
    color+=uDirectionalColor*strandLobe*(.12*clamp(sampled.a*vColor.a,0.0,1.0))*ndl*shadow;
   }
  }
 }
 vec3 localLight=vec3(0.0);
 for(int index=0;index<8;++index) {
  if(index>=uEmissionPointCount)break;
  vec3 delta=uEmissionPointPosition[index]-vEye;
  float radius=max(uEmissionPointRange[index],.001);
  float distanceSquared=dot(delta,delta);
  if(distanceSquared>=radius*radius)continue;
  float distance=sqrt(distanceSquared);
  float attenuation=max(1.0-distance/radius,0.0);
  vec3 direction=delta/max(distance,.001);
  float diffuse=max(dot(n,direction),0.0);
  if(highSurface) {
   localLight+=uEmissionPointColor[index]*aeroUltraDirect(sampled.rgb*vColor.rgb,n,view,direction,
       roughness,coverage)*(attenuation*attenuation);
  } else localLight+=sampled.rgb*vColor.rgb*uEmissionPointColor[index]*(diffuse*attenuation*attenuation);
  if(!highSurface&&uUltraHigh!=0&&uLightingModel==2&&sampled.a>.985&&diffuse>0.0) {
   vec3 halfVector=direction+view;
   if(dot(halfVector,halfVector)>.000001) {
    float specular=pow(max(dot(n,normalize(halfVector)),0.0),56.0);
    localLight+=uEmissionPointColor[index]*(specular*.22*attenuation*attenuation);
   }
  }
 }
 color=aeroCompositeLocalLight(color,localLight);
 if(uLightingModel>0&&!highSurface) {
  float phong=pow(max(dot(reflect(-light,n),view),0.0),36.0);
  vec3 halfVector=uUltraHigh!=0?aeroSafeNormal(light+view,vec3(0.0)):normalize(light+view);
  float blinn=pow(max(dot(n,halfVector),0.0),56.0);
  float specular=uLightingModel==1?phong:blinn;
  float fresnel=pow(1.0-max(dot(n,view),0.0),5.0);
  color+=uDirectionalColor*(specular*.31*shadow+fresnel*.022)*step(.98,sampled.a);
 }
 color+=environmentReflection;
 float emissive=clamp(uEmissiveStrength,0.0,1.1);
 if(emissive>0.0) {
  float lamp=pow(max(max(sampled.r,sampled.g),sampled.b),1.0);
  color+=sampled.rgb*emissive*(.38+.62*lamp);
 }
 float fog=smoothstep(uFogStart,max(uFogStart+.001,uFarClip),length(vEye));
 color=mix(color,uFogColor,fog);
 if(uMafia2Tone>.5) {
  float luminance=dot(color,vec3(.2126,.7152,.0722));
  vec3 vintage=mix(vec3(luminance),color,.73)*vec3(1.06,1.01,.92);
  color=mix(color,vintage,.65);
  color=color/(color+vec3(.42));
  color=pow(clamp(color*1.36,0.0,1.0),vec3(.92));
 }
 if(uIvTone>0.5&&uPrelightMode!=1) {
  vec3 film=max(color,vec3(0.0));
  float luminance=dot(film,vec3(.2126,.7152,.0722));
  film=mix(film,vec3(luminance),clamp(uIvParams.x,0.0,1.0)*.45);
  film*=mix(vec3(1.0),clamp(uIvTint,vec3(.65),vec3(1.35)),.35);
  film=max((film-vec3(.5))*clamp(uIvParams.y,.75,1.25)+vec3(.5),vec3(0.0));
  film=pow(clamp(film,0.0,1.0),vec3(1.0/max(uIvParams.z,.65)));
  color=mix(color,film,.65);
 }
 if(uChristmasNeutralAmount>0.0&&uPrelightMode==0&&(uRenderMode==0||uRenderMode==2)) {
  vec3 finalColor=clamp(color,0.0,1.0);
  float luminance=dot(finalColor,vec3(.2126,.7152,.0722));
  color=mix(finalColor,vec3(luminance),clamp(uChristmasNeutralAmount,0.0,1.0));
 }
 gl_FragColor=vec4(clamp(color,0.0,1.0),sampled.a*vColor.a);
})GLSL";
inline const std::string StorylandPortableAeroFragmentStorage =
    std::string(StorylandPortableAeroFragmentPart1) + StorylandPortableAeroFragmentPart2;
inline const char* const StorylandPortableAeroFragment = StorylandPortableAeroFragmentStorage.c_str();

inline constexpr const char* StorylandPortableShadowVertex=R"GLSL(#version 120
varying vec2 vShadowUv;
varying float vShadowAlpha;
void main() {
 gl_Position=gl_ModelViewProjectionMatrix*gl_Vertex;
 vShadowUv=gl_MultiTexCoord0.xy;
 vShadowAlpha=gl_Color.a;
}
)GLSL";

inline constexpr const char* StorylandPortableShadowFragment=R"GLSL(#version 120
uniform sampler2D tex0;
uniform int uUseTexture;
varying vec2 vShadowUv;
varying float vShadowAlpha;
void main() {
 float alpha=vShadowAlpha*(uUseTexture!=0?texture2D(tex0,vShadowUv).a:1.0);
 if(alpha<=.5)discard;
 float depth=min(gl_FragCoord.z,.999999);
 vec3 encoded=fract(depth*vec3(1.0,255.0,65025.0));
 encoded.xy-=encoded.yz/255.0;
 gl_FragColor=vec4(encoded,1.0);
}
)GLSL";

inline constexpr const char* StorylandPortableWaterVertex=R"GLSL(#version 120
uniform float time,wind,lavaUltra;
varying vec3 worldPosition,eyePosition;
float waveHeight(vec2 p) {
 float strength=clamp(wind,0.0,1.0);
 return (.035+.080*strength)*sin(dot(p,vec2(.095,.034))+time*.72)
      + (.026+.048*strength)*sin(dot(p,vec2(-.041,.108))+time*.91+1.7)
      + (.070+.070*strength)*sin(dot(p,vec2(.018,.011))+time*.31+.9)
      + (.055+.050*strength)*sin(dot(p,vec2(-.013,.021))+time*.24+2.6);
}
void main() {
 vec4 point=gl_Vertex;
 point.z+=waveHeight(point.xy)*mix(1.0,.28,clamp(lavaUltra,0.0,1.0));
 worldPosition=point.xyz;
 eyePosition=(gl_ModelViewMatrix*point).xyz;
 gl_Position=gl_ModelViewProjectionMatrix*point;
})GLSL";

inline constexpr const char* StorylandPortableWaterFragment=R"GLSL(#version 120
uniform sampler2D waterTexture,reactionTexture;
uniform int textured,reactionEnabled;
uniform int ultraHigh,sceneAvailable;
uniform int halloweenSeabedGlow;
uniform sampler2D sceneColor,sceneDepth;
uniform mat4 inverseProjection,worldToEye;
uniform vec4 sceneViewport;
uniform float worldPerEye;
uniform float time,wind,fogStart,fogEnd,rain,sunVisibility,moonVisibility,lavaMode,lavaEmission,lavaUltra;
uniform vec3 cameraPosition,skyHorizon,skyZenith,skyLower,sunDirection,sunColor,moonDirection,moonColor,fogColor;
uniform int localLightCount;
uniform vec3 localLightPosition[8],localLightColor[8];
uniform float localLightRadius[8];
uniform vec3 reactionOrigin,reactionInvExtent,reactionTexel;
varying vec3 worldPosition,eyePosition;
// Independent implementation of the neutral PS_WaterReflectionMap_d11155ae contract.
struct AeroWaterReflectionTargets {
 vec4 target0;
 vec4 target1;
 vec4 target2;
};
float aeroWaterReflectionWeight(vec3 direction,vec3 normal) {
 float q=clamp(1.0+dot(normalize(direction),normalize(normal)),0.0,1.0);
 float squared=q*q;
 float fourth=squared*squared;
 return clamp((.98*q)*fourth+.02,0.0,1.0);
}
vec2 aeroWaterReflectionCoordinates(vec3 direction,vec3 normal) {
 vec3 incident=normalize(direction);
 vec3 unitNormal=normalize(normal);
 vec3 reflected=incident-2.0*dot(incident,unitNormal)*unitNormal;
 vec3 projectedDirection=normalize(reflected);
 return vec2(.5)+.5*projectedDirection.xy/(abs(projectedDirection.z)+1.0);
}
AeroWaterReflectionTargets aeroWaterReflectionKernel(vec3 direction,vec3 normal,vec3 baseSample,
                                                     vec3 environmentSample,float rgbScale,float packedScalar) {
 float weight=aeroWaterReflectionWeight(direction,normal);
 vec3 base=.3*baseSample;
 vec3 reflection=normalize(rgbScale*environmentSample);
 AeroWaterReflectionTargets result;
 result.target0=vec4(base+weight*(reflection-base),0.0);
 result.target1=vec4(clamp(.5+.5*normalize(normal),0.0,1.0),floor(15.0*packedScalar)*(16.0/255.0));
 result.target2=vec4(0.0);
 return result;
}
vec3 aeroWaterParaboloidSky(vec2 uv) {
 // Aero supplies an upper-hemisphere timecycle map; the source t275 image is unknown.
 vec2 projected=uv*2.0-1.0;
 float squared=dot(projected,projected);
 vec3 direction=vec3(2.0*projected,1.0-squared)/(1.0+squared);
 vec3 upper=mix(skyHorizon,skyZenith,smoothstep(0.0,1.0,direction.z));
 vec3 lower=mix(skyHorizon,skyLower,smoothstep(0.0,.65,-direction.z));
 return mix(lower,upper,smoothstep(-.12,.14,direction.z));
}
vec3 aeroWaterDefinedDirection(vec3 value,vec3 fallback) {
 float squared=dot(value,value);
 return squared>.00000001?value*inversesqrt(squared):fallback;
}
// A bounded microfacet highlight keeps the sun and moon reflections coherent
// as the wind broadens the surface instead of using two unrelated lobes.
float aeroWaterMicrofacetGlint(vec3 normal,vec3 view,vec3 light,float roughness) {
 float nDotV=max(dot(normal,view),0.0);
 float nDotL=max(dot(normal,light),0.0);
 if(nDotV<=.0001||nDotL<=.0001)return 0.0;
 vec3 halfway=aeroWaterDefinedDirection(view+light,normal);
 float nDotH=max(dot(normal,halfway),0.0);
 float vDotH=max(dot(view,halfway),0.0);
 float alpha=roughness*roughness;
 float alphaSquared=alpha*alpha;
 float denominator=nDotH*nDotH*(alphaSquared-1.0)+1.0;
 float distribution=alphaSquared/(3.14159265*max(denominator*denominator,.000001));
 float k=(roughness+1.0)*(roughness+1.0)*.125;
 float viewMask=nDotV/(nDotV*(1.0-k)+k);
 float lightMask=nDotL/(nDotL*(1.0-k)+k);
 float grazing=1.0-vDotH;
 float grazingSquared=grazing*grazing;
 float fresnel=.02+.98*grazingSquared*grazingSquared*grazing;
 return min(distribution*viewMask*lightMask*fresnel/(4.0*nDotV),1.5);
}
vec3 aeroWaterReflectionAdapter(vec3 direction,vec3 normal,vec3 materialSample,vec3 litBody,
                                out float weight,out vec3 absorbedBody) {
 vec3 incident=aeroWaterDefinedDirection(direction,vec3(0.0,0.0,-1.0));
 vec3 unitNormal=aeroWaterDefinedDirection(normal,vec3(0.0,0.0,1.0));
 vec2 nativeUv=aeroWaterReflectionCoordinates(incident,unitNormal);
 vec3 skySample=max(aeroWaterParaboloidSky(nativeUv),vec3(0.0));
 float skyMagnitude=length(skySample);
 vec3 definedSample=skyMagnitude>.000001?skySample:vec3(1.0);
 AeroWaterReflectionTargets converted=aeroWaterReflectionKernel(incident,unitNormal,
     materialSample,definedSample,1.0,0.0);
 weight=aeroWaterReflectionWeight(incident,unitNormal);
 vec3 unlitBase=.3*materialSample;
 // The extracted reflection kernel's .3 factor belongs to its unlit base
 // sample. Applying it a second time to Aero's already lit sea body made
 // top-down water nearly black whenever no scene depth was available.
 absorbedBody=.8*litBody;
 // Native normalized RGB is a material response; Aero supplies lighting energy.
 return absorbedBody*(1.0-weight)+
     (converted.target0.rgb-unlitBase*(1.0-weight))*skyMagnitude;
}
vec2 slope(vec2 p) {
 float strength=clamp(wind,0.0,1.0);
 vec2 result=(.035+.080*strength)*vec2(.095,.034)*cos(dot(p,vec2(.095,.034))+time*.72);
 result+=(.026+.048*strength)*vec2(-.041,.108)*cos(dot(p,vec2(-.041,.108))+time*.91+1.7);
 result+=(.070+.070*strength)*vec2(.018,.011)*cos(dot(p,vec2(.018,.011))+time*.31+.9);
 result+=(.055+.050*strength)*vec2(-.013,.021)*cos(dot(p,vec2(-.013,.021))+time*.24+2.6);
 result+=vec2(.034*cos(dot(p,vec2(.37,.18))+time*1.7),
              .028*cos(dot(p,vec2(-.17,.44))-time*1.31))*(.28+.72*strength);
 result+=vec2(.015*cos(dot(p,vec2(.93,-.71))+time*2.2),
              .019*cos(dot(p,vec2(-.68,-.95))+time*1.8))*(.25+.75*strength);
 if(ultraHigh!=0) {
  float distance=length(cameraPosition-worldPosition);
  float fineDetail=1.0-smoothstep(18.0,65.0,distance);
  result+=fineDetail*(.30+.70*strength)*(
      vec2(1.61,.87)*.009*cos(dot(p,vec2(1.61,.87))+time*2.65)
     +vec2(-1.28,1.93)*.007*cos(dot(p,vec2(-1.28,1.93))-time*3.12)
     +vec2(3.47,-2.19)*.0025*cos(dot(p,vec2(3.47,-2.19))+time*4.31));
 }
 return result;
}
bool scenePosition(vec2 uv,out vec3 position) {
 float depth=texture2D(sceneDepth,uv).r;
 if(depth>=.999995||depth<=0.0)return false;
 vec4 projected=inverseProjection*vec4(uv*2.0-1.0,depth*2.0-1.0,1.0);
 if(abs(projected.w)<.000001)return false;
 position=projected.xyz/projected.w;
 return position.z<eyePosition.z-.025/max(worldPerEye,.0001);
}
vec3 react(vec2 p) {
 if(reactionEnabled==0)return vec3(0.0);
 vec2 uv=(p-reactionOrigin.xy)*reactionInvExtent.xy+reactionTexel.xy*.5;
 if(uv.x<=.015||uv.y<=.015||uv.x>=.985||uv.y>=.985)return vec3(0.0);
 float center=(texture2D(reactionTexture,uv).r*255.0-128.0)/127.0;
 float dx=texture2D(reactionTexture,uv+vec2(reactionTexel.x,0)).r
         -texture2D(reactionTexture,uv-vec2(reactionTexel.x,0)).r;
 float dy=texture2D(reactionTexture,uv+vec2(0,reactionTexel.y)).r
         -texture2D(reactionTexture,uv-vec2(0,reactionTexel.y)).r;
 return vec3(center,dx,dy)*vec3(1.0,255.0/127.0,255.0/127.0);
}
void main() {
 vec2 p=worldPosition.xy;
 vec3 reaction=react(p);
 vec2 waves=slope(p)+reaction.yz*.65;
 waves+=rain*.012*vec2(cos(dot(p,vec2(1.73,-1.29))+time*5.2),
                        cos(dot(p,vec2(-2.01,-1.54))-time*4.6));
 vec3 n=normalize(vec3(-waves,1));
 vec3 v=ultraHigh!=0?aeroWaterDefinedDirection(cameraPosition-worldPosition,vec3(0.0,0.0,1.0)):
     normalize(cameraPosition-worldPosition);
 if(v.z<0.0)n=-n;
 float fresnel=.02+.98*pow(1.0-max(dot(n,v),0.0),5.0);
 vec3 reflected=reflect(-v,n);
 vec3 sky=mix(skyHorizon,skyZenith,smoothstep(0.0,1.0,reflected.z));
 vec3 lower=mix(skyHorizon,skyLower,smoothstep(0.0,.65,-reflected.z));
 vec3 environment=mix(lower,sky,smoothstep(-.12,.14,reflected.z));
 vec3 detail=vec3(.5);
 if(textured!=0) {
  detail=texture2D(waterTexture,p*.028+time*vec2(.0042,.0029)).rgb*.48;
  detail+=texture2D(waterTexture,vec2(dot(p,vec2(.0211,.0174)),dot(p,vec2(-.0174,.0211)))
                  +time*vec2(-.0025,.0036)).rgb*.32;
  detail+=texture2D(waterTexture,vec2(dot(p,vec2(.0487,-.0196)),dot(p,vec2(.0196,.0487)))
                  +time*vec2(.0017,-.0021)).rgb*.20;
 }
 vec3 ambient=max(.055*skyZenith+.085*skyHorizon,vec3(.01));
 vec3 body=ambient*vec3(.50,1.02,.88)*(.7+dot(detail,vec3(.16,.28,.10)));
 body=mix(body,skyLower*.23,clamp(rain*.36,0.0,.36));
 // Water colour is independent of whether a local interaction texture exists.
 // In the viewer there is no player reaction texture, but the sea should use
 // the same daylight body as the in-game Ultra High surface.
 if(reactionEnabled!=0||ultraHigh!=0) {
  float daylight=smoothstep(.08,.65,sunVisibility)*(1.0-.65*rain);
  body=mix(body,vec3(.025,.34,.31)*(.8+dot(detail,vec3(.10,.15,.05))),daylight*.72);
 }
 vec3 color=mix(body,environment,clamp(.12+fresnel*.85,0.0,1.0));
 if(ultraHigh!=0&&lavaMode<.5&&v.z>=0.0) {
  vec3 absorbedBody;
  color=aeroWaterReflectionAdapter(-v,n,detail,body,fresnel,absorbedBody);
  body=absorbedBody;
 }
 bool sceneComposite=false;
 float shorelineFoam=0.0;
 if(ultraHigh!=0&&sceneAvailable!=0&&lavaMode<.5&&v.z>=0.0) {
  vec2 uv=(gl_FragCoord.xy-sceneViewport.xy)/max(sceneViewport.zw,vec2(1.0));
  vec3 behind;
  if(scenePosition(uv,behind)) {
   float thickness=clamp(length(behind-eyePosition)*worldPerEye,0.0,60.0);
   vec3 eyeNormal=normalize(mat3(worldToEye)*n);
   float border=min(min(uv.x,1.0-uv.x),min(uv.y,1.0-uv.y));
   float edgeFade=smoothstep(0.0,.045,border);
   float distortion=(1.0-exp(-thickness*.22))*.018*edgeFade;
   vec2 refractedUv=uv+eyeNormal.xy*distortion;
   vec2 pixel=.5/max(sceneViewport.zw,vec2(1.0));
   bool inside=all(greaterThanEqual(refractedUv,pixel))&&
       all(lessThanEqual(refractedUv,vec2(1.0)-pixel));
   vec3 refractedPosition;
   if(inside&&scenePosition(refractedUv,refractedPosition)&&
       dot(refractedPosition-eyePosition,eyeNormal)<-.01/max(worldPerEye,.0001)) {
    uv=refractedUv;
    thickness=clamp(length(refractedPosition-eyePosition)*worldPerEye,0.0,60.0);
   }
   vec3 transmission=exp(-vec3(.105,.047,.035)*thickness);
   vec3 underwaterScene=texture2D(sceneColor,uv).rgb;
   // Existing scene depth provides water thickness without another texture
   // lookup. Fade foam at both ends to avoid outlining every submerged edge.
   float shallow=smoothstep(.015,.12,thickness)*(1.0-smoothstep(.25,1.0,thickness));
   float foamPattern=smoothstep(.38,.72,dot(detail,vec3(.30,.50,.20))+
       .12*sin(dot(p,vec2(.43,.29))+time*.65));
   shorelineFoam=shallow*foamPattern*(.10+.08*clamp(wind+rain,0.0,1.0));
   if(halloweenSeabedGlow!=0) {
    vec2 pixelStep=1.0/max(sceneViewport.zw,vec2(1.0));
    vec3 floorCenter,floorRight,floorAbove;
    if(scenePosition(uv,floorCenter)&&scenePosition(uv+vec2(pixelStep.x,0.0),floorRight)&&
       scenePosition(uv+vec2(0.0,pixelStep.y),floorAbove)) {
     vec3 surfaceNormal=cross(floorRight-floorCenter,floorAbove-floorCenter);
     float normalLength=length(surfaceNormal);
     vec3 up=normalize(mat3(worldToEye)*vec3(0.0,0.0,1.0));
     float horizontal=normalLength>.000001?abs(dot(surfaceNormal/normalLength,up)):0.0;
     underwaterScene+=vec3(.018,.065,.010)*smoothstep(.65,.93,horizontal)*
        (1.0-exp(-thickness*.3));
    }
   }
   color+=(1.0-fresnel)*transmission*(underwaterScene-body);
   sceneComposite=true;
  }
 }
 vec3 light=aeroWaterDefinedDirection(sunDirection,vec3(0.0,0.0,1.0));
 vec3 moonLight=aeroWaterDefinedDirection(moonDirection,vec3(0.0,0.0,1.0));
 if(ultraHigh!=0&&lavaMode<.5&&v.z>=0.0) {
  float roughness=mix(.10,.29,clamp(max(wind,rain),0.0,1.0));
  color+=sunColor*aeroWaterMicrofacetGlint(n,v,light,roughness)*sunVisibility;
  color+=moonColor*aeroWaterMicrofacetGlint(n,v,moonLight,roughness)*moonVisibility*.75;
  vec3 foamLight=max(.48*skyHorizon+.22*skyZenith,vec3(.025));
  color=mix(color,foamLight,shorelineFoam);
 } else {
  vec3 h=normalize(light+v);
  float ndh=max(dot(n,h),0.0);
  color+=sunColor*(pow(ndh,mix(240.0,65.0,max(wind,rain)))*1.22+
                   pow(ndh,mix(46.0,18.0,max(wind,rain)))*.14)*max(light.z,0.0)*sunVisibility;
  vec3 moonHalf=normalize(moonLight+v);
  float moonNdh=max(dot(n,moonHalf),0.0);
  color+=moonColor*(pow(moonNdh,mix(200.0,55.0,max(wind,rain)))*.75+
                    pow(moonNdh,mix(40.0,16.0,max(wind,rain)))*.10)*
                    max(moonLight.z,0.0)*moonVisibility;
 }
 vec3 localLighting=vec3(0.0);
 for(int index=0;index<8;++index) {
  if(index>=localLightCount)break;
  vec3 delta=localLightPosition[index]-worldPosition;
  float radius=max(localLightRadius[index],.001);
  float distanceSquared=dot(delta,delta);
  if(distanceSquared>=radius*radius)continue;
  float distance=sqrt(max(distanceSquared,.000001));
  vec3 direction=delta/distance;
  float attenuation=max(1.0-distance/radius,0.0);
  float diffuse=max(dot(n,direction),0.0);
  vec3 halfVector=direction+v;
  float specular=dot(halfVector,halfVector)>.000001?
      pow(max(dot(n,normalize(halfVector)),0.0),32.0):0.0;
  localLighting+=max(localLightColor[index],vec3(0.0))*attenuation*attenuation*
      (diffuse*.25+specular*.18);
 }
 // The light belongs to the surface, not an opaque screen-space wash. Keep
 // alpha unchanged and bound the added radiance when several lamps overlap.
 color+=min(localLighting,vec3(.55))*(vec3(1.0)-clamp(color,0.0,1.0));
 color+=abs(reaction.x)*.075*mix(vec3(.22,.42,.45),skyHorizon,.45);
 if(lavaMode>.5) {
  float veins=.5+.5*sin(p.x*.31+sin(p.y*.18-time*.23)*2.0+time*.42)*cos(p.y*.27-time*.31);
  float hot=smoothstep(.48,.86,veins);
  color=mix(vec3(.20,.012,.003),vec3(.95,.22,.012),hot)*(1.0+.16*lavaEmission);
  if(lavaUltra>.5) {
   vec2 flow=p*.11+vec2(time*.018,-time*.013);
   float crust=sin(flow.x+1.4*sin(flow.y*.7))*cos(flow.y+sin(flow.x*.6));
   float fissure=1.0-smoothstep(.045,.16,abs(crust));
   float turbulence=.5+.5*sin(flow.x*4.1+time*.22)*sin(flow.y*3.7-time*.19);
   vec3 rock=mix(vec3(.095,.006,.002),vec3(.29,.025,.003),turbulence);
   vec3 molten=mix(vec3(.85,.065,.002),vec3(1.35,.43,.025),turbulence);
   color=mix(rock,molten,fissure);
  }
 }
 float fog=smoothstep(fogStart,max(fogStart+.001,fogEnd),length(eyePosition));
 float alpha=clamp(.84+fresnel*.13,0.0,.98);
 if(reactionEnabled!=0) {
  alpha=mix(.38,.88,fresnel);
  if(v.z<0.0)alpha=max(alpha,.78);
  alpha=mix(alpha,1.0,fog);
 }
 if(lavaMode>.5)alpha=1.0;
 if(sceneComposite)alpha=1.0;
 gl_FragColor=vec4(clamp(mix(color,fogColor,fog),0.0,1.0),alpha);
})GLSL";
