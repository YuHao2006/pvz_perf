#pragma once
#include "Common.h"
#include "GpuBackend.h"
#include "Color.h"
#include "misc/Rect.h"
#include "TextureRegion.h"
#include <cstdint>

namespace Sexy
{
class SexyMatrix3;

// Borrowed draw data only. Copying this value never transfers GPU ownership.
struct TextureSource
{
	GpuTexture* mTexture = nullptr;
	std::uint32_t mSamplingFlags = 0;

	void Blt(float x, float y, const TextureRegion& source, const Color& color) const;
	void BltTransformed(const SexyMatrix3& transform, const TextureRegion& source, const Color& color,
		const Rect* clip = nullptr, float x = 0, float y = 0, bool center = false) const;
};
}
