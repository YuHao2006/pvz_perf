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
#include "Sexy.TodLib/TodAllocator.h"
#include "Sexy.TodLib/TodCommon.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "TimeCounterFields.h"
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
    auto& effects = *board.mApp->mEffectSystem;
    auto& systems = effects.mParticleHolder->mParticleClusters;
    const auto battle = static_cast<std::int64_t>(board.mLevelTimeNs);
    const auto visual = effects.mReanimationHolder->mVisualTimeNs;
    std::vector<std::int64_t> samples(systems.mMaxUsedCount, battle);
    if (!systems.mSize) return samples;
    const auto assign = [&](AttachmentID id, std::int64_t now) {
        if (auto* attachment = effects.mAttachmentHolder->mAttachments.DataArrayTryToGet(static_cast<unsigned int>(id)))
            for (int i = 0; i < attachment->mNumEffects; ++i)
                if (attachment->EffectAt(i).mEffectType == EFFECT_PARTICLE)
                    if (auto* particle = systems.Find(attachment->EffectAt(i).mEffectID))
                        samples[particle->mSlot] = now;
    };
    Reanimation* animation = nullptr;
    while (effects.mReanimationHolder->mReanimations.IterateNext(animation))
        if (animation->mDefinition && animation->mTrackInstances)
            for (int i = 0; i < animation->mDefinition->mTracks.count; ++i)
                assign(animation->mTrackInstances[i].mAttachmentID, animation->mStartTimeNs + animation->mFrameAgeNs);
    Zombie* zombie = nullptr;
    while (board.mZombies.IterateNext(zombie))
        assign(zombie->mAttachmentID, zombie->mFromWave == Zombie::ZOMBIE_WAVE_CUTSCENE ||
            zombie->mFromWave == Zombie::ZOMBIE_WAVE_UI ? visual : battle);
    if (board.mCutScene)
        for (auto id : board.mCutScene->mVisualParticleIDs)
            if (auto* particle = systems.Find(static_cast<unsigned int>(id)))
                samples[particle->mSlot] = visual;
    if (board.mPoolIntroVisual && board.mApp->mGameScene == SCENE_LEVEL_INTRO &&
        !board.mCutScene->IsSurvivalRepick())
        if (auto* particle = systems.Find(static_cast<unsigned int>(board.mPoolSparklyParticleID)))
            samples[particle->mSlot] = visual;
    return samples;
}

// DAT64 6.1 pool: next generation, high water mark, live count, byte length,
// uint16 free indices in stack order, then (packed ID, payload) in slot order.
// AttachEffect payloads contain only their live effect prefix.
constexpr size_t EffectBytes = 4 + 1 + 9 * sizeof(float);
constexpr size_t AttachmentBytes(unsigned count) { return 1 + count * EffectBytes; }

// Bits 5-6 encode fixed capacity. Bit 7 retains the empty/dead wire flag.
constexpr unsigned AttachmentCapacity(unsigned tag)
{
	constexpr unsigned capacities[] = {1, 2, 4, MAX_EFFECTS_PER_ATTACHMENT};
	return capacities[(tag >> 5) & 3];
}

void WriteAttachment(LegacyByte* out, const AttachEffect& attachment, unsigned capacity)
{
	const unsigned code = capacity == MAX_EFFECTS_PER_ATTACHMENT ? 3 : std::countr_zero(capacity);
	*out++ = static_cast<LegacyByte>((code << 5) | (attachment.mNumEffects ? attachment.mNumEffects : 0x80));
	for (int i = 0; i < attachment.mNumEffects; ++i)
	{
		const auto& effect = attachment.EffectAt(i);
		std::memcpy(out, &effect.mEffectID, 4);
		out[4] = static_cast<LegacyByte>(effect.mEffectType |
			(effect.mDontDrawIfParentHidden ? 0x40 : 0) | (effect.mDontPropogateColor ? 0x80 : 0));
		std::memcpy(out + 5, effect.mOffset.m, sizeof(effect.mOffset.m));
		out += EffectBytes;
	}
}

void ReadAttachment(AttachEffect& attachment, const LegacyByte* in)
{
	const auto count = static_cast<std::uint8_t>(*in++ & 0x1f);
	for (int i = 0; i < count; ++i)
	{
		auto& effect = attachment.EffectAt(i);
		std::memcpy(&effect.mEffectID, in, 4);
		effect.mEffectType = static_cast<EffectType>(in[4] & 0x3f);
		effect.mDontDrawIfParentHidden = (in[4] & 0x40) != 0;
		effect.mDontPropogateColor = (in[4] & 0x80) != 0;
		std::memcpy(effect.mOffset.m, in + 5, sizeof(effect.mOffset.m));
		in += EffectBytes;
	}
	attachment.mNumEffects = count;
}

template<class T>
bool ValidatePoolRecords(std::span<const LegacyByte> bytes, unsigned used, unsigned live)
{
	const size_t freeBytes = (used - live) * sizeof(std::uint16_t);
	if (bytes.size() < freeBytes)
		return false;
	if constexpr (!std::is_same_v<T, AttachEffect>)
		if (bytes.size() != freeBytes + live * (4 + Dat64Layout<T>::Size()))
			return false;

	// Every index must occur exactly once, either free or live.
	std::vector<bool> seen(used);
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
		const unsigned index = id & DATA_ARRAY_INDEX_MASK;
		if (!(id & DATA_ARRAY_KEY_MASK) || index < next || index >= used || seen[index])
			return false;
		next = index + 1;
		bytes = bytes.subspan(4);
		if constexpr (std::is_same_v<T, AttachEffect>)
		{
			if (bytes.empty())
				return false;
			const unsigned count = bytes[0] & 0x1f;
			const unsigned capacity = AttachmentCapacity(bytes[0]);
			if (count > capacity || capacity > remaining || capacity > used - index ||
				((bytes[0] & 0x80) != 0) != (count == 0) || bytes.size() < AttachmentBytes(count))
				return false;
			for (unsigned j = 1; j < capacity; ++j)
				if (seen[index + j]) return false;
			next = index + capacity;
			remaining -= capacity;
			for (unsigned j = 0; j < count; ++j)
				if ((bytes[5 + j * EffectBytes] & 0x3f) > EFFECT_OTHER)
					return false;
			bytes = bytes.subspan(AttachmentBytes(count));
		}
		else
		{
			--remaining;
			bytes = bytes.subspan(Dat64Layout<T>::Size());
		}
	}
	return bytes.empty();
}

template<class T, unsigned Capacity, unsigned MaxRun>
void WritePool(SaveGameContext& context, DataArray<T, Capacity, MaxRun>& pool, unsigned live, std::span<const std::int64_t> particleTimes)
{
	const size_t freeBytes = (pool.mMaxUsedCount - live) * sizeof(std::uint16_t);
	size_t length = freeBytes;
	if constexpr (std::is_same_v<T, AttachEffect>)
	{
		AttachEffect* item = nullptr;
		while (pool.IterateNext(item))
		{
			if (item->mNumEffects > pool.DataArrayRun(pool.DataArrayGetID(item)).size())
			{
				context.mFailed = true;
				return;
			}
			length += 4 + AttachmentBytes(item->mNumEffects);
		}
	}
	else
		length += live * (4 + Dat64Layout<T>::Size());

	auto bytes = SyncRecordBlock(context, length);
	if (context.mFailed)
		return;
	auto* out = bytes.data() + freeBytes;
	if constexpr (MaxRun > 1)
	{
		// Buddy blocks have no stack order. Emit holes in ascending order.
		auto* hole = bytes.data();
		for (unsigned i = 0; i < pool.mMaxUsedCount;)
		{
			if (pool.mBlock[i].mGeneration)
			{
				if constexpr (std::is_same_v<T, TodParticle>)
					++i;
				else
					i += static_cast<unsigned>(pool.DataArrayRun(pool.mBlock[i].PackedID(i)).size());
				continue;
			}
			const auto index = static_cast<std::uint16_t>(i++);
			std::memcpy(hole, &index, sizeof(index));
			hole += sizeof(index);
		}
	}
	else if (freeBytes)
		std::memcpy(bytes.data(), pool.FreeSlots().data(), freeBytes);
	for (unsigned index = 0; index < pool.mMaxUsedCount; ++index)
	{
		const auto& slot = pool.mBlock[index];
		if (!slot.mGeneration)
			continue;
		const auto id = slot.PackedID(index);
		std::memcpy(out, &id, 4);
		out += 4;
		const auto& item = slot.mItem;
		if constexpr (std::is_same_v<T, AttachEffect>)
		{
			WriteAttachment(out, item, static_cast<unsigned>(pool.DataArrayRun(id).size()));
			out += AttachmentBytes(item.mNumEffects);
		}
		else
		{
			std::int64_t sample = 0;
			if constexpr (std::is_same_v<T, TodParticle> || std::is_same_v<T, TodParticleEmitter>)
			{
				const auto* system = [&] {
					if constexpr (std::is_same_v<T, TodParticle>) return item.mParticleEmitter->mParticleCluster;
					else return item.mParticleCluster;
				}();
				sample = particleTimes[system->mSlot];
			}
			Dat64Layout<T>::Write(out, item, sample);
			out += Dat64Layout<T>::Size();
		}
	}
	TOD_ASSERT(out == bytes.data() + length);
}

template<class T, unsigned Capacity, unsigned MaxRun>
void SyncDat64DataArray(SaveGameContext& context, DataArray<T, Capacity, MaxRun>& pool,
	std::span<const std::int64_t> particleTimes = {})
{
	if (context.mFailed)
		return;
	unsigned nextKey = pool.mNextKey;
	unsigned used = pool.mMaxUsedCount;
	unsigned live = pool.mSize;
	if constexpr (std::is_same_v<T, TodParticle>)
	{
		// Only published IDs have disk records. Reserved tails are holes on disk.
		if (!context.mReading)
		{
			live = 0;
			for (unsigned i = 0; i < used; ++i)
				live += pool.mBlock[i].mGeneration != 0;
		}
	}
	context.SyncUint(nextKey);
	context.SyncUint(used);
	context.SyncUint(live);
	if (!context.mReading)
	{
		WritePool(context, pool, live, particleTimes);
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
	pool.DataArrayFreeAll();
	pool.mMaxUsedCount = used;
	pool.mNextKey = nextKey;
	const size_t freeBytes = (used - live) * sizeof(std::uint16_t);
	if constexpr (std::is_same_v<T, TodParticle>)
	{
		in += freeBytes;
		for (unsigned i = 0; i < live; ++i)
		{
			unsigned id;
			std::memcpy(&id, in, 4);
			in += 4;
			auto* particle = pool.DataArrayRestoreContiguous(id, 1);
			if (!particle)
			{
				context.mFailed = true;
				return;
			}
			Dat64Layout<T>::Read(*particle, in);
			in += Dat64Layout<T>::Size();
		}
	}
	else if constexpr (MaxRun > 1)
	{
		// Preflight proved the run heads, capacities and hole list partition [0, used).
		in += freeBytes;
		while (pool.mSize < live)
		{
			unsigned id;
			std::memcpy(&id, in, 4);
			in += 4;
			auto* head = pool.DataArrayRestoreContiguous(id, AttachmentCapacity(*in));
			if (!head)
			{
				context.mFailed = true;
				return;
			}
			ReadAttachment(*head, in);
			in += AttachmentBytes(head->mNumEffects);
		}
	}
	else
	{
		pool.mFreeCount = used - live;
		if (freeBytes)
			std::memcpy(pool.mFreeSlots.data() + 1, in, freeBytes);
		in += freeBytes;
		try
		{
			for (unsigned i = 0; i < live; ++i)
			{
				unsigned id;
				std::memcpy(&id, in, 4);
				in += 4;
				T* item = pool.DataArrayPrepareItemForLoad(id & DATA_ARRAY_INDEX_MASK, id);
				++pool.mSize;
				if constexpr (std::is_same_v<T, Reanimation>)
					Dat64Layout<T>::Read(*item, in, gEffectSystem ? gEffectSystem->mReanimationHolder.get() : nullptr);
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

// One mask byte per track. The six groups follow in mask order. A default
// track needs no payload, including its default blend pose and white color.
enum TrackField : unsigned
{
	Blend = 1, Shake = 2, Attached = 4, Group = 8, Tint = 16, Options = 32
};

unsigned TrackMask(const ReanimatorTrackInstance& track)
{
	constexpr ReanimatorBlendTransform defaultPose{};
	unsigned mask = 0;
	if (track.mBlendEndTimeNs || track.mBlendDurationNs ||
		std::memcmp(&track.mBlendTransform, &defaultPose, sizeof(defaultPose)))
		mask |= Blend;
	if (std::bit_cast<unsigned>(track.mShakeOverride) || std::bit_cast<unsigned>(track.mShakeX) ||
		std::bit_cast<unsigned>(track.mShakeY))
		mask |= Shake;
	if (track.mAttachmentID != ATTACHMENTID_NULL) mask |= Attached;
	if (track.mRenderGroup != RENDER_GROUP_NORMAL) mask |= Group;
	if (track.mTrackColor != Color::White) mask |= Tint;
	if (track.mIgnoreClipRect || !track.mTruncateDisappearingFrames ||
		track.mIgnoreColorOverride || track.mIgnoreExtraAdditiveColor)
		mask |= Options;
	return mask;
}

size_t TrackBytes(unsigned mask)
{
	return ((mask & Blend) ? 48 : 0) + ((mask & Shake) ? 12 : 0) +
		((mask & Attached) ? 4 : 0) + ((mask & Group) ? 4 : 0) +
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
	if (mask & Group) field(track.mRenderGroup);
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
		if (masks[i] > 63)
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
			std::construct_at(tracks + i);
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

//0x481710
// 【存档层 TodList 三件套已删（2026-10-02）】SwapDataIDLists/SyncDataIDList/
// ValidateOwnedDataIDs 自 P3 名册化起零调用（名册块内联于 SyncParticleCluster/
// SyncParticleEmitter，磁盘格式 count+N×4B 逐字节不变）——随 TodList 模板
// 退役一并删除，防回退参考不再保留。

//0x4817C0
static void SyncParticleEmitter(TodParticleCluster* theParticleCluster, TodParticleEmitter* theParticleEmitter, SaveGameContext& theContext)
{
	if (theContext.mFailed)
		return;
	if (!theParticleCluster || !theParticleEmitter ||
		!theParticleCluster->Definition() || !theParticleCluster->mParticleHolder)
	{
		theContext.mFailed = true;
		return;
	}
	const auto& definition = *theParticleCluster->Definition();
	int aEmitterDefIndex = theParticleEmitter->mDefinitionIndex;
	theContext.SyncInt(aEmitterDefIndex);
	if (theContext.mFailed || aEmitterDefIndex < 0 || aEmitterDefIndex >= definition.mEmitterDefCount ||
		(!theContext.mReading && theParticleEmitter->mEmitterDef != &definition.mEmitterDefs[aEmitterDefIndex]))
	{
		theContext.mFailed = true;
		return;
	}

	auto& aHolder = *theParticleCluster->mParticleHolder;
	// DAT64 stores individual IDs, newest first, independent of runtime batches.
	constexpr int kMaxParticleRoster = MAX_PARTICLES_PER_EMITTER;
	ParticleID aRosterScratch[kMaxParticleRoster];
	int aRosterCount = 0;
	if (theContext.mReading)
	{
		int aCountOnDisk = 0;
		theContext.SyncInt(aCountOnDisk);
		if (theContext.mFailed || aCountOnDisk < 0 || aCountOnDisk > kMaxParticleRoster ||
			static_cast<unsigned long>(theContext.ByteLeftToRead()) <
				static_cast<unsigned long>(aCountOnDisk) * 8UL)
		{
			theContext.mFailed = true;
			return;
		}
		// 归属校验对齐原 ValidateOwnedDataIDs 语义：非空且不同才拒
		//（裸恢复粒子 mParticleEmitter 为空，由本循环回填）+同池去重
		std::bitset<PARTICLE_POOL_CAPACITY> aSeenParticles;
		for (int i = 0; i < aCountOnDisk; ++i)
		{
			unsigned int aDataID = 0;
			theContext.SyncBytes(&aDataID, sizeof(aDataID));
			if (theContext.mFailed)
				return;
			TodParticle* aParticle = aHolder.mParticles.DataArrayTryToGet(aDataID);
			const unsigned int anIndex = aDataID & 0xFFFF;
			if (aParticle == nullptr || anIndex >= PARTICLE_POOL_CAPACITY || aSeenParticles[anIndex] ||
				(aParticle->mParticleEmitter != nullptr && aParticle->mParticleEmitter != theParticleEmitter))
			{
				theContext.mFailed = true;
				return;
			}
			aSeenParticles[anIndex] = true;
			aParticle->mParticleEmitter = theParticleEmitter;  // 回指回填（=原循环同位）
			aRosterScratch[i] = static_cast<ParticleID>(aDataID);
		}
		aRosterCount = aCountOnDisk;
	}
	else
	{
		theParticleEmitter->CollectParticleIDs(aRosterScratch);
		const int aCount = theParticleEmitter->ParticleRosterCount();
		int aCountOnDisk = aCount;
		theContext.SyncInt(aCountOnDisk);
		for (int i = 0; i < aCount; ++i)
		{
			unsigned int aDataID = static_cast<unsigned int>(aRosterScratch[aCount - 1 - i]);
			theContext.SyncBytes(&aDataID, sizeof(aDataID));
			if (theContext.mFailed)
				return;
		}
	}
	if (theContext.mReading)
	{
		theParticleEmitter->mParticleCluster = theParticleCluster;
		theParticleEmitter->mDefinitionIndex = static_cast<std::uint16_t>(aEmitterDefIndex);
		theParticleEmitter->mEmitterDef = &definition.mEmitterDefs[aEmitterDefIndex];
		theParticleEmitter->RestoreBatches({aRosterScratch, static_cast<size_t>(aRosterCount)});
	}
}

// DAT64 records individual emitter IDs before the owning systems' ordered
// lists. Stage those records only during I/O, never serialize reserved tails.
// The legacy cluster record is a wire projection only. Runtime ownership
// belongs to the first emitter, including for clusters pending deletion.
using SavedClusters = DataArray<TodParticleCluster, PARTICLE_CLUSTER_CAPACITY>;

static void SyncClusterRecords(SaveGameContext& context, ParticleClusterIndex& index, SavedClusters& saved)
{
    if (context.mFailed)
        return;
    saved.DataArrayInitialize(context.mReading ? PARTICLE_CLUSTER_CAPACITY : std::max(1U, index.mMaxUsedCount),
        DataArrayKind::ParticleClusters);
    if (!context.mReading)
    {
        saved.mMaxUsedCount = index.mMaxUsedCount;
        saved.mNextKey = index.NextKey();
        saved.mSize = index.mSize;
        saved.mFreeCount = index.mMaxUsedCount - index.mSize;
        index.CopyFreeSlots({saved.mFreeSlots.data() + 1, saved.mFreeCount});
        TodParticleCluster* group = nullptr;
        while (index.IterateNext(group))
            *saved.DataArrayPrepareItemForLoad(group->mSlot, index.ID(group)) = *group;
    }
    SyncDat64DataArray(context, saved);
    if (context.mReading && !context.mFailed)
        index.RestoreOrder(saved.mMaxUsedCount, saved.mNextKey, saved.FreeSlots());
}

using SavedEmitters = DataArray<TodParticleEmitter, PARTICLE_EMITTER_CAPACITY>;

static void SyncEmitterPool(SaveGameContext& context, TodParticleHolder& holder,
    SavedEmitters& saved, std::span<const std::int64_t> times)
{
    if (context.mFailed)
        return;
    auto& pool = holder.mEmitters;
    saved.DataArrayInitialize(context.mReading ? pool.mMaxSize : std::max(1U, pool.mMaxUsedCount),
        DataArrayKind::ParticleEmitters);
    if (!context.mReading)
    {
        saved.mNextKey = pool.mNextKey;
        saved.mMaxUsedCount = pool.mMaxUsedCount;
        TodParticleCluster* system = nullptr;
        while (holder.mParticleClusters.IterateNext(system))
        {
            for (int i = 0; i < system->EmitterRosterCount(); ++i)
            {
                const auto id = system->EmitterRosterIDAt(i);
                const unsigned slot = id & DATA_ARRAY_INDEX_MASK;
                auto* record = saved.DataArrayPrepareItemForLoad(slot, id);
                *record = *system->EmitterRosterEmitterAt(i);
                if (record->mCrossFadeEmitterID)
                    record->mCrossFadeEmitterID = system->EmitterRosterIDAt(int(record->mCrossFadeEmitterID) - 1);
            }
        }
        saved.DataArrayRebuildFreeStack();
    }
    SyncDat64DataArray(context, saved, times);
    if (context.mReading && !context.mFailed)
    {
        pool.DataArrayFreeAll();
        pool.mNextKey = saved.mNextKey;
        pool.mMaxUsedCount = saved.mMaxUsedCount;
    }
}

//0x481880
static void SyncParticleCluster(Board* theBoard, TodParticleCluster* theParticleCluster,
    SaveGameContext& theContext, SavedEmitters& saved, unsigned clusterID)
{
	if (theContext.mFailed)
		return;
	// Current v3.2 stores the original base effect and its internal appearance
	// index in the fixed pool record, with no supplemental identity.
	const int aEffectType = static_cast<int>(theParticleCluster->mEffectType);
	if (!gParticleDefArray || aEffectType < 0 ||
		aEffectType >= static_cast<int>(ParticleEffect::NUM_PARTICLES) ||
		aEffectType >= gParticleDefCount)
	{
		theContext.mFailed = true;
		return;
	}
	TodParticleDefinition* aDefinition = &gParticleDefArray[aEffectType];
	if (theParticleCluster->mVariant >= aDefinition->mVariantCount)
	{
		theContext.mFailed = true;
		return;
	}
	if (!theContext.mReading && theParticleCluster->Definition() != aDefinition)
	{
		theContext.mFailed = true;
		return;
	}
	auto* aHolder = theContext.mReading ?
		theBoard->mApp->mEffectSystem->mParticleHolder.get() : theParticleCluster->mParticleHolder;
	// Stage the ordered wire IDs before allocating the leader's block.
	ParticleEmitterID aRosterScratch[MAX_EMITTERS_PER_CLUSTER];
	int aRosterCount = 0;
	if (theContext.mReading)
	{
		int aCountOnDisk = 0;
		theContext.SyncInt(aCountOnDisk);
		if (theContext.mFailed || aCountOnDisk < 0 || aCountOnDisk > MAX_EMITTERS_PER_CLUSTER ||
			static_cast<unsigned long>(theContext.ByteLeftToRead()) <
				static_cast<unsigned long>(aCountOnDisk) * 8UL)
		{
			theContext.mFailed = true;
			return;
		}
		// 归属校验对齐原 ValidateOwnedDataIDs 语义（2026-10-04 双写事故后
		// 二次修正）：裸恢复的发射器 mParticleCluster 尚为空（该字段不进
		// 拷贝段，由下方 SyncParticleEmitter 读块回填）——**非空且不同**
		// 才拒，空指针放行；另加同池去重（原 aSeen 位图同款）
		std::bitset<PARTICLE_EMITTER_CAPACITY> aSeenSlots;
		for (int i = 0; i < aCountOnDisk; ++i)
		{
			unsigned int aDataID = 0;
			theContext.SyncBytes(&aDataID, sizeof(aDataID));
			if (theContext.mFailed)
				return;
			TodParticleEmitter* aEmitter = saved.DataArrayTryToGet(aDataID);
			const unsigned int anIndex = aDataID & 0xFFFF;
			if (aEmitter == nullptr || anIndex >= PARTICLE_EMITTER_CAPACITY || aSeenSlots[anIndex] ||
				(aEmitter->mParticleCluster != nullptr && aEmitter->mParticleCluster != theParticleCluster))
			{
				theContext.mFailed = true;
				return;
			}
			aSeenSlots[anIndex] = true;
			aRosterScratch[i] = static_cast<ParticleEmitterID>(aDataID);
		}
		aRosterCount = aCountOnDisk;
		// The saved pool belongs to this Board. UI particle pools are not saved.
		theParticleCluster->mParticleHolder = aHolder;
	}
	else
	{
		// 写路径：count 恰一次（2026-10-04 双写事故修正——曾在此前置一次
		// 无条件 SyncInt，磁盘多 4B 致回读把重复 count 当首 ID 校验失败）
		int aCountOnDisk = theParticleCluster->EmitterRosterCount();
		theContext.SyncInt(aCountOnDisk);
		for (int i = 0; i < aCountOnDisk; ++i)
		{
			unsigned int aDataID = static_cast<unsigned int>(theParticleCluster->EmitterRosterIDAt(i));
			theContext.SyncBytes(&aDataID, sizeof(aDataID));
			if (theContext.mFailed)
				return;
		}
		// 写路径发射器本体走活名册逐个同步（与旧链表遍历同构）
		for (int i = 0; i < aCountOnDisk; ++i)
			SyncParticleEmitter(theParticleCluster, theParticleCluster->EmitterRosterEmitterAt(i), theContext);
		return;
	}
    // Wire IDs describe the old order. Repack scattered legacy records into
    // one aligned block and reserve any fade targets not yet on disk.
    auto& pool = aHolder->mEmitters;
    const unsigned capacity = aRosterCount ? std::max(TodParticleCluster::EmitterCapacity(*aDefinition, theParticleCluster->mEffectType),
        std::bit_ceil(static_cast<unsigned>(aRosterCount))) : 1U;
    unsigned id = aRosterCount ? static_cast<unsigned>(aRosterScratch[0]) : 0;
    if (!id || ((id & DATA_ARRAY_INDEX_MASK) % capacity) || !pool.DataArrayRestoreContiguous(id, capacity))
    {
        id = pool.DataArrayAllocContiguous(capacity);
        if (!id)
        {
            theContext.mFailed = true;
            return;
        }
    }
    auto slots = pool.DataArrayRun(id);
    auto& leader = aHolder->mParticleClusters.Bind(clusterID, id);
    // Copy the slot-zero payload before binding its embedded header.
    if (aRosterCount)
        slots.front().mItem = *saved.DataArrayGet(aRosterScratch[0]);
    leader = *theParticleCluster;
    leader.mSlot = static_cast<std::uint16_t>(clusterID & DATA_ARRAY_INDEX_MASK);
    theParticleCluster = &leader;
    for (int i = 0; i < aRosterCount; ++i)
    {
        auto* record = saved.DataArrayGet(aRosterScratch[i]);
        auto& emitter = slots[i].mItem;
        if (i != 0)
            emitter = *record;
        record->mParticleCluster = theParticleCluster;
        ++theParticleCluster->mEmitterCount;
        if (emitter.mCrossFadeEmitterID)
        {
            const auto* target = std::find(aRosterScratch, aRosterScratch + aRosterCount, emitter.mCrossFadeEmitterID);
            if (target == aRosterScratch + aRosterCount)
            {
                theContext.mFailed = true;
                return;
            }
            emitter.mCrossFadeEmitterID = static_cast<ParticleEmitterID>(target - aRosterScratch + 1);
        }
        SyncParticleEmitter(theParticleCluster, &emitter, theContext);
        if (theContext.mFailed)
            return;
    }
}

//0x4818F0
void SyncReanimation(Board* theBoard, Reanimation* theReanimation, SaveGameContext& theContext)
{
	if (theContext.mFailed)
		return;
	// SyncBoard restores the pool record first; its runtime track pointer is
	// empty. Overwriting a live animation would discard its attachment owner.
	if (theContext.mReading && theReanimation->mTrackInstances != nullptr)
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
	auto* aDefinition = &gReanimatorDefArray[type];
	if ((!theContext.mReading && theReanimation->mDefinition != aDefinition) ||
		theReanimation->mVariant >= aDefinition->mVariantCount)
	{
		theContext.mFailed = true;
		return;
	}

	const int aTrackCount = aDefinition->mTracks.count;
	if (aTrackCount < 0 || static_cast<size_t>(aTrackCount) >
		static_cast<size_t>(INT_MAX) / sizeof(ReanimatorTrackInstance))
	{
		theContext.mFailed = true;
		return;
	}
	const int aNativeSize = static_cast<int>(
		static_cast<size_t>(aTrackCount) * sizeof(ReanimatorTrackInstance));
	TodAllocator* anAllocator = nullptr;
	auto aReleaseTracks = [&](ReanimatorTrackInstance* theTracks)
	{
		// Pending IDs are not owned attachments yet. Free only the raw track
		// storage, without running ReanimationDie against partially read IDs.
		anAllocator->Free(theTracks, aNativeSize);
	};
	std::unique_ptr<ReanimatorTrackInstance, decltype(aReleaseTracks)>
		aPendingTracks(nullptr, aReleaseTracks);
	ReanimatorTrackInstance* aTracks = theReanimation->mTrackInstances;

	if (aTrackCount != 0)
	{
		if (theContext.mReading)
		{
			anAllocator = FindGlobalAllocator(aNativeSize);
			aPendingTracks.reset(static_cast<ReanimatorTrackInstance*>(
				anAllocator->Calloc(aNativeSize)));
			aTracks = aPendingTracks.get();
		}
		SyncDat64TrackInstances(theContext, aTracks, aTrackCount);
		if (theContext.mFailed)
			return;
	}
	if (theContext.mReading)
	{
		// Definition, holder and all tracks become visible together only after
		// the complete substream succeeded. Other saved animation fields stay put.
		theReanimation->mDefinition = aDefinition;
		theReanimation->mReanimationHolder = theBoard->mApp->mEffectSystem->mReanimationHolder.get();
		theReanimation->mTrackInstances = aPendingTracks.release();
		theReanimation->RebuildTrackActivityMasks();  // P4：派生掩码随轨道段重建（不入盘）
	}
}

namespace
{
bool ValidateDat64PoolHeaders(const LegacyByte*, size_t, const Board&, DataArrayKind&);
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
		theBoard->mApp->mEffectSystem->mAttachmentHolder->FreeAll();
	}

	SavedClusters savedClusters;
	SavedEmitters savedEmitters;
	{
		SyncDat64Object(theContext, *theBoard);
		if (theContext.mFailed || theBoard->mLevelTimeNs > std::uint64_t(INT64_MAX))
		{
			theContext.mFailed = true;
			return;
		}
        const auto particleTimes = theContext.mReading ? std::vector<std::int64_t>{} : ParticleSampleTimes(*theBoard);
		SyncDat64DataArray(theContext, theBoard->mZombies);
		SyncDat64DataArray(theContext, theBoard->mPlants);
		SyncDat64DataArray(theContext, theBoard->mProjectiles);
		SyncDat64DataArray(theContext, theBoard->mCoins);
		SyncDat64DataArray(theContext, theBoard->mLawnMowers);
		SyncDat64DataArray(theContext, theBoard->mGridItems);
		SyncClusterRecords(theContext, theBoard->mApp->mEffectSystem->mParticleHolder->mParticleClusters, savedClusters);
		SyncEmitterPool(theContext, *theBoard->mApp->mEffectSystem->mParticleHolder, savedEmitters, particleTimes);
		auto& holder = *theBoard->mApp->mEffectSystem->mParticleHolder;
		if (theContext.mReading && !theContext.mFailed)
			holder.mData->mLiveParticles = 0;
		SyncDat64DataArray(theContext, holder.mParticles, particleTimes);
		SyncDat64DataArray(theContext, theBoard->mApp->mEffectSystem->mReanimationHolder->mReanimations);
		SyncDat64DataArray(theContext, theBoard->mApp->mEffectSystem->mAttachmentHolder->mAttachments);
	}
	if (theContext.mFailed)
	{
		return;
	}

	{
		TodParticleCluster* aParticle = nullptr;
		unsigned activeEmitters = 0;
		auto& index = theBoard->mApp->mEffectSystem->mParticleHolder->mParticleClusters;
		while (savedClusters.IterateNext(aParticle))
		{
			const unsigned id = savedClusters.DataArrayGetID(aParticle);
			auto* group = theContext.mReading ? aParticle : index.Find(id);
			SyncParticleCluster(theBoard, group, theContext, savedEmitters, id);
			if (theContext.mFailed)
			{
				return;
			}
			if (theContext.mReading)
				activeEmitters += index.Find(id)->EmitterRosterCount();
		}
		if (theContext.mReading && savedEmitters.mSize != activeEmitters)
		{
			theContext.mFailed = true;
			return;
		}
	}
	{
		Reanimation* aReanimation = nullptr;
		while (theBoard->mApp->mEffectSystem->mReanimationHolder->mReanimations.IterateNext(aReanimation))
		{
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
		SyncDat64Object(theContext, *theBoard->mCursorObject);
		SyncDat64Object(theContext, *theBoard->mCursorPreview);
		SyncDat64Object(theContext, *theBoard->mAdvice);
		SyncDat64Object(theContext, *theBoard->mSeedBank);
		SyncDat64Object(theContext, *theBoard->mChallenge);
		SyncDat64Object(theContext, *theBoard->mApp->mMusic);

		std::uint64_t anEndMarker = LevelSaveFormat::DAT64_END_MARKER;
		theContext.SyncBytes(&anEndMarker, sizeof(anEndMarker));
		if (theContext.mReading && anEndMarker != LevelSaveFormat::DAT64_END_MARKER)
		{
			theContext.mFailed = true;
		}
	}
    if (theContext.mReading && !theContext.mFailed)
    {
        const auto samples = ParticleSampleTimes(*theBoard);
        auto& holder = *theBoard->mApp->mEffectSystem->mParticleHolder;
        TodParticleCluster* system = nullptr;
        while (holder.mParticleClusters.IterateNext(system))
        {
            const auto now = samples[system->mSlot];
            for (int i = 0; i < system->EmitterRosterCount(); ++i)
            {
                auto* emitter = system->EmitterRosterEmitterAt(i);
                emitter->mBirthTimeNs = ReanimClock::Add(now, emitter->mBirthTimeNs);
                if (emitter->mCrossFadeEndTimeNs != 0)
                    emitter->mCrossFadeEndTimeNs = ReanimClock::Add(now, emitter->mCrossFadeEndTimeNs);
                RefreshParticleLifeFraction(*emitter, now);
                std::array<ParticleID, MAX_PARTICLES_PER_EMITTER> ids;
                emitter->CollectParticleIDs(ids.data());
                for (int j = 0; j < emitter->ParticleRosterCount(); ++j)
                {
                    auto* particle = holder.mParticles.DataArrayGet(ids[j]);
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
		while (theBoard->mPlants.IterateNext(aPlant))
		{
			aPlant->mApp = theBoard->mApp;
			aPlant->mBoard = theBoard;
			SaveClockProjection::Bind(*aPlant);
		}
	}
	{
		Zombie* aZombie = nullptr;
		while (theBoard->mZombies.IterateNext(aZombie))
		{
			aZombie->mApp = theBoard->mApp;
			aZombie->mBoard = theBoard;
			SaveClockProjection::Bind(*aZombie);
		}
	}
	{
		Projectile* aProjectile = nullptr;
		while (theBoard->mProjectiles.IterateNext(aProjectile))
		{
			aProjectile->mApp = theBoard->mApp;
			aProjectile->mBoard = theBoard;
		}
	}
	{
		Coin* aCoin = nullptr;
		while (theBoard->mCoins.IterateNext(aCoin))
		{
			aCoin->mApp = theBoard->mApp;
			aCoin->mBoard = theBoard;
			SaveClockProjection::Bind(*aCoin);
		}
	}
	{
		LawnMower* aLawnMower = nullptr;
		while (theBoard->mLawnMowers.IterateNext(aLawnMower))
		{
			aLawnMower->mApp = theBoard->mApp;
			aLawnMower->mBoard = theBoard;
			SaveClockProjection::Bind(*aLawnMower);
		}
	}
	{
		GridItem* aGridItem = nullptr;
		while (theBoard->mGridItems.IterateNext(aGridItem))
		{
			aGridItem->mApp = theBoard->mApp;
			aGridItem->mBoard = theBoard;
			SaveClockProjection::Bind(*aGridItem);
		}
	}

	theBoard->mAdvice->mApp = theBoard->mApp;
	SaveClockProjection::Bind(*theBoard->mAdvice);
	theBoard->mCursorObject->mApp = theBoard->mApp;
	theBoard->mCursorObject->mBoard = theBoard;
	theBoard->mCursorPreview->mApp = theBoard->mApp;
	theBoard->mCursorPreview->mBoard = theBoard;
	theBoard->mSeedBank->mApp = theBoard->mApp;
	theBoard->mSeedBank->mBoard = theBoard;
	for (int i = 0; i < SEEDBANK_MAX; i++)
	{
		theBoard->mSeedBank->mSeedPackets[i].mApp = theBoard->mApp;
		theBoard->mSeedBank->mSeedPackets[i].mBoard = theBoard;
	}
	SaveClockProjection::Bind(*theBoard->mSeedBank);
	theBoard->mChallenge->mApp = theBoard->mApp;
	theBoard->mChallenge->mBoard = theBoard;
	theBoard->mApp->mMusic->mApp = theBoard->mApp;
	theBoard->mApp->mMusic->mMusicInterface = theBoard->mApp->mMusicInterface;
	SaveClockProjection::Bind(*theBoard->mApp->mMusic);
	if (!rebaseAnimations || theBoard->mLevelTimeNs > std::uint64_t(INT64_MAX))
		return; // A failed partial read must still leave owner pointers repaired.
	auto& aHolder = *theBoard->mApp->mEffectSystem->mReanimationHolder;
	aHolder.mBattleTimeNs = static_cast<std::int64_t>(theBoard->mLevelTimeNs);
	Reanimation* aReanimation = nullptr;
	while (aHolder.mReanimations.IterateNext(aReanimation))
		if (aReanimation->mDefinition && aReanimation->mReanimationHolder == &aHolder)
			aReanimation->RebaseTime(aHolder.mTimeDomains[aHolder.mReanimations.DataArrayIndexOf(aReanimation)] == ReanimTimeDomain::Battle
				? aHolder.mBattleTimeNs : aHolder.mVisualTimeNs);
}

namespace
{
template <typename T>
bool ValidateNextDat64Pool(const LegacyByte* thePayload, size_t thePayloadSize,
    size_t& theOffset, unsigned maxSize, DataArrayKind kind, DataArrayKind& theFailedPool)
{
    theFailedPool = kind;
    if (theOffset > thePayloadSize || thePayloadSize - theOffset < 16)
        return false;
    const auto ReadWord = [&](size_t theRelativeOffset)
    {
        unsigned int aValue = 0;
        std::memcpy(&aValue, thePayload + theOffset + theRelativeOffset, sizeof(aValue));
        return aValue;
    };
    const unsigned nextKey = ReadWord(0);
    const unsigned used = ReadWord(4);
    const unsigned live = ReadWord(8);
    const size_t bytes = ReadWord(12);
    if (!nextKey || nextKey > UINT16_MAX || used > maxSize || live > used ||
        bytes > thePayloadSize - theOffset - 16 ||
        !ValidatePoolRecords<T>({thePayload + theOffset + 16, bytes}, used, live))
        return false;
    theOffset += 16 + bytes;
    return true;
}

// Read-only structural pass: a bad later pool must be discovered before any
// earlier pool (or the Board state) is replaced. This does not instantiate
// objects, consume RNG, copy payload blocks, or alter the on-disk schema.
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
    const auto Check = [&]<class T, unsigned Capacity, unsigned MaxRun>(const DataArray<T, Capacity, MaxRun>& pool)
    {
        return ValidateNextDat64Pool<T>(thePayload, thePayloadSize, anOffset, pool.mMaxSize, pool.Kind(), theFailedPool);
    };
    const auto& effects = *theBoard.mApp->mEffectSystem;
    return Check(theBoard.mZombies) && Check(theBoard.mPlants) &&
        Check(theBoard.mProjectiles) && Check(theBoard.mCoins) &&
        Check(theBoard.mLawnMowers) && Check(theBoard.mGridItems) &&
        ValidateNextDat64Pool<TodParticleCluster>(thePayload, thePayloadSize, anOffset,
            PARTICLE_CLUSTER_CAPACITY, DataArrayKind::ParticleClusters, theFailedPool) &&
        Check(effects.mParticleHolder->mEmitters) &&
        Check(effects.mParticleHolder->mParticles) &&
        Check(effects.mReanimationHolder->mReanimations) &&
        Check(effects.mAttachmentHolder->mAttachments);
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
    // Restored effects already belong to the saved Board clock, including
    // loading into the Continue/chooser UI. Never replay the first-new intro.
    theBoard->mPoolIntroVisual = false;
	theBoard->RebuildPlantCellBucket();  // 格桶为派生索引不进存档，装载验收后重建
	if (!theBoard->RebuildZombieRowBucket())
		return false;
    theBoard->RebuildCoinDrawOrder();
    theBoard->mApp->mEffectSystem->mParticleHolder->RebuildBoardDrawSlots();
    theBoard->mApp->mEffectSystem->mReanimationHolder->RebuildBoardDrawSlots();
    theBoard->RebuildGridItemCells();
	// 关卡放行门（与 LawnApp::StartPlaying 同语义，2026-10-09 用户规格
	// "加载界面卡住不放行，首绘路径不得存在"）：存档恢复是另一条进玩游
	// 路径（Continue 继承局不经 StartPlaying），棋盘相关新加载图必须
	// 在此排干+清扫到位，不允许首绘在绘制路径上传。
	TodWarmDrainAll();
	theBoard->mApp->mGameScene = GameScenes::SCENE_PLAYING;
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
