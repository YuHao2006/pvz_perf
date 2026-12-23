#pragma once
#include "Lawn/Board.h"
#include "Sexy.TodLib/TodParticle.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/ReanimClock.h"
#include "SaveClockProjection.h"
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <span>
#include <stdexcept>

namespace SaveRecordMapping
{
// DAT64 6.6 reserves zero for absent owners and 16 low bits for the slot.
// Keep the legacy key at the wire boundary only.
inline unsigned EncodeDat64Slot(unsigned slot)
{
    if (slot == UINT32_MAX) return 0;
    if (slot > DATA_ARRAY_INDEX_MASK) throw std::length_error("DAT64 slot exceeds 16 bits");
    return (1u << DATA_ARRAY_KEY_SHIFT) | slot;
}

inline unsigned DecodeDat64Slot(unsigned id)
{
    if (!id) return UINT32_MAX;
    if (!(id & DATA_ARRAY_KEY_MASK)) throw std::runtime_error("Missing DAT64 slot key");
    return id & DATA_ARRAY_INDEX_MASK;
}

// Legacy saves can retain an expired attachment or fade source after slot reuse.
// Resolve against the original full IDs before discarding their generation.
inline unsigned DecodeEffectSlot(unsigned id, std::span<const unsigned> keys)
{
    const auto slot = DecodeDat64Slot(id);
    if (!keys.empty() && (slot >= keys.size() || keys[slot] != id))
        return UINT32_MAX;
    return slot;
}

// Fixed-width payloads exclude object pointers, ABI padding and pool metadata.
// The first word is the type. For magnet plants and gifts the next word is the
// encoded pool slot. The remaining union bytes are zero-filled.
template<class T> inline constexpr size_t PoolRecordBytes = 0;
template<> inline constexpr size_t PoolRecordBytes<TodParticle> = 76;
template<> inline constexpr size_t PoolRecordBytes<TodParticleEmitter> = 98;
template<> inline constexpr size_t PoolRecordBytes<TodParticleCluster> = 19;
template<> inline constexpr size_t PoolRecordBytes<Reanimation> = 187;
template<> inline constexpr size_t PoolRecordBytes<Projectile> = 104;
template<> inline constexpr size_t PoolRecordBytes<LawnMower> = 61;
template<> inline constexpr size_t PoolRecordBytes<Plant> = 214;
template<> inline constexpr size_t PoolRecordBytes<Pickup> = 98;
template<> inline constexpr size_t PoolRecordBytes<GridItem> = 115;
template<> inline constexpr size_t PoolRecordBytes<Zombie> = 380;
template<> inline constexpr size_t PoolRecordBytes<PottedPlant> = 80;
template<> inline constexpr size_t PoolRecordBytes<Zombie::ZomBossState> = 65;

static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(MagnetItem) == 28 && std::is_trivially_copyable_v<MagnetItem>);

template<bool Reading>
class PoolFields
{
    using Byte = std::conditional_t<Reading, const unsigned char, unsigned char>;
    Byte* cursor;
    Byte* end;
    std::span<const unsigned> effectKeys;

    template<class T> void Field(T& value)
    {
        using Value = std::remove_cv_t<T>;
        static_assert(std::is_trivially_copyable_v<Value> && !std::is_pointer_v<Value>);
        if (size_t(end - cursor) < sizeof(value))
            throw std::logic_error("Pool record overflow");
        if constexpr (std::is_same_v<Value, AttachmentID> || std::is_same_v<Value, ParticleID>)
        {
            unsigned id;
            if constexpr (Reading)
            {
                std::memcpy(&id, cursor, sizeof(id));
                value = static_cast<Value>(DecodeEffectSlot(id, effectKeys));
            }
            else
            {
                id = EncodeDat64Slot(value);
                std::memcpy(cursor, &id, sizeof(id));
            }
        }
        else if constexpr (Reading)
        {
            if constexpr (std::is_same_v<Value, bool>)
                if (*cursor > 1) throw std::runtime_error("Invalid saved flag");
            std::memcpy(&value, cursor, sizeof(value));
            if constexpr (std::is_floating_point_v<Value>)
                if (!std::isfinite(value)) throw std::runtime_error("Invalid saved coordinate or rate");
        }
        else
            std::memcpy(cursor, &value, sizeof(value));
        cursor += sizeof(value);
    }

public:
    PoolFields(Byte* bytes, size_t length, std::span<const unsigned> keys = {})
        : cursor(bytes), end(bytes + length), effectKeys(keys) {}

    template<class... T> void operator()(T&&... fields) { (Field(fields), ...); }

    PoolFields Payload(size_t size)
    {
        if (size_t(end - cursor) < size) throw std::logic_error("Pool payload overflow");
        PoolFields fields(cursor, size, effectKeys);
        if constexpr (!Reading) std::memset(cursor, 0, size);
        cursor += size;
        return fields;
    }

    size_t Remaining() const { return size_t(end - cursor); }

    void Finish() const
    {
        if (cursor != end) throw std::logic_error("Pool record size mismatch");
    }
};

template<bool Reading, class T>
void TransferPoolRecord(PoolFields<Reading> fields, T& value, Board* board = nullptr,
    Plant::MagnetPool* detachedMagnets = nullptr, std::int64_t sampleTime = 0)
{
    using Type = std::remove_const_t<T>;
    // These clocks may belong to a visual timeline that restarts on load.
    auto clock = [&](auto& member, size_t offset) {
        std::int64_t time = 0;
        if constexpr (!Reading && SaveClockProjection::Supported<Type>) time = SaveClockProjection::Encode(value, offset, member);
        fields(time);
        if constexpr (Reading && SaveClockProjection::Supported<Type>) member = SaveClockProjection::Decode(value, offset, time);
    };
    if constexpr (std::is_same_v<Type, PottedPlant>)
    {
        fields(value.mSeedType, value.mWhichZenGarden, value.mX, value.mY, value.mFacing,
            value.mLastWateredTime, value.mDrawVariation, value.mPlantAge, value.mTimesFed,
            value.mFeedingsPerGrow, value.mPlantNeed, value.mLastNeedFulfilledTime,
            value.mLastFertilizedTime, value.mLastChocolateTime, value.mFutureAttribute);
    }
    else if constexpr (std::is_same_v<Type, Zombie::ZomBossState>)
    {
        fields(value.mBossBungeeCounter.mEndNs, value.mBossStompCounter.mEndNs,
            value.mBossHeadCounter.mEndNs, value.mFollowerZombieID, value.mTargetRow,
            value.mTargetCol, value.mBossMode, value.driver, value.mBossFireBallReanimID,
            value.mFireballRow, value.mIsFireBall);
    }
    else if constexpr (std::is_same_v<Type, TodParticle>)
    {
        std::int64_t birth = 0, animationBirth = 0;
        if constexpr (!Reading)
        {
            birth = ReanimClock::Subtract(value.mBirthTimeNs, sampleTime);
            animationBirth = ReanimClock::Subtract(value.mAnimationBirthTimeNs, sampleTime);
        }
        fields(value.mParticleDurationNs, birth, animationBirth, value.mAnimationSampleIntegral,
            value.mRandomSeed, value.mVelocity.x, value.mVelocity.y, value.mPosition.x, value.mPosition.y,
            value.mImageFrame, value.mSpinPosition, value.mSpinVelocity, value.mCrossFadeParticleID,
            value.mCrossFadeDurationNs);
        if constexpr (Reading)
        {
            if (animationBirth > 0 || value.mAnimationSampleIntegral < 0 ||
                value.mAnimationSampleIntegral >= ParticleClock::Cycle)
                throw std::runtime_error("Invalid particle animation clock");
            value.mBirthTimeNs = birth;
            value.mAnimationBirthTimeNs = animationBirth;
        }
    }
    else if constexpr (std::is_same_v<Type, TodParticleEmitter>)
    {
        std::int64_t birth = 0, fade = 0;
        if constexpr (!Reading)
        {
            birth = ReanimClock::Subtract(value.mBirthTimeNs, sampleTime);
            if (value.mCrossFadeEndTimeNs)
                fade = std::max<std::int64_t>(0, ReanimClock::Subtract(value.mCrossFadeEndTimeNs, sampleTime));
        }
        fields(value.mDefinitionIndex, value.mSystemPositionBound, value.mCrossFadeEmitterID,
            value.mSpawnRemainder, birth, value.mSystemDurationNs, value.mSystemPositionOriginX,
            value.mSystemPositionOriginY, fade, value.mSystemCenter.x, value.mSystemCenter.y,
            value.mParticlesSpawned, value.mColorOverride, value.mScaleOverride,
            value.mFrameOverride, value.mInterpolationSeed, value.mDead, value.mExtraAdditiveDrawOverride);
        if constexpr (Reading)
        {
            if (value.mSpawnRemainder <= -ParticleClock::Cycle || value.mSpawnRemainder >= ParticleClock::Cycle)
                throw std::runtime_error("Invalid emitter remainder");
            value.mBirthTimeNs = birth;
            value.mCrossFadeEndTimeNs = fade;
        }
    }
    else if constexpr (std::is_same_v<Type, TodParticleCluster>)
    {
        int order = 0;
        bool cutscene = false;
        if constexpr (!Reading)
        {
            order = value.LegacyPlacementOrder();
            cutscene = value.mDrawAsCutsceneParticle;
        }
        fields(value.mEffectType, value.mVariant, value.mRandomState, order,
            value.mIsAttachment, value.mDontUpdate, cutscene);
        if constexpr (Reading)
        {
            value.mDrawAsCutsceneParticle = cutscene;
            value.SetBoardDrawOrder(order);
        }
    }
    else if constexpr (std::is_same_v<Type, Reanimation>)
    {
        int order = 0;
        if constexpr (!Reading)
            order = value.LegacyPlacementOrder();
        fields(value.mReanimationType, value.mVariant, value.mStartTimeNs, value.mFramePeriodNs,
            value.mPeriodNs, value.mCycleCrossings, value.mLastFrameNs, value.mRootDisplacement,
            value.mFrameAgeNs, value.mCurrentFrame, value.mAnimRate, value.mPlaybackGeneration,
            value.mLoopType, value.mFrameStart, value.mFrameCount, value.mFrameBasePose, value.mLoopCount,
            value.mOverlayMatrix, value.mColorOverride, value.mExtraAdditiveColor, value.mExtraOverlayColor,
            order, value.mFilterEffect,
            value.mEnableExtraAdditiveDraw, value.mEnableExtraOverlayDraw, value.mHasLastFrame);
        if constexpr (Reading)
        {
            const bool full = value.mLoopType == REANIM_LOOP_FULL_LAST_FRAME ||
                value.mLoopType == REANIM_PLAY_ONCE_FULL_LAST_FRAME ||
                value.mLoopType == REANIM_PLAY_ONCE_FULL_LAST_FRAME_AND_HOLD;
            if (value.mFramePeriodNs <= 0 || value.mPeriodNs <= 0 ||
                value.mPeriodNs % value.mFramePeriodNs)
                throw std::runtime_error("Invalid animation duration");
            const int intervals = std::max(1, full ? value.mFrameCount : value.mFrameCount - 1);
            if (value.mPeriodNs / value.mFramePeriodNs != intervals ||
                value.mCurrentFrame < 0 || value.mCurrentFrame > intervals ||
                value.mFrameAgeNs < 0 || value.mFrameAgeNs >= value.mFramePeriodNs ||
                (value.mStartTimeNs > 0 && value.mFrameAgeNs > INT64_MAX - value.mStartTimeNs) ||
                (value.mHasLastFrame && (value.mLastFrameNs < 0 || value.mLastFrameNs > value.mPeriodNs)))
                throw std::runtime_error("Invalid saved animation cursor");
            value.mRootFrameScale = full ? 1.0 : double(value.mFrameCount) / intervals;
            value.SetBoardDrawOrder(order);
        }
    }
    else if constexpr (std::is_same_v<Type, LawnMower>)
    {
        fields(value.mPosX, value.mPosY, value.mRow, value.mReanimID, value.mMowerState,
            value.mVisible, value.mMowerType, value.mAltitude, value.mMowerHeight,
            value.mLastPortalX);
        clock(value.mChompEndTimeNs, offsetof(LawnMower, mChompEndTimeNs));
        clock(value.mRollingInStartTimeNs, offsetof(LawnMower, mRollingInStartTimeNs));
        clock(value.mSquishEndTimeNs, offsetof(LawnMower, mSquishEndTimeNs));
    }

    else if constexpr (std::is_same_v<Type, GridItem>)
    {
        GridItemType type{};
        if constexpr (!Reading) type = value.mGridItemType;
        fields(type, value.mGridItemState);
        if (type == GRIDITEM_STINKY) throw std::runtime_error("Garden snail in battle pool");
        if constexpr (Reading)
        {
            if (board) { value.mBoard = board; value.mApp = board->mApp; }
            value.ResetTypeState(type);
        }
        auto payload = fields.Payload(16);
        if (type == GRIDITEM_SCARY_POT)
            payload(value.mPot.zombie, value.mPot.seed, value.mPot.type, value.mPot.sunCount);
        // Brain health shares storage with the state clock. Ignore its upper word.
        if (type == GRIDITEM_IZOMBIE_BRAIN && value.mGridItemState != GRIDITEM_STATE_BRAIN_SQUISHED)
        {
            auto health = fields.Payload(8);
            health(value.mBrainHealth);
        }
        else fields(value.mStateStartTimeNs);
        fields(value.mTransparencyTimeNs, value.mRootWorldX, value.mRootSample, value.mRootPeriodNs,
            value.mGridX, value.mGridY, value.mPosX, value.mPosY, value.mGoalX, value.mGoalY,
            value.mGridItemReanimID, value.mGridItemParticleID, value.mRootReanimID,
            value.mRootGeneration, value.mRootDirection, value.mRootLastOutputX,
            value.mRootChocolate, value.mHighlighted, value.mTransparencyIncreasing);
    }
    else
    {
        if constexpr (std::is_same_v<Type, Plant>)
        {
            SeedType type{};
            if constexpr (!Reading) type = value.mSeedType;
            fields(type);
            if (type < SEED_NONE || type >= NUM_SEED_TYPES) throw std::runtime_error("Invalid plant type");
            auto payload = fields.Payload(24);
            if (Plant::MagnetItemCount(type))
            {
                unsigned id = 0;
                if constexpr (!Reading) id = EncodeDat64Slot(value.mMagnet.runID);
                payload(id);
                if constexpr (Reading)
                {
                    auto* pool = board ? &board->mMagnetItems : detachedMagnets;
                    if (!pool) throw std::runtime_error("Missing magnet pool");
                    id = DecodeDat64Slot(id);
                    if (id != pool->InvalidID && pool->DataArrayRun(id).size() != Plant::MagnetItemCount(type))
                        throw std::runtime_error("Invalid magnet run");
                    value.ClearTypeState();
                    std::construct_at(&value.mMagnet, Plant::MagnetState{pool, 0, id});
                    value.mSeedType = type;
                }
                payload(value.mMagnet.startTimeNs);
            }
            else
            {
                if constexpr (Reading) value.ResetTypeState(type);
                if (value.IsBowlingNut())
                    payload(value.mBowling.mRootOriginX, value.mBowling.mRootBindingGeneration,
                        value.mBowling.mRootScale, value.mBowling.arrivalTimeNs);
                else if (Plant::HasPeaHeads(type)) payload(value.mHeads.ids);
                else if (type == SEED_POTATOMINE) payload(value.mPotatoLight);
                else if (type == SEED_SQUASH) payload(value.mSquash.targetX, value.mSquash.startRow, value.mSquash.target);
                else if (type == SEED_COBCANNON) payload(value.mCannon.targetX, value.mCannon.targetY);
                else if (type == SEED_TANGLEKELP) payload(value.mKelpTarget);
            }
            if (value.IsBowlingNut() && value.mBowling.arrivalTimeNs < 0)
                throw std::runtime_error("Invalid saved bowling arrival");
            fields(value.mPlantCol, value.mState, value.mPlantHealth, value.mPlantMaxHealth,
                value.mOnBungeeState, value.mImitaterType, value.mPottedPlantIndex,
                value.mShakeOffsetX, value.mShakeOffsetY, value.mSquished,
                value.mIsAsleep, value.mIsOnBoard, value.mHighlighted, value.mLaunchClockActive,
                value.mStateCountdown.mEndNs, value.mDisappearEndTimeNs, value.mSpecialEndTimeNs,
                value.mShootingEndTimeNs, value.mNextLaunchTimeNs, value.mLaunchWindowStartNs,
                value.mLaunchPeriodNs, value.mNextBlinkTimeNs, value.mRecentlyEatenEndTimeNs,
                value.mEatenFlashEndTimeNs, value.mBeghouledFlashEndTimeNs, value.mWakeUpEndTimeNs,
                value.mZenProductionCountdown.mEndNs, value.mBodyReanimID, value.mBlinkReanimID,
                value.mSleepingReanimID, value.mParticleID);
        }
        else if constexpr (std::is_same_v<Type, Pickup>)
        {
            // DAT64 v6.1 stores both enums and the hit dimensions as 32-bit integers.
            unsigned rawType = 0;
            if constexpr (!Reading) rawType = value.mType;
            fields(rawType);
            if (rawType > PICKUP_PRESENT_SURVIVAL_MODE)
                throw std::runtime_error("Invalid pickup type");
            const auto type = static_cast<PickupType>(rawType);
            auto payload = fields.Payload(8);
            if constexpr (Reading)
            {
                value.ResetTypeState(PICKUP_NONE);
                if (board) value.mBoard = board;
            }
            if (Pickup::HasGift(type))
            {
                unsigned gift = 0;
                if constexpr (!Reading) gift = EncodeDat64Slot(value.mGiftID);
                payload(gift);
                if constexpr (Reading)
                {
                    value.mGiftID = DecodeDat64Slot(gift);
                    if (!board || !board->mGiftPlants.DataArrayTryToGet(value.mGiftID))
                        throw std::runtime_error("Invalid saved gift ID");
                    value.mType = type;
                }
            }
            else
            {
                if constexpr (Reading) value.ResetTypeState(type);
                if (type == PICKUP_USABLE_SEED_PACKET) payload(value.mCard.seed, value.mCard.timesDropped);
                else payload(value.mOrigin.x, value.mOrigin.y);
            }
            clock(value.mFadeEndTimeNs, offsetof(Pickup, mFadeEndTimeNs));
            clock(value.mBirthTimeNs, offsetof(Pickup, mBirthTimeNs));
            clock(value.mDisappearStartTimeNs, offsetof(Pickup, mDisappearStartTimeNs));
            unsigned motion = 0, width = 0, height = 0;
            bool collecting = false, needsArrow = false, hasArrow = false, landed = false, visible = true;
            if constexpr (!Reading)
            {
                motion = value.mPickupMotion;
                width = value.mWidth;
                height = value.mHeight;
                collecting = value.mIsBeingCollected;
                needsArrow = value.mNeedsBouncyArrow;
                hasArrow = value.mHasBouncyArrow;
                landed = value.mHitGround;
                visible = value.mVisible;
            }
            float translationX = 0, translationY = 0;
            int row = -1;
            fields(value.mX, value.mY, value.mVelX, value.mVelY, value.mScale, value.mGroundY,
                motion, value.mAttachmentID, value.mCollectionDistance, value.mDrawPhase,
                collecting, needsArrow, hasArrow, landed,
                translationX, translationY, width, height, visible, row);
            if constexpr (Reading)
            {
                if (motion > PICKUP_MOTION_FROM_BOSS || width > UINT16_MAX || height > UINT16_MAX)
                    throw std::runtime_error("Invalid pickup motion or size");
                value.mPickupMotion = static_cast<PickupMotion>(motion);
                value.mWidth = static_cast<std::uint16_t>(width);
                value.mHeight = static_cast<std::uint16_t>(height);
                value.mIsBeingCollected = collecting;
                value.mNeedsBouncyArrow = needsArrow;
                value.mHasBouncyArrow = hasArrow;
                value.mHitGround = landed;
                value.mVisible = visible;
            }
        }
        else if constexpr (std::is_same_v<Type, Projectile>)
        {
            fields(value.mCreationTimeNs, value.mPosX, value.mPosY, value.mPosZ, value.mVelX,
                value.mVelY, value.mVelZ, value.mAccZ, value.mShadowY, value.mRotation, value.mRotationSpeed,
                value.mMotionType, value.mProjectileType, value.mDamageRangeFlags, value.mAttachmentID,
                value.mLastPortalX, value.mFirstTorchSlot, value.mOnHighGround);
            auto payload = fields.Payload(8);
            if (value.mProjectileType == PROJECTILE_COBBIG)
            {
                if constexpr (Reading) value.mCob = {};
                payload(value.mCob.x, value.mCob.row);
            }
            else if (value.mMotionType == MOTION_HOMING)
            {
                if constexpr (Reading) value.mTargetZombieID = ZombieID::ZOMBIEID_NULL;
                payload(value.mTargetZombieID);
            }
            else
            {
                if constexpr (Reading) value.mHitTorchwoodGridX = -1;
                payload(value.mHitTorchwoodGridX);
            }
        }
        else if constexpr (std::is_same_v<Type, Zombie>)
        {
            ZombieType type{};
            if constexpr (!Reading) type = value.mZombieType;
            fields(type);
            if (type < ZOMBIE_NORMAL || type >= NUM_ZOMBIE_TYPES) throw std::runtime_error("Invalid zombie type");
            if constexpr (Reading)
            {
                value.ResetTypeState(type, board ? std::span<Zombie::ZomBossState>(board->mZomBossStates)
                    : std::span<Zombie::ZomBossState>{});
                value.mGrabbedByKelp = false;
                value.mPendingAdditionalSpeedX = 0;
            }
            auto payload = fields.Payload(16);
            if (type == ZOMBIE_BUNGEE)
                payload(value.mBungee.mTargetCol, value.mBungee.mTargetPlantID,
                    value.mBungee.mHitUmbrella, value.mBungee.mBungeeDrawPhase);
            else if (type == ZOMBIE_DOOR) payload(value.mDoorRegripped);
            else if (Zombie::HasExtraHead(type)) payload(value.mSpecialHeadID);
            else if (type == ZOMBIE_ZAMBONI || type == ZOMBIE_CATAPULT) payload(value.mFlatTires);
            else if (type == ZOMBIE_DANCER || type == ZOMBIE_BOBSLED) payload(value.mFollowerZombieID);
            fields(value.mZombiePhase, value.mZombieRect, value.mZombieAttackRect,
                value.mMindControlled, value.mIsEating, value.mHasHead, value.mHasArm, value.mHasObject,
                value.mInPool, value.mOnHighGround, value.mBlowingAway, value.mYuckyFace,
                value.mVariant, value.mDroppedLoot, value.mPlayingSong, value.mZombieHeight,
                value.mFromWave, value.mVelX, value.mAltitude, value.mScaleZombie, value.mVelZ,
                value.mOriginalAnimRate, value.mBodyHealth, value.mBodyMaxHealth, value.mHelmType,
                value.mHelmHealth, value.mHelmMaxHealth, value.mShieldType, value.mShieldHealth,
                value.mShieldMaxHealth, value.mFlyingHealth, value.mUseLadderCol, value.mLastPortalX,
                value.mRelatedZombieID, value.mBodyReanimID, value.mMoweredReanimID, value.mAttachmentID,
                value.mAnimFrames, value.mFrame, value.mPhaseCounter.mEndNs, value.mSpritePhaseNs,
                value.mGroanCounter.mEndNs, value.mSummonCounter.mEndNs, value.mSpriteFramePeriodNs,
                value.mBirthTimeNs, value.mFadeEndTimeNs, value.mChilledEndTimeNs, value.mButteredEndTimeNs,
                value.mIceTrapEndTimeNs, value.mYuckyFaceStartTimeNs, value.mShotFlashEndTimeNs,
                value.mShieldFlashEndTimeNs, value.mShieldRecoilEndTimeNs,
                value.mRootOriginX, value.mRootBindingGeneration, value.mRootScale);
            if constexpr (Reading)
            {
                // Equipment intervals and the door's union member belong to a specific zombie.
                if (value.mShieldType != SHIELDTYPE_NONE &&
                    !(type == ZOMBIE_DOOR && value.mShieldType == SHIELDTYPE_DOOR) &&
                    !(type == ZOMBIE_NEWSPAPER && value.mShieldType == SHIELDTYPE_NEWSPAPER) &&
                    !(type == ZOMBIE_LADDER && value.mShieldType == SHIELDTYPE_LADDER))
                    throw std::runtime_error("Invalid shield for zombie type");
            }
            for (auto* motion : {&value.mVelocityX, &value.mVelocityY, &value.mAltitudeMotion})
                fields(motion->origin, motion->startTimeNs, motion->rate, motion->bound);
        }
        if constexpr (Reading)
        {
            if (board) { value.mApp = board->mApp; value.mBoard = board; }
        }
        if constexpr (!std::is_same_v<Type, Pickup>)
        {
            fields(value.mX, value.mY, value.mWidth, value.mHeight, value.mVisible, value.mRow);
            int placement = 0;
            if constexpr (!Reading) placement = value.LegacyPlacementOrder();
            fields(placement);
            if constexpr (Reading) value.RestoreLegacyPlacementOrder(placement);
        }
    }
    fields.Finish();
}

// Only a run's head has an ID. The high bit selects an eight-slot gold
// allocation. The low five bits preserve holes between the flying coins.
using MagnetPool = Plant::MagnetPool;
constexpr unsigned GoldBlock = 0x80;

template<class Fn>
void VisitMagnetRuns(MagnetPool& pool, const auto& heads, Fn visit)
{
    MagnetItem* head = nullptr;
    for (const auto poolSlot : heads)
    {
        head = &pool[poolSlot];
        const unsigned id = pool.DataArrayGetID(head);
        const auto run = pool.DataArrayRun(id);
        const bool gold = run.size() == MAX_MAGNET_ITEMS;
        const unsigned count = gold ? MAX_MAGNET_ITEMS : 1;
        unsigned mask = 0;
        for (unsigned i = 0; i < count; ++i)
            if (run[i].mItemType != MAGNET_ITEM_NONE)
                mask |= 1U << i;
        visit(id, gold, mask, run);
    }
}

inline size_t MagnetBlockSize(MagnetPool& pool, const auto& heads)
{
    size_t size = sizeof(unsigned);
    VisitMagnetRuns(pool, heads, [&](unsigned, bool, unsigned mask, auto) {
        size += 5 + std::popcount(mask) * sizeof(MagnetItem);
    });
    return size;
}

inline void WriteMagnetBlock(MagnetPool& pool, const auto& heads, std::span<unsigned char> bytes)
{
    PoolFields<false> write(bytes.data(), bytes.size());
    const unsigned next = pool.IsInitialized() ? pool.NextKey() : 1001U;
    write(next);
    VisitMagnetRuns(pool, heads, [&](unsigned id, bool gold, unsigned mask, auto run) {
        const auto tag = static_cast<unsigned char>(mask | (gold ? GoldBlock : 0));
        const unsigned saved = EncodeDat64Slot(id);
        write(saved, tag);
        for (; mask; mask &= mask - 1)
            write(run[std::countr_zero(mask)]);
    });
}

// The preflight pass records owner IDs without allocating or mutating a board.
struct SavedOwners
{
    std::array<unsigned, PARTICLE_POOL_CAPACITY> particles{};
    std::bitset<PARTICLE_POOL_CAPACITY> claimedParticles;
    std::array<unsigned, ATTACH_EFFECT_CAPACITY> attachments{};

    bool ClaimParticle(unsigned id)
    {
        const unsigned slot = id & DATA_ARRAY_INDEX_MASK;
        if (!id || slot >= particles.size() || particles[slot] != id || claimedParticles[slot])
            return false;
        claimedParticles.set(slot);
        --outstanding;
        return true;
    }

    std::array<unsigned, Plant::MagnetCapacity> magnets{};
    std::bitset<Plant::MagnetCapacity> gold;
    std::array<unsigned, GARDEN_GIFT_CAPACITY> gifts{};
    unsigned outstanding = 0;
    unsigned bosses = 0;

    bool Claim(auto& ids, unsigned id)
    {
        const unsigned slot = id & DATA_ARRAY_INDEX_MASK;
        if (!id || slot >= ids.size() || ids[slot] != id) return false;
        ids[slot] = 0;
        --outstanding;
        return true;
    }
};

inline bool ReadMagnetBlock(std::span<const unsigned char> bytes, SavedOwners* owners, MagnetPool* pool)
{
    if (bytes.size() < sizeof(unsigned)) return false;
    unsigned next;
    std::memcpy(&next, bytes.data(), sizeof(next));
    if (!next || next > UINT16_MAX) return false;
    bytes = bytes.subspan(sizeof(next));
    if (pool)
    {
        pool->DataArrayFreeAll();
        if (!pool->IsInitialized() && (!bytes.empty() || next != 1001U))
            pool->DataArrayInitialize();
        if (pool->IsInitialized()) pool->RestoreNextKey(next);
    }
    unsigned previousEnd = 0;
    while (!bytes.empty())
    {
        if (bytes.size() < 5) return false;
        unsigned id;
        std::memcpy(&id, bytes.data(), sizeof(id));
        const unsigned slot = id & DATA_ARRAY_INDEX_MASK;
        const bool gold = (bytes[4] & GoldBlock) != 0;
        unsigned mask = bytes[4] & ~GoldBlock;
        const unsigned capacity = gold ? Plant::MagnetRunSize : 1;
        if (!(id & DATA_ARRAY_KEY_MASK) || slot < previousEnd || slot % capacity ||
            slot + capacity > Plant::MagnetCapacity || mask >= (1U << (gold ? MAX_MAGNET_ITEMS : 1)))
            return false;
        previousEnd = slot + capacity;
        bytes = bytes.subspan(5);
        if (owners)
        {
            owners->magnets[slot] = id;
            owners->gold[slot] = gold;
            ++owners->outstanding;
        }
        if (pool && !pool->DataArrayRestoreContiguous(slot, gold ? MAX_MAGNET_ITEMS : 1)) return false;
        for (; mask; mask &= mask - 1)
        {
            if (bytes.size() < sizeof(MagnetItem)) return false;
            MagnetItem item;
            std::memcpy(&item, bytes.data(), sizeof(item));
            if (item.mItemType <= MAGNET_ITEM_NONE || item.mItemType > MAGNET_ITEM_PICK_AXE ||
                !std::isfinite(item.mPosX) || !std::isfinite(item.mPosY) ||
                !std::isfinite(item.mDestOffsetX) || !std::isfinite(item.mDestOffsetY) ||
                !std::isfinite(item.mVelocityX) || !std::isfinite(item.mVelocityY))
                return false;
            if (pool) (*pool)[slot + std::countr_zero(mask)] = item;
            bytes = bytes.subspan(sizeof(item));
        }
    }
    return true;
}

}
