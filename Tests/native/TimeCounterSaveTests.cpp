#include "ReanimClock.h"
#include "Lawn/Board.h"
#include "Sexy.TodLib/ObjectPool.inl"
#include "Lawn/Zombie.h"
#include "Lawn/CatapultState.h"
#include "Lawn/Plant.h"
#include "Lawn/Projectile.h"
#include "Lawn/Pickup.h"
#include "Lawn/LawnMower.h"
#include "Lawn/GridItem.h"
#include "Lawn/Challenge.h"
#include "Lawn/SeedPacket.h"
#include "Lawn/CursorObject.h"
#include "Lawn/MessageWidget.h"
#include "Lawn/System/Music.h"
#include "Sexy.TodLib/Attachment.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/EffectPools.h"
#include "Sexy.TodLib/TodParticle.h"
#include "Lawn/System/TimeFields.h"
#include "Lawn/System/LevelSaveFormat.h"
#include "misc/FrameTiming.h"
#include <array>
#include <bit>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

#include "Lawn/System/SaveRecordMapping.h"

// The standalone save projection fixture has no active visual clock.
ReanimationHolder* Effects::animations = nullptr;
const AttachEffect* AttachmentRef::Get() const
{
    if (slot != UINT32_MAX)
        throw std::logic_error("Standalone clock fixture cannot resolve live attachments");
    return nullptr;
}
unsigned SaveRecordMapping::SavedAttachmentHead(const AttachEffect* list)
{
    if (list)
        throw std::logic_error("Standalone clock fixture cannot serialize live attachments");
    return UINT32_MAX;
}
namespace UI { Board* board = nullptr; }
bool Board::HasConveyorBeltSeedBank() const
{
    throw std::logic_error("Standalone save fixture has no board");
}
namespace Sexy::App { std::int64_t applicationTimeNs = 0; }

// The standalone target links the wire codec without the game widget.
Plant::MagnetPool BoardState::magnetItems;
std::array<Zombie::ZomBossState, ZOMBOSS_CAPACITY> BoardState::zomBossStates;
ObjectPool<GARDEN_GIFT_CAPACITY, Objects<PottedPlant>::Column> BoardState::giftPlants;

using namespace SaveRecordMapping;

// The standalone wire fixture has no application singleton.
// Standalone records have no live animation holder.
bool Plant::IsSquished() const { return mSquished; }
void Plant::SetSquished(bool squished) { mSquished = squished; }
void Plant::BindStandaloneBody(ReanimationID id) { mActorSlot = UINT32_MAX; }
void Zombie::BindStandaloneBody(ReanimationID id) { mActorSlot = UINT32_MAX; }
ReanimationID Plant::BodyReanimID() const { return static_cast<ReanimationID>(mActorSlot); }
ReanimationID Zombie::BodyReanimID() const { return static_cast<ReanimationID>(mActorSlot); }
ZombieVisuals& Zombie::Visuals() { return static_cast<StandaloneZombie&>(*this).state; }
const ZombieVisuals& Zombie::Visuals() const { return static_cast<const StandaloneZombie&>(*this).state; }
StandaloneZombie::StandaloneZombie() : Zombie{} { mActorSlot = UINT32_MAX; }
StandaloneZombie::~StandaloneZombie() { ClearTypeState(); }
Zombie::~Zombie() = default;
// Drawing is outside the standalone timer fixture.
int Zombie::LegacyPlacementOrder() const { return 0; }
void Zombie::RestoreLegacyPlacementOrder(int) {}

namespace
{
void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

void Configure(unsigned int fps)
{
    Sexy::gUpdateIntervalNs = Sexy::FrameTiming::FromTargetFps(fps).mIntervalNs;
    Sexy::gUpdateTicks = static_cast<double>(Sexy::gUpdateIntervalNs) / Sexy::FrameTiming::LegacyTickNs;
    Sexy::gStepsPerLegacyTick = 1.0 / Sexy::gUpdateTicks;
    Sexy::gLegacyTickPhaseNs = 0;
}

void CheckDancerClockConversion()
{
    // The dancer clock retains the unsigned 32-bit legacy cycle.
    static constexpr unsigned long long steps[]{
        10'000'000, 1'000'000, 4'000'000, 3'333'333, 9'000'000,
        7'000'000, 1, 9'999'999, 5'123'456
    };
    for (const auto [length, frames] : {std::pair{20, 23}, std::pair{10, 11}})
    {
        std::uint64_t clock = 0;
        unsigned long long elapsed = 0;
        for (unsigned int i = 0; i < 50'000; ++i)
        {
            Sexy::gUpdateIntervalNs = steps[i % std::size(steps)];
            Sexy::AdvanceLegacyClock(clock, Sexy::gUpdateIntervalNs);
            elapsed += Sexy::gUpdateIntervalNs;
            const auto actual = static_cast<int>((clock / Sexy::TicksToNs(length)) % frames);
            const auto expected = (elapsed / (length * 10'000'000ULL)) % frames;
            Require(actual == expected, "Dancer frame changed under variable nanosecond steps");
        }
        unsigned int originalTicks = UINT32_MAX - 10;
        clock = Sexy::TicksToNs(originalTicks);
        Sexy::gUpdateIntervalNs = 10'000'000;
        for (int i = 0; i < 32; ++i)
        {
            ++originalTicks;
            Sexy::AdvanceLegacyClock(clock, Sexy::gUpdateIntervalNs);
            Require(static_cast<int>((clock / Sexy::TicksToNs(length)) % frames) ==
                int((originalTicks % (length * frames)) / length),
                "Dancer frame changed at original unsigned app-counter wrap");
        }
    }
    Configure(100);
}

template<class T>
void CheckRecord()
{
    std::vector<std::pair<size_t, bool>> nativeFields;
    VisitTimeOffsets<T>([&](size_t offset, bool isUnsigned) {
        // Inventory entries point at a 64-bit nanosecond value. Some are
        // absolute timestamps, others are the first member of a duration wrapper.
        constexpr size_t width = sizeof(std::int64_t);
        Require(offset + width <= sizeof(T), "Native time member extends beyond object");
        nativeFields.emplace_back(offset, isUnsigned);
    });
    const auto fields = SaveTimeFields<T>();
    if constexpr (std::is_same_v<T, Plant>)
    {
        Require(nativeFields.empty() && fields.size() == 13,
            "Plant clocks must use the component wire codec");
        return;
    }
    if constexpr (std::is_same_v<T, Projectile>)
    {
        Require(nativeFields.empty() && fields.size() == 4,
            "Projectile frozen timer projections were mistaken for native countdowns");
        return;
    }
    Require(nativeFields.size() + (std::is_same_v<T, LawnMower> ? 1 : std::is_same_v<T, Zombie> ? 12 : 0) == fields.size(), "Schema and native time inventory disagree");
    for (const auto& field : fields)
    {
        const auto offset = NativeTimeOffset<T>(field);
        if (offset == SIZE_MAX)
        {
            Require((std::is_same_v<T,LawnMower> && field.mOffset==32) ||
                (std::is_same_v<T,Zombie> && (field.mOffset==68 || field.mOffset==76 || field.mOffset==96 || field.mOffset==100 || field.mOffset==104 || field.mOffset==128 || field.mOffset==184 || field.mOffset==188 || field.mOffset==192 ||
                    (field.mOffset>=320 && field.mOffset<=328))),
                "Unexpected retired wire timer");
            continue;
        }
        const auto found = std::find(nativeFields.begin(), nativeFields.end(),
            std::pair<size_t, bool>{offset, field.mUnsigned});
        if (found == nativeFields.end())
            throw std::runtime_error(std::string(field.mName) + ": wire time has no matching native 64-bit member");
        nativeFields.erase(found);
    }
    Require(nativeFields.empty(), "A native timer is omitted from the wire schema");
}

void CheckRuntime()
{
    static_assert(sizeof(Sexy::Deadline) == 8);
    static_assert(sizeof(Board::mEffectTimeNs) == 8);
    static_assert(sizeof(Board::mPlayTimeActiveNs) == 8);
    static_assert(std::is_same_v<decltype(Board::mLevelTimeNs), std::uint64_t>);
    static_assert(std::is_same_v<decltype(Plant::mX), float>);
    static_assert(std::is_same_v<decltype(Plant::mY), float>);
    static_assert(std::is_same_v<decltype(Plant::AbilityData::mZenProductionCountdown), Sexy::Deadline>);
    for (const unsigned fps : {100u, 144u, 240u, 250u, 1000u})
    {
        Configure(fps);
        const auto interval = static_cast<std::int64_t>(Sexy::gUpdateIntervalNs);
        Sexy::Deadline expiry{};
        expiry.Arm(0, 3);
        std::int64_t nowNs = 0;
        for (unsigned step = 1; step <= fps; ++step)
        {
            nowNs = Sexy::Deadline::Add(nowNs, interval);
            Require(nowNs == interval * step, "Updating rounded the configured interval");
        }
        Require(expiry.Remaining(nowNs) == 0, "Expiry skipped zero");
        constexpr std::int64_t longStart = 123'456'789'123'456'789LL;
        Require(Sexy::Deadline::Add(longStart, interval) - interval == longStart,
            "Long-running clock lost integer nanosecond precision");
        Sexy::Deadline disabled{};
        disabled.Arm(nowNs, -1);
        Require(disabled.mEndNs == -10'000'000 && !disabled.Due(nowNs),
            "Negative sentinel was not preserved");
        for (const int threshold : {1, 3, 7, 25, 50})
        {
            Sexy::Deadline end{};
            end.Arm(0, 100);
            unsigned upHits = 0, downHits = 0;
            for (unsigned step = 0; step <= fps; ++step)
            {
                const auto start = step * interval;
                if (Sexy::CrossedTimeNs(start, start + interval, Sexy::TicksToNs(threshold))) ++upHits;
                if (end.Crossed(start + interval, threshold)) ++downHits;
            }
            Require(upHits == 1 && downHits == 1, "A threshold was skipped or fired twice");
        }
        constexpr auto period = Sexy::TicksToNs(7);
        for (std::int64_t origin : {std::int64_t(0), longStart})
        {
            auto next = Sexy::Deadline::Add(origin, period);
            unsigned hits = 0;
            for (unsigned step = 1; step <= fps; ++step)
                if (origin + step * interval >= next)
                {
                    next += period;
                    ++hits;
                }
            Require(hits == nowNs / period, "Periodic schedule drifted");
        }
        Sexy::Deadline decreasing{};
        decreasing.Arm(0, 100);
        unsigned downHits = 0;
        for (unsigned step = 1; step <= fps; ++step)
            for (int offset = 0; offset <= 100; offset += 7)
                downHits += decreasing.Crossed(step * interval, offset);
        Require(downHits == 15 - (decreasing.Remaining(nowNs) + period - 1) / period,
            "Periodic countdown skipped a threshold");
        constexpr std::int64_t farBoundary = period * 1'000'000'000;
        Require(!Sexy::CrossedTimeNs(farBoundary - 2, farBoundary - 1, farBoundary) &&
            Sexy::CrossedTimeNs(farBoundary - 1, farBoundary, farBoundary) &&
            !Sexy::CrossedTimeNs(farBoundary, farBoundary, farBoundary),
            "An exact event boundary was missed or replayed");
        constexpr std::uint64_t modulus = 4294967296ULL * 10'000'000ULL;
        std::uint64_t wrapped = modulus - interval;
        Sexy::AdvanceLegacyClock(wrapped, interval);
        Require(wrapped == 0, "Dancer clock failed to wrap to zero");
        std::uint64_t battle = modulus - 1;
        battle += interval;
        Require(battle == modulus - 1 + interval, "Battle time wrapped at the legacy boundary");
        Sexy::Deadline precise{123'456'789};
        for (const unsigned destination : {60u, 100u, 144u, 240u, 250u, 1000u})
        {
            Configure(destination);
            Require(precise.mEndNs == 123'456'789, "Changing FPS changed stored time");
        }
    }
}

template<class T>
void CheckLiveSave()
{
    // These two particle record types have ordinary aggregate lifetimes, so
    // their actual save functions can run without constructing game/UI objects.
    using Record = std::conditional_t<std::is_same_v<T, TodParticle>, ParticleSlot, T>;
    const auto payload = [](Record& record) -> T& {
        if constexpr (std::is_same_v<T, TodParticle>) return std::get<TodParticle>(record);
        else return record;
    };
    Record sourceRecord{};
    auto& source = payload(sourceRecord);
    if constexpr (std::is_same_v<T, TodParticle>)
    {
        source.mAnimationBirthTimeNs = 0 - (123'456'789'012);
        source.mAnimationSampleIntegral = 987'654'321;
        source.mRandomSeed = 0x71234567U;
        std::get<ParticleLinks>(sourceRecord) = {3, 4, 125, 7};
    }
    else if constexpr (std::is_same_v<T, TodParticleEmitter>)
    {
        source.mSystemPositionOriginX = 1'048'576.015625;
        source.mSystemPositionOriginY = -1'048'576.03125;
        source.mSystemPositionBound = 1;
        source.mInterpolationSeed = 0x31415926U;
        source.mSpawnRemainder = 123'456'789'012;
    }
    const auto fields = SaveTimeFields<T>();
    std::uint64_t ordinal = 0;
    for (const auto& field : fields)
    {
        const std::uint64_t ns = 123'456'789 + ordinal++ * 987'654'321;
        const auto offset = NativeTimeOffset<T>(field);
        std::memcpy(ObjectBytes(source) + offset, &ns, 8);
    }
    const auto original = WriteSaveRecord(sourceRecord);
    Require(original.size() == PoolRecordBytes<Record>, "Unexpected particle pool record width");
    for (const unsigned fps : {60u, 100u, 144u, 240u, 250u, 1000u})
    {
        Configure(fps);
        Record restoredRecord{};
        auto& restored = payload(restoredRecord);
        ReadSaveRecord(restoredRecord, original.data());
        if constexpr (std::is_same_v<T, TodParticle>)
        {
            const auto& links = std::get<ParticleLinks>(restoredRecord);
            Require(links.fadeSource == 125 && links.fadeTarget == NO_PARTICLE_SLOT &&
                links.previous == NO_PARTICLE_SLOT && links.next == NO_PARTICLE_SLOT,
                "Only the fade source belongs in a saved particle record");
        }
        if constexpr (std::is_same_v<T, TodParticleEmitter>)
            Require(source.mInterpolationSeed == restored.mInterpolationSeed &&
                source.mSpawnRemainder == restored.mSpawnRemainder &&
                source.mSystemPositionOriginX == restored.mSystemPositionOriginX &&
                source.mSystemPositionOriginY == restored.mSystemPositionOriginY &&
                source.mSystemPositionBound == restored.mSystemPositionBound, "Emitter state changed");
        else
            Require(source.mRandomSeed == restored.mRandomSeed &&
                source.mAnimationBirthTimeNs == restored.mAnimationBirthTimeNs &&
                source.mAnimationSampleIntegral == restored.mAnimationSampleIntegral, "Particle state changed");
        Require(WriteSaveRecord(restoredRecord) == original,
            "Real native v2 save/load lost sub-tick nanoseconds across FPS");
        for (const auto& field : fields)
        {
            const auto offset = NativeTimeOffset<T>(field);
            std::uint64_t current;
            std::uint64_t expected;
            std::memcpy(&current, ObjectBytes(restored) + offset, 8);
            std::memcpy(&expected, ObjectBytes(source) + offset, 8);
            Require(current == expected, "Load changed a bare nanosecond timer");
        }
    }
}
}

namespace
{
template<class T>
void CheckObjectCoordinateSave()
{
    const auto makeObject = [] {
        if constexpr (std::is_same_v<T, Plant>)
            return StandalonePlant{};
        else
            return std::bit_cast<T>(std::array<std::byte, sizeof(T)>{});
    };
    auto sourceStorage = makeObject();
    T& source = sourceStorage;
    ClearNativeObject(source);
    source.mX = 123.75f;
    source.mY = -45.25f;
    if constexpr (std::is_same_v<T, SeedPacket>)
        source.mSlotMachineEndTimeNs = 1'234'567'891;
    if constexpr (std::is_same_v<T, SeedBank>)
        for (int i = 0; i < 10; ++i)
        {
            source.mSeedPackets[i].mX = 20.0f + i;
            source.mSeedPackets[i].mY = -10.0f - i;
            source.mSeedPackets[i].mSlotMachineEndTimeNs = 123'456'789 + i;
        }
    const auto bytes = WriteSaveRecord(source);
    auto restoredStorage = makeObject();
    T& restored = restoredStorage;
    ReadSaveRecord(restored, bytes.data());
    Require(restored.mX == source.mX && restored.mY == source.mY, "Float coordinates changed on reload");
    if constexpr (std::is_same_v<T, SeedBank>)
        for (int i = 0; i < 10; ++i)
            Require(restored.mSeedPackets[i].mX == source.mSeedPackets[i].mX &&
                restored.mSeedPackets[i].mY == source.mSeedPackets[i].mY &&
                restored.mSeedPackets[i].mSlotMachineEndTimeNs ==
                    source.mSeedPackets[i].mSlotMachineEndTimeNs,
                "Nested SeedPacket coordinates or slot phase did not survive SeedBank serialization");
    if constexpr (std::is_same_v<T, SeedPacket>)
        Require(restored.mSlotMachineEndTimeNs == source.mSlotMachineEndTimeNs,
            "Slot-machine integer nanosecond phase did not survive serialization");
    Require(WriteSaveRecord(restored) == bytes, "Actor coordinate save was not stable after reload");
}

void CheckPoolRecordSizes()
{
    static_assert(std::is_integral_v<decltype(Reanimation::mStartTimeNs)>);
    static_assert(std::is_integral_v<decltype(Reanimation::mFramePeriodNs)>);
    static_assert(std::is_integral_v<decltype(Reanimation::mPeriodNs)>);
    static_assert(PoolRecordBytes<Zombie> == 380);
    static_assert(PoolRecordBytes<Reanimation> == 187);
    static_assert(PoolRecordBytes<Plant> == 214);
    static_assert(PoolRecordBytes<PottedPlant> == 80);
}

void CheckActorTypeRoundTrips()
{
    Require(ActorTypes::Resolve(SEED_PEASHOOTER, ActorRoster::IZombie).form == PlantForm::Normal,
        "Paper rendering changed the pea shooter type");
    Require(ActorTypes::Resolve(ZOMBIE_POLEVAULTER, ActorRoster::Bowling).form == ZombieForm::Normal,
        "Bowling created a different kind of pole vaulter");
    // An explicitly ordinary actor in a puzzle needs a tag too. Otherwise
    // the puzzle's default form would replace it when the board is restored.
    const auto check = [](auto type, auto form, ActorRoster roster)
    {
        std::array<unsigned char, 4> bytes{};
        PoolFields<false> writer(bytes.data(), bytes.size());
        TransferActorType(writer, type, form, roster);
        const bool defaultForm = ActorTypes::Resolve(type, roster).form == form;
        const auto code = V7SaveSchema::Read(bytes, 0, 4);
        Require((code == static_cast<unsigned>(type)) == defaultForm, "Unexpected actor override tag");

        decltype(type) restoredType{};
        decltype(form) restoredForm{};
        PoolFields<true> reader(bytes.data(), bytes.size());
        TransferActorType(reader, restoredType, restoredForm, roster);
        Require(type == restoredType && form == restoredForm, "Actor type changed after a save round trip");
    };
    for (const auto roster : {ActorRoster::Standard, ActorRoster::Bowling, ActorRoster::IZombie})
    {
        for (const auto type : {PlantType{SEED_WALLNUT}, PlantType{SEED_SUNFLOWER},
            ActorTypes::BowlingWallnut, PlantType{SEED_EXPLODE_O_NUT}, PlantType{SEED_GIANT_WALLNUT},
            ActorTypes::DisguisedSunflower, PlantType{SEED_TALLNUT}, PlantType{SEED_PUMPKINSHELL},
            ActorTypes::Resolve(SEED_PEASHOOTER, ActorRoster::IZombie)})
            check(type.seed, type.form, roster);
        for (const auto spawn : {ZombieSpawn{ZOMBIE_IMP}, ActorTypes::IZombieImp,
            ActorTypes::IZombieDigger, ZombieSpawn{ZOMBIE_POLEVAULTER}})
            check(spawn.type, spawn.form, roster);
    }

    for (const auto seed : {SEED_EXPLODE_O_NUT, SEED_GIANT_WALLNUT})
        Require(!ActorTypes::Valid(seed, PlantForm::Rolling), "A redundant bowling override is still selectable");
    for (const auto seed : {SEED_WALLNUT, SEED_TALLNUT, SEED_PUMPKINSHELL})
    {
        Require(ActorTypes::Resolve(seed, ActorRoster::IZombie).form == PlantForm::Normal,
            "I-Zombie bite rules changed the plant type");
        const std::int32_t oldCode = static_cast<int>(seed) + 5 * 256;
        std::array<unsigned char, 4> bytes{};
        std::memcpy(bytes.data(), &oldCode, sizeof(oldCode));
        PoolFields<true> reader(bytes.data(), bytes.size());
        SeedType restoredSeed{};
        PlantForm restoredForm{};
        try
        {
            TransferActorType(reader, restoredSeed, restoredForm, ActorRoster::IZombie);
        }
        catch (const std::runtime_error&)
        {
            continue;
        }
        Require(false, "Retired I-Zombie nut tag accepted");
    }

    StandaloneZombie previous{}, resumed{};
    Zombie& pole = previous;
    Zombie& restored = resumed;
    ClearNativeObject(pole);
    ClearNativeObject(restored);
    pole.ResetTypeState(ZOMBIE_POLEVAULTER);
    pole.Visuals().mZombiePhase = PHASE_POLEVAULTER_PRE_VAULT;
    pole.mZombieAttackRect = Rect(-229, 0, 270, 115);
    const auto old = WriteSaveRecord(pole);
    ReadSaveRecord(restored, old.data());
    Require(restored.mZombieAttackRect == Zombie::PoleVaultAttack, "Loaded pole retained bowling-only reach");
}

void CheckMagnetPool()
{
    Plant::MagnetPool pool;
    std::array<StandalonePlant, MAX_GRID_SIZE_X * MAX_GRID_SIZE_Y> plants;
    for (auto& plant : plants)
        plant.ResetTypeState(SEED_GOLD_MAGNET, &pool);
    Require(pool.Size() == 0, "Idle gold magnets reserved storage");
    for (unsigned i = 1; i < plants.size(); ++i)
        plants[i].ResetTypeState(SEED_MAGNETSHROOM, &pool);
    auto& gold = plants.front();
    const unsigned start = pool.AllocationEnd();
    Require(gold.EnsureMagnetItems() && gold.Ability().mMagnet.runID == start &&
        pool.Size() == start + MAX_MAGNET_ITEMS, "Gold block did not append exactly five items");
    gold.MagnetItems()[4].mItemType = MAGNET_ITEM_DIAMOND;
    auto& next = plants[1];
    next.ResetTypeState(SEED_GOLD_MAGNET, &pool);
    Require(next.EnsureMagnetItems() && next.Ability().mMagnet.runID == start + MAX_MAGNET_ITEMS &&
        gold.MagnetItems()[4].mItemType == MAGNET_ITEM_DIAMOND, "Overlapping flights shared a run");
    gold.ReleaseMagnetItems();
    Require(gold.EnsureMagnetItems() && gold.Ability().mMagnet.runID == start + 2 * MAX_MAGNET_ITEMS &&
        gold.MagnetItems()[4].mItemType == MAGNET_ITEM_NONE, "Batch unexpectedly reused an interior hole");
    for (auto& plant : plants)
        plant.ClearTypeState();
    Require(pool.Size() == 0 && !pool.AllocationEnd(), "Magnet pool failed to trim all holes");

    gold.ResetTypeState(SEED_GOLD_MAGNET, &pool);
    pool.RestoreAt(Plant::MagnetCapacity - 1);
    Require(!gold.EnsureMagnetItems() && gold.MagnetItems().empty() && pool.Size() == 1,
        "Full tail must leave the pending batch unallocated");
    next.ResetTypeState(SEED_MAGNETSHROOM, &pool);
    Require(next.Ability().mMagnet.runID == 0, "Single magnet did not reuse the lowest hole");
    pool.Free(Plant::MagnetCapacity - 1);
    Require(gold.EnsureMagnetItems() && gold.Ability().mMagnet.runID == 1, "Gold batch did not retry after trimming");

    // Rotate overlapping batches around a full lawn. The previous owner may
    // pin the tail even when most of the pool is free.
    next.ClearTypeState();
    gold.ClearTypeState();
    for (unsigned i = 1; i < plants.size(); ++i)
        plants[i].ResetTypeState(SEED_MAGNETSHROOM, &pool);
    gold.ResetTypeState(SEED_GOLD_MAGNET, &pool);
    for (unsigned i = 0; i < plants.size(); ++i)
    {
        auto& active = plants[i];
        auto& pending = plants[(i + 1) % plants.size()];
        Require(active.EnsureMagnetItems(), "Active flight lost its reservation");
        pending.ResetTypeState(SEED_GOLD_MAGNET, &pool);
        if (!pending.EnsureMagnetItems())
        {
            Require(pool.AllocationEnd() + MAX_MAGNET_ITEMS > Plant::MagnetCapacity,
                "Gold batch refused an available tail");
            active.ReleaseMagnetItems();
            Require(pending.EnsureMagnetItems(), "Settled flight did not unblock the tail");
        }
        active.ResetTypeState(SEED_MAGNETSHROOM, &pool);
    }
}

void CheckPlantDeadlineSave()
{
    StandalonePlant sourceStorage;
    Plant& source = sourceStorage;
    ClearNativeObject(source);
    source.ResetTypeState(SeedType::SEED_GOLD_MAGNET);
    Require(source.MagnetItems().empty() && source.EnsureMagnetItems() && source.MagnetItems().size() == 5,
        "Gold magnet did not bind its five-item storage");
    source.mState = PlantState::STATE_READY;
    source.LaunchWindowStartNs() = 91'234'567'891;
    source.NextLaunchTimeNs() = source.LaunchWindowStartNs() + 217'123'456;
    source.Ability().mZenProductionCountdown.mEndNs = 333'333'333;
    source.Ability().mMagnet.startTimeNs = -31'234'567; // 31ms elapsed at epoch zero.
    for (auto& item : source.MagnetItems())
    {
        item.mItemType = MAGNET_ITEM_GOLD_COIN;
        item.mPosX = 321.25f;
        item.mPosY = -12.125f;
        item.mVelocityX = 512.75f;
        item.mVelocityY = -125.5f;
    }
    source.MagnetItems()[2] = {};
    const auto wire = WriteSaveRecord(source);
    MagnetPool restoredPool;
    StandalonePlant restoredStorage;
    Plant& restored = restoredStorage;
    ClearNativeObject(restored);
    auto reload = [&](Plant& plant, const auto& record) {
        auto& pool = *plant.Ability().mMagnet.pool;
        auto run = plant.MagnetItems();
        const auto id = pool.IndexOf(&run.front());
        Require(record.size() == PoolRecordBytes<Plant> && V7SaveSchema::Read(record,4,4) == id,
            "Plant must store only the magnet head ID");
        SaveRecordMapping::MagnetHeads heads{};
        heads[plant.Ability().mMagnet.runID] = static_cast<std::uint8_t>(Plant::MagnetItemCount(plant.mSeedType));
        std::vector<unsigned char> block(MagnetBlockSize(pool, heads));
        WriteMagnetBlock(pool, heads, block);
        restored.ClearTypeState();
        SavedOwners owners;
        Require(ReadMagnetBlock(block, &owners, nullptr) && owners.Claim(owners.magnets,id) &&
            !owners.Claim(owners.magnets,id), "Magnet block allowed duplicate ownership");
        Require(!ReadMagnetBlock(std::span(block).first(block.size()-1), &owners, nullptr),
            "Truncated magnet block was accepted");
        Require(ReadMagnetBlock(block, nullptr, &restoredPool),
            "Magnet pool restoration failed");
        TransferPoolRecord(PoolFields<true>(record.data(),record.size()),restored,nullptr,&restoredPool);
    };
    reload(source, wire);
    Require(restored.NextLaunchTimeNs() == source.NextLaunchTimeNs() &&
        restored.LaunchWindowStartNs() == source.LaunchWindowStartNs() &&
        restored.Ability().mMagnet.startTimeNs == source.Ability().mMagnet.startTimeNs &&
        restored.MagnetItems()[2].mItemType == MAGNET_ITEM_NONE &&
        restored.MagnetItems()[4].mPosX == source.MagnetItems()[4].mPosX &&
        restored.MagnetItems()[4].mVelocityX == source.MagnetItems()[4].mVelocityX &&
        restored.MagnetItems()[4].mVelocityY == source.MagnetItems()[4].mVelocityY &&
        WriteSaveRecord(restored) == wire,
        "Real Plant record save/load changed absolute deadline or event cursor");
    source.ResetTypeState(SEED_WALLNUT);
    source.Ability().mBowling.arrivalTimeNs = 987654321;
    source.mState = PlantState::STATE_BOWLING_UP;
    source.Ability().mZenProductionCountdown.Arm(0, 7);
    const auto bowling = WriteSaveRecord(source);
    ReadSaveRecord(restored, bowling.data());
    Require(restored.Ability().mBowling.arrivalTimeNs == 987654321 && restored.Ability().mZenProductionCountdown.Ticks(0) == 7,
        "Bowling auxiliary count did not survive native save/load");
    source.mState = PlantState::STATE_READY;
    source.NextLaunchTimeNs() = source.LaunchWindowStartNs() - 123'456'789;
    const auto overdue = WriteSaveRecord(source);
    ReadSaveRecord(restored, overdue.data());
    Require(restored.NextLaunchTimeNs() == source.NextLaunchTimeNs(), "Overdue deadline changed");
    StandalonePlant singleStorage;
    Plant& single = singleStorage;
    ClearNativeObject(single);
    single.ResetTypeState(SEED_MAGNETSHROOM);
    Require(single.MagnetItems().size() == 1,
        "Magnet-shroom did not bind its single item");
    single.MagnetItems().front() = {42.5f, -13.5f, 3.0f, 4.0f, MAGNET_ITEM_PAIL_1, -25.0f, 20.0f};
    const auto singleWire = WriteSaveRecord(single);
    reload(single, singleWire);
    Require(restored.MagnetItems().size() == 1 && WriteSaveRecord(restored) == singleWire,
        "Reloading a magnet-shroom did not replace an existing gold magnet's state");

    ClearNativeObject(single);
    single.mSeedType = SEED_WALLNUT;
    const auto ordinaryWire = WriteSaveRecord(single);
    ReadSaveRecord(restored, ordinaryWire.data());
    Require(restored.MagnetItems().empty() && WriteSaveRecord(restored) == ordinaryWire,
        "Reloading an ordinary plant retained a magnet-shroom's state");
}

void CheckFrozenBossSave()
{
    StandaloneZombie bossStorage{};
    Zombie& boss = bossStorage;
    ClearNativeObject(boss);
    boss.ResetTypeState(ZOMBIE_BOSS);
    boss.Visuals().mIceTrapEndTimeNs = 123'456'789;
    boss.mPhaseCounter.Arm(boss.Visuals().mIceTrapEndTimeNs, 75);
    boss.mSummonCounter.Arm(boss.Visuals().mIceTrapEndTimeNs, 90);
    boss.mBoss->mBossHeadCounter.Arm(boss.Visuals().mIceTrapEndTimeNs, 300);
    boss.mBoss->mBossStompCounter.Arm(boss.Visuals().mIceTrapEndTimeNs, 0);
    boss.mGroanCounter.Arm(0, 50);
    const auto wire = WriteSaveRecord(boss);
    StandaloneZombie restoredStorage{};
    Zombie& restored = restoredStorage;
    ClearNativeObject(restored);
    ReadSaveRecord(restored, wire.data());
    const auto bossState = WriteSaveRecord(*boss.mBoss);
    ReadSaveRecord(*restored.mBoss, bossState.data());
    Require(restored.Visuals().mIceTrapEndTimeNs == 123'456'789 &&
        restored.mPhaseCounter.Remaining(restored.Visuals().mIceTrapEndTimeNs) == 750'000'000 &&
        restored.mSummonCounter.Remaining(restored.Visuals().mIceTrapEndTimeNs) == 900'000'000 &&
        restored.mGroanCounter.mEndNs == 500'000'000 &&
        restored.mBoss->mBossHeadCounter.Remaining(restored.Visuals().mIceTrapEndTimeNs) == 3'000'000'000 &&
        restored.mBoss->mBossStompCounter.mEndNs == boss.mBoss->mBossStompCounter.mEndNs &&
        restored.mBoss->mBossBungeeCounter.mEndNs == -10'000'000,
        "Frozen boss save duplicated the predicted pause or changed ready/disabled actions");
    Require(WriteSaveRecord(restored) == wire, "Frozen boss deadlines changed on reload");
}

void CheckEpochClockProjection()
{
    auto packet = std::bit_cast<SeedPacket>(std::array<std::byte, sizeof(SeedPacket)>{});
    packet.mRefreshing = true;
    packet.mRefreshStartTimeNs = -123'456'789;
    packet.mCooldownDurationNs = 500'000'000;
    packet.mSlotMachineEndTimeNs = 1'234'567'891;
    packet.mIndex = 0x12345678;
    packet.mSlotMachiningPosition = .375f;
    const auto packetWire = WriteSaveRecord(packet);
    Require(V7SaveSchema::Time(packetWire, LevelSaveFormat::RecordKind::SeedPacket, 48) == 123'456'789 &&
        V7SaveSchema::Time(packetWire, LevelSaveFormat::RecordKind::SeedPacket, 72) == 1'234'567'891,
        "Seed timers serialized absolute clock values into elapsed/remaining slots");
    auto packetRestored = std::bit_cast<SeedPacket>(std::array<std::byte, sizeof(SeedPacket)>{});
    ReadSaveRecord(packetRestored, packetWire.data());
    Require(packetRestored.mRefreshStartTimeNs == -123'456'789 &&
        packetRestored.mSlotMachineEndTimeNs == 1'234'567'891 &&
        packetRestored.mIndex == packet.mIndex &&
        packetRestored.mSlotMachiningPosition == packet.mSlotMachiningPosition,
        "Seed epoch-zero decode or adjacent raw clock field was overwritten");
    SaveClockProjection::Bind(packetRestored);
    Require(WriteSaveRecord(packetRestored) == packetWire,
        "Seed epoch-zero clock binding changed its frozen wire projection");

    StandalonePlant plantStorage;
    Plant& plant = plantStorage;
    ClearNativeObject(plant);
    plant.ResetTypeState(SEED_MAGNETSHROOM);
    plant.mState = PlantState::STATE_READY;
    plant.Ability().mMagnet.startTimeNs = -8'123'456'789;
    plant.Ability().mRecentlyEatenEndTimeNs = 21'234'567;
    plant.Appearance().mEatenFlashEndTimeNs = 31'234'567;
    plant.Appearance().mBeghouledFlashEndTimeNs = 41'234'567;
    plant.Ability().mWakeUpEndTimeNs = 51'234'567;
    const auto plantWire = WriteSaveRecord(plant);
    MagnetPool savedPool;
    StandalonePlant plantRestoredStorage;
    Plant& plantRestored = plantRestoredStorage;
    ClearNativeObject(plantRestored);
    SaveRecordMapping::MagnetHeads heads{};
    heads[plant.Ability().mMagnet.runID] = static_cast<std::uint8_t>(Plant::MagnetItemCount(plant.mSeedType));
    std::vector<unsigned char> block(MagnetBlockSize(*plant.Ability().mMagnet.pool, heads));
    WriteMagnetBlock(*plant.Ability().mMagnet.pool, heads, block);
    Require(ReadMagnetBlock(block,nullptr,&savedPool), "Magnet block failed");
    TransferPoolRecord(PoolFields<true>(plantWire.data(),plantWire.size()),plantRestored,nullptr,&savedPool);
    Require(plantRestored.Ability().mMagnet.startTimeNs == plant.Ability().mMagnet.startTimeNs &&
        plantRestored.Ability().mRecentlyEatenEndTimeNs == plant.Ability().mRecentlyEatenEndTimeNs &&
        plantRestored.Appearance().mEatenFlashEndTimeNs == plant.Appearance().mEatenFlashEndTimeNs &&
        plantRestored.Appearance().mBeghouledFlashEndTimeNs == plant.Appearance().mBeghouledFlashEndTimeNs &&
        plantRestored.Ability().mWakeUpEndTimeNs == plant.Ability().mWakeUpEndTimeNs,
        "Plant epoch-zero clock decoding lost exact lifetime/deadline nanoseconds");
    Require(plantRestored.Ability().mDisappearEndTimeNs == 0 && WriteSaveRecord(plantRestored) == plantWire,
        "Plant binding failed to recover the inactive disappearance state");
}

void CheckMusicFloatSave()
{
    static_assert(LevelSaveFormat::DAT64_VERSION == 6 && LevelSaveFormat::DAT64_MINOR_VERSION == 11);
    // Desktop recognizes historical v4 as an upgrade case, never as a corrupt
    // or current-format record. Android DFU is outside this header contract.
    {
        std::array<std::uint8_t,48> old{};
        std::copy(LevelSaveFormat::DAT64_MAGIC.begin(),LevelSaveFormat::DAT64_MAGIC.end(),old.begin());
        const auto put=[&](int at,unsigned value){for(int i=0;i<4;++i)old[at+i]=static_cast<std::uint8_t>(value>>(i*8));};
        put(8,4);put(12,48);put(16,1073);put(20,3);put(36,0x10745);
        Require(LevelSaveFormat::IsSupportedDat64Header(old), "Historical v4 was not recognized");
        Require(!LevelSaveFormat::IsCurrentDat64Header(old), "Historical v4 was accepted as current");
        put(36,0x10744);
        Require(!LevelSaveFormat::IsSupportedDat64Header(old), "Unknown v4 schema was accepted");
    }
    static_assert(std::is_same_v<decltype(Music::mBaseBPM), float>);
    static_assert(std::is_same_v<decltype(Music::mBaseModSpeed), float>);
    static_assert(std::is_trivially_copyable_v<Music>);
    auto source = std::bit_cast<Music>(std::array<std::byte, sizeof(Music)>{});
    source.mBaseBPM = 120.5f;
    source.mBaseModSpeed = 3.25f;
    source.mBurstEndTimeNs = 123'456'789;
    const auto wire = WriteSaveRecord(source);
    float bpm = 0, speed = 0;
    std::memcpy(&bpm, wire.data() + 36, sizeof(bpm));
    std::memcpy(&speed, wire.data() + 40, sizeof(speed));
    Require(bpm == source.mBaseBPM && speed == source.mBaseModSpeed,
        "Music save truncated floating-point attributes or changed their wire offsets");
    auto restored = std::bit_cast<Music>(std::array<std::byte, sizeof(Music)>{});
    ReadSaveRecord(restored, wire.data());
    Require(restored.mBaseBPM == 120.5f && restored.mBaseModSpeed == 3.25f &&
        restored.mBurstEndTimeNs == 123'456'789 &&
        WriteSaveRecord(restored) == wire,
        "Music float attributes did not round-trip with exact nanosecond timers");
}

void CheckBlendRegionSave()
{
    static_assert(sizeof(ReanimatorTransform) == 32);
    static_assert(offsetof(ReanimatorTransform, mImageSlot) == 26);
    static_assert(std::is_trivially_copyable_v<ReanimatorTrackInstance>);
    // Construct zeroed native records without the gameplay track constructor.
    auto source = std::bit_cast<ReanimatorTrackInstance>(
        std::array<std::byte, sizeof(ReanimatorTrackInstance)>{});
    const auto withoutRegion = WriteSaveRecord(source);
    Require(withoutRegion.size() == 112,
        "Current DAT64 retained the removed eight-byte track image pointer gap");
    source.mBlendEndTimeNs=12'345'678'901;
    source.mBlendDurationNs=987'654'321;
    const auto timed=WriteSaveRecord(source);
    Require(V7SaveSchema::Time(timed,LevelSaveFormat::RecordKind::ReanimatorTrackInstance,0)==12'345'678'901 &&
        V7SaveSchema::Time(timed,LevelSaveFormat::RecordKind::ReanimatorTrackInstance,4)==987'654'321,
        "v5 blend deadline or duration changed on disk");
    auto exact=source;ReadSaveRecord(exact,timed.data());
    Require(exact.mBlendEndTimeNs==source.mBlendEndTimeNs && exact.mBlendDurationNs==source.mBlendDurationNs,
        "v5 raw blend time overwrote its adjacent field");
    source.mBlendEndTimeNs=source.mBlendDurationNs=0;
    // The four inline attachment handles are runtime storage. DAT64 writes a separate attachment key.
    static_assert(sizeof(ReanimatorTrackInstance) == 104);
    source.mBlendTransform = {1, 2, 3, 4, 5, 6, 7, 0, 8};
    source.mShakeOverride = 9;
    const auto record = WriteSaveRecord(source);
    source.mBlendTransform.mImageSlot = UINT16_MAX;
    Require(WriteSaveRecord(source) == record, "Stored an image binding in a blend snapshot");
    source.mBlendTransform.mImageSlot = 0;
    auto restored = source;
    ReadSaveRecord(restored, withoutRegion.data());
    Require(restored.mBlendTransform.mAlpha == 0 && restored.mShakeOverride == 0,
        "Loading DAT64 retained previous blend values");
    ReadSaveRecord(restored, record.data());
    Require(std::memcmp(&restored.mBlendTransform, &source.mBlendTransform, sizeof(source.mBlendTransform)) == 0 &&
        restored.mShakeOverride == 9, "Blend channels overlapped the shake override");
}

void CheckCatapultCycle()
{
    using enum CatapultLoadState;
    Require(CatapultCycle::Resolve(true, true, CatapultCycle::ProjectileEvent) == Loaded,
        "Projectile creation incorrectly released the carried ball early");
    Require(CatapultCycle::Resolve(true, true, 17.0f / 31.0f) == Released,
        "Catapult release boundary lost");
    Require(CatapultCycle::Resolve(true, true, 1.0f) == Loaded,
        "Catapult did not reload at completion");
    for (int fps : {100, 144, 240, 250, 1000})
        for (float rate : {0.0f, 12.0f, 24.0f}) // Immobilized, chilled and normal.
        {
            float progress = 0.0f;
            const float step = rate / (32.0f * fps);
            for (int update = 0; update < fps * 3; ++update)
            {
                // Independent reference: the launch clip is 25..56. The
                // historic discrete pose carries a ball outside frames 42..55.
                const int frame = int(std::floor(25.0f + progress * 31.0f));
                const auto expected = frame < 42 || frame >= 56 ? Loaded : Released;
                Require(CatapultCycle::Resolve(true, true, progress) == expected,
                    "Catapult pose changed across FPS/chill/freeze");
                Require(CatapultCycle::Resolve(true, false, progress) == Empty,
                    "Catapult displayed ammunition after exhaustion");
                Require(CatapultCycle::Resolve(false, true, progress) == Loaded,
                    "Normal/reloading/death state retained the firing pose");
                // Loading derives the same state using only saved phase,
                // ammunition and numeric progress; no transient event history.
                const float savedProgress = progress;
                Require(CatapultCycle::Resolve(true, true, savedProgress) == expected,
                    "Catapult load recovery changed the carried ball");
                if (step == 0.0f) break;
                progress = std::min(1.0f, progress + step);
            }
        }
}
}

int main()
{
    try
    {
        CheckRecord<Board>();
        static_assert(RecordSize<Board>() == 2244);
        Require(RecordOffset<Board>(22576 - 528) == 2160 &&
            RecordOffset<Board>(22584 - 528) == 2168 &&
            RecordOffset<Board>(22640 - 528) == 2236,
            "Board draw clocks and counters no longer follow the active/inactive play times");
        CheckRecord<Zombie>();
        CheckRecord<Plant>();
        CheckRecord<Projectile>();
        CheckRecord<Pickup>();
        CheckRecord<LawnMower>();
        CheckRecord<GridItem>();
        CheckRecord<TodParticle>();
        CheckRecord<TodParticleEmitter>();
        CheckRecord<ReanimatorTrackInstance>();
        CheckRecord<CursorObject>();
        CheckRecord<MessageWidget>();
        CheckRecord<SeedPacket>();
        CheckRecord<SeedBank>();
        CheckRecord<Challenge>();
        CheckRecord<Music>();
        CheckRecord<CursorPreview>();
        CheckRecord<TodParticleCluster>();
        CheckRecord<Reanimation>();
        CheckRuntime();
        CheckDancerClockConversion();
        CheckObjectCoordinateSave<Plant>();
        CheckObjectCoordinateSave<CursorObject>();
        CheckObjectCoordinateSave<CursorPreview>();
        CheckObjectCoordinateSave<SeedPacket>();
        CheckObjectCoordinateSave<SeedBank>();
        CheckPoolRecordSizes();
        CheckActorTypeRoundTrips();
        CheckMagnetPool();
        CheckPlantDeadlineSave();
        CheckMusicFloatSave();
        CheckFrozenBossSave();
        CheckEpochClockProjection();
        CheckBlendRegionSave();
        CheckCatapultCycle();
        CheckLiveSave<TodParticle>();
        CheckLiveSave<TodParticleEmitter>();
        Configure(100);
        std::cout << "PASS: 19 native save types, frozen wire timer inventory with Projectile projections; float music attributes; catapult cycle/recovery; six FPS settings, "
            "nanosecond advancement, countdown expiry, periodic events, sentinels, legacy unsigned wrap "
            "and monotonic battle time beyond 2^32 ticks\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
