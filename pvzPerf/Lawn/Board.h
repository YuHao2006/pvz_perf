#pragma once
#include "GameConstants.h"
#include "misc/Point.h"
#include "misc/SimulationTime.h"
#include "ConstEnums.h"
#include "Sexy.TodLib/OrderedSlotIndex.h"
#include "Sexy.TodLib/DataArray.h"
#include "Sexy.TodLib/ObjectPool.h"
#include "Sexy.TodLib/Reanimator.h"
#include "System/PlayerInfo.h"
#include "Sexy.TodLib/TodCommon.h"
#include "widget/Widget.h"
#include "widget/ButtonListener.h"

#include "BoardTouch.h"
#include "Plant.h"
#include "Zombie.h"
#include "Projectile.h"
#include "Pickup.h"
#include "LawnMower.h"
#include "GridItem.h"
#include <algorithm>
#include <ranges>
#include <span>
#include <bit>
#include <vector>

using namespace Sexy;

enum class ZombieSide { Normal, Charmed, Both };

// Read each row one side at a time, then visit the boss list once.
struct ZombieRowCursor
{
    unsigned primary = 0;
    unsigned nextSlot = 0;
    int rowOffset = 0;
    bool visitingCharmed = false;
    // A spawn can reallocate a row between two hits. Borrow the vector itself.
    const std::vector<std::uint16_t>* slots = nullptr;
};

constexpr ZombieSide DamageSide(unsigned flags)
{
    return flags & (1u << DAMAGES_ONLY_MINDCONTROLLED) ? ZombieSide::Charmed : ZombieSide::Normal;
}

// Grid items include the portal column just beyond the lawn.
constexpr int GRID_ITEM_COLUMNS = MAX_GRID_SIZE_X + 1;
static_assert(GRID_ITEM_COLUMNS <= 16);
inline constexpr int kLadderDrawOffset = 800;

// 植物池容量（2026-10-03 用户指令 constexpr 化，原 1024）：合法盘面上限
// 9x6x4=216，256 留余量；改版扩容单点改此处——池内存与格桶 next 表随之。
constexpr int PLANT_POOL_CAPACITY = 256;
constexpr unsigned ZOMBOSS_CAPACITY = 1;
// 满盘理论上限 = 9x6x4 层 = 216（PLANT_CELL_COUNT 定义在后，此处用层常量 4）
static_assert(PLANT_POOL_CAPACITY >= MAX_GRID_SIZE_X * MAX_GRID_SIZE_Y * 4,
    "植物池容量须不小于满盘理论上限");
// Includes preview zombies and retired slots awaiting the next cleanup.
constexpr unsigned ZOMBIE_PAGE_SIZE = ReanimationHolder::ZombieBodies::PageSize;
constexpr unsigned PICKUP_PAGE_SIZE = ReanimationHolder::PickupBodies::PageSize;
constexpr unsigned PROJECTILE_PAGE_SIZE = 1024;
constexpr unsigned GRID_ITEM_PAGE_SIZE = 128;
constexpr int ZOMBIE_POOL_CAPACITY = ReanimationHolder::ZombieBodies::SlotCount;
constexpr unsigned PICKUP_POOL_CAPACITY = ReanimationHolder::PickupBodies::SlotCount;
constexpr unsigned PROJECTILE_POOL_CAPACITY = PROJECTILE_PAGE_SIZE * PoolDetail::MaxPages;
constexpr unsigned GRID_ITEM_POOL_CAPACITY = GRID_ITEM_PAGE_SIZE * PoolDetail::MaxPages;
constexpr unsigned LAWNMOWER_POOL_CAPACITY = 32;
#define MAX_ZOMBIES_IN_WAVE 50
#define MAX_ZOMBIE_WAVES 100
// 原为无括号表达式宏（优先级隐患），转 constexpr
constexpr int MAX_GRAVE_STONES = MAX_GRID_SIZE_X * MAX_GRID_SIZE_Y;
#define MAX_POOL_GRID_SIZE 10
#define PROGRESS_METER_COUNTER 150

class CursorObject;
class CursorPreview;
class GameButton;
class MessageWidget;
class SeedBank;
class ToolTipWidget;
class CutScene;
class Challenge;
class Reanimation;
class DataSync;
class TodParticleCluster;
namespace Sexy
{
	class Graphics;
	class ButtonWidget;
	class WidgetManager;
	class Image;
	class MTRand;
}

class HitResult
{
public:
	void*							mObject;
	GameObjectType					mObjectType;
    union
    {
        PickupID mPickupID = PICKUPID_NULL;
        unsigned mPotSlot;
    };
};

struct ZombiePicker
{
	int								mZombieCount;
	int								mZombiePoints;
	int								mZombieTypeCount[NUM_ZOMBIE_TYPES];
	int								mAllWavesZombieTypeCount[NUM_ZOMBIE_TYPES];
};

/*inline*/ void						ZombiePickerInitForWave(ZombiePicker* theZombiePicker);
/*inline*/ void						ZombiePickerInit(ZombiePicker* theZombiePicker);

// 植物格桶层特化（2026-10-03 用户方案；桶体在 Board.cpp，见 GetCellPlant）
enum PlantCellLayerIdx : int
{
	PLANT_CELL_UNDER = 0,   // 花盆/荷叶（禅园荷叶除外→普通层）
	PLANT_CELL_NORMAL = 1,  // 普通植物（玉米炮只登记左格）
	PLANT_CELL_PUMPKIN = 2, // 南瓜壳
	PLANT_CELL_FLYING = 3,  // 飞行（咖啡豆）
	PLANT_CELL_COUNT = 4
};
struct PlantsOnLawn
{
	// 字段声明序 = 桶层特化序（PlantCellLayerIdx 0..3，2026-10-03 对齐；
	// 栈上查询结果结构，无序列化，纯声明序调整零语义）
	Plant*							mUnderPlant;      // 0 底座（花盆/荷叶）
	Plant*							mNormalPlant;     // 1 普通
	Plant*							mPumpkinPlant;    // 2 南瓜壳
	Plant*							mFlyingPlant;     // 3 飞行（咖啡豆）
};

struct BungeeDropGrid
{
	TodWeightedGridArray			mGridArray[MAX_GRID_SIZE_X * MAX_GRID_SIZE_Y];
	int								mGridArrayCount;
};

class Board;
class PlantCollisionPass;

namespace BoardState
{
    template<unsigned N>
    struct PlantObjects : Objects<Plant>::Column<N>
    {
        void Construct(unsigned slot);
    };

    template<unsigned Capacity>
    struct PlantBodies
    {
        static_assert(Capacity == ReanimationHolder::BodyCapacity);
        ReanimationHolder::PlantBodies bodies;
    };

    template<unsigned N>
    struct ZombieColumns
    {
        std::array<std::uint32_t, N> positions;
        // Owner lifetime spans body animation replacement and save restoration.
        std::array<ZombieVisuals, N> visuals;
        void Construct(unsigned slot) noexcept;
    };

    struct ZombieStorage : GamePagedPool<true, ZOMBIE_PAGE_SIZE, Objects<Zombie>::Column, ZombieColumns>
    {
        ReanimationHolder::ZombieBodies bodies;
        std::uint32_t& RowPosition(unsigned slot);
        ZombieVisuals& Visuals(unsigned slot);
    };

    template<class T, unsigned Capacity>
    using ActorStorage = std::conditional_t<std::is_same_v<T, Plant>,
        DataArray<Capacity, PlantObjects, PlantBodies>,
        ZombieStorage>;

    // Only the current action can borrow a dying actor. ObjectPool alone owns
    // the holes and the allocation frontier.
    template<class T, unsigned Capacity>
    class ActorPool final : public ActorStorage<T, Capacity>
    {
        using Base = ActorStorage<T, Capacity>;
        OrderedSlotIndex<Capacity> pending;

    public:
        bool HasPending() const noexcept;
        bool IsPending(unsigned slot) const noexcept;
        void Retire(const T& actor);
        void Collect(Board& board);
        void Clear();
        bool Free(unsigned id);
    };

    class ProjectilePortals
    {
        struct Route
        {
            int left;
            int exitColumn;
            int exitRow;
            std::int16_t column;
            std::int16_t next;
        };

        std::array<std::int16_t, MAX_GRID_SIZE_Y> first;
        std::vector<Route> routes;

    public:
        void Invalidate() noexcept;
        void Prepare(Challenge& challenge);
        void Cross(::Projectile& shot) const;
    };

    template<unsigned N>
    struct GridItemLinks
    {
        std::array<std::int16_t, N> next;
    };

    struct GridItemPool : GamePagedPool<false, GRID_ITEM_PAGE_SIZE, Objects<GridItem>::Column, GridItemLinks>
    {
        std::int16_t& NextInCell(unsigned slot);
        std::array<std::array<std::int16_t, GRID_ITEM_COLUMNS>, MAX_GRID_SIZE_Y> mCellHeads;
        std::array<std::uint16_t, MAX_GRID_SIZE_Y> mColumns;
        OrderedSlotIndex<GRID_ITEM_POOL_CAPACITY> mPortalSlots;
        ProjectilePortals mProjectilePortals;
    };

    struct PickupPool : GamePagedPool<false, PICKUP_PAGE_SIZE, Objects<Pickup>::Column>
    {
        ReanimationHolder::PickupBodies bodies;
        std::array<std::vector<std::uint32_t>, static_cast<unsigned>(PickupDrawPhase::Count)> mDrawSlots;
    };

    using ProjectileStorage = GamePagedPool<false, PROJECTILE_PAGE_SIZE, Objects<::Projectile>::Column>;
    class ProjectilePool final : public ProjectileStorage
    {
        using Base = ProjectileStorage;
    public:
        SlotIndex Alloc(int x, int y, BoardDrawPlacement placement, int row, ProjectileType type, std::int64_t birthNs = -1);
    };

    extern std::array<Zombie::ZomBossState, ZOMBOSS_CAPACITY> zomBossStates;
    extern Plant::MagnetPool magnetItems;
    extern ObjectPool<GARDEN_GIFT_CAPACITY, Objects<PottedPlant>::Column> giftPlants;
    extern ActorPool<Plant, PLANT_POOL_CAPACITY> plants;
    extern ActorPool<Zombie, ZOMBIE_POOL_CAPACITY> zombies;
    extern ProjectilePool projectiles;
    extern PickupPool pickups;
    extern GridItemPool gridItems;
    extern ObjectPool<LAWNMOWER_POOL_CAPACITY, Objects<LawnMower>::Column> lawnMowers;
    extern std::uint32_t zombiesOnScreen;
    extern int sunBeingCollected;
    extern std::array<int, SEEDBANK_MAX> upgradePrices;
    extern bool upgradePricesValid;

    enum class ReleaseMode { Switch, Shutdown };
    void Initialize();
    void Release(ReleaseMode mode);
    void Initialize(Board& board);
    void Release(Board& board);
    // Nested kills may still use the caller's target or row index. Release
    // their slots as soon as the outermost action returns.
    class ActorAction final
    {
    public:
        ActorAction() noexcept;
        ~ActorAction();
        ActorAction(const ActorAction&) = delete;
        ActorAction& operator=(const ActorAction&) = delete;
        void FinishActor(bool ownerDied = false) const;
    };

    namespace Plants
    {
        void Update(Board& board, PlantCollisionPass& collisions, const ActorAction& updates, std::uint64_t deltaNs);
    }

    namespace Zombies
    {
        void Update(Board& board, const ActorAction& updates, std::uint64_t deltaNs);
        void UpdateWinner(const ActorAction& updates);
    }

    namespace Projectile
    {
        void Update(const PlantCollisionPass& plantPass, const ActorAction& updates);
    }

    namespace Pickups
    {
        void Update(Board& board);
    }

    namespace Mowers
    {
        void Update(Board& board, const ActorAction& updates, bool battleRunning);
    }

    void ReleaseDeadPlants(Board& board);
    void ReleaseDeadZombies(Board& board);
}

class Board : public Widget, public ButtonListener
{
    template<typename Draw>
    struct OrderedDrawCache
    {
        std::vector<Draw> mSource;
        std::vector<Draw> mSorted;

        void Collect(std::size_t& theCount, bool& theChanged, Draw aDraw)
        {
            if (theCount == mSource.size())
            {
                mSource.push_back(aDraw);
                theChanged = true;
            }
            else if (mSource[theCount] != aDraw)
            {
                mSource[theCount] = aDraw;
                theChanged = true;
            }
            ++theCount;
        }

        void Rebuild(std::size_t theCount)
        {
            mSource.resize(theCount);
            mSorted.assign(mSource.begin(), mSource.end());
            std::sort(mSorted.begin(), mSorted.end());
        }
    };
    static_assert(LAWNMOWER_POOL_CAPACITY <= 65536);
    static_assert(GRID_ITEM_POOL_CAPACITY - 1 <= INT16_MAX);
    static_assert(ZOMBIE_POOL_CAPACITY <= 65536);

    enum class ForegroundSource : std::uint8_t
    {
        Plant, PlantNeed, GridItem, StinkyHint, Particle, Animation, Sleep, ProjectileShadow, Pickup,
        Zombie, RaisedArmor, CursorPreview, FormingBossBall, BossSpitBurst,
        LawnMower, BungeeTarget, ImpactParticle, ImpactAnimation, RollingBossBall,
        BossBackLeg, BossFrontLeg, BossMain, BossBackArm, HouseDoorMask,
        GroundIce, GroundShadows, ZombieShadow, Projectile, Count
    };
    static constexpr auto PLANT_FOREGROUND_CACHED_SOURCES = static_cast<unsigned>(ForegroundSource::Pickup);
    static constexpr auto SCREEN_FOREGROUND_CACHED_SOURCES = static_cast<unsigned>(ForegroundSource::Projectile);
    template<typename Position, bool HasPriority = false>
    struct ForegroundDraw
    {
        static constexpr bool kHasPriority = HasPriority;
        Position mPosition;
        std::uint32_t mSlot;

        bool operator==(const ForegroundDraw&) const = default;
        bool operator<(const ForegroundDraw& theOther) const
        {
            return mPosition < theOther.mPosition ||
                (mPosition == theOther.mPosition && mSlot < theOther.mSlot);
        }
    };
    using PlantForegroundDraw = ForegroundDraw<std::uint16_t>;
    using PostFlightForegroundDraw = ForegroundDraw<std::uint16_t, true>;
    using ScreenForegroundDraw = ForegroundDraw<int, true>;
    using BoundaryDraw = ForegroundDraw<int>;
    std::array<std::vector<BoundaryDraw>, kBoardBoundaryPassCount> mBoundaryProjectiles;
    std::array<std::array<OrderedDrawCache<BoundaryDraw>, SCREEN_FOREGROUND_CACHED_SOURCES>, kBoardBoundaryPassCount>
        mBoundaryDraws;
    std::array<unsigned, kBoardBoundaryPassCount> mBoundarySources{};
    struct IrregularProjectileShadow
    {
        std::uint32_t mSlot;
        BoardDrawPlacement mPlacement;
        bool operator<(const IrregularProjectileShadow& theOther) const { return mSlot < theOther.mSlot; }
    };
    std::vector<IrregularProjectileShadow> mIrregularProjectileShadows;
    using GroundDraw = ForegroundDraw<std::uint16_t, true>;
    std::array<std::vector<GroundDraw>, GroundDrawPosition::kPassCount> mGroundProjectiles;
    std::array<std::array<OrderedDrawCache<GroundDraw>, SCREEN_FOREGROUND_CACHED_SOURCES>, GroundDrawPosition::kPassCount>
        mGroundDraws;
    std::array<unsigned, GroundDrawPosition::kPassCount> mGroundSources{};
    using LawnApproachDraw = ForegroundDraw<std::uint16_t, true>;
    std::array<std::vector<LawnApproachDraw>, MAX_GRID_SIZE_Y> mApproachProjectileSlots;
    std::array<std::array<OrderedDrawCache<LawnApproachDraw>, SCREEN_FOREGROUND_CACHED_SOURCES>, MAX_GRID_SIZE_Y>
        mApproachDraws;
    std::array<unsigned, MAX_GRID_SIZE_Y> mApproachSources{};
    using ZombieForegroundDraw = ForegroundDraw<std::uint16_t, true>;
    std::array<std::vector<ZombieForegroundDraw>, MAX_GRID_SIZE_Y> mZombieForegroundProjectileSlots;
    std::array<std::array<OrderedDrawCache<ZombieForegroundDraw>, SCREEN_FOREGROUND_CACHED_SOURCES>, MAX_GRID_SIZE_Y>
        mZombieForegroundDraws;
    std::array<unsigned, MAX_GRID_SIZE_Y> mZombieForegroundSources{};
    std::array<std::vector<PostFlightForegroundDraw>, MAX_GRID_SIZE_Y> mPostFlightProjectileSlots;
    std::array<std::array<OrderedDrawCache<PostFlightForegroundDraw>, SCREEN_FOREGROUND_CACHED_SOURCES>, MAX_GRID_SIZE_Y>
        mPostFlightDraws;
    std::array<unsigned, MAX_GRID_SIZE_Y> mPostFlightSources{};
    std::array<std::vector<ScreenForegroundDraw>, kScreenDrawPassCount> mScreenProjectileSlots;
    std::array<std::array<OrderedDrawCache<ScreenForegroundDraw>, SCREEN_FOREGROUND_CACHED_SOURCES>, kScreenDrawPassCount> mScreenForegroundDraws;
    std::array<unsigned, kScreenDrawPassCount> mScreenForegroundSources{};
    void SetPickupDrawSlot(unsigned slot, bool present);
    void DetachFieldCard(unsigned slot);
    // Higher phases win, then higher slots. The predicate must not change draw order.
    PickupID TopPickupMatching(auto matches)
    {
        if (BoardState::pickups.Size() == 0)
            return PICKUPID_NULL;

        for (const auto& slots : BoardState::pickups.mDrawSlots | std::views::reverse)
        {
            for (const auto poolSlot : slots | std::views::reverse)
            {
                auto& pickup = BoardState::pickups[poolSlot];
                if (matches(pickup))
                    return static_cast<PickupID>(poolSlot);
            }
        }
        return PICKUPID_NULL;
    }
    friend class Plant;
    friend class Zombie;
    void RetirePlant(const Plant& plant);
    void RetireZombie(const Zombie& zombie);
    friend class Pickup;
    std::array<std::vector<PlantForegroundDraw>, MAX_GRID_SIZE_Y> mPlantLaunchProjectileSlots;
    std::array<std::array<OrderedDrawCache<PlantForegroundDraw>, PLANT_FOREGROUND_CACHED_SOURCES>, MAX_GRID_SIZE_Y>
        mPlantForegroundDraws;
    std::array<unsigned, MAX_GRID_SIZE_Y> mPlantForegroundSources{};

    std::array<std::vector<std::uint32_t>, MAX_GRID_SIZE_Y> mProjectileShadowSlots;
    std::array<std::vector<std::uint32_t>, MAX_GRID_SIZE_Y> mProjectileFlightSlots;
    // Authored launch orders and off-board shadows still use the legacy merge.
    std::array<std::vector<std::uint16_t>, MAX_GRID_SIZE_Y> mLooseUmbrellas;
    std::vector<std::uint16_t> mPendingUmbrellaOverflow;
    std::vector<std::uint16_t> mRaisedArmorOverflow;
    void ResetGridItemIndexes();
    void UnregisterGridItem(unsigned slot);
    unsigned FindGridItemInCell(GridItemType theType, int theGridX, int theGridY);
    void SetGridItemCell(unsigned id, bool thePresent);
    std::vector<std::uint32_t> mDelayedDrawOverflow;
    std::vector<std::uint16_t> mOffLawnCarrierOverflow;

    void CollectProjectileDraws();
    void AppendProjectileBodySlot(ProjectileDrawPlacement thePlacement, std::uint32_t theSlot);
    void AppendProjectileShadowSlot(int theRow, std::uint32_t theSlot);

public:
	inline static bool sShownMoreSunTutorial = false;
    // Runtime-only ownership state; precedes the serialized tail at mPaused.
    bool mPoolIntroVisual;
    std::optional<BoardTouchState> mTouchState;
    bool mLandscapeHud = false;
    static constexpr int kUpgradePriceStep = 50;
    // Fractional HUD motion only. Saves retain the whole meter width.
    static constexpr unsigned kMeterUnitsPerStep = 200'000'000;
    unsigned mProgressMeterRemainder = 0;

    // For slots from this board's pool or its live indexes. Stored references still use IDs.
    bool IsZombieDeadAt(unsigned slot) const noexcept
    {
        TOD_ASSERT(BoardState::zombies.IsAllocated(slot));
        return BoardState::zombies.IsPending(slot);
    }

    bool IsPlantDeadAt(unsigned slot) const noexcept
    {
        TOD_ASSERT(BoardState::plants.IsAllocated(slot));
        return BoardState::plants.IsPending(slot);
    }

	CursorObject*					mCursorObject = nullptr;											//+0x138
	CursorPreview*					mCursorPreview = nullptr;											//+0x13C
	MessageWidget*					mAdvice = nullptr;												//+0x140
	SeedBank*						mSeedBank = nullptr;												//+0x144
	GameButton*						mMenuButton = nullptr;											//+0x148
	GameButton*						mStoreButton = nullptr;											//+0x14C
	bool							mIgnoreMouseUp;											//+0x150
	ToolTipWidget*					mToolTip = nullptr;												//+0x154
	_Font*							mDebugFont = nullptr;												//+0x158
	CutScene*						mCutScene = nullptr;												//+0x15C
	Challenge*						mChallenge = nullptr;												//+0x160
	bool							mPaused;												//+0x164
	bool							mLevelComplete;											//+0x55FC
	bool							mLevelAwardSpawned;										//+0x560C
	bool							mFinalBossKilled;										//+0x55F0
	bool							mShowShovel;											//+0x55F1
	bool							mEnableGraveStones;										//+0x5C4; false: initial graves fully risen, true: runtime graves rise
	bool							mDroppedFirstCoin;										//+0x574C

	std::uint64_t					mLevelTimeNs;
	std::uint64_t						mEffectTimeNs;											//+0x556C（存储 uint；DrawRain 按 1073 有符号取模读取，负分数钳回起点）
	// Independent update phases can stop during dialogs, intros or repicks.
	std::int64_t mFieldTimeNs = 0;
	std::int64_t mBoardUiTimeNs = 0;
	std::int64_t mEndSequenceTimeNs = 0;
	BackgroundType					mBackground;											//+0x554C
	int								mLevel;													//+0x5550
	int								mSunMoney;												//+0x5560
	int								mNumWaves;												//+0x5564
	int								mCurrentWave;											//+0x557C
	int								mTotalSpawnedWaves;										//+0x5580
	int								mZombieHealthToNextWave;								//+0x5594
	int								mZombieHealthWaveStart;									//+0x5598
	long long								mNextZombieWaveTimeNs;										// Absolute Board-time spawn deadline; v5 stores it directly.
	long long								mZombieWaveCountdownDurationNs;									// Original refresh interval in ns; health shortening preserves it for the 4s guard and progress UI.
	std::int64_t								mHugeWaveCueLimitNs;										//+0x55A4
	int								mProgressMeterWidth;									//+0x5610
	int								mLastBungeeWave;										//+0x5590
	Sexy::Deadline								mFlagRaiseCounter;										//+0x5614
	Sexy::Deadline								mFinalWaveSoundCounter;									//+0x5750

	Sexy::Deadline								mSunCountDown;											//+0x5538
	int								mNumSunsFallen;											//+0x553C
	int								mDrawCount;												//+0x5570
	long long								mOutOfMoneyEndTimeNs;										//+0x5578
	Sexy::Deadline								mCoinBankFadeCount;										//+0x55F4
	Sexy::Deadline								mBoardFadeOutCounter;									//+0x5600
	Sexy::Deadline								mNextSurvivalStageCounter;								//+0x5604
	Sexy::Deadline								mScoreNextMowerCounter;									//+0x5608
	Sexy::Deadline								mTimeStopEnd;										//+0x5748
	Sexy::Deadline								mShakeCounter;											//+0x5540
	int								mShakeAmountX;											//+0x5544
	int								mShakeAmountY;											//+0x5548
	int								mSodPosition;											//+0x5554
	int								mPrevMouseX;											//+0x5558
	int								mPrevMouseY;											//+0x555C
	DebugTextMode					mDebugTextMode;											//+0x55F8

	TutorialState					mTutorialState;											//+0x5584
	ParticleClusterID				mTutorialParticleID;									//+0x5588
	Sexy::Deadline								mTutorialTimer;											//+0x558C
	bool							mHelpDisplayed[NUM_ADVICE_TYPES];						//+0x55A8
	AdviceType						mHelpIndex;												//+0x55EC
	int								mBoardRandSeed;											//+0x561C
	ParticleClusterID				mPoolSparklyParticleID;									//+0x5620
	Sexy::Deadline								mFogBlownCountDown;										//+0x5D4
	float							mFogOffset;												//+0x5D0
	int								mSpecialGraveStoneX;									//+0x5C8
	int								mSpecialGraveStoneY;									//+0x5CC
	int								mBonusLawnMowersRemaining;								//+0x608
	Sexy::Deadline								mRiseFromGraveCounter;									//+0x5574
	Sexy::Deadline								mIceTrapCounter;										//+0x5618
	Sexy::Deadline								mFwooshCountDown;										//+0x5744

	PlantRowType					mPlantRow[MAX_GRID_SIZE_Y];								//+0x5D8
	int								mWaveRowGotLawnMowered[MAX_GRID_SIZE_Y];				//+0x5F0
	int								mIceMinX[MAX_GRID_SIZE_Y];								//+0x60C
	Sexy::Deadline								mIceTimer[MAX_GRID_SIZE_Y];								//+0x624
	ParticleClusterID				mIceParticleID[MAX_GRID_SIZE_Y];						//+0x63C
	TodSmoothArray					mRowPickingArray[MAX_GRID_SIZE_Y];						//+0x654
	GridSquareType					mGridSquareType[MAX_GRID_SIZE_X][MAX_GRID_SIZE_Y];		//+0x168
	int								mGridCelLook[MAX_GRID_SIZE_X][MAX_GRID_SIZE_Y];			//+0x240
	int								mGridCelOffset[MAX_GRID_SIZE_X][MAX_GRID_SIZE_Y][2];	//+0x318
	int								mGridCelFog[MAX_GRID_SIZE_X][MAX_GRID_SIZE_Y + 1];		//+0x4C8
	ReanimationID					mFwooshID[MAX_GRID_SIZE_Y][12];							//+0x5624
	bool							mZombieAllowed[100];									//+0x54D4
	ZombieType						mZombiesInWave[MAX_ZOMBIE_WAVES][MAX_ZOMBIES_IN_WAVE];	//+0x6B4
	long long								mCobCannonCursorEndTimeNs;							//+0x5754
	int								mCobCannonMouseX;										//+0x5758
	int								mCobCannonMouseY;										//+0x575C
	bool							mKilledYeti;											//+0x5760
	bool							mMustacheMode;											//+0x5761
	bool							mSuperMowerMode;										//+0x5762
	bool							mFutureMode;											//+0x5763
	bool							mPinataMode;											//+0x5764
	bool							mDanceMode;												//+0x5765
	bool							mDaisyMode;												//+0x5766
	bool							mSukhbirMode;											//+0x5767
	BoardResult						mPrevBoardResult;										//+0x5768
	bool							mPeaShooterUsed;										//+GOTY @Patoke: 0x5784
	bool							mCatapultPlantsUsed;									//+GOTY @Patoke: 0x5785
	int								mLevelCoinsCollected;									//+GOTY @Patoke: 0x5788
	int								mGargantuarsKillsByCornCob;								//+GOTY @Patoke: 0x578C
	bool							mMushroomAndCoffeeBeansOnly;							//+GOTY @Patoke: 0x5790
	bool							mMushroomsUsed;											//+GOTY @Patoke: 0x5791
	int								mTriggeredLawnMowers;									//+0x576C
	std::int64_t								mPlayTimeActiveNs;									//+0x5770
	std::int64_t								mPlayTimeInactiveNs;									//+0x5774
	std::uint64_t							mStartDrawTimeNs;											//+0x577C
	std::uint64_t							mIntervalDrawTimeNs;										//+0x5780
	int								mIntervalDrawCountStart;								//+0x5784
	float							mMinFPS;												//+0x5788
	std::int64_t								mPreloadTimeNs;											//+0x578C
	intptr_t						mGameID;												//+0x5790
	int								mGravesCleared;											//+0x5794
	int								mPlantsEaten;											//+0x5798
	int								mPlantsShoveled;										//+0x579C
	int								mCoinsCollected;										//+0x57A0 GOTY @Patoke: 0x57C8
	int								mDiamondsCollected;										//+0x57A4 GOTY @Patoke: 0x57CC
	int								mPottedPlantsCollected;									//+0x57A8
	int								mChocolateCollected;									//+0x57AC
	// SaveRecordMapping pins the persistent members to the versioned wire ABI;
	// native padding and transient timer crossing state never enter a save.

private:
    friend void BoardState::Initialize();
    friend void BoardState::Initialize(Board&);
    friend void BoardState::Release(BoardState::ReleaseMode);
    void InitializeLevel();
    void DisposeBoard();

protected:
    Board();

public:
    ~Board() override;

	int CountSunBeingCollected() const { return BoardState::sunBeingCollected; }
	int AvailableSun() const { return mSunMoney + BoardState::sunBeingCollected; }
	void							DrawGameObjects(Graphics* g);
	void							ClearCursor();
	[[nodiscard]] /*inline*/ bool					AreEnemyZombiesOnScreen();
	LawnMower*						FindLawnMowerInRow(int theRow);
//  inline bool						SyncState(DataSync& theDataSync) { /* 未发现 */return true; }
	/*inline*/ void					SaveGame(const std::string& theFileName);
	bool							LoadGame(const std::string& theFileName);
	void							InitLevel();
	void							DisplayAdvice(const SexyString& theAdvice, MessageStyle theMessageStyle, AdviceType theHelpIndex);
	void							StartLevel();
	Plant*							AddPlant(int theGridX, int theGridY, SeedType theSeedType, SeedType theImitaterType = SeedType::SEED_NONE, std::int64_t birthNs = -1);
	Projectile*						AddProjectile(int theX, int theY, BoardDrawPlacement thePlacement, int theRow, ProjectileType theProjectileType, std::int64_t birthNs = -1);
	Pickup*							AddPickup(int theX, int theY, PickupType thePickupType, PickupMotion thePickupMotion, std::int64_t birthNs = -1, unsigned* outSlot = nullptr);
    void                            ClearProjectiles();
    void                            ClearLawnMowers();
    Pickup* PickupAtSlot(unsigned slot);
    void ClearPlantPool();
    void ClearZombiePool();
    void ClearSceneAnimationReferences();
    void FreePickup(unsigned slot);
    void FreeLawnMower(unsigned slot);
    void FreeGridItem(unsigned slot);
    void                            ClearPickups();
    void                            RebuildPickupDrawOrder();
	void							RefreshSeedPacketFromCursor();
	ZombieType						PickGraveRisingZombieType();
	ZombieType						PickZombieType(int theZombiePoints, int theWaveIndex, ZombiePicker* theZombiePicker);
	int								PickRowForNewZombie(ZombieType theZombieType);
	/*inline*/ Zombie*				AddZombie(ZombieType theZombieType, int theFromWave);
	/*inline*/ Zombie*				AddZombie(ZombieType theZombieType, int theFromWave, std::int64_t spawnNs);
	void							SpawnZombieWave(std::int64_t spawnNs);
	void							RemoveAllZombies();
	void							RemoveCutsceneZombies();
	void							SpawnZombiesFromGraves(std::int64_t spawnNs);
	PlantingReason					CanPlantAt(int theGridX, int theGridY, SeedType theSeedType);	virtual void					MouseMove(int x, int y);
	virtual void					MouseDrag(int x, int y);
    void TouchBegan(const Sexy::TouchEvent& event) override;
    const void* TouchHitTest(int x, int y) override;
    void TouchMoved(const Sexy::TouchEvent& event) override;
    void TouchEnded(const Sexy::TouchEvent& event) override;
    void TouchCanceled(const Sexy::TouchEvent& event) override;
    void UpdateTouchCursors();
    void DrawTouchCursors(Sexy::Graphics* g);
    void DrawTouchPreviews(Sexy::Graphics* g);
    const CursorObject& SelectionCursor() const
    {
        const auto* selected = mTouchState ? mTouchState->selection : nullptr;
        if (selected && !selected->cannon && selected->cursor->mCursorType != CURSOR_TYPE_HAMMER &&
            selected->cursor->mCursorType != CURSOR_TYPE_NORMAL)
            return *selected->cursor;
        return *mCursorObject;
    }
    void DrawTouchSelection(Sexy::Graphics* g);
    void DrawCardHud(Graphics* g);
    void UpdateScreenShake();
    void DrawFieldCardSelection(Sexy::Graphics* g, const Pickup& pickup);
    bool UpdateTouchHighlights();
    void DisposeTouchState();
    void ClearTouchSelection();
    void PrepareMouseSelection();
    void ReindexTouchConveyorCards(int removedIndex);
	virtual void					MouseDown(int x, int y, int theClickCount);
	virtual void					MouseUp(int x, int y, int theClickCount);
	virtual void					KeyChar(SexyChar theChar);
	virtual void					KeyUp(KeyCode) {}
	virtual void					KeyDown(KeyCode theKey);
	virtual void					Update();
	void							UpdateLayers();
	virtual void					Draw(Graphics* g);
	void							DrawBackdrop(Graphics* g);
	virtual void					ButtonPress  	(int){}
	virtual void					ButtonDepress	(int){}
	virtual void					ButtonDownTick	(int){}
	virtual void					ButtonMouseEnter(int){}
	virtual void					ButtonMouseLeave(int){}
	virtual void					ButtonMouseMove(int, int, int){}
	/*inline*/ void					AddSunMoney(int theAmount);
	bool							TakeSunMoney(int theAmount);
	/*inline*/ bool					CanTakeSunMoney(int theAmount);
	/*inline*/ void					Pause(bool thePause);
	inline bool						MakeEasyZombieType() { /* 未发现 */return false; }
	void							TryToSaveGame();
	/*inline*/ bool					NeedSaveGame();
	/*inline*/ bool					RowCanHaveZombies(int theRow);
	bool							ChooseSeedsOnCurrentLevel();
	int								GetNumSeedsInBank();
	/*inline*/ bool					StageIsNight();
	/*inline*/ bool					StageHasPool();
	/*inline*/ bool					StageHas6Rows();
	/*inline*/ bool					StageHasFog();
	/*inline*/ bool					StageIsDayWithoutPool();
	/*inline*/ bool					StageIsDayWithPool();
	bool							StageHasGraveStones();
	Sexy::Point								PixelToGrid(int theX, int theY);
	int								PixelToGridX(int theX, int theY);
	int								PixelToGridY(int theX, int theY);
	/*inline*/ int					GridToPixelX(int theGridX, int theGridY);
	int								GridToPixelY(int theGridX, int theGridY);
	/*inline*/ int					PixelToGridXKeepOnBoard(int theX, int theY);
	/*inline*/ int					PixelToGridYKeepOnBoard(int theX, int theY);
	void							UpdateGameObjects(std::uint64_t theLevelDeltaNs);
    bool IsBattleClockRunning() const;
	bool							MouseHitTest(int x, int y, HitResult* theHitResult);
	void							MouseDownWithPlant(int x, int y, int theClickCount);
	void							MouseDownWithTool(int x, int y, int theClickCount, CursorType theCursorType);
//	inline void						MouseDownNormal(int x, int y, int theClickCount) { /* 未发现 */; }
	bool							CanInteractWithBoardButtons();
	void							DrawProgressMeter(Graphics* g);
	void							UpdateToolTip();
	Plant*							GetTopPlantAt(int theGridX, int theGridY, PlantPriority thePriority);
	void							GetPlantsOnLawn(int theGridX, int theGridY, PlantsOnLawn* thePlantOnLawn);
	// 植物格桶按底座、普通、南瓜壳、飞行分层。Board.cpp 中的 PlantIndex
	// 仅服务当前关卡，构造和读档时从植物池重建。
	static constexpr bool PlantFitsColumns(int col, SeedType seed)
	{
		return static_cast<unsigned>(col) < MAX_GRID_SIZE_X - (seed == SEED_COBCANNON ? 1 : 0);
	}

	Plant*							GetCellPlant(int theRow, int theCol, int theLayer);
	std::uint64_t					OccupiedPlantCells(int row, int firstCol) const;
	Plant*							PlantAtSlot(unsigned int theSlot);
	unsigned int					PlantSlotOf(const Plant* thePlant);
	Plant* PreviousCellPlant(int row, int col, int layer, unsigned& before);
	Zombie* NextDamageTarget(int row, int range, ZombieSide side, ZombieRowCursor& cursor);
	Plant* FirstCellAnchor(int row, int col, int layer);
	Plant* NextCellAnchor(const Plant* plant);
    unsigned GridItemSlotAt(GridItemType type, int col, int row);
    unsigned NearestLadderSlot(int col, int row);
    void ClearPlantsForGrave(int col, int row);
    void SquishPlantArea(int row, int firstCol, int lastCol, std::int64_t now, std::int64_t visual, std::int64_t animation);
	void							RegisterPlantCellBucket(PlantID id);
	void							UnregisterPlantCellBucket(Plant* thePlant, int theRow, int theOldCol);
	void							MovePlantCellBucket(Plant* thePlant, int theOldRow, int theOldCol);
	void							RebuildPlantCellBucket();
	// 普通行和僵王各用固定容量的升序槽号数组。只读遍历可借用行视图。
	// 插入、删除和换行同步维护反向下标。装载或重开时从对象池重建。
	Zombie*							ZombieAtSlot(unsigned int theSlot);
	unsigned int					ZombieSlotOf(const Zombie* theZombie);
	bool							IterateZombiesInRow(int theRow, ZombieRowCursor& cursor, Zombie*& theZombie, ZombieSide side = ZombieSide::Both);
	Plant* FindSpikeweed(Zombie& zombie);
	Plant* FindProjectilePlant(int row, const Rect& attack, bool pea);
	Plant* FindAttackPlant(Zombie& attacker, ZombieAttackType attackType, bool squish);
	bool PeaOverlapsTorchwood(int row, int lastColumn, const Rect& projectile);
	void RegisterCharmedZombie(Zombie* zombie);
	bool HasCharmedTarget(int row) const;
	bool TryGetTargetRow(int row, std::span<const uint16_t>& slots, bool targetCharmed) const;
	// Direct plant and rake queries exclude charmed zombies and bosses.
	std::span<const uint16_t>        ZombieSlotsInRow(int row, bool charmed) const;
	std::span<const uint16_t>        NormalZombieSlotsInRow(int row) const { return ZombieSlotsInRow(row, false); }
	std::span<const uint16_t>        BossZombieSlots() const;
	bool                            HasZombieNearScaredyShroom(int row, int x, int y);
	// 多行区间（行主序 rLo..rHi 各行段 + 尾吐全部侧 Boss；行过滤交循环体
	// 原样保留的检查——统一候选超集纪律，见 Board.cpp 注）
	bool IterateZombiesInRowRange(int first, int last, ZombieRowCursor& cursor, Zombie*& zombie, ZombieSide side = ZombieSide::Both)
	{
		// The last returned slot still occupies its position, so no lookup is needed.
		const unsigned pos = cursor.primary;
		if (cursor.slots && pos && pos < cursor.slots->size() && (*cursor.slots)[pos - 1] + 1u == cursor.nextSlot)
		{
			const unsigned slot = (*cursor.slots)[cursor.primary++];
			cursor.nextSlot = slot + 1;
			zombie = &BoardState::zombies[slot];
			return true;
		}
		return ResumeZombieRowRange(first, last, cursor, zombie, side);
	}
private:
	struct PointerQuery;
	void UpdateCursor(PointerQuery& query);
	void UpdateToolTip(PointerQuery& query);
	void UpdatePointerHighlights(PointerQuery& query);
	void HighlightPlantsForMouse(PointerQuery& query);

	bool ResumeZombieRowRange(int first, int last, ZombieRowCursor& cursor, Zombie*& zombie, ZombieSide side);
public:
	int                             ZombieRowRangeSize(int first, int last, ZombieSide side = ZombieSide::Both) const;
	bool							RegisterZombieRowBucket(ZombieID id);
	void							RemoveZombieRowBucket(Zombie* theZombie);
	void							MoveZombieRowBucket(Zombie* theZombie, int theOldRow);
	bool							RebuildZombieRowBucket();
	void							RefreshZombieSpecialDraw(const Zombie& theZombie);
	/*inline*/ int					CountSunFlowers();
	int								GetSeedPacketPositionX(int theIndex);
	void							AddGraveStones(int theGridX, int theCount, MTRand& theLevelRNG);
	int								GetGraveStoneCount();
	void							ZombiesWon(Zombie* theZombie = nullptr);
	void							DrawLevel(Graphics* g);
	void							DrawShovel(Graphics* g);
	std::optional<int> UpdateZombieSpawning();
private:
	std::optional<int> UpdateZombieWaveScheduler(bool theHugeWaveReady);
public:
	void							UpdateSunSpawning();
	/*inline*/ void					ClearAdvice(AdviceType theHelpIndex);
	bool							RowCanHaveZombieType(int theRow, ZombieType theZombieType);
	/*inline*/ int					NumberZombiesInWave(int theWaveIndex);
	int								TotalZombiesHealthInWave(int theWaveIndex);
	void							DrawDebugText(Graphics* g);
	void							DrawUICoinBank(Graphics* g);
	void							FadeOutLevel();
	void							DrawFadeOut(Graphics* g);
	void							DrawIce(Graphics* g, int theGridY);
	bool							IsIceAt(int theGridX, int theGridY);
	/*inline*/ ZombieID				ZombieGetID(Zombie* theZombie);
	/*inline*/ Zombie*				ZombieGet(ZombieID theZombieID);
	[[nodiscard]] /*inline*/ Zombie*				ZombieTryToGet(ZombieID theZombieID);
	void							DrawDebugObjectRects(Graphics* g);
	void							UpdateIce();
	/*inline*/ bool					CanAddBobSled();
	int								CountUntriggerLawnMowers();

	/*inline*/ Zombie*				AddZombieInRow(ZombieType theZombieType, int theRow, int theFromWave);
	/*inline*/ Zombie*				AddZombieInRow(ZombieType theZombieType, int theRow, int theFromWave, std::int64_t spawnNs);
	/*inline*/ bool					IsPoolSquare(int theGridX, int theGridY);
	void							PickZombieWaves();
	void							StopAllZombieSounds();
	/*inline*/ bool					HasLevelAwardDropped();
	void UpdateProgressMeter(std::uint64_t theDeltaNs, std::optional<int> waveHealth = std::nullopt);
	void							DrawUIBottom(Graphics* g);
	void							DrawUITop(Graphics* g);
	Zombie*							ZombieHitTest(int theMouseX, int theMouseY);
	Zombie*							FindWhackTarget(int x, int y);
	void							KillAllPlantsInRadius(int theX, int theY, int theRadius);
	Plant*							GetPumpkinAt(int theGridX, int theGridY);
	Plant*							GetFlowerPotAt(int theGridX, int theGridY);
	static bool						CanZombieSpawnOnLevel(ZombieType theZombieType, int theLevel);
	bool							IsZombieWaveDistributionOk();
	void							PickBackground();
	void							InitZombieWaves();
	void							InitSurvivalStage();
	void							UpdateGame(std::uint64_t theDeltaNs);
	void							InitZombieWavesForLevel(int theForLevel);
	unsigned int					SeedNotRecommendedForLevel(SeedType theSeedType);
	void							DrawTopRightUI(Graphics* g);
	void							RefreshHudLayout();
	void							DrawFog(Graphics* g);
	void							UpdateFog();
	bool							HasPlanternNearPot(int col, int row);
	/*inline*/ int					LeftFogColumn();
	static /*inline*/ bool			IsZombieTypePoolOnly(ZombieType theZombieType);
	void							DropLootPiece(int thePosX, int thePosY, int theDropFactor, std::int64_t birthNs = -1);
	void							UpdateLevelEndSequence();
	unsigned GetBottomLawnMowerSlot();
	bool							CanDropLoot();
	ZombieType						GetIntroducedZombieType();
	void							PickSpecialGraveStone();
	float							GetPosYBasedOnRow(float thePosX, int theRow);
	void							NextWaveComing();
    int                             CollectBungeeTargets(std::array<std::uint16_t, MAX_GRID_SIZE_Y>& theTargetColumns);
	Sexy::Point					PlantingPixelToGrid(int theX, int theY, SeedType theSeedType);
	/*inline*/ int					PlantingPixelToGridX(int theX, int theY, SeedType theSeedType);
	/*inline*/ int					PlantingPixelToGridY(int theX, int theY, SeedType theSeedType);
	[[nodiscard]] Plant*							FindUmbrellaPlant(int theGridX, int theGridY);
	void							SetTutorialState(TutorialState theTutorialState);
	void							DoFwoosh(int theRow, std::int64_t birthNs);
	void							UpdateFwoosh();
	Plant*							SpecialPlantHitTest(int x, int y);
	void							UpdateMousePosition();
    void UpdatePointerHighlights(int x, int y);
	/*inline*/ Plant*				ToolHitTest(int theX, int theY);
	bool							CanAddGraveStoneAt(int theGridX, int theGridY);
	void							UpdateGridItems();
	/*inline*/ GridItem*			AddAGraveStone(int theGridX, int theGridY, std::int64_t birthNs = -1);
	int								GetSurvivalFlagsCompleted();
	bool							HasProgressMeter();
	void							UpdateCursor();
	void							UpdateTutorial();
	SeedType						GetSeedTypeInCursor();
	SeedType						GetSeedTypeInCursor(const CursorObject& cursor);
	/*inline*/ int					CountPlantByType(SeedType theSeedType);
	bool							HasValidCobCannonSpot();
	// 基座检查：紫卡（升级种子段 40..47）要求基础植物在场，kUpgradeBasisReqs 表
	// 烘焙检查（实现于 Board.cpp）；非紫卡
	// 短路直返 true。阳光（CanTakeSunMoney）与冷却（SeedPacket::mActive）是平级
	// 前置，地面规则在 CanPlantAt——均不在此。
	bool							Met(SeedType theSeedType);
	bool							IsValidCobCannonSpot(int theGridX, int theGridY);
	bool							IsValidCobCannonSpotHelper(int theGridX, int theGridY);
	void							MouseDownCobcannonFire(int x, int y, int theClickCount);
	int								KillAllZombiesInRadius(int theRow, int theX, int theY, int theRadius, int theRowRange, bool theBurn, int theDamageRangeFlags); // @Patoke: modified function prototype
	/*inline*/ int					GetSeedBankExtraWidth();
	bool							IsFlagWave(int theWaveNumber);
	void							DrawHouseDoorTop(Graphics* g);
	void							DrawHouseDoorBottom(Graphics* g);
	Zombie*							GetBossZombie();
	Zombie*                         FindBossBungeeOwner(ZombieID theBungeeId);
	bool							HasConveyorBeltSeedBank() const;
	/*inline*/ bool					StageHasRoof();
	void							SpawnZombiesFromPool(std::int64_t spawnNs);
	void							SpawnZombiesFromSky(std::int64_t spawnNs);
	void							PickUpTool(GameObjectType theObjectType);
	void							TutorialArrowShow(int theX, int theY);
	void							TutorialArrowRemove();
	int								CountCoinsBeingCollected();
	void							BungeeDropZombie(BungeeDropGrid* theBungeeDropGrid, ZombieType theZombieType, std::int64_t spawnNs);
	void							SetupBungeeDrop(BungeeDropGrid* theBungeeDropGrid);
	/*inline*/ void					PutZombieInWave(ZombieType theZombieType, int theWaveNumber, ZombiePicker* theZombiePicker);
	/*inline*/ void					PutInMissingZombies(int theWaveNumber, ZombiePicker* theZombiePicker);
	Rect							GetShovelButtonRect();
	void							GetZenButtonRect(GameObjectType theObjectType, Rect& theRect);
	GameObjectType                  ZenToolAt(int x, int y);
	Plant*							NewPlant(int theGridX, int theGridY, SeedType theSeedType, SeedType theImitaterType = SeedType::SEED_NONE, std::int64_t birthNs = -1);
	void							DoPlantingEffects(int theGridX, int theGridY, Plant* thePlant, std::int64_t birthNs = -1);
	bool							IsFinalSurvivalStage();
	void							SurvivalSaveScore();
	int								CountZombiesOnScreen() const { return BoardState::zombiesOnScreen; }
	void                            ExcludeFromScreenCount(Zombie& zombie);
	int								GetLiveGargantuarCount(); // @Patoke: implemented
	/*inline*/ int					GetNumWavesPerSurvivalStage();
	int								GetLevelRandSeed();
	/*inline*/ GridItem*			GetCraterAt(int theGridX, int theGridY);
	/*inline*/ GridItem*			GetGraveStoneAt(int theGridX, int theGridY);
	/*inline*/ GridItem*			GetLadderAt(int theGridX, int theGridY);
	bool                            HasLadderAt(int theGridX, int theGridY);
	/*inline*/ GridItem*			AddALadder(int theGridX, int theGridY);
	/*inline*/ GridItem*			AddACrater(int theGridX, int theGridY);
	void							InitLawnMowers();
	/*inline*/ bool					IsPlantInCursor();
	void							InvalidateLightCoverage(SeedType seed);
	/*inline*/ void					RemoveParticleByType(ParticleEffect theEffectType);
	/*inline*/ GridItem*			GetScaryPotAt(int theGridX, int theGridY);
	void							PuzzleSaveStreak();
	/*inline*/ void					ClearAdviceImmediately();
	/*inline*/ bool					IsFinalScaryPotterStage();
	/*inline*/ void					DisplayAdviceAgain(const SexyString& theAdvice, MessageStyle theMessageStyle, AdviceType theHelpIndex);
	GridItem*						GetSquirrelAt(int theGridX, int theGridY);
	GridItem*						GetZenToolAt(int theGridX, int theGridY);
	bool							IsPlantInGoldWateringCanRange(int theMouseX, int theMouseY, Plant* thePlant);
	bool							StageHasZombieWalkInFromRight();
	void							PlaceRake();
	GridItem*						GetRake();
	/*inline*/ bool					IsScaryPotterDaveTalking();
	/*inline*/ Zombie*				GetWinningZombie();
	/*inline*/ void					ResetFPSStats();
	int								CountEmptyPotsOrLilies(SeedType theSeedType);
	GridItem*						GetGridItemAt(GridItemType theGridItemType, int theGridX, int theGridY);
    unsigned OccupiedGridItemColumns(int row) const
    {
        return static_cast<unsigned>(row) < MAX_GRID_SIZE_Y ? BoardState::gridItems.mColumns[row] : 0;
    }
    unsigned OpenPortalSlot(int col, int row, int afterSlot);
    GridItem* OpenPortalAt(int col, int row, int afterSlot = -1);
    GridItem*                       GridItemAtSlot(unsigned slot);
    GridItem*                       AddGridItem(GridItemType theType, int theGridX, int theGridY);
	void                            MoveGridItem(unsigned id, int theGridX, int theGridY);
	void                            ClearGridItems();
	void                            RebuildGridItemCells();
	bool							ProgressMeterHasFlags();
	/*inline*/ bool					IsLastStandFinalStage();
	/*inline*/ int					GetNumWavesPerFlag();
	void                            AdjustUpgradePrices(SeedType type, int delta);
	int								GetCurrentPlantCost(SeedType theSeedType, SeedType theImitaterType);
	/*inline*/ bool					PlantUsesAcceleratedPricing(SeedType theSeedType);
	void							FreezeEffectsForCutscene(bool theFreeze);
	void							LoadBackgroundImages();
	bool							CanUseGameObject(GameObjectType theGameObject);
	void							SetMustacheMode(bool theEnableMustache);
	int								CountPickupByType(PickupType thePickupType);
	void							SetSuperMowerMode(bool theEnableSuperMower);
	void							DrawZenWheelBarrowButton(Graphics* g, const Rect& aButtonRect, int theOffsetY);
	void							DrawZenButtons(Graphics* g);
	/*inline*/ void					OffsetYForPlanting(int& theY, SeedType theSeedType);
	void							SetDanceMode(bool theEnableDance);
	void							SetFutureMode(bool theEnableFuture);
	void							SetPinataMode(bool theEnablePinata);
	void							SetDaisyMode(bool theEnableDaisy);
	void							SetSukhbirMode(bool theEnableSukhbir);
	bool							MouseHitTestPlant(int x, int y, HitResult* theHitResult);
	
	/*inline*/ ReanimationID			CreateRakeReanim(float theRakeX, float theRakeY);
	void							CompleteEndLevelSequenceForSaving();
	void							CompleteSurvivalStage();
	int								GetGraveStonesCount();
	/*inline*/ bool					IsSurvivalStageWithRepick();
	/*inline*/ bool					IsLastStandStageWithRepick();
	void							DoTypingCheck(KeyCode theKey);
	int								CountZombieByType(ZombieType theZombieType);
	bool							CheckForPostGameAchievements();
	static /*inline*/ bool			IsZombieTypeSpawnedOnly(ZombieType theZombieType);
};

int									GetRectOverlap(const Rect& rect1, const Rect& rect2);
bool								GetCircleRectOverlap(int theCircleX, int theCircleY, int theRadius, const Rect& theRect);



// Plant positions and torch activation are sampled during the plant pass.
class PlantCollisionPass
{
    inline static PlantCollisionPass* active = nullptr;
    PlantCollisionPass* previous = active;
    Board& board;
    // Activation is temporal. The plant cell bucket supplies the spatial lookup.
    std::uint64_t torchActivated[(PLANT_POOL_CAPACITY + 63) / 64]{};
    unsigned displacedRows = 0;
    // Horizontal bounds relative to each plant's registered column, for this pass only.
    struct RowBounds { int left = 0; int right = 100; };
    RowBounds bodyBounds[MAX_GRID_SIZE_Y];
    std::uint16_t nextPlantSlot = 0;
    bool plantsReady = false;

    // The bit owns its age for this pass. A reuse overwrites the old age.
    std::array<std::uint64_t, (PLANT_POOL_CAPACITY + 63) / 64> newborn{};
    std::uint64_t birthWords = 0;
    std::array<std::uint64_t, PLANT_POOL_CAPACITY> birthAge;
    friend void BoardState::Plants::Update(Board&, PlantCollisionPass&, const BoardState::ActorAction&, std::uint64_t);

public:
    explicit PlantCollisionPass(Board& owner) : board(owner)
    {
        active = this;
    }

    void TrackPlant(Plant& plant)
    {
        // A rolling nut is indexed by its centre. Its 80px body fits within
        // the anchor and the two neighbouring cells even at a column crossing.
        const int tolerance = plant.mWidth <= 80 ? 40 : 10;
        if (static_cast<unsigned>(plant.mRow) >= MAX_GRID_SIZE_Y ||
            static_cast<unsigned>(plant.mPlantCol) >= MAX_GRID_SIZE_X)
            return;
        const int anchor = LAWN_XMIN + 80 * plant.mPlantCol;
        if (std::abs(plant.mX - anchor) > tolerance || plant.mWidth > 120)
            displacedRows |= 1u << plant.mRow;
        if (plant.mX != anchor || plant.mSeedType == SEED_COBCANNON || plant.mWidth > 80)
        {
            auto& bounds = bodyBounds[plant.mRow];
            const auto rect = plant.GetPlantRect();
            bounds.left = std::min(bounds.left, rect.mX - anchor);
            bounds.right = std::max(bounds.right, rect.mX + rect.mWidth - anchor);
        }
    }

    void RegisterBirth(unsigned slot, std::int64_t birthNs);
    void ActivateTorchwood(Plant& plant);
    static void ForgetTorchwood(Board& owner, unsigned slot);
    std::uint16_t FirstTorchSlot() const { return nextPlantSlot; }
    Plant* NextTorchwood(int row, const Rect& box, unsigned first, int lastCol) const;
    bool UpdatingPlants() const { return !plantsReady; }
    void FinishPlants() { plantsReady = true; }

    ~PlantCollisionPass() { active = previous; }
    PlantCollisionPass(const PlantCollisionPass&) = delete;
    PlantCollisionPass& operator=(const PlantCollisionPass&) = delete;

    static constexpr int Column(int x)
    {
        return std::clamp((x + 80 - LAWN_XMIN) / 80, 0, MAX_GRID_SIZE_X + 1);
    }

    static std::uint64_t PlantCells(Board& owner, int row, const Rect& attack, int minOverlap = 0);

    static PlantCollisionPass* ForBoard(Board& owner)
    {
        return active && &active->board == &owner ? active : nullptr;
    }
};

inline bool Plant::IsDead() const
{
    return BoardState::plants.IsPending(mActorSlot);
}

inline bool Zombie::IsDead() const
{
    return BoardState::zombies.IsPending(mActorSlot);
}

#include "PlantStorage.inl"
