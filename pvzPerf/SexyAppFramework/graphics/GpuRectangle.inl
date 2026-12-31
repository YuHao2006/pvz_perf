#pragma once
#include "GpuRectangle.h"
#include "GpuTexturedQuad.h"
#include <cmath>
#include <cstring>
#include <span>

namespace Sexy {
// Bound-texture backends can batch a raw sprite with its colour-filtered
// variant. Filtered render targets still need the general unpremultiply path.
inline bool UseBoundSpriteShader(std::uint32_t flags, unsigned sampler)
{
    constexpr auto generated = 0x80000000u;
    if (flags & (GpuVertex::kIndependentColorFilter | GpuVertex::kAlphaEdgeFilter))
        return false;
    return !(flags & GpuVertex::kColorFilterMask) || (sampler == 1 && !(flags & generated));
}

template<class Point>
bool IsParallelogram(const Point& origin, const Point& vertical, const Point& horizontal, const Point& opposite) {
    return std::abs((origin.x - vertical.x) + (opposite.x - horizontal.x)) < 0.001f &&
           std::abs((origin.y - vertical.y) + (opposite.y - horizontal.y)) < 0.001f;
}

template<class Point>
bool IsParallelogram(const Point* points) {
    return IsParallelogram(points[0], points[1], points[2], points[3]);
}

// All geometry conversions end here, at the write cursor. The second layer
// reuses the pose in registers, never the contents of the upload buffer.
#if defined(_MSC_VER)
__forceinline
#else
inline
#endif
void WriteRectangleRecords(RectangleWriteRange& run, const RectanglePose& pose,
    float xx, float xy, float yx, float yy, const TextureRegion& region, std::uint32_t flags,
    std::uint32_t tint, bool additive, std::uint32_t additiveTint)
{
    const float width = pose.scaleX * region.mWidth;
    const float height = pose.scaleY * region.mHeight;
    const auto write = [&](RectangleRecord& output, std::uint32_t color, std::uint32_t material) {
        output.pose.x = pose.x;
        output.pose.y = pose.y;
        output.pose.skewX = pose.skewX;
        output.pose.skewY = pose.skewY;
        output.pose.scaleX = width;
        output.pose.scaleY = height;
        output.tint = color;
        output.flags = material;
        output.xx = xx;
        output.xy = xy;
        output.yx = yx;
        output.yy = yy;
        output.u0 = region.mU0;
        output.v0 = region.mV0;
        output.u1 = region.mU1;
        output.v1 = region.mV1;
    };
    write(*run.next++, tint, flags);
    if (additive)
        write(*run.next++, additiveTint, flags | GpuRectangle::MixedAdditive);
}

inline void WriteParticleLayers(RectangleWriteRange& run, const RectanglePose& pose,
    const TextureRegion& region, float left, float top, std::uint32_t tint, bool additive)
{
    WriteRectangleRecords(run, pose, left * pose.scaleX, top * pose.scaleY, 0, 0, region,
        run.material | GpuRectangle::Particle, tint, additive, tint);
}

inline void WriteRectangleLayers(RectangleWriteRange& run, RectanglePose pose,
    float xx, float xy, float yx, float yy, const TextureRegion& region, float left, float top,
    std::uint32_t tint, bool additive = false, std::uint32_t additiveTint = 0)
{
    if (left != 0 || top != 0) {
        const float ax = pose.skewX * 0.017453292f;
        const float ay = pose.skewY * 0.017453292f;
        const float a = std::cos(ax) * pose.scaleX, b = std::sin(ax) * pose.scaleX;
        const float c = -std::sin(ay) * pose.scaleY, d = std::cos(ay) * pose.scaleY;
        pose.x += (xx * a + xy * b) * left + (xx * c + xy * d) * top;
        pose.y += (yx * a + yy * b) * left + (yx * c + yy * d) * top;
    }
    WriteRectangleRecords(run, pose, xx, xy, yx, yy, region, run.material, tint, additive, additiveTint);
}

inline void WriteRectangle(RectangleWriteRange& run, const GpuRectangle& rectangle)
{
    WriteRectangleLayers(run, rectangle.pose, rectangle.xx, rectangle.xy, rectangle.yx, rectangle.yy,
        rectangle.region, rectangle.left, rectangle.top, rectangle.tint);
}

template<class Point>
void WriteImageRectangle(RectangleRecord& output, const Point& origin, const Point& vertical,
    const Point& horizontal, float u0, float v0, float u1, float v1, std::uint32_t tint, std::uint32_t flags)
{
    output.pose.x = origin.x;
    output.pose.y = origin.y;
    output.pose.skewX = 0;
    output.pose.skewY = 0;
    output.pose.scaleX = 1;
    output.pose.scaleY = 1;
    output.tint = tint;
    output.flags = flags;
    output.xx = horizontal.x - origin.x;
    output.xy = vertical.x - origin.x;
    output.yx = horizontal.y - origin.y;
    output.yy = vertical.y - origin.y;
    output.u0 = u0;
    output.v0 = v0;
    output.u1 = u1;
    output.v1 = v1;
}

template<class Vertex>
bool HasRectangularUVs(const Vertex* v) {
    const bool columns = v[0].u == v[1].u && v[0].v == v[2].v &&
                         v[3].u == v[2].u && v[3].v == v[1].v;
    const bool rows = v[0].u == v[2].u && v[0].v == v[1].v &&
                      v[3].u == v[1].u && v[3].v == v[2].v;
    return columns || rows;
}

// Native callers can supply an existing strip list. Preserve the entire list
// when any corner needs independent color, coordinates or sampling.
inline bool CanInstance(std::span<const GpuVertex> vertices) {
    if (vertices.size() % 4 != 0) return false;
    for (size_t i = 0; i < vertices.size(); i += 4) {
        const auto* v = vertices.data()+i;
        if (v->sampler != 1u || !IsParallelogram(v)) return false;
        for (unsigned j = 1; j < 4; ++j)
            if (v[j].slot != v->slot || v[j].sampler != v->sampler ||
                std::memcmp(&v[j].r,&v->r,4*sizeof(float)) != 0)
                return false;
        if (!HasRectangularUVs(v)) return false;
        for (float channel : {v->r,v->g,v->b,v->a})
            if (!(channel >= 0 && channel <= 1) ||
                std::abs(channel*255.f - std::round(channel*255.f)) > 0.0001f)
                return false;
    }
    return true;
}

inline void WriteVertexRectangle(RectangleRecord& output, const GpuVertex* v, uint32_t flags) {
    const auto byte = [](float c) { return uint32_t(c*255.f+0.5f); };
    const auto tint = (byte(v->a)<<24) | (byte(v->r)<<16) | (byte(v->g)<<8) | byte(v->b);
    const bool rows = v[0].u != v[1].u || v[0].v != v[2].v;
    WriteImageRectangle(output, v[0], v[1+rows], v[2-rows], v[0].u, v[0].v, v[3].u, v[3].v,
        tint, flags & GpuRectangle::MaterialMask);
}

inline void WriteBoundRectangles(std::byte* destination, std::span<const GpuVertex> vertices, uint32_t flags)
{
    auto* output = reinterpret_cast<RectangleRecord*>(destination);
    for (size_t i = 0; i < vertices.size(); i += 4)
        WriteVertexRectangle(*output++, vertices.data() + i, flags & GpuRectangle::BoundFlags);
}

// Direct native submissions can bypass RenderInterface (for example, feedback
// draws). Only linear affine quads fit the rectangle shader's sampling contract.
template<class Renderer, class Texture>
bool SubmitAsRectangle(Renderer& renderer, const GpuTexturedQuad& quad, Texture* texture,
    GpuBlend blend, const GpuClip* clip)
{
    if (quad.sampler != 1 || !IsParallelogram(quad.points)) return false;
    typename Renderer::RectangleRun run;
    const auto flags = quad.samplingFlags | GpuRectangle::Diagonal(clip != nullptr);
    if (renderer.BeginRectangleRun(run, texture, flags, blend, clip, false)) {
        WriteImageRectangle(*run.next++, quad.points[0], quad.points[1], quad.points[2],
            quad.u0, quad.v0, quad.u1, quad.v1, quad.tint, run.material);
        renderer.EndRectangleRun(run);
    }
    return true;
}

// The clipped and unclipped entries preserve their original triangle diagonals.
inline void WriteQuadVertices(GpuVertex* output, const GpuTexturedQuad& quad, bool clipped, uint32_t slot)
{
    float red = 1.0f, green = 1.0f, blue = 1.0f, alpha = 1.0f;
    if (quad.tint != 0xffffffffu)
    {
        red = ((quad.tint >> 16) & 0xff) / 255.0f;
        green = ((quad.tint >> 8) & 0xff) / 255.0f;
        blue = (quad.tint & 0xff) / 255.0f;
        alpha = (quad.tint >> 24) / 255.0f;
    }
    static constexpr unsigned int order[2][4]{{0, 1, 2, 3}, {1, 3, 0, 2}};
    for (const auto index : order[clipped]) {
        const auto& point = quad.points[index];
        output->x = point.x;
        output->y = point.y;
        output->r = red;
        output->g = green;
        output->b = blue;
        output->a = alpha;
        output->u = (index & 2) ? quad.u1 : quad.u0;
        output->v = (index & 1) ? quad.v1 : quad.v0;
        output->slot = slot;
        output->sampler = quad.sampler;
        ++output;
    }
}
}
