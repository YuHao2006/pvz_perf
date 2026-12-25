#include "ActorVisuals.h"
#include "Sexy.TodLib/generated/ReanimSprites.h"
#include "Plant.h"
#include <chrono>
#include <bit>
#include "Board.h"
#include "Zombie.h"
#include "Motion.h"
#include "LawnCommon.h"
#include "CatapultState.h"
#include "ZombieFlags.h"
#include "Cutscene.h"
#include "GridItem.h"
#include "LawnMower.h"
#include "Challenge.h"
#include "Projectile.h"
#include "LawnApp.h"
#include "Resources.h"
#include "System/Music.h"
#include "Widget/Almanac.h"
#include "Sexy.TodLib/TodFoley.h"
#include "Sexy.TodLib/TodDebug.h"
#include "Sexy.TodLib/TodCommon.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/generated/ReanimVariantOptions.h"
#include "Sexy.TodLib/generated/ParticleVariantId.h"
#include "Sexy.TodLib/Attachment.h"
#include "Sexy.TodLib/TodParticle.h"
#include "Sexy.TodLib/EffectSystem.h"
#include <algorithm>
#include <array>
#include <optional>
#include <stdexcept>

using namespace std::chrono_literals;

static ZombieDefinition gZombieDefs[NUM_ZOMBIE_TYPES] = {  //0x69DA80
    { ZOMBIE_NORMAL,            REANIM_ZOMBIE,              1,      1,      1,      4000 },
    { ZOMBIE_FLAG,              REANIM_ZOMBIE,              1,      1,      1,      0 },
    { ZOMBIE_TRAFFIC_CONE,      REANIM_ZOMBIE,              2,      3,      1,      4000 },
    { ZOMBIE_POLEVAULTER,       REANIM_POLEVAULTER,         2,      6,      5,      2000 },
    { ZOMBIE_PAIL,              REANIM_ZOMBIE,              4,      8,      1,      3000 },
    { ZOMBIE_NEWSPAPER,         REANIM_ZOMBIE_NEWSPAPER,    2,      11,     1,      1000 },
    { ZOMBIE_DOOR,              REANIM_ZOMBIE,              4,      13,     5,      3500 },
    { ZOMBIE_FOOTBALL,          REANIM_ZOMBIE_FOOTBALL,     7,      16,     5,      2000 },
    { ZOMBIE_DANCER,            REANIM_DANCER,              5,      18,     5,      1000 },
    { ZOMBIE_BACKUP_DANCER,     REANIM_BACKUP_DANCER,       1,      18,     1,      0 },
    { ZOMBIE_DUCKY_TUBE,        REANIM_ZOMBIE,              1,      21,     5,      0 },
    { ZOMBIE_SNORKEL,           REANIM_SNORKEL,             3,      23,     10,     2000 },
    { ZOMBIE_ZAMBONI,           REANIM_ZOMBIE_ZAMBONI,      7,      26,     10,     2000 },
    { ZOMBIE_BOBSLED,           REANIM_BOBSLED,             3,      26,     10,     2000 },
    { ZOMBIE_DOLPHIN_RIDER,     REANIM_ZOMBIE_DOLPHINRIDER, 3,      28,     10,     1500 },
    { ZOMBIE_JACK_IN_THE_BOX,   REANIM_JACKINTHEBOX,        3,      31,     10,     1000 },
    { ZOMBIE_BALLOON,           REANIM_BALLOON,             2,      33,     10,     2000 },
    { ZOMBIE_DIGGER,            REANIM_DIGGER,              4,      36,     10,     1000 },
    { ZOMBIE_POGO,              REANIM_POGO,                4,      38,     10,     1000 },
    { ZOMBIE_YETI,              REANIM_YETI,                4,      40,     1,      1 },
    { ZOMBIE_BUNGEE,            REANIM_BUNGEE,              3,      41,     10,     1000 },
    { ZOMBIE_LADDER,            REANIM_LADDER,              4,      43,     10,     1000 },
    { ZOMBIE_CATAPULT,          REANIM_CATAPULT,            5,      46,     10,     1500 },
    { ZOMBIE_GARGANTUAR,        REANIM_GARGANTUAR,          10,     48,     15,     1500 },
    { ZOMBIE_IMP,               REANIM_IMP,                 10,     48,     1,      0 },
    { ZOMBIE_BOSS,              REANIM_BOSS,                10,     50,     1,      0 },
    { ZOMBIE_PEA_HEAD,          REANIM_ZOMBIE,              1,      99,     1,      4000 },
    { ZOMBIE_WALLNUT_HEAD,      REANIM_ZOMBIE,              4,      99,     1,      3000 },
    { ZOMBIE_JALAPENO_HEAD,     REANIM_ZOMBIE,              3,      99,     10,     1000 },
    { ZOMBIE_GATLING_HEAD,      REANIM_ZOMBIE,              3,      99,     10,     2000 },
    { ZOMBIE_SQUASH_HEAD,       REANIM_ZOMBIE,              3,      99,     10,     2000 },
    { ZOMBIE_TALLNUT_HEAD,      REANIM_ZOMBIE,              4,      99,     10,     2000 },
    { ZOMBIE_REDEYE_GARGANTUAR, REANIM_GARGANTUAR,          10,     48,     15,     6000 },
};

static ZombieType gBossZombieList[] = {  //0x69DE1C
    ZombieType::ZOMBIE_TRAFFIC_CONE,
    ZombieType::ZOMBIE_PAIL,
    ZombieType::ZOMBIE_FOOTBALL,
    ZombieType::ZOMBIE_POLEVAULTER,
    ZombieType::ZOMBIE_JACK_IN_THE_BOX,
    ZombieType::ZOMBIE_LADDER,
    ZombieType::ZOMBIE_ZAMBONI,
    ZombieType::ZOMBIE_CATAPULT,
    ZombieType::ZOMBIE_POGO,
    ZombieType::ZOMBIE_NEWSPAPER,
    ZombieType::ZOMBIE_DOOR,
    ZombieType::ZOMBIE_GARGANTUAR
};

ZombieDefinition& GetZombieDefinition(ZombieType theZombieType)
{
    TOD_ASSERT(theZombieType >= 0 && theZombieType < NUM_ZOMBIE_TYPES);
    TOD_ASSERT(gZombieDefs[theZombieType].mZombieType == theZombieType);

    return gZombieDefs[theZombieType];
}

namespace
{
bool ZombieAgeCrossedPeriod(std::int64_t ageNs, std::uint64_t deltaNs, std::int64_t periodNs)
{
    const auto previous = std::max<std::int64_t>(0, ageNs-static_cast<std::int64_t>(deltaNs));
    return ageNs == 0 || ageNs / periodNs != previous / periodNs;
}
bool ZombieAgeCrossedPoint(std::int64_t ageNs, std::uint64_t deltaNs, std::int64_t pointNs)
{
    return ageNs == pointNs || (ageNs > pointNs && ageNs-static_cast<std::int64_t>(deltaNs) < pointNs);
}
}

static int ZombotanyHeadTrack(ZombieType type)
{
    switch (type)
    {
    case ZOMBIE_PEA_HEAD:
    case ZOMBIE_GATLING_HEAD:
    case ZOMBIE_SQUASH_HEAD:
        return ReanimTracks::Zombie::anim_head1;
    default:
        return ReanimTracks::Zombie::Zombie_body;
    }
}

//0x522580
// GOTY @Patoke: 0x5329A0
void Zombie::ZombieInitialize(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theRow, ZombieType theType, bool theVariant, Zombie* theParentZombie, int theFromWave, std::span<ZomBossState> slots)
{
    struct ZombieInitLocals
    {
    ZombieEffectPlacement mEffectPlacement;
    ReanimationType mBodyReanimType;
    Zombie* mParentZombie;
    int mFromWave;
    };

    // 尾部公共逻辑（原 switch 后至函数尾逐句迁移）：各槽位结尾直呼——尾部固定，
    // 无需回调传参；case 内 return 原样保留——不调即跳过尾部（=原 return 跳过
    // 的同一段）；哨兵/越界由分发点 else 直调。置于共体函数与表之前（引用者
    // 须后置）。
    static constexpr auto ZombieInitializeTail = [](std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, Zombie& z, ZombieInitLocals& lc)
    {


    if (z.IsOnBoard() && Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_ZOMBIQUARIUM)
    {
    float aAnimRate = RandRangeFloat(8.0f, 10.0f);
    z.PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_snorkle::anim_aquarium_swim, ReanimLoopType::REANIM_LOOP, 0ms, aAnimRate);

    z.mZombieHeight = ZombieHeight::HEIGHT_ZOMBIQUARIUM;
    z.mZombiePhase = ZombiePhase::PHASE_ZOMBIQUARIUM_DRIFT;
    z.mPhaseCounter.Arm(z.ImmobilizedUntil(ownerNowNs), 200);
    z.mBodyHealth = 200;
    z.mSummonCounter.Arm(z.ImmobilizedUntil(ownerNowNs), RandRangeInt(200, 400));
    }

    if (Lawn::IsLittleTroubleLevel() && (z.IsOnBoard() || lc.mFromWave == Zombie::ZOMBIE_WAVE_CUTSCENE))
    {
    z.mScaleZombie = 0.5f;
    z.mBodyHealth /= 4;
    z.mHelmHealth /= 4;
    z.mShieldHealth /= 4;
    z.mFlyingHealth /= 4;
    }

    z.UpdateAnimSpeed(ownerNowNs);
    if (z.mVariant)
    {
    z.SetBodyAppearance(ReanimLook::Tongue);
    }

    z.mHelmMaxHealth = z.mHelmHealth;
    z.mBodyMaxHealth = z.mBodyHealth;
    z.mShieldMaxHealth = z.mShieldHealth;



    z.mEffectPlacement = lc.mEffectPlacement;
    if (z.mZombieHeight == ZombieHeight::HEIGHT_ZOMBIQUARIUM)
    {
    z.mBodyMaxHealth = 300;
    }

    if (z.IsOnBoard())
    {
    z.PlayZombieAppearSound();
    z.StartZombieSound();
    }

    z.UpdateReanim(ownerNowNs, visualNowNs, animationNowNs);

    };

    static constexpr auto ZombieInitNormal = [](std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, Zombie& z, ZombieInitLocals& lc)
    {
    z.LoadPlainZombieReanim();
    ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, z, lc);
    };

    static constexpr auto ZombieInitGargantuar = [](std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, Zombie& z, ZombieInitLocals& lc)
    {
    z.mWidth = 180;
    z.mHeight = 180;
    z.mBodyHealth = 3000;
    z.mAnimFrames = 24;
    z.mSpriteFramePeriodNs = 8 * 10'000'000LL;
    { z.mX = (WIDE_BOARD_WIDTH + 45 + Rand(10)); z.mRootBindingGeneration = 0; }
    z.mZombieRect = Rect(-17, -38, 125, 154);
    z.mZombieAttackRect = Rect(-30, -38, 89, 154);
    z.mVariant = false;
    lc.mEffectPlacement = ZombieEffectPlacement::LargeActor;
    z.mHasObject = true;

    int aPoleHit = Rand(100);
    int aPoleVariant;
    if (!z.IsOnBoard() || UI::board->mLevel == 48)
    {
    aPoleVariant = 0;
    }
    else
    {
    aPoleVariant = aPoleHit < 10 ? 2 : aPoleHit < 35 ? 1 : 0;
    }

    Reanimation* aBodyReanim = Effects::ReanimationGet(z.mBodyReanimID);
    if (aPoleVariant == 2)
    {
    aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_gargantuar::Zombie_gargantuar_telephonepole, ReanimOptions::Zombie_gargantuar::Zombie_gargantuar_telephonepole::ZOMBIE_GARGANTUAR_ZOMBIE);
    }
    else if (aPoleVariant == 1)
    {
    aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_gargantuar::Zombie_gargantuar_telephonepole, ReanimOptions::Zombie_gargantuar::Zombie_gargantuar_telephonepole::ZOMBIE_GARGANTUAR_DUCKXING);
    }

    if (z.mZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR)
    {
    aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_gargantuar::anim_head1, ReanimOptions::Zombie_gargantuar::anim_head1::ZOMBIE_GARGANTUAR_HEAD_REDEYE);
    z.mBodyHealth = 6000;
    }
    ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, z, lc);
    };

    TOD_ASSERT(theType >= 0 && theType <= ZombieType::NUM_ZOMBIE_TYPES);

    mRow = theRow;
    mFromWave = theFromWave;
    mSceneDrawSlot = ZombieSceneDrawSlot::None;
    mEffectPlacement = ZombieEffectPlacement::Lawn;
    { mX = (780 + Rand(ZOMBIE_START_RANDOM_OFFSET)); mRootBindingGeneration = 0; }
    mY = (GetPosYBasedOnRow(theRow));
    mVelX = 0.0f;
    mVelZ = 0.0f;
    mWidth = 120;
    mHeight = 120;
    mFrame = 0;
    ResetTypeState(theType, slots);
    mVariant = theVariant;
    mIsEating = false;
    const auto aStatusNowNs = ownerNowNs;
    mShotFlashEndTimeNs = aStatusNowNs;
    mShieldFlashEndTimeNs = 0;
    mShieldRecoilEndTimeNs = 0;
    mChilledEndTimeNs = 0;
    mIceTrapEndTimeNs = 0;
    mButteredEndTimeNs = 0;
    mMindControlled = false;
    mGrabbedByKelp = false;
    mBlowingAway = false;
    mHasHead = true;
    mHasArm = true;
    mHasObject = false;
    mInPool = false;
    mOnHighGround = false;
    mHelmType = HelmType::HELMTYPE_NONE;
    mShieldType = ShieldType::SHIELDTYPE_NONE;
    mYuckyFace = false;
    mYuckyFaceStartTimeNs = aStatusNowNs;
    mSpritePhaseNs = 0;
    mGroanCounter.Arm(ownerNowNs, RandRangeInt(300, 400));
    mSpriteFramePeriodNs = 12 * 10'000'000LL;
    mAnimFrames = 12;
    mBirthTimeNs = aStatusNowNs;
    mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;
    mZombieHeight = ZombieHeight::HEIGHT_ZOMBIE_NORMAL;
    mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 0);
    mDroppedLoot = false;
    mRelatedZombieID = ZombieID::ZOMBIEID_NULL;
    mZombieRect = Rect(36, 0, 42, 115);
    mZombieAttackRect = Rect(50, 0, 20, 115);
    mPlayingSong = false;
    mFadeEndTimeNs = -1;
    mScaleZombie = 1.0f;
    mUseLadderCol = -1;
    mShieldHealth = 0;
    mHelmHealth = 0;
    mAltitude = 0.0f;
    mAltitudeMotion = {};
    mFlyingHealth = 0;
    mOriginalAnimRate = 0.0f;
    mAttachmentID = AttachmentID::ATTACHMENTID_NULL;
    mSummonCounter.Arm(ImmobilizedUntil(ownerNowNs), 0);
    mBodyReanimID = ReanimationID::REANIMATIONID_NULL; mRootBindingGeneration = 0;
    mMoweredReanimID = ReanimationID::REANIMATIONID_NULL;
    mLastPortalX = -1;
    if (UI::board && UI::board->IsFlagWave(mFromWave))
    {
        { mX += (40.0f); mRootBindingGeneration = 0; }
    }
    RollMovementSpeed();
    mBodyHealth = 270;

    const ZombieDefinition& aZombieDef = GetZombieDefinition(mZombieType);
    if (aZombieDef.mReanimationType != ReanimationType::REANIM_NONE)
    {
        LoadReanim(ownerNowNs, visualNowNs, animationNowNs, aZombieDef.mReanimationType);
    }

    ZombieInitLocals aInitLocals{ZombieEffectPlacement::Lawn,
        aZombieDef.mReanimationType, theParentZombie, theFromWave};
    switch (theType)
    {
    case ZombieType::ZOMBIE_NORMAL:
    case ZombieType::ZOMBIE_DUCKY_TUBE:
        ZombieInitNormal(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    case ZombieType::ZOMBIE_FLAG: {
        this->mHasObject = true;
        this->LoadPlainZombieReanim();

        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        ActorVisuals::AttachFlag(*aBodyReanim, animationNowNs);

        {
            this->mX = (WIDE_BOARD_WIDTH);
            this->mRootBindingGeneration = 0;
        }
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_TRAFFIC_CONE: {
        this->LoadPlainZombieReanim();
        this->mHelmType = HelmType::HELMTYPE_TRAFFIC_CONE;
        this->mHelmHealth = 370;
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_POLEVAULTER: {
        this->mBodyHealth = 500;
        this->mSpriteFramePeriodNs = 6 * 10'000'000LL;
        this->mZombiePhase = ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT;
        this->mHasObject = true;
        this->mVariant = false;
        {
            this->mX = (WIDE_BOARD_WIDTH + 70 + Rand(10));
            this->mRootBindingGeneration = 0;
        }
        if (this->IsOnBoard())
        {
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_polevaulter::anim_run, ReanimLoopType::REANIM_LOOP, 0ms, 0.0f);
            this->PickRandomSpeed(ownerNowNs);
        }
        if (Lawn::IsWallnutBowlingLevel())
        {
            this->mZombieAttackRect = Rect(-229, 0, 270, 115);
        }
        else
        {
            this->mZombieAttackRect = Rect(-29, 0, 70, 115);
        }
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_PAIL: {
        this->LoadPlainZombieReanim();
        this->mHelmType = HelmType::HELMTYPE_PAIL;
        this->mHelmHealth = 1100;
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_NEWSPAPER: {
        this->mZombieAttackRect = Rect(20, 0, 50, 115);
        this->mZombiePhase = ZombiePhase::PHASE_NEWSPAPER_READING;
        this->mShieldType = ShieldType::SHIELDTYPE_NEWSPAPER;
        this->mShieldHealth = 150;
        this->mVariant = false;
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_DOOR: {
        this->mShieldType = ShieldType::SHIELDTYPE_DOOR;
        this->mShieldHealth = 1100;
        this->LoadPlainZombieReanim();
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_FOOTBALL: {
        this->mZombieRect = Rect(50, 0, 57, 115);
        this->SetBodyAppearance(ReanimLook::Helmet);
        this->mHelmType = HelmType::HELMTYPE_FOOTBALL;
        this->mHelmHealth = 1400;
        this->mSpriteFramePeriodNs = 6 * 10'000'000LL;
        this->mVariant = false;
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_DANCER: {
        // @Patoke: add scaling for new assets
        this->mScaleZombie = 0.8f;
        if (!this->IsOnBoard())
        {
            // @Patoke: oops
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_disco::anim_armraise, ReanimLoopType::REANIM_LOOP, 0ms, 12.0f);
        }
        else
        {
            this->mZombiePhase = ZombiePhase::PHASE_DANCER_DANCING_IN;
            this->mVelX = 0.5f;
            this->mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 300 + Rand(12));
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_disco::anim_moonwalk, ReanimLoopType::REANIM_LOOP, 0ms, 24.0f);
        }
        this->mBodyHealth = 500;
        this->mVariant = false;
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_BACKUP_DANCER: {
        // @Patoke: add scaling for new assets
        this->mScaleZombie = 0.8f;
        if (!this->IsOnBoard())
        {
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_backup::anim_armraise, ReanimLoopType::REANIM_LOOP, 0ms, 12.0f);
        }
        this->mZombiePhase = ZombiePhase::PHASE_DANCER_DANCING_LEFT;
        this->mVariant = false;
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_SNORKEL: {
        this->mZombieRect = Rect(12, 0, 62, 115);
        this->mZombieAttackRect = Rect(-5, 0, 55, 115);
        this->SetupWaterTrack(ReanimTrackId::Zombie_snorkle_whitewater);
        this->SetupWaterTrack(ReanimTrackId::Zombie_snorkle_whitewater2);
        this->mVariant = false;
        this->mZombiePhase = ZombiePhase::PHASE_SNORKEL_WALKING;
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_ZAMBONI: {
        this->mBodyHealth = 1350;
        this->mAnimFrames = 2;
        this->mSpriteFramePeriodNs = 8 * 10'000'000LL;
        {
            this->mX = (WIDE_BOARD_WIDTH + Rand(10));
            this->mRootBindingGeneration = 0;
        }
        aInitLocals.mEffectPlacement = ZombieEffectPlacement::LargeActor;
        this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_zamboni::anim_drive, ReanimLoopType::REANIM_LOOP, 0ms, 12.0f);
        this->mZombieRect = Rect(0, -13, 153, 140);
        this->mZombieAttackRect = Rect(10, -13, 133, 140);
        this->mVariant = false;
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_BOBSLED: {
        aInitLocals.mEffectPlacement = ZombieEffectPlacement::BobsledDriver;

        if (aInitLocals.mParentZombie)
        {
            int aPosition = 0;
            while (aPosition < NUM_BOBSLED_FOLLOWERS &&
                   aInitLocals.mParentZombie->mFollowerZombieID[aPosition] != ZombieID::ZOMBIEID_NULL)
            {
                aPosition++;
            }
            TOD_ASSERT(aPosition < 3);
            aInitLocals.mParentZombie->mFollowerZombieID[aPosition] = UI::board->ZombieGetID(this);
            this->mRelatedZombieID = UI::board->ZombieGetID(aInitLocals.mParentZombie);

            {
                this->mX = ((aInitLocals.mParentZombie->mX) + (aPosition + 1) * 50);
                this->mRootBindingGeneration = 0;
            }
            if (aPosition == 0)
            {
                aInitLocals.mEffectPlacement = ZombieEffectPlacement::BobsledFirstFollower;
                this->mAltitude = 9.0f;
            }
            else if (aPosition == 1)
            {
                aInitLocals.mEffectPlacement = ZombieEffectPlacement::BobsledSecondFollower;
                this->mAltitude = -7.0f;
            }
            else
            {
                aInitLocals.mEffectPlacement = ZombieEffectPlacement::BobsledBackSeat;
                this->mAltitude = 9.0f;
            }
        }
        else
        {
            {
                this->mX = (WIDE_BOARD_WIDTH + 80);
                this->mRootBindingGeneration = 0;
            }
            this->mZombieRect = Rect(-50, 0, 275, 115);
            this->mHelmType = HelmType::HELMTYPE_BOBSLED;
            this->mHelmHealth = 300;
            this->mAltitude = -10.0f;
        }

        this->mVelX = 0.6f;
        this->mZombiePhase = ZombiePhase::PHASE_BOBSLED_SLIDING;
        this->mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 500);
        this->mVariant = false;

        if (this->mFromWave == Zombie::ZOMBIE_WAVE_CUTSCENE)
        {
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_bobsled::anim_jump, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 20.0f);
            Effects::ReanimationGet(this->mBodyReanimID)->SeekRatio(1.0f);
            this->mAltitude = 18.0f;
        }
        else if (this->IsOnBoard())
        {
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_bobsled::anim_push, ReanimLoopType::REANIM_LOOP, 0ms, 30.0f);
        }
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_DOLPHIN_RIDER: {
        this->mBodyHealth = 500;
        this->mSpriteFramePeriodNs = 6 * 10'000'000LL;
        this->mZombiePhase = ZombiePhase::PHASE_DOLPHIN_WALKING;
        this->mVariant = false;
        if (this->IsOnBoard())
        {
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_dolphinrider::anim_walkdolphin, ReanimLoopType::REANIM_LOOP, 0ms, 0.0f);
            this->PickRandomSpeed(ownerNowNs);
        }
        this->SetupWaterTrack(ReanimTrackId::Zombie_dolphinrider_whitewater);
        this->SetupWaterTrack(ReanimTrackId::Zombie_dolphinrider_dolphininwater);
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_JACK_IN_THE_BOX: {
        this->mBodyHealth = 500;
        this->mSpriteFramePeriodNs = 6 * 10'000'000LL;

        int aDistance = 450 + Rand(300);
        if (Rand(20) == 0) // 早爆的概率
        {
            aDistance /= 3;
        }
        this->mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), (int)(aDistance / this->mVelX) * ZOMBIE_LIMP_SPEED_FACTOR);
        this->mZombieAttackRect = Rect(20, 0, 50, 115);

        if (Lawn::IsScaryPotterLevel())
        {
            this->mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 10);
        }
        if (this->IsOnBoard())
        {
            this->mZombiePhase = ZombiePhase::PHASE_JACK_IN_THE_BOX_RUNNING;
        }
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_BALLOON: {
        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        aBodyReanim->SetTruncateDisappearingFramesAll(false);

        if (this->IsOnBoard())
        {
            this->mAltitude = 25.0f;
            this->mZombiePhase = ZombiePhase::PHASE_BALLOON_FLYING;
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_balloon::anim_idle, ReanimLoopType::REANIM_LOOP, 0ms, aBodyReanim->mAnimRate);
        }
        else
        {
            float aAnimRate = RandRangeFloat(8.0f, 10.0f);
            this->SetAnimRate(ownerNowNs, aAnimRate);
        }

        ActorVisuals::AttachPropeller(*aBodyReanim, animationNowNs);
        this->mFlyingHealth = 20;
        this->mZombieRect = Rect(36, 30, 42, 115);
        this->mZombieAttackRect = Rect(20, 30, 50, 115);
        this->mVariant = false;
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_DIGGER: {
        this->mHelmType = HelmType::HELMTYPE_DIGGER;
        this->mHelmHealth = 100;
        this->mVariant = false;
        this->mHasObject = true;
        this->mZombieRect = Rect(50, 0, 28, 115);

        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        aBodyReanim->SetTruncateDisappearingFramesAll(false);

        if (!this->IsOnBoard())
        {
            this->mZombiePhase = ZombiePhase::PHASE_DIGGER_CUTSCENE;
        }
        else
        {
            this->mZombiePhase = ZombiePhase::PHASE_DIGGER_TUNNELING;
            this->AddAttachedParticle(ownerNowNs, 60, 100, ParticleEffect::PARTICLE_DIGGER_TUNNEL);
            aInitLocals.mEffectPlacement = ZombieEffectPlacement::DiggerTunnel;
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_digger::anim_dig, ReanimLoopType::REANIM_LOOP_FULL_LAST_FRAME, 0ms, 12.0f);
            this->PickRandomSpeed(ownerNowNs);
        }
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_POGO: {
        this->mVariant = false;
        this->mZombiePhase = ZombiePhase::PHASE_POGO_BOUNCING;
        this->mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), Rand(POGO_BOUNCE_TIME) + 1);
        this->mHasObject = true;
        this->mBodyHealth = 500;
        this->mZombieAttackRect = Rect(10, 0, 30, 115);
        this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_pogo::anim_pogo, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 40.0f);
        Effects::ReanimationGet(this->mBodyReanimID)->SeekRatio(1.0f);
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_YETI: {
        this->mBodyHealth = 1350;
        this->mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), RandRangeInt(1500, 2000));
        this->mHasObject = true;
        this->mZombieAttackRect = Rect(20, 0, 50, 115);
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_BUNGEE: {
        this->mBodyHealth = 450;
        this->mAnimFrames = 4;
        this->mAltitude = BUNGEE_ZOMBIE_HEIGHT + RandRangeInt(0, 150);
        this->mVelX = 0.0f;

        if (this->IsOnBoard())
        {
            this->PickBungeeZombieTarget(ownerNowNs, visualNowNs, animationNowNs, -1);

            if (this->IsDead())
            {
                break;
            }

            this->mZombiePhase = ZombiePhase::PHASE_BUNGEE_DIVING;
        }
        else
        {
            this->mZombiePhase = ZombiePhase::PHASE_BUNGEE_CUTSCENE;
            this->mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), RandRangeInt(0, 200));
        }

        this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_bungi::anim_drop, ReanimLoopType::REANIM_LOOP, 0ms, 24.0f);
        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        aBodyReanim->SetTruncateDisappearingFramesAll(false);

        this->mBungee.mBungeeDrawPhase = BungeeDrawPhase::Grave;
        this->mZombieRect = Rect(-20, 22, 110, 94);
        this->mZombieAttackRect = Rect(0, 0, 0, 0);
        this->mVariant = false;
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_LADDER: {
        this->mBodyHealth = 500;
        this->mShieldHealth = 500;
        this->mShieldType = ShieldType::SHIELDTYPE_LADDER;
        this->mZombieAttackRect = Rect(10, 0, 50, 115);
        if (this->IsOnBoard())
        {
            this->mZombiePhase = ZombiePhase::PHASE_LADDER_CARRYING;
            this->StartWalkAnim(ownerNowNs, 0ms);
        }
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_CATAPULT: {
        this->mBodyHealth = 850;
        {
            this->mX = (WIDE_BOARD_WIDTH + 25 + Rand(10));
            this->mRootBindingGeneration = 0;
        }
        mSummonCounter.mEndNs = Sexy::TicksToNs(20);
        if (this->IsOnBoard())
        {
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_catapult::anim_walk, ReanimLoopType::REANIM_LOOP, 0ms, 5.5f);
        }
        else
        {
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_catapult::anim_idle, ReanimLoopType::REANIM_LOOP, 0ms, 8.0f);
        }
        this->mZombieRect = Rect(0, -13, 153, 140);
        this->mZombieAttackRect = Rect(10, -13, 133, 140);
        this->mVariant = false;
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_GARGANTUAR:
    case ZombieType::ZOMBIE_REDEYE_GARGANTUAR:
        ZombieInitGargantuar(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    case ZombieType::ZOMBIE_IMP: {
        if (!this->IsOnBoard())
        {
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_imp::anim_walk, ReanimLoopType::REANIM_LOOP, 0ms, 12.0f);
        }
        if (Lawn::IsIZombieLevel())
        {
            this->mBodyHealth = 70;
        }
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_BOSS: {
        {
            this->mX = (0.0f);
            this->mRootBindingGeneration = 0;
        }
        this->mY = (0.0f);
        this->mZombieRect = Rect(700, 80, 90, 430);
        this->mZombieAttackRect = Rect(0, 0, 0, 0);
        aInitLocals.mEffectPlacement = ZombieEffectPlacement::Boss;
        this->mBodyHealth = Lawn::IsAdventureMode() ? 40000 : 60000;
        if (this->IsOnBoard())
        {
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_boss::anim_enter, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 12.0f);
            this->mSummonCounter.Arm(ImmobilizedUntil(ownerNowNs), 500);
            this->mBoss->mBossHeadCounter.Arm(ImmobilizedUntil(ownerNowNs), 5000);
            this->mZombiePhase = ZombiePhase::PHASE_BOSS_ENTER;
        }
        else
        {
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_boss::anim_head_idle, ReanimLoopType::REANIM_LOOP, 0ms, 12.0f);
        }
        this->BossSetupReanim(ownerNowNs, visualNowNs, animationNowNs);
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_PEA_HEAD: {
        this->LoadPlainZombieReanim();
        this->SetBodyAppearance(ReanimLook::MountedHead);

        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        if (this->IsOnBoard())
        {
            aBodyReanim->SetFramesForLayer(ReanimActions::BasicZombie::anim_walk2(aBodyReanim->mReanimationType));
        }

        aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie::anim_head1, ReanimOptions::Zombie::anim_head1::BLANK);
        Reanimation* aHeadReanim = Effects::NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(),
                                                              ReanimationType::REANIM_PEASHOOTER, animationNowNs);
        aHeadReanim->PlayReanim(ReanimActions::Plant::anim_head_idle(aHeadReanim->mReanimationType), ReanimLoopType::REANIM_LOOP, 0ms, 15.0f);
        AttachEffect* aAttachEffect = aBodyReanim->AttachReanimToTrackIndex(ZombotanyHeadTrack(mZombieType), aHeadReanim, 0.0f, 0.0f);
        aBodyReanim->mFrameBasePose = 0;
        if (aAttachEffect)
            TodScaleRotateTransformMatrix(aAttachEffect->mOffset, 65.0f, -5.0f, 0.2f, -1.0f, 1.0f);

        this->mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 150);
        this->mVariant = false;
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_WALLNUT_HEAD: {
        this->LoadPlainZombieReanim();
        this->SetBodyAppearance(ReanimLook::ReplacementHead);

        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        Reanimation* aHeadReanim = Effects::NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(),
                                                              ReanimationType::REANIM_WALLNUT, animationNowNs);
        aHeadReanim->PlayReanim(ReanimActions::Common::anim_idle(aHeadReanim->mReanimationType), ReanimLoopType::REANIM_LOOP, 0ms, 15.0f);
        AttachEffect* aAttachEffect = aBodyReanim->AttachReanimToTrackIndex(ZombotanyHeadTrack(mZombieType), aHeadReanim, 0.0f, 0.0f);
        aBodyReanim->mFrameBasePose = 0;
        if (aAttachEffect)
            TodScaleRotateTransformMatrix(aAttachEffect->mOffset, 50.0f, 0.0f, 0.2f, -0.8f, 0.8f);

        this->mHelmType = HelmType::HELMTYPE_WALLNUT;
        this->mHelmHealth = 1100;
        this->mVariant = false;
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_JALAPENO_HEAD: {
        this->LoadPlainZombieReanim();
        this->SetBodyAppearance(ReanimLook::ReplacementHead);

        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        Reanimation* aHeadReanim = Effects::NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(),
                                                              ReanimationType::REANIM_JALAPENO, animationNowNs);
        aHeadReanim->PlayReanim(ReanimActions::Common::anim_idle(aHeadReanim->mReanimationType), ReanimLoopType::REANIM_LOOP, 0ms, 15.0f);
        AttachEffect* aAttachEffect = aBodyReanim->AttachReanimToTrackIndex(ZombotanyHeadTrack(mZombieType), aHeadReanim, 0.0f, 0.0f);
        aBodyReanim->mFrameBasePose = 0;
        if (aAttachEffect)
            TodScaleRotateTransformMatrix(aAttachEffect->mOffset, 55.0f, -5.0f, 0.2f, -1.0f, 1.0f);

        this->mVariant = false;
        this->mBodyHealth = 500;
        int aDistance = 275 + Rand(175);
        this->mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), (int)(aDistance / this->mVelX) * ZOMBIE_LIMP_SPEED_FACTOR);
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_GATLING_HEAD: {
        this->LoadPlainZombieReanim();
        this->SetBodyAppearance(ReanimLook::MountedHead);

        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        if (this->IsOnBoard())
        {
            aBodyReanim->SetFramesForLayer(ReanimActions::BasicZombie::anim_walk2(aBodyReanim->mReanimationType));
        }

        aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie::anim_head1, ReanimOptions::Zombie::anim_head1::BLANK);
        Reanimation* aHeadReanim = Effects::NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(),
                                                              ReanimationType::REANIM_GATLINGPEA, animationNowNs);
        aHeadReanim->PlayReanim(ReanimActions::Plant::anim_head_idle(aHeadReanim->mReanimationType), ReanimLoopType::REANIM_LOOP, 0ms, 15.0f);
        AttachEffect* aAttachEffect = aBodyReanim->AttachReanimToTrackIndex(ZombotanyHeadTrack(mZombieType), aHeadReanim, 0.0f, 0.0f);
        aBodyReanim->mFrameBasePose = 0;
        if (aAttachEffect)
            TodScaleRotateTransformMatrix(aAttachEffect->mOffset, 65.0f, -5.0f, 0.2f, -1.0f, 1.0f);

        this->mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 150);
        this->mVariant = false;
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_SQUASH_HEAD: {
        this->LoadPlainZombieReanim();
        this->SetBodyAppearance(ReanimLook::MountedHead);

        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        if (this->IsOnBoard())
        {
            aBodyReanim->SetFramesForLayer(ReanimActions::BasicZombie::anim_walk2(aBodyReanim->mReanimationType));
        }

        aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie::anim_head1, ReanimOptions::Zombie::anim_head1::BLANK);
        Reanimation* aHeadReanim = Effects::NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(),
                                                              ReanimationType::REANIM_SQUASH, animationNowNs);
        aHeadReanim->PlayReanim(ReanimActions::Common::anim_idle(aHeadReanim->mReanimationType), ReanimLoopType::REANIM_LOOP, 0ms, 15.0f);
        AttachEffect* aAttachEffect = aBodyReanim->AttachReanimToTrackIndex(ZombotanyHeadTrack(mZombieType), aHeadReanim, 0.0f, 0.0f);
        aBodyReanim->mFrameBasePose = 0;
        if (aAttachEffect)
            TodScaleRotateTransformMatrix(aAttachEffect->mOffset, 55.0f, -15.0f, 0.2f, -0.75f, 0.75f);

        this->mZombiePhase = ZombiePhase::PHASE_SQUASH_PRE_LAUNCH;
        this->mVariant = false;
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    case ZombieType::ZOMBIE_TALLNUT_HEAD: {
        this->LoadPlainZombieReanim();
        this->SetBodyAppearance(ReanimLook::ReplacementHead);

        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        Reanimation* aHeadReanim = Effects::NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(),
                                                              ReanimationType::REANIM_TALLNUT, animationNowNs);
        aHeadReanim->PlayReanim(ReanimActions::Common::anim_idle(aHeadReanim->mReanimationType), ReanimLoopType::REANIM_LOOP, 0ms, 15.0f);
        AttachEffect* aAttachEffect = aBodyReanim->AttachReanimToTrackIndex(ZombotanyHeadTrack(mZombieType), aHeadReanim, 0.0f, 0.0f);
        aBodyReanim->mFrameBasePose = 0;
        if (aAttachEffect)
            TodScaleRotateTransformMatrix(aAttachEffect->mOffset, 37.0f, 0.0f, 0.2f, -0.8f, 0.8f);

        this->mHelmType = HelmType::HELMTYPE_TALLNUT;
        this->mHelmHealth = 2200;
        this->mVariant = false;
        {
            this->mX += (30.0f);
            this->mRootBindingGeneration = 0;
        }
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
    default:
        ZombieInitializeTail(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
        break;
    }
}


//0x524040
void ActorVisuals::AttachFlag(Reanimation& body, std::int64_t now)
{
    auto* flag = Effects::NewReanimationPtr(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_FLAG, now);
    flag->PlayReanim(ReanimActions::Zombie_flagpole::Zombie_flag, REANIM_LOOP, 0ms, 15.0f);
    body.AttachReanimToTrackIndex(ReanimTracks::Zombie::Zombie_flaghand, flag, 0, 0);
    body.mFrameBasePose = 0;
}

void ActorVisuals::AttachPropeller(Reanimation& body, std::int64_t now)
{
    auto* propeller = Effects::NewReanimationPtr(0, 0, BoardDrawPlacement::BeforeBackdrop(), body.mReanimationType, now);
    propeller->SetFramesForLayer(ReanimActions::Zombie_balloon::propeller);
    propeller->ChangeLoopType(REANIM_LOOP_FULL_LAST_FRAME);
    propeller->AttachToAnotherReanimation(&body, ReanimTracks::Zombie_balloon::hat);
}

void Zombie::SetupBodyAppearance(Reanimation* animation, ZombieType type)
{
    animation->ApplyLook(ReanimLook::Plain);
    switch (type)
    {
    case ZOMBIE_DOOR: animation->ApplyLook(ReanimLook::CarryingDoor); break;
    case ZOMBIE_FLAG: animation->ApplyLook(ReanimLook::Flag); break;
    case ZOMBIE_TRAFFIC_CONE: animation->ApplyLook(ReanimLook::Cone); break;
    case ZOMBIE_PAIL: animation->ApplyLook(ReanimLook::Bucket); break;
    case ZOMBIE_DUCKY_TUBE: animation->ApplyLook(ReanimLook::Tube); break;
    default: break;
    }
}

//0x524210
void Zombie::ShowDoorArms(bool holding)
{
    if (auto* body = Effects::ReanimationTryToGet(mBodyReanimID))
    {
        body->ApplyLook(holding ? ReanimLook::CarryingDoor : ReanimLook::FreeHands);
        if (!mHasArm)
            body->ApplyLook(ReanimLook::LostArm);
    }
}

//0x524280
void Zombie::ReanimIgnoreClipRect(ReanimTrackId theTrackId, bool theIgnoreClipRect)
{
    Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
    if (aBodyReanim == nullptr)
        return;

    // 同名（同枚举）轨道全部设置，与原 stricmp 全扫语义一致。
    for (int i = 0; i < aBodyReanim->Definition()->mTracks.count; i++)
    {
        if (aBodyReanim->GetTrackId(i) == theTrackId)
        {
            aBodyReanim->Tracks()[i].mIgnoreClipRect = theIgnoreClipRect;
        }
    }
}

//0x524310
void Zombie::ReanimReenableClipping()
{
    Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
    if (aBodyReanim == nullptr)
        return;

    for (int i = 0; i < aBodyReanim->Definition()->mTracks.count; i++)
    {
        aBodyReanim->Tracks()[i].mIgnoreClipRect = false;
    }
}

//0x524370
void Zombie::LoadPlainZombieReanim()
{
    mZombieAttackRect = Rect(20, 0, 50, 115);
    Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
    if (aBodyReanim == nullptr)
        return;

    SetupBodyAppearance(aBodyReanim, mZombieType);
    if (UI::board)
    {
        EnableMustache(UI::board->mMustacheMode);
        EnableFuture(UI::board->mFutureMode);
    }

    if ((UI::board && UI::board->mPlantRow[mRow] == PlantRowType::PLANTROW_POOL) || mZombieType == ZombieType::ZOMBIE_DUCKY_TUBE)
    {
        aBodyReanim->ApplyLook(ReanimLook::Tube);
        ReanimIgnoreClipRect(ReanimTrackId::Zombie_duckytube, true);
        ReanimIgnoreClipRect(ReanimTrackId::Zombie_outerarm_hand, true);
        ReanimIgnoreClipRect(ReanimTrackId::None /* Zombie_innerarm3 不在映射表：原版回退轨道 0 */, true);
        SetupWaterTrack(ReanimTrackId::Zombie_whitewater);
        SetupWaterTrack(ReanimTrackId::Zombie_whitewater2);
    }
}

void ActorVisuals::StartZombieIdle(Reanimation& body)
{
    const auto type = body.mReanimationType;
    if (const auto alternate = ReanimActions::BasicZombie::anim_idle2(type); Rand(4) > 0 && alternate.Valid())
        body.PlayReanim(alternate, REANIM_LOOP, 0ms, RandRangeFloat(12.0f, 24.0f));
    else if (const auto idle = ReanimActions::Common::anim_idle(type); idle.Valid())
        body.PlayReanim(idle, REANIM_LOOP, 0ms, RandRangeFloat(12.0f, 18.0f));
    body.SeekRatio(RandRangeFloat(0.0f, 0.99f));
}

//0x524470
Reanimation* Zombie::LoadReanim(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, ReanimationType theReanimationType)
{
    Reanimation* aBodyReanim = Effects::NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), theReanimationType, animationNowNs);
    mBodyReanimID = Effects::ReanimationGetID(aBodyReanim); mRootBindingGeneration = 0;
    aBodyReanim->ChangeLoopType(ReanimLoopType::REANIM_LOOP);

    if (!IsOnBoard())
    {
        ActorVisuals::StartZombieIdle(*aBodyReanim);
    }
    else
    {
        StartWalkAnim(ownerNowNs, 0ms);
    }

    if (IsOnBoard())
    {
        if (const auto* track = aBodyReanim->RootTrack())
            mX = CheckedPosition(RootPosition(*aBodyReanim, IsWalkingBackwards() ? mScaleZombie : -mScaleZombie, track));
    }
    return aBodyReanim;
}

//0x5246A0
void Zombie::PickBungeeZombieTarget(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theColumn)
{
    std::array<std::uint16_t, MAX_GRID_SIZE_Y> aTargetColumns{};
    const int aTargetedSunFlowers = UI::board->CollectBungeeTargets(aTargetColumns);
    const bool aAllowSunFlowerTarget = aTargetedSunFlowers != UI::board->CountSunFlowers() - 1;

    TodWeightedGridArray aPicks[MAX_GRID_SIZE_X * MAX_GRID_SIZE_Y];
    int aPickCount = 0;

    for (int x = 0; x < MAX_GRID_SIZE_X; x++)
    {
        if (theColumn == -1 || theColumn == x)  // 限制仅能在 theColumn 列寻找目标，除非 theColumn 为 -1
        {
            for (int y = 0; y < MAX_GRID_SIZE_Y; y++)
            {
                int aWeight = 1;
                if ((aTargetColumns[y] & (1u << x)) || UI::board->GetGraveStoneAt(x, y) ||
                    UI::board->mGridSquareType[x][y] == GridSquareType::GRIDSQUARE_DIRT)
                {
                    continue;
                }

                Plant* aPlant = UI::board->GetTopPlantAt(x, y, PlantPriority::TOPPLANT_BUNGEE_ORDER);
                if (aPlant)
                {
                    if (!aAllowSunFlowerTarget && aPlant->MakesSun())
                    {
                        continue;
                    }

                    if (aPlant->mSeedType == SeedType::SEED_GRAVEBUSTER || aPlant->mSeedType == SeedType::SEED_COBCANNON)
                    {
                        continue;
                    }

                    aWeight = 10000;
                }

                aPicks[aPickCount].mX = x;
                aPicks[aPickCount].mY = y;
                aPicks[aPickCount].mWeight = aWeight;
                aPickCount++;
            }
        }
    }

    if (aPickCount == 0)
    {
        DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);
        return;
    }

    TodWeightedGridArray* aGrid = TodPickFromWeightedGridArray(aPicks, aPickCount);
    mBungee.mTargetCol = aGrid->mX;
    SetRow(aGrid->mY);
    { mX = (UI::board->GridToPixelX(mBungee.mTargetCol, mRow)); mRootBindingGeneration = 0; }
    mY = (GetPosYBasedOnRow(mRow));
}

//0x524970
void Zombie::BungeeDropZombie(std::int64_t ownerNowNs, Zombie* theDroppedZombie, int theGridX, int theGridY)
{
    mBungee.mTargetCol = theGridX;
    SetRow(theGridY);
    { mX = (UI::board->GridToPixelX(mBungee.mTargetCol, mRow)); mRootBindingGeneration = 0; }
    mY = (GetPosYBasedOnRow(mRow));
    PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_bungi::anim_raise, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 36.0f);
    mRelatedZombieID = UI::board->ZombieGetID(theDroppedZombie);

    { theDroppedZombie->mX = ((mX) - 15.0f); theDroppedZombie->mRootBindingGeneration = 0; }
    theDroppedZombie->SetRow(theGridY);
    theDroppedZombie->mY = (GetPosYBasedOnRow(theGridY));
    theDroppedZombie->mZombieHeight = ZombieHeight::HEIGHT_GETTING_BUNGEE_DROPPED;
    theDroppedZombie->PlayZombieReanim(ownerNowNs, ReanimActions::Common::anim_idle(GetZombieDefinition(theDroppedZombie->mZombieType).mReanimationType), ReanimLoopType::REANIM_LOOP, 0ms, 0.0f);
    theDroppedZombie->mEffectPlacement = ZombieEffectPlacement::Released;
}

//0x524A70
// GOTY @Patoke: 0x535110
void Zombie::PickRandomSpeed(std::int64_t ownerNowNs)
{
    RollMovementSpeed();
    UpdateAnimSpeed(ownerNowNs);
}

void Zombie::RollMovementSpeed()
{
    // GOTY 1073 gives a surfaced snorkel zombie a deterministic post-eating
    // pool speed.  It does not apply this branch to dolphin riders.
    if (mZombiePhase == ZombiePhase::PHASE_SNORKEL_WALKING_IN_POOL)
    {
        mVelX = 0.3f;
    }
    else if (mZombiePhase == ZombiePhase::PHASE_DIGGER_WALKING)
    {
        if (Lawn::IsIZombieLevel())
        {
            mVelX = 0.23f;
        }
        else
        {
            mVelX = 0.12f;
        }
    }
    else if (mZombieType == ZombieType::ZOMBIE_IMP && Lawn::IsIZombieLevel())
    {
        mVelX = 0.9f;
    }
    else if (mZombiePhase == ZombiePhase::PHASE_YETI_RUNNING)
    {
        mVelX = 0.8f;
    }
    else if (mZombieType == ZombieType::ZOMBIE_YETI)
    {
        mVelX = 0.4f;
    }
    else if (mZombieType == ZombieType::ZOMBIE_DANCER || mZombieType == ZombieType::ZOMBIE_BACKUP_DANCER ||
        mZombieType == ZombieType::ZOMBIE_POGO || mZombieType == ZombieType::ZOMBIE_FLAG)
    {
        mVelX = 0.45f;
    }
    else if (mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING || mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT ||
        mZombieType == ZombieType::ZOMBIE_FOOTBALL || mZombieType == ZombieType::ZOMBIE_SNORKEL || mZombieType == ZombieType::ZOMBIE_JACK_IN_THE_BOX)
    {
        mVelX = RandRangeFloat(0.66f, 0.68f);
    }
    else if (mZombiePhase == ZombiePhase::PHASE_LADDER_CARRYING || mZombieType == ZombieType::ZOMBIE_SQUASH_HEAD)
    {
        mVelX = RandRangeFloat(0.79f, 0.81f);
    }
    else if (mZombiePhase == ZombiePhase::PHASE_NEWSPAPER_MAD || mZombiePhase == ZombiePhase::PHASE_DOLPHIN_WALKING ||
        mZombiePhase == ZombiePhase::PHASE_DOLPHIN_WALKING_WITHOUT_DOLPHIN)
    {
        mVelX = RandRangeFloat(0.89f, 0.91f);
    }
    else
    {
        mVelX = RandRangeFloat(0.23f, 0.37f);
        if (mVelX < 0.3f)
        {
            mSpriteFramePeriodNs = 12 * 10'000'000LL;
        }
        else
        {
            mSpriteFramePeriodNs = 15 * 10'000'000LL;
        }
    }
}

//0x524C70
void Zombie::BungeeStealTarget(std::int64_t ownerNowNs)
{
    PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_bungi::anim_grab, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 24.0f);

    Plant* aPlant = UI::board->GetTopPlantAt(mBungee.mTargetCol, mRow, PlantPriority::TOPPLANT_BUNGEE_ORDER);
    if (aPlant && !aPlant->NotOnGround())
    {
        TOD_ASSERT(aPlant->mSeedType != SeedType::SEED_GRAVEBUSTER);

        if (aPlant->mSeedType != SeedType::SEED_COBCANNON && aPlant->mSeedType != SeedType::SEED_GRAVEBUSTER)
        {
            mBungee.mTargetPlantID = (PlantID)BoardState::plants.DataArrayGetID(aPlant);
            aPlant->mOnBungeeState = PlantOnBungeeState::GETTING_GRABBED_BY_BUNGEE;
            mBungee.mBungeeDrawPhase = BungeeDrawPhase::CarryingPlant;
        }
    }
}

//0x524D70
void Zombie::BungeeLiftTarget(std::int64_t ownerNowNs)
{
    PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_bungi::anim_raise, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 36.0f);

    Plant* aPlant = BoardState::plants.DataArrayTryToGet((unsigned int)mBungee.mTargetPlantID);
    if (aPlant == nullptr)
        return;

#ifdef DO_FIX_BUGS
    Zombie* aZombie = nullptr;
    for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::zombies.IsAllocated(poolSlot))
            continue;
        aZombie = &BoardState::zombies[poolSlot];
        if (UI::board->IsZombieDeadAt(poolSlot)) continue;
        if (aZombie->mZombieType == ZombieType::ZOMBIE_BUNGEE && aZombie != this && aZombie->mBungee.mTargetPlantID == mBungee.mTargetPlantID)
        {
            aZombie->mBungee.mTargetPlantID = PlantID::PLANTID_NULL;  // 修复类似于 IZ 蹦极刷阳光的 Bug
        }
    }
#endif

    aPlant->mOnBungeeState = PlantOnBungeeState::RISING_WITH_BUNGEE;
    UI::board->InvalidateLightCoverage(aPlant->mSeedType);
    Lawn::PlayFoley(FoleyType::FOLEY_FLOOP);

    Reanimation* aPlantReanim = Effects::ReanimationTryToGet(aPlant->mBodyReanimID);
    if (aPlantReanim)
    {

        aPlantReanim->ApplyRate(0.1f);
    }

    if (aPlant->mSeedType == SeedType::SEED_CATTAIL && UI::board->GetTopPlantAt(mBungee.mTargetCol, mRow, PlantPriority::TOPPLANT_ONLY_PUMPKIN))
    {
        UI::board->NewPlant(mBungee.mTargetCol, mRow, SEED_LILYPAD, SEED_NONE, ownerNowNs);
    }

    if (Lawn::IsIZombieLevel())
    {
        UI::board->mChallenge->IZombiePlantDropRemainingSun(aPlant, 0, ownerNowNs);
    }
}

//0x524EF0
void Zombie::BungeeLanding(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (mZombiePhase == ZombiePhase::PHASE_BUNGEE_DIVING && mAltitude < 1500.0f && !Lawn::IsFinalBossLevel())
    {
        Lawn::PlayFoley(FoleyType::FOLEY_BUNGEE_SCREAM);
        mZombiePhase = ZombiePhase::PHASE_BUNGEE_DIVING_SCREAMING;
    }

    if (mAltitude > 40.0f)
        return;

    Plant* aPlant = UI::board->FindUmbrellaPlant(mBungee.mTargetCol, mRow);
    if (aPlant)
    {
        Lawn::PlaySample(SOUND_BOING);
        Lawn::PlayFoley(FoleyType::FOLEY_UMBRELLA);

        aPlant->DoSpecial(ownerNowNs, visualNowNs, animationNowNs);

        mZombiePhase = ZombiePhase::PHASE_BUNGEE_RISING;
        mBungee.mHitUmbrella = true;
        mBungee.mBungeeDrawPhase = BungeeDrawPhase::Repelled;

        return;
    }

    if (mAltitude > 0.0f)
        return;

    mAltitude = 0.0f;
    Zombie* aZombie = UI::board->ZombieTryToGet(mRelatedZombieID);
    if (aZombie)  // 存在关联的僵尸时，释放空投的僵尸
    {
        aZombie->mZombieHeight = ZombieHeight::HEIGHT_ZOMBIE_NORMAL;
        aZombie->StartWalkAnim(ownerNowNs, 0ms);

        mRelatedZombieID = ZombieID::ZOMBIEID_NULL;
        mZombiePhase = ZombiePhase::PHASE_BUNGEE_RISING;
        PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_bungi::anim_raise, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 36.0f);
    }
    else  // 不存在关联的僵尸时，开始偷取植物
    {
        mZombiePhase = ZombiePhase::PHASE_BUNGEE_AT_BOTTOM;
        mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 300);
        PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_bungi::anim_idle, ReanimLoopType::REANIM_LOOP, 50ms, 24.0f);
        Effects::ReanimationGet(mBodyReanimID)->SeekRatio(0.5f);
    }
}

//0x525180
void Zombie::UpdateZombieBungee(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (IsDeadOrDying() || IsImmobilizied(ownerNowNs))
        return;

    static constexpr auto kBungeeDiving = [](std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, Zombie& z)
    {
        float aOldAltitude = z.mAltitude;
        AdvanceVelocity(z.mAltitude, -8.0f, Sexy::gUpdateIntervalNs, ownerNowNs, z.mAltitudeMotion);
        if (z.mAltitude <= BUNGEE_ZOMBIE_HEIGHT - 404.0f && aOldAltitude > BUNGEE_ZOMBIE_HEIGHT - 404.0f && z.mRelatedZombieID == ZombieID::ZOMBIEID_NULL)
        {
            Lawn::PlayFoley(FoleyType::FOLEY_GRASSSTEP);  // 靶子扎地的音效
        }

        z.BungeeLanding(ownerNowNs, visualNowNs, animationNowNs);
    };

    switch (mZombiePhase)
    {
    case ZombiePhase::PHASE_BUNGEE_DIVING:
    case ZombiePhase::PHASE_BUNGEE_DIVING_SCREAMING:
        kBungeeDiving(ownerNowNs, visualNowNs, animationNowNs, *this);
        break;
    case ZombiePhase::PHASE_BUNGEE_AT_BOTTOM: {
        if (this->mPhaseCounter.Due(ownerNowNs))
        {
            const auto grabNs = ScheduledTimeNs(ownerNowNs, mPhaseCounter.mEndNs);
            BungeeStealTarget(ownerNowNs);
            mZombiePhase = PHASE_BUNGEE_GRABBING;
            auto* body = Effects::ReanimationGet(mBodyReanimID);
            body->RebaseTime(grabNs);
            mPhaseCounter.mEndNs = Sexy::Deadline::Add(grabNs, body->mPeriodNs);
        }
        break;
    }
    case ZombiePhase::PHASE_BUNGEE_GRABBING: {
        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        if (aBodyReanim->mLoopCount > 0)
        {
            const auto liftNs = mPhaseCounter.mEndNs > 0 ? std::min(mPhaseCounter.mEndNs, ownerNowNs) : ownerNowNs;
            BungeeLiftTarget(liftNs);
            this->mZombiePhase = ZombiePhase::PHASE_BUNGEE_RISING;
        }
        break;
    }
    case ZombiePhase::PHASE_BUNGEE_RISING: {
        AdvanceVelocity(this->mAltitude, 8.0f, Sexy::gUpdateIntervalNs, ownerNowNs, this->mAltitudeMotion);
        if (this->mAltitude >= 600.0f)
        {
            this->DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);
        }
        break;
    }
    case ZombiePhase::PHASE_BUNGEE_CUTSCENE: {
        this->mAltitude = TodAnimateCurveNs(2'000'000'000, 0, this->mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)), 40, 0, Curves::SinWave);
        if (this->mPhaseCounter.Due(ownerNowNs))
        {
            this->mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 200);
        }
        break;
    }
    default:
        break;
    }

}

//0x525350
void Zombie::PogoBreak(std::int64_t ownerNowNs, unsigned int theDamageFlags)
{
    if (!mHasObject)
        return;

    if (!TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_DOESNT_LEAVE_BODY))
    {
        //ZombieDrawPosition aDrawPos;
        //GetDrawPos(aDrawPos);

        float aPosX, aPosY;
        GetTrackPosition(ReanimTrackId::Zombie_pogo_stick, aPosX, aPosY);
        auto* aParticle = Effects::ParticleTryToGet(Effects::AddTodParticle(aPosX, aPosY + 30.0f, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_ZOMBIE_POGO, ownerNowNs));
        OverrideParticleScale(aParticle);
    }

    TOD_ASSERT(mZombiePhase != ZombiePhase::PHASE_ZOMBIE_DYING && mZombiePhase != ZombiePhase::PHASE_ZOMBIE_BURNED && !IsDead());

    mZombieHeight = ZombieHeight::HEIGHT_FALLING;
    mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;
    StartWalkAnim(ownerNowNs, 0ms);
    mZombieRect = Rect(36, 17, 42, 115);
    mZombieAttackRect = Rect(20, 17, 50, 115);
    mShieldHealth = 0;
    mShieldType = ShieldType::SHIELDTYPE_NONE;
    mHasObject = false;
}

//0x525460
bool Zombie::IsBouncingPogo()
{
    return mZombiePhase >= ZombiePhase::PHASE_POGO_BOUNCING && mZombiePhase <= ZombiePhase::PHASE_POGO_FORWARD_BOUNCE_2; // 上界收紧：BOUNCE_7+ 不可达
}

//0x525480
void Zombie::UpdateZombiePogo(std::int64_t ownerNowNs)
{
    if (IsDeadOrDying() || IsImmobilizied(ownerNowNs) || !IsBouncingPogo() || mZombieHeight == ZombieHeight::HEIGHT_IN_TO_CHIMNEY)
        return;

    float aHeight = 40.0f;
    if (mZombiePhase == ZombiePhase::PHASE_POGO_HIGH_BOUNCE_1) // 上界收紧：HIGH_BOUNCE_2+ 不可达（仅 1 被赋值）
    {
        aHeight = 50.0f + 20.0f * (mZombiePhase - ZombiePhase::PHASE_POGO_HIGH_BOUNCE_1);
    }
    else if (mZombiePhase == ZombiePhase::PHASE_POGO_FORWARD_BOUNCE_2)
    {
        aHeight = 90.0f;
    }
    // FORWARD_BOUNCE_7 分支已删（不可达）
    mAltitude = TodAnimateCurveNs(POGO_BOUNCE_TIME * 10'000'000LL, 0, mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)), 9.0f, aHeight + 9.0f, Curves::BounceSlowMiddle);
    mFrame = ClampInt(3 - mAltitude / 3, 0, 3);

    if (mPhaseCounter.Crossed(ownerNowNs, 7))
    {
        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        aBodyReanim->SeekRatio(0.0f);

        aBodyReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);
    }
    if (IsOnBoard() && mPhaseCounter.Crossed(ownerNowNs, 5))
    {
        Lawn::PlayFoley(FoleyType::FOLEY_POGO_ZOMBIE);
    }

    if (mZombieHeight == ZombieHeight::HEIGHT_UP_TO_HIGH_GROUND)
    {
        mAltitude += HIGH_GROUND_HEIGHT;
        mZombieHeight = ZombieHeight::HEIGHT_ZOMBIE_NORMAL;
    }
    else if (mZombieHeight == ZombieHeight::HEIGHT_DOWN_OFF_HIGH_GROUND)
    {
        mOnHighGround = false;
        mZombieHeight = ZombieHeight::HEIGHT_ZOMBIE_NORMAL;
    }
    else if (mOnHighGround)
    {
        mAltitude += HIGH_GROUND_HEIGHT;
    }

    if (mZombiePhase == ZombiePhase::PHASE_POGO_FORWARD_BOUNCE_2 && mPhaseCounter.Crossed(ownerNowNs, 70))
    {
        Plant* aPlant = FindPlantTarget(ZombieAttackType::ATTACKTYPE_VAULT);
        if (aPlant && aPlant->mSeedType == SeedType::SEED_TALLNUT)
        {
            Lawn::PlayFoley(FoleyType::FOLEY_BONK);
            Effects::AddTodParticle((aPlant->mX) + 60, (aPlant->mY) - 20, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_TALL_NUT_BLOCK, ownerNowNs);

            mShieldType = ShieldType::SHIELDTYPE_NONE;
            PogoBreak(ownerNowNs, 0U);
            return;
        }
    }

    if (mPhaseCounter.Pending(ownerNowNs))
        return;

    Plant* aPlant = nullptr;
    if (IsOnBoard())
    {
        aPlant = FindPlantTarget(ZombieAttackType::ATTACKTYPE_VAULT);
    }
    if (aPlant == nullptr)
    {
        mZombiePhase = ZombiePhase::PHASE_POGO_BOUNCING;

        PickRandomSpeed(ownerNowNs);
        mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), POGO_BOUNCE_TIME);
        return;
    }

    if (mZombiePhase == ZombiePhase::PHASE_POGO_HIGH_BOUNCE_1)
    {
        mZombiePhase = ZombiePhase::PHASE_POGO_FORWARD_BOUNCE_2;
        mVelX = ((mX) - (aPlant->mX) + 60) / (float)POGO_BOUNCE_TIME;  // 速度 = 跳跃距离 / 跳跃时间
        mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), POGO_BOUNCE_TIME);
    }
    else
    {
        mZombiePhase = ZombiePhase::PHASE_POGO_HIGH_BOUNCE_1;
        mVelX = 0.0f;
        mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), POGO_BOUNCE_TIME);
    }
}

namespace
{
// These phases have no independent countdown. Keep the exact end on the
// owner, since a held pose loses overshoot when a step passes its endpoint.
bool TracksSpawnDeadline(const Zombie& zombie)
{
    const auto phase = zombie.mZombiePhase;
    return (phase == PHASE_ZOMBIE_DYING && zombie.mZombieType == ZOMBIE_BOSS) ||
        phase == PHASE_BUNGEE_GRABBING || phase == PHASE_GARGANTUAR_SMASHING ||
        phase == PHASE_GARGANTUAR_THROWING || phase == PHASE_BOSS_SPAWNING ||
        phase == PHASE_BOSS_BUNGEES_ENTER || phase == PHASE_BOSS_HEAD_ENTER || phase == PHASE_BOSS_HEAD_SPIT ||
        phase == PHASE_DANCER_SNAPPING_FINGERS || phase == PHASE_DANCER_SNAPPING_FINGERS_WITH_LIGHT;
}

std::int64_t ActionEndNs(const Reanimation& action)
{
    const auto frameNs = std::int64_t(action.mCurrentFrame) * action.mFramePeriodNs;
    return ReanimClock::Add(action.mStartTimeNs, action.mPeriodNs - frameNs);
}

constexpr int CatapultReloadTicks = 300;

// The action pass can consume the previous animation interval. Its sampled
// phase identifies the cue exactly even when successive step lengths differ.
std::optional<std::int64_t> SpawnCueTimeNs(const Zombie& owner, const ReanimEventInterval& events, float fraction)
{
    if (!events.Crossed(fraction))
        return std::nullopt;

    const auto& action = events.animation;
    const auto cueNs = ReanimClock::CeilMulDiv(ReanimClock::EventNumerator(fraction),
        action.mPeriodNs, ReanimClock::EventScale);
    auto endNs = ActionEndNs(action);
    if (action.mLoopCount > 0)
    {
        auto deadline = owner.mPhaseCounter.mEndNs;
        if (owner.mZombiePhase == PHASE_CATAPULT_LAUNCHING)
        {
            // The catapult's timer belongs to the reload, which starts with the shot.
            const auto launchNs = deadline - Sexy::TicksToNs(CatapultReloadTicks);
            deadline = launchNs >= 0 ? Sexy::Deadline::Add(launchNs, action.mPeriodNs) : 0;
        }
        if (deadline > 0)
            endNs = std::min(endNs, deadline);
    }
    return std::max<std::int64_t>(0, endNs - (action.mPeriodNs - cueNs));
}
}

//0x525730
void Zombie::ZombieCatapultFire(Plant* thePlant, std::int64_t birthNs)
{
    float aOriginX = (mX) + 113.0f;
    float aOriginY = (mY) - 44.0f;
    int aTargetX, aTargetY;
    if (thePlant)
    {
        aTargetX = (thePlant->mX);
        aTargetY = (thePlant->mY);
    }
    else
    {
        aTargetX = (mX) - 300.0f;
        aTargetY = 0.0f;
    }

    Lawn::PlayFoley(FoleyType::FOLEY_BASKETBALL);

    Projectile* aProjectile = UI::board->AddProjectile(aOriginX, aOriginY, DrawPlacement(), mRow, ProjectileType::PROJECTILE_BASKETBALL, birthNs);
    if (!aProjectile)
        return;
    float aRangeX = aOriginX - aTargetX - 20.0f;
    float aRangeY = aTargetY - aOriginY;
    if (aRangeX < 40.0f)
    {
        aRangeX = 40.0f;
    }
    aProjectile->mMotionType = ProjectileMotion::MOTION_LOBBED;
    aProjectile->mVelX = -aRangeX / 120.0f;
    aProjectile->mVelY = 0.0f;
    aProjectile->mVelZ = aRangeY / 120.0f - 7.0f;
    aProjectile->mAccZ = 0.115f;
}

// Occupancy stores the leftmost column in the highest bits. Only visit
// anchors, since a cob cannon also appears in the chain one column to its right.
template<class Accept>
static bool AnyGroundPlant(Board& board, int row, int firstCol, Accept accept)
{
    auto cells = board.OccupiedPlantCells(row, firstCol);
    while (cells)
    {
        const int cell = static_cast<int>(std::bit_width(cells)) - 1;
        cells ^= std::uint64_t{1} << cell;
        const int col = MAX_GRID_SIZE_X - 1 - cell / PLANT_CELL_COUNT;
        for (auto* plant = board.FirstCellAnchor(row, col, cell % PLANT_CELL_COUNT);
             plant; plant = board.NextCellAnchor(plant))
        {
            if (plant->mPlantCol == col && !plant->NotOnGround() && accept(plant))
                return true;
        }
    }
    return false;
}

//0x525890
Plant* Zombie::FindCatapultTarget()
{
    Plant* target = nullptr;
    AnyGroundPlant(*UI::board, mRow, 0, [&](Plant* plant) {
        if (mX >= plant->mX + 100 && !plant->IsSpiky())
            target = UI::board->GetTopPlantAt(plant->mPlantCol, mRow, TOPPLANT_CATAPULT_ORDER);
        return target != nullptr;
    });
    return target;
}

//0x5259D0
void Zombie::UpdateZombieCatapult(std::int64_t ownerNowNs)
{
    if (mZombiePhase == ZombiePhase::PHASE_ZOMBIE_NORMAL)
    {
        if (mX <= 650 && mSummonCounter.mEndNs > 0 && FindCatapultTarget())
        {
            mZombiePhase = ZombiePhase::PHASE_CATAPULT_LAUNCHING;
            mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), CatapultReloadTicks);
            PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_catapult::anim_shoot, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);
        }
    }
    else if (mZombiePhase == ZombiePhase::PHASE_CATAPULT_LAUNCHING)
    {
        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        if (const auto birthNs = SpawnCueTimeNs(*this, aBodyReanim->EventsThisStep(), CatapultCycle::ProjectileEvent))
            ZombieCatapultFire(FindCatapultTarget(), *birthNs);
        if (aBodyReanim->mLoopCount > 0)
        {
            // Catapult reuses this timer slot as an ammunition count. One
            // completed launch consumes one ball, independent of step length.
            mSummonCounter.mEndNs -= Sexy::TicksToNs(1);
            if (mSummonCounter.mEndNs == Sexy::TicksToNs(4))
            {
                SetBodyAppearance(ReanimLook::UsedBall1);
            }
            else if (mSummonCounter.mEndNs == Sexy::TicksToNs(3))
            {
                SetBodyAppearance(ReanimLook::UsedBall2);
            }
            else if (mSummonCounter.mEndNs == Sexy::TicksToNs(2))
            {
                SetBodyAppearance(ReanimLook::UsedBall3);
            }
            else if (mSummonCounter.mEndNs == Sexy::TicksToNs(1))
            {
                SetBodyAppearance(ReanimLook::UsedBall4);
            }

            if (mSummonCounter.mEndNs == 0)
            {
                PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_catapult::anim_walk, ReanimLoopType::REANIM_LOOP, 200ms, 6.0f);
                mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;
            }
            else
            {
                PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_catapult::anim_idle, ReanimLoopType::REANIM_LOOP, 200ms, 12.0f);
                mZombiePhase = ZombiePhase::PHASE_CATAPULT_RELOADING;
            }
        }
    }
    else if (mZombiePhase == ZombiePhase::PHASE_CATAPULT_RELOADING && mPhaseCounter.Due(ownerNowNs))
    {
        Plant* aPlant = FindCatapultTarget();
        if (aPlant)
        {
            mZombiePhase = ZombiePhase::PHASE_CATAPULT_LAUNCHING;
            const auto launchNs = ScheduledTimeNs(ownerNowNs, mPhaseCounter.mEndNs);
            mPhaseCounter.Arm(ImmobilizedUntil(launchNs), CatapultReloadTicks);
            PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_catapult::anim_shoot, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 24.0f);
            Effects::ReanimationGet(mBodyReanimID)->RebaseTime(launchNs);
        }
        else
        {
            PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_catapult::anim_walk, ReanimLoopType::REANIM_LOOP, 200ms, 6.0f);
            mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;
        }
    }
}

//0x525B60
void Zombie::LandFlyer(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, unsigned int theDamageFlags)
{
    if (!TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_DOESNT_LEAVE_BODY) && mZombiePhase == ZombiePhase::PHASE_BALLOON_FLYING)
    {
        Lawn::PlaySample(SOUND_BALLOON_POP);
        mZombiePhase = ZombiePhase::PHASE_BALLOON_POPPING;
        PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_balloon::anim_pop, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 24.0f);
    }

    if (UI::board->mPlantRow[mRow] == PlantRowType::PLANTROW_POOL)
    {
        DieWithLoot(ownerNowNs, visualNowNs, animationNowNs);
    }
    else
    {
        mZombieHeight = ZombieHeight::HEIGHT_FALLING;
    }
}

//0x525BE0
void Zombie::UpdateZombieFlyer(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, bool theAltitudeAlreadyAdvanced)
{
    if (Lawn::gameMode == GameMode::GAMEMODE_LIMBO_HIGH_GRAVITY && (mX) < 720.0f)
    {
        if (!theAltitudeAlreadyAdvanced)
            AdvanceVelocity(mAltitude, -0.1f, Sexy::gUpdateIntervalNs, ownerNowNs, mAltitudeMotion);
        if (mAltitude < -35.0f)
        {
            LandFlyer(ownerNowNs, visualNowNs, animationNowNs, 0U);
        }
    }

    if (mZombiePhase == ZombiePhase::PHASE_BALLOON_POPPING)
    {
        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        if (aBodyReanim->mLoopCount > 0)
        {
            mZombiePhase = ZombiePhase::PHASE_BALLOON_WALKING;
            StartWalkAnim(ownerNowNs, 0ms);
        }
    }

    if (Lawn::IsIZombieLevel() && mZombiePhase == ZombiePhase::PHASE_BALLOON_FLYING && UI::board->mChallenge->IZombieGetBrainTarget(this))
    {
        LandFlyer(ownerNowNs, visualNowNs, animationNowNs, 0U);
    }
}

//0x525CE0
void Zombie::UpdateZombieNewspaper(std::int64_t ownerNowNs)
{
    if (mZombiePhase == ZombiePhase::PHASE_NEWSPAPER_MADDENING)
    {
        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        if (aBodyReanim->mLoopCount > 0)
        {
            mZombiePhase = ZombiePhase::PHASE_NEWSPAPER_MAD;
            if (UI::board->CountZombiesOnScreen() <= 10 && mHasHead)
            {
                Lawn::PlayFoley(FoleyType::FOLEY_NEWSPAPER_RARRGH);
            }

            StartWalkAnim(ownerNowNs, 200ms);
            aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_paper::anim_head1, ReanimOptions::Zombie_paper::anim_head1::ZOMBIE_PAPER_MADHEAD);
        }
    }
}

//0x525DC0
void Zombie::UpdateZombiePolevaulter(std::int64_t ownerNowNs)
{
    if (mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT && mHasHead && mZombieHeight == ZombieHeight::HEIGHT_ZOMBIE_NORMAL)
    {
        Plant* aPlant = FindPlantTarget(ZombieAttackType::ATTACKTYPE_VAULT);
        if (aPlant)
        {
            if (UI::board->HasLadderAt(aPlant->mPlantCol, aPlant->mRow))
            {
                float aPlantX = UI::board->GridToPixelX(aPlant->mPlantCol, aPlant->mRow) + 40;
                if (aPlantX > (mX) && mZombieHeight == ZombieHeight::HEIGHT_ZOMBIE_NORMAL && mUseLadderCol != aPlant->mPlantCol)
                {
                    mZombieHeight = ZombieHeight::HEIGHT_UP_LADDER;
                    mUseLadderCol = aPlant->mPlantCol;
                }
                return;
            }

            mZombiePhase = ZombiePhase::PHASE_POLEVAULTER_IN_VAULT;
            PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_polevaulter::anim_jump, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 24.0f);

            Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
            float aAnimDuration = aBodyReanim->mFrameCount / aBodyReanim->mAnimRate * 100.0f;
            int aJumpDistance = (mX) - (aPlant->mX) - 80;
            if (Lawn::IsWallnutBowlingLevel())
            {
                aJumpDistance = 0;
            }
            mVelX = aJumpDistance / aAnimDuration;
            mHasObject = false;
        }

        if (Lawn::IsIZombieLevel() && UI::board->mChallenge->IZombieGetBrainTarget(this))
        {
            mZombiePhase = ZombiePhase::PHASE_POLEVAULTER_POST_VAULT;
            StartWalkAnim(ownerNowNs, 0ms);
        }
    }
    else if (mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_IN_VAULT)
    {
        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);

        const auto events = aBodyReanim->EventsThisStep();
        if (events.Crossed(0.2f))
        {
            Lawn::PlayFoley(FoleyType::FOLEY_GRASSSTEP);
        }
        if (events.Crossed(0.4f))
        {
            Lawn::PlayFoley(FoleyType::FOLEY_POLEVAULT);
        }

        bool aJumpEnds = false;
        const double aVaultPhase = static_cast<double>(events.currentNs) / aBodyReanim->mPeriodNs;
        // Keep the original repeated target check inside the blocking window,
        // and also check an interval that jumps completely over that window.
        if ((aVaultPhase > 0.6f && aVaultPhase <= 0.7f) || events.Crossed(0.6f))
        {
            Plant* aPlant = FindPlantTarget(ZombieAttackType::ATTACKTYPE_VAULT);
            if (aPlant && aPlant->mSeedType == SeedType::SEED_TALLNUT)
            {
                Lawn::PlayFoley(FoleyType::FOLEY_BONK);
                aJumpEnds = true;
                Effects::AddTodParticle((aPlant->mX) + 60, (aPlant->mY) - 20, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_TALL_NUT_BLOCK, ownerNowNs);

                mZombieHeight = ZombieHeight::HEIGHT_FALLING;
                { mX = ((aPlant->mX)); mRootBindingGeneration = 0; }
                mY -= (30.0f);
            }
        }

        if (!aJumpEnds && aBodyReanim->mLoopCount > 0)
        {
            aJumpEnds = true;
            { mX -= (150.0f); mRootBindingGeneration = 0; }
        }

        if (aJumpEnds)
        {

            mZombiePhase = ZombiePhase::PHASE_POLEVAULTER_POST_VAULT;
            mZombieAttackRect = Rect(50, 0, 20, 115);

            StartWalkAnim(ownerNowNs, 0ms);
        }
        else
        {
            float aOldPosX = (mX);
            mX -= 150.0f * aVaultPhase;
            mRootBindingGeneration = 0;
            mY = (GetPosYBasedOnRow(mRow));
            // The row approach must start from the newly projected vault height.
            mVelocityY = {};
            { mX = (aOldPosX); mRootBindingGeneration = 0; }
        }
    }
}

//0x526190
bool Zombie::IsTanglekelpTarget()
{
    return mGrabbedByKelp;
}

//0x5261E0
void Zombie::UpdateZombieDolphinRider(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (IsTangleKelpTarget())
        return;

    switch (mZombiePhase)
    {
    case ZombiePhase::PHASE_DOLPHIN_WALKING: {
        if (!this->IsWalkingBackwards())
        {
            if ((this->mX) > 700 && (this->mX) <= 720)
            {
                this->mZombiePhase = ZombiePhase::PHASE_DOLPHIN_INTO_POOL;
                this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_dolphinrider::anim_jumpinpool, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms,
                                       16.0f);
            }
        }
        break;
    }
    case ZombiePhase::PHASE_DOLPHIN_INTO_POOL: {
        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        if (aBodyReanim->ShouldTriggerTimedEvent(0.56f))
        {
            Reanimation* aSplashReanim = Effects::NewReanimationPtr((this->mX) - 83, (this->mY) + 73, this->DrawPlacement().Shifted(1),
                                                                    ReanimationType::REANIM_SPLASH, visualNowNs);
            aSplashReanim->mReanimationHolder->InsertIndependent(Effects::ReanimationGetID(aSplashReanim));
            aSplashReanim->mOverlayMatrix.m00 = 1.2f;
            aSplashReanim->mOverlayMatrix.m11 = 0.8f;
            Effects::AddTodParticle((this->mX) - 46, (this->mY) + 115, this->DrawPlacement().Shifted(1),
                                       ParticleEffect::PARTICLE_PLANTING_POOL, ownerNowNs);
            Lawn::PlayFoley(FoleyType::FOLEY_ZOMBIE_ENTERING_WATER);
        }

        if (aBodyReanim->mLoopCount > 0)
        {
            {
                this->mX -= (70.0f);
                this->mRootBindingGeneration = 0;
            }
            this->mZombiePhase = ZombiePhase::PHASE_DOLPHIN_RIDING;
            this->mInPool = true;
            this->mZombieAttackRect = Rect(-29, 0, 70, 115);
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_dolphinrider::anim_ride, ReanimLoopType::REANIM_LOOP_FULL_LAST_FRAME, 0ms, 12.0f);
        }
        break;
    }
    case ZombiePhase::PHASE_DOLPHIN_RIDING: {
        if ((this->mX) <= 10)
        {
            this->mAltitude = -40.0f;
            this->mZombieHeight = ZombieHeight::HEIGHT_OUT_OF_POOL;
            this->mZombiePhase = ZombiePhase::PHASE_DOLPHIN_WALKING;

            this->PoolSplash(ownerNowNs, visualNowNs, animationNowNs, false);
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_dolphinrider::anim_walkdolphin, ReanimLoopType::REANIM_LOOP, 0ms, 0.0f);
            this->PickRandomSpeed(ownerNowNs);
            break; // 原 UpdateZombieDolphinRider 早退：分派为函数尾，等价
        }

        if (this->mHasHead && !this->IsTanglekelpTarget())
        {
            Plant* aPlant = this->FindPlantTarget(ZombieAttackType::ATTACKTYPE_VAULT);
            if (aPlant)
            {
                Lawn::PlayFoley(FoleyType::FOLEY_DOLPHIN_BEFORE_JUMPING);
                Lawn::PlayFoley(FoleyType::FOLEY_PLANT_WATER);

                this->mVelX = 0.5f;
                this->mZombiePhase = ZombiePhase::PHASE_DOLPHIN_IN_JUMP;
                this->mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), DOLPHIN_JUMP_TIME);
                this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_dolphinrider::anim_dolphinjump, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms,
                                       10.0f);
            }
        }
        break;
    }
    case ZombiePhase::PHASE_DOLPHIN_IN_JUMP: {
        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        this->mAltitude =
            TodAnimateCurveNs(DOLPHIN_JUMP_TIME * 10'000'000LL, 0, this->mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)), 0.0f, 10.0f, Curves::Linear);

        bool aJumpEnds = false;
        const auto events = aBodyReanim->EventsThisStep();
        if (events.Crossed(0.3f))
        {
            Plant* aPlant = this->FindPlantTarget(ZombieAttackType::ATTACKTYPE_VAULT);
            if (aPlant && aPlant->mSeedType == SeedType::SEED_TALLNUT)
            {
                Lawn::PlayFoley(FoleyType::FOLEY_BONK);
                aJumpEnds = true;
                Effects::AddTodParticle((aPlant->mX) + 60, (aPlant->mY) - 20, this->DrawPlacement().Shifted(1),
                                           ParticleEffect::PARTICLE_TALL_NUT_BLOCK, ownerNowNs);

                this->mZombieHeight = ZombieHeight::HEIGHT_FALLING;
                {
                    this->mX = ((aPlant->mX) + 25.0f);
                    this->mRootBindingGeneration = 0;
                }
                this->mAltitude = 30.0f;
            }
        }
        // Several animation events may be crossed in one owner interval.
        // Only an actual Tall-nut block cancels the remaining jump events.
        if (!aJumpEnds && events.Crossed(0.49f))
        {
            Reanimation* aSplashReanim = Effects::NewReanimationPtr((this->mX) - 63, (this->mY) + 73, this->DrawPlacement().Shifted(1),
                                                                    ReanimationType::REANIM_SPLASH, visualNowNs);
            aSplashReanim->mReanimationHolder->InsertIndependent(Effects::ReanimationGetID(aSplashReanim));
            aSplashReanim->mOverlayMatrix.m00 = 1.2f;
            aSplashReanim->mOverlayMatrix.m11 = 0.8f;
            Effects::AddTodParticle((this->mX) - 26, (this->mY) + 115, this->DrawPlacement().Shifted(1),
                                       ParticleEffect::PARTICLE_PLANTING_POOL, ownerNowNs);
            Lawn::PlayFoley(FoleyType::FOLEY_ZOMBIE_ENTERING_WATER);
            this->mVelX = 0.0f;
        }
        if (!aJumpEnds && aBodyReanim->mLoopCount > 0)
        {
            aJumpEnds = true;
            {
                this->mX -= (94.0f);
                this->mRootBindingGeneration = 0;
            }
            this->mAltitude = 0.0f;
        }

        if (aJumpEnds)
        {
            this->mZombieAttackRect = Rect(30, 0, 30, 115);
            this->mZombieRect = Rect(20, 0, 42, 115);
            this->mZombiePhase = ZombiePhase::PHASE_DOLPHIN_WALKING_IN_POOL;
            this->StartWalkAnim(ownerNowNs, 0ms);
        }
        break;
    }
    case ZombiePhase::PHASE_DOLPHIN_WALKING_IN_POOL: {
        bool aBackwards = this->IsWalkingBackwards();
        if (((this->mX) <= 10 && !aBackwards) || ((this->mX) > 680 && aBackwards))
        {
            this->mAltitude = -40.0f;
            this->mZombieHeight = ZombieHeight::HEIGHT_OUT_OF_POOL;
            this->mZombiePhase = ZombiePhase::PHASE_DOLPHIN_WALKING_WITHOUT_DOLPHIN;

            this->PoolSplash(ownerNowNs, visualNowNs, animationNowNs, false);
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_dolphinrider::anim_walk, ReanimLoopType::REANIM_LOOP, 0ms, 0.0f);
            this->PickRandomSpeed(ownerNowNs);
        }
        break;
    }
    default:
        break;
    }
}

//0x526720
void Zombie::UpdateZombieSnorkel(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{

    switch (mZombiePhase)
    {
    case ZombiePhase::PHASE_SNORKEL_WALKING: {
        if (!this->IsWalkingBackwards())
        {
            if ((this->mX) > 700 && (this->mX) <= 720)
            {
                this->mVelX = 0.2f;
                this->mZombiePhase = ZombiePhase::PHASE_SNORKEL_INTO_POOL;
                this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_snorkle::anim_jumpinpool, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms,
                                       16.0f);
            }
        }
        break;
    }
    case ZombiePhase::PHASE_SNORKEL_INTO_POOL: {
        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        this->mAltitude = TodAnimateCurveFloat(
            0.0, 1.0, static_cast<double>(aBodyReanim->SamplePlayback().phaseNs) / aBodyReanim->mPeriodNs, 0.0f, 10.0f, Curves::Linear);

        if (aBodyReanim->ShouldTriggerTimedEvent(0.83f))
        {
            Reanimation* aSplashReanim = Effects::NewReanimationPtr((this->mX) - 47, (this->mY) + 73, this->DrawPlacement().Shifted(1),
                                                                    ReanimationType::REANIM_SPLASH, visualNowNs);
            aSplashReanim->mReanimationHolder->InsertIndependent(Effects::ReanimationGetID(aSplashReanim));
            aSplashReanim->mOverlayMatrix.m00 = 1.2f;
            aSplashReanim->mOverlayMatrix.m11 = 0.8f;
            Effects::AddTodParticle((this->mX) - 10, (this->mY) + 115, this->DrawPlacement().Shifted(1),
                                       ParticleEffect::PARTICLE_PLANTING_POOL, ownerNowNs);
            Lawn::PlayFoley(FoleyType::FOLEY_ZOMBIE_ENTERING_WATER);
        }

        if (aBodyReanim->mLoopCount > 0)
        {
            this->mZombiePhase = ZombiePhase::PHASE_SNORKEL_WALKING_IN_POOL;
            this->mInPool = true;
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_snorkle::anim_swim, ReanimLoopType::REANIM_LOOP_FULL_LAST_FRAME, 0ms, 12.0f);
        }
        break;
    }
    case ZombiePhase::PHASE_SNORKEL_WALKING_IN_POOL: {
        if (!this->mHasHead)
        {
            this->TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 1800, 9U);
        }
        else
        {
            bool aBackwards = this->IsWalkingBackwards();
            if ((this->mX) <= 25 && !aBackwards)
            {
                this->mAltitude = -90.0f;
                {
                    this->mX -= (15.0f);
                    this->mRootBindingGeneration = 0;
                }
                this->mZombiePhase = ZombiePhase::PHASE_SNORKEL_WALKING;
                this->mZombieHeight = ZombieHeight::HEIGHT_OUT_OF_POOL;

                this->PoolSplash(ownerNowNs, visualNowNs, animationNowNs, false);
                this->StartWalkAnim(ownerNowNs, 0ms);
            }
            else if ((this->mX) > 640 && aBackwards)
            {
                this->mAltitude = -90.0f;
                {
                    this->mX += (15.0f);
                    this->mRootBindingGeneration = 0;
                }
                this->mZombiePhase = ZombiePhase::PHASE_SNORKEL_WALKING;
                this->mZombieHeight = ZombieHeight::HEIGHT_OUT_OF_POOL;

                this->PoolSplash(ownerNowNs, visualNowNs, animationNowNs, false);
                this->StartWalkAnim(ownerNowNs, 0ms);
            }
            else if (this->mIsEating)
            {
                this->mZombiePhase = ZombiePhase::PHASE_SNORKEL_UP_TO_EAT;
                this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_snorkle::anim_uptoeat, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);
            }
        }
        break;
    }
    case ZombiePhase::PHASE_SNORKEL_UP_TO_EAT: {
        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        if (!this->mIsEating)
        {
            this->mZombiePhase = ZombiePhase::PHASE_SNORKEL_DOWN_FROM_EAT;
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_snorkle::anim_uptoeat, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, -24.0f);
        }
        else if (aBodyReanim->mLoopCount > 0)
        {
            this->mZombiePhase = ZombiePhase::PHASE_SNORKEL_EATING_IN_POOL;
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_snorkle::anim_eat, ReanimLoopType::REANIM_LOOP, 0ms, 0.0f);
        }
        break;
    }
    case ZombiePhase::PHASE_SNORKEL_EATING_IN_POOL: {
        if (!this->mIsEating)
        {
            this->mZombiePhase = ZombiePhase::PHASE_SNORKEL_DOWN_FROM_EAT;
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_snorkle::anim_uptoeat, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, -24.0f);
        }
        break;
    }
    case ZombiePhase::PHASE_SNORKEL_DOWN_FROM_EAT: {
        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        if (aBodyReanim->mLoopCount > 0)
        {
            this->mZombiePhase = ZombiePhase::PHASE_SNORKEL_WALKING_IN_POOL;
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_snorkle::anim_swim, ReanimLoopType::REANIM_LOOP_FULL_LAST_FRAME, 0ms, 0.0f);
            this->PickRandomSpeed(ownerNowNs);
        }
        break;
    }
    default:
        break;
    }
}

//0x526AE0
void Zombie::UpdateZombieJackInTheBox(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (mZombiePhase == ZombiePhase::PHASE_JACK_IN_THE_BOX_RUNNING)
    {
        if (mPhaseCounter.Due(ownerNowNs) && mHasHead)
        {
            const auto popNs = ScheduledTimeNs(ownerNowNs, mPhaseCounter.mEndNs);
            mPhaseCounter.Arm(ImmobilizedUntil(popNs), 110);
            mZombiePhase = ZombiePhase::PHASE_JACK_IN_THE_BOX_POPPING;

            StopZombieSound();
            Lawn::PlaySample(SOUND_BOING);
            PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_jackbox::anim_pop, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 28.0f);
            Effects::ReanimationGet(mBodyReanimID)->RebaseTime(popNs);
        }
    }
    else if (mZombiePhase == ZombiePhase::PHASE_JACK_IN_THE_BOX_POPPING)
    {
        if (mPhaseCounter.Crossed(ownerNowNs, 80))
        {
            Lawn::PlayFoley(FoleyType::FOLEY_JACK_SURPRISE);
        }

        if (mPhaseCounter.Due(ownerNowNs))
        {
            const auto blastNs = mPhaseCounter.mEndNs > 0 ? mPhaseCounter.mEndNs : ownerNowNs;
            Lawn::PlayFoley(FoleyType::FOLEY_EXPLOSION);

            int aPosX = (mX) + mWidth / 2;
            int aPosY = (mY) + mHeight / 2;
            if (mMindControlled)
            {
                UI::board->KillAllZombiesInRadius(mRow, aPosX, aPosY, JackInTheBoxZombieRadius, 1, true, 127);
            }
            else
            {
                UI::board->KillAllZombiesInRadius(mRow, aPosX, aPosY, JackInTheBoxZombieRadius, 1, true, 255);
                UI::board->KillAllPlantsInRadius(aPosX, aPosY, JackInTheBoxPlantRadius);
            }

            Effects::AddTodParticle(aPosX, aPosY, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ParticleEffect::PARTICLE_JACKEXPLODE, blastNs);
            UI::board->mShakeCounter.Arm(UI::board->mBoardUiTimeNs, 12);
            UI::board->mShakeAmountX = 4;
            UI::board->mShakeAmountY = -6;
            DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);

            if (Lawn::IsScaryPotterLevel())
            {
                UI::board->mChallenge->ScaryPotterJackExplode(aPosX, aPosY, blastNs);
            }
        }
    }
}

//0x526D10
void Zombie::UpdateZombieGargantuar(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{

    if (mZombiePhase == ZombiePhase::PHASE_GARGANTUAR_SMASHING)
    {
        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        if (const auto hitNs = SpawnCueTimeNs(*this, aBodyReanim->EventsThisStep(), 0.64f))
        {
#ifdef DO_FIX_BUGS
            if (mMindControlled)  // 魅惑巨人砸僵尸
            {
                Zombie* aZombie = FindZombieTarget();
                if (aZombie)
                {
                    int aDamage = mZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR ? 1000 : 500;
                    aZombie->TakeDamage(ownerNowNs, visualNowNs, animationNowNs, aDamage, 0U);
                }
            }
            else
            {
                Plant* aPlant = FindPlantTarget(ZombieAttackType::ATTACKTYPE_CHEW);
                if (aPlant)
                {
                    if (aPlant->mSeedType == SeedType::SEED_SPIKEROCK)
                    {
                        TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 20, 32U);
                        aPlant->SpikeRockTakeDamage(ownerNowNs, visualNowNs, animationNowNs);
                        if (aPlant->mPlantHealth <= 0)
                        {
                            SquishAllInSquare(ownerNowNs, visualNowNs, animationNowNs, aPlant->mPlantCol, aPlant->mRow, ZombieAttackType::ATTACKTYPE_CHEW);
                        }
                    }
                    else
                    {
                        SquishAllInSquare(ownerNowNs, visualNowNs, animationNowNs, aPlant->mPlantCol, aPlant->mRow, ZombieAttackType::ATTACKTYPE_CHEW);
                    }
                }

                if (Lawn::IsScaryPotterLevel())
                {
                    int aGridX = UI::board->PixelToGridX((mX), (mY));
                    GridItem* aScaryPot = UI::board->GetScaryPotAt(aGridX, mRow);
                    if (aScaryPot)
                    {
                        UI::board->mChallenge->ScaryPotterOpenPot(aScaryPot, *hitNs);
                    }
                }

                if (Lawn::IsIZombieLevel())
                {
                    GridItem* aBrain = UI::board->mChallenge->IZombieGetBrainTarget(this);
                    if (aBrain)
                    {
                        UI::board->mChallenge->IZombieSquishBrain(aBrain, *hitNs);
                    }
                }
            }
#else
            Plant* aPlant = FindPlantTarget(ZombieAttackType::ATTACKTYPE_CHEW);
            if (aPlant)
            {
                if (aPlant->mSeedType == SeedType::SEED_SPIKEROCK)
                {
                    TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 20, 32U);
                    aPlant->SpikeRockTakeDamage(ownerNowNs, visualNowNs, animationNowNs);
                    if (aPlant->mPlantHealth <= 0)
                    {
                        SquishAllInSquare(ownerNowNs, visualNowNs, animationNowNs, aPlant->mPlantCol, aPlant->mRow, ZombieAttackType::ATTACKTYPE_CHEW);
                    }
                }
                else
                {
                    SquishAllInSquare(ownerNowNs, visualNowNs, animationNowNs, aPlant->mPlantCol, aPlant->mRow, ZombieAttackType::ATTACKTYPE_CHEW);
                }
            }

            if (Lawn::IsScaryPotterLevel())
            {
                int aGridX = UI::board->PixelToGridX((mX), (mY));
                GridItem* aScaryPot = UI::board->GetScaryPotAt(aGridX, mRow);
                if (aScaryPot)
                {
                    UI::board->mChallenge->ScaryPotterOpenPot(aScaryPot, *hitNs);
                }
            }

            if (Lawn::IsIZombieLevel())
            {
                GridItem* aBrain = UI::board->mChallenge->IZombieGetBrainTarget(this);
                if (aBrain)
                {
                    UI::board->mChallenge->IZombieSquishBrain(aBrain, *hitNs);
                }
            }
#endif

            Lawn::PlayFoley(FoleyType::FOLEY_THUMP);
            UI::board->mShakeCounter.Arm(UI::board->mBoardUiTimeNs, 12);
            UI::board->mShakeAmountX = 0;
            UI::board->mShakeAmountY = 3;
        }

        if (aBodyReanim->mLoopCount > 0)
        {
            mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;
            StartWalkAnim(ownerNowNs, 200ms);
        }

        return;
    }

    float aThrowingDistance = (mX) - 360.0f;
    if (mZombiePhase == ZombiePhase::PHASE_GARGANTUAR_THROWING)
    {
        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        if (const auto birthNs = SpawnCueTimeNs(*this, aBodyReanim->EventsThisStep(), 0.74f))
        {
            mHasObject = false;
            SetBodyAppearance(ReanimLook::ThrownImp);
            Lawn::PlayFoley(FoleyType::FOLEY_SWING);

            Zombie* aZombieImp = UI::board->AddZombie(ZombieType::ZOMBIE_IMP, mFromWave, *birthNs);
            if (aZombieImp == nullptr)
                return;

            float aMinThrowDistance = 40.0f;
            if (UI::board->StageHasRoof())
            {
                aThrowingDistance -= 180.0f;
                aMinThrowDistance = -140.0f;
            }
            if (aThrowingDistance < aMinThrowDistance)
            {
                aThrowingDistance = aMinThrowDistance;
            }
            else if (aThrowingDistance > 140.0f)
            {
                aThrowingDistance -= RandRangeFloat(0.0f, 100.0f);
            }

            { aZombieImp->mX = ((mX) - 133.0f); aZombieImp->mRootBindingGeneration = 0; }
            aZombieImp->mY = (GetPosYBasedOnRow(mRow));
            aZombieImp->SetRow(mRow);
            aZombieImp->mVariant = false;
            aZombieImp->mAltitude = 88.0f;
            aZombieImp->mAltitudeMotion = {};
            aZombieImp->mEffectPlacement = mEffectPlacement == ZombieEffectPlacement::LargeActor ?
                ZombieEffectPlacement::ThrownByLargeActor : ZombieEffectPlacement::Released;
            aZombieImp->mZombiePhase = ZombiePhase::PHASE_IMP_GETTING_THROWN;
#ifdef DO_FIX_BUGS
            aZombieImp->mScaleZombie = mScaleZombie;
            aZombieImp->mBodyHealth *= mScaleZombie * mScaleZombie;
            aZombieImp->mBodyMaxHealth *= mScaleZombie * mScaleZombie;

            if (mMindControlled)
            {
                { aZombieImp->mX = ((mX) + mWidth); aZombieImp->mRootBindingGeneration = 0; }
                aZombieImp->StartMindControlled();
                aZombieImp->mVelX = -3.0f;
            }
            else
            {
                aZombieImp->mVelX = 3.0f;
            }
#else
            aZombieImp->mVelX = 3.0f;
#endif
            aZombieImp->mChilledEndTimeNs = mChilledEndTimeNs;
            aZombieImp->mVelZ = 0.5f * (aThrowingDistance / aZombieImp->mVelX) * THOWN_ZOMBIE_GRAVITY;
            aZombieImp->PlayZombieReanim(*birthNs, ReanimActions::Zombie_imp::anim_thrown, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 18.0f);
            aZombieImp->UpdateReanim(ownerNowNs, visualNowNs, animationNowNs);
            Lawn::PlayFoley(FoleyType::FOLEY_IMP);
        }

        if (aBodyReanim->mLoopCount > 0)
        {
            mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;
            StartWalkAnim(ownerNowNs, 200ms);
        }

        return;
    }

    if (IsImmobilizied(ownerNowNs) || !mHasHead)
        return;

    if (mHasObject && mBodyHealth < mBodyMaxHealth / 2 && aThrowingDistance > 40.0f)
    {
        mZombiePhase = ZombiePhase::PHASE_GARGANTUAR_THROWING;
        PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_gargantuar::anim_throw, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 24.0f);
        return;
    }

#ifdef DO_FIX_BUGS
    bool doSmash = FindZombieTarget();
#else
    bool doSmash = false;
    if (FindPlantTarget(ZombieAttackType::ATTACKTYPE_CHEW))
    {
        doSmash = true;
    }
    else if (Lawn::IsScaryPotterLevel())
    {
        int aGridX = UI::board->PixelToGridX((mX), (mY));
        if (UI::board->GetScaryPotAt(aGridX, mRow))
        {
            doSmash = true;
        }
    }
    else if (Lawn::IsIZombieLevel())
    {
        if (UI::board->mChallenge->IZombieGetBrainTarget(this))
        {
            doSmash = true;
        }
    }
#endif

    if (doSmash)
    {
        mZombiePhase = ZombiePhase::PHASE_GARGANTUAR_SMASHING;
        Lawn::PlayFoley(FoleyType::FOLEY_LOW_GROAN);
        PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_gargantuar::anim_smash, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 16.0f);
    }
}

//0x5272E0
void Zombie::UpdateZombieImp(std::int64_t ownerNowNs)
{
    if (mZombiePhase == ZombiePhase::PHASE_IMP_GETTING_THROWN)
    {
        // Gravity is applied before movement in 1073:
        // z(n)=z0+n*v0-g*n*(n+1)/2, vz(n)=v0-g*n.
        auto& motion = mAltitudeMotion;
        const auto previousNowNs = ReanimClock::Subtract(ownerNowNs, static_cast<std::int64_t>(Sexy::gUpdateIntervalNs));
        const double previousTicks = double(ReanimClock::Subtract(previousNowNs, motion.startTimeNs)) / 10'000'000.0;
        const float previousVelocity = CheckedPosition(double(motion.rate) -
            double(THOWN_ZOMBIE_GRAVITY) * previousTicks);
        const float previousAltitude = CheckedPosition(motion.origin + double(mY) +
            double(motion.rate) * previousTicks -
            double(THOWN_ZOMBIE_GRAVITY) * previousTicks * (previousTicks + 1.0) * 0.5);
        if (!motion.bound || previousVelocity != mVelZ ||
            previousAltitude != mAltitude)
        {
            // Store altitude relative to row Y. Roof motion changes row Y
            // continuously; summing its rounded per-update differences would
            // reintroduce feedback even in a double accumulator.
            motion.origin = double(mAltitude) - mY;
            motion.startTimeNs = previousNowNs;
            motion.rate = mVelZ;
            motion.bound = true;
        }
        const double ticks = double(ReanimClock::Subtract(ownerNowNs, motion.startTimeNs)) / 10'000'000.0;
        mVelZ = CheckedPosition(double(motion.rate) - double(THOWN_ZOMBIE_GRAVITY) * ticks);
        mRootBindingGeneration = 0;
        AdvanceVelocity(mX, -mVelX,
            Sexy::gUpdateIntervalNs, ownerNowNs, mVelocityX);

        mY = GetPosYBasedOnRow(mRow);
        mAltitude = CheckedPosition(motion.origin + double(mY) + double(motion.rate) * ticks -
            double(THOWN_ZOMBIE_GRAVITY) * ticks * (ticks + 1.0) * 0.5);
        if (mAltitude <= 0.0f)
        {
            mAltitude = 0.0f;
            mAltitudeMotion = {};
            mZombiePhase = ZombiePhase::PHASE_IMP_LANDING;
            PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_imp::anim_land, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);
        }
    }
    else if (mZombiePhase == ZombiePhase::PHASE_IMP_LANDING)
    {
        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        if (aBodyReanim->mLoopCount > 0)
        {
            mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;
            StartWalkAnim(ownerNowNs, 0ms);
        }
    }
}

Reanimation* Zombie::ZombotanyHead() const
{
    if (!IsZombotany(mZombieType))
        return nullptr;
    if (mZombieType == ZOMBIE_SQUASH_HEAD && mLaunchedSquashID != REANIMATIONID_NULL)
        return Effects::ReanimationTryToGet(mLaunchedSquashID);

    auto* body = Effects::ReanimationTryToGet(mBodyReanimID);
    if (!body || body->mReanimationType != REANIM_ZOMBIE)
        return nullptr;
    return FindReanimAttachment(body->Tracks()[ZombotanyHeadTrack(mZombieType)].mAttachmentID);
}

void Zombie::RemoveLaunchedSquash()
{
    if (mZombieType != ZOMBIE_SQUASH_HEAD || mLaunchedSquashID == REANIMATIONID_NULL)
        return;
    Effects::RemoveReanimation(mLaunchedSquashID);
    mLaunchedSquashID = REANIMATIONID_NULL;
}

void Zombie::PrepareAnimationsAt(std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    auto& holder = *Effects::animations;
    holder.PrepareTimeAt(mBodyReanimID, animationNowNs);
    if (mZombieType == ZOMBIE_BOSS)
        holder.PrepareTimeAt(mBoss->driver, animationNowNs);
    else if (auto* head = ZombotanyHead())
        head->PrepareTimeAt(animationNowNs);
    holder.PrepareTimeAt(mMoweredReanimID, visualNowNs);
    if (mZombieType == ZOMBIE_BOSS)
        holder.PrepareTimeAt(mBoss->mBossFireBallReanimID, animationNowNs);
}

namespace
{
void FireZombiePea(Zombie& zombie, std::int64_t shotNs, bool gatling)
{
    Lawn::PlayFoley(FoleyType::FOLEY_THROW);
    auto* body = Effects::ReanimationGet(zombie.mBodyReanimID);
    ReanimatorTransform pose;
    body->GetCurrentTransform(ReanimTracks::Zombie::anim_head1, &pose);
    float originX = zombie.mX + pose.mTransX - 9.0f;
    const float originY = zombie.mY + pose.mTransY + 6.0f - (gatling ? 0.0f : zombie.mAltitude);
#ifdef DO_FIX_BUGS
    if (zombie.mMindControlled)
    {
        originX += 90.0f * zombie.mScaleZombie;
        if (auto* shot = UI::board->AddProjectile(originX, originY, zombie.DrawPlacement(), zombie.mRow, PROJECTILE_PEA, shotNs))
            shot->mDamageRangeFlags = 1;
        return;
    }
#endif
    if (auto* shot = UI::board->AddProjectile(originX, originY, zombie.DrawPlacement(), zombie.mRow, PROJECTILE_ZOMBIE_PEA, shotNs))
        shot->mMotionType = MOTION_BACKWARDS;
}

void UpdateZombieShooter(Zombie& zombie, std::int64_t nowNs, bool gatling)
{
    if (!zombie.mHasHead)
        return;

    auto& timer = zombie.mPhaseCounter;
    if (timer.Crossed(nowNs, gatling ? 100 : 35))
    {
        if (auto* head = zombie.ZombotanyHead())
            head->PlayReanim(ReanimActions::Plant::anim_shooting(head->mReanimationType),
                REANIM_PLAY_ONCE_AND_HOLD, 200ms, gatling ? 38.0f : 35.0f);
    }
    if (gatling)
    {
        // The existing chronological dispatch can emit several shots in one
        // update. Each has its own birth, relative to the same volley end.
        for (const int offset : {68, 51, 35, 18})
            if (timer.Crossed(nowNs, offset))
                FireZombiePea(zombie, timer.mEndNs - Sexy::TicksToNs(offset), true);
    }
    if (!timer.Due(nowNs))
        return;

    if (auto* head = zombie.ZombotanyHead())
        head->PlayReanim(ReanimActions::Plant::anim_head_idle(head->mReanimationType),
            REANIM_PLAY_ONCE_AND_HOLD, 200ms, 15.0f);
    const auto dueNs = ScheduledTimeNs(nowNs, timer.mEndNs);
    if (!gatling)
        FireZombiePea(zombie, dueNs, false);
    timer.Arm(zombie.ImmobilizedUntil(dueNs), 150);
}
}

//0x5273D0
void Zombie::UpdateZombiePeaHead(std::int64_t ownerNowNs)
{
    UpdateZombieShooter(*this, ownerNowNs, false);
}

void Zombie::BurnRow(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theRow)  // 此函数专用于在定义了 DO_FIX_BUGS 时修复火爆辣椒僵尸的 Bug
{
    Zombie* aZombie = nullptr;
    for (ZombieRowCursor rowCursor; UI::board->IterateZombiesInRow(theRow, rowCursor, aZombie, ZombieSide::Normal); )
    {
        if (aZombie->EffectedByDamage(127))
        {
            aZombie->RemoveColdEffects(ownerNowNs);
            aZombie->ApplyBurn(ownerNowNs, visualNowNs, animationNowNs);
        }
    }

    GridItem* aGridItem = nullptr;
    for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
    {
        if (!BoardState::gridItems.IsAllocated(gridSlot))
            continue;
        aGridItem = &BoardState::gridItems[gridSlot];
        if (aGridItem->mGridY == theRow && aGridItem->mGridItemType == GridItemType::GRIDITEM_LADDER)
        {
            UI::board->FreeGridItem(gridSlot);
        }
    }

    Zombie* aBossZombie = UI::board->GetBossZombie();
    if (aBossZombie && aBossZombie->mBoss->mFireballRow == theRow)
    {
        aBossZombie->BossDestroyIceballInRow(ownerNowNs);
    }
}

//0x5275C0
void Zombie::UpdateZombieJalapenoHead(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (!mHasHead)
        return;

    if (mPhaseCounter.Due(ownerNowNs))
    {
        Lawn::PlayFoley(FoleyType::FOLEY_JALAPENO_IGNITE);
        Lawn::PlayFoley(FoleyType::FOLEY_JUICY);
        UI::board->DoFwoosh(mRow, ScheduledTimeNs(ownerNowNs, mPhaseCounter.mEndNs));
        UI::board->mShakeCounter.Arm(UI::board->mBoardUiTimeNs, 12);
        UI::board->mShakeAmountX = 3;
        UI::board->mShakeAmountY = -4;

#ifdef DO_FIX_BUGS
        if (mMindControlled)
            BurnRow(ownerNowNs, visualNowNs, animationNowNs, mRow);
        else
#endif
        {
            // The high group is the leftmost column. Preserve ascending layer order.
            auto cells = UI::board->OccupiedPlantCells(mRow, 0);
            while (cells)
            {
                const int group = (std::bit_width(cells) - 1) / PLANT_CELL_COUNT;
                const int col = MAX_GRID_SIZE_X - 1 - group;
                const int shift = group * PLANT_CELL_COUNT;
                const int layer = std::countr_zero(cells >> shift);
                cells &= ~(std::uint64_t{1} << (shift + layer));
                unsigned before = PLANT_POOL_CAPACITY;
                while (auto* plant = UI::board->PreviousCellPlant(mRow, col, layer, before))
                {
                    if (!plant->NotOnGround())
                    {
                        ++UI::board->mPlantsEaten;
                        plant->Die(ownerNowNs, visualNowNs, animationNowNs);
                    }
                }
            }
        }

        DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);
    }
}

//0x527750
void Zombie::UpdateZombieGatlingHead(std::int64_t ownerNowNs)
{
    UpdateZombieShooter(*this, ownerNowNs, true);
}

//0x527AA0
void Zombie::UpdateZombieSquashHead(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (mHasHead && mIsEating && mZombiePhase == ZombiePhase::PHASE_SQUASH_PRE_LAUNCH)
    {
        StopEating(ownerNowNs);
        PlayZombieReanim(ownerNowNs, ReanimActions::Common::anim_idle(GetZombieDefinition(mZombieType).mReanimationType), ReanimLoopType::REANIM_LOOP, 200ms, 12.0f);
        UI::board->ExcludeFromScreenCount(*this);
        mHasHead = false;

        if (auto* head = ZombotanyHead())
        {
            head->PlayReanim(ReanimActions::Squash::anim_jumpup, REANIM_PLAY_ONCE_AND_HOLD, 200ms, 24.0f);
            head->SetBoardDrawPlacement(DrawPlacement().Shifted(1));
            head->mOverlayMatrix.m02 = mX + 6.0f;
            head->mOverlayMatrix.m12 = mY - 21.0f;

            auto* body = Effects::ReanimationGet(mBodyReanimID);
            auto& track = body->Tracks()[ZombotanyHeadTrack(mZombieType)];
            const auto previous = body->mStartTimeNs + body->mFrameAgeNs -
                ((body->mPendingTiming & 2) ? static_cast<std::int64_t>(Sexy::gUpdateIntervalNs) : 0);
            AttachmentDetach(track.mAttachmentID, previous, ownerNowNs);
            mLaunchedSquashID = Effects::ReanimationGetID(head);
            head->mOverlayMatrix.m00 = 0.75f;
            head->mOverlayMatrix.m11 = 0.75f;
            head->mOverlayMatrix.m10 = 0.0f;
        }

        mZombiePhase = ZombiePhase::PHASE_SQUASH_RISING;
        mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 95);
    }

    if (mZombiePhase == ZombiePhase::PHASE_SQUASH_RISING)
    {
        int aDestX = UI::board->GridToPixelX(UI::board->PixelToGridXKeepOnBoard((mX), (mY)), mRow);
#ifdef DO_FIX_BUGS
        if (mMindControlled)
        {
            Zombie* aZombie = FindZombieTarget();
            if (aZombie)
            {
                aDestX = aZombie->ZombieTargetLeadX(ownerNowNs, 0.0f);
            }
            else
            {
                aDestX += 90.0f * mScaleZombie;
            }
        }
#endif
        int aPosX = TodAnimateCurveNs(500'000'000, 200'000'000, mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)), 0, static_cast<int>(aDestX - mX), Curves::EaseInOut);
        int aPosY = TodAnimateCurveNs(500'000'000, 200'000'000, mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)), 0, -20, Curves::EaseInOut);

        auto* head = Effects::ReanimationTryToGet(mLaunchedSquashID);
        if (head)
        {
            head->mOverlayMatrix.m02 = mX + aPosX + 6.0f;
            head->mOverlayMatrix.m12 = mY + aPosY - 21.0f;
        }

        if (mPhaseCounter.Due(ownerNowNs))
        {
            if (head)
                head->PlayReanim(ReanimActions::Squash::anim_jumpdown, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 60.0f);
            mZombiePhase = ZombiePhase::PHASE_SQUASH_FALLING;
            mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 10);
        }
    }

    if (mZombiePhase == ZombiePhase::PHASE_SQUASH_FALLING)
    {
        int aPosY = TodAnimateCurveNs(100'000'000, 0, mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)), -20, 74, Curves::Linear);
        int aDestX = UI::board->GridToPixelX(UI::board->PixelToGridXKeepOnBoard((mX), (mY)), mRow);
#ifdef DO_FIX_BUGS
        if (mMindControlled)
        {
            Zombie* aZombie = FindZombieTarget();
            if (aZombie)
            {
                aDestX = aZombie->ZombieTargetLeadX(ownerNowNs, 0.0f);
            }
            else
            {
                aDestX += 90.0f * mScaleZombie;
            }
        }
#endif

        if (auto* head = Effects::ReanimationTryToGet(mLaunchedSquashID))
        {
            head->mOverlayMatrix.m02 = mX + 6.0f + aDestX - mX;
            head->mOverlayMatrix.m12 = mY - 21.0f + aPosY;
        }

        if (mPhaseCounter.Crossed(ownerNowNs, 2))
        {
#ifdef DO_FIX_BUGS
            if (mMindControlled)  // 魅惑修复
            {
                Rect aAttackRect(aDestX - 73, (mY) + 4, 65, 90);  // 具体数值未实测，待定

                Zombie* aZombie = nullptr;
                // 行段路径（2026-10-04 全量转换）：Boss‖mRow 候选集，apply-all 与序无关
                for (ZombieRowCursor rowCursor; UI::board->IterateZombiesInRow(mRow, rowCursor, aZombie, ZombieSide::Normal); )
                {
                    if (aZombie->EffectedByDamage(13U))
                    {
                        Rect aZombieRect = aZombie->GetHorizontalZombieRect();
                        if (GetRectOverlap(aAttackRect, aZombieRect) > (aZombie->mZombieType == ZombieType::ZOMBIE_FOOTBALL ? -20 : 0))
                        {
                            aZombie->TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 1800, 18U);
                        }
                    }
                }
            }
            else
            {
                SquishAllInSquare(ownerNowNs, visualNowNs, animationNowNs, UI::board->PixelToGridXKeepOnBoard((mX), (mY)), mRow, ZombieAttackType::ATTACKTYPE_CHEW);
            }
#else
            SquishAllInSquare(ownerNowNs, visualNowNs, animationNowNs, UI::board->PixelToGridXKeepOnBoard((mX), (mY)), mRow, ZombieAttackType::ATTACKTYPE_CHEW);
#endif
        }

        if (mPhaseCounter.Due(ownerNowNs))
        {
            mZombiePhase = ZombiePhase::PHASE_SQUASH_DONE_FALLING;
            mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 100);

            UI::board->mShakeCounter.Arm(UI::board->mBoardUiTimeNs, 12);
            UI::board->mShakeAmountX = 1;
            UI::board->mShakeAmountY = 4;
            Lawn::PlayFoley(FoleyType::FOLEY_THUMP);
        }
    }

    if (mZombiePhase == ZombiePhase::PHASE_SQUASH_DONE_FALLING && mPhaseCounter.Due(ownerNowNs))
    {
        RemoveLaunchedSquash();

        TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 1800, 9U);
    }
}

//0x527F20
void Zombie::BobsledCrash(std::int64_t ownerNowNs)
{
    mAltitude = 0.0f;
    mZombieRect = Rect(36, 0, 42, 115);
    mZombiePhase = ZombiePhase::PHASE_BOBSLED_CRASHING;
    mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), BOBSLED_CRASH_TIME);
    StartWalkAnim(ownerNowNs, 0ms);

    Reanimation* aLeaderReanim = Effects::ReanimationGet(mBodyReanimID);
    for (int i = 0; i < NUM_BOBSLED_FOLLOWERS; i++)
    {
        Zombie* aFollowerZombie = UI::board->ZombieGet(mFollowerZombieID[i]);
        aFollowerZombie->mZombiePhase = ZombiePhase::PHASE_BOBSLED_CRASHING;
        aFollowerZombie->mPhaseCounter.Arm(aFollowerZombie->ImmobilizedUntil(ownerNowNs), BOBSLED_CRASH_TIME);
        aFollowerZombie->mY = (GetPosYBasedOnRow(mRow));
        aFollowerZombie->mAltitude = 0.0f;
        aFollowerZombie->StartWalkAnim(ownerNowNs, 0ms);

        Reanimation* aFollowerReanim = Effects::ReanimationGet(aFollowerZombie->mBodyReanimID);
        if (aFollowerReanim)
        {
            aFollowerZombie->mVelX = mVelX;
            aFollowerReanim->SeekRatio(RandRangeFloat(0.0f, 1.0f));

            aFollowerReanim->ApplyRate(aLeaderReanim->mAnimRate);
        }
    }
}

//0x528050
void Zombie::UpdateZombieBobsled(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (mZombiePhase == ZombiePhase::PHASE_BOBSLED_CRASHING)
    {
        if (mPhaseCounter.Due(ownerNowNs))
        {
            mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;
            if (GetBobsledPosition() == 0)
            {
                for (int i = 0; i < NUM_BOBSLED_FOLLOWERS; i++)
                {
                    Zombie* aZombie = UI::board->ZombieGet(mFollowerZombieID[i]);
                    aZombie->mRelatedZombieID = ZombieID::ZOMBIEID_NULL;
                    mFollowerZombieID[i] = ZombieID::ZOMBIEID_NULL;
                    aZombie->PickRandomSpeed(ownerNowNs);
                }
                PickRandomSpeed(ownerNowNs);
            }
        }
        return;
    }

    if (mZombiePhase == ZombiePhase::PHASE_BOBSLED_SLIDING)
    {
        if (mPhaseCounter.Due(ownerNowNs))
        {
            mZombiePhase = ZombiePhase::PHASE_BOBSLED_BOARDING;
            PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_bobsled::anim_jump, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 20.0f);
        }
    }
    else
    {
        if (mZombiePhase != ZombiePhase::PHASE_BOBSLED_BOARDING)
            return;

        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        const double aPhase = static_cast<double>(aBodyReanim->SamplePlayback().phaseNs) / aBodyReanim->mPeriodNs;
        int aPosition = GetBobsledPosition();
        if (aPosition == 1 || aPosition == 3)
        {
            mAltitude = TodAnimateCurveFloat(0.0, 1.0, aPhase, 8.0f, 18.0f, Curves::Linear);
        }
        else
        {
            mAltitude = TodAnimateCurveFloat(0.0, 1.0, aPhase, -9.0f, 18.0f, Curves::Linear);
        }
    }

    if (UI::board->mIceTimer[mRow].Remaining(UI::board->mFieldTimeNs) < 5'000'000'000)
            UI::board->mIceTimer[mRow].Arm(UI::board->mFieldTimeNs, 500);
    if ((mX) + 10.0f < UI::board->mIceMinX[mRow] && GetBobsledPosition() == 0 && Sexy::gWholeLegacyTicks > 0)
    {
        TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 6 * Sexy::gWholeLegacyTicks, 8U);
    }
}

//0x528240
void Zombie::DiggerLoseAxe(std::int64_t ownerNowNs)
{
    if (mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING)
    {
        mZombiePhase = ZombiePhase::PHASE_DIGGER_TUNNELING_PAUSE_WITHOUT_AXE;
        mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 200);
        SetAnimRate(ownerNowNs, 0.0f);
        UpdateAnimSpeed(ownerNowNs);
        AttachmentParticleTypeDie(mAttachmentID, ParticleEffect::PARTICLE_DIGGER_TUNNEL);
        StopZombieSound();
    }

    mHasObject = false;
    SetBodyAppearance(ReanimLook::LostPick);
}

//0x528310
void Zombie::UpdateZombieDigger(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{

    switch (mZombiePhase)
    {
    case ZombiePhase::PHASE_DIGGER_TUNNELING: {
        if ((this->mX) < 10.0f)
        {
            this->mAltitude = -120.0f;
            this->mZombiePhase = ZombiePhase::PHASE_DIGGER_RISING;
            this->mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 130);
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_digger::anim_drill, ReanimLoopType::REANIM_LOOP, 0ms, 20.0f);

            Lawn::PlayFoley(FoleyType::FOLEY_DIRT_RISE);
            Lawn::PlayFoley(FoleyType::FOLEY_WAKEUP);
            AttachmentParticleTypeDie(this->mAttachmentID, ParticleEffect::PARTICLE_DIGGER_TUNNEL);
            this->StopZombieSound();

            Effects::AddTodParticle((this->mX) + 60.0f, (this->mY) + 118.0f, this->DrawPlacement().Shifted(1),
                                       ParticleEffect::PARTICLE_DIGGER_RISE, ownerNowNs);
            Reanimation* aDirtReanim = Effects::NewReanimationPtr(mX + 13.0f, mY + 97.0f,
                DrawPlacement().Shifted(1), ReanimationType::REANIM_DIGGER_DIRT, visualNowNs);
            aDirtReanim->mReanimationHolder->InsertIndependent(Effects::ReanimationGetID(aDirtReanim));

            aDirtReanim->ApplyRate(24.0f);
        }
        break;
    }
    case ZombiePhase::PHASE_DIGGER_RISING: {
        if (this->mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)) > Sexy::TicksToNs(40))
        {
            this->mAltitude =
                TodAnimateCurveNs(1'300'000'000, 400'000'000, this->mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)), -120, 20, Curves::EaseOut);
        }
        else
        {
            this->mAltitude = TodAnimateCurveNs(300'000'000, 0, this->mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)), 20, 0, Curves::EaseIn);
        }

        if (this->mPhaseCounter.Crossed(ownerNowNs, 30))
        {
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_digger::anim_landing, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 12.0f);
        }

        if (this->mPhaseCounter.Due(ownerNowNs))
        {
            this->mAltitude = 0.0f;
            this->mZombiePhase = ZombiePhase::PHASE_DIGGER_STUNNED;
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_digger::anim_dizzy, ReanimLoopType::REANIM_LOOP, 100ms, 12.0f);
        }
        break;
    }
    case ZombiePhase::PHASE_DIGGER_TUNNELING_PAUSE_WITHOUT_AXE: {
        if (this->mPhaseCounter.Crossed(ownerNowNs, 150))
        {
            this->AddAttachedReanim(ownerNowNs, visualNowNs, animationNowNs, 23, 93, ReanimationType::REANIM_ZOMBIE_SURPRISE);
        }

        if (this->mPhaseCounter.Due(ownerNowNs))
        {
            this->mAltitude = -120.f;
            this->mZombiePhase = ZombiePhase::PHASE_DIGGER_RISE_WITHOUT_AXE;
            this->mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 130);
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_digger::anim_landing, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 0.0f);

            Lawn::PlayFoley(FoleyType::FOLEY_DIRT_RISE);
            Effects::AddTodParticle((this->mX) + 60.0f, (this->mY) + 118.0f, this->DrawPlacement().Shifted(1),
                                       ParticleEffect::PARTICLE_DIGGER_RISE, ownerNowNs);
            Reanimation* aDirtReanim = Effects::NewReanimationPtr(mX + 13.0f, mY + 97.0f,
                DrawPlacement().Shifted(1), ReanimationType::REANIM_DIGGER_DIRT, visualNowNs);
            aDirtReanim->mReanimationHolder->InsertIndependent(Effects::ReanimationGetID(aDirtReanim));

            aDirtReanim->ApplyRate(24.0f);
        }
        break;
    }
    case ZombiePhase::PHASE_DIGGER_RISE_WITHOUT_AXE: {
        if (this->mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)) > Sexy::TicksToNs(40))
        {
            this->mAltitude =
                TodAnimateCurveNs(1'300'000'000, 400'000'000, this->mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)), -120, 20, Curves::EaseOut);
        }
        else
        {
            this->mAltitude = TodAnimateCurveNs(300'000'000, 0, this->mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)), 20, 0, Curves::EaseIn);
        }

        if (this->mPhaseCounter.Crossed(ownerNowNs, 30))
        {
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_digger::anim_landing, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 12.0f);
        }

        if (this->mPhaseCounter.Due(ownerNowNs))
        {
            this->mAltitude = 0.0f;
            this->mZombiePhase = ZombiePhase::PHASE_DIGGER_WALKING_WITHOUT_AXE;
            this->StartWalkAnim(ownerNowNs, 200ms);
        }
        break;
    }
    case ZombiePhase::PHASE_DIGGER_STUNNED: {
        Reanimation* aBodyReanim = Effects::ReanimationGet(this->mBodyReanimID);
        if (aBodyReanim->mLoopCount > 1)
        {
            this->mZombiePhase = ZombiePhase::PHASE_DIGGER_WALKING;
            this->StartWalkAnim(ownerNowNs, 200ms);
        }
        break;
    }
    default:
        break;
    }
}

//0x528760
ZombieID Zombie::SummonBackupDancer(std::int64_t ownerNowNs, int theRow, int thePosX)
{
    if (!UI::board->RowCanHaveZombieType(theRow, ZombieType::ZOMBIE_BACKUP_DANCER))
        return ZombieID::ZOMBIEID_NULL;

    Zombie* aZombie = UI::board->AddZombie(ZombieType::ZOMBIE_BACKUP_DANCER, mFromWave, ownerNowNs);
    if (aZombie == nullptr)
        return ZombieID::ZOMBIEID_NULL;

    { aZombie->mX = (thePosX); aZombie->mRootBindingGeneration = 0; }
    aZombie->mY = (GetPosYBasedOnRow(theRow));
    aZombie->SetRow(theRow);

    aZombie->mAltitude = ZOMBIE_BACKUP_DANCER_RISE_HEIGHT;
    aZombie->mZombiePhase = ZombiePhase::PHASE_DANCER_RISING;
    aZombie->mPhaseCounter.Arm(aZombie->ImmobilizedUntil(ownerNowNs), 150);
    aZombie->mRelatedZombieID = UI::board->ZombieGetID(this);

    aZombie->SetAnimRate(ownerNowNs, 0.0f);
    if (mMindControlled)
        UI::board->RegisterCharmedZombie(aZombie);

    int aParticleX = (int)(aZombie->mX) + 60;
    int aParticleY = (int)(aZombie->mY) + 110;
    if (aZombie->IsOnHighGround())
    {
        aParticleY -= HIGH_GROUND_HEIGHT;
    }
    auto aPlacement = BoardDrawPlacement::LawnRow(theRow, BoardDrawPlacement::kRowEffect);
    Effects::AddTodParticle(aParticleX, aParticleY, aPlacement, ParticleEffect::PARTICLE_DANCER_RISE, ownerNowNs);
    Lawn::PlayFoley(FoleyType::FOLEY_GRAVESTONE_RUMBLE);

    return UI::board->ZombieGetID(aZombie);
}

//0x528970
// GOTY @Patoke: 0x539000
void Zombie::SummonBackupDancers(std::int64_t ownerNowNs)
{
    if (!mHasHead)
        return;

    // 伴舞召唤偏移表（段表化战役 2026-10-07）：行序 = 循环变量 i，列 =
    // {行偏移, X 偏移}。for 上界 NUM_BACKUP_DANCERS=4 封闭值域，原
    // default: TOD_ASSERT 为纯防御——i 由循环条件保证 0..3，直下标。
    static constexpr int kBackupDancerOffset[NUM_BACKUP_DANCERS][2] = {
        { -1, 0 },    // 0：上一行同列
        { 1, 0 },     // 1：下一行同列
        { 0, -100 },  // 2：同行左移
        { 0, 100 },   // 3：同行右移
    };
    static_assert(sizeof(kBackupDancerOffset) / sizeof(kBackupDancerOffset[0]) == NUM_BACKUP_DANCERS,
        "伴舞偏移槽位须与 NUM_BACKUP_DANCERS 同步");

    for (int i = 0; i < NUM_BACKUP_DANCERS; i++)
    {
        if (UI::board->ZombieTryToGet(mFollowerZombieID[i]) == nullptr)
        {
            const int aRow = mRow + kBackupDancerOffset[i][0];
            const int aPosX = (mX) + kBackupDancerOffset[i][1];
            mFollowerZombieID[i] = SummonBackupDancer(ownerNowNs, aRow, aPosX);
        }
    }
}

//0x528A50
// GOTY @Patoke: 0x5390E0
bool Zombie::NeedsMoreBackupDancers()
{
    for (int i = 0; i < NUM_BACKUP_DANCERS; i++)
    {
        if (UI::board->ZombieTryToGet(mFollowerZombieID[i]) == nullptr)
        {
            if (i == 0 && !UI::board->RowCanHaveZombieType(mRow - 1, ZombieType::ZOMBIE_BACKUP_DANCER))
            {
                continue;
            }

            if (i == 1 && !UI::board->RowCanHaveZombieType(mRow + 1, ZombieType::ZOMBIE_BACKUP_DANCER))
            {
                continue;
            }

            return true;
        }
    }

    return false;
}

//0x528B00
// GOTY @Patoke: 0x53919E
void Zombie::PlayZombieReanim(std::int64_t ownerNowNs, ReanimAction range, ReanimLoopType theLoopType, std::chrono::nanoseconds blendDuration, float theAnimRate)
{
    Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim == nullptr)
        return;

    aBodyReanim->PlayReanim(range, theLoopType, blendDuration, theAnimRate);
    if (theAnimRate != 0.0f)
    {
        mOriginalAnimRate = theAnimRate;
    }
    UpdateAnimSpeed(ownerNowNs);
    if (theLoopType == REANIM_PLAY_ONCE_AND_HOLD && TracksSpawnDeadline(*this))
    {
        // A timed action may start after the body was sampled for this update.
        if (aBodyReanim->mStartTimeNs > ownerNowNs)
            aBodyReanim->RebaseTime(ownerNowNs);
        mPhaseCounter.mEndNs = ActionEndNs(*aBodyReanim);
    }
}


//0x528B80
// GOTY @Patoke: 0x539210
void Zombie::UpdateZombieBackupDancer(std::int64_t ownerNowNs)
{
    if (mIsEating)
        return;

    if (mZombiePhase == ZombiePhase::PHASE_DANCER_RISING)
    {
        mAltitude = TodAnimateCurveNs(1'500'000'000, 0, mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)), ZOMBIE_BACKUP_DANCER_RISE_HEIGHT, 0, Curves::Linear);

        if (mPhaseCounter.Pending(ownerNowNs))
            return;

        if (IsOnHighGround())
        {
            mAltitude = HIGH_GROUND_HEIGHT;
        }
    }

    ZombiePhase aDancerPhase = GetDancerPhase(ownerNowNs);
    if (aDancerPhase != mZombiePhase)
    {
        // Only a changed target phase restarts the animation. GetDancerPhase
        // returns the four dance phases; unrelated zombie phases do not enter
        // this dispatch as the old synthetic 94%-miss benchmark assumed.
        switch (aDancerPhase)
        {
        case ZombiePhase::PHASE_DANCER_DANCING_LEFT:
            mZombiePhase = aDancerPhase;
            PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_backup::anim_walk, ReanimLoopType::REANIM_LOOP, 100ms, 0.0f);
            break;

        case ZombiePhase::PHASE_DANCER_WALK_TO_RAISE:
            mZombiePhase = aDancerPhase;
            PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_backup::anim_armraise, ReanimLoopType::REANIM_LOOP, 100ms, 18.0f);
            Effects::ReanimationTryToGet(mBodyReanimID)->SeekRatio(0.6f);
            break;

        case ZombiePhase::PHASE_DANCER_RAISE_LEFT_1:
        case ZombiePhase::PHASE_DANCER_RAISE_RIGHT_1:
        case ZombiePhase::PHASE_DANCER_RAISE_LEFT_2:
        case ZombiePhase::PHASE_DANCER_RAISE_RIGHT_2:
            mZombiePhase = aDancerPhase;
            PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_backup::anim_armraise, ReanimLoopType::REANIM_LOOP, 100ms, 18.0f);
            break;
        default:
            break;
        }
    }
}

//0x528CA0
// GOTY @Patoke: 0x539360
void Zombie::UpdateZombieDancer(std::int64_t ownerNowNs)
{
    if (mIsEating)
    {
        mSummonCounter.Pause(ownerNowNs, Sexy::gUpdateIntervalNs);
        return;
    }

    const auto startSummon = [&](std::int64_t startNs) {
        PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_disco::anim_point, REANIM_PLAY_ONCE_AND_HOLD, 200ms, 24.0f);
        auto* body = Effects::ReanimationGet(mBodyReanimID);
        body->RebaseTime(startNs);
        mPhaseCounter.mEndNs = Sexy::Deadline::Add(startNs, body->mPeriodNs);
    };
    if (mSummonCounter.Crossed(ownerNowNs))
    {
        if (GetDancerFrame(ownerNowNs) == 12 && mHasHead && (mX) < 700.0f)
        {
            mZombiePhase = ZombiePhase::PHASE_DANCER_SNAPPING_FINGERS_WITH_LIGHT;
            startSummon(mSummonCounter.mEndNs);
        }
        else
        {
            mSummonCounter.Arm(ImmobilizedUntil(ownerNowNs), 1);
        }
    }

    if (mZombiePhase == ZombiePhase::PHASE_DANCER_DANCING_IN)
    {
        if (mHasHead && mPhaseCounter.Due(ownerNowNs))
        {
            mZombiePhase = ZombiePhase::PHASE_DANCER_SNAPPING_FINGERS;
            startSummon(ScheduledTimeNs(ownerNowNs, mPhaseCounter.mEndNs));
            PickRandomSpeed(ownerNowNs);
        }
    }
    else if (mZombiePhase == ZombiePhase::PHASE_DANCER_SNAPPING_FINGERS || mZombiePhase == ZombiePhase::PHASE_DANCER_SNAPPING_FINGERS_WITH_LIGHT)
    {
        Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
        if (aBodyReanim->mLoopCount > 0)
        {
            if (mZombiePhase == ZombiePhase::PHASE_DANCER_SNAPPING_FINGERS && UI::board->CountZombiesOnScreen() <= 15)
            {
                Lawn::PlayFoley(FoleyType::FOLEY_DANCER);
            }

            const auto birthNs = mPhaseCounter.mEndNs > 0 ? std::min(mPhaseCounter.mEndNs, ownerNowNs) : ownerNowNs;
            SummonBackupDancers(birthNs);
            mZombiePhase = ZombiePhase::PHASE_DANCER_SNAPPING_FINGERS_HOLD;
            mPhaseCounter.Arm(ImmobilizedUntil(birthNs), 200);
        }
    }
    else
    {
        if (mZombiePhase == ZombiePhase::PHASE_DANCER_SNAPPING_FINGERS_HOLD)
        {
            if (mPhaseCounter.Pending(ownerNowNs))
                return;

            mZombiePhase = ZombiePhase::PHASE_DANCER_DANCING_LEFT;
            PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_disco::anim_walk, ReanimLoopType::REANIM_LOOP, 200ms, 0.0f);
        }

        ZombiePhase aDancerPhase = GetDancerPhase(ownerNowNs);
        if (aDancerPhase != mZombiePhase)
        {
            // Dispatch only a changed target dance phase. The archived random
            // phase-domain benchmark did not model this outer state-change gate.
            switch (aDancerPhase)
            {
            case ZombiePhase::PHASE_DANCER_DANCING_LEFT:
                mZombiePhase = aDancerPhase;
                PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_disco::anim_walk, ReanimLoopType::REANIM_LOOP, 100ms, 0.0f);
                break;

            case ZombiePhase::PHASE_DANCER_WALK_TO_RAISE:
                mZombiePhase = aDancerPhase;
                PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_disco::anim_armraise, ReanimLoopType::REANIM_LOOP, 100ms, 18.0f);
                Effects::ReanimationTryToGet(mBodyReanimID)->SeekRatio(0.6f);
                break;

            case ZombiePhase::PHASE_DANCER_RAISE_LEFT_1:
            case ZombiePhase::PHASE_DANCER_RAISE_RIGHT_1:
            case ZombiePhase::PHASE_DANCER_RAISE_LEFT_2:
            case ZombiePhase::PHASE_DANCER_RAISE_RIGHT_2:
                mZombiePhase = aDancerPhase;
                PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_disco::anim_armraise, ReanimLoopType::REANIM_LOOP, 100ms, 18.0f);
                break;
            default:
                break;
            }
        }

        if (mHasHead && mSummonCounter.Due(ownerNowNs) && NeedsMoreBackupDancers())
        {
            mSummonCounter.Arm(ImmobilizedUntil(ownerNowNs), 100);
        }
    }
}

//0x528EC0
void Zombie::UpdateZombieRiseFromGrave(std::int64_t ownerNowNs)
{
    if (mInPool)
    {
        mAltitude = TodAnimateCurveNs(500'000'000, 0, mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)), -150, -40, Curves::Linear) * mScaleZombie;
    }
    else
    {
        mAltitude = TodAnimateCurveNs(500'000'000, 0, mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)), -200, 0, Curves::Linear);
    }

    if (mPhaseCounter.Due(ownerNowNs))
    {
        mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;

        if (IsOnHighGround())
        {
            mAltitude = HIGH_GROUND_HEIGHT;
        }

        if (mInPool)
        {
            ReanimIgnoreClipRect(ReanimTrackId::Zombie_duckytube, true);
            ReanimIgnoreClipRect(ReanimTrackId::Zombie_whitewater, true);
            ReanimIgnoreClipRect(ReanimTrackId::Zombie_outerarm_hand, true);
            ReanimIgnoreClipRect(ReanimTrackId::None /* Zombie_innerarm3 不在映射表：原版回退轨道 0 */, true);
        }
    }
}

void Zombie::DragUnder(std::int64_t ownerNowNs)
{
    mZombieHeight = ZombieHeight::HEIGHT_DRAGGED_UNDER;
    StopEating(ownerNowNs);
    ReanimReenableClipping();
}

//0x528F70
bool Zombie::ZombiquariumFindClosestBrain(std::int64_t ownerNowNs)
{
    if (UI::board->HasLevelAwardDropped() || mBodyHealth > 150)
        return false;

    GridItem* aBrainClosest = nullptr;
    float aDistanceClosest = 0.0f;
    GridItem* aGridItem = nullptr;
    for (unsigned gridSlot = 0; gridSlot < BoardState::gridItems.AllocationEnd(); ++gridSlot)
    {
        if (!BoardState::gridItems.IsAllocated(gridSlot))
            continue;
        aGridItem = &BoardState::gridItems[gridSlot];
        if (aGridItem->mGridItemType == GridItemType::GRIDITEM_BRAIN &&
            ownerNowNs - aGridItem->mStateStartTimeNs >= 150'000'000)
        {
            float aDistance = Distance2D(aGridItem->mPosX + 15.0f, aGridItem->mPosY + 15.0f, (mX) + 50.0f, (mY) + 40.0f);
            if (aBrainClosest == nullptr || aDistance < aDistanceClosest)
            {
                aDistanceClosest = aDistance;
                aBrainClosest = aGridItem;
            }
        }
    }

    if (aBrainClosest)
    {
        if (aDistanceClosest < 50.0f)
        {
            UI::board->FreeGridItem(BoardState::gridItems.IndexOf(aBrainClosest));
            Lawn::PlayFoley(FoleyType::FOLEY_SLURP);

            mBodyHealth += 200;
            if (mBodyHealth > mBodyMaxHealth)
            {
                mBodyHealth = mBodyMaxHealth;
            }

            PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_snorkle::anim_aquarium_bite, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 100ms, 24.0f);
            mZombiePhase = ZombiePhase::PHASE_ZOMBIQUARIUM_BITE;
            mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 200);
            return false;
        }

        float aRangeY = aBrainClosest->mPosY + 15.0f - ((mY) + 40.0f);
        float aRangeX = aBrainClosest->mPosX + 15.0f - ((mX) + 50.0f);
        mVelZ = atan2(aRangeY, aRangeX);
        if (mVelZ < 0.0f)
        {
            mVelZ += PI * 2;
        }

        mZombiePhase = ZombiePhase::PHASE_ZOMBIQUARIUM_ACCEL;
        return true;
    }

    return false;
}

//0x5291E0
void Zombie::UpdateZombiquarium(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    if (IsDeadOrDying())
        return;

    //float& num2 = mVelX; // unused
    Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
    if (mZombiePhase == ZombiePhase::PHASE_ZOMBIQUARIUM_BITE)
    {
        if (aBodyReanim->mLoopCount > 0)
        {
            float aAnimRate = RandRangeFloat(8.0f, 10.0f);
            PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_snorkle::anim_aquarium_swim, ReanimLoopType::REANIM_LOOP, 200ms, aAnimRate);

            mZombiePhase = ZombiePhase::PHASE_ZOMBIQUARIUM_DRIFT;
            mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 100);
        }
    }
    else if (!ZombiquariumFindClosestBrain(ownerNowNs) && mPhaseCounter.Due(ownerNowNs))
    {
        int aPhaseHit = Rand(7);
        if (aPhaseHit <= 4)
        {
            mZombiePhase = ZombiePhase::PHASE_ZOMBIQUARIUM_ACCEL;
            mVelZ = RandRangeFloat(0.0f, PI * 2);
            mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), RandRangeInt(300, 1000));

            aBodyReanim->ApplyRate(RandRangeFloat(15.0f, 20.0f));
        }
        //else if (aPhaseHit == 4)
        //{
        //    mZombiePhase = ZombiePhase::PHASE_ZOMBIQUARIUM_DRIFT;
        //    mVelZ = PI * 1.5f;
        //    mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), RandRangeInt(300, 1000));
        //    aBodyReanim->ApplyRate(RandRangeFloat(8.0f, 10.0f));
        //}
        else if (aPhaseHit == 5)
        {
            mZombiePhase = ZombiePhase::PHASE_ZOMBIQUARIUM_BACK_AND_FORTH;
            mVelZ = 0.0f;
            mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), RandRangeInt(300, 1000));

            aBodyReanim->ApplyRate(RandRangeFloat(15.0f, 20.0f));
        }
        else
        {
            mZombiePhase = ZombiePhase::PHASE_ZOMBIQUARIUM_BACK_AND_FORTH;
            mVelZ = PI;
            mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), RandRangeInt(300, 1000));

            aBodyReanim->ApplyRate(RandRangeFloat(15.0f, 20.0f));
        }
    }

    float aVelX = cos(mVelZ);
    float aVelY = sin(mVelZ);
    bool aIsOutOfBounds = false;
    if ((mX) < 0.0f && aVelX < 0.0f)
    {
        aIsOutOfBounds = true;
    }
    else if ((mX) > 680.0f && aVelX > 0.0f)
    {
        aIsOutOfBounds = true;
    }
    else if ((mY) < 100.0f && aVelY < 0.0f)
    {
        aIsOutOfBounds = true;
    }
    else if ((mY) > 400.0f && aVelY > 0.0f)
    {
        aIsOutOfBounds = true;
    }

    float aMaxSpeed = 0.5f;
    if (aIsOutOfBounds)
    {
        aMaxSpeed = mVelX * 0.3f;
        if (mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)) > 1'000'000'000)
            mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 100);
    }
    else if (mZombiePhase == ZombiePhase::PHASE_ZOMBIQUARIUM_ACCEL)
    {
        aMaxSpeed = 0.5f;
    }
    else if (mZombiePhase == ZombiePhase::PHASE_ZOMBIQUARIUM_BACK_AND_FORTH)
    {
        if ((mX) < 200.0f && aVelX < 0.0f)
        {
            mVelZ = 0.0f;
        }

        if ((mX) > 550.0f && aVelX > 0.0f)
        {
            mVelZ = PI;
        }

        aMaxSpeed = 0.3f;
    }
    else if (mZombiePhase == ZombiePhase::PHASE_ZOMBIQUARIUM_DRIFT || mZombiePhase == ZombiePhase::PHASE_ZOMBIQUARIUM_BITE)
    {
        aMaxSpeed = 0.05f;
    }

    mVelX = std::min(aMaxSpeed, mVelX + Sexy::UpdateDelta(0.01f));
    aVelX *= mVelX;
    aVelY *= mVelX;
    mRootBindingGeneration = 0;
    mX += Sexy::UpdateDelta(aVelX);
    mY += Sexy::UpdateDelta(aVelY);

    if (!UI::board->HasLevelAwardDropped())
    {
        if (mSummonCounter.Crossed(ownerNowNs))
        {
            Lawn::PlayFoley(FoleyType::FOLEY_SPAWN_SUN);
            const auto birthNs = mSummonCounter.mEndNs;
            UI::board->AddPickup(mX + 50, mY + 40, PICKUP_SUN, PICKUP_MOTION_FROM_PLANT, birthNs);
            mSummonCounter.Arm(ImmobilizedUntil(birthNs), RandRangeInt(1000, 1500));
        }

        if (ZombieAgeCrossedPeriod(aStatusNowNs-mBirthTimeNs, Sexy::gUpdateIntervalNs, 1'000'000'000))
        {
            TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 10, 8U);
            if (IsDeadOrDying())
            {
                Lawn::PlaySample(SOUND_ZOMBAQUARIUM_DIE);
            }
        }
    }
}

//0x5295F0
void Zombie::UpdateZombiePool(std::int64_t ownerNowNs)
{
    if (mZombieHeight == ZombieHeight::HEIGHT_OUT_OF_POOL)
    {
        AdvanceVelocity(mAltitude, mZombieType == ZombieType::ZOMBIE_SNORKEL ? 2.0f : 1.0f,
            Sexy::gUpdateIntervalNs, ownerNowNs, mAltitudeMotion);

        if (mAltitude >= 0.0f)
        {
            mAltitude = 0.0f;
            mAltitudeMotion = {};
            mZombieHeight = ZombieHeight::HEIGHT_ZOMBIE_NORMAL;
            mInPool = false;
        }
    }
    else if (mZombieHeight == ZombieHeight::HEIGHT_IN_TO_POOL)
    {
        AdvanceVelocity(mAltitude, -1.0f, Sexy::gUpdateIntervalNs, ownerNowNs, mAltitudeMotion);
        int aDepth = -40 * mScaleZombie;
        if (mAltitude <= aDepth)
        {
            mAltitude = aDepth;
            mAltitudeMotion = {};
            mZombieHeight = ZombieHeight::HEIGHT_ZOMBIE_NORMAL;
            StartWalkAnim(ownerNowNs, 0ms);
        }
    }
    else if (mZombieHeight == ZombieHeight::HEIGHT_DRAGGED_UNDER)
    {
        AdvanceVelocity(mAltitude, -1.0f, Sexy::gUpdateIntervalNs, ownerNowNs, mAltitudeMotion);
    }
}

//0x5296E0
void Zombie::UpdateZombieHighGround(std::int64_t ownerNowNs)
{
    if (mZombieType == ZombieType::ZOMBIE_POGO)
        return;

    if (mZombieHeight == ZombieHeight::HEIGHT_UP_TO_HIGH_GROUND)
    {
        AdvanceVelocity(mAltitude, 1.0f, Sexy::gUpdateIntervalNs, ownerNowNs, mAltitudeMotion);
        if (mAltitude >= HIGH_GROUND_HEIGHT)
        {
            mAltitude = HIGH_GROUND_HEIGHT;
            mAltitudeMotion = {};
            mZombieHeight = ZombieHeight::HEIGHT_ZOMBIE_NORMAL;
        }
    }
    else if (mZombieHeight == ZombieHeight::HEIGHT_DOWN_OFF_HIGH_GROUND)
    {
        AdvanceVelocity(mAltitude, -1.0f, Sexy::gUpdateIntervalNs, ownerNowNs, mAltitudeMotion);
        if (mAltitude <= 0.0f)
        {
            mAltitude = 0.0f;
            mAltitudeMotion = {};
            mZombieHeight = ZombieHeight::HEIGHT_ZOMBIE_NORMAL;
            mOnHighGround = false;
        }
    }
}

//0x529770
void Zombie::UpdateZombieFalling(std::int64_t ownerNowNs, float theAdditionalRate)
{
    const float fallingRate = mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT ? -2.0f : -1.0f;
    const float rate = fallingRate + theAdditionalRate;
    AdvanceVelocity(mAltitude, rate, Sexy::gUpdateIntervalNs, ownerNowNs, mAltitudeMotion);

    int aGroundHeight = 0;
    if (IsOnHighGround())
    {
        aGroundHeight = HIGH_GROUND_HEIGHT;
    }
    if (theAdditionalRate != 0)
    {
        // Falling runs before the flyer's additional gravity. Find the first
        // 10ms tick whose intermediate falling sample reaches the ground.
        // At that tick the legacy result is ground + additionalRate; carry
        // the remaining time on this new linear segment rather than clamping
        // to ground + additionalRate * the outer update's duration.
        const double eventTicks = std::max(1.0, std::ceil(1.0 +
            (mAltitudeMotion.origin + fallingRate - aGroundHeight) / -double(rate)));
        const double eventNs = eventTicks * 10'000'000.0;
        const auto ageNs = ReanimClock::Subtract(ownerNowNs, mAltitudeMotion.startTimeNs);
        if (eventNs <= double(ageNs))
        {
            const auto remaining = ageNs - static_cast<std::int64_t>(eventNs);
            mAltitudeMotion.origin = static_cast<float>(aGroundHeight + theAdditionalRate);
            mAltitudeMotion.startTimeNs = ReanimClock::Subtract(ownerNowNs, remaining);
            mAltitudeMotion.rate = theAdditionalRate;
            mAltitude = CheckedPosition(mAltitudeMotion.origin +
                double(theAdditionalRate) * double(remaining) / 10'000'000.0);
            mZombieHeight = ZombieHeight::HEIGHT_ZOMBIE_NORMAL;
        }
    }
    else if (mAltitude <= aGroundHeight)
    {
        mAltitude = aGroundHeight;
        mAltitudeMotion = {};
        mZombieHeight = ZombieHeight::HEIGHT_ZOMBIE_NORMAL;
    }
}

//0x5297F0
// GOTY @Patoke: 0x522CE0
void Zombie::OverrideParticleScale(TodParticleCluster* aParticle)
{
    if (aParticle)
    {
        aParticle->OverrideScale(mScaleZombie);
    }
}

//0x529810
// GOTY @Patoke: 0x539F60
void Zombie::ApplyParticleAppearance(std::int64_t ownerNowNs, TodParticleCluster* group)
{
    if (!group)
        return;
    const bool tint = mMindControlled || mChilledEndTimeNs > ownerNowNs || mIceTrapEndTimeNs > ownerNowNs;
    const Color color = mMindControlled ? ZOMBIE_MINDCONTROLLED_COLOR : Color(75, 75, 255, 255);
    for (auto& emitter : group->Emitters())
    {
        emitter.mScaleOverride = mScaleZombie;
        if (tint)
        {
            emitter.mColorOverride = color;
            emitter.mExtraAdditiveDrawOverride = true;
        }
    }
}

//0x529870
// GOTY @Patoke: 0x539FC0
void Zombie::DropFlag(std::int64_t ownerNowNs)
{
    if (mZombieType != ZombieType::ZOMBIE_FLAG || !mHasObject)
        return;

    if (auto* body = Effects::ReanimationTryToGet(mBodyReanimID))
        AttachmentReanimTypeDie(body->Tracks()[ReanimTracks::Zombie::Zombie_flaghand].mAttachmentID, REANIM_FLAG);
    SetBodyAppearance(ReanimLook::LostFlag);
    mHasObject = false;

    float aFlagPosX, aFlagPosY;
    GetTrackPosition(ReanimTrackId::Zombie_flaghand, aFlagPosX, aFlagPosY);
    auto* aParticle = Effects::ParticleTryToGet(Effects::AddTodParticle(aFlagPosX + 6.0f, aFlagPosY - 45.0f, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_ZOMBIE_FLAG, ownerNowNs));
    ApplyParticleAppearance(ownerNowNs, aParticle);
}

//0x529970
void Zombie::DropPole()
{
    if (mZombieType != ZombieType::ZOMBIE_POLEVAULTER)
        return;

    SetBodyAppearance(ReanimLook::LostPole);
}

bool Zombie::CanLoseBodyParts()
{
    return
        mZombieType != ZombieType::ZOMBIE_ZAMBONI &&
        mZombieType != ZombieType::ZOMBIE_BUNGEE &&
        mZombieType != ZombieType::ZOMBIE_CATAPULT &&
        mZombieType != ZombieType::ZOMBIE_GARGANTUAR &&
        mZombieType != ZombieType::ZOMBIE_REDEYE_GARGANTUAR &&
        mZombieType != ZombieType::ZOMBIE_BOSS &&
        mZombieHeight != ZombieHeight::HEIGHT_ZOMBIQUARIUM &&
        !IsFlying() &&
        !IsBobsledTeamWithSled();
}

void Zombie::SetupReanimForLostHead()
{
    SetBodyAppearance(ReanimLook::Headless);
}

namespace
{
struct ZombieHeadParticleVariant
{
    std::uint32_t mNormal;
    std::uint32_t mMowered;
    std::uint32_t mPool;
};

#define ZOMBIE_HEAD_PARTICLE_VARIANT(type, suffix) \
    aVariants[ZombieType::ZOMBIE_##type] = { static_cast<std::uint32_t>(ParticleVariants::ZombieHead::ZombieHead##suffix), \
      static_cast<std::uint32_t>(ParticleVariants::MoweredZombieHead::MoweredZombieHead##suffix), \
      static_cast<std::uint32_t>(ParticleVariants::ZombieHeadPool::ZombieHeadPool##suffix) }
constexpr auto kZombieHeadParticleVariants = [] {
    std::array<ZombieHeadParticleVariant, ZombieType::NUM_ZOMBIE_TYPES> aVariants{};
    ZOMBIE_HEAD_PARTICLE_VARIANT(POLEVAULTER, Polevaulter);
    ZOMBIE_HEAD_PARTICLE_VARIANT(FOOTBALL, Football);
    ZOMBIE_HEAD_PARTICLE_VARIANT(DANCER, Dancer);
    ZOMBIE_HEAD_PARTICLE_VARIANT(BACKUP_DANCER, BackupDancer);
    ZOMBIE_HEAD_PARTICLE_VARIANT(SNORKEL, Snorkel);
    ZOMBIE_HEAD_PARTICLE_VARIANT(BOBSLED, Bobsled);
    ZOMBIE_HEAD_PARTICLE_VARIANT(DOLPHIN_RIDER, DolphinRider);
    ZOMBIE_HEAD_PARTICLE_VARIANT(DIGGER, Digger);
    ZOMBIE_HEAD_PARTICLE_VARIANT(YETI, Yeti);
    ZOMBIE_HEAD_PARTICLE_VARIANT(LADDER, Ladder);
    ZOMBIE_HEAD_PARTICLE_VARIANT(IMP, Imp);
    return aVariants;
}();
#undef ZOMBIE_HEAD_PARTICLE_VARIANT

constexpr std::uint32_t GetZombieHeadParticleVariant(ParticleEffect theBase, ZombieType theType)
{
    const unsigned aTypeIndex = static_cast<unsigned>(theType);
    if (aTypeIndex >= kZombieHeadParticleVariants.size())
    {
        return 0;
    }
    const ZombieHeadParticleVariant& aVariant = kZombieHeadParticleVariants[aTypeIndex];
    switch (theBase)
    {
    case ParticleEffect::PARTICLE_ZOMBIE_HEAD: return aVariant.mNormal;
    case ParticleEffect::PARTICLE_MOWERED_ZOMBIE_HEAD: return aVariant.mMowered;
    case ParticleEffect::PARTICLE_ZOMBIE_HEAD_POOL: return aVariant.mPool;
    default: return 0;
    }
}
} // namespace

//0x529A30
// GOTY @Patoke: 0x53A1DB
void Zombie::DropHead(std::int64_t ownerNowNs, unsigned int theDamageFlags)
{
    const auto aStatusNowNs = ownerNowNs;

    if (!CanLoseBodyParts() || !mHasHead)
        return;

    if (mButteredEndTimeNs > aStatusNowNs)
    {
        SetImmobilization(StatusChangeBase(ownerNowNs), mIceTrapEndTimeNs, 0);
        UpdateAnimSpeed(ownerNowNs);
    }

    UI::board->ExcludeFromScreenCount(*this);
    mHasHead = false;
    SetupReanimForLostHead();
    if (TestBit(theDamageFlags, DamageFlags::DAMAGE_DOESNT_LEAVE_BODY))
    {
        return;
    }

    if (Zombie::IsZombotany(mZombieType))
    {
        if (auto* head = ZombotanyHead())
        {
            auto* body = Effects::ReanimationGet(mBodyReanimID);
            auto& id = body->Tracks()[ZombotanyHeadTrack(mZombieType)].mAttachmentID;
            AttachmentReanimTypeDie(id, head->mReanimationType);
        }
        return;
    }

    auto aPlacement = DrawPlacement().Shifted(1);
    float aPosX, aPosY;
    GetHeadPosition(aPosX, aPosY);

    ParticleEffect aEffect = ParticleEffect::PARTICLE_ZOMBIE_HEAD;
    if (mZombiePhase == ZombiePhase::PHASE_ZOMBIE_MOWERED)
    {
        aEffect = ParticleEffect::PARTICLE_MOWERED_ZOMBIE_HEAD;
    }
    else if (mInPool)
    {
        aEffect = ParticleEffect::PARTICLE_ZOMBIE_HEAD_POOL;
    }
    if (mZombieType == ZombieType::ZOMBIE_DANCER)
    {
        aPlacement = DrawPlacement().Shifted(-1);
    }
    if (mZombieType == ZombieType::ZOMBIE_NEWSPAPER)
    {
        aEffect = ParticleEffect::PARTICLE_ZOMBIE_NEWSPAPER_HEAD;
    }
    else if (mZombieType == ZombieType::ZOMBIE_POGO)
    {
        PogoBreak(ownerNowNs, theDamageFlags);
        aEffect = ParticleEffect::PARTICLE_ZOMBIE_POGO_HEAD;
    }
    else if (mZombieType == ZombieType::ZOMBIE_BALLOON)
    {
        SetBodyAppearance(ReanimLook::LostHat);
        aEffect = ParticleEffect::PARTICLE_ZOMBIE_BALLOON_HEAD;
    }
    else if (mZombieType == ZombieType::ZOMBIE_POLEVAULTER)
    {
        DropPole();
    }
    else if (mZombieType == ZombieType::ZOMBIE_FLAG)
    {
        DropFlag(ownerNowNs);
    }

    const std::uint32_t aVariant = GetZombieHeadParticleVariant(aEffect, mZombieType);
    auto* aParticle = Effects::ParticleTryToGet(Effects::AddTodParticle(aPosX, aPosY, aPlacement, aEffect, ownerNowNs, aVariant));
    ApplyParticleAppearance(ownerNowNs, aParticle);
    if (aParticle)
    {
        if (mZombieType == ZombieType::ZOMBIE_DANCER)
        {
            // @Patoke: added new assets
            SetBodyAppearance(ReanimLook::LostGlasses);
        }
        else if (mZombieType == ZombieType::ZOMBIE_BACKUP_DANCER)
        {
            // @Patoke: added new assets
            SetBodyAppearance(ReanimLook::LostChops);
        }
    }

    Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
    if (UI::board->mMustacheMode && aBodyReanim && aBodyReanim->TrackExists(ReanimTrackId::Zombie_mustache))
    {
        SetBodyAppearance(ReanimLook::Shaved);

        const std::uint32_t aMustacheOption = aBodyReanim->VariantOption(ReanimTrackId::Zombie_mustache);
        auto aMustacheVariant = ParticleVariants::ZombieMustache::Default;
        if (aMustacheOption == ReanimOptions::Zombie::Zombie_mustache::ZOMBIE_MUSTACHE2)
        {
            aMustacheVariant = ParticleVariants::ZombieMustache::ZombieMustache2;
        }
        else if (aMustacheOption == ReanimOptions::Zombie::Zombie_mustache::ZOMBIE_MUSTACHE3)
        {
            aMustacheVariant = ParticleVariants::ZombieMustache::ZombieMustache3;
        }
        auto* aMustacheParticle = Effects::ParticleTryToGet(Effects::AddTodParticle(aPosX, aPosY, aPlacement,
            ParticleEffect::PARTICLE_ZOMBIE_MUSTACHE, ownerNowNs, static_cast<std::uint32_t>(aMustacheVariant)));
        ApplyParticleAppearance(ownerNowNs, aMustacheParticle);
    }
    if (UI::board->mFutureMode && aBodyReanim && aBodyReanim->mReanimationType == ReanimationType::REANIM_ZOMBIE)
    {
        const std::uint32_t aHeadOption = aBodyReanim->VariantOption(ReanimTrackId::anim_head1);
        int aFrame = -1;
        if (aHeadOption >= ReanimOptions::Zombie::anim_head1::ZOMBIE_HEAD_SUNGLASSES1 &&
            aHeadOption <= ReanimOptions::Zombie::anim_head1::ZOMBIE_HEAD_SUNGLASSES4)
        {
            aFrame = static_cast<int>(aHeadOption - ReanimOptions::Zombie::anim_head1::ZOMBIE_HEAD_SUNGLASSES1);
        }

        if (aFrame != -1)
        {
            auto* aSunglassParticle = Effects::ParticleTryToGet(Effects::AddTodParticle(aPosX, aPosY, aPlacement, ParticleEffect::PARTICLE_ZOMBIE_SUNGLASS, ownerNowNs));
            ApplyParticleAppearance(ownerNowNs, aSunglassParticle);
            if (aSunglassParticle)
            {
                aSunglassParticle->OverrideFrame(aFrame);
            }
        }
    }
    if (UI::board->mPinataMode && mZombiePhase != ZombiePhase::PHASE_ZOMBIE_MOWERED)
    {
        Effects::AddTodParticle(aPosX, aPosY, aPlacement, ParticleEffect::PARTICLE_ZOMBIE_PINATA, ownerNowNs);
        OverrideParticleScale(aParticle); // Weird, TODO: test the Pinata Mode
    }

    Lawn::PlayFoley(FoleyType::FOLEY_LIMBS_POP);
}

// GOTY @Patoke: 0x53A730
// 断臂外观表：{断口取位轨道, 外观轨道, 编译期选项}，按 ZombieType 直下标。
// 每个有断臂外观的 family 均将对应轨道的断臂选项编译为 1。
// 默认行=普通外臂（等价原 switch default）；POGO 额外三处覆写与 FLAG 头部旗面
// 为异构特例，表外保留（见函数体）。槽位脚本从枚举真值（剥块注释）生成。
namespace
{
struct LostArmOverride
{
    ReanimTrackId mPositionTrack;
    ReanimTrackId mOverrideTrack;
    std::uint32_t mArmOption;
};
constexpr LostArmOverride kLostArmOverrides[ZombieType::NUM_ZOMBIE_TYPES] = {
    /* [0]  ZOMBIE_NORMAL          */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [1]  ZOMBIE_FLAG            */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [2]  ZOMBIE_TRAFFIC_CONE    */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [3]  ZOMBIE_POLEVAULTER     */ { ReanimTrackId::Zombie_polevaulter_outerarm_lower, ReanimTrackId::Zombie_polevaulter_outerarm_upper, 1 },
    /* [4]  ZOMBIE_PAIL            */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [5]  ZOMBIE_NEWSPAPER       */ { ReanimTrackId::Zombie_paper_leftarm_lower, ReanimTrackId::Zombie_paper_leftarm_upper, 1 },
    /* [6]  ZOMBIE_DOOR            */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [7]  ZOMBIE_FOOTBALL        */ { ReanimTrackId::zombie_football_leftarm_hand, ReanimTrackId::zombie_football_leftarm_upper, 1 },
    /* [8]  ZOMBIE_DANCER          */ { ReanimTrackId::Zombie_disco_outerarm_lower, ReanimTrackId::Zombie_disco_outerarm_upper, 1 },
    /* [9]  ZOMBIE_BACKUP_DANCER   */ { ReanimTrackId::Zombie_disco_outerarm_lower, ReanimTrackId::Zombie_disco_outerarm_upper, 1 },
    /* [10] ZOMBIE_DUCKY_TUBE      */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [11] ZOMBIE_SNORKEL         */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_snorkle_outerarm_upper, 1 },
    /* [12] ZOMBIE_ZAMBONI         */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [13] ZOMBIE_BOBSLED         */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_dolphinrider_outerarm_upper, 1 },
    /* [14] ZOMBIE_DOLPHIN_RIDER   */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_dolphinrider_outerarm_upper, 1 },
    /* [15] ZOMBIE_JACK_IN_THE_BOX */ { ReanimTrackId::Zombie_jackbox_outerarm_lower, ReanimTrackId::Zombie_jackbox_outerarm_lower, 1 },
    /* [16] ZOMBIE_BALLOON         */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [17] ZOMBIE_DIGGER          */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_digger_outerarm_upper, 1 },
    /* [18] ZOMBIE_POGO            */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [19] ZOMBIE_YETI            */ { ReanimTrackId::Zombie_outerarm_hand, ReanimTrackId::Zombie_yeti_outerarm_upper, 1 },
    /* [20] ZOMBIE_BUNGEE          */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [21] ZOMBIE_LADDER          */ { ReanimTrackId::Zombie_outerarm_hand, ReanimTrackId::Zombie_ladder_outerarm_upper, 1 },
    /* [22] ZOMBIE_CATAPULT        */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [23] ZOMBIE_GARGANTUAR      */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [24] ZOMBIE_IMP             */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_imp_outerarm_upper, 1 },
    /* [25] ZOMBIE_BOSS            */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [26] ZOMBIE_PEA_HEAD        */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [27] ZOMBIE_WALLNUT_HEAD    */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [28] ZOMBIE_JALAPENO_HEAD   */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [29] ZOMBIE_GATLING_HEAD    */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [30] ZOMBIE_SQUASH_HEAD     */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [31] ZOMBIE_TALLNUT_HEAD    */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
    /* [32] ZOMBIE_REDEYE_GARGANTUAR */ { ReanimTrackId::Zombie_outerarm_lower, ReanimTrackId::Zombie_outerarm_upper, 1 },
};
static_assert(sizeof(kLostArmOverrides) / sizeof(kLostArmOverrides[0]) == (int)ZombieType::NUM_ZOMBIE_TYPES,
    "断臂覆写槽位须与 ZombieType 枚举尾同步");
}  // namespace

namespace
{


}  // namespace

namespace
{
struct ZombieArmParticleVariant
{
    std::uint32_t mNormal;
    std::uint32_t mMowered;
};

#define ZOMBIE_ARM_PARTICLE_VARIANT(type, suffix) \
    aVariants[ZombieType::ZOMBIE_##type] = { static_cast<std::uint32_t>(ParticleVariants::ZombieArm::ZombieArm##suffix), \
      static_cast<std::uint32_t>(ParticleVariants::MoweredZombieArm::MoweredZombieArm##suffix) }
constexpr auto kZombieArmParticleVariants = [] {
    std::array<ZombieArmParticleVariant, ZombieType::NUM_ZOMBIE_TYPES> aVariants{};
    ZOMBIE_ARM_PARTICLE_VARIANT(POLEVAULTER, Hand);
    ZOMBIE_ARM_PARTICLE_VARIANT(NEWSPAPER, Newspaper);
    ZOMBIE_ARM_PARTICLE_VARIANT(FOOTBALL, Football);
    ZOMBIE_ARM_PARTICLE_VARIANT(DANCER, Dancer);
    ZOMBIE_ARM_PARTICLE_VARIANT(BACKUP_DANCER, BackupDancer);
    ZOMBIE_ARM_PARTICLE_VARIANT(BOBSLED, Bobsled);
    ZOMBIE_ARM_PARTICLE_VARIANT(DOLPHIN_RIDER, Hand);
    ZOMBIE_ARM_PARTICLE_VARIANT(JACK_IN_THE_BOX, Jackbox);
    ZOMBIE_ARM_PARTICLE_VARIANT(BALLOON, Hand);
    ZOMBIE_ARM_PARTICLE_VARIANT(DIGGER, Digger);
    ZOMBIE_ARM_PARTICLE_VARIANT(POGO, Hand);
    ZOMBIE_ARM_PARTICLE_VARIANT(YETI, Yeti);
    ZOMBIE_ARM_PARTICLE_VARIANT(LADDER, Hand);
    ZOMBIE_ARM_PARTICLE_VARIANT(IMP, Imp);
    return aVariants;
}();
#undef ZOMBIE_ARM_PARTICLE_VARIANT

constexpr std::uint32_t GetZombieArmParticleVariant(ParticleEffect theBase, ZombieType theType)
{
    const unsigned aTypeIndex = static_cast<unsigned>(theType);
    if (aTypeIndex >= kZombieArmParticleVariants.size())
    {
        return 0;
    }
    const ZombieArmParticleVariant& aVariant = kZombieArmParticleVariants[aTypeIndex];
    switch (theBase)
    {
    case ParticleEffect::PARTICLE_ZOMBIE_ARM: return aVariant.mNormal;
    case ParticleEffect::PARTICLE_MOWERED_ZOMBIE_ARM: return aVariant.mMowered;
    default: return 0;
    }
}
}  // namespace

void Zombie::SetupReanimForLostArm(std::int64_t ownerNowNs, unsigned int theDamageFlags)
{
    const bool spawnArm = !mInPool && !TestBit(theDamageFlags, DamageFlags::DAMAGE_DOESNT_LEAVE_BODY);
    float aPosX = 0.0f, aPosY = 0.0f;
    Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim)
    {
        aBodyReanim->ApplyLook(ReanimLook::LostArm);
        int aType = (int)mZombieType;
        if ((unsigned)aType < (unsigned)(sizeof(kLostArmOverrides) / sizeof(kLostArmOverrides[0])))
        {
            const LostArmOverride& aOverride = kLostArmOverrides[aType];
            if (spawnArm)
                GetTrackPosition(aOverride.mPositionTrack, aPosX, aPosY);
            aBodyReanim->SetVariantOption(aOverride.mOverrideTrack, aOverride.mArmOption);
            if (mZombieType == ZombieType::ZOMBIE_POGO)
            {
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_pogo::Zombie_pogo_stickhands, ReanimOptions::Zombie_pogo::Zombie_pogo_stickhands::ZOMBIE_POGO_STICKHANDS2);
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_pogo::Zombie_pogo_stick, ReanimOptions::Zombie_pogo::Zombie_pogo_stick::ZOMBIE_POGO_STICKDAMAGE2);
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_pogo::Zombie_pogo_stick2, ReanimOptions::Zombie_pogo::Zombie_pogo_stick2::ZOMBIE_POGO_STICK2DAMAGE2);
            }
            else if (mZombieType == ZombieType::ZOMBIE_FLAG)
            {
                auto& hand = aBodyReanim->Tracks()[ReanimTracks::Zombie::Zombie_flaghand];
                if (auto* flag = FindReanimAttachment(hand.mAttachmentID))
                {
                    flag->SetVariantOptionAt(ReanimTracks::Zombie_flagpole::Zombie_flag, ReanimOptions::Zombie_flagpole::Zombie_flag::ZOMBIE_FLAG3);
                }
            }
        }
        else
        {
            if (spawnArm)
                GetTrackPosition(ReanimTrackId::Zombie_outerarm_lower, aPosX, aPosY);
            aBodyReanim->SetVariantOption(ReanimTrackId::Zombie_outerarm_upper, ReanimOptions::Zombie::Zombie_outerarm_upper::ZOMBIE_OUTERARM_UPPER2);
        }
    }

    if (spawnArm)
    {
        if (!aBodyReanim)
        {
            ZombieDrawPosition aDrawPos;
            GetDrawPos(aDrawPos);
            aPosX = mX + aDrawPos.mImageOffsetX + 45.0f;
            aPosY = mY + aDrawPos.mImageOffsetY + aDrawPos.mBodyY + 78.0f;
            if (IsWalkingBackwards())
                aPosX += 36.0f;
        }

        ParticleEffect aEffect = ParticleEffect::PARTICLE_ZOMBIE_ARM;
        if (mZombiePhase == ZombiePhase::PHASE_ZOMBIE_MOWERED)
        {
            aEffect = ParticleEffect::PARTICLE_MOWERED_ZOMBIE_ARM;
        }

        const std::uint32_t aVariant = GetZombieArmParticleVariant(aEffect, mZombieType);
        auto* aParticle = Effects::ParticleTryToGet(Effects::AddTodParticle(aPosX, aPosY, DrawPlacement().Shifted(1), aEffect, ownerNowNs, aVariant));
        ApplyParticleAppearance(ownerNowNs, aParticle);
    }
}

//0x529EF0
void Zombie::DropArm(std::int64_t ownerNowNs, unsigned int theDamageFlags)
{
    if (!CanLoseBodyParts())
    {
        return;
    }
    if (mShieldType == ShieldType::SHIELDTYPE_DOOR || mShieldType == ShieldType::SHIELDTYPE_NEWSPAPER)
    {
        return;
    }
    if (mZombiePhase == ZombiePhase::PHASE_SNORKEL_INTO_POOL || mZombiePhase == ZombiePhase::PHASE_DOLPHIN_WALKING ||
        mZombiePhase == ZombiePhase::PHASE_DOLPHIN_INTO_POOL || mZombiePhase == ZombiePhase::PHASE_DOLPHIN_RIDING ||
        mZombiePhase == ZombiePhase::PHASE_DOLPHIN_IN_JUMP || mZombiePhase == ZombiePhase::PHASE_NEWSPAPER_READING)
    {
        return;
    }
    if (!mHasArm)
    {
        return;
    }

    mHasArm = false;
    SetupReanimForLostArm(ownerNowNs, theDamageFlags);
    Lawn::PlayFoley(FoleyType::FOLEY_LIMBS_POP);
}

//0x52A470
void Zombie::UpdateDamageStates(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, unsigned int theDamageFlags)
{
    if (!CanLoseBodyParts())
        return;

    if (mHasArm && mBodyHealth < 2 * mBodyMaxHealth / 3 && mBodyHealth > 0)
    {
        DropArm(ownerNowNs, theDamageFlags);
    }

    if (mHasHead && mBodyHealth < mBodyMaxHealth / 3)
    {
        DropHead(ownerNowNs, theDamageFlags);
        DropLoot(ownerNowNs);
        StopZombieSound();

        if (UI::board->HasLevelAwardDropped())
        {
            PlayDeathAnim(ownerNowNs, visualNowNs, animationNowNs, theDamageFlags);
        }

        if (mZombiePhase == ZombiePhase::PHASE_SNORKEL_WALKING_IN_POOL)
        {
            DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);
        }
    }
}

//0x52A580
float Zombie::ZombieTargetLeadX(std::int64_t ownerNowNs, float theTime)
{
    const Rect hit = GetHorizontalZombieRect();
    return ZombieTargetLeadX(ownerNowNs, theTime, hit.mX + hit.mWidth / 2);
}

float Zombie::ZombieTargetLeadX(std::int64_t ownerNowNs, float theTime, int centerX)
{
    if (theTime == 0.0f)
        return static_cast<float>(centerX);
    const auto aStatusNowNs = ownerNowNs;

    float aSpeed = mVelX;
    if (mChilledEndTimeNs > aStatusNowNs)
    {
        aSpeed *= CHILLED_SPEED_FACTOR;
    }
    if (IsWalkingBackwards())
    {
        aSpeed = -aSpeed;
    }
    if (ZombieNotWalking(ownerNowNs))
    {
        aSpeed = 0.0f;
    }

    float aDisplacementX = aSpeed * theTime;
    return centerX - aDisplacementX;
}

//0x52A610
bool Zombie::ZombieNotWalking(std::int64_t ownerNowNs)
{
    if (mIsEating || IsImmobilizied(ownerNowNs))
    {
        return true;
    }

    if (mZombiePhase == ZombiePhase::PHASE_JACK_IN_THE_BOX_POPPING ||
        mZombiePhase == ZombiePhase::PHASE_NEWSPAPER_MADDENING ||
        mZombiePhase == ZombiePhase::PHASE_GARGANTUAR_THROWING ||
        mZombiePhase == ZombiePhase::PHASE_GARGANTUAR_SMASHING ||
        mZombiePhase == ZombiePhase::PHASE_CATAPULT_LAUNCHING ||
        mZombiePhase == ZombiePhase::PHASE_CATAPULT_RELOADING ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_RISING ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING_PAUSE_WITHOUT_AXE ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_RISE_WITHOUT_AXE ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_STUNNED ||
        mZombiePhase == ZombiePhase::PHASE_DANCER_SNAPPING_FINGERS ||
        mZombiePhase == ZombiePhase::PHASE_DANCER_SNAPPING_FINGERS_WITH_LIGHT ||
        mZombiePhase == ZombiePhase::PHASE_DANCER_SNAPPING_FINGERS_HOLD ||
        mZombiePhase == ZombiePhase::PHASE_DANCER_RISING ||
        mZombiePhase == ZombiePhase::PHASE_IMP_GETTING_THROWN ||
        mZombiePhase == ZombiePhase::PHASE_IMP_LANDING ||
        mZombiePhase == ZombiePhase::PHASE_LADDER_PLACING ||
        mZombieHeight == ZombieHeight::HEIGHT_IN_TO_CHIMNEY ||
        mZombieHeight == ZombieHeight::HEIGHT_GETTING_BUNGEE_DROPPED ||
        mZombieHeight == ZombieHeight::HEIGHT_ZOMBIQUARIUM ||
        mZombieType == ZombieType::ZOMBIE_BUNGEE ||
        ((ZombieFlagsOf(mZombieType) & ZombieFlags::Boss) != 0) ||
        mZombiePhase == ZombiePhase::PHASE_DANCER_RAISE_LEFT_1 ||
        mZombiePhase == ZombiePhase::PHASE_DANCER_WALK_TO_RAISE ||
        mZombiePhase == ZombiePhase::PHASE_DANCER_RAISE_LEFT_2) // RAISE_RIGHT_1/2 已删（不可达：GetDancerPhase 仅返回 LEFT 系列）
    {
        return true;
    }

    if (mZombieType == ZombieType::ZOMBIE_DANCER || mZombieType == ZombieType::ZOMBIE_BACKUP_DANCER)
    {
        Zombie* aLeader = nullptr;
        if (mZombieType == ZombieType::ZOMBIE_DANCER)
        {
            aLeader = this;
        }
        else
        {
            aLeader = UI::board->ZombieTryToGet(mRelatedZombieID);
        }

        if (aLeader)
        {
            if (aLeader->IsImmobilizied(ownerNowNs) || aLeader->mIsEating)
            {
                return true;
            }

            for (int i = 0; i < NUM_BACKUP_DANCERS; i++)
            {
                Zombie* aDancer = UI::board->ZombieTryToGet(aLeader->mFollowerZombieID[i]);
                if (aDancer && (aDancer->IsImmobilizied(ownerNowNs) || aDancer->mIsEating))
                {
                    return true;
                }
            }
        }
    }

    return false;
}

//0x52A7B0
void Zombie::UpdateZamboni(std::int64_t ownerNowNs)
{
    if (HasFlatTires())
    {
        // Loaded flat tires may have no anchor. Store the current speed once;
        // The same segment timestamp anchors the flat-tire speed ramp.
        auto& motion = mVelocityX;
        if (!motion.bound)
        {
            motion.rate = mVelX;
            motion.startTimeNs = ownerNowNs;
            motion.bound = true;
        }
        const auto elapsedNs = ownerNowNs - motion.startTimeNs;
        mVelX = static_cast<float>(std::max(0.0,
            double(motion.rate) - double(elapsedNs) * (0.0005 / 10'000'000.0)));
    }
    else
    {
        mVelocityX.bound = false;
        if (mX > 400.0f)
            mVelX = TodAnimateCurveFloat(700, 300, static_cast<int>(mX),
                0.25f, 0.05f, Curves::Linear);
    }

    int anIceX = (mX) + 118;
    if (UI::board->StageHasRoof())
    {
        anIceX = std::max(anIceX, 500);
    }
    else
    {
        anIceX = std::max(anIceX, 25);
    }
    if (anIceX < UI::board->mIceMinX[mRow])
    {
        UI::board->mIceMinX[mRow] = anIceX;
    }
    if (anIceX < 800)
    {
        UI::board->mIceTimer[mRow].Arm(UI::board->mFieldTimeNs, 3000);
        if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_BOBSLED_BONANZA)
        {
            UI::board->mIceTimer[mRow].Arm(UI::board->mFieldTimeNs, INT_MAX);
        }
    }
}

//0x52A8E0
void Zombie::UpdateYeti(std::int64_t ownerNowNs)
{
    if (mMindControlled || !mHasHead || IsDeadOrDying())
        return;

    if (mZombiePhase == ZombiePhase::PHASE_ZOMBIE_NORMAL && mPhaseCounter.Due(ownerNowNs))
    {
        mZombiePhase = ZombiePhase::PHASE_YETI_RUNNING;
        mHasObject = false;
        PickRandomSpeed(ownerNowNs);
    }
}

//0x52A930
void Zombie::UpdateLadder(std::int64_t ownerNowNs)
{
    if (mMindControlled || !mHasHead || IsDeadOrDying())
        return;

    if (mZombiePhase == ZombiePhase::PHASE_LADDER_CARRYING && mZombieHeight == ZombieHeight::HEIGHT_ZOMBIE_NORMAL)
    {
        if (FindPlantTarget(ZombieAttackType::ATTACKTYPE_LADDER))
        {
            StopEating(ownerNowNs);
            mZombiePhase = ZombiePhase::PHASE_LADDER_PLACING;
            PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_ladder::anim_placeladder, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 100ms, 24.0f);
        }
    }
    else if (mZombiePhase == ZombiePhase::PHASE_LADDER_PLACING)
    {
        Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
        if (aBodyReanim->mLoopCount > 0)
        {
            Plant* aPlant = FindPlantTarget(ZombieAttackType::ATTACKTYPE_LADDER);
            if (aPlant)
            {
                UI::board->AddALadder(aPlant->mPlantCol, aPlant->mRow);
                Lawn::PlaySample(SOUND_LADDER_ZOMBIE);
                mZombieHeight = ZombieHeight::HEIGHT_UP_LADDER;
                mUseLadderCol = aPlant->mPlantCol;
                DetachShield(ownerNowNs);
            }
            else
            {
                mZombiePhase = ZombiePhase::PHASE_LADDER_CARRYING;
                StartWalkAnim(ownerNowNs, 0ms);
            }
        }
    }
}

double Zombie::RootPosition(const Reanimation& animation, float signedScale, const ReanimatorRootMotion* track)
{
    const double root = track ? animation.SampleRootMotion(*track, signedScale) : animation.RootMotion(signedScale);
    if (!mRootBindingGeneration || mRootBindingGeneration != animation.mPlaybackGeneration ||
        mRootScale != signedScale)
    {
        // Reanimation settles completed-cycle displacement when its frame wraps.
        // This is only the actor's world-space intercept, not a playback counter.
        mRootOriginX = double(mX) - root;
        mRootBindingGeneration = animation.mPlaybackGeneration;
        mRootScale = signedScale;
    }
    return mRootOriginX + root;
}

//0x52AA40
void Zombie::UpdateZombieWalking(std::int64_t ownerNowNs)
{
    const float aAdditionalSpeed = mPendingAdditionalSpeedX + (mBlowingAway ? 10.0f : 0.0f);
    mPendingAdditionalSpeedX = 0;
    const bool aNotWalking = ZombieNotWalking(ownerNowNs);
    if (mZombieType == ZombieType::ZOMBIE_ZAMBONI)
    {
        const float speed = aNotWalking ? 0.0f :
            (IsWalkingBackwards() ? mVelX : -mVelX);
        mX += static_cast<float>(double(speed + aAdditionalSpeed) *
            double(Sexy::gUpdateIntervalNs) / 10'000'000.0);
        mRootBindingGeneration = 0;
        return;
    }
    if (aNotWalking)
    {
        // A held linear segment must not catch up the time spent stationary
        // when it resumes. Root motion uses this slot as an additional offset,
        // so switching that slot back to world-position motion also rebinds it.
        if (mRootBindingGeneration || aAdditionalSpeed == 0)
            mVelocityX.bound = false;
        mRootBindingGeneration = 0;
        if (aAdditionalSpeed != 0)
            AdvanceVelocity(mX, aAdditionalSpeed, Sexy::gUpdateIntervalNs, ownerNowNs, mVelocityX);
        return;
    }

    Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim)
    {
        float aSpeed = 0;
        const ReanimatorRootMotion* rootTrack = nullptr;
        if (IsBouncingPogo() || mZombiePhase == ZombiePhase::PHASE_BALLOON_FLYING || mZombiePhase == ZombiePhase::PHASE_DOLPHIN_RIDING ||
            mZombiePhase == ZombiePhase::PHASE_SNORKEL_WALKING_IN_POOL || mZombieType == ZombieType::ZOMBIE_CATAPULT)
        {
            aSpeed = mVelX;
            if (IsMovingAtChilledSpeed(ownerNowNs))
            {
                aSpeed *= CHILLED_SPEED_FACTOR;
            }
        }
        else if (mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING || mZombiePhase == ZombiePhase::PHASE_DOLPHIN_IN_JUMP ||
            IsBobsledTeamWithSled() || mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_IN_VAULT || mZombiePhase == ZombiePhase::PHASE_SNORKEL_INTO_POOL)
        {
            aSpeed = mVelX;
        }
        else
        {
            rootTrack = aBodyReanim->RootTrack();
            if (!rootTrack)
            {
                aSpeed = mVelX;
                if (IsMovingAtChilledSpeed(ownerNowNs))
                    aSpeed *= CHILLED_SPEED_FACTOR;
            }
        }

        const int aDirection = IsWalkingBackwards() || mZombiePhase == ZombiePhase::PHASE_DANCER_DANCING_IN ? 1 : -1;
        if (rootTrack)
        {
            // Root and additional linear movement have independent anchors.
            // A root rebind absorbs the complete current world position.
            const float aScale = aDirection * mScaleZombie;
            if (!mRootBindingGeneration || mRootBindingGeneration != aBodyReanim->mPlaybackGeneration ||
                mRootScale != aScale)
            {
                mVelocityX = {};
            }
            const auto aRoot = RootPosition(*aBodyReanim, aScale, rootTrack);
            mX = AdvanceRootVelocity(aRoot, aAdditionalSpeed, Sexy::gUpdateIntervalNs, ownerNowNs, mVelocityX);
        }
        else
        {
            // Root walking stores an additional offset in mVelocityX; this
            // branch stores a world position. Begin a new segment even when
            // both rates are zero (a pole vault can have zero travel).
            if (mRootBindingGeneration)
                mVelocityX = {};
            mRootBindingGeneration = 0;
            AdvanceVelocity(mX, aDirection * aSpeed + aAdditionalSpeed,
                Sexy::gUpdateIntervalNs, ownerNowNs, mVelocityX);
        }

        if (mZombieType == ZombieType::ZOMBIE_FOOTBALL && mFromWave != Zombie::ZOMBIE_WAVE_WINNER)
        {
            const auto events = aBodyReanim->EventsThisStep();
            if (events.Crossed(0.03f))
            {
                Effects::AddTodParticle((mX) + 81, (mY) + 106, DrawPlacement().Shifted(-1), ParticleEffect::PARTICLE_DUST_FOOT, ownerNowNs);
            }
            if (events.Crossed(0.61f))
            {
                Effects::AddTodParticle((mX) + 87, (mY) + 110, DrawPlacement().Shifted(-1), ParticleEffect::PARTICLE_DUST_FOOT, ownerNowNs);
            }
        }
        if (mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT)
        {
            const auto events = aBodyReanim->EventsThisStep();
            if (events.Crossed(0.16f))
            {
                Effects::AddTodParticle((mX) + 81, (mY) + 106, DrawPlacement().Shifted(-1), ParticleEffect::PARTICLE_DUST_FOOT, ownerNowNs);
            }
            if (events.Crossed(0.67f))
            {
                Effects::AddTodParticle((mX) + 87, (mY) + 110, DrawPlacement().Shifted(-1), ParticleEffect::PARTICLE_DUST_FOOT, ownerNowNs);
            }
        }
    }
    else
    {
        bool doWalk = false;
        if (mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_IN_VAULT ||
            mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING ||
            mZombieType == ZombieType::ZOMBIE_DANCER ||
            mZombieType == ZombieType::ZOMBIE_BACKUP_DANCER ||
            mZombieType == ZombieType::ZOMBIE_BOBSLED ||
            mZombieType == ZombieType::ZOMBIE_POGO ||
            mZombieType == ZombieType::ZOMBIE_DOLPHIN_RIDER ||
            mZombieType == ZombieType::ZOMBIE_BALLOON)
        {
            doWalk = true;
        }
        else if (mZombieType == ZombieType::ZOMBIE_SNORKEL && mInPool)
        {
            doWalk = true;
        }
        else if (mFrame >= 0 && mFrame <= 2)
        {
            doWalk = true;
        }
        else if (mFrame >= 6 && mFrame <= 8)
        {
            doWalk = true;
        }

        if (doWalk || aAdditionalSpeed != 0)
        {
            float aSpeed = mVelX;
            if (IsMovingAtChilledSpeed(ownerNowNs))
            {
                aSpeed *= CHILLED_SPEED_FACTOR;
            }

            mRootBindingGeneration = 0;
            AdvanceVelocity(mX, (doWalk ? (IsWalkingBackwards() ? 1 : -1) * aSpeed : 0.0f) + aAdditionalSpeed,
                Sexy::gUpdateIntervalNs, ownerNowNs, mVelocityX);
        }
    }
}

Plant* Zombie::IsStandingOnSpikeweed()
{
    if (mZombieType == ZombieType::ZOMBIE_ZAMBONI || mZombieType == ZombieType::ZOMBIE_CATAPULT)
        return nullptr;

    return UI::board->FindSpikeweed(*this);
}

void Zombie::CheckForZombieStep(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if ((mZombieType == ZombieType::ZOMBIE_ZAMBONI || mZombieType == ZombieType::ZOMBIE_CATAPULT) && !HasFlatTires())
    {
        CheckSquish(ownerNowNs, visualNowNs, animationNowNs, ZombieAttackType::ATTACKTYPE_DRIVE_OVER);
    }
}

//0x52AD30
void Zombie::UpdateZombiePosition(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (mZombieType == ZombieType::ZOMBIE_BUNGEE || ((ZombieFlagsOf(mZombieType) & ZombieFlags::Boss) != 0) ||
        mZombiePhase == ZombiePhase::PHASE_RISING_FROM_GRAVE || mZombieHeight == ZombieHeight::HEIGHT_ZOMBIQUARIUM)
        return;

    UpdateZombieWalking(ownerNowNs);
    CheckForZombieStep(ownerNowNs, visualNowNs, animationNowNs);

    if (mBlowingAway)
    {
        if ((mX) > 850)
        {
            DieWithLoot(ownerNowNs, visualNowNs, animationNowNs);
            return;
        }
    }

    if (mZombieHeight == ZombieHeight::HEIGHT_ZOMBIE_NORMAL)
    {
        const auto aDesiredY = GetPosYBasedOnRow(mRow);
        const auto aDirection = (aDesiredY > mY) - (aDesiredY < mY);
        // Type actions can place Y directly on the row (notably a thrown imp
        // following a roof slope). A settled row has no active approach
        // segment; sampling an old zero-rate origin would undo that placement.
        if (aDirection == 0)
        {
            mVelocityY = {};
        }
        else
        {
            AdvanceVelocity(mY, static_cast<float>(aDirection), Sexy::gUpdateIntervalNs, ownerNowNs, mVelocityY);
            if ((aDirection > 0 && mY >= aDesiredY) || (aDirection < 0 && mY <= aDesiredY))
            {
                mY = aDesiredY;
                mVelocityY = {};
            }
        }
    }
}

//0x52AE40
namespace
{
constexpr std::array kZombieRowPlacementOffsets{0, 1, 2, 3, 4, 5, 7, 8, 9};
static_assert(kZombieRowPlacementOffsets.size() == static_cast<unsigned>(ZombieEffectPlacement::Boss));
}

BoardDrawPlacement Zombie::DrawPlacement() const
{
    using Placement = BoardDrawPlacement;
    const auto scene = static_cast<unsigned>(mSceneDrawSlot);
    if (scene <= static_cast<unsigned>(ZombieSceneDrawSlot::StreetLast))
        return Placement::LawnRow(0, static_cast<int>(scene) * 2);
    switch (mSceneDrawSlot)
    {
    case ZombieSceneDrawSlot::StreetBobsled: return Placement::LawnRow(0, LawnApproachPosition::kGrave);
    case ZombieSceneDrawSlot::Chimney: return Placement::LawnRow(0, LawnApproachPosition::kChimney);
    case ZombieSceneDrawSlot::HouseEntrance: return Placement::LawnRow(kZombieHouseEntranceRow, Placement::kZombie);
    default: break;
    }

    if (mZombieType == ZOMBIE_BUNGEE)
    {
        switch (mBungee.mBungeeDrawPhase)
        {
        case BungeeDrawPhase::StreetPreview: return {Placement::Stage::Ground, 0, 0};
        case BungeeDrawPhase::Grave: return Placement::LawnRow(mRow, LawnApproachPosition::kBungee);
        case BungeeDrawPhase::Drop: return Placement::LawnRow(mRow, Placement::kZombie + ZombieForegroundPosition::kDrop);
        case BungeeDrawPhase::CarryingPlant: return Placement::LawnRow(mRow, Placement::kProjectile);
        case BungeeDrawPhase::Repelled: return {Placement::Stage::Screen, static_cast<std::uint8_t>(ScreenDrawPass::LawnTop), 2};
        }
    }
    if (mEffectPlacement == ZombieEffectPlacement::Boss)
        return BoardDrawPlacement{Placement::Stage::Screen, static_cast<std::uint8_t>(ScreenDrawPass::LawnTop), 5}
            .Shifted(mRow * RENDER_LAYER_ROW_OFFSET);
    return Placement::LawnRow(mRow, Placement::kZombie + kZombieRowPlacementOffsets[static_cast<unsigned>(mEffectPlacement)]);
}

int Zombie::LegacyPlacementOrder() const
{
    return DrawPlacement().LegacyOrder();
}

void Zombie::RestoreLegacyPlacementOrder(int theOrder)
{
    mSceneDrawSlot = ZombieSceneDrawSlot::None;
    mEffectPlacement = ZombieEffectPlacement::Lawn;
    if (mFromWave == ZOMBIE_WAVE_CUTSCENE && mZombieType != ZOMBIE_BUNGEE)
    {
        const unsigned anOffset = static_cast<unsigned>(theOrder) - RENDER_LAYER_LAWN;
        if ((anOffset & 1u) == 0 && anOffset / 2 <= static_cast<unsigned>(ZombieSceneDrawSlot::StreetLast))
            mSceneDrawSlot = static_cast<ZombieSceneDrawSlot>(anOffset / 2);
        else if (mZombieType == ZOMBIE_BOBSLED && theOrder == RENDER_LAYER_GRAVE_STONE)
            mSceneDrawSlot = ZombieSceneDrawSlot::StreetBobsled;
    }
    else if (mFromWave == ZOMBIE_WAVE_WINNER)
    {
        if (theOrder == BoardDrawPlacement::LawnRow(kZombieHouseEntranceRow, BoardDrawPlacement::kZombie).LegacyOrder())
            mSceneDrawSlot = ZombieSceneDrawSlot::HouseEntrance;
        else if (mZombieHeight == HEIGHT_IN_TO_CHIMNEY && theOrder == RENDER_LAYER_GRAVE_STONE + 2)
            mSceneDrawSlot = ZombieSceneDrawSlot::Chimney;
    }

    const auto aRowOrder = static_cast<std::int64_t>(theOrder) -
        static_cast<std::int64_t>(mRow) * RENDER_LAYER_ROW_OFFSET;
    if (mZombieType == ZOMBIE_BUNGEE)
    {
        if (theOrder == RENDER_LAYER_GROUND)
            mBungee.mBungeeDrawPhase = BungeeDrawPhase::StreetPreview;
        else if (theOrder == RENDER_LAYER_TOP + 1)
            mBungee.mBungeeDrawPhase = BungeeDrawPhase::Repelled;
        else if (aRowOrder == RENDER_LAYER_GRAVE_STONE + 7)
            mBungee.mBungeeDrawPhase = BungeeDrawPhase::Grave;
        else if (aRowOrder == RENDER_LAYER_PROJECTILE)
            mBungee.mBungeeDrawPhase = BungeeDrawPhase::CarryingPlant;
        else if (aRowOrder == RENDER_LAYER_ZOMBIE + 4)
            mBungee.mBungeeDrawPhase = BungeeDrawPhase::Drop;
        else
            mBungee.mBungeeDrawPhase = mBungee.mHitUmbrella ? BungeeDrawPhase::Repelled : BungeeDrawPhase::Drop;
        return;
    }
    if (mZombieType == ZOMBIE_BOSS && aRowOrder == RENDER_LAYER_TOP + 4)
    {
        mEffectPlacement = ZombieEffectPlacement::Boss;
        return;
    }
    const auto anOffset = aRowOrder - RENDER_LAYER_ZOMBIE;
    const auto anEntry = std::find(kZombieRowPlacementOffsets.begin(), kZombieRowPlacementOffsets.end(), anOffset);
    if (anEntry != kZombieRowPlacementOffsets.end())
        mEffectPlacement = static_cast<ZombieEffectPlacement>(anEntry - kZombieRowPlacementOffsets.begin());
}

bool Zombie::IsOnBoard()
{
    if (mFromWave == Zombie::ZOMBIE_WAVE_CUTSCENE || mFromWave == Zombie::ZOMBIE_WAVE_UI)
    {
        return false;
    }

    TOD_ASSERT(UI::board);
    return true;
}

void Zombie::UpdateBurn(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (mPhaseCounter.Due(ownerNowNs))
    {
        DieWithLoot(ownerNowNs, visualNowNs, animationNowNs);
    }
}

// Plants act before this step's zombie actions. Projectile impacts and
// changes made by the zombie itself apply after the action clock advanced.
std::int64_t Zombie::StatusChangeBase(std::int64_t now) const
{
    const auto* pass = UI::board ? PlantCollisionPass::ForBoard(*UI::board) : nullptr;
    return pass && pass->UpdatingPlants() ? now - static_cast<std::int64_t>(Sexy::gUpdateIntervalNs) : now;
}

void Zombie::SetImmobilization(std::int64_t base, std::int64_t iceEnd, std::int64_t butterEnd)
{
    const auto oldEnd = ImmobilizedUntil(base);
    mIceTrapEndTimeNs = iceEnd;
    mButteredEndTimeNs = butterEnd;
    const auto newEnd = ImmobilizedUntil(base);
    if (oldEnd != newEnd)
        RebaseActions(oldEnd, newEnd);
}

void Zombie::RebaseActions(std::int64_t from, std::int64_t to)
{
    mPhaseCounter.Rebase(from, to);
    if (mZombieType != ZombieType::ZOMBIE_CATAPULT)
        mSummonCounter.Rebase(from, to);
    if (mZombieType == ZombieType::ZOMBIE_BOSS)
    {
        mBoss->mBossHeadCounter.Rebase(from, to);
        mBoss->mBossStompCounter.Rebase(from, to);
        mBoss->mBossBungeeCounter.Rebase(from, to);
    }
}

//0x52AE60
void Zombie::Update(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, std::uint64_t ownerDeltaNs)
{
    const auto aStatusNowNs = ownerNowNs;

    TOD_ASSERT(!IsDead());
    const auto scene = Lawn::gameScene;
    const bool doUpdate = scene == GameScenes::SCENE_PLAYING ||
        (scene == GameScenes::SCENE_LEVEL_INTRO && (ZombieFlagsOf(mZombieType) & ZombieFlags::Boss) != 0) ||
        !IsOnBoard() || mFromWave == Zombie::ZOMBIE_WAVE_WINNER ||
        UI::board->mCutScene->ShouldRunUpsellBoard();
    bool playingUpdated = false;
    bool animated = false;

    if (doUpdate)
    {
        if (mZombiePhase == ZombiePhase::PHASE_ZOMBIE_BURNED)
        {
            UpdateBurn(ownerNowNs, visualNowNs, animationNowNs);
        }
        else if (mZombiePhase == ZombiePhase::PHASE_ZOMBIE_MOWERED)
        {
            UpdateMowered(ownerNowNs, visualNowNs, animationNowNs);
        }
        else if (mZombiePhase == ZombiePhase::PHASE_ZOMBIE_DYING)
        {
            UpdateDeath(ownerNowNs, visualNowNs, animationNowNs);
            UpdateZombieWalking(ownerNowNs);
        }
        else
        {
            if (Lawn::gameScene == GameScenes::SCENE_ZOMBIES_WON)
            {
                if (UI::board->mCutScene->ShowZombieWalking())
                {
                    UpdateZombieChimney();
                    UpdateZombieWalking(ownerNowNs);

                }
            }
            else if (IsOnBoard())
            {
                playingUpdated = true;
                UpdatePlaying(ownerNowNs, visualNowNs, animationNowNs);
            }

            if (mZombieType == ZombieType::ZOMBIE_BUNGEE)
            {
                UpdateZombieBungee(ownerNowNs, visualNowNs, animationNowNs);
            }
            if (mZombieType == ZombieType::ZOMBIE_POGO)
            {
                UpdateZombiePogo(ownerNowNs);
            }

            animated = true;
            Animate(ownerNowNs, visualNowNs, animationNowNs);
        }

        if (mFadeEndTimeNs >= 0 && aStatusNowNs >= mFadeEndTimeNs)
            DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);

        AttachmentUpdateAndMoveAt(mAttachmentID, mX, mY, ownerNowNs, ownerDeltaNs);
        UpdateReanim(ownerNowNs, visualNowNs, animationNowNs);
    }
    const auto statusStepNs = static_cast<std::int64_t>(ownerDeltaNs);
    if (!playingUpdated)
    {
        if (!doUpdate || IsImmobilizied(ownerNowNs))
        {
            const auto from = ImmobilizedUntil(ownerNowNs - statusStepNs);
            RebaseActions(from, Sexy::Deadline::Add(from, statusStepNs));
        }
        mGroanCounter.Pause(ownerNowNs, statusStepNs);
        if (mChilledEndTimeNs != 0) mChilledEndTimeNs += statusStepNs;
        if (mButteredEndTimeNs != 0) mButteredEndTimeNs += statusStepNs;
        if (mIceTrapEndTimeNs != 0) mIceTrapEndTimeNs += statusStepNs;
    }
    if (!doUpdate)
    {
        // Preserve time since last hit as well as a still-active flash.
        mShotFlashEndTimeNs += statusStepNs;
        if (mShieldFlashEndTimeNs != 0) mShieldFlashEndTimeNs += statusStepNs;
        if (mShieldRecoilEndTimeNs != 0) mShieldRecoilEndTimeNs += statusStepNs;
        if (mFadeEndTimeNs >= 0) mFadeEndTimeNs += statusStepNs;
    }
    if (!animated && mYuckyFace) mYuckyFaceStartTimeNs += statusStepNs;

}

//0x52B010
void Zombie::UpdateClimbingLadder(std::int64_t ownerNowNs)
{
    float aDistOffGround = mAltitude;
    if (mOnHighGround)
    {
        aDistOffGround -= HIGH_GROUND_HEIGHT;
    }
    int aLadderOriginX = UI::board->PixelToGridXKeepOnBoard((mX) + 5 + aDistOffGround * 0.5f, (mY));
    if (!UI::board->HasLadderAt(aLadderOriginX, mRow))
    {
        mZombieHeight = ZombieHeight::HEIGHT_FALLING;
        return;
    }

    AdvanceVelocity(mAltitude, 0.8f, Sexy::gUpdateIntervalNs, ownerNowNs, mAltitudeMotion);
    if (mVelX < 0.5f)
    {
        mPendingAdditionalSpeedX = -0.5f;
    }

    float aTargetHeight = 90.0f;
    if (mOnHighGround)
    {
        aTargetHeight += HIGH_GROUND_HEIGHT;
    }
    if (mAltitude >= aTargetHeight)
    {
        mZombieHeight = ZombieHeight::HEIGHT_FALLING;
    }
}

//0x52B110
// GOTY @Patoke: 0x53B9F1
void Zombie::UpdateActions(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    // High-gravity balloons have two altitude writers in this method. Sample
    // their combined rate once, then keep the original type-action table and
    // its post-falling threshold checks without advancing the clock twice.
    bool aFlyerAltitudeAdvanced = false;
    if (mZombieHeight == ZombieHeight::HEIGHT_UP_LADDER)
    {
        UpdateClimbingLadder(ownerNowNs);
    }
    if (mZombieHeight == ZombieHeight::HEIGHT_ZOMBIQUARIUM)
    {
        UpdateZombiquarium(ownerNowNs, visualNowNs, animationNowNs);
    }
    if (mZombieHeight == ZombieHeight::HEIGHT_OUT_OF_POOL || mZombieHeight == ZombieHeight::HEIGHT_IN_TO_POOL || mInPool)
    {
        UpdateZombiePool(ownerNowNs);
    }
    if (mZombieHeight == ZombieHeight::HEIGHT_UP_TO_HIGH_GROUND || mZombieHeight == ZombieHeight::HEIGHT_DOWN_OFF_HIGH_GROUND)
    {
        UpdateZombieHighGround(ownerNowNs);
    }
    if (mZombieHeight == ZombieHeight::HEIGHT_FALLING)
    {
        aFlyerAltitudeAdvanced = mZombieType == ZombieType::ZOMBIE_BALLOON &&
            Lawn::gameMode == GameMode::GAMEMODE_LIMBO_HIGH_GRAVITY && mX < 720.0f;
        UpdateZombieFalling(ownerNowNs, aFlyerAltitudeAdvanced ? -0.1f : 0);
    }
    if (mZombieHeight == ZombieHeight::HEIGHT_IN_TO_CHIMNEY)
    {
        UpdateZombieChimney();
    }

    switch (mZombieType)
    {
    case ZombieType::ZOMBIE_POLEVAULTER:
        UpdateZombiePolevaulter(ownerNowNs);
        break;
    case ZombieType::ZOMBIE_NEWSPAPER:
        UpdateZombieNewspaper(ownerNowNs);
        break;
    case ZombieType::ZOMBIE_DANCER:
        UpdateZombieDancer(ownerNowNs);
        break;
    case ZombieType::ZOMBIE_BACKUP_DANCER:
        UpdateZombieBackupDancer(ownerNowNs);
        break;
    case ZombieType::ZOMBIE_SNORKEL:
        UpdateZombieSnorkel(ownerNowNs, visualNowNs, animationNowNs);
        break;
    case ZombieType::ZOMBIE_ZAMBONI:
        UpdateZamboni(ownerNowNs);
        break;
    case ZombieType::ZOMBIE_BOBSLED:
        UpdateZombieBobsled(ownerNowNs, visualNowNs, animationNowNs);
        break;
    case ZombieType::ZOMBIE_DOLPHIN_RIDER:
        UpdateZombieDolphinRider(ownerNowNs, visualNowNs, animationNowNs);
        break;
    case ZombieType::ZOMBIE_JACK_IN_THE_BOX:
        UpdateZombieJackInTheBox(ownerNowNs, visualNowNs, animationNowNs);
        break;
    case ZombieType::ZOMBIE_BALLOON:
        UpdateZombieFlyer(ownerNowNs, visualNowNs, animationNowNs, aFlyerAltitudeAdvanced);
        break;
    case ZombieType::ZOMBIE_DIGGER:
        UpdateZombieDigger(ownerNowNs, visualNowNs, animationNowNs);
        break;
    case ZombieType::ZOMBIE_YETI:
        UpdateYeti(ownerNowNs);
        break;
    case ZombieType::ZOMBIE_LADDER:
        UpdateLadder(ownerNowNs);
        break;
    case ZombieType::ZOMBIE_CATAPULT:
        UpdateZombieCatapult(ownerNowNs);
        break;
    case ZombieType::ZOMBIE_GARGANTUAR:
    case ZombieType::ZOMBIE_REDEYE_GARGANTUAR:
        UpdateZombieGargantuar(ownerNowNs, visualNowNs, animationNowNs);
        break;
    case ZombieType::ZOMBIE_IMP:
        UpdateZombieImp(ownerNowNs);
        break;
    case ZombieType::ZOMBIE_PEA_HEAD:
        UpdateZombiePeaHead(ownerNowNs);
        break;
    case ZombieType::ZOMBIE_JALAPENO_HEAD:
        UpdateZombieJalapenoHead(ownerNowNs, visualNowNs, animationNowNs);
        break;
    case ZombieType::ZOMBIE_GATLING_HEAD:
        UpdateZombieGatlingHead(ownerNowNs);
        break;
    case ZombieType::ZOMBIE_SQUASH_HEAD:
        UpdateZombieSquashHead(ownerNowNs, visualNowNs, animationNowNs);
        break;
    default:
        break;
    }
}

//0x52B280
void Zombie::CheckForBoardEdge(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    constexpr int headlessOffset = 70;
    if (mX <= BOARD_EDGE + headlessOffset)
    {
        int aEdgeX = BOARD_EDGE;
        if (mZombieType == ZombieType::ZOMBIE_GARGANTUAR || mZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR || mZombieType == ZombieType::ZOMBIE_POLEVAULTER)
        {
            aEdgeX = -150;
        }
        else if (mZombieType == ZombieType::ZOMBIE_CATAPULT || mZombieType == ZombieType::ZOMBIE_FOOTBALL || mZombieType == ZombieType::ZOMBIE_ZAMBONI)
        {
            aEdgeX = -175;
        }
        else if (mZombieType == ZombieType::ZOMBIE_BACKUP_DANCER || mZombieType == ZombieType::ZOMBIE_DANCER || mZombieType == ZombieType::ZOMBIE_SNORKEL)
        {
            aEdgeX = -130;
        }

        if (mX <= aEdgeX && mHasHead)
        {
            if (Lawn::IsIZombieLevel())
            {
                DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);
            }
            else
            {
                UI::board->ZombiesWon(this);
            }
        }
        if (mX <= aEdgeX + headlessOffset && !mHasHead)
        {
            TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 1800, 9U);
        }
    }
    else if (mX > 850.0f && IsWalkingBackwards())
    {
        DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);
    }
}

//0x52B340
void Zombie::UpdatePlaying(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    TOD_ASSERT(mBodyHealth > 0 || mZombiePhase == ZombiePhase::PHASE_BOBSLED_CRASHING);

    int aZombiesCount = BoardState::zombies.Size();
    if (mGroanCounter.Crossed(ownerNowNs) && Rand(aZombiesCount) == 0 && mHasHead && mZombieType != ZombieType::ZOMBIE_BOSS && !UI::board->HasLevelAwardDropped())
    {
        float aPitch = 0.0f;
        if (Lawn::IsLittleTroubleLevel())
        {
            aPitch = RandRangeFloat(40.0f, 50.0f);
        }

        if (mZombieType == ZombieType::ZOMBIE_GARGANTUAR)
        {
            Lawn::PlayFoley(FoleyType::FOLEY_LOW_GROAN);
        }
        else if (mVariant)
        {
            Lawn::PlayFoleyPitch(FoleyType::FOLEY_BRAINS, aPitch);
        }
        else if (Cheats::sukhbirMode)
        {
            Lawn::PlayFoleyPitch(FoleyType::FOLEY_SUKHBIR, aPitch);
        }
        else
        {
            Lawn::PlayFoleyPitch(FoleyType::FOLEY_GROAN, aPitch);
        }

        mGroanCounter.Arm(ownerNowNs, Rand(1000) + 500);
    }

    if (mIceTrapEndTimeNs != 0 && aStatusNowNs >= mIceTrapEndTimeNs)
    {
        // The whole release step counts, including the part before expiry.
        SetImmobilization(ownerNowNs - static_cast<std::int64_t>(Sexy::gUpdateIntervalNs), 0, mButteredEndTimeNs);
        RemoveIceTrap(ownerNowNs);
        AddAttachedParticle(ownerNowNs, 75, 106, ParticleEffect::PARTICLE_ICE_TRAP_RELEASE);
    }
    if (mChilledEndTimeNs != 0 && aStatusNowNs >= mChilledEndTimeNs)
    {
        mChilledEndTimeNs = 0;
        UpdateAnimSpeed(ownerNowNs);
    }
    if (mButteredEndTimeNs != 0 && aStatusNowNs >= mButteredEndTimeNs)
    {
        SetImmobilization(ownerNowNs - static_cast<std::int64_t>(Sexy::gUpdateIntervalNs), mIceTrapEndTimeNs, 0);
        RemoveButter(ownerNowNs);
    }

    if (mZombiePhase == ZombiePhase::PHASE_RISING_FROM_GRAVE)
    {
        UpdateZombieRiseFromGrave(ownerNowNs);
        return;
    }

    if (!IsImmobilizied(ownerNowNs))
    {
        // 动作事件与动画相位的顺序是有意保留的规则，所有僵尸共用：
        //   1. UpdateActions 读取上一拍动画更新留下的跨关键帧区间；
        //   2. PrepareTimeAt 推进本拍相位；
        //   3. UpdateZombiePosition 使用本拍相位求根运动，不让位移晚一拍。
        // 后面的 UpdateReanim/附件更新负责完成动画更新、消费事件区间。
        //
        // 这是 ICE3/ICE4 可以成立的原因，不要把步骤 2 提前当成无行为差别的
        // 优化。植物先于僵尸更新，投射物后于僵尸更新；在上一拍产生投掷/锤击
        // 的待检查区间后，冰或黄油有机会先把僵尸定住。本拍会跳过动作检查，
        // 但动画更新仍会消费该区间，并不把漏掉的事件积压到解冻后补发。
        // 巨人因此可能漏投小鬼（ICE3）或空锤（ICE4），完成动作后由原有状态机
        // 重新尝试。这里不特判巨人，其他僵尸也遵循相同的事件检查顺序；是否
        // 重试、是否有可被定身打断的动作，仍由各自状态机决定。
        //
        // 若改版有意删除这类上一拍事件窗口：把下面完整的 PrepareTimeAt 循环
        // 移回 Zombie::Update 的动作分派之前，并删除这里的循环，使动作直接
        // 检查本拍相位。不要只改巨人的 0.74/0.64 阈值、增加类型分支，或者
        // 在解冻时补发上一拍事件；这些做法会产生另一套动作语义。迁移后需要
        // 重新验证冰/黄油、动画切换、循环边界与其他关键帧动作，并更新 ICE3/
        // ICE4 的预期。此处保留的是按更新区间形成的窗口，不固定为某个时长；
        // 纳秒相位精度与移动插值不变，也不为它增加成员或存档记录。
        UpdateActions(ownerNowNs, visualNowNs, animationNowNs);
        PrepareAnimationsAt(visualNowNs, animationNowNs);
        UpdateZombiePosition(ownerNowNs, visualNowNs, animationNowNs);
        CheckIfPreyCaught(ownerNowNs, visualNowNs, animationNowNs);
        CheckForPool(ownerNowNs, visualNowNs, animationNowNs);
        CheckForHighGround();
        CheckForBoardEdge(ownerNowNs, visualNowNs, animationNowNs);
    }
    else
    {
        // These linear segments do not run while immobilized. Rebind them
        // at the held position on resume instead of catching up frozen time.
        mVelocityX.bound = false;
        mVelocityY.bound = false;
        mAltitudeMotion.bound = false;
        // A root walker may have accumulated an additional linear offset
        // (for example on a ladder). Absorb it when binding the resumed root.
        // Bosses use this binding for the independent rolling ice/fire ball.
        // Resetting it every frozen step reanchors the ball at its current
        // phase and cancels all displacement, although UpdateBoss still runs.
        if ((ZombieFlagsOf(mZombieType) & ZombieFlags::Boss) == 0)
            mRootBindingGeneration = 0;
    }

    if (((ZombieFlagsOf(mZombieType) & ZombieFlags::Boss) != 0))
    {
        UpdateBoss(ownerNowNs, visualNowNs, animationNowNs);
    }

    if (!IsDeadOrDying() && mFromWave != Zombie::ZOMBIE_WAVE_WINNER)
    {
        bool isDying = !mHasHead;
        if (mZombieType == ZombieType::ZOMBIE_ZAMBONI || mZombieType == ZombieType::ZOMBIE_CATAPULT)
        {
            if (mBodyHealth < 200)
            {
                isDying = true;
            }
        }

        if (isDying)
        {
            int aDamage = 1;
            if (mZombieType == ZombieType::ZOMBIE_YETI)
            {
                aDamage = 10;
            }
            if (mBodyMaxHealth >= 500)
            {
                aDamage = 3;
            }

            for (int tick = 0; tick < Sexy::gWholeLegacyTicks && !IsDeadOrDying(); ++tick)
            {
                if (Rand(5) == 0)
                    TakeDamage(ownerNowNs, visualNowNs, animationNowNs, aDamage, 9U);
            }
        }
    }
}

//0x52B560
bool Zombie::HasYuckyFaceImage()
{
    if (UI::board->mFutureMode)
        return false;

    return
        mZombieType == ZombieType::ZOMBIE_NORMAL ||
        mZombieType == ZombieType::ZOMBIE_TRAFFIC_CONE ||
        mZombieType == ZombieType::ZOMBIE_PAIL ||
        mZombieType == ZombieType::ZOMBIE_FLAG ||
        mZombieType == ZombieType::ZOMBIE_DOOR ||
        mZombieType == ZombieType::ZOMBIE_DUCKY_TUBE ||
        mZombieType == ZombieType::ZOMBIE_DANCER ||
        mZombieType == ZombieType::ZOMBIE_BACKUP_DANCER ||
        mZombieType == ZombieType::ZOMBIE_NEWSPAPER ||
        mZombieType == ZombieType::ZOMBIE_POLEVAULTER;
}

//0x52B5B0
void Zombie::ShowYuckyFace(bool theShow)
{
    Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
    if (aBodyReanim == nullptr)
        return;

    if (HasYuckyFaceImage())
    {
        if (theShow)
        {
            aBodyReanim->SetVariantOption(ReanimTrackId::anim_head1, ReanimOptions::Zombie::anim_head1::ZOMBIE_HEAD_GROSSOUT);
            aBodyReanim->ApplyLook(ReanimLook::Disgust);
        }
        else if (mHasHead)
        {
            aBodyReanim->SetVariantOption(ReanimTrackId::anim_head1, 0);
            aBodyReanim->ApplyLook(ReanimLook::Recovered);
            if (mVariant)
            {
                aBodyReanim->ApplyLook(ReanimLook::Tongue);
            }
        }
    }
}

//0x52B6A0
void Zombie::UpdateYuckyFace(std::int64_t ownerNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    bool skippedFaceImage = false;
    if (aStatusNowNs-mYuckyFaceStartTimeNs > 200'000'000 && aStatusNowNs-mYuckyFaceStartTimeNs < 1'700'000'000 && !HasYuckyFaceImage())
    {
        StopEating(ownerNowNs);
        mYuckyFaceStartTimeNs = aStatusNowNs - 1'700'000'000;
        skippedFaceImage = true;
        if (UI::board->CountZombiesOnScreen() <= 5 && mHasHead)
        {
            Lawn::PlayFoley(FoleyType::FOLEY_YUCK);
        }
        else if (UI::board->CountZombiesOnScreen() <= 10 && mHasHead && Rand(2) == 0)
        {
            Lawn::PlayFoley(FoleyType::FOLEY_YUCK);
        }
    }

    if (aStatusNowNs-mYuckyFaceStartTimeNs > 2'700'000'000)
    {
        ShowYuckyFace(false);
        mYuckyFace = false;
        mYuckyFaceStartTimeNs = aStatusNowNs;
        return;
    }

    if (!skippedFaceImage && ZombieAgeCrossedPoint(aStatusNowNs-mYuckyFaceStartTimeNs, Sexy::gUpdateIntervalNs, 700000000LL))
    {
        StopEating(ownerNowNs);
        ShowYuckyFace(true);
        if (UI::board->CountZombiesOnScreen() <= 5 && mHasHead)
        {
            Lawn::PlayFoley(FoleyType::FOLEY_YUCK);
        }
        else if (UI::board->CountZombiesOnScreen() <= 10 && mHasHead && Rand(2) == 0)
        {
            Lawn::PlayFoley(FoleyType::FOLEY_YUCK);
        }
    }
    if (ZombieAgeCrossedPoint(aStatusNowNs-mYuckyFaceStartTimeNs, Sexy::gUpdateIntervalNs, 1700000000LL))
    {
        StartWalkAnim(ownerNowNs, 200ms);

        bool aCanGoUp = true;
        bool aCanGoDown = true;
        bool aIsPool = UI::board->mPlantRow[mRow] == PlantRowType::PLANTROW_POOL;
        if (!UI::board->RowCanHaveZombies(mRow - 1))
        {
            aCanGoUp = false;
        }
        else if (UI::board->mPlantRow[mRow - 1] == PlantRowType::PLANTROW_POOL && !aIsPool)
        {
            aCanGoUp = false;
        }
        else if (UI::board->mPlantRow[mRow - 1] != PlantRowType::PLANTROW_POOL && aIsPool)
        {
            aCanGoUp = false;
        }
        if (!UI::board->RowCanHaveZombies(mRow + 1))
        {
            aCanGoDown = false;
        }
        else if (UI::board->mPlantRow[mRow + 1] == PlantRowType::PLANTROW_POOL && !aIsPool)
        {
            aCanGoDown = false;
        }
        else if (UI::board->mPlantRow[mRow + 1] != PlantRowType::PLANTROW_POOL && aIsPool)
        {
            aCanGoDown = false;
        }

        if (aCanGoDown && !aCanGoUp)
        {
            // 1073 0053BF90: take the sole permitted neighbouring row.
            SetRow(mRow + 1);
        }
        else if (!aCanGoDown && aCanGoUp)
        {
            SetRow(mRow - 1);
        }
        else if (aCanGoDown && aCanGoUp)
        {
            SetRow((Rand(2) == 0) ? (mRow + 1) : (mRow - 1));
        }
        else
        {
            TOD_ASSERT(false);
        }
    }
}

//0x52B940
void Zombie::AnimateChewSound(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    if (mZombiePhase == ZombiePhase::PHASE_SNORKEL_UP_TO_EAT)
        return;

    Plant* aPlant = FindPlantTarget(ZombieAttackType::ATTACKTYPE_CHEW);
    if (aPlant)
    {
        if (aPlant->mSeedType == SeedType::SEED_HYPNOSHROOM && !aPlant->mIsAsleep)
        {
            Lawn::PlayFoley(FoleyType::FOLEY_FLOOP);
            aPlant->Die(ownerNowNs, visualNowNs, animationNowNs);

            StartMindControlled();
            Effects::AddTodParticle((mX) + 60.0f, (mY) + 40.0f, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_MIND_CONTROL, ownerNowNs);
            TrySpawnLevelAward(ownerNowNs);

            mVelX = 0.17f;
            mSpriteFramePeriodNs = 18 * 10'000'000LL;
            UpdateAnimSpeed(ownerNowNs);
        }
        else if (aPlant->mSeedType == SeedType::SEED_GARLIC)
        {
            if (!mYuckyFace)
            {
                mYuckyFace = true;
                mYuckyFaceStartTimeNs = aStatusNowNs;
                UpdateAnimSpeed(ownerNowNs);
                Lawn::PlayFoley(FoleyType::FOLEY_CHOMP);
            }
        }
        else
        {
            if (aPlant->mSeedType == SeedType::SEED_WALLNUT || aPlant->mSeedType == SeedType::SEED_TALLNUT || aPlant->mSeedType == SeedType::SEED_PUMPKINSHELL)
            {
                Lawn::PlayFoley(FoleyType::FOLEY_CHOMP_SOFT);
            }
            else
            {
                Lawn::PlayFoley(FoleyType::FOLEY_CHOMP);
            }
        }
    }
    else
    {
        if (mMindControlled)
        {
            Lawn::PlayFoley(FoleyType::FOLEY_CHOMP_SOFT);
        }
        else
        {
            Lawn::PlayFoley(FoleyType::FOLEY_CHOMP);
        }
    }
}

//0x52BB40
void Zombie::AnimateChewEffect(std::int64_t ownerNowNs)
{
    if (mZombiePhase == ZombiePhase::PHASE_SNORKEL_UP_TO_EAT)
        return;

    if (Lawn::IsIZombieLevel())
    {
        GridItem* aBrain = UI::board->mChallenge->IZombieGetBrainTarget(this);
        if (aBrain)
        {
            aBrain->mTransparencyTimeNs = std::max<std::int64_t>(aBrain->mTransparencyTimeNs, ownerNowNs+250'000'000);
            return;
        }
    }

    Plant* aPlant = FindPlantTarget(ZombieAttackType::ATTACKTYPE_CHEW);
    if (aPlant)
    {
        // The chew effect can land on the opponent even when the plant took the bite.
        if (auto* opponent = FindZombieTarget())
        {
            opponent->mShotFlashEndTimeNs = ownerNowNs + 250'000'000;
            return;
        }
        if (aPlant->mSeedType == SeedType::SEED_WALLNUT || aPlant->mSeedType == SeedType::SEED_TALLNUT)
        {
            auto aPlacement = BoardDrawPlacement::LawnRow(mRow, BoardDrawPlacement::kProjectile);
            ZombieDrawPosition aDrawPos;
            GetDrawPos(aDrawPos);

            float aPosX = (mX) + 37.0f;
            float aPosY = (mY) + 40.0f + aDrawPos.mBodyY;
            if (mZombieType == ZombieType::ZOMBIE_SNORKEL || mZombieType == ZombieType::ZOMBIE_DOLPHIN_RIDER)
            {
                aPosX -= 7.0f;
                aPosY += 70.0f;
            }
            else if (IsWalkingBackwards())
            {
                aPosX += 47.0f;
            }
            else if (mZombieType == ZombieType::ZOMBIE_BALLOON)
            {
                aPosY += 47.0f;
            }
            else if (mZombieType == ZombieType::ZOMBIE_IMP)
            {
                aPosX += 24.0f;
                aPosY += 40.0f;
            }

            Effects::AddTodParticle(aPosX, aPosY, aPlacement, ParticleEffect::PARTICLE_WALLNUT_EAT_SMALL, ownerNowNs);
        }

        aPlant->mEatenFlashEndTimeNs = std::max<std::int64_t>(aPlant->mEatenFlashEndTimeNs, ownerNowNs+250'000'000);
    }
}

//0x52BCA0
void Zombie::Animate(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    if (mZombiePhase == ZombiePhase::PHASE_JACK_IN_THE_BOX_POPPING ||
        mZombiePhase == ZombiePhase::PHASE_NEWSPAPER_MADDENING ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_RISING ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING_PAUSE_WITHOUT_AXE ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_RISE_WITHOUT_AXE ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_STUNNED ||
        IsImmobilizied(ownerNowNs))
    {
        if (mYuckyFace)
            mYuckyFaceStartTimeNs += static_cast<std::int64_t>(Sexy::gUpdateIntervalNs);
        return;
    }

    // This timeline advances only while the sprite animates. Durations and
    // crossings are measured in active time, excluding frozen and held poses.
    auto beforeNs = mSpritePhaseNs;
    mSpritePhaseNs = Sexy::Deadline::Add(beforeNs, Sexy::gUpdateIntervalNs);
    if (mYuckyFace)
    {
        UpdateYuckyFace(ownerNowNs);
    }

    if (mIsEating && mHasHead)
    {
        int aFrameLength = 6;
        if (mChilledEndTimeNs > aStatusNowNs)
        {
            aFrameLength = 12;
        }
        if (mSpritePhaseNs >= Sexy::TicksToNs(mAnimFrames * aFrameLength))
        {
            beforeNs = mSpritePhaseNs = Sexy::TicksToNs(aFrameLength);
        }
        mFrame = Sexy::NsToTicks(mSpritePhaseNs) / aFrameLength;

        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        if (aBodyReanim)
        {
            static constexpr auto chewTimes = [] {
                using ChewTimes = std::array<std::int32_t, 2>;
                const auto pair = [](float left, float right) {
                    return ChewTimes{static_cast<std::int32_t>(ReanimClock::EventNumerator(left)),
                                     static_cast<std::int32_t>(ReanimClock::EventNumerator(right))};
                };
                std::array<ChewTimes, NUM_ZOMBIE_TYPES> times;
                times.fill(pair(0.14f, 0.68f));
                times[ZOMBIE_POLEVAULTER] = pair(0.38f, 0.80f);
                times[ZOMBIE_NEWSPAPER] = times[ZOMBIE_LADDER] = pair(0.42f, 0.42f);
                times[ZOMBIE_BOBSLED] = pair(0.33f, 0.83f);
                times[ZOMBIE_JACK_IN_THE_BOX] = pair(0.53f, 0.53f);
                times[ZOMBIE_IMP] = pair(0.33f, 0.79f);
                return times;
            }();
            const unsigned type = static_cast<unsigned>(mZombieType);
            const auto [first, second] = chewTimes[type < chewTimes.size() ? type : ZOMBIE_NORMAL];
            const auto events = aBodyReanim->EventsThisStep();
            if (events.Count(first, ReanimClock::EventScale) ||
                (first != second && events.Count(second, ReanimClock::EventScale)))
            {
                AnimateChewSound(ownerNowNs, visualNowNs, animationNowNs);
                AnimateChewEffect(ownerNowNs);
            }
        }
        else
        {
            if (Sexy::CrossedTimeNs(beforeNs, mSpritePhaseNs, Sexy::TicksToNs(4 * aFrameLength)))
            {
                AnimateChewSound(ownerNowNs, visualNowNs, animationNowNs);
            }
            if (Sexy::CrossedTimeNs(beforeNs, mSpritePhaseNs, Sexy::TicksToNs(7 * aFrameLength)) && !mMindControlled)
            {
                AnimateChewEffect(ownerNowNs);
            }
        }
    }
    else
    {
        if (mSpritePhaseNs >= mAnimFrames * mSpriteFramePeriodNs)
        {
            mSpritePhaseNs = 0;
        }
        mFrame = static_cast<int>(mSpritePhaseNs / mSpriteFramePeriodNs);
    }
}

//0x52BEE0
bool Zombie::IsWalkingBackwards()
{
    if (mMindControlled)
        return true;

    if (mZombieHeight == ZombieHeight::HEIGHT_ZOMBIQUARIUM)
    {
        if (mVelZ < 1.5707964f || mVelZ > 4.712389f)
        {
            return true;
        }
    }

    if (mZombieType == ZombieType::ZOMBIE_DIGGER)
    {
        if (mZombiePhase == ZombiePhase::PHASE_DIGGER_RISING || mZombiePhase == ZombiePhase::PHASE_DIGGER_STUNNED || mZombiePhase == ZombiePhase::PHASE_DIGGER_WALKING)
        {
            return true;
        }
        else if (mZombiePhase == ZombiePhase::PHASE_ZOMBIE_DYING || mZombiePhase == ZombiePhase::PHASE_ZOMBIE_BURNED || mZombiePhase == ZombiePhase::PHASE_ZOMBIE_MOWERED)
        {
            return mHasObject;
        }

        return false;
    }

    return mZombieType == ZombieType::ZOMBIE_YETI && !mHasObject;
}

//0x52C310
void Zombie::UpdateReanim(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim == nullptr)
        return;

    if (mZombieType == ZombieType::ZOMBIE_CATAPULT)
    {
        const CatapultLoadState loadState = CatapultCycle::Resolve(
            mZombiePhase == ZombiePhase::PHASE_CATAPULT_LAUNCHING,
            mSummonCounter.mEndNs > 0, (static_cast<double>(aBodyReanim->SamplePlayback().phaseNs) / aBodyReanim->mPeriodNs));
        const bool loaded = loadState == CatapultLoadState::Loaded;
        if (GetBodyDamageIndex() == 2 || mZombiePhase == ZombiePhase::PHASE_ZOMBIE_DYING)
        {
            aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_catapult::Zombie_catapult_pole, loaded
                ? ReanimOptions::Zombie_catapult::Zombie_catapult_pole::ZOMBIE_CATAPULT_POLE_DAMAGE_WITHBALL
                : ReanimOptions::Zombie_catapult::Zombie_catapult_pole::ZOMBIE_CATAPULT_POLE_DAMAGE);
        }
        else
        {
            aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_catapult::Zombie_catapult_pole, loaded
                ? ReanimOptions::Zombie_catapult::Zombie_catapult_pole::ZOMBIE_CATAPULT_POLE_WITHBALL
                : ReanimOptions::Zombie_catapult::Zombie_catapult_pole::ZOMBIE_CATAPULT_POLE);
        }
    }

    ZombieDrawPosition aDrawPos;
    GetDrawPos(aDrawPos);
    float anOffsetX = aDrawPos.mImageOffsetX + 15.0f;
    float anOffsetY = aDrawPos.mImageOffsetY + aDrawPos.mBodyY - 28.0f + 20.0f;
    if ((mZombieType == ZombieType::ZOMBIE_ZAMBONI || mZombieType == ZombieType::ZOMBIE_CATAPULT) && mZombiePhase != ZombiePhase::PHASE_ZOMBIE_BURNED)
    {
        if (mZombiePhase == ZombiePhase::PHASE_ZOMBIE_DYING)
        {
            float aShakeRange = TodAnimateCurveFloat(0.7, 1.0, (static_cast<double>(aBodyReanim->SamplePlayback().phaseNs) / aBodyReanim->mPeriodNs), 0.0f, 1.0f, Curves::EaseOut);
            anOffsetX += RandRangeFloat(-aShakeRange, aShakeRange);
            anOffsetY += RandRangeFloat(-aShakeRange, aShakeRange);
        }
        else if (mBodyHealth < 200)
        {
            anOffsetX += RandRangeFloat(-1.0f, 1.0f);
            anOffsetY += RandRangeFloat(-1.0f, 1.0f);
        }
    }
    if (mZombieType == ZombieType::ZOMBIE_FOOTBALL && mScaleZombie < 1.0f)
    {
        anOffsetY += 20.0f - mScaleZombie * 20.0f;
    }

    bool anOpposite = false;
    if (IsWalkingBackwards())
    {
        anOpposite = true;
    }
    if (mZombieType == ZombieType::ZOMBIE_DANCER || mZombieType == ZombieType::ZOMBIE_BACKUP_DANCER)
    {
        anOpposite = false;

        // 1073 0053CC00 mirrors only the entry dance, not the retained 2F/31 phases.
        if (mZombiePhase == ZombiePhase::PHASE_DANCER_DANCING_IN)
        {
            if (!mIsEating)
            {
                anOpposite = true;
            }
        }

        if (mMindControlled)
        {
            anOpposite = !anOpposite;
        }
    }
    if (anOpposite)
    {
        anOffsetX += 90.0f * mScaleZombie;
    }

    aBodyReanim->mOverlayMatrix.m10 = 0.0f;
    aBodyReanim->mOverlayMatrix.m20 = 0.0f;
    aBodyReanim->mOverlayMatrix.m11 = 0.0f;
    aBodyReanim->mOverlayMatrix.m21 = 0.0f;
    aBodyReanim->mOverlayMatrix.m00 = mScaleZombie;
    aBodyReanim->mOverlayMatrix.m11 = mScaleZombie;
    aBodyReanim->mOverlayMatrix.m02 = anOffsetX + 30.0f - mScaleZombie * 30.0f;
    aBodyReanim->mOverlayMatrix.m12 = anOffsetY + 120.0f - mScaleZombie * 120.0f;
    if (anOpposite)
    {
        aBodyReanim->mOverlayMatrix.m00 = -mScaleZombie;
    }

    Reanimation* aMoweredReanim = Effects::ReanimationTryToGet(mMoweredReanimID);
    if (aMoweredReanim && aMoweredReanim->UpdateAt(visualNowNs, Sexy::gUpdateIntervalNs))
        Effects::ReleaseOwnedReanimation(mMoweredReanimID);
    else if (aMoweredReanim)
    {
        SexyTransform2D aOverlayMatrix;
        aMoweredReanim->GetAttachmentOverlayMatrix(ReanimTracks::LawnMoweredZombie::locator, aOverlayMatrix);
        aOverlayMatrix.m00 *= aBodyReanim->mOverlayMatrix.m00;
        aOverlayMatrix.m10 *= aBodyReanim->mOverlayMatrix.m00;
        aOverlayMatrix.m01 *= aBodyReanim->mOverlayMatrix.m11;
        aOverlayMatrix.m11 *= aBodyReanim->mOverlayMatrix.m11;
        aOverlayMatrix.m02 *= aBodyReanim->mOverlayMatrix.m00;
        aOverlayMatrix.m12 *= aBodyReanim->mOverlayMatrix.m11;
        aOverlayMatrix.m02 += aBodyReanim->mOverlayMatrix.m11;
        aOverlayMatrix.m12 += aBodyReanim->mOverlayMatrix.m12;
        aBodyReanim->mOverlayMatrix = aOverlayMatrix;
    }

    if (aBodyReanim->UpdateAt(animationNowNs, Sexy::gUpdateIntervalNs))
    {
        Effects::ReleaseOwnedReanimation(mBodyReanimID);
        if (mZombieType == ZOMBIE_BOSS)
            mBoss->driver = REANIMATIONID_NULL;
        return;
    }
    aBodyReanim->PropogateColorToAttachments();
}

//0x52C6D0
void Zombie::DrawBobsledReanim(std::int64_t ownerNowNs, Graphics* g, const ZombieDrawPosition& theDrawPos, bool theBeforeZombie)
{
    const auto aStatusNowNs = ownerNowNs;

    int aPosition = GetBobsledPosition();
    bool aDrawFront = false;
    bool aDrawBack = false;
    Zombie* aZombieLeader;
    if (mFromWave == Zombie::ZOMBIE_WAVE_CUTSCENE)
    {
        aZombieLeader = this;
    }
    else
    {
        if (aPosition == -1)
        {
            return;
        }
        if (aPosition == 0)
        {
            aZombieLeader = this;
        }
        else
        {
            aZombieLeader = UI::board->ZombieGet(mRelatedZombieID);
        }
    }

    if (mFromWave == Zombie::ZOMBIE_WAVE_CUTSCENE)
    {
        if (theBeforeZombie)  // 选卡界面中，依次绘制雪橇背面、僵尸本体和雪橇正面
        {
            aDrawBack = true;
        }
        else
        {
            aDrawFront = true;
        }
    }
    else if (mZombiePhase == ZombiePhase::PHASE_BOBSLED_CRASHING)
    {
        if (aPosition == 0 && !theBeforeZombie)  // 雪橇损坏后，在绘制领头僵尸结束后绘制雪橇背面和雪橇正面
        {
            aDrawFront = true;
            aDrawBack = true;
        }
    }
    else if (mZombiePhase == ZombiePhase::PHASE_BOBSLED_SLIDING || mZombiePhase == ZombiePhase::PHASE_ZOMBIE_BURNED)
    {
        if (aPosition == 2 && theBeforeZombie)  // 推行雪橇时或雪橇化为灰烬后，在绘制第 2 只僵尸之前绘制雪橇背面和雪橇正面
        {
            aDrawFront = true;
            aDrawBack = true;
        }
    }
    else if (mZombiePhase == ZombiePhase::PHASE_BOBSLED_BOARDING)
    {
        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        if ((static_cast<double>(aBodyReanim->SamplePlayback().phaseNs) / aBodyReanim->mPeriodNs) < 0.5f)  // 起跳在空中时，绘制第 2 只僵尸之前绘制雪橇背面和雪橇正面
        {
            if (aPosition == 2 && theBeforeZombie)
            {
                aDrawFront = true;
                aDrawBack = true;
            }
        }
        else if (aPosition == 0 && !theBeforeZombie)  // 进入雪橇后，绘制领头僵尸之后绘制雪橇正面
        {
            aDrawFront = true;
        }
        else if (aPosition == 3 && theBeforeZombie)  // 进入雪橇后，绘制末尾僵尸之前绘制雪橇背面
        {
            aDrawBack = true;
        }
    }

    float aOffsetX = (aZombieLeader->mX) + theDrawPos.mImageOffsetX - (mX) - 76.0f;
    float aOffsetY = 15.0f;
    int aBobsledDamageStatus;
    if (mZombiePhase == ZombiePhase::PHASE_BOBSLED_CRASHING)
    {
        aBobsledDamageStatus = 3;
        int aAlpha = TodAnimateCurveNs(300'000'000, 0, mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)), 255, 0, Curves::Linear);
        aOffsetX += (BOBSLED_CRASH_TIME - mPhaseCounter.Ticks(ImmobilizedUntil(ownerNowNs))) * mVelX / ZOMBIE_LIMP_SPEED_FACTOR;  // 还原至雪橇损坏时的位置
        aOffsetX -= TodAnimateCurveNs(BOBSLED_CRASH_TIME * 10'000'000LL, 0, mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)), 0.0f, 50.0f, Curves::EaseOut);  // 计算雪橇惯性产生的横向位移
        aOffsetY += TodAnimateCurveNs(BOBSLED_CRASH_TIME * 10'000'000LL, 750'000'000, mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)), 5.0f, 10.0f, Curves::Linear);
        if (aAlpha != 255)
        {
            g->mColorizeImages = true;
            g->mColor = Color(255, 255, 255, aAlpha);
        }
    }
    else
    {
        aBobsledDamageStatus = aZombieLeader->GetHelmDamageIndex();
    }

    Image* aImage;
    if (aBobsledDamageStatus == 0)
    {
        aImage = IMAGE_ZOMBIE_BOBSLED1;
    }
    else if (aBobsledDamageStatus == 1)
    {
        aImage = IMAGE_ZOMBIE_BOBSLED2;
    }
    else if (aBobsledDamageStatus == 2)
    {
        aImage = IMAGE_ZOMBIE_BOBSLED3;
    }
    else
    {
        aImage = IMAGE_ZOMBIE_BOBSLED4;
    }

    if (mZombiePhase == ZombiePhase::PHASE_ZOMBIE_BURNED)
    {
        g->mColorizeImages = true;
        g->mColor = Color::Black;
    }

    if (aDrawBack && aBobsledDamageStatus != 3)
    {
        g->DrawImageF(IMAGE_ZOMBIE_BOBSLED_INSIDE, aOffsetX + 89.0f, aOffsetY);
    }
    if (aDrawFront)
    {
        g->DrawImageF(aImage, aOffsetX, aOffsetY);
    }

    if (aZombieLeader->mShotFlashEndTimeNs > aStatusNowNs)
    {
        g->mDrawMode = Graphics::DRAWMODE_ADDITIVE;
        g->mColorizeImages = true;
        int aGrayness = static_cast<int>((aZombieLeader->mShotFlashEndTimeNs - aStatusNowNs) / 1'000'000);
        g->mColor = Color(aGrayness, aGrayness, aGrayness, 255);

        if (aDrawBack && aBobsledDamageStatus != 3)
        {
            g->DrawImageF(IMAGE_ZOMBIE_BOBSLED_INSIDE, aOffsetX + 89.0f, aOffsetY);
        }
        if (aDrawFront)
        {
            g->DrawImageF(aImage, aOffsetX, aOffsetY);
        }

        g->mDrawMode = Graphics::DRAWMODE_NORMAL;
    }

    g->mColorizeImages = false;
}

//0x52CA90
void Zombie::DrawBungeeReanim(std::int64_t ownerNowNs, Graphics* g)
{
    Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
    // float anOffsetY = theDrawPos.mBodyY + theDrawPos.mImageOffsetY + 14.0f;
    DrawBungeeCord(g, -22);
    aBodyReanim->DrawRanges(g, ReanimRanges::Zombie_bungi::Body);

    Zombie* aDroppedZombie = UI::board ? UI::board->ZombieTryToGet(mRelatedZombieID) : nullptr;
    if (aDroppedZombie)
    {
        Graphics aDropGraphics(*g);
        aDropGraphics.mTransY -= mAltitude;
        aDropGraphics.mTransX += (aDroppedZombie->mX) - (mX);
        //aDropGraphics.Translate((aDroppedZombie->mX) - (mX), -mAltitude);

        ZombieDrawPosition aDroppedDrawPos;
        aDroppedZombie->GetDrawPos(aDroppedDrawPos);
        aDroppedZombie->DrawReanim(ownerNowNs, &aDropGraphics, aDroppedDrawPos);
    }
    else if (UI::board)
    {
        Plant* aPlant = BoardState::plants.DataArrayTryToGet((unsigned int)mBungee.mTargetPlantID);
        if (aPlant)
        {
            Graphics aPlantGraphics(*g);
            aPlantGraphics.mTransY += 30.0f - mAltitude;
            if (mZombiePhase == ZombiePhase::PHASE_BUNGEE_RISING)
            {
                if (aPlant->mSeedType == SeedType::SEED_SPIKEWEED || aPlant->mSeedType == SeedType::SEED_SPIKEROCK)
                {
                    aPlantGraphics.mTransY -= 34.0f;
                }
            }
            if (aPlant->mPlantCol <= 4 && UI::board->StageHasRoof())
            {
                aPlantGraphics.mTransY += 10;
            }

            aPlant->Draw(ownerNowNs, &aPlantGraphics);
        }
    }

    aBodyReanim->DrawRanges(g, ReanimRanges::Zombie_bungi::Arms);
}

//0x52CCA0
bool Zombie::HasBungeeTarget()
{
    return IsOnBoard() && !Lawn::IsFinalBossLevel() && mZombiePhase != PHASE_BUNGEE_RISING &&
        mRelatedZombieID == ZOMBIEID_NULL;
}

void Zombie::DrawBungeeTarget(Graphics* g)
{
    ZombieDrawPosition aDrawPos;
    GetDrawPos(aDrawPos);
    float aTargetX = (mX) + 10.0f;
    float aTargetY = (mY) + 60.0f + aDrawPos.mBodyY + aDrawPos.mImageOffsetY;
    if (mZombiePhase == ZombiePhase::PHASE_BUNGEE_DIVING || mZombiePhase == ZombiePhase::PHASE_BUNGEE_DIVING_SCREAMING)
    {
        aTargetX += TodAnimateCurveFloat(BUNGEE_ZOMBIE_HEIGHT, BUNGEE_ZOMBIE_HEIGHT - 400, (int)mAltitude, 30.0f, 0.0f, Curves::Linear);
        aTargetY += TodAnimateCurveFloat(BUNGEE_ZOMBIE_HEIGHT, BUNGEE_ZOMBIE_HEIGHT - 400, (int)mAltitude, -600.0f, 0.0f, Curves::Linear);
    }

    g->DrawImageF(IMAGE_BUNGEETARGET, aTargetX, aTargetY + mAltitude);
}

namespace
{
// 舞王聚光灯颜色表（手工生成；整型直下标 0..4，与原 switch 表达式
// mBirthTimeNs/100*7%5 的值域一一对应）
// Color 无 constexpr 构造——表为运行期初始化（一次性，静态存储）
const Color kDancerSpotlight[5] = {
    Color(250, 250, 160),  // 0
    Color(114, 234, 170),  // 1
    Color(216, 126, 202),  // 2
    Color(90, 110, 140),   // 3
    Color(240, 90, 130),   // 4
};
static_assert(sizeof(kDancerSpotlight) / sizeof(kDancerSpotlight[0]) == 5, "聚光灯表槽位");
}  // namespace

//0x52CDF0
// GOTY @Patoke: 0x53D710
void Zombie::DrawDancerReanim(std::int64_t ownerNowNs, Graphics* g)
{
    const auto aStatusNowNs = ownerNowNs;

    Color aSpotLightColor;
    bool aDrawSpotLight = false;
    if (mZombiePhase != ZombiePhase::PHASE_DANCER_DANCING_IN && mZombiePhase != ZombiePhase::PHASE_DANCER_SNAPPING_FINGERS &&
        mZombiePhase != ZombiePhase::PHASE_ZOMBIE_NORMAL && mZombiePhase != ZombiePhase::PHASE_ZOMBIE_DYING && Lawn::gameScene != GameScenes::SCENE_ZOMBIES_WON)
    {
        aDrawSpotLight = true;

        // B 形态 -> 常量表（下方 kDancerSpotlight，整型直下标 0..4）
        aSpotLightColor = kDancerSpotlight[aStatusNowNs-mBirthTimeNs >= 7'000'000'000LL ? (aStatusNowNs-mBirthTimeNs) / 1'000'000'000 * 7 % 5 : 0];

        g->mColorizeImages = true;
        g->mColor = aSpotLightColor;
        ReanimSprites::Spotlight2.DrawScaled(g, -30.0f, 60.0f, 4.0f, 4.0f);
        g->mColorizeImages = false;
    }

    Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
    aBodyReanim->Draw(g);

    if (aDrawSpotLight)
    {
        g->mColorizeImages = true;
        g->mColor = aSpotLightColor;
        ReanimSprites::Spotlight.DrawScaled(g, -30.0f, -480.0f, 4.0f, 4.0f);
        g->mColorizeImages = false;
    }
}

//0x52D020
// GOTY @Patoke: 0x53D950
void Zombie::DrawReanim(std::int64_t ownerNowNs, Graphics* g, const ZombieDrawPosition& theDrawPos, std::span<const ReanimRange> part)
{
    const auto aStatusNowNs = ownerNowNs;

    Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
    if (aBodyReanim == nullptr)
    {
        // @Patoke: missing debug check (this string is not in the game binaries)
#ifdef _DEBUG
        TodTrace("Missing zombie reanimation");
#endif
        return;
    }

    if (theDrawPos.mClipHeight > CLIP_HEIGHT_LIMIT)
    {
        float aDrawHeight = 120.0f - theDrawPos.mClipHeight + 71.0f;
        g->SetClipRect(theDrawPos.mImageOffsetX - 200.0f, theDrawPos.mImageOffsetY + theDrawPos.mBodyY - 78.0f, 520, aDrawHeight);
    }

    int aFadeAlpha = 255;
    if (mFadeEndTimeNs >= 0)
    {
        aFadeAlpha = ClampInt(static_cast<int>(255 * std::max<std::int64_t>(0, mFadeEndTimeNs-aStatusNowNs) / 100'000'000), 0, 255);
    }

    Color aColorOverride(255, 255, 255, aFadeAlpha);
    Color aExtraAdditiveColor = Color::Black;
    bool aEnableExtraAdditiveDraw = false;
    if (mZombiePhase == ZombiePhase::PHASE_ZOMBIE_BURNED)
    {
        aColorOverride = Color(0, 0, 0, aFadeAlpha);
        aExtraAdditiveColor = Color::Black;
        aEnableExtraAdditiveDraw = false;
    }
    else if (((ZombieFlagsOf(mZombieType) & ZombieFlags::Boss) != 0) && mZombiePhase != ZombiePhase::PHASE_ZOMBIE_DYING && mBodyHealth < mBodyMaxHealth / BOSS_FLASH_HEALTH_FRACTION)
    {
        int aGrayness = TodAnimateCurveNs(0, 390'000'000, ownerNowNs % 400'000'000, 155, 255, Curves::Bounce);
        if (mChilledEndTimeNs > aStatusNowNs || mIceTrapEndTimeNs > aStatusNowNs)
        {
            int aColdColor = TodAnimateCurveNs(0, 390'000'000, ownerNowNs % 400'000'000, 65, 75, Curves::Bounce);
            aColorOverride = Color(aColdColor, aColdColor, aGrayness, aFadeAlpha);
        }
        else
        {
            aColorOverride = Color(aGrayness, aGrayness, aGrayness, aFadeAlpha);
        }

        aExtraAdditiveColor = Color::Black;
        aEnableExtraAdditiveDraw = false;
    }
    else if (mMindControlled)
    {
        aColorOverride = ZOMBIE_MINDCONTROLLED_COLOR;
        aColorOverride.mAlpha = aFadeAlpha;
        aExtraAdditiveColor = aColorOverride;
        aEnableExtraAdditiveDraw = true;
    }
    else if (mChilledEndTimeNs > aStatusNowNs || mIceTrapEndTimeNs > aStatusNowNs)
    {
        aColorOverride = Color(75, 75, 255, aFadeAlpha);
        aExtraAdditiveColor = aColorOverride;
        aEnableExtraAdditiveDraw = true;
    }
    else if (mZombieHeight == ZombieHeight::HEIGHT_ZOMBIQUARIUM && mBodyHealth < 100)
    {
        aColorOverride = Color(100, 150, 25, aFadeAlpha);
        aExtraAdditiveColor = aColorOverride;
        aEnableExtraAdditiveDraw = true;
    }
    if (mShotFlashEndTimeNs > aStatusNowNs && !IsBobsledTeamWithSled())
    {
        int aGrayness = static_cast<int>((mShotFlashEndTimeNs - aStatusNowNs) / 1'000'000);
        Color aHighlightColor(aGrayness, aGrayness, aGrayness, 255);
        aExtraAdditiveColor = ColorAdd(aHighlightColor, aExtraAdditiveColor);
        aEnableExtraAdditiveDraw = true;
    }
    aBodyReanim->mColorOverride = aColorOverride;
    aBodyReanim->mExtraAdditiveColor = aExtraAdditiveColor;
    aBodyReanim->mEnableExtraAdditiveDraw = aEnableExtraAdditiveDraw;

    if (mZombieType == ZombieType::ZOMBIE_BOBSLED)
    {
        DrawBobsledReanim(ownerNowNs, g, theDrawPos, true);
        aBodyReanim->Draw(g);
        DrawBobsledReanim(ownerNowNs, g, theDrawPos, false);
    }
    else if (mZombieType == ZombieType::ZOMBIE_BUNGEE)
    {
        DrawBungeeReanim(ownerNowNs, g);
    }
    else if (mZombieType == ZombieType::ZOMBIE_DANCER)
    {
        DrawDancerReanim(ownerNowNs, g);
    }
    else if (mZombieType == ZOMBIE_BOSS)
    {
        if (part.empty())
            aBodyReanim->DrawRanges(g, ReanimRanges::Zombie_boss::Body);
        else
            aBodyReanim->DrawRanges(g, part);
    }
    else if (mShieldType == SHIELDTYPE_NONE)
    {
        aBodyReanim->Draw(g);
    }
    else
    {
        ReanimatorFrameTime frame;
        aBodyReanim->GetFrameTime(&frame);
        // The owner interleaves its equipment with the body. Only the shield
        // receives recoil and the independent hit flash.
        std::span<const ReanimRange> shield;
        std::span<const ReanimRange> hands;
        switch (mShieldType)
        {
        case SHIELDTYPE_DOOR:
            if (mDoorRegripped)
                aBodyReanim->DrawRanges(g, ReanimRanges::Zombie::AfterBite, frame);
            else
            {
                aBodyReanim->DrawRanges(g, ReanimRanges::Zombie::BehindDoor, frame);
                hands = ReanimRanges::Zombie::Hand;
            }
            shield = ReanimRanges::Zombie::Door;
            break;
        case SHIELDTYPE_NEWSPAPER:
            aBodyReanim->DrawRanges(g, ReanimRanges::Zombie_paper::Reader, frame);
            shield = ReanimRanges::Zombie_paper::Paper;
            hands = ReanimRanges::Zombie_paper::Hands;
            break;
        case SHIELDTYPE_LADDER:
            aBodyReanim->DrawRanges(g, ReanimRanges::Zombie_ladder::Carrier, frame);
            shield = ReanimRanges::Zombie_ladder::Ladder;
            hands = ReanimRanges::Zombie_ladder::Hand;
            break;
        default:
            TOD_ASSERT(false);
            break;
        }

        if (mZombiePhase == ZombiePhase::PHASE_ZOMBIE_BURNED)
        {
            aBodyReanim->mColorOverride = Color(0, 0, 0, aFadeAlpha);
            aBodyReanim->mExtraAdditiveColor = Color::Black;
            aBodyReanim->mEnableExtraAdditiveDraw = false;
        }
        else if (mShieldFlashEndTimeNs > aStatusNowNs)
        {
            int aGrayness = static_cast<int>((mShieldFlashEndTimeNs - aStatusNowNs) / 1'000'000);
            aBodyReanim->mColorOverride = Color(aGrayness, aGrayness, aGrayness, aFadeAlpha);
            aBodyReanim->mExtraAdditiveColor = Color::White;
            aBodyReanim->mEnableExtraAdditiveDraw = true;
        }
        else
        {
            aBodyReanim->mColorOverride = Color(255, 255, 255, aFadeAlpha);
            aBodyReanim->mExtraAdditiveColor = Color::Black;
            aBodyReanim->mEnableExtraAdditiveDraw = false;
        }

        float aShieldHitOffset = 0.0f;
        if (mShieldRecoilEndTimeNs > aStatusNowNs)
        {
            aShieldHitOffset = TodAnimateCurveNs(120'000'000, 0, std::max<std::int64_t>(0, mShieldRecoilEndTimeNs - aStatusNowNs), 3.0f, 0.0f, Curves::Linear);
        }

        const float aOriginalTransX = g->mTransX;
        g->mTransX = aOriginalTransX + aShieldHitOffset;
        aBodyReanim->DrawRanges(g, shield, frame);
        g->mTransX = aOriginalTransX;
        aBodyReanim->mColorOverride = aColorOverride;
        aBodyReanim->mExtraAdditiveColor = aExtraAdditiveColor;
        aBodyReanim->mEnableExtraAdditiveDraw = aEnableExtraAdditiveDraw;
        if (!hands.empty())
            aBodyReanim->DrawRanges(g, hands, frame);
    }

    g->ClearClipRect();
}

//0x52D6D0

static int BodyDamageIndexAtHealth(const Zombie& zombie, int health)
{
    const int maxHealth = zombie.mBodyMaxHealth;
    if ((ZombieFlagsOf(zombie.mZombieType) & ZombieFlags::Boss) != 0)
    {
        if (health < maxHealth / 2)
            return 2;
        return health < maxHealth * 4 / 5 ? 1 : 0;
    }

    if (health < maxHealth / 3)
        return 2;
    return health < maxHealth * 2 / 3 ? 1 : 0;
}

//0x52D710
int Zombie::GetBodyDamageIndex()
{
    return BodyDamageIndexAtHealth(*this, mBodyHealth);
}

//0x52D780

//0x52D7C0
void ActorVisuals::DrawBungeeCord(Graphics* g, float x, float y, float scale, float anchorY)
{
    const int height = IMAGE_BUNGEECORD->mHeight * scale;
    for (float pos = anchorY - height; pos > -height; pos -= height)
        TodDrawImageScaledF(g, IMAGE_BUNGEECORD, x + 61.0f - 4.0f / scale, pos - y, scale, scale);
}

void Zombie::DrawBungeeCord(Graphics* g, int theOffsetX)
{
    float aPosX, aPosY;
    GetTrackPosition(ReanimTrackId::Zombie_bungi_body, aPosX, aPosY);

    bool aSetClip = false;
    Zombie* aBoss = nullptr;
    if (IsOnBoard() && Lawn::IsFinalBossLevel())
    {
        aBoss = UI::board->FindBossBungeeOwner(UI::board->ZombieGetID(this));
        if (!aBoss)
            aBoss = UI::board->GetBossZombie();
    }
    if (aBoss)
    {
        int aClipAmount = 55;
        if (aBoss->mZombiePhase == ZombiePhase::PHASE_BOSS_BUNGEES_LEAVE)
        {
            Reanimation* aBossReanim = Effects::ReanimationGet(aBoss->mBodyReanimID);
            aClipAmount = TodAnimateCurveFloat(0.0, 0.2, (static_cast<double>(aBossReanim->SamplePlayback().phaseNs) / aBossReanim->mPeriodNs), 55.0f, 0.0f, Curves::Linear);
        }

        if (mBungee.mTargetCol > aBoss->mBoss->mTargetCol)
        {
            g->SetClipRect(Rect(-g->mTransX, aClipAmount - g->mTransY, BOARD_WIDTH, BOARD_HEIGHT));
            aSetClip = true;
        }
    }

    ActorVisuals::DrawBungeeCord(g, theOffsetX, mY, mScaleZombie, aPosY);

    if (aSetClip)
    {
        g->ClearClipRect();
    }
}

static inline void GetDolphinDrawPos(const Zombie& zombie, ZombieDrawPosition& pos)
{
    pos.mBodyY = -zombie.mAltitude;
    pos.mClipHeight = CLIP_HEIGHT_OFF;

    if (zombie.mZombiePhase == ZombiePhase::PHASE_DOLPHIN_INTO_POOL)
    {
        const auto* body = Effects::ReanimationTryToGet(zombie.mBodyReanimID);
        if (!body) return;
        const double progress = static_cast<double>(body->SamplePlayback().phaseNs) / body->mPeriodNs;

        if (progress >= 0.56f && progress <= 0.65f)  // 跳上海豚的起跳过程
        {
            pos.mClipHeight = 0.0f;
        }
        else if (progress >= 0.75f)  // 跳上海豚的下落过程
        {
            pos.mClipHeight = -zombie.mAltitude - 10.0f;
        }
    }
    else if (zombie.mZombiePhase == ZombiePhase::PHASE_DOLPHIN_RIDING)
    {
        pos.mImageOffsetX += 70.0f;  // Compensate the 70 pixel dolphin mounting offset.

        if (zombie.mZombieHeight == ZombieHeight::HEIGHT_DRAGGED_UNDER)
        {
            pos.mClipHeight = -zombie.mAltitude - 15.0f;
        }
        else
        {
            pos.mClipHeight = -zombie.mAltitude - 10.0f;
        }
    }
    else if (zombie.mZombiePhase == ZombiePhase::PHASE_DOLPHIN_IN_JUMP)
    {
        pos.mImageOffsetX += 70.0f + zombie.mAltitude;

        const auto* body = Effects::ReanimationTryToGet(zombie.mBodyReanimID);
        if (!body) return;
        const double progress = static_cast<double>(body->SamplePlayback().phaseNs) / body->mPeriodNs;
        if (progress <= 0.06f)  // 起跳出水之前
        {
            pos.mClipHeight = -zombie.mAltitude - 10.0f;
        }
        else if (progress >= 0.5f && progress <= 0.76f) // 起跳过程中（脱离水面后至重新入水前）
        {
            pos.mClipHeight = -13.0f;
        }
    }
    else if (zombie.mZombiePhase == ZombiePhase::PHASE_DOLPHIN_WALKING_IN_POOL || zombie.mZombiePhase == ZombiePhase::PHASE_ZOMBIE_DYING)
    {
        pos.mImageOffsetY += 50.0f;  // 额外 50 像素的横坐标偏移用于弥补跳跃过程中前进的距离

        if (zombie.mZombiePhase == ZombiePhase::PHASE_ZOMBIE_DYING)
        {
            pos.mClipHeight = -zombie.mAltitude + 44.0f;
        }
        else if (zombie.mZombieHeight == ZombieHeight::HEIGHT_DRAGGED_UNDER)
        {
            pos.mClipHeight = -zombie.mAltitude + 36.0f;
        }
    }
    else if (zombie.mZombiePhase == ZombiePhase::PHASE_DOLPHIN_WALKING && zombie.mZombieHeight == ZombieHeight::HEIGHT_OUT_OF_POOL)
    {
        pos.mClipHeight = -zombie.mAltitude;
    }
    else if (zombie.mZombiePhase == ZombiePhase::PHASE_DOLPHIN_WALKING_WITHOUT_DOLPHIN && zombie.mZombieHeight == ZombieHeight::HEIGHT_OUT_OF_POOL)
    {
        pos.mClipHeight = -zombie.mAltitude;
    }
}

//0x52D9E0
void ActorVisuals::ZombieImageOffset(ZombieType mZombieType, float& x, float& y)
{
    x = 0;
    y = 0;

    // 各类型体型贴图偏移修正：按 ZombieType 真实枚举值（0..38）直查，零分支。
    // 注意 ZOMBIE_INVALID = -1 不占槽、ZOMBIE_NORMAL = 0。
    static constexpr struct { float mDX; float mDY; } kZombieImageOffsetFix[] = {
		{ 0, 0 },   //  0 ZOMBIE_NORMAL                    普通僵尸
		{ 0, 0 },   //  1 ZOMBIE_FLAG                      旗帜僵尸
		{ 0, 0 },   //  2 ZOMBIE_TRAFFIC_CONE              路障僵尸
		{ -6, -11 },   //  3 ZOMBIE_POLEVAULTER               撑杆僵尸
		{ 0, 0 },   //  4 ZOMBIE_PAIL                      铁桶僵尸
		{ 0, 0 },   //  5 ZOMBIE_NEWSPAPER                 读报僵尸
		{ 0, 0 },   //  6 ZOMBIE_DOOR                      铁门僵尸
		{ 0, -16 },   //  7 ZOMBIE_FOOTBALL                  橄榄球僵尸
		{ 0, 0 },   //  8 ZOMBIE_DANCER                    舞王僵尸
		{ 0, 0 },   //  9 ZOMBIE_BACKUP_DANCER             伴舞僵尸
		{ 0, 0 },   // 10 ZOMBIE_DUCKY_TUBE                鸭子救生圈僵尸
		{ 0, 0 },   // 11 ZOMBIE_SNORKEL                   潜水僵尸
		{ 68, -23 },   // 12 ZOMBIE_ZAMBONI                   雪橇车僵尸
		{ 0, -12 },   // 13 ZOMBIE_BOBSLED                   雪橇小队僵尸
		{ 0, 0 },   // 14 ZOMBIE_DOLPHIN_RIDER             海豚骑士僵尸
		{ 0, 0 },   // 15 ZOMBIE_JACK_IN_THE_BOX           玩偶匣僵尸
		{ 0, 17 },   // 16 ZOMBIE_BALLOON                   气球僵尸
		{ 0, 0 },   // 17 ZOMBIE_DIGGER                    矿工僵尸
		{ 0, 16 },   // 18 ZOMBIE_POGO                      跳跳僵尸
		{ 0, -20 },   // 19 ZOMBIE_YETI                      雪人僵尸
		{ 0, 0 },   // 20 ZOMBIE_BUNGEE                    蹦极僵尸
		{ 0, 0 },   // 21 ZOMBIE_LADDER                    梯子僵尸
		{ -25, -18 },   // 22 ZOMBIE_CATAPULT                  投石车僵尸
		{ 0, -8 },   // 23 ZOMBIE_GARGANTUAR                伽刚特尔
		{ 0, 0 },   // 24 ZOMBIE_IMP                       小鬼
		{ 0, 0 },   // 25 ZOMBIE_BOSS                      僵王博士
		{ 0, 0 },   // 26 ZOMBIE_PEA_HEAD                  豌豆头
		{ 0, 0 },   // 27 ZOMBIE_WALLNUT_HEAD              坚果头
		{ 0, 0 },   // 28 ZOMBIE_JALAPENO_HEAD             辣椒头
		{ 0, 0 },   // 29 ZOMBIE_GATLING_HEAD              机枪头
		{ 0, 0 },   // 30 ZOMBIE_SQUASH_HEAD               倭瓜头
		{ 0, 0 },   // 31 ZOMBIE_TALLNUT_HEAD              高坚果头
		{ 0, -8 },   // 32 ZOMBIE_REDEYE_GARGANTUAR         红眼伽刚特尔
		{ 0, 0 },   // 33 NUM_ZOMBIE_TYPES                 哨兵位
		{ 0, 0 },   // 34 ZOMBIE_CACHED_POLEVAULTER_WITH_POLE 缓存撑杆
    };
    if ((unsigned)mZombieType < sizeof(kZombieImageOffsetFix) / sizeof(kZombieImageOffsetFix[0]))
    {
        x += kZombieImageOffsetFix[mZombieType].mDX;
        y += kZombieImageOffsetFix[mZombieType].mDY;
    }
}

void Zombie::GetDrawPos(ZombieDrawPosition& theDrawPos)
{
    const auto ownerNowNs = UI::board ? static_cast<std::int64_t>(UI::board->mLevelTimeNs) : 0;
    ActorVisuals::ZombieImageOffset(mZombieType, theDrawPos.mImageOffsetX, theDrawPos.mImageOffsetY);

    if (mZombiePhase == ZombiePhase::PHASE_RISING_FROM_GRAVE)
    {
        theDrawPos.mBodyY = -mAltitude;

        if (mInPool)
        {
            theDrawPos.mClipHeight = theDrawPos.mBodyY;
        }
        else
        {
            float aHeightLimit = std::min(mPhaseCounter.Ticks(ImmobilizedUntil(ownerNowNs)), 40);
            theDrawPos.mClipHeight = theDrawPos.mBodyY + aHeightLimit;
        }

        if (IsOnHighGround())
        {
            theDrawPos.mBodyY -= HIGH_GROUND_HEIGHT;
        }

        return;
    }

    if (mZombieType == ZombieType::ZOMBIE_DOLPHIN_RIDER) [[unlikely]]
    {
        GetDolphinDrawPos(*this, theDrawPos);
    }
    else if (mZombieType == ZombieType::ZOMBIE_SNORKEL) [[unlikely]]
    {
        theDrawPos.mBodyY = -mAltitude;
        theDrawPos.mClipHeight = CLIP_HEIGHT_OFF;

        if (mZombiePhase == ZombiePhase::PHASE_SNORKEL_INTO_POOL)
        {
            const auto* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
            if (aBodyReanim && (static_cast<double>(aBodyReanim->SamplePlayback().phaseNs) / aBodyReanim->mPeriodNs) >= 0.8f)  // 入水后
            {
                theDrawPos.mClipHeight = -10.0f;
            }
        }
        else if (mInPool)
        {
            theDrawPos.mClipHeight = -mAltitude - 5.0f;
            theDrawPos.mClipHeight += 20.0f - 20.0f * mScaleZombie;
        }
    }
    else if (mInPool)
    {
        theDrawPos.mBodyY = -mAltitude;
        theDrawPos.mClipHeight = -mAltitude - 7.0f;
        theDrawPos.mClipHeight += 10.0f - 10.0f * mScaleZombie;

        if (mIsEating)
        {
            theDrawPos.mClipHeight += 7.0f;
        }
    }
    else if (mZombiePhase == ZombiePhase::PHASE_DANCER_RISING)
    {
        theDrawPos.mBodyY = -mAltitude;
        theDrawPos.mClipHeight = -mAltitude;

        if (IsOnHighGround())
        {
            theDrawPos.mBodyY -= HIGH_GROUND_HEIGHT;
        }
    }
    else if (mZombiePhase == ZombiePhase::PHASE_DIGGER_RISING || mZombiePhase == ZombiePhase::PHASE_DIGGER_RISE_WITHOUT_AXE)
    {
        theDrawPos.mBodyY = -mAltitude;

        if (mPhaseCounter.Remaining(ImmobilizedUntil(ownerNowNs)) > Sexy::TicksToNs(20))
        {
            theDrawPos.mClipHeight = -mAltitude;
        }
        else
        {
            theDrawPos.mClipHeight = CLIP_HEIGHT_OFF;
        }
    }
    else if (mZombieType == ZombieType::ZOMBIE_BUNGEE)
    {
        theDrawPos.mBodyY = -mAltitude;
        theDrawPos.mImageOffsetX -= 18.0f;

        if (IsOnHighGround())
        {
            theDrawPos.mBodyY -= HIGH_GROUND_HEIGHT;
        }

        theDrawPos.mClipHeight = CLIP_HEIGHT_OFF;
    }
    else
    {
        theDrawPos.mBodyY = -mAltitude;
        theDrawPos.mClipHeight = CLIP_HEIGHT_OFF;
    }
}

//0x52DF90
int Zombie::GetDancerFrame(std::int64_t ownerNowNs)
{
    if (mFromWave == Zombie::ZOMBIE_WAVE_UI || IsImmobilizied(ownerNowNs))
        return 0;

    int aFrameLength = 20;
    int aFramesCount = 23;
    if (mZombiePhase == ZombiePhase::PHASE_DANCER_DANCING_IN)
    {
        aFramesCount = 11;
        aFrameLength = 10;
    }

#ifdef DO_FIX_BUGS
    if (UI::board)
    {
        return static_cast<int>((ownerNowNs /
            (std::uint64_t(aFrameLength) * 10'000'000)) % aFramesCount);  // 修复“女仆秘籍”
    }
    else
    {
        return static_cast<int>((Lawn::dancerClockNs / Sexy::TicksToNs(aFrameLength)) % aFramesCount);
    }
#else
    return static_cast<int>((Lawn::dancerClockNs / Sexy::TicksToNs(aFrameLength)) % aFramesCount);
#endif
}

//0x52DFE0
// GOTY @Patoke: 0x53E900
ZombiePhase Zombie::GetDancerPhase(std::int64_t ownerNowNs)
{
    int aFrame = GetDancerFrame(ownerNowNs);

    return
        aFrame <= 11 ? ZombiePhase::PHASE_DANCER_DANCING_LEFT :
        aFrame <= 12 ? ZombiePhase::PHASE_DANCER_WALK_TO_RAISE :
        aFrame <= 18 ? ZombiePhase::PHASE_DANCER_RAISE_LEFT_1 :
                       ZombiePhase::PHASE_DANCER_RAISE_LEFT_2;
}

namespace
{
struct IceTrapAdjust
{
    float mDx;
    float mDy;
    float mScale;
    bool mAdjust;   // false = 哨兵：不调整
};

void IceTrapAdjustCaseGargantuar(Zombie& , IceTrapAdjust& lc)
{
            lc.mDx -= 20.0f;
            lc.mDy -= 7.0f;
            lc.mScale = 1.6f;
}

}  // namespace

//0x52E020
void Zombie::DrawIceTrap(Graphics* g, const ZombieDrawPosition& theDrawPos, bool theFront)
{
    if (mInPool || ((ZombieFlagsOf(mZombieType) & ZombieFlags::Boss) != 0))
        return;

    float aOffsetX = 46.0f;
    float aOffsetY = theDrawPos.mBodyY + 92.0f;
    float aScale = 1.0f;
    IceTrapAdjust aAdjust{aOffsetX, aOffsetY, aScale, false};
    switch (mZombieType)
    {
    case ZombieType::ZOMBIE_BALLOON: {
        aAdjust.mDx -= 9.0f;
        aAdjust.mDy += 27.0f;
        break;
    }
    case ZombieType::ZOMBIE_DIGGER:
        aAdjust.mDx -= 27.0f;
        break;
    case ZombieType::ZOMBIE_POGO: {
        aAdjust.mDx -= 10.0f;
        aAdjust.mDy += 20.0f;
        break;
    }
    case ZombieType::ZOMBIE_BUNGEE: {
        aAdjust.mDx -= 45.0f;
        aAdjust.mDy -= 23.0f;
        aAdjust.mScale = 1.2f;
        break;
    }
    case ZombieType::ZOMBIE_CATAPULT:
        aAdjust.mDx += 32.0f;
        break;
    case ZombieType::ZOMBIE_GARGANTUAR:
    case ZombieType::ZOMBIE_REDEYE_GARGANTUAR:
        IceTrapAdjustCaseGargantuar(*this, aAdjust);
        break;
    default:
        break;
    }
    aOffsetX = aAdjust.mDx;
    aOffsetY = aAdjust.mDy;
    aScale = aAdjust.mScale;


    TodDrawImageScaledF(g, theFront ? IMAGE_ICETRAP : IMAGE_ICETRAP2, aOffsetX, aOffsetY, aScale, aScale);
}

namespace
{
struct ButterAdjust
{
    float mDx;
    float mDy;
    float mScale;
};

void ButterAdjustCaseGargantuar(Zombie& , ButterAdjust& lc)
{
            lc.mDx -= 5.0f;
            lc.mDy -= 15.0f;
            lc.mScale = 1.2f;
}

}  // namespace

//0x52E150
// GOTY @Patoke: 0x53EAD0
void Zombie::DrawButter(Graphics* g)
{
    float aOffsetX, aOffsetY;
    GetHeadPosition(aOffsetX, aOffsetY);
    float aScale = 1.0f;
    aOffsetX -= (mX) + 29.0f;
    aOffsetY -= (mY) + 36.0f;

    ButterAdjust aAdjust{aOffsetX, aOffsetY, aScale};
    switch (mZombieType)
    {
    case ZombieType::ZOMBIE_POGO:
        aAdjust.mDy -= 5.0f;
        break;
    case ZombieType::ZOMBIE_GARGANTUAR:
    case ZombieType::ZOMBIE_REDEYE_GARGANTUAR:
        ButterAdjustCaseGargantuar(*this, aAdjust);
        break;
    case ZombieType::ZOMBIE_WALLNUT_HEAD: {
        aAdjust.mDx -= 6.0f;
        aAdjust.mDy -= 1.0f;
        break;
    }
    case ZombieType::ZOMBIE_SQUASH_HEAD: {
        aAdjust.mDx += 6.0f;
        aAdjust.mDy -= 9.0f;
        break;
    }
    case ZombieType::ZOMBIE_TALLNUT_HEAD: {
        aAdjust.mDx -= 24.0f;
        aAdjust.mDy -= 39.0f;
        break;
    }
    default:
        break;
    }
    aOffsetX = aAdjust.mDx;
    aOffsetY = aAdjust.mDy;
    aScale = aAdjust.mScale;


    ReanimSprites::ButterSplat.DrawScaled(g, aOffsetX, aOffsetY, aScale, aScale);
}

//0x52E2E0
// GOTY @Patoke: 0x53EC85
void Zombie::Draw(std::int64_t ownerNowNs, Graphics* g)
{
    const auto aStatusNowNs = ownerNowNs;

    if (mZombieHeight == ZombieHeight::HEIGHT_GETTING_BUNGEE_DROPPED)
        return;

    ZombieDrawPosition aDrawPos;
    GetDrawPos(aDrawPos);

    if (Lawn::gameScene == GameScenes::SCENE_ZOMBIES_WON && !SetupDrawZombieWon(g))
        return;

    if (mIceTrapEndTimeNs > aStatusNowNs)
    {
        DrawIceTrap(g, aDrawPos, false);
    }
    if (Lawn::gameMode != GameMode::GAMEMODE_MINIGAME_INVISIGHOUL || mFromWave == Zombie::ZOMBIE_WAVE_UI)
    {
        if (mBodyReanimID != ReanimationID::REANIMATIONID_NULL)
        {
            DrawReanim(ownerNowNs, g, aDrawPos);
        }
        else
        {
            //DrawZombie(g, aDrawPos);
        }
    }
    if (mIceTrapEndTimeNs > aStatusNowNs)
    {
        DrawIceTrap(g, aDrawPos, true);
    }
    if (mButteredEndTimeNs > aStatusNowNs)
    {
        DrawButter(g);
    }

    if (mAttachmentID != AttachmentID::ATTACHMENTID_NULL)
    {
        Graphics theParticleGraphics(*g);
        theParticleGraphics.TranslateF(-mX, -mY);
        theParticleGraphics.mTransY += aDrawPos.mBodyY;

        if (aDrawPos.mClipHeight > CLIP_HEIGHT_LIMIT)
        {
            float aDrawHeight = 120.0f - aDrawPos.mClipHeight + 21.0f;
            theParticleGraphics.ClipRect((mX) + aDrawPos.mImageOffsetX - 400.0f, (mY) + aDrawPos.mImageOffsetY - 28.0f, 920, aDrawHeight);
        }

        AttachmentDraw(mAttachmentID, &theParticleGraphics, false, ownerNowNs);
    }

    g->ClearClipRect();
}

//0x52E4C0
bool Zombie::CanTargetPlant(Plant* thePlant, ZombieAttackType theAttackType)
{
    if (Lawn::IsWallnutBowlingLevel() && theAttackType != ZombieAttackType::ATTACKTYPE_VAULT)
        return false;

    const bool chew = theAttackType == ATTACKTYPE_CHEW;
    const bool vault = theAttackType == ATTACKTYPE_VAULT;
    const auto priority = chew ? TOPPLANT_EATING_ORDER : TOPPLANT_ONLY_NORMAL_POSITION;
    bool inverted = false;
    bool knownTop = false;
    for (;;)
    {
        const auto type = thePlant->mSeedType;
        const int col = thePlant->mPlantCol;
        const int row = thePlant->mRow;
        if (thePlant->NotOnGround() || type == SEED_TANGLEKELP || (!mInPool && UI::board->IsPoolSquare(col, row)))
            return inverted;

        if (mZombiePhase == PHASE_DIGGER_TUNNELING)
            return type == SEED_POTATOMINE && thePlant->mState == STATE_NOTREADY;

        if (thePlant->IsSpiky())
        {
            // A ladder can still be placed on a spikeweed supported by a flower pot.
            const bool allowed = mZombieType == ZOMBIE_GARGANTUAR || mZombieType == ZOMBIE_REDEYE_GARGANTUAR ||
                mZombieType == ZOMBIE_ZAMBONI || UI::board->IsPoolSquare(col, row) || UI::board->GetFlowerPotAt(col, row);
            return allowed != inverted;
        }

        if (theAttackType == ATTACKTYPE_DRIVE_OVER)
        {
            if (type == SEED_CHERRYBOMB || type == SEED_JALAPENO || type == SEED_BLOVER || type == SEED_SQUASH)
                return false;
            if (type == SEED_DOOMSHROOM || type == SEED_ICESHROOM)
                return thePlant->mIsAsleep;
        }

        if (mZombiePhase == PHASE_LADDER_CARRYING || mZombiePhase == PHASE_LADDER_PLACING)
        {
            const bool supportsLadder = type == SEED_WALLNUT || type == SEED_TALLNUT || type == SEED_PUMPKINSHELL;
            const bool placeLadder = supportsLadder && !UI::board->HasLadderAt(col, row);
            if ((chew && placeLadder) || (theAttackType == ATTACKTYPE_LADDER && !placeLadder))
                return inverted;
        }

        if (knownTop || (!chew && !vault))
            return !inverted;

        Plant* top = UI::board->GetTopPlantAt(col, row, priority);
        if (!top || top == thePlant)
            return !inverted;

        // An eligible cover blocks the plant below it. Only a cannon covering
        // its right cell can take us to a different anchor that needs a new lookup.
        inverted = !inverted;
        knownTop = top->mPlantCol == col;
        thePlant = top;
    }
}

//0x52E780
Plant* Zombie::FindPlantTarget(ZombieAttackType theAttackType)
{
    return UI::board->FindAttackPlant(*this, theAttackType, false);
}

//0x52E840
Zombie* Zombie::FindZombieTarget()
{
    if (mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING)
        return nullptr;

    if (!mMindControlled && !UI::board->HasCharmedTarget(mRow))
        return nullptr;

    return FindBiteTargetInRow();
}

// Keep attack geometry and candidate traversal off the empty-opponent path.
Zombie* Zombie::FindBiteTargetInRow()
{
    const Rect attack = GetHorizontalAttackRect();
    const auto canBite = [&](Zombie& target)
    {
        if (mMindControlled == target.mMindControlled || target.mRow != mRow ||
            target.IsFlying() || target.IsDeadOrDying() ||
            target.mZombiePhase == PHASE_DIGGER_TUNNELING ||
            target.mZombiePhase == PHASE_BUNGEE_DIVING ||
            target.mZombiePhase == PHASE_BUNGEE_DIVING_SCREAMING ||
            target.mZombiePhase == PHASE_BUNGEE_RISING ||
            target.mZombieHeight == HEIGHT_GETTING_BUNGEE_DROPPED)
            return false;

        const int overlap = GetRectOverlap(attack, target.GetHorizontalZombieRect());
        return overlap >= 20 || (overlap >= 0 && target.mIsEating);
    };

    // Compare the first match of each segment, preserving lowest-slot priority.
    Zombie* best = nullptr;
    const auto scan = [&](std::span<const uint16_t> slots)
    {
        for (const auto slot : slots)
        {
            if (best && slot >= UI::board->ZombieSlotOf(best))
                break;
            auto& target = BoardState::zombies[slot];
            if (canBite(target))
            {
                best = &target;
                break;
            }
        }
    };
    scan(UI::board->ZombieSlotsInRow(mRow, !mMindControlled));
    scan(UI::board->BossZombieSlots());
    return best;
}

//0x52E920
void Zombie::SquishAllInSquare(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theX, int theY, ZombieAttackType theAttackType)
{
    // 1073 0x53F2A0 checks the planting column. The front pot can be
    // crushed before the vehicle reaches the cannon anchored to its left.
    for (int aLayer = 0; aLayer < PLANT_CELL_COUNT; aLayer++)
    {
        unsigned before = PLANT_POOL_CAPACITY;
        while (auto* aPlant = UI::board->PreviousCellPlant(theY, theX, aLayer, before))
        {
            if (aPlant->IsDead() || aPlant->mPlantCol != theX)
                continue;
            if (!(theAttackType == ZombieAttackType::ATTACKTYPE_DRIVE_OVER && aPlant->IsSpiky()) &&
                aPlant->mSeedType != SeedType::SEED_SPIKEROCK)
            {
                UI::board->mPlantsEaten++;
                aPlant->Squish(ownerNowNs, visualNowNs, animationNowNs);
            }
        }
    }
}

//0x52E9A0
void Zombie::ZamboniDeath(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, unsigned int theDamageFlags)
{
    if (TestBit(theDamageFlags, DamageFlags::DAMAGE_SPIKE))
    {
        mFlatTires = true;
        mVelocityX = {};
        Lawn::PlayFoley(FoleyType::FOLEY_TIRE_POP);
        UI::board->ExcludeFromScreenCount(*this);
        mZombiePhase = ZombiePhase::PHASE_ZOMBIE_DYING;
        Effects::AddTodParticle((mX) + 29.0f, (mY) + 114.0f, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_ZAMBONI_TIRE, ownerNowNs);
        mVelX = 0.0f;
        mVelocityX.rate = mVelX;
        mVelocityX.startTimeNs = ownerNowNs;
        mVelocityX.bound = true;

        if (Rand(4) == 0 && (mX) < 600.0f)
        {
            PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_zamboni::anim_wheelie2, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 100ms, 10.0f);
            mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 280);
        }
        else
        {
            Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
            const auto aParticle = Effects::AddTodParticle(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ParticleEffect::PARTICLE_ZAMBONI_SMOKE, ownerNowNs, 0, ParticleOwner::Object);
            if (aParticle != PARTICLECLUSTERID_NULL)
            {
                aBodyReanim->AttachParticleToTrack(ReanimTrackId::Zombie_zamboni_1, aParticle, 35.0f, 85.0f);
            }

            mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 280);
            PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_zamboni::anim_wheelie1, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 100ms, 12.0f);
        }
    }
    else
    {
        Effects::AddTodParticle((mX) + 80.0f, (mY) + 60.0f, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_ZAMBONI_EXPLOSION, ownerNowNs);
        DieWithLoot(ownerNowNs, visualNowNs, animationNowNs);
        Lawn::PlayFoley(FoleyType::FOLEY_EXPLOSION);
    }
}

//0x52EC00
void Zombie::CatapultDeath(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, unsigned int theDamageFlags)
{
    if (TestBit(theDamageFlags, DamageFlags::DAMAGE_SPIKE))
    {
        Lawn::PlayFoley(FoleyType::FOLEY_TIRE_POP);
        UI::board->ExcludeFromScreenCount(*this);
        mZombiePhase = ZombiePhase::PHASE_ZOMBIE_DYING;
        Effects::AddTodParticle((mX) + 29.0f, (mY) + 114.0f, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_ZAMBONI_TIRE, ownerNowNs);
        mVelX = 0.0f;

        AddAttachedParticle(ownerNowNs, 47, 77, ParticleEffect::PARTICLE_ZAMBONI_SMOKE);
        // Dying vehicles no longer run UpdatePlaying to expire butter or ice.
        mButteredEndTimeNs = 0;
        mIceTrapEndTimeNs = 0;
        mPhaseCounter.Arm(ownerNowNs, 280);
        PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_catapult::anim_bounce, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 100ms, 12.0f);
    }
    else
    {
        Effects::AddTodParticle((mX) + 80.0f, (mY) + 60.0f, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_CATAPULT_EXPLOSION, ownerNowNs);
        DieWithLoot(ownerNowNs, visualNowNs, animationNowNs);
        Lawn::PlayFoley(FoleyType::FOLEY_EXPLOSION);
    }
}

//0x52EDB0
void Zombie::CheckSquish(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, ZombieAttackType theAttackType)
{
    Plant* aBest = UI::board->FindAttackPlant(*this, theAttackType, true);
    if (aBest != nullptr)
    {
        SquishAllInSquare(ownerNowNs, visualNowNs, animationNowNs, aBest->mPlantCol, aBest->mRow, theAttackType);
    }

    if (Lawn::IsIZombieLevel())
    {
        GridItem* aBrain = UI::board->mChallenge->IZombieGetBrainTarget(this);
        if (aBrain)
        {
            UI::board->mChallenge->IZombieSquishBrain(aBrain);
        }
    }
}

//0x52EEF0
bool Zombie::IsImmobilizied(std::int64_t ownerNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    return mIceTrapEndTimeNs > aStatusNowNs || mButteredEndTimeNs > aStatusNowNs;
}

//0x52EF10
bool Zombie::IsMovingAtChilledSpeed(std::int64_t ownerNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    if (mChilledEndTimeNs > aStatusNowNs)
        return true;

    if (mZombieType == ZombieType::ZOMBIE_DANCER || mZombieType == ZombieType::ZOMBIE_BACKUP_DANCER)
    {
        Zombie* aLeader;
        if (mZombieType == ZombieType::ZOMBIE_DANCER)
        {
            aLeader = this;
        }
        else
        {
            aLeader = UI::board->ZombieTryToGet(mRelatedZombieID);
        }

        if (aLeader)
        {
            if (aLeader->mChilledEndTimeNs > aStatusNowNs)
            {
                return true;
            }

            for (int i = 0; i < NUM_BACKUP_DANCERS; i++)
            {
                Zombie* aDancer = UI::board->ZombieTryToGet(aLeader->mFollowerZombieID[i]);
                if (aDancer && aDancer->mChilledEndTimeNs > aStatusNowNs)
                {
                    return true;
                }
            }
        }
    }

    return false;
}

//0x52EFD0
void Zombie::SetAnimRate(std::int64_t ownerNowNs, float theAnimRate)
{
    mOriginalAnimRate = theAnimRate;
    if (auto* body = Effects::ReanimationTryToGet(mBodyReanimID))
        ApplyAnimRate(*body, ownerNowNs, theAnimRate);
}

//0x52EFF0
void Zombie::ApplyAnimRate(Reanimation& body, std::int64_t ownerNowNs, float theAnimRate)
{
    const float rate = IsMovingAtChilledSpeed(ownerNowNs) ? theAnimRate * 0.5f : theAnimRate;
    if (rate == body.mAnimRate)
        return;
    body.ApplyRate(rate);
    if (rate > 0 && body.mLoopCount == 0 && TracksSpawnDeadline(*this))
        mPhaseCounter.mEndNs = ActionEndNs(body);
}

static bool UsesFixedWalkRate(Zombie& zombie, std::int64_t now)
{
    return zombie.ZombieNotWalking(now) || zombie.IsBobsledTeamWithSled() ||
        zombie.mZombieType == ZOMBIE_CATAPULT || zombie.mZombiePhase == PHASE_DOLPHIN_RIDING ||
        zombie.mZombiePhase == PHASE_SNORKEL_WALKING_IN_POOL;
}

static std::optional<float> WalkRate(const Zombie& zombie, const Reanimation& body, int start, int count)
{
    const auto* definition = body.Definition();
    if (!definition || !definition->mRootMotion.end || count <= 0)
        return std::nullopt;
    const auto* x = definition->mRootMotion.x;
    const double distance = double(x[start + count - 1]) - x[start];
    if (!(distance >= 1e-6f))
        return std::nullopt;
    const float framesPerPixel = static_cast<float>(count / distance);
    return zombie.mVelX * framesPerPixel * 47.0f / zombie.mScaleZombie;
}

//0x52F050
void Zombie::UpdateAnimSpeed(std::int64_t ownerNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    if (!IsOnBoard())
        return;

    Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim == nullptr)
        return;

    if (IsImmobilizied(ownerNowNs) || (mYuckyFace && aStatusNowNs-mYuckyFaceStartTimeNs < 1'700'000'000))
    {
        ApplyAnimRate(*aBodyReanim, ownerNowNs, 0.0f);
        return;
    }

    if (mZombiePhase == ZombiePhase::PHASE_SNORKEL_UP_TO_EAT || mZombiePhase == ZombiePhase::PHASE_SNORKEL_DOWN_FROM_EAT || IsDeadOrDying())
    {
        ApplyAnimRate(*aBodyReanim, ownerNowNs, mOriginalAnimRate);
        return;
    }

    if (mIsEating)
    {
        if (mZombieType == ZombieType::ZOMBIE_POLEVAULTER || mZombieType == ZombieType::ZOMBIE_BALLOON || mZombieType == ZombieType::ZOMBIE_IMP ||
            mZombieType == ZombieType::ZOMBIE_DIGGER || mZombieType == ZombieType::ZOMBIE_JACK_IN_THE_BOX || mZombieType == ZombieType::ZOMBIE_SNORKEL ||
            mZombieType == ZombieType::ZOMBIE_YETI)
        {
            ApplyAnimRate(*aBodyReanim, ownerNowNs, 20.0f);
        }
        else
        {
            ApplyAnimRate(*aBodyReanim, ownerNowNs, 36.0f);
        }
    }
    else
    {
        if (UsesFixedWalkRate(*this, ownerNowNs))
        {
            ApplyAnimRate(*aBodyReanim, ownerNowNs, mOriginalAnimRate);
        }
        else
        {
            if (const auto rate = WalkRate(*this, *aBodyReanim, aBodyReanim->mFrameStart, aBodyReanim->mFrameCount))
                ApplyAnimRate(*aBodyReanim, ownerNowNs, *rate);
        }
    }
}

void Zombie::ConvertToNormalZombie(std::int64_t ownerNowNs)
{
    StopZombieSound();
    mY = (GetPosYBasedOnRow(mRow));

    ResetTypeState(ZombieType::ZOMBIE_NORMAL);
    mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;
    mZombieAttackRect = Rect(50, 0, 20, 115);

    mAnimFrames = 12;
    mSpriteFramePeriodNs = 12 * 10'000'000LL;
    mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 0);

    PickRandomSpeed(ownerNowNs);
}

//0x52F250
void Zombie::StartEating(std::int64_t ownerNowNs)
{
    if (mIsEating)
        return;

    mIsEating = true;

    if (mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING)
        return;

    if (mZombiePhase == ZombiePhase::PHASE_LADDER_CARRYING)
    {
        PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_ladder::anim_laddereat, ReanimLoopType::REANIM_LOOP, 200ms, 0.0f);
    }
    else if (mZombiePhase == ZombiePhase::PHASE_NEWSPAPER_MAD)
    {
        PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_paper::anim_eat_nopaper, ReanimLoopType::REANIM_LOOP, 200ms, 0.0f);
    }
    else
    {
        if (mZombieType != ZombieType::ZOMBIE_SNORKEL)
        {
            PlayZombieReanim(ownerNowNs, ReanimActions::ZombieBody::anim_eat(GetZombieDefinition(mZombieType).mReanimationType), ReanimLoopType::REANIM_LOOP, 200ms, 0.0f);
        }

        if (mShieldType == ShieldType::SHIELDTYPE_DOOR)
        {
            ShowDoorArms(false);
        }
    }
}

//0x52F2E0
void Zombie::StartWalkAnim(std::int64_t ownerNowNs, std::chrono::nanoseconds blendDuration)
{
    Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim == nullptr)
        return;

    RollMovementSpeed();
    const auto type = aBodyReanim->mReanimationType;
    ReanimAction action{};
    if (mZombiePhase == PHASE_LADDER_CARRYING)
        action = ReanimActions::Zombie_ladder::anim_ladderwalk;
    else if (mZombiePhase == PHASE_NEWSPAPER_MAD)
        action = ReanimActions::Zombie_paper::anim_walk_nopaper;
    else if (const auto swim = ReanimActions::ZombieBody::anim_swim(type);
        mInPool && mZombieHeight != HEIGHT_IN_TO_POOL && mZombieHeight != HEIGHT_OUT_OF_POOL && swim.Valid())
        action = swim;
    else if ((mZombieType == ZOMBIE_NORMAL || mZombieType == ZOMBIE_TRAFFIC_CONE || mZombieType == ZOMBIE_PAIL) && UI::board->mDanceMode)
        action = ReanimActions::Zombie::anim_dance;
    else
    {
        // Consume the original roll even for zombies with only one walk.
        const bool alternate = Rand(2) == 0 || mZombieType == ZOMBIE_PEA_HEAD || mZombieType == ZOMBIE_FLAG;
        if (type == REANIM_LADDER)
            action = ReanimActions::Zombie_ladder::anim_walk;
        else
        {
            if (alternate)
                action = ReanimActions::BasicZombie::anim_walk2(type);
            if (!action.Valid())
                action = ReanimActions::ZombieBody::anim_walk(type);
        }
    }

    // A forward restart discards the old phase. Bind the new period directly
    // when its root motion determines the final rate. Blends sample the old pose.
    if (blendDuration == 0ns && action.Valid() && aBodyReanim->mAnimRate > 0 && IsOnBoard() &&
        !mYuckyFace && !IsDeadOrDying() && mZombiePhase != PHASE_SNORKEL_UP_TO_EAT &&
        mZombiePhase != PHASE_SNORKEL_DOWN_FROM_EAT && !UsesFixedWalkRate(*this, ownerNowNs))
    {
        float rate = WalkRate(*this, *aBodyReanim, action.start, action.count).value_or(0.0f);
        if (rate > 0)
        {
            if (IsMovingAtChilledSpeed(ownerNowNs))
                rate *= 0.5f;
            aBodyReanim->PlayReanim(action, REANIM_LOOP, 0ms, rate);
            return;
        }
    }

    UpdateAnimSpeed(ownerNowNs);
    if (action.Valid())
        PlayZombieReanim(ownerNowNs, action, REANIM_LOOP, blendDuration, 0.0f);
}

//0x52F440
void Zombie::StopEating(std::int64_t ownerNowNs)
{
    if (!mIsEating)
        return;

    mIsEating = false;
    if (mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING)
        return;

    if (mZombieType != ZombieType::ZOMBIE_SNORKEL)
        StartWalkAnim(ownerNowNs, 200ms);
    else
        UpdateAnimSpeed(ownerNowNs);

    if (mShieldType == ShieldType::SHIELDTYPE_DOOR)
    {
        // The original returns the arm to its physical position after a bite.
        mDoorRegripped = true;
        ShowDoorArms(true);
    }
}

//0x52F4C0
void Zombie::CheckIfPreyCaught(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    if (mZombieType == ZombieType::ZOMBIE_BUNGEE ||
        mZombieType == ZombieType::ZOMBIE_GARGANTUAR ||
        mZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR ||
        mZombieType == ZombieType::ZOMBIE_ZAMBONI ||
        mZombieType == ZombieType::ZOMBIE_CATAPULT ||
        ((ZombieFlagsOf(mZombieType) & ZombieFlags::Boss) != 0) ||
        IsBouncingPogo() ||
        IsBobsledTeamWithSled() ||
        mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_IN_VAULT ||
        mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT ||
        mZombiePhase == ZombiePhase::PHASE_NEWSPAPER_MADDENING ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_RISING ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING_PAUSE_WITHOUT_AXE ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_RISE_WITHOUT_AXE ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_STUNNED ||
        mZombiePhase == ZombiePhase::PHASE_RISING_FROM_GRAVE ||
        mZombiePhase == ZombiePhase::PHASE_IMP_GETTING_THROWN ||
        mZombiePhase == ZombiePhase::PHASE_IMP_LANDING ||
        mZombiePhase == ZombiePhase::PHASE_DANCER_RISING ||
        mZombiePhase == ZombiePhase::PHASE_DANCER_SNAPPING_FINGERS ||
        mZombiePhase == ZombiePhase::PHASE_DANCER_SNAPPING_FINGERS_WITH_LIGHT ||
        mZombiePhase == ZombiePhase::PHASE_DANCER_SNAPPING_FINGERS_HOLD ||
        mZombiePhase == ZombiePhase::PHASE_DOLPHIN_WALKING ||
        mZombiePhase == ZombiePhase::PHASE_DOLPHIN_WALKING_WITHOUT_DOLPHIN ||
        mZombiePhase == ZombiePhase::PHASE_DOLPHIN_INTO_POOL ||
        mZombiePhase == ZombiePhase::PHASE_DOLPHIN_RIDING ||
        mZombiePhase == ZombiePhase::PHASE_DOLPHIN_IN_JUMP ||
        mZombiePhase == ZombiePhase::PHASE_SNORKEL_INTO_POOL ||
        mZombiePhase == ZombiePhase::PHASE_SNORKEL_WALKING ||
        mZombiePhase == ZombiePhase::PHASE_LADDER_PLACING ||
        mZombieHeight == ZombieHeight::HEIGHT_GETTING_BUNGEE_DROPPED ||
        mZombieHeight == ZombieHeight::HEIGHT_UP_LADDER ||
        mZombieHeight == ZombieHeight::HEIGHT_IN_TO_POOL ||
        mZombieHeight == ZombieHeight::HEIGHT_OUT_OF_POOL ||
        IsTangleKelpTarget() ||
        mZombieHeight == ZombieHeight::HEIGHT_FALLING ||
        !mHasHead ||
        IsFlying())
        return;

    int aTicksBetweenEats = TICKS_BETWEEN_EATS;
    if (mChilledEndTimeNs > aStatusNowNs)
    {
        aTicksBetweenEats *= 2;
    }
    if (!ZombieAgeCrossedPeriod(aStatusNowNs-mBirthTimeNs, Sexy::gUpdateIntervalNs, static_cast<std::int64_t>(aTicksBetweenEats)*10'000'000))
    {
        return;
    }

    Zombie* aZombie = FindZombieTarget();
    // A charmed zombie only chews a plant while fighting another zombie.
    if (!mMindControlled || aZombie)
    {
        if (auto* plant = FindPlantTarget(ZombieAttackType::ATTACKTYPE_CHEW))
        {
            EatPlant(ownerNowNs, visualNowNs, animationNowNs, plant);
            return;
        }
    }
    if (aZombie)
    {
        EatZombie(ownerNowNs, visualNowNs, animationNowNs, aZombie);
        return;
    }

    if (Lawn::IsIZombieLevel() && UI::board->mChallenge->IZombieEatBrain(this))
    {
        return;
    }

    if (mIsEating)
    {
        StopEating(ownerNowNs);
    }
}

//0x52F6D0
void Zombie::PoolSplash(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, bool theInToPoolSound)
{
    float aOffsetX = 23.0f;
    float aOffsetY = 78.0f;
    if (mZombiePhase == ZombiePhase::PHASE_SNORKEL_WALKING_IN_POOL)
    {
        aOffsetX -= 37.0f;
        aOffsetY -= -8.0f;
    }

    Reanimation* aSplashReanim = Effects::NewReanimationPtr((mX) + aOffsetX, (mY) + aOffsetY, DrawPlacement().Shifted(1), ReanimationType::REANIM_SPLASH, visualNowNs);
    aSplashReanim->mReanimationHolder->InsertIndependent(Effects::ReanimationGetID(aSplashReanim));
    aSplashReanim->mOverlayMatrix.m00 = 0.8f;
    aSplashReanim->mOverlayMatrix.m11 = 0.8f;
    Effects::AddTodParticle((mX) + aOffsetX + 37.0f, (mY) + aOffsetY + 42.0f, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_PLANTING_POOL, ownerNowNs);

    if (theInToPoolSound)
    {
        Lawn::PlayFoley(FoleyType::FOLEY_ZOMBIESPLASH);
    }
    else
    {
        Lawn::PlayFoley(FoleyType::FOLEY_PLANT_WATER);
    }
}

//0x52F870
void Zombie::CheckForPool(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    if (!Zombie::ZombieTypeCanGoInPool(mZombieType) || IsFlying())
    {
        return;
    }
    if (mZombieType == ZombieType::ZOMBIE_DOLPHIN_RIDER || mZombieType == ZombieType::ZOMBIE_SNORKEL)
    {
        return;
    }
    if (mZombieHeight == ZombieHeight::HEIGHT_IN_TO_POOL || mZombieHeight == ZombieHeight::HEIGHT_OUT_OF_POOL)
    {
        return;
    }

    const bool aIsPoolSquare =
        mX < 680 &&
        UI::board->IsPoolSquare(UI::board->PixelToGridX(mX + 75, mY), mRow) &&
        UI::board->IsPoolSquare(UI::board->PixelToGridX(mX + 45, mY), mRow);

    if (!mInPool && aIsPoolSquare)
    {
        if (UI::board->mIceTrapCounter.Pending(UI::board->mFieldTimeNs))
        {
            SetImmobilization(ownerNowNs, aStatusNowNs + UI::board->mIceTrapCounter.Remaining(UI::board->mFieldTimeNs), mButteredEndTimeNs);
            ApplyChill(ownerNowNs, true);
        }
        else
        {
            mZombieHeight = ZombieHeight::HEIGHT_IN_TO_POOL;
            mInPool = true;
            PoolSplash(ownerNowNs, visualNowNs, animationNowNs, true);
        }
    }
    else if (mInPool && !aIsPoolSquare)
    {
        mZombieHeight = ZombieHeight::HEIGHT_OUT_OF_POOL;
        StartWalkAnim(ownerNowNs, 0ms);
        PoolSplash(ownerNowNs, visualNowNs, animationNowNs, false);
    }
}

//0x52F9C0
// GOTY @Patoke: 0x540350
bool Zombie::IsOnHighGround()
{
    return IsOnBoard() && UI::board->mGridSquareType[UI::board->PixelToGridXKeepOnBoard((mX) + 75, (mY))][mRow] == GridSquareType::GRIDSQUARE_HIGH_GROUND;
}

//0x52FA20
void Zombie::CheckForHighGround()
{
    if (mZombieHeight != ZombieHeight::HEIGHT_ZOMBIE_NORMAL || mZombieType == ZombieType::ZOMBIE_BUNGEE)
        return;

    bool aIsHighGround = IsOnHighGround();
    if (!mOnHighGround && aIsHighGround)
    {
        mZombieHeight = ZombieHeight::HEIGHT_UP_TO_HIGH_GROUND;
        mOnHighGround = true;
    }
    else if (mOnHighGround && !aIsHighGround)
    {
        mZombieHeight = ZombieHeight::HEIGHT_DOWN_OFF_HIGH_GROUND;
    }
}

//0x52FA60
void Zombie::StartMindControlled()
{
    Lawn::PlaySample(SOUND_MINDCONTROLLED);
    UI::board->RegisterCharmedZombie(this);
    if (mZombieType == ZombieType::ZOMBIE_ZAMBONI)
        mVelocityX = {};
    mLastPortalX = -1;

    if (mZombieType == ZombieType::ZOMBIE_DANCER)
    {
        for (int i = 0; i < NUM_BACKUP_DANCERS; i++)
        {
            mFollowerZombieID[i] = ZombieID::ZOMBIEID_NULL;
        }
    }
    else if (mZombieType == ZombieType::ZOMBIE_BACKUP_DANCER)
    {
        Zombie* aLeader = UI::board->ZombieTryToGet(mRelatedZombieID);
        if (aLeader)
        {
            ZombieID aId = UI::board->ZombieGetID(this);
            for (int i = 0; i < NUM_BACKUP_DANCERS; i++)
            {
                if (aLeader->mFollowerZombieID[i] == aId)
                {
                    aLeader->mFollowerZombieID[i] = ZombieID::ZOMBIEID_NULL;
                    break;
                }
            }
        }

        mRelatedZombieID = ZombieID::ZOMBIEID_NULL;
    }
    else
    {
        Zombie* aZombie = UI::board->ZombieTryToGet(mRelatedZombieID);
        if (aZombie)
        {
            aZombie->mRelatedZombieID = ZombieID::ZOMBIEID_NULL;
            mRelatedZombieID = ZombieID::ZOMBIEID_NULL;
        }
    }
}

//0x52FB40
void Zombie::EatPlant(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, Plant* thePlant)
{
    const auto aStatusNowNs = ownerNowNs;

    if (mZombiePhase == ZombiePhase::PHASE_DANCER_DANCING_IN)
    {
        mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 1);
        return;
    }

    if (mYuckyFace)
        return;

    if (UI::board->HasLadderAt(thePlant->mPlantCol, thePlant->mRow) && mZombieType != ZombieType::ZOMBIE_DIGGER)  // 矿工僵尸无视梯子
    {
        StopEating(ownerNowNs);

        if (mZombieHeight == ZombieHeight::HEIGHT_ZOMBIE_NORMAL && mUseLadderCol != thePlant->mPlantCol)
        {
            mZombieHeight = ZombieHeight::HEIGHT_UP_LADDER;
            mUseLadderCol = thePlant->mPlantCol;
        }

        return;
    }

    StartEating(ownerNowNs);
    if (!thePlant->BeginBite(ownerNowNs, visualNowNs, animationNowNs))
        return;

    if (mChilledEndTimeNs > aStatusNowNs &&
        !ZombieAgeCrossedPeriod(aStatusNowNs - mBirthTimeNs, Sexy::gUpdateIntervalNs, 20'000'000))
        return;

    const bool allowNutBonus = aStatusNowNs - mShotFlashEndTimeNs > 5'000'000'000LL;
    thePlant->ReceiveBite(ownerNowNs, visualNowNs, animationNowNs, DAMAGE_PER_EAT, allowNutBonus);
}

//0x52FE10
void Zombie::EatZombie(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, Zombie* theZombie)
{
    theZombie->TakeDamage(ownerNowNs, visualNowNs, animationNowNs, DAMAGE_PER_EAT, 9U);
    StartEating(ownerNowNs);
    if (theZombie->mBodyHealth <= 0)
    {
        Lawn::PlaySample(SOUND_GULP);
    }
}

//0x52FE50
bool Zombie::TrySpawnLevelAward(std::int64_t birthNs)
{
    if (!IsOnBoard() || UI::board->HasLevelAwardDropped() || UI::board->mLevelComplete || mDroppedLoot)
    {
        return false;
    }

    if (Lawn::IsFinalBossLevel())
    {
        if (mZombieType != ZombieType::ZOMBIE_BOSS)
        {
            return false;
        }
    }
    else if (Lawn::IsScaryPotterLevel())
    {
        if (!UI::board->mChallenge->ScaryPotterIsCompleted())
        {
            return false;
        }
    }
    else if (Lawn::IsContinuousChallenge() || UI::board->mCurrentWave < UI::board->mNumWaves || UI::board->AreEnemyZombiesOnScreen())
    {
        return false;
    }

    if (Lawn::IsWhackAZombieLevel() && UI::board->mNextZombieWaveTimeNs > static_cast<long long>(UI::board->mLevelTimeNs))
    {
        return false;
    }

    UI::board->mLevelAwardSpawned = true;
    Lawn::boardResult = BoardResult::BOARDRESULT_WON;

    Rect aZombieRect = GetZombieRect();
    int aCenterX = aZombieRect.mX + aZombieRect.mWidth / 2;
    int aCenterY = aZombieRect.mY + aZombieRect.mHeight / 2;

    if (!UI::board->IsSurvivalStageWithRepick())
    {
        UI::board->RemoveAllZombies();
    }

    PickupType aPickupType;
    if (Lawn::IsScaryPotterLevel() && !UI::board->IsFinalScaryPotterStage())
    {
        aPickupType = PickupType::PICKUP_NONE;
        UI::board->mChallenge->PuzzlePhaseComplete(UI::board->PixelToGridXKeepOnBoard((mX) + 75, (mY)), mRow, birthNs);
    }
    else if (Lawn::IsAdventureMode() && UI::board->mLevel <= 50)
    {
        // B 形态 -> 常量表 kAdventureLevelAwards（原 8 支链合并）：行序 = 关卡
        // 号 0..50 直下标（0 槽占位，冒险模式关卡从 1 起）。表值 = 未通关冒险
        // 时的奖励；已通关（HasFinishedAdventure）覆盖规则表外保留：NOTE 关卡
        //（9/19/29/39/49）不受覆盖，其余一律 MONEY_BAG（原 50 关三元式与链上
        // HasFinishedAdventure 支的合并语义，两支同为 MONEY_BAG）。
        static constexpr PickupType kAdventureLevelAwards[51] = {
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [0] 占位（冒险模式不可达，值同 default）
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [1]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [2]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [3]
            PickupType::PICKUP_SHOVEL,             // [4] 铲子
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [5]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [6]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [7]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [8]
            PickupType::PICKUP_NOTE,               // [9] 音乐盒纸条
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [10]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [11]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [12]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [13]
            PickupType::PICKUP_ALMANAC,            // [14] 图鉴
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [15]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [16]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [17]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [18]
            PickupType::PICKUP_NOTE,               // [19] 音乐盒纸条
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [20]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [21]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [22]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [23]
            PickupType::PICKUP_CARKEYS,            // [24] 车钥匙
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [25]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [26]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [27]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [28]
            PickupType::PICKUP_NOTE,               // [29] 音乐盒纸条
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [30]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [31]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [32]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [33]
            PickupType::PICKUP_TACO,               // [34] 塔可
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [35]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [36]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [37]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [38]
            PickupType::PICKUP_NOTE,               // [39] 音乐盒纸条
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [40]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [41]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [42]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [43]
            PickupType::PICKUP_WATERING_CAN,       // [44] 浇水壶
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [45]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [46]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [47]
            PickupType::PICKUP_FINAL_SEED_PACKET,  // [48]
            PickupType::PICKUP_NOTE,               // [49] 音乐盒纸条
            PickupType::PICKUP_AWARD_SILVER_SUNFLOWER,  // [50] 银色向日葵（通关后为 MONEY_BAG）
        };
        static_assert(sizeof(kAdventureLevelAwards) / sizeof(kAdventureLevelAwards[0]) == 51,
            "kAdventureLevelAwards 槽位须覆盖关卡 0..50");
        static_assert(kAdventureLevelAwards[4] == PickupType::PICKUP_SHOVEL &&
            kAdventureLevelAwards[9] == PickupType::PICKUP_NOTE &&
            kAdventureLevelAwards[14] == PickupType::PICKUP_ALMANAC &&
            kAdventureLevelAwards[19] == PickupType::PICKUP_NOTE &&
            kAdventureLevelAwards[24] == PickupType::PICKUP_CARKEYS &&
            kAdventureLevelAwards[29] == PickupType::PICKUP_NOTE &&
            kAdventureLevelAwards[34] == PickupType::PICKUP_TACO &&
            kAdventureLevelAwards[39] == PickupType::PICKUP_NOTE &&
            kAdventureLevelAwards[44] == PickupType::PICKUP_WATERING_CAN &&
            kAdventureLevelAwards[49] == PickupType::PICKUP_NOTE &&
            kAdventureLevelAwards[50] == PickupType::PICKUP_AWARD_SILVER_SUNFLOWER &&
            kAdventureLevelAwards[1] == PickupType::PICKUP_FINAL_SEED_PACKET &&
            kAdventureLevelAwards[25] == PickupType::PICKUP_FINAL_SEED_PACKET &&
            kAdventureLevelAwards[48] == PickupType::PICKUP_FINAL_SEED_PACKET,
            "kAdventureLevelAwards 关键槽位锚点错位");

        const unsigned aLevelIndex = static_cast<unsigned>(UI::board->mLevel);
        const PickupType aLevelAward = aLevelIndex < 51 ?
            kAdventureLevelAwards[aLevelIndex] : PickupType::PICKUP_FINAL_SEED_PACKET;
        if (aLevelAward == PickupType::PICKUP_NOTE)
        {
            aPickupType = aLevelAward;
        }
        else
        {
            aPickupType = Lawn::HasFinishedAdventure() ? PickupType::PICKUP_AWARD_MONEY_BAG : aLevelAward;
        }
    }
    else if (UI::board->IsSurvivalStageWithRepick())
    {
        aPickupType = PickupType::PICKUP_NONE;
        UI::board->FadeOutLevel();
    }
    else if (UI::board->IsLastStandStageWithRepick())
    {
        aPickupType = PickupType::PICKUP_NONE;

        UI::board->FadeOutLevel();
        Lawn::PlayFoley(FoleyType::FOLEY_SPAWN_SUN);
        for (int i = 0; i < 10; i++)
        {
            UI::board->AddPickup(aCenterX + i * 5, aCenterY, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_TOSS, birthNs);
        }
    }
    else if (!Lawn::IsAdventureMode())
    {
        if (Lawn::HasBeatenChallenge(Lawn::gameMode))
        {
            aPickupType = PickupType::PICKUP_AWARD_MONEY_BAG;
        }
        else if (Lawn::TrophiesNeedForGoldSunflower() == 1)
        {
            aPickupType = PickupType::PICKUP_AWARD_GOLD_SUNFLOWER;
        }
        else
        {
            aPickupType = PickupType::PICKUP_TROPHY;
        }
    }
    else
    {
        aPickupType = PickupType::PICKUP_AWARD_MONEY_BAG;
    }

    PickupMotion aPickupMotion = PickupMotion::PICKUP_MOTION_TOSS;
    if (((ZombieFlagsOf(mZombieType) & ZombieFlags::Boss) != 0))
    {
        aPickupMotion = PickupMotion::PICKUP_MOTION_FROM_BOSS;
    }

    if (aPickupType != PickupType::PICKUP_NONE)
    {
        Lawn::PlayFoley(FoleyType::FOLEY_SPAWN_SUN);
        UI::board->AddPickup(aCenterX, aCenterY, aPickupType, aPickupMotion, birthNs);
    }

    mDroppedLoot = true;
    return true;
}

//0x530170
void Zombie::DropLoot(std::int64_t birthNs)
{
    if (!IsOnBoard())
        return;

    AlmanacPlayerDefeatedZombie(mZombieType);
    if (mZombieType == ZombieType::ZOMBIE_YETI)
    {
        UI::board->mKilledYeti = true;
    }

    TrySpawnLevelAward(birthNs);
    if (mDroppedLoot || UI::board->HasLevelAwardDropped() || !UI::board->CanDropLoot())
        return;

    mDroppedLoot = true;
    int aZombieValue = GetZombieDefinition(mZombieType).mZombieValue;
    if (Lawn::IsLittleTroubleLevel() && Rand(4) != 0)
    {
        return;
    }
    if (Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_ZOMBIQUARIUM || Lawn::IsIZombieLevel())
    {
        return;
    }

    Rect aZombieRect = GetZombieRect();
    int aCenterX = aZombieRect.mX + aZombieRect.mWidth / 2;
    int aCenterY = aZombieRect.mY + aZombieRect.mHeight / 4;
    if (mZombieType == ZombieType::ZOMBIE_YETI)
    {
        Lawn::PlayFoley(FoleyType::FOLEY_SPAWN_SUN);
        UI::board->AddPickup(aCenterX - 20, aCenterY, PickupType::PICKUP_DIAMOND, PickupMotion::PICKUP_MOTION_TOSS, birthNs);
        UI::board->AddPickup(aCenterX - 30, aCenterY, PickupType::PICKUP_DIAMOND, PickupMotion::PICKUP_MOTION_TOSS, birthNs);
        UI::board->AddPickup(aCenterX - 40, aCenterY, PickupType::PICKUP_DIAMOND, PickupMotion::PICKUP_MOTION_TOSS, birthNs);
        UI::board->AddPickup(aCenterX - 50, aCenterY, PickupType::PICKUP_DIAMOND, PickupMotion::PICKUP_MOTION_TOSS, birthNs);
    }
    else
    {
        UI::board->DropLootPiece(aCenterX, aCenterY, aZombieValue, birthNs);
    }
}

//0x5302F0
void Zombie::DieWithLoot(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    FinishDeath(ownerNowNs, visualNowNs, animationNowNs, true);
}

//0x530310
void Zombie::BobsledDie(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (!IsBobsledTeamWithSled() || !IsOnBoard())
        return;

    Zombie* aLeaderZombie;
    if (mRelatedZombieID == ZombieID::ZOMBIEID_NULL)
    {
        aLeaderZombie = this;
    }
    else
    {
        aLeaderZombie = UI::board->ZombieGet(mRelatedZombieID);
    }

    if (!aLeaderZombie->IsDead())
    {
        aLeaderZombie->DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);
    }
    for (int i = 0; i < NUM_BOBSLED_FOLLOWERS; i++)
    {
        Zombie* aZombie = UI::board->ZombieGet(aLeaderZombie->mFollowerZombieID[i]);
        if (!aZombie->IsDead())
        {
            aZombie->DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);
        }
    }
}

//0x5303A0
void Zombie::BobsledBurn(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (!IsBobsledTeamWithSled())
        return;

    Zombie* aLeaderZombie;
    if (mRelatedZombieID == ZombieID::ZOMBIEID_NULL)
    {
        aLeaderZombie = this;
    }
    else
    {
        aLeaderZombie = UI::board->ZombieGet(mRelatedZombieID);
    }

    aLeaderZombie->ApplyBurn(ownerNowNs, visualNowNs, animationNowNs);
    for (int i = 0; i < NUM_BOBSLED_FOLLOWERS; i++)
    {
        UI::board->ZombieGet(aLeaderZombie->mFollowerZombieID[i])->DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);
    }
}

//0x530410
void Zombie::BungeeDropPlant(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (mZombiePhase == ZombiePhase::PHASE_BUNGEE_GRABBING)
    {
        Plant* aPlant = BoardState::plants.DataArrayTryToGet(mBungee.mTargetPlantID);
        if (aPlant)
        {
            if (aPlant->mOnBungeeState == PlantOnBungeeState::GETTING_GRABBED_BY_BUNGEE)
            {
                aPlant->mOnBungeeState = PlantOnBungeeState::NOT_ON_BUNGEE;
            }
            else if (aPlant->mOnBungeeState == PlantOnBungeeState::RISING_WITH_BUNGEE)
            {
                aPlant->Die(ownerNowNs, visualNowNs, animationNowNs);
            }

            mBungee.mTargetPlantID = PlantID::PLANTID_NULL;
        }
    }
}

//0x530480
void Zombie::BungeeDie(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (!UI::board)
        return;
    BungeeDropPlant(ownerNowNs, visualNowNs, animationNowNs);
    if (auto* plant = BoardState::plants.DataArrayTryToGet(static_cast<unsigned>(mBungee.mTargetPlantID)))
    {
        ++UI::board->mPlantsEaten;
        plant->Die(ownerNowNs, visualNowNs, animationNowNs);
    }

    Zombie* aZombie = UI::board->ZombieTryToGet(mRelatedZombieID);
    if (aZombie && !aZombie->IsDead())
    {
        aZombie->DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);
    }
}

//0x530510
void Zombie::DieNoLoot(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    FinishDeath(ownerNowNs, visualNowNs, animationNowNs, false);
}

void Zombie::FinishDeath(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, bool dropLoot)
{
    StopZombieSound();
    AttachmentDie(mAttachmentID);
    Effects::ReleaseOwnedReanimation(mMoweredReanimID);
    RemoveLaunchedSquash();

    if (UI::board)
        UI::board->ExcludeFromScreenCount(*this);
    if (UI::board)
        UI::board->RetireZombie(*this);
    TrySpawnLevelAward(ownerNowNs);
    if (mZombieType == ZombieType::ZOMBIE_BOBSLED)
    {
        BobsledDie(ownerNowNs, visualNowNs, animationNowNs);
    }
    if (mZombieType == ZombieType::ZOMBIE_BUNGEE)
    {
        BungeeDie(ownerNowNs, visualNowNs, animationNowNs);
    }
    if (((ZombieFlagsOf(mZombieType) & ZombieFlags::Boss) != 0))
    {
        BossDie(ownerNowNs, visualNowNs, animationNowNs);
    }
    // Both the level award and ordinary loot use the waterline of the current pose.
    if (dropLoot)
        DropLoot(ownerNowNs);
    Effects::ReleaseOwnedReanimation(mBodyReanimID);
    if (mZombieType == ZOMBIE_BOSS)
        mBoss->driver = REANIMATIONID_NULL;
}

//0x530640
void Zombie::PlayZombieAppearSound()
{
    if (mZombieType == ZombieType::ZOMBIE_DOLPHIN_RIDER)
    {
        Lawn::PlayFoley(FoleyType::FOLEY_DOLPHIN_APPEARS);
    }
    else if (mZombieType == ZombieType::ZOMBIE_BALLOON)
    {
        Lawn::PlayFoley(FoleyType::FOLEY_BALLOONINFLATE);
    }
    else if (mZombieType == ZombieType::ZOMBIE_ZAMBONI)
    {
        Lawn::PlayFoley(FoleyType::FOLEY_ZAMBONI);
    }
}

//0x530770
void Zombie::StartZombieSound()
{
    if (mPlayingSong)
        return;

    if (mZombiePhase == ZombiePhase::PHASE_JACK_IN_THE_BOX_RUNNING && mHasHead)
    {
        Lawn::PlayFoley(FoleyType::FOLEY_JACKINTHEBOX);
        mPlayingSong = true;
    }
    else if (mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING)
    {
        Lawn::PlayFoley(FoleyType::FOLEY_DIGGER);
        mPlayingSong = true;
    }
}

//0x530850
void Zombie::StopZombieSound()
{
    if ((mZombieType == ZombieType::ZOMBIE_DANCER || mZombieType == ZombieType::ZOMBIE_BACKUP_DANCER) &&
        Lawn::soundSystem && Lawn::soundSystem->HasFoleyInstances(FoleyType::FOLEY_DANCER))
    {
        bool aStopSound = true;

        if (UI::board)
        {
            Zombie* aZombie = nullptr;
            for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
            {
                if (!BoardState::zombies.IsAllocated(poolSlot))
                    continue;
                aZombie = &BoardState::zombies[poolSlot];
                if (UI::board->IsZombieDeadAt(poolSlot)) continue;
                if (aZombie->mHasHead && !aZombie->IsDeadOrDying() && aZombie->IsOnBoard() &&
                    (aZombie->mZombieType == ZombieType::ZOMBIE_DANCER || aZombie->mZombieType == ZombieType::ZOMBIE_BACKUP_DANCER))
                {
                    aStopSound = false;
                    break;
                }
            }
        }

        if (aStopSound)
        {
            Lawn::soundSystem->StopFoley(FoleyType::FOLEY_DANCER);
        }
    }

    if (mPlayingSong)
    {
        mPlayingSong = false;

        if (mZombieType == ZombieType::ZOMBIE_JACK_IN_THE_BOX)
        {
            Lawn::soundSystem->StopFoley(FoleyType::FOLEY_JACKINTHEBOX);
        }
        else if (mZombieType == ZombieType::ZOMBIE_DIGGER)
        {
            Lawn::soundSystem->StopFoley(FoleyType::FOLEY_DIGGER);
        }
    }
}

//0x530950
void Zombie::ApplyChill(std::int64_t ownerNowNs, bool theIsIceTrap)
{
    const auto aStatusNowNs = ownerNowNs;

    if (!CanBeChilled())
        return;

    if (mChilledEndTimeNs <= aStatusNowNs)
    {
        Lawn::PlayFoley(FoleyType::FOLEY_FROZEN);
    }

    int aChillTime = 1000;
    if (theIsIceTrap)
    {
        aChillTime = 2000;
    }
    mChilledEndTimeNs = std::max(aStatusNowNs + static_cast<std::int64_t>(aChillTime) * 10'000'000, mChilledEndTimeNs);

    UpdateAnimSpeed(ownerNowNs);
}

//0x530A00
void Zombie::DropShield(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, unsigned int theDamageFlags)
{
    const auto aStatusNowNs = ownerNowNs;

    if (mShieldType == ShieldType::SHIELDTYPE_NONE)
        return;

    //ZombieDrawPosition aDrawPos;
    //GetDrawPos(aDrawPos);
    if (mShieldType == ShieldType::SHIELDTYPE_DOOR)
    {
        DetachShield(ownerNowNs);
        if (!TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_DOESNT_LEAVE_BODY))
        {
            float aPosX, aPosY;
            GetTrackPosition(ReanimTrackId::anim_screendoor, aPosX, aPosY);
            auto* aParticle = Effects::ParticleTryToGet(Effects::AddTodParticle(aPosX, aPosY, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_ZOMBIE_DOOR, ownerNowNs));
            OverrideParticleScale(aParticle);
        }
    }
    else if (mShieldType == ShieldType::SHIELDTYPE_NEWSPAPER)
    {
        StopEating(ownerNowNs);
        if (mYuckyFace)
        {
            ShowYuckyFace(false);
            mYuckyFace = false;
            mYuckyFaceStartTimeNs = aStatusNowNs;
        }

        mZombiePhase = ZombiePhase::PHASE_NEWSPAPER_MADDENING;
        PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_paper::anim_gasp, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 100ms, 8.0f);
        DetachShield(ownerNowNs);

        if (!TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_DOESNT_LEAVE_BODY))
        {
            float aPosX, aPosY;
            GetTrackPosition(ReanimTrackId::Zombie_paper_paper, aPosX, aPosY);
            auto* aParticle = Effects::ParticleTryToGet(Effects::AddTodParticle(aPosX, aPosY, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_ZOMBIE_NEWSPAPER, ownerNowNs));
            OverrideParticleScale(aParticle);
        }

        if (!TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_DOESNT_LEAVE_BODY) && !TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_BYPASSES_SHIELD))
        {
            Lawn::PlayFoley(FoleyType::FOLEY_NEWSPAPER_RIP);
            AddAttachedReanim(ownerNowNs, visualNowNs, animationNowNs, -11, 0, ReanimationType::REANIM_ZOMBIE_SURPRISE);
        }
    }
    else if (mShieldType == ShieldType::SHIELDTYPE_LADDER)
    {
        DetachShield(ownerNowNs);
        if (!TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_DOESNT_LEAVE_BODY))
        {
            float aPosX = (mX) + 31.0f;
            float aPosY = (mY) + 80.0f;
            auto* aParticle = Effects::ParticleTryToGet(Effects::AddTodParticle(aPosX, aPosY, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_ZOMBIE_LADDER, ownerNowNs));
            OverrideParticleScale(aParticle);
        }
    }

    mShieldType = ShieldType::SHIELDTYPE_NONE;
}

//0x530BC0
int Zombie::TakeShieldDamage(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theDamage, unsigned int theDamageFlags)
{
    const auto aStatusNowNs = ownerNowNs;

    if (!TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_DOESNT_CAUSE_FLASH))
    {
        mShieldFlashEndTimeNs = aStatusNowNs + static_cast<std::int64_t>(25) * 10'000'000;
        if (mShotFlashEndTimeNs < aStatusNowNs)
        {
            mShotFlashEndTimeNs = aStatusNowNs;
        }
    }

    if (!TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_DOESNT_CAUSE_FLASH) && !TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_HITS_SHIELD_AND_BODY))
    {
        mShieldRecoilEndTimeNs = aStatusNowNs + static_cast<std::int64_t>(12) * 10'000'000;
        if (mShieldType == ShieldType::SHIELDTYPE_DOOR || mShieldType == ShieldType::SHIELDTYPE_LADDER)
        {
            Lawn::PlayFoley(FoleyType::FOLEY_SHIELD_HIT);
        }
    }

    if (theDamage >= mShieldHealth)
    {
        const int aDamageRemaining = theDamage - mShieldHealth;
        mShieldHealth = 0;
        DropShield(ownerNowNs, visualNowNs, animationNowNs, theDamageFlags);
        return aDamageRemaining;
    }

    const int aDamageIndexBeforeDamage = GetShieldDamageIndex();
    mShieldHealth -= theDamage;
    const int aDamageIndexAfterDamage = GetShieldDamageIndex();
    if (aDamageIndexAfterDamage != aDamageIndexBeforeDamage)
    {
        Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
        // B 形态 -> 常量二维表 kShieldDamageImages（原 6 支链合并）：行序 =
        // ShieldType 枚举序 0..3（count_last=SHIELDTYPE_LADDER 锚定，无 NUM
        // 哨兵），列序 = 损伤档 1..2；mTrack=None = 无 case 槽（default 无
        // 操作）。六支原均带 TOD_ASSERT(aBodyReanim)，统一保留一处。
        static constexpr struct
        {
            ReanimTrackId mTrack;
            std::uint32_t mOption;
        } kShieldDamageImages[(int)ShieldType::SHIELDTYPE_LADDER + 1][2] = {
            /* [0] SHIELDTYPE_NONE      */ { { ReanimTrackId::None, 0 }, { ReanimTrackId::None, 0 } },
            /* [1] SHIELDTYPE_DOOR  dmg1 */ { { ReanimTrackId::anim_screendoor, ReanimOptions::Zombie::anim_screendoor::ZOMBIE_SCREENDOOR2 },
                                              /*                     dmg2 */   { ReanimTrackId::anim_screendoor, ReanimOptions::Zombie::anim_screendoor::ZOMBIE_SCREENDOOR3 } },
            /* [2] SHIELDTYPE_NEWSPAPER  */ { { ReanimTrackId::Zombie_paper_paper, ReanimOptions::Zombie_paper::Zombie_paper_paper::ZOMBIE_PAPER_PAPER2 },
                                              /*                     dmg2 */   { ReanimTrackId::Zombie_paper_paper, ReanimOptions::Zombie_paper::Zombie_paper_paper::ZOMBIE_PAPER_PAPER3 } },
            /* [3] SHIELDTYPE_LADDER     */ { { ReanimTrackId::Zombie_ladder_1, ReanimOptions::Zombie_ladder::Zombie_ladder_1::ZOMBIE_LADDER_1_DAMAGE1 },
                                              /*                     dmg2 */   { ReanimTrackId::Zombie_ladder_1, ReanimOptions::Zombie_ladder::Zombie_ladder_1::ZOMBIE_LADDER_1_DAMAGE2 } },
        };
        static_assert(sizeof(kShieldDamageImages) / sizeof(kShieldDamageImages[0]) ==
            (int)ShieldType::SHIELDTYPE_LADDER + 1, "kShieldDamageImages 槽位须与 ShieldType 枚举尾同步");

        const unsigned aShieldIndex = static_cast<unsigned>(mShieldType);
        const unsigned aDamageSlot = static_cast<unsigned>(aDamageIndexAfterDamage) - 1;
        if (aShieldIndex < sizeof(kShieldDamageImages) / sizeof(kShieldDamageImages[0]) &&
            aDamageSlot < 2 && kShieldDamageImages[aShieldIndex][aDamageSlot].mTrack != ReanimTrackId::None)
        {
            TOD_ASSERT(aBodyReanim);
            aBodyReanim->SetVariantOption(kShieldDamageImages[aShieldIndex][aDamageSlot].mTrack,
                kShieldDamageImages[aShieldIndex][aDamageSlot].mOption);
        }
    }

    return 0;
}

//0x530E30
void Zombie::DropHelm(std::int64_t ownerNowNs, unsigned int theDamageFlags)
{
    if (mHelmType == HelmType::HELMTYPE_NONE)
        return;

    const bool leaveBody = !TestBit(theDamageFlags, DamageFlags::DAMAGE_DOESNT_LEAVE_BODY);
    const auto dropProp = [&](ReanimTrackId track, ReanimLook look, ParticleEffect effect)
    {
        float x, y;
        if (leaveBody)
            GetTrackPosition(track, x, y);
        SetBodyAppearance(look);
        if (leaveBody)
        {
            auto* particle = Effects::ParticleTryToGet(Effects::AddTodParticle(x, y, DrawPlacement().Shifted(1), effect, ownerNowNs));
            OverrideParticleScale(particle);
        }
    };

    switch (mHelmType)
    {
    case HelmType::HELMTYPE_TRAFFIC_CONE:
        dropProp(ReanimTrackId::anim_cone, ReanimLook::LostCone, ParticleEffect::PARTICLE_ZOMBIE_TRAFFIC_CONE);
        break;
    case HelmType::HELMTYPE_PAIL:
        dropProp(ReanimTrackId::anim_bucket, ReanimLook::LostBucket, ParticleEffect::PARTICLE_ZOMBIE_PAIL);
        break;
    case HelmType::HELMTYPE_FOOTBALL:
        dropProp(ReanimTrackId::zombie_football_helmet, ReanimLook::LostHelmet, ParticleEffect::PARTICLE_ZOMBIE_HELMET);
        break;
    case HelmType::HELMTYPE_DIGGER:
        dropProp(ReanimTrackId::Zombie_digger_hardhat, ReanimLook::LostHardHat, ParticleEffect::PARTICLE_ZOMBIE_HEADLIGHT);
        break;
    case HelmType::HELMTYPE_BOBSLED:
        if (leaveBody)
            BobsledCrash(ownerNowNs);
        break;
    default:
        break;
    }

    mHelmType = HelmType::HELMTYPE_NONE;
}

//0x530FE0
int Zombie::TakeHelmDamage(std::int64_t ownerNowNs, int theDamage, unsigned int theDamageFlags)
{
    const auto aStatusNowNs = ownerNowNs;

    if (!TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_DOESNT_CAUSE_FLASH))
    {
        mShotFlashEndTimeNs = aStatusNowNs + static_cast<std::int64_t>(25) * 10'000'000;
    }

    const int oldHealth = mHelmHealth;
    int aDamageActual = std::min(mHelmHealth, theDamage);
    int aDamageRemaining = theDamage - aDamageActual;
    mHelmHealth -= aDamageActual;
    if (TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_FREEZE))
    {
        ApplyChill(ownerNowNs, false);
    }
    if (mHelmHealth == 0)
    {
        DropHelm(ownerNowNs, theDamageFlags);
        return aDamageRemaining;
    }

    const int aDamageIndexBeforeDamage = GetHelmDamageIndex(oldHealth);
    const int aDamageIndexAfterDamage = GetHelmDamageIndex();
    if (aDamageIndexBeforeDamage != aDamageIndexAfterDamage)
    {
        Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
        // B 形态 -> 常量二维表 kHelmDamageImages（原 12 支链合并）：行序 =
        // HelmType 枚举序 0..9（count_last=HELMTYPE_TALLNUT 锚定，无 NUM 哨兵），
        // 列序 = 损伤档 1..2；mTrack=None = 无 case 槽（与有效轨道的默认选项0分开）。
        // WALLNUT/TALLNUT 四支目标为 ZombotanyHead()
        // 头部 reanim（mUseHeadReanim 位）；TRAFFIC_CONE 两支原条件带
        // `&& aBodyReanim` 判空（mGuardNullBody 位，空时跳过 = 原落空）；
        // 其余支原 TOD_ASSERT 仅 debug 生效，统一保留一处。
        static constexpr struct
        {
            ReanimTrackId mTrack;
            std::uint32_t mOption;
            bool mUseHeadReanim;       // WALLNUT/TALLNUT：作用于头部 reanim
            bool mGuardNullBody;       // TRAFFIC_CONE：原链带 && aBodyReanim 判空
        } kHelmDamageImages[(int)HelmType::HELMTYPE_TALLNUT + 1][2] = {
            /* [0] HELMTYPE_NONE       */ { { ReanimTrackId::None, 0, false, false }, { ReanimTrackId::None, 0, false, false } },
            /* [1] HELMTYPE_TRAFFIC_CONE */ { { ReanimTrackId::anim_cone, ReanimOptions::Zombie::anim_cone::ZOMBIE_CONE2, false, true },
                                              { ReanimTrackId::anim_cone, ReanimOptions::Zombie::anim_cone::ZOMBIE_CONE3, false, true } },
            /* [2] HELMTYPE_PAIL       */ { { ReanimTrackId::anim_bucket, ReanimOptions::Zombie::anim_bucket::ZOMBIE_BUCKET2, false, false },
                                              { ReanimTrackId::anim_bucket, ReanimOptions::Zombie::anim_bucket::ZOMBIE_BUCKET3, false, false } },
            /* [3] HELMTYPE_FOOTBALL   */ { { ReanimTrackId::zombie_football_helmet, ReanimOptions::Zombie_football::zombie_football_helmet::ZOMBIE_FOOTBALL_HELMET2, false, false },
                                              { ReanimTrackId::zombie_football_helmet, ReanimOptions::Zombie_football::zombie_football_helmet::ZOMBIE_FOOTBALL_HELMET3, false, false } },
            /* [4] HELMTYPE_DIGGER     */ { { ReanimTrackId::Zombie_digger_hardhat, ReanimOptions::Zombie_digger::Zombie_digger_hardhat::ZOMBIE_DIGGER_HARDHAT2, false, false },
                                              { ReanimTrackId::Zombie_digger_hardhat, ReanimOptions::Zombie_digger::Zombie_digger_hardhat::ZOMBIE_DIGGER_HARDHAT3, false, false } },
            /* [5] HELMTYPE_REDEYES    */ { { ReanimTrackId::None, 0, false, false }, { ReanimTrackId::None, 0, false, false } },
            /* [6] HELMTYPE_HEADBAND   */ { { ReanimTrackId::None, 0, false, false }, { ReanimTrackId::None, 0, false, false } },
            /* [7] HELMTYPE_BOBSLED    */ { { ReanimTrackId::None, 0, false, false }, { ReanimTrackId::None, 0, false, false } },
            /* [8] HELMTYPE_WALLNUT    */ { { ReanimTrackId::anim_face, ReanimOptions::Wallnut::anim_face::WALLNUT_CRACKED1, true, false },
                                              { ReanimTrackId::anim_face, ReanimOptions::Wallnut::anim_face::WALLNUT_CRACKED2, true, false } },
            /* [9] HELMTYPE_TALLNUT    */ { { ReanimTrackId::anim_idle, ReanimOptions::Tallnut::anim_idle::TALLNUT_CRACKED1, true, false },
                                              { ReanimTrackId::anim_idle, ReanimOptions::Tallnut::anim_idle::TALLNUT_CRACKED2, true, false } },
        };
        static_assert(sizeof(kHelmDamageImages) / sizeof(kHelmDamageImages[0]) ==
            (int)HelmType::HELMTYPE_TALLNUT + 1, "kHelmDamageImages 槽位须与 HelmType 枚举尾同步");

        const unsigned aHelmIndex = static_cast<unsigned>(mHelmType);
        const unsigned aDamageSlot = static_cast<unsigned>(aDamageIndexAfterDamage) - 1;
        if (aHelmIndex < sizeof(kHelmDamageImages) / sizeof(kHelmDamageImages[0]) &&
            aDamageSlot < 2 && kHelmDamageImages[aHelmIndex][aDamageSlot].mTrack != ReanimTrackId::None &&
            (!kHelmDamageImages[aHelmIndex][aDamageSlot].mGuardNullBody || aBodyReanim != nullptr))
        {
            if (kHelmDamageImages[aHelmIndex][aDamageSlot].mUseHeadReanim)
            {
                if (auto* head = ZombotanyHead())
                    head->SetVariantOption(kHelmDamageImages[aHelmIndex][aDamageSlot].mTrack,
                        kHelmDamageImages[aHelmIndex][aDamageSlot].mOption);
            }
            else
            {
                TOD_ASSERT(aBodyReanim);
                aBodyReanim->SetVariantOption(kHelmDamageImages[aHelmIndex][aDamageSlot].mTrack,
                    kHelmDamageImages[aHelmIndex][aDamageSlot].mOption);
            }
        }
    }
    return aDamageRemaining;
}

int Zombie::TakeFlyingDamage(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theDamage, unsigned int theDamageFlags)
{
    const auto aStatusNowNs = ownerNowNs;

    if (!TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_DOESNT_CAUSE_FLASH))
    {
        mShotFlashEndTimeNs = aStatusNowNs + static_cast<std::int64_t>(25) * 10'000'000;
    }

    int aDamageActual = std::min(mFlyingHealth, theDamage);
    int aDamageRemaining = theDamage - aDamageActual;
    mFlyingHealth -= aDamageActual;
    if (mFlyingHealth == 0)
    {
        LandFlyer(ownerNowNs, visualNowNs, animationNowNs, theDamageFlags);
    }

    return aDamageRemaining;
}

//0x5312D0
void Zombie::TakeBodyDamage(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theDamage, unsigned int theDamageFlags)
{
    const auto aStatusNowNs = ownerNowNs;

    if (!TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_DOESNT_CAUSE_FLASH))
    {
        mShotFlashEndTimeNs = aStatusNowNs + static_cast<std::int64_t>(25) * 10'000'000;
    }

    if (TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_FREEZE))
    {
        ApplyChill(ownerNowNs, false);
    }

    const int aBodyHealthOrigin = mBodyHealth;
    mBodyHealth -= theDamage;
    switch (mZombieType)
    {
    case ZombieType::ZOMBIE_ZAMBONI: {
        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        if (!TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_DOESNT_CAUSE_FLASH))
        {
            Lawn::PlayFoley(FoleyType::FOLEY_SHIELD_HIT);
        }

        if (TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_SPIKE))
        {
            aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_zamboni::Zombie_zamboni_1,
                                          ReanimOptions::Zombie_zamboni::Zombie_zamboni_1::ZOMBIE_ZAMBONI_1_DAMAGE2);
            aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_zamboni::Zombie_zamboni_2,
                                          ReanimOptions::Zombie_zamboni::Zombie_zamboni_2::ZOMBIE_ZAMBONI_2_DAMAGE2);
            ZamboniDeath(ownerNowNs, visualNowNs, animationNowNs, theDamageFlags);
        }
        else if (mBodyHealth <= 0)
        {
            ZamboniDeath(ownerNowNs, visualNowNs, animationNowNs, theDamageFlags);
        }
        else if (const int damageIndex = GetBodyDamageIndex(); damageIndex != BodyDamageIndexAtHealth(*this, aBodyHealthOrigin))
        {
            if (damageIndex == 1)
            {
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_zamboni::Zombie_zamboni_1,
                                              ReanimOptions::Zombie_zamboni::Zombie_zamboni_1::ZOMBIE_ZAMBONI_1_DAMAGE1);
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_zamboni::Zombie_zamboni_2,
                                              ReanimOptions::Zombie_zamboni::Zombie_zamboni_2::ZOMBIE_ZAMBONI_2_DAMAGE1);
            }
            else if (damageIndex == 2)
            {
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_zamboni::Zombie_zamboni_1,
                                              ReanimOptions::Zombie_zamboni::Zombie_zamboni_1::ZOMBIE_ZAMBONI_1_DAMAGE2);
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_zamboni::Zombie_zamboni_2,
                                              ReanimOptions::Zombie_zamboni::Zombie_zamboni_2::ZOMBIE_ZAMBONI_2_DAMAGE2);
                AddAttachedParticle(ownerNowNs, 27, 72, ParticleEffect::PARTICLE_ZAMBONI_SMOKE);
            }
        }
        break;
    }
    case ZombieType::ZOMBIE_CATAPULT: {
        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        if (TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_SPIKE) || mBodyHealth <= 0)
        {
            aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_catapult::Zombie_catapult_siding,
                                          ReanimOptions::Zombie_catapult::Zombie_catapult_siding::ZOMBIE_CATAPULT_SIDING_DAMAGE);
            CatapultDeath(ownerNowNs, visualNowNs, animationNowNs, theDamageFlags);
        }
        else if (const int damageIndex = GetBodyDamageIndex(); damageIndex != BodyDamageIndexAtHealth(*this, aBodyHealthOrigin))
        {
            if (damageIndex == 1)
            {
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_catapult::Zombie_catapult_siding,
                                              ReanimOptions::Zombie_catapult::Zombie_catapult_siding::ZOMBIE_CATAPULT_SIDING_DAMAGE);
            }
            else if (damageIndex == 2)
            {
                AddAttachedParticle(ownerNowNs, 47, 77, ParticleEffect::PARTICLE_ZAMBONI_SMOKE);
            }
        }
        break;
    }
    case ZombieType::ZOMBIE_GARGANTUAR:
    case ZombieType::ZOMBIE_REDEYE_GARGANTUAR: {
        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        if (const int damageIndex = GetBodyDamageIndex(); damageIndex != BodyDamageIndexAtHealth(*this, aBodyHealthOrigin))
        {
            if (damageIndex == 1)
            {
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_gargantuar::Zombie_gargantua_body1,
                                              ReanimOptions::Zombie_gargantuar::Zombie_gargantua_body1::ZOMBIE_GARGANTUAR_BODY1_2);
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_gargantuar::Zombie_gargantuar_outerarm_lower,
                    ReanimOptions::Zombie_gargantuar::Zombie_gargantuar_outerarm_lower::ZOMBIE_GARGANTUAR_OUTERARM_LOWER2);
            }
            else if (damageIndex == 2)
            {
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_gargantuar::Zombie_gargantua_body1,
                                              ReanimOptions::Zombie_gargantuar::Zombie_gargantua_body1::ZOMBIE_GARGANTUAR_BODY1_3);
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_gargantuar::Zombie_gargantuar_outerleg_foot,
                    ReanimOptions::Zombie_gargantuar::Zombie_gargantuar_outerleg_foot::ZOMBIE_GARGANTUAR_FOOT2);
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_gargantuar::Zombie_gargantuar_outerarm_lower,
                    ReanimOptions::Zombie_gargantuar::Zombie_gargantuar_outerarm_lower::ZOMBIE_GARGANTUAR_OUTERARM_LOWER2);
                if (mZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR)
                {
                    aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_gargantuar::anim_head1,
                                                  ReanimOptions::Zombie_gargantuar::anim_head1::ZOMBIE_GARGANTUAR_HEAD2_REDEYE);
                }
                else
                {
                    aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_gargantuar::anim_head1,
                                                  ReanimOptions::Zombie_gargantuar::anim_head1::ZOMBIE_GARGANTUAR_HEAD2);
                }
            }
        }
        break;
    }
    case ZombieType::ZOMBIE_BOSS: {
        if (!TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_DOESNT_CAUSE_FLASH))
        {
            Lawn::PlayFoley(FoleyType::FOLEY_SHIELD_HIT);
        }

        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        if (const int damageIndex = GetBodyDamageIndex(); damageIndex != BodyDamageIndexAtHealth(*this, aBodyHealthOrigin))
        {
            if (damageIndex == 1)
            {
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_boss::Boss_head,
                                              ReanimOptions::Zombie_boss::Boss_head::ZOMBIE_BOSS_HEAD_DAMAGE1);
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_boss::Boss_jaw, ReanimOptions::Zombie_boss::Boss_jaw::ZOMBIE_BOSS_JAW_DAMAGE1);
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_boss::Boss_outerarm_hand,
                                              ReanimOptions::Zombie_boss::Boss_outerarm_hand::ZOMBIE_BOSS_OUTERARM_HAND_DAMAGE1);
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_boss::Boss_outerarm_thumb2,
                                              ReanimOptions::Zombie_boss::Boss_outerarm_thumb2::ZOMBIE_BOSS_OUTERARM_THUMB_DAMAGE1);
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_boss::Boss_innerleg_foot,
                                              ReanimOptions::Zombie_boss::Boss_innerleg_foot::ZOMBIE_BOSS_FOOT_DAMAGE1);
            }
            else if (damageIndex == 2)
            {
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_boss::Boss_head,
                                              ReanimOptions::Zombie_boss::Boss_head::ZOMBIE_BOSS_HEAD_DAMAGE2);
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_boss::Boss_jaw, ReanimOptions::Zombie_boss::Boss_jaw::ZOMBIE_BOSS_JAW_DAMAGE2);
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_boss::Boss_outerarm_hand,
                                              ReanimOptions::Zombie_boss::Boss_outerarm_hand::ZOMBIE_BOSS_OUTERARM_HAND_DAMAGE2);
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_boss::Boss_outerarm_thumb2,
                                              ReanimOptions::Zombie_boss::Boss_outerarm_thumb2::ZOMBIE_BOSS_OUTERARM_THUMB_DAMAGE2);
                aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_boss::Boss_outerleg_foot,
                                              ReanimOptions::Zombie_boss::Boss_outerleg_foot::ZOMBIE_BOSS_FOOT_DAMAGE2);
                ApplyBossSmokeParticles(ownerNowNs, true);
            }
        }

        if (aBodyHealthOrigin >= mBodyMaxHealth / BOSS_FLASH_HEALTH_FRACTION &&
            mBodyHealth < mBodyMaxHealth / BOSS_FLASH_HEALTH_FRACTION)
        {
            Effects::AddTodParticle(770.0f, 260.0f, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1),
                                 ParticleEffect::PARTICLE_BOSS_EXPLOSION, ownerNowNs);
            Lawn::PlayFoley(FoleyType::FOLEY_BOSS_EXPLOSION_SMALL);
            ApplyBossSmokeParticles(ownerNowNs, true);
        }

        if (mBodyHealth <= 0)
        {
            mBodyHealth = 1;
        }
        break;
    }
    default:
        UpdateDamageStates(ownerNowNs, visualNowNs, animationNowNs, theDamageFlags);
        break;
    }
    if (mBodyHealth <= 0)
    {
        mBodyHealth = 0;
        PlayDeathAnim(ownerNowNs, visualNowNs, animationNowNs, theDamageFlags);
        DropLoot(ownerNowNs);
    }
}

//0x5317C0
void Zombie::TakeDamage(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theDamage, unsigned int theDamageFlags)
{
    if (theDamage <= 0 || mZombiePhase == ZombiePhase::PHASE_JACK_IN_THE_BOX_POPPING || IsDeadOrDying())
        return;

    int aDamageRemaining = theDamage;

    if (IsFlying())
    {
        aDamageRemaining = TakeFlyingDamage(ownerNowNs, visualNowNs, animationNowNs, aDamageRemaining, theDamageFlags);
    }
    if (aDamageRemaining > 0 && mShieldType != ShieldType::SHIELDTYPE_NONE && !TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_BYPASSES_SHIELD))
    {
        aDamageRemaining = TakeShieldDamage(ownerNowNs, visualNowNs, animationNowNs, aDamageRemaining, theDamageFlags);
        if (TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_HITS_SHIELD_AND_BODY))
        {
            aDamageRemaining = theDamage;
        }
    }
    if (aDamageRemaining > 0 && mHelmType != HelmType::HELMTYPE_NONE)
    {
        aDamageRemaining = TakeHelmDamage(ownerNowNs, aDamageRemaining, theDamageFlags);
    }
    if (aDamageRemaining > 0)
    {
        TakeBodyDamage(ownerNowNs, visualNowNs, animationNowNs, aDamageRemaining, theDamageFlags);
    }
}

//0x531880
float Zombie::GetPosYBasedOnRow(int theRow)
{
    if (!IsOnBoard())
        return 0.0f;

    if (IsOnHighGround())
    {
        if (mAltitude < HIGH_GROUND_HEIGHT)
        {
            mZombieHeight = ZombieHeight::HEIGHT_UP_TO_HIGH_GROUND;
        }
        mOnHighGround = true;
    }

    float aPosY = UI::board->GetPosYBasedOnRow((mX) + 40.0f, theRow) - 30.0f;
    if (mZombieType == ZombieType::ZOMBIE_BALLOON)
    {
        aPosY -= 30.0f;
    }
    else if (mZombieType == ZombieType::ZOMBIE_POGO)
    {
        aPosY -= 16.0f;
    }

    return aPosY;
}

//0x531930
Zombie::~Zombie()
{
    AttachmentDie(mAttachmentID);
    StopZombieSound();
    ClearTypeState();
}

//0x531990
bool Zombie::CanBeChilled()
{
    if (mZombieType == ZombieType::ZOMBIE_ZAMBONI || IsBobsledTeamWithSled())
        return false;

    if (IsDeadOrDying())
        return false;

    if (mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_RISING ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING_PAUSE_WITHOUT_AXE ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_RISE_WITHOUT_AXE ||
        mZombiePhase == ZombiePhase::PHASE_RISING_FROM_GRAVE ||
        mZombiePhase == ZombiePhase::PHASE_DANCER_RISING)
        return false;

    if (mMindControlled)
        return false;

    return
        mZombieType != ZombieType::ZOMBIE_BOSS ||
        mZombiePhase == ZombiePhase::PHASE_BOSS_HEAD_IDLE_BEFORE_SPIT ||
        mZombiePhase == ZombiePhase::PHASE_BOSS_HEAD_IDLE_AFTER_SPIT ||
        mZombiePhase == ZombiePhase::PHASE_BOSS_HEAD_SPIT;
}

//0x531A10
bool Zombie::CanBeFrozen()
{
    if (!CanBeChilled())
        return false;

    if (mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_IN_VAULT ||
        mZombiePhase == ZombiePhase::PHASE_DOLPHIN_INTO_POOL ||
        mZombiePhase == ZombiePhase::PHASE_DOLPHIN_IN_JUMP ||
        mZombiePhase == ZombiePhase::PHASE_SNORKEL_INTO_POOL ||
        IsFlying() ||
        mZombiePhase == ZombiePhase::PHASE_IMP_GETTING_THROWN ||
        mZombiePhase == ZombiePhase::PHASE_IMP_LANDING ||
        mZombiePhase == ZombiePhase::PHASE_BOBSLED_CRASHING ||
        mZombiePhase == ZombiePhase::PHASE_JACK_IN_THE_BOX_POPPING ||
        mZombiePhase == ZombiePhase::PHASE_SQUASH_RISING ||
        mZombiePhase == ZombiePhase::PHASE_SQUASH_FALLING ||
        mZombiePhase == ZombiePhase::PHASE_SQUASH_DONE_FALLING ||
        IsBouncingPogo())
        return false;

    return mZombieType != ZombieType::ZOMBIE_BUNGEE || mZombiePhase == ZombiePhase::PHASE_BUNGEE_AT_BOTTOM;
}

//0x531A80
bool Zombie::EffectedByDamage(unsigned int theDamageRangeFlags, std::optional<int> hitboxLeft)
{
    if (!TestBit(theDamageRangeFlags, (int)DamageRangeFlags::DAMAGES_DYING) && IsDeadOrDying())
    {
        return false;
    }

    if (TestBit(theDamageRangeFlags, (int)DamageRangeFlags::DAMAGES_ONLY_MINDCONTROLLED))
    {
        if (!mMindControlled)
        {
            return false;
        }
    }
    else if (mMindControlled)
    {
        return false;
    }

    if (mZombieType == ZombieType::ZOMBIE_BUNGEE && mZombiePhase != ZombiePhase::PHASE_BUNGEE_AT_BOTTOM && mZombiePhase != ZombiePhase::PHASE_BUNGEE_GRABBING)
    {
        return false;  // 蹦极僵尸只有在停留时才会受到攻击
    }

    if (mZombieHeight == ZombieHeight::HEIGHT_GETTING_BUNGEE_DROPPED)
    {
        return false;  // 被空投的过程中不会受到攻击
    }

    if ((ZombieFlagsOf(mZombieType) & ZombieFlags::Boss) != 0)
    {
        if (mZombiePhase != ZombiePhase::PHASE_BOSS_HEAD_IDLE_BEFORE_SPIT &&
            mZombiePhase != ZombiePhase::PHASE_BOSS_HEAD_IDLE_AFTER_SPIT &&
            mZombiePhase != ZombiePhase::PHASE_BOSS_HEAD_SPIT)
        {
            return false;  // 僵王博士只有在低头状态下才会受到攻击
        }
    }

    if (mZombieType == ZombieType::ZOMBIE_BOBSLED && GetBobsledPosition() > 0)
    {
        return false;  // 存在雪橇时，只有领头僵尸会受到攻击
    }

    if (mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_IN_VAULT ||
        mZombiePhase == ZombiePhase::PHASE_IMP_GETTING_THROWN ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_RISING ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING_PAUSE_WITHOUT_AXE ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_RISE_WITHOUT_AXE ||
        mZombiePhase == ZombiePhase::PHASE_DOLPHIN_INTO_POOL ||
        mZombiePhase == ZombiePhase::PHASE_DOLPHIN_IN_JUMP ||
        mZombiePhase == ZombiePhase::PHASE_SNORKEL_INTO_POOL ||
        mZombiePhase == ZombiePhase::PHASE_BALLOON_POPPING ||
        mZombiePhase == ZombiePhase::PHASE_RISING_FROM_GRAVE ||
        mZombiePhase == ZombiePhase::PHASE_BOBSLED_CRASHING ||
        mZombiePhase == ZombiePhase::PHASE_DANCER_RISING)
    {
        return TestBit(theDamageRangeFlags, (int)DamageRangeFlags::DAMAGES_OFF_GROUND);
    }

    if (mZombieType != ZombieType::ZOMBIE_BOBSLED && (hitboxLeft ? *hitboxLeft : GetHorizontalZombieRect().mX) > WIDE_BOARD_WIDTH)
    {
        return false;  // 除雪橇僵尸小队外，场外的僵尸不会受到攻击
    }

    bool submerged = mZombieType == ZombieType::ZOMBIE_SNORKEL && mInPool && !mIsEating;
    if (TestBit(theDamageRangeFlags, (int)DamageRangeFlags::DAMAGES_SUBMERGED) && submerged)
    {
        return true;
    }

    bool underground = mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING;
    if (TestBit(theDamageRangeFlags, (int)DamageRangeFlags::DAMAGES_UNDERGROUND) && underground)
    {
        return true;
    }

    if (IsFlying())
        return TestBit(theDamageRangeFlags, DAMAGES_FLYING);
    return TestBit(theDamageRangeFlags, DAMAGES_GROUND) && !submerged && !underground;
}

void Zombie::SetRow(int theRow)
{
    TOD_ASSERT(theRow >= 0 && theRow <= MAX_GRID_SIZE_Y);

    // 行段桶换行钩子（2026-10-04）：SetRow 是唯一的行变更漏斗（大蒜/
    // 传送门/坟场升起/蹦极投放全走此）；未注册时内部按首次入场处理。
    // UI::board 判空守卫：烟测夹具有栈上僵尸直调本函数（1073 原体不触板）
    const int anOldRow = mRow;
    mRow = theRow;
    mSceneDrawSlot = ZombieSceneDrawSlot::None;
    if (mZombieType == ZOMBIE_BUNGEE)
        mBungee.mBungeeDrawPhase = BungeeDrawPhase::Drop;
    mEffectPlacement = ZombieEffectPlacement::Lawn;
    if (UI::board != nullptr)
    {
        UI::board->MoveZombieRowBucket(this, anOldRow);
    }
}

//0x531C90
void Zombie::RiseFromGrave(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theCol, int theRow)
{
    TOD_ASSERT(mZombiePhase == ZombiePhase::PHASE_ZOMBIE_NORMAL);

    { mX = (UI::board->GridToPixelX(theCol, mRow) - 25); mRootBindingGeneration = 0; }
    mY = (GetPosYBasedOnRow(theRow));
    SetRow(theRow);


    mAltitude = CLIP_HEIGHT_OFF;
    mZombiePhase = ZombiePhase::PHASE_RISING_FROM_GRAVE;
    mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 150);

    if (UI::board->StageHasPool())
    {
        mAltitude = -150.0f;
        mInPool = true;
        mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 50);
        mZombieHeight = ZombieHeight::HEIGHT_ZOMBIE_NORMAL;

        StartWalkAnim(ownerNowNs, 0ms);
        ReanimIgnoreClipRect(ReanimTrackId::Zombie_duckytube, false);
        ReanimIgnoreClipRect(ReanimTrackId::Zombie_whitewater, false);
        ReanimIgnoreClipRect(ReanimTrackId::Zombie_outerarm_hand, false);
        ReanimIgnoreClipRect(ReanimTrackId::None /* Zombie_innerarm3 不在映射表：原版回退轨道 0 */, false);

        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        const auto aParticle = Effects::AddTodParticle(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ParticleEffect::PARTICLE_ZOMBIE_SEAWEED, ownerNowNs, 0, ParticleOwner::Object);
        OverrideParticleScale(Effects::ParticleTryToGet(aParticle));

        if (mZombieType == ZombieType::ZOMBIE_TRAFFIC_CONE && aParticle != PARTICLECLUSTERID_NULL)
        {
            aBodyReanim->AttachParticleToTrack(ReanimTrackId::anim_cone, aParticle, 37.0f, 20.0f);
        }
        else if (mZombieType == ZombieType::ZOMBIE_PAIL && aParticle != PARTICLECLUSTERID_NULL)
        {
            aBodyReanim->AttachParticleToTrack(ReanimTrackId::anim_bucket, aParticle, 37.0f, 20.0f);
        }
        else if (aParticle != PARTICLECLUSTERID_NULL)
        {
            aBodyReanim->AttachParticleToTrack(ReanimTrackId::anim_head1, aParticle, 30.0f, 20.0f);
        }

        const auto aParticle2 = Effects::AddTodParticle(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ParticleEffect::PARTICLE_ZOMBIE_SEAWEED, ownerNowNs, 0, ParticleOwner::Object);
        if (aParticle2 != PARTICLECLUSTERID_NULL)
        {
            OverrideParticleScale(Effects::ParticleTryToGet(aParticle2));
            aBodyReanim->AttachParticleToTrack(ReanimTrackId::Zombie_outerarm_upper, aParticle2, 5.0f, 5.0f);
        }

        const auto aParticle3 = Effects::AddTodParticle(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ParticleEffect::PARTICLE_ZOMBIE_SEAWEED, ownerNowNs, 0, ParticleOwner::Object);
        if (aParticle3 != PARTICLECLUSTERID_NULL)
        {
            OverrideParticleScale(Effects::ParticleTryToGet(aParticle3));
            aBodyReanim->AttachParticleToTrack(ReanimTrackId::Zombie_duckytube, aParticle3, 77.0f, 20.0f);
        }

        PoolSplash(ownerNowNs, visualNowNs, animationNowNs, false);
    }
    else
    {
        int aParticleX = (mX) + 60;
        int aParticleY = (mY) + 110;
        if (IsOnHighGround())
        {
            aParticleY -= HIGH_GROUND_HEIGHT;
        }

        auto aPlacement = BoardDrawPlacement::LawnRow(theRow, BoardDrawPlacement::kRowEffect);
        if (Lawn::IsWhackAZombieLevel())
        {
            Lawn::PlayFoley(FoleyType::FOLEY_DIRT_RISE);
            Effects::AddTodParticle(aParticleX, aParticleY, aPlacement, ParticleEffect::PARTICLE_WHACK_A_ZOMBIE_RISE, ownerNowNs);
        }
        else
        {
            Lawn::PlayFoley(FoleyType::FOLEY_GRAVESTONE_RUMBLE);
            Effects::AddTodParticle(aParticleX, aParticleY, aPlacement, ParticleEffect::PARTICLE_ZOMBIE_RISE, ownerNowNs);
        }
    }
}

bool Zombie::IsZombotany(ZombieType theZombieType)
{
    // 2026-10-04 标志字表化（用户方案）：OR 链 → kZombieFlags 位判定；
    // 语义按构造等价（表行=原链成员集，ZombieFlags.h static_assert 锚）。
    return (ZombieFlagsOf(theZombieType) & ZombieFlags::Zombotany) != 0;
}

//0x5320B0
bool Zombie::ZombieTypeCanGoInPool(ZombieType theZombieType)
{
    return
        theZombieType == ZombieType::ZOMBIE_NORMAL ||
        theZombieType == ZombieType::ZOMBIE_TRAFFIC_CONE ||
        theZombieType == ZombieType::ZOMBIE_PAIL ||
        theZombieType == ZombieType::ZOMBIE_FLAG ||
        theZombieType == ZombieType::ZOMBIE_SNORKEL ||
        theZombieType == ZombieType::ZOMBIE_DOLPHIN_RIDER ||
		theZombieType == ZombieType::ZOMBIE_BALLOON ||
        theZombieType == ZombieType::ZOMBIE_PEA_HEAD ||
        theZombieType == ZombieType::ZOMBIE_WALLNUT_HEAD ||
        theZombieType == ZombieType::ZOMBIE_JALAPENO_HEAD ||
        theZombieType == ZombieType::ZOMBIE_GATLING_HEAD ||
        theZombieType == ZombieType::ZOMBIE_TALLNUT_HEAD;
}

bool Zombie::ZombieTypeCanGoOnHighGround(ZombieType theZombieType)
{
    return theZombieType != ZombieType::ZOMBIE_ZAMBONI && theZombieType != ZombieType::ZOMBIE_BOBSLED;
}

Rect Zombie::GetHorizontalZombieRect()
{
    Rect aZombieRect = mZombieRect;
    if (IsWalkingBackwards())
    {
        aZombieRect.mX = mWidth - aZombieRect.mX - aZombieRect.mWidth;
    }

    aZombieRect.mX += static_cast<int>(mX);
    return aZombieRect;
}

//0x5320B0
Rect Zombie::GetZombieRect()
{
    Rect aZombieRect = GetHorizontalZombieRect();
    ZombieDrawPosition aDrawPos;
    GetDrawPos(aDrawPos);
    aZombieRect.mY += static_cast<int>(mY + aDrawPos.mBodyY);
    if (aDrawPos.mClipHeight > CLIP_HEIGHT_LIMIT)
    {
        aZombieRect.mHeight -= aDrawPos.mClipHeight;
        // 1073 00542A60 retains signed height during grave emergence. Our
        // GetCircleRectOverlap uses the original ordered branches, not
        // std::clamp; forcing zero here changes the lower hammer hit region.
    }

    return aZombieRect;
}

//0x532140
Rect Zombie::GetHorizontalAttackRect()
{
    Rect aAttackRect = mZombieAttackRect;
    if (mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_IN_VAULT || mZombiePhase == ZombiePhase::PHASE_DOLPHIN_IN_JUMP)
    {
        aAttackRect = Rect(-40, 0, 100, 115);
    }

    if (IsWalkingBackwards())
    {
        aAttackRect.mX = mWidth - aAttackRect.mX - aAttackRect.mWidth;
    }

    aAttackRect.mX += static_cast<int>(mX);
    return aAttackRect;
}

Rect Zombie::GetZombieAttackRect()
{
    Rect aAttackRect = GetHorizontalAttackRect();
    ZombieDrawPosition aDrawPos;
    GetDrawPos(aDrawPos);
    aAttackRect.mY += static_cast<int>(mY + aDrawPos.mBodyY);
    if (aDrawPos.mClipHeight > CLIP_HEIGHT_LIMIT)
    {
        aAttackRect.mHeight -= aDrawPos.mClipHeight;
    }

    return aAttackRect;
}

//0x5321F0
ParticleClusterID Zombie::AddAttachedParticle(std::int64_t ownerNowNs, int thePosX, int thePosY, ParticleEffect theEffect)
{
    if (IsDead())
        return PARTICLECLUSTERID_NULL;

    if (IsFullOfAttachments(mAttachmentID))
        return PARTICLECLUSTERID_NULL;

    const auto aParticle = Effects::AddTodParticle((mX) + thePosX, (mY) + thePosY, BoardDrawPlacement::BeforeBackdrop(), theEffect, ownerNowNs, 0, ParticleOwner::Object);
    if (aParticle != PARTICLECLUSTERID_NULL)
    {
        // Tunnel, impact and animation effects share this zombie's attachment group.
        if (!AttachParticle(mAttachmentID, aParticle, thePosX, thePosY))
            return PARTICLECLUSTERID_NULL;
    }

    return aParticle;
}

//0x5322C0
Reanimation* Zombie::AddAttachedReanim(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int thePosX, int thePosY, ReanimationType theReanimType)
{
    if (IsDead())
        return nullptr;

    Reanimation* aReanim = Effects::NewReanimationPtr((mX) + thePosX, (mY) + thePosY, BoardDrawPlacement::BeforeBackdrop(), theReanimType, ownerNowNs);
    if (aReanim)
    {
        if (!AttachReanim(mAttachmentID, aReanim, thePosX, thePosY))
            return nullptr;
    }

    return aReanim;
}

//0x532350
void Zombie::RemoveIceTrap(std::int64_t ownerNowNs)
{

    if (mIceTrapEndTimeNs)
        SetImmobilization(StatusChangeBase(ownerNowNs), 0, mButteredEndTimeNs);
    if (mZombieType == ZombieType::ZOMBIE_BALLOON)
    {
        BalloonPropellerHatSpin(true);
    }

    UpdateAnimSpeed(ownerNowNs);
    StartZombieSound();
}

//0x5323C0
void Zombie::HitIceTrap(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    bool cold = false;
    if (mChilledEndTimeNs > aStatusNowNs || mIceTrapEndTimeNs > aStatusNowNs)
    {
        cold = true;
    }

    ApplyChill(ownerNowNs, true);
    if (!CanBeFrozen())
        return;

    const int ticks = mInPool ? 300 : cold ? RandRangeInt(300, 400) : RandRangeInt(400, 600);
    const auto end = Sexy::Deadline::Add(aStatusNowNs, Sexy::TicksToNs(ticks));
    SetImmobilization(StatusChangeBase(ownerNowNs), end, mButteredEndTimeNs);

    StopZombieSound();
    if (mZombieType == ZombieType::ZOMBIE_BALLOON)
    {
        BalloonPropellerHatSpin(false);
    }
    if (mZombiePhase == ZombiePhase::PHASE_BOSS_HEAD_SPIT)
    {
        UI::board->RemoveParticleByType(ParticleEffect::PARTICLE_ZOMBIE_BOSS_FIREBALL);
    }

    TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 20, 1U);
    UpdateAnimSpeed(ownerNowNs);
}

//0x5324B0
bool Zombie::IsTangleKelpTarget()
{
    if (mZombieHeight == ZombieHeight::HEIGHT_DRAGGED_UNDER)
        return true;

    return mGrabbedByKelp;
}

bool Zombie::IsFireResistant()
{
    // 2026-10-04 标志字表化：类型半边查表（投石车/冰车），盾半边保持
    // 运行时判定（盾是动态装备属性，同一僵尸不同时刻不同——与
    // Zombie::IsFlying 同理不入类型表）。
    return (ZombieFlagsOf(mZombieType) & ZombieFlags::FireResistant) != 0 ||
        mShieldType == ShieldType::SHIELDTYPE_DOOR ||
        mShieldType == ShieldType::SHIELDTYPE_LADDER;
}

//0x532510
void Zombie::BalloonPropellerHatSpin(bool theSpinning)
{
    Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
    ReanimatorTrackInstance* aHatTrackInstance = &aBodyReanim->Tracks()[ReanimTracks::Zombie_balloon::hat];
    Reanimation* aPropellerReanim = FindReanimAttachment(aHatTrackInstance->mAttachmentID);
    if (aPropellerReanim)
    {
        if (theSpinning)
        {

            aPropellerReanim->ApplyRate(aPropellerReanim->Definition()->mFPS);
        }
        else
        {

            aPropellerReanim->ApplyRate(0.0f);
        }
    }
}

//0x532570
void Zombie::RemoveButter(std::int64_t ownerNowNs)
{
    if (mZombieType == ZombieType::ZOMBIE_BALLOON)
    {
        BalloonPropellerHatSpin(true);
    }

    if (Zombie::IsZombotany(mZombieType))
    {
        Reanimation* aHeadReanim = ZombotanyHead();
        if (aHeadReanim)
        {
            if (mZombieType == ZombieType::ZOMBIE_PEA_HEAD && aHeadReanim->IsAnimPlaying(ReanimActions::Plant::anim_shooting(aHeadReanim->mReanimationType)))
            {

                aHeadReanim->ApplyRate(35.0f);
            }
            else if (mZombieType == ZombieType::ZOMBIE_GATLING_HEAD && aHeadReanim->IsAnimPlaying(ReanimActions::Plant::anim_shooting(aHeadReanim->mReanimationType)))
            {

                aHeadReanim->ApplyRate(38.0f);
            }
            else
            {

                aHeadReanim->ApplyRate(15.0f);
            }
        }
    }

    UpdateAnimSpeed(ownerNowNs);
    StartZombieSound();
}

//0x5326D0
void Zombie::ApplyButter(std::int64_t ownerNowNs)
{
    if (!mHasHead || !CanBeFrozen() || (ZombieFlagsOf(mZombieType) & ZombieFlags::Boss) != 0 || IsTangleKelpTarget())
        return;

    SetImmobilization(ownerNowNs, mIceTrapEndTimeNs, Sexy::Deadline::Add(ownerNowNs, 4'000'000'000));
    Zombie* aZombie = UI::board->ZombieTryToGet(mRelatedZombieID);
    if (aZombie)
    {
        aZombie->mRelatedZombieID = ZombieID::ZOMBIEID_NULL;
        mRelatedZombieID = ZombieID::ZOMBIEID_NULL;
    }

    if (mZombieType == ZombieType::ZOMBIE_POGO)
    {
        mAltitude = 0.0f;
        if (mOnHighGround)
        {
            mAltitude += HIGH_GROUND_HEIGHT;
        }
    }
    else if (mZombieType == ZombieType::ZOMBIE_BALLOON)
    {
        BalloonPropellerHatSpin(false);
    }
    else if (Zombie::IsZombotany(mZombieType))
    {
        Reanimation* aHeadReanim = ZombotanyHead();
        if (aHeadReanim)
        {

            aHeadReanim->ApplyRate(0.0f);
        }
    }

    UpdateAnimSpeed(ownerNowNs);
    StopZombieSound();
}

//0x5327E0
void Zombie::MowDown(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    if (IsDead() || mZombiePhase == ZombiePhase::PHASE_ZOMBIE_MOWERED || ((ZombieFlagsOf(mZombieType) & ZombieFlags::Boss) != 0))
        return;

    if (mZombieType == ZombieType::ZOMBIE_CATAPULT)
    {
        Effects::AddTodParticle((mX) + 80.0f, (mY) + 60.0f, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_CATAPULT_EXPLOSION, ownerNowNs);
        Lawn::PlayFoley(FoleyType::FOLEY_EXPLOSION);
        DieWithLoot(ownerNowNs, visualNowNs, animationNowNs);
        return;
    }

    if (mZombieType == ZombieType::ZOMBIE_ZAMBONI)
    {
        Effects::AddTodParticle((mX) + 80.0f, (mY) + 60.0f, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_ZAMBONI_EXPLOSION, ownerNowNs);
        Lawn::PlayFoley(FoleyType::FOLEY_EXPLOSION);
        DieWithLoot(ownerNowNs, visualNowNs, animationNowNs);
        return;
    }

    if (mZombiePhase == ZombiePhase::PHASE_ZOMBIE_DYING ||
        mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_IN_VAULT ||
        mZombiePhase == ZombiePhase::PHASE_RISING_FROM_GRAVE ||
        mZombiePhase == ZombiePhase::PHASE_DANCER_RISING ||
        mZombiePhase == ZombiePhase::PHASE_SNORKEL_INTO_POOL ||
        mZombiePhase == ZombiePhase::PHASE_ZOMBIE_BURNED ||
        mZombieType == ZombieType::ZOMBIE_GARGANTUAR ||
        mZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR ||
        mZombieType == ZombieType::ZOMBIE_BUNGEE ||
        mZombieType == ZombieType::ZOMBIE_DIGGER ||
        mZombieType == ZombieType::ZOMBIE_IMP ||
        mZombieType == ZombieType::ZOMBIE_YETI ||
        mZombieType == ZombieType::ZOMBIE_DOLPHIN_RIDER ||
        IsBobsledTeamWithSled() ||
        IsFlying() ||
        mInPool)
    {
        Reanimation* aPuffReanim = Effects::NewReanimationPtr((mX) - 73.0f, (mY) - 56.0f, DrawPlacement().Shifted(2), ReanimationType::REANIM_PUFF, visualNowNs);
        aPuffReanim->mReanimationHolder->InsertIndependent(Effects::ReanimationGetID(aPuffReanim));

        aPuffReanim->SetFramesForLayer(ReanimActions::Puff::anim_puff);
        Effects::AddTodParticle((mX) + 110.0f, (mY) + 0.0f, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_MOWER_CLOUD, ownerNowNs);

        if (UI::board->mPlantRow[mRow] != PlantRowType::PLANTROW_POOL)
        {
            DropHead(ownerNowNs, 0U);
            DropArm(ownerNowNs, 0U);
            DropHelm(ownerNowNs, 0U);
            DropShield(ownerNowNs, visualNowNs, animationNowNs, 0U);
        }

        DieWithLoot(ownerNowNs, visualNowNs, animationNowNs);
        return;
    }

    if (mIceTrapEndTimeNs > aStatusNowNs)
    {
        RemoveIceTrap(ownerNowNs);
    }
    if (mButteredEndTimeNs > aStatusNowNs)
    {
        SetImmobilization(StatusChangeBase(ownerNowNs), mIceTrapEndTimeNs, 0);
    }

    DropShield(ownerNowNs, visualNowNs, animationNowNs, 0U);
    DropHelm(ownerNowNs, 0U);
    switch (mZombieType)
    {
    case ZombieType::ZOMBIE_FLAG:
        DropFlag(ownerNowNs);
        break;
    case ZombieType::ZOMBIE_POLEVAULTER:
        DropPole();
        break;
    case ZombieType::ZOMBIE_NEWSPAPER:
    case ZombieType::ZOMBIE_BALLOON:
        DropHead(ownerNowNs, 0U);
        break;
    case ZombieType::ZOMBIE_POGO: {
        DropHead(ownerNowNs, 0U);
        mAltitude = 0.0f;
        break;
    }
    default:
        break;
    }

    Reanimation* aMoweredReanim = Effects::NewReanimationPtr(0.0f, 0.0f, DrawPlacement(), ReanimationType::REANIM_LAWN_MOWERED_ZOMBIE, visualNowNs);
    aMoweredReanim->ApplyRate(8.0f);
    aMoweredReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);
    mMoweredReanimID = Effects::ReanimationGetID(aMoweredReanim);
    aMoweredReanim->mReanimationHolder->InsertIndependent(mMoweredReanimID);
    UI::board->ExcludeFromScreenCount(*this);
    mZombiePhase = ZombiePhase::PHASE_ZOMBIE_MOWERED;
    DropLoot(ownerNowNs);
}

//0x532B40
void Zombie::RemoveColdEffects(std::int64_t ownerNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    if (mIceTrapEndTimeNs > aStatusNowNs)
    {
        RemoveIceTrap(ownerNowNs);
    }

    if (mChilledEndTimeNs > aStatusNowNs)
    {
        mChilledEndTimeNs = 0;
        UpdateAnimSpeed(ownerNowNs);
    }
}

//0x532B70
void Zombie::ApplyBurn(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    if (IsDead() || mZombiePhase == ZombiePhase::PHASE_ZOMBIE_BURNED)
        return;

    if (mBodyHealth >= 1800 || ((ZombieFlagsOf(mZombieType) & ZombieFlags::Boss) != 0))
    {
        TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 1800, 18U);
        return;
    }

    RemoveLaunchedSquash();

    if (mIceTrapEndTimeNs > aStatusNowNs)
    {
        RemoveIceTrap(ownerNowNs);
    }
    if (mButteredEndTimeNs > aStatusNowNs)
    {
        SetImmobilization(StatusChangeBase(ownerNowNs), mIceTrapEndTimeNs, 0);
    }

    AttachmentParticleTypeDie(mAttachmentID, ParticleEffect::PARTICLE_ZAMBONI_SMOKE);
    BungeeDropPlant(ownerNowNs, visualNowNs, animationNowNs);

    if (mZombiePhase == ZombiePhase::PHASE_ZOMBIE_DYING ||
        mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_IN_VAULT ||
        mZombiePhase == ZombiePhase::PHASE_IMP_GETTING_THROWN ||
        mZombiePhase == ZombiePhase::PHASE_RISING_FROM_GRAVE ||
        mZombiePhase == ZombiePhase::PHASE_DANCER_RISING ||
        mZombiePhase == ZombiePhase::PHASE_DOLPHIN_INTO_POOL ||
        mZombiePhase == ZombiePhase::PHASE_DOLPHIN_IN_JUMP ||
        mZombiePhase == ZombiePhase::PHASE_DOLPHIN_RIDING ||
        mZombiePhase == ZombiePhase::PHASE_SNORKEL_INTO_POOL ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING_PAUSE_WITHOUT_AXE ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_RISING ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_RISE_WITHOUT_AXE ||
        mZombiePhase == ZombiePhase::PHASE_ZOMBIE_MOWERED ||
        mInPool)
    {
        DieWithLoot(ownerNowNs, visualNowNs, animationNowNs);
    }
    else if (mZombieType == ZOMBIE_BUNGEE || mZombieType == ZOMBIE_YETI || Zombie::IsZombotany(mZombieType) || IsBobsledTeamWithSled() || IsFlying() || !mHasHead)
    {
        SetAnimRate(ownerNowNs, 0.0f);
        if (mZombieType == ZOMBIE_FLAG && mHasObject)
        {
            if (auto* body = Effects::ReanimationTryToGet(mBodyReanimID))
                if (auto* flag = FindReanimAttachment(body->Tracks()[ReanimTracks::Zombie::Zombie_flaghand].mAttachmentID))
                    flag->ApplyRate(0.0f);
        }
        else if (auto* head = ZombotanyHead())
            head->ApplyRate(0.0f);

        UI::board->ExcludeFromScreenCount(*this);
        mZombiePhase = ZombiePhase::PHASE_ZOMBIE_BURNED;
        mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), 300);
        mShotFlashEndTimeNs = aStatusNowNs;
        DropLoot(ownerNowNs);

        if (mZombieType == ZombieType::ZOMBIE_BALLOON)
        {
            BalloonPropellerHatSpin(false);
        }
    }
    else
    {
        ReanimationType aReanimType = ReanimationType::REANIM_ZOMBIE_CHARRED;
        float aCharredPosX = (mX) + 22.0f;
        float aCharredPosY = (mY) - 10.0f;
        if (mZombieType == ZombieType::ZOMBIE_BALLOON)
        {
            aCharredPosY += 31.0f;
        }
        if (mZombieType == ZombieType::ZOMBIE_IMP)
        {
            aCharredPosX -= 6.0f;
            aReanimType = ReanimationType::REANIM_ZOMBIE_CHARRED_IMP;
        }
        if (mZombieType == ZombieType::ZOMBIE_DIGGER)
        {
            if (IsWalkingBackwards())
            {
                aCharredPosX += 14.0f;
            }
            aReanimType = ReanimationType::REANIM_ZOMBIE_CHARRED_DIGGER;
        }
        if (mZombieType == ZombieType::ZOMBIE_ZAMBONI)
        {
            aReanimType = ReanimationType::REANIM_ZOMBIE_CHARRED_ZAMBONI;
            aCharredPosX += 61.0f;
            aCharredPosY -= 16.0f;
        }
        if (mZombieType == ZombieType::ZOMBIE_CATAPULT)
        {
            aReanimType = ReanimationType::REANIM_ZOMBIE_CHARRED_CATAPULT;
            aCharredPosX -= 36.0f;
            aCharredPosY -= 20.0f;
        }
        if (mZombieType == ZombieType::ZOMBIE_GARGANTUAR || mZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR)
        {
            aReanimType = ReanimationType::REANIM_ZOMBIE_CHARRED_GARGANTUAR;
            aCharredPosX -= 15.0f;
            aCharredPosY -= 10.0f;
        }

        // 1073: 0x5437CF creates an independent animation. The extra
        // UpdateGame call at 0x4273BD does not advance it a second time.
        Reanimation* aCharredReanim = Effects::NewReanimationPtr(aCharredPosX, aCharredPosY, DrawPlacement(), aReanimType, visualNowNs);
        aCharredReanim->mReanimationHolder->InsertIndependent(Effects::ReanimationGetID(aCharredReanim));

        aCharredReanim->ApplyRate(aCharredReanim->mAnimRate * (RandRangeFloat(0.9f, 1.1f)));
        if (mZombiePhase == ZombiePhase::PHASE_DIGGER_WALKING_WITHOUT_AXE)
        {

            aCharredReanim->SetFramesForLayer(ReanimActions::Zombie_charred_digger::anim_crumble_noaxe);
        }
        else if (mZombieType == ZombieType::ZOMBIE_DIGGER)
        {

            aCharredReanim->SetFramesForLayer(ReanimActions::Remains::anim_crumble(aCharredReanim->mReanimationType));
        }
        else if ((mZombieType == ZombieType::ZOMBIE_GARGANTUAR || mZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR) && !mHasObject)
        {
            aCharredReanim->SetVariantOption(ReanimTrackId::impblink, ReanimOptions::Zombie_charred_gargantuar::impblink::BLANK);
            aCharredReanim->SetVariantOption(ReanimTrackId::imphead, ReanimOptions::Zombie_charred_gargantuar::imphead::BLANK);
        }

        // GOTY 1073 resets both dancer variants to the unscaled charred-body
        // size.  Their live reanimations use a special preview/body scale that
        // must not be inherited by the generic burn silhouette.
        if (mZombieType == ZombieType::ZOMBIE_DANCER || mZombieType == ZombieType::ZOMBIE_BACKUP_DANCER)
        {
            mScaleZombie = 1.0f;
        }

        if (mScaleZombie != 1.0f)
        {
            aCharredReanim->mOverlayMatrix.m00 = mScaleZombie;
            aCharredReanim->mOverlayMatrix.m11 = mScaleZombie;
            aCharredReanim->mOverlayMatrix.m02 += 20.0f - mScaleZombie * 20.0f;
            aCharredReanim->mOverlayMatrix.m12 += 120.0f - mScaleZombie * 120.0f;
            aCharredReanim->mOverlayMatrix.m00 = mScaleZombie;
            aCharredReanim->mOverlayMatrix.m11 = mScaleZombie;
        }

        if (IsWalkingBackwards())
        {
            aCharredReanim->mOverlayMatrix.m00 = -mScaleZombie;
            aCharredReanim->mOverlayMatrix.m11 = mScaleZombie;
            aCharredReanim->mOverlayMatrix.m02 += 60.0f * mScaleZombie;
        }

        DieWithLoot(ownerNowNs, visualNowNs, animationNowNs);
    }

    if (mZombieType == ZombieType::ZOMBIE_BOBSLED)
    {
        BobsledBurn(ownerNowNs, visualNowNs, animationNowNs);
    }
}

//0x5330E0
void Zombie::DetachShield(std::int64_t ownerNowNs)
{
    Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim)
    {
        if (mShieldType == ShieldType::SHIELDTYPE_DOOR)
        {
            aBodyReanim->ApplyLook(ReanimLook::LostDoor);
            if (!mHasArm)
                aBodyReanim->ApplyLook(ReanimLook::LostArm);
        }
        else if (mShieldType == ShieldType::SHIELDTYPE_NEWSPAPER)
        {
            aBodyReanim->ApplyLook(ReanimLook::PaperGone);
        }
        else if (mShieldType == ShieldType::SHIELDTYPE_LADDER)
        {
            // Removing the ladder leaves the current arm condition intact.
            aBodyReanim->ApplyLook(ReanimLook::LadderGone);
            mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;
            if (mIsEating)
            {
                PlayZombieReanim(ownerNowNs, ReanimActions::ZombieBody::anim_eat(aBodyReanim->mReanimationType), ReanimLoopType::REANIM_LOOP, 200ms, 0.0f);
            }
            else
            {
                StartWalkAnim(ownerNowNs, 0ms);
            }
        }
        else
        {
            TOD_ASSERT(false);
        }
    }

    mShieldType = ShieldType::SHIELDTYPE_NONE;
    mShieldHealth = 0;
}

void Zombie::SetBodyAppearance(ReanimLook appearance)
{
    if (auto* body = Effects::ReanimationTryToGet(mBodyReanimID))
        body->ApplyLook(appearance);
}

//0x533240
void Zombie::PlayDeathAnim(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, unsigned int theDamageFlags)
{
    const auto aStatusNowNs = ownerNowNs;

    if (mZombiePhase == ZombiePhase::PHASE_ZOMBIE_DYING || mZombiePhase == ZombiePhase::PHASE_ZOMBIE_BURNED || mZombiePhase == ZombiePhase::PHASE_ZOMBIE_MOWERED)
        return;

    Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
    ReanimAction deathAction = aBodyReanim ? ReanimActions::ZombieBody::anim_death(aBodyReanim->mReanimationType) : ReanimAction{};
    if (!deathAction.Valid())
    {
        DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);
        return;
    }
    if (mZombieType == ZombieType::ZOMBIE_DOLPHIN_RIDER && mZombiePhase != ZombiePhase::PHASE_DOLPHIN_WALKING_IN_POOL)
    {
        DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);
        return;
    }
    if (mZombiePhase == ZombiePhase::PHASE_SNORKEL_INTO_POOL || mZombiePhase == ZombiePhase::PHASE_SNORKEL_WALKING)
    {
        DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);
        return;
    }

    if (mIceTrapEndTimeNs > aStatusNowNs)
    {
        AddAttachedParticle(ownerNowNs, 75, 106, ParticleEffect::PARTICLE_ICE_TRAP_RELEASE);
        SetImmobilization(StatusChangeBase(ownerNowNs), 0, mButteredEndTimeNs);
    }
    if (mButteredEndTimeNs > aStatusNowNs)
    {
        SetImmobilization(StatusChangeBase(ownerNowNs), mIceTrapEndTimeNs, 0);
    }
    if (mYuckyFace)
    {
        ShowYuckyFace(false);
        mYuckyFace = false;
        mYuckyFaceStartTimeNs = aStatusNowNs;
    }

    if (TestBit(theDamageFlags, (int)DamageFlags::DAMAGE_DOESNT_LEAVE_BODY))
    {
        if (mZombieType != ZombieType::ZOMBIE_BOSS && mZombieType != ZombieType::ZOMBIE_GARGANTUAR && mZombieType != ZombieType::ZOMBIE_REDEYE_GARGANTUAR)
        {
            DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);
            return;
        }
    }

    if (mZombieType == ZombieType::ZOMBIE_POGO)
    {
        mAltitude = 0.0f;
    }

    AttachmentReanimTypeDie(mAttachmentID, ReanimationType::REANIM_ZOMBIE_SURPRISE);
    StopEating(ownerNowNs);

    if (mShieldType != ShieldType::SHIELDTYPE_NONE)
    {
        DropShield(ownerNowNs, visualNowNs, animationNowNs, 1U);
    }
    RemoveLaunchedSquash();

    mVelX = 0.0f;
    UI::board->ExcludeFromScreenCount(*this);
    mZombiePhase = ZombiePhase::PHASE_ZOMBIE_DYING;
    if (mZombieHeight == ZombieHeight::HEIGHT_ZOMBIQUARIUM)
    {
        PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_snorkle::anim_aquarium_death, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 14.0f);
        return;
    }
    if (mZombieHeight == ZombieHeight::HEIGHT_UP_LADDER)
    {
        mZombieHeight = ZombieHeight::HEIGHT_FALLING;
    }

    static constexpr auto kDeathAnimRateRandom = [](std::int64_t , std::int64_t , std::int64_t , Zombie& , float& theRate)
    {
        theRate = RandRangeFloat(24.0f, 30.0f);
    };
    static constexpr auto kDeathAnimRateGargantuar = [](std::int64_t , std::int64_t , std::int64_t , Zombie& z, float& theRate)
    {
        theRate = 14.0f;
        Lawn::PlayFoley(FoleyType::FOLEY_GARGANTUDEATH);
    };

    float aDeathAnimRate = 0.0f;
    const unsigned aTypeIndex = static_cast<unsigned>(mZombieType);
    if (aTypeIndex < static_cast<unsigned>(ZombieType::NUM_ZOMBIE_TYPES))
    {
        switch (mZombieType)
        {
        case ZombieType::ZOMBIE_FOOTBALL:
            aDeathAnimRate = 24.0f;
            break;
        case ZombieType::ZOMBIE_SNORKEL:
        case ZombieType::ZOMBIE_YETI:
            aDeathAnimRate = 14.0f;
            break;
        case ZombieType::ZOMBIE_DIGGER:
            aDeathAnimRate = 18.0f;
            break;
        case ZombieType::ZOMBIE_GARGANTUAR:
        case ZombieType::ZOMBIE_REDEYE_GARGANTUAR:
            kDeathAnimRateGargantuar(ownerNowNs, visualNowNs, animationNowNs, *this, aDeathAnimRate);
            break;
        case ZombieType::ZOMBIE_BOSS: {
            aDeathAnimRate = 18.0f;

            this->BossDie(ownerNowNs, visualNowNs, animationNowNs);
            Reanimation* aHeadReanim = Effects::ReanimationGet(mBoss->driver);

            aHeadReanim->PlayReanim(ReanimActions::ZombieBody::anim_death(aHeadReanim->mReanimationType), ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, aDeathAnimRate);
            break;
        }
        default:
            kDeathAnimRateRandom(ownerNowNs, visualNowNs, animationNowNs, *this, aDeathAnimRate);
            break;
        }
    }
    else
    {
        aDeathAnimRate = RandRangeFloat(24.0f, 30.0f);  // 原 else 支（哨兵越界等价）
    }

    int aDeathAnimHit = Rand(100);
    // GOTY 1073 retains the rare choking death: 0x543F09 tests Rand(100)==99,
    // 0x543F12 checks anim_superlongdeath, and 0x543F43 selects that track.
    // The shipped main.pak also retains its active frame range 292..428.
    // Keep the original eligibility checks; this is not a restored unused egg.
    bool aCanDoSuperLongDeath = Lawn::HasFinishedAdventure() || UI::board->mLevel > 5;
    if (const auto waterDeath = ReanimActions::BasicZombie::anim_waterdeath(aBodyReanim->mReanimationType);
        mInPool && waterDeath.Valid())
    {
        deathAction = waterDeath;
        ReanimIgnoreClipRect(ReanimTrackId::Zombie_duckytube, false);
    }
    else if (const auto longDeath = ReanimActions::BasicZombie::anim_superlongdeath(aBodyReanim->mReanimationType);
        aDeathAnimHit == 99 && longDeath.Valid() && aCanDoSuperLongDeath
             && mChilledEndTimeNs <= aStatusNowNs && UI::board->CountZombiesOnScreen() <= 5)
    {
        aDeathAnimRate = 14.0f;
        deathAction = longDeath;
    }
    else if (const auto alternateDeath = ReanimActions::BasicZombie::anim_death2(aBodyReanim->mReanimationType);
        aDeathAnimHit > 50 && alternateDeath.Valid())
    {
        deathAction = alternateDeath;
    }

    PlayZombieReanim(ownerNowNs, deathAction, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, aDeathAnimRate);
    SetBodyAppearance(ReanimLook::NoTongue);
}

//0x5335A0
void Zombie::DoDaisies(std::int64_t ownerNowNs)
{
    if (IsWalkingBackwards())
        return;

    if (UI::board->mPlantRow[mRow] == PlantRowType::PLANTROW_POOL)
        return;

    if (mZombieType == ZombieType::ZOMBIE_BOBSLED || mZombieType == ZombieType::ZOMBIE_ZAMBONI || mZombieType == ZombieType::ZOMBIE_CATAPULT)
        return;

    if (UI::board->StageHasRoof())
        return;

    float aOffsetX = 20.0f;
    float aOffsetY = 100.0f;
    if (mZombieType == ZombieType::ZOMBIE_FOOTBALL || mZombieType == ZombieType::ZOMBIE_DANCER || mZombieType == ZombieType::ZOMBIE_BACKUP_DANCER)
    {
        aOffsetX += 160.0f;
    }
    else if (mZombieType == ZombieType::ZOMBIE_POGO)
    {
        aOffsetY += 120.0f;
    }
    else if (mZombieType == ZombieType::ZOMBIE_BALLOON)
    {
        aOffsetY += 30.0f;
        aOffsetX += 110.0f;
    }
    if (UI::board->StageHasGraveStones())
    {
        aOffsetY += 15.0f;
    }

    auto aPlacement = BoardDrawPlacement::LawnRow(mRow, LawnApproachPosition::kDaisy);
    Effects::AddTodParticle((mX) + aOffsetX, (mY) + aOffsetY, aPlacement, ParticleEffect::PARTICLE_ZOMBIE_DAISIES, ownerNowNs);
}

namespace
{
// UpdateDeath 落体时刻表：-1=无落体物理（原首组/default），0=依播放动画
// 三选一（原普通头组，逻辑在表外），其余=每型常量。生成器解析原 switch 生成，
// 表值逐型 + 动画组块 token 对拍 0 差异（tools/rewrite_falltime_table.py）。
constexpr float kFallTimeNone = -1.0f;
constexpr float kFallTimeByAnim = 0.0f;
constexpr float kZombieFallTime[(int)ZombieType::NUM_ZOMBIE_TYPES] = {
    kFallTimeByAnim,  // 0 ZOMBIE_NORMAL
    kFallTimeByAnim,  // 1 ZOMBIE_FLAG
    kFallTimeByAnim,  // 2 ZOMBIE_TRAFFIC_CONE
    0.68f,  // 3 ZOMBIE_POLEVAULTER
    kFallTimeByAnim,  // 4 ZOMBIE_PAIL
    0.63f,  // 5 ZOMBIE_NEWSPAPER
    kFallTimeByAnim,  // 6 ZOMBIE_DOOR
    0.52f,  // 7 ZOMBIE_FOOTBALL
    0.83f,  // 8 ZOMBIE_DANCER
    0.83f,  // 9 ZOMBIE_BACKUP_DANCER
    kFallTimeByAnim,  // 10 ZOMBIE_DUCKY_TUBE
    kFallTimeNone,  // 11 ZOMBIE_SNORKEL
    kFallTimeNone,  // 12 ZOMBIE_ZAMBONI
    0.81f,  // 13 ZOMBIE_BOBSLED
    kFallTimeNone,  // 14 ZOMBIE_DOLPHIN_RIDER
    0.64f,  // 15 ZOMBIE_JACK_IN_THE_BOX
    0.68f,  // 16 ZOMBIE_BALLOON
    0.85f,  // 17 ZOMBIE_DIGGER
    0.84f,  // 18 ZOMBIE_POGO
    0.68f,  // 19 ZOMBIE_YETI
    kFallTimeNone,  // 20 ZOMBIE_BUNGEE
    0.62f,  // 21 ZOMBIE_LADDER
    kFallTimeNone,  // 22 ZOMBIE_CATAPULT
    0.86f,  // 23 ZOMBIE_GARGANTUAR
    kFallTimeNone,  // 24 ZOMBIE_IMP
    kFallTimeNone,  // 25 ZOMBIE_BOSS
    kFallTimeByAnim,  // 26 ZOMBIE_PEA_HEAD
    kFallTimeByAnim,  // 27 ZOMBIE_WALLNUT_HEAD
    kFallTimeByAnim,  // 28 ZOMBIE_JALAPENO_HEAD
    kFallTimeByAnim,  // 29 ZOMBIE_GATLING_HEAD
    kFallTimeByAnim,  // 30 ZOMBIE_SQUASH_HEAD
    kFallTimeByAnim,  // 31 ZOMBIE_TALLNUT_HEAD
    0.86f,  // 32 ZOMBIE_REDEYE_GARGANTUAR
};
}  // namespace

//0x5336B0
void Zombie::UpdateDeath(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim == nullptr)
    {
        DieNoLoot(ownerNowNs, visualNowNs, animationNowNs);
        return;
    }

    if (mZombieHeight == ZombieHeight::HEIGHT_FALLING)
    {
        UpdateZombieFalling(ownerNowNs);
    }
    if (mZombieType == ZombieType::ZOMBIE_GARGANTUAR || mZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR)
    {
        const auto events = aBodyReanim->EventsThisStep();
        if (events.Crossed(0.89f))
        {
            UI::board->mShakeCounter.Arm(UI::board->mBoardUiTimeNs, 12);
            UI::board->mShakeAmountX = 0;
            UI::board->mShakeAmountY = 3;
        }
        if (events.Crossed(0.98f))
        {
            UI::board->mShakeCounter.Arm(UI::board->mBoardUiTimeNs, 12);
            UI::board->mShakeAmountX = 0;
            UI::board->mShakeAmountY = 1;
        }
    }

    if (!mInPool)
    {
        float aFallTime = kFallTimeNone;
        const unsigned aTypeIndex = static_cast<unsigned>(mZombieType);
        if (aTypeIndex < static_cast<unsigned>(ZombieType::NUM_ZOMBIE_TYPES))
        {
            aFallTime = kZombieFallTime[aTypeIndex];
        }
        if (aFallTime == kFallTimeByAnim)
        {
            if (aBodyReanim->IsAnimPlaying(ReanimActions::BasicZombie::anim_superlongdeath(aBodyReanim->mReanimationType)))
            {
                aFallTime = 0.788f;
            }
            else if (aBodyReanim->IsAnimPlaying(ReanimActions::BasicZombie::anim_death2(aBodyReanim->mReanimationType)))
            {
                aFallTime = 0.71f;
            }
            else
            {
                aFallTime = 0.77f;
            }
        }


        if (aFallTime > 0 && aBodyReanim->ShouldTriggerTimedEvent(aFallTime))
        {
            Lawn::PlayFoley(FoleyType::FOLEY_ZOMBIE_FALLING);
            if (mZombieType == ZombieType::ZOMBIE_GARGANTUAR || mZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR)
            {
                Lawn::PlayFoley(FoleyType::FOLEY_THUMP);
            }

            if (UI::board->mDaisyMode)
            {
                DoDaisies(ownerNowNs);
            }
        }
    }

    if (((ZombieFlagsOf(mZombieType) & ZombieFlags::Boss) != 0))
    {
        // Each authored explosion has its own random position. Several crossed
        // points are distinct events, not one shared boolean sound cue.
        const auto events = aBodyReanim->EventsThisStep();
        for (const float aEventPhase : {0.1f, 0.12f, 0.15f, 0.19f, 0.2f,
            0.26f, 0.3f, 0.4f, 0.42f, 0.5f, 0.58f, 0.61f, 0.71f})
        {
            if (const auto explosionNs = SpawnCueTimeNs(*this, events, aEventPhase))
            {
                float aExplosionPosX = RandRangeFloat(600.0f, 750.0f);
                float aExplosionPosY = RandRangeFloat(50.0f, 300.0f);
                Effects::AddTodParticle(aExplosionPosX, aExplosionPosY, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ParticleEffect::PARTICLE_BOSS_EXPLOSION, *explosionNs);
                Lawn::PlayFoley(FoleyType::FOLEY_BOSS_EXPLOSION_SMALL);
            }
        }

        Reanimation* aHeadReanim = Effects::ReanimationTryToGet(mBoss->driver);
        if (events.Crossed(0.93f))
        {
            UI::board->mShakeCounter.Arm(UI::board->mBoardUiTimeNs, 12);
            UI::board->mShakeAmountX = 1;
            UI::board->mShakeAmountY = 2;
            Lawn::PlayFoley(FoleyType::FOLEY_BOSS_EXPLOSION_SMALL);
            Lawn::PlayFoley(FoleyType::FOLEY_THUMP);
        }

        if (events.Crossed(0.99f))
        {

            aHeadReanim->PlayReanim(ReanimActions::Zombie_Boss_driver::anim_flag, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 30.0f);
        }

        if (aHeadReanim->IsAnimPlaying(ReanimActions::Zombie_Boss_driver::anim_flag) && aHeadReanim->mLoopCount > 0)
        {

            aHeadReanim->PlayReanim(ReanimActions::Zombie_Boss_driver::anim_flag_loop, ReanimLoopType::REANIM_LOOP, 200ms, 17.0f);
        }

        if (aBodyReanim->mLoopCount > 0)
        {
            const auto endNs = mPhaseCounter.mEndNs > 0 ? std::min(mPhaseCounter.mEndNs, ownerNowNs) : ownerNowNs;
            DropLoot(endNs);
        }
    }

    if (mZombieType == ZombieType::ZOMBIE_ZAMBONI && mPhaseCounter.mEndNs > 0)
    {
        if (mPhaseCounter.Due(ownerNowNs))
        {
            const auto blastNs = ScheduledTimeNs(ownerNowNs, mPhaseCounter.mEndNs);
            aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
            if (aBodyReanim->IsActionShowing(ReanimActions::Zombie_zamboni::anim_wheelie2))
            {
                Effects::AddTodParticle((mX) + 80.0f, (mY) + 60.0f, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_ZAMBONI_EXPLOSION2, blastNs);
            }
            else
            {
                Effects::AddTodParticle((mX) + 80.0f, (mY) + 60.0f, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_ZAMBONI_EXPLOSION, blastNs);
            }

            DieWithLoot(blastNs, visualNowNs, animationNowNs);
            Lawn::PlayFoley(FoleyType::FOLEY_EXPLOSION);
        }
    }
    else if (mZombieType == ZombieType::ZOMBIE_CATAPULT)
    {
        if (mPhaseCounter.Due(ownerNowNs))
        {
            const auto blastNs = ScheduledTimeNs(ownerNowNs, mPhaseCounter.mEndNs);
            Effects::AddTodParticle((mX) + 80.0f, (mY) + 60.0f, DrawPlacement().Shifted(1), ParticleEffect::PARTICLE_CATAPULT_EXPLOSION, blastNs);
            DieWithLoot(blastNs, visualNowNs, animationNowNs);
            Lawn::PlayFoley(FoleyType::FOLEY_EXPLOSION);
        }
    }
    else if (mFadeEndTimeNs == -1 && aBodyReanim->mLoopCount > 0 && mZombieType != ZombieType::ZOMBIE_BOSS)
    {
        mFadeEndTimeNs = aStatusNowNs + static_cast<std::int64_t>(mInPool ? 10 : 100) * 10'000'000;
    }
}

//0x533F10
void Zombie::UpdateMowered(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    Reanimation* aMoweredReanim = Effects::ReanimationTryToGet(mMoweredReanimID);
    if (aMoweredReanim == nullptr || aMoweredReanim->mLoopCount > 0)
    {
        DropHead(ownerNowNs, 0U);
        DropArm(ownerNowNs, 0U);
        DieWithLoot(ownerNowNs, visualNowNs, animationNowNs);
    }
}

//0x533F70
bool Zombie::HasShadow()
{
    if (mZombiePhase == ZombiePhase::PHASE_ZOMBIE_DYING ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_RISING ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING_PAUSE_WITHOUT_AXE ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_RISE_WITHOUT_AXE ||
        mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING ||
        mZombiePhase == ZombiePhase::PHASE_RISING_FROM_GRAVE ||
        mZombiePhase == ZombiePhase::PHASE_DANCER_RISING ||
        mZombiePhase == ZombiePhase::PHASE_BOBSLED_BOARDING ||
        mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_IN_VAULT ||
        mZombiePhase == ZombiePhase::PHASE_DOLPHIN_INTO_POOL ||
        mZombiePhase == ZombiePhase::PHASE_SNORKEL_INTO_POOL)
        return false;

    if (mZombieType == ZombieType::ZOMBIE_ZAMBONI ||
        mZombieType == ZombieType::ZOMBIE_CATAPULT ||
        ((ZombieFlagsOf(mZombieType) & ZombieFlags::Boss) != 0))
        return false;

    if (mZombieType == ZombieType::ZOMBIE_BUNGEE)
    {
        if (!IsOnBoard() || mBungee.mHitUmbrella)
        {
            return false;
        }
    }

    if (mZombieHeight == ZombieHeight::HEIGHT_DRAGGED_UNDER ||
        mZombieHeight == ZombieHeight::HEIGHT_IN_TO_CHIMNEY ||
        mZombieHeight == ZombieHeight::HEIGHT_GETTING_BUNGEE_DROPPED)
        return false;

    if (mInPool)
        return false;

    // 1073 excludes swimming aquarium actors before building shadow draw items.
    // UI/cutscene preview actors still follow the normal shadow rules.
    if (IsOnBoard() && Lawn::gameMode == GameMode::GAMEMODE_MINIGAME_ZOMBIQUARIUM)
        return false;

    return Lawn::gameMode != GameMode::GAMEMODE_MINIGAME_INVISIGHOUL || mFromWave == Zombie::ZOMBIE_WAVE_UI;
}

namespace
{
// 胜利剪裁表（手工生成；0 = 无 case 背景不剪裁=原 default；-220 行高度用
// 187（ROOF/BOSS），其余 BOARD_HEIGHT）
constexpr int kZombiesWonClip[7] = {
    -123,  // 0 BACKGROUND_1_DAY
    -123,  // 1 BACKGROUND_2_NIGHT
    -172,  // 2 BACKGROUND_3_POOL
    -172,  // 3 BACKGROUND_4_FOG
    -220,  // 4 BACKGROUND_5_ROOF
    -220,  // 5 BACKGROUND_6_BOSS
    0,     // 6 MUSHROOM_GARDEN（原 default）
};
static_assert(sizeof(kZombiesWonClip) / sizeof(kZombiesWonClip[0]) == 7 &&
    kZombiesWonClip[0] == -123 && kZombiesWonClip[5] == -220, "胜利剪裁表锚点");
}  // namespace

//0x534040
bool Zombie::SetupDrawZombieWon(Graphics* g)
{
    if (mFromWave != Zombie::ZOMBIE_WAVE_WINNER)
        return true;

    if (!UI::board->mCutScene->ShowZombieWalking())
        return false;

    // B 形态 -> 常量表（下方 kZombiesWonClip，BackgroundType 直下标 0..6；
    // 无 case 背景 = 0 不剪裁 = 原 default）
    if (static_cast<unsigned>(UI::board->mBackground) < 7 && kZombiesWonClip[(int)UI::board->mBackground] != 0)
    {
        const int aClipX = kZombiesWonClip[(int)UI::board->mBackground];
        g->ClipRect(aClipX - (mX), -(mY), BOARD_WIDTH, aClipX == -220 ? 187 : BOARD_HEIGHT);
    }

    return true;
}

//0x5340C0
void ActorVisuals::AdjustZombieShadow(ZombieType mZombieType, bool backwards, ReanimationID body,
                                      float& aShadowOffsetX, float& aShadowOffsetY, float& aScale)
{
    // B 形态 -> 常量表 kZombieShadowRows（原 11 支链合并；行序 = ZombieType
    // 枚举序 0..32 = NUM_ZOMBIE_TYPES；GARGANTUAR/REDEYE 共体同值填两槽；
    // mScaleMul = 0 槽 = 无行 → 原 reanim 二分 fallback；FOOTBALL 支含
    // aScale 公式，特例表外）。
    static constexpr struct { float mFwdX; float mBackX; float mOffY; float mScaleMul; } kZombieShadowRows[(int)ZombieType::NUM_ZOMBIE_TYPES] = {
        { 0, 0, 0, 0 },        // 0 ZOMBIE_NORMAL（无行）
        { 0, 0, 0, 0 },        // 1 ZOMBIE_FLAG（无行）
        { 0, 0, 0, 0 },        // 2 ZOMBIE_TRAFFIC_CONE（无行）
        { 36.0f, -5.0f, 11.0f, 1.0f },   // 3 ZOMBIE_POLEVAULTER
        { 0, 0, 0, 0 },        // 4 ZOMBIE_PAIL（无行）
        { 29.0f, 5.0f, 0.0f, 1.0f },     // 5 ZOMBIE_NEWSPAPER
        { 0, 0, 0, 0 },        // 6 ZOMBIE_DOOR（无行）
        { 0, 0, 0, 0 },        // 7 ZOMBIE_FOOTBALL（特例表外，槽位不可达）
        { 0, 0, 0, 0 },        // 8 ZOMBIE_DANCER（无行）
        { 0, 0, 0, 0 },        // 9 ZOMBIE_BACKUP_DANCER（无行）
        { 0, 0, 0, 0 },        // 10 ZOMBIE_DUCKY_TUBE（无行）
        { 35.0f, -2.0f, 5.0f, 1.0f },    // 11 ZOMBIE_SNORKEL
        { 0, 0, 0, 0 },        // 12 ZOMBIE_ZAMBONI（无行）
        { 20.0f, 13.0f, 13.0f, 1.0f },   // 13 ZOMBIE_BOBSLED
        { 19.0f, 15.0f, 11.0f, 1.0f },   // 14 ZOMBIE_DOLPHIN_RIDER
        { 0, 0, 0, 0 },        // 15 ZOMBIE_JACK_IN_THE_BOX（无行）
        { 0, 0, 0, 0 },        // 16 ZOMBIE_BALLOON（无行）
        { 17.0f, 14.0f, 5.0f, 1.0f },    // 17 ZOMBIE_DIGGER
        { 0, 0, 0, 0 },        // 18 ZOMBIE_POGO（无行）
        { 3.0f, 20.0f, 20.0f, 1.0f },    // 19 ZOMBIE_YETI（原链前进 +3、后退 +20）
        { 0, 0, 0, 0 },        // 20 ZOMBIE_BUNGEE（无行）
        { 0, 0, 0, 0 },        // 21 ZOMBIE_LADDER（无行）
        { 0, 0, 0, 0 },        // 22 ZOMBIE_CATAPULT（无行）
        { 27.0f, 27.0f, 7.0f, 1.5f },    // 23 ZOMBIE_GARGANTUAR（原链无前进/后退之分，共值）
        { 25.0f, 13.0f, 7.0f, 0.6f },    // 24 ZOMBIE_IMP
        { 0, 0, 0, 0 },        // 25 ZOMBIE_BOSS（无行）
        { 0, 0, 0, 0 },        // 26 ZOMBIE_PEA_HEAD（无行）
        { 0, 0, 0, 0 },        // 27 ZOMBIE_WALLNUT_HEAD（无行）
        { 0, 0, 0, 0 },        // 28 ZOMBIE_JALAPENO_HEAD（无行）
        { 0, 0, 0, 0 },        // 29 ZOMBIE_GATLING_HEAD（无行）
        { 0, 0, 0, 0 },        // 30 ZOMBIE_SQUASH_HEAD（无行）
        { 0, 0, 0, 0 },        // 31 ZOMBIE_TALLNUT_HEAD（无行）
        { 27.0f, 27.0f, 7.0f, 1.5f },    // 32 ZOMBIE_REDEYE_GARGANTUAR（共体）
    };

    if (mZombieType == ZombieType::ZOMBIE_FOOTBALL)
    {
        if (backwards)
        {
            aShadowOffsetX -= 11.0f * aScale;
        }
        else
        {
            aShadowOffsetX += 20.0f + 21.0f * aScale;
        }
        aShadowOffsetY += 16.0f;
    }
    else if ((unsigned)mZombieType < sizeof(kZombieShadowRows) / sizeof(kZombieShadowRows[0]) &&
        kZombieShadowRows[(int)mZombieType].mScaleMul != 0.0f)
    {
        const auto& aRow = kZombieShadowRows[(int)mZombieType];
        aShadowOffsetX += backwards ? aRow.mBackX : aRow.mFwdX;
        aShadowOffsetY += aRow.mOffY;
        aScale *= aRow.mScaleMul;
    }
    else if (Effects::animations->Find(body))
    {
        if (backwards)
        {
            aShadowOffsetX += 11.0f;
        }
        else
        {
            aShadowOffsetX += 23.0f;
        }
    }
    else
    {
        if (backwards)
        {
            aShadowOffsetX -= 2.0f;
        }
        else
        {
            aShadowOffsetX += 35.f;
        }
    }
}

void Zombie::DrawShadow(Graphics* g)
{
    ZombieDrawPosition aDrawPos;
    GetDrawPos(aDrawPos);
    if (Lawn::gameScene == GameScenes::SCENE_ZOMBIES_WON && !SetupDrawZombieWon(g))
        return;

    int aShadowType = 0;
    float aShadowOffsetX = aDrawPos.mImageOffsetX;
    float aShadowOffsetY = aDrawPos.mImageOffsetY + aDrawPos.mBodyY;
    float aScale = mScaleZombie;
    aShadowOffsetX += mScaleZombie * 20.0f - 20.0f;
    if (IsOnBoard() && UI::board->StageIsNight())
    {
        aShadowType = 1;
    }

    ActorVisuals::AdjustZombieShadow(mZombieType, IsWalkingBackwards(), mBodyReanimID,
                                     aShadowOffsetX, aShadowOffsetY, aScale);

    if (mZombieType == ZombieType::ZOMBIE_NEWSPAPER)
    {
        aShadowOffsetY += 4.0f;
    }
    else if (mZombieType == ZombieType::ZOMBIE_BALLOON)
    {
        aShadowOffsetY += 13.0f;
    }
    else if (mZombieType == ZombieType::ZOMBIE_BUNGEE)
    {
        aShadowOffsetX -= 12.0f;
        aScale = TodAnimateCurveFloat(BUNGEE_ZOMBIE_HEIGHT - 1000, 100, mAltitude, 0.1f, 1.5f, Curves::Linear);
    }

    if (mZombieHeight == ZombieHeight::HEIGHT_UP_LADDER || mZombieHeight == ZombieHeight::HEIGHT_FALLING ||
        mZombiePhase == ZombiePhase::PHASE_IMP_GETTING_THROWN || mZombieType == ZombieType::ZOMBIE_BUNGEE || IsBouncingPogo() || IsFlying())
    {
        aShadowOffsetY += mAltitude;
        if (mOnHighGround)
        {
            aShadowOffsetY -= HIGH_GROUND_HEIGHT;
        }
    }

    if (mInPool)
    {
        TodDrawImageCenterScaledF(g, IMAGE_WHITEWATER_SHADOW, aShadowOffsetX, aShadowOffsetY + 67.0f, aScale, aScale);
    }
    else
    {
        (aShadowType == 0 ? ReanimSprites::PlantShadow : ReanimSprites::PlantShadow2).DrawCenterScaled(g, aShadowOffsetX, aShadowOffsetY + 92.0f, aScale, aScale);
    }

    g->ClearClipRect();
}

void Zombie::GetHeadPosition(float& x, float& y)
{
    auto track = ReanimTrackId::anim_head1;
    if (mZombiePhase == ZombiePhase::PHASE_NEWSPAPER_MADDENING)
        track = ReanimTrackId::anim_head_look;
    else if (mZombieType == ZombieType::ZOMBIE_CATAPULT)
        track = ReanimTrackId::Zombie_catapult_driver_head;

    GetTrackPosition(track, x, y);
}

//0x5345F0
// GOTY @Patoke: 0x54505E
void Zombie::GetTrackPosition(ReanimTrackId theTrackId, float& thePosX, float& thePosY)
{
    Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim == nullptr)
    {
        thePosX = (mX);
        thePosY = (mY);
        return;
    }

    int aTrackIndex = aBodyReanim->FindTrackIndex(theTrackId);
    SexyTransform2D aMatrix;
    aBodyReanim->GetTrackMatrix(aTrackIndex, aMatrix);
    thePosX = aMatrix.m02 + (mX);
    thePosY = aMatrix.m12 + (mY);
}

//0x534680
bool Zombie::IsFlying()
{
    // 2026-10-04 基准否决 CanFly 位前置过滤（tools/bench_phase_query.cpp，
    // MSVC x64 /O2 N=2M min-of-5 三轮稳定）：比较链被编译器并为区间判定
    // （p==60||61 → sub/cmp/setbe 三指令），标志字查表反多一次依赖加载
    //（0.89 → 1.17ns，+32%，超 10% 回退线）。整数相位比较已是最优形态。
    return mZombiePhase == ZombiePhase::PHASE_BALLOON_FLYING || mZombiePhase == ZombiePhase::PHASE_BALLOON_POPPING;
}

//0x5346A0
int Zombie::GetBobsledPosition()
{
    if (mZombieType != ZombieType::ZOMBIE_BOBSLED)
    {
        return -1;
    }

    if (mRelatedZombieID == ZombieID::ZOMBIEID_NULL && mFollowerZombieID[0] == ZombieID::ZOMBIEID_NULL)
    {
        return -1;
    }

    if (mRelatedZombieID == ZombieID::ZOMBIEID_NULL)
    {
        return 0;
    }

    ZombieID anId = UI::board->ZombieGetID(this);
    Zombie* aLeaderZombie = UI::board->ZombieGet(mRelatedZombieID);
    for (int i = 0; i < NUM_BOBSLED_FOLLOWERS; i++)
    {
        if (aLeaderZombie->mFollowerZombieID[i] == anId)
        {
            return i + 1;
        }
    }

    TOD_ASSERT(false);

	return -1;
}

bool Zombie::IsBobsledTeamWithSled()
{
    return GetBobsledPosition() != -1;
}

//0x534700
bool Zombie::IsDeadOrDying()
{
    return
        IsDead() ||
        mZombiePhase == ZombiePhase::PHASE_ZOMBIE_DYING ||
        mZombiePhase == ZombiePhase::PHASE_ZOMBIE_BURNED ||
        mZombiePhase == ZombiePhase::PHASE_ZOMBIE_MOWERED;
}

//0x534730
void Zombie::UpdateZombieChimney()
{
    if (UI::board->mBackground == BackgroundType::BACKGROUND_5_ROOF || UI::board->mBackground == BackgroundType::BACKGROUND_6_BOSS)
    {
        mAltitude = TodAnimateCurveNs(4'000'000'000LL, 5'000'000'000LL, UI::board->mCutScene->mCutsceneTimeNs, 200, 0, Curves::EaseIn);
    }
}

//0x534780
void Zombie::WalkIntoHouse(std::int64_t ownerNowNs)
{
    AttachmentParticleTypeDie(mAttachmentID, ParticleEffect::PARTICLE_ZAMBONI_SMOKE);
    const auto visualNow = Effects::animations->mVisualTimeNs;
    if (auto* body = Effects::ReanimationTryToGet(mBodyReanimID))
        body->RebaseTime(visualNow);
    if (mZombieType == ZOMBIE_BOSS)
    {
        for (auto id : {mBoss->driver, mBoss->mBossFireBallReanimID})
            if (auto* animation = Effects::ReanimationTryToGet(id))
                animation->RebaseTime(visualNow);
    }
    else if (auto* head = ZombotanyHead())
        head->RebaseTime(visualNow);
    mFromWave = Zombie::ZOMBIE_WAVE_WINNER;
    mSceneDrawSlot = ZombieSceneDrawSlot::None;
    ReanimReenableClipping();

    if (mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT)
    {
        mZombiePhase = ZombiePhase::PHASE_POLEVAULTER_POST_VAULT;
        StartWalkAnim(ownerNowNs, 0ms);
    }

    if (UI::board->mBackground == BackgroundType::BACKGROUND_1_DAY || UI::board->mBackground == BackgroundType::BACKGROUND_2_NIGHT ||
        UI::board->mBackground == BackgroundType::BACKGROUND_3_POOL || UI::board->mBackground == BackgroundType::BACKGROUND_4_FOG)
    {
        mY = (290.0f);
        mSceneDrawSlot = ZombieSceneDrawSlot::HouseEntrance;

        if (mZombieType == ZombieType::ZOMBIE_GARGANTUAR || mZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR)
        {
            mY += (30.0f);
        }
        else if (mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT)
        {
            { mX += (35.0f); mRootBindingGeneration = 0; }
        }
        else if (mZombieType == ZombieType::ZOMBIE_ZAMBONI)
        {
            mY += (15.0f);
        }

        if (UI::board->StageHasPool())
        {
            if (mZombieType == ZombieType::ZOMBIE_FOOTBALL)
            {
                { mX -= (10.0f); mRootBindingGeneration = 0; }
            }
            else
            {
                { mX -= (80.0f); mRootBindingGeneration = 0; }
            }
        }
    }
    else if (UI::board->mBackground == BackgroundType::BACKGROUND_5_ROOF || UI::board->mBackground == BackgroundType::BACKGROUND_6_BOSS)
    {
        { mX = (-180.0f); mRootBindingGeneration = 0; }
        mY = (250.0f);
        mZombieHeight = ZombieHeight::HEIGHT_IN_TO_CHIMNEY;
        mSceneDrawSlot = ZombieSceneDrawSlot::Chimney;

        if (mZombieType == ZombieType::ZOMBIE_GARGANTUAR || mZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR)
        {
            mY += (5.0f);
        }
        else if (mZombieType == ZombieType::ZOMBIE_FOOTBALL)
        {
            { mX -= (14.0f); mRootBindingGeneration = 0; }
        }
        else if (mZombieType == ZombieType::ZOMBIE_ZAMBONI)
        {
            { mX -= (28.0f); mRootBindingGeneration = 0; }
        }

        Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
        if (aBodyReanim && ReanimActions::Common::anim_idle(aBodyReanim->mReanimationType).Valid() && mZombieType != ZombieType::ZOMBIE_POLEVAULTER)
        {
            PlayZombieReanim(ownerNowNs, ReanimActions::Common::anim_idle(aBodyReanim->mReanimationType), ReanimLoopType::REANIM_LOOP, 0ms, 15.0f);
        }
    }
    UI::board->RefreshZombieSpecialDraw(*this);
}

//0x534920
void Zombie::BossPlayIdle(std::int64_t ownerNowNs)
{
    mZombiePhase = ZombiePhase::PHASE_BOSS_IDLE;
    mPhaseCounter.Arm(ImmobilizedUntil(ownerNowNs), RandRangeInt(100, 200));
    PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_boss::anim_idle, ReanimLoopType::REANIM_LOOP, 0ms, 6.0f);
}

//0x534960
void Zombie::DrawBossFireBall(Graphics* g)
{
    g->TranslateF(-mX, -mY);

    Reanimation* aFireBallReanim = Effects::ReanimationTryToGet(mBoss->mBossFireBallReanimID);
    if (aFireBallReanim)
    {
        const bool fire = aFireBallReanim->mReanimationType == REANIM_BOSS_FIREBALL;
        const auto& body = fire ? ReanimRanges::Zombie_boss_fireball::Body : ReanimRanges::Zombie_boss_iceball::Body;
        const auto& glow = fire ? ReanimRanges::Zombie_boss_fireball::Glow : ReanimRanges::Zombie_boss_iceball::Glow;
        aFireBallReanim->DrawRanges(g, body);
        g->mDrawMode = Graphics::DRAWMODE_ADDITIVE;
        aFireBallReanim->DrawRanges(g, glow);
        g->mDrawMode = Graphics::DRAWMODE_NORMAL;
    }
}

//0x5349E0
void Zombie::DrawBossBackArm(std::int64_t ownerNowNs, Graphics* g, const ZombieDrawPosition& theDrawPos)
{
    float aImageOffsetX = 0.0f;
    float aImageOffsetY = 0.0f;
    if (mZombiePhase == PHASE_BOSS_DROP_RV)
    {
        aImageOffsetY = (mBoss->mTargetRow - 1) * 85.0f - mBoss->mTargetCol * 20.0f;
        aImageOffsetX = mBoss->mTargetCol * 80.0f;
    }
    else if (mZombiePhase == PHASE_BOSS_BUNGEES_ENTER || mZombiePhase == PHASE_BOSS_BUNGEES_DROP || mZombiePhase == PHASE_BOSS_BUNGEES_LEAVE)
    {
        aImageOffsetX = mBoss->mTargetCol * 80.0f - 23.0f;
    }

    Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
    const float aOriginalX = aBodyReanim->mOverlayMatrix.m02;
    const float aOriginalY = aBodyReanim->mOverlayMatrix.m12;
    aBodyReanim->mOverlayMatrix.m02 = aOriginalX + aImageOffsetX;
    aBodyReanim->mOverlayMatrix.m12 = aOriginalY + aImageOffsetY;
    DrawReanim(ownerNowNs, g, theDrawPos, ReanimRanges::Zombie_boss::BackArm);
    // Other parts of the boss share this matrix. Subtraction cannot recover the
    // fractional translation lost while adding an attack offset.
    aBodyReanim->mOverlayMatrix.m02 = aOriginalX;
    aBodyReanim->mOverlayMatrix.m12 = aOriginalY;
}

//0x534AC0
void Zombie::BossRVAttack(std::int64_t ownerNowNs)
{
    RemoveColdEffects(ownerNowNs);
    mZombiePhase = ZombiePhase::PHASE_BOSS_DROP_RV;
#ifdef DO_FIX_BUGS
    mBoss->mTargetRow = RandRangeInt(0, UI::board->StageHas6Rows() ? 4 : 3);  // 泳池僵王兼容
#else
    mBoss->mTargetRow = RandRangeInt(0, 3);
#endif
    mBoss->mTargetCol = RandRangeInt(0, 2);

    PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_boss::anim_RV_1, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 16.0f);
    Lawn::PlayFoley(FoleyType::FOLEY_HYDRAULIC_SHORT);
}

//0x534B90
void Zombie::BossRVLanding(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    UI::board->SquishPlantArea(mBoss->mTargetRow, mBoss->mTargetCol, mBoss->mTargetCol + 2,
        ownerNowNs, visualNowNs, animationNowNs);

    UI::board->mShakeCounter.Arm(UI::board->mBoardUiTimeNs, 12);
    UI::board->mShakeAmountX = 1;
    UI::board->mShakeAmountY = 2;
    Lawn::PlaySample(SOUND_RVTHROW);

    mSummonCounter.Arm(ImmobilizedUntil(ownerNowNs), 500);
    mBoss->mBossHeadCounter.Arm(ImmobilizedUntil(ownerNowNs), 5000);
    if (mBoss->mBossMode >= 1)
    {
        mBoss->mBossStompCounter.Arm(ImmobilizedUntil(ownerNowNs), 4000);
    }
    if (mBoss->mBossMode >= 2)
    {
        mBoss->mBossBungeeCounter.Arm(ImmobilizedUntil(ownerNowNs), 6500);
    }
}

namespace
{
constexpr ReanimAction kBossSpawnActions[5] = {
    ReanimActions::Zombie_boss::anim_spawn_1,
    ReanimActions::Zombie_boss::anim_spawn_2,
    ReanimActions::Zombie_boss::anim_spawn_3,
    ReanimActions::Zombie_boss::anim_spawn_4,
    ReanimActions::Zombie_boss::anim_spawn_5,
};
constexpr ReanimAction kBossHeadActions[5] = {
    ReanimActions::Zombie_boss::anim_head_attack_1,
    ReanimActions::Zombie_boss::anim_head_attack_2,
    ReanimActions::Zombie_boss::anim_head_attack_3,
    ReanimActions::Zombie_boss::anim_head_attack_4,
    ReanimActions::Zombie_boss::anim_head_attack_5,
};
}  // namespace

//0x534C70
void Zombie::BossSpawnAttack(std::int64_t ownerNowNs)
{
    RemoveColdEffects(ownerNowNs);
    mZombiePhase = ZombiePhase::PHASE_BOSS_SPAWNING;
    if (mBoss->mBossMode == 0)
    {
        mSummonCounter.Arm(ImmobilizedUntil(ownerNowNs), RandRangeInt(450, 550));
    }
    else if (mBoss->mBossMode == 1)
    {
        mSummonCounter.Arm(ImmobilizedUntil(ownerNowNs), RandRangeInt(350, 450));
    }
    else if (mBoss->mBossMode == 2)
    {
        mSummonCounter.Arm(ImmobilizedUntil(ownerNowNs), RandRangeInt(150, 250));
    }

    mBoss->mTargetRow = UI::board->PickRowForNewZombie(ZombieType::ZOMBIE_NORMAL);

    // B 形态 -> 常量表 kBossSpawnActions[5]（见函数前 namespace）：整型直下标；
    // default（DO_FIX_BUGS 回退/断言）保留表外。
    ReanimAction aTrackName{};  // 显式零初始化（clang -Wsometimes-uninitialized：else 分支 TOD_ASSERT(false) 后不可达但编译器仍告警）
    if (static_cast<unsigned>(mBoss->mTargetRow) < 5)
    {
        aTrackName = kBossSpawnActions[mBoss->mTargetRow];
    }
    else
    {
#ifdef DO_FIX_BUGS
        aTrackName = ReanimActions::Zombie_boss::anim_spawn_5;  // 泳池场景放僵尸崩溃的一种妥协的修复方式（不修改动画时）
#else
        TOD_ASSERT(false);
#endif
    }
    PlayZombieReanim(ownerNowNs, aTrackName, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 12.0f);
    Lawn::PlayFoley(FoleyType::FOLEY_HYDRAULIC_SHORT);
}

//0x534DC0
void Zombie::BossSpawnContact(std::int64_t ownerNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    ZombieType aZombieType;
    if (aStatusNowNs-mBirthTimeNs < 35000000000LL)
    {
        aZombieType = ZombieType::ZOMBIE_NORMAL;
    }
    else if (aStatusNowNs-mBirthTimeNs < 80000000000LL)
    {
        aZombieType = ZombieType::ZOMBIE_TRAFFIC_CONE;
    }
    else if (aStatusNowNs-mBirthTimeNs < 125000000000LL)
    {
        aZombieType = ZombieType::ZOMBIE_PAIL;
    }
    else
    {
        int aZombieTypeCount = LENGTH(gBossZombieList);
        if (mBoss->mTargetRow == 0)
        {
            TOD_ASSERT(gBossZombieList[aZombieTypeCount - 1] == ZombieType::ZOMBIE_GARGANTUAR);
            aZombieTypeCount--;
        }

        aZombieType = TodPickFromArray(gBossZombieList, aZombieTypeCount);
    }

    Zombie* aZombie = UI::board->AddZombieInRow(aZombieType, mBoss->mTargetRow, 0, ownerNowNs);
    if (!aZombie) return;
    { aZombie->mX = (600.0f); aZombie->mRootBindingGeneration = 0; }
}

//0x534E30
void Zombie::BossStompAttack(std::int64_t ownerNowNs)
{
    RemoveColdEffects(ownerNowNs);
    mZombiePhase = ZombiePhase::PHASE_BOSS_STOMPING;
    mBoss->mBossStompCounter.Arm(ImmobilizedUntil(ownerNowNs), RandRangeInt(5500, 6500));

    int aRowsCount = 0;
    int aRowArray[4];
    for (int i = 0; i < 4; i++)
    {
        if (BossCanStompRow(i))
        {
            aRowArray[aRowsCount] = i;
            aRowsCount++;
        }
    }

    if (aRowsCount == 0)
        return;

    mBoss->mTargetRow = TodPickFromArray(aRowArray, aRowsCount);

    // 踩踏行->轨道直下标表（段表化战役 2026-10-07）：mBoss->mTargetRow 源自
    // TodPickFromArray 于 BossCanStompRow 行号集（i=0..3），值域封闭。
    // 原 default: TOD_ASSERT 纯防御；release 下原为未初始化 aTrackName
    // 传入（UB），表化后越界守卫安全跳过踩踏动画——foley 播放位置在
    // 表外逐字保留（原 switch 后无条件执行）。
    static constexpr ReanimAction kBossStompTracks[4] = {
        ReanimActions::Zombie_boss::anim_stomp_1,  // 0
        ReanimActions::Zombie_boss::anim_stomp_2,  // 1
        ReanimActions::Zombie_boss::anim_stomp_3,  // 2
        ReanimActions::Zombie_boss::anim_stomp_4,  // 3
    };
    static_assert(sizeof(kBossStompTracks) / sizeof(kBossStompTracks[0]) == 4,
        "踩踏轨道槽位须与目标行值域同步");
    if ((unsigned)mBoss->mTargetRow < 4)
    {
        PlayZombieReanim(ownerNowNs, kBossStompTracks[mBoss->mTargetRow], ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 12.0f);
    }
    Lawn::PlayFoley(FoleyType::FOLEY_HYDRAULIC_SHORT);
}

//0x534F60
bool Zombie::BossCanStompRow(int theRow)
{
    const auto canStomp = [](Plant*) { return true; };
    return AnyGroundPlant(*UI::board, theRow, 5, canStomp) ||
           AnyGroundPlant(*UI::board, theRow + 1, 5, canStomp);
}

//0x534FF0
void Zombie::BossStompContact(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    UI::board->SquishPlantArea(mBoss->mTargetRow, 5, INT_MAX,
        ownerNowNs, visualNowNs, animationNowNs);

    UI::board->mShakeCounter.Arm(UI::board->mBoardUiTimeNs, 12);
    UI::board->mShakeAmountX = 1;
    UI::board->mShakeAmountY = 4;
    Lawn::PlayFoley(FoleyType::FOLEY_THUMP);
}

//0x5350C0
void Zombie::BossBungeeAttack(std::int64_t ownerNowNs)
{
    RemoveColdEffects(ownerNowNs);
    mZombiePhase = ZombiePhase::PHASE_BOSS_BUNGEES_ENTER;
    mBoss->mBossBungeeCounter.Arm(ImmobilizedUntil(ownerNowNs), RandRangeInt(4000, 5000));
    mBoss->mTargetCol = RandRangeInt(0, 2);

    PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_boss::anim_bungee_1_enter, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 12.0f);
    Lawn::PlayFoley(FoleyType::FOLEY_HYDRAULIC_SHORT);
    Lawn::PlayFoley(FoleyType::FOLEY_BUNGEE_SCREAM);
}

//0x5351F0
void Zombie::BossBungeeSpawn(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    mZombiePhase = ZombiePhase::PHASE_BOSS_BUNGEES_DROP;

    for (int i = 0; i < NUM_BOSS_BUNGEES; i++)
    {
        Zombie* aZombie = UI::board->AddZombieInRow(ZombieType::ZOMBIE_BUNGEE, 0, 0, ownerNowNs);
        if (!aZombie)
        {
            mBoss->mFollowerZombieID[i] = ZOMBIEID_NULL;
            continue;
        }
        aZombie->PickBungeeZombieTarget(ownerNowNs, visualNowNs, animationNowNs, mBoss->mTargetCol + i);
        aZombie->mAltitude = (aZombie->mY) - 30.0f;
        mBoss->mFollowerZombieID[i] = UI::board->ZombieGetID(aZombie);
    }
}

//0x5352B0
void Zombie::BossBungeeLeave(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    mZombiePhase = ZombiePhase::PHASE_BOSS_BUNGEES_LEAVE;

    for (int i = 0; i < NUM_BOSS_BUNGEES; i++)
    {
        Zombie* aZombie = UI::board->ZombieTryToGet(mBoss->mFollowerZombieID[i]);
        if (aZombie && aZombie->mButteredEndTimeNs > aStatusNowNs)
        {
            aZombie->DieWithLoot(ownerNowNs, visualNowNs, animationNowNs);
        }
    }

    PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_boss::anim_bungee_1_leave, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 18.0f);
}

//0x535340
bool Zombie::BossAreBungeesDone()
{
    int aBungeesRemaining = 0;
    for (int i = 0; i < NUM_BOSS_BUNGEES; i++)
    {
        Zombie* aZombie = UI::board->ZombieTryToGet(mBoss->mFollowerZombieID[i]);
        if (aZombie)
        {
            if (aZombie->mZombiePhase == ZombiePhase::PHASE_BUNGEE_RISING)
            {
                return true;
            }
            aBungeesRemaining++;
        }
    }

    return aBungeesRemaining == 0;
}

//0x5353A0
void Zombie::BossHeadAttack(std::int64_t ownerNowNs)
{
    mZombiePhase = ZombiePhase::PHASE_BOSS_HEAD_ENTER;
    mBoss->mBossHeadCounter.Arm(ImmobilizedUntil(ownerNowNs), RandRangeInt(4000, 5000));

    PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_boss::anim_head_enter, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 12.0f);
    Lawn::PlayFoley(FoleyType::FOLEY_HYDRAULIC_SHORT);
}

//0x535440
void Zombie::BossHeadSpit(std::int64_t ownerNowNs)
{
    Reanimation* aFireBallReanim = Effects::ReanimationTryToGet(mBoss->mBossFireBallReanimID);
    if (aFireBallReanim)
    {
        Effects::RemoveReanimation(mBoss->mBossFireBallReanimID);
        mBoss->mBossFireBallReanimID = ReanimationID::REANIMATIONID_NULL;
    }

    mZombiePhase = ZombiePhase::PHASE_BOSS_HEAD_SPIT;
#ifdef DO_FIX_BUGS
    mBoss->mFireballRow = RandRangeInt(0, UI::board->StageHas6Rows() ? 5 : 4);  // 泳池僵王兼容
#else
    mBoss->mFireballRow = RandRangeInt(0, 4);
#endif
    mBoss->mIsFireBall = RandRangeInt(0, 1) == 0;

    // B 形态 -> 常量表 kBossHeadActions[5]（见函数前 namespace）：整型直下标；
    // default（DO_FIX_BUGS 回退/断言）保留表外。
    ReanimAction aTrackName{};  // 显式零初始化（clang -Wsometimes-uninitialized：else 分支 TOD_ASSERT(false) 后不可达但编译器仍告警）
    if (static_cast<unsigned>(mBoss->mFireballRow) < 5)
    {
        aTrackName = kBossHeadActions[mBoss->mFireballRow];
    }
    else
    {
#ifdef DO_FIX_BUGS
        aTrackName = ReanimActions::Zombie_boss::anim_head_attack_5;  // 泳池场景吐球的一种妥协的修复方式（不修改动画时）
#else
        TOD_ASSERT(false);
#endif
    }
    PlayZombieReanim(ownerNowNs, aTrackName, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 12.0f);

    Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
    if (mBoss->mIsFireBall)
    {
        aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_boss::Boss_eyeglow_red, 0);
        aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_boss::Boss_mouthglow_red, 0);
    }
    else
    {
        aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_boss::Boss_eyeglow_red, ReanimOptions::Zombie_boss::Boss_eyeglow_red::ZOMBIE_BOSS_EYEGLOW_BLUE);
        aBodyReanim->SetVariantOptionAt(ReanimTracks::Zombie_boss::Boss_mouthglow_red, ReanimOptions::Zombie_boss::Boss_mouthglow_red::ZOMBIE_BOSS_MOUTHGLOW_BLUE);
    }

    Reanimation* aHeadReanim = Effects::ReanimationTryToGet(mBoss->driver);
    aHeadReanim->PlayReanim(ReanimActions::Zombie_Boss_driver::anim_drive, ReanimLoopType::REANIM_LOOP, 200ms, 36.0f);
}

//0x535630
void Zombie::BossDestroyIceballInRow(std::int64_t ownerNowNs)
{
    //if (theRow != mBoss->mFireballRow)  // 此判断在原版中被移动至调用处进行，故参数的 theRow 亦被删去
    //    return;

    Reanimation* aFireBallReanim = Effects::ReanimationTryToGet(mBoss->mBossFireBallReanimID);
    if (aFireBallReanim && !mBoss->mIsFireBall)
    {
        float aPosX = aFireBallReanim->mOverlayMatrix.m02 + 80.0f;
        float aPosY = aFireBallReanim->mOverlayMatrix.m12 + 80.0f;
        Effects::AddTodParticle(aPosX, aPosY, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ParticleEffect::PARTICLE_ICEBALL_DEATH, ownerNowNs);

        Effects::RemoveReanimation(mBoss->mBossFireBallReanimID);
        mBoss->mBossFireBallReanimID = ReanimationID::REANIMATIONID_NULL;
        UI::board->RemoveParticleByType(ParticleEffect::PARTICLE_ICEBALL_TRAIL);
    }
}

//0x5356D0
void Zombie::BossDestroyFireball(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    Reanimation* aFireBallReanim = Effects::ReanimationTryToGet(mBoss->mBossFireBallReanimID);
    if (aFireBallReanim && mBoss->mIsFireBall)
    {
        float aPosX = aFireBallReanim->mOverlayMatrix.m02 + 80.0f;
        float aPosY = aFireBallReanim->mOverlayMatrix.m12 + 40.0f;
        for (int i = 0; i < 6; i++)
        {
            float aAngle = 2 * PI * i / 6 + PI / 2;
            Reanimation* aReanim = Effects::NewReanimationPtr(aPosX + 60.0f * sin(aAngle), aPosY + 60.0f * cos(aAngle), BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ReanimationType::REANIM_JALAPENO_FIRE, visualNowNs);
            aReanim->mReanimationHolder->InsertIndependent(Effects::ReanimationGetID(aReanim));
            aReanim->SeekRatio(0.2f);

            aReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_FULL_LAST_FRAME);

            aReanim->ApplyRate(RandRangeFloat(20.0f, 25.0f));
        }

        Effects::RemoveReanimation(mBoss->mBossFireBallReanimID);
        mBoss->mBossFireBallReanimID = ReanimationID::REANIMATIONID_NULL;
        UI::board->RemoveParticleByType(ParticleEffect::PARTICLE_FIREBALL_TRAIL);
    }
}

//0x535870
void Zombie::BossHeadSpitEffect(std::int64_t ownerNowNs)
{
    if (mBoss->mIsFireBall)
    {
        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        int aTrackIndex = ReanimTracks::Zombie_boss::Boss_jaw;
        ReanimatorTransform aTransform;
        aBodyReanim->GetCurrentTransform(aTrackIndex, &aTransform);
        float aFlamePosX = (mX) + aTransform.mTransX + 100.0f;
        float aFlamePosY = (mY) + aTransform.mTransY + 50.0f;
        Effects::AddTodParticle(aFlamePosX, aFlamePosY, DrawPlacement().Shifted(2), ParticleEffect::PARTICLE_ZOMBIE_BOSS_FIREBALL, ownerNowNs);
    }
    else
    {
        Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
        int aTrackIndex = ReanimTracks::Zombie_boss::Boss_jaw;
        ReanimatorTransform aTransform;
        aBodyReanim->GetCurrentTransform(aTrackIndex, &aTransform);
        float aFlamePosX = (mX) + aTransform.mTransX + 100.0f;
        float aFlamePosY = (mY) + aTransform.mTransY + 50.0f;
        Effects::AddTodParticle(aFlamePosX, aFlamePosY, DrawPlacement().Shifted(2), ParticleEffect::PARTICLE_ZOMBIE_BOSS_FIREBALL, ownerNowNs,
            static_cast<std::uint32_t>(ParticleVariants::ZombieBossFireball::ZombieBossIceballBurst));
    }

    Lawn::PlayFoley(FoleyType::FOLEY_BOSS_BOULDER_ATTACK);
}

//0x535A70
void Zombie::BossHeadSpitContact(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    TOD_ASSERT(!Effects::ReanimationTryToGet(mBoss->mBossFireBallReanimID));

    float aPosY = UI::board->GetPosYBasedOnRow(550.0f, mBoss->mFireballRow) - 90.0f;
    Reanimation* aFireBallReanim;
    if (mBoss->mIsFireBall)
    {
        aFireBallReanim = Effects::NewReanimationPtr(455.0f, aPosY, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_BOSS_FIREBALL, animationNowNs);

        aFireBallReanim->PlayReanim(ReanimActions::Zombie_boss_fireball::anim_form, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 16.0f);
    }
    else
    {
        aFireBallReanim = Effects::NewReanimationPtr(455.0f, aPosY, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_BOSS_ICEBALL, animationNowNs);

        aFireBallReanim->PlayReanim(ReanimActions::Zombie_boss_iceball::anim_form, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 16.0f);
    }

    mBoss->mBossFireBallReanimID = Effects::ReanimationGetID(aFireBallReanim);
    mRootBindingGeneration = 0;
    Effects::ReanimationTryToGet(mBoss->driver)->PlayReanim(ReanimActions::Zombie_Boss_driver::anim_laugh, ReanimLoopType::REANIM_LOOP, 200ms, 18.0f);
    Lawn::PlayFoley(FoleyType::FOLEY_HYDRAULIC_SHORT);
}

//0x535C60
void Zombie::UpdateBossFireball(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    Reanimation* aFireballReanim = Effects::ReanimationTryToGet(mBoss->mBossFireBallReanimID);
    if (aFireballReanim == nullptr)
        return;

    // 每个僵王同时至多存在一个冰球或火球：BossHeadSpit 先销毁旧球，
    // BossHeadSpitContact 断言没有旧球后创建新球，两者共用 mBoss->mBossFireBallReanimID。
    // 僵王自身不行走，故复用其根运动绑定来记录这唯一一颗球的位移。
    // 球不随僵王本体冻结；UpdatePlaying 的冻结清理必须保留此绑定，
    // 否则每拍都会重新锚定当前位置，抵消球本应产生的位移。
    if (!mRootBindingGeneration || mRootBindingGeneration != aFireballReanim->mPlaybackGeneration || mRootScale != -1.0f)
    {
        mRootOriginX = aFireballReanim->mOverlayMatrix.m02 -
            aFireballReanim->RootMotion(-1.0f);
        mRootBindingGeneration = aFireballReanim->mPlaybackGeneration;
        mRootScale = -1.0f;
    }
    float aPosX = CheckedPosition(mRootOriginX +
        aFireballReanim->RootMotion(-1.0f));
    aFireballReanim->mOverlayMatrix.m02 = aPosX;
    float aPosY = UI::board->GetPosYBasedOnRow(aPosX + 75.0f, mBoss->mFireballRow) - 90.0f;
    aFireballReanim->mOverlayMatrix.m12 = aPosY;

    if (aPosX < -180.0f)
    {
        Effects::RemoveReanimation(mBoss->mBossFireBallReanimID);
        mBoss->mBossFireBallReanimID = ReanimationID::REANIMATIONID_NULL;
        return;
    }

    SquishAllInSquare(ownerNowNs, visualNowNs, animationNowNs, UI::board->PixelToGridX(aPosX + 75, aPosY), mBoss->mFireballRow, ZombieAttackType::ATTACKTYPE_DRIVE_OVER);

    LawnMower* aLawnMower = nullptr;
    for (unsigned poolSlot = 0; poolSlot < BoardState::lawnMowers.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::lawnMowers.IsAllocated(poolSlot))
            continue;
        aLawnMower = &BoardState::lawnMowers[poolSlot];
        if (aLawnMower->mMowerState != LawnMowerState::MOWER_SQUISHED && aLawnMower->mRow == mBoss->mFireballRow &&
            aLawnMower->mPosX > aPosX && aLawnMower->mPosX < aPosX + 50.0f)
        {
            aLawnMower->SquishMower();
        }
    }

    if (mBoss->mIsFireBall)
    {
        if (aFireballReanim->mLoopType == ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD && aFireballReanim->mLoopCount > 0)
        {

            aFireballReanim->PlayReanim(ReanimActions::Zombie_boss_fireball::anim_role, ReanimLoopType::REANIM_LOOP, 0ms, 2.0f);
        }

        if (aFireballReanim->mLoopType == ReanimLoopType::REANIM_LOOP && Sexy::UpdateChance(10))
        {
            float aBallPosX = aPosX + 100.0f + RandRangeFloat(0.0f, 20.0f);
            float aBallPosY = UI::board->GetPosYBasedOnRow(aBallPosX - 40.0f, mBoss->mFireballRow) + 90.0f + RandRangeFloat(-50.0f, 0.0f);
            auto aPlacement = BoardDrawPlacement::LawnRow(mBoss->mFireballRow, LawnApproachPosition::kBossTrail);
            Effects::AddTodParticle(aBallPosX, aBallPosY, aPlacement, ParticleEffect::PARTICLE_FIREBALL_TRAIL, ownerNowNs);
        }
    }
    else
    {
        if (aFireballReanim->mLoopType == ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD && aFireballReanim->mLoopCount > 0)
        {

            aFireballReanim->PlayReanim(ReanimActions::Zombie_boss_iceball::anim_role, ReanimLoopType::REANIM_LOOP, 0ms, 2.0f);
        }

        if (aFireballReanim->mLoopType == ReanimLoopType::REANIM_LOOP && Sexy::UpdateChance(10))
        {
            float aBallPosX = aPosX + 100.0f + RandRangeFloat(0.0f, 20.0f);
            float aBallPosY = UI::board->GetPosYBasedOnRow(aBallPosX - 40.0f, mBoss->mFireballRow) + 90.0f + RandRangeFloat(-50.0f, 0.0f);
            auto aPlacement = BoardDrawPlacement::LawnRow(mBoss->mFireballRow, LawnApproachPosition::kBossTrail);
            Effects::AddTodParticle(aBallPosX, aBallPosY, aPlacement, ParticleEffect::PARTICLE_ICEBALL_TRAIL, ownerNowNs);
        }
    }

    if (aFireballReanim->UpdateAt(animationNowNs, Sexy::gUpdateIntervalNs))
        Effects::ReleaseOwnedReanimation(mBoss->mBossFireBallReanimID);
}

//0x535FB0
void Zombie::BossStartDeath(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    mZombiePhase = ZombiePhase::PHASE_BOSS_HEAD_LEAVE;
    PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_boss::anim_head_leave, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 24.0f);

    Effects::AddTodParticle(700.0f, 150.0f, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ParticleEffect::PARTICLE_BOSS_EXPLOSION, ownerNowNs);
    Lawn::PlaySample(SOUND_BOSSEXPLOSION);
    Lawn::PlayFoley(FoleyType::FOLEY_GARGANTUDEATH);

    BossDie(ownerNowNs, visualNowNs, animationNowNs);
}

//0x536080
void Zombie::UpdateBoss(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    const auto aStatusNowNs = ownerNowNs;

    Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
    if (Lawn::gameScene == GameScenes::SCENE_LEVEL_INTRO)
    {
        const auto events = aBodyReanim->EventsThisStep();
        if (events.Crossed(0.24f) || events.Crossed(0.79f))
        {
            Lawn::PlayFoley(FoleyType::FOLEY_THUMP);
            UI::board->mShakeCounter.Arm(UI::board->mBoardUiTimeNs, 12);
            UI::board->mShakeAmountX = 1;
            UI::board->mShakeAmountY = 4;
        }
        return;
    }

    Reanimation* aHeadReanim = Effects::ReanimationGet(mBoss->driver);
    UpdateBossFireball(ownerNowNs, visualNowNs, animationNowNs);
    if (mIceTrapEndTimeNs <= aStatusNowNs)
    {
        if (mChilledEndTimeNs > aStatusNowNs)
        {

            aHeadReanim->ApplyRate(6.0f);
        }
        else if (aHeadReanim->mAnimRate == 0.0f)
        {

            aHeadReanim->ApplyRate(12.0f);
        }
    }
    else
    {

        aHeadReanim->ApplyRate(0.0f);
    }

    switch (mZombiePhase)
    {
    case ZombiePhase::PHASE_BOSS_ENTER:
        this->BossPlayIdle(ownerNowNs);
        break;
    case ZombiePhase::PHASE_BOSS_IDLE: {
        if (this->mBodyHealth == 1)
        {
            this->PlayDeathAnim(ownerNowNs, visualNowNs, animationNowNs, 0U);
            break; // 原 UpdateBoss 早退：分派为函数尾，等价
        }

        if (this->mPhaseCounter.Pending(ownerNowNs))
            break;

        // Both the idle wait and the particular attack must be ready.
        const auto startNs = [&](const Sexy::Deadline& attack) {
            return ScheduledTimeNs(ownerNowNs, std::max(mPhaseCounter.mEndNs, attack.mEndNs));
        };
        int aDamageIndex = this->GetBodyDamageIndex();
        if (aDamageIndex != this->mBoss->mBossMode)
        {
            this->mBoss->mBossMode = aDamageIndex;
            if (this->mBoss->mBossMode == 1) // 进入一级损伤后，立即释放一次蹦极僵尸
            {
                this->BossBungeeAttack(ownerNowNs);
            }
            else // 进入二级损伤后，立即进行一次砸车
            {
                this->BossRVAttack(ownerNowNs);
            }
        }
        else if (this->mBoss->mBossStompCounter.Due(ownerNowNs))
        {
            this->BossStompAttack(ownerNowNs);
        }
        else if (this->mBoss->mBossBungeeCounter.Due(ownerNowNs))
        {
            if (Rand(Lawn::IsAdventureMode() ? 4 : 2) == 0) // 1/2 概率砸车（冒险模式为 1/4 概率），否则释放蹦极僵尸
            {
                this->mBoss->mBossBungeeCounter.Arm(ImmobilizedUntil(ownerNowNs), RandRangeInt(4000, 5000));
                this->BossRVAttack(ownerNowNs);
            }
            else
            {
                BossBungeeAttack(startNs(mBoss->mBossBungeeCounter));
            }
        }
        else if (this->mBoss->mBossHeadCounter.Due(ownerNowNs))
        {
            BossHeadAttack(startNs(mBoss->mBossHeadCounter));
        }
        else if (this->mSummonCounter.Due(ownerNowNs))
        {
            BossSpawnAttack(startNs(mSummonCounter));
        }
        else
        {
            const auto idleNs = ScheduledTimeNs(ownerNowNs, mPhaseCounter.mEndNs);
            mPhaseCounter.Arm(ImmobilizedUntil(idleNs), RandRangeInt(100, 200));
        }
        break;
    }
    case ZombiePhase::PHASE_BOSS_SPAWNING: {
        if (const auto birthNs = SpawnCueTimeNs(*this, aBodyReanim->EventsThisStep(), 0.6f))
            BossSpawnContact(*birthNs);

        if (aBodyReanim->mLoopCount > 0)
        {
            BossPlayIdle(ScheduledTimeNs(ownerNowNs, mPhaseCounter.mEndNs));
        }
        break;
    }
    case ZombiePhase::PHASE_BOSS_STOMPING: {
        float aTrigger = 0.5f;
        if (this->mBoss->mTargetRow >= 2)
        {
            aTrigger = 0.55f;
        }
        if (aBodyReanim->ShouldTriggerTimedEvent(aTrigger))
        {
            this->BossStompContact(ownerNowNs, visualNowNs, animationNowNs);
        }

        if (aBodyReanim->mLoopCount > 0)
        {
            this->BossPlayIdle(ownerNowNs);
        }
        break;
    }
    case ZombiePhase::PHASE_BOSS_BUNGEES_ENTER:
        if (const auto birthNs = SpawnCueTimeNs(*this, aBodyReanim->EventsThisStep(), 0.4f))
            BossBungeeSpawn(*birthNs, visualNowNs - (ownerNowNs - *birthNs), *birthNs);
        break;
    case ZombiePhase::PHASE_BOSS_BUNGEES_DROP:
        if (this->BossAreBungeesDone())
        {
            this->BossBungeeLeave(ownerNowNs, visualNowNs, animationNowNs);
        }
        break;
    case ZombiePhase::PHASE_BOSS_BUNGEES_LEAVE:
        if (aBodyReanim->mLoopCount > 0)
        {
            this->BossPlayIdle(ownerNowNs);
        }
        break;
    case ZombiePhase::PHASE_BOSS_DROP_RV: {
        if (aBodyReanim->ShouldTriggerTimedEvent(0.65f))
        {
            this->BossRVLanding(ownerNowNs, visualNowNs, animationNowNs);
        }

        if (aBodyReanim->mLoopCount > 0)
        {
            this->BossPlayIdle(ownerNowNs);
        }
        break;
    }
    case ZombiePhase::PHASE_BOSS_HEAD_ENTER: {
        const auto events = aBodyReanim->EventsThisStep();
        if (this->GetBodyDamageIndex() == 2 && events.Crossed(0.37f))
        {
            this->ApplyBossSmokeParticles(ownerNowNs, true);
        }

        if (events.Crossed(0.55f))
        {
            Lawn::PlayFoley(FoleyType::FOLEY_HYDRAULIC);
        }

        if (aBodyReanim->mLoopCount > 0)
        {
            this->mZombiePhase = ZombiePhase::PHASE_BOSS_HEAD_IDLE_BEFORE_SPIT;
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_boss::anim_head_idle, ReanimLoopType::REANIM_LOOP, 0ms, 12.0f);
            const auto endNs = ScheduledTimeNs(ownerNowNs, mPhaseCounter.mEndNs);
            mPhaseCounter.Arm(ImmobilizedUntil(endNs), 500);
        }
        break;
    }
    case ZombiePhase::PHASE_BOSS_HEAD_IDLE_BEFORE_SPIT: {
        if (this->mBodyHealth == 1)
        {
            this->BossStartDeath(ownerNowNs, visualNowNs, animationNowNs);
        }
        else if (this->mPhaseCounter.Due(ownerNowNs))
        {
            BossHeadSpit(ScheduledTimeNs(ownerNowNs, mPhaseCounter.mEndNs));
        }
        break;
    }
    case ZombiePhase::PHASE_BOSS_HEAD_IDLE_AFTER_SPIT: {
        if (this->mBodyHealth == 1)
        {
            this->BossStartDeath(ownerNowNs, visualNowNs, animationNowNs);
        }
        else if (this->mPhaseCounter.Due(ownerNowNs))
        {
            this->mZombiePhase = ZombiePhase::PHASE_BOSS_HEAD_LEAVE;
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_boss::anim_head_leave, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 12.0f);
        }
        break;
    }
    case ZombiePhase::PHASE_BOSS_HEAD_SPIT: {
        const auto events = aBodyReanim->EventsThisStep();
        if (const auto birthNs = SpawnCueTimeNs(*this, events, 0.37f))
            BossHeadSpitEffect(*birthNs);
        if (const auto birthNs = SpawnCueTimeNs(*this, events, 0.42f))
            BossHeadSpitContact(*birthNs, visualNowNs - (ownerNowNs - *birthNs), *birthNs);

        if (aBodyReanim->mLoopCount > 0)
        {
            Reanimation* aHeadReanim = Effects::ReanimationTryToGet(mBoss->driver);

            aHeadReanim->PlayReanim(ReanimActions::Zombie_Boss_driver::anim_idle, ReanimLoopType::REANIM_LOOP, 200ms, 18.0f);
            this->mZombiePhase = ZombiePhase::PHASE_BOSS_HEAD_IDLE_AFTER_SPIT;
            this->PlayZombieReanim(ownerNowNs, ReanimActions::Zombie_boss::anim_head_idle, ReanimLoopType::REANIM_LOOP, 0ms, 12.0f);
            const auto endNs = ScheduledTimeNs(ownerNowNs, mPhaseCounter.mEndNs);
            mPhaseCounter.Arm(ImmobilizedUntil(endNs), 300);
        }
        break;
    }
    case ZombiePhase::PHASE_BOSS_HEAD_LEAVE: {
        if (aBodyReanim->ShouldTriggerTimedEvent(0.23f))
        {
            this->mChilledEndTimeNs = 0;
            this->UpdateAnimSpeed(ownerNowNs);
        }

        const auto events = aBodyReanim->EventsThisStep();
        if (events.Crossed(0.48f) || events.Crossed(0.8f))
        {
            Lawn::PlayFoley(FoleyType::FOLEY_THUMP);
        }

        if (aBodyReanim->mLoopCount > 0)
        {
            this->ApplyBossSmokeParticles(ownerNowNs, false);
            this->BossPlayIdle(ownerNowNs);
        }
        break;
    }
    default:
        TOD_ASSERT(false); // 原 else 兜底
        break;
    }
}

//0x5366D0
void Zombie::BossDie(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (!IsOnBoard())
        return;

    Reanimation* aFireBallReanim = Effects::ReanimationTryToGet(mBoss->mBossFireBallReanimID);
    if (aFireBallReanim)
    {
        Effects::RemoveReanimation(mBoss->mBossFireBallReanimID);
        mBoss->mBossFireBallReanimID = ReanimationID::REANIMATIONID_NULL;

        BossDestroyIceballInRow(ownerNowNs);
        BossDestroyFireball(ownerNowNs, visualNowNs, animationNowNs);
    }

    Lawn::music->FadeOut(200);

    Zombie* aZombie = nullptr;
    for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::zombies.IsAllocated(poolSlot))
            continue;
        aZombie = &BoardState::zombies[poolSlot];
        if (UI::board->IsZombieDeadAt(poolSlot)) continue;
        if (aZombie != this && !aZombie->IsDeadOrDying())
        {
            aZombie->DieWithLoot(ownerNowNs, visualNowNs, animationNowNs);
        }
    }

    RemoveColdEffects(ownerNowNs);
}

//0x5367F0
void Zombie::BossSetupReanim(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);

    mBoss->driver = ActorVisuals::AttachDriver(*aBodyReanim, animationNowNs);
}

ReanimationID ActorVisuals::AttachDriver(Reanimation& body, std::int64_t now)
{
    auto* driver = Effects::NewReanimationPtr(0, 0, BoardDrawPlacement::BeforeBackdrop(), REANIM_BOSS_DRIVER, now);
    driver->PlayReanim(ReanimActions::Zombie_Boss_driver::anim_idle, REANIM_LOOP, 0ms, 18.0f);
    auto* attachment = body.AttachReanimToTrackIndex(ReanimTracks::Zombie_boss::Boss_head2, driver, 28, -84);
    body.mFrameBasePose = 0;
    if (!attachment)
        return REANIMATIONID_NULL;
    attachment->mOffset.m00 = 1.2f;
    attachment->mOffset.m11 = 1.2f;
    attachment->mDontDrawIfParentHidden = true;
    return Effects::ReanimationGetID(driver);
}

//0x536940
void Zombie::DrawBossPart(std::int64_t ownerNowNs, Graphics* g, BossPart theBossPart)
{
    ZombieDrawPosition aDrawPos;
    GetDrawPos(aDrawPos);

    switch (theBossPart)
    {
    case BossPart::BOSS_PART_BACK_LEG:
        DrawReanim(ownerNowNs, g, aDrawPos, ReanimRanges::Zombie_boss::BackLeg);
        break;
    case BossPart::BOSS_PART_FRONT_LEG:
        DrawReanim(ownerNowNs, g, aDrawPos, ReanimRanges::Zombie_boss::FrontLeg);
        break;
    case BossPart::BOSS_PART_MAIN:
        DrawReanim(ownerNowNs, g, aDrawPos, ReanimRanges::Zombie_boss::Body);
        break;
    case BossPart::BOSS_PART_BACK_ARM:
        DrawBossBackArm(ownerNowNs, g, aDrawPos);
        break;
    case BossPart::BOSS_PART_FIREBALL:
        DrawBossFireBall(g);
        break;
    default:
        break;
    }
}

//0x5369E0
void Zombie::PreloadZombieResources(ZombieType theZombieType)
{
    const ZombieDefinition& aZombieDef = GetZombieDefinition(theZombieType);
    if (aZombieDef.mReanimationType != ReanimationType::REANIM_NONE)
    {
        ReanimatorEnsureDefinitionLoaded(aZombieDef.mReanimationType, true);
    }

    // B 形态 -> 常量二维表 kZombiePreloadExtras（原 6 支链合并）：行序 =
    // ZombieType 枚举序 0..33，每行至多 3 个附加 reanim 定义，REANIM_NONE =
    // 行尾哨兵/无 case。GARGANTUAR/REDEYE 共体同值填两槽；BOSS 支含
    // gBossZombieList 循环装载，异构特例表外保留（表前 if）。
    static constexpr ReanimationType kZombiePreloadExtras[(int)ZombieType::NUM_ZOMBIE_TYPES][3] = {
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 0 ZOMBIE_NORMAL（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 1 ZOMBIE_FLAG（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 2 ZOMBIE_TRAFFIC_CONE（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 3 ZOMBIE_POLEVAULTER（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 4 ZOMBIE_PAIL（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 5 ZOMBIE_NEWSPAPER（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 6 ZOMBIE_DOOR（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 7 ZOMBIE_FOOTBALL（无 case）
        { ReanimationType::REANIM_BACKUP_DANCER, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 8 ZOMBIE_DANCER
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 9 ZOMBIE_BACKUP_DANCER（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 10 ZOMBIE_DUCKY_TUBE（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 11 ZOMBIE_SNORKEL（无 case）
        { ReanimationType::REANIM_IMP, ReanimationType::REANIM_ZOMBIE_CHARRED_ZAMBONI, ReanimationType::REANIM_NONE },  // 12 ZOMBIE_ZAMBONI
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 13 ZOMBIE_BOBSLED（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 14 ZOMBIE_DOLPHIN_RIDER（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 15 ZOMBIE_JACK_IN_THE_BOX（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 16 ZOMBIE_BALLOON（无 case）
        { ReanimationType::REANIM_DIGGER_DIRT, ReanimationType::REANIM_ZOMBIE_CHARRED_DIGGER, ReanimationType::REANIM_NONE },  // 17 ZOMBIE_DIGGER
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 18 ZOMBIE_POGO（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 19 ZOMBIE_YETI（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 20 ZOMBIE_BUNGEE（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 21 ZOMBIE_LADDER（无 case）
        { ReanimationType::REANIM_ZOMBIE_CHARRED_CATAPULT, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 22 ZOMBIE_CATAPULT
        { ReanimationType::REANIM_IMP, ReanimationType::REANIM_ZOMBIE_CHARRED_IMP, ReanimationType::REANIM_ZOMBIE_CHARRED_GARGANTUAR },  // 23 ZOMBIE_GARGANTUAR
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 24 ZOMBIE_IMP（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 25 ZOMBIE_BOSS（特例表外，槽位不可达）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 26 ZOMBIE_PEA_HEAD（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 27 ZOMBIE_WALLNUT_HEAD（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 28 ZOMBIE_JALAPENO_HEAD（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 29 ZOMBIE_GATLING_HEAD（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 30 ZOMBIE_SQUASH_HEAD（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 31 ZOMBIE_TALLNUT_HEAD（无 case）
        { ReanimationType::REANIM_IMP, ReanimationType::REANIM_ZOMBIE_CHARRED_IMP, ReanimationType::REANIM_ZOMBIE_CHARRED_GARGANTUAR },  // 32 ZOMBIE_REDEYE_GARGANTUAR（共体）
    };
    static_assert(sizeof(kZombiePreloadExtras) / sizeof(kZombiePreloadExtras[0]) ==
        (int)ZombieType::NUM_ZOMBIE_TYPES, "kZombiePreloadExtras 槽位须与 ZombieType 枚举同步");

    if (theZombieType == ZombieType::ZOMBIE_BOSS)
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_BOSS_DRIVER, true);
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_BOSS_FIREBALL, true);
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_BOSS_ICEBALL, true);

        for (size_t i = 0; i < LENGTH(gBossZombieList); i++)
        {
            const ZombieDefinition& aDef = GetZombieDefinition(gBossZombieList[i]);
            ReanimatorEnsureDefinitionLoaded(aDef.mReanimationType, true);
        }
    }
    else
    {
        const unsigned aTypeIndex = static_cast<unsigned>(theZombieType);
        if (aTypeIndex < sizeof(kZombiePreloadExtras) / sizeof(kZombiePreloadExtras[0]))
        {
            for (ReanimationType aExtraType : kZombiePreloadExtras[aTypeIndex])
            {
                if (aExtraType == ReanimationType::REANIM_NONE)  // 行尾哨兵
                {
                    break;
                }
                ReanimatorEnsureDefinitionLoaded(aExtraType, true);
            }
        }
    }

    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_PUFF, true);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_ZOMBIE_CHARRED, true);
    ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_LAWN_MOWERED_ZOMBIE, true);
}

//0x536B00
void Zombie::ApplyBossSmokeParticles(std::int64_t ownerNowNs, bool theEnable)
{
    Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
    ReanimatorTrackInstance* aTrackInstance = &aBodyReanim->Tracks()[ReanimTracks::Zombie_boss::Boss_head];
    // This track holds only the current smoke set. Retire it before replacing it in the same tick.
    AttachmentDie(aTrackInstance->mAttachmentID);

    if (theEnable)
    {
        const auto aParticle1 = Effects::AddTodParticle(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ParticleEffect::PARTICLE_ZAMBONI_SMOKE, ownerNowNs, 0, ParticleOwner::Object);
        const auto aParticle2 = Effects::AddTodParticle(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ParticleEffect::PARTICLE_ZAMBONI_SMOKE, ownerNowNs, 0, ParticleOwner::Object);
        if (aParticle1 != PARTICLECLUSTERID_NULL)
        {
            AttachEffect* aAttachEffect = aBodyReanim->AttachParticleToTrack(ReanimTrackId::Boss_head, aParticle1, 120.0f, 30.0f);
            if (aAttachEffect)
            {
                aAttachEffect->mDontDrawIfParentHidden = true;
                aAttachEffect->mDontPropogateColor = true;
            }
        }
        if (aParticle2 != PARTICLECLUSTERID_NULL)
        {
            AttachEffect* aAttachEffect = aBodyReanim->AttachParticleToTrack(ReanimTrackId::Boss_head, aParticle2, 205.0f, 58.0f);
            if (aAttachEffect)
            {
                aAttachEffect->mDontDrawIfParentHidden = true;
                aAttachEffect->mDontPropogateColor = true;
            }
        }

        if (mBodyHealth < mBodyMaxHealth / BOSS_FLASH_HEALTH_FRACTION)
        {
            const auto aParticle3 = Effects::AddTodParticle(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ParticleEffect::PARTICLE_ZAMBONI_SMOKE, ownerNowNs, 0, ParticleOwner::Object);
            if (aParticle3 != PARTICLECLUSTERID_NULL)
            {
                AttachEffect* aAttachEffect = aBodyReanim->AttachParticleToTrack(ReanimTrackId::Boss_head, aParticle3, 193.0f, 27.0f);
                if (aAttachEffect)
                {
                    aAttachEffect->mDontDrawIfParentHidden = true;
                    aAttachEffect->mDontPropogateColor = true;
                }
            }
        }
    }
}

namespace
{
// 秘技编译期外观选项：太阳镜 %4、胡子 RandRangeInt(0,2) 直下标。
constexpr std::uint32_t kFutureSunglasses[4] = {
    ReanimOptions::Zombie::anim_head1::ZOMBIE_HEAD_SUNGLASSES1,
    ReanimOptions::Zombie::anim_head1::ZOMBIE_HEAD_SUNGLASSES2,
    ReanimOptions::Zombie::anim_head1::ZOMBIE_HEAD_SUNGLASSES3,
    ReanimOptions::Zombie::anim_head1::ZOMBIE_HEAD_SUNGLASSES4,
};
constexpr std::uint32_t kMustacheStyles[3] = {
    ReanimOptions::Zombie::Zombie_mustache::Default,
    ReanimOptions::Zombie::Zombie_mustache::ZOMBIE_MUSTACHE2,
    ReanimOptions::Zombie::Zombie_mustache::ZOMBIE_MUSTACHE3,
};
static_assert(kMustacheStyles[0] == 0 && kMustacheStyles[1] == 1 && kMustacheStyles[2] == 2);
static_assert(sizeof(kFutureSunglasses) / sizeof(kFutureSunglasses[0]) == 4, "太阳镜表槽位");
static_assert(sizeof(kMustacheStyles) / sizeof(kMustacheStyles[0]) == 3, "胡子表槽位");
}  // namespace

//0x536C90
void Zombie::EnableMustache(bool theEnableMustache)
{
    if (mFromWave == Zombie::ZOMBIE_WAVE_UI)
        return;

    if (!mHasHead || Zombie::IsZombotany(mZombieType))
        return;

    Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim == nullptr || !aBodyReanim->TrackExists(ReanimTrackId::Zombie_mustache))
        return;

    if (theEnableMustache)
    {
        aBodyReanim->ApplyLook(ReanimLook::Mustache);

        // 0 基随机下标直取（原 RandRangeInt(1,3) 改 0 基，消 -1 偏移；秘技路径
        // 一次性，RNG 流差异不可感知）
        aBodyReanim->SetVariantOption(ReanimTrackId::Zombie_mustache,
            kMustacheStyles[RandRangeInt(0, 2)]);
    }
    else
    {
        aBodyReanim->ApplyLook(ReanimLook::Shaved);
    }
}

//0x536D90
void Zombie::EnableFuture(bool theEnableFuture)
{
    if (mFromWave == Zombie::ZOMBIE_WAVE_UI || Zombie::IsZombotany(mZombieType))
        return;

    Reanimation* aBodyReanim = Effects::ReanimationTryToGet(mBodyReanimID);
    if (aBodyReanim == nullptr || aBodyReanim->mReanimationType != ReanimationType::REANIM_ZOMBIE)
        return;

    if (theEnableFuture)
    {
        // B 形态 -> 常量表（下方 kFutureSunglasses；%4 值域必在 0..3，default 断言废弃）
        aBodyReanim->SetVariantOption(ReanimTrackId::anim_head1,
            kFutureSunglasses[(unsigned int)UI::board->ZombieGetID(this) % 4]);
    }
    else
    {
        aBodyReanim->SetVariantOption(ReanimTrackId::anim_head1, 0);
    }
}

void Zombie::EnableDance(std::int64_t ownerNowNs)
{
    if (!IsOnBoard())
        return;

    if (ZombieNotWalking(ownerNowNs) || IsDeadOrDying())
        return;

    if (mZombieType == ZombieType::ZOMBIE_NORMAL || mZombieType == ZombieType::ZOMBIE_TRAFFIC_CONE || mZombieType == ZombieType::ZOMBIE_PAIL)
    {
        StartWalkAnim(ownerNowNs, 0ms);
    }
}

//0x536EA0
void Zombie::SetupWaterTrack(ReanimTrackId theTrackId)
{
    Reanimation* aBodyReanim = Effects::ReanimationGet(mBodyReanimID);
    ReanimatorTrackInstance* aTrackInstance = aBodyReanim->GetTrackInstanceByName(theTrackId);
    aTrackInstance->mIgnoreExtraAdditiveColor = true;
    aTrackInstance->mIgnoreColorOverride = true;
    aTrackInstance->mIgnoreClipRect = true;
}
