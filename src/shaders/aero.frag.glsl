#version 120
uniform vec3 uEnvironmentViewRight;
uniform vec3 uEnvironmentViewUp;
uniform vec3 uEnvironmentViewBack;
uniform float uEnvironmentFaceSize;
vec2 vehicleEnvironmentAtlasUv(vec3 eyeDirection) {
    vec3 d = uEnvironmentViewRight * eyeDirection.x +
        uEnvironmentViewUp * eyeDirection.y + uEnvironmentViewBack * eyeDirection.z;
    vec3 a = abs(d);
    vec2 faceUv;
    float face;
    if (a.x >= a.y && a.x >= a.z) {
        face = d.x >= 0.0 ? 0.0 : 1.0;
        faceUv = vec2(d.x >= 0.0 ? -d.z : d.z, -d.y) / max(a.x, 0.00001);
    } else if (a.y >= a.z) {
        face = d.y >= 0.0 ? 2.0 : 3.0;
        faceUv = vec2(d.x, d.y >= 0.0 ? d.z : -d.z) / max(a.y, 0.00001);
    } else {
        face = d.z >= 0.0 ? 4.0 : 5.0;
        faceUv = vec2(d.z >= 0.0 ? d.x : -d.x, -d.y) / max(a.z, 0.00001);
    }
    float inset = 0.5 / max(uEnvironmentFaceSize, 1.0);
    faceUv = clamp(faceUv * 0.5 + vec2(0.5), vec2(inset), vec2(1.0 - inset));
    return (vec2(mod(face, 3.0), floor(face / 3.0)) + faceUv) / vec2(3.0, 2.0);
}
// Aero: OpenGL port of reLCS v6.9.45 world AO and sun-shadow receiving.
// Native depth textures replace reLCS's D3D9 RGB24 packing/half-texel offset.
uniform sampler2D tex0,tex1,uShadowMap,uActorShadowMap;
uniform vec3 uDitherTexel;
uniform int uUseTexture,uPrelightMode,uDualTextureMode,uDualTextureUvSet,uShadowReady;
uniform int uRenderMode;
uniform float uChristmasNeutralAmount;
uniform vec3 uDualTextureScale,uAmbientColor,uDirectionalColor,uFogColor,uLightEye;
uniform vec3 uAeroSkyTop,uAeroSkyHorizon,uAeroSkyGround,uAeroSunColor;
uniform float uShadowTexel;
uniform float uDualTextureStrength,uFogStart,uFarClip,uAoStrength,uGloss;
uniform int uDeferred,uUltraHigh,uForwardReflections,uAeroMaterialKind;
uniform sampler2D uReflectionScene,uReflectionNormal,uReflectionPosition;
uniform mat4 uReflectionProjection;
uniform vec3 uReflectionParameters,uReflectionViewport;
uniform float uAeroSurface,uNativeMaterialEffect,uSunVisibility;
uniform float uHeightScale,uEmissiveStrength,uMoonVisibility,uMafia2Tone;
uniform float uIvTone;
uniform vec3 uIvTint,uIvParams;
uniform int uAeroWorld,uShadowWide,uActorShadowEnabled,uGeometryAoEnabled;
// @aero_light@
// Project the existing six-face scene probe into first-order spherical
// harmonics. The six face centres form a low-cost directional quadrature;
// the 1/3 factors include the Lambertian cosine convolution.
vec3 aeroSceneProbeDiffuse(vec3 eyeNormal){
 vec3 direction=uEnvironmentViewRight*eyeNormal.x+
     uEnvironmentViewUp*eyeNormal.y+uEnvironmentViewBack*eyeNormal.z;
 float directionLength=dot(direction,direction);
 direction=directionLength>1e-8&&directionLength<1e20?
     direction*inversesqrt(directionLength):vec3(0.0,0.0,1.0);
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
varying vec4 vColor,vShadow,vTangent,vActorShadow;
uniform int uMikkTangent;
varying vec2 vTex0,vTex1;
varying vec3 vEye,vNormal;
varying float vGeometryAo;
uniform sampler2D uNormalMap,uAeroMicroNormal;
uniform int uHasNormalMap,uAeroHasMicroNormal,uVertexNormal;

float aeroReliefVisibility(vec2 uv,vec3 light,vec3 normal,vec3 tangent,vec3 bitangent,float strength){
 vec3 direction=vec3(dot(light,tangent),dot(light,bitangent),dot(light,normal));
 if(direction.z<=.08||strength<=.001)return 1.0;
 float height=texture2D(uNormalMap,uv).a;
 vec2 stepUv=direction.xy/max(direction.z,.3)*uHeightScale*.2;
 float occlusion=0.0;
 for(int tap=1;tap<=4;tap++){
  vec2 at=uv+stepUv*float(tap);
  float opaque=step(.985,texture2D(tex0,at).a);
  float blocker=texture2D(uNormalMap,at).a-height-float(tap)*.2;
  occlusion=max(occlusion,smoothstep(.025,.13,blocker)*opaque);
 }
 return 1.0-.5*occlusion*strength*smoothstep(.08,.3,direction.z);
}

// Independently implemented from the decoded AmbientMapSkyBlur H/V behavior.
// Aero maps each native array layer to one face of its level-zero 3-by-2 atlas.
vec4 aeroAmbientSkyTexel(vec2 face,vec2 pixel,float size){
 vec2 coordinate=face*size+clamp(pixel,vec2(0.0),vec2(size-1.0));
 return texture2D(tex1,(coordinate+.5)/(vec2(3.0,2.0)*size));
}
vec4 aeroAmbientSkyHorizontal(vec2 face,vec2 pixel,float size){
 vec4 center=aeroAmbientSkyTexel(face,pixel,size);
 vec4 minus=aeroAmbientSkyTexel(face,pixel-vec2(1.0,0.0),size);
 vec4 plus=aeroAmbientSkyTexel(face,pixel+vec2(1.0,0.0),size);
 return (minus+plus)*.25+center*.5;
}
vec4 aeroAmbientSkyBlur(vec2 atlasUv){
 float size=max(floor(uEnvironmentFaceSize+.5),1.0);
 // Linear base-level sampling reconstructs the filtered texels continuously.
 vec2 atlasPixel=atlasUv*vec2(3.0,2.0)*size-.5;
 vec2 face=clamp(floor(atlasUv*vec2(3.0,2.0)),vec2(0.0),vec2(2.0,1.0));
 vec2 pixel=atlasPixel-face*size;
 vec4 center=aeroAmbientSkyHorizontal(face,pixel,size);
 vec4 minus=aeroAmbientSkyHorizontal(face,pixel-vec2(0.0,1.0),size);
 vec4 plus=aeroAmbientSkyHorizontal(face,pixel+vec2(0.0,1.0),size);
 return (minus+plus)*.25+center*.5;
}
float shadow(float ndl){
 if(uShadowReady==0||vShadow.w<=0.0||ndl<=0.0)return 1.0;
 vec3 p=vShadow.xyz/vShadow.w*0.5+0.5;
 if(any(lessThan(p,vec3(0.0)))||any(greaterThan(p,vec3(1.0))))return 1.0;

 // Work out the receiver slope in shadow UV. Each tap checks its own depth.
 vec3 dx=dFdx(p),dy=dFdy(p);
 float det=dx.x*dy.y-dx.y*dy.x;
 vec2 plane=vec2(0.0);
 if(abs(det)>1e-12)plane=vec2(dx.z*dy.y-dy.z*dx.y,dy.z*dx.x-dx.z*dy.x)/det;
 plane=clamp(plane,vec2(-.65),vec2(.65));
 float slope=sqrt(max(1.0-ndl*ndl,0.0))/max(ndl,.16);
 float bias=uShadowTexel*(.16+.16*min(slope,3.0));
 vec2 pixel=p.xy/uShadowTexel-.5;
 vec2 center=(floor(pixel)+.5)*uShadowTexel;
 vec2 fraction=fract(pixel);
 float lit=0.0;
 float totalWeight=0.0;
 if(uUltraHigh!=0){
  for(int y=-2;y<=2;y++)for(int x=-2;x<=2;x++){
   vec2 tap=vec2(float(x),float(y));
   vec2 offset=center+tap*uShadowTexel-p.xy;
   vec2 weight=max(vec2(0.0),vec2(2.5)-abs(tap-fraction));
   float w=weight.x*weight.y;
   float depth=texture2D(uShadowMap,p.xy+offset).r;
   lit+=w*step(p.z+dot(plane,offset)-bias,depth);
   totalWeight+=w;
  }
 }else for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
  if(uShadowWide==0&&(x<0||y<0))continue;
  vec2 tap=vec2(float(x),float(y));
  vec2 offset=center+tap*uShadowTexel-p.xy;
  vec2 weight=uShadowWide==0?1.0-abs(tap-fraction):
      max(vec2(0.0),vec2(1.5)-abs(tap-fraction));
  float w=weight.x*weight.y;
  float depth=texture2D(uShadowMap,p.xy+offset).r;
  lit+=w*step(p.z+dot(plane,offset)-bias,depth);
  totalWeight+=w;
 }
 float edge=max(abs(p.x-.5),abs(p.y-.5))*2.0;
 float coverage=lit/max(totalWeight,.001);
 return 1.0-(1.0-coverage)*.84*(1.0-smoothstep(.80,.99,edge))*max(uSunVisibility,uMoonVisibility*.8);
}

float actorShadow(float ndl){
 if(uActorShadowEnabled==0||vActorShadow.w<=0.0||ndl<=.001)return 1.0;
 vec3 p=vActorShadow.xyz/vActorShadow.w*.5+.5;
 if(any(lessThan(p,vec3(.002)))||any(greaterThan(p,vec3(.998))))return 1.0;
 float bias=.0016+.0018*(1.0-ndl);
 float visibility=0.0;
 for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++)
  visibility+=step(p.z-bias,texture2D(uActorShadowMap,p.xy+vec2(float(x),float(y))/256.0).r);
 return .42+.58*(visibility/9.0);
}

vec3 aeroEnvironment(vec3 reflection,float gloss,float visibility){
 float z=dot(reflection,safeNormal(uUpEye));
 vec3 sky=mix(uAeroSkyHorizon,uAeroSkyTop,smoothstep(0.0,.95,z));
 vec3 ground=mix(uAeroSkyHorizon,uAeroSkyGround,smoothstep(0.0,.7,-z));
 float sun=pow(max(dot(reflection,safeNormal(uLightEye)),0.0),mix(6.0,220.0,gloss));
 return mix(ground,sky,smoothstep(-.14,.14,z))+uAeroSunColor*sun*visibility*max(uSunVisibility,uMoonVisibility*.15)*.22;
}
// Forward actors read the current opaque-world pass, never the drawing target.
vec4 traceUltraReflection(vec3 position,vec3 normal,float gloss){
 float maximumDistance=uReflectionParameters.x;
 if(maximumDistance<=0.0||gloss<.12)return vec4(0.0);
 vec3 direction=safeNormal(reflect(safeNormal(position),normal));
 vec3 origin=position+normal*uReflectionParameters.z;
 float previousDistance=0.0,previousGap=0.0;
 bool previousValid=false;
 for(int stepIndex=0;stepIndex<48;stepIndex++){
  float fraction=float(stepIndex+1)/48.0;
  float distance=maximumDistance*fraction*fraction+uReflectionParameters.z;
  vec3 point=origin+direction*distance;
  vec4 clip=uReflectionProjection*vec4(point,1.0);
  if(clip.w<=.00001)return vec4(0.0);
  vec3 projected=clip.xyz/clip.w;
  vec2 sampleUv=projected.xy*.5+.5;
  if(any(lessThanEqual(sampleUv,vec2(.001)))||any(greaterThanEqual(sampleUv,vec2(.999)))||
      abs(projected.z)>=1.0)return vec4(0.0);
  vec4 samplePosition=texture2D(uReflectionPosition,sampleUv);
  float gap=point.z-samplePosition.z;
  bool valid=samplePosition.w>.5&&samplePosition.z<-.0001;
  if(valid&&previousValid&&previousGap>0.0&&gap<=0.0){
   float nearDistance=previousDistance,farDistance=distance;
   vec2 hitUv=sampleUv;
   vec4 hitPosition=samplePosition;
   float hitGap=gap;
   for(int refinement=0;refinement<5;refinement++){
    float middleDistance=(nearDistance+farDistance)*.5;
    vec3 middlePoint=origin+direction*middleDistance;
    vec4 middleClip=uReflectionProjection*vec4(middlePoint,1.0);
    vec2 middleUv=middleClip.xy/middleClip.w*.5+.5;
    vec4 middlePosition=texture2D(uReflectionPosition,middleUv);
    float middleGap=middlePoint.z-middlePosition.z;
    if(middlePosition.w>.5&&middlePosition.z<-.0001&&middleGap<=0.0){
     farDistance=middleDistance;hitUv=middleUv;hitPosition=middlePosition;hitGap=middleGap;
    }else nearDistance=middleDistance;
   }
   float thickness=uReflectionParameters.y+abs(hitPosition.z)*.0015;
   float separation=length(hitPosition.xyz-position);
   vec3 hitNormal=safeNormal(texture2D(uReflectionNormal,hitUv).xyz);
   float facing=smoothstep(.02,.2,dot(hitNormal,-direction));
   if(-hitGap>thickness||separation<uReflectionParameters.z*3.0||facing<=0.0)
    return vec4(0.0);
   float edge=min(min(hitUv.x,hitUv.y),min(1.0-hitUv.x,1.0-hitUv.y));
   float confidence=smoothstep(.015,.10,edge)*facing*
       (1.0-smoothstep(maximumDistance*.65,maximumDistance,farDistance))*
       (1.0-smoothstep(thickness*.5,thickness,-hitGap));
   vec3 color=texture2D(uReflectionScene,hitUv).rgb;
   float blur=(1.0-gloss)*2.0;
   if(blur<=.001)return vec4(color,confidence);
   float weight=1.0;
   for(int tap=0;tap<4;tap++){
    vec2 axis=tap==0?vec2(1.0,0.0):tap==1?vec2(-1.0,0.0):
        tap==2?vec2(0.0,1.0):vec2(0.0,-1.0);
    vec2 at=hitUv+axis*blur/max(uReflectionViewport.xy,vec2(1.0));
    vec4 neighbour=texture2D(uReflectionPosition,at);
    if(neighbour.w>.5&&floor(hitPosition.w/8.0)==floor(neighbour.w/8.0)&&
        abs(neighbour.z-hitPosition.z)<thickness*2.0){
     float sameSurface=aeroReflectionTapWeight(hitPosition,hitNormal,neighbour,
         texture2D(uReflectionNormal,at).xyz,thickness);
     if(sameSurface>0.0){
      color+=texture2D(uReflectionScene,at).rgb*sameSurface;
      weight+=sameSurface;
     }
    }
   }
   return vec4(color/weight,confidence);
  }
  previousDistance=distance;previousGap=gap;previousValid=valid;
 }
 return vec4(0.0);
}
void main(){
 bool highSurface=aeroUltraSurface(uAeroMaterialKind);
 vec3 view=safeNormal(-vEye);
 vec3 n=safeNormal(cross(dFdx(vEye),dFdy(vEye)));
 if(highSurface){
  view=aeroNormalOr(-vEye,vec3(0.0,0.0,1.0));
  n=aeroNormalOr(cross(dFdx(vEye),dFdy(vEye)),aeroNormalOr(vNormal,view));
 }
 if(dot(n,view)<0.0)n=-n;
 vec3 geometric=n;
 if(uVertexNormal!=0&&dot(vNormal,vNormal)>1e-8){
  n=highSurface?aeroNormalOr(vNormal,geometric):safeNormal(vNormal);
  if(dot(n,geometric)<0.0)n=-n;
 }
 vec3 tangent=safeNormal(vTangent.xyz-n*dot(n,vTangent.xyz));
 vec3 bitangent=vTangent.w*cross(n,tangent);
 vec2 uvDx=dFdx(vTex0),uvDy=dFdy(vTex0);
 float uvDeterminant=uvDx.x*uvDy.y-uvDy.x*uvDx.y;
 float uvAreaScale=sqrt(max(dot(uvDx,uvDx)*dot(uvDy,uvDy),1e-24));
 bool validUv=abs(uvDeterminant)>uvAreaScale*.00001&&uvAreaScale>1e-12;
 vec3 projectedTangent=vTangent.xyz-n*dot(n,vTangent.xyz);
 float tangentLengthSquared=dot(projectedTangent,projectedTangent);
 bool validTangent=uMikkTangent!=0&&tangentLengthSquared>1e-8&&
     tangentLengthSquared<1e20&&abs(vTangent.w)>.5;
 if(highSurface){
  if(validTangent){
   tangent=aeroNormalOr(vTangent.xyz-n*dot(n,vTangent.xyz),vec3(0.0));
   bitangent=cross(n,tangent)*sign(vTangent.w);
  }else if(validUv){
   vec3 rawTangent=(dFdx(vEye)*uvDy.y-dFdy(vEye)*uvDx.y)/uvDeterminant;
   vec3 rawBitangent=(dFdy(vEye)*uvDx.x-dFdx(vEye)*uvDy.x)/uvDeterminant;
   rawTangent-=n*dot(n,rawTangent);
   float rawLengthSquared=dot(rawTangent,rawTangent);
   validTangent=rawLengthSquared>1e-8&&rawLengthSquared<1e20;
   tangent=aeroNormalOr(rawTangent,vec3(0.0));
   bitangent=cross(n,tangent)*(dot(cross(n,tangent),rawBitangent)<0.0?-1.0:1.0);
  }
 }
 float originalAlpha=1.0;
 if(uUltraHigh!=0&&uUseTexture!=0)originalAlpha=texture2D(tex0,vTex0).a;
 float highCoverage=step(.985,originalAlpha*vColor.a);
 vec2 sampleUv=vTex0;
 float reliefStrength=0.0;
 if(uHasNormalMap!=0&&uHeightScale>0.0&&uUseTexture!=0&&
     (uUltraHigh==0||(uAeroMaterialKind==0&&uPrelightMode!=1&&
         validTangent&&validUv&&highCoverage>0.0))){
  // The generated RGBA normal texture stores actual source-derived height in A.
  vec3 viewTangent=vec3(dot(view,tangent),dot(view,bitangent),dot(view,n));
  if(uMikkTangent==0&&uUltraHigh==0){
   vec3 dpx=dFdx(vEye),dpy=dFdy(vEye);
   vec2 dux=dFdx(vTex0),duy=dFdy(vTex0);
   float uvDet=dux.x*duy.y-duy.x*dux.y;
   if(abs(uvDet)>1e-8){
    tangent=safeNormal((dpx*duy.y-dpy*dux.y)/uvDet);
    tangent=safeNormal(tangent-n*dot(tangent,n));
    bitangent=safeNormal(cross(n,tangent))*sign(uvDet);
    viewTangent=vec3(dot(view,tangent),dot(view,bitangent),dot(view,n));
   }
  }
  vec2 parallax=(viewTangent.xy/max(abs(viewTangent.z),0.3))*uHeightScale;
  if(uUltraHigh!=0){
   float footprint=0.0;
   if(uDitherTexel.x>0.0&&uDitherTexel.y>0.0)
    footprint=max(length(uvDx/uDitherTexel.xy),length(uvDy/uDitherTexel.xy));
   float reliefFade=smoothstep(.12,.35,abs(viewTangent.z))*(1.0-smoothstep(1.0,3.0,footprint));
   reliefFade*=smoothstep(.00001,.001,abs(uvDeterminant)/uvAreaScale);
   reliefStrength=reliefFade;
   parallax*=reliefFade;
   // With zero displacement all ray samples use the same coordinate.
   // Skip the march entirely in that case, including distant faded surfaces.
   if(dot(parallax,parallax)>0.0){
    float layerCount=mix(24.0,12.0,clamp(abs(viewTangent.z),0.0,1.0));
    float layerStep=1.0/layerCount;
    vec2 stepUv=parallax*layerStep;
    vec2 currentUv=sampleUv+parallax*.5;
    vec2 previousUv=currentUv;
    float layerDepth=0.0,previousDepth=0.0;
    float heightDepth=1.0-texture2D(uNormalMap,currentUv).a;
    float previousHeight=heightDepth;
    for(int layer=0;layer<24;layer++){
     bool advance=layerDepth<heightDepth&&float(layer)<layerCount;
     vec2 nextUv=advance?currentUv-stepUv:currentUv;
     float nextHeight=1.0-texture2D(uNormalMap,nextUv).a;
     if(advance){
      previousUv=currentUv;previousDepth=layerDepth;previousHeight=heightDepth;
      currentUv=nextUv;layerDepth+=layerStep;heightDepth=nextHeight;
     }
    }
    float after=layerDepth-heightDepth;
    float before=previousDepth-previousHeight;
    float weight=clamp(after/max(after-before,.00001),0.0,1.0);
    sampleUv=mix(currentUv,previousUv,weight);
   }
  }else{
   float h=texture2D(uNormalMap,sampleUv).a;
   sampleUv+=parallax*(h-.5);
   if(uLightingModel==2){
    float h2=texture2D(uNormalMap,sampleUv).a;
    sampleUv+=parallax*(h2-h)*.5;
   }
  }
 }
 vec4 base=uUseTexture!=0?texture2D(tex0,sampleUv):vec4(1.0);
 if(uUltraHigh!=0){
  // A parallax ray must not pull colour from a transparent neighbour into an
  // opaque pixel. Keep the original UV at cut-out boundaries.
  if(highCoverage>0.0&&base.a<.985){
   sampleUv=vTex0;
   base=texture2D(tex0,sampleUv);
   reliefStrength=0.0;
  }
  base.a=originalAlpha;
 }
 // Only reconstruct magnified, opaque palette checkerboards. Quantized
 // sample coordinates have discontinuous derivatives; using them while
 // minifying selected unstable mip levels and made surfaces shimmer.
 vec2 texel=max(uDitherTexel.xy,vec2(1e-8));
 float footprint=max(length(dFdx(sampleUv)/texel),length(dFdy(sampleUv)/texel));
 if(uUseTexture!=0&&uDitherTexel.z>0.0&&footprint<1.0){
  vec2 uv=(floor(sampleUv/texel)+.5)*texel;
  vec4 a=texture2D(tex0,uv),b=texture2D(tex0,uv+vec2(texel.x,0.0));
  vec4 c=texture2D(tex0,uv+vec2(0.0,texel.y)),d=texture2D(tex0,uv+texel);
  float diagonal=max(length(a.rgb-d.rgb),length(b.rgb-c.rgb));
  float contrast=length(a.rgb-b.rgb);
  float opaque=min(min(a.a,b.a),min(c.a,d.a));
  if(diagonal<.012&&contrast>.004&&contrast<.065&&opaque>.98){
   float magnified=1.0-smoothstep(.5,1.0,footprint);
   base.rgb=mix(base.rgb,(a.rgb+b.rgb+c.rgb+d.rgb)*.25,magnified);
  }
 }

 vec3 environmentReflection=vec3(0.0);
 vec2 environmentAtlasUv=vec2(0.0);
 if(uHasNormalMap!=0){
  vec3 dx=dFdx(vEye),dy=dFdy(vEye);vec2 tx=dFdx(sampleUv),ty=dFdy(sampleUv);
  float det=tx.x*ty.y-tx.y*ty.x;
  if(highSurface){
   if(validTangent){
    vec3 ts=texture2D(uNormalMap,sampleUv).xyz*2.0-1.0;
    vec3 mapped=aeroNormalOr(tangent*ts.x+bitangent*ts.y+n*max(ts.z,.05),n);
    n=aeroNormalOr(mapped+geometric*max(.05-dot(mapped,geometric),0.0),n);
   }
  }else if(uMikkTangent!=0){
   vec3 t=safeNormal(vTangent.xyz-n*dot(n,vTangent.xyz)),b=vTangent.w*cross(n,t);
   vec3 ts=texture2D(uNormalMap,sampleUv).xyz*2.0-1.0;n=safeNormal(t*ts.x+b*ts.y+n*ts.z);
  }else if(abs(det)>1e-8){
   vec3 t=(dx*ty.y-dy*tx.y)/det,b=(dy*tx.x-dx*ty.x)/det;
   t=safeNormal(t-n*dot(n,t));b=safeNormal(b-n*dot(n,b)-t*dot(t,b));
   vec3 ts=texture2D(uNormalMap,sampleUv).xyz*2.0-1.0;n=safeNormal(t*ts.x+b*ts.y+n*ts.z);
  }
 }
 if(highSurface&&uAeroMaterialKind==2&&(uAeroCharacterMaterial==1||uAeroCharacterMaterial==2)&&
     uAeroHasMicroNormal!=0&&validTangent&&validUv) {
  vec2 microUv=sampleUv*4.0;
  float footprint=max(length(dFdx(microUv)),length(dFdy(microUv)));
  float detailFade=1.0-smoothstep(.2,.8,footprint);
  vec3 micro=texture2D(uAeroMicroNormal,microUv).xyz*2.0-1.0;
  vec3 microTangent=aeroNormalOr(tangent-n*dot(n,tangent),vec3(0.0));
  vec3 microBitangent=cross(n,microTangent)*(dot(cross(geometric,tangent),bitangent)<0.0?-1.0:1.0);
  vec3 perturb=microTangent*micro.x+microBitangent*micro.y;
  n=aeroNormalOr(n+perturb*(.25*detailFade),n);
 }
 vec3 light=safeNormal(uLightEye),up=safeNormal(uUpEye);
 float wet=uAeroWet*float(uAeroWorld)*smoothstep(.48,.93,dot(geometric,up));
 if(uUltraHigh!=0&&(uAeroMaterialKind!=0||highCoverage<=0.0))wet=0.0;
 if(highSurface&&uAeroMaterialKind==0)n=aeroNormalOr(mix(n,geometric,wet*.55),geometric);
 if(uDualTextureMode!=0){
  vec3 nativeIncident=highSurface?-view:normalize(vEye+vec3(0.000001));
  vec3 reflectionNormal=uUltraHigh!=0?aeroNormalOr(n,geometric):normalize(vNormal+vec3(0.000001));
  vec3 nativeReflection=reflect(nativeIncident,reflectionNormal);
  float nativeDenominator=2.0*sqrt(dot(nativeReflection.xy,nativeReflection.xy)+
      (nativeReflection.z+1.0)*(nativeReflection.z+1.0));
  vec2 nativeEnvironmentUV=clamp(nativeReflection.xy/max(nativeDenominator,0.00001)+vec2(0.5),0.0,1.0);
  if(uDualTextureMode==4)environmentAtlasUv=vehicleEnvironmentAtlasUv(nativeReflection);
  vec4 t=texture2D(tex1,(uDualTextureMode==4?environmentAtlasUv:
      (uDualTextureMode==2?nativeEnvironmentUV:(uDualTextureUvSet!=0?vTex1:sampleUv))*uDualTextureScale.xy));
  float a=clamp(uDualTextureStrength,0.0,1.0);
  if(uDualTextureMode==1)base.rgb*=mix(vec3(1),t.rgb,a);
  if(uDualTextureMode==2||uDualTextureMode==4)environmentReflection=t.rgb*t.a*a;
  if(uDualTextureMode==3)base.rgb=mix(base.rgb,t.rgb,t.a*a);
 }
 float ndl=max(dot(n,light),0.0);
 float reflection=clamp(max(uAeroSurface,uNativeMaterialEffect),0.0,1.0);
 float gloss=clamp(uGloss+reflection*.57+wet*.59+uAeroWet*uAeroSurface*.16,0.0,1.0);
 float materialGloss=gloss;
 if(highSurface){
  float authoredGloss=clamp(max(uGloss,.28)+reflection*.57+wet*.59,0.0,1.0);
  float roughness=aeroSurfaceRoughness(authoredGloss,reflection,wet,uAeroMaterialKind);
  materialGloss=1.0-aeroFilteredRoughness(n,roughness);
 }
 if(uUltraHigh!=0&&uDualTextureMode==4&&uEnvironmentFaceSize>0.0){
  vec4 filtered=aeroAmbientSkyBlur(environmentAtlasUv);
  vec3 radiance=filtered.rgb*filtered.a*clamp(uDualTextureStrength,0.0,1.0);
  environmentReflection=mix(environmentReflection,radiance,1.0-gloss);
 }

 // Keep baked prelight in the ambient term so the sun can still hit dark paint.
 float ao=mix(0.72,1.0,clamp(dot(clamp(vColor.rgb,0.0,1.0),vec3(.299,.587,.114))*1.30,0.0,1.0));
 ao*=mix(0.78,1.0,clamp(dot(n,up)*.5+.5,0.0,1.0));
 ao=mix(1.0,ao,uAoStrength);
 float visibility=shadow(max(dot(geometric,light),0.0))*actorShadow(max(dot(geometric,light),0.0));
 if(highSurface&&uAeroMaterialKind==0&&uHasNormalMap!=0&&uUseTexture!=0&&
     validTangent&&validUv&&highCoverage>0.0&&reliefStrength>.001)
  visibility*=aeroReliefVisibility(sampleUv,light,geometric,tangent,bitangent,reliefStrength);
 float specAngle=uLightingModel==1?max(dot(reflect(-light,n),view),0.0)
                              :max(dot(n,safeNormal(light+view)),0.0);
 float power=uLightingModel==1?mix(8.0,50.0,gloss):mix(12.0,110.0,gloss);
 float spec=uLightingModel==0?0.0:pow(specAngle,power)*gloss*ndl*visibility;
 vec3 surface=base.rgb*(1.0-wet*.24);
 vec3 sunlight=uDirectionalColor*max(uSunVisibility,.38*uMoonVisibility);
 float geometryAo=uGeometryAoEnabled!=0?clamp(vGeometryAo,0.0,1.0):1.0;
 bool deferredSun=uDeferred!=0&&uLightingModel==0&&uMafia2Tone<.5&&
     uPrelightMode!=1&&base.a*vColor.a>.98;
 vec3 lit=surface*(vColor.rgb*(uAmbientColor+vec3(.045))*ao*geometryAo+
     (deferredSun?vec3(0.0):sunlight*ndl*visibility));
 lit+=sunlight*spec;
 if(highSurface){
  vec3 direct=uAeroMaterialKind==2?
      aeroCharacterPhongLight(n,view,light,surface,1.0-materialGloss,highCoverage):
      aeroDielectricLight(n,view,light,surface,1.0-materialGloss,highCoverage);
  lit=surface*vColor.rgb*(uAmbientColor+vec3(.045))*ao*geometryAo+sunlight*visibility*direct;
 }
 // The local reflection probe supplies a coarse diffuse bounce only when the
 // same real scene atlas is already bound. Other profiles and materials that
 // do not own the probe keep their previous ambient lighting.
 if(uUltraHigh!=0&&uDualTextureMode==4&&uEnvironmentFaceSize>0.0)
  lit+=surface*vColor.rgb*aeroSceneProbeDiffuse(n)*(.16*ao*geometryAo);
 // A hair material can use its authored UV direction as an approximate strand axis.
 if(highSurface&&uAeroMaterialKind==2&&uAeroCharacterMaterial==3&&validTangent&&validUv) {
  vec3 halfVector=light+view;
  float halfLengthSquared=dot(halfVector,halfVector);
  if(halfLengthSquared>1e-8&&dot(n,light)>0.0) {
   halfVector*=inversesqrt(halfLengthSquared);
   vec3 hairTangent=aeroNormalOr(tangent-n*dot(tangent,n),vec3(0.0));
   float along=clamp(dot(hairTangent,halfVector),-1.0,1.0);
   float strandLobe=pow(sqrt(max(1.0-along*along,0.0)),48.0);
   lit+=sunlight*strandLobe*(.12*clamp(base.a*vColor.a,0.0,1.0))*
       max(dot(n,light),0.0)*visibility;
  }
 }
 float grazing=pow(1.0-clamp(dot(n,view),0.0,1.0),5.0);
 float fresnel=.04+grazing*.96;
 float reflectivity=(.026+reflection*.52+wet*.31)*(.18+fresnel*.82);
 if(highSurface)reflectivity=clamp(fresnel*(.25+.75*materialGloss)*highCoverage,0.0,.95);
 if(uDualTextureMode==2||uDualTextureMode==4)lit+=environmentReflection;
 else lit=mix(lit,aeroEnvironment(reflect(-view,n),materialGloss,visibility),reflectivity);
 if(uDeferred==0)lit=aeroCompositeLocalLight(lit,
     aeroPointLight(vEye,n,view,surface*vColor.rgb,materialGloss,wet,uAeroMaterialKind,highCoverage));
 // Emissive textures still emit after sunset; their colour is never taken
 // from an unlit white proxy, and alpha remains the original texture alpha.
 float emission=uEmissiveStrength*(.35+.65*(1.0-uSunVisibility));
 lit+=base.rgb*emission;
 bool opaque=highSurface?highCoverage>0.0:base.a*vColor.a>.98;
 if(uUltraHigh!=0&&uForwardReflections!=0&&uDeferred==0&&
     reflection>=.12&&emission<=.02&&opaque&&uPrelightMode!=1){
  vec4 hit=traceUltraReflection(vEye,n,materialGloss);
  float amount=clamp((.12+.32*materialGloss)*(.25+.75*fresnel)*hit.a,0.0,.65);
  if(highSurface){
   float strength=clamp(max(.12+.32*materialGloss,wet*.42)/.44,0.0,1.0);
   amount=clamp(fresnel*(.25+.75*materialGloss)*strength*hit.a,0.0,.65);
  }
  lit=mix(lit,hit.rgb,amount);
 }
 if(uMafia2Tone>0.5){
  vec3 film=lit/(lit+vec3(.34));
  lit=mix(lit,film*.90,0.55);
  lit=mix(vec3(dot(lit,vec3(.2126,.7152,.0722))),lit,0.87);
 }
 if(uPrelightMode==1)lit=base.rgb*vColor.rgb;
 float fog=clamp((uFarClip-length(vEye))/max(uFarClip-uFogStart,.001),0.0,1.0);
 if(uPrelightMode!=1)lit=mix(uFogColor,lit,fog*fog*(3.0-2.0*fog));
 if(uIvTone>0.5&&uPrelightMode!=1) {
  vec3 film=max(lit,vec3(0.0));
  float luminance=dot(film,vec3(.2126,.7152,.0722));
  film=mix(film,vec3(luminance),clamp(uIvParams.x,0.0,1.0)*.45);
  film*=mix(vec3(1.0),clamp(uIvTint,vec3(.65),vec3(1.35)),.35);
  film=max((film-vec3(.5))*clamp(uIvParams.y,.75,1.25)+vec3(.5),vec3(0.0));
  film=pow(clamp(film,0.0,1.0),vec3(1.0/max(uIvParams.z,.65)));
  lit=mix(lit,film,.65);
 }
 bool neutralSnow=uChristmasNeutralAmount>0.0&&uPrelightMode==0&&
     (uRenderMode==0||uRenderMode==2);
 if(neutralSnow) {
  vec3 finalColor=clamp(lit,0.0,1.0);
  float luminance=dot(finalColor,vec3(.2126,.7152,.0722));
  lit=mix(finalColor,vec3(luminance),clamp(uChristmasNeutralAmount,0.0,1.0));
 }
 gl_FragData[0]=vec4(clamp(lit,0.0,1.0),base.a*vColor.a);
 if(uDeferred!=0){
  float deferredVisibility=visibility*((uDualTextureMode==2||uDualTextureMode==4)?1.0:1.0-reflectivity);
  gl_FragData[1]=vec4(n,deferredSun?deferredVisibility:materialGloss);
  vec3 deferredAlbedo=deferredSun?surface:surface*vColor.rgb;
  if(neutralSnow) {
   float luminance=dot(deferredAlbedo,vec3(.2126,.7152,.0722));
   deferredAlbedo=mix(deferredAlbedo,vec3(luminance),clamp(uChristmasNeutralAmount,0.0,1.0));
  }
  gl_FragData[2]=vec4(deferredAlbedo,fog*fog*(3.0-2.0*fog));
  float reflectionFlag=uUltraHigh!=0&&reflection>=.12&&emission<=.02?4.0:0.0;
  float materialFlag=uUltraHigh!=0?8.0*(float(uAeroMaterialKind)+1.0):0.0;
  gl_FragData[3]=vec4(vEye,opaque&&uPrelightMode!=1?
      1.0+float(uAeroWorld)+(emission>.02?.25:0.0)+(deferredSun?.5:0.0)+reflectionFlag+materialFlag:0.0);
 }

}
