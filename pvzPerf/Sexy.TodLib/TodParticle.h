#pragma once
#include "misc/SimulationTime.h"
#include "ParticleClock.h"

#include "generated/ParticleLayout.h"
#include <cstddef>
#include <array>
#include <atomic>
#include <memory>
#include <span>
#include <vector>
#include "GameConstants.h"
#include "OrderedSlotIndex.h"
#include "ObjectPool.h"
#include <tuple>
#include "TodCommon.h"
#include "DefinitionImageRegion.h"
#include "graphics/TextureRegion.h"
#include "misc/SexyVector.h"
struct BoardDrawPlacement;
namespace Sexy
{
	class Graphics;
	class Image;
};
//using namespace std;
using namespace Sexy;

inline constexpr unsigned PARTICLE_CLUSTER_CAPACITY = 1024;
inline constexpr unsigned PARTICLE_EMITTER_CAPACITY = 2048;
inline constexpr unsigned PARTICLE_POOL_CAPACITY = 4096;
inline constexpr unsigned MAX_PARTICLES_PER_EMITTER = 128;
inline constexpr int MAX_EMITTERS_PER_CLUSTER = 64;

inline constexpr int MAX_PARTICLE_SPAWNS_PER_UPDATE = 900;
#define MAX_PARTICLE_FIELDS 4

// ######################################################################################################################################################
// ############################################################# 以下为粒子系统定义相关内容 #############################################################
// ######################################################################################################################################################

enum ParticleFlags
{
    PARTICLE_RANDOM_LAUNCH_SPIN,        // 随机发射旋转，指定粒子在发射时使用 [0, 2π] 内随机的初始旋转角度
    PARTICLE_ALIGN_LAUNCH_SPIN,         // 对齐发射角度，指定粒子在发射时的初始旋转角度与发射方向一致（优先级低于随机发射旋转）
    PARTICLE_ALIGN_TO_PIXELS,           // 对齐至像素，指定粒子渲染时的坐标四舍五入地对齐至整数像素值
    PARTICLE_CLUSTER_LOOPS,              // 系统循环，指定发射器在生命周期结束后立即回到周期起始的时刻
    PARTICLE_PARTICLE_LOOPS,            // 粒子循环，指定粒子在生命周期结束后立即回到周期起始的时刻
    PARTICLE_PARTICLES_DONT_FOLLOW,     // 粒子不跟随，指定当粒子发射器的位置移动时，已发射的粒子不随之移动
    PARTICLE_RANDOM_START_TIME,         // 随机初始时刻，指定粒子初始时的存在时间为 0 至最大持续时间之间的随机值
    PARTICLE_DIE_IF_OVERLOADED,         // 过载限制，指定在粒子数量过多时，该发射器所属的粒子系统无法被创建
    PARTICLE_ADDITIVE,                  // 叠加模式，指定粒子渲染时固定使用叠加（Additive）模式
    PARTICLE_FULLSCREEN,                // 全屏模式，指定粒子在渲染时改为填充一个屏幕大小的矩形
    PARTICLE_SOFTWARE_ONLY,             // 仅软件渲染，指定粒子仅在未开启 3D 加速时可被渲染
    PARTICLE_HARDWARE_ONLY              // 仅硬件渲染，指定粒子仅在已开启 3D 加速时可被渲染
};

enum ParticleFieldType
{
    FIELD_INVALID,
    FIELD_FRICTION,                     // 摩擦力场：该场内粒子的速度按一定比例不断衰减
    FIELD_ACCELERATION,                 // 加速度场：该场内粒子以一定加速度做加速运动
    FIELD_ATTRACTOR,                    // 弹性力场：该场内粒子加速度的大小和方向均受到粒子与发射器之间距离大小的影响
    FIELD_MAX_VELOCITY,                 // 限速场：该场内粒子速度的大小不能超过一定的上限值
    FIELD_VELOCITY,                     // 匀速场：该场内粒子速度的大小总是为一给定值
    FIELD_POSITION,                     // 定位场：该场内粒子的位置总是为一给定值
    FIELD_SYSTEM_POSITION,              // 系统定位场：仅发射器可用，该场内发射器的位置总是为一给定值
    FIELD_GROUND_CONSTRAINT,            // 地面限制：粒子的纵向位置不能低于地面，且接触地面时会触发弹起效果
    FIELD_SHAKE,                        // 震动：粒子的坐标会有随机 -1.0 到 +1.0 的偏移，每帧独立计算
    FIELD_CIRCLE,                       // 引力场：该场内粒子围绕发射器中心做圆周运动（考虑误差，实为螺线运动）
    FIELD_AWAY,                         // 斥力场：该场内粒子沿径向不断远离发射器中心
    PARTICLE_FIELD_COUNT
};  // 粒子场见 UpdateParticleField；系统定位场由 SampleSystemPosition 按当前相位求值。

// ################################################################################
// ▲ 以下粒子系统定义相关的各类型的实例与 XML 中的格式的对应关系示例简图
// ++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++
// <Emitter>                                                         —
//                       ↓←Node→↓                                ↑
//     <SpawnRate>[.5 2] [2.5 4.5],40 [5 10]</SpawnRate>    TodEmitterDefinition
//     ↑←      FloatParameterTrack::mNodes        →↑             ↓
// </Emitter>                                                        —
// ################################################################################
// 【!】XML 中没有给出的定义项，将会在读取结束后被赋予该项的默认值

// ====================================================================================================
// ★ 【浮点参数轨道节点】
// ----------------------------------------------------------------------------------------------------
// 每个节点描述属性数值随时间变化的一个阶段。
// ====================================================================================================
// Node times are evaluated from exact source fractions at compile time.
// Runtime keeps the same double values without repeating invariant division.
class FloatParameterTrackNode
{
public:
    double                      mTime;
    float                       mLow;
    float                       mHigh;
    std::int32_t                mCurveType;
    std::int32_t                mDistribution;
};
static_assert(sizeof(FloatParameterTrackNode) == 24);

// ====================================================================================================
// ★ 【浮点参数轨道】
// ----------------------------------------------------------------------------------------------------
// 每条轨道描述发射器的一种属性的数值随时间的变化规律和取值范围。
// ====================================================================================================
class FloatParameterTrack
{
public:
    const FloatParameterTrackNode* mNodes;
    int                         mCountNodes;
};

// ====================================================================================================
// ★ 【粒子场】
// ----------------------------------------------------------------------------------------------------
// 发射器中粒子运动的物理环境。多个粒子场可以叠加存在，最多叠加 4 个。
// ====================================================================================================
class ParticleField
{
public:
    ParticleFieldType           mFieldType;                     // 场的类型，决定了场对粒子运动的影响方式
    FloatParameterTrack         mX;                             // 场在水平方向（横向）上对粒子的影响
    FloatParameterTrack         mY;                             // 场在竖直方向（纵向）上对粒子的影响
};

struct EmitterFieldArray
{
public:
	ParticleField* Fields;
	int count;
};

// ====================================================================================================
// ★ 【发射器定义】
// ----------------------------------------------------------------------------------------------------
// 粒子发射器的定义数据描述了其各种行为的参数的变化规律和范围。
// ====================================================================================================
class TodEmitterDefinition
{
public:
    // Index into every appearance row; all variants share this emitter behavior.
    std::uint32_t               mImageRectOffset = 0;
    int                         mImageRectCount = 0;
    int                         mImageFrames;
    int                         mAnimated;
    int                         mParticleFlags;
    EmitterType                 mEmitterType;
    FloatParameterTrack         mSystemDuration;
    FloatParameterTrack         mCrossFadeDuration;
    FloatParameterTrack         mSpawnRate;
    FloatParameterTrack         mSpawnMinActive;
    FloatParameterTrack         mSpawnMaxActive;
    FloatParameterTrack         mSpawnMaxLaunched;
    FloatParameterTrack         mEmitterRadius;
    FloatParameterTrack         mEmitterOffsetX;
    FloatParameterTrack         mEmitterOffsetY;
    FloatParameterTrack         mEmitterBoxX;
    FloatParameterTrack         mEmitterBoxY;
    FloatParameterTrack         mEmitterSkewX;
    FloatParameterTrack         mEmitterSkewY;
    FloatParameterTrack         mEmitterPath;
    FloatParameterTrack         mParticleDuration;
    FloatParameterTrack         mLaunchSpeed;
    FloatParameterTrack         mLaunchAngle;
    // 渲染轨道（2026-10-26 恢复）：GPU resident 时期曾被移出 CPU 结构、装载端
    // discardTrack 直接丢弃；粒子绘制回收 CPU 后按 v2.0 布局原样恢复（编译
    // 文件始终携带全部轨道，装载端同步恢复读取）。
    FloatParameterTrack         mSystemRed;
    FloatParameterTrack         mSystemGreen;
    FloatParameterTrack         mSystemBlue;
    FloatParameterTrack         mSystemAlpha;
    FloatParameterTrack         mSystemBrightness;
    EmitterFieldArray           mParticleFields;
    EmitterFieldArray           mSystemFields;
    FloatParameterTrack         mParticleRed;
    FloatParameterTrack         mParticleGreen;
    FloatParameterTrack         mParticleBlue;
    FloatParameterTrack         mParticleAlpha;
    FloatParameterTrack         mParticleBrightness;
    FloatParameterTrack         mParticleSpinAngle;
    FloatParameterTrack         mParticleSpinSpeed;
    FloatParameterTrack         mParticleScale;
    FloatParameterTrack         mParticleStretch;
    FloatParameterTrack         mCollisionReflect;
    FloatParameterTrack         mCollisionSpin;
    FloatParameterTrack         mClipTop;
    FloatParameterTrack         mClipBottom;
    FloatParameterTrack         mClipLeft;
    FloatParameterTrack         mClipRight;
    FloatParameterTrack         mAnimationRate;
    // IDT3 stores the first matching definition index in declaration order.
    int                         mOnDurationEmitterIndex = -1;
    // def 级渲染轨道预扫描位掩码（bit=通道有已设轨）：全零 def 的
    // GetRenderParams 跳过 20 次求值直给默认色（v2.0 P5-④ 同款快路）。
    unsigned                    mRenderTrackMask = 0;
};

// ====================================================================================================
// ★ 【粒子系统定义】
// ----------------------------------------------------------------------------------------------------
// 粒子系统的定义数据，是粒子系统中各个粒子发射器的定义数据的集合。
// ====================================================================================================
namespace ParticleLayout
{
    // Catalog IDs occupy the low half. Unregistered definitions use local
    // ordinals with the high bit set and cannot cross the save boundary.
    inline constexpr std::uint16_t Custom = 0x8000;
    static_assert(totals.emitter <= Custom);
    inline constinit TodEmitterDefinition emitters[totals.emitter]{};

    constexpr bool Contains(unsigned effect, unsigned index)
    {
        return effect < count && index >= offsets[effect].emitter && index < offsets[effect + 1].emitter;
    }
}

// Pre-transformed local top-left, relative to the particle's point of rotation.
struct ParticleRegion : Sexy::TextureRegion
{
    float mLocalX = 0, mLocalY = 0;
    std::uint16_t mLeft = 0, mTop = 0;
};

class TodParticleDefinition
{
public:
    Sexy::GpuTexture**          mTextures = nullptr;
    std::uint16_t               mVariantCount = 0;
    std::uint16_t               mEmitterDefCount = 0;
    std::uint32_t               mImageRectCount = 0;
    const ParticleRegion*       mImageRects = nullptr;
    TodEmitterDefinition*       mEmitterDefs = nullptr;
};

// Reuse a particle's first authored sprite for direct UI draws.
void DrawParticleSprite(Graphics* g, ParticleEffect effect, float x, float y);

namespace GeneratedDefinitions
{
    extern TodParticleDefinition Particles[];
    extern int ActiveParticleCount;
}
extern std::atomic<bool> gParticleAllDefinitionDataLoaded;

// ====================================================================================================
// ★ 【粒子参数】
// ----------------------------------------------------------------------------------------------------
// 用于描述一种粒子系统类型与该粒子系统的数据文件的文件名之间的对应关系。
// ====================================================================================================
class ParticleParams
{
public:
    ParticleEffect              mParticleEffect;
    const char*                 mParticleFileName;
};

void                            TodParticleLoadDefinitions(ParticleParams* theParticleParamArray, int theParticleParamArraySize);
void                            TodParticleFreeDefinitions();

extern ParticleParams gLawnParticleArray[(int)ParticleEffect::NUM_PARTICLES];  // 0x6A0FF0

// ######################################################################################################################################################
// ############################################################ 以下正式开始粒子系统相关声明 ############################################################
// ######################################################################################################################################################

enum ParticleClusterTracks
{
	TRACK_SPAWN_RATE,
	TRACK_SPAWN_MIN_ACTIVE,
	TRACK_SPAWN_MAX_ACTIVE,
	TRACK_SPAWN_MAX_LAUNCHED,
	TRACK_EMITTER_PATH,
	TRACK_SYSTEM_RED,
	TRACK_SYSTEM_GREEN,
	TRACK_SYSTEM_BLUE,
	TRACK_SYSTEM_ALPHA,
	TRACK_SYSTEM_BRIGHTNESS,
	NUM_SYSTEM_TRACKS
};

enum ParticleTracks
{
	TRACK_PARTICLE_RED,
	TRACK_PARTICLE_GREEN,
	TRACK_PARTICLE_BLUE,
	TRACK_PARTICLE_ALPHA,
	TRACK_PARTICLE_BRIGHTNESS,
	TRACK_PARTICLE_SPIN_SPEED,
	TRACK_PARTICLE_SPIN_ANGLE,
	TRACK_PARTICLE_SCALE,
	TRACK_PARTICLE_STRETCH,
	TRACK_PARTICLE_COLLISION_REFLECT,
	TRACK_PARTICLE_COLLISION_SPIN,
	TRACK_PARTICLE_CLIP_TOP,
	TRACK_PARTICLE_CLIP_BOTTOM,
	TRACK_PARTICLE_CLIP_LEFT,
	TRACK_PARTICLE_CLIP_RIGHT,
	TRACK_PARTICLE_ANIMATION_RATE,
	NUM_PARTICLE_TRACKS
};

class TodParticleCluster;
class TodParticleEmitter;
class TodParticle;

class TodQuadGroup;

// CPU 绘制路径的求值结果（v2.0 同款）：颜色/缩放/拉伸/旋转/位置一次性算好，
// *IsSet 标记交叉混合时哪些通道参与插值。
class ParticleRenderParams
{
public:
	bool							mRedIsSet;
	bool							mGreenIsSet;
	bool							mBlueIsSet;
	bool							mAlphaIsSet;
	bool							mParticleScaleIsSet;
	bool							mParticleStretchIsSet;
	bool							mSpinPositionIsSet;
	bool							mPositionIsSet;
	float							mRed;
	float							mGreen;
	float							mBlue;
	float							mAlpha;
	float							mParticleScale;
	float							mParticleStretch;
	float							mSpinPosition;
	float							mPosX;
	float							mPosY;
};

template<unsigned Capacity>
struct ClusterIndexes
{
    OrderedSlotIndex<Capacity> mLiveSlots;
    std::array<std::vector<std::uint16_t>, MAX_GRID_SIZE_Y + 2> mBoardDrawSlots;
    // Only custom effects borrow definitions outside the catalog.
    std::vector<std::pair<std::uint16_t, TodParticleDefinition*>> mCustomDefinitions;
};

using ParticleClusterPool = ObjectPool<PARTICLE_CLUSTER_CAPACITY, Objects<TodParticleCluster>::Column, ClusterIndexes>;
inline constexpr std::uint16_t NO_PARTICLE_SLOT = UINT16_MAX;

// Stable random samples for one slot. Only the active fields consume random numbers.
template<size_t Tracks>
struct InterpolationCache
{
    float mTracks[Tracks];
    float mFields[MAX_PARTICLE_FIELDS][2];
};

using ParticleInterpolation = InterpolationCache<NUM_PARTICLE_TRACKS>;
using EmitterInterpolation = InterpolationCache<NUM_SYSTEM_TRACKS>;

// Runtime columns use the payload slot. Restore builds them from clocks and seeds.
template<unsigned Capacity, class Samples>
struct ParticleSampleColumns
{
    std::array<double, Capacity> mLifeFractions;
    std::array<Samples, Capacity> mInterpolation;
};

template<unsigned Capacity>
using ParticleSamples = ParticleSampleColumns<Capacity, ParticleInterpolation>;
template<unsigned Capacity>
using EmitterSamples = ParticleSampleColumns<Capacity, EmitterInterpolation>;

using ParticleEmitterPool = ObjectPool<PARTICLE_EMITTER_CAPACITY, Objects<TodParticleEmitter>::Column, EmitterSamples>;

class TodParticle
{
public:
    ParticleInterpolation& Interpolation() const;
	TodParticleEmitter* mParticleEmitter = nullptr;
	std::int64_t mParticleDurationNs = 0;
	std::int64_t mBirthTimeNs = 0; // Loop-local lifetime origin; random initial age may precede creation.
	SexyVector2 mVelocity{0, 0};
	SexyVector2 mPosition{0, 0};
	float mSpinPosition = 0;
	float mSpinVelocity = 0;
	int mImageFrame = 0;
	unsigned int mRandomSeed = 0;

	std::int64_t mAnimationBirthTimeNs = 0; // Independent image-animation origin; lifetime loops do not reset it.
	std::int64_t mAnimationSampleIntegral = 0; // Initial phase for constant rate; sampled integral otherwise.
	std::int64_t mCrossFadeDurationNs = 0;
};

// All four references are local to one holder. Roster order and the inverse
// fade link are rebuilt from the saved emitter rosters and fade sources.
struct ParticleLinks
{
    std::uint16_t previous = NO_PARTICLE_SLOT;
    std::uint16_t next = NO_PARTICLE_SLOT;
    std::uint16_t fadeSource = NO_PARTICLE_SLOT;
    std::uint16_t fadeTarget = NO_PARTICLE_SLOT;
};

using ParticleSlot = std::tuple<TodParticle, ParticleLinks>;
using ParticlePool = ObjectPool<PARTICLE_POOL_CAPACITY, Objects<ParticleSlot>::Column, ParticleSamples>;
static_assert(sizeof(ParticleSlot) == 88);

class TodParticleData;

// Borrowed pools: data owns allocation and must outlive its holders and objects.
class TodParticleHolder
{
public:
    ParticleClusterPool& mClusters;
	ParticleEmitterPool&	mEmitters;
	ParticlePool&			mParticles;

	TodParticleData* const			mData;

	explicit TodParticleHolder(TodParticleData* theData);
	TodParticleHolder(const TodParticleHolder&) = delete;
	TodParticleHolder& operator=(const TodParticleHolder&) = delete;

    ParticleClusterID				AllocParticleClusterFromDef(float theX, float theY, BoardDrawPlacement thePlacement, TodParticleDefinition* theDefinition, ParticleEffect theParticleEffect, std::int64_t nowNs, std::uint32_t theVariant = 0,
        ParticleOwner owner = ParticleOwner::Scene);
    ParticleClusterID				AllocParticleCluster(float theX, float theY, BoardDrawPlacement thePlacement, ParticleEffect theParticleEffect, std::int64_t nowNs, std::uint32_t theVariant = 0,
        ParticleOwner owner = ParticleOwner::Scene);
    TodParticleCluster* FindCluster(unsigned id) const;
    TodParticle* FindParticle(unsigned id) const;
    template<class Visitor>
    void ForEachCluster(Visitor&& visit) const;
    void FreeParticleCluster(ParticleClusterID id);
    void ClearParticleClusters();
    unsigned AttachedClusterCount() const;
    void UpdateOwned(ParticleClusterID& id, std::int64_t nowNs, std::uint64_t deltaNs);
    void ReleaseOwned(ParticleClusterID& id);
    /*inline*/ bool					IsOverLoaded();
    std::span<const std::uint16_t>   BoardDrawSlots() const;
    std::span<const std::uint16_t>   NutCrumbDrawSlots(unsigned theRow) const;
    void                            RefreshBoardDrawSlot(TodParticleCluster& theSystem);
    void                            RebuildBoardDrawSlots();

private:
    void ReleaseClusterResources(TodParticleCluster& cluster);
};


bool TodParticleConstantAnimationRate(const FloatParameterTrack& track);

// Lifetime clamps at the endpoint; looping updates rebase the birth timestamp.
std::int64_t ParticleLifeAgeAt(std::int64_t nowNs, std::int64_t birthNs, std::int64_t durationNs);
// Refresh derived ratios after changing clock, birth or lifetime (including save restore).
void RefreshParticleLifeFraction(TodParticle& particle, std::int64_t nowNs);
void RefreshParticleLifeFraction(TodParticleEmitter& emitter, std::int64_t nowNs);
// Shared by drawing and explicit legacy save projection. Units are 10^-12 cycles.
std::int64_t TodParticleAnimationPhase(const TodParticle& particle, const FloatParameterTrack& track, std::int64_t nowNs);

enum class ParticleDrawPhase : std::uint8_t
{
    Boundary, Ground, LawnApproach,
    NutCrumbs, PostFlight,
    ScreenForeground, ProjectileImpact, BossSpitBurst,
    PlantForeground, ZombieForeground
};

class TodParticleCluster
{
public:
	ParticleEffect					mEffectType = ParticleEffect::PARTICLE_NONE;
    std::uint32_t                   mVariant = 0;
    TodParticleHolder*				mParticleHolder = nullptr;
    std::uint8_t                    mBoardDrawGroup : 4 = 0; // Zero while unregistered.
    std::uint8_t                    mBoardDrawRowOrScreenPass : 4 = 0;
    static_assert(kScreenDrawPassCount <= 16 && kBoardBoundaryPassCount <= 16 && GroundDrawPosition::kPassCount <= 16);
    bool                            mIsAttachment = false;
    ParticleDrawPhase               mBoardDrawPhase : 5 = ParticleDrawPhase::Boundary;
    bool                            mDrawAsCutsceneParticle : 1 = false;
    bool                            mHasCustomDefinition : 1 = false;
    bool                            mUpdatedByOwner : 1 = false;
    bool                            mDontUpdate = false;
    std::uint8_t mEmitterCount = 0;
    bool mDontDrawIfParentHidden : 1 = false;
    bool mDontPropogateColor : 1 = false;
    std::uint16_t mFirstEmitter = NO_PARTICLE_SLOT;
    static_assert(PARTICLE_EMITTER_CAPACITY <= 65536 && MAX_GRID_SIZE_Y + 2 <= 15);
    std::uint16_t                   mSlot = 0; // Cluster slot and draw tie-breaker.
    AttachParticleID mNext = AttachParticleID::None;
    int                             mDrawPosition = 0;
    std::uint32_t                   mRandomState = 0;
    SexyVector2 mOffset{0, 0};
    // Points to the owner's head or the preceding cluster's next link while attached.
    AttachParticleID* mIncoming = nullptr;

private:
    friend class TodParticleHolder;
    void StopEmitters();

public:
    TodParticleCluster* Next() const;
    void Unlink();
    ParticleClusterID ID() const;
    void                            SetBoardDrawOrder(int theLegacyOrder);
    void                            SetBoardDrawPlacement(BoardDrawPlacement thePlacement);
    int                             LegacyPlacementOrder() const;
    void                            ReturnToScene();

    TodParticleDefinition* Definition() const noexcept
    {
        if (mHasCustomDefinition) return CustomDefinition();
        return static_cast<unsigned>(mEffectType) < static_cast<unsigned>(GeneratedDefinitions::ActiveParticleCount)
            ? &GeneratedDefinitions::Particles[mEffectType] : nullptr;
    }
    TodParticleDefinition* CustomDefinition() const noexcept;
    std::uint16_t EmitterIndex(unsigned local) const noexcept
    {
        const auto base = mHasCustomDefinition ? ParticleLayout::Custom : ParticleLayout::offsets[mEffectType].emitter;
        return static_cast<std::uint16_t>(base + local);
    }
    struct EmitterIterator
    {
        ParticleEmitterPool& pool;
        std::uint16_t slot;
        TodParticleEmitter& operator*() const;
        void operator++();
        bool operator!=(const EmitterIterator& other) const;
    };
    struct EmitterRange
    {
        ParticleEmitterPool& pool;
        std::uint16_t head;
        EmitterIterator begin() const;
        EmitterIterator end() const;
    };
    EmitterRange Emitters() const;
    TodParticleEmitter* FindEmitter(int localSlot) const;
    int                             EmitterRosterCount() const { return mEmitterCount; }
    TodParticleEmitter*				EmitterRosterEmitterAt(int theIndex) const;
    unsigned             PrependEmitter();

    bool                            TodParticleInitializeFromDef(float theX, float theY, BoardDrawPlacement thePlacement, TodParticleDefinition* theDefinition, ParticleEffect theEffectType, std::int64_t nowNs, std::uint32_t theVariant = 0);
    [[nodiscard]] bool Update(std::uint64_t theDeltaNs, std::int64_t nowNs, std::int64_t previousNowNs);
    void                            RebaseClock(std::int64_t previousNowNs, std::int64_t nowNs);
    void							Draw(Graphics* g, std::int64_t nowNs);
    void							SystemMove(float theX, float theY);
    void                            OverrideColor(const Color& color);
    void                            OverrideFrame(int frame);
    void                            OverrideScale(float scale);
    void                            FadeEmitterTo(int sourceSlot, unsigned targetDefinition, std::int64_t nowNs);
};

static_assert(sizeof(TodParticleCluster) <= 56);

class TodParticleEmitter
{
public:
    EmitterInterpolation& Interpolation() const;
    void RestoreInterpolation(std::span<const ParticleID> roster);

	TodParticleCluster*				mParticleCluster;
	std::uint16_t                   mDefinitionIndex = 0;
    std::uint16_t                   mSystemPositionBound; // Historical saves bind from their saved center before advancing.
    std::uint16_t mNextEmitter = NO_PARTICLE_SLOT;
    std::uint8_t mLocalSlot = 0; // Stable binding for generated names and crossfades.
	bool							mExtraAdditiveDrawOverride;
	std::uint16_t                   mParticleCount = 0;
	std::uint16_t                   mParticleFirst = NO_PARTICLE_SLOT;
	std::int64_t                     mBirthTimeNs;
	std::int64_t					mSystemDurationNs;
	Sexy::SexyVector2				mSystemCenter;
	std::int64_t					mSpawnRemainder; // 10^12 units per particle
	int								mParticlesSpawned;
	ParticleEmitterID				mCrossFadeEmitterID; // One-based live slot within the cluster. Zero means no fade.

	Sexy::Color						mColorOverride;
	float							mScaleOverride;
	int								mFrameOverride;
    std::uint32_t mInterpolationSeed = 0;
	std::int64_t					mCrossFadeEndTimeNs; // Zero means no fade; otherwise an absolute deadline.
	double							mSystemPositionOriginX; // Offset from external input, excluding authored system-position curves.
	double							mSystemPositionOriginY;

    TodEmitterDefinition* EmitterDefinition() const noexcept
    {
        if (mDefinitionIndex < ParticleLayout::Custom)
            return &ParticleLayout::emitters[mDefinitionIndex];
        return &mParticleCluster->CustomDefinition()->mEmitterDefs[mDefinitionIndex - ParticleLayout::Custom];
    }

public:
	// Roster queries count from the oldest birth. Rendering starts at the head.
	int                             ParticleRosterCount() const { return mParticleCount; }
	TodParticle*                    ParticleRosterParticleAt(int theIndex) const;
	ParticleID						ParticleRosterIDAt(int theIndex) const;
	void RestoreParticles(std::span<const ParticleID> slots);
	void CollectParticleIDs(ParticleID* output) const;

private:
	friend class TodParticleCluster;
	[[nodiscard]] bool UpdatePending(std::uint64_t deltaNs, std::int64_t nowNs, std::int64_t previousNowNs);
    void PrependParticle(std::uint16_t slot);
    std::uint16_t DeleteLinkedParticle(std::uint16_t slot);
	struct ParticleStep;
	void InitializeParticle(unsigned slot, int index, int count, std::int64_t nowNs,
		const TodEmitterDefinition& definition, double systemTime);
	TodParticle* SpawnOne(int index, int total, std::int64_t nowNs, const TodEmitterDefinition& definition, double systemTime);
	bool UpdateParticleAt(TodParticle& particle, unsigned slot, const TodEmitterDefinition& definition,
		const ParticleStep& step, std::uint64_t deltaNs, std::int64_t nowNs);
	void ApplyParticleField(TodParticle* particle, const ParticleInterpolation& samples, const TodEmitterDefinition& definition,
		const ParticleField& field, int index, std::uint64_t deltaNs, const ParticleStep& step);
	void SampleSystemPosition(double time, const TodEmitterDefinition& definition);
	void UpdateSpawning(std::uint64_t deltaNs, std::int64_t nowNs, const TodEmitterDefinition& definition);

public:
	void							TodEmitterInitialize(float theX, float theY, TodParticleCluster* theSystem, std::int64_t nowNs, int definitionIndex);
	float							RandomFloat(float theMaximum);
	int								RandomInt(int theMaximum);
	void							Draw(Graphics* g, std::int64_t nowNs, float targetScale = 1.0f);
	void							SystemMove(float theX, float theY);
	// CPU 绘制：三角形组内逐粒求值攒批。
	void							DrawParticle(Graphics* g, TodParticle* theParticle, TodQuadGroup* theQuadGroup, std::int64_t nowNs, float targetScale = 1.0f);
	static bool						GetRenderParams(TodParticle* theParticle, ParticleRenderParams* theParams, std::int64_t nowNs);
	static bool						GetRenderParamsDepth(TodParticle* theParticle, ParticleRenderParams* theParams, int theDepth, std::int64_t nowNs);
	void							UpdateSpawning(std::uint64_t deltaNs, std::int64_t nowNs);
	bool							UpdateParticle(TodParticle* theParticle, std::uint64_t deltaNs, std::int64_t nowNs);
	bool							UpdateParticle(TodParticle* theParticle, std::uint64_t deltaNs, std::int64_t nowNs, std::int64_t previousAgeNs);
	TodParticle*					SpawnParticle(int theIndex, int theSpawnCount, std::int64_t nowNs);
	bool							CrossFadeParticle(TodParticle* theParticle, TodParticleEmitter* theToEmitter, std::int64_t nowNs);
	void							CrossFadeEmitter(int targetSlot, std::int64_t nowNs);

	// OnDuration supplies a definition index, before a live slot exists.
	bool							CrossFadeParticleToDef(TodParticle* theParticle, std::int64_t nowNs, int definitionIndex);
	void							DeleteAll();
	void							UpdateParticleField(TodParticle* theParticle, const ParticleInterpolation& samples, ParticleField* theParticleField, double theParticleTimeValue, int theFieldIndex, std::uint64_t deltaNs, std::int64_t previousAgeNs, std::int64_t ageNs);
	void							SampleSystemPosition(double theTimeValue);
	void							DeleteParticle(TodParticle* theParticle);
	void							DeleteNonCrossFading();
};

class TodParticleData
{
public:
    ParticleClusterPool mClusters;
	ParticleEmitterPool mEmitters;
	ParticlePool			mParticles;
	unsigned mLiveParticles = 0;
	unsigned mPeakParticles = 0;
	unsigned mPeakParticleSlots = 0;
	std::unique_ptr<Sexy::Image> mAwardLightBuffer;

private:
	friend class TodParticleEmitter;
	std::unique_ptr<TodQuadGroup> mDrawGroup;

public:
	TodParticleData();
	~TodParticleData();
	TodParticleData(const TodParticleData&) = delete;
	TodParticleData& operator=(const TodParticleData&) = delete;

	void							Initialize();
	void							Dispose();
};

template<class Visitor>
void TodParticleHolder::ForEachCluster(Visitor&& visit) const
{
    for (unsigned pos = 0; pos < mClusters.mLiveSlots.size(); )
    {
        const auto slot = mClusters.mLiveSlots[pos];
        visit(mClusters[slot]);
        pos = mClusters.mLiveSlots.after(pos, slot);
    }
}
