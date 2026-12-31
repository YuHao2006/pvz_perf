#include "filter_rgb.glsl"

// Only linear, clamp-to-edge rectangles can enter the filtered sprite path.
// Apply the colour transform to each texel before interpolating premultiplied RGB.
highp vec4 spriteTap(ivec2 coord, ivec2 extent, uint filterKind)
{
    highp vec4 texel = texelFetch(sampler2D(images[nonuniformEXT(slot & 0xfffu)],
        samplers[nonuniformEXT(samplerIndex)]), clamp(coord, ivec2(0), extent - 1), 0);
    if ((slot & 0x04000000u) != 0u) texel.a = 1.0;
    return vec4(filterRgb(texel.rgb, filterKind) * texel.a, texel.a);
}

vec4 sampleSprite(vec2 coord)
{
    uint filterKind = (slot >> 28u) & 3u;
    if (filterKind == 0u) {
        vec4 source = textureLod(sampler2D(images[nonuniformEXT(slot & 0xfffu)],
            samplers[nonuniformEXT(samplerIndex)]), coord, 0.0);
        if ((slot & 0x04000000u) != 0u) source.a = 1.0;
        return source;
    }
    ivec2 extent = textureSize(sampler2D(images[nonuniformEXT(slot & 0xfffu)],
        samplers[nonuniformEXT(samplerIndex)]), 0);
    highp vec2 position = coord * vec2(extent) - 0.5;
    ivec2 base = ivec2(floor(position));
    highp vec2 weight = fract(position);
    highp vec4 top = mix(spriteTap(base, extent, filterKind),
        spriteTap(base + ivec2(1, 0), extent, filterKind), weight.x);
    highp vec4 bottom = mix(spriteTap(base + ivec2(0, 1), extent, filterKind),
        spriteTap(base + ivec2(1, 1), extent, filterKind), weight.x);
    return mix(top, bottom, weight.y);
}
