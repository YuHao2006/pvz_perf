#pragma once
#include "SaveClockProjection.h"
#include "NativeSaveFields.h"
#include "PoolRecords.h"
#include "Dat64TimeSchema.h"
#include "V7SaveSchema.h"
#include "Sexy.TodLib/Reanimator.h"
#include <span>
#include <cstring>

namespace SaveRecordMapping
{
using LegacyByte = unsigned char;
template<class T> LegacyByte* ObjectBytes(T& value)
{
    return reinterpret_cast<LegacyByte*>(&value);
}
template<class T> const LegacyByte* ObjectBytes(const T& value)
{
    return reinterpret_cast<const LegacyByte*>(&value);
}
// The wire tag belongs to the pool owner; scalar fixture records have no owner.
// Validate addresses before indexing, including while a pool slot is being read.
template<class T> ReanimationHolder* SaveReanimationOwner(const T& value, ReanimationHolder* candidate = nullptr)
{
    static_assert(std::is_same_v<T, Reanimation>);
    const auto contains = [&](const ReanimationHolder* holder) {
        if (!holder || !holder->mReanimations.mBlock) return false;
        const auto address = reinterpret_cast<std::uintptr_t>(&value);
        const auto begin = reinterpret_cast<std::uintptr_t>(holder->mReanimations.mBlock);
        constexpr auto stride = sizeof(DataArray<Reanimation>::DataArrayItem);
        if (address < begin) return false;
        const auto relative = address - begin;
        return relative % stride == 0 &&
            relative / stride < holder->mReanimations.mMaxSize &&
            relative / stride < holder->mTimeDomains.size();
    };
    if (contains(candidate)) return candidate;
    auto* holder = value.mReanimationHolder;
    return contains(holder) ? holder : nullptr;
}

template<class T> void ClearNativeObject(T& value)
{
    if constexpr (std::is_same_v<T, Plant> || std::is_same_v<T, Zombie>)
        value.ClearTypeState();
    else if constexpr (std::is_same_v<T, Pickup>)
        value.ResetTypeState(PICKUP_NONE);
    else if constexpr (std::is_same_v<T, GridItem>)
        value.ResetTypeState(GRIDITEM_NONE);
    std::memset(ObjectBytes(value), 0, sizeof(T));
}

// These mappings retain frozen wire coordinates before nanosecond expansion,
// with v3.2 reanimation additions/compaction and v3.3 exact-state tails.
// Every field is addressed by name; padding and native pointers are never copied.
template<class T> struct SaveRecordKind;
#define SAVE_KIND(Type, Kind) template<> struct SaveRecordKind<Type> { \
    static constexpr auto value = LevelSaveFormat::RecordKind::Kind; };
SAVE_KIND(Zombie, Zombie)
SAVE_KIND(Plant, Plant)
SAVE_KIND(Projectile, Projectile)
SAVE_KIND(Pickup, Pickup)
SAVE_KIND(LawnMower, LawnMower)
SAVE_KIND(GridItem, GridItem)
SAVE_KIND(TodParticleCluster, ParticleCluster)
SAVE_KIND(TodParticleEmitter, ParticleEmitter)
SAVE_KIND(TodParticle, Particle)
SAVE_KIND(Reanimation, Reanimation)
SAVE_KIND(CursorObject, CursorObject)
SAVE_KIND(CursorPreview, CursorPreview)
SAVE_KIND(MessageWidget, MessageWidget)
SAVE_KIND(SeedPacket, SeedPacket)
SAVE_KIND(Challenge, Challenge)
SAVE_KIND(Music, Music)
SAVE_KIND(ReanimatorTrackInstance, ReanimatorTrackInstance)
#undef SAVE_KIND

template<class T> constexpr Dat64TimeSchema::Fields SaveTimeFields()
{
    if constexpr (std::is_same_v<T, Board>) return Dat64TimeSchema::BoardFields();
    else if constexpr (std::is_same_v<T, SeedBank>) return Dat64TimeSchema::SeedBankFields();
    else return Dat64TimeSchema::GetFields(SaveRecordKind<T>::value);
}
template<class T, class Fn> void VisitSaveMembers(Fn&& visit)
{
    constexpr size_t base = std::is_same_v<T, Board> ? 528 : 0;
    VisitNativeSaveFields<T>([&](size_t native, size_t wire, size_t oldSize, size_t newSize) {
        if (wire < base) return;
        if constexpr (std::is_same_v<T, SeedBank>)
            if (wire == 56) return; // Packet array is mapped recursively below.
        visit(native, wire - base, oldSize, newSize);
    });
    if constexpr (std::is_base_of_v<GameObject, T>)
    {
        visit(offsetof(T, mX), 16, 16, 16);
        visit(offsetof(T, mVisible), 32, 1, 1);
        visit(offsetof(T, mRow), 36, 4, 4);
    }
    if constexpr (std::is_same_v<T, SeedBank>)
        for (size_t i = 0; i < 10; ++i)
            VisitSaveMembers<SeedPacket>([&](size_t native, size_t wire, size_t oldSize, size_t newSize) {
                visit(offsetof(SeedBank, mSeedPackets) + i * sizeof(SeedPacket) + native,
                    56 + i * 96 + wire, oldSize, newSize);
            });
}
template<class T, class Fn> void VisitSaveSegments(Fn&& visit)
{
    if constexpr (std::is_same_v<T, Board>)
    {
        visit(size_t(0), size_t(0), size_t(22076));
        visit(size_t(22080), size_t(22076), size_t(8));
        visit(size_t(22088), size_t(22080), size_t(28));
    }
    else if constexpr (std::is_same_v<T, SeedBank>)
    {
        visit(size_t(16), size_t(8), size_t(28));
        visit(size_t(48), size_t(36), size_t(4));
        for (size_t i = 0; i < 10; ++i)
            VisitSaveSegments<SeedPacket>([&](size_t wire, size_t legacy, size_t size) {
                visit(56 + i * 96 + wire, 40 + i * 80 + legacy, size);
            });
        visit(size_t(1016), size_t(840), size_t(8));
    }
    else
    {
        const auto& layout = LevelSaveFormat::GetRecordLayout(SaveRecordKind<T>::value);
        for (size_t i = 0; i < layout.mSegmentCount; ++i)
        {
            const auto& segment = layout.mSegments[i];
            size_t wire = segment.mDat64Offset;
            if constexpr (std::is_same_v<T, ReanimatorTrackInstance>)
                if (wire >= 88) wire -= 8;
            visit(wire, segment.mLegacyOffset, segment.mSize);
        }
        if constexpr (std::is_same_v<T, Reanimation>)
            visit(size_t(12), size_t(12), size_t(4));
        if constexpr (std::is_same_v<T, TodParticleCluster>)
            visit(size_t(4), size_t(4), size_t(4));
    }
}
template<class T> constexpr size_t SaveV1Size()
{
    if constexpr (std::is_same_v<T, Board>) return 22120;
    else if constexpr (std::is_same_v<T, SeedBank>) return 1024;
    else if constexpr (std::is_same_v<T, ReanimatorTrackInstance>) return 104;
    else return LevelSaveFormat::GetRecordLayout(SaveRecordKind<T>::value).mDat64Size;
}
template<class T> constexpr size_t SaveV2Size()
{
    return Dat64TimeSchema::V2Size(SaveV1Size<T>(), SaveTimeFields<T>());
}

// Phase clocks are local to a board. Store relative delays, then restart
// the phase clocks at zero. No history word follows a deadline in memory.
template<class T>
const std::int64_t* DeadlineClock(const T& value, size_t offset)
{
    if constexpr (std::is_same_v<T, Board>)
    {
        if (offset == offsetof(T, mFogBlownCountDown)) return &value.mFieldTimeNs;
        if (offset >= offsetof(T, mIceTimer) && offset < offsetof(T, mIceTimer) + sizeof(value.mIceTimer)) return &value.mFieldTimeNs;
        if (offset == offsetof(T, mSunCountDown)) return &value.mFieldTimeNs;
        if (offset == offsetof(T, mShakeCounter)) return &value.mBoardUiTimeNs;
        if (offset == offsetof(T, mRiseFromGraveCounter)) return &value.mFieldTimeNs;
        if (offset == offsetof(T, mTutorialTimer)) return &value.mBoardUiTimeNs;
        if (offset == offsetof(T, mCoinBankFadeCount)) return &value.mBoardUiTimeNs;
        if (offset == offsetof(T, mBoardFadeOutCounter)) return &value.mEndSequenceTimeNs;
        if (offset == offsetof(T, mNextSurvivalStageCounter)) return &value.mEndSequenceTimeNs;
        if (offset == offsetof(T, mScoreNextMowerCounter)) return &value.mEndSequenceTimeNs;
        if (offset == offsetof(T, mFlagRaiseCounter)) return &value.mFieldTimeNs;
        if (offset == offsetof(T, mIceTrapCounter)) return &value.mFieldTimeNs;
        if (offset == offsetof(T, mFwooshCountDown)) return &value.mFieldTimeNs;
        if (offset == offsetof(T, mFinalWaveSoundCounter)) return &value.mFieldTimeNs;
    }
    if constexpr (std::is_same_v<T, Challenge>)
    {
        if (offset == offsetof(T, mChallengeStateCounter)) return &value.mStateTimeNs;
        if (offset == offsetof(T, mConveyorBeltCounter)) return &value.mBeltTimeNs;
        if (offset >= offsetof(T, mCloudsCounter) && offset < offsetof(T, mCloudsCounter) + sizeof(value.mCloudsCounter)) return &value.mWeatherTimeNs;
        if (offset == offsetof(T, mRainCounter)) return &value.mWeatherTimeNs;
    }
    return nullptr;
}

template<class T> size_t NativeTimeOffset(const Dat64TimeSchema::Field& field)
{
    if constexpr (std::is_same_v<T, Board>)
        if (field.mOffset == 22036 - 528) return offsetof(Board, mLevelTimeNs);
    if constexpr (std::is_same_v<T, LawnMower>)
        if (field.mOffset == 32) return SIZE_MAX; // Retired, never-used sprite-frame duration.
    if constexpr (std::is_same_v<T, Plant>)
        if (field.mOffset == 56 || field.mOffset == 64) return SIZE_MAX; // Retired sprite clocks.
    if constexpr (std::is_same_v<T, Zombie>)
        if (field.mOffset == 320 || field.mOffset == 324 || field.mOffset == 328)
            return SIZE_MAX; // Owned by the boss only.
    size_t result = SIZE_MAX;
    VisitSaveMembers<T>([&](size_t native, size_t wire, size_t oldSize, size_t newSize) {
        if (field.mOffset >= wire && field.mOffset + 4 <= wire + oldSize)
        {
            if (newSize != oldSize * 4 && newSize != oldSize * 2)
                throw std::runtime_error(std::string(field.mName) + ": native time member is not 64 bit");
            result = native + (field.mOffset - wire) * (newSize / oldSize);
        }
    });
    if (result == SIZE_MAX) throw std::runtime_error("time field is missing its native mapping");
    return result;
}
// Board stores the populated waves in a separate byte stream.
inline constexpr size_t WaveOffset = 1888 - 528;
inline constexpr size_t WaveBytes = sizeof(Board::mZombiesInWave);
static_assert(WaveBytes == 20000);

template<class T> constexpr size_t RecordSize()
{
    if constexpr (PoolRecordBytes<T>) return PoolRecordBytes<T>;
    else if constexpr (std::is_same_v<T, Board>) return SaveV2Size<T>() - WaveBytes;
    else return SaveV2Size<T>();
}

template<class T> size_t RecordOffset(size_t offset)
{
    const auto wire = Dat64TimeSchema::V2Offset(offset, SaveTimeFields<T>());
    if constexpr (std::is_same_v<T, Board>)
        if (offset >= WaveOffset + WaveBytes) return wire - WaveBytes;
    return wire;
}

template<class T, class Copy> void VisitRecordRanges(Copy copy)
{
    VisitSaveMembers<T>([&](size_t native, size_t wire, size_t oldSize, size_t newSize) {
        if (oldSize != newSize) return;
        if constexpr (std::is_same_v<T, Board>)
            if (wire == WaveOffset) return;
        VisitSaveSegments<T>([&](size_t start, size_t, size_t length) {
            const size_t first = std::max(wire, start);
            const size_t last = std::min(wire + oldSize, start + length);
            if (first < last) copy(native + first - wire, RecordOffset<T>(first), last - first);
        });
    });
}

template<class T> requires (PoolRecordBytes<T> != 0)
void WriteSaveRecordTo(std::span<LegacyByte> bytes, const T& value, std::int64_t sampleTime)
{
    ReanimationHolder* owner = nullptr;
    if constexpr (std::is_same_v<T, Reanimation>) owner = SaveReanimationOwner(value);
    TransferPoolRecord(PoolFields<false>(bytes.data(), bytes.size()), value, nullptr, nullptr, sampleTime, owner);
}

template<class T> requires (PoolRecordBytes<T> == 0)
void WriteSaveRecordTo(std::span<LegacyByte> output, const T& value, std::int64_t)
{
    std::fill(output.begin(), output.end(), 0);
    VisitRecordRanges<T>([&](size_t native, size_t wire, size_t size) {
        std::memcpy(output.data() + wire, ObjectBytes(value) + native, size);
    });
    const auto ReadNs = [&](const Dat64TimeSchema::Field& field) {
        std::uint64_t result;
        const auto native = NativeTimeOffset<T>(field);
        if (native == SIZE_MAX) return std::uint64_t(0);
        if constexpr (std::is_same_v<T, Board> || std::is_same_v<T, Challenge>)
            if (const auto* clock = DeadlineClock(value, native))
            {
                Sexy::Deadline event;
                std::memcpy(&event, ObjectBytes(value) + native, sizeof(event));
                return static_cast<std::uint64_t>(event.Remaining(*clock));
            }
        std::memcpy(&result, ObjectBytes(value) + native, 8);
        if constexpr (SaveClockProjection::Supported<T>)
            result = static_cast<std::uint64_t>(SaveClockProjection::Encode(value, native, static_cast<std::int64_t>(result)));
        return result;
    };
    for (const auto& field : SaveTimeFields<T>())
    {
        const auto ns = ReadNs(field);
        std::memcpy(output.data() + RecordOffset<T>(field.mOffset), &ns, sizeof(ns));
    }
}

template<class T> std::vector<LegacyByte> WriteSaveRecord(const T& value, std::int64_t sampleNowNs = 0)
{
    std::vector<LegacyByte> result(RecordSize<T>());
    WriteSaveRecordTo(result, value, sampleNowNs);
    return result;
}

template<class T> requires (PoolRecordBytes<T> != 0)
void ReadSaveRecord(T& value, const LegacyByte* source, ReanimationHolder* owner = nullptr, Board* board = nullptr)
{
    if constexpr (std::is_same_v<T, Reanimation>)
    {
        owner = SaveReanimationOwner(value, owner);
        ClearNativeObject(value);
    }
    TransferPoolRecord(PoolFields<true>(source, PoolRecordBytes<T>), value, board, nullptr, 0, owner);
}

template<class T> requires (PoolRecordBytes<T> == 0)
void ReadSaveRecord(T& value, const LegacyByte* source, ReanimationHolder* owner = nullptr, Board* board = nullptr)
{
    if constexpr (std::is_same_v<T, Board>)
        std::memset(ObjectBytes(value) + offsetof(Board, mPaused), 0,
            sizeof(Board) - offsetof(Board, mPaused));
    else ClearNativeObject(value);
    VisitRecordRanges<T>([&](size_t native, size_t wire, size_t size) {
        std::memcpy(ObjectBytes(value) + native, source + wire, size);
    });
    if constexpr (std::is_same_v<T, Board>)
        value.mBoardUiTimeNs = value.mFieldTimeNs = value.mEndSequenceTimeNs = 0;
    if constexpr (std::is_same_v<T, Challenge>)
        value.mStateTimeNs = value.mWeatherTimeNs = value.mBeltTimeNs = 0;
    for (const auto& field : SaveTimeFields<T>())
    {
        const auto offset = NativeTimeOffset<T>(field);
        if (offset == SIZE_MAX) continue;
        std::uint64_t ns;
        std::memcpy(&ns, source + RecordOffset<T>(field.mOffset), sizeof(ns));
        auto decoded = ns;
        if constexpr (SaveClockProjection::Supported<T>)
            decoded = static_cast<std::uint64_t>(SaveClockProjection::Decode(value, offset, static_cast<std::int64_t>(ns)));
        std::memcpy(ObjectBytes(value) + offset, &decoded, 8);
        if constexpr (std::is_same_v<T, Board> || std::is_same_v<T, Challenge>)
            if (DeadlineClock(value, offset)) continue;
        if constexpr (std::is_same_v<T, Board>)
        {
            if (offset != offsetof(Board, mLevelTimeNs) &&
                offset != offsetof(Board, mNextZombieWaveTimeNs) &&
                offset != offsetof(Board, mZombieWaveCountdownDurationNs) &&
                offset != offsetof(Board, mOutOfMoneyEndTimeNs) &&
                offset != offsetof(Board, mCobCannonCursorEndTimeNs))
                std::memcpy(ObjectBytes(value) + offset + 8, &ns, 8);
        }
        else if constexpr (!std::is_same_v<T, ReanimatorTrackInstance>)
        {
            if constexpr (SaveClockProjection::Supported<T>)
                if (SaveClockProjection::IsRawTime(value, offset)) continue;
            std::memcpy(ObjectBytes(value) + offset + 8, &ns, 8);
        }
    }
    if constexpr (std::is_same_v<T, ReanimatorTrackInstance>)
        if (value.mBlendDurationNs < 0 || (value.mBlendEndTimeNs != 0 && value.mBlendDurationNs == 0))
            throw std::runtime_error("invalid saved blend deadline/duration");
}

template<class T> struct Dat64Layout
{
    static constexpr size_t Size() { return RecordSize<T>(); }
    static void Read(T& value, const LegacyByte* bytes, ReanimationHolder* owner = nullptr)
    {
        if constexpr (std::is_same_v<T, Music>)
        {
            const bool disabled = value.IsMusicDisabled();
            ReadSaveRecord(value, bytes); value.SetMusicDisabled(disabled);
        }
        else
            ReadSaveRecord(value, bytes, owner);
    }
    static void Write(LegacyByte* bytes, const T& value, std::int64_t sampleNowNs = 0)
    {
        WriteSaveRecordTo(std::span(bytes, Size()), value, sampleNowNs);
    }
};
}
