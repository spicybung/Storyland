#version 120
#define FSIN varying
#define texture texture2D
#define FRAGCOLOR(c) gl_FragColor=(c)
uniform vec3 uFogColor;
uniform int uPrelightMode,uRenderMode;
uniform float uChristmasNeutralAmount;
#define u_fogColor vec4(uFogColor,1.0)
void DoAlphaTest(float a){if(a<.08)discard;}
uniform sampler2D tex0;
uniform vec4 u_colorscale;

FSIN vec4 v_color;
FSIN vec2 v_tex0;
FSIN float v_fog;

void
main(void)
{
	vec4 color;
	color = v_color*texture(tex0, vec2(v_tex0.x, 1.0-v_tex0.y))*u_colorscale;
	color.rgb = clamp(color.rgb, 0.0, 1.0);
	color.rgb = mix(u_fogColor.rgb, color.rgb, v_fog);
	DoAlphaTest(color.a);
	if(uChristmasNeutralAmount>0.0&&uPrelightMode==0&&(uRenderMode==0||uRenderMode==2)) {
		float luminance=dot(color.rgb,vec3(.2126,.7152,.0722));
		color.rgb=mix(color.rgb,vec3(luminance),clamp(uChristmasNeutralAmount,0.0,1.0));
	}

	FRAGCOLOR(color);
}

