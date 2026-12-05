#version 120

varying vec4 vColor;
varying vec2 vTex0, vTex1;
varying vec3 vEye, vNormal;
varying float vGeometryAo;

void main() {
    vec4 eye = gl_ModelViewMatrix * gl_Vertex;
    gl_Position = gl_ProjectionMatrix * eye;
    vEye = eye.xyz;
    vNormal = gl_NormalMatrix * gl_Normal;
    vColor = gl_Color;
    vTex0 = gl_MultiTexCoord0.xy;
    vTex1 = gl_MultiTexCoord1.xy;
    vGeometryAo = clamp(gl_MultiTexCoord2.x, 0.0, 1.0);
}
