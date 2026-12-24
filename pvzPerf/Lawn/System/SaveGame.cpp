#include "ReanimClock.h"
#include "Music.h"
#include "SaveGame.h"
#include "LevelSaveFormat.h"
#include "Lawn/Board.h"
#include "Lawn/BoardTouch.h"
#include "Lawn/Challenge.h"
#include "Lawn/Cutscene.h"
#include "Lawn/SeedPacket.h"
#include "LawnApp.h"
#include "Lawn/CursorObject.h"
#include "widget/WidgetManager.h"
#include "Resources.h"
#include "ConstEnums.h"
#include "Lawn/MessageWidget.h"
#include "Sexy.TodLib/Attachment.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/TodParticle.h"
#include "Sexy.TodLib/TodCommon.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "TimeFields.h"
#include "NativeSaveFields.h"
#include "Dat64TimeSchema.h"
#include <span>

#include <bitset>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <vector>
#include "SaveRecordMapping.h"

using namespace SaveRecordMapping;

namespace
{
using LegacyByte = unsigned char;
}

//0x4813D0
void SaveGameContext::SyncBytes(void* theDest, int theReadSize)
{
	int aReadSize = theReadSize;
	if (mReading)
	{
		if ((unsigned long)ByteLeftToRead() < 4)
		{
			mFailed = true;
		}

		aReadSize = mFailed ? 0 : mBuffer.ReadLong();
	}
	else
	{
		mBuffer.WriteLong(theReadSize);
	}

	if (mReading)
	{
		if (aReadSize != theReadSize || ByteLeftToRead() < theReadSize)
		{
			mFailed = true;
		}

		if (mFailed)
		{
			memset(theDest, 0, theReadSize);
		}
		else
		{
			mBuffer.ReadBytes((uchar*)theDest, theReadSize);
		}
	}
	else
	{
		mBuffer.WriteBytes((uchar*)theDest, theReadSize);
	}
}

//0x481470
void SaveGameContext::SyncInt(int& theInt)
{
	if (mReading)
	{
		if ((unsigned long)ByteLeftToRead() < 4)
		{
			mFailed = true;
		}

		theInt = mFailed ? 0 : mBuffer.ReadLong();
	}
	else
	{
		mBuffer.WriteLong(theInt);
	}
}

namespace
{
// DAT64 records are byte-aligned and length-prefixed. The returned view is
// valid until the next buffer write. Readers only borrow the validated bytes.
std::span<LegacyByte> SyncRecordBlock(SaveGameContext& context, size_t size)
{
	auto& buffer = context.mBuffer;
	constexpr size_t maxBytes = INT_MAX / 8;
	if (context.mFailed || size > maxBytes || buffer.mData.size() > maxBytes)
	{
		context.mFailed = true;
		return {};
	}
	if (context.mReading)
	{
		int length = 0;
		context.SyncInt(length);
		if (context.mFailed || length != static_cast<int>(size) || context.ByteLeftToRead() < length)
		{
			context.mFailed = true;
			return {};
		}
		const size_t start = buffer.mReadBitPos / 8;
		buffer.mReadBitPos += length * 8;
		return std::span(buffer.mData).subspan(start, size);
	}
	if (buffer.mData.size() + 4 + size > maxBytes)
	{
		context.mFailed = true;
		return {};
	}
	buffer.WriteLong(static_cast<int>(size));
	const size_t start = buffer.mData.size();
	buffer.mData.resize(start + size);
	buffer.mDataBitSize = buffer.mWriteBitPos = static_cast<int>(buffer.mData.size() * 8);
	return std::span(buffer.mData).subspan(start, size);
}

template <typename T>
void SyncDat64Object(SaveGameContext& context, T& object)
{
	auto bytes = SyncRecordBlock(context, Dat64Layout<T>::Size());
	if (context.mFailed)
		return;
	if (context.mReading)
		Dat64Layout<T>::Read(object, bytes.data());
	else
		Dat64Layout<T>::Write(bytes.data(), object);
}

std::vector<std::int64_t> ParticleSampleTimes(Board& board)
{
    auto& particles = *Effects::particles;
    const auto battle = static_cast<std::int64_t>(board.mLevelTimeNs);
    const auto visual = Effects::animations->mVisualTimeNs;
    const auto& heads = particles.mClusterSlots;
    if (!heads.size()) return {};
    std::vector<std::int64_t> samples(heads[heads.size() - 1] + 1u, battle);
    const auto assign = [&](AttachmentID id, std::int64_t now) {
        for (auto* effect = Effects::attachments->Find(id); effect; effect = effect->Next())
            if (effect->mEffectType == EFFECT_PARTICLE)
                if (auto* particle = particles.FindCluster(effect->mEffectID))
                    samples[particle->mSlot] = now;
    };
    Reanimation* animation = nullptr;
    auto& animationPool = *Effects::animations;
    for (unsigned poolSlot = 0; poolSlot < animationPool.AllocationEnd(); ++poolSlot)
    {
        if (!animationPool.IsAllocated(poolSlot))
            continue;
        animation = &animationPool[poolSlot];
        if (animation->Definition() && animation->Tracks())
            for (int i = 0; i < animation->Definition()->mTracks.count; ++i)
                assign(animation->Tracks()[i].mAttachmentID, animation->mStartTimeNs + animation->mFrameAgeNs);
    }
    Zombie* zombie = nullptr;
    for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::zombies.IsAllocated(poolSlot))
            continue;
        zombie = &BoardState::zombies[poolSlot];
        assign(zombie->mAttachmentID, zombie->mFromWave == Zombie::ZOMBIE_WAVE_CUTSCENE ||
            zombie->mFromWave == Zombie::ZOMBIE_WAVE_UI ? visual : battle);
    }
    if (board.mCutScene)
        for (auto id : board.mCutScene->mVisualParticleIDs)
            if (auto* particle = particles.FindCluster(id))
                samples[particle->mSlot] = visual;
    if (board.mPoolIntroVisual && Lawn::gameScene == SCENE_LEVEL_INTRO &&
        !board.mCutScene->IsSurvivalRepick())
        if (auto* particle = particles.FindCluster(board.mPoolSparklyParticleID))
            samples[particle->mSlot] = visual;
    return samples;
}

// DAT64 6.9 pool: optional next generation, high water mark, live count, byte length,
// optional free stack, then (packed ID, payload) in slot order.
// A linked record stores its head ID, tagged length and effects in list order.
// Interior IDs preserve holes and the next allocation after a reload.
constexpr unsigned LinkedAttachment = 0x80;
constexpr size_t EffectBytes = 4 + 1 + 9 * sizeof(float);
constexpr size_t AttachmentBytes(unsigned count)
{
    return 1 + count * EffectBytes + (count - 1) * sizeof(std::uint16_t);
}

void WriteAttachment(LegacyByte* out, const AttachEffect& head)
{
    *out++ = static_cast<LegacyByte>(LinkedAttachment | head.mNumEffects);
    for (auto* effect = &head; effect; effect = effect->Next())
    {
        std::memcpy(out, &effect->mEffectID, 4);
        out[4] = static_cast<LegacyByte>(effect->mEffectType |
            (effect->mDontDrawIfParentHidden ? 0x40 : 0) | (effect->mDontPropogateColor ? 0x80 : 0));
        std::memcpy(out + 5, effect->mOffset.m, sizeof(effect->mOffset.m));
        out += EffectBytes;
        if (effect->mNext != UINT16_MAX)
        {
            std::memcpy(out, &effect->mNext, sizeof(effect->mNext));
            out += sizeof(effect->mNext);
        }
    }
}

// The bundled lineup templates use the earlier contiguous encoding. Stage
// both encodings by slot so RestoreAt always constructs in ascending order.
bool ReadAttachments(std::span<const LegacyByte> bytes, unsigned used, unsigned live,
    SavedOwners* owners, AttachmentPool* pool)
{
    struct Node
    {
        const LegacyByte* payload = nullptr;
        std::uint16_t next = UINT16_MAX;
        std::uint8_t count = 0;
    };
    std::vector<Node> nodes(used);
    unsigned minimumHead = 0;
    while (live)
    {
        if (bytes.size() < 5) return false;
        unsigned slot = Dat64TimeSchema::Read(bytes, 0, 4);
        const unsigned tag = bytes[4];
        const bool linked = tag & LinkedAttachment;
        const unsigned count = tag & 31;
        constexpr unsigned legacyWidths[] = {1, 2, 4, 16};
        const unsigned width = linked ? count : legacyWidths[tag >> 5];
        if (!count || count > MAX_EFFECTS_PER_ATTACHMENT || count > width || width > live ||
            slot < minimumHead || slot >= used || (linked && (tag & 0x60)) ||
            (!linked && (slot % width || width > used - slot))) return false;
        minimumHead = slot + (linked ? 1 : width);
        live -= width;
        bytes = bytes.subspan(5);
        const size_t length = linked ? AttachmentBytes(count) - 1 : count * EffectBytes;
        if (bytes.size() < length) return false;
        const auto* cursor = bytes.data();
        nodes[slot].count = static_cast<std::uint8_t>(count);
        for (unsigned i = 0; i < count; ++i)
        {
            if (slot >= used || nodes[slot].payload) return false;
            auto& node = nodes[slot];
            node.payload = linked ? cursor : bytes.data() + (count - 1 - i) * EffectBytes;
            const auto kind = node.payload[4] & 0x3f;
            if (kind > EFFECT_OTHER) return false;
            if (owners && kind == EFFECT_PARTICLE)
            {
                unsigned cluster;
                std::memcpy(&cluster, node.payload, sizeof(cluster));
                if (cluster != PARTICLECLUSTERID_NULL)
                {
                    if (cluster >= PARTICLE_CLUSTER_CAPACITY || !owners->attachedClusters[cluster]) return false;
                    owners->attachedClusters.reset(cluster);
                }
            }
            if (i + 1 < count)
            {
                if (linked)
                {
                    cursor += EffectBytes;
                    std::memcpy(&node.next, cursor, sizeof(node.next));
                    cursor += sizeof(node.next);
                }
                else node.next = static_cast<std::uint16_t>(slot + 1);
                slot = node.next;
            }
        }
        bytes = bytes.subspan(length);
    }
    if (!bytes.empty()) return false;
    if (!pool) return true;
    for (unsigned slot = 0; slot < used; ++slot)
    {
        const auto& node = nodes[slot];
        if (!node.payload) continue;
        if (pool->RestoreAt(slot) == AttachmentPool::InvalidID) return false;
        auto& effect = (*pool)[slot];
        effect.mNext = node.next;
        effect.mNumEffects = node.count;
        std::memcpy(&effect.mEffectID, node.payload, 4);
        effect.mEffectType = static_cast<EffectType>(node.payload[4] & 0x3f);
        effect.mDontDrawIfParentHidden = (node.payload[4] & 0x40) != 0;
        effect.mDontPropogateColor = (node.payload[4] & 0x80) != 0;
        std::memcpy(effect.mOffset.m, node.payload + 5, sizeof(effect.mOffset.m));
    }
    return true;
}

template<class T> constexpr size_t FreeStackBytes(unsigned used, unsigned live)
{
    if constexpr (std::is_same_v<T, AttachEffect> || std::is_same_v<T, TodParticle>) return 0;
    return (used - live) * sizeof(std::uint16_t);
}

// DAT64 6.9 stores generation-tagged pickup references. Only the save stream
// needs the tag now; a freshly written pool uses generation 1 for every card.
template<class Pool>
constexpr bool HasWireGeneration = Pool::TracksGenerations || std::is_same_v<typename Pool::value_type, Pickup>;
constexpr unsigned savedPickupKey = 1u << 16;

template<class Pool>
bool ValidatePoolRecords(std::span<const LegacyByte> bytes, unsigned used, unsigned live, SavedOwners& owners)
{
	using T = typename Pool::value_type;
	const size_t freeBytes = FreeStackBytes<T>(used, live);
	if (bytes.size() < freeBytes)
		return false;
    if constexpr (std::is_same_v<T, AttachEffect>)
        return ReadAttachments(bytes, used, live, &owners, nullptr);
    else
    {
		const size_t recordsEnd = freeBytes + live * (4 + Dat64Layout<T>::Size());
		if (bytes.size() < recordsEnd) return false;
		if constexpr (std::is_same_v<T, Reanimation>)
		{
			const size_t tail = bytes.size() - recordsEnd;
			if (tail % sizeof(std::uint16_t) || tail / sizeof(std::uint16_t) > live)
				return false;
		}
		else if (bytes.size() != recordsEnd)
			return false;
	}

	// Ordinary arrays must partition the used range into free and live slots.
	std::vector<bool> seen(freeBytes ? used : 0);
	for (size_t at = 0; at < freeBytes; at += 2)
	{
		std::uint16_t index;
		std::memcpy(&index, bytes.data() + at, 2);
		if (index >= used || seen[index])
			return false;
		seen[index] = true;
	}
	bytes = bytes.subspan(freeBytes);
	unsigned next = 0;
	for (unsigned remaining = live; remaining;)
	{
		if (bytes.size() < 4)
			return false;
		unsigned id;
		std::memcpy(&id, bytes.data(), 4);
		unsigned index;
		if constexpr (HasWireGeneration<Pool>)
			index = id & DATA_ARRAY_INDEX_MASK;
		else
			index = Pool::SlotOf(id);
		if ((HasWireGeneration<Pool> && !(id & DATA_ARRAY_KEY_MASK)) || index < next || index >= used || (freeBytes && seen[index]))
			return false;
		next = index + 1;
		bytes = bytes.subspan(4);
        if constexpr (!std::is_same_v<T, AttachEffect>)
        {
            if constexpr (std::is_same_v<T, TodParticle>)
            {
                owners.particles.set(index);
                ++owners.outstanding;
            }
            else if constexpr (std::is_same_v<T, PottedPlant>)
            {
                owners.gifts.set(index);
                ++owners.outstanding;
            }
            else if constexpr (std::is_same_v<T, Pickup>)
            {
                const auto type = static_cast<PickupType>(Dat64TimeSchema::Read(bytes, 0, 4));
                if (Pickup::HasGift(type) && !owners.Claim(owners.gifts, Dat64TimeSchema::Read(bytes, 4, 4)))
                    return false;
            }
            else if constexpr (std::is_same_v<T, Plant>)
            {
                constexpr unsigned plantParticleOffset = 185;
                if (!owners.RegisterBoardCluster(Dat64TimeSchema::Read(bytes, plantParticleOffset, 4))) return false;
                const auto type = static_cast<SeedType>(Dat64TimeSchema::Read(bytes, 0, 4));
                if (Plant::MagnetItemCount(type))
                {
                    const unsigned run = Dat64TimeSchema::Read(bytes, 4, 4);
                    if (run != UINT32_MAX && (!owners.Claim(owners.magnets, run) ||
                        owners.gold[run] != (type == SEED_GOLD_MAGNET)))
                        return false;
                }
            }
            else if constexpr (std::is_same_v<T, GridItem>)
            {
                constexpr unsigned gridParticleOffset = 92;
                if (!owners.RegisterBoardCluster(Dat64TimeSchema::Read(bytes, gridParticleOffset, 4))) return false;
                if (Dat64TimeSchema::Read(bytes, 0, 4) == GRIDITEM_STINKY) return false;
            }
            else if constexpr (std::is_same_v<T, Zombie>)
            {
                if (Dat64TimeSchema::Read(bytes, 0, 4) == ZOMBIE_BOSS && ++owners.bosses > ZOMBOSS_CAPACITY)
                    return false;
            }
			--remaining;
			bytes = bytes.subspan(Dat64Layout<T>::Size());
		}
	}
	// The remaining bytes of the animation pool are the ordered scene slots.
	// The free stack and records above already partition [0, used).
	if constexpr (std::is_same_v<T, Reanimation>)
	{
		unsigned first = 0;
		while (!bytes.empty())
		{
			std::uint16_t slot;
			std::memcpy(&slot, bytes.data(), sizeof(slot));
			if (slot < first || slot >= used || (freeBytes && seen[slot]))
				return false;
			first = slot + 1;
			bytes = bytes.subspan(sizeof(slot));
		}
	}
	return bytes.empty();
}

template<class Pool>
void WritePool(SaveGameContext& context, Pool& pool, unsigned live, std::span<const std::int64_t> particleTimes,
    std::span<const std::uint16_t> sceneSlots, const auto& slots, std::int64_t sampleTime)
{
	using T = typename Pool::value_type;
	const size_t freeBytes = FreeStackBytes<T>(pool.AllocationEnd(), live);
	size_t length = freeBytes;
	if constexpr (std::is_same_v<T, AttachEffect>)
	{
        for (unsigned slot = 0; slot < pool.AllocationEnd(); ++slot)
            if (pool.IsAllocated(slot) && pool[slot].mNumEffects)
                length += 4 + AttachmentBytes(pool[slot].mNumEffects);
	}
	else
		length += live * (4 + Dat64Layout<T>::Size());
	if constexpr (std::is_same_v<T, Reanimation>)
		length += sceneSlots.size_bytes();

	auto bytes = SyncRecordBlock(context, length);
	if (context.mFailed)
		return;
	auto* out = bytes.data() + freeBytes;
	if constexpr (requires { Pool::SlotCount; } && !std::is_same_v<T, TodParticle> && !std::is_same_v<T, AttachEffect>)
	{
		auto* hole = bytes.data();
		for (unsigned slot = 0; slot < pool.AllocationEnd(); ++slot)
		{
			if (pool.IsAllocated(slot)) continue;
			const auto index = static_cast<std::uint16_t>(slot);
			std::memcpy(hole, &index, sizeof(index));
			hole += sizeof(index);
		}
	}
	else if constexpr (requires { pool.CopyFreeSlots(bytes.data()); })
		if (freeBytes) pool.CopyFreeSlots(bytes.data());
	const auto writeSlot = [&](unsigned poolSlot)
	{
        if constexpr (std::is_same_v<T, AttachEffect>)
            if (!pool[poolSlot].mNumEffects) return;
		unsigned id = poolSlot;
		if constexpr (Pool::TracksGenerations) id = pool.PackedID(poolSlot);
        else if constexpr (std::is_same_v<T, Pickup>) id |= savedPickupKey;
		std::memcpy(out, &id, 4);
		out += 4;
		const auto& item = pool[poolSlot];
		if constexpr (std::is_same_v<T, AttachEffect>)
		{
			WriteAttachment(out, item);
			out += AttachmentBytes(item.mNumEffects);
		}
		else
		{
			std::int64_t sample = sampleTime;
            if constexpr (std::is_same_v<T, TodParticle>)
                sample = particleTimes[item.mParticleEmitter->mParticleCluster->mSlot];
			Dat64Layout<T>::Write(out, item, sample);
			out += Dat64Layout<T>::Size();
		}
	};
	if constexpr (requires { pool.IsAllocated(0); })
	{
		for (unsigned slot = 0; slot < pool.AllocationEnd(); ++slot)
			if (pool.IsAllocated(slot))
				writeSlot(slot);
	}
	else
	{
		for (const auto slot : slots)
			writeSlot(slot);
	}
	if constexpr (std::is_same_v<T, Reanimation>)
	{
		if (!sceneSlots.empty())
		{
			std::memcpy(out, sceneSlots.data(), sceneSlots.size_bytes());
			out += sceneSlots.size_bytes();
		}
	}
	TOD_ASSERT(out == bytes.data() + length);
}

template<class Pool, class Slots = std::nullptr_t>
void SyncDat64DataArray(SaveGameContext& context, Pool& pool, Board* board = nullptr,
	Slots&& slots = nullptr, std::span<const std::int64_t> particleTimes = {})
{
	if constexpr (requires { Pool::SlotCount; })
		static_assert(Pool::SlotCount <= DATA_ARRAY_MAX_SIZE);
	else
		static_assert(Pool::MaxSize() <= DATA_ARRAY_MAX_SIZE, "DAT64 6.9 stores 16-bit slots and free stack entries");
	using T = typename Pool::value_type;
	if (context.mFailed)
		return;
	unsigned nextKey = 0;
	unsigned used = pool.AllocationEnd();
	unsigned live = pool.Size();
	if constexpr (Pool::TracksGenerations)
	{
		nextKey = pool.NextKey();
        context.SyncUint(nextKey);
    }
    else if constexpr (std::is_same_v<T, Pickup>)
    {
        nextKey = 2;
        context.SyncUint(nextKey);
	}
	context.SyncUint(used);
	context.SyncUint(live);
	if (!context.mReading)
	{
		std::span<const std::uint16_t> sceneSlots;
		if constexpr (std::is_same_v<T, Reanimation>)
			sceneSlots = Effects::animations->IndependentSlots();
		std::int64_t sampleTime = 0;
        if constexpr (std::is_same_v<T, Pickup>)
            sampleTime = Effects::animations->mVisualTimeNs;
        WritePool(context, pool, live, particleTimes, sceneSlots, slots, sampleTime);
		return;
	}

	// The entire pool stream has been validated before SyncBoard mutates anything.
	int length = 0;
	context.SyncInt(length);
	if (context.mFailed || length < 0 || length > context.ByteLeftToRead())
	{
		context.mFailed = true;
		return;
	}
	const auto* in = context.mBuffer.GetDataPtr() + context.mBuffer.mReadBitPos / 8;
	context.mBuffer.mReadBitPos += length * 8;
	if constexpr (Pool::TracksGenerations)
		pool.BeginLoad(used, nextKey);
	const size_t freeBytes = FreeStackBytes<T>(used, live);
    if constexpr (std::is_same_v<T, AttachEffect>)
    {
        if (!ReadAttachments({in, static_cast<size_t>(length)}, used, live, nullptr, &pool))
            context.mFailed = true;
    }
	else if constexpr (requires { Pool::SlotCount; })
	{
		// Free order is implicit. Only live records need construction.
		in += freeBytes;
		for (unsigned i = 0; i < live; ++i)
		{
			unsigned id;
			std::memcpy(&id, in, sizeof(id));
			in += sizeof(id);
			if constexpr (std::is_same_v<T, Pickup>)
            {
                slots[id & DATA_ARRAY_INDEX_MASK] = static_cast<std::uint16_t>(id >> 16);
                id &= DATA_ARRAY_INDEX_MASK;
            }
            const auto slot = pool.RestoreAt(id);
			if (slot == Pool::InvalidID)
			{
				context.mFailed = true;
				return;
			}
			if constexpr (std::is_same_v<T, GridItem> || std::is_same_v<T, Pickup>)
				ReadSaveRecord(pool[slot], in, board);
			else
				Dat64Layout<T>::Read(pool[slot], in);
			in += Dat64Layout<T>::Size();
		}
		if constexpr (std::is_same_v<T, Reanimation>)
		{
			const auto* end = context.mBuffer.GetDataPtr() + context.mBuffer.mReadBitPos / 8;
			while (in < end)
			{
				std::uint16_t slot;
				std::memcpy(&slot, in, sizeof(slot));
				in += sizeof(slot);
				if (!Effects::animations->InsertIndependent(static_cast<ReanimationID>(slot)))
					throw std::runtime_error("Invalid animation in scene index");
			}
		}
	}
	else
	{
		pool.RestoreFreeSlots(in, used - live);
		in += freeBytes;
		try
		{
			for (unsigned i = 0; i < live; ++i)
			{
				unsigned id;
				std::memcpy(&id, in, 4);
				in += 4;
				T* item = pool.DataArrayPrepareItemForLoad(Pool::SlotOf(id), id);
				if constexpr (std::is_same_v<T, Zombie> || std::is_same_v<T, Plant>)
                    ReadSaveRecord(*item, in, board);
				else
					Dat64Layout<T>::Read(*item, in);
				in += Dat64Layout<T>::Size();
			}

		}
		catch (...)
		{
			pool.DataArrayRepairAfterFailedLoad();
			throw;
		}
	}
}

// One mask byte per track. The five fields follow in mask order. A default
// track needs no payload, including its default blend pose and white color.
enum TrackField : unsigned
{
	Blend = 1, Shake = 2, Attached = 4, Tint = 8, Options = 16
};

unsigned TrackMask(const ReanimatorTrackInstance& track)
{
	unsigned mask = 0;
	if (track.mBlendEndTimeNs != 0)
		mask |= Blend;
	if (std::bit_cast<unsigned>(track.mShakeOverride) || std::bit_cast<unsigned>(track.mShakeX) ||
		std::bit_cast<unsigned>(track.mShakeY))
		mask |= Shake;
	if (track.mAttachmentID != ATTACHMENTID_NULL) mask |= Attached;
	if (track.mTrackColor != Color::White) mask |= Tint;
	if (track.mIgnoreClipRect || !track.mTruncateDisappearingFrames ||
		track.mIgnoreColorOverride || track.mIgnoreExtraAdditiveColor)
		mask |= Options;
	return mask;
}

size_t TrackBytes(unsigned mask)
{
	return ((mask & Blend) ? 48 : 0) + ((mask & Shake) ? 12 : 0) +
		((mask & Attached) ? 4 : 0) +
		((mask & Tint) ? 16 : 0) + ((mask & Options) ? 1 : 0);
}

template<bool Reading>
bool SyncTrackFields(ReanimatorTrackInstance& track, unsigned mask, LegacyByte*& cursor)
{
	static_assert(sizeof(ReanimatorBlendTransform) == 32 && sizeof(Color) == 16);
	static_assert(sizeof(AttachmentID) == 4 && sizeof(int) == 4);
	auto field = [&](auto& value)
	{
		if constexpr (Reading)
			std::memcpy(&value, cursor, sizeof(value));
		else
			std::memcpy(cursor, &value, sizeof(value));
		cursor += sizeof(value);
	};
	if (mask & Blend)
	{
		field(track.mBlendEndTimeNs);
		field(track.mBlendDurationNs);
		field(track.mBlendTransform);
		if constexpr (Reading)
			if (track.mBlendDurationNs < 0 || (track.mBlendEndTimeNs && !track.mBlendDurationNs))
				return false;
	}
	if (mask & Shake)
	{
		field(track.mShakeOverride);
		field(track.mShakeX);
		field(track.mShakeY);
	}
	if (mask & Attached) field(track.mAttachmentID);
	if (mask & Tint) field(track.mTrackColor);
	if (mask & Options)
	{
		if constexpr (Reading)
		{
			const unsigned flags = *cursor++;
			if (flags > 15) return false;
			track.mIgnoreClipRect = (flags & 1) != 0;
			track.mTruncateDisappearingFrames = (flags & 2) != 0;
			track.mIgnoreColorOverride = (flags & 4) != 0;
			track.mIgnoreExtraAdditiveColor = (flags & 8) != 0;
		}
		else
			*cursor++ = static_cast<LegacyByte>(unsigned(track.mIgnoreClipRect) |
				(track.mTruncateDisappearingFrames << 1) | (track.mIgnoreColorOverride << 2) |
				(track.mIgnoreExtraAdditiveColor << 3));
	}
	return true;
}

void SyncDat64TrackInstances(SaveGameContext& context, ReanimatorTrackInstance* tracks, int count)
{
	auto masks = SyncRecordBlock(context, count);
	if (context.mFailed) return;
	const auto offset = masks.data() - context.mBuffer.mData.data();
	size_t length = 0;
	for (int i = 0; i < count; ++i)
	{
		if (!context.mReading)
			masks[i] = static_cast<LegacyByte>(TrackMask(tracks[i]));
		if (masks[i] > (Blend | Shake | Attached | Tint | Options))
		{
			context.mFailed = true;
			return;
		}
		length += TrackBytes(masks[i]);
	}
	auto payload = SyncRecordBlock(context, length);
	if (context.mFailed) return;
	// Appending the payload can relocate the output buffer.
	const auto* tags = context.mBuffer.mData.data() + offset;
	auto* cursor = payload.data();
	for (int i = 0; i < count; ++i)
	{
		if (context.mReading)
		{
			if (tags[i] && !SyncTrackFields<true>(tracks[i], tags[i], cursor))
			{
				context.mFailed = true;
				return;
			}
		}
		else if (tags[i])
			SyncTrackFields<false>(tracks[i], tags[i], cursor);
	}
}
}

// DAT64 6.5: one ID per aligned run, in head-slot order. Capacity includes
// padding and deferred emitters. Only the initialized prefix has records.
static_assert(MAX_EMITTERS_PER_CLUSTER <= UINT8_MAX);
constexpr size_t ClusterHeaderBytes = 6 + PoolRecordBytes<TodParticleCluster>;
constexpr size_t EmitterBytes = PoolRecordBytes<TodParticleEmitter> + 2;

static void WriteEmitterBlocks(SaveGameContext& context, TodParticleHolder& holder,
    std::span<const std::int64_t> times)
{
    // A borrowed definition has no stable catalog ID for a different process.
    if (!holder.mCustomDefinitions.empty())
    {
        context.mFailed = true;
        return;
    }
    size_t length = 0;
    holder.ForEachCluster([&](const TodParticleCluster& group) {
        length += ClusterHeaderBytes + group.mEmitterCount * EmitterBytes;
        for (const auto& emitter : group.Emitters())
            length += 4 * emitter.ParticleRosterCount();
    });
    auto block = SyncRecordBlock(context, length);
    if (context.mFailed) return;
    PoolFields<false> write(block.data(), block.size());
    holder.ForEachCluster([&](const TodParticleCluster& group) {
        const auto capacity = std::bit_ceil(group.mEmitterCount);
        write(group.ID(), capacity, group.mEmitterCount);
        TransferPoolRecord(write.Payload(PoolRecordBytes<TodParticleCluster>), group);
        for (const auto& emitter : group.Emitters())
        {
            if (!ParticleLayout::Contains(group.mEffectType, emitter.mDefinitionIndex))
                throw std::logic_error("Emitter definition outside owner range");
            TransferPoolRecord(write.Payload(PoolRecordBytes<TodParticleEmitter>), emitter,
                nullptr, nullptr, times[group.mSlot]);
            std::array<ParticleID, MAX_PARTICLES_PER_EMITTER> ids;
            emitter.CollectParticleIDs(ids.data());
            write(emitter.mParticleCount);
            for (int j = emitter.mParticleCount; j > 0; --j)
            {
                write(ids[j - 1]);
            }
        }
    });
    write.Finish();
}

static bool ReadEmitterBlocks(std::span<const LegacyByte> block, SavedOwners* owners, TodParticleHolder* holder)
{
    PoolFields<true> read(block.data(), block.size());
    unsigned previousEnd = 0, liveEmitters = 0;
    while (read.Remaining())
    {
        if (read.Remaining() < ClusterHeaderBytes) return false;
        unsigned id;
        std::uint8_t capacity, count;
        read(id, capacity, count);
        const unsigned first = id;
        if (first >= PARTICLE_CLUSTER_CAPACITY || !std::has_single_bit(capacity) ||
            capacity > MAX_EMITTERS_PER_CLUSTER || count > capacity ||
            first < previousEnd)
            return false;
        previousEnd = first + 1;
        TodParticleCluster header{};
        TransferPoolRecord(read.Payload(PoolRecordBytes<TodParticleCluster>), header);
        if (unsigned(header.mEffectType) >= unsigned(GeneratedDefinitions::ActiveParticleCount) ||
            unsigned(header.mEffectType) >= NUM_PARTICLES) return false;
        auto& definition = GeneratedDefinitions::Particles[header.mEffectType];
        if (header.mVariant >= definition.mVariantCount) return false;
        if (owners)
        {
            if (header.mIsAttachment && !header.mDrawAsCutsceneParticle)
                owners->attachedClusters.set(first);
            else if (!header.mIsAttachment)
                owners->boardClusters.reset(first);
        }
        TodParticleCluster* group = nullptr;
        if (holder)
        {
            if (holder->mClusters.RestoreAt(first) == ParticleClusterPool::InvalidID)
                return false;
            holder->mClusterSlots.set(first, true);
            group = &holder->mClusters[first];
            header.mSlot = first;
            header.mParticleHolder = holder;
            *group = header;
        }
        auto* link = group ? &group->mFirstEmitter : nullptr;
        std::bitset<MAX_EMITTERS_PER_CLUSTER> bindings;
        for (unsigned i = 0; i < count; ++i)
        {
            if (read.Remaining() < EmitterBytes) return false;
            TodParticleEmitter emitter{};
            TransferPoolRecord(read.Payload(PoolRecordBytes<TodParticleEmitter>), emitter);
            std::uint16_t particles;
            read(particles);
            if (!ParticleLayout::Contains(header.mEffectType, emitter.mDefinitionIndex) || emitter.mCrossFadeEmitterID > MAX_EMITTERS_PER_CLUSTER ||
                particles > MAX_PARTICLES_PER_EMITTER || read.Remaining() < 4U * particles)
                return false;
            std::array<ParticleID, MAX_PARTICLES_PER_EMITTER> ids;
            auto roster = std::span(ids).first(particles);
            if (emitter.mLocalSlot == UINT8_MAX)
            {
                if (particles) return false;
                continue;
            }
            if (emitter.mLocalSlot == UINT8_MAX - 1)
                emitter.mLocalSlot = static_cast<std::uint8_t>(i);
            if (bindings.test(emitter.mLocalSlot) || ++liveEmitters > PARTICLE_EMITTER_CAPACITY)
                return false;
            bindings.set(emitter.mLocalSlot);
            for (auto& particleID : roster)
            {
                read(particleID);
                if (particleID >= PARTICLE_POOL_CAPACITY || (owners && !owners->Claim(owners->particles, particleID)))
                    return false;
            }
            if (holder)
            {
                const auto slot = holder->mEmitters.Alloc();
                if (slot == ParticleEmitterPool::InvalidID) return false;
                auto& restored = holder->mEmitters[slot];
                restored = emitter;
                restored.mParticleCluster = group;
                *link = slot;
                link = &restored.mNextEmitter;
                ++group->mEmitterCount;
                restored.RestoreParticles(roster);
            }
        }
    }
    return !owners || (!owners->outstanding && owners->boardClusters.none());
}

// All variable-length pool blocks are validated before SyncBoard mutates a board.
static std::span<const LegacyByte> ReadPoolBlock(SaveGameContext& context)
{
    int length = 0;
    context.SyncInt(length);
    if (context.mFailed || length < 0 || length > context.ByteLeftToRead())
    {
        context.mFailed = true;
        return {};
    }
    const auto* data = context.mBuffer.GetDataPtr() + context.mBuffer.mReadBitPos / 8;
    context.mBuffer.mReadBitPos += length * 8;
    return {data, static_cast<size_t>(length)};
}


//0x4818F0
void SyncReanimation(Board* theBoard, Reanimation* theReanimation, SaveGameContext& theContext)
{
	if (theContext.mFailed)
		return;
	// SyncBoard restores the pool record first; its runtime track handle is
	// empty. Overwriting a live animation would discard its attachment owner.
	if (theContext.mReading && theReanimation->Tracks() != nullptr)
		throw std::logic_error("SyncReanimation: destination already owns tracks");

	// The pool record already identifies the definition. Keep the duplicate
	// wire tag for compatibility and verify it before indexing the table.
	int type = static_cast<int>(theReanimation->mReanimationType);
	theContext.SyncInt(type);
	if (theContext.mFailed || type < 0 || type >= NUM_REANIMS ||
		type != static_cast<int>(theReanimation->mReanimationType))
	{
		theContext.mFailed = true;
		return;
	}
	if (theContext.mReading)
		ReanimatorEnsureDefinitionLoaded(theReanimation->mReanimationType, true);
	auto* aDefinition = &GeneratedDefinitions::Reanimations[type];
	if ((!theContext.mReading && theReanimation->Definition() != aDefinition) ||
		!theReanimation->ValidAppearance())
	{
		theContext.mFailed = true;
		return;
	}

	const int aTrackCount = aDefinition->mTracks.count;
	if (aTrackCount < 0 || (aTrackCount && !theReanimation->mFrameCount) ||
        theReanimation->mFrameBasePose < NO_BASE_POSE ||
        theReanimation->mFrameBasePose >= aDefinition->mTracks.frameCount ||
        theReanimation->mFrameStart + theReanimation->mFrameCount >
            (aTrackCount ? aDefinition->mTracks.frameCount : 0) ||
        static_cast<size_t>(aTrackCount) >
		static_cast<size_t>(INT_MAX) / sizeof(ReanimatorTrackInstance))
	{
		theContext.mFailed = true;
		return;
	}
	// A partial read must release storage without following unvalidated attachment IDs.
	auto releaseTracks = [](Reanimation* animation) { animation->FreeTracks(); };
	std::unique_ptr<Reanimation, decltype(releaseTracks)> pending(nullptr, releaseTracks);
	if (theContext.mReading)
	{
		theReanimation->mReanimationHolder = Effects::animations;
		theReanimation->AllocateTracks(aTrackCount);
		pending.reset(theReanimation);
	}
	if (aTrackCount)
		SyncDat64TrackInstances(theContext, theReanimation->Tracks(), aTrackCount);
	if (theContext.mFailed)
		return;
	if (theContext.mReading)
	{
		pending.release();
		theReanimation->RebuildTrackActivityMasks();  // P4：派生掩码随轨道段重建（不入盘）
	}
}

namespace
{
// Diagnostic codes are local to DAT64 validation.
enum class DataArrayKind : std::uint16_t
{
	Unknown = 0,
	Zombies = 1,
	Plants = 2,
	Projectiles = 3,
	Pickups = 4,
	LawnMowers = 5,
	GridItems = 6,
	ParticleClusters = 7,
	ParticleEmitters = 8,
	Particles = 9,
	Reanimations = 10,
	Attachments = 11,
    MagnetItems = 12,
    GiftPlants = 13
};

bool ValidateDat64PoolHeaders(const LegacyByte*, size_t, const Board&, DataArrayKind&);
}

static bool ReadWaves(std::span<const LegacyByte> bytes, unsigned waves, Board* board)
{
    if (waves > MAX_ZOMBIE_WAVES) return false;
    for (unsigned wave = 0; wave < waves; ++wave)
    {
        if (bytes.empty()) return false;
        const unsigned count = bytes.front();
        bytes = bytes.subspan(1);
        if (count > MAX_ZOMBIES_IN_WAVE || count > bytes.size()) return false;
        for (unsigned i = 0; i < count; ++i)
        {
            if (bytes[i] >= NUM_ZOMBIE_TYPES) return false;
            if (board) board->mZombiesInWave[wave][i] = static_cast<ZombieType>(bytes[i]);
        }
        if (board && count < MAX_ZOMBIES_IN_WAVE)
            board->mZombiesInWave[wave][count] = ZOMBIE_INVALID;
        bytes = bytes.subspan(count);
    }
    return bytes.empty();
}

static void SyncWaves(SaveGameContext& context, Board& board)
{
    static_assert(NUM_ZOMBIE_TYPES <= 256 && MAX_ZOMBIES_IN_WAVE <= 255);
    if (context.mReading)
    {
        if (!ReadWaves(ReadPoolBlock(context), board.mNumWaves, &board)) context.mFailed = true;
        return;
    }
    if (unsigned(board.mNumWaves) > MAX_ZOMBIE_WAVES) { context.mFailed = true; return; }
    std::array<LegacyByte, MAX_ZOMBIE_WAVES * (1 + MAX_ZOMBIES_IN_WAVE)> data;
    size_t used = 0;
    for (int wave = 0; wave < board.mNumWaves; ++wave)
    {
        auto& count = data[used++];
        count = 0;
        for (auto type : board.mZombiesInWave[wave])
        {
            if (type == ZOMBIE_INVALID) break;
            if (unsigned(type) >= NUM_ZOMBIE_TYPES) { context.mFailed = true; return; }
            data[used++] = static_cast<LegacyByte>(type);
            ++count;
        }
    }
    context.SyncBytes(data.data(), static_cast<int>(used));
}

//0x4819D0
void SyncBoard(SaveGameContext& theContext, Board* theBoard)
{
	if (theContext.mFailed)
		return;
	if (theContext.mReading)
	{
		DataArrayKind failedPool = DataArrayKind::Unknown;
		const auto& buffer = theContext.mBuffer;
		const size_t start = buffer.mReadBitPos / 8;
		if (start >= buffer.mData.size() ||
			!ValidateDat64PoolHeaders(buffer.mData.data() + start, buffer.mData.size() - start, *theBoard, failedPool))
		{
			TodTraceAndLog("DAT64_POOL_REJECT pool=%llu reason=structure", static_cast<unsigned long long>(failedPool));
			theContext.mFailed = true;
			return;
		}
	}
	// Pointer-free records deliberately clear process-local owners. Rebind
	// them before ANY read exit, including a later bad field or exception,
	// so normal Board/Zombie cleanup never sees a half-restored null owner.
    std::array<std::uint16_t, PICKUP_POOL_CAPACITY> pickupKeys;
    bool clocksRestored = false;
	struct RuntimeBindings
	{
		Board* board;
		const bool& clocksRestored;
        ~RuntimeBindings() { if (board) FixBoardAfterLoad(board, clocksRestored); }
	} aRuntimeBindings{theContext.mReading ? theBoard : nullptr, clocksRestored};

	// Retire old child IDs before their animation and particle pools are restored.
	if (theContext.mReading)
	{
		Effects::attachments->FreeAll();
		theBoard->ClearZombiePool();
		theBoard->ClearProjectiles();
		theBoard->ClearLawnMowers();
		theBoard->ClearGridItems();
	}

	{
		SyncDat64Object(theContext, *theBoard);
		if (theContext.mFailed || theBoard->mLevelTimeNs > std::uint64_t(INT64_MAX))
		{
			theContext.mFailed = true;
			return;
		}
        SyncWaves(theContext, *theBoard);
        if (theContext.mFailed) return;
        const auto particleTimes = theContext.mReading ? std::vector<std::int64_t>{} : ParticleSampleTimes(*theBoard);
		SyncDat64DataArray(theContext, BoardState::zombies, theBoard);
        // Release old owners before replacing either child pool. New IDs
        // may reuse both the slot and the generation of the previous board.
        if (theContext.mFailed) return;
        if (theContext.mReading)
        {
            theBoard->ClearPlantPool();
            theBoard->ClearPickups();
        }
        auto& magnets = BoardState::magnetItems;
        if (theContext.mReading)
        {
            if (!ReadMagnetBlock(ReadPoolBlock(theContext), nullptr, &magnets))
            {
                theContext.mFailed = true;
                return;
            }
        }
        else
        {
            MagnetHeads heads{};
            for (unsigned slot = 0; slot < BoardState::plants.AllocationEnd(); ++slot)
            {
                if (!BoardState::plants.IsAllocated(slot))
                    continue;
                const auto& plant = BoardState::plants[slot];
                const auto count = Plant::MagnetItemCount(plant.mSeedType);
                if (!count || plant.mMagnet.runID == magnets.InvalidID)
                    continue;
                const auto head = plant.mMagnet.runID;
                if (head >= magnets.AllocationEnd() || heads[head])
                {
                    theContext.mFailed = true;
                    return;
                }
                heads[head] = static_cast<std::uint8_t>(count);
            }
            auto block = SyncRecordBlock(theContext, MagnetBlockSize(magnets, heads));
            if (theContext.mFailed) return;
            WriteMagnetBlock(magnets, heads, block);
        }
        SyncDat64DataArray(theContext, BoardState::plants, theBoard);
        OrderedSlotIndex<GARDEN_GIFT_CAPACITY> giftSlots;
        if (!theContext.mReading)
        {
            for (unsigned slot = 0; slot < BoardState::pickups.AllocationEnd(); ++slot)
            {
                if (!BoardState::pickups.IsAllocated(slot))
                    continue;
                const auto& pickup = BoardState::pickups[slot];
                if (Pickup::HasGift(pickup.mType))
                    giftSlots.set(pickup.mGiftID, true);
            }
            if (giftSlots.size() != BoardState::giftPlants.Size())
            {
                theContext.mFailed = true;
                return;
            }
        }
        SyncDat64DataArray(theContext, BoardState::giftPlants);
		SyncDat64DataArray(theContext, BoardState::projectiles);
		SyncDat64DataArray(theContext, BoardState::pickups, theBoard, pickupKeys);
		SyncDat64DataArray(theContext, BoardState::lawnMowers);
		SyncDat64DataArray(theContext, BoardState::gridItems, theBoard);
        if (theContext.mFailed) return;
        auto& holder = *Effects::particles;
        if (theContext.mReading)
        {
            holder.ClearParticleClusters();
            if (theBoard->mCutScene) theBoard->mCutScene->mVisualParticleIDs.clear();
            holder.mData->mLiveParticles = 0;
        }
        SyncDat64DataArray(theContext, holder.mParticles, nullptr, nullptr, particleTimes);
        if (theContext.mFailed) return;
        if (theContext.mReading)
        {
            if (!ReadEmitterBlocks(ReadPoolBlock(theContext), nullptr, &holder))
            {
                theContext.mFailed = true;
                return;
            }
        }
        else WriteEmitterBlocks(theContext, holder, particleTimes);
		auto& animations = *Effects::animations;
		if (theContext.mReading)
		{
			animations.ReleaseAll();
		}
		SyncDat64DataArray(theContext, animations.SaveSlots(), theBoard);
		SyncDat64DataArray(theContext, Effects::attachments->mAttachments);
        for (auto& boss : BoardState::zomBossStates)
            if (boss.boardSlotInUse)
                SyncDat64Object(theContext, boss);
	}
	if (theContext.mFailed)
	{
		return;
	}

	{
		Reanimation* aReanimation = nullptr;
		auto& animationPool = *Effects::animations;
		for (unsigned poolSlot = 0; poolSlot < animationPool.AllocationEnd(); ++poolSlot)
		{
			if (!animationPool.IsAllocated(poolSlot))
				continue;
			aReanimation = &animationPool[poolSlot];
			SyncReanimation(theBoard, aReanimation, theContext);
			if (theContext.mFailed)
			{
				return;
			}
		}
	}
	// 装载孤儿修剪已撤（2026-10-05 用户裁决：属回退路径，同"服务器有问题
	// 就定时重启"——根因已修于死亡回收，污染存档经一次性装载清创完毕）

	{
		auto& cursor = *theBoard->mCursorObject;
        if (theContext.mReading)
        {
            SyncDat64Object(theContext, cursor);
            if (theContext.mFailed) return;
            if (cursor.mCursorType == CURSOR_TYPE_PLANT_FROM_PICKUP)
            {
                const unsigned slot = static_cast<unsigned>(cursor.mPickupID) & DATA_ARRAY_INDEX_MASK;
                const auto* card = theBoard->PickupAtSlot(slot);
                if (!card || card->mType != PICKUP_USABLE_SEED_PACKET || pickupKeys[slot] != (cursor.mPickupID >> 16))
                {
                    theContext.mFailed = true;
                    return;
                }
                cursor.mPickupID = static_cast<PickupID>(slot);
            }
            else
                cursor.mPickupID = PICKUPID_NULL;
        }
        else
        {
            auto savedCursor = cursor;
            savedCursor.mPickupID = static_cast<PickupID>(cursor.mPickupID == PICKUPID_NULL ? 0u : savedPickupKey | cursor.mPickupID);
            SyncDat64Object(theContext, savedCursor);
        }
		SyncDat64Object(theContext, *theBoard->mCursorPreview);
		SyncDat64Object(theContext, *theBoard->mAdvice);
		SyncDat64Object(theContext, *theBoard->mSeedBank);
		SyncDat64Object(theContext, *theBoard->mChallenge);
		SyncDat64Object(theContext, *Lawn::music);

		std::uint64_t anEndMarker = LevelSaveFormat::DAT64_END_MARKER;
		theContext.SyncBytes(&anEndMarker, sizeof(anEndMarker));
		if (theContext.mReading && anEndMarker != LevelSaveFormat::DAT64_END_MARKER)
		{
			theContext.mFailed = true;
		}
	}
    if (theContext.mReading && !theContext.mFailed)
    {
        auto& holder = *Effects::particles;
        const auto bind = [&](ParticleClusterID id) {
            if (auto* group = holder.FindCluster(id))
                group->mUpdatedByOwner = true;
        };
        bind(theBoard->mTutorialParticleID);
        bind(theBoard->mPoolSparklyParticleID);
        for (auto ice : theBoard->mIceParticleID)
            bind(ice);
        for (unsigned i = 0; i < BoardState::plants.AllocationEnd(); ++i)
            if (BoardState::plants.IsAllocated(i))
                bind(BoardState::plants[i].mParticleID);
        for (unsigned i = 0; i < BoardState::gridItems.AllocationEnd(); ++i)
            if (BoardState::gridItems.IsAllocated(i))
                bind(BoardState::gridItems[i].mGridItemParticleID);
        for (const auto slot : holder.mClusterSlots)
            if (theBoard->mCutScene && holder.mClusters[slot].mDrawAsCutsceneParticle)
                theBoard->mCutScene->mVisualParticleIDs.push_back(static_cast<ParticleClusterID>(slot));
        const auto samples = ParticleSampleTimes(*theBoard);
        TodParticleCluster* system = nullptr;
        for (const auto poolSlot : holder.mClusterSlots)
        {
            system = &holder.mClusters[poolSlot];
            const auto now = samples[system->mSlot];
            for (auto& emitter : system->Emitters())
            {
                emitter.mBirthTimeNs = ReanimClock::Add(now, emitter.mBirthTimeNs);
                if (emitter.mCrossFadeEndTimeNs != 0)
                    emitter.mCrossFadeEndTimeNs = ReanimClock::Add(now, emitter.mCrossFadeEndTimeNs);
                RefreshParticleLifeFraction(emitter, now);
                std::array<ParticleID, MAX_PARTICLES_PER_EMITTER> ids;
                emitter.CollectParticleIDs(ids.data());
                for (int j = 0; j < emitter.ParticleRosterCount(); ++j)
                {
                    auto* particle = &holder.mParticles[ids[j]];
                    particle->mBirthTimeNs = ReanimClock::Add(now, particle->mBirthTimeNs);
                    particle->mAnimationBirthTimeNs = ReanimClock::Add(now, particle->mAnimationBirthTimeNs);
                    RefreshParticleLifeFraction(*particle, now);
                }
            }
        }
        clocksRestored = true;
    }

}

//0x481CE0
void FixBoardAfterLoad(Board* theBoard, bool rebaseAnimations)
{
	{
		Plant* aPlant = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::plants.IsAllocated(poolSlot))
				continue;
			aPlant = &BoardState::plants[poolSlot];
			aPlant->mBoard = theBoard;
		}
	}
	{
		Zombie* aZombie = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::zombies.IsAllocated(poolSlot))
				continue;
			aZombie = &BoardState::zombies[poolSlot];
			aZombie->mBoard = theBoard;
		}
	}
	{
		Projectile* aProjectile = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::projectiles.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::projectiles.IsAllocated(poolSlot))
				continue;
			aProjectile = &BoardState::projectiles[poolSlot];
			aProjectile->mBoard = theBoard;
		}
	}
	{
		Pickup* aPickup = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::pickups.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::pickups.IsAllocated(poolSlot))
				continue;
			aPickup = &BoardState::pickups[poolSlot];
			SaveClockProjection::Bind(*aPickup, Effects::animations->mVisualTimeNs);
		}
	}
	{
		LawnMower* aLawnMower = nullptr;
		for (unsigned poolSlot = 0; poolSlot < BoardState::lawnMowers.AllocationEnd(); ++poolSlot)
		{
			if (!BoardState::lawnMowers.IsAllocated(poolSlot))
				continue;
			aLawnMower = &BoardState::lawnMowers[poolSlot];
			aLawnMower->mBoard = theBoard;
			SaveClockProjection::Bind(*aLawnMower);
		}
	}
	theBoard->mAdvice->mApp = theBoard->mApp;
	if (theBoard->mAdvice->mEndTimeNs)
		SaveClockProjection::Bind(*theBoard->mAdvice);
	theBoard->mCursorObject->mBoard = theBoard;
	theBoard->mCursorPreview->mBoard = theBoard;
	theBoard->mSeedBank->mBoard = theBoard;
	for (int i = 0; i < SEEDBANK_MAX; i++)
	{
		theBoard->mSeedBank->mSeedPackets[i].mBoard = theBoard;
	}
	SaveClockProjection::Bind(*theBoard->mSeedBank);
	theBoard->mChallenge->mApp = theBoard->mApp;
	theBoard->mChallenge->mBoard = theBoard;
	Lawn::music->mApp = theBoard->mApp;
	Lawn::music->mMusicInterface = theBoard->mApp->mMusicInterface;
	SaveClockProjection::Bind(*Lawn::music);
	if (!rebaseAnimations || theBoard->mLevelTimeNs > std::uint64_t(INT64_MAX))
		return; // A failed partial read must still leave owner pointers repaired.
	auto& aHolder = *Effects::animations;
	aHolder.mBattleTimeNs = static_cast<std::int64_t>(theBoard->mLevelTimeNs);
	// Battle owners resume at the saved level timestamp. Only independent
	// animations must move to the new process's visual clock.
	aHolder.ForEachIndependent([&](unsigned, Reanimation& animation) {
		animation.RebaseTime(aHolder.mVisualTimeNs);
	});
}

namespace
{
template <typename Pool>
bool ValidateNextDat64Pool(const LegacyByte* thePayload, size_t thePayloadSize,
    size_t& theOffset, DataArrayKind kind, DataArrayKind& theFailedPool, SavedOwners& owners)
{
    theFailedPool = kind;
    constexpr size_t keyBytes = HasWireGeneration<Pool> ? 4 : 0;
    constexpr size_t headerBytes = keyBytes + 12;
    if (theOffset > thePayloadSize || thePayloadSize - theOffset < headerBytes)
        return false;
    const auto readWord = [&](size_t relativeOffset)
    {
        unsigned value;
        std::memcpy(&value, thePayload + theOffset + relativeOffset, sizeof(value));
        return value;
    };
    if constexpr (HasWireGeneration<Pool>)
    {
        const auto nextKey = readWord(0);
        if (!nextKey || nextKey > UINT16_MAX) return false;
    }
    const auto used = readWord(keyBytes);
    const auto live = readWord(keyBytes + 4);
    const size_t bytes = readWord(keyBytes + 8);
    if (used > Pool::MaxSize() || live > used || bytes > thePayloadSize - theOffset - headerBytes ||
        !ValidatePoolRecords<Pool>({thePayload + theOffset + headerBytes, bytes}, used, live, owners))
        return false;
    theOffset += headerBytes + bytes;
    return true;
}

// Read-only structural pass: a bad later pool must be discovered before any
// earlier pool or the Board state is replaced.
bool ValidateDat64PoolHeaders(const LegacyByte* thePayload, size_t thePayloadSize,
    const Board& theBoard, DataArrayKind& theFailedPool)
{
    theFailedPool = DataArrayKind::Unknown;
    const size_t boardSize = Dat64Layout<Board>::Size();
    size_t anOffset = 4 + boardSize;
    if (thePayloadSize < anOffset)
        return false;
    unsigned int aBoardSize = 0;
    std::memcpy(&aBoardSize, thePayload, sizeof(aBoardSize));
    if (aBoardSize != boardSize)
        return false;
    SavedOwners owners;
    const auto boardCluster = [&](unsigned oldOffset) {
        return owners.RegisterBoardCluster(Dat64TimeSchema::Read({thePayload + 4, boardSize},
            RecordOffset<Board>(oldOffset - 528), 4));
    };
    if (!boardCluster(22068) || !boardCluster(22220)) return false;
    for (unsigned row = 0; row < MAX_GRID_SIZE_Y; ++row)
        if (!boardCluster(1768 + 4 * row)) return false;
    const auto Check = [&]<class Pool>(const Pool&, DataArrayKind kind)
    {
        return ValidateNextDat64Pool<Pool>(thePayload, thePayloadSize, anOffset, kind, theFailedPool, owners);
    };
    if (thePayloadSize - anOffset < 4) return false;
    unsigned waveBytes;
    std::memcpy(&waveBytes, thePayload + anOffset, 4);
    anOffset += 4;
    const auto waves = Dat64TimeSchema::Read({thePayload + 4, boardSize}, RecordOffset<Board>(22032 - 528), 4);
    if (waveBytes > thePayloadSize - anOffset ||
        !ReadWaves({thePayload + anOffset, waveBytes}, waves, nullptr)) return false;
    anOffset += waveBytes;
    if (!Check(BoardState::zombies, DataArrayKind::Zombies)) return false;
    const auto CheckBlock = [&](DataArrayKind kind, auto validate) {
        theFailedPool = kind;
        if (thePayloadSize - anOffset < 4) return false;
        unsigned length;
        std::memcpy(&length, thePayload + anOffset, 4);
        anOffset += 4;
        if (length > thePayloadSize - anOffset) return false;
        const std::span bytes(thePayload + anOffset, length);
        anOffset += length;
        return validate(bytes, &owners, nullptr);
    };
    return CheckBlock(DataArrayKind::MagnetItems, ReadMagnetBlock) &&
        Check(BoardState::plants, DataArrayKind::Plants) && Check(BoardState::giftPlants, DataArrayKind::GiftPlants) &&
        Check(BoardState::projectiles, DataArrayKind::Projectiles) && Check(BoardState::pickups, DataArrayKind::Pickups) && !owners.outstanding &&
        Check(BoardState::lawnMowers, DataArrayKind::LawnMowers) && Check(BoardState::gridItems, DataArrayKind::GridItems) &&
        Check(Effects::particles->mParticles, DataArrayKind::Particles) &&
        CheckBlock(DataArrayKind::ParticleEmitters, [](auto block, auto* owners, auto) {
            return ReadEmitterBlocks(block, owners, nullptr);
        }) &&
        Check(Effects::animations->SaveSlots(), DataArrayKind::Reanimations) &&
        Check(Effects::attachments->mAttachments, DataArrayKind::Attachments) &&
        (!owners.bosses || (thePayloadSize - anOffset >= 4 + PoolRecordBytes<Zombie::ZomBossState> &&
            Dat64TimeSchema::Read({thePayload + anOffset, thePayloadSize - anOffset}, 0, 4) ==
                PoolRecordBytes<Zombie::ZomBossState>));
}
}

//0x481FE0
// GOTY @Patoke: 0x48CBC0
// 当前活动状态 → 完整 dat64 文件形态缓冲。
static bool BuildDat64SaveBuffer(Board* theBoard, Buffer& theOutBuffer)
{
    // Gestures are runtime state. Return reserved cards before serializing the
    // real mouse cursor and seed bank; no touch pointers enter DAT64.
    if (theBoard->mWidgetManager) theBoard->mWidgetManager->CancelTouches(theBoard);
    theBoard->ClearTouchSelection();
	// A legacy input callback may save while its contact context is selected.
	// Serialize the real mouse even in that nested call, then restore the caller.
	struct RestoreCursor {
		Board& board;
		CursorObject* cursor;
		CursorPreview* preview;
		~RestoreCursor() { board.mCursorObject = cursor; board.mCursorPreview = preview; }
	} restoreCursor{*theBoard, theBoard->mCursorObject, theBoard->mCursorPreview};
	if (theBoard->mTouchState)
	{
		theBoard->mCursorObject = theBoard->mTouchState->mouseCursor;
		theBoard->mCursorPreview = theBoard->mTouchState->mousePreview;
	}
	// Input callbacks may have retired objects after the last simulation step.
	// Resolve their ownership and free-stack order before serializing any pool.
	theBoard->ProcessDeleteQueue();
	SaveGameContext aContext;
	aContext.mFailed = false;
	aContext.mReading = false;
	auto& file = aContext.mBuffer;
	const auto WriteU32 = [](Buffer& theBuffer, std::uint32_t theValue)
	{
		LegacyByte aBytes[4] = {
			static_cast<LegacyByte>(theValue),
			static_cast<LegacyByte>(theValue >> 8),
			static_cast<LegacyByte>(theValue >> 16),
			static_cast<LegacyByte>(theValue >> 24)
		};
		theBuffer.WriteBytes(aBytes, sizeof(aBytes));
	};
	file.WriteBytes(
		LevelSaveFormat::DAT64_MAGIC.data(),
		static_cast<int>(LevelSaveFormat::DAT64_MAGIC.size()));
	WriteU32(file, Dat64TimeSchema::VERSION);
	WriteU32(file, LevelSaveFormat::DAT64_HEADER_SIZE);
	WriteU32(file, LevelSaveFormat::DAT64_AUTHORITY_BUILD);
	WriteU32(file, Dat64TimeSchema::FLAGS);
	WriteU32(file, 0); // Payload size, patched after SyncBoard.
	WriteU32(file, 0);
	WriteU32(file, 0); // Former payload CRC32; reserved and ignored.
	WriteU32(file, Dat64TimeSchema::SCHEMA_ID);
	WriteU32(file, LevelSaveFormat::DAT64_MINOR_VERSION);
	WriteU32(file, 0);
	TOD_ASSERT(file.GetDataLen() == LevelSaveFormat::DAT64_HEADER_SIZE);
	SyncBoard(aContext, theBoard);
	if (aContext.mFailed)
		return false;
	const auto payloadSize = file.mData.size() - LevelSaveFormat::DAT64_HEADER_SIZE;
	V7SaveSchema::Write(file.mData, 24, payloadSize, 8);
	theOutBuffer.SetData(std::move(file.mData));
	theOutBuffer.mWriteBitPos = theOutBuffer.mDataBitSize;
	return true;
}

// 缓冲 → 板（原 LawnLoadGame 主体；文件读取与事务回滚在外层）
static bool LoadDat64FromBuffer(Board* theBoard, Buffer& aFileBuffer, const std::string& theFilePath)
{

	const auto ReadU32 = [](const LegacyByte* p) -> std::uint32_t
	{
		return static_cast<std::uint32_t>(p[0]) |
			(static_cast<std::uint32_t>(p[1]) << 8) |
			(static_cast<std::uint32_t>(p[2]) << 16) |
			(static_cast<std::uint32_t>(p[3]) << 24);
	};
	const auto ReadU64 = [&ReadU32](const LegacyByte* p) -> std::uint64_t
	{
		return static_cast<std::uint64_t>(ReadU32(p)) |
			(static_cast<std::uint64_t>(ReadU32(p + 4)) << 32);
	};

	const int aFileSize = aFileBuffer.GetDataLen();
	const LegacyByte* aFileData = aFileBuffer.GetDataPtr();
	if (aFileSize < static_cast<int>(LevelSaveFormat::DAT64_HEADER_SIZE) ||
		std::memcmp(
			aFileData,
			LevelSaveFormat::DAT64_MAGIC.data(),
			LevelSaveFormat::DAT64_MAGIC.size()) != 0)
	{
		TodTraceAndLog("DAT64_HEADER_REJECT file=%s reason=magic-or-size", theFilePath.c_str());
		return false;
	}

	const std::uint32_t aVersion = ReadU32(aFileData + 8);
	const std::uint32_t aHeaderSize = ReadU32(aFileData + 12);
	const std::uint32_t anAuthorityBuild = ReadU32(aFileData + 16);
	const std::uint32_t aFlags = ReadU32(aFileData + 20);
	const std::uint64_t aPayloadSize = ReadU64(aFileData + 24);
	const std::uint32_t aSchemaID = ReadU32(aFileData + 36);
	const std::span aFile(aFileData, static_cast<size_t>(aFileSize));
	if (LevelSaveFormat::IsSupportedDat64Header(aFile) && !LevelSaveFormat::IsCurrentDat64Header(aFile))
	{
		throw SaveGameUpgradeRequired("Incompatible level save: " + theFilePath);
	}
	if (!LevelSaveFormat::IsCurrentDat64Header(aFile) ||
		aFileSize > INT_MAX / 8)
	{
		TodTraceAndLog(
			"DAT64_HEADER_REJECT file=%s version=%u header=%u authority=%u flags=%08X schema=%08X payload=%llu",
			theFilePath.c_str(),
			aVersion,
			aHeaderSize,
			anAuthorityBuild,
			aFlags,
			aSchemaID,
			static_cast<unsigned long long>(aPayloadSize));
		return false;
	}

	SaveGameContext aContext;
	aContext.mFailed = false;
	aContext.mReading = true;
	aContext.mBuffer.SetData(std::move(aFileBuffer.mData));
	aContext.mBuffer.mReadBitPos = static_cast<int>(aHeaderSize * 8);

	SyncBoard(aContext, theBoard);
	if (aContext.mFailed || aContext.ByteLeftToRead() != 0)
	{
		TodTraceAndLog(
			"DAT64_BOARD_REJECT file=%s failed=%d left=%lu",
			theFilePath.c_str(),
			aContext.mFailed ? 1 : 0,
			static_cast<unsigned long>(aContext.ByteLeftToRead()));
		return false;
	}
    // A save can predate the old next-tick appearance update. Never replay debris.
    Plant* plant = nullptr;
    for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::plants.IsAllocated(poolSlot))
            continue;
        plant = &BoardState::plants[poolSlot];
        if (theBoard->IsPlantDeadAt(poolSlot)) continue;
        if (plant->HasDamageAppearance())
            plant->SyncDamageAppearance(false);
    }

    // Restored effects already belong to the saved Board clock, including
    // loading into the Continue/chooser UI. Never replay the first-new intro.
    theBoard->mPoolIntroVisual = false;
    theBoard->mProgressMeterRemainder = 0;
	theBoard->RebuildPlantCellBucket();  // 格桶为派生索引不进存档，装载验收后重建
	if (!theBoard->RebuildZombieRowBucket())
		return false;
    theBoard->RebuildPickupDrawOrder();
    Effects::particles->RebuildBoardDrawSlots();
    theBoard->RebuildGridItemCells();
	// 关卡放行门（与 LawnApp::StartPlaying 同语义，2026-10-09 用户规格
	// "加载界面卡住不放行，首绘路径不得存在"）：存档恢复是另一条进玩游
	// 路径（Continue 继承局不经 StartPlaying），棋盘相关新加载图必须
	// 在此排干+清扫到位，不允许首绘在绘制路径上传。
	TodWarmDrainAll();
	Lawn::gameScene = GameScenes::SCENE_PLAYING;
	return true;
}

bool LawnLoadGame(Board* theBoard, const std::string& theFilePath)
{
	Buffer aFileBuffer;
	if (!gSexyAppBase->ReadBufferFromFile(theFilePath, &aFileBuffer, false))
	{
		return false;
	}

	return LoadDat64FromBuffer(theBoard, aFileBuffer, theFilePath);
}

//0x4820D0
bool LawnSaveGame(Board* theBoard, const std::string& theFilePath)
{
	Buffer aFileBuffer;
	if (!BuildDat64SaveBuffer(theBoard, aFileBuffer))
	{
		return false;
	}
	return gSexyAppBase->WriteBufferToFile(theFilePath, &aFileBuffer);
}
