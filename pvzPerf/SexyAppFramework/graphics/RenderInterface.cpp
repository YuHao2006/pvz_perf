#include "RenderInterface.h"
#include "GpuTexturedQuad.h"
#if defined(PVZ_GPU_RECTANGLES)
#include "GpuRectangle.inl"
#endif
#include "DDInterface.h"
#include "Graphics.h"
#include "misc/AutoCrit.h"
#include "misc/SexyMatrix.h"
#include "SexyAppBase.h"
#include "TriVertex.h"
#include "imagelib/ImageLib.h"
#include <assert.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#pragma warning(disable:4244)

using namespace Sexy;

namespace Sexy::RenderState
{
uint32_t imageSamplingFlags = 0;

static GpuRenderer* renderer = nullptr;
static int drawMode = 0;
static uint32_t sourceSamplingFlags = 0;
}

GpuImageSamplingScope::GpuImageSamplingScope(uint32_t flags)
	: mPrevious(std::exchange(RenderState::imageSamplingFlags, flags))
{
}

GpuImageSamplingScope::~GpuImageSamplingScope()
{
	RenderState::imageSamplingFlags = mPrevious;
}

namespace {
class TextureSamplingScope {
	uint32_t mPrevious;
public:
	explicit TextureSamplingScope(uint32_t flags) : mPrevious(RenderState::sourceSamplingFlags) { RenderState::sourceSamplingFlags=flags; }
	~TextureSamplingScope() { RenderState::sourceSamplingFlags=mPrevious; }
};
uint32_t CombinedImageSamplingFlags()
{
	const auto overrideFlags=RenderState::imageSamplingFlags;
	const auto sourceFlags=RenderState::sourceSamplingFlags;
	// Color filter bits encode one enum, not independent feature flags.
	return (sourceFlags & ((overrideFlags & 0x30000000u) ? ~0x30000000u : ~0u)) |
		overrideFlags;
}
}

#define RGBA_MAKE(r, g, b, a) (((DWORD)(a) << 24) | ((DWORD)(r) << 16) | ((DWORD)(g) << 8) | (DWORD)(b))

static void RequireImageDimensions(const GpuRenderer* renderer, int width, int height)
{
	if (!renderer)
		throw std::logic_error("Image creation requires an initialized graphics renderer");
	const uint32_t limit = renderer->MaxImageDimension2D();
	if (width <= 0 || height <= 0 || uint32_t(width) > limit || uint32_t(height) > limit)
		throw std::invalid_argument("Image dimensions " + std::to_string(width) + "x" +
			std::to_string(height) + " exceed graphics texture limit " + std::to_string(limit));
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
RenderInterface::RenderInterface()
{
	mHWnd = NULL;
	mWidth = 640;
	mHeight = 480;
	mRenderer = NULL;
	mPresentWidth = 0;
	mPresentHeight = 0;
	mSceneBegun = false;
	mIsWindowed = true;
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
RenderInterface::~RenderInterface()
{
	Cleanup();
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
bool RenderInterface::InitGPU()
{
	mPresentWidth = mPresentWidth > 0 ? mPresentWidth : mWidth;
	mPresentHeight = mPresentHeight > 0 ? mPresentHeight : mHeight;


#if defined(__OHOS__) && defined(PVZ_VULKAN_LEGACY)
    const std::string shaderDir = AddTrailingSlash(GetExecutableDirectory(), true) + "shaders-legacy/";
#else
    const std::string shaderDir = AddTrailingSlash(GetExecutableDirectory(), true) + "shaders/";
#endif
	const GpuHdrParams hdr{App::scaleHDRPaperWhite,App::scaleHDRMaxNits,
        App::scaleHDRReinhardPaperNits,App::scaleHDRStrength};
    App::gpuContext->resolution = App::resolution;
    mRenderer = GpuBackendDetail::CreateRenderer<BuildConfig::Graphics, GpuRenderer>(
        *App::gpuContext, mWidth, mHeight,
        shaderDir, App::scaleHDREnabled ? &hdr : nullptr);
	mRenderer->PrepareLoadingPipelines();

	RenderState::renderer = mRenderer;
	return true;
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
bool RenderInterface::InitFromDDInterface(DDInterface *theInterface)
{
	mHWnd = theInterface->mHWnd;
	mWidth = theInterface->mWidth;
	mHeight = theInterface->mHeight;
	mPresentWidth = theInterface->mDisplayWidth;
	mPresentHeight = theInterface->mDisplayHeight;
	mIsWindowed = theInterface->mIsWindowed;

	return InitGPU();
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
bool RenderInterface::ResizePresent(int thePresentWidth, int thePresentHeight)
{
    if (mRenderer == nullptr) throw std::logic_error("Resize without a native Vulkan renderer");
    if (mSceneBegun) Flush();
    if (!mRenderer->ResizePresent()) return false;
    mPresentWidth = thePresentWidth;
    mPresentHeight = thePresentHeight;
    return true;
}

void RenderInterface::ResizeScene(int width, int height)
{
    if (mSceneBegun) Flush();
    mRenderer->ResizeScene(width, height);
    mWidth = width;
    mHeight = height;
}

bool RenderInterface::PresentRetainedFrame()
{
    if (!mRenderer || mSceneBegun)
        throw NativeDisplayError(NativeDisplayOperation::PresentRetainedFrame,DDInterface::RESULT_FAIL);
    if (App::physMinimized) return false;
    // No first scene yet, iconified surface, and an out-of-date acquire are
    // temporary deferrals. Never latch them as permanent renderer failures.
    return mRenderer->PresentRetainedScene();
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
bool RenderInterface::PreDraw()
{
    if (mDrawSurface == nullptr && mScreenDrawDeferred)
        return false;
	if (App::physMinimized && mDrawSurface == nullptr)
		return false;

	if (mRenderer == NULL)
		throw std::logic_error("Drawing without a native Vulkan renderer");

	if (!mSceneBegun)
	{
        if (!mRenderer->BeginScene())
        {
            if (mDrawSurface == nullptr) mScreenDrawDeferred = true;
            return false;
        }
		mSceneBegun = true;
	}
	return true;
}

Image* RenderInterface::CreateRenderImage(int width, int height)
{
    return CreateRenderImage(width, height, 1);
}

Image* RenderInterface::CreateRenderImage(int width, int height, int pixelScale)
{
	RequireImageDimensions(mRenderer, width, height);
	auto* image = new Image();
	try
	{
	image->mRenderOwner=this;
	image->mWidth = width;
	image->mHeight = height;
	image->mHasTrans = true;
	image->mHasAlpha = true;
	image->mForcedMode = true;
	image->mRenderTarget = true;
	image->mTexture = mRenderer->CreateRenderImage(width, height, pixelScale);
    image->mPixelScale = static_cast<std::uint8_t>(pixelScale);
	if (!image->mTexture)
		throw std::runtime_error("Render image allocation returned no GPU texture");
	mImageSet.insert(image);
	image->mRenderOwner = this;
	return image;
	}
	catch (...) { delete image; throw; }
}

Image* RenderInterface::ProcessImage(Image* source,const GpuImageProcessing& processing)
{
	if(CurrentNativeThreadIdentity()!=App::primaryThreadId || !source)
		throw GpuImageCpuAccess{};
	RequireImageDimensions(mRenderer, processing.width, processing.height);
	if (processing.x<0 || processing.y<0 || processing.width>source->mWidth ||
		processing.height>source->mHeight || processing.x>source->mWidth-processing.width ||
		processing.y>source->mHeight-processing.height)
		throw std::invalid_argument("Image processing rectangle exceeds logical image");
	auto* original=CreateImageTexture(source);
	if(!original) throw GpuImageCpuAccess{};
	auto* image=new Image();
	try
	{
	image->mRenderOwner=this;
	image->mWidth=processing.width;image->mHeight=processing.height;
	image->mHasTrans=true;image->mHasAlpha=true;image->mForcedMode=true;
	image->mRenderTarget=false;
	image->mPixelScale = source->mPixelScale;
    auto physical = processing;
    physical.x *= source->mPixelScale;
    physical.y *= source->mPixelScale;
    physical.width *= source->mPixelScale;
    physical.height *= source->mPixelScale;
    image->mTexture=mRenderer->ProcessImage(original,physical);
	if (!image->mTexture)
		throw std::runtime_error("Image processing returned no GPU texture");
	mImageSet.insert(image);
	image->mRenderOwner=this;
	return image;
	}
	catch (...) { delete image; throw; }
}

void RenderInterface::RenderFontAtlas(Image* target,Image* source,
	std::span<const GpuFontGlyph> glyphs,bool forceWhite)
{
	auto* sourceTexture=CreateImageTexture(source);
	if(!sourceTexture || !target || !target->mTexture) throw GpuImageCpuAccess{};
	GpuImageDrawScope drawing(*this,target);
	if (!PreDraw()) throw std::exception{};
	mRenderer->RenderFontAtlas(target->mTexture,sourceTexture,
		glyphs,source->mGpuSamplingFlags,forceWhite);
}

void RenderInterface::SelectDrawSurface(Image* image)
{
	GpuTexture* target = nullptr;
	if (image != nullptr && image != App::ddInterface->mScreenImage)
	{
		if (!image->mRenderTarget || !image->mTexture)
			throw std::logic_error("Drawing requires a native GPU image target");
		target = image->mTexture;
	}
	else image = nullptr;
	mRenderer->SetRenderImage(target);
	mDrawSurface = image;
	mSceneBegun = mRenderer->sceneOpen;
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
ImagePixels RenderInterface::ReadImagePixels(const Image& image)
{
	if (CurrentNativeThreadIdentity()!=App::primaryThreadId) throw GpuImageCpuAccess{};
	if (mSceneBegun) throw std::logic_error("Image readback requires Flush before snapshot");
	if (&image==App::ddInterface->mScreenImage)
	{
		if (App::ddInterface->mRenderInterface!=this)
			throw std::invalid_argument("Screen does not belong to this renderer");
		ImagePixels result(image.mWidth,image.mHeight);
		result.pixels=mRenderer->ReadScenePixels();
		return result;
	}
	auto* texture=CreateImageTexture(const_cast<Image*>(&image));
	if (!texture) throw std::logic_error("Image has no GPU texture");
	auto result=mRenderer->ReadTexturePixels(texture);
	if (result.width!=image.mWidth*image.mPixelScale || result.height!=image.mHeight*image.mPixelScale)
		throw std::logic_error("GPU readback dimensions disagree with source image");
	return result;
}

namespace {
GpuTexture* TrackCompositionScratch(GpuRenderer& renderer,
	std::vector<GpuTexture*>& scratch,GpuTexture* texture)
{
#if (defined(PVZ_GPU_OPENGL) || defined(PVZ_GPU_WEBGL) || defined(PVZ_GPU_WEBGPU)) || defined(PVZ_GPU_D3D9)
	// These adapters retain raw inputs until successful adoption. If recording
	// the handle fails, it has not entered the caller's cleanup list yet.
	try { scratch.push_back(texture); }
	catch (...) { renderer.DestroyTexture(texture); throw; }
#else
	// Vulkan owns raw handles in its transfer-retirement queue. In particular,
	// failed adoption may already have destroyed the final raw handle.
	(void)renderer;
	(void)scratch;
#endif
	return texture;
}

// 裸图展平：把该图自身的颜色合成与嵌套层全部应用，返回合成结果裸图
// （与批量化前 UploadDecodedImage 递归语义逐位一致，只是不再全局登记）。
GpuTexture* UploadDecodedRaw(GpuRenderer& renderer,const ImageLib::Image& image,
	std::vector<GpuTexture*>& scratch)
{
	RequireImageDimensions(&renderer,image.mWidth,image.mHeight);
	GpuTexture* base=TrackCompositionScratch(renderer,scratch,
		renderer.CreateRawTexture(image.mWidth,image.mHeight,image.mBits,image.mWidth*4));
	if(image.mColorFromAlpha)
		base=TrackCompositionScratch(renderer,scratch,
			renderer.ComposeAlphaRaw(base,base,*image.mColorFromAlpha,true));
	for(const auto* layer:image.mAlphaLayers) {
		GpuTexture* alphaMask=UploadDecodedRaw(renderer,*layer,scratch);
		base=TrackCompositionScratch(renderer,scratch,
			renderer.ComposeAlphaRaw(base,alphaMask,0,false));
	}
	return base;
}

GpuTexture* UploadDecodedImage(GpuRenderer& renderer,const ImageLib::Image& image,bool opaque,
	[[maybe_unused]] bool fixTransparentEdges)
{
	RequireImageDimensions(&renderer,image.mWidth,image.mHeight);
	// 2026-10-11 用户裁决：只有最终可绘制结果进全局纹理表。合成链的底图/
	// 掩码/中间结果一律裸图，调用链内传句柄，批次完成后由渲染器统一销毁。
	const void* bits=image.mBits;
	if(!image.mColorFromAlpha && image.mAlphaLayers.empty())
		return renderer.CreateTexture(image.mWidth,image.mHeight,bits,image.mWidth*4,opaque);
	std::vector<GpuTexture*> scratch;
	try
	{
		GpuTexture* base=TrackCompositionScratch(renderer,scratch,
			renderer.CreateRawTexture(image.mWidth,image.mHeight,bits,image.mWidth*4));
		const auto compose = [&](GpuTexture* mask, unsigned int color, bool colorOnly,
			[[maybe_unused]] bool finalLayer) {
#if defined(PVZ_GPU_VULKAN) || defined(PVZ_GPU_OPENGL) || defined(PVZ_GPU_WEBGL) || defined(PVZ_GPU_WEBGPU)
			return renderer.ComposeAlphaRaw(base,mask,color,colorOnly,fixTransparentEdges && finalLayer);
#else
			return renderer.ComposeAlphaRaw(base,mask,color,colorOnly);
#endif
		};
		if (image.mColorFromAlpha)
			base=TrackCompositionScratch(renderer,scratch,
				compose(base,*image.mColorFromAlpha,true,image.mAlphaLayers.empty()));
		for (size_t i=0; i<image.mAlphaLayers.size(); ++i) {
			auto* alphaMask=UploadDecodedRaw(renderer,*image.mAlphaLayers[i],scratch);
			base=TrackCompositionScratch(renderer,scratch,
				compose(alphaMask,0,false,i+1==image.mAlphaLayers.size()));
		}
		// GL/DX9 adoption destroys the other raw handles on success; the
		// non-owning list must never be visited again after this returns.
#if defined(PVZ_GPU_METAL)
		return renderer.AdoptComposedTexture(base,fixTransparentEdges);
#else
		return renderer.AdoptComposedTexture(base);
#endif
	}
	catch (...)
	{
#if (defined(PVZ_GPU_OPENGL) || defined(PVZ_GPU_WEBGL) || defined(PVZ_GPU_WEBGPU)) || defined(PVZ_GPU_D3D9)
		for (auto it=scratch.rbegin();it!=scratch.rend();++it)
			renderer.DestroyTexture(*it);
#endif
		throw;
	}
}
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
static GpuBlend NativeBlend(int mode)
{
    if (mode < 0) mode = RenderState::drawMode;
    if (mode == Graphics::DRAWMODE_ADDITIVE) return GpuBlend::Additive;
    if (mode == Graphics::DRAWMODE_OPAQUE) return GpuBlend::Opaque;
    return GpuBlend::Normal;
}

#if defined(PVZ_GPU_RECTANGLES)
// The caller has already selected the destination and established the sampling scope.
static bool BeginNativeRectangles(GpuRenderer& renderer, MappedRectangleRun& run, GpuTexture* texture,
    const Rect* clip, int mode, bool additive, bool alternateDiagonal)
{
    GpuClip scissor{};
    if (clip) scissor = {clip->mX, clip->mY, clip->mWidth, clip->mHeight};
    const auto flags = CombinedImageSamplingFlags() | GpuRectangle::Diagonal(alternateDiagonal);
    return renderer.BeginRectangleRun(run, texture, flags, NativeBlend(mode),
        clip ? &scissor : nullptr, additive);
}
#endif

static void SubmitNativeQuads(std::span<const GpuVertex> vertices,
	GpuTexture* texture,int drawMode,const Rect* clipRect)
{
	// A deliberately empty clip is a visibility/measurement marker.
	if (clipRect && (clipRect->mWidth <= 0 || clipRect->mHeight <= 0)) return;
	GpuClip nativeClip{};
	if (clipRect) nativeClip={clipRect->mX,clipRect->mY,clipRect->mWidth,clipRect->mHeight};
	const auto blend = NativeBlend(drawMode);
	RenderState::renderer->SubmitQuads(vertices,texture,true,false,
		blend,clipRect ? &nativeClip : nullptr);
}

// Scratch storage for polygons and quads that need independent vertex attributes.
static std::vector<GpuVertex>& VertexScratch()
{
    static thread_local std::vector<GpuVertex> vertices;
    return vertices;
}

struct SolidPoint { float x, y; };

static void SubmitSolidQuads(std::span<const SolidPoint> points, const Color& color,
    int drawMode, const Rect* clip = nullptr)
{
    if (!RenderState::renderer || points.size() < 3 || (clip && (clip->mWidth <= 0 || clip->mHeight <= 0)))
        return;

    auto* white = RenderState::renderer->whiteTexture;
    const DWORD tint = RGBA_MAKE(color.mRed, color.mGreen, color.mBlue, color.mAlpha);
#if defined(PVZ_GPU_RECTANGLES)
    if (points.size() == 4 && IsParallelogram(points[1], points[2], points[0], points[3])) {
        MappedRectangleRun run;
        if (BeginNativeRectangles(*RenderState::renderer, run, white, clip, drawMode, false, false)) {
            // Keep the fan's original diagonal and winding.
            WriteImageRectangle(*run.next++, points[1], points[2], points[0], 0, 0, 0, 0, tint, run.material);
            RenderState::renderer->EndRectangleRun(run);
        }
        return;
    }
#endif
    const GpuVertex uniform{0, 0, ((tint >> 16) & 0xff) / 255.0f,
        ((tint >> 8) & 0xff) / 255.0f, (tint & 0xff) / 255.0f, ((tint >> 24) & 0xff) / 255.0f,
        0, 0, GpuRenderer::SlotOf(white) | CombinedImageSamplingFlags(),
        1u};
    const auto vertex = [&](size_t index) {
        auto result = uniform;
        result.x = points[index].x;
        result.y = points[index].y;
        return result;
    };

    // A fan shares its origin and the middle vertex of each pair of triangles.
    // Repeat the last corner for a final unpaired triangle.
    if (points.size() == 4) {
        const GpuVertex quad[] = {vertex(1), vertex(2), vertex(0), vertex(3)};
        SubmitNativeQuads(quad, white, drawMode, clip);
        return;
    }
    auto& output = VertexScratch();
    output.clear();
    output.reserve((points.size() - 1) / 2 * 4);
    for (size_t i = 1; i + 1 < points.size(); i += 2) {
        output.push_back(vertex(i));
        output.push_back(vertex(i + 1));
        output.push_back(vertex(0));
        output.push_back(vertex(std::min(i + 2, points.size() - 1)));
    }
    SubmitNativeQuads(output, white, drawMode, clip);
}

#if defined(PVZ_GPU_RECTANGLES)
bool RenderInterface::BeginRectangleRun(MappedRectangleRun& run, const TextureSource& source,
    const Rect* clip, int drawMode, bool additive, bool alternateDiagonal, Image* target)
{
    if (clip && (clip->mWidth <= 0 || clip->mHeight <= 0)) return false;
    if (mDrawSurface != target) SelectDrawSurface(target);
    if (!PreDraw()) return false;
    TextureSamplingScope sampling(source.mSamplingFlags);
    return BeginNativeRectangles(*mRenderer, run, source.mTexture, clip, drawMode, additive, alternateDiagonal);
}

RectangleWriteRange* RectangleBatch::Select(Image& destination, const TextureSource& source,
    const Rect* clip, int drawMode, bool additive, bool alternateDiagonal)
{
    // Each caller holds one destination, clip and sampling scope for the batch.
    const auto sampling = source.mSamplingFlags | GpuRectangle::Diagonal(alternateDiagonal);
    if (mRun.next && mRun.next != mRun.end && mDestination == &destination && mTexture == source.mTexture &&
        mSampling == sampling && mMode == drawMode && mAdditive == additive && mClip == clip)
        return &mRun;

    auto& render = *destination.mRenderOwner;
    Image* target = &destination == App::ddInterface->mScreenImage ? nullptr : &destination;
    Finish();
    if (!render.BeginRectangleRun(mRun, source, clip, drawMode, additive, alternateDiagonal, target))
        return nullptr;
    mDestination = &destination;
    mTexture = source.mTexture;
    mSampling = sampling;
    mMode = drawMode;
    mAdditive = additive;
    mClip = clip;
    return &mRun;
}

void RectangleBatch::Finish()
{
    if (mRun.next)
        mDestination->mRenderOwner->mRenderer->EndRectangleRun(mRun);
}
#endif

// Affine images are defined by three corners. Only legacy vertex paths need the fourth.
struct ImageBasis
{
    SexyVector2 origin;
    SexyVector2 bottomLeft;
    SexyVector2 topRight;
#if !defined(PVZ_GPU_RECTANGLES)
    SexyVector2 bottomRight;
#endif
};

// Keep UVs scalar across this call. Wasm LTO can otherwise promote a region
// reference to v128 and pass it through the JS exception wrapper.
static void SubmitTextureQuad(const ImageBasis& basis, float u0, float v0, float u1, float v1,
	const Color& color, GpuTexture* texture, const Rect* clip)
{
	if (!RenderState::renderer || (clip && (clip->mWidth <= 0 || clip->mHeight <= 0))) return;
	// Decode the uniform tint once, preserving the existing packed-color semantics.
	const DWORD packed = RGBA_MAKE(color.mRed, color.mGreen, color.mBlue, color.mAlpha);
#if defined(PVZ_GPU_RECTANGLES)
    MappedRectangleRun run;
    if (BeginNativeRectangles(*RenderState::renderer, run, texture, clip,
            RenderState::drawMode, false, clip != nullptr)) {
        WriteImageRectangle(*run.next++, basis.origin, basis.bottomLeft, basis.topRight,
            u0, v0, u1, v1, packed, run.material);
        RenderState::renderer->EndRectangleRun(run);
    }
#else
    const SexyVector2 points[4]{basis.origin, basis.bottomLeft, basis.topRight, basis.bottomRight};
#if defined(PVZ_GPU_VULKAN) && !defined(PVZ_VULKAN_SPRITE_EXPERIMENT)
    const GpuTexturedQuad quad{points, u0, v0, u1, v1, packed, CombinedImageSamplingFlags(), 1u};
    GpuClip nativeClip{};
    if (clip) nativeClip = {clip->mX, clip->mY, clip->mWidth, clip->mHeight};
    RenderState::renderer->SubmitTexturedQuad(quad, texture, NativeBlend(RenderState::drawMode),
        clip ? &nativeClip : nullptr);
#else
	const float red = ((packed >> 16) & 0xff) / 255.0f;
	const float green = ((packed >> 8) & 0xff) / 255.0f;
	const float blue = (packed & 0xff) / 255.0f;
	const float alpha = ((packed >> 24) & 0xff) / 255.0f;
	const uint32_t slot = GpuRenderer::SlotOf(texture) | CombinedImageSamplingFlags();
	const uint32_t sampler = 1u;
	// Preserve the previous strip/fan diagonal, including non-parallelogram UVs.
	static constexpr unsigned int order[2][4]{{0,1,2,3},{1,3,0,2}};
	GpuVertex vertices[4];
	const auto& indices = order[clip != nullptr];
	for (size_t i = 0; i < std::size(vertices); ++i)
	{
		const auto index = indices[i];
		vertices[i] = {points[index].x, points[index].y, red, green, blue, alpha,
			(index & 2) ? u1 : u0, (index & 1) ? v1 : v0,
			slot, sampler};
	}
	GpuClip nativeClip{};
	if (clip) nativeClip = {clip->mX,clip->mY,clip->mWidth,clip->mHeight};
	const auto blend = NativeBlend(RenderState::drawMode);
	RenderState::renderer->SubmitQuads(vertices,texture,true,false,
		blend,clip ? &nativeClip : nullptr);
#endif
#endif
}

void TextureSource::Blt(float theX, float theY, const TextureRegion& theSrcRect, const Color& theColor) const
{
	TextureSamplingScope sampling(mSamplingFlags);
	if(theSrcRect.mWidth<=0 || theSrcRect.mHeight<=0)
		return;
	const float right=theX+theSrcRect.mWidth;
	const float bottom=theY+theSrcRect.mHeight;
	const ImageBasis points{{theX,theY},{theX,bottom},{right,theY},
#if !defined(PVZ_GPU_RECTANGLES)
        {right,bottom},
#endif
    };
	SubmitTextureQuad(points,theSrcRect.mU0,theSrcRect.mV0,theSrcRect.mU1,theSrcRect.mV1,
		theColor,mTexture,nullptr);
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
static ImageBasis TransformedBasis(const SexyMatrix3& matrix, const TextureRegion& source, bool center)
{
    const float width = center ? source.mWidth * 0.5f : source.mWidth;
    const float height = center ? source.mHeight * 0.5f : source.mHeight;
    const SexyVector2 horizontal(matrix.m00 * width, matrix.m10 * width);
    const SexyVector2 vertical(matrix.m01 * height, matrix.m11 * height);
    const SexyVector2 origin(matrix.m02, matrix.m12);
    if (center)
        return {-horizontal - vertical + origin, -horizontal + vertical + origin, horizontal - vertical + origin,
#if !defined(PVZ_GPU_RECTANGLES)
            horizontal + vertical + origin,
#endif
        };
    return {origin, vertical + origin, horizontal + origin,
#if !defined(PVZ_GPU_RECTANGLES)
        horizontal + vertical + origin,
#endif
    };
}

#if defined(PVZ_GPU_RECTANGLES)
bool RectangleBatch::DrawGlyph(Graphics& graphics, Image& image, const TextureRegion& source,
    const Color& color, int drawMode, const SexyMatrix3& transform, bool center, const Rect* clip)
{
    const auto& bounds = graphics.mClipRect;
    if (source.mWidth <= 0 || source.mHeight <= 0 || bounds.mWidth <= 0 || bounds.mHeight <= 0)
        return true;
    auto* destination = graphics.mDestImage;
    if (!destination || !destination->IsGpuDrawTarget() || destination == &image ||
        !destination->mRenderOwner->mTransformStack.empty() || !image.mTexture)
    {
        Finish();
        return false;
    }
    auto& render = *destination->mRenderOwner;
    const TextureSource texture{render.CreateImageTexture(&image), image.mGpuSamplingFlags};
    if (!texture.mTexture) return true;
    auto* range = Select(*destination, texture, clip, drawMode, false, clip != nullptr);
    if (range)
    {
        const auto basis = TransformedBasis(transform, source, center);
        WriteImageRectangle(*range->next++, basis.origin, basis.bottomLeft, basis.topRight,
            source.mU0, source.mV0, source.mU1, source.mV1, color.ToInt(), range->material);
    }
    return true;
}
#endif

void TextureSource::BltTransformed(const SexyMatrix3 &theTrans, const TextureRegion& theSrcRect, const Color& theColor, const Rect *theClipRect, float theX, float theY, bool center) const
{
	TextureSamplingScope sampling(mSamplingFlags);
	if(theSrcRect.mWidth<=0 || theSrcRect.mHeight<=0)
		return;
	if (theX == 0 && theY == 0)
	{
		const auto points = TransformedBasis(theTrans, theSrcRect, center);
		SubmitTextureQuad(points, theSrcRect.mU0, theSrcRect.mV0, theSrcRect.mU1, theSrcRect.mV1,
			theColor, mTexture, theClipRect);
		return;
	}
	const float x=center ? -theSrcRect.mWidth/2.0f : 0.0f;
	const float y=center ? -theSrcRect.mHeight/2.0f : 0.0f;
    const auto toDestination = [&](float px, float py) {
        return theTrans * SexyVector2(px, py) + SexyVector2(theX, theY);
    };
    const ImageBasis p{toDestination(x, y), toDestination(x, y + theSrcRect.mHeight),
        toDestination(x + theSrcRect.mWidth, y),
#if !defined(PVZ_GPU_RECTANGLES)
        toDestination(x + theSrcRect.mWidth, y + theSrcRect.mHeight),
#endif
    };
	SubmitTextureQuad(p,theSrcRect.mU0,theSrcRect.mV0,theSrcRect.mU1,theSrcRect.mV1,
		theColor,mTexture,theClipRect);
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
GpuTexture* RenderInterface::CreateImageTexture(Image *image)
{
	if(CurrentNativeThreadIdentity()!=App::primaryThreadId) throw GpuImageCpuAccess{};
	// Empty images have no texture; oversized images throw without tiling.
	if (image == nullptr || image->mWidth <= 0 || image->mHeight <= 0)
	{
		return nullptr;
	}
	if (image->mRenderOwner && image->mRenderOwner!=this)
		throw std::logic_error("Image belongs to another renderer");
	if (image->mTexture)
		return image->mTexture;
	RequireImageDimensions(mRenderer,image->mWidth,image->mHeight);
	if (!image->mPendingDecoded || !image->mPendingDecoded->mBits)
		throw std::logic_error("Image has no loading payload for GPU upload");
	image->CommitBits();
	const auto& decoded=*image->mPendingDecoded;
	if (decoded.mWidth!=image->mWidth*image->mPixelScale || decoded.mHeight!=image->mHeight*image->mPixelScale)
		throw std::logic_error("Image loading payload dimensions differ");
	const bool fixTransparentEdges=decoded.HasComposition() &&
		(image->mGpuSamplingFlags & GpuVertex::kAlphaEdgeFilter) != 0;
	auto* texture=UploadDecodedImage(*mRenderer,decoded,!image->mHasAlpha && !image->mHasTrans,
		fixTransparentEdges);
	if (!texture)
		throw std::runtime_error("Image upload returned no GPU texture");
	try
	{
		AutoCrit lock(App::ddInterface->mCritSect);
		mImageSet.insert(image);
	}
	catch (...) { mRenderer->DestroyTexture(texture); throw; }
	image->mTexture=texture;
	image->mRenderTarget=false;
	image->mRenderOwner=this;
#if defined(PVZ_GPU_METAL) || defined(PVZ_GPU_VULKAN) || defined(PVZ_GPU_OPENGL) || defined(PVZ_GPU_WEBGL) || defined(PVZ_GPU_WEBGPU)
	if (fixTransparentEdges)
		image->mGpuSamplingFlags &= ~GpuVertex::kAlphaEdgeFilter;
#endif
	image->PurgeBits();
	return texture;
}

GpuTexture* RenderInterface::UploadAtlasTexture(ImageLib::Image*& decoded)
{
	if (CurrentNativeThreadIdentity()!=App::primaryThreadId)
		throw GpuImageCpuAccess{};
	if (!decoded || !decoded->mBits || decoded->HasComposition())
		throw std::logic_error("Atlas has no plain loading payload");
	RequireImageDimensions(mRenderer,decoded->mWidth,decoded->mHeight);
	// Atlases bypass ResourceManager's ordinary image sanding. Transparent
	// source texels may still contain white RGB, which linear sampling blends
	// into visible edges. Repair once before upload; alpha and visible RGB stay
	// unchanged, and the decoded pixels are still discarded below.
	ImageLib::FixTransparentEdges(*decoded);
	auto* texture=mRenderer->CreateTexture(decoded->mWidth,decoded->mHeight,
		decoded->mBits,decoded->mWidth*4,false);
	if (!texture)
		throw std::runtime_error("Atlas upload returned no GPU texture");
	try
	{
		mAtlasTextures.emplace(texture,std::array{decoded->mWidth,decoded->mHeight});
	}
	catch (...) { mRenderer->DestroyTexture(texture); throw; }
	delete std::exchange(decoded,nullptr);
	return texture;
}

void RenderInterface::FreeAtlasTextures()
{
	for (const auto& [texture,dimensions]:mAtlasTextures)
		mRenderer->DestroyTexture(texture);
	mAtlasTextures.clear();
}

void RenderInterface::CloneUploadedImage(Image* target,const Image& source)
{
	auto* original=CreateImageTexture(const_cast<Image*>(&source));
	if(!original) throw GpuImageCpuAccess{};
	if(!target || target->mTexture || target->mRenderOwner)
		throw GpuImageCpuAccess{};
	if (source.mRenderTarget)
	{
		// A copied font/render image must remain a writable GPU target. Use a
		// temporary render target rather than a sampled-only texture copy.
		auto* clone=CreateRenderImage(source.mWidth,source.mHeight,source.mPixelScale);
		try
		{
			{
				GpuImageDrawScope drawing(*this,clone);
				GpuImageSamplingScope sampling(0);
				struct RestoreCopyState
				{
					int mode=RenderState::drawMode;
					~RestoreCopyState()
					{
						RenderState::drawMode=mode;
					}
				} restore;
				if (!PreDraw()) throw GpuImageCpuAccess{};
				RenderState::drawMode=Graphics::DRAWMODE_OPAQUE;
				// Raw pixel copy: ignore the caller's transform and tint/filter
				// state while retaining the source/target alpha convention.
				TextureSource{original,0}.Blt(
					0,0,TextureRegion{0,0,1,1,source.mWidth,source.mHeight},Color::White);
			}
			// Registration may allocate. Publish no ownership until it succeeds.
			mImageSet.insert(target);
			target->mTexture=clone->mTexture;
			target->mRenderTarget=true;
			target->mRenderOwner=this;
			clone->mTexture=nullptr;
			delete clone;
			return;
		}
		catch (...) { delete clone; throw; }
	}
	RequireImageDimensions(mRenderer,source.mWidth,source.mHeight);
	auto* copy=mRenderer->CopyTexture(original);
	if (!copy)
		throw std::runtime_error("Image copy returned no GPU texture");
	try
	{
	mImageSet.insert(target);
	target->mTexture=copy;
	target->mRenderTarget=false;
	target->mRenderOwner=this;
	}
	catch (...) { mRenderer->DestroyTexture(copy); throw; }
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
bool RenderInterface::HasCausticsCompute() const
{
	return mRenderer != NULL && mRenderer->HasCausticsCompute();
}

bool RenderInterface::InstallCausticsCompute(Image* theImage, Image* source)
{
	if (mRenderer == NULL || !mRenderer->HasCausticsCompute())
		throw std::logic_error("Pool requires native GPU caustics");
	if (theImage == NULL || theImage->mTexture != nullptr || source==nullptr)
		throw std::logic_error("Invalid pool GPU image ownership");
	auto* sourceTexture=CreateImageTexture(source);
	if(!sourceTexture)
		throw std::logic_error("Pool lookup requires one resident GPU texture");

	const int& aWidth = theImage->mWidth;
	const int& aHeight = theImage->mHeight;
	RequireImageDimensions(mRenderer,aWidth,aHeight);
	auto* texture=mRenderer->CreateCausticsTexture(aWidth,aHeight,sourceTexture);
	if (!texture)
		throw std::runtime_error("Caustics allocation returned no GPU texture");
	try
	{
	AutoCrit aCrit(App::ddInterface->mCritSect);
	mImageSet.insert(theImage);
	theImage->mTexture=texture;
	theImage->mRenderTarget=false;
	theImage->mRenderOwner=this;
	theImage->PurgeBits();
	return true;
	}
	catch (...) { mRenderer->DestroyTexture(texture); throw; }
}

void RenderInterface::SetCausticsTimeNs(unsigned long long theTimeNs)
{
	if (mRenderer != NULL)
		mRenderer->SetCausticsTimeNs(theTimeNs);
}

void RenderInterface::UseCausticsImages(Image* output,Image* source)
{
	mRenderer->UseCausticsTexture(output->mTexture,source->mTexture);
}

GpuTexture* RenderInterface::GetCausticsTexture() const
{
	return mRenderer != NULL ?
		GpuBackendDetail::CausticsTexture<BuildConfig::Graphics>(*mRenderer) : NULL;
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
void RenderInterface::RemoveImage(Image* image)
{
	if (mDrawSurface==image)
	{
		if (mRenderer) SelectDrawSurface(nullptr);
		else mDrawSurface=nullptr;
	}
	AutoCrit aCrit(App::ddInterface->mCritSect);
	mImageSet.erase(image);
	if (image->mTexture) mRenderer->DestroyTexture(image->mTexture);
	image->mTexture=nullptr;
	image->mRenderOwner=nullptr;
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
void RenderInterface::Cleanup()
{
	Flush();
	if(mRenderer!=nullptr) SelectDrawSurface(nullptr);

	ImageSet::iterator anItr;
	for (anItr = mImageSet.begin(); anItr != mImageSet.end(); ++anItr)
	{
		Image *anImage = *anItr;
		if (anImage->mTexture) mRenderer->DestroyTexture(anImage->mTexture);
		anImage->mTexture = nullptr;
		anImage->mRenderOwner=nullptr;
	}
	mImageSet.clear();
	FreeAtlasTextures();

	if (mRenderer != NULL)
	{
		if (RenderState::renderer == mRenderer)
			RenderState::renderer = nullptr;
		delete mRenderer;
		mRenderer = nullptr;
	}
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
void RenderInterface::SetCurTexture(Image *theImage)
{
	CreateImageTexture(theImage);
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
void RenderInterface::PushTransform(const SexyMatrix3 &theTransform, bool concatenate)
{
	if (concatenate && !mTransformStack.empty())
		mTransformStack.push_back(mTransformStack.back() * theTransform);
	else
		mTransformStack.push_back(theTransform);
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
void RenderInterface::PopTransform()
{
	if (!mTransformStack.empty())
		mTransformStack.pop_back();
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
void RenderInterface::Blt(Image* theImage, float theX, float theY, const Rect& theSrcRect, const Color& theColor, int theDrawMode)
{
	if (!mTransformStack.empty())
	{
		BltClipF(theImage, theX, theY, theSrcRect, NULL, theColor, theDrawMode);
		return;
	}

	if (!PreDraw())
		return;

	auto* texture = CreateImageTexture(theImage);
	if (!texture)
		return;

	RenderState::drawMode = theDrawMode;

	// Both integer and fractional sprite draws default to linear sampling.
	TextureSource{texture,theImage->mGpuSamplingFlags}.Blt(
		theX,theY,PixelSourceToUv(theSrcRect,theImage->mWidth,theImage->mHeight),theColor);
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
void RenderInterface::BltMirror(Image* theImage, float theX, float theY, const Rect& theSrcRect, const Color& theColor, int theDrawMode)
{
	SexyTransform2D aTransform;
	aTransform.Translate(-theSrcRect.mWidth, 0);
	aTransform.Scale(-1, 1);
	aTransform.Translate(theX, theY);
	BltTransformed(theImage, NULL, theColor, theDrawMode, theSrcRect, aTransform);
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
void RenderInterface::BltClipF(Image* theImage, float theX, float theY, const Rect& theSrcRect, const Rect *theClipRect, const Color& theColor, int theDrawMode)
{
	SexyTransform2D aTransform;
	aTransform.Translate(theX, theY);
	BltTransformed(theImage, theClipRect, theColor, theDrawMode, theSrcRect, aTransform);
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
void RenderInterface::StretchBlt(Image* theImage, const FRect& theDestRect, const Rect& theSrcRect, const Rect* theClipRect, const Color &theColor, int theDrawMode, bool mirror)
{
	float xScale = (float)theDestRect.mWidth / theSrcRect.mWidth;
	float yScale = (float)theDestRect.mHeight / theSrcRect.mHeight;

	SexyTransform2D aTransform;
	if (mirror)
	{
		aTransform.Translate(-theSrcRect.mWidth, 0);
		aTransform.Scale(-xScale, yScale);
	}
	else
		aTransform.Scale(xScale, yScale);

	aTransform.Translate(theDestRect.mX, theDestRect.mY);
	BltTransformed(theImage, theClipRect, theColor, theDrawMode, theSrcRect, aTransform);
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
void RenderInterface::BltRotated(Image* theImage, float theX, float theY, const Rect* theClipRect, const Color& theColor, int theDrawMode, double theRot, float theRotCenterX, float theRotCenterY, const Rect &theSrcRect)
{
	SexyTransform2D aTransform;
	aTransform.Translate(-theRotCenterX, -theRotCenterY);
	aTransform.RotateRad(theRot);
	aTransform.Translate(theX + theRotCenterX, theY + theRotCenterY);
	BltTransformed(theImage, theClipRect, theColor, theDrawMode, theSrcRect, aTransform);
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
static void BltPreparedSource(RenderInterface& render,const TextureSource& source,
	const Rect* theClipRect,const Color& theColor,int theDrawMode,const TextureRegion& theSrcRect,
	const SexyMatrix3& theTransform,float theX,float theY,bool center)
{
	RenderState::drawMode = theDrawMode;

	if (!render.mTransformStack.empty())
	{
		if (theX != 0 || theY != 0)
		{
			SexyTransform2D aTransform;
			if (center)
				aTransform.Translate(-theSrcRect.mWidth/2.0f, -theSrcRect.mHeight/2.0f);
			aTransform = theTransform * aTransform;
			aTransform.Translate(theX, theY);
			aTransform = render.mTransformStack.back() * aTransform;
			source.BltTransformed(aTransform, theSrcRect, theColor, theClipRect);
		}
		else
		{
			SexyTransform2D aTransform = render.mTransformStack.back() * theTransform;
			source.BltTransformed(aTransform, theSrcRect, theColor, theClipRect, theX, theY, center);
		}
	}
	else
	{
		source.BltTransformed(theTransform, theSrcRect, theColor, theClipRect, theX, theY, center);
	}
}

void RenderInterface::BltTransformed(Image* image,const Rect* clip,const Color& color,
	int drawMode,const Rect& sourceRect,const SexyMatrix3& transform,
	float x,float y,bool center)
{
	if (!PreDraw()) return;
	auto* texture=CreateImageTexture(image);
	if (!texture) return;
	BltPreparedSource(*this,TextureSource{texture,image->mGpuSamplingFlags},
		clip,color,drawMode,PixelSourceToUv(sourceRect,image->mWidth,image->mHeight),
		transform,x,y,center);
}

void RenderInterface::BltTransformed(const TextureSource& source,const Rect* clip,
	const Color& color,int drawMode,const TextureRegion& sourceRect,const SexyMatrix3& transform,float x,float y,bool center)
{
	if (!source.mTexture || !PreDraw()) return;
	BltPreparedSource(*this,source,clip,color,drawMode,sourceRect,transform,x,y,center);
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
void RenderInterface::DrawLine(double theStartX, double theStartY, double theEndX, double theEndY, const Color& theColor, int theDrawMode)
{
	if (!PreDraw())
		return;

	RenderState::drawMode = theDrawMode;

	float x1, y1, x2, y2;

	if (!mTransformStack.empty())
	{
		SexyVector2 p1(theStartX, theStartY);
		SexyVector2 p2(theEndX, theEndY);
		p1 = mTransformStack.back()*p1;
		p2 = mTransformStack.back()*p2;
		x1 = p1.x;
		y1 = p1.y;
		x2 = p2.x;
		y2 = p2.y;
	}
	else
	{
		x1 = theStartX;
		y1 = theStartY;
		x2 = theEndX;
		y2 = theEndY;
	}

	// The four corners form a parallelogram, including for diagonal lines.
	float aDx = x2 - x1;
	float aDy = y2 - y1;
	float aLen = sqrtf(aDx*aDx + aDy*aDy);
	if (aLen < 1.0f)
		aLen = 1.0f;
	float aPx = -aDy / aLen * 0.5f;
	float aPy = aDx / aLen * 0.5f;

    const SolidPoint points[] = {{x1 + aPx, y1 + aPy}, {x2 + aPx, y2 + aPy},
        {x2 - aPx, y2 - aPy}, {x1 - aPx, y1 - aPy}};
    SubmitSolidQuads(points, theColor, theDrawMode);
}

void RenderInterface::FillRect(const Rect& theRect, const Color& theColor, int theDrawMode)
{
	if (!PreDraw())
		return;

	RenderState::drawMode = theDrawMode;

    const float x = theRect.mX;
    const float y = theRect.mY;
    const float right = x + theRect.mWidth;
    const float bottom = y + theRect.mHeight;
    SolidPoint points[] = {{x, y}, {x, bottom}, {right, bottom}, {right, y}};
    if (!mTransformStack.empty())
    {
        const auto& transform = mTransformStack.back();
        for (auto& point : points)
        {
            const auto transformed = transform * SexyVector2(point.x, point.y);
            point = {transformed.x, transformed.y};
        }
    }
    SubmitSolidQuads(points, theColor, theDrawMode);
}

void RenderInterface::FillPoly(const Point theVertices[], int theNumVertices, const Rect* theClipRect,
    const Color& theColor, int theDrawMode, int tx, int ty)
{
    if (theNumVertices < 3 || !PreDraw())
        return;
    RenderState::drawMode = theDrawMode;

    SolidPoint local[100];
    auto* points = local;
    const auto count = static_cast<size_t>(theNumVertices);
    if (count > std::size(local))
    {
        static thread_local std::vector<SolidPoint> scratch;
        scratch.resize(count);
        points = scratch.data();
    }
    const auto* transform = mTransformStack.empty() ? nullptr : &mTransformStack.back();
    for (size_t i = 0; i < count; ++i)
    {
        const SexyVector2 point(theVertices[i].mX + float(tx), theVertices[i].mY + float(ty));
        const auto result = transform ? *transform * point : point;
        points[i] = {result.x, result.y};
    }
    SubmitSolidQuads({points, count}, theColor, theDrawMode, theClipRect);
}

void RenderInterface::DrawPool(Image* image,const GpuPoolParams& params)
{
    if (!PreDraw()) return;
    auto* texture=CreateImageTexture(image);
    if (!texture) return;
    TextureSamplingScope sampling(image->mGpuSamplingFlags);
    if (params.clip.width <= 0 || params.clip.height <= 0) return;
    auto state=params;
    // The live caustic mesh spans two periods on each axis.
    state.sampler = 3u; // Linear repeat, including the WebGPU mesh path.
    state.samplingFlags|=CombinedImageSamplingFlags();
    mRenderer->SubmitPool(texture,state);
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
void RenderInterface::DrawQuadsTex(std::span<const std::array<TriVertex,4>> quads,
    const Color& color,int drawMode,const TextureSource& source,float tx,float ty,const Rect* clip)
{
    if (quads.empty() || !source.mTexture || !PreDraw()) return;
    RenderState::drawMode=drawMode;
    TextureSamplingScope sampling(source.mSamplingFlags);
    const DWORD fallback = color.ToInt();
#if defined(PVZ_GPU_RECTANGLES)
    if (clip && (clip->mWidth <= 0 || clip->mHeight <= 0)) return;
    const auto colorOf = [fallback](const TriVertex& vertex) { return vertex.color ? vertex.color : fallback; };
    const auto rectangular = [&](const auto& q) {
        return IsParallelogram(q.data()) && HasRectangularUVs(q.data()) &&
            colorOf(q[0]) == colorOf(q[1]) &&
            colorOf(q[0]) == colorOf(q[2]) && colorOf(q[0]) == colorOf(q[3]);
    };
    // A self-blit must keep one source snapshot even if it spans multiple uploads.
    const bool feedback = mDrawSurface && source.mTexture == mDrawSurface->mTexture;
    // GL and WebGPU flush their upload arena before taking the snapshot.
    if ((!feedback || quads.size() <= RectangleCapacity) && std::all_of(quads.begin(), quads.end(), rectangular)) {
        MappedRectangleRun run;
        const auto translated = [&](const TriVertex& v) { return SolidPoint{v.x + tx, v.y + ty}; };
        for (const auto& q : quads) {
            if (!run.next) {
                if (!BeginNativeRectangles(*mRenderer, run, source.mTexture, clip, drawMode, false, false))
                    return;
                if (feedback && quads.size() > size_t(run.end - run.next)) {
                    mRenderer->EndRectangleRun(run);
                    throw std::overflow_error("Feedback draw exceeds the remaining frame capacity");
                }
            }
            const bool rows = q[0].u != q[1].u || q[0].v != q[2].v;
            WriteImageRectangle(*run.next++, translated(q[0]), translated(q[1 + rows]), translated(q[2 - rows]),
                q[0].u, q[0].v, q[3].u, q[3].v, colorOf(q[0]), run.material);
            if (run.next == run.end) mRenderer->EndRectangleRun(run);
        }
        if (run.next) mRenderer->EndRectangleRun(run);
        return;
    }
#endif
    const auto slot = GpuRenderer::SlotOf(source.mTexture) | CombinedImageSamplingFlags();
    const unsigned sampler = 1u;
    auto& vertices = VertexScratch();
    vertices.resize(quads.size() * 4);
    auto* output = vertices.data();
    for (const auto& quad : quads) {
        for (const auto& v : quad) {
            const DWORD tint = v.color ? v.color : fallback;
            *output++ = {v.x + tx, v.y + ty, ((tint >> 16) & 255) / 255.f,
                ((tint >> 8) & 255) / 255.f, (tint & 255) / 255.f, (tint >> 24) / 255.f,
                v.u, v.v, slot, sampler};
        }
    }
    SubmitNativeQuads(vertices, source.mTexture, drawMode, clip);
}

void RenderInterface::Flush()
{
	if (mRenderer != NULL)
	{
		if (mSceneBegun)
		{
			// EndSceneAndPresent may synchronously dispatch window messages through
			// Present. Clear ownership before entering it so a re-entrant redraw
			// cannot submit the same scene a second time.
			mSceneBegun = false;
			mRenderer->EndSceneAndPresent();
		}
		return;
	}
}
