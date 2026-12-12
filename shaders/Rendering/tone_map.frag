#version 460 core

layout(binding = 0) uniform sampler2D sceneColor;
layout(binding = 1) uniform sampler2D bloomColor;
uniform float exposure;
uniform float bloomStrength;
uniform float bloomDownsampleFactor;

out vec4 fragmentColor;

vec3 linearToSrgb(vec3 color) {
    return mix(1.055 * pow(color, vec3(1.0 / 2.4)) - 0.055, 12.92 * color,
               lessThanEqual(color, vec3(0.0031308)));
}

void main() {
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec3 scene = max(texelFetch(sceneColor, pixel, 0).rgb * exposure, 0.0);
    // Each bloom texel covers a fixed block of scene pixels, including at odd window sizes.
    vec2 bloomSizeInPixels = bloomDownsampleFactor * vec2(textureSize(bloomColor, 0));
    vec2 bloomUv = gl_FragCoord.xy / bloomSizeInPixels;
    vec3 hdr = scene + bloomStrength * textureLod(bloomColor, bloomUv, 0.0).rgb;
    vec3 mapped = hdr / (vec3(1.0) + hdr);
    fragmentColor = vec4(linearToSrgb(mapped), 1.0);
}
