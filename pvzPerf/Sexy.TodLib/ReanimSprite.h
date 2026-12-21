#pragma once

#include "graphics/TextureSource.h"
#include "graphics/TextureRegion.h"

// Signed distances from the authored origin to the trimmed top-left corner.
struct ReanimRegion : Sexy::TextureRegion {
    float mOffsetX = 0, mOffsetY = 0;
};

// UVs already address the trimmed atlas tile. Margins are signed logical
// distances on the base canvas, including any variant alignment.
constexpr ReanimRegion CropReanimRegion(Sexy::TextureRegion canvas,
    float left, float top, float right, float bottom)
{
    const float width = canvas.mWidth - left - right;
    const float height = canvas.mHeight - top - bottom;
    if (width < 0 || height < 0 || width != int(width) || height != int(height))
        throw "Reanim crop must yield nonnegative integral dimensions";
    canvas.mWidth = int(width);
    canvas.mHeight = int(height);
    return {canvas, left, top};
}

struct ReanimCanvas {
    int width, height;
    constexpr float CenterX() const { return width * 0.5f; }
    constexpr float CenterY() const { return height * 0.5f; }
};

namespace Sexy { class Graphics; }

// Stable across texture release/reload. The definition owns both the binding and UVs.
struct ReanimSprite {
    unsigned definition;
    unsigned slot;
    ReanimCanvas canvas;

    const ReanimRegion& Region() const;
    Sexy::TextureSource Texture() const;
    void Draw(Sexy::Graphics* g, int x, int y) const;
    void DrawScaled(Sexy::Graphics* g, float x, float y, float sx, float sy) const;
    void DrawCenterScaled(Sexy::Graphics* g, float x, float y, float sx, float sy) const
    {
        DrawScaled(g, x + canvas.CenterX() * (1 - sx), y + canvas.CenterY() * (1 - sy), sx, sy);
    }
};
