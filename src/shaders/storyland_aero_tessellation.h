#pragma once

// OpenGL 4 compatibility stages for Aero Ultra(High). The regular GLSL 1.20
// Aero program remains available when tessellation is unsupported.
namespace StorylandAeroTessellation {

inline constexpr const char* vertex = R"GLSL(#version 400 compatibility
out AeroVertex {
    vec4 position;
    vec3 normal;
    vec4 color;
    vec4 tex0;
    vec4 tex1;
    vec4 tex2;
    vec4 tangent;
} vertexOut;
void main() {
    vertexOut.position = gl_Vertex;
    vertexOut.normal = gl_Normal;
    vertexOut.color = gl_Color;
    vertexOut.tex0 = gl_MultiTexCoord0;
    vertexOut.tex1 = gl_MultiTexCoord1;
    vertexOut.tex2 = gl_MultiTexCoord2;
    vertexOut.tangent = gl_MultiTexCoord4;
    gl_Position = gl_Vertex;
}
)GLSL";

inline constexpr const char* control = R"GLSL(#version 400 compatibility
layout(vertices = 3) out;
in AeroVertex {
    vec4 position;
    vec3 normal;
    vec4 color;
    vec4 tex0;
    vec4 tex1;
    vec4 tex2;
    vec4 tangent;
} vertexIn[];
out AeroControl {
    vec4 position;
    vec3 normal;
    vec4 color;
    vec4 tex0;
    vec4 tex1;
    vec4 tex2;
    vec4 tangent;
} controlOut[];
uniform float uTessellationLevel;
uniform int uHasNormalMap, uDisplacementEnabled, uCharacterTessellation;
float edgeLevel(vec4 a, vec4 b) {
    if (uCharacterTessellation != 0)
        return min(2.0, clamp(uTessellationLevel, 1.0, 8.0));
    // Both triangles sharing an edge must choose exactly the same level.
    // Use only the edge endpoints, so a material or the opposite vertex
    // cannot change it. Large nearby terrain polygons need more segments
    // than small ones; a distance-only level leaves metre-wide flat bands.
    vec3 aEye = (gl_ModelViewMatrix * a).xyz;
    vec3 bEye = (gl_ModelViewMatrix * b).xyz;
    float distanceToEye = length((aEye + bEye) * 0.5);
    if (distanceToEye >= 100.0) return 1.0;
    float segmentLength = 1.0 + 0.25 * distanceToEye;
    float level = ceil(length(bEye-aEye) / segmentLength);
    return clamp(level, 1.0, clamp(uTessellationLevel, 1.0, 6.0));
}
void main() {
    controlOut[gl_InvocationID].position = vertexIn[gl_InvocationID].position;
    controlOut[gl_InvocationID].normal = vertexIn[gl_InvocationID].normal;
    controlOut[gl_InvocationID].color = vertexIn[gl_InvocationID].color;
    controlOut[gl_InvocationID].tex0 = vertexIn[gl_InvocationID].tex0;
    controlOut[gl_InvocationID].tex1 = vertexIn[gl_InvocationID].tex1;
    controlOut[gl_InvocationID].tex2 = vertexIn[gl_InvocationID].tex2;
    controlOut[gl_InvocationID].tangent = vertexIn[gl_InvocationID].tangent;
    gl_out[gl_InvocationID].gl_Position = gl_in[gl_InvocationID].gl_Position;
    if (gl_InvocationID == 0) {
        gl_TessLevelOuter[0] = edgeLevel(vertexIn[1].position,vertexIn[2].position);
        gl_TessLevelOuter[1] = edgeLevel(vertexIn[2].position,vertexIn[0].position);
        gl_TessLevelOuter[2] = edgeLevel(vertexIn[0].position,vertexIn[1].position);
        float outerLevel = max(gl_TessLevelOuter[0],max(gl_TessLevelOuter[1],gl_TessLevelOuter[2]));
        // Edge levels depend only on the edge itself. Character interiors
        // receive an extra sample for smooth posing; terrain stays bounded.
        float interiorLevel = uCharacterTessellation != 0 ? min(3.0, clamp(uTessellationLevel, 1.0, 8.0)) : outerLevel;
        gl_TessLevelInner[0] = interiorLevel;
    }
}
)GLSL";

inline constexpr const char* evaluation = R"GLSL(#version 400 compatibility
layout(triangles, equal_spacing, ccw) in;
in AeroControl {
    vec4 position;
    vec3 normal;
    vec4 color;
    vec4 tex0;
    vec4 tex1;
    vec4 tex2;
    vec4 tangent;
} controlIn[];
out vec4 vColor, vShadow, vTangent, vActorShadow;
out vec2 vTex0, vTex1;
out vec3 vEye, vNormal;
out float vGeometryAo;
out vec2 vNativeEnvironmentUV;
out vec3 vNativeEnvironmentDirection;
uniform sampler2D uNormalMap;
uniform sampler2D tex0;
uniform int uHasNormalMap, uDisplacementEnabled, uCharacterTessellation;
uniform vec3 uUpEye;

vec3 safeNormal(vec3 n, vec3 fallback) {
    float lengthSquared = dot(n, n);
    return lengthSquared > 1e-12 ? n * inversesqrt(lengthSquared) : fallback;
}

float displacementHeight(vec2 displacementUv) {
    return textureLod(uNormalMap, displacementUv, 0.0).a;
}

void main() {
    vec3 weight = gl_TessCoord;
    vec3 p0 = controlIn[0].position.xyz;
    vec3 p1 = controlIn[1].position.xyz;
    vec3 p2 = controlIn[2].position.xyz;
    vec3 position = p0*weight.x + p1*weight.y + p2*weight.z;
    vec3 face = safeNormal(cross(p1-p0,p2-p0), vec3(0.0,0.0,1.0));
    vec3 n0 = safeNormal(controlIn[0].normal,face);
    vec3 n1 = safeNormal(controlIn[1].normal,face);
    vec3 n2 = safeNormal(controlIn[2].normal,face);
    vec3 faceEye = safeNormal(gl_NormalMatrix * face, vec3(0.0, 0.0, 1.0));
    vec3 upEye = safeNormal(uUpEye, vec3(0.0, 0.0, 1.0));
    float ground = smoothstep(0.70, 0.90, abs(dot(faceEye, upEye)));
    vec3 normal = safeNormal(n0*weight.x+n1*weight.y+n2*weight.z,face);
    // World placements can have strongly nonuniform scale (for example,
    // 128x horizontally and 0.5x vertically). Never apply a local-space
    // displacement limit to those meshes: it can become metres after the
    // placement transform. Compute offsets and edge widths in eye space.
    vec3 p0Eye = (gl_ModelViewMatrix * vec4(p0, 1.0)).xyz;
    vec3 p1Eye = (gl_ModelViewMatrix * vec4(p1, 1.0)).xyz;
    vec3 p2Eye = (gl_ModelViewMatrix * vec4(p2, 1.0)).xyz;
    vec3 eyePosition = p0Eye*weight.x + p1Eye*weight.y + p2Eye*weight.z;
    vec3 n0Eye = safeNormal(gl_NormalMatrix*n0, faceEye);
    vec3 n1Eye = safeNormal(gl_NormalMatrix*n1, faceEye);
    vec3 n2Eye = safeNormal(gl_NormalMatrix*n2, faceEye);
    float facing0 = dot(n0Eye,faceEye), facing1 = dot(n1Eye,faceEye), facing2 = dot(n2Eye,faceEye);
    if (uCharacterTessellation != 0 && abs(facing0) > 0.35 &&
        abs(facing1) > 0.35 && abs(facing2) > 0.35 &&
        facing0*facing1 > 0.0 && facing1*facing2 > 0.0) {
        // Use the animated mesh and normals, keeping every edge pinned to
        // its control vertices. Abruptly opposed normals around a bent joint
        // should retain the posed contour instead of inflating its interior.
        float normalAgreement = min(dot(n0Eye,n1Eye),min(dot(n1Eye,n2Eye),dot(n2Eye,n0Eye)));
        float poseStability = smoothstep(-0.25,0.35,normalAgreement);
        vec3 correction = n0Eye*dot(p0Eye-eyePosition,n0Eye)*weight.x +
                          n1Eye*dot(p1Eye-eyePosition,n1Eye)*weight.y +
                          n2Eye*dot(p2Eye-eyePosition,n2Eye)*weight.z;
        float limit = min(min(min(length(p1Eye-p0Eye),length(p2Eye-p1Eye)),length(p0Eye-p2Eye))*0.08,0.012);
        float correctionLength = length(correction);
        if (correctionLength > limit && correctionLength > 1e-8)
            correction *= limit / correctionLength;
        eyePosition += correction * (27.0*weight.x*weight.y*weight.z) * poseStability;
    }
    vec2 displacementUv = (controlIn[0].tex0*weight.x + controlIn[1].tex0*weight.y +
        controlIn[2].tex0*weight.z).xy;
    if (uDisplacementEnabled != 0 && uHasNormalMap != 0 && length(eyePosition) < 70.0) {
        // Displace only the interior: shared edges stay on the original mesh,
        // including boundaries between textures with different height data.
        // A fixed-width fade avoids imprinting huge triangle-shaped valleys
        // on meshes whose triangle sizes differ substantially.
        float doubleArea = length(cross(p1Eye-p0Eye,p2Eye-p0Eye));
        vec3 altitudes = doubleArea / max(vec3(length(p2Eye-p1Eye),length(p0Eye-p2Eye),length(p1Eye-p0Eye)),vec3(1e-6));
        vec3 edgeDistance = weight * altitudes;
        float edgeFade = smoothstep(0.0, 0.10, min(edgeDistance.x,min(edgeDistance.y,edgeDistance.z)));
        float distanceToEye = length(eyePosition);
        float distanceFade = 1.0 - smoothstep(45.0, 70.0, distanceToEye);
        float coverage = textureLod(tex0, displacementUv, 0.0).a;
        // The PSP assets normally do not contain a separate height map. Its
        // generated height is based on colour, so remove the local average:
        // a bright painted stripe or overall lightness must not lift a road.
        // Keep the alpha lookup in one helper so the portable renderer can
        // use its bound colour texture instead of a generated normal map.
        vec2 texel = 1.0 / vec2(max(textureSize(tex0, 0), ivec2(1)));
        vec2 sampleStep = texel * 6.0;
        float height = displacementHeight(displacementUv);
        float localHeight = (displacementHeight(displacementUv + vec2(sampleStep.x, 0.0)) +
                             displacementHeight(displacementUv - vec2(sampleStep.x, 0.0)) +
                             displacementHeight(displacementUv + vec2(0.0, sampleStep.y)) +
                             displacementHeight(displacementUv - vec2(0.0, sampleStep.y))) * 0.25;
        float detailHeight = clamp(height-localHeight, -0.25, 0.25);
        float opaque = smoothstep(0.98, 1.0, coverage);
        // Preserve authored terrain shape: smoothing independently decoded
        // sectors creates steps and triangular bulges at their boundaries.
        vec3 groundNormalEye = dot(faceEye,upEye) < 0.0 ? -faceEye : faceEye;
        eyePosition += groundNormalEye * (detailHeight * 0.08 * edgeFade * distanceFade * opaque * ground);
    }
    vec4 eye = vec4(eyePosition,1.0);
    gl_Position = gl_ProjectionMatrix*eye;
    vEye = eye.xyz;
    vNormal = gl_NormalMatrix*normal;
    vec3 nativeNormal = safeNormal(vNormal,vec3(0.0,0.0,1.0));
    vec3 nativeIncident = safeNormal(eye.xyz,vec3(0.0,0.0,1.0));
    vec3 nativeReflection = reflect(nativeIncident,nativeNormal);
    vNativeEnvironmentDirection = nativeReflection;
    float nativeDenominator = 2.0*sqrt(dot(nativeReflection.xy,nativeReflection.xy) +
        (nativeReflection.z+1.0)*(nativeReflection.z+1.0));
    vNativeEnvironmentUV = clamp(nativeReflection.xy/max(nativeDenominator,0.00001)+vec2(0.5),0.0,1.0);
    vec4 tangent = controlIn[0].tangent*weight.x + controlIn[1].tangent*weight.y + controlIn[2].tangent*weight.z;
    vTangent = vec4(mat3(gl_ModelViewMatrix)*tangent.xyz,tangent.w);
    vShadow = gl_TextureMatrix[2]*eye;
    vActorShadow = gl_TextureMatrix[4]*(gl_ModelViewMatrixInverse*eye);
    vColor = controlIn[0].color*weight.x + controlIn[1].color*weight.y + controlIn[2].color*weight.z;
    vTex0 = (controlIn[0].tex0*weight.x + controlIn[1].tex0*weight.y + controlIn[2].tex0*weight.z).xy;
    vTex1 = (controlIn[0].tex1*weight.x + controlIn[1].tex1*weight.y + controlIn[2].tex1*weight.z).xy;
    vGeometryAo = clamp((controlIn[0].tex2*weight.x + controlIn[1].tex2*weight.y + controlIn[2].tex2*weight.z).x,0.0,1.0);
}
)GLSL";

}
