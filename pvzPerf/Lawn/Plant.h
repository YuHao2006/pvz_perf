#pragma once
#include "misc/SimulationTime.h"

#include <chrono>
#include <span>
#include "Sexy.TodLib/ObjectPool.h"
#include <string>
#include "ActorTypes.h"
#include "graphics/Graphics.h"
#include "GameConstants.h"
#include "Sexy.TodLib/ReanimLookup.h"

using namespace Sexy;
class Board;

#define MAX_MAGNET_ITEMS 5

enum PlantSubClass
{
    SUBCLASS_NORMAL = 0,
    SUBCLASS_SHOOTER = 1
};

enum PlantWeapon
{
    WEAPON_PRIMARY,
    WEAPON_SECONDARY
};

enum PlantOnBungeeState : std::uint8_t
{
    NOT_ON_BUNGEE,
    GETTING_GRABBED_BY_BUNGEE,
    RISING_WITH_BUNGEE
};

enum PlantState
{
    STATE_NOTREADY,
    STATE_READY,
    STATE_DOINGSPECIAL,
    STATE_SQUASH_LOOK,
    STATE_SQUASH_PRE_LAUNCH,
    STATE_SQUASH_RISING,
    STATE_SQUASH_FALLING,
    STATE_SQUASH_DONE_FALLING,
    STATE_GRAVEBUSTER_LANDING,
    STATE_GRAVEBUSTER_EATING,
    STATE_CHOMPER_BITING,
    STATE_CHOMPER_BITING_GOT_ONE,
    STATE_CHOMPER_BITING_MISSED,
    STATE_CHOMPER_DIGESTING,
    STATE_CHOMPER_SWALLOWING,
    STATE_POTATO_RISING,
    STATE_POTATO_ARMED,
    STATE_POTATO_MASHED,
    STATE_SPIKEWEED_ATTACKING,
    STATE_SPIKEWEED_ATTACKING_2,
    STATE_SCAREDYSHROOM_LOWERING,
    STATE_SCAREDYSHROOM_SCARED,
    STATE_SCAREDYSHROOM_RAISING,
    STATE_SUNSHROOM_SMALL,
    STATE_SUNSHROOM_GROWING,
    STATE_SUNSHROOM_BIG,
    STATE_MAGNETSHROOM_SUCKING,
    STATE_MAGNETSHROOM_CHARGING,
    STATE_BOWLING_UP,
    STATE_BOWLING_DOWN,
    STATE_CACTUS_LOW,
    STATE_CACTUS_RISING,
    STATE_CACTUS_HIGH,
    STATE_CACTUS_LOWERING,
    STATE_TANGLEKELP_GRABBING,
    STATE_COBCANNON_ARMING,
    STATE_COBCANNON_LOADING,
    STATE_COBCANNON_READY,
    STATE_COBCANNON_FIRING,
    STATE_KERNELPULT_BUTTER,
    STATE_UMBRELLA_TRIGGERED,
    STATE_UMBRELLA_REFLECTING,
    STATE_IMITATER_MORPHING,
    STATE_ZEN_GARDEN_WATERED,
    STATE_ZEN_GARDEN_NEEDY,
    STATE_ZEN_GARDEN_HAPPY,
    STATE_MARIGOLD_ENDING,
    STATE_FLOWERPOT_INVULNERABLE,
    STATE_LILYPAD_INVULNERABLE
};

// PLANT_LAYER 枚举删除（2026-10-03 单消费点普查：全库零引用死枚举）

enum PLANT_ORDER
{
    PLANT_ORDER_LILYPAD,
    PLANT_ORDER_NORMAL,
    PLANT_ORDER_PUMPKIN,
    PLANT_ORDER_FLYER,
    PLANT_ORDER_CHERRYBOMB
};

enum MagnetItemType
{
    MAGNET_ITEM_NONE,
    MAGNET_ITEM_PAIL_1,
    MAGNET_ITEM_PAIL_2,
    MAGNET_ITEM_PAIL_3,
    MAGNET_ITEM_FOOTBALL_HELMET_1,
    MAGNET_ITEM_FOOTBALL_HELMET_2,
    MAGNET_ITEM_FOOTBALL_HELMET_3,
    MAGNET_ITEM_DOOR_1,
    MAGNET_ITEM_DOOR_2,
    MAGNET_ITEM_DOOR_3,
    //MAGNET_ITEM_PROPELLER,
    MAGNET_ITEM_POGO_1,
    MAGNET_ITEM_POGO_2,
    MAGNET_ITEM_POGO_3,
    MAGNET_ITEM_JACK_IN_THE_BOX,
    MAGNET_ITEM_LADDER_1,
    MAGNET_ITEM_LADDER_2,
    MAGNET_ITEM_LADDER_3,
    MAGNET_ITEM_LADDER_PLACED,
    MAGNET_ITEM_SILVER_COIN,
    MAGNET_ITEM_GOLD_COIN,
    MAGNET_ITEM_DIAMOND,
    MAGNET_ITEM_PICK_AXE
};

class MagnetItem
{
public:
    float                   mPosX;                          //+0x0
    float                   mPosY;                          //+0x4
    float                   mDestOffsetX;                   //+0x8
    float                   mDestOffsetY;                   //+0xC
    MagnetItemType          mItemType;                      //+0x10
    // Discrete inverse-square attraction velocity, in pixels/second.
    float                   mVelocityX;
    float                   mVelocityY;
};

class Zombie;
class Reanimation;
class TodParticleCluster;

// Resolved for one plant update pass. A fresh pass starts with no upgrade selected.
struct PlantHighlight
{
    SeedType upgrade = SEED_NONE;
    SeedType base = SEED_NONE;
    PlantID glovePlantID = PLANTID_NULL;

    explicit PlantHighlight(Board& board);
};

namespace BoardState { template<unsigned N> struct PlantObjects; }

class Plant
{
    template<unsigned N> friend struct BoardState::PlantObjects;
    bool DrawsAfter(const Plant& theOther) const;
    float PrepareDraw(std::int64_t nowNs) const;

    friend class StandalonePlant;
    Plant() = default;

public:
    float mX = 0;
    float mY = 0;
    int mWidth = 0;
    int mHeight = 0;
    int mRow = -1;
    int mPlantCol = 0;
    SeedType mSeedType = SEED_NONE;
    PlantState mState{};
    int mPlantHealth = 0;
    int mPlantMaxHealth = 0;
    PlantOnBungeeState mOnBungeeState = NOT_ON_BUNGEE;
    bool mLaunchActive = false;
    bool mSquished = false;
    PlantForm mForm = PlantForm::Normal;
    unsigned mActorSlot = UINT32_MAX;
    ParticleClusterID mParticleID = PARTICLECLUSTERID_NULL;
    ReanimationID mBlinkReanimID = REANIMATIONID_NULL;
    ReanimationID mSleepingReanimID = REANIMATIONID_NULL;
    bool mIsAsleep = false;
    bool mIsOnBoard = false;
    bool mHighlighted = false;

    struct BowlingState
    {
        double mRootOriginX;
        std::uint32_t mRootBindingGeneration;
        float mRootScale;
        std::int64_t arrivalTimeNs;
    };
    static_assert(sizeof(BowlingState) == 24);
    static constexpr unsigned MagnetRunSize = MAX_MAGNET_ITEMS;
    static constexpr unsigned MagnetCapacity = 128;
    using MagnetPool = ObjectPool<MagnetCapacity, Objects<MagnetItem>::Column>;
    struct MagnetState
    {
        MagnetPool* pool;
        std::int64_t startTimeNs;
        MagnetPool::SlotIndex runID = MagnetPool::InvalidID;
    };
    static_assert(sizeof(MagnetState) <= sizeof(BowlingState));
    struct SquashState { int targetX; int startRow; ZombieID target; };
    struct CannonState
    {
        int targetX;
        int targetY;
    };
    struct PeaHeads { ReanimationID ids[3] = {REANIMATIONID_NULL, REANIMATIONID_NULL, REANIMATIONID_NULL}; };

    struct AbilityData
    {
        std::int64_t mLaunchPeriodNs = 0;
        std::int64_t mDisappearEndTimeNs = 0;
        std::int64_t mWakeUpEndTimeNs = 0;
        std::int64_t mRecentlyEatenEndTimeNs = 0;
        Sexy::Deadline mZenProductionCountdown{};
        // mSeedType selects the active member.
        union
        {
            BowlingState mBowling{};
            MagnetState mMagnet;
            SquashState mSquash;
            CannonState mCannon;
            ZombieID mKelpTarget;
            PeaHeads mHeads;
            ReanimationID mPotatoLight;
        };
    };

    struct AppearanceData
    {
        BoardDrawPlacement mDrawPlacement{BoardDrawPlacement::Stage::Screen, static_cast<std::uint8_t>(ScreenDrawPass::LawnTop), 1};
        float mShakeOffsetX = 0;
        float mShakeOffsetY = 0;
        std::int64_t mEatenFlashEndTimeNs = 0;
        std::int64_t mBeghouledFlashEndTimeNs = 0;
        SeedType mImitaterType = SEED_NONE;
        int mPottedPlantIndex = -1;
    };

    std::int64_t mNextBlinkTimeNs = 0;
    std::int64_t mShootingEndTimeNs = 0;
    std::int64_t mNextLaunchTimeNs = 0;
    std::int64_t mLaunchWindowStartNs = 0;
    Sexy::Deadline mStateCountdown{};
    std::int64_t mSpecialEndTimeNs = 0;
    AppearanceData mAppearance{};
    AbilityData mAbility{};

    ParticleClusterID& AttachedParticleID() noexcept;
    ParticleClusterID AttachedParticleID() const noexcept;
    AbilityData& Ability() noexcept;
    const AbilityData& Ability() const noexcept;
    AppearanceData& Appearance() noexcept;
    const AppearanceData& Appearance() const noexcept;
    Sexy::Deadline& StateCountdown() noexcept;
    const Sexy::Deadline& StateCountdown() const noexcept;
    std::int64_t& ShootingEndTimeNs() noexcept;
    std::int64_t ShootingEndTimeNs() const noexcept;
    std::int64_t& NextLaunchTimeNs() noexcept;
    std::int64_t NextLaunchTimeNs() const noexcept;
    std::int64_t& LaunchWindowStartNs() noexcept;
    std::int64_t LaunchWindowStartNs() const noexcept;
    std::int64_t& NextBlinkTimeNs() noexcept;
    std::int64_t NextBlinkTimeNs() const noexcept;
    std::int64_t& SpecialEndTimeNs() noexcept;
    std::int64_t SpecialEndTimeNs() const noexcept;
    bool& LaunchClockActive() noexcept;
    bool LaunchClockActive() const noexcept;

    void BindPoolSlot(unsigned slot) noexcept { mActorSlot = slot; }
    void BindStandaloneBody(ReanimationID id);
    ReanimationID BodyReanimID() const;
    Reanimation* BodyReanim() const;
    void ReleaseBody();
    bool IsDead() const;
    bool IsSquished() const;
    void SetSquished(bool squished);
    // Contact precedes the attacker's chill gate. Only a damaging tick calls ReceiveBite.
    [[nodiscard]] bool BeginBite(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void ReleaseStoredSun(int healthAfter, std::int64_t birthNs = -1) const;
    void ReceiveBite(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs,
                     int damage, bool allowNutBonus);
    bool HasDamageAppearance() const noexcept
    {
        return mSeedType == SEED_WALLNUT || mSeedType == SEED_TALLNUT ||
            mSeedType == SEED_PUMPKINSHELL || mSeedType == SEED_GARLIC;
    }
    void SyncDamageAppearance(bool emitDebris);
    void TakeDamage(int damage)
    {
        if (damage <= 0)
            return;

        if (!HasDamageAppearance())
        {
            mPlantHealth -= damage;
            return;
        }

        const int previousHealth = mPlantHealth;
        mPlantHealth -= damage;
        if (mPlantHealth <= 0)
            return;

        // A hit crossing both thresholds produces only the final stage.
        const int severe = mPlantMaxHealth / 3;
        const int threshold = mPlantHealth < severe ? severe : static_cast<int>(mPlantMaxHealth * 2u / 3);
        if (mPlantHealth < threshold && previousHealth >= threshold)
            SyncDamageAppearance(true);
    }

    static constexpr bool HasPeaHeads(SeedType type) noexcept
    {
        return type == SEED_PEASHOOTER || type == SEED_SNOWPEA || type == SEED_REPEATER ||
            type == SEED_LEFTPEATER || type == SEED_GATLINGPEA || type == SEED_THREEPEATER ||
            type == SEED_SPLITPEA;
    }

    ReanimationID HeadID(unsigned index) const noexcept
    {
        return HasPeaHeads(mSeedType) ? Ability().mHeads.ids[index] : ReanimationID::REANIMATIONID_NULL;
    }

    ReanimationID LightID() const noexcept
    {
        return mSeedType == SEED_POTATOMINE ? Ability().mPotatoLight : ReanimationID::REANIMATIONID_NULL;
    }

    static constexpr std::size_t MagnetItemCount(SeedType type) noexcept
    {
        if (type == SEED_GOLD_MAGNET)
            return MAX_MAGNET_ITEMS;
        if (type == SEED_MAGNETSHROOM)
            return 1;
        return 0;
    }

    bool IsBowlingNut() const noexcept;
    void StartBowling(Reanimation& body, float rate);
    bool UsesPaperStyle() const;
    void PrepareCutout(std::int64_t nowNs);

    // The DAT64 payload is selected by catalog ID, including stationary nuts.
    bool HasBowlingState() const noexcept
    {
        return mSeedType == SEED_WALLNUT || ActorTypes::AlwaysRolls(mSeedType);
    }

    void ReleaseMagnetItems() noexcept;

    void ClearTypeState() noexcept
    {
        if (MagnetItemCount(mSeedType))
            ReleaseMagnetItems();
        mSeedType = SEED_NONE;
        mForm = PlantForm::Normal;
        Ability().mBowling = {};
    }

    void ResetTypeState(SeedType type, MagnetPool* pool = nullptr);
    bool EnsureMagnetItems();
    std::span<MagnetItem> MagnetItems() noexcept;
    std::span<const MagnetItem> MagnetItems() const noexcept;

    ~Plant() { if (MagnetItemCount(mSeedType)) ReleaseMagnetItems(); }
    Plant(const Plant&) = delete;
    Plant& operator=(const Plant&) = delete;

    void PlantInitialize(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs,
        int theGridX, int theGridY, SeedType theSeedType, SeedType theImitaterType, MagnetPool* magnetPool = nullptr,
        PlantForm form = PlantForm::Normal);
    bool                    Update(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, std::uint64_t theLevelDeltaNs, const PlantHighlight* highlight = nullptr);
    void                    Animate(std::int64_t ownerNowNs, std::int64_t animationNowNs, std::uint64_t deltaNs);
    void                    Draw(std::int64_t ownerNowNs, Graphics* g);
    void                    DrawInCell(std::int64_t ownerNowNs, Graphics* g, Reanimation& body, Plant* backShell);
    void                    DrawSquished(std::int64_t ownerNowNs, Graphics* g);
    Plant*                  BackShellForDraw();
    Plant*                  PumpkinContents();
    static void             DrawBody(Graphics* g, Reanimation& body);
    static void             DrawBackShell(Graphics* g, Plant& shell, float x, float y);
    void                    MouseDown(int x, int y, int theClickCount);
    void                    DoSpecial(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, std::int64_t birthNs = -1);
    void                    Fire(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, Zombie* theTargetZombie, int theRow, PlantWeapon thePlantWeapon = PlantWeapon::WEAPON_PRIMARY);
private:
    void SetBodyColor(Reanimation& body, std::int64_t ownerNowNs, const PlantHighlight* highlight);
    template<bool FirstMatch>
    Zombie* QueryTargetZombie(int row, PlantWeapon weapon);

public:
    [[nodiscard]] bool HasTargetZombie(int row, PlantWeapon weapon = PlantWeapon::WEAPON_PRIMARY);
    [[nodiscard]] Zombie*                 FindTargetZombie(int theRow, PlantWeapon thePlantWeapon = PlantWeapon::WEAPON_PRIMARY);
    void                    Die(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                    UpdateProductionPlant(std::int64_t ownerNowNs, std::uint64_t deltaNs = Sexy::gUpdateIntervalNs);
    void                    UpdateShooter(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, std::int64_t shootingProcessedUntilNs = INT64_MIN);
    bool                    FindTargetAndFire(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theRow, PlantWeapon thePlantWeapon = PlantWeapon::WEAPON_PRIMARY);
    void                    LaunchThreepeater(std::int64_t ownerNowNs);
    static int              GetCost(SeedType theSeedType, SeedType theImitaterType = SeedType::SEED_NONE);
    static SexyString       GetNameString(SeedType theSeedType, SeedType theImitaterType = SeedType::SEED_NONE);
    static const SexyString& GetToolTip(SeedType theSeedType);
    static int              GetRefreshTime(SeedType theSeedType, SeedType theImitaterType = SeedType::SEED_NONE);
    static /*inline*/ bool  IsNocturnal(SeedType theSeedtype);
    static /*inline*/ bool  IsFungus(SeedType theSeedType);
    static /*inline*/ bool  IsAquatic(SeedType theSeedType);
    static /*inline*/ bool  IsFlying(SeedType theSeedtype);
    static /*inline*/ bool  IsUpgrade(SeedType theSeedtype);
    void                    UpdateAbilities(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, std::uint64_t deltaNs);
    void                    Squish(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                    DoRowAreaDamage(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theDamage, unsigned int theDamageFlags);
    int                     GetDamageRangeFlags(PlantWeapon thePlantWeapon = PlantWeapon::WEAPON_PRIMARY);
    inline Rect                    GetPlantRect()
    {
        Rect aRect;
        if (mSeedType == SeedType::SEED_TALLNUT)
        {
            aRect = Rect(mX + 10, mY, mWidth, mHeight);
        }
        else if (mSeedType == SeedType::SEED_PUMPKINSHELL)
        {
            aRect = Rect(mX, mY, mWidth - 20, mHeight);
        }
        else if (mSeedType == SeedType::SEED_COBCANNON)
        {
            aRect = Rect(mX, mY, 140, 80);
        }
        else
        {
            aRect = Rect(mX + 10, mY, mWidth - 20, mHeight);
        }

        return aRect;
    }
    Rect                    GetPlantAttackRect(PlantWeapon thePlantWeapon = PlantWeapon::WEAPON_PRIMARY);
    [[nodiscard]] Zombie*                 FindSquashTarget();
    void                    UpdateSquash(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    /*inline*/ bool         NotOnGround();
    void                    DoSquashDamage(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                    BurnRow(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theRow);
    void                    IceZombies(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                    BlowAwayFliers();
    void                    UpdateGraveBuster(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    ParticleClusterID      AddAttachedParticle(std::int64_t ownerNowNs, int thePosX, int thePosY, BoardDrawPlacement thePlacement, ParticleEffect theEffect);
    void                    GetPeaHeadOffset(std::int64_t ownerNowNs, int& theOffsetX, int& theOffsetY);
    /*inline*/ bool         MakesSun();
    static void             DrawSeedType(Graphics* g, SeedType theSeedType, SeedType theImitaterType, DrawVariation theDrawVariation, float thePosX, float thePosY);
    void                    KillAllPlantsNearDoom(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    bool                    IsOnHighGround();
    void                    UpdateTorchwood();
    void                    LaunchStarFruit(std::int64_t ownerNowNs);
    bool                    FindStarFruitTarget(std::int64_t ownerNowNs);
    void                    UpdateChomper(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                    DoBlink(std::int64_t ownerNowNs, std::int64_t animationNowNs);
    void                    UpdateBlink(std::int64_t ownerNowNs, std::int64_t animationNowNs, std::uint64_t deltaNs);
    void                    PlayBodyReanim(std::int64_t ownerNowNs, ReanimAction range, ReanimLoopType theLoopType, std::chrono::nanoseconds blendDuration, float theAnimRate);
    void                    UpdateMagnetShroom(std::int64_t ownerNowNs, std::uint64_t deltaNs = Sexy::gUpdateIntervalNs);
    std::uint8_t            MagnetItemMask() const;
    void                    DrawMagnetItems(std::int64_t ownerNowNs, Graphics* g);
    void                    DrawMagnetItems(std::int64_t ownerNowNs, Graphics* g, std::uint8_t theItems);
    void                    UpdateDoomShroom(std::int64_t activeStartNs);
    void                    UpdateIceShroom(std::int64_t activeStartNs);
    void                    UpdatePotato(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                    RefreshDrawPlacement();
    const BoardDrawPlacement& DrawPlacement() const { return Appearance().mDrawPlacement; }
    void                    SetGardenDrawPosition(int thePosition);
    int                     LegacyPlacementOrder() const { return Appearance().mDrawPlacement.LegacyOrder(); }
    void                    RestoreLegacyPlacementOrder(int theOrder) { Appearance().mDrawPlacement = BoardDrawPlacement::Decode(theOrder); }
    void                    AnimateNuts(std::int64_t ownerNowNs);
    void                    SetSleeping(std::int64_t ownerNowNs, std::int64_t animationNowNs, bool theIsAsleep);
    void                    SetBungeeState(PlantOnBungeeState state);
    void                    UpdateShooting(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, std::int64_t intervalStartNs = INT64_MIN);
    void                    DrawShadow(Graphics* g, const Reanimation* body, float theOffsetY);
    void                    UpdateScaredyShroom(std::int64_t ownerNowNs);
    int                     DistanceToClosestZombie();
    void                    UpdateSpikeweed(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                    MagnetShroomAttactItem(std::int64_t ownerNowNs, Zombie* theZombie);
    void                    UpdateSunShroom(std::int64_t ownerNowNs, std::uint64_t deltaNs = Sexy::gUpdateIntervalNs);
    void                    UpdateBowling(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, std::uint64_t deltaNs = Sexy::gUpdateIntervalNs);
    void                    UpdateBlover(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                    UpdateCactus(std::int64_t ownerNowNs);
    void                    StarFruitFire(std::int64_t birthNs);
    void                    UpdateTanglekelp(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                    UpdateReanimColor(std::int64_t ownerNowNs, const PlantHighlight* highlight = nullptr);
    static constexpr SeedType UpgradeBase(SeedType upgrade)
    {
        switch (upgrade)
        {
        case SEED_GATLINGPEA:    return SEED_REPEATER;
        case SEED_WINTERMELON:   return SEED_MELONPULT;
        case SEED_TWINSUNFLOWER: return SEED_SUNFLOWER;
        case SEED_SPIKEROCK:     return SEED_SPIKEWEED;
        case SEED_GOLD_MAGNET:   return SEED_MAGNETSHROOM;
        case SEED_GLOOMSHROOM:   return SEED_FUMESHROOM;
        case SEED_COBCANNON:     return SEED_KERNELPULT;
        case SEED_CATTAIL:       return SEED_LILYPAD;
        default:                 return SEED_NONE;
        }
    }
    bool                    IsUpgradableTo(SeedType theUpgradedType);
    bool                    IsPartOfUpgradableTo(SeedType theUpgradedType);
    void                    UpdateCobCannon(std::int64_t ownerNowNs);
    void                    CobCannonFire(std::int64_t ownerNowNs, int theTargetX, int theTargetY);
    void                    UpdateGoldMagnetShroom(std::int64_t ownerNowNs, std::uint64_t deltaNs = Sexy::gUpdateIntervalNs);
    void                    RemoveEffects();
    void                    UpdateCoffeeBean(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                    UpdateUmbrella(std::int64_t ownerNowNs);
    void                    EndBlink();
    [[nodiscard]] bool      HasGoldMagnetTarget(std::int64_t ownerNowNs) const;
    void                    SpikeweedAttack(std::int64_t ownerNowNs);
    void                    ImitaterMorph(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                    UpdateImitater(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                    UpdateBodyReanim(Reanimation& body, std::int64_t ownerNowNs, std::int64_t animationNowNs,
                                            const PlantHighlight* highlight, std::uint64_t deltaNs);
    void                    UpdateReanim(std::int64_t ownerNowNs, std::int64_t animationNowNs, const PlantHighlight* highlight = nullptr, std::uint64_t deltaNs = Sexy::gUpdateIntervalNs);
    void                    SpikeRockTakeDamage(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    bool                    IsSpiky();
    static /*inline*/ void  PreloadPlantResources(SeedType theSeedType);
    /*inline*/ bool         IsInPlay();
    void                    UpdateNeedsFood() { ; }
    void                    PlayIdleAnim(std::int64_t ownerNowNs, float theRate);
    void                    UpdateFlowerPot(std::int64_t ownerNowNs);
    void                    UpdateLilypad(std::int64_t ownerNowNs);
    void                    GoldMagnetFindTargets(std::int64_t ownerNowNs);
    bool                    IsAGoldMagnetAboutToSuck(std::int64_t ownerNowNs);
    bool                    DrawMagnetItemsOnTop();
};
static_assert(sizeof(Plant) == 216);
static_assert(sizeof(Plant::AbilityData) == 64);
static_assert(sizeof(Plant::AppearanceData) == 40);

// Detached plants have no board owner to release their type-specific resources.
class StandalonePlant final : public Plant
{
public:
    StandalonePlant() = default;
    ~StandalonePlant() { ClearTypeState(); }
};


float                       PlantDrawHeightOffset(std::int64_t ownerNowNs, Board* theBoard, Plant* thePlant, SeedType theSeedType, int theCol, int theRow);
float                       PlantFlowerPotHeightOffset(SeedType theSeedType, float theFlowerPotScale);

class PlantDefinition
{
public:
    SeedType                mSeedType;          //+0x0
    ReanimationType         mReanimationType;   //+0x8
    int                     mSeedCost;          //+0x10
    int                     mRefreshTime;       //+0x14
    PlantSubClass           mSubClass;          //+0x18
    long long                     mLaunchPeriodNs;        //+0x1C
};

/*inline*/ PlantDefinition& GetPlantDefinition(SeedType theSeedType);
