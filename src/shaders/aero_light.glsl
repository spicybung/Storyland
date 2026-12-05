// Point lights: same falloff in the world pass and the full-screen pass.
uniform int uPointCount;
uniform vec3 uPointPosition[8],uPointColor[8];
uniform vec3 uPointRange[8];
uniform vec3 uUpEye;
uniform float uAeroWet;
uniform int uLightingModel;
uniform int uAeroCharacterMaterial;

vec3 safeNormal(vec3 v){return v*inversesqrt(max(dot(v,v),1e-16));}

vec3 aeroNormalOr(vec3 value,vec3 fallback){
 float lengthSquared=dot(value,value);
 return lengthSquared>1e-8&&lengthSquared<1e20?value*inversesqrt(lengthSquared):fallback;
}

bool aeroUltraSurface(int materialKind){
 return uUltraHigh!=0&&uLightingModel==2&&(materialKind==0||materialKind==2);
}

float aeroSurfaceRoughness(float gloss,float reflectivity,float wet,int materialKind){
 float minimumRoughness=materialKind==2?.48:mix(mix(.62,.24,reflectivity),.18,wet);
 return clamp(max(1.0-gloss,minimumRoughness),.18,1.0);
}

float aeroFilteredRoughness(vec3 normal,float roughness){
 vec3 dx=dFdx(normal),dy=dFdy(normal);
 float variance=min(.5*(dot(dx,dx)+dot(dy,dy)),.25);
 return sqrt(clamp(roughness*roughness+variance,0.0,1.0));
}

// Character lighting uses a reflection-vector Phong highlight. Keeping this
// separate from the world response lets painted surfaces retain their own
// roughness and grazing behaviour.
vec3 aeroCharacterPhongLight(vec3 normal,vec3 view,vec3 light,vec3 albedo,
    float roughness,float coverage){
 float facingLight=dot(normal,light);
 float diffuse=clamp(facingLight,0.0,1.0);
 float facing=clamp(dot(normal,view),0.0,1.0);
 if(facing<=0.0)return vec3(0.0);
 float smoothness=1.0-clamp(roughness,0.0,1.0);
 float power=mix(8.0,96.0,smoothness*smoothness);
 float angle=clamp(dot(reflect(-light,normal),view),0.0,1.0);
 float opaque=clamp(coverage,0.0,1.0);
 bool skin=uAeroCharacterMaterial==1||uAeroCharacterMaterial==2;
 if(skin) {
  float broad=pow(angle,max(power*.42,4.0));
  float narrow=pow(angle,min(power*2.1,180.0));
  float highlight=(broad*mix(.035,.075,smoothness)+
      narrow*mix(.018,.085,smoothness))*diffuse*opaque;
  float wrappedDiffuse=clamp((facingLight+.18)/1.18,0.0,1.0);
  float fresnel=.028+.972*pow(1.0-facing,5.0);
  float rim=fresnel*clamp((facingLight+.25)*.8,0.0,1.0)*.045*opaque;
  vec3 result=max(albedo,vec3(0.0))*wrappedDiffuse+vec3(highlight+rim);
  if(uAeroCharacterMaterial==2) {
   float backlight=max(-facingLight,0.0)*pow(clamp(dot(view,-light),0.0,1.0),2.0);
   result+=max(albedo,vec3(0.0))*vec3(.14,.038,.018)*backlight*opaque;
  }
  return result;
 }
 if(diffuse<=0.0)return vec3(0.0);
 float highlight=pow(angle,power);
 float strength=mix(.05,.20,smoothness)*opaque;
 if(uAeroCharacterMaterial==5)strength*=.45;
 return max(albedo,vec3(0.0))*diffuse+vec3(highlight*strength*diffuse);
}

vec3 aeroDielectricLight(vec3 normal,vec3 view,vec3 light,vec3 albedo,float roughness,float coverage){
 float diffuse=clamp(dot(normal,light),0.0,1.0);
 float facing=clamp(dot(normal,view),0.0,1.0);
 vec3 halfVector=light+view;
 float halfLengthSquared=dot(halfVector,halfVector);
 if(diffuse<=0.0||facing<=0.0||halfLengthSquared<=1e-8)return vec3(0.0);
 halfVector*=inversesqrt(halfLengthSquared);
 float cosine=clamp(dot(view,halfVector),0.0,1.0);
 float fresnel=.04+.96*pow(1.0-cosine,5.0);
 roughness=clamp(roughness,.18,1.0);
 float power=max(2.0/(roughness*roughness)-2.0,0.0);
 float lobe=pow(max(dot(normal,halfVector),0.0),power)*(power+8.0)*.125;
 // Smith masking reduces the high-gloss highlight at grazing angles without
 // clipping its centre into a flat white patch.
 float k=(roughness+1.0)*(roughness+1.0)*.125;
 float masking=(diffuse/(diffuse*(1.0-k)+k))*(facing/(facing*(1.0-k)+k));
 float specular=fresnel*lobe*masking;
 // A rough diffuse surface reflects a little more light at grazing angles.
 float diffuse90=.5+2.0*roughness*cosine*cosine;
 float lightScatter=1.0+(diffuse90-1.0)*pow(1.0-diffuse,5.0);
 float viewScatter=1.0+(diffuse90-1.0)*pow(1.0-facing,5.0);
 vec3 diffuseColor=max(albedo,vec3(0.0))*(1.0-fresnel*coverage)*lightScatter*viewScatter;
 return (diffuseColor+vec3(specular*coverage))*diffuse;
}

vec3 aeroCompositeLocalLight(vec3 scene,vec3 light){
 vec3 headroom=max(vec3(1.0)-clamp(scene,0.0,1.0),vec3(0.0));
 vec3 gain=max(light,vec3(0.0));
 return scene+headroom*gain/(vec3(1.0)+gain);
}

// Do not blur reflected colours across a depth, normal or material boundary.
// The position target stores the material class in multiples of eight.
float aeroReflectionTapWeight(vec4 hitPosition,vec3 hitNormal,
    vec4 neighbourPosition,vec3 neighbourNormal,float thickness){
 if(neighbourPosition.w<=.5)return 0.0;
 float normalLengthSquared=dot(neighbourNormal,neighbourNormal);
 if(normalLengthSquared<=1e-8||normalLengthSquared>=1e20)return 0.0;
 if(floor(hitPosition.w/8.0)!=floor(neighbourPosition.w/8.0))return 0.0;
 float alignment=dot(hitNormal,neighbourNormal*inversesqrt(normalLengthSquared));
 float normalWeight=smoothstep(.65,.95,alignment);
 float depthWeight=1.0-smoothstep(thickness,thickness*2.0,
     abs(neighbourPosition.z-hitPosition.z));
 return normalWeight*depthWeight;
}

vec3 aeroPointLight(vec3 position,vec3 normal,vec3 view,vec3 albedo,float gloss,float wet,
    int materialKind,float coverage){
 vec3 result=vec3(0.0);
 for(int i=0;i<8;i++)if(i<uPointCount){
  vec3 delta=uPointPosition[i]-position;
  float radius=max(uPointRange[i].x,.0001);
  float distanceSquared=dot(delta,delta);
  if(distanceSquared>=radius*radius)continue;
  float distance=sqrt(distanceSquared);
  vec3 light=delta/max(distance,.0001);
  float fade=1.0-smoothstep(0.0,radius,distance);
  if(aeroUltraSurface(materialKind)){
   vec3 response=materialKind==2?
       aeroCharacterPhongLight(normal,view,light,albedo,1.0-gloss,coverage):
       aeroDielectricLight(normal,view,light,albedo,1.0-gloss,coverage);
   result+=uPointColor[i]*fade*fade*response;
   continue;
  }
  float diffuse=max(dot(normal,light),0.0);
  float specAngle=uLightingModel==1 ? max(dot(reflect(-light,normal),view),0.0)
                                : max(dot(normal,safeNormal(light+view)),0.0);
  float specPower=uLightingModel==1?mix(8.0,48.0,gloss):mix(12.0,110.0,gloss);
  float highlight=uLightingModel==0?0.0:pow(specAngle,specPower)*diffuse*gloss;

  // Wet roads stretch the lamp towards the camera (authored reflection flag).
  float reflection=0.0;
  if(wet>0.0&&uPointRange[i].y>0.0){
   vec3 up=safeNormal(uUpEye);
   vec3 h=safeNormal(light+view);
   vec3 across=safeNormal(cross(up,view));
   float side=dot(h,across),along=max(1.0-dot(h,up),0.0);
   reflection=wet*exp(-side*side*75.0-along*12.0)*diffuse*.42;
  }
  result+=uPointColor[i]*fade*fade*(albedo*diffuse+vec3(highlight+reflection));
 }
 return result;
}
