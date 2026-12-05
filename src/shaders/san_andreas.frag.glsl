#version 120

uniform sampler2D tex0, tex1;
uniform int uUseTexture, uRenderMode, uPrelightMode;
uniform int uSaWorld, uSaMaterialKind, uGeometryAoEnabled;
uniform int uDualTextureMode, uDualTextureUvSet;
uniform float uDualTextureStrength, uNativeMaterialEffect;
uniform vec3 uDualTextureScale;
uniform vec3 uConsoleAmbient, uAmbientColor, uDirectionalColor, uLightEye, uUpEye;
uniform vec3 uFogColor, uAeroSkyTop, uAeroSkyHorizon;
uniform float uFogStart, uFarClip, uAeroWet, uEmissiveStrength;
uniform float uChristmasNeutralAmount;
uniform vec3 uEnvironmentViewRight, uEnvironmentViewUp, uEnvironmentViewBack;
uniform float uEnvironmentFaceSize;
uniform int uPointCount;
uniform vec3 uPointPosition[8], uPointColor[8], uPointRange[8];

varying vec4 vColor;
varying vec2 vTex0, vTex1;
varying vec3 vEye, vNormal;
varying float vGeometryAo;

vec3 saUnit(vec3 value) {
    return value * inversesqrt(max(dot(value, value), 1e-16));
}

vec3 saFog(vec3 color) {
    float distance = length(vEye);
    float amount = clamp((distance - uFogStart) / max(uFarClip - uFogStart, .001), 0.0, 1.0);
    amount = amount * amount * (3.0 - 2.0 * amount);
    return clamp(mix(color, uFogColor, amount), 0.0, 1.0);
}

vec2 saEnvironmentUv(vec3 reflection) {
    float denominator = 2.0 * sqrt(dot(reflection.xy, reflection.xy) +
        (reflection.z + 1.0) * (reflection.z + 1.0));
    return clamp(reflection.xy / max(denominator, .00001) + vec2(.5), 0.0, 1.0);
}

vec2 saEnvironmentAtlasUv(vec3 eyeDirection) {
    vec3 direction = uEnvironmentViewRight * eyeDirection.x +
        uEnvironmentViewUp * eyeDirection.y + uEnvironmentViewBack * eyeDirection.z;
    vec3 magnitude = abs(direction);
    vec2 faceUv;
    float face;
    if (magnitude.x >= magnitude.y && magnitude.x >= magnitude.z) {
        face = direction.x >= 0.0 ? 0.0 : 1.0;
        faceUv = vec2(direction.x >= 0.0 ? -direction.z : direction.z, -direction.y) /
            max(magnitude.x, .00001);
    } else if (magnitude.y >= magnitude.z) {
        face = direction.y >= 0.0 ? 2.0 : 3.0;
        faceUv = vec2(direction.x, direction.y >= 0.0 ? direction.z : -direction.z) /
            max(magnitude.y, .00001);
    } else {
        face = direction.z >= 0.0 ? 4.0 : 5.0;
        faceUv = vec2(direction.z >= 0.0 ? direction.x : -direction.x, -direction.y) /
            max(magnitude.z, .00001);
    }
    float inset = .5 / max(uEnvironmentFaceSize, 1.0);
    faceUv = clamp(faceUv * .5 + vec2(.5), vec2(inset), vec2(1.0 - inset));
    return (vec2(mod(face, 3.0), floor(face / 3.0)) + faceUv) / vec2(3.0, 2.0);
}

float saDiffuse(vec3 normal, vec3 light, bool foliage) {
    float facing = dot(normal, light);
    return max(facing, 0.0) + (foliage ? max(-facing, 0.0) * .25 : 0.0);
}

void main() {
    bool textureVisible = uUseTexture != 0 && uRenderMode != 2 && uRenderMode != 3;
    vec4 base = textureVisible ? texture2D(tex0, vTex0) : vec4(1.0);
    float alpha = base.a * clamp(vColor.a, 0.0, 1.0);
    vec3 authored = clamp(vColor.rgb, 0.0, 1.0);
    if (textureVisible && (uDualTextureMode == 1 || uDualTextureMode == 3)) {
        vec2 detailUv = (uDualTextureUvSet != 0 ? vTex1 : vTex0) * uDualTextureScale.xy;
        vec4 detail = texture2D(tex1, detailUv);
        float strength = clamp(uDualTextureStrength, 0.0, 1.0);
        if (uDualTextureMode == 1) base.rgb *= mix(vec3(1.0), detail.rgb, strength);
        else base.rgb = mix(base.rgb, detail.rgb, detail.a * strength);
    }
    if (uPrelightMode == 1) {
        gl_FragColor = vec4(clamp(base.rgb * authored, 0.0, 1.0), alpha);
        return;
    }
    if (uPrelightMode == 2) {
        gl_FragColor = vec4(saFog(base.rgb), alpha);
        return;
    }
    if (uRenderMode == 1 || uRenderMode == 3) {
        gl_FragColor = vec4(saFog(base.rgb * authored), alpha);
        return;
    }

    vec3 view = saUnit(-vEye);
    vec3 geometric = saUnit(cross(dFdx(vEye), dFdy(vEye)));
    if (dot(geometric, view) < 0.0) geometric = -geometric;
    vec3 normal = dot(vNormal, vNormal) > 1e-12 ? saUnit(vNormal) : geometric;
    if (dot(normal, normal) < .5) normal = vec3(0.0, 0.0, 1.0);
    bool foliage = uSaMaterialKind == 3;
    if (foliage && !gl_FrontFacing) normal = -normal;
    vec3 up = saUnit(uUpEye);
    vec3 light = saUnit(uLightEye);
    bool world = uSaWorld != 0;
    float material = clamp(uNativeMaterialEffect, 0.0, 1.0);
    float rain = clamp(uAeroWet, 0.0, 1.0);
    float opaque = smoothstep(.9, .99, alpha);
    float wet = world && !foliage ? rain * smoothstep(.5, .95, dot(normal, up)) * opaque : 0.0;
    if (!world && uSaMaterialKind == 1 && material > 0.0) wet = rain * opaque * .35;
    float geometryAo = uGeometryAoEnabled != 0 ? clamp(vGeometryAo, 0.0, 1.0) : 1.0;
    vec3 ambient = max(world ? uConsoleAmbient : uAmbientColor, vec3(0.0));
    vec3 surface = base.rgb * (1.0 - wet * .18);
    vec3 albedo = world ? surface : surface * authored;
    vec3 ambientLighting = world ? ambient * authored : ambient;
    float sunlight = saDiffuse(normal, light, foliage);
    vec3 lit = albedo * (ambientLighting * geometryAo + max(uDirectionalColor, vec3(0.0)) * sunlight);

    float gloss = max(material, wet * .65);
    if (gloss > .0001 && !foliage) {
        float power = mix(20.0, 96.0, gloss);
        float highlight = pow(max(dot(normal, saUnit(light + view)), 0.0), power);
        lit += max(uDirectionalColor, vec3(0.0)) * highlight * gloss * max(dot(normal, light), 0.0) * .45;
    }
    for (int index = 0; index < 8; ++index) {
        if (index >= uPointCount) break;
        vec3 delta = uPointPosition[index] - vEye;
        float radius = max(uPointRange[index].x, 0.0);
        float distanceSquared = dot(delta, delta);
        if (radius <= .0001 || distanceSquared >= radius * radius) continue;
        vec3 direction = saUnit(delta);
        float attenuation = 1.0 - distanceSquared / (radius * radius);
        attenuation *= attenuation;
        float diffuse = saDiffuse(normal, direction, foliage);
        vec3 contribution = albedo * diffuse;
        float localGloss = max(material, uPointRange[index].y > 0.0 ? wet * .65 : 0.0);
        if (localGloss > .0001 && !foliage) {
            float highlight = pow(max(dot(normal, saUnit(direction + view)), 0.0),
                mix(20.0, 96.0, localGloss));
            contribution += vec3(highlight * localGloss * max(dot(normal, direction), 0.0) * .45);
        }
        lit += max(uPointColor[index], vec3(0.0)) * attenuation * contribution;
    }

    bool reflectedTexture = uDualTextureMode == 2 || uDualTextureMode == 4;
    if (reflectedTexture || material > .0001 || wet > .0001) {
        vec3 reflection = reflect(-view, normal);
        float edge = 1.0 - clamp(dot(normal, view), 0.0, 1.0);
        float squaredEdge = edge * edge;
        float fresnel = .04 + .96 * squaredEdge * squaredEdge * edge;
        if (reflectedTexture) {
            vec2 reflectionUv = uDualTextureMode == 4 ? saEnvironmentAtlasUv(reflection) :
                saEnvironmentUv(reflection) * uDualTextureScale.xy;
            vec4 environment = texture2D(tex1, reflectionUv);
            lit += environment.rgb * environment.a * clamp(uDualTextureStrength, 0.0, 1.0) *
                (.3 + .7 * fresnel);
        } else if (!foliage && uSaMaterialKind != 2) {
            vec3 sky = mix(max(uAeroSkyHorizon, vec3(0.0)), max(uAeroSkyTop, vec3(0.0)),
                smoothstep(0.0, .9, dot(reflection, up)));
            float reflectivity = (material * .22 + wet * .24) * (.2 + .8 * fresnel);
            lit = mix(lit, sky, clamp(reflectivity, 0.0, 1.0));
        }
    }
    lit += base.rgb * max(uEmissiveStrength, 0.0);
    vec3 color = saFog(lit);
    if (uChristmasNeutralAmount > 0.0) {
        float luminance = dot(color, vec3(.2126, .7152, .0722));
        color = mix(color, vec3(luminance), clamp(uChristmasNeutralAmount, 0.0, 1.0));
    }
    gl_FragColor = vec4(color, alpha);
}
