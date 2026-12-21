#pragma once
#include "generated/ReanimDrawing.h"
#include <chrono>
#include <span>
#include <vector>
#include "misc/SimulationTime.h"
#include "DataArray.h"
#include "TodCommon.h"
#include "FilterEffect.h"
#include "misc/SexyMatrix.h"
#include <map>
#include <array>
#include <algorithm>
#include <cstdint>
#include "ReanimLookup.h"
#include "DefinitionImageRegion.h"
#include "graphics/TextureRegion.h"
#include "ReanimClock.h"
#include "ReanimSprite.h"
//using namespace std;
using namespace Sexy;

struct BoardDrawPlacement;
class Reanimation;
class AttachEffect;
class TodParticleCluster;
class ReanimatorTransform;
class ReanimatorDefinition;
namespace Sexy
{
    class _Font;
    class Image;
    class Graphics;
    class MemoryImage;
};

// ######################################################################################################################################################
// ############################################################### 以下为动画定义相关内容 ###############################################################
// ######################################################################################################################################################

constexpr const float DEFAULT_FIELD_PLACEHOLDER = -10000.0f;
constexpr const double SECONDS_PER_UPDATE = 0.01f;

// One immutable 32-byte key per (frame, track). Font bindings live only on
// tracks with text so that the common image path can read two compact rows.
class ReanimatorSourceTransform
{
public:
    float mTransX = 0;
    float mTransY = 0;
    float mSkewX = 0;
    float mSkewY = 0;
    float mScaleX = 1;
    float mScaleY = 1;
    std::int16_t mFrame = -1;
    std::uint16_t mImageSlot = 0; // Base of this key's appearance regions. Zero has no sprite.
    float mAlpha = 1;
};
static_assert(sizeof(ReanimatorSourceTransform) == 32);

struct ReanimatorFrameText
{
    _Font* mFont = nullptr;
    const char* mText = nullptr;
};

class ReanimatorTrack
{
public:
    ReanimTrackId mTrackId = ReanimTrackId::None;
    std::uint16_t mDrawTag = 0;
    std::uint16_t mFirstFrame = 0;
    std::uint16_t mFrameCount = 0;
    ReanimatorFrameText* mText = nullptr;
};

struct ReanimatorRootMotion {
    const float* x = nullptr;  // Indexed by absolute source frame.
    int start = 0;
    int end = 0;              // Exclusive. Empty interval denotes the shared zero curve.
};

// Repeated poses share the numeric row. Text and root motion use the source frame.
struct ReanimatorTrackArray
{
    ReanimatorTrack* tracks = nullptr;
    int count = 0;
    int frameCount = 0;
    const ReanimatorSourceTransform* frames = nullptr;
    const std::uint16_t* rows = nullptr; // Custom timelines can supply dense frames directly.

    const ReanimatorSourceTransform* Frame(int frame) const noexcept
    {
        TOD_ASSERT(frame >= 0 && frame < frameCount);
        const int row = rows ? rows[frame] : frame;
        return frames + row * count;
    }
};

// ====================================================================================================
// ★ 【动画器定义】
// ----------------------------------------------------------------------------------------------------
// 用于描述一种动画类型与该动画的数据文件的文件名及标志之间的对应关系。
// ====================================================================================================
class ReanimatorDefinition
{
public:
    ReanimatorTrackArray            mTracks;
    float                           mFPS = 12.0f;
    // Zero for ordinary definitions. External bindings parallel the region table's tail.
    std::uint32_t                   mExternalRegionBegin = 0;
    union {
        Sexy::GpuTexture*           mTexture = nullptr;
        Sexy::GpuTexture**          mVariantTextures; // Only for variants on separate pages.
    };
    std::uint32_t                   mVariantCount = 0;
    std::uint32_t                   mImageRegionCount = 0;
    std::uint32_t                   mVariantActionCount = 0;
    // Offset into the global external-only binding IDs, never an owned atlas.
    std::uint32_t                   mExternalBindingOffset : 31 = 0;
    std::uint32_t                   mSplitAtlas : 1 = 0;
    // One contiguous run per distinct image choice set. Its first region supplies attachment geometry.
    const ReanimRegion*             mImageRects = nullptr;
    std::uint32_t*                  mVariantTransitions = nullptr;
    std::uint32_t*                  mVariantActionStarts = nullptr;
    std::uint32_t*                  mVariantActionCounts = nullptr;
    std::uint32_t*                  mVariantOptions = nullptr;

    ReanimatorRootMotion            mRootMotion;

    Sexy::GpuTexture* AtlasForRow(std::uint32_t row) const noexcept {
        return mSplitAtlas ? mVariantTextures[row] : mTexture;
    }

    void UnbindAtlas() {
        if (mSplitAtlas)
            DefinitionUnbindAtlasRange(mVariantTextures, mVariantCount);
        else
            DefinitionUnbindAtlas(mTexture);
    }
};
extern unsigned int gReanimatorDefCount;
extern ReanimatorDefinition* gReanimatorDefArray;   //[0x6A9EE8]

// ====================================================================================================
// ★ 【动画参数】
// ----------------------------------------------------------------------------------------------------
// 用于描述一种动画类型与该动画的数据文件的文件名及标志之间的对应关系。
// ====================================================================================================
class ReanimationParams
{
public:
    ReanimationType                 mReanimationType;
    const char*                     mReanimFileName;
};

void                                ReanimatorEnsureDefinitionLoaded(ReanimationType theReanimType, bool theIsPreloading);
void                                ReanimatorLoadDefinitions(ReanimationParams* theReanimationParamArray, int theReanimationParamArraySize);
// 全量动画定义装载（数据+图像）【装载线程专用】（2026-10-09
// 锁核黑屏案拆分：原在主线程 Init 同步跑，1GHz 单核黑屏 7-9 秒）。幂等。
void                                ReanimatorLoadAllDefinitionData();
void                                ReanimatorFreeDefinitions();
// 全量预载：定义装载将源图交主线程预热队列上传。
void                                ReanimatorPreloadAll();
// 全量源图上传【仅主线程】，上传成功后释放 CPU 位图。
int                                 ReanimatorUploadAllTexturesToGPU();
// Main-thread loading only. Upload binary keyframes/UV once; keep CPU Both data.
// Startup definitions can be uploaded while the native window is still hidden.

extern ReanimationParams gLawnReanimationArray[(int)ReanimationType::NUM_REANIMS];  //0x6A1340

// ######################################################################################################################################################
// ############################################################## 以下正式开始动画相关声明 ##############################################################
// ######################################################################################################################################################

constexpr const int NO_BASE_POSE = -2;

class ReanimationHolder
{
public:
    static constexpr unsigned Capacity = 1024;
    DataArray<Reanimation, Capacity>          mReanimations;
    std::int64_t                    mVisualTimeNs = 0;
    std::int64_t                    mBattleTimeNs = 0;

private:
    class SlotIndex
    {
        std::array<std::uint16_t, Capacity> mSlots{};
        unsigned mCount = 0;

    public:
        auto begin() const { return mSlots.begin(); }
        auto end() const { return begin() + mCount; }
        unsigned size() const { return mCount; }
        unsigned operator[](unsigned pos) const { return mSlots[pos]; }
        void clear() { mCount = 0; }
        bool contains(unsigned slot) const { return std::binary_search(begin(), end(), slot); }

        void set(unsigned slot, bool present)
        {
            auto last = mSlots.begin() + mCount;
            auto pos = std::lower_bound(mSlots.begin(), last, slot);
            if (pos != last && *pos == slot)
            {
                if (!present)
                {
                    std::move(pos + 1, last, pos);
                    --mCount;
                }
            }
            else if (present)
            {
                TOD_ASSERT(mCount < Capacity && slot < Capacity);
                std::move_backward(pos, last, last + 1);
                *pos = static_cast<std::uint16_t>(slot);
                ++mCount;
            }
        }
    };
    SlotIndex mIndependentSlots;

public:
    ReanimationHolder() { ; }
    ~ReanimationHolder();

    void                            InitializeHolder();
    void                            DisposeHolder();
    void ClearIndexes()
    {
        mIndependentSlots.clear();
    }

    std::span<const std::uint16_t> IndependentSlots() const
    {
        return {mIndependentSlots.begin(), mIndependentSlots.size()};
    }

    template<class Visitor>
    void ForEachIndependent(Visitor&& visit)
    {
        mReanimations.ForEachIndexed(mIndependentSlots, visit);
    }

    bool IsIndependent(const Reanimation& animation) const;
    void TakeForOwner(const Reanimation& animation);
    void ReturnToScene(const Reanimation& animation);
    Reanimation*                    AllocReanimation(float theX, float theY, BoardDrawPlacement thePlacement, ReanimationType theReanimationType, std::int64_t nowNs);

};

// ====================================================================================================
// ★ 【动画器时间】
// ----------------------------------------------------------------------------------------------------
// 用于描述动画当前正在播放的时间位置。
// ====================================================================================================
class ReanimatorFrameTime
{
public:
    float                           mFraction;                      //+0x0：两帧之间已经过的比例
    int                             mAnimFrameBeforeInt;            //+0x4：前一个整数帧
    int                             mAnimFrameAfterInt;             //+0x8：后一个整数帧
};

class ReanimatorTransform
{
public:
    float                           mTransX = DEFAULT_FIELD_PLACEHOLDER;
    float                           mTransY = DEFAULT_FIELD_PLACEHOLDER;
    float                           mSkewX = DEFAULT_FIELD_PLACEHOLDER;
    float                           mSkewY = DEFAULT_FIELD_PLACEHOLDER;
    float                           mScaleX = DEFAULT_FIELD_PLACEHOLDER;
    float                           mScaleY = DEFAULT_FIELD_PLACEHOLDER;
    float                           mFrame = DEFAULT_FIELD_PLACEHOLDER;
    float                           mAlpha = DEFAULT_FIELD_PLACEHOLDER;
    std::uint32_t                   mImageSlot = 0;
    _Font*                          mFont = nullptr;
    const char*                     mText = nullptr;
};

// Blending samples only numeric channels. Resource bindings come from the current frame.
struct ReanimatorBlendTransform
{
    float                           mTransX = DEFAULT_FIELD_PLACEHOLDER;
    float                           mTransY = DEFAULT_FIELD_PLACEHOLDER;
    float                           mSkewX = DEFAULT_FIELD_PLACEHOLDER;
    float                           mSkewY = DEFAULT_FIELD_PLACEHOLDER;
    float                           mScaleX = DEFAULT_FIELD_PLACEHOLDER;
    float                           mScaleY = DEFAULT_FIELD_PLACEHOLDER;
    float                           mFrame = DEFAULT_FIELD_PLACEHOLDER;
    float                           mAlpha = DEFAULT_FIELD_PLACEHOLDER;
};
static_assert(sizeof(ReanimatorBlendTransform) == 32);

class ReanimatorTrackInstance
{
public:
    long long                       mBlendEndTimeNs;
    long long                       mBlendDurationNs;
    ReanimatorBlendTransform        mBlendTransform;
    float                           mShakeOverride;
    float                           mShakeX;
    float                           mShakeY;
    AttachmentID                    mAttachmentID;
    Color                           mTrackColor;
    bool                            mIgnoreClipRect;
    bool                            mTruncateDisappearingFrames;
    bool                            mIgnoreColorOverride;
    bool                            mIgnoreExtraAdditiveColor;

    ReanimatorTrackInstance();
};

struct ReanimFramePosition
{
    std::int64_t cycles; // Temporary wraps relative to the cached keyframe.
    int frame;
    std::int64_t ageNs;
};

struct ReanimPlaybackPosition
{
    std::int64_t cycles; // Temporary wraps relative to the cached keyframe.
    std::int64_t phaseNs;
};

// Shake and attachments participate in per-track updates.
static constexpr int kReanimActiveMaskCapacityBits = 128;
static constexpr int kReanimActiveMaskWords = kReanimActiveMaskCapacityBits / 64;

enum class ReanimationDrawPhase : std::uint8_t
{
    Boundary, Ground, ScreenForeground, PostFlight, ProjectileImpact,
    LawnApproach, PlantForeground, ZombieForeground
};

class Reanimation
{
public:
    ReanimationType                 mReanimationType;
    // Low 16 bits select textures. Two optional bytes select authored BLANK combinations.
    std::uint32_t                   mVariant;
    std::int64_t                    mStartTimeNs;
    std::int64_t                    mFramePeriodNs;
    double                          mRootFrameScale;
    std::int64_t                    mPeriodNs;
    std::int64_t                    mCycleCrossings; // Only the last processed interval, never a lifetime count.
    std::int64_t                    mLastFrameNs;
    double                          mRootDisplacement; // Completed displacement, including mRootFrameScale.
    std::int64_t                    mFrameAgeNs; // Cached nanosecond remainder inside mCurrentFrame, not an update timestamp.
    ReanimatorDefinition* Definition() const noexcept
    {
        if (mHasCustomDefinition) return CustomDefinition();
        const auto type = static_cast<unsigned>(mReanimationType);
        return gReanimatorDefArray && type < gReanimatorDefCount ? &gReanimatorDefArray[type] : nullptr;
    }
    ReanimatorDefinition* CustomDefinition() const noexcept;
    ReanimatorTrackInstance*        mTrackInstances;
    ReanimationHolder*              mReanimationHolder;
    int                             mCurrentFrame;
    float                           mAnimRate;
    std::uint32_t                   mPlaybackGeneration;
    ReanimLoopType                  mLoopType;
    std::uint16_t                   mFrameStart;
    std::uint16_t                   mFrameCount;
    int                             mFrameBasePose;
    int                             mLoopCount;
    SexyTransform2D                 mOverlayMatrix;
    Color                           mColorOverride;
    Color                           mExtraAdditiveColor;
    Color                           mExtraOverlayColor;
    int                             mDrawPosition;
    FilterEffect                    mFilterEffect;
    // Only attachments and shake need per-update work.
    uint64_t                        mActiveMask[kReanimActiveMaskWords];
    ReanimationDrawPhase            mBoardDrawPhase;
    std::uint8_t                    mBoardDrawRowOrScreenPass;
    bool                            mDead;
    bool                            mEnableExtraAdditiveDraw;
    bool                            mEnableExtraOverlayDraw;
    bool                            mHasLastFrame;
    unsigned char                   mPendingTiming : 2; // bit 0: prepared pose; bit 1: pending child interval
    unsigned char                   mHasCustomDefinition : 1 = false;
    // Earliest pending blend, track index + 1. Zero means idle. Rebuilt after loading.
    std::uint8_t                    mNextBlendTrack = 0;

private:
    bool HasActiveTrackEffects() const noexcept
    {
        static_assert(kReanimActiveMaskWords == 2);
        return (mActiveMask[0] | mActiveMask[1]) != 0;
    }
    void RefreshBlendDeadline(std::int64_t beforeNs, std::int64_t deltaNs = 0);

public:
    Reanimation();
    ~Reanimation();

    // Rebuild derived activity after loading or directly editing a track.
    void                            RebuildTrackActivityMasks();

    void                            SetBoardDrawOrder(int theLegacyOrder);
    void                            SetBoardDrawPlacement(BoardDrawPlacement thePlacement);
    int                             LegacyPlacementOrder() const;
    void                            ReanimationInitialize(float theX, float theY, ReanimatorDefinition* theDefinition, std::int64_t nowNs);
    /*inline*/ void                 ReanimationInitializeType(float theX, float theY, ReanimationType theReanimType, std::int64_t nowNs);
    void                            ReanimationDie();
    void                            PrepareTimeAt(std::int64_t nowNs);
    void                            UpdateAt(std::int64_t nowNs, std::uint64_t deltaNs);
    bool                            AdvanceAt(std::int64_t nowNs, std::uint64_t& deltaNs);
    bool                            UpdateTrackEffects(int track);
    void                            Advance(std::int64_t deltaNs);
    ReanimFramePosition             SampleFrameAt(std::int64_t nowNs, std::int64_t offsetNs = 0) const;
    ReanimPlaybackPosition          SamplePlayback(std::int64_t offsetNs = 0) const;
    ReanimPlaybackPosition          SamplePlaybackAt(std::int64_t nowNs, std::int64_t offsetNs = 0) const;
    void                            RebaseTime(std::int64_t nowNs);
    void                            ApplyRate(float rate);
    void                            ChangeLoopType(ReanimLoopType loop);
    void                            Seek(std::int64_t numerator, std::int64_t denominator = 1000);
    void                            SeekRatio(float phase);
    void                            SynchronizePhase(const Reanimation& source);
    double                          RootMotion(float scale = 1.0f, std::int64_t offsetNs = 0) const;
    double                          RootMotionClamped(float scale, float minimumVelocityPixelsPerSecond, std::int64_t offsetNs = 0) const;
    std::int64_t                    TimedEventCount(std::int64_t numerator, std::int64_t denominator = 1000) const;
    void                            Draw(Graphics* g);
    void                            DrawRanges(Graphics* g, std::span<const ReanimRange> ranges);
    void                            DrawRanges(Graphics* g, std::span<const ReanimRange> ranges, const ReanimatorFrameTime& frame);
    bool                            DrawTrack(Graphics* g, int theTrackIndex,
        const ReanimatorFrameTime* theFrameTime = nullptr);
    void                            GetCurrentTransform(int theTrackIndex, ReanimatorTransform* theTransformCurrent, const ReanimatorFrameTime* theFrameTime = nullptr);
    void                            GetTransformAtTime(int theTrackIndex, ReanimatorTransform* theTransform, const ReanimatorFrameTime* theFrameTime);
    void                            GetFrameTime(ReanimatorFrameTime* theFrameTime);
    int                             FindTrackIndex(ReanimTrackId theTrackId);
    AttachEffect*                   AttachReanimToTrack(ReanimTrackId track, Reanimation* child, float x, float y, unsigned capacity = 2);
    AttachEffect*                   AttachReanimToTrackIndex(int index, Reanimation* child, float x, float y, unsigned capacity);
    AttachEffect*                   AttachParticleToTrackIndex(int index, TodParticleCluster* particle, float x, float y, unsigned capacity);
    void                            AttachToAnotherReanimation(Reanimation* parent, int index, unsigned capacity = 2);
    void                            AttachToAnotherReanimation(Reanimation* theAttachReanim, ReanimTrackId theTrackId, unsigned capacity = 2);
    void                            GetAttachmentOverlayMatrix(int theTrackIndex, SexyTransform2D& theOverlayMatrix);
    /*inline*/ void                 SetFramesForLayer(ReanimAction range);
    void                            SetFramesForLayerIndex(int theTrackIndex);
    static void                     MatrixFromTransform(const ReanimatorTransform& theTransform, SexyMatrix3& theMatrix);
    void                            SetVariantOptionAt(int track, std::uint32_t option);
    bool HasRootMotion() const
    {
        const auto* definition = Definition();
        return definition && definition->mRootMotion.end != 0;
    }
    void                            SetRootMotionRange();
    bool                            IsActionShowing(ReanimAction id);
    bool                            TrackExists(ReanimTrackId theTrackId);
    void                            StartBlend(std::chrono::nanoseconds blendDuration);
    /*inline*/ void                 SetShakeOverride(ReanimTrackId theTrackId, float theShakeAmount);
    static std::uint32_t            AppearanceStateCount(ReanimationType type, const ReanimatorDefinition& definition);
    std::uint32_t                   AppearanceStateCount() const;
    std::uint32_t                   AppearanceRow(int track) const;
    void                            SelectVariant(std::uint32_t theVariant);
    void                            SetVariantOption(ReanimTrackId theTrackId, std::uint32_t theOption);
    std::uint32_t                   VariantOption(ReanimTrackId theTrackId);
    void                            ApplyLook(ReanimLook look);
    bool                            ValidAppearance() const;
    std::uint32_t                   ImageVariant() const { return mVariant & 0xffffu; }
    ReanimCanvas                    TrackCanvas(unsigned imageSlot) const;
    void                            GetTrackMatrix(int theTrackIndex, SexyTransform2D& theMatrix);
    void                            PropogateColorToAttachments();
    bool                            ShouldTriggerTimedEvent(float theEventTime);
    AttachEffect*                   AttachParticleToTrack(ReanimTrackId theTrackId, TodParticleCluster* theParticleCluster, float thePosX, float thePosY);
    void                            GetTrackBasePoseMatrix(int theTrackIndex, SexyTransform2D& theBasePosMatrix);
    bool                            IsTrackShowing(ReanimTrackId theTrackId);
    void                            SetTruncateDisappearingFrames(ReanimTrackId theTrackId, bool theTruncateDisappearingFrames);
    void                            SetTruncateDisappearingFramesAll(bool theTruncateDisappearingFrames);  // 全轨道（原 nullptr 重载）
    /*inline*/ void                 PlayReanim(ReanimAction range, ReanimLoopType theLoopType, std::chrono::nanoseconds blendDuration, float theAnimRate);
    void                            ReanimationDelete();
    ReanimatorTrackInstance*        GetTrackInstanceByName(ReanimTrackId theTrackId);
    void                            GetFramesForTrackIndex(int theTrackIndex, int& theFrameStart, int& theFrameCount);
    ReanimTrackId                   GetTrackId(int theTrackIndex) const;  // 轨道索引 -> 枚举（诊断/专用判断）
    /*inline*/ bool                 IsAnimPlaying(ReanimAction range);
    void                            SetBasePoseFromAnim(ReanimAction range);
    Reanimation*                    FindSubReanim(ReanimationType theReanimType);
private:
    struct DrawContext;
    bool                            DrawSampledTrack(Graphics* g, int index, const DrawContext& context);
    void                            SetFrameRange(int start, int count);
    void                            ConsumeTimeAt(std::int64_t nowNs);
    unsigned                        LookIndex(unsigned block) const { return (mVariant >> (16 + 8 * block)) & 255u; }
};

void                                ReanimationPreload(ReanimationType theReanimationType);

// 轨道索引 -> 枚举（定义侧；实例侧用 Reanimation::GetTrackId）。
std::uint32_t                       ReanimatorTrackIdAt(ReanimationType theReanimType, int theTrackIndex);

#
