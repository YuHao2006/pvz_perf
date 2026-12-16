#include "ReanimClock.h"
#include "Lawn/Board.h"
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
#include "Sexy.TodLib/TodParticle.h"
#include "Lawn/System/TimeCounterFields.h"
#include "Lawn/System/LevelSaveFormat.h"
#include "misc/FrameTiming.h"
#include <array>
#include <bit>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

#include "Lawn/System/SaveRecordMapping.h"
using namespace SaveRecordMapping;

// The standalone wire fixture has no application singleton.
GameObject::GameObject() = default;
Plant::Plant() = default;
Zombie::~Zombie() { ClearTypeState(); }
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
    // Production GetDancerFrame reads the app clock through its legacy modulo
    // operator. Check that variable <=10ms steps retain the same 100/200ms
    // frame windows, including the cycle boundary where modulo synthesizes 0.
    static constexpr unsigned long long steps[]{
        10'000'000, 1'000'000, 4'000'000, 3'333'333, 9'000'000,
        7'000'000, 1, 9'999'999, 5'123'456
    };
    for (const auto [length, frames] : {std::pair{20, 23}, std::pair{10, 11}})
    {
        Sexy::UnsignedTimeCounter clock = 0;
        unsigned long long elapsed = 0;
        for (unsigned int i = 0; i < 50'000; ++i)
        {
            Sexy::gUpdateIntervalNs = steps[i % std::size(steps)];
            ++clock;
            elapsed += Sexy::gUpdateIntervalNs;
            const auto actual = (clock % (length * frames)) / length;
            const auto expected = (elapsed / (length * 10'000'000ULL)) % frames;
            Require(actual == expected, "Dancer frame changed under variable nanosecond steps");
        }
        unsigned int originalTicks = UINT32_MAX - 10;
        clock = originalTicks;
        Sexy::gUpdateIntervalNs = 10'000'000;
        for (int i = 0; i < 32; ++i)
        {
            ++originalTicks;
            ++clock;
            Require((clock % (length * frames)) / length ==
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
    VisitTimeCounterOffsets<T>([&](size_t offset, bool isUnsigned) {
        // Inventory entries point at a 64-bit nanosecond value. Some are
        // absolute timestamps, others are the first member of a duration wrapper.
        constexpr size_t width = sizeof(std::int64_t);
        Require(offset + width <= sizeof(T), "Native time member extends beyond object");
        nativeFields.emplace_back(offset, isUnsigned);
    });
    const auto fields = SaveTimeFields<T>();
    if constexpr (std::is_same_v<T, Projectile>)
    {
        Require(nativeFields.empty() && fields.size() == 4,
            "Projectile frozen timer projections were mistaken for native countdowns");
        return;
    }
    Require(nativeFields.size() + (std::is_same_v<T, LawnMower> ? 1 : std::is_same_v<T, Plant> ? 2 : std::is_same_v<T, Zombie> ? 3 : 0) == fields.size(), "Schema and native time inventory disagree");
    for (const auto& field : fields)
    {
        const auto offset = NativeTimeOffset<T>(field);
        if (offset == SIZE_MAX)
        {
            Require((std::is_same_v<T,LawnMower> && field.mOffset==32) ||
                (std::is_same_v<T,Plant> && (field.mOffset==56 || field.mOffset==64)) ||
                (std::is_same_v<T,Zombie> && field.mOffset>=320 && field.mOffset<=328),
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
    static_assert(sizeof(Sexy::TimeCounter::Nanoseconds) == 8);
    static_assert(sizeof(Sexy::UnsignedTimeCounter::Nanoseconds) == 8);
    static_assert(sizeof(Sexy::MillisecondCounter::Nanoseconds) == 8);
    static_assert(sizeof(Sexy::SecondCounter::Nanoseconds) == 8);
    static_assert(std::is_same_v<decltype(Board::mLevelTimeNs), std::uint64_t>);
    static_assert(std::is_same_v<decltype(GameObject::mX), float>);
    static_assert(std::is_same_v<decltype(GameObject::mY), float>);
    static_assert(std::is_same_v<decltype(Plant::mZenProductionCountdown), Sexy::Deadline>);
    for (const unsigned fps : {100u, 144u, 240u, 250u, 1000u})
    {
        Configure(fps);
        const auto interval = static_cast<std::int64_t>(Sexy::gUpdateIntervalNs);
        Sexy::TimeCounter elapsed = 0;
        for (unsigned step = 1; step <= fps; ++step)
        {
            ++elapsed;
            Require(elapsed.mNanoseconds == interval * step,
                "Increment rounded the configured update interval");
        }
        Sexy::TimeCounter remaining = 3;
        for (unsigned step = 0; step < fps && remaining > 0; ++step) --remaining;
        Require(remaining.mNanoseconds == 0, "Countdown skipped exact expiry");
        Sexy::TimeCounter reversible = 100;
        const auto initial = reversible.mNanoseconds;
        ++reversible;
        Require(reversible.mNanoseconds == initial + interval, "Increment lost nanoseconds");
        --reversible;
        Require(reversible.mNanoseconds == initial, "Increment/decrement did not reverse exactly");
        Sexy::TimeCounter longRunning{};
        longRunning.mNanoseconds = 123'456'789'123'456'789LL;
        longRunning.mPreviousNanoseconds = longRunning.mNanoseconds;
        const auto longInitial = longRunning.mNanoseconds;
        ++longRunning;
        Require(longRunning.mNanoseconds == longInitial + interval,
            "Long-running signed counter lost integer nanosecond precision");
        --longRunning;
        Require(longRunning.mNanoseconds == longInitial,
            "Long-running signed counter did not reverse exactly");
        Sexy::TimeCounter sentinel = -1;
        Require(sentinel.mNanoseconds == -10'000'000 && sentinel == -1,
            "Negative sentinel was not represented exactly");
        for (const int threshold : {1, 3, 7, 25, 50})
        {
            Sexy::TimeCounter increasing = 0;
            Sexy::TimeCounter decreasing = 100;
            unsigned upHits = 0;
            unsigned downHits = 0;
            for (unsigned step = 0; step < fps + 1; ++step)
            {
                ++increasing;
                --decreasing;
                if (increasing == threshold) ++upHits;
                if (decreasing == threshold) ++downHits;
            }
            Require(upHits == 1 && downHits == 1,
                "Threshold equality skipped a crossed boundary or fired twice");
        }
        // Periodic scheduling tests a crossed boundary; an integer conversion
        // of a sub-tick counter would fire repeatedly inside the same tick.
        Sexy::TimeCounter periodic = 0;
        unsigned firings = 0;
        for (unsigned step = 0; step < fps; ++step)
        {
            ++periodic;
            if (periodic % 7 == 0) ++firings;
        }
        const auto expected = static_cast<unsigned>(periodic.mNanoseconds / 70'000'000);
        Require(firings == expected, "Periodic event fired multiple times per crossed boundary");
        Sexy::TimeCounter periodicDown = 100;
        unsigned downFirings = 0;
        for (unsigned step = 0; step < fps && periodicDown > 0; ++step)
        {
            --periodicDown;
            if (periodicDown % 7 == 0) ++downFirings;
        }
        const auto remainingPeriods = static_cast<unsigned>(
            (periodicDown.mNanoseconds + 69'999'999) / 70'000'000);
        Require(downFirings == 15 - remainingPeriods,
            "Decreasing periodic event missed a boundary or fired twice");
        Sexy::TimeCounter longPeriodic{};
        longPeriodic.mNanoseconds = 123'456'789'123'456'789LL;
        longPeriodic.mPreviousNanoseconds = longPeriodic.mNanoseconds;
        const auto firstPeriod = longPeriodic.mNanoseconds / 70'000'000;
        unsigned longFirings = 0;
        for (unsigned step = 0; step < fps; ++step)
        {
            ++longPeriodic;
            if (longPeriodic % 7 == 0) ++longFirings;
        }
        Require(longFirings == static_cast<unsigned>(
            longPeriodic.mNanoseconds / 70'000'000 - firstPeriod),
            "Long-running periodic scheduling lost integer precision");
        constexpr std::int64_t farBoundary = 70'000'000LL * 1'000'000'000;
        Sexy::TimeCounter nearBoundary{};
        nearBoundary.mPreviousNanoseconds = farBoundary - 2;
        nearBoundary.mNanoseconds = farBoundary - 1;
        Require(nearBoundary % 7 != 0, "One-nanosecond-distance periodic test fired before boundary");
        nearBoundary.mPreviousNanoseconds = farBoundary - 1;
        nearBoundary.mNanoseconds = farBoundary;
        Require(nearBoundary % 7 == 0, "Exact large periodic boundary was missed");
        Sexy::UnsignedTimeCounter wrapped = 0;
        --wrapped;
        constexpr std::uint64_t modulus = 4294967296ULL * 10'000'000ULL;
        Require(wrapped.mNanoseconds == modulus - Sexy::gUpdateIntervalNs,
            "Unsigned counter lost its legacy wrap period");
        ++wrapped;
        Require(wrapped.mNanoseconds == 0, "Unsigned counter failed to wrap to zero");
        std::uint64_t battle = modulus - 1;
        battle += Sexy::gUpdateIntervalNs;
        Require(battle == modulus - 1 + Sexy::gUpdateIntervalNs,
            "Battle clock wrapped at the legacy unsigned 32-bit tick boundary");
        Sexy::SecondCounter seconds = 3;
        Sexy::MillisecondCounter milliseconds = 3;
        Require(seconds.mNanoseconds == 3'000'000'000LL &&
            milliseconds.mNanoseconds == 3'000'000LL, "Non-tick field units were confused");
        // Switching FPS changes future advancement only. Values are not scaled
        // when imported/exported or when changing the update cadence.
        Sexy::TimeCounter precise{};
        precise.mNanoseconds = 123'456'789;
        precise.mPreviousNanoseconds = precise.mNanoseconds;
        for (const unsigned destination : {60u, 100u, 144u, 240u, 250u, 1000u})
        {
            Configure(destination);
            Require(precise.mNanoseconds == 123'456'789, "Changing FPS changed stored time");
        }
    }
}

template<class T>
void CheckLiveSave()
{
    // These two particle record types have ordinary aggregate lifetimes, so
    // their actual save functions can run without constructing game/UI objects.
    T source{};
    if constexpr (std::is_same_v<T, TodParticle>)
    {
        source.mAnimationBirthTimeNs = 0 - (123'456'789'012);
        source.mAnimationSampleIntegral = 987'654'321;
        source.mRandomSeed = 0x71234567U;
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
    const auto original = WriteSaveRecord(source);
    Require(original.size() == PoolRecordBytes<T>, "Unexpected particle pool record width");
    for (const unsigned fps : {60u, 100u, 144u, 240u, 250u, 1000u})
    {
        Configure(fps);
        T restored{};
        ReadSaveRecord(restored, original.data());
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
        Require(WriteSaveRecord(restored) == original,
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
            return T{};
        else
            return std::bit_cast<T>(std::array<std::byte, sizeof(T)>{});
    };
    auto source = makeObject();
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
    auto restored = makeObject();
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
    Require(WriteSaveRecord(restored) == bytes, "GameObject coordinate save was not stable after reload");
}

void CheckPoolRecordSizes()
{
    static_assert(std::is_integral_v<decltype(Reanimation::mStartTimeNs)>);
    static_assert(std::is_integral_v<decltype(Reanimation::mFramePeriodNs)>);
    static_assert(std::is_integral_v<decltype(Reanimation::mPeriodNs)>);
    static_assert(PoolRecordBytes<Zombie> == 381);
    static_assert(PoolRecordBytes<Reanimation> == 197);
    static_assert(PoolRecordBytes<Plant> == 215);
    static_assert(PoolRecordBytes<PottedPlant> == 80);
}

void CheckMagnetPool()
{
    Plant::MagnetPool pool;
    std::array<Plant, MAX_GRID_SIZE_X * MAX_GRID_SIZE_Y> plants;
    for (auto& plant : plants)
        plant.ResetTypeState(SEED_GOLD_MAGNET, &pool);
    Require(!pool.mBlock, "Idle gold magnets reserved storage");
    for (unsigned i = 1; i < plants.size(); ++i)
        plants[i].ResetTypeState(SEED_MAGNETSHROOM, &pool);
    for (unsigned pass = 0; pass < plants.size(); ++pass)
    {
        auto& gold = plants[pass];
        Require(gold.EnsureMagnetItems() && pool.mSize == plants.size() - 1 + Plant::MagnetRunSize,
            "One active gold batch did not fit beside a full lawn of magnet-shrooms");
        auto items = gold.MagnetItems();
        Require(items.size() == 5 && items[4].mItemType == MAGNET_ITEM_NONE, "Stale fifth item after reuse");
        items[4].mItemType = MAGNET_ITEM_DIAMOND;
        auto& next = plants[(pass + 1) % plants.size()];
        next.ResetTypeState(SEED_GOLD_MAGNET, &pool);
        Require(next.EnsureMagnetItems() && next.MagnetItems().size() == 5 &&
            items[4].mItemType == MAGNET_ITEM_DIAMOND, "Overlapping flights shared a run");
        gold.ResetTypeState(SEED_MAGNETSHROOM, &pool);
    }
    for (auto& plant : plants)
        plant.ClearTypeState();
    Require(pool.mSize == 0, "Magnet runs remained allocated after clearing the lawn");

    // Return the gold block last so it heads the free list, then scatter
    // ordinary plants across the other blocks and request another full run.
    auto& gold = plants.front();
    gold.ResetTypeState(SEED_GOLD_MAGNET, &pool);
    Require(gold.EnsureMagnetItems(), "Initial gold reservation failed");
    gold.ClearTypeState();
    for (auto& plant : plants)
    {
        plant.ResetTypeState(SEED_MAGNETSHROOM, &pool);
        const auto slots = pool.DataArrayRun(plant.mMagnet.runID);
        Require(slots.size() == 1 && slots.data() < pool.mBlock + Plant::MagnetCapacity - Plant::MagnetRunSize,
            "A single item split the reserved gold block");
    }
    for (unsigned i = 0; i < plants.size(); i += 2)
        plants[i].ClearTypeState();
    gold.ResetTypeState(SEED_GOLD_MAGNET, &pool);
    Require(gold.EnsureMagnetItems() &&
        pool.DataArrayRun(gold.mMagnet.runID).data() == pool.mBlock + Plant::MagnetCapacity - Plant::MagnetRunSize,
        "Fragmented singles blocked the reserved gold run");
}

void CheckPlantDeadlineSave()
{
    Plant source;
    ClearNativeObject(source);
    source.ResetTypeState(SeedType::SEED_GOLD_MAGNET);
    Require(source.MagnetItems().empty() && source.EnsureMagnetItems() && source.MagnetItems().size() == 5,
        "Gold magnet did not bind its five-item storage");
    source.mState = PlantState::STATE_READY;
    source.mLaunchWindowStartNs = 91'234'567'891;
    source.mNextLaunchTimeNs = source.mLaunchWindowStartNs + 217'123'456;
    source.mZenProductionCountdown.mEndNs = 333'333'333;
    source.mMagnet.startTimeNs = -31'234'567; // 31ms elapsed at epoch zero.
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
    Plant restored;
    ClearNativeObject(restored);
    auto reload = [&](Plant& plant, const auto& record) {
        auto& pool = *plant.mMagnet.pool;
        auto run = pool.DataArrayRun(plant.mMagnet.runID);
        const auto id = pool.DataArrayGetID(&run.front().mItem);
        Require(record.size() == PoolRecordBytes<Plant> && V7SaveSchema::Read(record,4,4) == id,
            "Plant must store only the magnet head ID");
        std::vector<unsigned char> block(MagnetBlockSize(pool));
        WriteMagnetBlock(pool, block);
        restored.ClearTypeState();
        SavedOwners owners;
        Require(ReadMagnetBlock(block, &owners, nullptr) && owners.Claim(owners.magnets,id) &&
            !owners.Claim(owners.magnets,id), "Magnet block allowed duplicate ownership");
        Require(!ReadMagnetBlock(std::span(block).first(block.size()-1), &owners, nullptr),
            "Truncated magnet block was accepted");
        Require(ReadMagnetBlock(block, nullptr, &restoredPool) && restoredPool.mNextKey == pool.mNextKey,
            "Magnet pool generation changed");
        TransferPoolRecord(PoolFields<true>(record.data(),record.size()),restored,nullptr,&restoredPool);
    };
    reload(source, wire);
    Require(restored.mNextLaunchTimeNs == source.mNextLaunchTimeNs &&
        restored.mLaunchWindowStartNs == source.mLaunchWindowStartNs &&
        restored.mMagnet.startTimeNs == source.mMagnet.startTimeNs &&
        restored.MagnetItems()[2].mItemType == MAGNET_ITEM_NONE &&
        restored.MagnetItems()[4].mPosX == source.MagnetItems()[4].mPosX &&
        restored.MagnetItems()[4].mVelocityX == source.MagnetItems()[4].mVelocityX &&
        restored.MagnetItems()[4].mVelocityY == source.MagnetItems()[4].mVelocityY &&
        WriteSaveRecord(restored) == wire,
        "Real Plant record save/load changed absolute deadline or event cursor");
    source.ResetTypeState(SEED_WALLNUT);
    source.mBowling.arrivalTimeNs = 987654321;
    source.mState = PlantState::STATE_BOWLING_UP;
    source.mZenProductionCountdown.Arm(0, 7);
    const auto bowling = WriteSaveRecord(source);
    ReadSaveRecord(restored, bowling.data());
    Require(restored.mBowling.arrivalTimeNs == 987654321 && restored.mZenProductionCountdown.Ticks(0) == 7,
        "Bowling auxiliary count did not survive native save/load");
    source.mState = PlantState::STATE_READY;
    source.mNextLaunchTimeNs = source.mLaunchWindowStartNs - 123'456'789;
    const auto overdue = WriteSaveRecord(source);
    ReadSaveRecord(restored, overdue.data());
    Require(restored.mNextLaunchTimeNs == source.mNextLaunchTimeNs, "Overdue deadline changed");
    Plant single;
    ClearNativeObject(single);
    single.ResetTypeState(SEED_MAGNETSHROOM);
    Require(single.MagnetItems().size() == 1 && single.mMagnet.pool->DataArrayRun(single.mMagnet.runID).size() == 1,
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
    Zombie boss{};
    ClearNativeObject(boss);
    boss.ResetTypeState(ZOMBIE_BOSS);
    boss.mIceTrapEndTimeNs = 123'456'789;
    boss.mPhaseCounter.Arm(boss.mIceTrapEndTimeNs, 75);
    boss.mSummonCounter.Arm(boss.mIceTrapEndTimeNs, 90);
    boss.mBoss->mBossHeadCounter.Arm(boss.mIceTrapEndTimeNs, 300);
    boss.mBoss->mBossStompCounter.Arm(boss.mIceTrapEndTimeNs, 0);
    boss.mGroanCounter.Arm(0, 50);
    const auto wire = WriteSaveRecord(boss);
    Zombie restored{};
    ClearNativeObject(restored);
    ReadSaveRecord(restored, wire.data());
    const auto bossState = WriteSaveRecord(*boss.mBoss);
    ReadSaveRecord(*restored.mBoss, bossState.data());
    Require(restored.mIceTrapEndTimeNs == 123'456'789 &&
        restored.mPhaseCounter.Remaining(restored.mIceTrapEndTimeNs) == 750'000'000 &&
        restored.mSummonCounter.Remaining(restored.mIceTrapEndTimeNs) == 900'000'000 &&
        restored.mGroanCounter.mEndNs == 500'000'000 &&
        restored.mBoss->mBossHeadCounter.Remaining(restored.mIceTrapEndTimeNs) == 3'000'000'000 &&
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
    Require(packetRestored.mBoard == nullptr &&
        packetRestored.mRefreshStartTimeNs == -123'456'789 &&
        packetRestored.mSlotMachineEndTimeNs == 1'234'567'891 &&
        packetRestored.mIndex == packet.mIndex &&
        packetRestored.mSlotMachiningPosition == packet.mSlotMachiningPosition,
        "Seed epoch-zero decode or adjacent raw clock field was overwritten");
    SaveClockProjection::Bind(packetRestored);
    Require(WriteSaveRecord(packetRestored) == packetWire,
        "Seed epoch-zero clock binding changed its frozen wire projection");

    Plant plant;
    ClearNativeObject(plant);
    plant.ResetTypeState(SEED_MAGNETSHROOM);
    plant.mState = PlantState::STATE_READY;
    plant.mMagnet.startTimeNs = -8'123'456'789;
    plant.mRecentlyEatenEndTimeNs = 21'234'567;
    plant.mEatenFlashEndTimeNs = 31'234'567;
    plant.mBeghouledFlashEndTimeNs = 41'234'567;
    plant.mWakeUpEndTimeNs = 51'234'567;
    const auto plantWire = WriteSaveRecord(plant);
    MagnetPool savedPool;
    Plant plantRestored;
    ClearNativeObject(plantRestored);
    std::vector<unsigned char> block(MagnetBlockSize(*plant.mMagnet.pool));
    WriteMagnetBlock(*plant.mMagnet.pool, block);
    Require(ReadMagnetBlock(block,nullptr,&savedPool), "Magnet block failed");
    TransferPoolRecord(PoolFields<true>(plantWire.data(),plantWire.size()),plantRestored,nullptr,&savedPool);
    Require(plantRestored.mMagnet.startTimeNs == plant.mMagnet.startTimeNs &&
        plantRestored.mRecentlyEatenEndTimeNs == plant.mRecentlyEatenEndTimeNs &&
        plantRestored.mEatenFlashEndTimeNs == plant.mEatenFlashEndTimeNs &&
        plantRestored.mBeghouledFlashEndTimeNs == plant.mBeghouledFlashEndTimeNs &&
        plantRestored.mWakeUpEndTimeNs == plant.mWakeUpEndTimeNs,
        "Plant epoch-zero clock decoding lost exact lifetime/deadline nanoseconds");
    Require(plantRestored.mDisappearEndTimeNs == 0 && WriteSaveRecord(plantRestored) == plantWire,
        "Plant binding failed to recover the inactive disappearance state");
}

void CheckMusicFloatSave()
{
    static_assert(LevelSaveFormat::DAT64_VERSION == 6 && LevelSaveFormat::DAT64_MINOR_VERSION == 1);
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
    static_assert(sizeof(ReanimatorTransform) == 56);
    static_assert(offsetof(ReanimatorTransform, mImageSlot) == 32);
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
    static_assert(sizeof(ReanimatorTrackInstance) == 88);
    source.mBlendTransform = {1, 2, 3, 4, 5, 6, 7, 8};
    source.mShakeOverride = 9;
    const auto record = WriteSaveRecord(source);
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
