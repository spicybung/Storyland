#ifdef GL_ARB_shader_texture_lod
#extension GL_ARB_shader_texture_lod : enable
#endif

uniform sampler2D tex0;
uniform sampler2D tex1;
uniform int uUseTexture;
uniform int uRenderMode;
uniform int uPrelightMode;
uniform int uChristmasGround;
uniform vec3 uFogColor;
uniform float uPspTextureScale;
uniform vec2 uPspTextureSize;
uniform vec2 uPspRasterScale;
uniform vec2 uPspEnvironmentSize;
uniform float uPspMaxMipLevel;
uniform float uPspTextureLodBias;
uniform int uPspTextureLodMode;
uniform float uPspTextureLodSlope;
uniform float uPspEnvironmentStrength;
uniform int uDualTextureUvSet;
uniform int uDualTextureMode;
uniform float uDualTextureStrength;
uniform vec3 uDualTextureScale;

varying vec4 vPspColor;
varying float vPspFog;
varying float vPspClipW;
varying vec2 vTex0;
varying vec2 vTex1;
varying vec2 vNativeEnvironmentUV;
varying vec3 vPspEnvironmentColor;

vec4 pspTexel(sampler2D raster, vec2 uv, float level) {
#if defined(GL_ES)
    return floor(textureLod(raster, uv, level) * 255.0 + 0.5);
#elif defined(GL_ARB_shader_texture_lod)
    return floor(texture2DLod(raster, uv, level) * 255.0 + 0.5);
#else
    return floor(texture2D(raster, uv) * 255.0 + 0.5);
#endif
}

vec4 pspBilinear(sampler2D raster, vec2 uv, float level, vec2 textureSize) {
    vec2 size = max(floor(textureSize / exp2(level)), vec2(1.0));
    vec2 position = uv * size * 16.0;
    position = sign(position) * floor(abs(position)) - 8.0;
    vec2 integerPosition = floor(position / 16.0);
    vec2 weight = position - integerPosition * 16.0;
    vec2 origin = (integerPosition + 0.5) / size;
    vec2 texel = 1.0 / size;
    vec4 topLeft = pspTexel(raster, origin, level);
    vec4 topRight = pspTexel(raster, origin + vec2(texel.x, 0.0), level);
    vec4 bottomLeft = pspTexel(raster, origin + vec2(0.0, texel.y), level);
    vec4 bottomRight = pspTexel(raster, origin + texel, level);
    vec4 top = floor((topLeft * (16.0 - weight.x) + topRight * weight.x) / 16.0);
    vec4 bottom = floor((bottomLeft * (16.0 - weight.x) + bottomRight * weight.x) / 16.0);
    return floor((top * (16.0 - weight.y) + bottom * weight.y) / 16.0);
}

float pspLog16(float value) {
    float normalized = abs(value);
    float exponent = 0.0;
    if (normalized < 1.0) {
        normalized *= 8.507059173023462e37;
        if (normalized < 1.0) {
            float mantissa = 0.0;
            if (normalized >= 0.5) { normalized -= 0.5; mantissa += 8.0; }
            if (normalized >= 0.25) { normalized -= 0.25; mantissa += 4.0; }
            if (normalized >= 0.125) { normalized -= 0.125; mantissa += 2.0; }
            if (normalized >= 0.0625) mantissa += 1.0;
            return -2032.0 + mantissa;
        }
        exponent = -126.0;
    }
    if (normalized >= 1.8446744073709552e19) {
        normalized *= 5.421010862427522e-20;
        exponent += 64.0;
    }
    if (normalized >= 4294967296.0) {
        normalized *= 2.3283064365386963e-10;
        exponent += 32.0;
    }
    if (normalized >= 65536.0) {
        normalized *= 0.0000152587890625;
        exponent += 16.0;
    }
    if (normalized >= 256.0) {
        normalized *= 0.00390625;
        exponent += 8.0;
    }
    if (normalized >= 16.0) {
        normalized *= 0.0625;
        exponent += 4.0;
    }
    if (normalized >= 4.0) {
        normalized *= 0.25;
        exponent += 2.0;
    }
    if (normalized >= 2.0) {
        normalized *= 0.5;
        exponent += 1.0;
    }
    return exponent * 16.0 + floor((normalized - 1.0) * 16.0);
}

vec4 pspSampleTexture(vec2 uv) {
    if (uPspTextureSize.x <= 0.0 || uPspTextureSize.y <= 0.0)
        return floor(texture2D(tex0, uv) * 255.0 + 0.5);
#if !defined(GL_ES) && !defined(GL_ARB_shader_texture_lod)
    // A legacy driver without explicit fragment LOD retains hardware filtering.
    return floor(texture2D(tex0, uv) * 255.0 + 0.5);
#else
    if (uPspMaxMipLevel <= 0.0) return pspBilinear(tex0, uv, 0.0, uPspTextureSize);
    float detail = 0.0;
    if (uPspTextureLodMode != 1) {
        float reciprocalW = 1.0 / vPspClipW;
        if (uPspTextureLodMode == 2) {
            detail = 16.0 + pspLog16(uPspTextureLodSlope) - pspLog16(reciprocalW);
        } else {
            vec2 projectedUv = uv * reciprocalW * uPspTextureSize;
            // Derivatives are per host pixel. Express them per native raster pixel.
            vec2 scale = uPspRasterScale.x > 0.0 ? uPspRasterScale : vec2(1.0);
            vec2 horizontal = abs(dFdx(projectedUv)) * scale.x;
            vec2 vertical = abs(dFdy(projectedUv)) * scale.y;
            float gradient = max(max(horizontal.x, horizontal.y), max(vertical.x, vertical.y));
            detail = pspLog16(gradient) - pspLog16(reciprocalW);
        }
    }
    detail = clamp(detail + floor(uPspTextureLodBias * 16.0), 0.0, uPspMaxMipLevel * 16.0);
    float level = floor(detail / 16.0);
    float fraction = detail - level * 16.0;
    vec4 first = pspBilinear(tex0, uv, level, uPspTextureSize);
    if (fraction == 0.0 || level >= uPspMaxMipLevel) return first;
    vec4 second = pspBilinear(tex0, uv, level + 1.0, uPspTextureSize);
    return floor((first * (16.0 - fraction) + second * fraction) / 16.0);
#endif
}

void main() {
    vec4 primary = floor(clamp(vPspColor / vPspClipW, 0.0, 255.0) + 0.0001);
    vec4 color = primary;
    if (uUseTexture != 0) {
        vec4 texel = pspSampleTexture(vTex0);
        float scale = uPrelightMode == 0 ? uPspTextureScale : 1.0;
        color.rgb = floor(texel.rgb * (primary.rgb + 1.0) * scale / 256.0);
        color.a = floor(texel.a * (primary.a + 1.0) / 256.0);
    }

    color = clamp(color, 0.0, 255.0);
    float fog = floor(clamp(vPspFog / vPspClipW, 0.0, 255.0) + 0.0001);
    vec3 fogColor = floor(clamp(uFogColor, 0.0, 1.0) * 255.0 + 0.0001);
    if (uPrelightMode != 1) {
        color.rgb = floor((color.rgb * fog + fogColor * (255.0 - fog) + 255.0) / 256.0);
    }
    if (uDualTextureMode == 2 && uPrelightMode == 0 && (uRenderMode == 0 || uRenderMode == 2)) {
        vec2 environmentUv = vNativeEnvironmentUV * uDualTextureScale.xy;
        vec4 texel = uPspEnvironmentSize.x > 0.0 && uPspEnvironmentSize.y > 0.0
            ? pspBilinear(tex1, environmentUv, 0.0, uPspEnvironmentSize)
            : floor(texture2D(tex1, environmentUv) * 255.0 + 0.5);
        vec3 primaryEnvironment = floor(clamp(vPspEnvironmentColor / vPspClipW,0.0,255.0) + 0.0001);
        vec3 environment = clamp(floor(2.0 * texel.rgb * (primaryEnvironment + 1.0) / 256.0),0.0,255.0);
        float amount = floor(clamp(uDualTextureStrength * 0.5 * uPspEnvironmentStrength,0.0,1.0) * 255.0);
        vec3 source = floor((2.0 * environment + 1.0) * (2.0 * amount + 1.0) / 1024.0);
        vec3 destination = floor((2.0 * color.rgb + 1.0) * (2.0 * (255.0 - amount) + 1.0) / 1024.0);
        color.rgb = clamp(source + destination,0.0,255.0);
    }
    if (uChristmasGround != 0 && uPrelightMode == 0 && (uRenderMode == 0 || uRenderMode == 2)) {
        float luminance = dot(color.rgb, vec3(0.2126, 0.7152, 0.0722));
        color.rgb = clamp(luminance * vec3(0.78, 0.94, 1.16), 0.0, 255.0);
    }
    gl_FragColor = color / 255.0;
}
