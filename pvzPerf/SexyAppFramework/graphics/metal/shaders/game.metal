#include <metal_stdlib>
#include "../MetalShaderTypes.h"
using namespace metal;
#include "present.h"

// Native MSL port of d3d12/shaders/game.hlsl and vulkan/shaders/game_ps.frag.
// All textures contain encoded UNORM RGB, including the scene render target.
#ifndef PVZ_METAL_DIRECT_ONLY
// Use Tier 2 argument buffers, with 4096 encoded texture descriptors at ID 0.
struct MetalGameImages
{
    array<texture2d<float>, 4096> images [[id(0)]];
};
#endif

struct MetalGameVaryings
{
    float4 position [[position]];
    float4 color;
    float2 uv;
    unsigned int slot [[flat]];
    unsigned int samplerIndex [[flat]];
};

vertex MetalGameVaryings pvz_game_vertex(
    unsigned int id [[vertex_id]],
    const device MetalGpuVertex* vertices [[buffer(0)]],
    constant MetalSceneConstants& scene [[buffer(1)]])
{
    const device MetalGpuVertex& v = vertices[id];
    const float2 ndc = float2(v.position[0], v.position[1]) /
        float2(scene.sceneWidth, scene.sceneHeight) * 2.0f - 1.0f;
    MetalGameVaryings result;
    result.position = float4(ndc.x, -ndc.y, 0.0f, 1.0f);
    result.color = float4(v.color[0], v.color[1], v.color[2], v.color[3]);
    result.uv = float2(v.uv[0], v.uv[1]);
    result.slot = v.slot;
    result.samplerIndex = v.samplerIndex;
    return result;
}

// Scalar fields keep a four-byte alignment when mixed with raw quads.
struct RectangleRecord {
    float position[4];
    float scale[2];
    uint tint, flags;
    float axes[4];
    float bounds[4];
};
static_assert(sizeof(RectangleRecord) == 64, "Rectangle stride");

vertex MetalGameVaryings pvz_rectangle_vertex(
    uint id [[vertex_id]], uint instance [[instance_id]],
    const device RectangleRecord* data [[buffer(0)]],
    constant MetalSceneConstants& scene [[buffer(1)]])
{
    const device RectangleRecord& r = data[instance];
    uint alt = ((id & 1u) << 1u) + 1u - (id >> 1u);
    uint corner = (r.flags & 0x01000000u) != 0u ? alt : id;
    uint2 side = uint2(corner >> 1u, corner & 1u);
    if ((r.flags & 0x00080000u) != 0u) {
        side.y = 1u - side.y;
        float x = r.position[2] + side.x, y = r.position[3] + side.y;
        float px = r.bounds[2 * side.x], py = r.bounds[2 * side.y + 1];
        bool edge = x == 0.0f || x == 15.0f || y == 0.0f;
        float2 wave = float2(0.0f);
        if (!edge && y != 5.0f) {
            wave.x = sin(py + r.axes[0] * 1.5f) * 0.004f + sin(py + r.axes[1] * 1.5f) * 0.005f;
            wave.y = sin(px * 4.0f + r.axes[3] * 2.5f) * 0.005f +
                sin(px * 2.0f + r.axes[2] * 2.5f) * 0.04f + sin(px * 3.0f + r.axes[0] * 2.5f) * 0.02f;
        }
        float2 base = float2(x / 15.0f, y / 5.0f);
        float2 xy = float2((704.0f / 15.0f) * x + 45.0f + r.position[0], 30.0f * y + 288.0f + r.position[1]);
        float2 ndc = xy / float2(scene.sceneWidth, scene.sceneHeight) * 2.0f - 1.0f;
        float alpha = edge ? 32.0f : r.tint != 0u ? 48.0f : x <= 7.0f ? 192.0f : 128.0f;
        return {float4(ndc.x, -ndc.y, 0.0f, 1.0f), float4(1, 1, 1, alpha / 255.0f),
            (base + wave) + base, r.flags & 0xfe000fffu, 3u};
    }
    float2 delta = float2(side) * float2(r.scale[0], r.scale[1]);
    float2 pos;
    if ((r.flags & 0x00200000u) != 0u) {
        float angle = r.position[2] * 0.017453292f;
        float s = sin(angle), c = cos(angle);
        delta += float2(r.axes[0], r.axes[1]);
        pos = float2(c, s) * delta.x + float2(-s, c) * delta.y;
    } else {
        float2 angle = float2(r.position[2], r.position[3]) * 0.017453292f;
        float2 s = sin(angle), c = cos(angle);
        float2 point = float2(c.x, s.x) * delta.x + float2(-s.y, c.y) * delta.y;
        pos = float2(r.axes[0], r.axes[2]) * point.x + float2(r.axes[1], r.axes[3]) * point.y;
    }
    pos += float2(r.position[0], r.position[1]);
    float4 color = float4((uint4(r.tint) >> uint4(16, 8, 0, 24)) & 255u) / 255.0f;
    float2 uv = float2(r.bounds[side.x * 2u], r.bounds[side.y * 2u + 1u]);
    float2 ndc = pos / float2(scene.sceneWidth, scene.sceneHeight) * 2.0f - 1.0f;
    return {float4(ndc.x, -ndc.y, 0.0f, 1.0f), color, uv, r.flags & 0xfe000fffu, 1u};
}

vertex MetalGameVaryings pvz_pool_vertex(
    unsigned int id [[vertex_id]],
    const device MetalPoolVertex* vertices [[buffer(0)]],
    constant MetalSceneConstants& scene [[buffer(1)]],
    constant MetalPoolConstants& p [[buffer(3)]])
{
    const device MetalPoolVertex& grid = vertices[id];
    const float x = grid.x, y = grid.y, px = grid.phaseX, py = grid.phaseY;
    const float2 base = float2(x / 15.0f, y / 5.0f);
    float2 wave = 0.0f;
    if (x != 0.0f && x != 15.0f && y != 0.0f && y != 5.0f)
    {
        if (p.layer == 0u)
            wave = float2(
                sin(py + p.time2) * 0.002f + sin(py + p.time1) * 0.005f,
                sin(px + p.time5) * 0.01f + sin(px + p.time3) * 0.015f + sin(px + p.time1) * 0.005f);
        else if (p.layer == 1u)
            wave = float2(
                sin(py * 0.2f + p.time2) * 0.015f + sin(py * 0.2f + p.time1) * 0.012f,
                sin(px * 0.2f + p.time5) * 0.005f + sin(px * 0.2f + p.time3) * 0.015f + sin(px * 0.2f + p.time1) * 0.02f);
        else
            wave = float2(
                sin(py + p.time1 * 1.5f) * 0.004f + sin(py + p.time2 * 1.5f) * 0.005f,
                sin(px * 4.0f + p.time5 * 2.5f) * 0.005f + sin(px * 2.0f + p.time3 * 2.5f) * 0.04f + sin(px * 3.0f + p.time1 * 2.5f) * 0.02f);
    }
    const float2 position = p.layer == 2u ?
        float2((704.0f / 15.0f) * x + 45.0f, 30.0f * y + 288.0f) :
        float2((p.width / 15.0f) * x + 35.0f, (p.height / 5.0f) * y + 279.0f);
    float alpha = 255.0f;
    if (p.layer == 2u)
        alpha = (x == 0.0f || x == 15.0f || y == 0.0f) ? 32.0f :
            (p.night != 0u ? 48.0f : (x <= 7.0f ? 192.0f : 128.0f));
    const float2 ndc = (position + float2(p.transX, p.transY)) /
        float2(scene.sceneWidth, scene.sceneHeight) * 2.0f - 1.0f;
    MetalGameVaryings result;
    result.position = float4(ndc.x, -ndc.y, 0.0f, 1.0f);
    result.color = float4(1.0f, 1.0f, 1.0f, alpha / 255.0f);
    result.uv = base + wave;
    if (p.layer == 2u) result.uv += base;
    result.slot = p.slot;
    result.samplerIndex = p.samplerIndex;
    return result;
}

static float3 pvz_rgb_to_hsl(float3 rgb)
{
    float maxval = max(rgb.r, rgb.g);
    maxval = max(maxval, rgb.b);
    float minval = min(rgb.r, rgb.g);
    minval = min(minval, rgb.b);
    const float l = (minval + maxval) / 2.0f;
    if (l <= 0.0f)
        return float3(0.0f, 0.0f, l);
    const float delta = maxval - minval;
    float s = delta;
    if (s <= 0.0f)
        return float3(0.0f, s, l);
    s /= l <= 0.5f ? (minval + maxval) : (2.0f - minval - maxval);
    const float r2 = (maxval - rgb.r) / delta;
    const float g2 = (maxval - rgb.g) / delta;
    const float b2 = (maxval - rgb.b) / delta;
    float h;
    if (maxval == rgb.r)
        h = rgb.g == minval ? (5.0f + b2) : (1.0f - g2);
    else if (maxval == rgb.g)
        h = rgb.b == minval ? (1.0f + r2) : (3.0f - b2);
    else
        h = rgb.r == minval ? (3.0f + g2) : (5.0f - r2);
    h /= 6.0f;
    return float3(h, s, l);
}

static float3 pvz_hsl_to_rgb(float3 hsl)
{
    float h = hsl.x;
    const float sl = hsl.y;
    const float l = hsl.z;
    const float v = l <= 0.5f ? l * (1.0f + sl) : l + sl - l * sl;
    if (v <= 0.0f)
        return float3(0.0f);
    const float y = 2.0f * l - v;
    const float sv = (v - y) / v;
    h *= 6.0f;
    const int sextant = clamp(int(h), 0, 5);
    const float vsf = v * sv * (h - float(sextant));
    const float x = y + vsf;
    const float z = v - vsf;
    switch (sextant)
    {
    case 0: return float3(v, x, y);
    case 1: return float3(z, v, y);
    case 2: return float3(y, v, x);
    case 3: return float3(y, z, v);
    case 4: return float3(x, y, v);
    case 5: return float3(v, y, z);
    }
    return float3(0.0f);
}

static float3 pvz_filter_rgb(float3 rgb, unsigned int kind)
{
    if (kind == 0u)
        return rgb;
    if (kind == 1u)
        return float3(1.0f);
    float3 hsl = pvz_rgb_to_hsl(rgb);
    hsl.y *= kind == 2u ? 0.2f : 0.3f;
    hsl.z *= kind == 2u ? 1.8f : 1.2f;
    const float3 bytes = clamp(pvz_hsl_to_rgb(hsl) * 255.0f, 0.0f, 255.0f);
    return float3(int3(bytes)) / 255.0f;
}

static float4 pvz_filter_sample(float4 source, unsigned int slot, bool straight)
{
    const bool generated = (slot & 0x80000000u) != 0u;
    const unsigned int kind = (slot >> 28u) & 3u;
    if (kind != 0u)
    {
        float3 rgb = source.rgb;
        if (generated)
            rgb = source.a > 0.0f ? rgb / source.a : float3(0.0f);
        const float3 filtered = pvz_filter_rgb(rgb, kind);
        source.rgb = straight ? filtered : filtered * source.a;
    }
    else if (generated)
    {
        if (straight)
            source.rgb = source.a > 0.0f ? source.rgb / source.a : float3(0.0f);
    }
    else if (!straight)
        source.rgb *= source.a;
    return source;
}

static float4 pvz_filter_tap(texture2d<float> image, int2 pixel, int2 size, uint slot)
{
    float4 texel = image.read(uint2(clamp(pixel, int2(0), size - 1)));
    if ((slot & 0x04000000u) != 0u) texel.a = 1.0f;
    return pvz_filter_sample(texel, slot, false);
}

static float4 pvz_shade_fragment(MetalGameVaryings input, constant MetalSceneConstants& scene,
    texture2d<float> image, sampler imageSampler)
{
    const unsigned int slot = input.slot;
    // The rectangle path uses linear clamp. Preserve the source texels' alpha
    // when filtering a raw sprite, including when rendering to a cache.
    if (input.samplerIndex == 1u && (slot & 0x30000000u) != 0u && (slot & 0xc8000000u) == 0u) {
        int2 size = int2(image.get_width(), image.get_height());
        float2 position = input.uv * float2(size) - 0.5f;
        int2 base = int2(floor(position));
        float2 weight = fract(position);
        float4 top = mix(pvz_filter_tap(image, base, size, slot),
            pvz_filter_tap(image, base + int2(1, 0), size, slot), weight.x);
        float4 bottom = mix(pvz_filter_tap(image, base + int2(0, 1), size, slot),
            pvz_filter_tap(image, base + int2(1, 1), size, slot), weight.x);
        float4 filtered = mix(top, bottom, weight.y);
        if (scene.premultipliedOutput != 0u)
            return float4(filtered.rgb * input.color.rgb, filtered.a) * input.color.a;
        filtered.rgb = filtered.a > 0.0f ? filtered.rgb / filtered.a : float3(0.0f);
        return filtered * input.color;
    }
    float4 source = image.sample(imageSampler, input.uv, level(0.0f));
    if ((slot & 0x04000000u) != 0u)
        source.a = 1.0f;
    // The hardware sampler filters the texture before color and alpha operations.
    const bool premultiply = scene.premultipliedOutput != 0u;
    source = pvz_filter_sample(source, slot, !premultiply);
    if (premultiply)
        return float4(source.rgb * input.color.rgb * input.color.a, source.a * input.color.a);
    return source * input.color;
}

#ifndef PVZ_METAL_DIRECT_ONLY
fragment float4 pvz_game_fragment(MetalGameVaryings input [[stage_in]],
    constant MetalSceneConstants& scene [[buffer(1)]],
    constant MetalGameImages& resources [[buffer(2)]],
    array<sampler, 4> samplers [[sampler(0)]])
{
    return pvz_shade_fragment(input, scene, resources.images[input.slot & 0xfffu], samplers[input.samplerIndex]);
}
#else
fragment float4 pvz_game_fragment(MetalGameVaryings input [[stage_in]],
    constant MetalSceneConstants& scene [[buffer(1)]],
    texture2d<float> image [[texture(0)]],
    array<sampler, 4> samplers [[sampler(0)]])
{
    return pvz_shade_fragment(input, scene, image, samplers[input.samplerIndex]);
}
#endif

struct MetalPresentVaryings
{
    float4 position [[position]];
    float2 uv;
};

vertex MetalPresentVaryings pvz_present_vertex(uint id [[vertex_id]])
{
    const float2 uv = float2((id << 1u) & 2u, id & 2u);
    return {float4(uv * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 0.0f, 1.0f), uv};
}

fragment float4 pvz_present_fragment(MetalPresentVaryings input [[stage_in]],
    texture2d<float> scene [[texture(0)]], sampler linearClamp [[sampler(0)]])
{
    return pvz_sample_scene(scene, linearClamp, input.uv);
}
