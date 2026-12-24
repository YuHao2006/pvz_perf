#pragma once

#include "ImageFont.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace Sexy::FontLayout
{
inline constexpr int CommandLimit = 4096;

inline std::uint8_t Order(const FontLayer& layer, const CharData& glyph)
{
    const auto key = static_cast<std::int64_t>(layer.mBaseOrder) + glyph.mOrder + 128;
    return static_cast<std::uint8_t>(std::clamp<std::int64_t>(key, 0, 255));
}

struct Glyph
{
    int penX;
    std::uint16_t layer;
    std::uint8_t slot;
    std::uint8_t order;
};
static_assert(sizeof(Glyph) == 8);

struct Layer
{
    const ActiveFontLayer* active;
    double scale;
    Color color;

    Layer(const ActiveFontLayer& source, const ImageFont& font, const Color& tint)
        : active(&source), scale(font.mScale)
    {
        const auto& base = *source.mBaseFontLayer;
        if (base.mPointSize)
            scale *= static_cast<float>(font.mPointSize) / base.mPointSize;
        const auto& mult = base.mColorMult;
        const auto& add = base.mColorAdd;
        color.mRed = std::min(tint.mRed * mult.mRed / 255 + add.mRed, 255);
        color.mGreen = std::min(tint.mGreen * mult.mGreen / 255 + add.mGreen, 255);
        color.mBlue = std::min(tint.mBlue * mult.mBlue / 255 + add.mBlue, 255);
        color.mAlpha = std::min(tint.mAlpha * mult.mAlpha / 255 + add.mAlpha, 255);
    }
};

// Each path reuses its own storage. The ordinary path holds the font lock.
// The matrix path runs on the render thread.
extern std::vector<Layer> activeLayers[2];
extern Glyph glyphs[2][CommandLimit];
extern std::uint16_t sortedIndices[2][CommandLimit];

template<bool Matrix, class Draw>
int DrawText(ImageFont& font, std::string_view text, const Color& tint, int x, int y,
             RectList* areas, Draw draw)
{
    if (text.empty() || font.mActiveLayerList.empty())
        return 0;

    auto& layers = activeLayers[Matrix];
    layers.clear();
    layers.reserve(font.mActiveLayerList.size());
    for (const auto& active : font.mActiveLayerList)
        layers.emplace_back(active, font, tint);

    if (areas)
    {
        const std::size_t limit = CommandLimit;
        areas->reserve(text.size() > limit / layers.size() ? limit : text.size() * layers.size());
    }

    auto& pending = glyphs[Matrix];
    const auto position = [y](const Layer& layer, int penX, const CharData& glyph) {
        const auto& base = *layer.active->mBaseFontLayer;
        const int dx = glyph.mOffset.mX + base.mOffset.mX;
        const int dy = base.mAscent - base.mOffset.mY - glyph.mOffset.mY;
        if (layer.scale == 1.0)
            return Point(penX + dx, y - dy);
        if constexpr (Matrix)
            return Point(penX + int(std::floor(dx * layer.scale)), y - int(std::floor(dy * layer.scale)));
        return Point(penX + int(dx * layer.scale), y - int(dy * layer.scale));
    };
    const auto emit = [&](const Layer& layer, int penX, std::uint8_t slot) {
        const auto& glyph = layer.active->mBaseFontLayer->mCharData[slot];
        draw(layer, position(layer, penX, glyph), layer.active->mScaledCharImageRects[slot]);
    };

    int penX = x;
    int count = 0;
    int deferred = 0;
    const bool ordered = font.mLayersInDrawOrder;
    auto current = font.GetMappedChar(text.front());
    for (std::size_t i = 0; i < text.size() && count < CommandLimit; ++i)
    {
        const SexyChar next = i + 1 < text.size() ? font.GetMappedChar(text[i + 1]) : 0;
        const auto slot = static_cast<std::uint8_t>(current);
        if (slot >= FontLayer::kCharSlots)
        {
            current = next;
            continue;
        }
        int right = penX;
        for (std::size_t n = 0; n < layers.size() && count < CommandLimit; ++n)
        {
            const auto& layer = layers[n];
            const auto& base = *layer.active->mBaseFontLayer;
            const auto& glyph = base.mCharData[slot];
            const int kern = next ? glyph.GetKerning(next) : 0;
            int spacing = next ? base.mSpacing : 0;
            int width = glyph.mWidth;
            if (layer.scale == 1.0)
                spacing += kern;
            else
            {
                width = int(width * layer.scale);
                // Matrix text scales only the kerning part of the spacing.
                if constexpr (Matrix)
                    spacing = int(spacing + kern * layer.scale);
                else
                    spacing = int((spacing + kern) * layer.scale);
            }
            right = std::max(right, penX + width + spacing);

            // Preserve character-major area reporting and the original command cutoff.
            if (areas)
            {
                const auto pos = position(layer, penX, glyph);
                const auto& region = layer.active->mScaledCharImageRects[slot];
                areas->emplace_back(pos.mX, pos.mY, region.mWidth, region.mHeight);
            }
            if (!ordered)
                pending[count] = {penX, static_cast<std::uint16_t>(n), slot, Order(base, glyph)};
            else if (n == 0)
                emit(layer, penX, slot);
            else if (n == 1)
                pending[deferred++] = {penX, 0, slot, 0};
            ++count;
        }
        penX = right;
        current = next;
    }

    if (ordered)
    {
        // All later layers share the same pen positions. A partial last glyph
        // contributes only the layers that fit within the command limit.
        for (std::size_t n = 1; n < layers.size(); ++n)
            for (int i = 0; i < deferred && i * layers.size() + n < static_cast<std::size_t>(count); ++i)
                emit(layers[n], pending[i].penX, pending[i].slot);
    }
    else
    {
        // Custom fonts may interleave layers. Keep equal keys in input order.
        auto& indices = sortedIndices[Matrix];
        std::array<std::uint16_t, 256> offsets{};
        for (int i = 0; i < count; ++i)
            ++offsets[pending[i].order];
        std::uint16_t start = 0;
        for (auto& offset : offsets)
        {
            const auto size = offset;
            offset = start;
            start += size;
        }
        for (int i = 0; i < count; ++i)
            indices[offsets[pending[i].order]++] = static_cast<std::uint16_t>(i);
        for (int i = 0; i < count; ++i)
        {
            const auto& glyph = pending[indices[i]];
            emit(layers[glyph.layer], glyph.penX, glyph.slot);
        }
    }
    return penX - x;
}
}
