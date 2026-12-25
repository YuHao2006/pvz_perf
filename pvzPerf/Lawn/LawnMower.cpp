#include "Sexy.TodLib/generated/ReanimSprites.h"
#include "Board.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "Sexy.TodLib/ReanimClock.h"
#include "ZombieFlags.h"
#include "Cutscene.h"
#include "LawnMower.h"
#include "LawnApp.h"
#include "System/ReanimationLawn.h"
#include "Sexy.TodLib/TodFoley.h"
#include "Sexy.TodLib/Reanimator.h"
#include <chrono>

using namespace std::chrono_literals;

LawnMower::LawnMower(Board& board, int row)
{
    Initialize(board, row);
}

void LawnMower::LawnMowerInitialize(int theRow)
{
    Initialize(*UI::board, theRow);
}

//0x458000
void LawnMower::Initialize(Board& board, int theRow)
{
    mBoard = &board;
    mRow = theRow;
    mPosX = -160.0f;
    mPosY = mBoard->GetPosYBasedOnRow(mPosX + 40.0f, theRow) + 23.0f;

    mMowerState = LawnMowerState::MOWER_READY;
    mVisible = true;
    mChompEndTimeNs = 0;
    mRollingInStartTimeNs = Effects::animations->mVisualTimeNs;
    mSquishEndTimeNs = 0;
    mLastPortalX = -1;
    mAltitude = 0;
    mMowerHeight = MowerHeight::MOWER_HEIGHT_LAND;

    if (board.StageHasRoof())
        mMowerType = LAWNMOWER_ROOF;
    else if (board.mPlantRow[mRow] == PLANTROW_POOL && Lawn::playerInfo->mPurchases[STORE_ITEM_POOL_CLEANER])
        mMowerType = LAWNMOWER_POOL;
    else
        mMowerType = LAWNMOWER_LAWN;
}

static void SpawnMowerSplash(float x, float y, int row)
{
    const auto placement = BoardDrawPlacement::LawnRow(row, BoardDrawPlacement::kProjectile + PostFlightDrawPosition::kMower + 1);
    const auto id = Effects::NewReanimation(x, y + 25.0f, placement, REANIM_SPLASH, Effects::animations->mVisualTimeNs);
    if (auto* splash = Effects::ReanimationTryToGet(id))
    {
        Effects::animations->InsertIndependent(id);
        splash->mOverlayMatrix.m00 = 1.2f;
        splash->mOverlayMatrix.m11 = 0.8f;
    }
}

//0x4581E0
void LawnMower::UpdatePool()
{
    bool isPoolRange = false;
    if (mPosX > 26.0f && mPosX < 660.0f)
    {
        isPoolRange = true;
    }

    Reanimation* aMowerReanim = Effects::ReanimationGet(mReanimID);

    switch (mMowerHeight)
    {
    case MowerHeight::MOWER_HEIGHT_LAND: {
        if (isPoolRange)
        {
            SpawnMowerSplash(mPosX, mPosY, mRow);
            Effects::AddTodParticle(
                this->mPosX + 0.0f + 50.0f, this->mPosY + 0.0f + 42.0f,
                BoardDrawPlacement::LawnRow(this->mRow, BoardDrawPlacement::kProjectile + PostFlightDrawPosition::kMower + 1),
                ParticleEffect::PARTICLE_PLANTING_POOL, static_cast<std::int64_t>(this->mBoard->mLevelTimeNs));
            Lawn::PlayFoley(FoleyType::FOLEY_ZOMBIESPLASH);
            this->mMowerHeight = MowerHeight::MOWER_HEIGHT_DOWN_TO_POOL;
        }
        break;
    }
    case MowerHeight::MOWER_HEIGHT_DOWN_TO_POOL: {
        this->mAltitude -= Sexy::UpdateDelta(2.0f);
        if (this->mAltitude <= -28.0f)
        {
            this->mAltitude = 0.0f;
            this->mMowerHeight = MowerHeight::MOWER_HEIGHT_IN_POOL;
            if (aMowerReanim) aMowerReanim->PlayReanim(ReanimActions::PoolCleaner::anim_water, ReanimLoopType::REANIM_LOOP, 0ms, 0.0f);
        }
        break;
    }
    case MowerHeight::MOWER_HEIGHT_IN_POOL: {
        if (!isPoolRange)
        {
            this->mAltitude = -28.0f;
            this->mMowerHeight = MowerHeight::MOWER_HEIGHT_UP_TO_LAND;
            SpawnMowerSplash(mPosX, mPosY, mRow);
            Effects::AddTodParticle(
                this->mPosX + 0.0f + 50.0f, this->mPosY + 0.0f + 42.0f,
                BoardDrawPlacement::LawnRow(this->mRow, BoardDrawPlacement::kProjectile + PostFlightDrawPosition::kMower + 1),
                ParticleEffect::PARTICLE_PLANTING_POOL, static_cast<std::int64_t>(this->mBoard->mLevelTimeNs));
            Lawn::PlayFoley(FoleyType::FOLEY_PLANT_WATER);
            if (aMowerReanim) aMowerReanim->PlayReanim(ReanimActions::PoolCleaner::anim_land, ReanimLoopType::REANIM_LOOP, 0ms, 0.0f);
        }
        break;
    }
    case MowerHeight::MOWER_HEIGHT_UP_TO_LAND: {
        this->mAltitude += Sexy::UpdateDelta(2.0f);
        if (this->mAltitude >= 0.0f)
        {
            this->mAltitude = 0.0f;
            this->mMowerHeight = MowerHeight::MOWER_HEIGHT_LAND;
        }
        break;
    }
    default:
        break;
    }

    if (aMowerReanim && mMowerHeight == MowerHeight::MOWER_HEIGHT_IN_POOL && aMowerReanim->mLoopType == ReanimLoopType::REANIM_PLAY_ONCE_AND_HOLD && aMowerReanim->mLoopCount > 0)
    {
        aMowerReanim->PlayReanim(ReanimActions::PoolCleaner::anim_water, ReanimLoopType::REANIM_LOOP, 100ms, 35.0f);
    }
}

//0x458540
void LawnMower::MowZombie(Zombie* theZombie)
{
    if (mMowerState == LawnMowerState::MOWER_READY)
    {
        StartMower();
        mChompEndTimeNs = ReanimClock::Add(ReanimClock::Subtract(static_cast<std::int64_t>(mBoard->mLevelTimeNs), static_cast<std::int64_t>(Sexy::gUpdateIntervalNs)), 250'000'000);
    }
    else if (mMowerState == LawnMowerState::MOWER_TRIGGERED)
    {
        mChompEndTimeNs = ReanimClock::Add(ReanimClock::Subtract(static_cast<std::int64_t>(mBoard->mLevelTimeNs), static_cast<std::int64_t>(Sexy::gUpdateIntervalNs)), 500'000'000);
    }

    if (mMowerType == LawnMowerType::LAWNMOWER_POOL)
    {
        Lawn::PlayFoley(FoleyType::FOLEY_SHOOP);
        if (auto* animation = Effects::ReanimationTryToGet(mReanimID))
        {
            const auto action = mMowerHeight == MOWER_HEIGHT_IN_POOL
                ? ReanimActions::PoolCleaner::anim_suck : ReanimActions::PoolCleaner::anim_landsuck;
            animation->PlayReanim(action, REANIM_PLAY_ONCE_AND_HOLD, 100ms, 35.0f);
        }

        theZombie->DieWithLoot(static_cast<std::int64_t>(mBoard->mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
    }
    else
    {
        Lawn::PlayFoley(FoleyType::FOLEY_SPLAT);
        theZombie->MowDown(static_cast<std::int64_t>(mBoard->mLevelTimeNs), Effects::animations->mVisualTimeNs, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
    }
}

Rect LawnMower::GetLawnMowerAttackRect()
{
    return Rect(mPosX, mPosY, 50, 80);
}

//0x4586E0
bool LawnMower::Update()
{
    const auto nowNs = static_cast<std::int64_t>(mBoard->mLevelTimeNs);
    auto* reanim = mReanimID == REANIMATIONID_NULL ? nullptr : Effects::ReanimationTryToGet(mReanimID);
    if (reanim) reanim->PrepareTimeAt(nowNs);
    if (mMowerState == LawnMowerState::MOWER_SQUISHED)
    {
        return nowNs >= mSquishEndTimeNs;
    }

    if (mMowerState == LawnMowerState::MOWER_ROLLING_IN)
    {
        const auto ageNs = ReanimClock::Subtract(Effects::animations->mVisualTimeNs, mRollingInStartTimeNs);
        mPosX = TodAnimateCurveNs(0, 1'000'000'000, ageNs, -160.0f, -21.0f, Curves::EaseInOut);
        if (ageNs >= 1'000'000'000)
        {
            mMowerState = LawnMowerState::MOWER_READY;
        }
        return false;
    }

    if (Lawn::gameScene != GameScenes::SCENE_PLAYING && !mBoard->mCutScene->ShouldRunUpsellBoard())
    {
        return false;
    }

    Rect aAttackRect = GetLawnMowerAttackRect();
    // A single pass may remove several adjacent slots from this row.
    const BoardState::ActorAction mowing;
    for (const auto poolSlot : mBoard->NormalZombieSlotsInRow(mRow))
    {
        auto& zombie = BoardState::zombies[poolSlot];
        if (!zombie.MayOverlapX(aAttackRect.mX, aAttackRect.mX + aAttackRect.mWidth))
            continue;
        if (zombie.mZombiePhase != ZombiePhase::PHASE_ZOMBIE_MOWERED &&
            !zombie.IsTangleKelpTarget() &&
            zombie.EffectedByDamage(127U))
        {
            Rect aZombieRect = zombie.GetHorizontalZombieRect();
            int aOverlap = GetRectOverlap(aAttackRect, aZombieRect);
            if (aOverlap > (zombie.mZombieType == ZombieType::ZOMBIE_BALLOON ? 20 : 0))
            {
                // �ļ���ʬ���������Ľ�ʬ������������С�Ƴ�
                if (mMowerState != LawnMowerState::MOWER_READY || (zombie.mZombieType != ZombieType::ZOMBIE_BUNGEE && zombie.mHasHead))
                {
                    MowZombie(&zombie);
                }
            }
        }
    }

    if (mMowerState != LawnMowerState::MOWER_TRIGGERED && mMowerState != LawnMowerState::MOWER_SQUISHED)
    {
        return false;
    }

    float aSpeed = 3.33f;
    if (mMowerType == LawnMowerType::LAWNMOWER_POOL)
    {
        aSpeed = 2.5f;
    }
    const auto chompRemainingNs = std::max<std::int64_t>(0, ReanimClock::Subtract(mChompEndTimeNs, static_cast<std::int64_t>(mBoard->mLevelTimeNs)));
    if (chompRemainingNs > 0)
    {
        // The first victim starts at the 250ms minimum-speed point; another
        // victim resets this to 500ms, the start of the deceleration half.
        // Decrement before sampling, as in the original 100Hz update.
        aSpeed = TodAnimateCurveNs(500'000'000, 0, chompRemainingNs,
            aSpeed, 1.0f, Curves::BounceSlowMiddle);
    }
    mPosX += Sexy::UpdateDelta(aSpeed);
    mPosY = mBoard->GetPosYBasedOnRow(mPosX + 40.0f, mRow) + 23.0f;

    if (mMowerType == LawnMowerType::LAWNMOWER_POOL)
    {
        UpdatePool();
    }
    if (mMowerType == LawnMowerType::LAWNMOWER_LAWN && mBoard->mPlantRow[mRow] == PlantRowType::PLANTROW_POOL && mPosX > 50.0f)
    {
        SpawnMowerSplash(mPosX, mPosY, mRow);
        Effects::AddTodParticle(mPosX + 50.0f, mPosY + 67.0f, BoardDrawPlacement::LawnRow(mRow, BoardDrawPlacement::kProjectile + PostFlightDrawPosition::kMower + 1), ParticleEffect::PARTICLE_PLANTING_POOL, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
        Lawn::PlaySample(SOUND_ZOMBIE_ENTERING_WATER);
        Lawn::soundSystem->StopFoley(FoleyType::FOLEY_LAWNMOWER);
        return true;
    }
    if (mPosX > WIDE_BOARD_WIDTH)
    {
        return true;
    }

    // The first collision can create the animation during this update.
    if (!reanim) reanim = Effects::ReanimationTryToGet(mReanimID);
    return reanim && reanim->UpdateAt(nowNs, Sexy::gUpdateIntervalNs);
}

//0x458A80
void LawnMower::Draw(Graphics* g)
{
    if (!mVisible)
        return;

    if (mMowerHeight != MowerHeight::MOWER_HEIGHT_UP_TO_LAND && 
        mMowerHeight != MowerHeight::MOWER_HEIGHT_DOWN_TO_POOL && 
        mMowerHeight != MowerHeight::MOWER_HEIGHT_IN_POOL && 
        mMowerState != LawnMowerState::MOWER_SQUISHED)
    {
        int aShadowType = 0;
        float aScaleX = 1.0f;
        float aScaleY = 1.0f;
        if (mBoard->StageIsNight())
        {
            aShadowType = 1;
        }

        float aShadowX = mPosX - 7.0f;
        float aShadowY = mPosY - mAltitude + 47.0f;
        if (mMowerType == LawnMowerType::LAWNMOWER_POOL)
        {
            aShadowX -= 17.0f;
            aShadowY -= 8.0f;
        }
        if (mMowerType == LawnMowerType::LAWNMOWER_ROOF)
        {
            aShadowX -= 9.0f;
            aShadowY -= 36.0f;
            aScaleY = 1.2f;
            if (mMowerState == LawnMowerState::MOWER_TRIGGERED)
            {
                aShadowY += 36.0f;
            }
        }

        if (aShadowType == 0)
        {
            ReanimSprites::PlantShadow.DrawCenterScaled(g, aShadowX, aShadowY, aScaleX, aScaleY);
        }
        else
        {
            ReanimSprites::PlantShadow2.DrawCenterScaled(g, aShadowX, aShadowY, aScaleX, aScaleY);
        }
    }

    Graphics aMowerGraphics(*g);
    aMowerGraphics.mTransX += mPosX + 6.0f;
    aMowerGraphics.mTransY += mPosY - mAltitude;
    if (mMowerType == LawnMowerType::LAWNMOWER_POOL)
    {
        if (mMowerState == LawnMowerState::MOWER_TRIGGERED)
        {
            aMowerGraphics.mTransY -= 7.0f;
            aMowerGraphics.mTransX -= 10.0f;
        }
        else
        {
            aMowerGraphics.mTransY -= 33.0f;
        }

        if (mMowerHeight == MowerHeight::MOWER_HEIGHT_UP_TO_LAND || mMowerHeight == MowerHeight::MOWER_HEIGHT_DOWN_TO_POOL)
        {
            aMowerGraphics.SetClipRect(-50, -50, 150, 132 + mAltitude);
        }
    }
    else if (mMowerType == LawnMowerType::LAWNMOWER_ROOF)
    {
        if (mMowerState == LawnMowerState::MOWER_TRIGGERED)
        {
            aMowerGraphics.mTransY -= 4.0f;
            aMowerGraphics.mTransX -= 10.0f;
        }
        else
        {
            aMowerGraphics.mTransY -= 40.0f;
        }
    }

    if (mReanimID != REANIMATIONID_NULL)
    {
        Effects::ReanimationGet(mReanimID)->Draw(&aMowerGraphics);
        return;
    }

    auto type = mMowerType;
    if (type == LAWNMOWER_LAWN && mBoard->mSuperMowerMode)
        type = LAWNMOWER_SUPER_MOWER;
    float x = 0.0f, y = 19.0f;
    if (mMowerState == MOWER_SQUISHED)
    {
        // Undo the cache's baked scale and origin before applying the flattened pose.
        const float scale = type == LAWNMOWER_POOL ? 0.8f : 0.85f;
        aMowerGraphics.mScaleX *= 0.85f / scale;
        aMowerGraphics.mScaleY *= 0.22f / scale;
        x = 20.0f - 11.0f - 10.0f * 0.85f / scale;
        y = 65.0f - (type == LAWNMOWER_POOL ? 25.0f * 0.22f / scale : 0.0f);
    }
    Lawn::reanimatorCache->DrawCachedMower(&aMowerGraphics, x, y, type);
}

//0x458D10
//0x458DA0
void LawnMower::StartMower()
{
    if (mMowerState == LawnMowerState::MOWER_TRIGGERED)
    {
        return;
    }

    const bool pool = mMowerType == LAWNMOWER_POOL;
    const auto type = pool ? REANIM_POOL_CLEANER :
        mMowerType == LAWNMOWER_ROOF ? REANIM_ROOF_CLEANER : REANIM_LAWNMOWER;
    mReanimID = Effects::NewReanimation(0.0f, 18.0f, BoardDrawPlacement::BeforeBackdrop(),
        type, static_cast<std::int64_t>(mBoard->mLevelTimeNs));
    if (auto* animation = Effects::ReanimationTryToGet(mReanimID))
    {
        animation->ChangeLoopType(REANIM_LOOP);
        animation->mOverlayMatrix.m00 = animation->mOverlayMatrix.m11 = pool ? 0.8f : 0.85f;
        if (pool)
        {
            animation->SetFramesForLayer(ReanimActions::PoolCleaner::anim_land);
            animation->SetTruncateDisappearingFramesAll(false);
        }
        else if (mMowerType == LAWNMOWER_LAWN)
            EnableSuperMower(mBoard->mSuperMowerMode);
        animation->ApplyRate(pool ? 35.0f : 70.0f);
    }
    Lawn::PlayFoley(pool ? FOLEY_POOL_CLEANER : FOLEY_LAWNMOWER);

    mBoard->mWaveRowGotLawnMowered[mRow] = mBoard->mCurrentWave;
    mBoard->mTriggeredLawnMowers++;
    mMowerState = LawnMowerState::MOWER_TRIGGERED;
}

//0x458EB0
void LawnMower::SquishMower()
{
    if (auto* animation = Effects::ReanimationTryToGet(mReanimID))
    {
        animation->mOverlayMatrix.m00 = 0.85f;
        animation->mOverlayMatrix.m11 = 0.22f;
        animation->mOverlayMatrix.m02 = -11.0f;
        animation->mOverlayMatrix.m12 = 65.0f;
    }

    mMowerState = LawnMowerState::MOWER_SQUISHED;
    mSquishEndTimeNs = ReanimClock::Add(static_cast<std::int64_t>(mBoard->mLevelTimeNs), 5'000'000'000);
    Lawn::PlayFoley(FoleyType::FOLEY_SQUISH);
}

//0x458F60
void LawnMower::EnableSuperMower(bool theEnable)
{
    if (mMowerType == LAWNMOWER_LAWN && mReanimID != REANIMATIONID_NULL)
        Effects::ReanimationGet(mReanimID)->SetFramesForLayer(theEnable
            ? ReanimActions::LawnMower::anim_tricked : ReanimActions::LawnMower::anim_normal);
}
