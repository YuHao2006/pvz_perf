#pragma once
#include "Sexy.TodLib/generated/ReanimDrawing.h"
#include <chrono>
#include <optional>
#include <span>
#include <stdexcept>
#include <algorithm>
#include "misc/SimulationTime.h"
#include "ConstEnums.h"
#include "graphics/Graphics.h"
#include "Motion.h"
#include "GameConstants.h"
#include "Sexy.TodLib/ReanimLookup.h"

using namespace Sexy;
class Board;

#define MAX_ZOMBIE_FOLLOWERS 4
#define NUM_BOBSLED_FOLLOWERS 3
#define NUM_BACKUP_DANCERS 4
#define NUM_BOSS_BUNGEES 3

enum class BungeeDrawPhase : std::uint8_t { StreetPreview, Grave, Drop, CarryingPlant, Repelled };

enum class ZombieSceneDrawSlot : std::uint8_t
{
    StreetFirst = 0,
    StreetLast = StreetFirst + 9,
    StreetBobsled,
    Chimney,
    HouseEntrance,
    Count,
    None = 0xff
};
inline constexpr int kZombieHouseEntranceRow = 2;

enum class ZombieEffectPlacement : std::uint8_t
{
    BobsledBackSeat, BobsledFirstFollower, BobsledSecondFollower, BobsledDriver,
    Lawn, Released, DiggerTunnel, LargeActor, ThrownByLargeActor, Boss
};

constexpr const int ZOMBIE_START_RANDOM_OFFSET = 40;
constexpr const int BUNGEE_ZOMBIE_HEIGHT = 3000;
constexpr const int ZOMBIE_LIMP_SPEED_FACTOR = 2;
constexpr const int POGO_BOUNCE_TIME = 80;
constexpr const int DOLPHIN_JUMP_TIME = 120;
constexpr const int JackInTheBoxZombieRadius = 115;
constexpr const int JackInTheBoxPlantRadius = 90;
constexpr const int BOBSLED_CRASH_TIME = 150;
constexpr const int ZOMBIE_BACKUP_DANCER_RISE_HEIGHT = -200;
constexpr const int BOSS_FLASH_HEALTH_FRACTION = 10;
constexpr const int TICKS_BETWEEN_EATS = 4;
constexpr const int DAMAGE_PER_EAT = TICKS_BETWEEN_EATS;
constexpr const float THOWN_ZOMBIE_GRAVITY = 0.05f;
constexpr const float CHILLED_SPEED_FACTOR = 0.4f;
constexpr const float CLIP_HEIGHT_LIMIT = -100.0f;
constexpr const float CLIP_HEIGHT_OFF = -200.0f;
const Color ZOMBIE_MINDCONTROLLED_COLOR = Color(128, 64, 192, 255);

enum ZombieAttackType
{
    ATTACKTYPE_CHEW,
    ATTACKTYPE_DRIVE_OVER,
    ATTACKTYPE_VAULT,
    ATTACKTYPE_LADDER
};

enum ZombieParts
{
    PART_BODY,
    PART_HEAD,
    PART_HEAD_EATING,
    PART_TONGUE,
    PART_ARM,
    PART_HAIR,
    PART_HEAD_YUCKY,
    PART_ARM_PICKAXE,
    PART_ARM_POLEVAULT,
    PART_ARM_LEASH,
    PART_ARM_FLAG,
    PART_POGO,
    PART_DIGGER
};

class ZombieDrawPosition
{
public:
    float                           mBodyY;
    float                           mImageOffsetX;
    float                           mImageOffsetY;
    float                           mClipHeight;
};


class Plant;
class Reanimation;
class TodParticleCluster;
class Zombie
{
public:
    float mX = 0;
    float mY = 0;
    int mWidth = 0;
    int mHeight = 0;
    int mRow = -1;
    bool mVisible = true;

    enum
    {
        ZOMBIE_WAVE_DEBUG = -1,
        ZOMBIE_WAVE_CUTSCENE = -2,
        ZOMBIE_WAVE_UI = -3,
        ZOMBIE_WAVE_WINNER = -4
    };

public:
    struct ZomBossState
    {
        Sexy::Deadline    mBossBungeeCounter{-10'000'000};
        Sexy::Deadline    mBossStompCounter{-10'000'000};
        Sexy::Deadline    mBossHeadCounter{-10'000'000};
        ZombieID mFollowerZombieID[MAX_ZOMBIE_FOLLOWERS]{ZOMBIEID_NULL, ZOMBIEID_NULL, ZOMBIEID_NULL, ZOMBIEID_NULL};
        int mTargetRow = -1;
        int mTargetCol = -1;
        int mBossMode = 0;
        ReanimationID driver = ReanimationID::REANIMATIONID_NULL;
        ReanimationID mBossFireBallReanimID = ReanimationID::REANIMATIONID_NULL;
        int mFireballRow = -1;
        bool mIsFireBall = false;
        bool boardSlotInUse = false;
    };
    struct BungeeState
    {
        int mTargetCol;
        PlantID mTargetPlantID;
        bool mHitUmbrella;
        BungeeDrawPhase mBungeeDrawPhase;
    };
	ZombieType			            mZombieType = ZOMBIE_NORMAL;                                //+0x24
	ZombiePhase			            mZombiePhase;                               //+0x28
    bool                            mGrabbedByKelp = false; // Derived from the live kelp, omitted from saves.
    bool                            mMindControlled;                            //+0xB8
    bool                            mIsEating;                                  //+0x51
    bool                            mHasHead;                                   //+0xBA
    bool                            mHasArm;                                    //+0xBB
    bool                            mHasObject;                                 //+0xBC
    bool                            mInPool;                                    //+0xBD
    bool                            mOnHighGround;                              //+0xBE
    ZombieHeight                    mZombieHeight;                              //+0x64
    // Pooled actors store their owner index. Standalone actors can borrow a
    // complete generation-tagged animation handle in this same word.
    unsigned mActorSlot = UINT32_MAX;
    void BindPoolSlot(unsigned slot) noexcept { mActorSlot = slot; }
    void BindStandaloneBody(ReanimationID id);
    ReanimationID BodyReanimID() const;
    Reanimation* BodyReanim() const;
    void ReleaseBody();
    Rect                            mZombieRect;                                //+0x8C
    Rect                            mZombieAttackRect;                          //+0x9C

    int                             mFromWave;                                  //+0x6C
	float				            mVelX;                                      //+0x34
    float                           mAltitude;                                  //+0x84
    float                           mScaleZombie;                               //+0x11C
    bool                            mBlowingAway;                               //+0xB9
    bool                            mYuckyFace;                                 //+0xBF
    bool                            mVariant;                                   //+0x50
    bool                            mDroppedLoot;                               //+0x70
    bool                            mPlayingSong;                               //+0x104
    ZombieSceneDrawSlot             mSceneDrawSlot = ZombieSceneDrawSlot::None;
    ZombieEffectPlacement           mEffectPlacement = ZombieEffectPlacement::Lawn;
    int                             mBodyMaxHealth;                             //+0xCC
    ZombieID                        mRelatedZombieID = ZOMBIEID_NULL;           //+0xF0

    Sexy::Deadline                                mPhaseCounter;                              //+0x68
    std::int64_t                             mChilledEndTimeNs;                            //+0xAC
    std::int64_t                             mButteredEndTimeNs;                           //+0xB0
    std::int64_t                             mIceTrapEndTimeNs;                            //+0xB4
    std::int64_t                             mBirthTimeNs;                                 //+0x60
    std::int64_t                             mFadeEndTimeNs;                                //+0x74
    // Bosses use these root bindings for their active ice/fire ball.
    double                          mRootOriginX = 0;
    std::uint32_t                   mRootBindingGeneration = 0;
    float                           mRootScale = 0;

    int                             mBodyHealth;                                //+0xC8
    HelmType                        mHelmType;                                  //+0xC4
    int                             mHelmHealth;                                //+0xD0
    int                             mHelmMaxHealth;                             //+0xD4
    ShieldType                      mShieldType;                                //+0xD8
    int                             mShieldHealth;                              //+0xDC
    int                             mShieldMaxHealth;                           //+0xE0
    int                             mFlyingHealth;                              //+0xE4
    std::int64_t                             mShotFlashEndTimeNs;                        //+0x54
    std::int64_t                             mShieldFlashEndTimeNs;                  //+0x58
    std::int64_t                             mShieldRecoilEndTimeNs;                       //+0x5C

    ReanimationID                   mMoweredReanimID = REANIMATIONID_NULL;                           //+0x150
    AttachmentHeads                    mAttachments;                              //+0x110
    int                             mAnimFrames;                                //+0x44
    int                             mFrame;                                     //+0x48
    std::int64_t                             mSpritePhaseNs;                               //+0x38
    long long                             mSpriteFramePeriodNs;                         //+0x40
    Sexy::Deadline                                mGroanCounter;                              //+0x3C
    // Catapults store ammunition in whole units.
    Sexy::Deadline                                mSummonCounter;                             //+0x114; Catapult uses encoded whole units as ammo, not elapsed time.
    std::int64_t                             mYuckyFaceStartTimeNs;                          //+0xC0

    float                           mVelZ;                                      //+0x120
    float                           mPendingAdditionalSpeedX = 0; // consumed within the current Update
    float                           mOriginalAnimRate;                          //+0x124
    int                             mUseLadderCol;                              //+0x7C
    int                             mLastPortalX;                               //+0x154

    enum class HitKind { Normal, Helm, Shield };
    union
    {
        ZombieID mFollowerZombieID[MAX_ZOMBIE_FOLLOWERS]{ZOMBIEID_NULL, ZOMBIEID_NULL, ZOMBIEID_NULL, ZOMBIEID_NULL};
        BungeeState mBungee;
        ZomBossState* mBoss;
        ReanimationID mLaunchedSquashID; // Only while the squash is detached from its body.
        bool mFlatTires;
        bool mDoorRegripped; // After the first bite the regripped arm moves behind the screen door.
    };

    // For flat tires, rate and startTimeNs hold initial speed and its timestamp.
    TimedLinearMotion               mVelocityX;
    TimedLinearMotion               mVelocityY;
    // Thrown imps reuse rate and startTimeNs for the vertical launch.
    TimedLinearMotion               mAltitudeMotion;

    bool IsDead() const;
    std::int64_t ImmobilizedUntil(std::int64_t now) const
    {
        return std::max(now, std::max(mIceTrapEndTimeNs, mButteredEndTimeNs));
    }
    std::int64_t StatusChangeBase(std::int64_t now) const;
    void SetImmobilization(std::int64_t base, std::int64_t iceEnd, std::int64_t butterEnd);
    void RebaseActions(std::int64_t from, std::int64_t to);

    bool HasFlatTires() const noexcept
    {
        return (mZombieType == ZOMBIE_ZAMBONI || mZombieType == ZOMBIE_CATAPULT) && mFlatTires;
    }

    Reanimation* ZombotanyHead() const;
    void RemoveLaunchedSquash();
    void PrepareAnimationsAt(std::int64_t visualNowNs, std::int64_t animationNowNs);

    void ClearTypeState() noexcept
    {
        if (mZombieType == ZOMBIE_BOSS)
        {
            if (mBoss && mBoss->boardSlotInUse)
                mBoss->boardSlotInUse = false;
            else
                delete mBoss; // Standalone preview or detached save record.
        }
        mZombieType = ZOMBIE_NORMAL;
        for (int i = 0; i < MAX_ZOMBIE_FOLLOWERS; ++i)
            mFollowerZombieID[i] = ZombieID::ZOMBIEID_NULL;
    }

    void ResetTypeState(ZombieType type, std::span<ZomBossState> slots = {})
    {
        ClearTypeState();
        if (type == ZOMBIE_BOSS)
        {
            if (slots.empty())
                mBoss = new ZomBossState{};
            else
            {
                auto slot = std::find_if(slots.begin(), slots.end(),
                    [](const auto& state) { return !state.boardSlotInUse; });
                if (slot == slots.end())
                    throw std::length_error("No free ZomBoss state");
                *slot = ZomBossState{};
                slot->boardSlotInUse = true;
                mBoss = &*slot;
            }
        }
        else if (type == ZOMBIE_BUNGEE)
            mBungee = {-1, PlantID::PLANTID_NULL, false, BungeeDrawPhase::Grave};
        else if (type == ZOMBIE_DOOR)
            mDoorRegripped = false;
        else if (type == ZOMBIE_SQUASH_HEAD)
            mLaunchedSquashID = REANIMATIONID_NULL;
        else if (type == ZOMBIE_ZAMBONI || type == ZOMBIE_CATAPULT)
            mFlatTires = false;
        mZombieType = type;
    }

    ReanimationID BossBallID() const noexcept
    {
        return mZombieType == ZOMBIE_BOSS ? mBoss->mBossFireBallReanimID : ReanimationID::REANIMATIONID_NULL;
    }

public:
    double RootPosition(const Reanimation& animation, float signedScale, const ReanimatorRootMotion* track = nullptr);
    // Pool value-initialization must clear reused state before animation setup.
    Zombie() = default;
    ~Zombie();
    Zombie(const Zombie&) = delete;
    Zombie& operator=(const Zombie&) = delete;

    void                            ZombieInitialize(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theRow, ZombieType theType, bool theVariant, Zombie* theParentZombie, int theFromWave, std::span<ZomBossState> slots = {});
    void                            Animate(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            CheckIfPreyCaught(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            EatZombie(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, Zombie* theZombie);
    void                            EatPlant(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, Plant* thePlant);
    bool                            Update(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, std::uint64_t ownerDeltaNs);
    void                            DieNoLoot(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    /*inline*/ void                 DieWithLoot(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            Draw(std::int64_t ownerNowNs, Graphics* g);
    void                            DrawBungeeCord(Graphics* g, int theOffsetX);
    void TakeDamage(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs,
                    int damage, unsigned flags);
    void TakeDamage(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs,
                    int damage, unsigned flags, HitKind kind)
    {
        if (damage <= 0)
            return;
        if (kind == HitKind::Helm)
            TakeHelmDamage(ownerNowNs, damage, flags);
        else if (kind == HitKind::Shield)
            TakeShieldDamage(ownerNowNs, visualNowNs, animationNowNs, damage, flags);
        else
            TakeDamage(ownerNowNs, visualNowNs, animationNowNs, damage, flags);
    }
    /*inline*/ void                 SetRow(int theRow);
    float                           GetPosYBasedOnRow(int theRow);
    void                            ApplyChill(std::int64_t ownerNowNs, bool theIsIceTrap);
    void                            UpdateZombieBungee(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            BungeeLanding(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    bool                            EffectedByDamage(unsigned int theDamageRangeFlags, std::optional<int> hitboxLeft = std::nullopt);
    void                            PickRandomSpeed(std::int64_t ownerNowNs);
    void                            UpdateZombiePolevaulter(std::int64_t ownerNowNs);
    void                            UpdateZombieDolphinRider(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            PickBungeeZombieTarget(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theColumn);
    [[nodiscard]] Plant*                          FindPlantTarget(ZombieAttackType theAttackType);
    void                            CheckSquish(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, ZombieAttackType theAttackType);
    void                            RiseFromGrave(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theCol, int theRow);
    void                            UpdateZombieRiseFromGrave(std::int64_t ownerNowNs);
    void                            UpdateDamageStates(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, unsigned int theDamageFlags);
    void                            UpdateZombiePool(std::int64_t ownerNowNs);
    void                            CheckForPool(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            GetDrawPos(ZombieDrawPosition& theDrawPos);
    void                            UpdateZombieHighGround(std::int64_t ownerNowNs);
    void                            CheckForHighGround();
    bool                            IsOnHighGround();
    void                            DropLoot(std::int64_t birthNs = -1);
    bool                            TrySpawnLevelAward(std::int64_t birthNs = -1);
    /*inline*/ void                 StartZombieSound();
    void                            StopZombieSound();
    void                            UpdateZombieJackInTheBox(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            UpdateZombiePosition(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    Rect                            GetZombieRect();
    // Conservative inclusive X bounds for both facings. The exact box still
    // decides hits when the two possible positions straddle the attack.
    bool MayOverlapX(int left, int right) const
    {
        const int x = static_cast<int>(mX);
        const int forward = mZombieRect.mX;
        const int reverse = mWidth - forward - mZombieRect.mWidth;
        return x + std::min(forward, reverse) <= right &&
            x + std::max(forward, reverse) + mZombieRect.mWidth >= left;
    }

    Rect                            GetHorizontalZombieRect();
    Rect                            GetZombieAttackRect();
    Rect                            GetHorizontalAttackRect();
    void                            UpdateZombieWalking(std::int64_t ownerNowNs);
    void                            UpdateZombieBobsled(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            BobsledCrash(std::int64_t ownerNowNs);
    Plant*                          IsStandingOnSpikeweed();
    void                            CheckForZombieStep(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            CountExpectedMowers() { ; }
    /*inline*/ void                 ApplyParticleAppearance(std::int64_t ownerNowNs, TodParticleCluster* aParticle);
    /*inline*/ void                 OverrideParticleScale(TodParticleCluster* aParticle);
    void                            PoolSplash(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, bool theInToPoolSound);
    void                            UpdateZombieFlyer(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, bool theAltitudeAlreadyAdvanced = false);
    void                            UpdateZombiePogo(std::int64_t ownerNowNs);
    void                            UpdateZombieNewspaper(std::int64_t ownerNowNs);
    void                            LandFlyer(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, unsigned int theDamageFlags);
    void                            UpdateZombieDigger(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    bool                            IsWalkingBackwards();
    ParticleClusterID              AddAttachedParticle(std::int64_t ownerNowNs, int thePosX, int thePosY, ParticleEffect theEffect);
    void                            PogoBreak(std::int64_t ownerNowNs, unsigned int theDamageFlags);
    void                            UpdateZombieFalling(std::int64_t ownerNowNs, float theAdditionalRate = 0);
    void                            UpdateZombieDancer(std::int64_t ownerNowNs);
    ZombieID                        SummonBackupDancer(std::int64_t ownerNowNs, int theRow, int thePosX);
    void                            SummonBackupDancers(std::int64_t ownerNowNs);
    int                             GetDancerFrame(std::int64_t ownerNowNs);
    void                            BungeeStealTarget(std::int64_t ownerNowNs);
    void                            BungeeLiftTarget(std::int64_t ownerNowNs);
    void                            UpdateYuckyFace(std::int64_t ownerNowNs);
    void                            DrawIceTrap(Graphics* g, const ZombieDrawPosition& theDrawPos, bool theFront);
    void                            HitIceTrap(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    int GetHelmDamageIndex(int health) const
    {
        if (health < mHelmMaxHealth / 3)
            return 2;
        if (health < mHelmMaxHealth * 2 / 3)
            return 1;
        return 0;
    }

    int GetHelmDamageIndex() const
    {
        return GetHelmDamageIndex(mHelmHealth);
    }

    inline int                             GetShieldDamageIndex()
    {
        if (mShieldHealth < mShieldMaxHealth / 3)
        {
            return 2;
        }

        if (mShieldHealth < mShieldMaxHealth * 2 / 3)
        {
            return 1;
        }

        return 0;
    }
    void                            DrawReanim(std::int64_t ownerNowNs, Graphics* g, const ZombieDrawPosition& theDrawPos, std::span<const ReanimRange> part = {});
    void                            UpdatePlaying(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    bool                            NeedsMoreBackupDancers();
    void                            ConvertToNormalZombie(std::int64_t ownerNowNs);
    void                            UpdateDancerWalking() { ; }
    void                            StartEating(std::int64_t ownerNowNs);
    void                            StopEating(std::int64_t ownerNowNs);
    void                            UpdateAnimSpeed(std::int64_t ownerNowNs);
    void SetBodyAppearance(ReanimLook appearance);
    void                            PlayDeathAnim(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, unsigned int theDamageFlags);
    void                            UpdateDeath(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            DrawShadow(Graphics* g);
    bool                            HasShadow();
    Reanimation*                    LoadReanim(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, ReanimationType theReanimationType);
    /*inline*/ int                  TakeFlyingDamage(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theDamage, unsigned int theDamageFlags);
    int                             TakeShieldDamage(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theDamage, unsigned int theDamageFlags);
    int                             TakeHelmDamage(std::int64_t ownerNowNs, int theDamage, unsigned int theDamageFlags);
    void                            TakeBodyDamage(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theDamage, unsigned int theDamageFlags);
    void                            DetachShield(std::int64_t ownerNowNs);
    void                            UpdateReanim(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            GetHeadPosition(float& x, float& y);
    void                            GetTrackPosition(ReanimTrackId theTrackId, float& thePosX, float& thePosY);
    void                            LoadPlainZombieReanim();
    void                            ShowDoorArms(bool theShow);
    /*inline*/ void                 PlayZombieAppearSound();
    void                            StartMindControlled();
    bool                            IsFlying();
    bool CanBeBlownAway() const { return mZombiePhase == ZombiePhase::PHASE_BALLOON_FLYING; }
    void                            DropHead(std::int64_t ownerNowNs, unsigned int theDamageFlags);
    bool                            CanTargetPlant(Plant* thePlant, ZombieAttackType theAttackType);
    void                            UpdateZombieCatapult(std::int64_t ownerNowNs);
    [[nodiscard]] Plant*                          FindCatapultTarget();
    void                            ZombieCatapultFire(Plant* thePlant, std::int64_t birthNs);
    void                            UpdateClimbingLadder(std::int64_t ownerNowNs);
    void                            UpdateZombieGargantuar(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    int                             GetBodyDamageIndex();
    void                            ApplyBurn(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            UpdateBurn(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    bool                            ZombieNotWalking(std::int64_t ownerNowNs);
    [[nodiscard]] Zombie*                         FindZombieTarget();
    [[nodiscard]] Zombie*                         FindBiteTargetInRow();
    /*inline*/ void                 PlayZombieReanim(std::int64_t ownerNowNs, ReanimAction range, ReanimLoopType theLoopType, std::chrono::nanoseconds blendDuration, float theAnimRate);
    void                            UpdateZombieBackupDancer(std::int64_t ownerNowNs);
    ZombiePhase                     GetDancerPhase(std::int64_t ownerNowNs);
    bool                            IsMovingAtChilledSpeed(std::int64_t ownerNowNs);
    void                            StartWalkAnim(std::int64_t ownerNowNs, std::chrono::nanoseconds blendDuration);
    Reanimation*                    AddAttachedReanim(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int thePosX, int thePosY, ReanimationType theReanimType);
    void                            DragUnder(std::int64_t ownerNowNs);
    static void                     SetupBodyAppearance(Reanimation* aReanim, ZombieType theZombieType);
    /*inline*/ bool                 IsOnBoard();
    int                             LegacyPlacementOrder() const;
    BoardDrawPlacement              DrawPlacement() const;
    void                            RestoreLegacyPlacementOrder(int theOrder);
    void                            DrawButter(Graphics* g);
    bool                            IsImmobilizied(std::int64_t ownerNowNs);
    void                            ApplyButter(std::int64_t ownerNowNs);
    float                           ZombieTargetLeadX(std::int64_t ownerNowNs, float theTime);
    float                           ZombieTargetLeadX(std::int64_t ownerNowNs, float theTime, int centerX);
    void                            UpdateZombieImp(std::int64_t ownerNowNs);
    void                            SquishAllInSquare(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theX, int theY, ZombieAttackType theAttackType);
    void                            RemoveIceTrap(std::int64_t ownerNowNs);
    bool                            IsBouncingPogo();
    int                             GetBobsledPosition();
    void                            DrawBobsledReanim(std::int64_t ownerNowNs, Graphics* g, const ZombieDrawPosition& theDrawPos, bool theBeforeZombie);
    void                            BobsledDie(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            BobsledBurn(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    bool                            IsBobsledTeamWithSled();
    bool                            CanBeFrozen();
    bool                            CanBeChilled();
    void                            UpdateZombieSnorkel(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            ReanimIgnoreClipRect(ReanimTrackId theTrackId, bool theIgnoreClipRect);
    void                            SetAnimRate(std::int64_t ownerNowNs, float theAnimRate);
    void                            ApplyAnimRate(Reanimation& body, std::int64_t ownerNowNs, float theAnimRate);
    /*inline*/ bool                 IsDeadOrDying();
    void                            DrawDancerReanim(std::int64_t ownerNowNs, Graphics* g);
    void                            DrawBungeeReanim(std::int64_t ownerNowNs, Graphics* g);
    bool                            HasBungeeTarget();
    void                            DrawBungeeTarget(Graphics* g);
    void                            BungeeDie(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            ZamboniDeath(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, unsigned int theDamageFlags);
    void                            CatapultDeath(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, unsigned int theDamageFlags);
    bool                            SetupDrawZombieWon(Graphics* g);
    void                            WalkIntoHouse(std::int64_t ownerNowNs);
    void                            UpdateZamboni(std::int64_t ownerNowNs);
    void                            UpdateZombieChimney();
    void                            UpdateLadder(std::int64_t ownerNowNs);
    void                            DropArm(std::int64_t ownerNowNs, unsigned int theDamageFlags);
    bool                            CanLoseBodyParts();
    void                            DropHelm(std::int64_t ownerNowNs, unsigned int theDamageFlags);
    void                            DropShield(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, unsigned int theDamageFlags);
    void                            ReanimReenableClipping();
    void                            UpdateBoss(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            BossPlayIdle(std::int64_t ownerNowNs);
    void                            BossRVLanding(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            BossStompContact(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    bool                            BossAreBungeesDone();
    void                            BossBungeeSpawn(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            BossSpawnAttack(std::int64_t ownerNowNs);
    void                            BossBungeeAttack(std::int64_t ownerNowNs);
    void                            BossRVAttack(std::int64_t ownerNowNs);
    void                            BossSpawnContact(std::int64_t ownerNowNs);
    void                            BossBungeeLeave(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            BossStompAttack(std::int64_t ownerNowNs);
    bool                            BossCanStompRow(int theRow);
    void                            BossDie(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            BossHeadAttack(std::int64_t ownerNowNs);
    void                            BossHeadSpitContact(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            BossHeadSpit(std::int64_t ownerNowNs);
    void                            UpdateBossFireball(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            BossDestroyFireball(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            BossDestroyIceballInRow(std::int64_t ownerNowNs);
    void                            DiggerLoseAxe(std::int64_t ownerNowNs);
    void                            BungeeDropZombie(std::int64_t ownerNowNs, Zombie* theDroppedZombie, int theGridX, int theGridY);
    void                            ShowYuckyFace(bool theShow);
    void                            AnimateChewSound(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            AnimateChewEffect(std::int64_t ownerNowNs);
    void                            UpdateActions(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            CheckForBoardEdge(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            UpdateYeti(std::int64_t ownerNowNs);
    void                            DrawBossPart(std::int64_t ownerNowNs, Graphics* g, BossPart theBossPart);
    void                            BossSetupReanim(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            MowDown(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            UpdateMowered(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            DropFlag(std::int64_t ownerNowNs);
    void                            DropPole();
    void                            DrawBossBackArm(std::int64_t ownerNowNs, Graphics* g, const ZombieDrawPosition& theDrawPos);
    static void                     PreloadZombieResources(ZombieType theZombieType);
    void                            BossStartDeath(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            RemoveColdEffects(std::int64_t ownerNowNs);
    void                            BossHeadSpitEffect(std::int64_t ownerNowNs);
    void                            DrawBossFireBall(Graphics* g);
    void                            UpdateZombiePeaHead(std::int64_t ownerNowNs);
    void                            UpdateZombieJalapenoHead(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            ApplyBossSmokeParticles(std::int64_t ownerNowNs, bool theEnable);
    void                            UpdateZombiquarium(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    bool                            ZombiquariumFindClosestBrain(std::int64_t ownerNowNs);
    void                            UpdateZombieGatlingHead(std::int64_t ownerNowNs);
    void                            UpdateZombieSquashHead(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    bool                            IsTanglekelpTarget();
    bool                            HasYuckyFaceImage();
    bool                            IsTangleKelpTarget();
    bool                            IsFireResistant();
    /*inline*/ void                 EnableMustache(bool theEnableMustache);
    /*inline*/ void                 EnableFuture(bool theEnableFuture);
    /*inline*/ void                 EnableDance(std::int64_t ownerNowNs);
    void                            BungeeDropPlant(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs);
    void                            RemoveButter(std::int64_t ownerNowNs);
    void                            BalloonPropellerHatSpin(bool theSpinning);
    void                            DoDaisies(std::int64_t ownerNowNs);
    static /*inline*/ bool          ZombieTypeCanGoOnHighGround(ZombieType theZombieType);
    static /*inline*/ bool          ZombieTypeCanGoInPool(ZombieType theZombieType);
    void                            SetupWaterTrack(ReanimTrackId theTrackId);
    void                            BurnRow(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theRow);
    void                            SetupReanimForLostHead();
    void                            SetupReanimForLostArm(std::int64_t ownerNowNs, unsigned int theDamageFlags);
    static /*inline*/ bool			IsZombotany(ZombieType theZombieType);

private:
    void                            FinishDeath(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, bool dropLoot);
    void                            RollMovementSpeed();
};

class ZombieDefinition
{
public:
    ZombieType                      mZombieType;
    ReanimationType                 mReanimationType;
    int                             mZombieValue;
    int                             mStartingLevel;
    int                             mFirstAllowedWave;
    int                             mPickWeight;
};

/*inline*/ ZombieDefinition&            GetZombieDefinition(ZombieType theZombieType);

