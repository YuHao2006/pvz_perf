#include "Sexy.TodLib/generated/ReanimSprites.h"
#include "Sexy.TodLib/generated/SceneAtlasData.h"
#include "Sexy.TodLib/TodParticle.h"
#include "Sexy.TodLib/generated/ParticleEmitters.h"
#include "Pickup.h"
#include "LandscapeHud.h"
#include "Sexy.TodLib/ReanimClock.h"
#include "Board.h"
#include "Cutscene.h"
#include "ZenGarden.h"
#include "Challenge.h"
#include "LawnApp.h"
#include "graphics/DDInterface.h"
#include "graphics/AtlasDraw.h"
#include "graphics/RenderInterface.h"
#include "SeedPacket.h"
#include "CursorObject.h"
#include "Resources.h"
#include "MessageWidget.h"
#include "GameConstants.h"
#include "System/PlayerInfo.h"
#include "Sexy.TodLib/TodFoley.h"
#include "Sexy.TodLib/TodDebug.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/Attachment.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "Widget/AchievementsWidget.h"
#include <array>
#include <algorithm>
#include <cmath>

// 礼物植物候选表：各背景礼盒开出的盆栽种子（原版五连 else-if 各内联一张数组）。
// 未列背景（Boss/蘑菇园/温室/水族箱/树智慧）为 nullptr 行——走禅意花园随机
// （等价原 else）。改版加背景：枚举尾加值 + 此表加行（static_assert 锚尾）。
namespace
{
constexpr SeedType kPresentSeedsDay[] = {
    SeedType::SEED_PEASHOOTER, SeedType::SEED_SUNFLOWER, SeedType::SEED_CHERRYBOMB, SeedType::SEED_WALLNUT,
    SeedType::SEED_REPEATER, SeedType::SEED_POTATOMINE, SeedType::SEED_SNOWPEA, SeedType::SEED_CHOMPER };
constexpr SeedType kPresentSeedsNight[] = {
    SeedType::SEED_PUFFSHROOM, SeedType::SEED_SUNSHROOM, SeedType::SEED_FUMESHROOM, SeedType::SEED_GRAVEBUSTER,
    SeedType::SEED_HYPNOSHROOM, SeedType::SEED_SCAREDYSHROOM, SeedType::SEED_ICESHROOM, SeedType::SEED_DOOMSHROOM };
constexpr SeedType kPresentSeedsPool[] = {
    SeedType::SEED_LILYPAD, SeedType::SEED_SQUASH, SeedType::SEED_THREEPEATER, SeedType::SEED_TANGLEKELP,
    SeedType::SEED_JALAPENO, SeedType::SEED_SPIKEWEED, SeedType::SEED_TORCHWOOD, SeedType::SEED_TALLNUT };
constexpr SeedType kPresentSeedsFog[] = {
    SeedType::SEED_SEASHROOM, SeedType::SEED_PLANTERN, SeedType::SEED_CACTUS, SeedType::SEED_BLOVER,
    SeedType::SEED_SPLITPEA, SeedType::SEED_STARFRUIT, SeedType::SEED_PUMPKINSHELL, SeedType::SEED_MAGNETSHROOM };
constexpr SeedType kPresentSeedsRoof[] = {
    SeedType::SEED_CABBAGEPULT, SeedType::SEED_KERNELPULT, SeedType::SEED_INSTANT_COFFEE,
    SeedType::SEED_GARLIC, SeedType::SEED_UMBRELLA, SeedType::SEED_MELONPULT };

constexpr struct
{
    const SeedType* mSeedList;
    int mCount;
} kPresentSeeds[] = {
    /* BACKGROUND_1_DAY           */ { kPresentSeedsDay,   LENGTH(kPresentSeedsDay) },
    /* BACKGROUND_2_NIGHT         */ { kPresentSeedsNight, LENGTH(kPresentSeedsNight) },
    /* BACKGROUND_3_POOL          */ { kPresentSeedsPool,  LENGTH(kPresentSeedsPool) },
    /* BACKGROUND_4_FOG           */ { kPresentSeedsFog,   LENGTH(kPresentSeedsFog) },
    /* BACKGROUND_5_ROOF          */ { kPresentSeedsRoof,  LENGTH(kPresentSeedsRoof) },
    /* BACKGROUND_6_BOSS          */ { nullptr, 0 },
    /* BACKGROUND_MUSHROOM_GARDEN */ { nullptr, 0 },
    /* BACKGROUND_GREENHOUSE      */ { nullptr, 0 },
    /* BACKGROUND_ZOMBIQUARIUM    */ { nullptr, 0 },
    /* BACKGROUND_TREEOFWISDOM    */ { nullptr, 0 },
};
static_assert(sizeof(kPresentSeeds) / sizeof(kPresentSeeds[0]) == (int)BackgroundType::BACKGROUND_TREEOFWISDOM + 1,
    "礼物种子槽位须与 BackgroundType 枚举尾同步");
}  // namespace

Pickup::Pickup() : GameObjectPosition{gLawnApp, gLawnApp->mBoard, 0, 0}
{
}

Pickup::Pickup(Board& board) : GameObjectPosition{board.mApp, &board, 0, 0}
{
}

PottedPlant* Pickup::GiftPlant() const
{
    return HasGift(mType) && mBoard ? mBoard->mGiftPlants.DataArrayTryToGet(mGiftID) : nullptr;
}

void Pickup::ResetTypeState(PickupType type)
{
    if (HasGift(mType))
    {
        if (mBoard)
            mBoard->mGiftPlants.DataArrayFree(mGiftID);
        mType = PICKUP_NONE;
    }
    if (HasGift(type))
    {
        if (!mBoard)
            throw std::length_error("No free garden gift slot");
        auto& pool = mBoard->mGiftPlants;
        mGiftID = pool.DataArrayAlloc();
        if (mGiftID == pool.InvalidID)
            throw std::length_error("No free garden gift slot");
    }
    else if (type == PICKUP_USABLE_SEED_PACKET)
        mCard = {SEED_NONE, 0};
    else
        mOrigin = {};
    mType = type;
}

Pickup::~Pickup()
{
	ResetTypeState(PICKUP_NONE);
	AttachmentDie(mAttachmentID);
}


//0x42FF60
void Pickup::PickupInitialize(int theX, int theY, PickupType thePickupType, PickupMotion thePickupMotion)
{
	mX = theX;
	mY = theY;
	ResetTypeState(thePickupType);
	mCollectionDistance = 0.0f;

	mWidth = 60;
	mHeight = 60;
	mDisappearStartTimeNs = INT64_MAX;
	mIsBeingCollected = false;
	mFadeEndTimeNs = 0;
	mPickupMotion = thePickupMotion;
	mBirthTimeNs = mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs;
	mAttachmentID = AttachmentID::ATTACHMENTID_NULL;
	mDrawPhase = PickupDrawPhase::Bank;
    mScale = 1.0f;
	mNeedsBouncyArrow = PickupGetsBouncyArrow();
	mHasBouncyArrow = false;
	mHitGround = false;
    // Preserve the two legacy draws without constructing a discarded PottedPlant.
    RandRangeInt(PottedPlant::FACING_RIGHT, PottedPlant::FACING_LEFT);
    RandRangeInt(3, 5);

    if (IsSun())
    {
        float aPosX = mWidth * 0.5f;
        float aPosY = mHeight * 0.5f;
        Reanimation* aSunReanim = mApp->NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_SUN, (mBoard ? static_cast<std::int64_t>(mBoard->mLevelTimeNs) : mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs));
        aSunReanim->mOverlayMatrix.m02 = mX + aPosX;
        aSunReanim->mOverlayMatrix.m12 = mY + aPosY;
        aSunReanim->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
        aSunReanim->ApplyRate(6.0f);
        AttachReanim(mAttachmentID, aSunReanim, aPosX, aPosY, 1);
    }
    else if (mType == PickupType::PICKUP_SILVER)
    {
        mX -= 10.0f;
        mY -= 8.0f;

        float aPosX = 9.0f;
        float aPosY = 9.0f;
        Reanimation* aCoinReanim = mApp->NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_COIN_SILVER, (mBoard ? static_cast<std::int64_t>(mBoard->mLevelTimeNs) : mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs));
        aCoinReanim->mOverlayMatrix.m02 = mX + aPosX;
        aCoinReanim->mOverlayMatrix.m12 = mY + aPosY;
        aCoinReanim->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
        aCoinReanim->SeekRatio(RandRangeFloat(0.0f, 0.99f));
        aCoinReanim->ApplyRate(aCoinReanim->mAnimRate * RandRangeFloat(0.6f, 1.0f));
        AttachReanim(mAttachmentID, aCoinReanim, aPosX, aPosY, mNeedsBouncyArrow ? 2 : 1);
    }
    else if (mType == PickupType::PICKUP_GOLD)
    {
        mX -= 10.0f;
        mY -= 8.0f;

        float aPosX = 9.0f;
        float aPosY = 9.0f;
        Reanimation* aCoinReanim = mApp->NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_COIN_GOLD, (mBoard ? static_cast<std::int64_t>(mBoard->mLevelTimeNs) : mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs));
        aCoinReanim->mOverlayMatrix.m02 = mX + aPosX;
        aCoinReanim->mOverlayMatrix.m12 = mY + aPosY;
        aCoinReanim->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
        aCoinReanim->SeekRatio(RandRangeFloat(0.0f, 0.99f));
        aCoinReanim->ApplyRate(aCoinReanim->mAnimRate * RandRangeFloat(0.6f, 1.0f));
        AttachReanim(mAttachmentID, aCoinReanim, aPosX, aPosY, mNeedsBouncyArrow ? 2 : 1);
    }
    else if (mType == PickupType::PICKUP_DIAMOND)
    {
        mX -= 15.0f;
        mY -= 15.0f;

        float aPosX = -3.0f;
        float aPosY = 4.0f;
        Reanimation* aCoinReanim = mApp->NewReanimationPtr(0.0f, 0.0f, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_DIAMOND, (mBoard ? static_cast<std::int64_t>(mBoard->mLevelTimeNs) : mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs));
        aCoinReanim->mOverlayMatrix.m02 = mX + aPosX;
        aCoinReanim->mOverlayMatrix.m12 = mY + aPosY;
        aCoinReanim->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
        aCoinReanim->SeekRatio(RandRangeFloat(0.0f, 0.99f));
        aCoinReanim->ApplyRate(RandRangeFloat(50.0f, 80.0f));
        AttachReanim(mAttachmentID, aCoinReanim, aPosX, aPosY, 1);
    }

    if (mApp->IsStormyNightLevel())
    {
        mDrawPhase = PickupDrawPhase::AboveUi;
    }

    // B 形态 -> 常量表 kPickupSizeRows（原 15 支链合并；行序 = PickupType 枚举序
    // 0..27，count_last=末值 PRESENT_SURVIVAL_MODE 锚定）。零尺寸槽 = 原链
    // 不匹配（无 default 体）。PRESENT_PLANT/AWARD_PRESENT 原链只取 W/H 不改
    // draw phase（mSetPhase=false），礼物内容挑选特例保留在表外。
    static constexpr struct { std::uint16_t mWidth; std::uint16_t mHeight; PickupDrawPhase mDrawPhase; bool mSetPhase; } kPickupSizeRows[] = {
        {   0,   0, PickupDrawPhase::AboveUi, false },  // 0 PICKUP_NONE（原链不匹配）
        {   0,   0, PickupDrawPhase::AboveUi, false },  // 1 PICKUP_SILVER（原链不匹配）
        {   0,   0, PickupDrawPhase::AboveUi, false },  // 2 PICKUP_GOLD（原链不匹配）
        {   0,   0, PickupDrawPhase::AboveUi, false },  // 3 PICKUP_DIAMOND（原链不匹配）
        {   0,   0, PickupDrawPhase::AboveUi, false },  // 4 PICKUP_SUN（原链不匹配）
        {   0,   0, PickupDrawPhase::AboveUi, false },  // 5 PICKUP_SMALLSUN（原链不匹配）
        {   0,   0, PickupDrawPhase::AboveUi, false },  // 6 PICKUP_LARGESUN（原链不匹配）
        {  50,  70, PickupDrawPhase::AboveUi, true  },  // 7 PICKUP_FINAL_SEED_PACKET
        {  83,  63, PickupDrawPhase::AboveUi, true  },  // 8 PICKUP_TROPHY
        {  80,  80, PickupDrawPhase::AboveUi, true  },  // 9 PICKUP_SHOVEL
        {  80,  80, PickupDrawPhase::AboveUi, true  },  // 10 PICKUP_ALMANAC
        {  80,  80, PickupDrawPhase::AboveUi, true  },  // 11 PICKUP_CARKEYS
        {  80, 101, PickupDrawPhase::AboveUi, true  },  // 12 PICKUP_VASE
        {  80,  80, PickupDrawPhase::AboveUi, true  },  // 13 PICKUP_WATERING_CAN
        {  80,  80, PickupDrawPhase::AboveUi, true  },  // 14 PICKUP_TACO
        {  78,  52, PickupDrawPhase::AboveUi, true  },  // 15 PICKUP_NOTE
        {  50,  70, PickupDrawPhase::FieldCard, true  },  // 16 PICKUP_USABLE_SEED_PACKET
        {  80,  80, PickupDrawPhase::AboveUi, false },  // 17 PICKUP_PRESENT_PLANT（不改绘制阶段）
        {  91,  78, PickupDrawPhase::AboveUi, true  },  // 18 PICKUP_AWARD_MONEY_BAG
        {  80,  80, PickupDrawPhase::AboveUi, false },  // 19 PICKUP_AWARD_PRESENT（不改绘制阶段）
        {  91,  78, PickupDrawPhase::AboveUi, true  },  // 20 PICKUP_AWARD_BAG_DIAMOND（共体）
        { 157, 269, PickupDrawPhase::AboveUi, true  },  // 21 PICKUP_AWARD_SILVER_SUNFLOWER
        { 157, 269, PickupDrawPhase::AboveUi, true  },  // 22 PICKUP_AWARD_GOLD_SUNFLOWER（共体）
        {  57,  66, PickupDrawPhase::AboveUi, true  },  // 23 PICKUP_CHOCOLATE
        {  57,  66, PickupDrawPhase::AboveUi, true  },  // 24 PICKUP_AWARD_CHOCOLATE（共体）
        {  80,  80, PickupDrawPhase::AboveUi, true  },  // 25 PICKUP_PRESENT_MINIGAMES
        {  80,  80, PickupDrawPhase::AboveUi, true  },  // 26 PICKUP_PRESENT_PUZZLE_MODE
        {  80,  80, PickupDrawPhase::AboveUi, true  },  // 27 PICKUP_PRESENT_SURVIVAL_MODE
    };
    static_assert(sizeof(kPickupSizeRows) / sizeof(kPickupSizeRows[0]) == (int)PickupType::PICKUP_PRESENT_SURVIVAL_MODE + 1,
        "kPickupSizeRows 槽位须与 PickupType 枚举同步");

    if ((unsigned)mType < sizeof(kPickupSizeRows) / sizeof(kPickupSizeRows[0]) && kPickupSizeRows[(int)mType].mWidth != 0)
    {
        const auto& aRow = kPickupSizeRows[(int)mType];
        mWidth = aRow.mWidth;
        mHeight = aRow.mHeight;
        if (aRow.mSetPhase)
        {
            mDrawPhase = aRow.mDrawPhase;
        }
    }

    // 表外特例：礼物内容挑选（原 PICKUP_PRESENT_PLANT/PICKUP_AWARD_PRESENT 分支体）
    if (HasGift(mType))
    {
        TOD_ASSERT(mBoard);

        if (mApp->IsSurvivalEndless(mApp->mGameMode) || mApp->IsEndlessIZombie(mApp->mGameMode) || mApp->IsEndlessScaryPotter(mApp->mGameMode))
        {
            SeedType aSeedType = mApp->mZenGarden->PickRandomSeedType();
            GiftPlant()->InitializePottedPlant(aSeedType);
        }
        else
        {
            // 背景直下标礼物候选表；未列背景走禅意花园随机（等价原 else 链）
            const int aBackground = (int)mBoard->mBackground;
            if ((unsigned)aBackground < (unsigned)(sizeof(kPresentSeeds) / sizeof(kPresentSeeds[0])) &&
                kPresentSeeds[aBackground].mSeedList != nullptr)
            {
                GiftPlant()->InitializePottedPlant(
                    TodPickFromList(kPresentSeeds[aBackground].mSeedList, kPresentSeeds[aBackground].mCount));
            }
            else
            {
                SeedType aSeedType = mApp->mZenGarden->PickRandomSeedType();
                GiftPlant()->InitializePottedPlant(aSeedType);
            }
        }
    }

    switch (mPickupMotion)
    {
    case PickupMotion::PICKUP_MOTION_FROM_SKY: {
        mVelY = 0.67f;
        mVelX = 0.0f;
        mGroundY = Rand(250) + 300;
        break;
    }
    case PickupMotion::PICKUP_MOTION_FROM_SKY_SLOW: {
        mVelY = 0.33f;
        mVelX = 0.0f;
        mGroundY = Rand(250) + 300;
        break;
    }
    case PickupMotion::PICKUP_MOTION_FROM_PLANT: {
        mVelY = -1.7f - RandRangeFloat(0.0f, 1.7f);
        mVelX = -0.4f + RandRangeFloat(0.0f, 0.8f);
        mGroundY = mY + 15 + Rand(20);
        mScale = 0.4f;
        break;
    }
    case PickupMotion::PICKUP_MOTION_TOSS: {
        mVelY = -3.0f - RandRangeFloat(0.0f, 2.0f);
        mVelX = -0.5f + RandRangeFloat(0.0f, 1.0f);
        mGroundY = mY + 45 + Rand(20);
        if (mGroundY > 521)
        {
            mGroundY = 521;
        }
        if (mGroundY < 80)
        {
            mGroundY = 80;
        }
        if (mType == PickupType::PICKUP_AWARD_SILVER_SUNFLOWER || mType == PickupType::PICKUP_AWARD_GOLD_SUNFLOWER)
        {
            mY -= 100.0f;
            mGroundY = mY + 45.0f;
            if (mGroundY > 400)
            {
                mGroundY = 400;
            }
        }
        if (mType == PickupType::PICKUP_FINAL_SEED_PACKET || mType == PickupType::PICKUP_USABLE_SEED_PACKET || mType == PickupType::PICKUP_TROPHY ||
            mType == PickupType::PICKUP_SHOVEL || mType == PickupType::PICKUP_CARKEYS || mType == PickupType::PICKUP_ALMANAC ||
            mType == PickupType::PICKUP_VASE || mType == PickupType::PICKUP_WATERING_CAN || mType == PickupType::PICKUP_TACO ||
            mType == PickupType::PICKUP_NOTE)
        {
            mGroundY -= 30;
        }
        break;
    }
    case PickupMotion::PICKUP_MOTION_LAWNMOWER_COIN: {
        mVelY = 0.0f;
        mVelX = 0.0f;
        mGroundY = 600;
        Collect();
        break;
    }
    case PickupMotion::PICKUP_MOTION_FROM_PRESENT: {
        mVelY = 0.0f;
        mVelX = 0.0f;
        mGroundY = 600;
        mDrawPhase = PickupDrawPhase::RewardSpread;
        break;
    }
    case PickupMotion::PICKUP_MOTION_FROM_BOSS: {
        mVelY = -5.0f;
        mVelX = -3.0f;
        mX = 750.0f;
        mY = mType == PickupType::PICKUP_AWARD_SILVER_SUNFLOWER ? 130.0f : 245.0f;
        mGroundY = mY + 40;
        break;
    }
    default:
        TOD_ASSERT(false);
        break;
    }
    float aScale;
    if (mType == PickupType::PICKUP_SMALLSUN)
    {
        aScale = 0.5f;
    }
    else if (mType == PickupType::PICKUP_LARGESUN)
    {
        aScale = 2.0f;
    }
    else
    {
        aScale = 1.0f;
    }
    mScale *= aScale;

    if (mPickupMotion != PickupMotion::PICKUP_MOTION_FROM_PRESENT)
    {
        PlayLaunchSound();
    }
}

bool Pickup::IsMoney(PickupType theType)
{
    // 这个函数原本是完全没有的，但是由于在 Board 中涉及到，并且感觉能在需要添加新钱币种类的时候提供方便，所以就留下来了
    return theType == PickupType::PICKUP_SILVER || theType == PickupType::PICKUP_GOLD || theType == PickupType::PICKUP_DIAMOND;
}

//0x430970
bool Pickup::IsMoney()
{
    return IsMoney(mType);
}

//0x430990
bool Pickup::IsSun()
{
    return mType == PickupType::PICKUP_SUN || mType == PickupType::PICKUP_SMALLSUN || mType == PickupType::PICKUP_LARGESUN;
}

//0x4309B0
bool Pickup::IsPresentWithAdvice()
{
    return mType == PickupType::PICKUP_PRESENT_MINIGAMES || mType == PickupType::PICKUP_PRESENT_PUZZLE_MODE || mType == PickupType::PICKUP_PRESENT_SURVIVAL_MODE;
}

//0x4309D0
// GOTY @Patoke: 0x4336C0
void Pickup::ScorePickup()
{
    Die();

    if (IsSun())
    {
        int aSunValue = GetSunValue();
        mBoard->AddSunMoney(aSunValue);
    }
    else if (IsMoney())
    {
        int aCoinValue = Pickup::GetCoinValue(mType);
        mApp->mPlayerInfo->AddCoins(aCoinValue);
        if (mBoard)
        {
            mBoard->mCoinsCollected += aCoinValue;

            // @Patoke: implemented
            if (mType == PickupType::PICKUP_SILVER || mType == PickupType::PICKUP_GOLD) {
                mBoard->mLevelCoinsCollected++;
                if (mBoard->mLevelCoinsCollected == 30 && mApp->mPlayerInfo->mCoins != 0)
                    ReportAchievement::GiveAchievement(mApp, PennyPincher, true);
            }
        }
    }

    if (mType == PickupType::PICKUP_DIAMOND && mBoard)
    {
        mBoard->mDiamondsCollected++;
    }
}

bool Pickup::UpdateFade()
{
    const auto nowNs=mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs;
    if (mApp->IsEndlessIZombie(mApp->mGameMode) || mApp->IsEndlessScaryPotter(mApp->mGameMode) || mType == PickupType::PICKUP_NOTE || !IsLevelAward())
    {
        if (nowNs >= mFadeEndTimeNs)
        {
            Die();
            return false;
        }
    }
    else if(mFadeEndTimeNs!=0)
        mFadeEndTimeNs=ReanimClock::Add(mFadeEndTimeNs,static_cast<std::int64_t>(Sexy::gUpdateIntervalNs));
    return true;
}

//0x430AC0
void Pickup::UpdateFall()
{
    const auto nowNs=mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs;
    if (Sexy::gUpdateIntervalNs == 0) return;
    bool disappearActive=false;
    if (mPickupMotion == PickupMotion::PICKUP_MOTION_FROM_PRESENT)
    {
        mX += Sexy::UpdateDelta(mVelX);
        mY += Sexy::UpdateDelta(mVelY);
        const float decay = std::max(0.0f, 1.0f - Sexy::UpdateDelta(0.05f));
        mVelX *= decay;
        mVelY *= decay;
        if (ReanimClock::Subtract(nowNs,mBirthTimeNs) >= 800'000'000)
        {
            Collect();
        }
    }
    else if (mY + Sexy::UpdateDelta(mVelY) < mGroundY)
    {
        mY += Sexy::UpdateDelta(mVelY);
        if (mPickupMotion == PickupMotion::PICKUP_MOTION_FROM_PLANT)
        {
            mVelY += Sexy::UpdateDelta(0.09f);
        }
        else if (mPickupMotion == PickupMotion::PICKUP_MOTION_TOSS || mPickupMotion == PickupMotion::PICKUP_MOTION_FROM_BOSS)
        {
            mVelY += Sexy::UpdateDelta(0.15f);
        }

        mX += Sexy::UpdateDelta(mVelX);
        if (mX > BOARD_WIDTH - mWidth && mPickupMotion != PickupMotion::PICKUP_MOTION_FROM_BOSS)
        {
            mX = BOARD_WIDTH - mWidth;
            mVelX = -0.4f - RandRangeFloat(0.0f, 0.4f);
        }
        else if (mX < 0.0f)
        {
            mX = 0.0f;
            mVelX = 0.4f + RandRangeFloat(0.0f, 0.4f);
        }
    }
    else
    {
        if (mNeedsBouncyArrow && !mHasBouncyArrow)
        {
            float aParticleOffsetX = mWidth / 2;
            float aParticleOffsetY = mHeight / 2 - 60;

            // B 形态 -> 常量表 kPickupArrowOffsets（原 5 支链合并；行序 = PickupType
            // 枚举序 0..27，count_last=末值 PRESENT_SURVIVAL_MODE 锚定）。IsMoney()/
            // IsPresentWithAdvice() 谓词槽位与字面 mType 槽位互不重叠，{0,0} 槽 =
            // 原链不匹配（不修正）。
            static constexpr struct { float mOffX; float mOffY; } kPickupArrowOffsets[] = {
                {  0.0f,   0.0f },  // 0 PICKUP_NONE（原链不匹配）
                { 12.0f,  21.0f },  // 1 PICKUP_SILVER（原 IsMoney 支）
                { 12.0f,  21.0f },  // 2 PICKUP_GOLD（原 IsMoney 支）
                { 12.0f,  21.0f },  // 3 PICKUP_DIAMOND（原 IsMoney 支）
                {  0.0f,   0.0f },  // 4 PICKUP_SUN（原链不匹配）
                {  0.0f,   0.0f },  // 5 PICKUP_SMALLSUN（原链不匹配）
                {  0.0f,   0.0f },  // 6 PICKUP_LARGESUN（原链不匹配）
                {  0.0f,   0.0f },  // 7 PICKUP_FINAL_SEED_PACKET（原链不匹配）
                {  2.0f,   0.0f },  // 8 PICKUP_TROPHY
                {  0.0f,   0.0f },  // 9 PICKUP_SHOVEL（原链不匹配）
                {  0.0f,   0.0f },  // 10 PICKUP_ALMANAC（原链不匹配）
                {  0.0f,   0.0f },  // 11 PICKUP_CARKEYS（原链不匹配）
                {  0.0f,   0.0f },  // 12 PICKUP_VASE（原链不匹配）
                {  0.0f,   0.0f },  // 13 PICKUP_WATERING_CAN（原链不匹配）
                {  0.0f,   0.0f },  // 14 PICKUP_TACO（原链不匹配）
                {  0.0f,   0.0f },  // 15 PICKUP_NOTE（原链不匹配）
                {  0.0f,   0.0f },  // 16 PICKUP_USABLE_SEED_PACKET（原链不匹配）
                {  0.0f,   0.0f },  // 17 PICKUP_PRESENT_PLANT（原链不匹配）
                {  2.0f,  -2.0f },  // 18 PICKUP_AWARD_MONEY_BAG
                {  0.0f, -20.0f },  // 19 PICKUP_AWARD_PRESENT
                {  2.0f,  -2.0f },  // 20 PICKUP_AWARD_BAG_DIAMOND（共体）
                { -6.0f, -40.0f },  // 21 PICKUP_AWARD_SILVER_SUNFLOWER
                { -6.0f, -40.0f },  // 22 PICKUP_AWARD_GOLD_SUNFLOWER（共体）
                {  0.0f,   0.0f },  // 23 PICKUP_CHOCOLATE（原链不匹配）
                {  0.0f,   0.0f },  // 24 PICKUP_AWARD_CHOCOLATE（原链不匹配）
                {  0.0f, -20.0f },  // 25 PICKUP_PRESENT_MINIGAMES（原 IsPresentWithAdvice 支）
                {  0.0f, -20.0f },  // 26 PICKUP_PRESENT_PUZZLE_MODE（共体）
                {  0.0f, -20.0f },  // 27 PICKUP_PRESENT_SURVIVAL_MODE（共体）
            };
            static_assert(sizeof(kPickupArrowOffsets) / sizeof(kPickupArrowOffsets[0]) == (int)PickupType::PICKUP_PRESENT_SURVIVAL_MODE + 1,
                "kPickupArrowOffsets 槽位须与 PickupType 枚举同步");

            if ((unsigned)mType < sizeof(kPickupArrowOffsets) / sizeof(kPickupArrowOffsets[0]))
            {
                aParticleOffsetX += kPickupArrowOffsets[(int)mType].mOffX;
                aParticleOffsetY += kPickupArrowOffsets[(int)mType].mOffY;
            }

            ParticleEffect aEffect;
            if (mType == PickupType::PICKUP_FINAL_SEED_PACKET)
            {
                aEffect = ParticleEffect::PARTICLE_SEED_PACKET;
            }
            else if (IsMoney())
            {
                aEffect = ParticleEffect::PARTICLE_COIN_PICKUP_ARROW;
            }
            else
            {
                aEffect = ParticleEffect::PARTICLE_AWARD_PICKUP_ARROW;
            }

            TodParticleCluster* aParticle = mApp->AddTodParticle(mX + aParticleOffsetX, mY + aParticleOffsetY, BoardDrawPlacement::BeforeBackdrop(), aEffect, (mBoard ? static_cast<std::int64_t>(mBoard->mLevelTimeNs) : mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs), 0, ParticleOwner::Object);
            AttachParticle(mAttachmentID, aParticle, aParticleOffsetX, aParticleOffsetY, 1);
            mHasBouncyArrow = true;
        }

        if (!mHitGround)
        {
            mHitGround = true;
            PlayGroundSound();
        }

        mY = mGroundY;
        mX = FloatRoundToInt(mX);


        if (mApp->mGameMode != GameMode::GAMEMODE_MINIGAME_LAST_STAND || mBoard == nullptr ||
            mBoard->mChallenge->mChallengeState == ChallengeState::STATECHALLENGE_LAST_STAND_ONSLAUGHT)
        {
            if (!IsLevelAward() && !IsPresentWithAdvice())
            {
                disappearActive=true;
                if(mDisappearStartTimeNs==INT64_MAX)
                    mDisappearStartTimeNs=ReanimClock::Subtract(nowNs,static_cast<std::int64_t>(Sexy::gUpdateIntervalNs));
                if (ReanimClock::Subtract(nowNs,mDisappearStartTimeNs) >= static_cast<std::int64_t>(GetDisappearTime())*10'000'000)
                {
                    mFadeEndTimeNs = ReanimClock::Add(nowNs,150'000'000);
                }
            }
        }
    }

    if (mPickupMotion == PickupMotion::PICKUP_MOTION_FROM_PLANT)
    {
        float aFinalScale = GetSunScale();
        if (mScale < aFinalScale)
        {
            mScale = std::min(aFinalScale, mScale + Sexy::UpdateDelta(0.02f));
        }
        else
        {
            mScale = aFinalScale;
        }
    }
    if(!disappearActive && mDisappearStartTimeNs!=INT64_MAX)
        mDisappearStartTimeNs=ReanimClock::Add(mDisappearStartTimeNs,static_cast<std::int64_t>(Sexy::gUpdateIntervalNs));

}

//0x430E40
// GOTY @Patoke: 0x433BD0
bool Pickup::UpdateCollected()
{
    const auto nowNs=mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs;
    if (Sexy::gUpdateIntervalNs == 0) return true;
    const bool disappearActive=mType==PickupType::PICKUP_AWARD_PRESENT || mType==PickupType::PICKUP_PRESENT_PLANT ||
        mType==PickupType::PICKUP_USABLE_SEED_PACKET || IsLevelAward();
    if(!disappearActive && mDisappearStartTimeNs!=INT64_MAX)
        mDisappearStartTimeNs=ReanimClock::Add(mDisappearStartTimeNs,static_cast<std::int64_t>(Sexy::gUpdateIntervalNs));
    int aDestX, aDestY;
    if (IsSun())
    {
        aDestX = 15;
        aDestY = 0;
        if (mBoard && mBoard->mLandscapeHud) {
            const auto sun=LandscapeHud::SunBounds(*mBoard);
            aDestX=sun.mX+15;aDestY=sun.mY;
        } else if(mBoard) {
            aDestX+=mApp->mScreenBounds.mX-mBoard->mX;
            aDestY-=mBoard->mY;
        }
    }
    else if (IsMoney())
    {
        aDestX = 39;
        aDestY = 558;

        if (mApp->GetDialog((int)Dialogs::DIALOG_STORE))
        {
            aDestX = 662;
            aDestY = 546;
        }
        else if (mApp->mGameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN || mApp->mCrazyDaveState != CrazyDaveState::CRAZY_DAVE_OFF)
        {
            aDestX = 442;
        }
    }
    else if (IsPresentWithAdvice())
    {
        aDestX = 35;
        aDestY = 487;
    }
    else if(mType == PickupType::PICKUP_AWARD_PRESENT || mType == PickupType::PICKUP_PRESENT_PLANT)
    {
        if(mDisappearStartTimeNs==INT64_MAX)
            mDisappearStartTimeNs=ReanimClock::Subtract(nowNs,static_cast<std::int64_t>(Sexy::gUpdateIntervalNs));
        if (ReanimClock::Subtract(nowNs,mDisappearStartTimeNs) >= 2'000'000'000)
        {
            mFadeEndTimeNs = ReanimClock::Add(nowNs,150'000'000);
        }

        return true;
    }
    else if (!IsLevelAward())
    {
        if (mType == PickupType::PICKUP_USABLE_SEED_PACKET)
        {
            if(mDisappearStartTimeNs==INT64_MAX)
            mDisappearStartTimeNs=ReanimClock::Subtract(nowNs,static_cast<std::int64_t>(Sexy::gUpdateIntervalNs));
        }

        return true;
    }
    else
    {
        aDestX = 400 - mWidth / 2;
        aDestY = 200 - mHeight / 2;
        if(mDisappearStartTimeNs==INT64_MAX)
            mDisappearStartTimeNs=ReanimClock::Subtract(nowNs,static_cast<std::int64_t>(Sexy::gUpdateIntervalNs));
    }

    if (IsLevelAward())
    {
        mScale = TodAnimateCurveNs(0, 4'000'000'000LL, ReanimClock::Subtract(nowNs,mDisappearStartTimeNs),
            1.01f, 2.0f, Curves::EaseInOut);
        mX = TodAnimateCurveNs(0, 3'500'000'000LL, ReanimClock::Subtract(nowNs,mDisappearStartTimeNs),
            mOrigin.x, static_cast<float>(aDestX), Curves::EaseOut);
        mY = TodAnimateCurveNs(0, 3'500'000'000LL, ReanimClock::Subtract(nowNs,mDisappearStartTimeNs),
            mOrigin.y, static_cast<float>(aDestY), Curves::EaseOut);
        return true;
    }

    const float deltaX = static_cast<float>(aDestX) - mX;
    const float deltaY = static_cast<float>(aDestY) - mY;
    mCollectionDistance = std::sqrt(deltaX * deltaX + deltaY * deltaY);
    // The original pursuit step reaches its destination after 21 legacy
    // intervals. A longer actual interval must stop there: extrapolating past
    // it reverses the error, and intervals >= twice that duration never
    // converge. Keep the ordinary-step arithmetic and scoring order intact.
    if (Sexy::gUpdateIntervalNs >= 210'000'000ULL)
    {
        mX = static_cast<float>(aDestX);
        mY = static_cast<float>(aDestY);
        mCollectionDistance = 0.0f;
    }
    else
    {
        mX += Sexy::UpdateDelta(deltaX / 21.0f);
        mY += Sexy::UpdateDelta(deltaY / 21.0f);
    }

    if (IsPresentWithAdvice())
    {
        if (mCollectionDistance < 15.0f)
        {
            if (!mBoard->mHelpDisplayed[(int)AdviceType::ADVICE_UNLOCKED_MODE])
            {
                if (mType == PickupType::PICKUP_PRESENT_MINIGAMES)
                {
                    // 注：此处的 theMessageStyle 参数，原版中为 MESSAGE_STYLE_HINT_TALL_UNLOCKMESSAGE，内测版中为 MESSAGE_STYLE_HINT_TALL_8SECONDS
                    mBoard->DisplayAdvice(gStr.UNLOCKED_MINIGAMES, MessageStyle::MESSAGE_STYLE_HINT_TALL_UNLOCKMESSAGE, AdviceType::ADVICE_UNLOCKED_MODE);
                }
                else if (mType == PickupType::PICKUP_PRESENT_PUZZLE_MODE)
                {
                    mBoard->DisplayAdvice(gStr.UNLOCKED_PUZZLE_MODE, MessageStyle::MESSAGE_STYLE_HINT_TALL_UNLOCKMESSAGE, AdviceType::ADVICE_UNLOCKED_MODE);
                }
                else { // @Patoke: add case
                    mBoard->DisplayAdvice(gStr.UNLOCKED_SURVIVAL_MODE, MessageStyle::MESSAGE_STYLE_HINT_TALL_UNLOCKMESSAGE, AdviceType::ADVICE_UNLOCKED_MODE);
                }
            }
            else if (mBoard->mHelpIndex != AdviceType::ADVICE_UNLOCKED_MODE || !mBoard->mAdvice->IsBeingDisplayed())
            {
                Die();
                return false;
            }
        }
    }
    else
    {
        float aScoringDistance = 8.0f;
        if (IsMoney())
        {
            aScoringDistance = 12.0f;
        }

        const bool scored = mCollectionDistance < aScoringDistance;
        if (scored)
            ScorePickup();

        mScale = ClampFloat(mCollectionDistance * 0.05f, 0.5f, 1.0f);
        mScale *= GetSunScale();
        return !scored;
    }
    return true;
}

// Direct tint changes leave positions alone. During an update, resolve each
// surviving child once for both its position and appearance.
static void ApplyPickupAttachments(EffectSystem& effects, const AttachEffect& attachment,
    float scale, const Color& color, const SexyVector2* origin)
{
    for (int i = 0; i < attachment.mNumEffects; ++i)
    {
        const auto& effect = attachment.EffectAt(i);
        const auto position = origin ? effect.mOffset * (*origin) : SexyVector2{};
        if (effect.mEffectType == EFFECT_REANIM)
        {
            auto* animation = effects.mReanimationHolder->mReanimations.DataArrayTryToGet(effect.mEffectID);
            if (!animation)
                continue;
            if (origin)
            {
                animation->mOverlayMatrix.m02 = position.x;
                animation->mOverlayMatrix.m12 = position.y;
            }
            animation->mColorOverride = color;
            animation->mOverlayMatrix.m00 = scale;
            animation->mOverlayMatrix.m11 = scale;
        }
        else if (effect.mEffectType == EFFECT_PARTICLE)
        {
            auto* group = effects.mParticleHolder->FindCluster(effect.mEffectID);
            if (!group)
                continue;
            const auto emitters = group->Emitters();
            for (auto& emitter : emitters)
            {
                if (origin)
                    emitter.SystemMove(position.x, position.y);
                emitter.mScaleOverride = scale;
            }

            // The arrow inherits tint. Glows and the light burst on collection keep their own colors.
            constexpr int cardArrow = ParticleEmitters::SeedPacket::unnamed.slot;
            constexpr int rewardArrow = ParticleEmitters::AwardPickupArrow::unnamed.slot;
            constexpr int coinArrow = ParticleEmitters::CoinPickupArrow::unnamed.slot;
            int arrowSlot;
            switch (group->mEffectType)
            {
            case PARTICLE_SEED_PACKET:        arrowSlot = cardArrow; break;
            case PARTICLE_AWARD_PICKUP_ARROW: arrowSlot = rewardArrow; break;
            case PARTICLE_COIN_PICKUP_ARROW:  arrowSlot = coinArrow; break;
            default: continue;
            }
            if (static_cast<unsigned>(arrowSlot) < emitters.size())
                emitters[arrowSlot].mColorOverride = color;
        }
    }
}

//0x431500
bool Pickup::Update()
{
    auto& effects = *mApp->mEffectSystem;
    const auto nowNs = effects.mReanimationHolder->mVisualTimeNs;
    if (mApp->mGameScene != GameScenes::SCENE_PLAYING && mApp->mGameScene != GameScenes::SCENE_AWARD && mBoard && !mBoard->mCutScene->ShouldRunUpsellBoard())
    {
        if(mFadeEndTimeNs!=0) mFadeEndTimeNs=ReanimClock::Add(mFadeEndTimeNs,static_cast<std::int64_t>(Sexy::gUpdateIntervalNs));
        if(mDisappearStartTimeNs!=INT64_MAX) mDisappearStartTimeNs=ReanimClock::Add(mDisappearStartTimeNs,static_cast<std::int64_t>(Sexy::gUpdateIntervalNs));
        return true;
    }

    if (mFadeEndTimeNs != 0)
    {
        if(mDisappearStartTimeNs!=INT64_MAX) mDisappearStartTimeNs=ReanimClock::Add(mDisappearStartTimeNs,static_cast<std::int64_t>(Sexy::gUpdateIntervalNs));
        if (!UpdateFade()) return false;
    }
    else if (!mIsBeingCollected)
    {
        UpdateFall();
    }
    else if (!UpdateCollected())
    {
        return false;
    }

    if (mAttachmentID != AttachmentID::ATTACHMENTID_NULL)
    {
        float aOffsetX = 0.0f;
        float aOffsetY = 0.0f;
        if (mType == PickupType::PICKUP_DIAMOND)
        {
            aOffsetX = 18.0f - 18.0f * mScale;
            aOffsetY = 13.0f - 13.0f * mScale;
        }

        auto* attachment = effects.mAttachmentHolder->mAttachments.DataArrayTryToGet(mAttachmentID);
        if (!attachment)
        {
            mAttachmentID = ATTACHMENTID_NULL;
            return true;
        }

        const SexyVector2 origin(mX + aOffsetX, mY + aOffsetY);
        // UpdateAt can remove expired effects and compact the attachment run.
        if (attachment->UpdateAt(mBoard ? static_cast<std::int64_t>(mBoard->mLevelTimeNs) : nowNs, Sexy::gUpdateIntervalNs))
        {
            effects.mAttachmentHolder->FreeEmpty(mAttachmentID);
            return true;
        }
        // Moving coins use the sprite. Hide the attached animation until landing.
        const bool hideCoin = (!mHitGround || mIsBeingCollected) &&
            (mType == PickupType::PICKUP_SILVER || mType == PickupType::PICKUP_GOLD);
        ApplyPickupAttachments(effects, *attachment, mScale, hideCoin ? Color(0, 0, 0, 0) : GetColor(), &origin);
    }
    return true;
}

void Pickup::ApplyAttachmentAppearance(const Color& color)
{
    if (auto* attachment = FindFirstAttachment(mAttachmentID))
        ApplyPickupAttachments(*mApp->mEffectSystem, *attachment, mScale, color, nullptr);
}

//0x4316F0
Color Pickup::GetColor()
{
    const auto nowNs=mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs;
    if ((IsSun() || IsMoney()) && mIsBeingCollected)
    {
        float aAlpha = ClampFloat(mCollectionDistance * 0.035f, 0.35f, 1.0f) * 255.0f;
        return Color(255, 255, 255, aAlpha);
    }

    if (mFadeEndTimeNs != 0)
    {
        int aAlpha = TodAnimateCurveNs(150'000'000, 0, std::max<std::int64_t>(0,ReanimClock::Subtract(mFadeEndTimeNs,nowNs)), 255, 0, Curves::Linear);
        return Color(255, 255, 255, aAlpha);
    }

    return Color::White;
}

//0x4317D0
SeedType Pickup::GetFinalSeedPacketType()
{
    if (mApp->IsFirstTimeAdventureMode() && mBoard && mBoard->mLevel <= 50)
    {
        return mApp->GetAwardSeedForLevel(mBoard->mLevel);
    }

    return SeedType::SEED_NONE;
}

//0x431810
void Pickup::Draw(Graphics* g)
{
    const auto nowNs=mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs;
    struct RestoreTranslation
    {
        Graphics* mGraphics;
        float mTransX;
        ~RestoreTranslation() { mGraphics->mTransX = mTransX; }
    } aRestoreTranslation{g, g->mTransX};

    if (mIsBeingCollected &&
        mApp->mDialogMap.find((int)Dialogs::DIALOG_STORE) == mApp->mDialogMap.end())
    {
        // Sun movement already targets the actual HUD in Board coordinates.
        // Applying the legacy projection again would shift it off the left edge.
        const bool aOrdinaryMoney = IsMoney() &&
            mApp->mGameMode != GameMode::GAMEMODE_LIMBO_ZEN_GARDEN &&
            mApp->mCrazyDaveState == CrazyDaveState::CRAZY_DAVE_OFF;
        const int bankOffset = mApp->mScreenBounds.mX +
            (mBoard && mBoard->mLandscapeHud ? LandscapeHud::CoinBankShift : 0);
        if (aOrdinaryMoney && bankOffset != 0)
        {
            const float aFlightX = 39.0f - mOrigin.x;
            const float aFlightY = 558.0f - mOrigin.y;
            const float aFlightLengthSquared = aFlightX * aFlightX + aFlightY * aFlightY;
            // Project the simulated flight onto its original vector; shift only rendering.
            const float aProgress = aFlightLengthSquared > 0.0f ?
                ClampFloat(((mX - mOrigin.x) * aFlightX +
                    (mY - mOrigin.y) * aFlightY) / aFlightLengthSquared, 0.0f, 1.0f) : 1.0f;
            g->TranslateF(bankOffset * aProgress, 0.0f);
        }
    }

    g->mColor = GetColor();
    if (mType == PickupType::PICKUP_DIAMOND)
    {
        g->mColorizeImages = true;
        DrawParticleSprite(g, PARTICLE_AWARD_PICKUP_ARROW, mX - 56.0f, mY - 66.0f);
        g->mColorizeImages = false;
    }
    if (mType == PickupType::PICKUP_PRESENT_PLANT)
    {
        g->mColorizeImages = true;
        DrawParticleSprite(g, PARTICLE_AWARD_PICKUP_ARROW, mX - 50.0f, mY - 64.0f);
        g->mColorizeImages = false;
    }
    if (mType == PickupType::PICKUP_AWARD_PRESENT && mIsBeingCollected)
    {
        g->mColorizeImages = true;
        DrawParticleSprite(g, PARTICLE_AWARD_PICKUP_ARROW, mX - 50.0f, mY - 64.0f);
        g->mColorizeImages = false;
    }
    if (mType == PickupType::PICKUP_CHOCOLATE || mType == PickupType::PICKUP_AWARD_CHOCOLATE)
    {
        g->mColorizeImages = true;
        DrawParticleSprite(g, PARTICLE_AWARD_PICKUP_ARROW, mX - 56.0f, mY - 50.0f);
        g->mColorizeImages = false;
    }

    if (mAttachmentID != AttachmentID::ATTACHMENTID_NULL)
    {
        Graphics theAttachmentGraphics(*g);
        AttachmentDraw(mAttachmentID, &theAttachmentGraphics, false, mBoard ? static_cast<std::int64_t>(mBoard->mLevelTimeNs) : mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs);
    }

    if ((mType == PickupType::PICKUP_SILVER || mType == PickupType::PICKUP_GOLD) && mHitGround && !mIsBeingCollected)
    {
        return;
    }

    if (mType == PickupType::PICKUP_DIAMOND)
    {
        return;
    }

    if (IsLevelAward() && !mIsBeingCollected)
    {
        Color aFlashingColor = GetFlashingColorNs(ReanimClock::Subtract(nowNs,mBirthTimeNs),750'000'000);
        g->mColor = aFlashingColor;
    }

    if (mType == PickupType::PICKUP_SILVER || mType == PickupType::PICKUP_GOLD)
    {
        g->mColorizeImages = true;
        ReanimSprites::CoinGlow.DrawCenterScaled(g, mX - 14.0f, mY - 12.0f, mScale, mScale);
        g->mColorizeImages = false;
    }

    // 表外早退/特绘预检（原链 Sun/FinalSeedPacket/Present(收集态)/UsableSeedPacket
    // 四支自定义绘制路径，提前于表分派，语义与原链顺序等价——各判别值互斥）。
    if (IsSun())
    {
        return;
    }

    if (mType == PickupType::PICKUP_FINAL_SEED_PACKET)
    {
        SeedType aSeedType = GetFinalSeedPacketType();
        g->SetScale(mScale, mScale, 0.0f, 0.0f);
        DrawSeedPacket(g, 0.5f * (mWidth - mScale * mWidth) + mX, 0.5f * (mHeight - mScale * mHeight) + mY, aSeedType, SeedType::SEED_NONE, 0.0f, 255, true, false);
        g->SetScale(1.0f, 1.0f, 0.0f, 0.0f);
        return;
    }

    if (HasGift(mType) && mIsBeingCollected)
    {
        if (auto* gift = GiftPlant())
            mApp->mZenGarden->DrawPottedPlantIcon(mBoard->mLevelTimeNs, g, mX + 10.0f, mY - 20.0f, gift);
        return;
    }

    if (mType == PickupType::PICKUP_USABLE_SEED_PACKET)
    {
        int aGrayness = 255;
        if (!mIsBeingCollected)
        {
            int aDisappearTime = GetDisappearTime();
            if (mDisappearStartTimeNs!=INT64_MAX && ReanimClock::Subtract(nowNs,mDisappearStartTimeNs) > static_cast<std::int64_t>(aDisappearTime-300)*10'000'000 && ReanimClock::Subtract(nowNs,mDisappearStartTimeNs)%600'000'000 < 300'000'000)
            {
                aGrayness = 192;
            }
        }

        g->mColorizeImages = true;
        DrawSeedPacket(g, (int)mX, (int)mY, mCard.seed, SeedType::SEED_NONE, 0.0f, aGrayness, false, false);
        g->mColorizeImages = false;
        if (mIsBeingCollected)
            mBoard->DrawFieldCardSelection(g, *this);

        return;
    }

    // B 形态 -> 常量表 kPickupDrawRows（原 19 支链合并；行序 = PickupType 枚举序
    // 0..27，count_last=末值 PRESENT_SURVIVAL_MODE 锚定）。mCentered = 原链
    // "-= mWidth/2、-= mHeight/2"（整数除法保留在应用处）；nullptr 槽 = 表外
    // 预检（Sun 族/两种卡包）或原 default（NONE/DIAMOND 不在此绘制）。
    // Source PNG dimensions are resolved offline: Scary_Pot is 240x202 and
    // Sunflower_trophy is 314x269; other entries use their complete image.
    static constexpr struct { Image* const* mImage; TextureRegion mSource; float mOffX; float mOffY; float mScaleMul; bool mCentered; } kPickupDrawRows[] = {
        { nullptr,                         {},                           0.0f,   0.0f, 1.0f, false },  // 0 PICKUP_NONE
        { nullptr, {}, 0.0f, 0.0f, 1.0f, false },  // 1 PICKUP_SILVER uses MagnetAtlas
        { nullptr, {}, 0.0f, 0.0f, 1.0f, false },  // 2 PICKUP_GOLD uses MagnetAtlas
        { nullptr,                         {},                           0.0f,   0.0f, 1.0f, false },  // 3 PICKUP_DIAMOND
        { nullptr,                         {},                           0.0f,   0.0f, 1.0f, false },  // 4 PICKUP_SUN
        { nullptr,                         {},                           0.0f,   0.0f, 1.0f, false },  // 5 PICKUP_SMALLSUN
        { nullptr,                         {},                           0.0f,   0.0f, 1.0f, false },  // 6 PICKUP_LARGESUN
        { nullptr,                         {},                           0.0f,   0.0f, 1.0f, false },  // 7 PICKUP_FINAL_SEED_PACKET
        { &IMAGE_TROPHY_HI_RES,             {0, 0, 1, 1, 166, 136},       0.0f,   0.0f, 0.5f, true  },  // 8 PICKUP_TROPHY
        { &IMAGE_SHOVEL_HI_RES,             {0, 0, 1, 1, 116, 125},     -20.0f, -20.0f, 0.5f, false },  // 9 PICKUP_SHOVEL
        { &IMAGE_ALMANAC,                   {0, 0, 1, 1, 80, 80},         0.0f,   0.0f, 1.0f, false },  // 10 PICKUP_ALMANAC
        { &IMAGE_CARKEYS,                   {0, 0, 1, 1, 80, 80},         0.0f,   0.0f, 1.0f, false },  // 11 PICKUP_CARKEYS
        { &IMAGE_SCARY_POT,                 {0, 0, 1.0f/3.0f, .5f, 80, 101}, 0.0f, 0.0f, 1.0f, false },  // 12 PICKUP_VASE
        { &IMAGE_WATERINGCAN,               {0, 0, 1, 1, 80, 80},         0.0f,   0.0f, 1.0f, false },  // 13 PICKUP_WATERING_CAN
        { &IMAGE_TACO,                      {0, 0, 1, 1, 80, 80},         0.0f,   0.0f, 1.0f, false },  // 14 PICKUP_TACO
        { &IMAGE_ZOMBIE_NOTE_SMALL,         {0, 0, 1, 1, 78, 52},         0.0f,   0.0f, 1.0f, false },  // 15 PICKUP_NOTE
        { nullptr,                         {},                           0.0f,   0.0f, 1.0f, false },  // 16 PICKUP_USABLE_SEED_PACKET
        { &IMAGE_PRESENT,                   {0, 0, 1, 1, 80, 80},         0.0f, -20.0f, 1.0f, false },  // 17 PICKUP_PRESENT_PLANT
        { &IMAGE_MONEYBAG_HI_RES,           {0, 0, 1, 1, 182, 171},       0.0f,   0.0f, 0.5f, true  },  // 18 PICKUP_AWARD_MONEY_BAG
        { &IMAGE_PRESENT,                   {0, 0, 1, 1, 80, 80},         0.0f, -20.0f, 1.0f, false },  // 19 PICKUP_AWARD_PRESENT
        { &IMAGE_MONEYBAG_HI_RES,           {0, 0, 1, 1, 182, 171},       0.0f,   0.0f, 0.5f, true  },  // 20 PICKUP_AWARD_BAG_DIAMOND
        { &IMAGE_SUNFLOWER_TROPHY,          {0, 0, .5f, 1, 157, 269},    -5.0f,   0.0f, 0.6f, false },  // 21 PICKUP_AWARD_SILVER_SUNFLOWER
        { &IMAGE_SUNFLOWER_TROPHY,          {.5f, 0, 1, 1, 157, 269},    -5.0f,   0.0f, 0.6f, false },  // 22 PICKUP_AWARD_GOLD_SUNFLOWER
        { &IMAGE_CHOCOLATE,                 {0, 0, 1, 1, 57, 66},         0.0f,   0.0f, 1.0f, false },  // 23 PICKUP_CHOCOLATE
        { &IMAGE_CHOCOLATE,                 {0, 0, 1, 1, 57, 66},         0.0f,   0.0f, 1.0f, false },  // 24 PICKUP_AWARD_CHOCOLATE
        { &IMAGE_PRESENT,                   {0, 0, 1, 1, 80, 80},         0.0f, -20.0f, 1.0f, false },  // 25 PICKUP_PRESENT_MINIGAMES
        { &IMAGE_PRESENT,                   {0, 0, 1, 1, 80, 80},         0.0f, -20.0f, 1.0f, false },  // 26 PICKUP_PRESENT_PUZZLE_MODE
        { &IMAGE_PRESENT,                   {0, 0, 1, 1, 80, 80},         0.0f, -20.0f, 1.0f, false },  // 27 PICKUP_PRESENT_SURVIVAL_MODE
    };
    static_assert(sizeof(kPickupDrawRows) / sizeof(kPickupDrawRows[0]) == (int)PickupType::PICKUP_PRESENT_SURVIVAL_MODE + 1,
        "kPickupDrawRows 槽位须与 PickupType 枚举同步");

    Image* aImage = nullptr;
    TextureRegion aSourceRegion;
    float aDrawScale = mScale;
    float aOffsetX = 0.0f;
    float aOffsetY = 0.0f;
    if (mType == PickupType::PICKUP_SILVER || mType == PickupType::PICKUP_GOLD)
    {
        const auto sprite = mType == PickupType::PICKUP_SILVER
            ? MagnetAtlas::Sprite::REANIM_COIN_SILVER_DOLLAR
            : MagnetAtlas::Sprite::REANIM_COIN_GOLD_DOLLAR;
        aSourceRegion = MagnetAtlas::Images[static_cast<unsigned>(sprite)];
        aOffsetX = 8.0f;
        aOffsetY = 10.0f;
    }
    else if ((unsigned)mType < sizeof(kPickupDrawRows) / sizeof(kPickupDrawRows[0]) && kPickupDrawRows[(int)mType].mImage != nullptr)
    {
        const auto& aRow = kPickupDrawRows[(int)mType];
        aImage = *aRow.mImage;
        aSourceRegion = aRow.mSource;
        aDrawScale = mScale * aRow.mScaleMul;
        aOffsetX = aRow.mOffX;
        aOffsetY = aRow.mOffY;
        if (aRow.mCentered)
        {
            aOffsetX -= mWidth / 2;
            aOffsetY -= mHeight / 2;
        }
    }
    else
    {
        TOD_ASSERT(false);  // 原 else 兜底
    }

    // 建议礼盒收集态：开盖图 + 平移（原链 IsPresentWithAdvice 分支内嵌值）
    if (IsPresentWithAdvice() && mIsBeingCollected)
    {
        aImage = IMAGE_PRESENTOPEN;
        aSourceRegion = {0, 0, 1, 1, 100, 100};
        aOffsetX = -10.0f;
        aOffsetY = -10.0f;
    }

    g->mColorizeImages = true;
    if (!g->mDestImage || !g->mDestImage->IsGpuDrawTarget())
        throw NonScreenDrawError(DrawOperation::BltMatrix);
    auto& render = *g->mDestImage->mRenderOwner;
    const TextureSource texture = (mType == PickupType::PICKUP_GOLD || mType == PickupType::PICKUP_SILVER)
        ? TextureSource{MagnetAtlas::Texture, 0}
        : TextureSource{render.CreateImageTexture(aImage), aImage->mGpuSamplingFlags};
    const float aDrawX = mX + aOffsetX;
    const float aDrawY = mY + aOffsetY;
    if (aDrawScale == 1.0f)
        DrawAtlasImageScaled(g, texture, aSourceRegion, aDrawX, aDrawY, 1.0f, 1.0f);
    else
    {
        SexyTransform2D transform;
        transform.Scale(aDrawScale, aDrawScale);
        transform.m02 = aSourceRegion.mWidth * 0.5f + aDrawX + g->mTransX;
        transform.m12 = aSourceRegion.mHeight * 0.5f + aDrawY + g->mTransY;
        TodBltMatrix(g, texture, transform, g->mClipRect, g->mColor, g->mDrawMode, aSourceRegion);
    }
    g->mColorizeImages = false;
}

//0x431F30
void Pickup::FanOutCoins(PickupType thePickupType, int theNumCoins)
{
    TOD_ASSERT(mBoard);

    for (int i = 0; i < theNumCoins; i++)
    {
        float aAngle = PI / 2 + PI * (i + 1) / (theNumCoins + 1);
        float aPosX = mX + 20.0f;
        float aPosY = mY;
        Pickup* aPickup = mBoard->AddPickup((int)aPosX, (int)aPosY, thePickupType, PickupMotion::PICKUP_MOTION_FROM_PRESENT);
        aPickup->mVelX = 5.0f * sin(aAngle);
        aPickup->mVelY = 5.0f * cos(aAngle);
    }
}

//0x432000
void Pickup::TryAutoCollectAfterLevelAward()
{
    bool aCanBeAutoCollected = false;
    if (IsMoney() && mPickupMotion != PickupMotion::PICKUP_MOTION_FROM_PRESENT)
    {
        aCanBeAutoCollected = true;
    }
    if (IsSun())
    {
        aCanBeAutoCollected = true;
    }
    if (mType == PickupType::PICKUP_PRESENT_PLANT || mType == PickupType::PICKUP_CHOCOLATE || IsPresentWithAdvice())
    {
        aCanBeAutoCollected = true;
    }

    if (aCanBeAutoCollected)
    {
        PlayCollectSound();
        Collect();
    }
}

//0x432060
// GOTY @Patoke: 0x434DC0
void Pickup::Collect()
{
    const auto nowNs=mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs;
    if (IsDead() || (mIsBeingCollected && (HasGift(mType) || IsSun())))
        return;

    if (!HasGift(mType) && mType != PICKUP_USABLE_SEED_PACKET)
        mOrigin = {mX, mY};
    mIsBeingCollected = true;
    const int sunValue = GetSunValue();
    if (sunValue && mBoard)
        mBoard->mSunBeingCollected += sunValue;

    bool aIsEndlessAward = false;
    if ((mApp->IsEndlessIZombie(mApp->mGameMode) || mApp->IsEndlessScaryPotter(mApp->mGameMode)) && IsLevelAward())
    {
        aIsEndlessAward = true;
    }

    if (HasGift(mType))
    {
        TOD_ASSERT(mBoard);

        if (mApp->mZenGarden->IsZenGardenFull(false))
        {
            mBoard->DisplayAdvice(gStr.DIALOG_ZEN_GARDEN_FULL, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_NONE);
        }
        else if (auto* gift = GiftPlant())
        {
            mBoard->mPottedPlantsCollected++;
            mBoard->DisplayAdvice(gStr.ADVICE_FOUND_PLANT, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_NONE);
            mApp->AddTodParticle(mX + 30.0f, mY + 30.0f, PickupPlacement(mDrawPhase).Shifted(1), ParticleEffect::PARTICLE_PRESENT_PICKUP, (mBoard ? static_cast<std::int64_t>(mBoard->mLevelTimeNs) : mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs));
            mApp->mZenGarden->AddPottedPlant(gift);
        }

        mDisappearStartTimeNs = INT64_MAX;
        mFadeEndTimeNs = 0;
        if (aIsEndlessAward)
        {
            AttachmentParticleTypeDie(mAttachmentID, ParticleEffect::PARTICLE_AWARD_PICKUP_ARROW);
            mBoard->FadeOutLevel();
        }

        return;
    }

    if (mType == PickupType::PICKUP_PRESENT_MINIGAMES)
    {
        TOD_ASSERT(mBoard);

        mApp->AddTodParticle(mX + 30.0f, mY + 30.0f, PickupPlacement(mDrawPhase).Shifted(1), ParticleEffect::PARTICLE_PRESENT_PICKUP, (mBoard ? static_cast<std::int64_t>(mBoard->mLevelTimeNs) : mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs));

        mDisappearStartTimeNs = INT64_MAX;
        mFadeEndTimeNs = 0;

        AttachmentParticleTypeDie(mAttachmentID, ParticleEffect::PARTICLE_AWARD_PICKUP_ARROW);
        mApp->mPlayerInfo->mHasUnlockedMinigames = 1;

        return;
    }
    if (mType == PickupType::PICKUP_PRESENT_PUZZLE_MODE)
    {
        TOD_ASSERT(mBoard);

        mApp->AddTodParticle(mX + 30.0f, mY + 30.0f, PickupPlacement(mDrawPhase).Shifted(1), ParticleEffect::PARTICLE_PRESENT_PICKUP, (mBoard ? static_cast<std::int64_t>(mBoard->mLevelTimeNs) : mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs));

        mDisappearStartTimeNs = INT64_MAX;
        mFadeEndTimeNs = 0;

        AttachmentParticleTypeDie(mAttachmentID, ParticleEffect::PARTICLE_AWARD_PICKUP_ARROW);
        mApp->mPlayerInfo->mHasUnlockedPuzzleMode = 1;

        return;
    }
    if (mType == PickupType::PICKUP_PRESENT_SURVIVAL_MODE)
    {
        TOD_ASSERT(mBoard);

        mApp->AddTodParticle(mX + 30.0f, mY + 30.0f, PickupPlacement(mDrawPhase).Shifted(1), ParticleEffect::PARTICLE_PRESENT_PICKUP, (mBoard ? static_cast<std::int64_t>(mBoard->mLevelTimeNs) : mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs));

        mDisappearStartTimeNs = INT64_MAX;
        mFadeEndTimeNs = 0;

        AttachmentParticleTypeDie(mAttachmentID, ParticleEffect::PARTICLE_AWARD_PICKUP_ARROW);
        mApp->mPlayerInfo->mHasUnlockedSurvivalMode = 1;

        return;
    }

    if (mType == PickupType::PICKUP_CHOCOLATE || mType == PickupType::PICKUP_AWARD_CHOCOLATE)
    {
        TOD_ASSERT(mBoard);

        mBoard->mChocolateCollected++;
        mApp->AddTodParticle(mX + 30.0f, mY + 30.0f, PickupPlacement(mDrawPhase).Shifted(1), ParticleEffect::PARTICLE_PRESENT_PICKUP, (mBoard ? static_cast<std::int64_t>(mBoard->mLevelTimeNs) : mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs));

        if (mApp->mPlayerInfo->mPurchases[(int)StoreItem::STORE_ITEM_CHOCOLATE] < PURCHASE_COUNT_OFFSET)
        {
            mBoard->DisplayAdvice(gStr.ADVICE_FOUND_CHOCOLATE, MessageStyle::MESSAGE_STYLE_HINT_TALL_FAST, AdviceType::ADVICE_NONE);
            mApp->mPlayerInfo->mPurchases[(int)StoreItem::STORE_ITEM_CHOCOLATE] = PURCHASE_COUNT_OFFSET + 1;
        }
        else
        {
            mApp->mPlayerInfo->mPurchases[(int)StoreItem::STORE_ITEM_CHOCOLATE]++;
        }

        mDisappearStartTimeNs = INT64_MAX;
        mFadeEndTimeNs = ReanimClock::Add(nowNs,150'000'000);

        if (aIsEndlessAward)
        {
            AttachmentParticleTypeDie(mAttachmentID, ParticleEffect::PARTICLE_AWARD_PICKUP_ARROW);
            mBoard->FadeOutLevel();
        }

        return;
    }

    if (IsLevelAward())
    {
        if (aIsEndlessAward)
        {
            if (mType == PickupType::PICKUP_AWARD_BAG_DIAMOND)
            {
                mApp->PlaySample(SOUND_DIAMOND);
                FanOutCoins(PickupType::PICKUP_DIAMOND, 1);
                mFadeEndTimeNs = ReanimClock::Add(nowNs,150'000'000);
            }
            else if (mType == PickupType::PICKUP_AWARD_MONEY_BAG)
            {
                mApp->PlayFoley(FoleyType::FOLEY_COIN);
                FanOutCoins(PickupType::PICKUP_GOLD, 5);
                mFadeEndTimeNs = ReanimClock::Add(nowNs,150'000'000);
            }
        }
        else if (mApp->IsScaryPotterLevel())
        {
            if (mType == PickupType::PICKUP_TROPHY)
            {
                mApp->PlayFoley(FoleyType::FOLEY_COIN);
                FanOutCoins(PickupType::PICKUP_GOLD, 5);
            }
            else if (mType == PickupType::PICKUP_AWARD_MONEY_BAG)
            {
                // 1073 00435046: ordinary vase bags contain two gold coins.
                // The separate endless-award branch above still contains five.
                mApp->PlayFoley(FoleyType::FOLEY_COIN);
                FanOutCoins(PickupType::PICKUP_GOLD, 2);
            }
        }
        else if (mApp->IsAdventureMode() && mBoard->mLevel == 50)
        {
            FanOutCoins(PickupType::PICKUP_DIAMOND, 3);
        }
        else if (mType == PickupType::PICKUP_AWARD_GOLD_SUNFLOWER)
        {
            FanOutCoins(PickupType::PICKUP_DIAMOND, 5);
        }
        else if (mApp->IsFirstTimeAdventureMode() && mBoard->mLevel == 4)
        {
            mApp->PlaySample(SOUND_SHOVEL);
        }
        else if (mApp->IsFirstTimeAdventureMode() && (mBoard->mLevel == 24 || mBoard->mLevel == 34 || mBoard->mLevel == 44))
        {
            mApp->PlaySample(SOUND_TAP2);
        }
        else if (mType == PickupType::PICKUP_TROPHY)
        {
            mApp->PlaySample(SOUND_DIAMOND);
            FanOutCoins(PickupType::PICKUP_DIAMOND, 1);
        }
        else if (mType == PickupType::PICKUP_AWARD_MONEY_BAG)
        {
            mApp->PlayFoley(FoleyType::FOLEY_COIN);
            FanOutCoins(PickupType::PICKUP_GOLD, 5);
        }
        else
        {
            mApp->PlaySample(SOUND_SEEDLIFT);
            mApp->PlaySample(SOUND_TAP2);
        }

        mApp->AddTodParticle(mX + 30.0f, mY + 30.0f, PickupPlacement(mDrawPhase).Shifted(1), ParticleEffect::PARTICLE_STARBURST, (mBoard ? static_cast<std::int64_t>(mBoard->mLevelTimeNs) : mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs));

        TOD_ASSERT(mBoard);

        mBoard->FadeOutLevel();
        AttachmentParticleTypeDie(mAttachmentID, ParticleEffect::PARTICLE_SEED_PACKET);
        AttachmentParticleTypeDie(mAttachmentID, ParticleEffect::PARTICLE_AWARD_PICKUP_ARROW);
        AttachmentParticleTypeDie(mAttachmentID, ParticleEffect::PARTICLE_COIN_PICKUP_ARROW);

        if (mType == PickupType::PICKUP_NOTE)
        {
            mApp->AddTodParticle(mX + 30.0f, mY + 30.0f, PickupPlacement(mDrawPhase).Shifted(1), ParticleEffect::PARTICLE_PRESENT_PICKUP, (mBoard ? static_cast<std::int64_t>(mBoard->mLevelTimeNs) : mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs));
            mFadeEndTimeNs = ReanimClock::Add(nowNs,150'000'000);
        }
        else if (!aIsEndlessAward)
        {
            float aParticleOffsetX = mWidth / 2;
            float aParticleOffsetY = mHeight / 2;
            TodParticleCluster* aParticle = mApp->AddTodParticle(mX + aParticleOffsetX, mY + aParticleOffsetY, PickupPlacement(mDrawPhase).Shifted(-1), PARTICLE_SEED_PACKET_PICKUP, (mBoard ? static_cast<std::int64_t>(mBoard->mLevelTimeNs) : mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs), 0, ParticleOwner::Object);
            AttachParticle(mAttachmentID, aParticle, aParticleOffsetX, aParticleOffsetY, 1);
        }

        mDisappearStartTimeNs = INT64_MAX;
        return;
    }

    if (mType == PickupType::PICKUP_USABLE_SEED_PACKET)
    {
        TOD_ASSERT(mBoard);

        mBoard->mCursorObject->mType = mCard.seed;
        mBoard->mCursorObject->mCursorType = CursorType::CURSOR_TYPE_PLANT_FROM_PICKUP;
        mBoard->mCursorObject->mPickupID = (PickupID)mBoard->mPickups.DataArrayGetID(this);

        mGroundY = (int)mY;
        mFadeEndTimeNs = 0;
        return;
    }

    if (IsMoney() && mBoard)
    {
        mBoard->mCoinBankFadeCount.Arm(mBoard->mBoardUiTimeNs, 1000);
    }

    // Collection stops ground-disappearance counting; movement uses current coordinates.
    mDisappearStartTimeNs = INT64_MAX;
    mFadeEndTimeNs = 0;

    if (sunValue && mBoard && !mBoard->HasConveyorBeltSeedBank())
    {
        const int available = mBoard->AvailableSun();
        for (int i = 0; i < mBoard->mSeedBank->mNumPackets; i++)
        {
            SeedPacket* aSeedPacket = &mBoard->mSeedBank->mSeedPackets[i];
            int aCost = mBoard->GetCurrentPlantCost(aSeedPacket->mPacketType, aSeedPacket->mImitaterType);
            int aSunProfit = available - aCost;
            if (aSunProfit >= 0 && aSunProfit < sunValue)
            {
                aSeedPacket->FlashIfReady();
            }
        }

        if (mBoard->StageHasFog())
        {
            SetDrawPhase(PickupDrawPhase::CollectedSun);
        }
    }

    AttachmentParticleTypeDie(mAttachmentID, ParticleEffect::PARTICLE_COIN_PICKUP_ARROW);
    if (mApp->IsFirstTimeAdventureMode() && mBoard && mBoard->mLevel == 11 && (mType == PickupType::PICKUP_GOLD || mType == PickupType::PICKUP_SILVER))
    {
        mBoard->DisplayAdvice(gStr.ADVICE_CLICKED_ON_COIN, MessageStyle::MESSAGE_STYLE_HINT_FAST, AdviceType::ADVICE_CLICKED_ON_COIN);
    }
}

//0x4329D0

//0x432A00
void Pickup::PlayLaunchSound()
{
    if (mType == PickupType::PICKUP_DIAMOND ||
        mType == PickupType::PICKUP_CHOCOLATE ||
        mType == PickupType::PICKUP_AWARD_CHOCOLATE ||
        mType == PickupType::PICKUP_PRESENT_PLANT ||
        mType == PickupType::PICKUP_AWARD_PRESENT ||
        IsPresentWithAdvice())
    {
        mApp->PlayFoley(FoleyType::FOLEY_CHIME);
    }
}

//0x432A90
void Pickup::PlayGroundSound()
{
    if (mType == PickupType::PICKUP_GOLD)
    {
        mApp->PlayFoley(FoleyType::FOLEY_MONEYFALLS);
        return;
    }
}

// GOTY @Patoke: 0x435850
void Pickup::PlayCollectSound()
{
    if (mType == PickupType::PICKUP_USABLE_SEED_PACKET)
    {
        mApp->PlaySample(SOUND_SEEDLIFT);
        return;
    }

    if (mType == PickupType::PICKUP_SILVER || mType == PickupType::PICKUP_GOLD)
    {
        mApp->PlayFoley(FoleyType::FOLEY_COIN);
        return;
    }

    if (mType == PickupType::PICKUP_DIAMOND)
    {
        mApp->PlaySample(SOUND_DIAMOND);
        return;
    }

    if (IsSun())
    {
        mApp->PlayFoley(FoleyType::FOLEY_SUN);
        return;
    }

    if (mType == PickupType::PICKUP_CHOCOLATE ||
        mType == PickupType::PICKUP_PRESENT_PLANT ||
        IsPresentWithAdvice() ||
        mType == PickupType::PICKUP_AWARD_PRESENT ||
        mType == PickupType::PICKUP_AWARD_CHOCOLATE)
    {
        mApp->PlayFoley(FoleyType::FOLEY_PRIZE);
        return;
    }

    if (IsSun())
    {
        mApp->PlayFoley(FoleyType::FOLEY_SUN);
    }
}

void Pickup::DroppedUsableSeed()
{
    const auto nowNs=mApp->mEffectSystem->mReanimationHolder->mVisualTimeNs;
    mIsBeingCollected = false;

    if (mCard.timesDropped == 0)
    {
        if(mDisappearStartTimeNs!=INT64_MAX)
            mDisappearStartTimeNs=std::max(mDisappearStartTimeNs,ReanimClock::Subtract(nowNs,12'000'000'000));
    }

    mCard.timesDropped++;
}

//0x432C00
void Pickup::MouseDown(int x, int y, int theClickCount)
{
    (void)x;(void)y;
    if (mBoard == nullptr || mBoard->mPaused || mApp->mGameScene != GameScenes::SCENE_PLAYING || IsDead())
    {
        return;
    }

    if (theClickCount >= 0 && !mIsBeingCollected)
    {
        PlayCollectSound();
        Collect();

        if (mApp->IsFirstTimeAdventureMode() && mBoard->mLevel == 1)
        {
            mBoard->DisplayAdvice(gStr.ADVICE_CLICKED_ON_SUN, MessageStyle::MESSAGE_STYLE_TUTORIAL_LEVEL1_STAY, AdviceType::ADVICE_CLICKED_ON_SUN);
        }
    }
}

// Menu rewards can share the board without occupying a pool slot.
static PickupID PickupPoolID(const Pickup& pickup)
{
    if (pickup.mBoard)
    {
        const auto& pool = pickup.mBoard->mPickups;
        if (const auto slot = pool.TryIndexOf(&pickup))
            return static_cast<PickupID>(pool.PackedID(*slot));
    }
    return PICKUPID_NULL;
}

void Pickup::SetDrawPhase(PickupDrawPhase thePhase)
{
    if (mDrawPhase == thePhase)
        return;
    const auto id = PickupPoolID(*this);
    if (id)
        mBoard->SetPickupDrawSlot(id, false);
    mDrawPhase = thePhase;
    if (id)
        mBoard->SetPickupDrawSlot(id, true);
}

//0x432DD0
// GOTY @Patoke: 0x435B20
void Pickup::Die()
{
    const auto id = PickupPoolID(*this);
    TOD_ASSERT(!id || mBoard->mCursorObject->mPickupID != id);

    if (!IsDead() && mIsBeingCollected && mBoard && IsSun())
        mBoard->mSunBeingCollected -= GetSunValue();
    if (id)
    {
        mBoard->mPickups.MarkDead(id);
        mBoard->SetPickupDrawSlot(id, false);
    }
    AttachmentDie(mAttachmentID);
}

namespace {
struct PickupHitBounds {
    float left, top, right, bottom;
};

PickupHitBounds HitBounds(const Pickup& pickup, bool whack)
{
    const auto type = pickup.mType;
    const int offsetY = type == PICKUP_PRESENT_PLANT || type == PICKUP_AWARD_PRESENT ||
        type == PICKUP_PRESENT_MINIGAMES || type == PICKUP_PRESENT_PUZZLE_MODE ||
        type == PICKUP_PRESENT_SURVIVAL_MODE ? -20 : 0;
    const int margin = whack || type == PICKUP_SUN ? 15 : 0;
    return {pickup.mX - margin, pickup.mY + offsetY - margin,
        pickup.mX + pickup.mWidth + margin,
        pickup.mY + pickup.mHeight + offsetY + margin + (whack ? 30 : 0)};
}
}

//0x432E20
bool Pickup::MouseHitTest(int theX, int theY, HitResult* theHitResult)
{
    *theHitResult = {nullptr, GameObjectType::OBJECT_TYPE_NONE};
    if (IsDead() || mIsBeingCollected)
        return false;

    const bool whack = mApp->IsWhackAZombieLevel();
    if (mType == PickupType::PICKUP_USABLE_SEED_PACKET && mBoard &&
        mBoard->mCursorObject->mCursorType != CursorType::CURSOR_TYPE_NORMAL && !whack)
        return false;

    const auto bounds = HitBounds(*this, whack);
    if (theX >= bounds.left && theX < bounds.right &&
        theY >= bounds.top && theY < bounds.bottom)
    {
        *theHitResult = {this, GameObjectType::OBJECT_TYPE_PICKUP};
        return true;
    }
    return false;
}

bool Pickup::TouchHitTest(int fromX, int fromY, int toX, int toY)
{
    if (IsDead() || mIsBeingCollected || (!IsSun() && !IsMoney() && !IsLevelAward())) return false;
    const auto bounds = HitBounds(*this, mApp->IsWhackAZombieLevel());
    if (std::max(fromX, toX) < bounds.left || std::min(fromX, toX) >= bounds.right ||
        std::max(fromY, toY) < bounds.top || std::min(fromY, toY) >= bounds.bottom)
        return false;

    // Clip the reported movement segment, so a fast drag can collect an item
    // even when both sampled endpoints lie outside it. Preserve half-open edges.
    float enter = 0, leave = 1;
    const auto clip = [&](float origin, float delta, float low, float high) {
        if (delta == 0) return origin >= low && origin < high;
        float first = (low - origin) / delta, last = (high - origin) / delta;
        if (first > last) std::swap(first, last);
        enter = std::max(enter, first);
        leave = std::min(leave, last);
        return enter <= leave;
    };
    const float dx = float(toX) - float(fromX), dy = float(toY) - float(fromY);
    if (!clip(float(fromX), dx, bounds.left, bounds.right) ||
        !clip(float(fromY), dy, bounds.top, bounds.bottom)) return false;
    const float middle = (enter + leave) * 0.5f;
    const float x = float(fromX) + dx * middle, y = float(fromY) + dy * middle;
    return x >= bounds.left && x < bounds.right && y >= bounds.top && y < bounds.bottom;
}

//0x432F80
bool Pickup::IsLevelAward()
{
    return
        mType == PickupType::PICKUP_FINAL_SEED_PACKET ||
        mType == PickupType::PICKUP_TROPHY ||
        mType == PickupType::PICKUP_AWARD_SILVER_SUNFLOWER ||
        mType == PickupType::PICKUP_AWARD_GOLD_SUNFLOWER ||
        mType == PickupType::PICKUP_SHOVEL ||
        mType == PickupType::PICKUP_CARKEYS ||
        mType == PickupType::PICKUP_ALMANAC ||
        mType == PickupType::PICKUP_VASE ||
        mType == PickupType::PICKUP_WATERING_CAN ||
        mType == PickupType::PICKUP_TACO ||
        mType == PickupType::PICKUP_NOTE ||
        mType == PickupType::PICKUP_AWARD_MONEY_BAG ||
        mType == PickupType::PICKUP_AWARD_BAG_DIAMOND ||
        mType == PickupType::PICKUP_AWARD_PRESENT ||
        mType == PickupType::PICKUP_AWARD_CHOCOLATE;
}

//0x432FE0
bool Pickup::PickupGetsBouncyArrow()
{
    if (IsLevelAward())
        return true;

    if (mType == PickupType::PICKUP_SILVER || mType == PickupType::PICKUP_GOLD)
    {
        if (mApp->IsFirstTimeAdventureMode() && mBoard && mBoard->mLevel == 11 && !mBoard->mDroppedFirstCoin)
        {
            return true;
        }
    }

    return IsPresentWithAdvice();
}

//0x433050
int Pickup::GetDisappearTime()
{
    int aTime = 750;

    if (mType == PickupType::PICKUP_DIAMOND || mType == PickupType::PICKUP_PRESENT_PLANT || mType == PickupType::PICKUP_CHOCOLATE || mHasBouncyArrow)
    {
        aTime = 1500;
    }

    if ((mApp->IsScaryPotterLevel() || mApp->IsSlotMachineLevel()) && mType == PickupType::PICKUP_USABLE_SEED_PACKET)
    {
        aTime = 1500;
    }

    if (mApp->mGameMode == GameMode::GAMEMODE_LIMBO_ZEN_GARDEN)
    {
        aTime = 6000;
    }

    return aTime;
}
