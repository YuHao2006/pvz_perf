#pragma once
#include "generated/ReanimDrawing.h"
#include <bit>
#include <chrono>
#include <span>
#include <tuple>
#include <memory>
#include <vector>
#include "misc/SimulationTime.h"
#include "PagedPool.h"
#include "TodDebug.h"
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
struct AttachReanim;
class TodParticleCluster;
class ReanimatorDefinition;

using CustomAnimationBindings = std::vector<std::pair<const Reanimation*, ReanimatorDefinition*>>;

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

constexpr const double SECONDS_PER_UPDATE = 0.01f;

// Shared by immutable keys, sampled poses and blend snapshots. The cell
// and image slot are discrete. Only the seven floating-point channels blend.
class ReanimatorTransform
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
static_assert(sizeof(ReanimatorTransform) == 32);

// Text uses the original timeline frame even when numeric rows are shared.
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
    const ReanimatorTransform* frames = nullptr;
    const std::uint16_t* rows = nullptr; // Custom timelines can supply dense frames directly.

    const ReanimatorTransform* Frame(int frame) const noexcept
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
    union {
        Sexy::GpuTexture*           mTexture = nullptr;
        Sexy::GpuTexture**          mVariantTextures; // Only for variants on separate pages.
    };
    std::uint32_t                   mVariantCount = 0;
    std::uint32_t                   mImageRegionCount = 0;
    std::uint32_t                   mVariantActionCount = 0;
    bool                            mSplitAtlas = false;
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
namespace GeneratedDefinitions
{
    extern ReanimatorDefinition Reanimations[];
    extern unsigned int ActiveReanimatorCount;
}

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

class ReanimatorTrackInstance;
inline constexpr unsigned kPickupTrackCapacity = 6;
inline constexpr unsigned kPlantTrackCapacity = 29;
inline constexpr unsigned kZombieTrackCapacity = 49;
inline constexpr unsigned kReanimTrackCapacity = 64;

class ReanimationHolder;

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

// The live prefix is always in insertion order. A raw slot is never a checked animation ID.
inline constexpr unsigned MAX_EFFECTS_PER_ATTACHMENT = 16;
inline constexpr unsigned SMALL_ATTACHMENT_LIMIT = 4;

struct AttachEffect
{
    std::uint8_t top;
    std::uint8_t capacity;
    unsigned Count() const noexcept;

    std::uint32_t* Values() noexcept;
    const std::uint32_t* Values() const noexcept;
    explicit operator bool() const noexcept;
    AttachEffect* Get() noexcept;
    const AttachEffect* Get() const noexcept;

protected:
    AttachEffect() noexcept;
};

template<unsigned N>
struct AttachmentGroup final : AttachEffect
{
    std::array<std::uint32_t, N> handles;
    AttachmentGroup() noexcept;
};

using SmallAttachmentGroup = AttachmentGroup<SMALL_ATTACHMENT_LIMIT>;
using LargeAttachmentGroup = AttachmentGroup<MAX_EFFECTS_PER_ATTACHMENT>;
static_assert(sizeof(SmallAttachmentGroup) == 20 && sizeof(LargeAttachmentGroup) == 68);

template<unsigned Capacity>
struct AttachmentOwners
{
    std::array<AttachmentRef*, Capacity> owners;
};

using AttachmentStorage = PagedObjectPool<2048, Objects<LargeAttachmentGroup>::Column, AttachmentOwners>;

struct AttachmentPool : AttachmentStorage
{
    AttachmentRef*& Owner(unsigned slot);
};

using TrackAttachments = SmallAttachmentGroup;


class ReanimatorTrackInstance
{
public:
    float                           mShakeOverride;
    float                           mShakeX;
    float                           mShakeY;
    Color                           mTrackColor;
    bool                            mIgnoreClipRect;
    bool                            mTruncateDisappearingFrames;
    bool                            mIgnoreColorOverride;
    bool                            mIgnoreExtraAdditiveColor;

    TrackAttachments                mAttachments;
    long long                       mBlendEndTimeNs;
    long long                       mBlendDurationNs;
    ReanimatorTransform             mBlendTransform;

    ReanimatorTrackInstance();
    bool IsDefault(bool truncate) const noexcept;
};

struct ReanimFramePosition
{
    std::int64_t cycles; // Temporary wraps relative to the cached keyframe.
    int frame;
    std::int64_t ageNs;
};

// One processed step. Re-sample after changing the animation or its playback rate.
struct ReanimEventInterval
{
    const Reanimation& animation;
    std::int64_t currentNs;

    std::int64_t Count(std::int64_t numerator, std::int64_t denominator) const;
    bool Crossed(float fraction) const;
};

struct ReanimPlaybackPosition
{
    std::int64_t cycles; // Temporary wraps relative to the cached keyframe.
    std::int64_t phaseNs;
};

enum class ReanimationDrawPhase : std::uint8_t
{
    Boundary, Ground, ScreenForeground, PostFlight, ProjectileImpact,
    LawnApproach, PlantForeground, ZombieForeground
};

class Reanimation
{
public:
    // Playback and frame selection are read together by update and draw.
    std::int64_t                    mStartTimeNs;
    std::int64_t                    mFramePeriodNs;
    std::int64_t                    mFrameAgeNs; // Cached nanosecond remainder inside mCurrentFrame, not an update timestamp.
    std::int64_t                    mLastFrameNs;
    std::int64_t                    mCycleCrossings; // Only the last processed interval, never a lifetime count.
    int                             mCurrentFrame;
    float                           mAnimRate;
    ReanimLoopType                  mLoopType;
    std::uint16_t                   mFrameCount;
    std::uint16_t                   mFrameStart;
    unsigned char                   mPendingTiming : 2; // bit 0: prepared pose; bit 1: pending child interval
    unsigned char                   mHasCustomDefinition : 1 = false;
    unsigned char                   mKeepDisappearingFrames : 1 = false;
    bool                            mHasLastFrame;
    std::uint8_t                    mTrackLimit;
    ReanimationType                 mReanimationType;

    // Low 16 bits select textures. Two optional bytes select authored BLANK combinations.
    std::uint32_t                   mVariant;
    SexyTransform2D                 mOverlayMatrix;
    Color                           mColorOverride;
    FilterEffect                    mFilterEffect;
    bool                            mEnableExtraAdditiveDraw;
    bool                            mEnableExtraOverlayDraw;
    ReanimationDrawPhase            mBoardDrawPhase;
    std::uint8_t                    mBoardDrawRowOrScreenPass;
    int                             mDrawPosition;
    int                             mFrameBasePose;

    std::int64_t                    mPeriodNs;
    double                          mRootFrameScale;
    double                          mRootDisplacement; // Completed displacement, including mRootFrameScale.
    std::uint32_t                   mPlaybackGeneration;
    int                             mLoopCount;
    ReanimationHolder*              mReanimationHolder;
    Color                           mExtraAdditiveColor;
    Color                           mExtraOverlayColor;

    // Track indices are local to this owner. Each definition must fit its inline array.
    std::uint32_t TrackSlot(unsigned index) const noexcept;
    std::uint64_t StoredTrackMask() const noexcept;
    unsigned StoredTrackCount() const noexcept;

    const ReanimatorTrackInstance& ReadTrack(unsigned index) const;
    ReanimatorTrackInstance* FindTrack(unsigned index);
    const ReanimatorTrackInstance& DefaultTrack() const;
    ReanimatorTrackInstance& EditTrack(unsigned index);
    void SetTrackColor(unsigned index, const Color& color);
    void SetTrackClipOverride(unsigned index, bool ignore);
    bool RestoreTrackSlot(unsigned index, std::uint32_t slot);
    void FreeTracks();

    ReanimatorDefinition* Definition() const noexcept
    {
        if (mHasCustomDefinition) return CustomDefinition();
        const auto type = static_cast<unsigned>(mReanimationType);
        return type < GeneratedDefinitions::ActiveReanimatorCount ? &GeneratedDefinitions::Reanimations[type] : nullptr;
    }
    ReanimatorDefinition* CustomDefinition() const noexcept;

private:
    const std::uint32_t* TrackSlots() const noexcept;
    std::uint32_t* TrackSlots() noexcept;
    void RemoveTrack(unsigned index);

    template<unsigned> friend class IndexedReanimation;
    explicit Reanimation(std::uint8_t trackLimit);
    Reanimation(const Reanimation&) = delete;
    Reanimation& operator=(const Reanimation&) = delete;
    ~Reanimation() = default;

public:
    void                            SetBoardDrawOrder(int theLegacyOrder);
    void                            SetBoardDrawPlacement(BoardDrawPlacement thePlacement);
    int                             LegacyPlacementOrder() const;
    void                            ReanimationInitialize(float theX, float theY, ReanimatorDefinition* theDefinition, std::int64_t nowNs);
    /*inline*/ void                 ReanimationInitializeType(float theX, float theY, ReanimationType theReanimType, std::int64_t nowNs);
    bool                            PrepareTimeAt(std::int64_t nowNs);
    bool                            UpdateAt(std::int64_t nowNs, std::uint64_t deltaNs, bool propagateColor = false);
    bool                            UpdateWithColorSource(std::int64_t nowNs, std::uint64_t deltaNs, const Reanimation* source);
    bool                            AdvanceAt(std::int64_t nowNs, std::uint64_t& deltaNs);
    bool                            Advance(std::int64_t deltaNs);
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
    double                          SampleRootMotion(const ReanimatorRootMotion& track, float scale, std::int64_t offsetNs = 0) const;
    double                          RootMotionClamped(float scale, float minimumVelocityPixelsPerSecond, std::int64_t offsetNs = 0) const;
    ReanimEventInterval             EventsThisStep() const;
    std::int64_t                    TimedEventCount(std::int64_t numerator, std::int64_t denominator = 1000) const;
    void                            Draw(Graphics* g);
    void                            DrawRanges(Graphics* g, std::span<const ReanimRange> ranges);
    void                            DrawRanges(Graphics* g, std::span<const ReanimRange> ranges, const ReanimatorFrameTime& frame);
    void                            GetCurrentTransform(int theTrackIndex, ReanimatorTransform* theTransformCurrent, const ReanimatorFrameTime* theFrameTime = nullptr);
    void                            GetTransformAtTime(int theTrackIndex, ReanimatorTransform* theTransform, const ReanimatorFrameTime* theFrameTime);
    void                            GetFrameTime(ReanimatorFrameTime* theFrameTime);
    int                             FindTrackIndex(ReanimTrackId theTrackId);
    AttachReanim*                   AttachReanimToTrack(ReanimTrackId track, ReanimationID child, float x, float y);
    AttachReanim*                   AttachReanimToTrackIndex(int index, ReanimationID child, float x, float y);
    TodParticleCluster*                 AttachParticleToTrackIndex(int index, ParticleClusterID particle, float x, float y);
    bool                            AttachToAnotherReanimation(Reanimation* parent, int index, ReanimationID childID);
    bool                            AttachToAnotherReanimation(Reanimation* parent, ReanimTrackId track, ReanimationID childID);
    void                            GetAttachmentOverlayMatrix(int theTrackIndex, SexyTransform2D& theOverlayMatrix);
    void GetAttachmentOverlayMatrix(int track, SexyTransform2D& overlay, const ReanimatorFrameTime& frame,
        const ReanimatorTrackInstance& state);
    void GetTransformAtTime(int track, ReanimatorTransform* transform, const ReanimatorFrameTime* frame,
        const ReanimatorTrackInstance& state);
    /*inline*/ void                 SetFramesForLayer(ReanimAction range);
    void                            SetFramesForLayerIndex(int theTrackIndex);
    static void                     MatrixFromTransform(const ReanimatorTransform& theTransform, SexyMatrix3& theMatrix);
    void                            SetVariantOptionAt(int track, std::uint32_t option);
    const ReanimatorRootMotion* RootTrack() const
    {
        const auto* definition = Definition();
        return definition && definition->mRootMotion.end != 0 ? &definition->mRootMotion : nullptr;
    }
    bool HasRootMotion() const { return RootTrack() != nullptr; }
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
    void                            PropogateColorToAttachments(const Reanimation* source = nullptr);
    bool                            ShouldTriggerTimedEvent(float theEventTime);
    TodParticleCluster*                 AttachParticleToTrack(ReanimTrackId theTrackId, ParticleClusterID theParticleCluster, float thePosX, float thePosY);
    void                            GetTrackBasePoseMatrix(int theTrackIndex, SexyTransform2D& theBasePosMatrix);
    bool                            IsTrackShowing(ReanimTrackId theTrackId);
    void                            SetTruncateDisappearingFrames(ReanimTrackId theTrackId, bool theTruncateDisappearingFrames);
    void                            SetTruncateDisappearingFramesAll(bool theTruncateDisappearingFrames);  // 全轨道（原 nullptr 重载）
    /*inline*/ void                 PlayReanim(ReanimAction range, ReanimLoopType theLoopType, std::chrono::nanoseconds blendDuration, float theAnimRate);
    void                            ReanimationDelete();
    void                            GetFramesForTrackIndex(int theTrackIndex, int& theFrameStart, int& theFrameCount);
    ReanimTrackId                   GetTrackId(int theTrackIndex) const;  // 轨道索引 -> 枚举（诊断/专用判断）
    /*inline*/ bool                 IsAnimPlaying(ReanimAction range);
    void                            SetBasePoseFromAnim(ReanimAction range);
private:
    CustomAnimationBindings& CustomBindings() const noexcept;
    struct DrawContext;
    bool                            DrawSampledTrack(Graphics* g, int index, const DrawContext& context, const ReanimatorTrackInstance& state);
    void                            SetFrameRange(int start, int count);
    friend class ReanimationHolder;
    // Only natural completion of a non-holding one-shot returns true.
    [[nodiscard]] bool ConsumeTimeAt(std::int64_t nowNs);
    [[nodiscard]] bool PrepareLiveAt(std::int64_t nowNs);
    [[nodiscard]] bool AdvanceLiveAt(std::int64_t nowNs, std::uint64_t& deltaNs);
    unsigned                        LookIndex(unsigned block) const { return (mVariant >> (16 + 8 * block)) & 255u; }
};

// The base is an API view only. Each concrete pool row owns its index storage.
template <unsigned Limit>
class IndexedReanimation final : public Reanimation
{
    friend class Reanimation;
    std::array<std::uint32_t, Limit> mTrackSlots;
public:
    IndexedReanimation();
    IndexedReanimation(ReanimationHolder& owner, ReanimationType type, float x, float y,
        BoardDrawPlacement placement, std::int64_t nowNs);
    ~IndexedReanimation();
};

using PickupBodyReanimation = IndexedReanimation<kPickupTrackCapacity>;
using PlantBodyReanimation = IndexedReanimation<kPlantTrackCapacity>;
using ZombieBodyReanimation = IndexedReanimation<kZombieTrackCapacity>;
using GeneralReanimation = IndexedReanimation<kReanimTrackCapacity>;

struct AttachReanim
{
    // Direct owning group or track slot, for releases initiated by the child.
    unsigned mAttachment : 30 = NO_ATTACHMENT;
    unsigned mDontDrawIfParentHidden : 1 = false;
    unsigned mDontPropogateColor : 1 = false;
    SexyTransform2D mOffset;
    GeneralReanimation mAnimation;

    AttachReanim() = default;
    AttachReanim(ReanimationHolder& holder, ReanimationType type, float x, float y,
                 BoardDrawPlacement placement, std::int64_t nowNs);
};

class ReanimationHolder
{
public:
    static constexpr unsigned PageSize = 1024;
    using IndependentIndex = SlotIndexTable<1, 1>;
    using AnimationPage = DataArray<PageSize, Objects<AttachReanim>::Column, IndependentIndex::Column>;
    using AnimationPool = PagedPool<AnimationPage, SlotEncoding::PageInHighWord>;
    static constexpr unsigned Capacity = AnimationPool::SlotCount;
    // Independent animations use local slots 0..1023. Reserve the upper
    // quarter of each 12-bit slot range for owner bodies. Page zero retains
    // the original DAT64 numbering, including the fixed plant interval.
    static constexpr unsigned BodyCapacity = 256;
    static constexpr unsigned PlantBase = 3072;
    static constexpr unsigned ZombieBase = PlantBase + BodyCapacity;
    static constexpr unsigned PickupBase = ZombieBase + BodyCapacity;
    static constexpr unsigned PickupCapacity = 512;
    static constexpr unsigned BodyEnd = PickupBase + PickupCapacity;
    using ZombieBodyPage = ObjectPool<BodyCapacity, Objects<ZombieBodyReanimation>::Column>;
    using PickupBodyPage = ObjectPool<PickupCapacity, Objects<PickupBodyReanimation>::Column>;
    using ZombieBodies = PagedPool<ZombieBodyPage>;
    using PickupBodies = PagedPool<PickupBodyPage>;
    static constexpr unsigned SlotCount = Capacity + BodyCapacity + ZombieBodies::SlotCount + PickupBodies::SlotCount;
    static constexpr unsigned ZombieSlot(unsigned owner)
    {
        return ((owner / BodyCapacity) << 16) | (ZombieBase + owner % BodyCapacity);
    }
    static constexpr unsigned PickupSlot(unsigned owner)
    {
        return ((owner / PickupCapacity) << 16) | (PickupBase + owner % PickupCapacity);
    }
    static constexpr bool IsPickupBody(unsigned slot)
    {
        const auto local = slot & UINT16_MAX;
        return local >= PickupBase && local < BodyEnd && slot <= PickupSlot(PickupBodies::SlotCount - 1);
    }
    static constexpr bool IsBody(unsigned slot)
    {
        const auto local = slot & UINT16_MAX;
        return (slot >= PlantBase && slot < ZombieBase) ||
            (local >= ZombieBase && local < PickupBase && slot <= ZombieSlot(ZombieBodies::SlotCount - 1)) ||
            IsPickupBody(slot);
    }
    static constexpr unsigned BodyOwner(unsigned slot)
    {
        if (slot < ZombieBase) return slot - PlantBase;
        const auto local = slot & UINT16_MAX;
        return local >= PickupBase ? (slot >> 16) * PickupCapacity + local - PickupBase
                                   : (slot >> 16) * BodyCapacity + local - ZombieBase;
    }
    PickupBodies* mPickupBodies = nullptr;
    static_assert(PageSize <= PlantBase && PlantBase % BodyCapacity == 0 && BodyEnd <= DATA_ARRAY_MAX_SIZE);
    // Each plant owns a permanent same-slot object. REANIM_NONE denotes an empty body.
    struct PlantRenderData
    {
        float x = 0;
        float y = 0;
        float shadowY = 0;
        std::uint16_t seed = 0;
        bool onPot = false;
        bool ready = false;
    };
    static_assert(sizeof(PlantRenderData) == 16);
    struct PlantBodies
    {
        using Row = std::tuple<PlantBodyReanimation, PlantRenderData>;
        std::array<Row, BodyCapacity> rows;
        std::int64_t drawTimeNs = -1;
        PlantBodyReanimation& operator[](unsigned slot) { return std::get<0>(rows[slot]); }
        const PlantBodyReanimation& operator[](unsigned slot) const { return std::get<0>(rows[slot]); }
        PlantRenderData& Render(unsigned slot) { return std::get<1>(rows[slot]); }
    };
    static bool ReleasePlantBody(PlantBodyReanimation& body) noexcept;
    PlantBodies* mPlantBodies = nullptr;
    ZombieBodies* mZombieBodies = nullptr;
    Reanimation* CreateBody(unsigned id, float y, BoardDrawPlacement placement, ReanimationType type, std::int64_t nowNs);
    static constexpr bool TracksGenerations = false;
    static constexpr unsigned InvalidID = UINT32_MAX;
    using value_type = Reanimation;
    std::vector<std::uint32_t*> mLooseAttachmentOwners;
    AttachmentPool mAttachmentGroups;
    AnimationPool mAnimations;
    static unsigned TrackInstanceCount() noexcept;
    std::int64_t                    mVisualTimeNs = 0;
    std::int64_t                    mBattleTimeNs = 0;

private:
    friend class Reanimation;
    CustomAnimationBindings mCustomDefinitions;
    unsigned NextIndependent(unsigned& position, unsigned firstSlot) const;

public:
    ReanimationHolder();
    unsigned Size() const;
    unsigned AllocationEnd() const;
    static unsigned MaxSize();
    unsigned IndexOf(const Reanimation* item) const;
    bool IsAllocated(unsigned slot) const;
    using Scan = PoolDetail::PagedSlotScan;
    bool NextAllocated(Scan& scan) const noexcept;
    Reanimation& operator[](unsigned slot);
    ReanimationID IDOf(const Reanimation* animation) const;
    Reanimation* Find(unsigned id);
    bool Release(unsigned id);
    static unsigned SlotOf(unsigned id);
    unsigned PackedID(unsigned slot) const;
    unsigned RestoreAt(unsigned slot);
    void ReleaseAll();
    ReanimationID AllocateBlank();
    ~ReanimationHolder();

    void                            InitializeHolder();
    void                            DisposeHolder();
    AnimationPool::IndexRange IndependentSlots() const;

    template<class Visitor>
    void ForEachIndependent(Visitor&& visit)
    {
        unsigned position = 0;
        for (unsigned slot = NextIndependent(position, 0); slot != InvalidID;
             slot = NextIndependent(position, slot + 1))
            visit(slot, mAnimations[slot].mAnimation);
    }

    bool                            PrepareTimeAt(ReanimationID id, std::int64_t nowNs);
    void UpdateIndependent(std::int64_t nowNs, std::uint64_t deltaNs);
    bool IsIndependent(const Reanimation& animation) const;
    bool IsIndependent(ReanimationID id) const;
    bool InsertIndependent(ReanimationID id);
    ReanimationID                   AllocReanimation(float theX, float theY, BoardDrawPlacement thePlacement, ReanimationType theReanimationType, std::int64_t nowNs);

};

void                                ReanimationPreload(ReanimationType theReanimationType);

// 轨道索引 -> 枚举（定义侧；实例侧用 Reanimation::GetTrackId）。
std::uint32_t                       ReanimatorTrackIdAt(ReanimationType theReanimType, int theTrackIndex);

#
