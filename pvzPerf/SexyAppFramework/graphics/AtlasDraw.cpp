#include "AtlasDraw.h"
#include "Graphics.h"
#include "Image.h"
#include "RenderInterface.h"
#include "misc/SexyMatrix.h"

namespace Sexy {
namespace {
void DrawRegion(Graphics& graphics, const TextureSource& texture,
    const TextureRegion& source, const SexyMatrix3& transform)
{
    if (source.mWidth <= 0 || source.mHeight <= 0)
        return;
    if (!graphics.mDestImage || !graphics.mDestImage->IsGpuDrawTarget())
        throw NonScreenDrawError(DrawOperation::StretchBlt);
    auto& render = *graphics.mDestImage->mRenderOwner;
    render.SelectDrawSurface(graphics.mDestImage);
    render.BltTransformed(texture, &graphics.mClipRect,
        graphics.mColorizeImages ? graphics.mColor : Color::White,
        graphics.mDrawMode, source, transform);
}
}

bool AtlasImageTransform(const Graphics& graphics, float x, float y, SexyTransform2D& transform)
{
    const float left = x + graphics.mTransX;
    const float top = y + graphics.mTransY;
    const float scaleX = graphics.mScaleX;
    const float scaleY = graphics.mScaleY;
    if (scaleX <= 0 || scaleY <= 0)
        return false;
    transform.Scale(scaleX, scaleY);
    transform.Translate(left + (left - graphics.mScaleOrigX) * (scaleX - 1),
                        top + (top - graphics.mScaleOrigY) * (scaleY - 1));
    return true;
}

void DrawAtlasImage(Graphics* graphics, const TextureSource& texture,
    const TextureRegion& region, float x, float y)
{
    SexyTransform2D transform;
    if (!AtlasImageTransform(*graphics, x, y, transform))
        return;
    DrawRegion(*graphics, texture, region, transform);
}

void DrawAtlasImage(Graphics* graphics, const TextureSource& texture,
    const TextureRegion& region, const Rect& destination, const Rect& localSource)
{
    if (destination.mWidth <= 0 || destination.mHeight <= 0 ||
        localSource.mWidth <= 0 || localSource.mHeight <= 0)
        return;
    const auto source=CropTextureRegion(region,localSource);
    SexyTransform2D transform;
    transform.Scale(float(destination.mWidth) / source.mWidth,
        float(destination.mHeight) / source.mHeight);
    transform.Translate(destination.mX + graphics->mTransX, destination.mY + graphics->mTransY);
    DrawRegion(*graphics, texture, source, transform);
}

void DrawAtlasImageScaled(Graphics* graphics, const TextureSource& texture,
    const TextureRegion& region, float x, float y, float scaleX, float scaleY)
{
    SexyTransform2D transform;
    transform.Scale(scaleX, scaleY);
    transform.Translate(x + graphics->mTransX, y + graphics->mTransY);
    // TodDrawImageRectScaledF uses floating positions and a matrix with the
    // source center removed by TodBltMatrix; its final origin is top-left.
    DrawRegion(*graphics, texture, region, transform);
}
}
