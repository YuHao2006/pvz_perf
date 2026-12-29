#pragma once
#include "TextureSource.h"

namespace Sexy {
class Graphics;
class SexyTransform2D;
bool AtlasImageTransform(const Graphics& graphics, float x, float y, SexyTransform2D& transform);

void DrawAtlasImage(Graphics* graphics, const TextureSource& texture,
    const TextureRegion& region, float x, float y);
void DrawAtlasImage(Graphics* graphics, const TextureSource& texture,
    const TextureRegion& region, const Rect& destination, const Rect& localSource);
void DrawAtlasImageScaled(Graphics* graphics, const TextureSource& texture,
    const TextureRegion& region, float x, float y, float scaleX, float scaleY);
}
