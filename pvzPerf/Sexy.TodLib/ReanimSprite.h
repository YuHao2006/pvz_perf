#pragma once

#include "graphics/TextureSource.h"
#include "graphics/TextureRegion.h"
#include <cstdint>

// The compiler resolves each appearance against the base slot before drawing.
struct ReanimRegion : Sexy::TextureRegion {
    float mCenterX = mWidth * 0.5f, mCenterY = mHeight * 0.5f;
    std::uint16_t mCanvasWidth = static_cast<std::uint16_t>(mWidth);
    std::uint16_t mCanvasHeight = static_cast<std::uint16_t>(mHeight);
};

namespace Sexy { class Graphics; }

// Stable across texture release/reload. The definition owns both the binding and UVs.
struct ReanimSprite {
    unsigned definition;
    unsigned slot;
    std::uint16_t left = 0, top = 0;

    const ReanimRegion& Region() const;
    Sexy::TextureSource Texture() const;
    void Draw(Sexy::Graphics* g, int x, int y) const;
    void DrawScaled(Sexy::Graphics* g, float x, float y, float sx, float sy) const;
    void DrawCenterScaled(Sexy::Graphics* g, float x, float y, float sx, float sy) const;
};
