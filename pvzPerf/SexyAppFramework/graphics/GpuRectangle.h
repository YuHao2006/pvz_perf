#pragma once

#include "TextureRegion.h"
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace Sexy {
// Eight 16-byte instance attributes, in game_rectangle_vs.vert order.
struct RectanglePose {
    float x = 0, y = 0;
    float skewX = 0, skewY = 0; // degrees
    float scaleX = 1, scaleY = 1;
};

struct RectangleMatrix {
    float xx = 1, xy = 0, tx = 0, offsetX = 0;
    float yx = 0, yy = 1, ty = 0, offsetY = 0;
};

struct GpuRectangle {
    RectanglePose before, after;
    RectangleMatrix parent;
    std::uint32_t tint = 0xffffffffu;
    std::uint32_t texture = 0;
    std::uint32_t reserved = 0;
    float fraction = 0;
    TextureRegion region;
    float left = 0, top = 0;

    // Bits 12..14 are unused by the bindless texture index and image flags.
    static constexpr std::uint32_t Sampling(unsigned sampler, bool alternateDiagonal) {
        return (sampler << 12) | (unsigned(alternateDiagonal) << 14);
    }
};
static_assert(std::is_trivially_copyable_v<GpuRectangle> && sizeof(GpuRectangle) == 128);
static_assert(offsetof(GpuRectangle, parent) == 48 && offsetof(GpuRectangle, tint) == 80);
static_assert(offsetof(GpuRectangle, region) == 96 && offsetof(GpuRectangle, left) == 120);
}
