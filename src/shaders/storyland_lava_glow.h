#pragma once

inline constexpr const char* StorylandLavaGlowVertex=R"GLSL(#version 120
varying vec2 uv;
void main(){gl_Position=gl_Vertex;uv=gl_MultiTexCoord0.xy;}
)GLSL";

inline constexpr const char* StorylandLavaGlowFragment=R"GLSL(#version 120
uniform sampler2D scene;
uniform vec2 pixel;
varying vec2 uv;
vec3 lavaGlow(vec2 delta) {
 vec3 c=texture2D(scene,uv+delta).rgb;
 float hot=smoothstep(.68,.94,c.r)*smoothstep(.12,.25,c.r-c.g)*smoothstep(.18,.38,c.r-c.b);
 return vec3(c.r,c.g*.7,c.b*.4)*hot;
}
void main() {
 vec3 glow=lavaGlow(pixel*vec2(-3.0,-3.0))+lavaGlow(pixel*vec2(3.0,-3.0));
 glow+=lavaGlow(pixel*vec2(-3.0,3.0))+lavaGlow(pixel*vec2(3.0,3.0));
 gl_FragColor=vec4(glow*.035,0.0);
})GLSL";
