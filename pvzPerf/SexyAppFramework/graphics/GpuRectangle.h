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

// Five 16-byte attributes in game_rectangle_vs.vert order. Apply the linear
// part of the parent transform after local rotation and scaling.
struct GpuRectangle {
    RectanglePose pose;
    std::uint32_t tint = 0xffffffffu;
    std::uint32_t texture = 0;
    float xx = 1, xy = 0;
    float yx = 0, yy = 1;
    TextureRegion region;
    float left = 0, top = 0;

    // Bits 12..14 are unused by the bindless texture index and image flags.
    static constexpr std::uint32_t Sampling(unsigned sampler, bool alternateDiagonal) {
        return (sampler << 12) | (unsigned(alternateDiagonal) << 14);
    }
};
static_assert(std::is_trivially_copyable_v<GpuRectangle> && sizeof(GpuRectangle) == 80);
static_assert(offsetof(RectanglePose, scaleX) == 16);
static_assert(offsetof(GpuRectangle, tint) == 24 && offsetof(GpuRectangle, texture) == 28);
static_assert(offsetof(GpuRectangle, xx) == 32 && offsetof(GpuRectangle, yx) == 40);
static_assert(offsetof(GpuRectangle, region) == 48 && offsetof(TextureRegion, mWidth) == 16);
static_assert(offsetof(GpuRectangle, left) == 72);
}
