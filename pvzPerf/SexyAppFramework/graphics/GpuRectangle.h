#pragma once

#include "TextureRegion.h"
#include <cstddef>
#include <cmath>
#include <cstdint>
#include <type_traits>

namespace Sexy {
struct RectanglePose {
    float x = 0, y = 0; // final translation, including the parent and draw offsets
    float skewX = 0, skewY = 0; // degrees
    float scaleX = 1, scaleY = 1;
};

// Local geometry and the final sampled pose, before packing for upload.
struct GpuRectangle {
    RectanglePose pose;
    std::uint32_t tint = 0xffffffffu;
    std::uint32_t texture = 0;
    float xx = 1, xy = 0;
    float yx = 0, yy = 1;
    TextureRegion region;
    float left = 0, top = 0;

    static constexpr std::uint32_t AlternateDiagonal = 1u << 24;
    static constexpr std::uint32_t Diagonal(bool alternate) {
        return alternate ? AlternateDiagonal : 0u;
    }
};

// Four 16-byte attributes shared by all rectangle pipelines.
struct RectangleRecord {
    RectanglePose pose;
    std::uint32_t tint, flags;
    float xx, xy, yx, yy;
    float u0, v0, u1, v1;
};

static_assert(sizeof(RectangleRecord) == 64 && std::is_trivially_copyable_v<RectangleRecord>);
static_assert(offsetof(RectangleRecord, tint) == 24 && offsetof(RectangleRecord, flags) == 28);
static_assert(offsetof(RectangleRecord, xx) == 32 && offsetof(RectangleRecord, u0) == 48);
inline constexpr unsigned RectangleCapacity = 16384;
inline constexpr unsigned GeometryStreamBytes = RectangleCapacity * sizeof(RectangleRecord);

inline RectangleRecord PackRectangle(const GpuRectangle& r, std::uint32_t material) {
    const auto& uv = r.region;
    const auto flags = (material & 0xfe000fffu) | (r.texture & GpuRectangle::AlternateDiagonal);
    auto pose = r.pose;
    // Correct the origin after interpolation and blending, before folding in image size.
    if (r.left != 0 || r.top != 0) {
        const float ax = pose.skewX * 0.017453292f;
        const float ay = pose.skewY * 0.017453292f;
        const float a = std::cos(ax) * pose.scaleX, b = std::sin(ax) * pose.scaleX;
        const float c = -std::sin(ay) * pose.scaleY, d = std::cos(ay) * pose.scaleY;
        pose.x += (r.xx * a + r.xy * b) * r.left + (r.xx * c + r.xy * d) * r.top;
        pose.y += (r.yx * a + r.yy * b) * r.left + (r.yx * c + r.yy * d) * r.top;
    }
    pose.scaleX *= uv.mWidth;
    pose.scaleY *= uv.mHeight;
    return {pose, r.tint, flags, r.xx, r.xy, r.yx, r.yy, uv.mU0, uv.mV0, uv.mU1, uv.mV1};
}

template<class Point>
bool IsParallelogram(const Point* points) {
    return std::abs((points[0].x-points[1].x)+(points[3].x-points[2].x)) < 0.001f &&
           std::abs((points[0].y-points[1].y)+(points[3].y-points[2].y)) < 0.001f;
}

template<class Point>
GpuRectangle ImageRectangle(const Point& origin, const Point& vertical, const Point& horizontal,
                            float u0, float v0, float u1, float v1, uint32_t tint, uint32_t sampling) {
    GpuRectangle result;
    // Map the unit square onto the supplied parallelogram.
    result.pose.x = origin.x;
    result.pose.y = origin.y;
    result.xx = horizontal.x - origin.x;
    result.xy = vertical.x - origin.x;
    result.yx = horizontal.y - origin.y;
    result.yy = vertical.y - origin.y;
    result.region = {u0, v0, u1, v1, 1, 1};
    result.tint = tint;
    result.texture = sampling;
    return result;
}

}
