#pragma once
#include "ImageReadback.h"

#include "GpuBackend.h"
#include "TextureSource.h"

#include "Common.h"
#include "Image.h"
#include "TriVertex.h"
#include "misc/SexyMatrix.h"
#include <array>
#include <span>
#include <unordered_map>
#include <vector>


namespace Sexy
{

class DDInterface;
class Graphics;
class SexyMatrix3;
class TriVertex;

namespace RenderState
{
	extern uint32_t imageSamplingFlags;
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
enum class GpuImageColorFilter : uint32_t
{
	None = 0,
	White = 0x10000000u,
	WashedOut = 0x20000000u,
	LessWashedOut = 0x30000000u
};

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////

class RenderInterface
{
public:
	NativeWindowHandle		mHWnd;
	int						mWidth;
	int						mHeight;

	int						mPresentWidth;				// output (scaled) width
	int						mPresentHeight;				// output (scaled) height

	bool					mSceneBegun;
    // Latched for one outer screen draw; offscreen rendering is independent.
    bool mScreenDrawDeferred = false;
	bool					mIsWindowed;

	typedef std::set<Image*> ImageSet;
	ImageSet mImageSet;
	// Atlas lifetime/diagnostic bookkeeping only; definitions borrow the keys
	// directly and do not point at entries in this registry.
	std::unordered_map<GpuTexture*,std::array<int,2>> mAtlasTextures;

	using TransformStack = std::vector<SexyMatrix3>;
	TransformStack mTransformStack;

	GpuRenderer*			mRenderer;
	Image*                  mDrawSurface = nullptr;

public:
	// 池水焦散 GPU 直写（2026-10-05 立项：每帧 CPU 生成 8192px + 纹理重传
	// 是性能缺陷）。Install 一次性接管 theImage 的纹理并上传 LUT；此后每帧
	// SetCausticsTimeNs(elapsedNs)，BeginScene 前渲染器 compute 直写目标纹理。
	bool HasCausticsCompute() const;
	bool InstallCausticsCompute(Image* theImage, Image* source);
	void UseCausticsImages(Image* output, Image* source);
	void SetCausticsTimeNs(unsigned long long theTimeNs);
	GpuTexture* GetCausticsTexture() const;
    void DrawPool(Image* texture, const GpuPoolParams& params);

protected:
	bool					InitGPU();	

public:
	RenderInterface();
	~RenderInterface();

	void					Cleanup();
	void					PushTransform(const SexyMatrix3 &theTransform, bool concatenate = true);
	void					PopTransform();
	
	bool					PreDraw();
#if defined(PVZ_GPU_RECTANGLES)
    bool BeginRectangleRun(MappedRectangleRun& run, const TextureSource& source,
                           const Rect* clip, int drawMode, bool additive, bool alternateDiagonal,
                           Image* target = nullptr);
#endif
    void ResizeScene(int width, int height);
	[[nodiscard("caller owns the returned Image")]]
	Image* CreateRenderImage(int width, int height);
    Image* CreateRenderImage(int width, int height, int pixelScale);
	[[nodiscard("assign the returned GPU pointer to the shared atlas binding")]]
	GpuTexture* UploadAtlasTexture(ImageLib::Image*& decoded);
	void FreeAtlasTextures();
	[[nodiscard("caller owns the returned Image")]]
	Image* ProcessImage(Image* source,const GpuImageProcessing& processing);
	void RenderFontAtlas(Image* target,Image* source,
		std::span<const GpuFontGlyph> glyphs,bool forceWhite);
	void                    SelectDrawSurface(Image* image);
	void					Flush();
	// Diagnostic/export only, on the owning thread with a flushed scene.
	// Always reads the GPU; no CPU bitmap or palette fallback.
	ImagePixels ReadImagePixels(const Image& image);
	void RemoveImage(Image* image);
	// Window/fullscreen or custom-scale changes: resize the swapchain only.
	// The device, scene target and uploaded image textures all survive, so
	// toggling modes never triggers a full re-upload or GPU stall.
	bool					ResizePresent(int thePresentWidth, int thePresentHeight);
    // false means deferred, not failed. Invalid ownership / Vulkan errors throw.
	bool					PresentRetainedFrame();

	// Commit/upload once, discard the loading payload, and return the GPU handle.
	GpuTexture* CreateImageTexture(Image *theImage);
	void CloneUploadedImage(Image* target,const Image& source);
	void					SetCurTexture(Image *theImage);
	void					Blt(Image* theImage, float theX, float theY, const Rect& theSrcRect, const Color& theColor, int theDrawMode);
	void					BltClipF(Image* theImage, float theX, float theY, const Rect& theSrcRect, const Rect *theClipRect, const Color& theColor, int theDrawMode);
	void					BltMirror(Image* theImage, float theX, float theY, const Rect& theSrcRect, const Color& theColor, int theDrawMode);
	void					StretchBlt(Image* theImage,  const FRect& theDestRect, const Rect& theSrcRect, const Rect* theClipRect, const Color &theColor, int theDrawMode, bool mirror = false);
	void					BltRotated(Image* theImage, float theX, float theY, const Rect* theClipRect, const Color& theColor, int theDrawMode, double theRot, float theRotCenterX, float theRotCenterY, const Rect& theSrcRect);
	void					BltTransformed(Image* theImage, const Rect* theClipRect, const Color& theColor, int theDrawMode, const Rect &theSrcRect, const SexyMatrix3 &theTransform, float theX = 0, float theY = 0, bool center = false);
	void BltTransformed(const TextureSource& source, const Rect* clip, const Color& color,
		int drawMode, const TextureRegion& sourceRect, const SexyMatrix3& transform,
		float x = 0, float y = 0, bool center = false);
	void					DrawLine(double theStartX, double theStartY, double theEndX, double theEndY, const Color& theColor, int theDrawMode);
	void					FillRect(const Rect& theRect, const Color& theColor, int theDrawMode);
    void DrawQuadsTex(std::span<const std::array<TriVertex,4>> quads,const Color& color,
        int drawMode,const TextureSource& source,float tx=0,float ty=0,const Rect* clip=nullptr);
	void					FillPoly(const Point theVertices[], int theNumVertices, const Rect *theClipRect, const Color &theColor, int theDrawMode, int tx, int ty);

	bool					InitFromDDInterface(DDInterface *theInterface);


};

#if defined(PVZ_GPU_RECTANGLES)
// One emitter or ordered glyph list. Finish before any unrelated rendering.
// An exception discards the uncommitted range without advancing the stream.
class RectangleBatch
{
    Image* mDestination = nullptr;
    GpuTexture* mTexture = nullptr;
    std::uint32_t mSampling = 0;
    int mMode = 0;
    bool mAdditive = false;
    const Rect* mClip = nullptr;
    MappedRectangleRun mRun;

public:
    RectangleBatch() = default;
    RectangleBatch(const RectangleBatch&) = delete;
    RectangleBatch& operator=(const RectangleBatch&) = delete;
    RectangleWriteRange* Select(Image& destination, const TextureSource& source,
        const Rect* clip, int drawMode, bool additive, bool alternateDiagonal);
    bool DrawGlyph(Graphics& graphics, Image& image, const TextureRegion& source,
        const Color& color, int drawMode, const SexyMatrix3& transform, bool center, const Rect* clip);
    void Finish();
};
#endif

class GpuImageDrawScope
{
	RenderInterface& mRender;
	Image* mPrevious;
public:
	GpuImageDrawScope(RenderInterface& render, Image* image) :
		mRender(render), mPrevious(render.mDrawSurface) { render.SelectDrawSurface(image); }
	~GpuImageDrawScope() noexcept(false) { mRender.SelectDrawSurface(mPrevious); }
	GpuImageDrawScope(const GpuImageDrawScope&) = delete;
	GpuImageDrawScope& operator=(const GpuImageDrawScope&) = delete;
};

class GpuImageSamplingScope
{
	uint32_t mPrevious;
public:
	explicit GpuImageSamplingScope(uint32_t flags);
	~GpuImageSamplingScope();
	GpuImageSamplingScope(const GpuImageSamplingScope&) = delete;
	GpuImageSamplingScope& operator=(const GpuImageSamplingScope&) = delete;
};

}
