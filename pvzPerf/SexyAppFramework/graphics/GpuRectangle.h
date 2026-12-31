#pragma once

#include "TextureRegion.h"
#include <cstddef>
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

    static constexpr std::uint32_t Caustic = 1u << 19; // vertex-only, one cell of the pool
    static constexpr std::uint32_t Particle = 1u << 21; // vertex-only, single angle and local offset
    static constexpr std::uint32_t AlternateDiagonal = 1u << 24;
    static constexpr std::uint32_t MixedAdditive = 1u << 25;
    static constexpr std::uint32_t BoundFlags = 0xfe000000u;
    static constexpr std::uint32_t MaterialMask = BoundFlags | 0xfffu;
    static constexpr std::uint32_t Diagonal(bool alternate) {
        return alternate ? AlternateDiagonal : 0u;
    }
};

// Four 16-byte attributes shared by all rectangle pipelines.
struct RectangleRecord {
    RectanglePose pose;
    std::uint32_t tint, flags;
    // Particles store their scaled, unrotated origin offset in xx/xy.
    float xx, xy, yx, yy;
    float u0, v0, u1, v1;
};

static_assert(sizeof(RectangleRecord) == 64 && std::is_trivially_copyable_v<RectangleRecord>);
static_assert(offsetof(RectangleRecord, tint) == 24 && offsetof(RectangleRecord, flags) == 28);
static_assert(offsetof(RectangleRecord, xx) == 32 && offsetof(RectangleRecord, u0) == 48);
inline constexpr unsigned RectangleCapacity = 16384;
inline constexpr unsigned GeometryStreamBytes = RectangleCapacity * sizeof(RectangleRecord);
}
