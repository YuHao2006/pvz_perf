#include "Sexy.TodLib/generated/ReanimSprites.h"
#include <chrono>
#include <bit>
#include "Sexy.TodLib/generated/EntityStrings.h"  // 动态键实体表（阶段 3）
#include "Sexy.TodLib/generated/ReanimVariantOptions.h"
#include "Pickup.h"
#include "Plant.h"
#include "PlantLaunchClock.h"
#include "Motion.h"
#include "MagnetMotion.h"
#include "PlantFlags.h"
#include "Board.h"
#include "Zombie.h"
#include "ZombieFlags.h"
#include "Cutscene.h"
#include "GridItem.h"
#include "ZenGarden.h"
#include "Challenge.h"
#include "Projectile.h"
#include "SeedPacket.h"
#include "LawnApp.h"
#include "graphics/DDInterface.h"
#include "CursorObject.h"
#include "GameConstants.h"
#include "System/PlayerInfo.h"
#include "System/ReanimationLawn.h"
#include "Sexy.TodLib/TodFoley.h"
#include "Sexy.TodLib/TodDebug.h"
#include "Sexy.TodLib/Attachment.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/TodParticle.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "Sexy.TodLib/TodStringFile.h"
#include "Widget/AchievementsWidget.h"
#include "Sexy.TodLib/generated/SceneAtlasData.h"
#include "graphics/AtlasDraw.h"
#include <array>

using namespace std::chrono_literals;

namespace
{
// The next state-changing launch event, rather than the next emitted bullet.
// A repeater's first preparation and a Cattail's first preparation precede the
// ordinary launch deadline. Events already consumed by this window are omitted.
std::int64_t NextShooterTrigger(const Plant& plant, std::int64_t windowStartNs)
{
    static constexpr auto kLeadNs=[] {
        std::array<std::int64_t,SeedType::NUM_SEED_TYPES> result{};
        result[SeedType::SEED_CATTAIL]=50*PlantLaunchClock::Tick;
        result[SeedType::SEED_REPEATER]=25*PlantLaunchClock::Tick;
        result[SeedType::SEED_LEFTPEATER]=25*PlantLaunchClock::Tick;
        result[SeedType::SEED_SPLITPEA]=25*PlantLaunchClock::Tick;
        return result;
    }();
    const auto lead=kLeadNs[plant.mSeedType];
    const auto preparation=plant.mNextLaunchTimeNs-lead;
    return lead && preparation>windowStartNs ? preparation : plant.mNextLaunchTimeNs;
}

constexpr MagnetAtlas::Sprite kMagnetSprites[] = {
    MagnetAtlas::Sprite::Count,
    MagnetAtlas::Sprite::REANIM_ZOMBIE_BUCKET1,
    MagnetAtlas::Sprite::REANIM_ZOMBIE_BUCKET2,
    MagnetAtlas::Sprite::REANIM_ZOMBIE_BUCKET3,
    MagnetAtlas::Sprite::REANIM_ZOMBIE_FOOTBALL_HELMET,
    MagnetAtlas::Sprite::REANIM_ZOMBIE_FOOTBALL_HELMET2,
    MagnetAtlas::Sprite::REANIM_ZOMBIE_FOOTBALL_HELMET3,
    MagnetAtlas::Sprite::REANIM_ZOMBIE_SCREENDOOR1,
    MagnetAtlas::Sprite::REANIM_ZOMBIE_SCREENDOOR2,
    MagnetAtlas::Sprite::REANIM_ZOMBIE_SCREENDOOR3,
    MagnetAtlas::Sprite::ZOMBIEPOGO_1,
    MagnetAtlas::Sprite::ZOMBIEPOGO_2,
    MagnetAtlas::Sprite::ZOMBIEPOGO_3,
    MagnetAtlas::Sprite::REANIM_ZOMBIE_JACKBOX_BOX,
    MagnetAtlas::Sprite::REANIM_ZOMBIE_LADDER_1,
    MagnetAtlas::Sprite::REANIM_ZOMBIE_LADDER_1_DAMAGE1,
    MagnetAtlas::Sprite::REANIM_ZOMBIE_LADDER_1_DAMAGE2,
    MagnetAtlas::Sprite::REANIM_ZOMBIE_LADDER_5,
    MagnetAtlas::Sprite::REANIM_COIN_SILVER_DOLLAR,
    MagnetAtlas::Sprite::REANIM_COIN_GOLD_DOLLAR,
    MagnetAtlas::Sprite::REANIM_DIAMOND,
    MagnetAtlas::Sprite::REANIM_ZOMBIE_DIGGER_PICKAXE
};
static_assert(std::size(kMagnetSprites) == MAGNET_ITEM_PICK_AXE + 1,
    "MagnetItemType needs a matching atlas sprite");
}

static PlantDefinition gPlantDefs[SeedType::NUM_SEED_TYPES] = {  //0x69F2B0
    { SeedType::SEED_PEASHOOTER,         ReanimationType::REANIM_PEASHOOTER,    0,  100,    750,    PlantSubClass::SUBCLASS_SHOOTER,    150 * 10'000'000LL },
    { SeedType::SEED_SUNFLOWER,          ReanimationType::REANIM_SUNFLOWER,     1,  50,     750,    PlantSubClass::SUBCLASS_NORMAL,     2500 * 10'000'000LL },
    { SeedType::SEED_CHERRYBOMB,         ReanimationType::REANIM_CHERRYBOMB,    3,  150,    5000,   PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_WALLNUT,            ReanimationType::REANIM_WALLNUT,       2,  50,     3000,   PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_POTATOMINE,         ReanimationType::REANIM_POTATOMINE,    37, 25,     3000,   PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_SNOWPEA,            ReanimationType::REANIM_SNOWPEA,       4,  175,    750,    PlantSubClass::SUBCLASS_SHOOTER,    150 * 10'000'000LL },
    { SeedType::SEED_CHOMPER,            ReanimationType::REANIM_CHOMPER,       31, 150,    750,    PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_REPEATER,           ReanimationType::REANIM_REPEATER,      5,  200,    750,    PlantSubClass::SUBCLASS_SHOOTER,    150 * 10'000'000LL },
    { SeedType::SEED_PUFFSHROOM,         ReanimationType::REANIM_PUFFSHROOM,    6,  0,      750,    PlantSubClass::SUBCLASS_SHOOTER,    150 * 10'000'000LL },
    { SeedType::SEED_SUNSHROOM,          ReanimationType::REANIM_SUNSHROOM,     7,  25,     750,    PlantSubClass::SUBCLASS_NORMAL,     2500 * 10'000'000LL },
    { SeedType::SEED_FUMESHROOM,         ReanimationType::REANIM_FUMESHROOM,    9,  75,     750,    PlantSubClass::SUBCLASS_SHOOTER,    150 * 10'000'000LL },
    { SeedType::SEED_GRAVEBUSTER,        ReanimationType::REANIM_GRAVE_BUSTER,  40, 75,     750,    PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_HYPNOSHROOM,        ReanimationType::REANIM_HYPNOSHROOM,   10, 75,     3000,   PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_SCAREDYSHROOM,      ReanimationType::REANIM_SCRAREYSHROOM, 33, 25,     750,    PlantSubClass::SUBCLASS_SHOOTER,    150 * 10'000'000LL },
    { SeedType::SEED_ICESHROOM,          ReanimationType::REANIM_ICESHROOM,     36, 75,     5000,   PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_DOOMSHROOM,         ReanimationType::REANIM_DOOMSHROOM,    20, 125,    5000,   PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_LILYPAD,            ReanimationType::REANIM_LILYPAD,       19, 25,     750,    PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_SQUASH,             ReanimationType::REANIM_SQUASH,        21, 50,     3000,   PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_THREEPEATER,        ReanimationType::REANIM_THREEPEATER,   12, 325,    750,    PlantSubClass::SUBCLASS_SHOOTER,    150 * 10'000'000LL },
    { SeedType::SEED_TANGLEKELP,         ReanimationType::REANIM_TANGLEKELP,    17, 25,     3000,   PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_JALAPENO,           ReanimationType::REANIM_JALAPENO,      11, 125,    5000,   PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_SPIKEWEED,          ReanimationType::REANIM_SPIKEWEED,     22, 100,    750,    PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_TORCHWOOD,          ReanimationType::REANIM_TORCHWOOD,     29, 175,    750,    PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_TALLNUT,            ReanimationType::REANIM_TALLNUT,       28, 125,    3000,   PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_SEASHROOM,          ReanimationType::REANIM_SEASHROOM,     39, 0,      3000,   PlantSubClass::SUBCLASS_SHOOTER,    150 * 10'000'000LL },
    { SeedType::SEED_PLANTERN,           ReanimationType::REANIM_PLANTERN,      38, 25,     3000,   PlantSubClass::SUBCLASS_NORMAL,     2500 * 10'000'000LL },
    { SeedType::SEED_CACTUS,             ReanimationType::REANIM_CACTUS,        15, 125,    750,    PlantSubClass::SUBCLASS_SHOOTER,    150 * 10'000'000LL },
    { SeedType::SEED_BLOVER,             ReanimationType::REANIM_BLOVER,        18, 100,    750,    PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_SPLITPEA,           ReanimationType::REANIM_SPLITPEA,      32, 125,    750,    PlantSubClass::SUBCLASS_SHOOTER,    150 * 10'000'000LL },
    { SeedType::SEED_STARFRUIT,          ReanimationType::REANIM_STARFRUIT,     30, 125,    750,    PlantSubClass::SUBCLASS_SHOOTER,    150 * 10'000'000LL },
    { SeedType::SEED_PUMPKINSHELL,       ReanimationType::REANIM_PUMPKIN,       25, 125,    3000,   PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_MAGNETSHROOM,       ReanimationType::REANIM_MAGNETSHROOM,  35, 100,    750,    PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_CABBAGEPULT,        ReanimationType::REANIM_CABBAGEPULT,   13, 100,    750,    PlantSubClass::SUBCLASS_SHOOTER,    300 * 10'000'000LL },
    { SeedType::SEED_FLOWERPOT,          ReanimationType::REANIM_FLOWER_POT,    33, 25,     750,    PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_KERNELPULT,         ReanimationType::REANIM_KERNELPULT,    13, 100,    750,    PlantSubClass::SUBCLASS_SHOOTER,    300 * 10'000'000LL },
    { SeedType::SEED_INSTANT_COFFEE,     ReanimationType::REANIM_COFFEEBEAN,    33, 75,     750,    PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_GARLIC,             ReanimationType::REANIM_GARLIC,        8,  50,     750,    PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_UMBRELLA,           ReanimationType::REANIM_UMBRELLALEAF,  23, 100,    750,    PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_MARIGOLD,           ReanimationType::REANIM_MARIGOLD,      24, 50,     3000,   PlantSubClass::SUBCLASS_NORMAL,     2500 * 10'000'000LL },
    { SeedType::SEED_MELONPULT,          ReanimationType::REANIM_MELONPULT,     14, 300,    750,    PlantSubClass::SUBCLASS_SHOOTER,    300 * 10'000'000LL },
    { SeedType::SEED_GATLINGPEA,         ReanimationType::REANIM_GATLINGPEA,    5,  250,    5000,   PlantSubClass::SUBCLASS_SHOOTER,    150 * 10'000'000LL },
    { SeedType::SEED_TWINSUNFLOWER,      ReanimationType::REANIM_TWIN_SUNFLOWER,1,  150,    5000,   PlantSubClass::SUBCLASS_NORMAL,     2500 * 10'000'000LL },
    { SeedType::SEED_GLOOMSHROOM,        ReanimationType::REANIM_GLOOMSHROOM,   27, 150,    5000,   PlantSubClass::SUBCLASS_SHOOTER,    200 * 10'000'000LL },
    { SeedType::SEED_CATTAIL,            ReanimationType::REANIM_CATTAIL,       27, 225,    5000,   PlantSubClass::SUBCLASS_SHOOTER,    150 * 10'000'000LL },
    { SeedType::SEED_WINTERMELON,        ReanimationType::REANIM_WINTER_MELON,  27, 200,    5000,   PlantSubClass::SUBCLASS_SHOOTER,    300 * 10'000'000LL },
    { SeedType::SEED_GOLD_MAGNET,        ReanimationType::REANIM_GOLD_MAGNET,   27, 50,     5000,   PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_SPIKEROCK,          ReanimationType::REANIM_SPIKEROCK,     27, 125,    5000,   PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_COBCANNON,          ReanimationType::REANIM_COBCANNON,     16, 500,    5000,   PlantSubClass::SUBCLASS_NORMAL,     600 * 10'000'000LL },
    { SeedType::SEED_IMITATER,           ReanimationType::REANIM_IMITATER,      33, 0,      750,    PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_EXPLODE_O_NUT,      ReanimationType::REANIM_WALLNUT,       2,  0,      3000,   PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_GIANT_WALLNUT,      ReanimationType::REANIM_WALLNUT,       2,  0,      3000,   PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_SPROUT,             ReanimationType::REANIM_ZENGARDEN_SPROUT,          33, 0,      3000,   PlantSubClass::SUBCLASS_NORMAL,     0 * 10'000'000LL },
    { SeedType::SEED_LEFTPEATER,         ReanimationType::REANIM_REPEATER,      5,  200,    750,    PlantSubClass::SUBCLASS_SHOOTER,    150 * 10'000'000LL }
};

//0x401B20
Plant::Plant()
{
}


bool Plant::BeginBite(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (!mIsAsleep && (mState == STATE_FLOWERPOT_INVULNERABLE || mState == STATE_LILYPAD_INVULNERABLE ||
                       mState == STATE_SQUASH_LOOK || mState == STATE_SQUASH_PRE_LAUNCH))
        return false;

    switch (mSeedType)
    {
    case SEED_JALAPENO:
    case SEED_CHERRYBOMB:
    case SEED_DOOMSHROOM:
    case SEED_ICESHROOM:
    case SEED_HYPNOSHROOM:
        return mIsAsleep;
    case SEED_POTATOMINE:
        return mState == STATE_NOTREADY;
    case SEED_BLOVER:
        DoSpecial(ownerNowNs, visualNowNs, animationNowNs);
        return false;
    default:
        return true;
    }
}

void Plant::ReceiveBite(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs,
                        int damage, bool allowNutBonus)
{
    if (gLawnApp->IsIZombieLevel())
    {
        if (allowNutBonus && (mSeedType == SEED_WALLNUT || mSeedType == SEED_TALLNUT || mSeedType == SEED_PUMPKINSHELL))
            damage *= 2;
        else if (mSeedType == SEED_SUNFLOWER && damage > 0)
            mBoard->mChallenge->IZombiePlantDropRemainingSun(this, mPlantHealth - damage);
    }

    TakeDamage(damage);
    mRecentlyEatenEndTimeNs = ownerNowNs + 500'000'000;
    if (mPlantHealth > 0)
        return;

    gLawnApp->PlaySample(SOUND_GULP);
    ++mBoard->mPlantsEaten;
    Die(ownerNowNs, visualNowNs, animationNowNs);
    mBoard->mChallenge->ZombieAtePlant(this);

    if (mBoard->mLevel >= 2 && mBoard->mLevel <= 4 && gLawnApp->IsFirstTimeAdventureMode() &&
        mPlantCol > 4 && BoardState::plants.Size() < 15 && mSeedType == SEED_PEASHOOTER)
    {
        mBoard->DisplayAdvice(gStr.ADVICE_PEASHOOTER_DIED, MESSAGE_STYLE_HINT_TALL_FAST, ADVICE_PEASHOOTER_DIED);
    }
}

//0x45DB60
// GOTY @Patoke: 0x461483
void Plant::PlantInitialize(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theGridX, int theGridY, SeedType theSeedType, SeedType theImitaterType, MagnetPool* magnetPool)
{
    struct PlantInitLocals
    {
    Reanimation* mBodyReanim;
    ReanimationType mReanimationType;
    };

    static constexpr auto PlantInitPeashooter = [](std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, Plant& p, PlantInitLocals& lc)
    {
    if (lc.mBodyReanim)
    {
    lc.mBodyReanim->ApplyRate(RandRangeFloat(15.0f, 20.0f));
    Reanimation* aHeadReanim = gLawnApp->NewReanimationPtr(0.0f, 0.0f, p.DrawPlacement().Shifted(2), lc.mReanimationType, animationNowNs);
    aHeadReanim->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
    aHeadReanim->ApplyRate(lc.mBodyReanim->mAnimRate);
    aHeadReanim->SetFramesForLayer(ReanimActions::Plant::anim_head_idle(aHeadReanim->mReanimationType));
    p.mHeads.ids[0] = gLawnApp->ReanimationGetID(aHeadReanim);

    const auto track = lc.mBodyReanim->TrackExists(ReanimTrackId::anim_stem)
        ? ReanimTrackId::anim_stem : ReanimTrackId::anim_idle;
    if (!lc.mBodyReanim->TrackExists(track))
        aHeadReanim->mReanimationHolder->InsertIndependent(p.mHeads.ids[0]);
    else if (!aHeadReanim->AttachToAnotherReanimation(lc.mBodyReanim, track, 1))
        p.mHeads.ids[0] = REANIMATIONID_NULL;
    }
    };

    static constexpr auto PlantInitCherrybomb = [](std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, Plant& p, PlantInitLocals& lc)
    {
    TOD_ASSERT(lc.mBodyReanim);

    if (p.IsInPlay())
    {
    p.mSpecialEndTimeNs = ReanimClock::Add(ownerNowNs, (100) * 10'000'000LL);

    lc.mBodyReanim->SetFramesForLayer(ReanimActions::Plant::anim_explode(lc.mBodyReanim->mReanimationType));
    lc.mBodyReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);

    gLawnApp->PlayFoley(FoleyType::FOLEY_REVERSE_EXPLOSION);
    }
    };

    static constexpr auto PlantInitPuffshroom = [](std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, Plant& p, PlantInitLocals& lc)
    {
    if (p.IsInPlay())
    {
    { p.mX += (Sexy::Rand(10) - 5); }
    p.mY += (Sexy::Rand(6) - 3);
    }
    };

    static constexpr auto PlantInitDefault = [](std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, Plant& p, PlantInitLocals& lc)
    {

    };

    mPlantCol = theGridX;
    mRow = theGridY;
    if (mBoard)
    {
        { mX = (mBoard->GridToPixelX(theGridX, theGridY)); }
        mY = (mBoard->GridToPixelY(theGridX, theGridY));
    }
    mShootingEndTimeNs = 0;
    mShakeOffsetX = 0.0f;
    mShakeOffsetY = 0.0f;
    (void)RandRangeInt(12, 18); // Preserve the retired sprite clock RNG draw.
    mState = PlantState::STATE_NOTREADY;

    mSquished = false;
    ResetTypeState(theSeedType, magnetPool);
    mImitaterType = theImitaterType;
    mPlantHealth = 300;
    mSpecialEndTimeNs = 0;
    mDisappearEndTimeNs = 0;
    mStateCountdown.Arm(ownerNowNs, 0);
    mParticleID = ParticleClusterID::PARTICLECLUSTERID_NULL;
    mBodyReanimID = ReanimationID::REANIMATIONID_NULL;
    mBlinkReanimID = ReanimationID::REANIMATIONID_NULL;
    mSleepingReanimID = ReanimationID::REANIMATIONID_NULL;
    mNextBlinkTimeNs = 0;
    mRecentlyEatenEndTimeNs = 0;
    mEatenFlashEndTimeNs = 0;
    mBeghouledFlashEndTimeNs = 0;
    mWidth = 80;
    mHeight = 80;
    if (MagnetItemCount(mSeedType))
        mMagnet.startTimeNs = ownerNowNs;
    else if (mSeedType == SEED_SQUASH)
        mSquash.startRow = mRow;
    const PlantDefinition& aPlantDef = GetPlantDefinition(theSeedType);
    mIsAsleep = false;
    mWakeUpEndTimeNs = 0;
    mOnBungeeState = PlantOnBungeeState::NOT_ON_BUNGEE;
    mPottedPlantIndex = -1;
    mLaunchPeriodNs = aPlantDef.mLaunchPeriodNs;
    RefreshDrawPlacement();

    Reanimation* aBodyReanim = nullptr;
    if (aPlantDef.mReanimationType != ReanimationType::REANIM_NONE)
    {
        float aOffsetY = PlantDrawHeightOffset(ownerNowNs, mBoard, this, mSeedType, mPlantCol, mRow);
        aBodyReanim = gLawnApp->NewReanimationPtr(0.0f, aOffsetY, DrawPlacement().Shifted(1), aPlantDef.mReanimationType, animationNowNs);
        aBodyReanim->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
        aBodyReanim->ApplyRate(RandRangeFloat(10.0f, 15.0f));

        if (const auto idle = ReanimActions::Common::anim_idle(aBodyReanim->mReanimationType); idle.Valid())
            aBodyReanim->SetFramesForLayer(idle);

        const auto* bowlingTrack = IsBowlingNut() && gLawnApp->IsWallnutBowlingLevel() ? aBodyReanim->RootTrack() : nullptr;
        if (bowlingTrack)
        {
            aBodyReanim->SetRootMotionRange();
            if (mSeedType == SeedType::SEED_WALLNUT || mSeedType == SeedType::SEED_EXPLODE_O_NUT)
                aBodyReanim->ApplyRate(RandRangeFloat(12.0f, 18.0f));
            else if (mSeedType == SeedType::SEED_GIANT_WALLNUT)
                aBodyReanim->ApplyRate(RandRangeFloat(6.0f, 10.0f));
        }

        mBodyReanimID = gLawnApp->ReanimationGetID(aBodyReanim);
        if (bowlingTrack)
            AdvanceRoot(*this, *aBodyReanim,
                mSeedType == SeedType::SEED_GIANT_WALLNUT ? -2.0f : -1.0f, 0, bowlingTrack);
        mNextBlinkTimeNs = ReanimClock::Add(ownerNowNs, (400 + Sexy::Rand(400)) * 10'000'000LL);
    }

    if (IsNocturnal(mSeedType) && mBoard && !mBoard->StageIsNight())
        SetSleeping(ownerNowNs, animationNowNs, true);

    const auto aLaunchStartNs = ownerNowNs;
    mLaunchWindowStartNs = aLaunchStartNs;
    mLaunchClockActive = false;
    mZenProductionCountdown.Arm(ownerNowNs, 0);
    std::int64_t aInitialLaunchDelay = 0;
    if (mLaunchPeriodNs > 0)
    {
        if (MakesSun())
            aInitialLaunchDelay = PlantLaunchClock::Uniform(300 * PlantLaunchClock::Tick,
                mLaunchPeriodNs / 2, [] { return Sexy::Rand(); });
        else
            aInitialLaunchDelay = PlantLaunchClock::Uniform(0, mLaunchPeriodNs,
                [] { return Sexy::Rand(); });
    }
    mNextLaunchTimeNs = PlantLaunchClock::Add(aLaunchStartNs, aInitialLaunchDelay);

    PlantInitLocals aInitLocals{aBodyReanim, aPlantDef.mReanimationType};
    const unsigned aSeedIndex = static_cast<unsigned>(theSeedType);
    if (aSeedIndex < static_cast<unsigned>(SeedType::NUM_SEED_TYPES))
    {
        switch (theSeedType)
        {
        case SeedType::SEED_PEASHOOTER:
        case SeedType::SEED_SNOWPEA:
        case SeedType::SEED_REPEATER:
        case SeedType::SEED_GATLINGPEA:
        case SeedType::SEED_LEFTPEATER:
            PlantInitPeashooter(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
            break;
        case SeedType::SEED_CHERRYBOMB:
        case SeedType::SEED_JALAPENO:
            PlantInitCherrybomb(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
            break;
        case SeedType::SEED_WALLNUT:
        case SeedType::SEED_GIANT_WALLNUT: {
            this->mPlantHealth = 4000;
            this->mNextBlinkTimeNs = ReanimClock::Add(ownerNowNs, (1000 + Sexy::Rand(1000)) * 10'000'000LL);
            break;
        }
        case SeedType::SEED_POTATOMINE: {
            TOD_ASSERT(aInitLocals.mBodyReanim);

            aInitLocals.mBodyReanim->ApplyRate(12.0f);

            if (this->IsInPlay())
            {
                aInitLocals.mBodyReanim->ApplyLook(ReanimLook::MineBody);
                this->mStateCountdown.Arm(ownerNowNs, 1500);
            }
            else
            {
                aInitLocals.mBodyReanim->SetFramesForLayer(ReanimActions::PotatoMine::anim_armed);
                this->mState = PlantState::STATE_POTATO_ARMED;
            }
            break;
        }
        case SeedType::SEED_CHOMPER:
        case SeedType::SEED_SCAREDYSHROOM:
            this->mState = PlantState::STATE_READY;
            break;
        case SeedType::SEED_PUFFSHROOM:
        case SeedType::SEED_SEASHROOM:
            PlantInitPuffshroom(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
            break;
        case SeedType::SEED_SUNSHROOM: {
            TOD_ASSERT(aInitLocals.mBodyReanim);

            aInitLocals.mBodyReanim->mFrameBasePose = 6;

            if (this->IsInPlay())
            {
                {
                    this->mX += (Sexy::Rand(10) - 5);
                }
                this->mY += (Sexy::Rand(10) - 5);
            }
            else if (this->mIsAsleep)
                aInitLocals.mBodyReanim->SetFramesForLayer(ReanimActions::SunShroom::anim_bigsleep);
            else
                aInitLocals.mBodyReanim->SetFramesForLayer(ReanimActions::SunShroom::anim_bigidle);

            this->mState = PlantState::STATE_SUNSHROOM_SMALL;
            this->mStateCountdown.Arm(ownerNowNs, 12000);
            break;
        }
        case SeedType::SEED_GRAVEBUSTER: {
            TOD_ASSERT(aInitLocals.mBodyReanim);

            if (this->IsInPlay())
            {
                aInitLocals.mBodyReanim->SetFramesForLayer(ReanimActions::Gravebuster::anim_land);
                aInitLocals.mBodyReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);

                this->mState = PlantState::STATE_GRAVEBUSTER_LANDING;
                gLawnApp->PlayFoley(FoleyType::FOLEY_GRAVEBUSTERCHOMP);
            }
            break;
        }
        case SeedType::SEED_LILYPAD: {
            if (this->IsInPlay())
            {
                this->mState = PlantState::STATE_LILYPAD_INVULNERABLE;
                this->mStateCountdown.Arm(ownerNowNs, 100);
            }
            break;
        }
        case SeedType::SEED_THREEPEATER: {
            TOD_ASSERT(aInitLocals.mBodyReanim);

            aInitLocals.mBodyReanim->ApplyRate(RandRangeFloat(15.0f, 20.0f));
            Reanimation* aHeadReanim1 =
                gLawnApp->NewReanimationPtr(0.0f, 0.0f, this->DrawPlacement().Shifted(2), aInitLocals.mReanimationType, animationNowNs);
            aHeadReanim1->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
            aHeadReanim1->ApplyRate(aInitLocals.mBodyReanim->mAnimRate);
            aHeadReanim1->SetFramesForLayer(ReanimActions::ThreePeater::anim_head_idle1);
            if (aHeadReanim1->AttachToAnotherReanimation(aInitLocals.mBodyReanim, ReanimTracks::ThreePeater::anim_head1, 1))
                this->mHeads.ids[0] = gLawnApp->ReanimationGetID(aHeadReanim1);
            else
                this->mHeads.ids[0] = REANIMATIONID_NULL;

            Reanimation* aHeadReanim2 =
                gLawnApp->NewReanimationPtr(0.0f, 0.0f, this->DrawPlacement().Shifted(2), aInitLocals.mReanimationType, animationNowNs);
            aHeadReanim2->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
            aHeadReanim2->ApplyRate(aInitLocals.mBodyReanim->mAnimRate);
            aHeadReanim2->SetFramesForLayer(ReanimActions::ThreePeater::anim_head_idle2);
            if (aHeadReanim2->AttachToAnotherReanimation(aInitLocals.mBodyReanim, ReanimTracks::ThreePeater::anim_head2, 1))
                this->mHeads.ids[1] = gLawnApp->ReanimationGetID(aHeadReanim2);
            else
                this->mHeads.ids[1] = REANIMATIONID_NULL;

            Reanimation* aHeadReanim3 =
                gLawnApp->NewReanimationPtr(0.0f, 0.0f, this->DrawPlacement().Shifted(2), aInitLocals.mReanimationType, animationNowNs);
            aHeadReanim3->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
            aHeadReanim3->ApplyRate(aInitLocals.mBodyReanim->mAnimRate);
            aHeadReanim3->SetFramesForLayer(ReanimActions::ThreePeater::anim_head_idle3);
            if (aHeadReanim3->AttachToAnotherReanimation(aInitLocals.mBodyReanim, ReanimTracks::ThreePeater::anim_head3, 1))
                this->mHeads.ids[2] = gLawnApp->ReanimationGetID(aHeadReanim3);
            else
                this->mHeads.ids[2] = REANIMATIONID_NULL;
            break;
        }
        case SeedType::SEED_TANGLEKELP:
        case SeedType::SEED_MAGNETSHROOM:
        case SeedType::SEED_GOLD_MAGNET: {
            TOD_ASSERT(aInitLocals.mBodyReanim);
            aInitLocals.mBodyReanim->SetTruncateDisappearingFramesAll(false);
            break;
        }
        case SeedType::SEED_TORCHWOOD:
        case SeedType::SEED_SPROUT:

            break;
        case SeedType::SEED_TALLNUT: {
            this->mPlantHealth = 8000;
            this->mHeight = 80;
            this->mNextBlinkTimeNs = ReanimClock::Add(ownerNowNs, (1000 + Sexy::Rand(1000)) * 10'000'000LL);
            break;
        }
        case SeedType::SEED_PLANTERN: {
            this->mStateCountdown.Arm(ownerNowNs, 50);

            if (!this->mIsOnBoard || gLawnApp->mGameMode != GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
            {
                this->AddAttachedParticle(ownerNowNs, (this->mX) + 40, (this->mY) + 40,
                                          BoardDrawPlacement::OnScreen(ScreenDrawPass::Fog, 1), ParticleEffect::PARTICLE_LANTERN_SHINE);
            }
            if (this->IsInPlay())
            {
                gLawnApp->PlaySample(Sexy::SOUND_PLANTERN);
            }
            break;
        }
        case SeedType::SEED_CACTUS:
            this->mState = PlantState::STATE_CACTUS_LOW;
            break;
        case SeedType::SEED_BLOVER: {
            this->mSpecialEndTimeNs = ReanimClock::Add(ownerNowNs, (50) * 10'000'000LL);

            if (this->IsInPlay())
            {
                aInitLocals.mBodyReanim->SetFramesForLayer(ReanimActions::Blover::anim_blow);
                aInitLocals.mBodyReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);
                aInitLocals.mBodyReanim->ApplyRate(20.0f);
            }
            else
            {
                aInitLocals.mBodyReanim->SetFramesForLayer(ReanimActions::Common::anim_idle(aPlantDef.mReanimationType));
                aInitLocals.mBodyReanim->ApplyRate(10.0f);
            }
            break;
        }
        case SeedType::SEED_SPLITPEA: {
            TOD_ASSERT(aInitLocals.mBodyReanim);

            aInitLocals.mBodyReanim->ApplyRate(RandRangeFloat(15.0f, 20.0f));
            Reanimation* aHeadReanim1 =
                gLawnApp->NewReanimationPtr(0.0f, 0.0f, this->DrawPlacement().Shifted(2), aInitLocals.mReanimationType, animationNowNs);
            aHeadReanim1->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
            aHeadReanim1->ApplyRate(aInitLocals.mBodyReanim->mAnimRate);
            aHeadReanim1->SetFramesForLayer(ReanimActions::SplitPea::anim_head_idle);
            if (aHeadReanim1->AttachToAnotherReanimation(aInitLocals.mBodyReanim, ReanimTracks::SplitPea::anim_idle))
                this->mHeads.ids[0] = gLawnApp->ReanimationGetID(aHeadReanim1);
            else
                this->mHeads.ids[0] = REANIMATIONID_NULL;

            Reanimation* aHeadReanim2 =
                gLawnApp->NewReanimationPtr(0.0f, 0.0f, this->DrawPlacement().Shifted(2), aInitLocals.mReanimationType, animationNowNs);
            aHeadReanim2->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
            aHeadReanim2->ApplyRate(aInitLocals.mBodyReanim->mAnimRate);
            aHeadReanim2->SetFramesForLayer(ReanimActions::SplitPea::anim_splitpea_idle);
            if (aHeadReanim2->AttachToAnotherReanimation(aInitLocals.mBodyReanim, ReanimTracks::SplitPea::anim_idle))
                this->mHeads.ids[1] = gLawnApp->ReanimationGetID(aHeadReanim2);
            else
                this->mHeads.ids[1] = REANIMATIONID_NULL;
            break;
        }
        case SeedType::SEED_PUMPKINSHELL: {
            this->mPlantHealth = 4000;
            this->mWidth = 120;

            TOD_ASSERT(aInitLocals.mBodyReanim);
            break;
        }
        case SeedType::SEED_FLOWERPOT: {
            if (this->IsInPlay())
            {
                this->mState = PlantState::STATE_FLOWERPOT_INVULNERABLE;
                this->mStateCountdown.Arm(ownerNowNs, 100);
            }
            break;
        }
        case SeedType::SEED_KERNELPULT: {
            TOD_ASSERT(aInitLocals.mBodyReanim);
            aInitLocals.mBodyReanim->ApplyLook(ReanimLook::Kernel);
            break;
        }
        case SeedType::SEED_INSTANT_COFFEE:
            this->mSpecialEndTimeNs = ReanimClock::Add(ownerNowNs, (100) * 10'000'000LL);
            break;
        case SeedType::SEED_GARLIC: {
            TOD_ASSERT(aInitLocals.mBodyReanim);
            this->mPlantHealth = 400;
            aInitLocals.mBodyReanim->SetTruncateDisappearingFramesAll(false);
            break;
        }
        case SeedType::SEED_MARIGOLD: {
            TOD_ASSERT(aInitLocals.mBodyReanim);
            aInitLocals.mBodyReanim->ApplyRate(RandRangeFloat(15.0f, 20.0f));
            break;
        }
        case SeedType::SEED_SPIKEROCK: {
            this->mPlantHealth = 450;
            TOD_ASSERT(aInitLocals.mBodyReanim);
            break;
        }
        case SeedType::SEED_COBCANNON: {
            if (this->IsInPlay())
            {
                this->mState = PlantState::STATE_COBCANNON_ARMING;
                this->mStateCountdown.Arm(ownerNowNs, 500);

                TOD_ASSERT(aInitLocals.mBodyReanim);
                aInitLocals.mBodyReanim->SetFramesForLayer(ReanimActions::CobCannon::anim_unarmed_idle);
            }
            break;
        }
        case SeedType::SEED_IMITATER: {
            TOD_ASSERT(aInitLocals.mBodyReanim);
            aInitLocals.mBodyReanim->ApplyRate(RandRangeFloat(25.0f, 30.0f));
            this->mStateCountdown.Arm(ownerNowNs, 200);
            break;
        }
        case SeedType::SEED_EXPLODE_O_NUT: {
            this->mPlantHealth = 4000;
            this->mNextBlinkTimeNs = ReanimClock::Add(ownerNowNs, (1000 + Sexy::Rand(1000)) * 10'000'000LL);
            aInitLocals.mBodyReanim->mColorOverride = Color(255, 64, 64);
            break;
        }
        default:
            PlantInitDefault(ownerNowNs, visualNowNs, animationNowNs, *this, aInitLocals);
            break;
        }
    }


    if ((gLawnApp->mGameMode == GameMode::GAMEMODE_LIMBO_BIG_TIME) &&
        (theSeedType == SeedType::SEED_WALLNUT || theSeedType == SeedType::SEED_SUNFLOWER || theSeedType == SeedType::SEED_MARIGOLD))
    {
        mPlantHealth *= 2;
    }
    mPlantMaxHealth = mPlantHealth;

    if (mSeedType != SeedType::SEED_FLOWERPOT && mIsOnBoard)
    {
        TOD_ASSERT(mBoard);
        Plant* aFlowerPot = mBoard->GetFlowerPotAt(mPlantCol, mRow);
        if (aFlowerPot)
            gLawnApp->ReanimationGet(aFlowerPot->mBodyReanimID)->ApplyRate(0.0f);
    }
}

//0x45E7C0
void Plant::RefreshDrawPlacement()
{
    PLANT_ORDER anOrder = PLANT_ORDER::PLANT_ORDER_NORMAL;
    int aPass = BoardDrawPlacement::kPlant;

    SeedType aSeedType = mSeedType;
    if (mSeedType == SeedType::SEED_IMITATER && mImitaterType != SeedType::SEED_NONE)
        aSeedType = mImitaterType;

    if (gLawnApp->IsWallnutBowlingLevel())
    {
        aPass = BoardDrawPlacement::kProjectile;
    }
    else if (aSeedType == SeedType::SEED_PUMPKINSHELL)
    {
        anOrder = PLANT_ORDER::PLANT_ORDER_PUMPKIN;
    }
    else if (IsFlying(aSeedType))
    {
        anOrder = PLANT_ORDER::PLANT_ORDER_FLYER;
    }
    else if (aSeedType == SeedType::SEED_FLOWERPOT || (aSeedType == SeedType::SEED_LILYPAD && gLawnApp->mGameMode != GameMode::GAMEMODE_LIMBO_ZEN_GARDEN))
    {
        anOrder = PLANT_ORDER::PLANT_ORDER_LILYPAD;
    }

    mDrawPlacement = BoardDrawPlacement::LawnRow(mRow, aPass + static_cast<int>(anOrder * 5 - mX + 800));
}

void Plant::SetGardenDrawPosition(int thePosition)
{
    mDrawPlacement = BoardDrawPlacement::LawnRow(0, BoardDrawPlacement::kPlant + thePosition);
}

bool Plant::DrawsAfter(const Plant& theOther) const
{
    return theOther.mDrawPlacement < mDrawPlacement;
}

//0x45E860
void Plant::SetSleeping(std::int64_t ownerNowNs, std::int64_t animationNowNs, bool theIsAsleep)
{
    if (mIsAsleep == theIsAsleep || NotOnGround())
        return;

    mIsAsleep = theIsAsleep;
    if (theIsAsleep)
    {
        float aPosX = (mX) + 50.0f;
        float aPosY = (mY) + 40.0f;
        if (mSeedType == SeedType::SEED_FUMESHROOM)
            aPosX += 12.0f;
        else if (mSeedType == SeedType::SEED_SCAREDYSHROOM)
            aPosY -= 20.0f;
        else if (mSeedType == SeedType::SEED_GLOOMSHROOM)
            aPosY -= 12.0f;

        Reanimation* aSleepReanim = gLawnApp->NewReanimationPtr(aPosX, aPosY, DrawPlacement().Shifted(2), ReanimationType::REANIM_SLEEPING, animationNowNs);

        aSleepReanim->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
        aSleepReanim->ApplyRate(RandRangeFloat(6.0f, 8.0f));
        aSleepReanim->SeekRatio(RandRangeFloat(0.0f, 0.9f));
        mSleepingReanimID = gLawnApp->ReanimationGetID(aSleepReanim);
    }
    else
    {
        gLawnApp->RemoveReanimation(mSleepingReanimID);
        mSleepingReanimID = ReanimationID::REANIMATIONID_NULL;
    }

    Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);

    if (aBodyReanim == nullptr)
        return;

    if (theIsAsleep)
    {
        if (!IsInPlay() && mSeedType == SeedType::SEED_SUNSHROOM)
        {
            aBodyReanim->SetFramesForLayer(ReanimActions::SunShroom::anim_bigsleep);
        }
        else if (const auto sleep = ReanimActions::Plant::anim_sleep(aBodyReanim->mReanimationType); sleep.Valid())
        {
            const auto aAnimPhase = aBodyReanim->SamplePlayback().phaseNs;
            const auto aAnimPeriod = aBodyReanim->mPeriodNs;
            aBodyReanim->StartBlend(200ms);
            aBodyReanim->SetFramesForLayer(sleep);
            aBodyReanim->Seek(aAnimPhase, aAnimPeriod);
        }
        else
        {
            aBodyReanim->ApplyRate(1.0f);
        }

        EndBlink();
    }
    else
    {
        if (!IsInPlay() && mSeedType == SeedType::SEED_SUNSHROOM)
        {
            aBodyReanim->SetFramesForLayer(ReanimActions::SunShroom::anim_bigidle);
        }
        else if (const auto idle = ReanimActions::Common::anim_idle(aBodyReanim->mReanimationType); idle.Valid())
        {
            const auto aAnimPhase = aBodyReanim->SamplePlayback().phaseNs;
            const auto aAnimPeriod = aBodyReanim->mPeriodNs;
            aBodyReanim->StartBlend(200ms);
            aBodyReanim->SetFramesForLayer(idle);
            aBodyReanim->Seek(aAnimPhase, aAnimPeriod);
        }

        if (aBodyReanim->mAnimRate < 2.0f && IsInPlay())
            aBodyReanim->ApplyRate(RandRangeFloat(10.0f, 15.0f));
    }
}

//0x45EB10
int Plant::GetDamageRangeFlags(PlantWeapon thePlantWeapon)
{
	// 伤害范围标志：按 SeedType × PlantWeapon（0=主 1=副）双列直查，行序 = 枚举序。
	// 原 switch 的 CACTUS 武器条件支与 default=1 已并入表（未列出类型 {1,1}）。
	static constexpr uint8_t kDamageRangeFlags[][2] = {
		/* SEED_PEASHOOTER        */ { 1, 1 },
		/* SEED_SUNFLOWER         */ { 1, 1 },
		/* SEED_CHERRYBOMB        */ { 127, 127 },
		/* SEED_WALLNUT           */ { 1, 1 },
		/* SEED_POTATOMINE        */ { 77, 77 },
		/* SEED_SNOWPEA           */ { 1, 1 },
		/* SEED_CHOMPER           */ { 9, 9 },
		/* SEED_REPEATER          */ { 1, 1 },
		/* SEED_PUFFSHROOM        */ { 9, 9 },
		/* SEED_SUNSHROOM         */ { 1, 1 },
		/* SEED_FUMESHROOM        */ { 9, 9 },
		/* SEED_GRAVEBUSTER       */ { 1, 1 },
		/* SEED_HYPNOSHROOM       */ { 1, 1 },
		/* SEED_SCAREDYSHROOM     */ { 1, 1 },
		/* SEED_ICESHROOM         */ { 1, 1 },
		/* SEED_DOOMSHROOM        */ { 127, 127 },
		/* SEED_LILYPAD           */ { 1, 1 },
		/* SEED_SQUASH            */ { 13, 13 },
		/* SEED_THREEPEATER       */ { 1, 1 },
		/* SEED_TANGLEKELP        */ { 5, 5 },
		/* SEED_JALAPENO          */ { 127, 127 },
		/* SEED_SPIKEWEED         */ { 1, 1 },
		/* SEED_TORCHWOOD         */ { 1, 1 },
		/* SEED_TALLNUT           */ { 1, 1 },
		/* SEED_SEASHROOM         */ { 9, 9 },
		/* SEED_PLANTERN          */ { 1, 1 },
		/* SEED_CACTUS            */ { 2, 1 },
		/* SEED_BLOVER            */ { 1, 1 },
		/* SEED_SPLITPEA          */ { 1, 1 },
		/* SEED_STARFRUIT         */ { 1, 1 },
		/* SEED_PUMPKINSHELL      */ { 1, 1 },
		/* SEED_MAGNETSHROOM      */ { 1, 1 },
		/* SEED_CABBAGEPULT       */ { 13, 13 },
		/* SEED_FLOWERPOT         */ { 1, 1 },
		/* SEED_KERNELPULT        */ { 13, 13 },
		/* SEED_INSTANT_COFFEE    */ { 1, 1 },
		/* SEED_GARLIC            */ { 1, 1 },
		/* SEED_UMBRELLA          */ { 1, 1 },
		/* SEED_MARIGOLD          */ { 1, 1 },
		/* SEED_MELONPULT         */ { 13, 13 },
		/* SEED_GATLINGPEA        */ { 1, 1 },
		/* SEED_TWINSUNFLOWER     */ { 1, 1 },
		/* SEED_GLOOMSHROOM       */ { 9, 9 },
		/* SEED_CATTAIL           */ { 11, 11 },
		/* SEED_WINTERMELON       */ { 13, 13 },
		/* SEED_GOLD_MAGNET       */ { 1, 1 },
		/* SEED_SPIKEROCK         */ { 1, 1 },
		/* SEED_COBCANNON         */ { 127, 127 },
		/* SEED_IMITATER          */ { 1, 1 },
		/* SEED_EXPLODE_O_NUT     */ { 1, 1 },
		/* SEED_GIANT_WALLNUT     */ { 17, 17 },
		/* SEED_SPROUT            */ { 1, 1 },
		/* SEED_LEFTPEATER        */ { 1, 1 },
	};
	static_assert(sizeof(kDamageRangeFlags) / sizeof(kDamageRangeFlags[0]) == (int)SeedType::NUM_SEED_TYPES,
		"伤害范围槽位须与 SeedType 枚举同步");
	return kDamageRangeFlags[mSeedType][(int)thePlantWeapon];
}
//0x45EBD0
bool Plant::IsOnHighGround()
{
    return mBoard && mBoard->mGridSquareType[mPlantCol][mRow] == GridSquareType::GRIDSQUARE_HIGH_GROUND;
}

//0x45EC00
void Plant::SpikeRockTakeDamage(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);


    SpikeweedAttack(ownerNowNs);

    TakeDamage(50);
    if (mPlantHealth <= 300)
    {
        aBodyReanim->ApplyLook(ReanimLook::LostSpike3);
    }
    if (mPlantHealth <= 150)
    {
        aBodyReanim->ApplyLook(ReanimLook::LostSpike2);
    }
    if (mPlantHealth <= 0)
    {
        gLawnApp->PlayFoley(FoleyType::FOLEY_SQUISH);
        Die(ownerNowNs, visualNowNs, animationNowNs);
    }
}

bool Plant::IsSpiky()
{
    // 2026-10-04 标志字表化：裸 mSeedType 判定保留（模仿者地刺不认=原语义）
    return (PlantFlagsOf(mSeedType) & PlantFlags::Spiky) != 0;
}

//0x45ED00
void Plant::DoRowAreaDamage(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theDamage, unsigned int theDamageFlags)
{
    int aDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
    Rect aAttackRect = GetPlantAttackRect(PlantWeapon::WEAPON_PRIMARY);

    const int range = mSeedType == SEED_GLOOMSHROOM ? 1 : 0;
    ZombieRowCursor cursor;
    while (auto* aZombie = mBoard->NextDamageTarget(mRow, range, ZombieSide::Normal, cursor))
    {
        if (!aZombie->MayOverlapX(aAttackRect.mX, aAttackRect.mX + aAttackRect.mWidth))
            continue;
        if (aZombie->mOnHighGround == IsOnHighGround() && aZombie->EffectedByDamage(aDamageRangeFlags))
        {
            Rect aZombieRect = aZombie->GetHorizontalZombieRect();
            if (GetRectOverlap(aAttackRect, aZombieRect) > 0)
            {
                int aDamage = theDamage;
                if ((aZombie->mZombieType == ZombieType::ZOMBIE_ZAMBONI || aZombie->mZombieType == ZombieType::ZOMBIE_CATAPULT) &&
                    (TestBit(theDamageFlags, DamageFlags::DAMAGE_SPIKE)))
                {
                    aDamage = 1800;

                    if (mSeedType == SeedType::SEED_SPIKEROCK)
                    {
                        SpikeRockTakeDamage(ownerNowNs, visualNowNs, animationNowNs);
                    }
                    else
                    {
                        Die(ownerNowNs, visualNowNs, animationNowNs);
                    }
                }

                aZombie->TakeDamage(ownerNowNs, visualNowNs, animationNowNs, aDamage, theDamageFlags);
                gLawnApp->PlayFoley(FoleyType::FOLEY_SPLAT);
            }
        }
    }
}

//0x45EEA0
TodParticleCluster* Plant::AddAttachedParticle(std::int64_t ownerNowNs, int thePosX, int thePosY, BoardDrawPlacement thePlacement, ParticleEffect theEffect)
{
    TodParticleCluster* aParticle = gLawnApp->ParticleTryToGet(mParticleID);
    if (aParticle)
        aParticle->ParticleClusterDie();

    TodParticleCluster* aNewParticle = gLawnApp->AddTodParticle(thePosX, thePosY, thePlacement, theEffect, ownerNowNs);
    if (aNewParticle)
        mParticleID = gLawnApp->ParticleGetID(aNewParticle);

    return aNewParticle;
}

static bool UsesLobbedAim(SeedType seed)
{
    return seed == SEED_CABBAGEPULT || seed == SEED_KERNELPULT ||
        seed == SEED_MELONPULT || seed == SEED_WINTERMELON;
}

//0x45EF10
bool Plant::FindTargetAndFire(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theRow, PlantWeapon thePlantWeapon)
{
    if (!HasTargetZombie(theRow, thePlantWeapon))
        return false;

    EndBlink();
    if (mSeedType == SeedType::SEED_SPLITPEA && thePlantWeapon == PlantWeapon::WEAPON_SECONDARY)
    {
        Reanimation* aHeadReanim2 = gLawnApp->ReanimationGet(HeadID(1));

        aHeadReanim2->StartBlend(200ms);
        aHeadReanim2->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);
        aHeadReanim2->ApplyRate(35.0f);
        aHeadReanim2->SetFramesForLayer(ReanimActions::SplitPea::anim_splitpea_shooting);
        mShootingEndTimeNs = ReanimClock::Add(ownerNowNs, 26 * PlantLaunchClock::Tick);
    }
    else if (Reanimation* aHeadReanim = gLawnApp->ReanimationTryToGet(HeadID(0));
             aHeadReanim && ReanimActions::Plant::anim_shooting(aHeadReanim->mReanimationType).Valid())
    {
        aHeadReanim->StartBlend(200ms);
        aHeadReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);
        aHeadReanim->ApplyRate(35.0f);
        aHeadReanim->SetFramesForLayer(ReanimActions::Plant::anim_shooting(aHeadReanim->mReanimationType));

        mShootingEndTimeNs = ReanimClock::Add(ownerNowNs, 35 * PlantLaunchClock::Tick);
        if (mSeedType == SeedType::SEED_REPEATER || mSeedType == SeedType::SEED_SPLITPEA || mSeedType == SeedType::SEED_LEFTPEATER)
        {
            aHeadReanim->ApplyRate(45.0f);
            mShootingEndTimeNs = ReanimClock::Add(ownerNowNs, 26 * PlantLaunchClock::Tick);
        }
        else if (mSeedType == SeedType::SEED_GATLINGPEA)
        {
            aHeadReanim->ApplyRate(38.0f);
            mShootingEndTimeNs = ReanimClock::Add(ownerNowNs, 100 * PlantLaunchClock::Tick);
        }
    }
    else if (mState == PlantState::STATE_CACTUS_HIGH)
    {
        PlayBodyReanim(ownerNowNs, ReanimActions::Cactus::anim_shootinghigh, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 35.0f);
        mShootingEndTimeNs = ReanimClock::Add(ownerNowNs, 23 * PlantLaunchClock::Tick);
    }
    else if (mSeedType == SeedType::SEED_GLOOMSHROOM)
    {
        PlayBodyReanim(ownerNowNs, ReanimActions::GloomShroom::anim_shooting, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 14.0f);
        mShootingEndTimeNs = ReanimClock::Add(ownerNowNs, 200 * PlantLaunchClock::Tick);
    }
    else if (mSeedType == SeedType::SEED_CATTAIL)
    {
        PlayBodyReanim(ownerNowNs, ReanimActions::Cattail::anim_shooting, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 30.0f);
        mShootingEndTimeNs = ReanimClock::Add(ownerNowNs, 50 * PlantLaunchClock::Tick);
    }
    else if (Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);
             aBodyReanim && ReanimActions::Plant::anim_shooting(aBodyReanim->mReanimationType).Valid())
    {
        PlayBodyReanim(ownerNowNs, ReanimActions::Plant::anim_shooting(aBodyReanim->mReanimationType), ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 35.0f);

        // 射击节奏（cs）：按 SeedType 槽位直查（行序 = 枚举序，未列出 = 29）。
        // 玉米粒炮 1/4 概率黄油弹道特判保留在表外。
        if (mSeedType == SeedType::SEED_KERNELPULT && Sexy::Rand(4) == 0)
        {
            aBodyReanim->ApplyLook(ReanimLook::Butter);
            mState = PlantState::STATE_KERNELPULT_BUTTER;
        }
        static constexpr uint8_t kShootingCounter[] = {
            29,  // SEED_PEASHOOTER
            29,  // SEED_SUNFLOWER
            29,  // SEED_CHERRYBOMB
            29,  // SEED_WALLNUT
            29,  // SEED_POTATOMINE
            29,  // SEED_SNOWPEA
            29,  // SEED_CHOMPER
            29,  // SEED_REPEATER
            29,  // SEED_PUFFSHROOM
            29,  // SEED_SUNSHROOM
            50,  // SEED_FUMESHROOM
            29,  // SEED_GRAVEBUSTER
            29,  // SEED_HYPNOSHROOM
            25,  // SEED_SCAREDYSHROOM
            29,  // SEED_ICESHROOM
            29,  // SEED_DOOMSHROOM
            29,  // SEED_LILYPAD
            29,  // SEED_SQUASH
            29,  // SEED_THREEPEATER
            29,  // SEED_TANGLEKELP
            29,  // SEED_JALAPENO
            29,  // SEED_SPIKEWEED
            29,  // SEED_TORCHWOOD
            29,  // SEED_TALLNUT
            29,  // SEED_SEASHROOM
            29,  // SEED_PLANTERN
            35,  // SEED_CACTUS
            29,  // SEED_BLOVER
            29,  // SEED_SPLITPEA
            29,  // SEED_STARFRUIT
            29,  // SEED_PUMPKINSHELL
            29,  // SEED_MAGNETSHROOM
            32,  // SEED_CABBAGEPULT
            29,  // SEED_FLOWERPOT
            30,  // SEED_KERNELPULT
            29,  // SEED_INSTANT_COFFEE
            29,  // SEED_GARLIC
            29,  // SEED_UMBRELLA
            29,  // SEED_MARIGOLD
            36,  // SEED_MELONPULT
            29,  // SEED_GATLINGPEA
            29,  // SEED_TWINSUNFLOWER
            29,  // SEED_GLOOMSHROOM
            29,  // SEED_CATTAIL
            36,  // SEED_WINTERMELON
            29,  // SEED_GOLD_MAGNET
            29,  // SEED_SPIKEROCK
            29,  // SEED_COBCANNON
            29,  // SEED_IMITATER
            29,  // SEED_EXPLODE_O_NUT
            29,  // SEED_GIANT_WALLNUT
            29,  // SEED_SPROUT
            29,  // SEED_LEFTPEATER
        };
        static_assert(sizeof(kShootingCounter) / sizeof(kShootingCounter[0]) == (int)SeedType::NUM_SEED_TYPES,
            "射击节奏槽位须与 SeedType 枚举同步");
        mShootingEndTimeNs = ReanimClock::Add(ownerNowNs, kShootingCounter[mSeedType] * PlantLaunchClock::Tick);
    }
    else
    {
        // An immediate shot has no later animation event to resolve its aim.
        auto* target = UsesLobbedAim(mSeedType) ? FindTargetZombie(theRow, thePlantWeapon) : nullptr;
        Fire(ownerNowNs, visualNowNs, animationNowNs, target, theRow, thePlantWeapon);
    }

    return true;
}

//0x45F2A0
void Plant::LaunchThreepeater(std::int64_t ownerNowNs)
{
    int rowAbove = mRow - 1;
    int rowBelow = mRow + 1;

    if (HasTargetZombie(mRow) ||
        (mBoard->RowCanHaveZombies(rowAbove) && HasTargetZombie(rowAbove)) ||
        (mBoard->RowCanHaveZombies(rowBelow) && HasTargetZombie(rowBelow)))
    {
        Reanimation* aHeadReanim1 = gLawnApp->ReanimationGet(HeadID(0));

        Reanimation* aHeadReanim2 = gLawnApp->ReanimationGet(HeadID(1));

        Reanimation* aHeadReanim3 = gLawnApp->ReanimationGet(HeadID(2));


        if (mBoard->RowCanHaveZombies(rowBelow))
        {
            aHeadReanim1->StartBlend(100ms);
            aHeadReanim1->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);
            aHeadReanim1->ApplyRate(20.0f);
            aHeadReanim1->SetFramesForLayer(ReanimActions::ThreePeater::anim_shooting1);
        }

        aHeadReanim2->StartBlend(100ms);
        aHeadReanim2->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);
        aHeadReanim2->ApplyRate(20.0f);
        aHeadReanim2->SetFramesForLayer(ReanimActions::ThreePeater::anim_shooting2);

        if (mBoard->RowCanHaveZombies(rowAbove))
        {
            aHeadReanim3->StartBlend(100ms);
            aHeadReanim3->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);
            aHeadReanim3->ApplyRate(20.0f);
            aHeadReanim3->SetFramesForLayer(ReanimActions::ThreePeater::anim_shooting3);
        }

        mShootingEndTimeNs = ReanimClock::Add(ownerNowNs, 35 * PlantLaunchClock::Tick);
    }
}

//0x45F470
bool Plant::FindStarFruitTarget(std::int64_t ownerNowNs)
{
    if (mRecentlyEatenEndTimeNs > ownerNowNs)
        return true;

    int aDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
    int aCenterStarX = (mX) + 40;
    int aCenterStarY = (mY) + 40;

    // The rear ray is a pure existence test. Try its row before predicting
    // cross-row trajectories; bosses and non-cell actors stay in the fallback.
    for (const auto poolSlot : mBoard->NormalZombieSlotsInRow(mRow))
    {
        auto& target = BoardState::zombies[poolSlot];
        if (mBoard->IsZombieDeadAt(poolSlot))
            continue;
        const auto hit = target.GetHorizontalZombieRect();
        if (hit.mX + hit.mWidth < aCenterStarX && target.EffectedByDamage(aDamageRangeFlags, hit.mX))
            return true;
    }

    Zombie* aZombie = nullptr;
    // This is a read-only existence query. Stop at the first viable trajectory.
    for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::zombies.IsAllocated(poolSlot))
            continue;
        aZombie = &BoardState::zombies[poolSlot];
        if (mBoard->IsZombieDeadAt(poolSlot)) continue;
        if (aZombie->mMindControlled)
            continue;
        if (aZombie->mRow == mRow && static_cast<unsigned>(mRow) < MAX_GRID_SIZE_Y &&
            !(ZombieFlagsOf(aZombie->mZombieType) & ZombieFlags::Boss))
            continue;
        if (aZombie->EffectedByDamage(aDamageRangeFlags))
        {
            if (((ZombieFlagsOf(aZombie->mZombieType) & ZombieFlags::Boss) != 0) && mPlantCol >= 5)
                return true;

            if (aZombie->mRow == mRow)
            {
                const Rect aZombieRect = aZombie->GetHorizontalZombieRect();
                if (aZombieRect.mX + aZombieRect.mWidth < aCenterStarX)
                    return true;
            }
            else
            {
                Rect aZombieRect = aZombie->GetZombieRect();
                // The digger's extra width changes the trajectory test but not its lead origin.
                const int centerX = aZombieRect.mX + aZombieRect.mWidth / 2;
                if (aZombie->mZombieType == ZombieType::ZOMBIE_DIGGER)
                    aZombieRect.mWidth += 10;

                float aProjectileTime = Distance2D(aCenterStarX, aCenterStarY, aZombieRect.mX + aZombieRect.mWidth / 2, aZombieRect.mY + aZombieRect.mHeight / 2) / 3.33f;
                int aZombieHitX = aZombie->ZombieTargetLeadX(ownerNowNs, aProjectileTime, centerX) - aZombieRect.mWidth / 2;
                if ((aZombieHitX + aZombieRect.mWidth > aCenterStarX) && (aZombieHitX < aCenterStarX))
                    return true;

                int aCenterZombieX = aZombieHitX + aZombieRect.mWidth / 2;
                int aCenterZombieY = aZombieRect.mY + aZombieRect.mHeight / 2;
                // Both diagonal cones point right and are strictly inside +/-45 degrees.
                const int dx = aCenterZombieX - aCenterStarX;
                const int dy = abs(aCenterZombieY - aCenterStarY);
                // A 1:3 slope lies below even the shallowest 20 degree ray.
                if (dx < dy || dx > 3LL * dy)
                    continue;
                float angle = RAD_TO_DEG(atan2(aCenterZombieY - aCenterStarY, aCenterZombieX - aCenterStarX));
                if (abs(aZombie->mRow - mRow) < 2)
                {
                    if ((angle > 20.0f && angle < 40.0f) || (angle < -25.0f && angle > -45.0f))
                        return true;
                }
                else
                {
                    if ((angle > 25.0f && angle < 35.0f) || (angle < -28.0f && angle > -38.0f))
                        return true;
                }
            }
        }
    }

    return false;
}

//0x45F6E0
void Plant::LaunchStarFruit(std::int64_t ownerNowNs)
{
    if (FindStarFruitTarget(ownerNowNs))
    {
        PlayBodyReanim(ownerNowNs, ReanimActions::Starfruit::anim_shoot, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 28.0f);
        mShootingEndTimeNs = ReanimClock::Add(ownerNowNs, 40 * PlantLaunchClock::Tick);
    }
}

//0x45F720
void Plant::StarFruitFire()
{
    gLawnApp->PlayFoley(FoleyType::FOLEY_THROW);

    float aShootAngleX = cos(DEG_TO_RAD(30.0f)) * 3.33f;
    float aShootAngleY = sin(DEG_TO_RAD(30.0f)) * 3.33f;
    for (int i = 0; i < 5; i++)
    {
        Projectile* aProjectile = mBoard->AddProjectile((mX) + 25, (mY) + 25, DrawPlacement().Shifted(-1), mRow, ProjectileType::PROJECTILE_STAR);
        if (!aProjectile)
            break;
        aProjectile->mDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
        aProjectile->mMotionType = ProjectileMotion::MOTION_STAR;

        switch (i)
        {
        case 0:     aProjectile->mVelX = -3.33f;         aProjectile->mVelY = 0.0f;             break;
        case 1:     aProjectile->mVelX = 0.0f;          aProjectile->mVelY = 3.33f;             break;
        case 2:     aProjectile->mVelX = 0.0f;          aProjectile->mVelY = -3.33f;            break;
        case 3:     aProjectile->mVelX = aShootAngleX;  aProjectile->mVelY = aShootAngleY;      break;
        case 4:     aProjectile->mVelX = aShootAngleX;  aProjectile->mVelY = -aShootAngleY;     break;
        default:    TOD_ASSERT(false);                                                               break;
        }
    }
}

//0x45F8A0
void Plant::UpdateShooter(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, std::int64_t shootingProcessedUntilNs)
{
    mLaunchClockActive = true;
    const auto aNow = ownerNowNs;
    auto aWindowStart = mLaunchWindowStartNs;
    auto aShootingCursor = shootingProcessedUntilNs == INT64_MIN ? aWindowStart : shootingProcessedUntilNs;
    const auto aDrainShooting = [&](std::int64_t untilNs) {
        if (untilNs <= aShootingCursor)
            return;
        UpdateShooting(untilNs, visualNowNs, animationNowNs, aShootingCursor);
        aShootingCursor = untilNs;
    };
    const auto aStartAt = [&](std::int64_t eventNs, auto&& start) {
        aDrainShooting(eventNs);
        if (eventNs == aNow)
        {
            start(eventNs);
            return;
        }
        struct AnimationState {Reanimation* animation;std::uint32_t generation;};
        std::array<AnimationState,4> animations{};
        int count=0;
        for (const auto id : {mBodyReanimID,HeadID(0),HeadID(1),HeadID(2)})
            if (auto* animation=gLawnApp->ReanimationTryToGet(id))
                animations[count++]={animation,animation->mPlaybackGeneration};
        start(eventNs);
        // Only newly restarted one-shot attacks inherit this step's elapsed
        // part. Split Pea also restores/synchronizes its front idle here; that
        // looping idle must stay synchronized with its already-sampled body.
        const auto animationEventNs=ReanimClock::Subtract(animationNowNs,aNow-eventNs);
        for (int index=0;index<count;++index)
            if (animations[index].animation->mPlaybackGeneration!=animations[index].generation &&
                animations[index].animation->mLoopType!=ReanimLoopType::REANIM_LOOP &&
                animations[index].animation->mLoopType!=ReanimLoopType::REANIM_LOOP_FULL_LAST_FRAME)
            {
                animations[index].animation->RebaseTime(animationEventNs);
                animations[index].animation->PrepareTimeAt(animationNowNs);
            }
    };
    const auto aSecondaryFire = [&](std::int64_t aWindowEnd)
    {
        if (mSeedType == SeedType::SEED_CATTAIL &&
            PlantLaunchClock::Crossed(aWindowStart, aWindowEnd,
                mNextLaunchTimeNs - 50 * PlantLaunchClock::Tick))
            aStartAt(mNextLaunchTimeNs-50*PlantLaunchClock::Tick,[&](std::int64_t eventNs) {
                FindTargetAndFire(eventNs,visualNowNs,animationNowNs,mRow,PlantWeapon::WEAPON_PRIMARY);
            });
        const auto aFirstShotStart = mNextLaunchTimeNs - 25 * PlantLaunchClock::Tick;
        if (PlantLaunchClock::Crossed(aWindowStart, aWindowEnd, aFirstShotStart))
        {
            if (mSeedType == SeedType::SEED_REPEATER || mSeedType == SeedType::SEED_LEFTPEATER)
                aStartAt(aFirstShotStart,[&](std::int64_t eventNs) {
                    FindTargetAndFire(eventNs,visualNowNs,animationNowNs,mRow,PlantWeapon::WEAPON_PRIMARY);
                });
            else if (mSeedType == SeedType::SEED_SPLITPEA)
            {
                aStartAt(aFirstShotStart,[&](std::int64_t eventNs) {
                    FindTargetAndFire(eventNs,visualNowNs,animationNowNs,mRow,PlantWeapon::WEAPON_PRIMARY);
                    FindTargetAndFire(eventNs,visualNowNs,animationNowNs,mRow,PlantWeapon::WEAPON_SECONDARY);
                });
            }
        }
    };
    int aEvents = 0;
    while (mNextLaunchTimeNs <= aNow && aEvents < PlantLaunchClock::MaxEventsPerUpdate)
    {
        const auto aDue = mNextLaunchTimeNs;
        aSecondaryFire(aDue);
        // Earlier shots (including their random Foley choices) precede this
        // launch's draw for its next period at every simulation step size.
        aDrainShooting(aDue);
        // The launch deadline is independent of the shooting animation timer.
        // In particular, Gloom's next volley starts before its 200-tick timer
        // finishes. Gating on that timer silently discards every other volley.
        mNextLaunchTimeNs = PlantLaunchClock::Add(aDue,
            PlantLaunchClock::Uniform(mLaunchPeriodNs - 14 * PlantLaunchClock::Tick,
                mLaunchPeriodNs, [] { return Sexy::Rand(); }));

        aStartAt(aDue, [&](std::int64_t eventNs) {
            switch (mSeedType)
            {
            case SeedType::SEED_THREEPEATER:
                this->LaunchThreepeater(eventNs);
                break;
            case SeedType::SEED_CACTUS: {
                if (this->mState == PlantState::STATE_CACTUS_HIGH)
                {
                    this->FindTargetAndFire(eventNs, visualNowNs, animationNowNs, this->mRow, PlantWeapon::WEAPON_PRIMARY);
                }
                else if (this->mState == PlantState::STATE_CACTUS_LOW)
                {
                    this->FindTargetAndFire(eventNs, visualNowNs, animationNowNs, this->mRow, PlantWeapon::WEAPON_SECONDARY);
                }
                break;
            }
            case SeedType::SEED_SPLITPEA: {
                this->FindTargetAndFire(eventNs, visualNowNs, animationNowNs, this->mRow, PlantWeapon::WEAPON_SECONDARY);

                // 1073 00463200: the second back shot must not reuse the front
                // head's previous shooting state. Keep the 25-tick front trigger.
                Reanimation* aHeadReanim = gLawnApp->ReanimationGet(this->HeadID(0));

                Reanimation* aBodyReanim = gLawnApp->ReanimationGet(this->mBodyReanimID);

                aHeadReanim->StartBlend(200ms);
                aHeadReanim->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
                aHeadReanim->SetFramesForLayer(ReanimActions::Plant::anim_head_idle(aHeadReanim->mReanimationType));
                aHeadReanim->ApplyRate(aBodyReanim->mAnimRate);
                aHeadReanim->SynchronizePhase(*aBodyReanim);
                break;
            }
            case SeedType::SEED_STARFRUIT:
                this->LaunchStarFruit(eventNs);
                break;
            default:
                FindTargetAndFire(eventNs, visualNowNs, animationNowNs, mRow, PlantWeapon::WEAPON_PRIMARY);
                break;
            }
        });
        aWindowStart = aDue;
        ++aEvents;
    }
    if (mNextLaunchTimeNs > aNow)
    {
        aSecondaryFire(aNow);
        aDrainShooting(aNow);
        aWindowStart = aNow;
    }
    // Preserve a bounded backlog instead of dropping overdue periods.
    mLaunchWindowStartNs = aWindowStart;
}

//0x45F980
bool Plant::MakesSun()
{
    return mSeedType == SeedType::SEED_SUNFLOWER || mSeedType == SeedType::SEED_TWINSUNFLOWER || mSeedType == SeedType::SEED_SUNSHROOM;
}

//0x45F9A0
void Plant::UpdateProductionPlant(std::int64_t ownerNowNs)
{
    if (!IsInPlay() || gLawnApp->IsIZombieLevel() || gLawnApp->mGameMode == GameMode::GAMEMODE_INTRO)
        return;

    if (mBoard->HasLevelAwardDropped())
        return;

    auto aNow = ownerNowNs;
    std::int64_t aStopNs = 0;
    bool aStopping = false;
    if (mSeedType == SeedType::SEED_MARIGOLD && mBoard->mCurrentWave == mBoard->mNumWaves)
    {
        if (mState != PlantState::STATE_MARIGOLD_ENDING)
        {
            mState = PlantState::STATE_MARIGOLD_ENDING;
            mStateCountdown.Arm(ownerNowNs, 6000);
        }
        else if (mStateCountdown.Due(ownerNowNs))
        {
            if (mStateCountdown.mEndNs == 0)
                return; // This retirement boundary was already consumed.
            const auto deltaNs = static_cast<std::int64_t>(Sexy::gUpdateIntervalNs);
            aStopNs = std::clamp(mStateCountdown.mEndNs, ownerNowNs - deltaNs, ownerNowNs);
            // At an exact tie 1073 stops before production. Earlier coins in
            // this same interval must still be consumed before retiring.
            aNow = ReanimClock::Subtract(aStopNs, 1);
            aStopping = true;
        }
    }

    if (gLawnApp->mGameMode == GameMode::GAMEMODE_MINIGAME_LAST_STAND && mBoard->mChallenge->mChallengeState != ChallengeState::STATECHALLENGE_LAST_STAND_ONSLAUGHT)
    {
        if (aStopping)
            mStateCountdown.Arm(ownerNowNs, 0);
        return;
    }

    mLaunchClockActive = true;
    const auto aRemaining = mNextLaunchTimeNs - aNow;
    if (aRemaining <= 100 * PlantLaunchClock::Tick)
    {
        int aFlashCountdown = static_cast<int>(std::clamp<std::int64_t>(
            100 - aRemaining / PlantLaunchClock::Tick, 0, 100));
        mEatenFlashEndTimeNs = std::max(mEatenFlashEndTimeNs, ownerNowNs + static_cast<std::int64_t>(aFlashCountdown) * 10'000'000);
    }
    int aEvents = 0;
    while (mNextLaunchTimeNs <= aNow && aEvents++ < PlantLaunchClock::MaxEventsPerUpdate)
    {
        mNextLaunchTimeNs = PlantLaunchClock::Add(mNextLaunchTimeNs,
            PlantLaunchClock::Uniform(mLaunchPeriodNs - 150 * PlantLaunchClock::Tick,
                mLaunchPeriodNs, [] { return Sexy::Rand(); }));
        gLawnApp->PlayFoley(FoleyType::FOLEY_SPAWN_SUN);

        // B 形态 -> 常量表 kProductionPickups（原 4 支链合并）：行序 = SeedType
        // 枚举序 0..52；mPick=NONE = 无 case 槽（不产币）。币种二选一的两支
        // 编码为行内选择位：SUNSHROOM 按 STATE_SUNSHROOM_SMALL 体型分支
        //（SMALLSUN/SUN），MARIGOLD 按 Sexy::Rand(100)<10 分支（GOLD/SILVER，
        // 仅此槽消耗一次 RNG，与原链抽签次序一致）；TWINSUNFLOWER 同值双槽
        // 产两枚。GAMEMODE_LIMBO_BIG_TIME 加成链判别式混排（mGameMode
        // 前置），表外保留。
        enum class ProductionPickupChoice : unsigned char
        {
            NONE,        // 无 case 槽
            FIXED,       // 恒 mPickupA
            SMALL_STATE, // SUNSHROOM：STATE_SUNSHROOM_SMALL 取 mPickupA 否则 mPickupB
            RANDOM10     // MARIGOLD：Sexy::Rand(100)<10 取 mPickupA 否则 mPickupB
        };
        static constexpr struct
        {
            ProductionPickupChoice mPick;
            PickupType mPickupA;
            PickupType mPickupB;
            PickupMotion mMotion;
            int mCount;
        } kProductionPickups[(int)SeedType::NUM_SEED_TYPES] = {
            /* SEED_PEASHOOTER      */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_SUNFLOWER       */ { ProductionPickupChoice::FIXED, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 1 },
            /* SEED_CHERRYBOMB      */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_WALLNUT         */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_POTATOMINE      */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_SNOWPEA         */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_CHOMPER         */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_REPEATER        */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_PUFFSHROOM      */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_SUNSHROOM       */ { ProductionPickupChoice::SMALL_STATE, PickupType::PICKUP_SMALLSUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 1 },
            /* SEED_FUMESHROOM      */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_GRAVEBUSTER     */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_HYPNOSHROOM     */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_SCAREDYSHROOM   */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_ICESHROOM       */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_DOOMSHROOM      */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_LILYPAD         */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_SQUASH          */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_THREEPEATER     */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_TANGLEKELP      */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_JALAPENO        */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_SPIKEWEED       */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_TORCHWOOD       */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_TALLNUT         */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_SEASHROOM       */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_PLANTERN        */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_CACTUS          */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_BLOVER          */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_SPLITPEA        */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_STARFRUIT       */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_PUMPKINSHELL    */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_MAGNETSHROOM    */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_CABBAGEPULT     */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_FLOWERPOT       */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_KERNELPULT      */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_INSTANT_COFFEE  */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_GARLIC          */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_UMBRELLA        */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_MARIGOLD        */ { ProductionPickupChoice::RANDOM10, PickupType::PICKUP_GOLD, PickupType::PICKUP_SILVER, PickupMotion::PICKUP_MOTION_TOSS, 1 },
            /* SEED_MELONPULT       */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_GATLINGPEA      */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_TWINSUNFLOWER   */ { ProductionPickupChoice::FIXED, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 2 },
            /* SEED_GLOOMSHROOM     */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_CATTAIL         */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_WINTERMELON     */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_GOLD_MAGNET     */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_SPIKEROCK       */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_COBCANNON       */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_IMITATER        */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_EXPLODE_O_NUT   */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_GIANT_WALLNUT   */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_SPROUT          */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
            /* SEED_LEFTPEATER      */ { ProductionPickupChoice::NONE, PickupType::PICKUP_SUN, PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT, 0 },
        };
        static_assert(sizeof(kProductionPickups) / sizeof(kProductionPickups[0]) == (int)SeedType::NUM_SEED_TYPES,
            "产币槽位须与 SeedType 枚举同步");

        if ((unsigned)mSeedType < sizeof(kProductionPickups) / sizeof(kProductionPickups[0]))
        {
            const auto& aRow = kProductionPickups[mSeedType];
            if (aRow.mPick != ProductionPickupChoice::NONE)
            {
                PickupType aCoin = aRow.mPickupA;
                if (aRow.mPick == ProductionPickupChoice::SMALL_STATE)
                {
                    aCoin = (mState == PlantState::STATE_SUNSHROOM_SMALL) ? aRow.mPickupA : aRow.mPickupB;
                }
                else if (aRow.mPick == ProductionPickupChoice::RANDOM10)
                {
                    aCoin = (Sexy::Rand(100) < 10) ? aRow.mPickupA : aRow.mPickupB;
                }
                for (int i = 0; i < aRow.mCount; i++)
                {
                    mBoard->AddPickup((mX), (mY), aCoin, aRow.mMotion);
                }
            }
        }

        if (gLawnApp->mGameMode == GameMode::GAMEMODE_LIMBO_BIG_TIME)
        {
            if (mSeedType == SeedType::SEED_SUNFLOWER)
            {
                mBoard->AddPickup((mX), (mY), PickupType::PICKUP_SUN, PickupMotion::PICKUP_MOTION_FROM_PLANT);
            }
            else if (mSeedType == SeedType::SEED_MARIGOLD)
            {
                mBoard->AddPickup((mX), (mY), PickupType::PICKUP_SILVER, PickupMotion::PICKUP_MOTION_TOSS);
            }
        }
    }
    if (aStopping)
    {
        mStateCountdown.Arm(ownerNowNs, 0);
        // Plant::Update freezes only the part after retirement. Subsequent
        // stopped updates then preserve the remaining next-production time.
        mLaunchWindowStartNs = aStopNs;
        mLaunchClockActive = false;
    }
}

//0x45FB70
void Plant::UpdateSunShroom(std::int64_t ownerNowNs)
{
    Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);

    if (mState == PlantState::STATE_SUNSHROOM_SMALL)
    {
        if (mStateCountdown.Due(ownerNowNs))
        {
            const auto deltaNs = static_cast<std::int64_t>(Sexy::gUpdateIntervalNs);
            const auto aGrowNs = std::clamp(mStateCountdown.mEndNs, ownerNowNs - deltaNs, ownerNowNs);
            if (mNextLaunchTimeNs < aGrowNs)
                UpdateProductionPlant(ReanimClock::Subtract(aGrowNs, 1));
            PlayBodyReanim(ownerNowNs, ReanimActions::SunShroom::anim_grow, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 100ms, 12.0f);
            mState = PlantState::STATE_SUNSHROOM_GROWING;
            gLawnApp->PlayFoley(FoleyType::FOLEY_PLANTGROW);
            // At the exact growth instant 1073 already selects the large sun.
            // Production is paused for the remainder of the growing interval.
            UpdateProductionPlant(aGrowNs);
            if (mLaunchClockActive)
            {
                const auto aFrozenNs = ReanimClock::Subtract(ownerNowNs, aGrowNs);
                mNextLaunchTimeNs = PlantLaunchClock::Add(mNextLaunchTimeNs, aFrozenNs);
                mLaunchWindowStartNs = PlantLaunchClock::Add(mLaunchWindowStartNs, aFrozenNs);
            }
            return;
        }

        UpdateProductionPlant(ownerNowNs);
    }
    else if (mState == PlantState::STATE_SUNSHROOM_GROWING)
    {
        if (aBodyReanim->mLoopCount > 0)
        {
            PlayBodyReanim(ownerNowNs, ReanimActions::SunShroom::anim_bigidle, ReanimLoopType::REANIM_LOOP, 100ms, RandRangeFloat(12.0f, 15.0f));
            mState = PlantState::STATE_SUNSHROOM_BIG;
        }
    }
    else
    {
        UpdateProductionPlant(ownerNowNs);
    }
}

//0x45FC70
void Plant::UpdateGraveBuster(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (mState == PlantState::STATE_GRAVEBUSTER_LANDING)
    {
        if (gLawnApp->ReanimationGet(mBodyReanimID)->mLoopCount > 0)
        {
            PlayBodyReanim(ownerNowNs, ReanimActions::Gravebuster::anim_idle, ReanimLoopType::REANIM_LOOP, 100ms, 12.0f);
            mStateCountdown.Arm(ownerNowNs, 400);
            mState = PlantState::STATE_GRAVEBUSTER_EATING;
            AddAttachedParticle(ownerNowNs, (mX) + 40, (mY) + 40, DrawPlacement().Shifted(4), ParticleEffect::PARTICLE_GRAVE_BUSTER);
        }
    }
    else if (mState == PlantState::STATE_GRAVEBUSTER_EATING && mStateCountdown.Due(ownerNowNs))
    {
        GridItem* aGraveStone = mBoard->GetGraveStoneAt(mPlantCol, mRow);
        if (aGraveStone)
        {
            mBoard->FreeGridItem(BoardState::gridItems.IndexOf(aGraveStone));
            mBoard->mGravesCleared++;
        }

        gLawnApp->AddTodParticle((mX) + 40, (mY) + 40, DrawPlacement().Shifted(4), ParticleEffect::PARTICLE_GRAVE_BUSTER_DIE, ownerNowNs);
        Die(ownerNowNs, visualNowNs, animationNowNs);
        mBoard->DropLootPiece((mX) + 40, (mY), 12);
    }
}

//0x45FD90
// GOTY @Patoke: 0x463760
void Plant::PlayBodyReanim(std::int64_t ownerNowNs, ReanimAction range, ReanimLoopType theLoopType, std::chrono::nanoseconds blendDuration, float theAnimRate)
{
    Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);


    if (blendDuration > 0ns)
        aBodyReanim->StartBlend(blendDuration);
    if (theAnimRate > 0.0f)
        aBodyReanim->ApplyRate(theAnimRate);

    aBodyReanim->ChangeLoopType(theLoopType);
    aBodyReanim->mLoopCount = 0;
    aBodyReanim->SetFramesForLayer(range);
}

//0x45FE20
void Plant::UpdatePotato(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);

    const auto setLightFrameCount = [animationNowNs](Reanimation& reanimation, int frameCount)
    {
        if (frameCount <= 0)
            throw std::invalid_argument("animation frame count must be positive");
        if (frameCount == reanimation.mFrameCount)
            return;
        const auto nowNs = animationNowNs;
        const auto oldPeriod = reanimation.mPeriodNs;
        const auto position = reanimation.SamplePlaybackAt(nowNs);
        const auto rootDisplacement = reanimation.mRootDisplacement;
        reanimation.mFrameCount = frameCount;
        const auto newPeriod = ReanimClock::PeriodFromRate(
            reanimation.mFrameCount, reanimation.mAnimRate);
        if (newPeriod <= 0)
            throw std::overflow_error("animation period below one nanosecond");
        const bool full = reanimation.mLoopType == REANIM_LOOP_FULL_LAST_FRAME ||
            reanimation.mLoopType == REANIM_PLAY_ONCE_FULL_LAST_FRAME ||
            reanimation.mLoopType == REANIM_PLAY_ONCE_FULL_LAST_FRAME_AND_HOLD;
        const int intervals = std::max(1, full ? frameCount : frameCount - 1);
        reanimation.mFramePeriodNs = std::max<std::int64_t>(1, newPeriod / intervals);
        reanimation.mPeriodNs = reanimation.mFramePeriodNs * intervals;
        reanimation.mRootFrameScale = full ? 1.0 : double(frameCount) / intervals;
        reanimation.Seek(position.phaseNs, oldPeriod);
        reanimation.mRootDisplacement = rootDisplacement;

    };

    if (mState == PlantState::STATE_NOTREADY)
    {
        if (mStateCountdown.Due(ownerNowNs))
        {
            gLawnApp->AddTodParticle((mX) + mWidth / 2, (mY) + mHeight / 2, DrawPlacement(), ParticleEffect::PARTICLE_POTATO_MINE_RISE, ownerNowNs);
            PlayBodyReanim(ownerNowNs, ReanimActions::PotatoMine::anim_rise, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 18.0f);
            mState = PlantState::STATE_POTATO_RISING;
            gLawnApp->PlayFoley(FoleyType::FOLEY_DIRT_RISE);
        }
    }
    else if (mState == PlantState::STATE_POTATO_RISING)
    {
        if (aBodyReanim->mLoopCount > 0)
        {
            float aRate = RandRangeFloat(12.0f, 15.0f);
            PlayBodyReanim(ownerNowNs, ReanimActions::PotatoMine::anim_armed, ReanimLoopType::REANIM_LOOP, 0ms, aRate);

            Reanimation* aLightReanim = gLawnApp->NewReanimationPtr(0.0f, 0.0f, DrawPlacement().Shifted(2), GetPlantDefinition(mSeedType).mReanimationType, animationNowNs);

            aLightReanim->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
            aLightReanim->ApplyRate(aRate - 2.0f);
            aLightReanim->SetFramesForLayer(ReanimActions::PotatoMine::anim_glow);
            setLightFrameCount(*aLightReanim, 10);
            aLightReanim->ApplyLook(ReanimLook::MineLight);
            aLightReanim->Tracks()[ReanimTracks::PotatoMine::anim_glow].mTruncateDisappearingFrames = false;
            mPotatoLight = gLawnApp->ReanimationGetID(aLightReanim);
            if (!aLightReanim->AttachToAnotherReanimation(aBodyReanim, ReanimTracks::PotatoMine::anim_light, 1))
                mPotatoLight = REANIMATIONID_NULL;

            mState = PlantState::STATE_POTATO_ARMED;
            mNextBlinkTimeNs = ReanimClock::Add(ownerNowNs, (400 + Sexy::Rand(4000)) * 10'000'000LL);
        }
    }
    else if (mState == PlantState::STATE_POTATO_ARMED)
    {
        if (HasTargetZombie(mRow))
        {
            DoSpecial(ownerNowNs, visualNowNs, animationNowNs);
        }
        else
        {
            Reanimation* aLightReanim = gLawnApp->ReanimationTryToGet(LightID());

            if (aLightReanim)
            {
                setLightFrameCount(*aLightReanim,
                    TodAnimateCurve(200, 50, DistanceToClosestZombie(), 10, 3, Curves::Linear));
            }
        }
    }
}

//0x460060
void Plant::UpdateTanglekelp(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (mState != PlantState::STATE_TANGLEKELP_GRABBING)
    {
        Zombie* aZombie = FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY);
        if (aZombie)
        {
            gLawnApp->PlayFoley(FoleyType::FOLEY_FLOOP);
            mState = PlantState::STATE_TANGLEKELP_GRABBING;
            mStateCountdown.Arm(ownerNowNs, 100);
            aZombie->PoolSplash(ownerNowNs, visualNowNs, animationNowNs, false);

            float aVinesPosX = -13.0f;
            float aVinesPosY = 15.0f;
            if (aZombie->mZombieType == ZombieType::ZOMBIE_SNORKEL)
            {
                aVinesPosX = -43.0f;
                aVinesPosY = 55.0f;
            }
            if (aZombie->mZombiePhase == ZombiePhase::PHASE_DOLPHIN_RIDING)
            {
                aVinesPosX = -20.0f;
                aVinesPosY = 37.0f;
            }
            Reanimation* aGrabReanim = aZombie->AddAttachedReanim(ownerNowNs, visualNowNs, animationNowNs, aVinesPosX, aVinesPosY, ReanimationType::REANIM_TANGLEKELP);
            if (aGrabReanim)
            {
                aGrabReanim->SetFramesForLayer(ReanimActions::Tanglekelp::anim_grab);
                aGrabReanim->ApplyRate(24.0f);
                aGrabReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);
            }

            mKelpTarget = mBoard->ZombieGetID(aZombie);
            aZombie->mGrabbedByKelp = true;
        }
    }
    else
    {
        if (mStateCountdown.Crossed(ownerNowNs, 50))
        {
            Zombie* aZombie = mBoard->ZombieTryToGet(mKelpTarget);
            if (aZombie)
            {
                aZombie->DragUnder(ownerNowNs);
                aZombie->PoolSplash(ownerNowNs, visualNowNs, animationNowNs, false);
            }
        }

        if (mStateCountdown.Crossed(ownerNowNs, 20))
        {
            auto aPlacement = BoardDrawPlacement::LawnRow(mRow, BoardDrawPlacement::kRowEffect);
            Reanimation* aSplashReanim = gLawnApp->NewReanimationPtr((mX) - 23, (mY) + 7, aPlacement, ReanimationType::REANIM_SPLASH, visualNowNs);
            aSplashReanim->mReanimationHolder->InsertIndependent(gLawnApp->ReanimationGetID(aSplashReanim));

            aSplashReanim->mOverlayMatrix.m00 = 1.3f;
            aSplashReanim->mOverlayMatrix.m11 = 1.3f;

            gLawnApp->AddTodParticle((mX) + 31, (mY) + 64, aPlacement, ParticleEffect::PARTICLE_PLANTING_POOL, ownerNowNs);
            gLawnApp->PlayFoley(FoleyType::FOLEY_ZOMBIE_ENTERING_WATER);
        }

        if (mStateCountdown.Due(ownerNowNs))
        {
            Die(ownerNowNs, visualNowNs, animationNowNs);

            Zombie* aZombie = mBoard->ZombieTryToGet(mKelpTarget);
            if (aZombie)
            {
                aZombie->DieWithLoot(ownerNowNs, visualNowNs, animationNowNs);
            }
        }
    }
}

//0x460320
void Plant::SpikeweedAttack(std::int64_t ownerNowNs)
{
    TOD_ASSERT(IsSpiky());

    if (mState != PlantState::STATE_SPIKEWEED_ATTACKING)
    {
        PlayBodyReanim(ownerNowNs, ReanimActions::Plant::anim_attack(GetPlantDefinition(mSeedType).mReanimationType), ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 18.0f);
        gLawnApp->PlaySample(SOUND_THROW);

        mState = PlantState::STATE_SPIKEWEED_ATTACKING;
        mStateCountdown.Arm(ownerNowNs, 100);
    }
}

//0x460370
void Plant::UpdateSpikeweed(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);

    if (mState == PlantState::STATE_SPIKEWEED_ATTACKING)
    {
        // A single owner interval may contain both damage pulses and expiry.
        // Consume all pulses crossed in this interval first.
        if (mSeedType == SeedType::SEED_SPIKEROCK)
        {
            if (mStateCountdown.Crossed(ownerNowNs, 70))
            {
                DoRowAreaDamage(ownerNowNs, visualNowNs, animationNowNs, 20, 33U);
            }
            if (mStateCountdown.Crossed(ownerNowNs, 32) && !IsDead())
            {
                DoRowAreaDamage(ownerNowNs, visualNowNs, animationNowNs, 20, 33U);
            }
        }
        else if (mStateCountdown.Crossed(ownerNowNs, 75))
        {
            DoRowAreaDamage(ownerNowNs, visualNowNs, animationNowNs, 20, 33U);
        }

        // A vehicle hit can destroy this plant during the earlier pulse.
        if (IsDead())
            return;
        if (mStateCountdown.Due(ownerNowNs))
        {
            mState = PlantState::STATE_NOTREADY;
        }

        if (aBodyReanim->mLoopCount > 0)
        {
            PlayIdleAnim(ownerNowNs, RandRangeFloat(12.0f, 15.0f));
        }
    }
    else if (HasTargetZombie(mRow))
    {
        SpikeweedAttack(ownerNowNs);
    }
}

//0x460420
void Plant::UpdateScaredyShroom(std::int64_t ownerNowNs)
{
    if (mShootingEndTimeNs != 0)
        return;

    bool aHasZombieNearby = false;
    if (BoardState::zombies.Size() && (mState == STATE_READY || mState == STATE_SCAREDYSHROOM_SCARED))
        aHasZombieNearby = mBoard->HasZombieNearScaredyShroom(mRow, static_cast<int>(mX), static_cast<int>(mY + 20.0f));

    Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);

    switch (mState)
    {
    case PlantState::STATE_READY: {
        if (aHasZombieNearby)
        {
            mState = PlantState::STATE_SCAREDYSHROOM_LOWERING;
            PlayBodyReanim(ownerNowNs, ReanimActions::ScaredyShroom::anim_scared, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 100ms, 10.0f);
        }
        break;
    }
    case PlantState::STATE_SCAREDYSHROOM_LOWERING: {
        if (aBodyReanim->mLoopCount > 0)
        {
            mState = PlantState::STATE_SCAREDYSHROOM_SCARED;
            PlayBodyReanim(ownerNowNs, ReanimActions::ScaredyShroom::anim_scaredidle, ReanimLoopType::REANIM_LOOP, 100ms, 0.0f);
        }
        break;
    }
    case PlantState::STATE_SCAREDYSHROOM_SCARED: {
        if (!aHasZombieNearby)
        {
            mState = PlantState::STATE_SCAREDYSHROOM_RAISING;

            float aAnimRate = RandRangeFloat(7.0f, 12.0f);
            PlayBodyReanim(ownerNowNs, ReanimActions::ScaredyShroom::anim_grow, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 100ms, aAnimRate);
        }
        break;
    }
    case PlantState::STATE_SCAREDYSHROOM_RAISING: {
        if (aBodyReanim->mLoopCount > 0)
        {
            mState = PlantState::STATE_READY;

            float aAnimRate = RandRangeFloat(10.0f, 15.0f);
            PlayIdleAnim(ownerNowNs, aAnimRate);
        }
        break;
    }
    default:
        break;
    }

    // UpdateShooter runs next. Keep its deadline a full period away until the plant stands up.
    if (mState != PlantState::STATE_READY)
        mNextLaunchTimeNs = PlantLaunchClock::Add(ownerNowNs, mLaunchPeriodNs);
}

//0x460610
void Plant::UpdateTorchwood()
{
    if (auto* pass = PlantCollisionPass::ForBoard(*mBoard))
        pass->ActivateTorchwood(*this);
}

//0x4606F0
void Plant::DoSquashDamage(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    int aDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
    Rect aAttackRect = GetPlantAttackRect(PlantWeapon::WEAPON_PRIMARY);

    Zombie* aZombie = nullptr;
    // 行段路径（2026-10-04 全量转换）：Boss‖mRow 候选集，apply-all 与序无关
    for (ZombieRowCursor rowCursor; mBoard->IterateZombiesInRow(mRow, rowCursor, aZombie, ZombieSide::Normal); )
    {
        if (aZombie->EffectedByDamage(aDamageRangeFlags))
        {
            Rect aZombieRect = aZombie->GetHorizontalZombieRect();
            if (GetRectOverlap(aAttackRect, aZombieRect) > (aZombie->mZombieType == ZombieType::ZOMBIE_FOOTBALL ? -20 : 0))
            {
                aZombie->TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 1800, 18U);
            }
        }
    }
}

//0x4607E0
Zombie* Plant::FindSquashTarget()
{
    int aDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
    Rect aAttackRect = GetPlantAttackRect(PlantWeapon::WEAPON_PRIMARY);

    int aClosestRange = 0;
    Zombie* aClosestZombie = nullptr;

    std::span<const uint16_t> slots;
    const bool direct = mBoard->TryGetTargetRow(mRow, slots, false);
    ZombieRowCursor rowCursor;
    std::size_t next = 0;
    Zombie* aZombie = nullptr;
    for (;;)
    {
        if (direct)
        {
            if (next == slots.size())
                break;
            aZombie = &BoardState::zombies[slots[next++]];
        }
        else if (!mBoard->IterateZombiesInRow(mRow, rowCursor, aZombie, ZombieSide::Normal))
            break;

        const int reach = aZombie->mIsEating ? 110 : 70;
        if (!aZombie->MayOverlapX(aAttackRect.mX - reach, aAttackRect.mX + aAttackRect.mWidth + reach))
            continue;
        if (aZombie->mHasHead && !aZombie->IsTangleKelpTarget() && aZombie->EffectedByDamage(aDamageRangeFlags))
        {
            Rect aZombieRect = aZombie->GetHorizontalZombieRect();

            if ((
                    aZombie->mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT && aZombieRect.mX < (mX) + 20
                ) || (
                    aZombie->mZombiePhase != ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT &&
                    aZombie->mZombiePhase != ZombiePhase::PHASE_POLEVAULTER_IN_VAULT &&
                    aZombie->mZombiePhase != ZombiePhase::PHASE_SNORKEL_INTO_POOL &&
                    aZombie->mZombiePhase != ZombiePhase::PHASE_DOLPHIN_INTO_POOL &&
                    aZombie->mZombiePhase != ZombiePhase::PHASE_DOLPHIN_RIDING &&
                    aZombie->mZombiePhase != ZombiePhase::PHASE_DOLPHIN_IN_JUMP &&
                    !aZombie->IsBobsledTeamWithSled()
                ))
            {
                int aRange = -GetRectOverlap(aAttackRect, aZombieRect);
                if (aRange <= reach)
                {
                    int aPlantX = aAttackRect.mX;
                    if (aZombie->mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_POST_VAULT || aZombie->mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT ||
                        aZombie->mZombiePhase == ZombiePhase::PHASE_DOLPHIN_WALKING_IN_POOL || aZombie->mZombieType == ZombieType::ZOMBIE_IMP ||
                        aZombie->mZombieType == ZombieType::ZOMBIE_FOOTBALL || gLawnApp->IsScaryPotterLevel())
                    {
                        aPlantX = aAttackRect.mX - 60;
                    }

                    if (aZombie->IsWalkingBackwards() || aZombieRect.mX + aZombieRect.mWidth >= aPlantX)
                    {
                        if (mBoard->ZombieGetID(aZombie) == mSquash.target)
                            return aZombie;  // 是锁定的目标僵尸，则直接返回该僵尸

                        if (aClosestZombie == nullptr || aRange < aClosestRange ||
                            (aRange == aClosestRange && mBoard->ZombieSlotOf(aZombie) < mBoard->ZombieSlotOf(aClosestZombie)))
                        {
                            aClosestZombie = aZombie;
                            aClosestRange = aRange;
                        }
                    }
                }
            }
        }
    }

    return aClosestZombie;
}

//0x4609D0
void Plant::UpdateSquash(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);

    (void)aBodyReanim; // unused in Release mode
    TOD_ASSERT(aBodyReanim);

    if (mState == PlantState::STATE_NOTREADY)
    {
        Zombie* aZombie = FindSquashTarget();
        if (aZombie)
        {
            mSquash.target = mBoard->ZombieGetID(aZombie);
            mSquash.targetX = aZombie->ZombieTargetLeadX(ownerNowNs, 0.0f) - mWidth / 2;
            mState = PlantState::STATE_SQUASH_LOOK;
            mStateCountdown.Arm(ownerNowNs, 80);
            PlayBodyReanim(ownerNowNs, mSquash.targetX < (mX) ? ReanimActions::Squash::anim_lookleft : ReanimActions::Squash::anim_lookright, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 100ms, 24.0f);
            gLawnApp->PlayFoley(FoleyType::FOLEY_SQUASH_HMM);
        }
    }
    else if (mState == PlantState::STATE_SQUASH_LOOK)
    {
        if (mStateCountdown.Due(ownerNowNs))
        {
            PlayBodyReanim(ownerNowNs, ReanimActions::Squash::anim_jumpup, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 24.0f);
            mState = PlantState::STATE_SQUASH_PRE_LAUNCH;
            mStateCountdown.Arm(ownerNowNs, 45);
        }
    }
    else if (mState == PlantState::STATE_SQUASH_PRE_LAUNCH)
    {
        if (mStateCountdown.Due(ownerNowNs))
        {
            Zombie* aZombie = FindSquashTarget();
            if (aZombie)
            {
                mSquash.targetX = aZombie->ZombieTargetLeadX(ownerNowNs, 30.0f) - mWidth / 2;
            }

            mState = PlantState::STATE_SQUASH_RISING;
            mStateCountdown.Arm(ownerNowNs, 50);
            mDrawPlacement = BoardDrawPlacement::LawnRow(mRow, BoardDrawPlacement::kRowEffect);
        }
    }
    else
    {
        int aTargetCol = mBoard->PixelToGridXKeepOnBoard(mSquash.targetX, (mY));
        int aDestY = mBoard->GridToPixelY(aTargetCol, mRow) + 8;

        if (mState == PlantState::STATE_SQUASH_RISING)
        {
            { mX = (TodAnimateCurveNs(500'000'000, 200'000'000, mStateCountdown.Remaining(ownerNowNs), mBoard->GridToPixelX(mPlantCol, mSquash.startRow), static_cast<int>(mSquash.targetX), Curves::EaseInOut)); }
            mY = (TodAnimateCurveNs(500'000'000, 200'000'000, mStateCountdown.Remaining(ownerNowNs), mBoard->GridToPixelY(mPlantCol, mSquash.startRow), aDestY - 120, Curves::EaseInOut));

            if (mStateCountdown.Due(ownerNowNs))
            {
                PlayBodyReanim(ownerNowNs, ReanimActions::Squash::anim_jumpdown, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 60.0f);
                mState = PlantState::STATE_SQUASH_FALLING;
                mStateCountdown.Arm(ownerNowNs, 10);
            }
        }
        else if (mState == PlantState::STATE_SQUASH_FALLING)
        {
            mY = (TodAnimateCurveNs(100'000'000, 0, mStateCountdown.Remaining(ownerNowNs), aDestY - 120, aDestY, Curves::Linear));

            if (mStateCountdown.Crossed(ownerNowNs, 5))
            {
                DoSquashDamage(ownerNowNs, visualNowNs, animationNowNs);
            }

            if (mStateCountdown.Due(ownerNowNs))
            {
                if (mBoard->IsPoolSquare(aTargetCol, mRow))
                {
                    gLawnApp->mEffectSystem->mReanimationHolder->InsertIndependent(
                        gLawnApp->NewReanimation((mX) - 11, (mY) + 20, DrawPlacement().Shifted(1), ReanimationType::REANIM_SPLASH, visualNowNs));
                    gLawnApp->PlayFoley(FoleyType::FOLEY_SPLAT);
                    gLawnApp->PlaySample(SOUND_ZOMBIESPLASH);

                    Die(ownerNowNs, visualNowNs, animationNowNs);
                }
                else
                {
                    mState = PlantState::STATE_SQUASH_DONE_FALLING;
                    mStateCountdown.Arm(ownerNowNs, 100);

                    mBoard->mShakeCounter.Arm(mBoard->mBoardUiTimeNs, 12);
                    mBoard->mShakeAmountX = 1;
                    mBoard->mShakeAmountY = 4;
                    gLawnApp->PlayFoley(FoleyType::FOLEY_THUMP);
                    float aOffsetY = mBoard->StageHasRoof() ? 69.0f : 80.0f;
                    gLawnApp->AddTodParticle((mX) + 40, (mY) + aOffsetY, DrawPlacement().Shifted(4), ParticleEffect::PARTICLE_DUST_SQUASH, ownerNowNs);
                }
            }
        }
        else if (mState == PlantState::STATE_SQUASH_DONE_FALLING)
        {
            if (mStateCountdown.Due(ownerNowNs))
            {
                Die(ownerNowNs, visualNowNs, animationNowNs);
            }
        }
    }
}

//0x460DD0
void Plant::UpdateDoomShroom(std::int64_t ownerNowNs)
{
    if (mIsAsleep || mState == PlantState::STATE_DOINGSPECIAL)
        return;

    mState = PlantState::STATE_DOINGSPECIAL;
    mSpecialEndTimeNs = ReanimClock::Add(ownerNowNs - static_cast<long long>(Sexy::gUpdateIntervalNs), 1'000'000'000LL);

    Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);

    TOD_ASSERT(aBodyReanim);

    aBodyReanim->SetFramesForLayer(ReanimActions::DoomShroom::anim_explode);
    aBodyReanim->ApplyRate(23.0f);
    aBodyReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD);
    aBodyReanim->SetShakeOverride(ReanimTrackId::DoomShroom_head1, 1.0f);
    aBodyReanim->SetShakeOverride(ReanimTrackId::DoomShroom_head2, 2.0f);
    aBodyReanim->SetShakeOverride(ReanimTrackId::DoomShroom_head3, 2.0f);
    gLawnApp->PlayFoley(FoleyType::FOLEY_REVERSE_EXPLOSION);
}

void Plant::UpdateIceShroom(std::int64_t ownerNowNs)
{
    if (!mIsAsleep && mState != PlantState::STATE_DOINGSPECIAL)
    {
        mState = PlantState::STATE_DOINGSPECIAL;
        mSpecialEndTimeNs = ReanimClock::Add(ownerNowNs - static_cast<long long>(Sexy::gUpdateIntervalNs), 1'000'000'000LL);
    }
}

//0x460F00
void Plant::UpdateBlover(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);

    if (aBodyReanim->mLoopCount > 0 && aBodyReanim->mLoopType != ReanimLoopType::REANIM_LOOP)
    {
        aBodyReanim->SetFramesForLayer(ReanimActions::Blover::anim_loop);
        aBodyReanim->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
    }

    // 1073 UpdateBlover (0x4648D0) tests Plant+0x50, the special-action timer.
    if (mState != PlantState::STATE_DOINGSPECIAL && mSpecialEndTimeNs == 0)
    {
        DoSpecial(ownerNowNs, visualNowNs, animationNowNs);
    }
}

void Plant::UpdateFlowerPot(std::int64_t ownerNowNs)
{
    if (mState == PlantState::STATE_FLOWERPOT_INVULNERABLE && mStateCountdown.Due(ownerNowNs))
        mState = PlantState::STATE_NOTREADY;
}

void Plant::UpdateLilypad(std::int64_t ownerNowNs)
{
    if (mState == PlantState::STATE_LILYPAD_INVULNERABLE && mStateCountdown.Due(ownerNowNs))
        mState = PlantState::STATE_NOTREADY;
}

//0x460F60
void Plant::UpdateCoffeeBean(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (mState == PlantState::STATE_DOINGSPECIAL)
    {
        Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);

        if (aBodyReanim->mLoopCount > 0)
        {
            Die(ownerNowNs, visualNowNs, animationNowNs);
        }
    }
}

//0x460FA0
void Plant::UpdateUmbrella(std::int64_t ownerNowNs)
{
    if (mState == PlantState::STATE_UMBRELLA_TRIGGERED)
    {
        if (mStateCountdown.Due(ownerNowNs))
        {
            mDrawPlacement = BoardDrawPlacement::LawnRow(mRow + 1, BoardDrawPlacement::kProjectile);
            mState = PlantState::STATE_UMBRELLA_REFLECTING;
        }
    }
    else if (mState == PlantState::STATE_UMBRELLA_REFLECTING)
    {
        Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);

        if (aBodyReanim->mLoopCount > 0)
        {
            PlayIdleAnim(ownerNowNs, 0.0f);
            mState = PlantState::STATE_NOTREADY;
            RefreshDrawPlacement();
        }
    }
}

//0x461020
// GOTY @Patoke: 0x4649F0
void Plant::UpdateCobCannon(std::int64_t ownerNowNs)
{
    switch (mState)
    {
    case PlantState::STATE_COBCANNON_ARMING: {
        if (mStateCountdown.Due(ownerNowNs))
        {
            mState = PlantState::STATE_COBCANNON_LOADING;
            PlayBodyReanim(ownerNowNs, ReanimActions::CobCannon::anim_charge, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 12.0f);
        }
        break;
    }
    case PlantState::STATE_COBCANNON_LOADING: {
        Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);

        if (aBodyReanim->ShouldTriggerTimedEvent(0.5f))
        {
            gLawnApp->PlayFoley(FoleyType::FOLEY_SHOOP);
        }
        if (aBodyReanim->mLoopCount > 0)
        {
            mState = PlantState::STATE_COBCANNON_READY;
            PlayIdleAnim(ownerNowNs, 12.0f);
        }
        break;
    }
    case PlantState::STATE_COBCANNON_READY: {
        Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);

        ReanimatorTrackInstance* aCobTrack = &aBodyReanim->Tracks()[ReanimTracks::CobCannon::CobCannon_cob];
        aCobTrack->mTrackColor = GetFlashingColorNs(ownerNowNs, 750'000'000);
        break;
    }
    case PlantState::STATE_COBCANNON_FIRING: {
        Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);

        if (aBodyReanim->ShouldTriggerTimedEvent(0.48f))
        {
            gLawnApp->PlayFoley(FoleyType::FOLEY_COB_LAUNCH);
        }
        break;
    }
    default:
        break;
    }
}

//0x4611F0
void Plant::UpdateCactus(std::int64_t ownerNowNs)
{
    if (mShootingEndTimeNs != 0)
        return;

    Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);

    switch (mState)
    {
    case PlantState::STATE_CACTUS_RISING: {
        if (aBodyReanim->mLoopCount > 0)
        {
            mState = PlantState::STATE_CACTUS_HIGH;
            PlayBodyReanim(ownerNowNs, ReanimActions::Cactus::anim_idlehigh, ReanimLoopType::REANIM_LOOP, 200ms, 0.0f);
            if (gLawnApp->IsIZombieLevel())
            {
                aBodyReanim->ApplyRate(0);
            }

            mNextLaunchTimeNs = PlantLaunchClock::Add(ownerNowNs, PlantLaunchClock::Tick);
        }
        break;
    }
    case PlantState::STATE_CACTUS_HIGH: {
        if (!HasTargetZombie(mRow))
        {
            mState = PlantState::STATE_CACTUS_LOWERING;
            PlayBodyReanim(ownerNowNs, ReanimActions::Cactus::anim_lower, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms,
                           aBodyReanim->Definition()->mFPS);
        }
        break;
    }
    case PlantState::STATE_CACTUS_LOWERING: {
        if (aBodyReanim->mLoopCount > 0)
        {
            mState = PlantState::STATE_CACTUS_LOW;
            PlayIdleAnim(ownerNowNs, 0.0f);
        }
        break;
    }
    default:
        if (HasTargetZombie(mRow))
        {
            mState = PlantState::STATE_CACTUS_RISING;
            PlayBodyReanim(ownerNowNs, ReanimActions::Cactus::anim_rise, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms,
                           aBodyReanim->Definition()->mFPS);
            gLawnApp->PlayFoley(FoleyType::FOLEY_PLANTGROW);
        }
        break;
    }
}

//0x461320
void Plant::UpdateChomper(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);

    static constexpr auto kChomperSwallowDone = [](std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, Plant& p, Reanimation* aBodyReanim)
    {
        if (aBodyReanim->mLoopCount > 0)
        {
            p.PlayIdleAnim(ownerNowNs, aBodyReanim->Definition()->mFPS);
            p.mState = PlantState::STATE_READY;
        }
    };

    switch (mState)
    {
    case PlantState::STATE_READY: {
        if (this->HasTargetZombie(this->mRow))
        {
            this->PlayBodyReanim(ownerNowNs, ReanimActions::Chomper::anim_bite, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 24.0f);
            this->mState = PlantState::STATE_CHOMPER_BITING;
            this->mStateCountdown.Arm(ownerNowNs, 70);
        }
        break;
    }
    case PlantState::STATE_CHOMPER_BITING: {
        if (this->mStateCountdown.Due(ownerNowNs))
        {
            gLawnApp->PlayFoley(FoleyType::FOLEY_BIGCHOMP);

            Zombie* aZombie = this->FindTargetZombie(this->mRow, PlantWeapon::WEAPON_PRIMARY);
            bool doBite = false;
            if (aZombie)
            {
                if (aZombie->mZombieType == ZombieType::ZOMBIE_GARGANTUAR ||
                    aZombie->mZombieType == ZombieType::ZOMBIE_REDEYE_GARGANTUAR ||
                    ((ZombieFlagsOf(aZombie->mZombieType) & ZombieFlags::Boss) != 0))
                {
                    doBite = true;
                }
            }
            bool doMiss = false;
            if (aZombie == nullptr)
            {
                doMiss = true;
            }
            else if (!aZombie->IsImmobilizied(ownerNowNs))
            {
                if (aZombie->IsBouncingPogo() || aZombie->mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_IN_VAULT ||
                    aZombie->mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT)
                {
                    doMiss = true;
                }
            }

            if (doBite)
            {
                gLawnApp->PlayFoley(FoleyType::FOLEY_SPLAT);
                aZombie->TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 40, 0U);
                this->mState = PlantState::STATE_CHOMPER_BITING_MISSED;
            }
            else if (doMiss)
            {
                this->mState = PlantState::STATE_CHOMPER_BITING_MISSED;
            }
            else
            {
                aZombie->DieWithLoot(ownerNowNs, visualNowNs, animationNowNs);
                this->mState = PlantState::STATE_CHOMPER_BITING_GOT_ONE;
            }
        }
        break;
    }
    case PlantState::STATE_CHOMPER_BITING_GOT_ONE: {
        if (aBodyReanim->mLoopCount > 0)
        {
            this->PlayBodyReanim(ownerNowNs, ReanimActions::Chomper::anim_chew, ReanimLoopType::REANIM_LOOP, 0ms, 15.0f);
            if (gLawnApp->IsIZombieLevel())
            {
                aBodyReanim->ApplyRate(0);
            }

            this->mState = PlantState::STATE_CHOMPER_DIGESTING;
            this->mStateCountdown.Arm(ownerNowNs, 4000);
        }
        break;
    }
    case PlantState::STATE_CHOMPER_BITING_MISSED:
    case PlantState::STATE_CHOMPER_SWALLOWING:
        kChomperSwallowDone(ownerNowNs, visualNowNs, animationNowNs, *this, aBodyReanim);
        break;
    case PlantState::STATE_CHOMPER_DIGESTING: {
        if (this->mStateCountdown.Due(ownerNowNs))
        {
            this->PlayBodyReanim(ownerNowNs, ReanimActions::Chomper::anim_swallow, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 12.0f);
            this->mState = PlantState::STATE_CHOMPER_SWALLOWING;
        }
        break;
    }
    default:
        break;
    }
}

//0x460610
// GOTY 1073: 0x464FC0. Original offsets and reconstruction differences:
// docs/research/1073-magnet-coordinates.md.
void Plant::MagnetShroomAttactItem(std::int64_t ownerNowNs, Zombie* theZombie)
{
    if (!EnsureMagnetItems())
        return;

    mState = PlantState::STATE_MAGNETSHROOM_SUCKING;
    mStateCountdown.Arm(ownerNowNs, 1500);
    PlayBodyReanim(ownerNowNs, ReanimActions::Magnetshroom::anim_shooting, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 12.0f);
    gLawnApp->PlayFoley(FoleyType::FOLEY_MAGNETSHROOM);

    MagnetItem* aMagnetItem = &MagnetItems().front();
    const float aDrawHeight = PlantDrawHeightOffset(ownerNowNs, mBoard, this, mSeedType, mPlantCol, mRow);
    const auto aTakeTrack = [&](ReanimTrackId track, MagnetItemType type)
    {
        // Capture the visible track center before removing equipment or changing
        // animation. Magnet items draw from their scaled top-left, with the
        // receiving plant's height applied again by DrawMagnetItems.
        theZombie->GetTrackPosition(track, aMagnetItem->mPosX, aMagnetItem->mPosY);
        const auto sprite = static_cast<size_t>(kMagnetSprites[static_cast<size_t>(type)]);
        const auto& rect = MagnetAtlas::Canvases[sprite];
        const float scale = MagnetAtlas::Scales[sprite];
        aMagnetItem->mPosX -= rect.mWidth * scale * 0.5f;
        aMagnetItem->mPosY -= rect.mHeight * scale * 0.5f + aDrawHeight;
        aMagnetItem->mItemType = type;
    };
    if (theZombie->mHelmType == HelmType::HELMTYPE_PAIL)
    {
        int aDamageIndex = theZombie->GetHelmDamageIndex();
        aTakeTrack(ReanimTrackId::anim_bucket,
            (MagnetItemType)((int)MagnetItemType::MAGNET_ITEM_PAIL_1 + aDamageIndex));

        theZombie->mHelmHealth = 0;
        theZombie->mHelmType = HelmType::HELMTYPE_NONE;
        theZombie->SetBodyAppearance(ReanimLook::LostBucket);

        aMagnetItem->mDestOffsetX = RandRangeFloat(-10.0f, 10.0f) + 25.0f;
        aMagnetItem->mDestOffsetY = RandRangeFloat(-10.0f, 10.0f) + 20.0f;
    }
    else if (theZombie->mHelmType == HelmType::HELMTYPE_FOOTBALL)
    {
        int aDamageIndex = theZombie->GetHelmDamageIndex();
        aTakeTrack(ReanimTrackId::zombie_football_helmet,
            (MagnetItemType)((int)MagnetItemType::MAGNET_ITEM_FOOTBALL_HELMET_1 + aDamageIndex));

        theZombie->mHelmHealth = 0;
        theZombie->mHelmType = HelmType::HELMTYPE_NONE;
        theZombie->SetBodyAppearance(ReanimLook::LostHelmet);

        aMagnetItem->mDestOffsetX = RandRangeFloat(-10.0f, 10.0f) + 20.0f;
        aMagnetItem->mDestOffsetY = RandRangeFloat(-10.0f, 10.0f) + 20.0f;
    }
    else if (theZombie->mShieldType == ShieldType::SHIELDTYPE_DOOR)
    {
        int aDamageIndex = theZombie->GetShieldDamageIndex();
        aTakeTrack(ReanimTrackId::anim_screendoor,
            (MagnetItemType)((int)MagnetItemType::MAGNET_ITEM_DOOR_1 + aDamageIndex));

        theZombie->DetachShield(ownerNowNs);
        theZombie->mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;
        if (!theZombie->mIsEating)
        {
            TOD_ASSERT(theZombie->mZombieHeight == ZombieHeight::HEIGHT_ZOMBIE_NORMAL);
            theZombie->StartWalkAnim(ownerNowNs, 0ms);
        }
        aMagnetItem->mDestOffsetX = RandRangeFloat(-10.0f, 10.0f) + 30.0f;
        aMagnetItem->mDestOffsetY = RandRangeFloat(-10.0f, 10.0f);
    }
    else if (theZombie->mShieldType == ShieldType::SHIELDTYPE_LADDER)
    {
        int aDamageIndex = theZombie->GetShieldDamageIndex();
        aTakeTrack(ReanimTrackId::Zombie_ladder_1,
            (MagnetItemType)((int)MagnetItemType::MAGNET_ITEM_LADDER_1 + aDamageIndex));

        theZombie->DetachShield(ownerNowNs);

        aMagnetItem->mDestOffsetX = RandRangeFloat(-10.0f, 10.0f) + 30.0f;
        aMagnetItem->mDestOffsetY = RandRangeFloat(-10.0f, 10.0f);
    }
    else if (theZombie->mZombieType == ZombieType::ZOMBIE_POGO)
    {
        aTakeTrack(ReanimTrackId::Zombie_pogo_stick,
            theZombie->mHasArm ? MagnetItemType::MAGNET_ITEM_POGO_1 : MagnetItemType::MAGNET_ITEM_POGO_3);
        theZombie->PogoBreak(ownerNowNs, 16U);
        aMagnetItem->mDestOffsetX = RandRangeFloat(-10.0f, 10.0f) + 30.0f;
        aMagnetItem->mDestOffsetY = RandRangeFloat(-10.0f, 10.0f);
    }
    else if (theZombie->mZombiePhase == ZombiePhase::PHASE_JACK_IN_THE_BOX_RUNNING)
    {
        aTakeTrack(ReanimTrackId::Zombie_jackbox_box, MagnetItemType::MAGNET_ITEM_JACK_IN_THE_BOX);
        theZombie->StopZombieSound();
        theZombie->PickRandomSpeed(ownerNowNs);
        theZombie->mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;
        theZombie->SetBodyAppearance(ReanimLook::LostBox);
        aMagnetItem->mDestOffsetX = RandRangeFloat(-10.0f, 10.0f) + 20.0f;
        aMagnetItem->mDestOffsetY = RandRangeFloat(-10.0f, 10.0f) + 15.0f;
    }
    else if (theZombie->mZombieType == ZombieType::ZOMBIE_DIGGER)
    {
        aTakeTrack(ReanimTrackId::Zombie_digger_pickaxe, MagnetItemType::MAGNET_ITEM_PICK_AXE);
        theZombie->DiggerLoseAxe(ownerNowNs);
        aMagnetItem->mDestOffsetX = RandRangeFloat(-10.0f, 10.0f) + 45.0f;
        aMagnetItem->mDestOffsetY = RandRangeFloat(-10.0f, 10.0f) + 15.0f;
    }
    MagnetMotion::Bind(*aMagnetItem, mX + aMagnetItem->mDestOffsetX, mY + aMagnetItem->mDestOffsetY);
    mMagnet.startTimeNs = ownerNowNs;
}

//0x461CD0
// GOTY @Patoke: 0x4656B0
bool Plant::DrawMagnetItemsOnTop()
{
    if (mSeedType == SeedType::SEED_GOLD_MAGNET)
    {
        for (const auto& item : MagnetItems())
        {
            if (item.mItemType != MAGNET_ITEM_NONE)
            {
                return true;
            }
        }

        return false;
    }

    if (mSeedType == SeedType::SEED_MAGNETSHROOM)
    {
        for (auto& item : MagnetItems())
        {
            auto* aMagnetItem = &item;
            if (aMagnetItem->mItemType != MagnetItemType::MAGNET_ITEM_NONE)
            {
                SexyVector2 aVectorToPlant((mX) + aMagnetItem->mDestOffsetX - aMagnetItem->mPosX, (mY) + aMagnetItem->mDestOffsetY - aMagnetItem->mPosY);
                if (aVectorToPlant.Magnitude() > MagnetMotion::CaptureRadius)
                {
                    return true;
                }
            }
        }

        return false;
    }

    return false;
}

//0x461D90
void Plant::UpdateMagnetShroom(std::int64_t ownerNowNs)
{
    const auto magnetAgeNs = ownerNowNs - mMagnet.startTimeNs;
    for (auto& item : MagnetItems())
    {
        auto* aMagnetItem = &item;
        if (aMagnetItem->mItemType != MagnetItemType::MAGNET_ITEM_NONE)
        {
            MagnetMotion::Advance(*aMagnetItem, mX + aMagnetItem->mDestOffsetX,
                mY + aMagnetItem->mDestOffsetY, magnetAgeNs, Sexy::gUpdateIntervalNs);
        }
    }

    if (mState == PlantState::STATE_MAGNETSHROOM_CHARGING)
    {
        if (mStateCountdown.Due(ownerNowNs))
        {
            mState = PlantState::STATE_READY;

            float aAnimRate = RandRangeFloat(10.0f, 15.0f);
            PlayBodyReanim(ownerNowNs, ReanimActions::Magnetshroom::anim_idle, ReanimLoopType::REANIM_LOOP, 300ms, aAnimRate);
            if (gLawnApp->IsIZombieLevel())
            {
                Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);

                aBodyReanim->ApplyRate(0.0f);
            }

            if (auto items = MagnetItems(); !items.empty())
                items.front().mItemType = MagnetItemType::MAGNET_ITEM_NONE;
        }
    }
    else if (mState == PlantState::STATE_MAGNETSHROOM_SUCKING)
    {
        Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);

        if (aBodyReanim->mLoopCount > 0)
        {
            PlayBodyReanim(ownerNowNs, ReanimActions::Magnetshroom::anim_nonactive_idle2, ReanimLoopType::REANIM_LOOP, 200ms, 2.0f);
            if (gLawnApp->IsIZombieLevel())
            {
                aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);
                aBodyReanim->ApplyRate(0.0f);
            }

            mState = PlantState::STATE_MAGNETSHROOM_CHARGING;
        }
    }
    else
    {
        float aClosestDistance = 0.0f;
        Zombie* aClosestZombie = nullptr;

        const auto scan = [&](std::span<const uint16_t> slots)
        {
            for (const auto poolSlot : slots)
            {
                auto& zombie = BoardState::zombies[poolSlot];
                int aDiffY = zombie.mRow - mRow;

                if (zombie.mMindControlled)
                    continue;

                if (!zombie.mHasHead)
                    continue;

                if (zombie.mZombieHeight != ZombieHeight::HEIGHT_ZOMBIE_NORMAL || zombie.mZombiePhase == ZombiePhase::PHASE_RISING_FROM_GRAVE)
                    continue;

                if (zombie.IsDeadOrDying())
                    continue;

                if (aDiffY > 2 || aDiffY < -2)
                    continue;

                if (zombie.mZombiePhase == ZombiePhase::PHASE_DIGGER_TUNNELING ||
                    zombie.mZombiePhase == ZombiePhase::PHASE_DIGGER_STUNNED ||
                    zombie.mZombiePhase == ZombiePhase::PHASE_DIGGER_WALKING ||
                    zombie.mZombieType == ZombieType::ZOMBIE_POGO)
                {
                    if (!zombie.mHasObject)
                        continue;
                }
                else if (!(zombie.mHelmType == HelmType::HELMTYPE_PAIL ||
                    zombie.mHelmType == HelmType::HELMTYPE_FOOTBALL ||
                    zombie.mShieldType == ShieldType::SHIELDTYPE_DOOR ||
                    zombie.mShieldType == ShieldType::SHIELDTYPE_LADDER ||
                    zombie.mZombiePhase == ZombiePhase::PHASE_JACK_IN_THE_BOX_RUNNING))
                    continue;

                int aRadius = zombie.mIsEating ? 320 : 270;
                const int x = static_cast<int>(mX);
                if (!zombie.MayOverlapX(x - aRadius, x + aRadius))
                    continue;
                const Rect aZombieRect = zombie.GetZombieRect();
                if (aZombieRect.mX <= BOARD_WIDTH && GetCircleRectOverlap(x, mY + 20, aRadius, aZombieRect))
                {
                    float aDistance = Distance2D((mX), (mY), aZombieRect.mX, aZombieRect.mY);
                    aDistance += abs(aDiffY) * 80.0f;

                    // 槽位决胜：行主序≠池扫全序，平局取小槽=池扫严格<保留先见者
                    if (aClosestZombie == nullptr || aDistance < aClosestDistance ||
                        (aDistance == aClosestDistance && &zombie < aClosestZombie))
                    {
                        aClosestZombie = &zombie;
                        aClosestDistance = aDistance;
                    }
                }
            }
        };
        if (BoardState::zombies.Size())
        {
            for (int row = mRow - 2; row <= mRow + 2; ++row)
                scan(mBoard->NormalZombieSlotsInRow(row));
            scan(mBoard->BossZombieSlots());
        }

        if (aClosestZombie)
        {
            MagnetShroomAttactItem(ownerNowNs, aClosestZombie);
            return;
        }

        ////////////////////

        auto* aClosestLadder = mBoard->NearestLadder(mPlantCol, mRow);
        if (aClosestLadder && EnsureMagnetItems())
        {
            mState = PlantState::STATE_MAGNETSHROOM_SUCKING;
            mStateCountdown.Arm(ownerNowNs, 1500);
            PlayBodyReanim(ownerNowNs, ReanimActions::Magnetshroom::anim_shooting, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 12.0f);
            gLawnApp->PlayFoley(FoleyType::FOLEY_MAGNETSHROOM);

            MagnetItem* aMagnetItem = &MagnetItems().front();
            // Match GridItem::DrawLadder's actual top-left before transfer.
            aMagnetItem->mPosX = mBoard->GridToPixelX(aClosestLadder->mGridX, aClosestLadder->mGridY) + 25.0f;
            aMagnetItem->mPosY = mBoard->GridToPixelY(aClosestLadder->mGridX, aClosestLadder->mGridY) - 4.0f -
                PlantDrawHeightOffset(ownerNowNs, mBoard, this, mSeedType, mPlantCol, mRow);
            mBoard->FreeGridItem(BoardState::gridItems.IndexOf(aClosestLadder));
            aMagnetItem->mDestOffsetX = RandRangeFloat(-10.0f, 10.0f) + 10.0f;
            aMagnetItem->mDestOffsetY = RandRangeFloat(-10.0f, 10.0f);
            aMagnetItem->mItemType = MagnetItemType::MAGNET_ITEM_LADDER_PLACED;
            MagnetMotion::Bind(*aMagnetItem, mX + aMagnetItem->mDestOffsetX, mY + aMagnetItem->mDestOffsetY);
            mMagnet.startTimeNs = ownerNowNs;
        }
    }
}

static bool CanAttractCoin(const Pickup& coin, std::int64_t visualNowNs)
{
    return Pickup::IsMoney(coin.mType) && coin.mPickupMotion != PICKUP_MOTION_FROM_PRESENT &&
           !coin.mIsBeingCollected && visualNowNs - coin.mBirthTimeNs >= 500'000'000;
}

// Starting the animation only needs an eligible coin. Targets can change before the attraction frame.
bool Plant::HasGoldMagnetTarget(std::int64_t visualNowNs) const
{
    Pickup* coin = nullptr;
    for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::pickups.IsAllocated(poolSlot))
            continue;
        coin = &BoardState::pickups[poolSlot];
        if (CanAttractCoin(*coin, visualNowNs))
            return true;
    }
    return false;
}

//0x4624B0
void Plant::GoldMagnetFindTargets(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    unsigned limit = MAX_MAGNET_ITEMS;
    if (mMagnet.runID != MagnetPool::InvalidID)
    {
        limit = 0;
        for (const auto& item : MagnetItems())
            if (item.mItemType == MAGNET_ITEM_NONE)
                ++limit;
        if (!limit)
            return;
    }

    struct Candidate
    {
        float distance;
        unsigned slot;
    };
    std::array<Candidate, MAX_MAGNET_ITEMS> nearest;
    unsigned count = 0;
    auto& pickups = BoardState::pickups;
    Pickup* coin = nullptr;
    for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::pickups.IsAllocated(poolSlot))
            continue;
        coin = &pickups[poolSlot];
        if (!CanAttractCoin(*coin, visualNowNs))
            continue;

        const float distance = Distance2D(mX + mWidth / 2, mY + mHeight / 2,
                                          coin->mX + coin->mWidth / 2, coin->mY + coin->mHeight / 2);
        // The ascending index visits lower slots first. Only a strictly closer coin can displace one.
        if (count == limit && distance >= nearest[count - 1].distance)
            continue;
        if (count < limit)
            ++count;
        unsigned pos = count - 1;
        while (pos && distance < nearest[pos - 1].distance)
        {
            nearest[pos] = nearest[pos - 1];
            --pos;
        }
        nearest[pos] = {distance, poolSlot};
    }

    if (!count || !EnsureMagnetItems())
        return;

    unsigned next = 0;
    for (auto& item : MagnetItems())
    {
        if (next == count)
            break;
        if (item.mItemType != MAGNET_ITEM_NONE)
            continue;
        const auto slot = nearest[next++].slot;
        auto* aCoin = &pickups[slot];
        auto* aMagnetItem = &item;
        aMagnetItem->mPosX = aCoin->mX + 15.0f;
        aMagnetItem->mPosY = aCoin->mY + 15.0f;
        aMagnetItem->mDestOffsetX = RandRangeFloat(20.0f, 40.0f);
        aMagnetItem->mDestOffsetY = RandRangeFloat(-20.0f, 0.0f) + 20.0f;

        switch (aCoin->mType)
        {
        case PickupType::PICKUP_SILVER:     aMagnetItem->mItemType = MagnetItemType::MAGNET_ITEM_SILVER_COIN;   break;
        case PickupType::PICKUP_GOLD:       aMagnetItem->mItemType = MagnetItemType::MAGNET_ITEM_GOLD_COIN;     break;
        case PickupType::PICKUP_DIAMOND:    aMagnetItem->mItemType = MagnetItemType::MAGNET_ITEM_DIAMOND;       break;
        default:                        TOD_ASSERT(false);                                                       return;
        }

        MagnetMotion::Bind(*aMagnetItem, mX + aMagnetItem->mDestOffsetX, mY + aMagnetItem->mDestOffsetY);
        mMagnet.startTimeNs = ownerNowNs;
        mBoard->FreePickup(slot);
    }
}

//0x4625D0
bool Plant::IsAGoldMagnetAboutToSuck(std::int64_t ownerNowNs)
{
    Plant* aPlant = nullptr;
    for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::plants.IsAllocated(poolSlot))
            continue;
        aPlant = &BoardState::plants[poolSlot];
        if (mBoard->IsPlantDeadAt(poolSlot)) continue;
        if (aPlant->mSeedType == SEED_GOLD_MAGNET && aPlant->mState == STATE_MAGNETSHROOM_SUCKING && !aPlant->NotOnGround())
        {
            Reanimation* aBodyReanim = gLawnApp->ReanimationGet(aPlant->mBodyReanimID);

            if ((static_cast<double>(aBodyReanim->SamplePlayback().phaseNs) / aBodyReanim->mPeriodNs) < 0.5f)
            {
                return true;
            }
        }
    }

    return false;
}

//0x462680
void Plant::UpdateGoldMagnetShroom(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    const auto magnetAgeNs = ownerNowNs - mMagnet.startTimeNs;
    Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);


    bool aIsSuckingCoin = false;
    for (auto& item : MagnetItems())
    {
        auto* aMagnetItem = &item;
        if (aMagnetItem->mItemType != MagnetItemType::MAGNET_ITEM_NONE)
        {
            if (MagnetMotion::Advance(*aMagnetItem, mX + aMagnetItem->mDestOffsetX,
                mY + aMagnetItem->mDestOffsetY, magnetAgeNs, Sexy::gUpdateIntervalNs))
            {
                PickupType aPickupType;
                switch (aMagnetItem->mItemType)
                {
                case MagnetItemType::MAGNET_ITEM_SILVER_COIN:   aPickupType = PickupType::PICKUP_SILVER;      break;
                case MagnetItemType::MAGNET_ITEM_GOLD_COIN:     aPickupType = PickupType::PICKUP_GOLD;        break;
                case MagnetItemType::MAGNET_ITEM_DIAMOND:       aPickupType = PickupType::PICKUP_DIAMOND;     break;
                default:                                        TOD_ASSERT(false);                           return;
                }

                int aValue = Pickup::GetCoinValue(aPickupType);
                gLawnApp->mPlayerInfo->AddCoins(aValue);
                mBoard->mCoinsCollected += aValue;
                gLawnApp->PlayFoley(FoleyType::FOLEY_COIN);

                aMagnetItem->mItemType = MagnetItemType::MAGNET_ITEM_NONE;
            }
            else
            {
                aIsSuckingCoin = true;
            }
        }
    }

    if (!aIsSuckingCoin)
        ReleaseMagnetItems();

    if (mState == PlantState::STATE_MAGNETSHROOM_CHARGING)
    {
        if (mStateCountdown.Due(ownerNowNs))
        {
            mState = PlantState::STATE_READY;
        }
    }
    else if (mState == PlantState::STATE_MAGNETSHROOM_SUCKING)
    {
        if (aBodyReanim->ShouldTriggerTimedEvent(0.4f))
        {
            gLawnApp->PlayFoley(FoleyType::FOLEY_MAGNETSHROOM);
            GoldMagnetFindTargets(ownerNowNs, visualNowNs, animationNowNs);
        }

        if (aBodyReanim->mLoopCount > 0 && !aIsSuckingCoin)
        {
            PlayIdleAnim(ownerNowNs, 14.0f);
            mState = PlantState::STATE_MAGNETSHROOM_CHARGING;
            mStateCountdown.Arm(ownerNowNs, RandRangeInt(200, 300));
        }
    }
    else if (Sexy::gWholeLegacyTicks > 0 && !IsAGoldMagnetAboutToSuck(ownerNowNs) &&
             Sexy::UpdateChance(50) && HasGoldMagnetTarget(visualNowNs))
    {
        mBoard->mCoinBankFadeCount.Arm(mBoard->mBoardUiTimeNs, 1000);
        mState = PlantState::STATE_MAGNETSHROOM_SUCKING;
        PlayBodyReanim(ownerNowNs, ReanimActions::GoldMagnet::anim_attract, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 12.0f);
    }
}

//0x4629F0
void Plant::RemoveEffects()
{
    gLawnApp->RemoveParticle(mParticleID);
    // Squish removes effects now and Die runs again after the flattened
    // plant disappears. A released slot can already belong to another actor.
    gLawnApp->ReleaseOwnedReanimation(mBodyReanimID);
    if (HasPeaHeads(mSeedType))
        for (auto& id : mHeads.ids)
            gLawnApp->ReleaseOwnedReanimation(id);
    else if (mSeedType == SEED_POTATOMINE)
        gLawnApp->ReleaseOwnedReanimation(mPotatoLight);
    gLawnApp->ReleaseOwnedReanimation(mBlinkReanimID);
    gLawnApp->ReleaseOwnedReanimation(mSleepingReanimID);
}

//0x462B80
void Plant::Squish(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (NotOnGround())
        return;

    if (!mIsAsleep)
    {
        if (mSeedType == SeedType::SEED_CHERRYBOMB || mSeedType == SeedType::SEED_JALAPENO ||
            mSeedType == SeedType::SEED_DOOMSHROOM || mSeedType == SeedType::SEED_ICESHROOM)
        {
            DoSpecial(ownerNowNs, visualNowNs, animationNowNs);
            return;
        }
        else if (mSeedType == SeedType::SEED_POTATOMINE && mState != PlantState::STATE_NOTREADY)
        {
            DoSpecial(ownerNowNs, visualNowNs, animationNowNs);
            return;
        }
    }

    if (mSeedType == SeedType::SEED_SQUASH && mState != PlantState::STATE_NOTREADY)
        return;

    mDrawPlacement = BoardDrawPlacement::LawnRow(mRow, LawnApproachPosition::kSquishedPlant);
    mSquished = true;
    mBoard->InvalidateLightCoverage(mSeedType);
    mDisappearEndTimeNs = ownerNowNs + 5'000'000'000;
    gLawnApp->PlayFoley(FoleyType::FOLEY_SQUISH);
    RemoveEffects();

    GridItem* aLadder = mBoard->GetLadderAt(mPlantCol, mRow);
    if (aLadder)
    {
        mBoard->FreeGridItem(BoardState::gridItems.IndexOf(aLadder));
    }

    if (gLawnApp->IsIZombieLevel())
    {
        mBoard->mChallenge->IZombiePlantDropRemainingSun(this);
    }
}

//0x462CE0
// GOTY @Patoke: 0x4666E0
void Plant::UpdateBowling(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);

    const auto* rootTrack = aBodyReanim ? aBodyReanim->RootTrack() : nullptr;
    const float aRootScale = mSeedType == SeedType::SEED_GIANT_WALLNUT ? -2.0f : -1.0f;
    if (Sexy::gUpdateIntervalNs > INT64_MAX)
        throw std::overflow_error("bowling simulation interval exceeds clock range");
    const auto aNow = ownerNowNs;
    const auto aTravelTime = [](double distance) -> std::int64_t {
        const auto duration = std::abs(distance) * 5'000'000.0; // 200 pixels/second.
        if (!std::isfinite(duration) || duration >= 9223372036854775808.0)
            throw std::overflow_error("bowling row travel exceeds clock range");
        return std::llround(duration);
    };
    const auto aSampleRoot = [&](std::int64_t eventTime) {
        if (rootTrack)
            AdvanceRoot(*this, *aBodyReanim, aRootScale, ReanimClock::Subtract(eventTime, aNow), rootTrack);
        // Sample the anchor at every event, including intermediate row arrivals.
        // Keep the last valid cell while the nut rolls past the lawn edge.
        const int col = std::clamp((static_cast<int>(mX) + mWidth / 2 - LAWN_XMIN) / 80,
            0, MAX_GRID_SIZE_X - 1);
        if (col != mPlantCol)
        {
            const int oldCol = mPlantCol;
            mPlantCol = col;
            mBoard->MovePlantCellBucket(this, mRow, oldCol);
        }
        if (mX > 800)
            Die(ownerNowNs, visualNowNs, animationNowNs);
    };
    const auto aProcessRow = [&](std::int64_t eventTime, bool arrived) {
        aSampleRoot(eventTime);
        if (IsDead())
            return;
        const double aTargetY = mBoard->GridToPixelY(0, mRow);
        if (arrived)
            mY = static_cast<float>(aTargetY);
        else if (std::abs(aTargetY - mY) > 2.0)
            return;

        PlantState aNewState = arrived ? mState : PlantState::STATE_NOTREADY;
        if (arrived && mState == PlantState::STATE_BOWLING_UP && mRow <= 0)
        {
            aNewState = PlantState::STATE_BOWLING_DOWN;
        }
        else if (arrived && mState == PlantState::STATE_BOWLING_DOWN && mRow >= 4)
        {
            aNewState = PlantState::STATE_BOWLING_UP;
        }

        Zombie* aZombie = FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY);
        if (aZombie)
        {
            int aPosX = (mX) + mWidth / 2;
            int aPosY = (mY) + mHeight / 2;

            if (mSeedType == SeedType::SEED_EXPLODE_O_NUT)
            {
                gLawnApp->PlayFoley(FoleyType::FOLEY_CHERRYBOMB);
                gLawnApp->PlaySample(SOUND_BOWLINGIMPACT2);

                int aDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY) | 32U;
                mBoard->KillAllZombiesInRadius(mRow, aPosX, aPosY, 90, 1, true, aDamageRangeFlags);
                gLawnApp->AddTodParticle(aPosX, aPosY, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ParticleEffect::PARTICLE_POWIE, ownerNowNs);
                mBoard->mShakeCounter.Arm(mBoard->mBoardUiTimeNs, 12);
                mBoard->mShakeAmountX = 3;
                mBoard->mShakeAmountY = -4;

                Die(ownerNowNs, visualNowNs, animationNowNs);

                return;
            }

            gLawnApp->PlayFoley(FoleyType::FOLEY_BOWLINGIMPACT);
            mBoard->mShakeCounter.Arm(mBoard->mBoardUiTimeNs, 12);
            mBoard->mShakeAmountX = 1;
            mBoard->mShakeAmountY = -2;

            if (mSeedType == SeedType::SEED_GIANT_WALLNUT)
            {
                aZombie->TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 1'000'000, 0U);
            }
            else if (aZombie->mShieldType == ShieldType::SHIELDTYPE_DOOR && mState != PlantState::STATE_NOTREADY)
            {
                aZombie->TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 1800, 0U);
            }
            else if (aZombie->mShieldType != ShieldType::SHIELDTYPE_NONE)
            {
                aZombie->TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 400, 0U, Zombie::HitKind::Shield);
            }
            else if (aZombie->mHelmType != HelmType::HELMTYPE_NONE)
            {
                if (aZombie->mHelmType == HelmType::HELMTYPE_PAIL)
                {
                    gLawnApp->PlayFoley(FoleyType::FOLEY_SHIELD_HIT);
                }
                else if (aZombie->mHelmType == HelmType::HELMTYPE_TRAFFIC_CONE)
                {
                    gLawnApp->PlayFoley(FoleyType::FOLEY_PLASTIC_HIT);
                }

                aZombie->TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 900, 0U, Zombie::HitKind::Helm);
            }
            else
            {
                aZombie->TakeDamage(ownerNowNs, visualNowNs, animationNowNs, 1800, 0U);
            }

            if ((!gLawnApp->IsFirstTimeAdventureMode() || gLawnApp->mPlayerInfo->mLevel > 10) && mSeedType == SeedType::SEED_WALLNUT)
            {
                // Bowling and ZenGarden are mutually exclusive: this original
                // auxiliary slot counts impacts here, in legacy integer units.
                mZenProductionCountdown.mEndNs += Sexy::TicksToNs(1);
                // B 形态 -> 常量表 kBowlingBounceCoins（原 4 支链合并）：行序 =
                // impact count-2 直下标（==2/==3/==4 各一槽，>=5 收敛末槽）；
                // 四支共有的 SPAWN_SUN 音效提至分发前；>=5 支的成就发放为唯一
                // 动作差异，以 mAchv 位承载。多枚币按偏移升序逐枚投放在循环中
                // 保持原调用次序。
                static constexpr struct
                {
                    int mCount;
                    PickupType mCoin;
                    int mOffsets[3];
                    bool mAchv;
                } kBowlingBounceCoins[] = {
                    /* impacts == 2 */ { 1, PickupType::PICKUP_SILVER, { 0, 0, 0 }, false },
                    /* impacts == 3 */ { 2, PickupType::PICKUP_SILVER, { -5, 5, 0 }, false },
                    /* impacts == 4 */ { 3, PickupType::PICKUP_SILVER, { -10, 0, 10 }, false },
                    /* impacts >= 5 */ { 1, PickupType::PICKUP_GOLD, { 0, 0, 0 }, true },
                };
                static_assert(sizeof(kBowlingBounceCoins) / sizeof(kBowlingBounceCoins[0]) == 4, "kBowlingBounceCoins 槽位（2/3/4/>=5）");

                const int impacts = mZenProductionCountdown.Ticks(0);
                if (impacts >= 2)
                {
                    const unsigned aBounceSlot = impacts >= 5 ? 3u : static_cast<unsigned>(impacts) - 2u;
                    const auto& aRow = kBowlingBounceCoins[aBounceSlot];
                    gLawnApp->PlayFoley(FoleyType::FOLEY_SPAWN_SUN);
                    for (int i = 0; i < aRow.mCount; i++)
                    {
                        mBoard->AddPickup(aPosX + aRow.mOffsets[i], aPosY, aRow.mCoin, PickupMotion::PICKUP_MOTION_TOSS);
                    }
                    if (aRow.mAchv)
                    {
                        ReportAchievement::GiveAchievement(gLawnApp, RollSomeHeads, true); // @Patoke: add achievement
                    }
                }
            }

            if (mSeedType != SeedType::SEED_GIANT_WALLNUT)
            {
                if (mRow == 4 || mState == PlantState::STATE_BOWLING_DOWN)
                {
                    aNewState = PlantState::STATE_BOWLING_UP;
                }
                else if (mRow == 0 || mState == PlantState::STATE_BOWLING_UP)
                {
                    aNewState = PlantState::STATE_BOWLING_DOWN;
                }
                else
                {
                    aNewState = Sexy::Rand(2) ? PlantState::STATE_BOWLING_UP : PlantState::STATE_BOWLING_DOWN;
                }
            }
        }

        if (aNewState == PlantState::STATE_BOWLING_UP)
        {
            const int anOldRow = mRow;
            mRow--;
            mState = PlantState::STATE_BOWLING_UP;
            RefreshDrawPlacement();
            mBoard->MovePlantCellBucket(this, anOldRow, mPlantCol);
            mBowling.arrivalTimeNs = ReanimClock::Add(eventTime,
                aTravelTime(double(mBoard->GridToPixelY(0, mRow)) - mY));
        }
        else if (aNewState == PlantState::STATE_BOWLING_DOWN)
        {
            mState = PlantState::STATE_BOWLING_DOWN;
            RefreshDrawPlacement();
            const int anOldRow = mRow;
            mRow++;
            mBoard->MovePlantCellBucket(this, anOldRow, mPlantCol);
            mBowling.arrivalTimeNs = ReanimClock::Add(eventTime,
                aTravelTime(double(mBoard->GridToPixelY(0, mRow)) - mY));
        }
    };
    const bool aMoving = mState == PlantState::STATE_BOWLING_UP || mState == PlantState::STATE_BOWLING_DOWN;
    if (aMoving && mBowling.arrivalTimeNs == 0)
    {
        const auto aStart = ReanimClock::Subtract(aNow, static_cast<std::int64_t>(Sexy::gUpdateIntervalNs));
        mBowling.arrivalTimeNs = ReanimClock::Add(aStart,
            aTravelTime(double(mBoard->GridToPixelY(0, mRow)) - mY));
    }
    bool aProcessedNow = false;
    while (!IsDead() && (mState == PlantState::STATE_BOWLING_UP || mState == PlantState::STATE_BOWLING_DOWN) &&
        mBowling.arrivalTimeNs <= aNow)
    {
        const auto aArrival = mBowling.arrivalTimeNs;
        aProcessRow(aArrival, true);
        aProcessedNow = aArrival == aNow;
        if (!IsDead() && mBowling.arrivalTimeNs <= aArrival)
            throw std::overflow_error("bowling row arrival did not advance");
    }
    if (IsDead())
        return;
    if (mState == PlantState::STATE_BOWLING_UP || mState == PlantState::STATE_BOWLING_DOWN)
    {
        const double aRemaining = ReanimClock::Subtract(mBowling.arrivalTimeNs, aNow) / 5'000'000.0;
        mY = CheckedPosition(double(mBoard->GridToPixelY(0, mRow)) +
            (mState == PlantState::STATE_BOWLING_UP ? aRemaining : -aRemaining));
    }
    if (!aProcessedNow)
        aProcessRow(aNow, false);
}

//0x463150
// GOTY @Patoke: 0x466B70
void Plant::UpdateAbilities(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, std::uint64_t deltaNs)
{
    if (!IsInPlay())
    {
        // Garden plants advance while awake, independently of combat abilities.
        if (gLawnApp->mGameMode != GameMode::GAMEMODE_LIMBO_ZEN_GARDEN || mIsAsleep)
            mStateCountdown.Pause(ownerNowNs, deltaNs);
        if (mSpecialEndTimeNs != 0)
            mSpecialEndTimeNs = ReanimClock::Add(mSpecialEndTimeNs, static_cast<long long>(deltaNs));
        return;
    }

    if (mState == PlantState::STATE_DOINGSPECIAL || mSquished)
    {
        const auto nowNs = ownerNowNs;
        if (mDisappearEndTimeNs == 0)
            mDisappearEndTimeNs = nowNs - static_cast<std::int64_t>(Sexy::gUpdateIntervalNs) + 2'000'000'000;
        if (nowNs > mDisappearEndTimeNs)
        {
            // Do not retire a special before consuming its earlier event in
            // the same interval. A squished/asleep/carried plant still cannot
            // execute an attack. Removal is strictly after its deadline, so a
            // special at that exact deadline retains its original priority.
            if (mState == PlantState::STATE_DOINGSPECIAL && !mSquished && !mIsAsleep &&
                mOnBungeeState == PlantOnBungeeState::NOT_ON_BUNGEE &&
                mSpecialEndTimeNs != 0 && mSpecialEndTimeNs <= mDisappearEndTimeNs)
            {
                mSpecialEndTimeNs = 0;
                DoSpecial(ownerNowNs, visualNowNs, animationNowNs);
                if (IsDead())
                    return;
            }
            Die(ownerNowNs, visualNowNs, animationNowNs);
            return;
        }
    }

    if (mWakeUpEndTimeNs != 0)
    {
        const auto nowNs = ownerNowNs;
        const auto beforeNs = nowNs - static_cast<std::int64_t>(Sexy::gUpdateIntervalNs);
        const auto soundNs = mWakeUpEndTimeNs - 600'000'000;
        if (beforeNs < soundNs && nowNs >= soundNs)
            gLawnApp->PlayFoley(FoleyType::FOLEY_WAKEUP);
        if (nowNs >= mWakeUpEndTimeNs)
        {
            mWakeUpEndTimeNs = 0;
            SetSleeping(ownerNowNs, animationNowNs, false);
        }
    }

    if (mIsAsleep || mSquished || mOnBungeeState != PlantOnBungeeState::NOT_ON_BUNGEE)
    {
        mStateCountdown.Pause(ownerNowNs, deltaNs);
        if (mSpecialEndTimeNs != 0)
            mSpecialEndTimeNs = ReanimClock::Add(mSpecialEndTimeNs, static_cast<long long>(deltaNs));
        return;
    }

    // Preserve the original pre-ability shooting/cleanup order, but stop before
    // a launch would replace the pending action. UpdateShooter consumes the
    // remaining subintervals in deadline order below; no per-object timestamp.
    // No pending attack: leave the cursor at the existing launch-window start.
    // The scheduler will still consume a newly started attack in this interval.
    const bool shooter = GetPlantDefinition(mSeedType).mSubClass == PlantSubClass::SUBCLASS_SHOOTER;
    std::int64_t aShootingUntilNs=INT64_MIN;
    if (mShootingEndTimeNs!=0)
    {
        const auto aShootingBeginNs=shooter
            ? std::min(ownerNowNs,mLaunchWindowStartNs)
            : ownerNowNs-static_cast<std::int64_t>(Sexy::gUpdateIntervalNs);
        aShootingUntilNs=shooter
            ? std::clamp(NextShooterTrigger(*this,mLaunchWindowStartNs),aShootingBeginNs,ownerNowNs)
            : ownerNowNs;
        UpdateShooting(aShootingUntilNs,visualNowNs,animationNowNs,aShootingBeginNs);
    }


    if (gLawnApp->IsWallnutBowlingLevel() && IsBowlingNut())
    {
        UpdateBowling(ownerNowNs, visualNowNs, animationNowNs);
        return;
    }

    switch (mSeedType)
    {
    case SeedType::SEED_SUNFLOWER:
    case SeedType::SEED_MARIGOLD:
    case SeedType::SEED_TWINSUNFLOWER:
        UpdateProductionPlant(ownerNowNs);
        break;
    case SeedType::SEED_POTATOMINE:
        UpdatePotato(ownerNowNs, visualNowNs, animationNowNs);
        break;
    case SeedType::SEED_CHOMPER:
        UpdateChomper(ownerNowNs, visualNowNs, animationNowNs);
        break;
    case SeedType::SEED_SUNSHROOM:
        UpdateSunShroom(ownerNowNs);
        break;
    case SeedType::SEED_GRAVEBUSTER:
        UpdateGraveBuster(ownerNowNs, visualNowNs, animationNowNs);
        break;
    case SeedType::SEED_SCAREDYSHROOM:
        UpdateScaredyShroom(ownerNowNs);
        break;
    case SeedType::SEED_ICESHROOM:
        UpdateIceShroom(ownerNowNs);
        break;
    case SeedType::SEED_DOOMSHROOM:
        UpdateDoomShroom(ownerNowNs);
        break;
    case SeedType::SEED_LILYPAD:
        UpdateLilypad(ownerNowNs);
        break;
    case SeedType::SEED_SQUASH:
        UpdateSquash(ownerNowNs, visualNowNs, animationNowNs);
        break;
    case SeedType::SEED_TANGLEKELP:
        UpdateTanglekelp(ownerNowNs, visualNowNs, animationNowNs);
        break;
    case SeedType::SEED_SPIKEWEED:
    case SeedType::SEED_SPIKEROCK:
        UpdateSpikeweed(ownerNowNs, visualNowNs, animationNowNs);
        break;
    case SeedType::SEED_TORCHWOOD:
        UpdateTorchwood();
        break;
    case SeedType::SEED_CACTUS:
        UpdateCactus(ownerNowNs);
        break;
    case SeedType::SEED_BLOVER:
        UpdateBlover(ownerNowNs, visualNowNs, animationNowNs);
        break;
    case SeedType::SEED_MAGNETSHROOM:
        UpdateMagnetShroom(ownerNowNs);
        break;
    case SeedType::SEED_FLOWERPOT:
        UpdateFlowerPot(ownerNowNs);
        break;
    case SeedType::SEED_INSTANT_COFFEE:
        UpdateCoffeeBean(ownerNowNs, visualNowNs, animationNowNs);
        break;
    case SeedType::SEED_UMBRELLA:
        UpdateUmbrella(ownerNowNs);
        break;
    case SeedType::SEED_GOLD_MAGNET:
        UpdateGoldMagnetShroom(ownerNowNs, visualNowNs, animationNowNs);
        break;
    case SeedType::SEED_COBCANNON:
        UpdateCobCannon(ownerNowNs);
        break;
    case SeedType::SEED_IMITATER:
        UpdateImitater(ownerNowNs, visualNowNs, animationNowNs);
        break;
    default:
        break;
    }
    if (shooter)
    {
        UpdateShooter(ownerNowNs,visualNowNs,animationNowNs,aShootingUntilNs);
    }
    if (mSpecialEndTimeNs != 0 && ownerNowNs >= mSpecialEndTimeNs)
    {
        mSpecialEndTimeNs = 0; // Consume before callbacks can schedule another action.
        DoSpecial(ownerNowNs, visualNowNs, animationNowNs);
    }
}

//0x463420
bool Plant::IsPartOfUpgradableTo(SeedType theUpgradedType)
{
    if (theUpgradedType == SeedType::SEED_COBCANNON && mSeedType == SeedType::SEED_KERNELPULT)
    {
        return mBoard->IsValidCobCannonSpot(mPlantCol, mRow) || mBoard->IsValidCobCannonSpot(mPlantCol - 1, mRow);
    }

    return IsUpgradableTo(theUpgradedType);
}

PlantHighlight::PlantHighlight(Board& board)
{
    const auto& cursor = board.SelectionCursor();
    if (cursor.mCursorType == CURSOR_TYPE_NORMAL)
        return;

    if (cursor.mCursorType == CURSOR_TYPE_PLANT_FROM_GLOVE)
        glovePlantID = cursor.mGlovePlantID;

    upgrade = board.GetSeedTypeInCursor(cursor);
    base = Plant::UpgradeBase(upgrade);
}

//0x463470
bool Plant::IsUpgradableTo(SeedType theUpgradedType)
{
    const SeedType base = UpgradeBase(theUpgradedType);
    if (base == SEED_NONE || mSeedType != base)
        return false;

    if (theUpgradedType == SEED_COBCANNON)
        return mBoard->IsValidCobCannonSpot(mPlantCol, mRow);
    if (theUpgradedType == SEED_CATTAIL)
    {
        const Plant* top = mBoard->GetTopPlantAt(mPlantCol, mRow, PlantPriority::TOPPLANT_ONLY_NORMAL_POSITION);
        return !top || top->mSeedType != SEED_CATTAIL;
    }
    return true;
}

//0x4635C0
// GOTY @Patoke: 0x466FD0
void Plant::UpdateReanimColor(std::int64_t ownerNowNs, const PlantHighlight* highlight)
{
    if (!mIsOnBoard)
        return;

    Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);

    if (aBodyReanim == nullptr)
        return;

    // Standalone updates (e.g. moving a garden plant) have no enclosing board pass.
    const auto selection = highlight ? *highlight : PlantHighlight(*mBoard);
    bool isOnGlove = false;
    if (selection.glovePlantID != PLANTID_NULL)
    {
        const Plant* plant = BoardState::plants.DataArrayTryToGet(selection.glovePlantID);
        isOnGlove = plant && plant->mPlantCol == mPlantCol && plant->mRow == mRow;
    }

    Color aColorOverride = mSeedType == SEED_EXPLODE_O_NUT ? Color(255, 64, 64) : Color::White;
    if (isOnGlove)
    {
        aColorOverride = Color(128, 128, 128);
    }
    else if (mSeedType == selection.base && selection.base != SEED_NONE)
    {
        const SeedType held = selection.upgrade;
        const bool fitsHere = IsPartOfUpgradableTo(held) && mBoard->CanPlantAt(mPlantCol, mRow, held) == PLANTING_OK;
        if (fitsHere || (held == SEED_COBCANNON && mBoard->CanPlantAt(mPlantCol - 1, mRow, held) == PLANTING_OK))
            aColorOverride = GetFlashingColorNs(ownerNowNs, 900'000'000);
    }

    aBodyReanim->mColorOverride = aColorOverride;

    if (mHighlighted)
    {
        aBodyReanim->mExtraAdditiveColor = Color(255, 255, 255, 196);
        aBodyReanim->mEnableExtraAdditiveDraw = true;
        if (mImitaterType == SeedType::SEED_IMITATER)
        {
            aBodyReanim->mExtraAdditiveColor = Color(255, 255, 255, 92);
        }
    }
    else if (mBeghouledFlashEndTimeNs > ownerNowNs)
    {
        int anAlpha = TodAnimateCurveNs(500'000'000, 0, std::max<std::int64_t>(0, mBeghouledFlashEndTimeNs - ownerNowNs) % 500'000'000, 0, 128, Curves::Bounce);
        aBodyReanim->mExtraAdditiveColor = Color(255, 255, 255, anAlpha);
        aBodyReanim->mEnableExtraAdditiveDraw = true;
    }
    else if (mEatenFlashEndTimeNs > ownerNowNs)
    {
        int aGrayness = ClampInt(static_cast<int>(std::max<std::int64_t>(0, mEatenFlashEndTimeNs - ownerNowNs) / 10'000'000) * 3, 0, mImitaterType == SeedType::SEED_IMITATER ? 128 : 255);
        aBodyReanim->mExtraAdditiveColor = Color(aGrayness, aGrayness, aGrayness);
        aBodyReanim->mEnableExtraAdditiveDraw = true;
    }
    else
    {
        aBodyReanim->mEnableExtraAdditiveDraw = false;
    }

    if (mBeghouledFlashEndTimeNs > ownerNowNs)
    {
        int anAlpha = TodAnimateCurveNs(500'000'000, 0, std::max<std::int64_t>(0, mBeghouledFlashEndTimeNs - ownerNowNs) % 500'000'000, 0, 128, Curves::Bounce);
        aBodyReanim->mExtraOverlayColor = Color(255, 255, 255, anAlpha);
        aBodyReanim->mEnableExtraOverlayDraw = true;
    }
    else
    {
        aBodyReanim->mEnableExtraOverlayDraw = false;
    }

    aBodyReanim->PropogateColorToAttachments();
}

//0x4638F0
bool Plant::IsInPlay()
{
    return mIsOnBoard && gLawnApp->mGameMode != GameMode::GAMEMODE_LIMBO_ZEN_GARDEN && gLawnApp->mGameMode != GameMode::GAMEMODE_TREE_OF_WISDOM;
}

//0x463920
void Plant::UpdateReanim(std::int64_t ownerNowNs, std::int64_t animationNowNs, const PlantHighlight* highlight)
{
    Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);

    if (aBodyReanim == nullptr)
        return;

    UpdateReanimColor(ownerNowNs, highlight);

    float aOffsetX = mShakeOffsetX;
    float aOffsetY = PlantDrawHeightOffset(ownerNowNs, mBoard, this, mSeedType, mPlantCol, mRow);
    float aScaleX = 1.0f, aScaleY = 1.0f;
    if ((gLawnApp->mGameMode == GameMode::GAMEMODE_LIMBO_BIG_TIME) &&
        (mSeedType == SeedType::SEED_WALLNUT || mSeedType == SeedType::SEED_SUNFLOWER || mSeedType == SeedType::SEED_MARIGOLD))
    {
        aScaleX = 1.5f;
        aScaleY = 1.5f;
        aOffsetX -= 20.0f;
        aOffsetY -= 40.0f;
    }
    if (mSeedType == SeedType::SEED_GIANT_WALLNUT)
    {
        aScaleX = 2.0f;
        aScaleY = 2.0f;
        aOffsetX -= 76.0f;
        aOffsetY -= 64.0f;
    }
    if (mSeedType == SeedType::SEED_INSTANT_COFFEE)
    {
        aScaleX = 0.8f;
        aScaleY = 0.8f;
        aOffsetX += 12.0f;
        aOffsetY += 10.0f;
    }
    if (mSeedType == SeedType::SEED_POTATOMINE)
    {
        aScaleX = 0.8f;
        aScaleY = 0.8f;
        aOffsetX += 12.0f;
        aOffsetY += 12.0f;
    }
    if (mState == PlantState::STATE_GRAVEBUSTER_EATING)
    {
        aOffsetY += TodAnimateCurveNs(4'000'000'000LL, 0, mStateCountdown.Remaining(ownerNowNs), 0.0f, 30.0f, Curves::Linear);
    }
    if (mWakeUpEndTimeNs > 0 &&
        mWakeUpEndTimeNs > ownerNowNs)
    {
        float aScaleFactor = TodAnimateCurveNs(700'000'000, 0, std::max<std::int64_t>(0, mWakeUpEndTimeNs - ownerNowNs), 1.0f, 0.8f, Curves::EaseSinWave);
        aScaleY *= aScaleFactor;
        aOffsetY += 80.0f - 80.0f * aScaleFactor;
    }

    if (aBodyReanim->UpdateAt(animationNowNs, Sexy::gUpdateIntervalNs))
    {
        RemoveEffects();
        return;
    }
    if (auto* sleepingReanim = gLawnApp->ReanimationTryToGet(mSleepingReanimID);
        sleepingReanim && sleepingReanim->UpdateAt(animationNowNs, Sexy::gUpdateIntervalNs))
        gLawnApp->ReleaseOwnedReanimation(mSleepingReanimID);

    if (mSeedType == SeedType::SEED_LEFTPEATER)
    {
        aOffsetX += 80.0f * aScaleX;
        aScaleX *= -1.0f;
    }

    if (mPottedPlantIndex != -1)
    {
        PottedPlant* aPottedPlant = &gLawnApp->mPlayerInfo->mPottedPlant[mPottedPlantIndex];

        if (aPottedPlant->mFacing == PottedPlant::FacingDirection::FACING_LEFT)
        {
            aOffsetX += 80.0f * aScaleX;
            aScaleX *= -1.0f;
        }

        // B 形态 -> 常量表 kPottedPlantAgeClip（原 3 支 6 赋值链；行序 =
        // PottedPlantAge 枚举数值序 SPROUT(0)..FULL(3) 全段 4 槽）。原链无
        // SPROUT 独立支：SPROUT 与表外值均落原 else 支（= FULL 参数），
        // 三处共体以具名行 kPottedPlantFullGrownClip 复用，任意输入语义
        // 与原链逐值一致。
        struct PottedPlantClip
        {
            float mOffsetXStart;
            float mOffsetXEnd;
            float mOffsetYStart;
            float mOffsetYEnd;
            float mScaleStart;
            float mScaleEnd;
        };
        static constexpr PottedPlantClip kPottedPlantFullGrownClip = { 10.0f, 0.0f, 20.0f, 0.0f, 0.75f, 1.0f };
        static constexpr PottedPlantClip kPottedPlantAgeClip[(int)PottedPlantAge::PLANTAGE_FULL + 1] = {
            /* [0] PLANTAGE_SPROUT（原链落 else 支） */ kPottedPlantFullGrownClip,
            /* [1] PLANTAGE_SMALL  */ { 20.0f, 20.0f, 40.0f, 40.0f, 0.5f, 0.5f },
            /* [2] PLANTAGE_MEDIUM */ { 20.0f, 10.0f, 40.0f, 20.0f, 0.5f, 0.75f },
            /* [3] PLANTAGE_FULL（原 else 支） */ kPottedPlantFullGrownClip,
        };
        static_assert((int)PottedPlantAge::PLANTAGE_SPROUT == 0 && (int)PottedPlantAge::PLANTAGE_SMALL == 1 &&
            (int)PottedPlantAge::PLANTAGE_MEDIUM == 2 && (int)PottedPlantAge::PLANTAGE_FULL == 3,
            "PottedPlantAge 键值须与 kPottedPlantAgeClip 行序一致");

        float aOffsetXStart, aOffsetXEnd;
        float aOffsetYStart, aOffsetYEnd;
        float aScaleStart, aScaleEnd;
        const unsigned aAgeIndex = static_cast<unsigned>(aPottedPlant->mPlantAge);
        const PottedPlantClip& aClip = aAgeIndex < sizeof(kPottedPlantAgeClip) / sizeof(kPottedPlantAgeClip[0]) ?
            kPottedPlantAgeClip[aAgeIndex] : kPottedPlantFullGrownClip;
        aOffsetXStart = aClip.mOffsetXStart;
        aOffsetXEnd = aClip.mOffsetXEnd;
        aOffsetYStart = aClip.mOffsetYStart;
        aOffsetYEnd = aClip.mOffsetYEnd;
        aScaleStart = aClip.mScaleStart;
        aScaleEnd = aClip.mScaleEnd;

        float aAnimatedOffsetX = TodAnimateCurveNs(1'000'000'000, 0, mStateCountdown.Remaining(ownerNowNs), aOffsetXStart, aOffsetXEnd, Curves::Linear);
        float aAnimatedOffsetY = TodAnimateCurveNs(1'000'000'000, 0, mStateCountdown.Remaining(ownerNowNs), aOffsetYStart, aOffsetYEnd, Curves::Linear);
        float aAnimatedScale = TodAnimateCurveNs(1'000'000'000, 0, mStateCountdown.Remaining(ownerNowNs), aScaleStart, aScaleEnd, Curves::Linear);

        aOffsetX += aAnimatedOffsetX * aScaleX;
        aOffsetY += aAnimatedOffsetY * aScaleY;
        aScaleX *= aAnimatedScale;
        aScaleY *= aAnimatedScale;
        aOffsetX += gLawnApp->mZenGarden->ZenPlantOffsetX(aPottedPlant);
        aOffsetY += gLawnApp->mZenGarden->PlantPottedDrawHeightOffset(mSeedType, aScaleY);
    }

    aBodyReanim->mOverlayMatrix.m02 = aOffsetX;
    aBodyReanim->mOverlayMatrix.m12 = aOffsetY;
    aBodyReanim->mOverlayMatrix.m00 = aScaleX;
    aBodyReanim->mOverlayMatrix.m11 = aScaleY;
}

//0x463E40
void Plant::Update(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, std::uint64_t theLevelDeltaNs, const PlantHighlight* highlight)
{
    mLaunchClockActive = false;
    const auto scene = gLawnApp->mGameScene;
    const bool doUpdate = scene == GameScenes::SCENE_PLAYING ||
        (scene == GameScenes::SCENE_LEVEL_INTRO && mIsOnBoard && gLawnApp->IsWallnutBowlingLevel()) ||
        !mIsOnBoard || gLawnApp->mGameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN ||
        mBoard->mCutScene->ShouldRunUpsellBoard();

    for (const auto id : {mBodyReanimID, HeadID(0), HeadID(1), HeadID(2),
        mBlinkReanimID, LightID(), mSleepingReanimID})
        gLawnApp->mEffectSystem->mReanimationHolder->PrepareTimeAt(id, animationNowNs);
    if (mShootingEndTimeNs != 0 && (!doUpdate || mIsAsleep || mSquished ||
        mOnBungeeState != PlantOnBungeeState::NOT_ON_BUNGEE || NotOnGround()))
        mShootingEndTimeNs = ReanimClock::Add(mShootingEndTimeNs, static_cast<std::int64_t>(theLevelDeltaNs));
    // Translate only during local suspension. Ordinary updates compare the
    // supplied owner time directly; there is no per-plant previous timestamp.
    if (!doUpdate)
        mStateCountdown.Pause(ownerNowNs, theLevelDeltaNs);
    if (!doUpdate)
        if (mSpecialEndTimeNs != 0)
            mSpecialEndTimeNs = ReanimClock::Add(mSpecialEndTimeNs, static_cast<long long>(theLevelDeltaNs));
    if (!doUpdate)
        if (mNextBlinkTimeNs != 0)
            mNextBlinkTimeNs = ReanimClock::Add(mNextBlinkTimeNs, static_cast<long long>(theLevelDeltaNs));
    if (doUpdate)
    {
        UpdateAbilities(ownerNowNs, visualNowNs, animationNowNs, theLevelDeltaNs);
        Animate(ownerNowNs, animationNowNs, theLevelDeltaNs);

        if (mPlantHealth < 0)
            Die(ownerNowNs, visualNowNs, animationNowNs);

        UpdateReanim(ownerNowNs, animationNowNs, highlight);
    }
    if (!mLaunchClockActive)
    {
        // A plant born during this step already starts at now, not at step begin.
        const auto aNow = ownerNowNs;
        const auto aFreezeNs = std::min<std::uint64_t>(theLevelDeltaNs,
            aNow > mLaunchWindowStartNs ? aNow - mLaunchWindowStartNs : 0);
        mNextLaunchTimeNs = PlantLaunchClock::Add(mNextLaunchTimeNs, aFreezeNs);
        mLaunchWindowStartNs = PlantLaunchClock::Add(mLaunchWindowStartNs, aFreezeNs);
    }
}

//0x463EF0
bool Plant::NotOnGround()
{
    if (mSeedType == SeedType::SEED_SQUASH)
    {
        if (mState == PlantState::STATE_SQUASH_RISING || mState == PlantState::STATE_SQUASH_FALLING || mState == PlantState::STATE_SQUASH_DONE_FALLING)
            return true;
    }

    return mSquished || mOnBungeeState == PlantOnBungeeState::RISING_WITH_BUNGEE || IsDead();
}

//0x463F30
Reanimation* Plant::AttachBlinkAnim(std::int64_t ownerNowNs, std::int64_t animationNowNs, Reanimation* theReanimBody)
{
    const PlantDefinition& aPlantDef = GetPlantDefinition(mSeedType);
    LawnApp* aApp = (LawnApp*)gSexyAppBase;
    Reanimation* aAnimToAttach = theReanimBody;
    ReanimAction blinkAction = ReanimActions::Blink::anim_blink(theReanimBody->mReanimationType);
    ReanimTrackId aTrackToAttach = ReanimTrackId::None;

    switch (mSeedType)
    {
    case SeedType::SEED_PEASHOOTER:
    case SeedType::SEED_SNOWPEA:
    case SeedType::SEED_REPEATER:
    case SeedType::SEED_GATLINGPEA:
    case SeedType::SEED_LEFTPEATER: {
        if (theReanimBody->TrackExists(ReanimTrackId::anim_stem))
        {
            ReanimatorTrackInstance* aTrackInstance = theReanimBody->GetTrackInstanceByName(ReanimTrackId::anim_stem);
            aAnimToAttach = FindReanimAttachment(aTrackInstance->mAttachmentID);
        }
        else if (theReanimBody->TrackExists(ReanimTrackId::anim_idle))
        {
            ReanimatorTrackInstance* aTrackInstance = theReanimBody->GetTrackInstanceByName(ReanimTrackId::anim_idle);
            aAnimToAttach = FindReanimAttachment(aTrackInstance->mAttachmentID);
        }
        break;
    }
    case SeedType::SEED_WALLNUT:
    case SeedType::SEED_TALLNUT:
    case SeedType::SEED_EXPLODE_O_NUT:
    case SeedType::SEED_GIANT_WALLNUT: {
        int aHit = Rand(10);
        if (const auto twitch = ReanimActions::Blink::anim_blink_twitch(theReanimBody->mReanimationType);
            aHit < 1 && twitch.Valid())
        {
            blinkAction = twitch;
        }
        else
        {
            blinkAction = aHit < 7 ? ReanimActions::Blink::anim_blink_twice(theReanimBody->mReanimationType) : ReanimActions::Blink::anim_blink_thrice(theReanimBody->mReanimationType);
        }
        break;
    }
    case SeedType::SEED_THREEPEATER: {
        int aHit = Rand(3);
        if (aHit == 0)
        {
            blinkAction = ReanimActions::ThreePeater::anim_blink1;
            aTrackToAttach = ReanimTrackId::anim_face1;
            ReanimatorTrackInstance* aTrackInstance = &theReanimBody->Tracks()[ReanimTracks::ThreePeater::anim_head1];
            aAnimToAttach = FindReanimAttachment(aTrackInstance->mAttachmentID);
        }
        else if (aHit == 1)
        {
            blinkAction = ReanimActions::ThreePeater::anim_blink2;
            aTrackToAttach = ReanimTrackId::anim_face2;
            ReanimatorTrackInstance* aTrackInstance = &theReanimBody->Tracks()[ReanimTracks::ThreePeater::anim_head2];
            aAnimToAttach = FindReanimAttachment(aTrackInstance->mAttachmentID);
        }
        else
        {
            blinkAction = ReanimActions::ThreePeater::anim_blink3;
            aTrackToAttach = ReanimTrackId::anim_face3;
            ReanimatorTrackInstance* aTrackInstance = &theReanimBody->Tracks()[ReanimTracks::ThreePeater::anim_head3];
            aAnimToAttach = FindReanimAttachment(aTrackInstance->mAttachmentID);
        }
        break;
    }
    case SeedType::SEED_SPLITPEA: {
        if (Rand(2) == 0)
        {
            blinkAction = ReanimActions::Blink::anim_blink(theReanimBody->mReanimationType);
            aTrackToAttach = ReanimTrackId::anim_face;
            aAnimToAttach = gLawnApp->ReanimationTryToGet(HeadID(0));
        }
        else
        {
            blinkAction = ReanimActions::Blink::anim_blink2(theReanimBody->mReanimationType);
            aTrackToAttach = ReanimTrackId::anim_face2;
            aAnimToAttach = gLawnApp->ReanimationTryToGet(HeadID(1));
        }
        break;
    }
    case SeedType::SEED_TWINSUNFLOWER: {
        if (Rand(2) == 0)
        {
            blinkAction = ReanimActions::Blink::anim_blink(theReanimBody->mReanimationType);
            aTrackToAttach = ReanimTrackId::anim_face;
        }
        else
        {
            blinkAction = ReanimActions::TwinSunflower::anim_blink2;
            aTrackToAttach = ReanimTrackId::anim_face2;
        }
        break;
    }
    default:
        break;
    }

    if (aAnimToAttach == nullptr)
    {
        TodTrace("Missing head anim");
        return nullptr;
    }

    if (!blinkAction.Valid())
        return nullptr;

    Reanimation* aBlinkReanim = aApp->NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), aPlantDef.mReanimationType, animationNowNs);
    aBlinkReanim->SetFramesForLayer(blinkAction);
    aBlinkReanim->ChangeLoopType(ReanimLoopType::REANIM_PLAY_ONCE_FULL_LAST_FRAME_AND_HOLD);
    aBlinkReanim->ApplyRate(15.0f);
    aBlinkReanim->mColorOverride = theReanimBody->mColorOverride;

    if (aTrackToAttach != ReanimTrackId::None && aAnimToAttach->TrackExists(aTrackToAttach))
    {
        if (!aBlinkReanim->AttachToAnotherReanimation(aAnimToAttach, aTrackToAttach, 1))
            return nullptr;
    }
    else if (aAnimToAttach->TrackExists(ReanimTrackId::anim_face))
    {
        if (!aBlinkReanim->AttachToAnotherReanimation(aAnimToAttach, ReanimTrackId::anim_face, 1))
            return nullptr;
    }
    else if (aAnimToAttach->TrackExists(ReanimTrackId::anim_idle))
    {
        if (!aBlinkReanim->AttachToAnotherReanimation(aAnimToAttach, ReanimTrackId::anim_idle, 1))
            return nullptr;
    }
    else
    {
        TodTrace("Missing anim_idle for blink");
        aBlinkReanim->mReanimationHolder->InsertIndependent(aApp->ReanimationGetID(aBlinkReanim));
    }

    aBlinkReanim->mFilterEffect = theReanimBody->mFilterEffect;
    return aBlinkReanim;
}

//0x464230
void Plant::DoBlink(std::int64_t ownerNowNs, std::int64_t animationNowNs)
{
    mNextBlinkTimeNs = ReanimClock::Add(ownerNowNs, (400 + Rand(400)) * 10'000'000LL);

    if (NotOnGround() || mShootingEndTimeNs != 0)
        return;

    if (mSeedType == SeedType::SEED_POTATOMINE && mState != PlantState::STATE_POTATO_ARMED)
        return;

    if (mState == PlantState::STATE_CACTUS_RISING || mState == PlantState::STATE_CACTUS_HIGH || mState == PlantState::STATE_CACTUS_LOWERING ||
        mState == PlantState::STATE_MAGNETSHROOM_SUCKING || mState == PlantState::STATE_MAGNETSHROOM_CHARGING)
        return;

    EndBlink();
    Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);

    if (aBodyReanim == nullptr)
        return;

    if ((mSeedType == SeedType::SEED_TALLNUT && aBodyReanim->VariantOption(ReanimTrackId::anim_idle) == ReanimOptions::Tallnut::anim_idle::TALLNUT_CRACKED2) ||
        (mSeedType == SeedType::SEED_GARLIC && aBodyReanim->VariantOption(ReanimTrackId::anim_face) == ReanimOptions::Garlic::anim_face::GARLIC_BODY3))
        return;

    if (mSeedType == SeedType::SEED_WALLNUT || mSeedType == SeedType::SEED_TALLNUT ||
        mSeedType == SeedType::SEED_EXPLODE_O_NUT || mSeedType == SeedType::SEED_GIANT_WALLNUT)
    {
        mNextBlinkTimeNs = ReanimClock::Add(ownerNowNs, (1000 + Rand(1000)) * 10'000'000LL);
    }

    Reanimation* aBlinkReanim = AttachBlinkAnim(ownerNowNs, animationNowNs, aBodyReanim);
    if (aBlinkReanim)
    {
        mBlinkReanimID = gLawnApp->ReanimationGetID(aBlinkReanim);
    }
    aBodyReanim->ApplyLook(ReanimLook::Blink);
}

//0x464390
void Plant::EndBlink()
{
    if (mBlinkReanimID != ReanimationID::REANIMATIONID_NULL)
    {
        gLawnApp->RemoveReanimation(mBlinkReanimID);
        mBlinkReanimID = ReanimationID::REANIMATIONID_NULL;

        Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);
        if (aBodyReanim)
        {
            aBodyReanim->ApplyLook(ReanimLook::OpenEyes);
        }
    }
}

//0x464410
void Plant::UpdateBlink(std::int64_t ownerNowNs, std::int64_t animationNowNs, std::uint64_t deltaNs)
{
    if (mBlinkReanimID != ReanimationID::REANIMATIONID_NULL)
    {
        Reanimation* aBlinkReanim = gLawnApp->ReanimationTryToGet(mBlinkReanimID);

        if (aBlinkReanim == nullptr || aBlinkReanim->mLoopCount > 0)
        {
            EndBlink();
        }
    }

    if (mIsAsleep)
    {
        if (mNextBlinkTimeNs != 0)
            mNextBlinkTimeNs = ReanimClock::Add(mNextBlinkTimeNs, static_cast<long long>(deltaNs));
        return;
    }

    if (mNextBlinkTimeNs != 0 && ownerNowNs >= mNextBlinkTimeNs)
    {
        mNextBlinkTimeNs = 0;
        DoBlink(ownerNowNs, animationNowNs);
    }
}

void Plant::SyncDamageAppearance(bool emitDebris)
{
    auto* body = gLawnApp->ReanimationTryToGet(mBodyReanimID);
    if (!body || body->mReanimationType != GetPlantDefinition(mSeedType).mReanimationType)
        return;

    // These four single-axis definitions use rows 0, 1 and 2 in damage order.
    const bool severe = mPlantHealth < mPlantMaxHealth / 3;
    const bool damaged = mPlantHealth < mPlantMaxHealth * 2LL / 3;
    body->SelectVariant(severe ? 2u : damaged ? 1u : 0u);
    if (mSeedType == SEED_GARLIC && severe)
        body->ApplyLook(ReanimLook::ShortStem);
    else if (emitDebris && mBoard && (mSeedType == SEED_WALLNUT || mSeedType == SEED_TALLNUT))
    {
        const int x = static_cast<int>(mX + 40);
        const int y = static_cast<int>(mY + 10) - (mSeedType == SEED_TALLNUT ? 32 : 0);
        gLawnApp->AddTodParticle(x, y, DrawPlacement().Shifted(4), PARTICLE_WALLNUT_EAT_LARGE,
            static_cast<std::int64_t>(mBoard->mLevelTimeNs));
    }
}

//0x464480
void Plant::AnimateNuts(std::int64_t ownerNowNs)
{
    if (!IsInPlay() || gLawnApp->IsIZombieLevel())
        return;

    auto* body = gLawnApp->ReanimationTryToGet(mBodyReanimID);
    if (!body)
        return;

    if (mRecentlyEatenEndTimeNs > ownerNowNs)
        body->ApplyRate(0.1f);
    else if (body->mAnimRate < 1.0f && mOnBungeeState != PlantOnBungeeState::RISING_WITH_BUNGEE)
        body->ApplyRate(RandRangeFloat(10.0f, 15.0f));
}

//0x464820
void Plant::UpdateShooting(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, std::int64_t intervalStartNs)
{
    if (NotOnGround() || mShootingEndTimeNs == 0)
        return;

    // Use the owner's interval, never decrement a stored countdown. Keep an
    // expired deadline active until animation cleanup completes. Zero alone
    // is inactive; old invalid checkpoints are repaired in DevTools only.
    const auto beforeNs = intervalStartNs==INT64_MIN
        ? ownerNowNs-static_cast<std::int64_t>(Sexy::gUpdateIntervalNs) : intervalStartNs;
    const auto crossed = [&](std::int64_t remainingUnits) {
        const auto eventNs = mShootingEndTimeNs - remainingUnits * PlantLaunchClock::Tick;
        return beforeNs < eventNs && eventNs <= ownerNowNs;
    };

    if (mSeedType == SeedType::SEED_FUMESHROOM && crossed(15))
    {
        auto aPlacement = BoardDrawPlacement::LawnRow(mRow, BoardDrawPlacement::kRowEffect);
        AddAttachedParticle(ownerNowNs, (mX) + 85, (mY) + 31, aPlacement, ParticleEffect::PARTICLE_FUMECLOUD);
    }

    if (mSeedType == SeedType::SEED_GLOOMSHROOM)
    {
        for (const auto offset : {136, 108, 80, 52}) if (crossed(offset))
        {
            auto aPlacement = BoardDrawPlacement::LawnRow(mRow, BoardDrawPlacement::kRowEffect);
            AddAttachedParticle(ownerNowNs, (mX) + 40, (mY) + 40, aPlacement, ParticleEffect::PARTICLE_GLOOMCLOUD);
        }
        for (const auto offset : {126, 98, 70, 42}) if (crossed(offset))
        {
            Fire(ownerNowNs, visualNowNs, animationNowNs, nullptr, mRow, PlantWeapon::WEAPON_PRIMARY);
        }
    }
    else if (mSeedType == SeedType::SEED_GATLINGPEA)
    {
        for (const auto offset : {68, 51, 35, 18}) if (crossed(offset))
        {
            Fire(ownerNowNs, visualNowNs, animationNowNs, nullptr, mRow, PlantWeapon::WEAPON_PRIMARY);
        }
    }
    else if (mSeedType == SeedType::SEED_CATTAIL)
    {
        if (crossed(19))
        {
            Zombie* aZombie = FindTargetZombie(mRow, PlantWeapon::WEAPON_PRIMARY);
            if (aZombie)
            {
                Fire(ownerNowNs, visualNowNs, animationNowNs, aZombie, mRow, PlantWeapon::WEAPON_PRIMARY);
            }
        }
    }
    else if (crossed(1))
    {
        if (mSeedType == SeedType::SEED_THREEPEATER)
        {
            int rowAbove = mRow - 1;
            int rowBelow = mRow + 1;
            Reanimation* aHeadReanim2 = gLawnApp->ReanimationGet(HeadID(1));

            Reanimation* aHeadReanim3 = gLawnApp->ReanimationGet(HeadID(2));

            Reanimation* aHeadReanim1 = gLawnApp->ReanimationGet(HeadID(0));


            if (aHeadReanim1->mLoopType == ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD)
            {
                Fire(ownerNowNs, visualNowNs, animationNowNs, nullptr, rowBelow, PlantWeapon::WEAPON_PRIMARY);
            }
            if (aHeadReanim2->mLoopType == ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD)
            {
                Fire(ownerNowNs, visualNowNs, animationNowNs, nullptr, mRow, PlantWeapon::WEAPON_PRIMARY);
            }
            if (aHeadReanim3->mLoopType == ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD)
            {
                Fire(ownerNowNs, visualNowNs, animationNowNs, nullptr, rowAbove, PlantWeapon::WEAPON_PRIMARY);
            }
        }
        else if (mSeedType == SeedType::SEED_SPLITPEA)
        {
            Reanimation* aHeadBackReanim = gLawnApp->ReanimationTryToGet(HeadID(1));

            Reanimation* aHeadFrontReanim = gLawnApp->ReanimationTryToGet(HeadID(0));

            if (aHeadFrontReanim->mLoopType == ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD)
            {
                Fire(ownerNowNs, visualNowNs, animationNowNs, nullptr, mRow, PlantWeapon::WEAPON_PRIMARY);
            }
            if (aHeadBackReanim->mLoopType == ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD)
            {
                Fire(ownerNowNs, visualNowNs, animationNowNs, nullptr, mRow, PlantWeapon::WEAPON_SECONDARY);
            }
        }
        else if (mState == PlantState::STATE_CACTUS_LOW)
        {
            Fire(ownerNowNs, visualNowNs, animationNowNs, nullptr, mRow, PlantWeapon::WEAPON_SECONDARY);
        }
        else if (UsesLobbedAim(mSeedType))
        {
            PlantWeapon aPlantWeapon = PlantWeapon::WEAPON_PRIMARY;
            if (mState == PlantState::STATE_KERNELPULT_BUTTER)
            {
                Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);

                aBodyReanim->ApplyLook(ReanimLook::KernelReady);
                mState = PlantState::STATE_NOTREADY;
                aPlantWeapon = PlantWeapon::WEAPON_SECONDARY;
            }

            Zombie* aZombie = FindTargetZombie(mRow, aPlantWeapon);
            Fire(ownerNowNs, visualNowNs, animationNowNs, aZombie, mRow, aPlantWeapon);
        }
        else
        {
            Fire(ownerNowNs, visualNowNs, animationNowNs, nullptr, mRow, PlantWeapon::WEAPON_PRIMARY);
        }

        // A variable step can cross both the shot threshold and expiry. Keep
        // processing zero below; returning here would leave the held attack
        // animation/cob state permanently unprocessed on the next call's guard.
    }

    if (ownerNowNs < mShootingEndTimeNs)
        return;

    Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);

    Reanimation* aHeadReanim = gLawnApp->ReanimationTryToGet(HeadID(0));

    if (mSeedType == SeedType::SEED_THREEPEATER)
    {
        Reanimation* aHeadReanim2 = gLawnApp->ReanimationGet(HeadID(1));

        Reanimation* aHeadReanim3 = gLawnApp->ReanimationGet(HeadID(2));


        if (aHeadReanim2->mLoopCount > 0)
        {
            if (aHeadReanim->mLoopType == ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD)
            {
                aHeadReanim->StartBlend(200ms);
                aHeadReanim->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
                aHeadReanim->SetFramesForLayer(ReanimActions::ThreePeater::anim_head_idle1);
                aHeadReanim->ApplyRate(aBodyReanim->mAnimRate);
                aHeadReanim->SynchronizePhase(*aBodyReanim);
            }

            aHeadReanim2->StartBlend(200ms);
            aHeadReanim2->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
            aHeadReanim2->SetFramesForLayer(ReanimActions::ThreePeater::anim_head_idle2);
            aHeadReanim2->ApplyRate(aBodyReanim->mAnimRate);
            aHeadReanim2->SynchronizePhase(*aBodyReanim);

            if (aHeadReanim3->mLoopType == ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD)
            {
                aHeadReanim3->StartBlend(200ms);
                aHeadReanim3->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
                aHeadReanim3->SetFramesForLayer(ReanimActions::ThreePeater::anim_head_idle3);
                aHeadReanim3->ApplyRate(aBodyReanim->mAnimRate);
                aHeadReanim3->SynchronizePhase(*aBodyReanim);
            }

            mShootingEndTimeNs = 0;
            return;
        }
    }
    else if (mSeedType == SeedType::SEED_SPLITPEA)
    {
        Reanimation* aHeadReanim2 = gLawnApp->ReanimationGet(HeadID(1));


        if (aHeadReanim->mLoopCount > 0)
        {
            aHeadReanim->StartBlend(200ms);
            aHeadReanim->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
            aHeadReanim->SetFramesForLayer(ReanimActions::Plant::anim_head_idle(aHeadReanim->mReanimationType));
            aHeadReanim->ApplyRate(aBodyReanim->mAnimRate);
            aHeadReanim->SynchronizePhase(*aBodyReanim);
        }

        if (aHeadReanim2->mLoopCount > 0)
        {
            aHeadReanim2->StartBlend(200ms);
            aHeadReanim2->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
            aHeadReanim2->SetFramesForLayer(ReanimActions::SplitPea::anim_splitpea_idle);
            aHeadReanim2->ApplyRate(aBodyReanim->mAnimRate);
            aHeadReanim2->SynchronizePhase(*aBodyReanim);
        }

        if (aHeadReanim->mLoopType != ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD &&
            aHeadReanim2->mLoopType != ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD)
            mShootingEndTimeNs = 0;
        return;
    }
    else if (mState == PlantState::STATE_CACTUS_HIGH)
    {
        if (aBodyReanim->mLoopCount > 0)
        {
            PlayBodyReanim(ownerNowNs, ReanimActions::Cactus::anim_idlehigh, ReanimLoopType::REANIM_LOOP, 200ms, 0.0f);

            aBodyReanim->ApplyRate(aBodyReanim->Definition()->mFPS);
            if (gLawnApp->IsIZombieLevel())
            {
                aBodyReanim->ApplyRate(0.0f);
            }

            mShootingEndTimeNs = 0;
            return;
        }
    }
    else if (aHeadReanim)
    {
        if (aHeadReanim->mLoopCount > 0)
        {
            aHeadReanim->StartBlend(200ms);
            aHeadReanim->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
            aHeadReanim->SetFramesForLayer(ReanimActions::Plant::anim_head_idle(aHeadReanim->mReanimationType));
            aHeadReanim->ApplyRate(aBodyReanim->mAnimRate);
            aHeadReanim->SynchronizePhase(*aBodyReanim);
            mShootingEndTimeNs = 0;
            return;
        }
    }
    else if (mSeedType == SeedType::SEED_COBCANNON)
    {
        if (aBodyReanim->mLoopCount > 0)
        {
            mState = PlantState::STATE_COBCANNON_ARMING;
            mStateCountdown.Arm(ownerNowNs, 3000);
            PlayBodyReanim(ownerNowNs, ReanimActions::CobCannon::anim_unarmed_idle, ReanimLoopType::REANIM_LOOP, 200ms, aBodyReanim->Definition()->mFPS);
            mShootingEndTimeNs = 0;
            return;
        }
    }
    else if (aBodyReanim && aBodyReanim->mLoopCount > 0)
    {
        PlayIdleAnim(ownerNowNs, aBodyReanim->Definition()->mFPS);
        mShootingEndTimeNs = 0;
        return;
    }

    // Still waiting: retain the expired deadline without extending it.
}

//0x464DB0
void Plant::Animate(std::int64_t ownerNowNs, std::int64_t animationNowNs, std::uint64_t deltaNs)
{
    if ((mSeedType == SeedType::SEED_CHERRYBOMB || mSeedType == SeedType::SEED_JALAPENO) && gLawnApp->mGameMode != GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
    {
        mShakeOffsetX = RandRangeFloat(-1.0f, 1.0f);
        mShakeOffsetY = RandRangeFloat(-1.0f, 1.0f);
    }


    if (mSquished)
    {
        if (mNextBlinkTimeNs != 0)
            mNextBlinkTimeNs = ReanimClock::Add(mNextBlinkTimeNs, static_cast<long long>(deltaNs));
        return;
    }

    if (mSeedType == SeedType::SEED_WALLNUT || mSeedType == SeedType::SEED_TALLNUT)
    {
        AnimateNuts(ownerNowNs);
    }

    UpdateBlink(ownerNowNs, animationNowNs, deltaNs);

}

//0x464EF0
float PlantFlowerPotHeightOffset(SeedType theSeedType, float theFlowerPotScale)
{
    // 盆栽高度/缩放修正：按 SeedType 槽位直查（行序 = 枚举序 0..52），零分支。
    static constexpr struct { float mHeightAdjust; float mScaleFix; } kFlowerPotAdjust[] = {
        { 0, -8 },   // SEED_PEASHOOTER
        { 0, -8 },   // SEED_SUNFLOWER
        { 0, 0 },    // SEED_CHERRYBOMB
        { 0, 0 },    // SEED_WALLNUT
        { 0, -4 },   // SEED_POTATOMINE
        { 0, -8 },   // SEED_SNOWPEA
        { -5, 0 },   // SEED_CHOMPER
        { 0, -8 },   // SEED_REPEATER
        { 0, -4 },   // SEED_PUFFSHROOM
        { 0, -4 },   // SEED_SUNSHROOM
        { 0, 0 },    // SEED_FUMESHROOM
        { 0, 0 },    // SEED_GRAVEBUSTER
        { 0, -8 },   // SEED_HYPNOSHROOM
        { 5, -8 },   // SEED_SCAREDYSHROOM
        { 0, 0 },    // SEED_ICESHROOM
        { 0, 0 },    // SEED_DOOMSHROOM
        { 0, -16 },  // SEED_LILYPAD
        { 0, 0 },    // SEED_SQUASH
        { 0, -8 },   // SEED_THREEPEATER
        { 0, -8 },   // SEED_TANGLEKELP
        { 0, 0 },    // SEED_JALAPENO
        { 0, -8 },   // SEED_SPIKEWEED
        { 0, 0 },    // SEED_TORCHWOOD
        { 0, 0 },    // SEED_TALLNUT
        { 0, -4 },   // SEED_SEASHROOM
        { -5, 0 },   // SEED_PLANTERN
        { 0, 0 },    // SEED_CACTUS
        { 0, -8 },   // SEED_BLOVER
        { 0, 0 },    // SEED_SPLITPEA
        { 0, 0 },    // SEED_STARFRUIT
        { 0, 0 },    // SEED_PUMPKINSHELL
        { 0, -8 },   // SEED_MAGNETSHROOM
        { 0, -8 },   // SEED_CABBAGEPULT
        { 0, 0 },    // SEED_FLOWERPOT
        { 0, 0 },    // SEED_KERNELPULT
        { 0, -20 },  // SEED_INSTANT_COFFEE
        { 0, 0 },    // SEED_GARLIC
        { 0, 0 },    // SEED_UMBRELLA
        { 0, -8 },   // SEED_MARIGOLD
        { 0, -8 },   // SEED_MELONPULT
        { 0, 0 },    // SEED_GATLINGPEA
        { 0, 0 },    // SEED_TWINSUNFLOWER
        { 0, 0 },    // SEED_GLOOMSHROOM
        { 0, 0 },    // SEED_CATTAIL
        { 0, 0 },    // SEED_WINTERMELON
        { 0, 0 },    // SEED_GOLD_MAGNET
        { 0, 0 },    // SEED_SPIKEROCK
        { 0, 0 },    // SEED_COBCANNON
        { 0, 0 },    // SEED_IMITATER
        { 0, 0 },    // SEED_EXPLODE_O_NUT
        { 0, 0 },    // SEED_GIANT_WALLNUT
        { 0, 0 },    // SEED_SPROUT
        { 0, -8 },   // SEED_LEFTPEATER
    };
    static_assert(sizeof(kFlowerPotAdjust) / sizeof(kFlowerPotAdjust[0]) == (int)SeedType::NUM_SEED_TYPES,
        "槽位数须与 SeedType 枚举同步");
    float aHeightAdjust = 0.0f;
    float aScaleOffsetFix = 0.0f;
    if ((unsigned)theSeedType < sizeof(kFlowerPotAdjust) / sizeof(kFlowerPotAdjust[0]))
    {
        aHeightAdjust = kFlowerPotAdjust[theSeedType].mHeightAdjust;
        aScaleOffsetFix = kFlowerPotAdjust[theSeedType].mScaleFix;
    }

    float aHeightOffset = -5.0f * theFlowerPotScale + aHeightAdjust;
    return aHeightOffset + (theFlowerPotScale * aScaleOffsetFix - aScaleOffsetFix);
}

//0x465040
// GOTY @Patoke: 0x468A90
float PlantDrawHeightOffset(std::int64_t ownerNowNs, Board* theBoard, Plant* thePlant, SeedType theSeedType, int theCol, int theRow)
{
    float aHeightOffset = 0.0f;

    bool doFloating = false;
    if (Plant::IsFlying(theSeedType))
    {
        doFloating = false;
    }
    else if (theBoard == nullptr)
    {
        if (Plant::IsAquatic(theSeedType))
        {
            doFloating = true;
        }
    }
    else if (theBoard->IsPoolSquare(theCol, theRow))
    {
        doFloating = true;
    }
    else if (thePlant != nullptr &&
             theBoard->mBackground == BackgroundType::BACKGROUND_ZOMBIQUARIUM &&
             theCol < 5)
    {
        doFloating = true;
    }

    if (doFloating)
    {
		const std::uint64_t aTimeNs = ownerNowNs;
		constexpr std::uint64_t FLOATING_PLANT_PERIOD_NS = 2'000'000'000;
        float aPos = theRow * PI + theCol * 0.25f * PI;
		float aTime = static_cast<float>(double(aTimeNs % FLOATING_PLANT_PERIOD_NS) /
			FLOATING_PLANT_PERIOD_NS) * 2.0f * PI;
        float aFloatingHeight = sin(aPos + aTime) * 2.0f;
        aHeightOffset += aFloatingHeight;
    }

    if (theBoard && (thePlant == nullptr || !thePlant->mSquished))
    {
        Plant* aPot = theBoard->GetFlowerPotAt(theCol, theRow);
        if (aPot && !aPot->mSquished && theSeedType != SeedType::SEED_FLOWERPOT)
        {
            aHeightOffset += PlantFlowerPotHeightOffset(theSeedType, 1.0f);
        }
    }

    // B 形态 -> 常量表 kPlantHeightOffsets（原 10 支常量链合并；行序 =
    // SeedType 枚举序 0..52，0 = 无调整）。CACTUS 原早退 = 不调整（表后
    // 仅剩 return，等价）；SPIKEWEED/SPIKEROCK 嵌套地形双支特例表外。
    // 原链另有一支被注释的 IsFlying -= 30（历史遗留，随链退役）。
    static constexpr float kPlantHeightOffsets[] = {
        0,     // 0 SEED_PEASHOOTER
        0,     // 1 SEED_SUNFLOWER
        0,     // 2 SEED_CHERRYBOMB
        0,     // 3 SEED_WALLNUT
        0,     // 4 SEED_POTATOMINE
        0,     // 5 SEED_SNOWPEA
        0,     // 6 SEED_CHOMPER
        0,     // 7 SEED_REPEATER
        5,     // 8 SEED_PUFFSHROOM
        0,     // 9 SEED_SUNSHROOM
        0,     // 10 SEED_FUMESHROOM
        -40,   // 11 SEED_GRAVEBUSTER
        0,     // 12 SEED_HYPNOSHROOM
        -14,   // 13 SEED_SCAREDYSHROOM
        0,     // 14 SEED_ICESHROOM
        0,     // 15 SEED_DOOMSHROOM
        25,    // 16 SEED_LILYPAD
        0,     // 17 SEED_SQUASH
        0,     // 18 SEED_THREEPEATER
        24,    // 19 SEED_TANGLEKELP
        0,     // 20 SEED_JALAPENO
        0,     // 21 SEED_SPIKEWEED（特例表外，槽位不可达）
        0,     // 22 SEED_TORCHWOOD
        0,     // 23 SEED_TALLNUT
        28,    // 24 SEED_SEASHROOM
        0,     // 25 SEED_PLANTERN
        0,     // 26 SEED_CACTUS（原早退 = 不调整）
        0,     // 27 SEED_BLOVER
        0,     // 28 SEED_SPLITPEA
        10,    // 29 SEED_STARFRUIT
        15,    // 30 SEED_PUMPKINSHELL
        0,     // 31 SEED_MAGNETSHROOM
        0,     // 32 SEED_CABBAGEPULT
        26,    // 33 SEED_FLOWERPOT
        0,     // 34 SEED_KERNELPULT
        -20,   // 35 SEED_INSTANT_COFFEE
        0,     // 36 SEED_GARLIC
        0,     // 37 SEED_UMBRELLA
        0,     // 38 SEED_MARIGOLD
        0,     // 39 SEED_MELONPULT
        0,     // 40 SEED_GATLINGPEA
        0,     // 41 SEED_TWINSUNFLOWER
        0,     // 42 SEED_GLOOMSHROOM
        0,     // 43 SEED_CATTAIL
        0,     // 44 SEED_WINTERMELON
        0,     // 45 SEED_GOLD_MAGNET
        0,     // 46 SEED_SPIKEROCK（特例表外，槽位不可达）
        0,     // 47 SEED_COBCANNON
        0,     // 48 SEED_IMITATER
        0,     // 49 SEED_EXPLODE_O_NUT
        0,     // 50 SEED_GIANT_WALLNUT
        0,     // 51 SEED_SPROUT
        0,     // 52 SEED_LEFTPEATER
    };
    static_assert(sizeof(kPlantHeightOffsets) / sizeof(kPlantHeightOffsets[0]) == (int)SeedType::NUM_SEED_TYPES,
        "kPlantHeightOffsets 槽位须与 SeedType 枚举同步");

    if (theSeedType == SeedType::SEED_SPIKEWEED || theSeedType == SeedType::SEED_SPIKEROCK)
    {
        int aBottomRow = 4;
        if (theBoard && theBoard->StageHas6Rows())
        {
            aBottomRow = 5;
        }

        if (theSeedType == SeedType::SEED_SPIKEROCK)
        {
            aHeightOffset += 6.0f;
        }

        if (theBoard && theBoard->GetFlowerPotAt(theCol, theRow) && gLawnApp->mGameMode != GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
        {
            aHeightOffset += 5.0f;
        }
        else if (theBoard && theBoard->StageHasRoof())
        {
            aHeightOffset += 15.0f;
        }
        else if (theBoard && theBoard->IsPoolSquare(theCol, theRow))
        {
            aHeightOffset += 0.0f;
        }
        else if (theRow == aBottomRow)
        {
            aHeightOffset += 12.0f;
        }
        else
        {
            aHeightOffset += 15.0f;
        }
    }
    else if ((unsigned)theSeedType < sizeof(kPlantHeightOffsets) / sizeof(kPlantHeightOffsets[0]))
    {
        aHeightOffset += kPlantHeightOffsets[(int)theSeedType];
    }

    return aHeightOffset;
}

//0x465380
void Plant::GetPeaHeadOffset(std::int64_t ownerNowNs, int& theOffsetX, int& theOffsetY)
{
    Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);


    int aTrackIndex = 0;
    if (aBodyReanim->TrackExists(ReanimTrackId::anim_stem))
    {
        aTrackIndex = aBodyReanim->FindTrackIndex(ReanimTrackId::anim_stem);
    }
    else if(aBodyReanim->TrackExists(ReanimTrackId::anim_idle))
    {
        aTrackIndex = aBodyReanim->FindTrackIndex(ReanimTrackId::anim_idle);
    }

    ReanimatorTransform aTransform;
    aBodyReanim->GetCurrentTransform(aTrackIndex, &aTransform);
    theOffsetX = aTransform.mTransX;
    theOffsetY = aTransform.mTransY;
}

//0x465460
// GOTY @Patoke: 0x468EB0
// The gameplay enum selects an authored atlas sprite; rectangles and scales come
// from Magnet.atlas.dsl. The old Image* table/if-chain measurements do not measure
// this atlas path, so this change makes no CPU timing claim.
std::uint8_t Plant::MagnetItemMask() const
{
    static_assert(MAX_MAGNET_ITEMS <= 8);
    std::uint8_t aItems = 0;
    const auto items = MagnetItems();
    for (std::size_t i = 0; i < items.size(); ++i)
        if (items[i].mItemType != MAGNET_ITEM_NONE)
            aItems |= static_cast<std::uint8_t>(1u << i);
    return aItems;
}

void Plant::DrawMagnetItems(std::int64_t ownerNowNs, Graphics* g)
{
    DrawMagnetItems(ownerNowNs, g, MagnetItemMask());
}

void Plant::DrawMagnetItems(std::int64_t ownerNowNs, Graphics* g, std::uint8_t theItems)
{
    if (!theItems) return;
    const auto items = MagnetItems();
    const TextureSource aTexture{MagnetAtlas::Texture, 0};
    const auto ageNs = ownerNowNs - mMagnet.startTimeNs;
    const float sizeFactor = MagnetMotion::SizeAt(ageNs);
    if (sizeFactor <= 0.0f) return;
    float aOffsetX = 0.0f;
    float aOffsetY = PlantDrawHeightOffset(ownerNowNs, mBoard, this, mSeedType, mPlantCol, mRow);

    for (; theItems; theItems &= static_cast<std::uint8_t>(theItems - 1))
    {
        const auto& aMagnetItem = items[std::countr_zero(theItems)];
        const int aType = static_cast<int>(aMagnetItem.mItemType);
        TOD_ASSERT(aType > 0 && aType < static_cast<int>(std::size(kMagnetSprites)));
        const auto aSprite = static_cast<unsigned>(kMagnetSprites[aType]);
        const TextureRegion& aSrcRect = MagnetAtlas::Images[aSprite];
        const auto& canvas = MagnetAtlas::Canvases[aSprite];
        const auto& crop = MagnetAtlas::Crops[aSprite];
        const float baseScale = MagnetAtlas::Scales[aSprite];
        const float aScale = baseScale * sizeFactor;
        // Preserve the original sprite center while its geometry shrinks.
        const float drawX = aMagnetItem.mPosX - mX + aOffsetX +
            crop.mX * aScale + canvas.mWidth * baseScale * (1.0f - sizeFactor) * 0.5f;
        const float drawY = aMagnetItem.mPosY - mY + aOffsetY +
            crop.mY * aScale + canvas.mHeight * baseScale * (1.0f - sizeFactor) * 0.5f;
        if (aScale == 1.0f)
            DrawAtlasImage(g, aTexture, aSrcRect, drawX, drawY);
        else
            DrawAtlasImageScaled(g, aTexture, aSrcRect, drawX, drawY, aScale, aScale);
    }
}

//0x465680
void Plant::DrawShadow(std::int64_t ownerNowNs, Sexy::Graphics* g, float theOffsetX, float theOffsetY)
{
    if (mSeedType == SeedType::SEED_LILYPAD || mSeedType == SeedType::SEED_STARFRUIT || mSeedType == SeedType::SEED_TANGLEKELP ||
        mSeedType == SeedType::SEED_SEASHROOM || mSeedType == SeedType::SEED_COBCANNON || mSeedType == SeedType::SEED_SPIKEWEED ||
        mSeedType == SeedType::SEED_SPIKEROCK || mSeedType == SeedType::SEED_GRAVEBUSTER || mSeedType == SeedType::SEED_CATTAIL ||
        mOnBungeeState == PlantOnBungeeState::RISING_WITH_BUNGEE)
        return;

    if (mIsOnBoard && gLawnApp->mGameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN && gLawnApp->mZenGarden->mGardenType == GardenType::GARDEN_MAIN)
        return;

    int aShadowType = 0;
    float aShadowOffsetX = -3.0f;
    float aShadowOffsetY = 51.0f;
    float aScale = 1.0f;
    if (mBoard && mBoard->StageIsNight())
    {
        aShadowType = 1;
    }

    // B 形态 -> 常量表 kPlantShadow（原 14 支常量链合并；行序 = SeedType
    // 枚举序 0..52，{1,-3,51} = 原 default 初值即无行；SQUASH/SUNSHROOM
    // 动态缩放两支特例表外保留，其槽位不可达）。
    static constexpr struct { float mScale; float mOffX; float mOffY; } kPlantShadow[] = {
        { 1.0f,  -3.0f, 51.0f },  // 0 SEED_PEASHOOTER（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 1 SEED_SUNFLOWER（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 2 SEED_CHERRYBOMB（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 3 SEED_WALLNUT（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 4 SEED_POTATOMINE（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 5 SEED_SNOWPEA（原 default）
        { 1.0f, -21.0f, 57.0f },  // 6 SEED_CHOMPER
        { 1.0f,  -3.0f, 51.0f },  // 7 SEED_REPEATER（原 default）
        { 0.5f,  -3.0f, 42.0f },  // 8 SEED_PUFFSHROOM
        { 1.0f,  -3.0f, 51.0f },  // 9 SEED_SUNSHROOM（特例表外，槽位不可达）
        { 1.3f,  -3.0f, 47.0f },  // 10 SEED_FUMESHROOM
        { 1.0f,  -3.0f, 51.0f },  // 11 SEED_GRAVEBUSTER（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 12 SEED_HYPNOSHROOM（原 default）
        { 1.0f,  -9.0f, 55.0f },  // 13 SEED_SCAREDYSHROOM
        { 1.0f,  -3.0f, 51.0f },  // 14 SEED_ICESHROOM（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 15 SEED_DOOMSHROOM（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 16 SEED_LILYPAD（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 17 SEED_SQUASH（特例表外，槽位不可达）
        { 1.0f,  -3.0f, 51.0f },  // 18 SEED_THREEPEATER（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 19 SEED_TANGLEKELP（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 20 SEED_JALAPENO（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 21 SEED_SPIKEWEED（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 22 SEED_TORCHWOOD（原 default）
        { 1.3f,  -3.0f, 54.0f },  // 23 SEED_TALLNUT
        { 1.0f,  -3.0f, 51.0f },  // 24 SEED_SEASHROOM（原 default）
        { 1.0f,  -3.0f, 57.0f },  // 25 SEED_PLANTERN
        { 1.0f,  -8.0f, 50.0f },  // 26 SEED_CACTUS
        { 1.0f,  -3.0f, 51.0f },  // 27 SEED_BLOVER（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 28 SEED_SPLITPEA（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 29 SEED_STARFRUIT（原 default）
        { 1.4f,  -3.0f, 46.0f },  // 30 SEED_PUMPKINSHELL
        { 1.0f,  -3.0f, 51.0f },  // 31 SEED_MAGNETSHROOM（原 default）
        { 1.0f,  -3.0f, 47.0f },  // 32 SEED_CABBAGEPULT
        { 1.0f,  -4.0f, 46.0f },  // 33 SEED_FLOWERPOT
        { 1.0f,   0.0f, 47.0f },  // 34 SEED_KERNELPULT
        { 1.0f,  -3.0f, 71.0f },  // 35 SEED_INSTANT_COFFEE
        { 1.0f,  -3.0f, 51.0f },  // 36 SEED_GARLIC（原 default）
        { 0.5f,  -7.0f, 52.0f },  // 37 SEED_UMBRELLA
        { 1.0f,  -3.0f, 51.0f },  // 38 SEED_MARIGOLD（原 default）
        { 1.0f,  -3.0f, 47.0f },  // 39 SEED_MELONPULT（共体）
        { 1.0f,  -3.0f, 51.0f },  // 40 SEED_GATLINGPEA（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 41 SEED_TWINSUNFLOWER（原 default）
        { 1.3f,  -3.0f, 47.0f },  // 42 SEED_GLOOMSHROOM（共体）
        { 1.0f,  -3.0f, 51.0f },  // 43 SEED_CATTAIL（原 default）
        { 1.0f,  -3.0f, 47.0f },  // 44 SEED_WINTERMELON（共体）
        { 1.0f,  -3.0f, 51.0f },  // 45 SEED_GOLD_MAGNET（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 46 SEED_SPIKEROCK（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 47 SEED_COBCANNON（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 48 SEED_IMITATER（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 49 SEED_EXPLODE_O_NUT（原 default）
        { 1.7f, -33.0f, 56.0f },  // 50 SEED_GIANT_WALLNUT
        { 1.0f,  -3.0f, 51.0f },  // 51 SEED_SPROUT（原 default）
        { 1.0f,  -3.0f, 51.0f },  // 52 SEED_LEFTPEATER（原 default）
    };
    static_assert(sizeof(kPlantShadow) / sizeof(kPlantShadow[0]) == (int)SeedType::NUM_SEED_TYPES,
        "kPlantShadow 槽位须与 SeedType 枚举同步");

    if (mSeedType == SeedType::SEED_SQUASH)
    {
        if (mBoard)
        {
            aShadowOffsetY += mBoard->GridToPixelY(mPlantCol, mRow) - (mY);
        }
        aShadowOffsetY += 5.0f;
    }
    else if (mSeedType == SeedType::SEED_SUNSHROOM)
    {
        aShadowOffsetY = 42.0f;
        if (mState == PlantState::STATE_SUNSHROOM_SMALL)
        {
            aScale = 0.5f;
        }
        else if (mState == PlantState::STATE_SUNSHROOM_GROWING)
        {
            Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);

            aScale = 0.5f + 0.5f * (static_cast<double>(aBodyReanim->SamplePlayback().phaseNs) / aBodyReanim->mPeriodNs);
        }
    }
    else if ((unsigned)mSeedType < sizeof(kPlantShadow) / sizeof(kPlantShadow[0]))
    {
        const auto& aRow = kPlantShadow[(int)mSeedType];
        aScale = aRow.mScale;
        aShadowOffsetX = aRow.mOffX;
        aShadowOffsetY = aRow.mOffY;
    }

    if (Plant::IsFlying(mSeedType))
    {
        aShadowOffsetY += 10.0f;
        if (mBoard && (mBoard->GetTopPlantAt(mPlantCol, mRow, TOPPLANT_ONLY_NORMAL_POSITION) || mBoard->GetTopPlantAt(mPlantCol, mRow, TOPPLANT_ONLY_PUMPKIN)))
            return;
    }

    if (aShadowType == 0)
    {
        ReanimSprites::PlantShadow.DrawCenterScaled(g, theOffsetX + aShadowOffsetX, theOffsetY + aShadowOffsetY, aScale, aScale);
    }
    else
    {
        ReanimSprites::PlantShadow2.DrawCenterScaled(g, theOffsetX + aShadowOffsetX, theOffsetY + aShadowOffsetY, aScale, aScale);
    }
}

//0x465A90
// GOTY @Patoke: 0x469500
// Standalone draws (garden, deferred plants and previews) have no cell traversal.
Plant* Plant::BackShellForDraw()
{
    if (mSquished)
        return nullptr;
    if (!mIsOnBoard)
        return mSeedType == SEED_PUMPKINSHELL ? this : nullptr;
    auto* shell = mBoard->GetPumpkinAt(mPlantCol, mRow);
    if (!shell)
        return mSeedType == SEED_PUMPKINSHELL ? this : nullptr;
    auto* inner = shell->PumpkinContents();
    return (inner ? inner == this : mSeedType == SEED_PUMPKINSHELL) ? shell : nullptr;
}

Plant* Plant::PumpkinContents()
{
    auto* inner = mBoard->GetTopPlantAt(mPlantCol, mRow, TOPPLANT_ONLY_NORMAL_POSITION);
    if (inner && (inner->DrawsAfter(*this) || inner->mOnBungeeState == GETTING_GRABBED_BY_BUNGEE))
        return nullptr;
    return inner;
}

// IZ repeats the paper outline with different colors. Only the front shell
// participates in those draws, just as in the ordinary plant body pass.
void Plant::DrawBody(Graphics* g, Reanimation& body)
{
    if (body.mReanimationType == REANIM_PUMPKIN)
        body.DrawRanges(g, ReanimRanges::Pumpkin::Front);
    else
        body.Draw(g);
}

void Plant::Draw(std::int64_t ownerNowNs, Graphics* g)
{
    DrawInCell(ownerNowNs, g, BackShellForDraw());
}

void Plant::DrawInCell(std::int64_t ownerNowNs, Graphics* g, Plant* backShell)
{
    float aOffsetX = 0.0f;
    float aOffsetY = PlantDrawHeightOffset(ownerNowNs, mBoard, this, mSeedType, mPlantCol, mRow);
    if (Plant::IsFlying(mSeedType) && mSquished)
    {
        aOffsetY += 30.0f;
    }


    if (mSquished)
    {
        if (mSeedType == SeedType::SEED_FLOWERPOT)
        {
            aOffsetY -= 15.0f;
        }
        if (mSeedType == SeedType::SEED_INSTANT_COFFEE)
        {
            aOffsetY -= 20.0f;
        }

        g->SetScale(1.0f, 0.25f, 0.0f, 0.0f);
        DrawSeedType(g, mSeedType, mImitaterType, DrawVariation::VARIATION_NORMAL, aOffsetX, 60.0f + aOffsetY);
        g->SetScale(1.0f, 1.0f, 0.0f, 0.0f);
    }
    else
    {
        DrawShadow(ownerNowNs, g, aOffsetX, aOffsetY);

        if (Plant::IsFlying(mSeedType))
        {
			const std::uint64_t aTimeNs = ownerNowNs;
            // Reduce in double before converting the bounded drawing phase to float.
            const double aPhase = fmod(
                (mRow * 97.0 + mPlantCol * 61.0) * 0.03 +
				static_cast<double>(aTimeNs) * 3e-9, 2.0 * PI);
            float aWave = sin(static_cast<float>(aPhase)) * 2.0f;
            aOffsetY += aWave;
        }

        if (backShell)
        {
            Graphics back(*g);
            back.mTransX += backShell->mX - mX;
            back.mTransY += backShell->mY - mY;
            auto* body = gLawnApp->ReanimationGet(backShell->mBodyReanimID);
            body->DrawRanges(&back, ReanimRanges::Pumpkin::Back);
        }

        aOffsetX += mShakeOffsetX;
        aOffsetY += mShakeOffsetY;
        if (IsInPlay() && gLawnApp->IsIZombieLevel())
        {
            mBoard->mChallenge->IZombieDrawPlant(g, this);
        }
        else if (mBodyReanimID != ReanimationID::REANIMATIONID_NULL)
        {
            Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);

            if (aBodyReanim)
                DrawBody(g, *aBodyReanim);
        }

        if (mSeedType == SeedType::SEED_MAGNETSHROOM && !DrawMagnetItemsOnTop())
        {
            DrawMagnetItems(ownerNowNs, g);
        }
    }
}

//0x4660B0
// GOTY @Patoke: 0x469AF0
void Plant::DrawSeedType(Graphics* g, SeedType theSeedType, SeedType theImitaterType, DrawVariation theDrawVariation, float thePosX, float thePosY)
{
    Graphics aSeedG(*g);
    int aCelRow = 0;
    int aCelCol = 2;
    float aOffsetX = 0.0f;
    float aOffsetY = 0.0f;
    SeedType aSeedType = theSeedType;
    DrawVariation aDrawVariation = theDrawVariation;

    if (theSeedType == SeedType::SEED_IMITATER && theImitaterType != SeedType::SEED_NONE)
    {
        aSeedType = theImitaterType;
        aDrawVariation = DrawVariation::VARIATION_IMITATER;
        if (theImitaterType == SeedType::SEED_HYPNOSHROOM || theImitaterType == SeedType::SEED_SQUASH || theImitaterType == SeedType::SEED_POTATOMINE ||
            theImitaterType == SeedType::SEED_GARLIC || theImitaterType == SeedType::SEED_LILYPAD)
            aDrawVariation = DrawVariation::VARIATION_IMITATER_LESS;
    }
    else if (theDrawVariation == DrawVariation::VARIATION_NORMAL && theSeedType == SeedType::SEED_TANGLEKELP)
    {
        aDrawVariation = DrawVariation::VARIATION_AQUARIUM;
    }

    if (((LawnApp*)gSexyAppBase)->mGameMode == GameMode::GAMEMODE_LIMBO_BIG_TIME &&
        (aSeedType == SeedType::SEED_WALLNUT || aSeedType == SeedType::SEED_SUNFLOWER || aSeedType == SeedType::SEED_MARIGOLD))
    {
        aSeedG.mScaleX *= 1.5f;
        aSeedG.mScaleY *= 1.5f;
        aOffsetX = -20.0f;
        aOffsetY = -40.0f;
    }
    if (aSeedType == SeedType::SEED_LEFTPEATER)
    {
        aOffsetX += aSeedG.mScaleX * 80.0f;
        aSeedG.mScaleX *= -1.0f;
    }

    if (Challenge::IsZombieSeedType(aSeedType))
    {
        ZombieType aZombieType = Challenge::IZombieSeedTypeToZombieType(aSeedType);
        if (aZombieType == ZombieType::ZOMBIE_DANCER)
        {
            aSeedG.mScaleX *= 0.8f;
            aSeedG.mScaleY *= 0.8f;
            aOffsetX = 20.0f;
            aOffsetY = 40.0f;
        }
        gLawnApp->mReanimatorCache->DrawCachedZombie(&aSeedG, thePosX + aOffsetX, thePosY + aOffsetY, aZombieType);
    }
    else
    {
        const PlantDefinition& aPlantDef = GetPlantDefinition(aSeedType);

        if (aSeedType == SeedType::SEED_GIANT_WALLNUT)
        {
            aSeedG.mScaleX *= 1.4f;
            aSeedG.mScaleY *= 1.4f;
            ReanimSprites::Wallnut.DrawScaled(&aSeedG, thePosX - 53.0f, thePosY - 56.0f, aSeedG.mScaleX, aSeedG.mScaleY);
        }
        else if (aPlantDef.mReanimationType != ReanimationType::REANIM_NONE)
        {
            gLawnApp->mReanimatorCache->DrawCachedPlant(&aSeedG, thePosX + aOffsetX, thePosY + aOffsetY, aSeedType, aDrawVariation);
        }
    }
}

//0x466390
void Plant::MouseDown(int x, int y, int theClickCount)
{
    if (theClickCount < 0)
        return;

    if (mState == PlantState::STATE_COBCANNON_READY)
    {
        mBoard->ClearCursor();
        mBoard->mCursorObject->mType = SeedType::SEED_NONE;
        mBoard->mCursorObject->mCursorType = CursorType::CURSOR_TYPE_COBCANNON_TARGET;
        mBoard->mCursorObject->mSeedBankIndex = -1;
        mBoard->mCursorObject->mPickupID = PickupID::PICKUPID_NULL;
        mBoard->mCursorObject->mCobCannonPlantID = (PlantID)BoardState::plants.DataArrayGetID(this);
        mBoard->mCobCannonCursorEndTimeNs = static_cast<long long>(mBoard->mLevelTimeNs) + 300'000'000LL;
        mBoard->mCobCannonMouseX = x;
        mBoard->mCobCannonMouseY = y;
    }
}

//0x466420
void Plant::IceZombies(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
	Zombie* aZombie = nullptr;
    for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::zombies.IsAllocated(poolSlot))
            continue;
        aZombie = &BoardState::zombies[poolSlot];
        if (mBoard->IsZombieDeadAt(poolSlot)) continue;
        if (!aZombie->mMindControlled)
            aZombie->HitIceTrap(ownerNowNs, visualNowNs, animationNowNs);
    }

    mBoard->mIceTrapCounter.Arm(mBoard->mFieldTimeNs, 300);
    TodParticleCluster* aPoolSparklyParticle = gLawnApp->ParticleTryToGet(mBoard->mPoolSparklyParticleID);
    if (aPoolSparklyParticle)
    {
        // GOTY 1073 0x469EFF: freeze pool sparkles while the ice timer runs.
        aPoolSparklyParticle->mDontUpdate = true;
    }

    Zombie* aBossZombie = mBoard->GetBossZombie();
    if (aBossZombie)
    {
        aBossZombie->BossDestroyFireball(ownerNowNs, visualNowNs, animationNowNs);
    }
}

//0x4664B0
void Plant::BurnRow(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, int theRow)
{
    int aDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);

    Zombie* aZombie = nullptr;
    // 行段路径（2026-10-04 全量转换）：Boss‖theRow 候选集，apply-all 与序无关
    for (ZombieRowCursor rowCursor; mBoard->IterateZombiesInRow(theRow, rowCursor, aZombie, ZombieSide::Normal); )
    {
        if (aZombie->EffectedByDamage(aDamageRangeFlags))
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
            mBoard->FreeGridItem(gridSlot);
        }
    }

    Zombie* aBossZombie = mBoard->GetBossZombie();
    if (aBossZombie && aBossZombie->mBoss->mFireballRow == theRow)
    {
        // 注：原版中将 Zombie::BossDestroyIceballInRow(int) 函数改为了 Zombie::BossDestroyIceball()，冰球是否位于目标行的判断则移动至此处进行
        aBossZombie->BossDestroyIceballInRow(ownerNowNs);
    }
}

//0x4665B0
void Plant::BlowAwayFliers()
{
    Zombie* zombie = nullptr;
    for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::zombies.IsAllocated(poolSlot))
            continue;
        zombie = &BoardState::zombies[poolSlot];
        if (mBoard->IsZombieDeadAt(poolSlot)) continue;
        if (zombie->CanBeBlownAway() && !zombie->IsDeadOrDying())
            zombie->mBlowingAway = true;
    }

    gLawnApp->PlaySample(SOUND_BLOVER);
    mBoard->mFogBlownCountDown.Arm(mBoard->mFieldTimeNs, 4000);
}

//0x466650
void Plant::KillAllPlantsNearDoom(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    // 格桶链枚举（2026-10-03 第二批）：原为全池扫 mRow==mRow &&
    // mPlantCol==mPlantCol 同格全层全株 Die——改该格 4 层链全成员
    // （SquishAllInSquare 同款；含影子株=原池可见集，毁灭菇自身在链
    // =原池扫同帧已入池同样自灭）。原不过滤 NotOnGround，链枚举也不过
    // 滤（Die 无腾空守卫，垂死未 free 株原池扫本就可见，再 Die 幂等）。
    // Include cannons covering this square from the left.
    for (int aLayer = 0; aLayer < PLANT_CELL_COUNT; aLayer++)
    {
        unsigned before = PLANT_POOL_CAPACITY;
        while (auto* aPlant = mBoard->PreviousCellPlant(mRow, mPlantCol, aLayer, before))
        {
            aPlant->Die(ownerNowNs, visualNowNs, animationNowNs);
        }
    }
}

namespace
{
struct PlantSpecialLocals
{
    int mPosX;
    int mPosY;
    int mDamageRangeFlags;
};

}  // namespace

//0x4666A0
// GOTY @Patoke: 0x46A110
void Plant::DoSpecial(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    int aPosX = (mX) + mWidth / 2;
    int aPosY = (mY) + mHeight / 2;
    int aDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);

    PlantSpecialLocals aSpecialLocals{aPosX, aPosY, aDamageRangeFlags};
    switch (mSeedType)
    {
    case SeedType::SEED_CHERRYBOMB: {
        gLawnApp->PlayFoley(FoleyType::FOLEY_CHERRYBOMB);
        gLawnApp->PlayFoley(FoleyType::FOLEY_JUICY);

        if (this->mBoard->KillAllZombiesInRadius(this->mRow, aSpecialLocals.mPosX, aSpecialLocals.mPosY, 115, 1, true,
                                                 aSpecialLocals.mDamageRangeFlags) >= 10)
            ReportAchievement::GiveAchievement(gLawnApp, Explodonator, true); // @Patoke: add achievement

        gLawnApp->AddTodParticle(aSpecialLocals.mPosX, aSpecialLocals.mPosY, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1),
                                   ParticleEffect::PARTICLE_POWIE, ownerNowNs);
        this->mBoard->mShakeCounter.Arm(this->mBoard->mBoardUiTimeNs, 12);
        this->mBoard->mShakeAmountX = 3;
        this->mBoard->mShakeAmountY = -4;

        this->Die(ownerNowNs, visualNowNs, animationNowNs);
        break;
    }
    case SeedType::SEED_POTATOMINE: {
        aSpecialLocals.mPosX = (this->mX) + this->mWidth / 2 - 20;
        aSpecialLocals.mPosY = (this->mY) + this->mHeight / 2;

        gLawnApp->PlaySample(SOUND_POTATO_MINE);
        if (this->mBoard->KillAllZombiesInRadius(this->mRow, aSpecialLocals.mPosX, aSpecialLocals.mPosY, 60, 0, false,
                                                 aSpecialLocals.mDamageRangeFlags) >= 1)
            ReportAchievement::GiveAchievement(gLawnApp, Spudow, true); // @Patoke: add achievement

        auto aPlacement = BoardDrawPlacement::LawnRow(this->mRow, BoardDrawPlacement::kRowEffect);
        gLawnApp->AddTodParticle(aSpecialLocals.mPosX + 20.0f, aSpecialLocals.mPosY, aPlacement, ParticleEffect::PARTICLE_POTATO_MINE,
                                   ownerNowNs);
        this->mBoard->mShakeCounter.Arm(this->mBoard->mBoardUiTimeNs, 12);
        this->mBoard->mShakeAmountX = 3;
        this->mBoard->mShakeAmountY = -4;

        this->Die(ownerNowNs, visualNowNs, animationNowNs);
        break;
    }
    case SeedType::SEED_ICESHROOM: {
        gLawnApp->PlayFoley(FoleyType::FOLEY_FROZEN);
        this->IceZombies(ownerNowNs, visualNowNs, animationNowNs);
        gLawnApp->AddTodParticle(aSpecialLocals.mPosX, aSpecialLocals.mPosY, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1),
                                   ParticleEffect::PARTICLE_ICE_TRAP, ownerNowNs);

        this->Die(ownerNowNs, visualNowNs, animationNowNs);
        break;
    }
    case SeedType::SEED_DOOMSHROOM: {
        gLawnApp->PlaySample(SOUND_DOOMSHROOM);

        this->mBoard->KillAllZombiesInRadius(this->mRow, aSpecialLocals.mPosX, aSpecialLocals.mPosY, 250, 3, true,
                                             aSpecialLocals.mDamageRangeFlags);
        this->KillAllPlantsNearDoom(ownerNowNs, visualNowNs, animationNowNs);

        gLawnApp->AddTodParticle(aSpecialLocals.mPosX, aSpecialLocals.mPosY, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1),
                                   ParticleEffect::PARTICLE_DOOM, ownerNowNs);
        this->mBoard->AddACrater(this->mPlantCol, this->mRow)->mStateEndTimeNs = ownerNowNs + 180'000'000'000LL;
        this->mBoard->mShakeCounter.Arm(this->mBoard->mBoardUiTimeNs, 12);
        this->mBoard->mShakeAmountX = 3;
        this->mBoard->mShakeAmountY = -4;

        this->Die(ownerNowNs, visualNowNs, animationNowNs);
        break;
    }
    case SeedType::SEED_JALAPENO: {
        gLawnApp->PlayFoley(FoleyType::FOLEY_JALAPENO_IGNITE);
        gLawnApp->PlayFoley(FoleyType::FOLEY_JUICY);

        this->mBoard->DoFwoosh(this->mRow);
        this->mBoard->mShakeCounter.Arm(this->mBoard->mBoardUiTimeNs, 12);
        this->mBoard->mShakeAmountX = 3;
        this->mBoard->mShakeAmountY = -4;

        this->BurnRow(ownerNowNs, visualNowNs, animationNowNs, this->mRow);
        this->mBoard->mIceTimer[this->mRow].Arm(this->mBoard->mFieldTimeNs, 20);

        this->Die(ownerNowNs, visualNowNs, animationNowNs);
        break;
    }
    case SeedType::SEED_BLOVER: {
        if (this->mState != PlantState::STATE_DOINGSPECIAL)
        {
            this->mState = PlantState::STATE_DOINGSPECIAL;
            this->BlowAwayFliers();
        }
        break;
    }
    case SeedType::SEED_INSTANT_COFFEE: {
        Plant* aPlant = this->mBoard->GetTopPlantAt(this->mPlantCol, this->mRow, PlantPriority::TOPPLANT_ONLY_NORMAL_POSITION);
        if (aPlant && aPlant->mIsAsleep)
        {
            aPlant->mWakeUpEndTimeNs = ownerNowNs + 1'000'000'000;
        }

        this->mState = PlantState::STATE_DOINGSPECIAL;
        this->PlayBodyReanim(ownerNowNs, ReanimActions::Coffeebean::anim_crumble, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 22.0f);
        gLawnApp->PlayFoley(FoleyType::FOLEY_COFFEE);
        break;
    }
    case SeedType::SEED_UMBRELLA: {
        if (this->mState != PlantState::STATE_UMBRELLA_TRIGGERED && this->mState != PlantState::STATE_UMBRELLA_REFLECTING)
        {
            this->mState = PlantState::STATE_UMBRELLA_TRIGGERED;
            this->mStateCountdown.Arm(ownerNowNs, 5);

            this->PlayBodyReanim(ownerNowNs, ReanimActions::Umbrellaleaf::anim_block, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 22.0f);
        }
        break;
    }
    default:
        break;
    }

}

//0x466B80
void Plant::ImitaterMorph(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    Die(ownerNowNs, visualNowNs, animationNowNs);
    Plant* aPlant = mBoard->AddPlant(mPlantCol, mRow, mImitaterType, SeedType::SEED_IMITATER);
    if (!aPlant)
        return;

    FilterEffect aFilter = FilterEffect::FILTER_EFFECT_WASHED_OUT;
    if (mImitaterType == SeedType::SEED_HYPNOSHROOM || mImitaterType == SeedType::SEED_SQUASH || mImitaterType == SeedType::SEED_POTATOMINE ||
        mImitaterType == SeedType::SEED_GARLIC || mImitaterType == SeedType::SEED_LILYPAD)
        aFilter = FilterEffect::FILTER_EFFECT_LESS_WASHED_OUT;

    Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(aPlant->mBodyReanimID);

    if (aBodyReanim)
    {
        aBodyReanim->mFilterEffect = aFilter;
    }
    Reanimation* aHeadReanim = gLawnApp->ReanimationTryToGet(aPlant->HeadID(0));

    if (aHeadReanim)
    {
        aHeadReanim->mFilterEffect = aFilter;
    }Reanimation* aHeadReanim2 = gLawnApp->ReanimationTryToGet(aPlant->HeadID(1));

    if (aHeadReanim2)
    {
        aHeadReanim2->mFilterEffect = aFilter;
    }Reanimation* aHeadReanim3 = gLawnApp->ReanimationTryToGet(aPlant->HeadID(2));

    if (aHeadReanim3)
    {
        aHeadReanim3->mFilterEffect = aFilter;
    }
}

//0x466CA0
void Plant::UpdateImitater(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    if (mState != PlantState::STATE_IMITATER_MORPHING)
    {
        if (mStateCountdown.Due(ownerNowNs))
        {
            mState = PlantState::STATE_IMITATER_MORPHING;
            PlayBodyReanim(ownerNowNs, ReanimActions::Imitater::anim_explode, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 0ms, 26.0f);
        }
    }
    else
    {
        Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);

        if (aBodyReanim->ShouldTriggerTimedEvent(0.8f))
        {
            gLawnApp->AddTodParticle((mX) + 40, (mY) + 40, BoardDrawPlacement::OnScreen(ScreenDrawPass::LawnTop, 1), ParticleEffect::PARTICLE_IMITATER_MORPH, ownerNowNs);
        }
        if (aBodyReanim->mLoopCount > 0)
        {
            ImitaterMorph(ownerNowNs, visualNowNs, animationNowNs);
        }
    }
}

//0x466D50
void Plant::CobCannonFire(std::int64_t ownerNowNs, int theTargetX, int theTargetY)
{
    TOD_ASSERT(mState == PlantState::STATE_COBCANNON_READY);

    mState = PlantState::STATE_COBCANNON_FIRING;
    mShootingEndTimeNs = ReanimClock::Add(ownerNowNs, 206 * PlantLaunchClock::Tick);
    PlayBodyReanim(ownerNowNs, ReanimActions::CobCannon::anim_shooting, ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD, 200ms, 12.0f);

    mCannon.targetX = theTargetX - 47.0f;
    mCannon.targetY = theTargetY;

    Reanimation* aBodyReanim = gLawnApp->ReanimationGet(mBodyReanimID);

    ReanimatorTrackInstance* aTrackInstance = &aBodyReanim->Tracks()[ReanimTracks::CobCannon::CobCannon_cob];
    aTrackInstance->mTrackColor = Color::White;
}

//0x466E00
void Plant::Fire(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs, Zombie* theTargetZombie, int theRow, PlantWeapon thePlantWeapon)
{
    if (mSeedType == SeedType::SEED_FUMESHROOM)
    {
        DoRowAreaDamage(ownerNowNs, visualNowNs, animationNowNs, 20, 2U);
        gLawnApp->PlayFoley(FoleyType::FOLEY_FUME);
        return;
    }
    if (mSeedType == SeedType::SEED_GLOOMSHROOM)
    {
        DoRowAreaDamage(ownerNowNs, visualNowNs, animationNowNs, 20, 2U);
        return;
    }
    if (mSeedType == SeedType::SEED_STARFRUIT)
    {
        StarFruitFire();
        return;
    }

    ProjectileType aProjectileType;
    // 弹种映射：按 SeedType × PlantWeapon（0=主 1=副）双列直查，行序 = 枚举序。
    // KERNELPULT 副武器黄油覆盖并入次列；非射手槽定值 PEA（原版此处
    // assert+未初始化不可达，表化顺带消除 UB）。
    static constexpr ProjectileType kFireProjectiles[][2] = {
		/* SEED_PEASHOOTER        */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_SUNFLOWER         */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_CHERRYBOMB        */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_WALLNUT           */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_POTATOMINE        */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_SNOWPEA           */ { PROJECTILE_SNOWPEA, PROJECTILE_SNOWPEA },
		/* SEED_CHOMPER           */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_REPEATER          */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_PUFFSHROOM        */ { PROJECTILE_PUFF, PROJECTILE_PUFF },
		/* SEED_SUNSHROOM         */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_FUMESHROOM        */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_GRAVEBUSTER       */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_HYPNOSHROOM       */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_SCAREDYSHROOM     */ { PROJECTILE_PUFF, PROJECTILE_PUFF },
		/* SEED_ICESHROOM         */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_DOOMSHROOM        */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_LILYPAD           */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_SQUASH            */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_THREEPEATER       */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_TANGLEKELP        */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_JALAPENO          */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_SPIKEWEED         */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_TORCHWOOD         */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_TALLNUT           */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_SEASHROOM         */ { PROJECTILE_PUFF, PROJECTILE_PUFF },
		/* SEED_PLANTERN          */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_CACTUS            */ { PROJECTILE_SPIKE, PROJECTILE_SPIKE },
		/* SEED_BLOVER            */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_SPLITPEA          */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_STARFRUIT         */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_PUMPKINSHELL      */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_MAGNETSHROOM      */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_CABBAGEPULT       */ { PROJECTILE_CABBAGE, PROJECTILE_CABBAGE },
		/* SEED_FLOWERPOT         */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_KERNELPULT        */ { PROJECTILE_KERNEL, PROJECTILE_BUTTER },
		/* SEED_INSTANT_COFFEE    */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_GARLIC            */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_UMBRELLA          */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_MARIGOLD          */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_MELONPULT         */ { PROJECTILE_MELON, PROJECTILE_MELON },
		/* SEED_GATLINGPEA        */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_TWINSUNFLOWER     */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_GLOOMSHROOM       */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_CATTAIL           */ { PROJECTILE_SPIKE, PROJECTILE_SPIKE },
		/* SEED_WINTERMELON       */ { PROJECTILE_WINTERMELON, PROJECTILE_WINTERMELON },
		/* SEED_GOLD_MAGNET       */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_SPIKEROCK         */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_COBCANNON         */ { PROJECTILE_COBBIG, PROJECTILE_COBBIG },
		/* SEED_IMITATER          */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_EXPLODE_O_NUT     */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_GIANT_WALLNUT     */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_SPROUT            */ { PROJECTILE_PEA, PROJECTILE_PEA },
		/* SEED_LEFTPEATER        */ { PROJECTILE_PEA, PROJECTILE_PEA },
    };
    static_assert(sizeof(kFireProjectiles) / sizeof(kFireProjectiles[0]) == (int)SeedType::NUM_SEED_TYPES,
        "弹种槽位须与 SeedType 枚举同步");
    if ((unsigned)mSeedType < sizeof(kFireProjectiles) / sizeof(kFireProjectiles[0]))
    {
        aProjectileType = kFireProjectiles[mSeedType][(int)thePlantWeapon];
    }
    else
    {
        aProjectileType = ProjectileType::PROJECTILE_PEA;   // 原版不可达 default 定值
    }

    gLawnApp->PlayFoley(FoleyType::FOLEY_THROW);
    if (mSeedType == SeedType::SEED_SNOWPEA || mSeedType == SeedType::SEED_WINTERMELON)
    {
        gLawnApp->PlayFoley(FoleyType::FOLEY_SNOW_PEA_SPARKLES);
    }
    else if (mSeedType == SeedType::SEED_PUFFSHROOM || mSeedType == SeedType::SEED_SCAREDYSHROOM || mSeedType == SeedType::SEED_SEASHROOM)
    {
        gLawnApp->PlayFoley(FoleyType::FOLEY_PUFF);
    }

    // B 形态 -> 二维常量表 kFireOrigin[seed][weapon]：发射原点 {dx,dy} 与
    // 运动型 mMotion 合并一表（原 15 支原点链 + 7 支运动型链退役）。行序 =
    // SeedType 枚举序 0..52 × {WEAPON_PRIMARY, WEAPON_SECONDARY}；
    // kFireOriginDefault = 原原点链 else 兜底 {10,5}；kFireMotionNone =
    // 原运动型链无该分支（不设，保持 AddProjectile 默认）。
    // 表外特例：豌豆头族 6 种（PEASHOOTER/SNOWPEA/REPEATER/LEFTPEATER/
    // GATLINGPEA/SPLITPEA）原点需运行时 GetPeaHeadOffset——原支保留下方；
    // SPLITPEA/LEFTPEATER 的原点槽不可达但运动型槽有效（MOTION_BACKWARDS）。
    static constexpr ProjectileMotion kFireMotionNone = (ProjectileMotion)-1;
    struct FireOriginEntry { int mDx; int mDy; ProjectileMotion mMotion; };
    static constexpr FireOriginEntry kFireOriginDefault = { 10, 5, kFireMotionNone };
    static constexpr FireOriginEntry kFireOrigin[(int)SeedType::NUM_SEED_TYPES][2] = {
        /* SEED_PEASHOOTER        */ { kFireOriginDefault, kFireOriginDefault },  // 原点特例表外（豌豆头族）
        /* SEED_SUNFLOWER         */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_CHERRYBOMB        */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_WALLNUT           */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_POTATOMINE        */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_SNOWPEA           */ { kFireOriginDefault, kFireOriginDefault },  // 原点特例表外（豌豆头族）
        /* SEED_CHOMPER           */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_REPEATER          */ { kFireOriginDefault, kFireOriginDefault },  // 原点特例表外（豌豆头族）
        /* SEED_PUFFSHROOM        */ { { 40, 40, ProjectileMotion::MOTION_PUFF }, { 40, 40, ProjectileMotion::MOTION_PUFF } },
        /* SEED_SUNSHROOM         */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_FUMESHROOM        */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_GRAVEBUSTER       */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_HYPNOSHROOM       */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_SCAREDYSHROOM     */ { { 29, 21, kFireMotionNone }, { 29, 21, kFireMotionNone } },
        /* SEED_ICESHROOM         */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_DOOMSHROOM        */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_LILYPAD           */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_SQUASH            */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_THREEPEATER       */ { { 45, 10, kFireMotionNone }, { 45, 10, kFireMotionNone } },  // 运动型表外（仅 theRow!=mRow 设 MOTION_THREEPEATER——同行豌豆保持默认，2026-10-03 对拍代理发现恒设回归）
        /* SEED_TANGLEKELP        */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_JALAPENO          */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_SPIKEWEED         */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_TORCHWOOD         */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_TALLNUT           */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_SEASHROOM         */ { { 45, 63, ProjectileMotion::MOTION_PUFF }, { 45, 63, ProjectileMotion::MOTION_PUFF } },
        /* SEED_PLANTERN          */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_CACTUS            */ { { 93, -50, kFireMotionNone }, { 70, 23, kFireMotionNone } },
        /* SEED_BLOVER            */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_SPLITPEA          */ { { 10, 5, kFireMotionNone }, { 10, 5, ProjectileMotion::MOTION_BACKWARDS } },  // 原点特例表外；副武器 MOTION_BACKWARDS
        /* SEED_STARFRUIT         */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_PUMPKINSHELL      */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_MAGNETSHROOM      */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_CABBAGEPULT       */ { { 5, -12, ProjectileMotion::MOTION_LOBBED }, { 5, -12, ProjectileMotion::MOTION_LOBBED } },
        /* SEED_FLOWERPOT         */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_KERNELPULT        */ { { 19, -37, ProjectileMotion::MOTION_LOBBED }, { 12, -56, ProjectileMotion::MOTION_LOBBED } },
        /* SEED_INSTANT_COFFEE    */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_GARLIC            */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_UMBRELLA          */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_MARIGOLD          */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_MELONPULT         */ { { 25, -46, ProjectileMotion::MOTION_LOBBED }, { 25, -46, ProjectileMotion::MOTION_LOBBED } },
        /* SEED_GATLINGPEA        */ { kFireOriginDefault, kFireOriginDefault },  // 原点特例表外（豌豆头族）
        /* SEED_TWINSUNFLOWER     */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_GLOOMSHROOM       */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_CATTAIL           */ { { 20, -3, ProjectileMotion::MOTION_HOMING }, { 20, -3, ProjectileMotion::MOTION_HOMING } },
        /* SEED_WINTERMELON       */ { { 25, -46, ProjectileMotion::MOTION_LOBBED }, { 25, -46, ProjectileMotion::MOTION_LOBBED } },
        /* SEED_GOLD_MAGNET       */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_SPIKEROCK         */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_COBCANNON         */ { { -44, -184, ProjectileMotion::MOTION_LOBBED }, { -44, -184, ProjectileMotion::MOTION_LOBBED } },
        /* SEED_IMITATER          */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_EXPLODE_O_NUT     */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_GIANT_WALLNUT     */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_SPROUT            */ { kFireOriginDefault, kFireOriginDefault },
        /* SEED_LEFTPEATER        */ { { 10, 5, ProjectileMotion::MOTION_BACKWARDS }, { 10, 5, ProjectileMotion::MOTION_BACKWARDS } },  // 原点特例表外
    };
    static_assert(sizeof(kFireOrigin) / sizeof(kFireOrigin[0]) == (int)SeedType::NUM_SEED_TYPES,
        "kFireOrigin 槽位须与 SeedType 枚举同步");
    const FireOriginEntry& aFireRow = (unsigned)mSeedType < (int)SeedType::NUM_SEED_TYPES
        ? kFireOrigin[(int)mSeedType][(int)thePlantWeapon]
        : kFireOriginDefault;

    int aOriginX, aOriginY;
    if (mSeedType == SeedType::SEED_PEASHOOTER || mSeedType == SeedType::SEED_SNOWPEA || mSeedType == SeedType::SEED_REPEATER)
    {
        int aOffsetX, aOffsetY;
        GetPeaHeadOffset(ownerNowNs, aOffsetX, aOffsetY);
        aOriginX = (mX) + aOffsetX + 24;
        aOriginY = (mY) + aOffsetY - 33;
    }
    else if (mSeedType == SeedType::SEED_LEFTPEATER)
    {
        int aOffsetX, aOffsetY;
        GetPeaHeadOffset(ownerNowNs, aOffsetX, aOffsetY);
        aOriginX = (mX) - aOffsetX + 27;
        aOriginY = (mY) + aOffsetY - 33;
    }
    else if (mSeedType == SeedType::SEED_GATLINGPEA)
    {
        int aOffsetX, aOffsetY;
        GetPeaHeadOffset(ownerNowNs, aOffsetX, aOffsetY);
        aOriginX = (mX) + aOffsetX + 34;
        aOriginY = (mY) + aOffsetY - 33;
    }
    else if (mSeedType == SeedType::SEED_SPLITPEA)
    {
        int aOffsetX, aOffsetY;
        GetPeaHeadOffset(ownerNowNs, aOffsetX, aOffsetY);
        aOriginY = (mY) + aOffsetY - 33;

        if (thePlantWeapon == PlantWeapon::WEAPON_SECONDARY)
        {
            aOriginX = (mX) + aOffsetX - 64;
        }
        else
        {
            aOriginX = (mX) + aOffsetX + 24;
        }
    }
    else
    {
        aOriginX = (mX) + aFireRow.mDx;
        aOriginY = (mY) + aFireRow.mDy;
    }
    if (mBoard->GetFlowerPotAt(mPlantCol, mRow))
    {
        aOriginY -= 5;
    }

    if (mSeedType == SeedType::SEED_SNOWPEA)
    {
        auto aPlacement = BoardDrawPlacement::LawnRow(mRow, BoardDrawPlacement::kProjectile + PostFlightDrawPosition::kMower + 1);
        gLawnApp->AddTodParticle(aOriginX + 8, aOriginY + 13, aPlacement, ParticleEffect::PARTICLE_SNOWPEA_PUFF, ownerNowNs);
    }
    else if (mSeedType == SeedType::SEED_PUFFSHROOM)
    {
        auto aPlacement = BoardDrawPlacement::LawnRow(mRow, BoardDrawPlacement::kProjectile + PostFlightDrawPosition::kMower + 1);
        gLawnApp->AddTodParticle(aOriginX + 18, aOriginY + 13, aPlacement, ParticleEffect::PARTICLE_PUFFSHROOM_MUZZLE, ownerNowNs);
    }
    else if (mSeedType == SeedType::SEED_SCAREDYSHROOM)
    {
        auto aPlacement = BoardDrawPlacement::LawnRow(mRow, BoardDrawPlacement::kProjectile + PostFlightDrawPosition::kMower + 1);
        gLawnApp->AddTodParticle(aOriginX + 27, aOriginY + 13, aPlacement, ParticleEffect::PARTICLE_PUFFSHROOM_MUZZLE, ownerNowNs);
    }

    Projectile* aProjectile = mBoard->AddProjectile(aOriginX, aOriginY, DrawPlacement().Shifted(-1), theRow, aProjectileType);
    if (!aProjectile)
        return;
    aProjectile->mDamageRangeFlags = GetDamageRangeFlags(thePlantWeapon);

    // 运动型列随 kFireOrigin 表分派（纯赋值三支已入表退役：PUFFSHROOM/
    // SEASHROOM=MOTION_PUFF、SPLITPEA 副武器/LEFTPEATER=MOTION_BACKWARDS）；
    // 未列种子不设（原链无 else）。以下仅保留动力学特例四支。
    if (aFireRow.mMotion != kFireMotionNone)
    {
        aProjectile->mMotionType = aFireRow.mMotion;
    }

    if (UsesLobbedAim(mSeedType))
    {
        float aRangeX, aRangeY;
        if (theTargetZombie)
        {
            Rect aZombieRect = theTargetZombie->GetZombieRect();
            aRangeX = theTargetZombie->ZombieTargetLeadX(ownerNowNs, 50.0f, aZombieRect.mX + aZombieRect.mWidth / 2) - aOriginX - 30.0f;
            aRangeY = aZombieRect.mY - aOriginY;

            if (theTargetZombie->mZombiePhase == ZombiePhase::PHASE_DOLPHIN_RIDING)
            {
                aRangeX -= 60.0f;
            }
            if (theTargetZombie->mZombieType == ZombieType::ZOMBIE_POGO && theTargetZombie->mHasObject)
            {
                aRangeX -= 60.0f;
            }
            if (theTargetZombie->mZombiePhase == ZombiePhase::PHASE_SNORKEL_WALKING_IN_POOL)
            {
                aRangeX -= 40.0f;
            }
            if (((ZombieFlagsOf(theTargetZombie->mZombieType) & ZombieFlags::Boss) != 0))
            {
                aRangeY = mBoard->GridToPixelY(8, mRow) - aOriginY;
            }
        }
        else
        {
            aRangeX = 700.0f - aOriginX;
            aRangeY = 0.0f;
        }
        if (aRangeX < 40.0f)
        {
            aRangeX = 40.0f;
        }

        aProjectile->mMotionType = ProjectileMotion::MOTION_LOBBED;
        aProjectile->mVelX = aRangeX / 120.0f;
        aProjectile->mVelY = 0.0f;
        aProjectile->mVelZ = aRangeY / 120.0f - 7.0f;
        aProjectile->mAccZ = 0.115f;
    }
    else if (mSeedType == SeedType::SEED_THREEPEATER)
    {
        if (theRow < mRow)
        {
            aProjectile->mMotionType = ProjectileMotion::MOTION_THREEPEATER;
            aProjectile->mVelY = -3.0f;
            aProjectile->mShadowY += 80.0f;
        }
        else if (theRow > mRow)
        {
            aProjectile->mMotionType = ProjectileMotion::MOTION_THREEPEATER;
            aProjectile->mVelY = 3.0f;
            aProjectile->mShadowY -= 80.0f;
        }
    }
    else if (mSeedType == SeedType::SEED_CATTAIL)
    {
        aProjectile->mVelX = 2.0f;
        aProjectile->mMotionType = ProjectileMotion::MOTION_HOMING;
        aProjectile->mTargetZombieID = mBoard->ZombieGetID(theTargetZombie);
    }
    else if (mSeedType == SeedType::SEED_COBCANNON)
    {
        aProjectile->mVelX = 0.001f;
        aProjectile->mDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
        aProjectile->mMotionType = ProjectileMotion::MOTION_LOBBED;
        aProjectile->mVelY = 0.0f;
        aProjectile->mAccZ = 0.0f;
        aProjectile->mVelZ = -8.0f;
        aProjectile->mCob.x = mCannon.targetX - 40;
        aProjectile->mCob.row = mBoard->PixelToGridYKeepOnBoard(mCannon.targetX, mCannon.targetY);
    }
}

//0x4675C0
// Animation starts and trigger checks only need existence. Actual aimed shots
// and bites still rank candidates at the instant they consume the target.
bool Plant::HasTargetZombie(int row, PlantWeapon weapon)
{
    return QueryTargetZombie<true>(row, weapon) != nullptr;
}

Zombie* Plant::FindTargetZombie(int row, PlantWeapon weapon)
{
    return QueryTargetZombie<false>(row, weapon);
}

template<bool FirstMatch>
Zombie* Plant::QueryTargetZombie(int theRow, PlantWeapon thePlantWeapon)
{
    const int aDamageRangeFlags = GetDamageRangeFlags(thePlantWeapon);
    int aHighestWeight = 0;
    Zombie* aBestZombie = nullptr;

    const bool needPortalCheck = gLawnApp->mGameMode == GAMEMODE_MINIGAME_PORTAL_COMBAT &&
        (mSeedType == SEED_PEASHOOTER || mSeedType == SEED_CACTUS || mSeedType == SEED_REPEATER);
    Rect aAttackRect = needPortalCheck ? Rect{} : GetPlantAttackRect(thePlantWeapon);

    // Cattail ranks airborne and ground targets together in pool order.
    const bool aGloomScan = mSeedType == SeedType::SEED_GLOOMSHROOM;
    const bool aRowSegmentScan = mSeedType != SeedType::SEED_CATTAIL && !aGloomScan && !needPortalCheck;

    const bool excludeKelpTargets = mSeedType == SEED_POTATOMINE || mSeedType == SEED_CHOMPER ||
        mSeedType == SEED_TANGLEKELP;

    // Equal left edges keep the earlier slot. Mines and chompers can change the
    // attack rectangle for later candidates, so keep their special phases below.
    std::span<const uint16_t> slots;
    const bool directRow = (aRowSegmentScan || (FirstMatch && aGloomScan)) &&
        mBoard->TryGetTargetRow(theRow, slots, false);
    if (directRow && !excludeKelpTargets && mSeedType != SEED_EXPLODE_O_NUT)
    {
        // Both facings must lose before we can skip the exact facing query.
        // A tie keeps the earlier slot. Touching the attack edge still counts.
        const bool flyingOnly = aDamageRangeFlags == (1 << DAMAGES_FLYING);
        int rightLimit = aAttackRect.mX + aAttackRect.mWidth;
        const auto scan = [&](std::span<const uint16_t> rowSlots) -> Zombie*
        {
            for (const auto poolSlot : rowSlots)
            {
                auto& target = BoardState::zombies[poolSlot];
                if (flyingOnly && !target.IsFlying())
                    continue;
                if (!target.MayOverlapX(aAttackRect.mX, rightLimit))
                    continue;
                const Rect hitbox = target.GetHorizontalZombieRect();
                if (hitbox.mX > rightLimit)
                    continue;
                if (GetRectOverlap(aAttackRect, hitbox) >= 0 && target.EffectedByDamage(aDamageRangeFlags, hitbox.mX))
                {
                    if constexpr (FirstMatch)
                        return &target;
                    rightLimit = hitbox.mX - 1;
                    aBestZombie = &target;
                }
            }
            return aBestZombie;
        };
        // A read-only existence query needs no iterator resume or cross-row ranking.
        if constexpr (FirstMatch)
        {
            if (aGloomScan)
            {
                if (auto* target = scan(mBoard->NormalZombieSlotsInRow(theRow - 1)))
                    return target;
                if (auto* target = scan(slots))
                    return target;
                return scan(mBoard->NormalZombieSlotsInRow(theRow + 1));
            }
        }
        return scan(slots);
    }

    // Special phases still need ascending slots. A direct row has no bosses
    // and the eligibility checks below cannot add or remove zombies.
    Zombie* aZombie = nullptr;
    ZombieRowCursor rowCursor;
    Challenge::PortalTargetPath portalPath;
    unsigned next = 0;
    for (;;)
    {
        if (directRow)
        {
            if (next == slots.size())
                break;
            aZombie = &BoardState::zombies[slots[next++]];
        }
        else if (aRowSegmentScan || aGloomScan)
        {
            const bool found = aGloomScan
                ? mBoard->IterateZombiesInRowRange(theRow - 1, theRow + 1, rowCursor, aZombie, ZombieSide::Normal)
                : mBoard->IterateZombiesInRow(theRow, rowCursor, aZombie, ZombieSide::Normal);
            if (!found)
                break;
        }
        else
        {
            if (next >= BoardState::zombies.AllocationEnd())
                break;
            const auto slot = next++;
            if (!BoardState::zombies.IsAllocated(slot))
                continue;
            aZombie = &BoardState::zombies[slot];
            if (mBoard->IsZombieDeadAt(slot) || aZombie->mMindControlled)
                continue;
        }
        // Vaulters narrow the shared rectangle even on a miss. Preserve the
        // original overlap test if repeated narrowing made its width negative.
        if (mSeedType == SEED_POTATOMINE && aZombie->mZombieType != ZOMBIE_POLEVAULTER && aAttackRect.mWidth >= 0)
        {
            const int reach = aZombie->mIsEating ? 30 : 0;
            if (!aZombie->MayOverlapX(aAttackRect.mX - reach, aAttackRect.mX + aAttackRect.mWidth + reach))
                continue;
        }
        if (excludeKelpTargets && (!aZombie->mHasHead || aZombie->IsTangleKelpTarget()))
            continue;
        if (needPortalCheck && !mBoard->mChallenge->CanTargetZombieWithPortals(*this, *aZombie, portalPath))
            continue;

        if (mSeedType == SEED_CATTAIL && aBestZombie)
        {
            // Slot order breaks ties. A candidate must beat the integer distance
            // after the flying bonus, even if its vertical distance were zero.
            const int radius = (aZombie->IsFlying() ? 10000 : 0) - aHighestWeight;
            const int center = static_cast<int>(mX + 40.0f);
            if (radius <= 0 || !aZombie->MayOverlapX(center - radius, center + radius))
                continue;
        }

        if (aZombie->EffectedByDamage(aDamageRangeFlags))
        {
            int aExtraRange = 0;

            if (mSeedType == SeedType::SEED_CHOMPER)
            {
                if (aZombie->mZombiePhase == ZombiePhase::PHASE_DIGGER_WALKING)
                {
                    aAttackRect.mX += 20;
                    aAttackRect.mWidth -= 20;
                }

                if (aZombie->mZombiePhase == ZombiePhase::PHASE_POGO_BOUNCING || (aZombie->mZombieType == ZombieType::ZOMBIE_BUNGEE && aZombie->mBungee.mTargetCol == mPlantCol))
                {
                    continue;
                }

                if (aZombie->mIsEating || mState == PlantState::STATE_CHOMPER_BITING)
                {
                    aExtraRange = 60;
                }
            }

            if (mSeedType == SeedType::SEED_POTATOMINE)
            {
                if ((aZombie->mZombieType == ZombieType::ZOMBIE_POGO && aZombie->mHasObject) ||
                    aZombie->mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_IN_VAULT || aZombie->mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_PRE_VAULT)
                {
                    continue;
                }

                if (aZombie->mZombieType == ZombieType::ZOMBIE_POLEVAULTER)
                {
                    aAttackRect.mX += 40;
                    aAttackRect.mWidth -= 40;  // 原版经典土豆地雷 Bug 及“四撑杆引雷”的原理
                }

                if (aZombie->mZombieType == ZombieType::ZOMBIE_BUNGEE && aZombie->mBungee.mTargetCol != mPlantCol)
                {
                    continue;
                }

                if (aZombie->mIsEating)
                {
                    aExtraRange = 30;
                }
            }

            if ((mSeedType == SeedType::SEED_EXPLODE_O_NUT && aZombie->mZombiePhase == ZombiePhase::PHASE_POLEVAULTER_IN_VAULT) ||
                (mSeedType == SeedType::SEED_TANGLEKELP && !aZombie->mInPool))
            {
                continue;
            }

            if constexpr (FirstMatch)
            {
                if (needPortalCheck)
                    return aZombie;
            }
            const Rect aZombieRect = !FirstMatch && mSeedType == SEED_CATTAIL ? aZombie->GetZombieRect() : aZombie->GetHorizontalZombieRect();
            if (!needPortalCheck && GetRectOverlap(aAttackRect, aZombieRect) < -aExtraRange)
            {
                continue;
            }

            if constexpr (FirstMatch)
                return aZombie;

            int aWeight = -aZombieRect.mX;
            if (mSeedType == SeedType::SEED_CATTAIL)
            {
                aWeight = -Distance2D((mX) + 40.0f, (mY) + 40.0f, aZombieRect.mX + aZombieRect.mWidth / 2, aZombieRect.mY + aZombieRect.mHeight / 2);
                if (aZombie->IsFlying())
                {
                    aWeight += 10000;  // 优先攻击飞行单位
                }
            }

            // Resolve ties by slot across rows and bosses.
            if (aBestZombie == nullptr || aWeight > aHighestWeight ||
                (aWeight == aHighestWeight && mBoard->ZombieSlotOf(aZombie) < mBoard->ZombieSlotOf(aBestZombie)))
            {
                aHighestWeight = aWeight;
                aBestZombie = aZombie;
            }
        }
    }

    return aBestZombie;
}

//0x4678B0
int Plant::DistanceToClosestZombie()
{
    int aDamageRangeFlags = GetDamageRangeFlags(PlantWeapon::WEAPON_PRIMARY);
    Rect aAttackRect = GetPlantAttackRect(PlantWeapon::WEAPON_PRIMARY);
    int aClosestDistance = 1000;

    // The indicator ignores bosses. A read-only pass can use slots directly.
    for (const auto poolSlot : mBoard->NormalZombieSlotsInRow(mRow))
    {
        auto& target = BoardState::zombies[poolSlot];
        if (!target.EffectedByDamage(aDamageRangeFlags))
            continue;
        const int distance = -GetRectOverlap(aAttackRect, target.GetHorizontalZombieRect());
        if (distance <= 0)
            return 0;
        aClosestDistance = std::min(aClosestDistance, distance);
    }

    return aClosestDistance;
}

//0x4679B0
void Plant::Die(std::int64_t ownerNowNs, std::int64_t visualNowNs, std::int64_t animationNowNs)
{
    // PSS 修复（用户方案）：玉米炮死亡即清空瞄准该炮的发射状态——防
    // DataArray 槽位回收复用后 mCobCannonPlantID 悬空（1073 原版：模仿者
    // 土豆雷复用同 ID 会被 CobCannonFire 强改状态卡出无敌土豆，且土豆
    // reanim 无 CobCannon_cob 轨道导致越界写）。
    if (mIsOnBoard && mBoard->mCursorObject->mCursorType == CursorType::CURSOR_TYPE_COBCANNON_TARGET &&
        mBoard->mCursorObject->mCobCannonPlantID == (PlantID)BoardState::plants.DataArrayGetID(this))
    {
        mBoard->ClearCursor();
    }

    if (mSeedType == SeedType::SEED_TANGLEKELP && mBoard)
    {
        Zombie* aZombie = mBoard->ZombieTryToGet(mKelpTarget);
        if (aZombie)
        {
            if (mIsOnBoard)
                aZombie->DieWithLoot(ownerNowNs, visualNowNs, animationNowNs);
            aZombie->mGrabbedByKelp = false;
        }
    }

    if (!IsDead() && mIsOnBoard && BoardState::upgradePricesValid)
        mBoard->AdjustUpgradePrices(mSeedType, -Board::kUpgradePriceStep);
    if (mBoard)
        mBoard->RetirePlant(*this);
    if (mIsOnBoard)
        mBoard->InvalidateLightCoverage(mSeedType);
    RemoveEffects();

    if (!Plant::IsFlying(mSeedType) && mIsOnBoard)
    {
        GridItem* aLadder = mBoard->GetLadderAt(mPlantCol, mRow);
        if (aLadder)
        {
            mBoard->FreeGridItem(BoardState::gridItems.IndexOf(aLadder));
        }
    }

    if (mIsOnBoard)
    {
        Plant* aTopPlant = mBoard->GetTopPlantAt(mPlantCol, mRow, PlantPriority::TOPPLANT_BUNGEE_ORDER);
        Plant* aFlowerPot = mBoard->GetFlowerPotAt(mPlantCol, mRow);
        if (aFlowerPot && aTopPlant == aFlowerPot)
        {
            Reanimation* aPotReanim = gLawnApp->ReanimationGet(aFlowerPot->mBodyReanimID);

            aPotReanim->ApplyRate(RandRangeFloat(10.0f, 15.0f));
        }
    }
}

PlantDefinition& GetPlantDefinition(SeedType theSeedType)
{
    TOD_ASSERT(gPlantDefs[theSeedType].mSeedType == theSeedType);
    TOD_ASSERT(theSeedType >= 0 && theSeedType < (int)SeedType::NUM_SEED_TYPES);

    // 界内守卫（2026-10-04 用户实机崩溃链修复的防再踩半边）：TOD_ASSERT 在
    // release 展开为空——僵尸卡（SeedType 60..74）曾因 kSeedToolTip 少行
    // 落 nullptr 而流入此处，gPlantDefs[53] 越界读垃圾 mPlantName 解引用。
    // 表已修对（正常键域 0..52），本守卫为改版/新路径的兜底，越界回落
    // 0 号定义（语义无用但不崩，调用方只取名串/刷新期等展示值）。
    if ((unsigned)theSeedType >= (int)SeedType::NUM_SEED_TYPES)
        return gPlantDefs[0];

    return gPlantDefs[theSeedType];
}

//0x467B00
int Plant::GetCost(SeedType theSeedType, SeedType theImitaterType)
{
    if (gLawnApp->mGameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED || gLawnApp->mGameMode == GameMode::GAMEMODE_MINIGAME_BEGHOULED_TWIST)
    {
        // 原版 5 支链保留（对拍 2026-10-03：键值对表即便 static 后仍慢 60%——
        // 5 支短链分支预测近乎全中，线性键值扫描 + 结构体解包纯倒贴；短链
        // 不转表先例见账本裁剪函数 3-case 行）
        if (theSeedType == SeedType::SEED_REPEATER)
        {
            return 1000;
        }
        else if (theSeedType == SeedType::SEED_FUMESHROOM)
        {
            return 500;
        }
        else if (theSeedType == SeedType::SEED_TALLNUT)
        {
            return 250;
        }
        else if (theSeedType == SeedType::SEED_BEGHOULED_BUTTON_SHUFFLE)
        {
            return 100;
        }
        else if (theSeedType == SeedType::SEED_BEGHOULED_BUTTON_CRATER)
        {
            return 200;
        }
    }

    // 覆盖价（尾段连续区 SEED_SLOT_MACHINE_SUN..SEED_ZOMBIE_IMP = 枚举序 56..74）：
    // 按槽位直查（行序 = 枚举序）；其余种子走植物定义表（含模仿者特判）。
    static constexpr int kSeedCostOverrides[] = {
        0,     // SEED_SLOT_MACHINE_SUN
        0,     // SEED_SLOT_MACHINE_DIAMOND
        100,   // SEED_ZOMBIQUARIUM_SNORKLE
        1000,  // SEED_ZOMBIQUARIUM_TROPHY
        50,    // SEED_ZOMBIE_NORMAL
        75,    // SEED_ZOMBIE_TRAFFIC_CONE
        75,    // SEED_ZOMBIE_POLEVAULTER
        125,   // SEED_ZOMBIE_PAIL
        150,   // SEED_ZOMBIE_LADDER
        125,   // SEED_ZOMBIE_DIGGER
        125,   // SEED_ZOMBIE_BUNGEE
        175,   // SEED_ZOMBIE_FOOTBALL
        150,   // SEED_ZOMBIE_BALLOON
        100,   // SEED_ZOMBIE_SCREEN_DOOR
        175,   // SEED_ZOMBONI
        200,   // SEED_ZOMBIE_POGO
        350,   // SEED_ZOMBIE_DANCER
        300,   // SEED_ZOMBIE_GARGANTUAR
        50,    // SEED_ZOMBIE_IMP
    };
    static_assert(sizeof(kSeedCostOverrides) / sizeof(kSeedCostOverrides[0])
        == (int)SeedType::SEED_ZOMBIE_IMP - (int)SeedType::SEED_SLOT_MACHINE_SUN + 1,
        "覆盖价槽位须与 SeedType 枚举尾段同步");
    if (theSeedType >= SeedType::SEED_SLOT_MACHINE_SUN && theSeedType <= SeedType::SEED_ZOMBIE_IMP)
    {
        return kSeedCostOverrides[(int)theSeedType - (int)SeedType::SEED_SLOT_MACHINE_SUN];
    }

    if (theSeedType == SeedType::SEED_IMITATER && theImitaterType != SeedType::SEED_NONE)
    {
        const PlantDefinition& aPlantDef = GetPlantDefinition(theImitaterType);
        return aPlantDef.mSeedCost;
    }
    const PlantDefinition& aPlantDef = GetPlantDefinition(theSeedType);
    return aPlantDef.mSeedCost;
}

//0x467C00
// GOTY @Patoke: 0x46B6C0
SexyString Plant::GetNameString(SeedType theSeedType, SeedType theImitaterType)
{
    SexyString aTranslatedName = EntityPlantName(theSeedType);

    if (theSeedType == SeedType::SEED_IMITATER && theImitaterType != SeedType::SEED_NONE)
    {
        const std::string& aTranslatedImitaterName = EntityPlantName(theImitaterType);
        return StrFormat(("%s %s"), aTranslatedName.c_str(), aTranslatedImitaterName.c_str());
    }

    return aTranslatedName;
}

//0x467DB0
const SexyString& Plant::GetToolTip(SeedType theSeedType)
{
    return EntityPlantToolTip(theSeedType);
}

//0x467E30
int Plant::GetRefreshTime(SeedType theSeedType, SeedType theImitaterType)
{
    if (Challenge::IsZombieSeedType(theSeedType))
    {
        return 0;
    }

    if (theSeedType == SeedType::SEED_IMITATER && theImitaterType != SeedType::SEED_NONE)
    {
        const PlantDefinition& aPlantDef = GetPlantDefinition(theImitaterType);
        return aPlantDef.mRefreshTime;
    }
    else
    {
        const PlantDefinition& aPlantDef = GetPlantDefinition(theSeedType);
        return aPlantDef.mRefreshTime;
    }
}

//0x467E60
bool Plant::IsNocturnal(SeedType theSeedtype)
{
    // 2026-10-04 标志字表化（用户方案）：OR 链 → kPlantFlags 位判定；
    // 语义按构造等价（表行=原链成员集，PlantFlags.h static_assert 锚）。
    return (PlantFlagsOf(theSeedtype) & PlantFlags::Nocturnal) != 0;
}

// GOTY @Patoke: inlined 0x40FB2B
bool Plant::IsFungus(SeedType theSeedType)
{
    // 2026-10-04 标志字表化（用户方案）：OR 链 → kPlantFlags 位判定；
    // 语义按构造等价（表行=原链成员集，PlantFlags.h static_assert 锚）。
    return (PlantFlagsOf(theSeedType) & PlantFlags::Fungus) != 0;
}

//0x467EA0
bool Plant::IsAquatic(SeedType theSeedType)
{
    // 2026-10-04 标志字表化（用户方案）：OR 链 → kPlantFlags 位判定；
    // 语义按构造等价（表行=原链成员集，PlantFlags.h static_assert 锚）。
    return (PlantFlagsOf(theSeedType) & PlantFlags::Aquatic) != 0;
}

// GOTY @Patoke: 0x469543
bool Plant::IsFlying(SeedType theSeedtype)
{
    // 2026-10-04 标志字表化（用户方案）：OR 链 → kPlantFlags 位判定；
    // 语义按构造等价（表行=原链成员集，PlantFlags.h static_assert 锚）。
    return (PlantFlagsOf(theSeedtype) & PlantFlags::Flying) != 0;
}

//0x467EC0
bool Plant::IsUpgrade(SeedType theSeedtype)
{
    // 2026-10-04 标志字表化（用户方案）：OR 链 → kPlantFlags 位判定；
    // 语义按构造等价（表行=原链成员集，PlantFlags.h static_assert 锚）。
    return (PlantFlagsOf(theSeedtype) & PlantFlags::Upgrade) != 0;
}

//0x467EF0

namespace
{

Rect AttackRectSpikeweed(const Plant& p)
{
    return Rect((p.mX) + 20,       (p.mY),             p.mWidth - 50,        p.mHeight);
}

Rect AttackRectPuffshroom(const Plant& p)
{
    return Rect((p.mX) + 60,       (p.mY),             230,                p.mHeight);
}

Rect AttackRectDefault(const Plant& p)
{
    return Rect((p.mX) + 60,       (p.mY),             BOARD_WIDTH,        p.mHeight);
}

}  // namespace

//0x467F90
Rect Plant::GetPlantAttackRect(PlantWeapon thePlantWeapon)
{
    Rect aRect;
    if (gLawnApp->IsWallnutBowlingLevel())
    {
        aRect = Rect((mX), (mY), mWidth - 20, mHeight);
    }
    else if (thePlantWeapon == PlantWeapon::WEAPON_SECONDARY && mSeedType == SeedType::SEED_SPLITPEA)
    {
        aRect = Rect(0, (mY), (mX) + 16, mHeight);
    }
    else
    {
        switch (mSeedType)
        {
        case SeedType::SEED_POTATOMINE:
            return Rect((this->mX), (this->mY), this->mWidth - 25, this->mHeight);
        case SeedType::SEED_CHOMPER:
            return Rect((this->mX) + 80, (this->mY), 40, this->mHeight);
        case SeedType::SEED_PUFFSHROOM:
        case SeedType::SEED_SEASHROOM:
            return AttackRectPuffshroom(*this);
        case SeedType::SEED_FUMESHROOM:
            return Rect((this->mX) + 60, (this->mY), 340, this->mHeight);
        case SeedType::SEED_SQUASH:
            return Rect((this->mX) + 20, (this->mY), this->mWidth - 35, this->mHeight);
        case SeedType::SEED_TANGLEKELP:
            return Rect((this->mX), (this->mY), this->mWidth, this->mHeight);
        case SeedType::SEED_SPIKEWEED:
        case SeedType::SEED_SPIKEROCK:
            return AttackRectSpikeweed(*this);
        case SeedType::SEED_TORCHWOOD:
            return Rect((this->mX) + 50, (this->mY), 30, this->mHeight);
        case SeedType::SEED_GLOOMSHROOM:
            return Rect((this->mX) - 80, (this->mY) - 80, 240, 240);
        case SeedType::SEED_CATTAIL:
            return Rect(-BOARD_WIDTH, -BOARD_HEIGHT, BOARD_WIDTH * 2, BOARD_HEIGHT * 2);
        case SeedType::SEED_LEFTPEATER:
            return Rect(0, (this->mY), (this->mX), this->mHeight);
        default:
            return AttackRectDefault(*this);
        }
    }


    return aRect;
}

//0x4681E0
void Plant::PreloadPlantResources(SeedType theSeedType)
{
    const PlantDefinition& aPlantDef = GetPlantDefinition(theSeedType);
    if (aPlantDef.mReanimationType != ReanimationType::REANIM_NONE)
    {
        ReanimatorEnsureDefinitionLoaded(aPlantDef.mReanimationType, true);
    }

    // B 形态 -> 常量二维表 kPlantPreloadExtras（原 3 支种子等值链合并，仿
    // Zombie 域 kZombiePreloadExtras 范式）：行序 = SeedType 枚举序 0..52
    //（NUM 哨兵锚定），每行至多 2 个附加 reanim 定义，REANIM_NONE = 行尾
    // 哨兵/无 case。第 4 支 IsNocturnal 谓词（菇类集合）与前三支枚举集合
    // 不相交，异构特例表外保留（表后 if）。
    static constexpr ReanimationType kPlantPreloadExtras[(int)SeedType::NUM_SEED_TYPES][2] = {
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 0 SEED_PEASHOOTER（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 1 SEED_SUNFLOWER（无 case）
        { ReanimationType::REANIM_ZOMBIE_CHARRED, ReanimationType::REANIM_NONE },  // 2 SEED_CHERRYBOMB
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 3 SEED_WALLNUT（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 4 SEED_POTATOMINE（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 5 SEED_SNOWPEA（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 6 SEED_CHOMPER（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 7 SEED_REPEATER（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 8 SEED_PUFFSHROOM（夜行性，REANIM_SLEEPING 表外）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 9 SEED_SUNSHROOM（夜行性，REANIM_SLEEPING 表外）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 10 SEED_FUMESHROOM（夜行性，REANIM_SLEEPING 表外）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 11 SEED_GRAVEBUSTER（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 12 SEED_HYPNOSHROOM（夜行性，REANIM_SLEEPING 表外）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 13 SEED_SCAREDYSHROOM（夜行性，REANIM_SLEEPING 表外）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 14 SEED_ICESHROOM（夜行性，REANIM_SLEEPING 表外）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 15 SEED_DOOMSHROOM（夜行性，REANIM_SLEEPING 表外）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 16 SEED_LILYPAD（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 17 SEED_SQUASH（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 18 SEED_THREEPEATER（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 19 SEED_TANGLEKELP（无 case）
        { ReanimationType::REANIM_JALAPENO_FIRE, ReanimationType::REANIM_NONE },  // 20 SEED_JALAPENO
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 21 SEED_SPIKEWEED（无 case）
        { ReanimationType::REANIM_FIRE_PEA, ReanimationType::REANIM_JALAPENO_FIRE },  // 22 SEED_TORCHWOOD
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 23 SEED_TALLNUT（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 24 SEED_SEASHROOM（夜行性，REANIM_SLEEPING 表外）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 25 SEED_PLANTERN（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 26 SEED_CACTUS（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 27 SEED_BLOVER（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 28 SEED_SPLITPEA（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 29 SEED_STARFRUIT（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 30 SEED_PUMPKINSHELL（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 31 SEED_MAGNETSHROOM（夜行性，REANIM_SLEEPING 表外）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 32 SEED_CABBAGEPULT（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 33 SEED_FLOWERPOT（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 34 SEED_KERNELPULT（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 35 SEED_INSTANT_COFFEE（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 36 SEED_GARLIC（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 37 SEED_UMBRELLA（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 38 SEED_MARIGOLD（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 39 SEED_MELONPULT（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 40 SEED_GATLINGPEA（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 41 SEED_TWINSUNFLOWER（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 42 SEED_GLOOMSHROOM（夜行性，REANIM_SLEEPING 表外）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 43 SEED_CATTAIL（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 44 SEED_WINTERMELON（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 45 SEED_GOLD_MAGNET（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 46 SEED_SPIKEROCK（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 47 SEED_COBCANNON（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 48 SEED_IMITATER（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 49 SEED_EXPLODE_O_NUT（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 50 SEED_GIANT_WALLNUT（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 51 SEED_SPROUT（无 case）
        { ReanimationType::REANIM_NONE, ReanimationType::REANIM_NONE },  // 52 SEED_LEFTPEATER（无 case）
    };
    static_assert(sizeof(kPlantPreloadExtras) / sizeof(kPlantPreloadExtras[0]) ==
        (int)SeedType::NUM_SEED_TYPES, "kPlantPreloadExtras 槽位须与 SeedType 枚举同步");
    static_assert(kPlantPreloadExtras[(int)SeedType::SEED_CHERRYBOMB][0] == ReanimationType::REANIM_ZOMBIE_CHARRED &&
        kPlantPreloadExtras[(int)SeedType::SEED_JALAPENO][0] == ReanimationType::REANIM_JALAPENO_FIRE &&
        kPlantPreloadExtras[(int)SeedType::SEED_TORCHWOOD][0] == ReanimationType::REANIM_FIRE_PEA &&
        kPlantPreloadExtras[(int)SeedType::SEED_TORCHWOOD][1] == ReanimationType::REANIM_JALAPENO_FIRE &&
        kPlantPreloadExtras[(int)SeedType::SEED_PEASHOOTER][0] == ReanimationType::REANIM_NONE,
        "kPlantPreloadExtras 关键槽位锚点错位");

    const unsigned aSeedIndex = static_cast<unsigned>(theSeedType);
    if (aSeedIndex < (int)SeedType::NUM_SEED_TYPES)
    {
        for (ReanimationType anExtra : kPlantPreloadExtras[aSeedIndex])
        {
            if (anExtra != ReanimationType::REANIM_NONE)
            {
                ReanimatorEnsureDefinitionLoaded(anExtra, true);
            }
        }
    }

    // 表外特例：IsNocturnal 谓词支（菇类集合，非种子等值键，集合与表支不相交）
    if (Plant::IsNocturnal(theSeedType))
    {
        ReanimatorEnsureDefinitionLoaded(ReanimationType::REANIM_SLEEPING, true);
    }
}

//0x468280
void Plant::PlayIdleAnim(std::int64_t ownerNowNs, float theRate)
{
    Reanimation* aBodyReanim = gLawnApp->ReanimationTryToGet(mBodyReanimID);

    if (aBodyReanim)
    {
        PlayBodyReanim(ownerNowNs, ReanimActions::Common::anim_idle(aBodyReanim->mReanimationType), ReanimLoopType::REANIM_LOOP, 200ms, theRate);
        if (gLawnApp->IsIZombieLevel())
        {
            aBodyReanim->ApplyRate(0.0f);
        }
    }
}
