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
// Fixed-width payloads exclude object pointers, ABI padding and pool metadata.
// The first word is the type. For magnet plants and gifts the next word is the
// raw pool slot. The remaining union bytes are zero-filled.
template<class T> inline constexpr size_t PoolRecordBytes = 0;
template<> inline constexpr size_t PoolRecordBytes<ParticleSlot> = 76;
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

unsigned SavedAttachmentHead(const AttachEffect* list);
unsigned SavedAttachmentHead(const SingleAttachment& child, bool animation);

// DAT64 6.11 stores the cel as a float and derives texture bindings at draw time.
void WriteBlendPose(unsigned char* output, const ReanimatorTransform& pose);
bool ReadBlendPose(ReanimatorTransform& pose, const unsigned char* input);

unsigned SavedReanimationType(ReanimationType type) noexcept;
ReanimationType RuntimeReanimationType(unsigned saved);

// Level files and the lineup editors use 16:16 actor IDs with zero as null.
unsigned SavedActorID(unsigned id) noexcept;
unsigned SavedActorID(ZombieID id) noexcept;

template<bool Reading>
class PoolFields
{
    using Byte = std::conditional_t<Reading, const unsigned char, unsigned char>;
    Byte* cursor;
    Byte* end;
    unsigned (*savedSlot)(unsigned);

    template<class T> void Field(T& value)
    {
        using Value = std::remove_cv_t<T>;
        static_assert(std::is_trivially_copyable_v<Value> && !std::is_pointer_v<Value>);
        // Bind resolves each saved key after all child pools have been restored.
        if constexpr (std::is_same_v<Value, AttachmentRef>)
        {
            if constexpr (Reading)
            {
                std::uint32_t key;
                Field(key);
                value.slot = key;
            }
            else
            {
                const auto key = SavedAttachmentHead(value.Get());
                Field(key);
            }
            return;
        }
        if (size_t(end - cursor) < sizeof(value))
            throw std::logic_error("Pool record overflow");
        if constexpr (Reading)
        {
            if constexpr (std::is_same_v<Value, bool>)
                if (*cursor > 1) throw std::runtime_error("Invalid saved flag");
            std::memcpy(&value, cursor, sizeof(value));
            if constexpr (std::is_floating_point_v<Value>)
                if (!std::isfinite(value)) throw std::runtime_error("Invalid saved coordinate or rate");
        }
        else if constexpr (std::is_same_v<std::remove_all_extents_t<Value>, PlantID> ||
                           std::is_same_v<std::remove_all_extents_t<Value>, ZombieID>)
        {
            if constexpr (std::is_array_v<Value>)
            {
                for (auto id : value)
                    Field(id);
                return;
            }
            else
            {
                // Standalone record checks keep native IDs. Full saves map all
                // object references before the record leaves the running board.
                const unsigned id = savedSlot ? SavedActorID(value) : static_cast<unsigned>(value);
                std::memcpy(cursor, &id, sizeof(id));
            }
        }
        else if constexpr (std::is_same_v<std::remove_all_extents_t<Value>, ReanimationID>)
        {
            if constexpr (std::is_array_v<Value>)
            {
                for (auto id : value)
                    Field(id);
                return;
            }
            else
            {
                const unsigned slot = savedSlot ? savedSlot(value) : static_cast<unsigned>(value);
                std::memcpy(cursor, &slot, sizeof(slot));
            }
        }
        else
            std::memcpy(cursor, &value, sizeof(value));
        cursor += sizeof(value);
    }

public:
    PoolFields(Byte* bytes, size_t length, unsigned (*slot)(unsigned) = nullptr)
        : cursor(bytes), end(bytes + length), savedSlot(slot) {}

    template<class... T> void operator()(T&&... fields) { (Field(fields), ...); }

    void Single(auto& child, bool animation)
    {
        if constexpr (Reading)
        {
            unsigned key;
            Field(key);
            child.SetPendingKey(key);
        }
        else
        {
            const auto key = SavedAttachmentHead(child, animation);
            Field(key);
        }
    }

    PoolFields Payload(size_t size)
    {
        if (size_t(end - cursor) < size) throw std::logic_error("Pool payload overflow");
        PoolFields fields(cursor, size, savedSlot);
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
void TransferActorPlacement(PoolFields<Reading>& fields, T& value);

template<bool Reading, typename CatalogID, typename Form>
void TransferActorType(PoolFields<Reading>& fields, CatalogID& type, Form& form, ActorRoster roster);

template<bool Reading, class T>
void TransferPoolRecord(PoolFields<Reading> fields, T& value, Board* board = nullptr,
    Plant::MagnetPool* detachedMagnets = nullptr, std::int64_t sampleTime = 0,
    ReanimationID* restoredBody = nullptr, ActorRoster roster = ActorRoster::Standard)
{
    using Type = std::remove_const_t<T>;
    // These clocks may belong to a visual timeline that restarts on load.
    auto clock = [&](auto& member, size_t offset) {
        std::int64_t time = 0;
        if constexpr (!Reading && std::is_same_v<Type, Pickup>)
            time = SaveClockProjection::Encode(value, offset, member, sampleTime);
        else if constexpr (!Reading && SaveClockProjection::Supported<Type>)
            time = SaveClockProjection::Encode(value, offset, member);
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
    else if constexpr (std::is_same_v<Type, ParticleSlot>)
    {
        auto& [particle, links] = value;
        std::int64_t birth = 0, animationBirth = 0;
        std::uint32_t source = UINT32_MAX;
        if constexpr (!Reading)
        {
            birth = ReanimClock::Subtract(particle.mBirthTimeNs, sampleTime);
            animationBirth = ReanimClock::Subtract(particle.mAnimationBirthTimeNs, sampleTime);
            if (links.fadeSource != NO_PARTICLE_SLOT)
                source = links.fadeSource;
        }
        fields(particle.mParticleDurationNs, birth, animationBirth, particle.mAnimationSampleIntegral,
            particle.mRandomSeed, particle.mVelocity.x, particle.mVelocity.y, particle.mPosition.x, particle.mPosition.y,
            particle.mImageFrame, particle.mSpinPosition, particle.mSpinVelocity, source, particle.mCrossFadeDurationNs);
        if constexpr (Reading)
        {
            if (animationBirth > 0 || particle.mAnimationSampleIntegral < 0 ||
                particle.mAnimationSampleIntegral >= ParticleClock::Cycle)
                throw std::runtime_error("Invalid particle animation clock");
            if (source != UINT32_MAX && source >= PARTICLE_POOL_CAPACITY)
                throw std::runtime_error("Invalid particle fade source");
            particle.mBirthTimeNs = birth;
            particle.mAnimationBirthTimeNs = animationBirth;
            links = {};
            if (source != UINT32_MAX)
                links.fadeSource = source;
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
        // 0/1 are the original active/retired codes. New records keep the stable binding.
        std::uint8_t binding = static_cast<std::uint8_t>(value.mLocalSlot + 2);
        fields(value.mDefinitionIndex, value.mSystemPositionBound, value.mCrossFadeEmitterID,
            value.mSpawnRemainder, birth, value.mSystemDurationNs, value.mSystemPositionOriginX,
            value.mSystemPositionOriginY, fade, value.mSystemCenter.x, value.mSystemCenter.y,
            value.mParticlesSpawned, value.mColorOverride, value.mScaleOverride,
            value.mFrameOverride, value.mInterpolationSeed, binding, value.mExtraAdditiveDrawOverride);
        if constexpr (Reading)
        {
            if (value.mSpawnRemainder <= -ParticleClock::Cycle || value.mSpawnRemainder >= ParticleClock::Cycle)
                throw std::runtime_error("Invalid emitter remainder");
            if (binding >= MAX_EMITTERS_PER_CLUSTER + 2)
                throw std::runtime_error("Invalid emitter binding");
            value.mLocalSlot = static_cast<std::uint8_t>(binding - 2);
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
        // DAT64 stores the three ladder images before the two upper-arm images.
        // Runtime axes follow the new draw order (upper arm, then ladder).
        unsigned savedType = 0;
        if constexpr (!Reading)
            savedType = SavedReanimationType(value.mReanimationType);
        fields(savedType);
        if constexpr (Reading)
            value.mReanimationType = RuntimeReanimationType(savedType);

        auto variant = value.mVariant;
        if constexpr (!Reading)
        {
            const auto image = value.ImageVariant();
            if (value.mReanimationType == REANIM_LADDER && image < 6)
                variant = (variant & 0xffff0000u) | ((image % 2) * 3 + image / 2);
        }
        fields(variant);
        if constexpr (Reading)
        {
            const auto image = variant & 0xffffu;
            if (value.mReanimationType == REANIM_LADDER && image < 6)
                variant = (variant & 0xffff0000u) | ((image % 3) * 2 + image / 3);
            value.mVariant = variant;
        }
        fields(value.mStartTimeNs, value.mFramePeriodNs,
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
            value.ResetTypeState(type);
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
        if constexpr (std::is_same_v<Type, Projectile>)
        {
            fields(value.mCreationTimeNs, value.mPosX, value.mPosY, value.mPosZ, value.mVelX,
                value.mVelY, value.mVelZ, value.mAccZ, value.mShadowY, value.mRotation, value.mRotationSpeed,
                value.mMotionType, value.mProjectileType, value.mDamageRangeFlags);
            fields.Single(value.mAttachments, value.mProjectileType == PROJECTILE_FIREBALL);
            fields(value.mLastPortalX, value.mFirstTorchSlot, value.mOnHighGround);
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
        else if constexpr (std::is_same_v<Type, Plant>)
        {
            auto& ability = value.Ability();
            auto& appearance = value.Appearance();
            SeedType type{};
            PlantForm form{};
            if constexpr (!Reading)
            {
                type = value.mSeedType;
                form = value.mForm;
            }
            TransferActorType(fields, type, form, roster);
            auto payload = fields.Payload(24);
            if (Plant::MagnetItemCount(type))
            {
                // DAT64 slot references use 32 bits, including the null sentinel.
                unsigned id = UINT32_MAX;
                if constexpr (!Reading)
                    if (ability.mMagnet.runID != Plant::MagnetPool::InvalidID)
                        id = ability.mMagnet.runID;
                payload(id);
                if constexpr (Reading)
                {
                    auto* pool = board ? &BoardState::magnetItems : detachedMagnets;
                    if (!pool) throw std::runtime_error("Missing magnet pool");
                    auto slot = Plant::MagnetPool::InvalidID;
                    if (id != UINT32_MAX)
                    {
                        if (id >= Plant::MagnetCapacity)
                            throw std::runtime_error("Invalid magnet head");
                        slot = static_cast<Plant::MagnetPool::SlotIndex>(id);
                        for (unsigned i = 0; i < Plant::MagnetItemCount(type); ++i)
                            if (!pool->IsAllocated(id + i))
                                throw std::runtime_error("Invalid magnet run");
                    }
                    value.ClearTypeState();
                    std::construct_at(&ability.mMagnet, Plant::MagnetState{pool, 0, slot});
                    value.mSeedType = type;
                }
                payload(ability.mMagnet.startTimeNs);
            }
            else
            {
                if constexpr (Reading) value.ResetTypeState(type);
                if (value.HasBowlingState())
                    payload(ability.mBowling.mRootOriginX, ability.mBowling.mRootBindingGeneration,
                        ability.mBowling.mRootScale, ability.mBowling.arrivalTimeNs);
                else if (Plant::HasPeaHeads(type)) payload(ability.mHeads.ids);
                else if (type == SEED_POTATOMINE) payload(ability.mPotatoLight);
                else if (type == SEED_SQUASH) payload(ability.mSquash.targetX, ability.mSquash.startRow, ability.mSquash.target);
                else if (type == SEED_COBCANNON) payload(ability.mCannon.targetX, ability.mCannon.targetY);
                else if (type == SEED_TANGLEKELP) payload(ability.mKelpTarget);
            }
            if constexpr (Reading) value.mForm = form;
            if (value.HasBowlingState() && ability.mBowling.arrivalTimeNs < 0)
                throw std::runtime_error("Invalid saved bowling arrival");
            ReanimationID body = REANIMATIONID_NULL;
            if constexpr (!Reading) body = value.BodyReanimID();
            // DAT64 stores the bungee state in a 32-bit field.
            std::uint32_t bungee = 0;
            if constexpr (!Reading) bungee = value.mOnBungeeState;
            bool squished = false;
            if constexpr (!Reading) squished = value.IsSquished();
            fields(value.mPlantCol, value.mState, value.mPlantHealth, value.mPlantMaxHealth,
                bungee, appearance.mImitaterType, appearance.mPottedPlantIndex,
                appearance.mShakeOffsetX, appearance.mShakeOffsetY, squished,
                value.mIsAsleep, value.mIsOnBoard, value.mHighlighted, value.LaunchClockActive(),
                value.StateCountdown().mEndNs, ability.mDisappearEndTimeNs, value.SpecialEndTimeNs(),
                value.ShootingEndTimeNs(), value.NextLaunchTimeNs(), value.LaunchWindowStartNs(),
                ability.mLaunchPeriodNs, value.NextBlinkTimeNs(), ability.mRecentlyEatenEndTimeNs,
                appearance.mEatenFlashEndTimeNs, appearance.mBeghouledFlashEndTimeNs, ability.mWakeUpEndTimeNs,
                ability.mZenProductionCountdown.mEndNs, body, value.mBlinkReanimID,
                value.mSleepingReanimID, value.AttachedParticleID());
            if constexpr (Reading)
            {
                if (restoredBody) *restoredBody = body;
                else if (value.mActorSlot >= PLANT_POOL_CAPACITY) value.BindStandaloneBody(body);
                if (bungee > RISING_WITH_BUNGEE)
                    throw std::runtime_error("Invalid plant bungee state");
                value.mOnBungeeState = static_cast<PlantOnBungeeState>(bungee);
                value.SetSquished(squished);
            }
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
            // DAT64 6.11 has separate velocity, origin and distance fields.
            // Decode into temporaries until both type and collection state are known.
            Pickup::Velocity velocity{};
            Pickup::CollectionOrigin origin{};
            float distance = 0;
            const bool hasPayload = Pickup::HasGift(type) || type == PICKUP_USABLE_SEED_PACKET;
            if constexpr (!Reading)
            {
                if (!hasPayload) distance = value.mCollectionDistance;
                if (value.mIsBeingCollected && !hasPayload) origin = value.mOrigin;
                else velocity = value.mVelocity;
            }
            auto payload = fields.Payload(8);
            if constexpr (Reading)
                value.ResetTypeState(board, PICKUP_NONE);
            if (Pickup::HasGift(type))
            {
                unsigned giftID = UINT32_MAX;
                if constexpr (!Reading) giftID = value.mGiftID;
                payload(giftID);
                if constexpr (Reading)
                {
                    if (!board || !BoardState::giftPlants.IsAllocated(giftID))
                        throw std::runtime_error("Invalid saved gift ID");
                    value.mGiftID = static_cast<std::uint16_t>(giftID);
                    value.mType = type;
                }
            }
            else
            {
                if constexpr (Reading) value.ResetTypeState(board, type);
                if (type == PICKUP_USABLE_SEED_PACKET)
                {
                    std::int32_t rawSeed = SEED_NONE;
                    int drops = 0;
                    if constexpr (!Reading)
                    {
                        rawSeed = value.mCard.seed;
                        drops = value.mCard.timesDropped;
                    }
                    payload(rawSeed, drops);
                    if constexpr (Reading)
                    {
                        if (rawSeed < INT16_MIN || rawSeed > INT16_MAX)
                            throw std::runtime_error("Invalid pickup seed");
                        value.mCard = {static_cast<SeedType>(rawSeed), std::min(static_cast<unsigned>(drops), unsigned{UINT16_MAX})};
                    }
                }
                else payload(origin.x, origin.y);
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
            }
            float translationX = 0, translationY = 0;
            int row = -1;
            fields(value.mX, value.mY, velocity.x, velocity.y, value.mScale, value.mGroundY,
                motion);
            fields.Single(value.mAttachments, false);
            fields(distance, value.mDrawPhase,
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
                if (!hasPayload) value.mCollectionDistance = distance;
                if (collecting && !hasPayload) value.mOrigin = origin;
                else value.mVelocity = velocity;
                value.mNeedsBouncyArrow = needsArrow;
                value.mHasBouncyArrow = hasArrow;
                value.mHitGround = landed;
            }
        }
        else if constexpr (std::is_same_v<Type, Zombie>)
        {
            auto& visual = value.Visuals();
            ZombieType type{};
            ZombieForm form{};
            if constexpr (!Reading)
            {
                type = visual.mZombieType;
                form = value.mForm;
            }
            TransferActorType(fields, type, form, roster);
            if constexpr (Reading)
            {
                value.ResetTypeState(type, board ? std::span<Zombie::ZomBossState>(BoardState::zomBossStates)
                    : std::span<Zombie::ZomBossState>{});
                value.mForm = form;
                value.mGrabbedByKelp = false;
                value.mPendingAdditionalSpeedX = 0;
            }
            auto payload = fields.Payload(16);
            if (type == ZOMBIE_BUNGEE)
                payload(value.mBungee.mTargetCol, value.mBungee.mTargetPlantID,
                    value.mBungee.mHitUmbrella, value.mBungee.mBungeeDrawPhase);
            else if (type == ZOMBIE_SQUASH_HEAD)
                payload(value.mLaunchedSquashID);
            else if (type == ZOMBIE_ZAMBONI || type == ZOMBIE_CATAPULT) payload(value.mFlatTires);
            else if (type == ZOMBIE_DANCER || type == ZOMBIE_BOBSLED) payload(value.mFollowerZombieID);
            ReanimationID body = REANIMATIONID_NULL;
            if constexpr (!Reading) body = value.BodyReanimID();
            // DAT64 6.11 reserves three eight-byte spans in the old actor record.
            std::uint64_t reserved = 0;
            fields(visual.mZombiePhase, value.mZombieRect, value.mZombieAttackRect,
                visual.mMindControlled, visual.mIsEating, value.mHasHead, value.mHasArm, visual.mHasObject,
                visual.mInPool, visual.mOnHighGround, value.mBlowingAway, value.mYuckyFace,
                value.mVariant, value.mDroppedLoot, value.mPlayingSong, visual.mZombieHeight,
                visual.mFromWave, value.mVelX, visual.mAltitude, visual.mScaleZombie, value.mVelZ,
                value.mOriginalAnimRate, value.mBodyHealth, value.mBodyMaxHealth, value.mHelmType,
                value.mHelmHealth, value.mHelmMaxHealth, visual.mShieldType, value.mShieldHealth,
                value.mShieldMaxHealth, value.mFlyingHealth, value.mUseLadderCol, value.mLastPortalX,
                value.mRelatedZombieID, body, value.mMoweredReanimID, visual.mAttachments,
                reserved, value.mPhaseCounter.mEndNs, reserved,
                value.mGroanCounter.mEndNs, value.mSummonCounter.mEndNs, reserved,
                value.mBirthTimeNs, visual.mFadeEndTimeNs, visual.mChilledEndTimeNs, visual.mButteredEndTimeNs,
                visual.mIceTrapEndTimeNs, value.mYuckyFaceStartTimeNs, visual.mShotFlashEndTimeNs,
                visual.shield.flashEndNs, visual.shield.recoilEndNs,
                value.mRootOriginX, value.mRootBindingGeneration, value.mRootScale);
            if constexpr (Reading)
            {
                // Earlier bowling saves widened every pre-vault attack by 200 px.
                // Reach now depends on the target, including in a mixed lineup.
                if (type == ZOMBIE_POLEVAULTER && value.mZombieAttackRect == Rect(-229, 0, 270, 115))
                    value.mZombieAttackRect = Zombie::PoleVaultAttack;
                if (restoredBody) *restoredBody = body;
                else if (value.mActorSlot >= ZOMBIE_POOL_CAPACITY) value.BindStandaloneBody(body);
            }
            if constexpr (Reading)
            {
                // Each shield draws ranges from its own zombie definition.
                if (visual.mShieldType != SHIELDTYPE_NONE &&
                    !(type == ZOMBIE_DOOR && visual.mShieldType == SHIELDTYPE_DOOR) &&
                    !(type == ZOMBIE_NEWSPAPER && visual.mShieldType == SHIELDTYPE_NEWSPAPER) &&
                    !(type == ZOMBIE_LADDER && visual.mShieldType == SHIELDTYPE_LADDER))
                    throw std::runtime_error("Invalid shield for zombie type");
            }
            for (auto* motion : {&value.mVelocityX, &value.mVelocityY, &value.mAltitudeMotion})
                fields(motion->origin, motion->startTimeNs, motion->rate, motion->bound);
        }
        if constexpr (!std::is_same_v<Type, Pickup>)
            TransferActorPlacement(fields, value);
    }
    fields.Finish();
}

// The owner supplies the length. Only the five logical gold slots appear on disk.
using MagnetPool = Plant::MagnetPool;
constexpr unsigned GoldBlock = 0x80;
using MagnetHeads = std::array<std::uint8_t, Plant::MagnetCapacity>;

template<class Fn>
void VisitMagnetRuns(const MagnetPool& pool, const MagnetHeads& heads, Fn visit)
{
    unsigned end = 0;
    unsigned owned = 0;
    for (unsigned id = 0; id < pool.AllocationEnd(); ++id)
    {
        const unsigned count = heads[id];
        if (!count)
            continue;
        const bool gold = count == MAX_MAGNET_ITEMS;
        if ((!gold && count != 1) || id < end || count > pool.AllocationEnd() - id)
            throw std::runtime_error("Invalid magnet ownership");
        end = id + count;
        owned += count;
        for (unsigned i = id; i < end; ++i)
            if (!pool.IsAllocated(i))
                throw std::runtime_error("Missing magnet item");
        const std::span<const MagnetItem> run(&pool[id], count);
        unsigned mask = 0;
        for (unsigned i = 0; i < count; ++i)
            if (run[i].mItemType != MAGNET_ITEM_NONE)
                mask |= 1U << i;
        visit(id, gold, mask, run);
    }
    if (owned != pool.Size())
        throw std::runtime_error("Unowned magnet item");
}

inline size_t MagnetBlockSize(const MagnetPool& pool, const MagnetHeads& heads)
{
    size_t size = 0;
    VisitMagnetRuns(pool, heads, [&](unsigned, bool, unsigned mask, auto) {
        size += 5 + std::popcount(mask) * sizeof(MagnetItem);
    });
    return size;
}

inline void WriteMagnetBlock(const MagnetPool& pool, const MagnetHeads& heads, std::span<unsigned char> bytes)
{
    PoolFields<false> write(bytes.data(), bytes.size());
    VisitMagnetRuns(pool, heads, [&](unsigned id, bool gold, unsigned mask, auto run) {
        const auto tag = static_cast<unsigned char>(mask | (gold ? GoldBlock : 0));
        write(id, tag);
        for (; mask; mask &= mask - 1)
            write(run[std::countr_zero(mask)]);
    });
}

// The preflight pass records owner IDs without allocating or mutating a board.
struct SavedOwners
{
    // Allocate only the range covered by this save, not all 256 runtime pages.
    std::vector<bool> particles;
    struct ParticleFade
    {
        std::uint32_t source = NO_PARTICLE_SLOT;
        std::uint32_t cluster = NO_PARTICLE_SLOT;
    };
    std::vector<ParticleFade> particleFades;
    std::vector<bool> boardClusters;
    static constexpr unsigned ClusterIdLimit = PARTICLE_CLUSTER_CAPACITY;
    std::vector<bool> attachedClusters;

    bool RegisterBoardCluster(unsigned slot)
    {
        if (slot == PARTICLECLUSTERID_NULL) return true;
        if (slot >= ClusterIdLimit) return false;
        if (slot >= boardClusters.size()) boardClusters.resize(slot + 1);
        if (boardClusters[slot]) return false;
        boardClusters[slot] = true;
        return true;
    }
    std::bitset<Plant::MagnetCapacity> magnets;
    std::bitset<Plant::MagnetCapacity> gold;
    std::bitset<GARDEN_GIFT_CAPACITY> gifts;
    unsigned outstanding = 0;
    unsigned bosses = 0;

    bool Claim(auto& slots, unsigned slot)
    {
        if (slot >= slots.size() || !slots[slot]) return false;
        slots[slot] = false;
        --outstanding;
        return true;
    }
};

inline bool ReadMagnetBlock(std::span<const unsigned char> bytes, SavedOwners* owners, MagnetPool* pool)
{
    if (pool)
    {
        while (pool->Size())
            pool->Free(pool->AllocationEnd() - 1);
    }
    unsigned previousEnd = 0;
    while (!bytes.empty())
    {
        if (bytes.size() < 5) return false;
        unsigned slot;
        std::memcpy(&slot, bytes.data(), sizeof(slot));
        const bool gold = (bytes[4] & GoldBlock) != 0;
        unsigned mask = bytes[4] & ~GoldBlock;
        const unsigned capacity = gold ? Plant::MagnetRunSize : 1;
        if (slot < previousEnd ||
            slot > Plant::MagnetCapacity - capacity || mask >= (1U << (gold ? MAX_MAGNET_ITEMS : 1)))
            return false;
        previousEnd = slot + capacity;
        bytes = bytes.subspan(5);
        if (owners)
        {
            owners->magnets.set(slot);
            owners->gold[slot] = gold;
            ++owners->outstanding;
        }
        if (pool)
            for (unsigned i = 0; i < capacity; ++i)
                if (pool->RestoreAt(slot + i) == MagnetPool::InvalidID)
                    return false;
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
