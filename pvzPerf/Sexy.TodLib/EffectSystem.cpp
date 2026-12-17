#include "graphics/Graphics.h"
#include "TodDebug.h"
#include "Attachment.h"
#include "Reanimator.h"
#include "TodParticle.h"
#include "EffectSystem.h"
#include "GameConstants.h"
#include "graphics/Image.h"
#include "graphics/DDInterface.h"
#include "graphics/RenderInterface.h"
#include <memory>
#include <stdexcept>

EffectSystem* gEffectSystem = nullptr;  //[0x6A9EB8]

EffectSystem::~EffectSystem()
{
	EffectSystemDispose();
}

//0x445330
void EffectSystem::EffectSystemInitialize()
{
	if (gEffectSystem || mParticleHolder || mReanimationHolder || mAttachmentHolder)
		throw std::logic_error("EffectSystem: initialization requires an empty system and no active global system");
	auto aParticleData = std::make_unique<TodParticleData>();
	aParticleData->Initialize();
	auto aParticles = std::make_unique<TodParticleHolder>(aParticleData.get());
	auto aReanimations = std::make_unique<ReanimationHolder>();
	auto aAttachments = std::make_unique<AttachmentHolder>();
	aReanimations->InitializeHolder();
	aAttachments->InitializeHolder();

	mParticleData = std::move(aParticleData);
	mParticleHolder = std::move(aParticles);
	mReanimationHolder = std::move(aReanimations);
	mAttachmentHolder = std::move(aAttachments);
	gEffectSystem = this; // Publish only after every pool is ready.
}

//0x445490
void EffectSystem::EffectSystemDispose()
{
	// Particle destructors resolve through their still-live borrowed holder.
	mParticleData.reset();
	mParticleHolder.reset();
	mReanimationHolder.reset();
	mAttachmentHolder.reset();

	if (gEffectSystem == this)
		gEffectSystem = nullptr;
}

//0x4455E0
void EffectSystem::EffectSystemFreeAll()
{
	mParticleHolder->mParticleClusters.Clear();
	mParticleHolder->mEmitters.DataArrayFreeAll();
	mParticleHolder->mParticles.DataArrayFreeAll();

	mReanimationHolder->mReanimations.DataArrayFreeAll();
	mAttachmentHolder->mAttachments.DataArrayFreeAll();
}

//0x445680
void EffectSystem::ProcessDeleteQueue()
{
	auto& clusters = mParticleHolder->mParticleClusters;
	clusters.ForEach([&](TodParticleCluster& group) {
		if (group.mDead)
			clusters.Free(&group);
	});

	Reanimation* aReanim = nullptr;
	for (unsigned cursor = 0; mReanimationHolder->mReanimations.IterateNext(cursor, aReanim);)
		if (aReanim->mDead)
			mReanimationHolder->mReanimations.DataArrayFree(aReanim);

	auto& pool = mAttachmentHolder->mAttachments;
	AttachEffect* aAttachment = nullptr;
	for (unsigned cursor = 0; pool.IterateNext(cursor, aAttachment);)
		if (!aAttachment->mNumEffects)
			pool.DataArrayFreeContiguous(pool.DataArrayGetID(aAttachment));
}

//0x445890
void EffectSystem::UpdateAt(std::int64_t visualNowNs, std::int64_t battleNowNs,
    std::int64_t poolNowNs, std::uint64_t visualDeltaNs, std::uint64_t battleDeltaNs, std::uint64_t poolDeltaNs)
{
    mParticleHolder->mParticleClusters.ForEach([&](TodParticleCluster& particle) {
        if (!particle.mIsAttachment)
        {
            const bool pool = particle.mEffectType == PARTICLE_POOL_SPARKLY;
            const auto now = pool ? poolNowNs : battleNowNs;
            const auto delta = pool ? poolDeltaNs : battleDeltaNs;
            particle.Update(delta, now, now - static_cast<std::int64_t>(delta));
        }
    });
    Reanimation* animation = nullptr;
    for (unsigned cursor = 0; mReanimationHolder->mReanimations.IterateNext(cursor, animation);)
        if (!animation->mIsAttachment)
        {
            const bool battle = mReanimationHolder->mTimeDomains[
                mReanimationHolder->mReanimations.DataArrayIndexOf(animation)] == ReanimTimeDomain::Battle;
            animation->UpdateAt(battle ? battleNowNs : visualNowNs, battle ? battleDeltaNs : visualDeltaNs);
        }
}

void EffectSystem::RebaseIndependentBattleEffects(std::int64_t previousNowNs, std::int64_t battleNowNs)
{
    mParticleHolder->mParticleClusters.ForEach([&](TodParticleCluster& particle) {
        if (!particle.mIsAttachment)
            particle.RebaseClock(previousNowNs, battleNowNs);
    });
    Reanimation* animation = nullptr;
    for (unsigned cursor = 0; mReanimationHolder->mReanimations.IterateNext(cursor, animation);)
        if (!animation->mIsAttachment && mReanimationHolder->mTimeDomains[
                mReanimationHolder->mReanimations.DataArrayIndexOf(animation)] == ReanimTimeDomain::Battle)
            animation->RebaseTime(battleNowNs);
}

// #################################################################################################### //
// #################################################################################################### //
// #################################################################################################### //

static int FixedFloor(int x)
{
	if (x > 0)
		return x & 0xFFFF0000;
	else
		return (x & 0xFFFF0000) - 0x10000;
}

bool gTodTriangleDrawAdditive = false;

#include "TodDrawTriangleInc.cpp"

// The game supports only textured software triangles. The low four bits
// select blending and color flags within each pixel format.
void SWHelper::SWDrawTriangle(bool textured, bool talpha, bool mod_argb, bool global_argb,
    SWVertex* vertices, unsigned int* buffer, unsigned int pitch, const SWTextureInfo* texture,
    SWDiffuse& diffuse, int pixelFormat, bool blend)
{
    TOD_ASSERT(textured);
    if (!textured)
        return;

    int key = blend | (global_argb << 1) | (mod_argb << 2) | (talpha << 3);
    switch (pixelFormat)
    {
    case 0x0888: key |= 16; break;
    case 0x0565: key |= 32; break;
    case 0x0555: key |= 48; break;
    }
    switch (key)
    {
    case 0: return TodDrawTriangle_8888_TEX1_TALPHA0_MOD0_GLOB0_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 1: return TodDrawTriangle_8888_TEX1_TALPHA0_MOD0_GLOB0_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 2: return TodDrawTriangle_8888_TEX1_TALPHA0_MOD0_GLOB1_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 3: return TodDrawTriangle_8888_TEX1_TALPHA0_MOD0_GLOB1_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 4: return TodDrawTriangle_8888_TEX1_TALPHA0_MOD1_GLOB0_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 5: return TodDrawTriangle_8888_TEX1_TALPHA0_MOD1_GLOB0_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 6: return TodDrawTriangle_8888_TEX1_TALPHA0_MOD1_GLOB1_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 7: return TodDrawTriangle_8888_TEX1_TALPHA0_MOD1_GLOB1_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 8: return TodDrawTriangle_8888_TEX1_TALPHA1_MOD0_GLOB0_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 9: return TodDrawTriangle_8888_TEX1_TALPHA1_MOD0_GLOB0_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 10: return TodDrawTriangle_8888_TEX1_TALPHA1_MOD0_GLOB1_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 11: return TodDrawTriangle_8888_TEX1_TALPHA1_MOD0_GLOB1_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 12: return TodDrawTriangle_8888_TEX1_TALPHA1_MOD1_GLOB0_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 13: return TodDrawTriangle_8888_TEX1_TALPHA1_MOD1_GLOB0_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 14: return TodDrawTriangle_8888_TEX1_TALPHA1_MOD1_GLOB1_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 15: return TodDrawTriangle_8888_TEX1_TALPHA1_MOD1_GLOB1_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 16: return TodDrawTriangle_0888_TEX1_TALPHA0_MOD0_GLOB0_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 17: return TodDrawTriangle_0888_TEX1_TALPHA0_MOD0_GLOB0_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 18: return TodDrawTriangle_0888_TEX1_TALPHA0_MOD0_GLOB1_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 19: return TodDrawTriangle_0888_TEX1_TALPHA0_MOD0_GLOB1_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 20: return TodDrawTriangle_0888_TEX1_TALPHA0_MOD1_GLOB0_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 21: return TodDrawTriangle_0888_TEX1_TALPHA0_MOD1_GLOB0_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 22: return TodDrawTriangle_0888_TEX1_TALPHA0_MOD1_GLOB1_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 23: return TodDrawTriangle_0888_TEX1_TALPHA0_MOD1_GLOB1_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 24: return TodDrawTriangle_0888_TEX1_TALPHA1_MOD0_GLOB0_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 25: return TodDrawTriangle_0888_TEX1_TALPHA1_MOD0_GLOB0_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 26: return TodDrawTriangle_0888_TEX1_TALPHA1_MOD0_GLOB1_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 27: return TodDrawTriangle_0888_TEX1_TALPHA1_MOD0_GLOB1_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 28: return TodDrawTriangle_0888_TEX1_TALPHA1_MOD1_GLOB0_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 29: return TodDrawTriangle_0888_TEX1_TALPHA1_MOD1_GLOB0_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 30: return TodDrawTriangle_0888_TEX1_TALPHA1_MOD1_GLOB1_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 31: return TodDrawTriangle_0888_TEX1_TALPHA1_MOD1_GLOB1_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 32: return TodDrawTriangle_0565_TEX1_TALPHA0_MOD0_GLOB0_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 33: return TodDrawTriangle_0565_TEX1_TALPHA0_MOD0_GLOB0_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 34: return TodDrawTriangle_0565_TEX1_TALPHA0_MOD0_GLOB1_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 35: return TodDrawTriangle_0565_TEX1_TALPHA0_MOD0_GLOB1_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 36: return TodDrawTriangle_0565_TEX1_TALPHA0_MOD1_GLOB0_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 37: return TodDrawTriangle_0565_TEX1_TALPHA0_MOD1_GLOB0_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 38: return TodDrawTriangle_0565_TEX1_TALPHA0_MOD1_GLOB1_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 39: return TodDrawTriangle_0565_TEX1_TALPHA0_MOD1_GLOB1_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 40: return TodDrawTriangle_0565_TEX1_TALPHA1_MOD0_GLOB0_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 41: return TodDrawTriangle_0565_TEX1_TALPHA1_MOD0_GLOB0_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 42: return TodDrawTriangle_0565_TEX1_TALPHA1_MOD0_GLOB1_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 43: return TodDrawTriangle_0565_TEX1_TALPHA1_MOD0_GLOB1_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 44: return TodDrawTriangle_0565_TEX1_TALPHA1_MOD1_GLOB0_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 45: return TodDrawTriangle_0565_TEX1_TALPHA1_MOD1_GLOB0_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 46: return TodDrawTriangle_0565_TEX1_TALPHA1_MOD1_GLOB1_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 47: return TodDrawTriangle_0565_TEX1_TALPHA1_MOD1_GLOB1_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 48: return TodDrawTriangle_0555_TEX1_TALPHA0_MOD0_GLOB0_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 49: return TodDrawTriangle_0555_TEX1_TALPHA0_MOD0_GLOB0_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 50: return TodDrawTriangle_0555_TEX1_TALPHA0_MOD0_GLOB1_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 51: return TodDrawTriangle_0555_TEX1_TALPHA0_MOD0_GLOB1_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 52: return TodDrawTriangle_0555_TEX1_TALPHA0_MOD1_GLOB0_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 53: return TodDrawTriangle_0555_TEX1_TALPHA0_MOD1_GLOB0_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 54: return TodDrawTriangle_0555_TEX1_TALPHA0_MOD1_GLOB1_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 55: return TodDrawTriangle_0555_TEX1_TALPHA0_MOD1_GLOB1_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 56: return TodDrawTriangle_0555_TEX1_TALPHA1_MOD0_GLOB0_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 57: return TodDrawTriangle_0555_TEX1_TALPHA1_MOD0_GLOB0_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 58: return TodDrawTriangle_0555_TEX1_TALPHA1_MOD0_GLOB1_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 59: return TodDrawTriangle_0555_TEX1_TALPHA1_MOD0_GLOB1_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 60: return TodDrawTriangle_0555_TEX1_TALPHA1_MOD1_GLOB0_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 61: return TodDrawTriangle_0555_TEX1_TALPHA1_MOD1_GLOB0_BLEND1(vertices, buffer, pitch, texture, diffuse);
    case 62: return TodDrawTriangle_0555_TEX1_TALPHA1_MOD1_GLOB1_BLEND0(vertices, buffer, pitch, texture, diffuse);
    case 63: return TodDrawTriangle_0555_TEX1_TALPHA1_MOD1_GLOB1_BLEND1(vertices, buffer, pitch, texture, diffuse);
    }
}

//0x4461B0
TodTriangleGroup::TodTriangleGroup()
{
	mDrawMode = Graphics::DRAWMODE_NORMAL;
}

//0x4461F0
void TodTriangleGroup::DrawGroup(Graphics* g)
{
    // The legacy full-board rectangle means no local clip, including when the
    // drawable canvas is wider than the original board.
    const Rect* clip = mClipRect == Rect(0, 0, BOARD_WIDTH, BOARD_HEIGHT) ? nullptr : &mClipRect;
#if defined(PVZ_GPU_VULKAN) || defined(PVZ_GPU_D3D12) || defined(PVZ_GPU_METAL) || (defined(PVZ_GPU_OPENGL) || defined(PVZ_GPU_WEBGL) || defined(PVZ_GPU_WEBGPU))
    if (mTexture.mTexture && !mQuadArray.empty()) {
        if (!g->mDestImage || !g->mDestImage->IsGpuDrawTarget())
            throw NonScreenDrawError(DrawOperation::BltTrianglesTex);
        auto& render=*g->mDestImage->mRenderOwner;
        render.SelectDrawSurface(g->mDestImage);
        render.DrawQuadsTex(mQuadArray,Color::White,mDrawMode,mTexture,0,0,g->mLinearBlend,clip);
        mQuadArray.clear();
        gTodTriangleDrawAdditive=false;
    }
#endif

	if (mTexture.mTexture && !mVertArray.empty())
	{
		if (!g->mDestImage || !g->mDestImage->IsGpuDrawTarget())
			throw NonScreenDrawError(DrawOperation::BltTrianglesTex);
		auto* image=g->mDestImage;
		auto& render=*image->mRenderOwner;
		render.SelectDrawSurface(image);
		render.DrawTrianglesTex(mVertArray,Color::White,mDrawMode,mTexture,0.0f,0.0f,g->mLinearBlend,clip);
		mVertArray.clear();
		gTodTriangleDrawAdditive = false;
	}
}

//0x446300
void TodTriangleGroup::AddTriangle(Graphics* g, Image* theImage, const SexyMatrix3& theMatrix, const Rect& theClipRect, const Color& theColor, int theDrawMode, const Rect& theSrcRect)
{
	if (theClipRect.mWidth <= 0 || theClipRect.mHeight <= 0) return;
	TOD_ASSERT(theImage != nullptr);
	if (!g->mDestImage || !g->mDestImage->IsGpuDrawTarget())
		throw NonScreenDrawError(DrawOperation::BltTrianglesTex);
	auto& render=*g->mDestImage->mRenderOwner;
	auto* gpuTexture=render.CreateImageTexture(theImage);
	if (!gpuTexture) return;
	const TextureSource texture{gpuTexture, theImage->mGpuSamplingFlags};
	const TextureRegion source{
		float(theSrcRect.mX) / theImage->mWidth,
		float(theSrcRect.mY) / theImage->mHeight,
		float(theSrcRect.mX + theSrcRect.mWidth) / theImage->mWidth,
		float(theSrcRect.mY + theSrcRect.mHeight) / theImage->mHeight,
		theSrcRect.mWidth, theSrcRect.mHeight};
	AddTriangle(g, texture, theMatrix, theClipRect, theColor, theDrawMode, source);
}

void TodTriangleGroup::AddTriangle(Graphics* g, const TextureSource& texture, const SexyMatrix3& theMatrix, const Rect& theClipRect, const Color& theColor, int theDrawMode, const TextureRegion& theSrcRect)
{
	AddTriangle(g, texture, theMatrix, theClipRect, theColor, theDrawMode, theSrcRect,
		-theSrcRect.mWidth * 0.5f, -theSrcRect.mHeight * 0.5f);
}

void TodTriangleGroup::AddTriangle(Graphics* g, const TextureSource& texture, const SexyMatrix3& theMatrix, const Rect& theClipRect, const Color& theColor, int theDrawMode, const TextureRegion& theSrcRect, float x, float y)
{
	if (theClipRect.mWidth <= 0 || theClipRect.mHeight <= 0) return;
	TOD_ASSERT(texture.mTexture != nullptr);

	if ((!mVertArray.empty()
#if defined(PVZ_GPU_VULKAN) || defined(PVZ_GPU_D3D12) || defined(PVZ_GPU_METAL) || (defined(PVZ_GPU_OPENGL) || defined(PVZ_GPU_WEBGL) || defined(PVZ_GPU_WEBGPU))
        || !mQuadArray.empty()
#endif
    ) && (mDrawMode != theDrawMode || !(mClipRect == theClipRect) ||
		mTexture.mTexture != texture.mTexture || mTexture.mSamplingFlags != texture.mSamplingFlags))
		DrawGroup(g);
	mTexture = texture;
	mDrawMode = theDrawMode;
	mClipRect = theClipRect;

	SexyVector2 p[4];
	p[0].x = x;
	p[0].y = y;
	p[1].x = x;
	p[1].y = y + theSrcRect.mHeight;
	p[2].x = x + theSrcRect.mWidth;
	p[2].y = y;
	p[3].x = x + theSrcRect.mWidth;
	p[3].y = y + theSrcRect.mHeight;
	SexyVector2 tp[4];
	// Native GPU coordinates use pixel corners, matching TextureSource::BltTransformed.
	for (int i = 0; i < 4; i++)
	{
		tp[i] = theMatrix * p[i];
	}

	TOD_ASSERT(theSrcRect.mWidth >= 0 && theSrcRect.mHeight >= 0);
	TOD_ASSERT(theSrcRect.mU0 >= 0.0f && theSrcRect.mU0 <= theSrcRect.mU1 && theSrcRect.mU1 <= 1.0f);
	TOD_ASSERT(theSrcRect.mV0 >= 0.0f && theSrcRect.mV0 <= theSrcRect.mV1 && theSrcRect.mV1 <= 1.0f);

	float aTexX1 = theSrcRect.mU0;
	float aTexY1 = theSrcRect.mV0;
	float aTexX2 = theSrcRect.mU1;
	float aTexY2 = theSrcRect.mV1;
	unsigned int aTexColor = theColor.ToInt();

	// Keep uncut topology and pixel/UV coordinates. The batch's local clip is
	// applied by GPU scissor; changing it flushes the preceding batch in order.
#if defined(PVZ_GPU_VULKAN) || defined(PVZ_GPU_D3D12) || defined(PVZ_GPU_METAL) || (defined(PVZ_GPU_OPENGL) || defined(PVZ_GPU_WEBGL) || defined(PVZ_GPU_WEBGPU))
	if (!mVertArray.empty()) DrawGroup(g);
	mQuadArray.push_back({TriVertex{tp[0].x,tp[0].y,aTexX1,aTexY1,aTexColor},
		TriVertex{tp[1].x,tp[1].y,aTexX1,aTexY2,aTexColor},
		TriVertex{tp[2].x,tp[2].y,aTexX2,aTexY1,aTexColor},
		TriVertex{tp[3].x,tp[3].y,aTexX2,aTexY2,aTexColor}});
#else
	mVertArray.push_back({TriVertex{tp[0].x,tp[0].y,aTexX1,aTexY1,aTexColor},
		TriVertex{tp[1].x,tp[1].y,aTexX1,aTexY2,aTexColor},
		TriVertex{tp[2].x,tp[2].y,aTexX2,aTexY1,aTexColor}});
	mVertArray.push_back({TriVertex{tp[2].x,tp[2].y,aTexX2,aTexY1,aTexColor},
		TriVertex{tp[1].x,tp[1].y,aTexX1,aTexY2,aTexColor},
		TriVertex{tp[3].x,tp[3].y,aTexX2,aTexY2,aTexColor}});
#endif
}
