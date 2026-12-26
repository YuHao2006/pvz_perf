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

// DAT64 stores animation slots. A child released while its parent was
// paused must never name the new occupant of that slot in a saved game.
unsigned SavedAnimationSlot(unsigned id)
{
    if (!Effects::animations->Find(id))
        return REANIMATIONID_NULL;
    return ReanimationHolder::SlotOf(id);
}

ReanimationID LoadedAnimationID(unsigned slot)
{
    return static_cast<ReanimationID>(Effects::animations->PackedID(slot));
}

// Use the existing native-to-wire mapping, including board compaction, for
// the few non-pool records that store animation references.
template<class T>
void WriteLevelRecord(LegacyByte* out, const T& value, std::int64_t sample = 0)
{
    if constexpr (PoolRecordBytes<T> != 0)
    {
        PoolFields<false> fields(out, PoolRecordBytes<T>, SavedAnimationSlot);
        TransferPoolRecord(fields, value, nullptr, nullptr, sample);
    }
    else
    {
        Dat64Layout<T>::Write(out, value, sample);
        if constexpr (std::is_same_v<T, Board> || std::is_same_v<T, CursorObject> ||
                      std::is_same_v<T, MessageWidget> || std::is_same_v<T, Challenge>)
        {
            VisitRecordRanges<T>([&](size_t native, size_t wire, size_t size) {
                if constexpr (std::is_same_v<T, Board>)
                {
                    if (native != offsetof(Board, mFwooshID)) return;
                }
                else if constexpr (std::is_same_v<T, CursorObject>)
                {
                    if (native != offsetof(CursorObject, mReanimCursorID)) return;
                }
                else if constexpr (std::is_same_v<T, MessageWidget>)
                {
                    if (native != offsetof(MessageWidget, mTextReanimID)) return;
                }
                else if (native != offsetof(Challenge, mReanimChallenge) && native != offsetof(Challenge, mReanimClouds))
                    return;
                for (size_t offset = wire; offset < wire + size; offset += sizeof(ReanimationID))
                {
                    unsigned id;
                    std::memcpy(&id, out + offset, sizeof(id));
                    const auto slot = SavedAnimationSlot(id);
                    std::memcpy(out + offset, &slot, sizeof(slot));
                }
            });
        }
    }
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
		WriteLevelRecord(bytes.data(), object);
}

std::vector<std::int64_t> ParticleSampleTimes(Board& board)
{
    auto& particles = *Effects::particles;
    const auto battle = static_cast<std::int64_t>(board.mLevelTimeNs);
    const auto visual = Effects::animations->mVisualTimeNs;
    const auto& heads = particles.mClusters.mLiveSlots;
    if (!heads.size()) return {};
    std::vector<std::int64_t> samples(heads[heads.size() - 1] + 1u, battle);
    const auto assign = [&](AttachParticleID id, std::int64_t now) {
        for (auto* node = FirstParticle(id); node; node = node->Next())
            samples[node->mSlot] = now;
    };
    Reanimation* animation = nullptr;
    auto& animationPool = *Effects::animations;
    for (unsigned poolSlot = 0; poolSlot < animationPool.AllocationEnd(); ++poolSlot)
    {
        if (!animationPool.IsAllocated(poolSlot))
            continue;
        animation = &animationPool[poolSlot];
        for (auto entry = animation->mTrackHead; entry.slot != UINT32_MAX; entry = entry.Next())
            assign(animation->ReadTrack(entry.index).mAttachments.particle, animation->mStartTimeNs + animation->mFrameAgeNs);
    }
    Zombie* zombie = nullptr;
    for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
    {
        if (!BoardState::zombies.IsAllocated(poolSlot))
            continue;
        zombie = &BoardState::zombies[poolSlot];
        assign(zombie->mAttachments.particle, zombie->mFromWave == Zombie::ZOMBIE_WAVE_CUTSCENE ||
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

// DAT64 6.9 identifies a chain by one slot and stores the newest child first.
// Only the wire format uses these tags. Live attachments are typed, oldest first.
constexpr unsigned LinkedAttachment = 0x80;
constexpr unsigned SavedParticle = 0;
constexpr unsigned SavedReanim = 2;
constexpr unsigned AttachmentSlots = ReanimationHolder::AttachedCapacity + PARTICLE_CLUSTER_CAPACITY;
constexpr size_t EffectBytes = 4 + 1 + 9 * sizeof(float);

template<class Visit>
bool VisitAttachmentOwners(Visit visit)
{
    const auto scan = [&](auto& pool) {
        for (unsigned slot = 0; slot < pool.AllocationEnd(); ++slot)
            if (pool.IsAllocated(slot) && !visit(pool[slot].mAttachments, UINT32_MAX))
                return false;
        return true;
    };
    if (!scan(BoardState::zombies) || !scan(BoardState::pickups) || !scan(BoardState::projectiles))
        return false;
    auto& animations = *Effects::animations;
    for (unsigned slot = 0; slot < animations.AllocationEnd(); ++slot)
    {
        if (!animations.IsAllocated(slot)) continue;
        auto& animation = animations[slot];
        for (auto entry = animation.mTrackHead; entry.slot != UINT32_MAX; entry = entry.Next())
            if (!visit(animation.FindTrack(entry.index)->mAttachments, slot))
                return false;
    }
    return true;
}

struct SavedEffect
{
    unsigned id;
    unsigned flags;
    SexyTransform2D offset;
};

void WriteAttachments(SaveGameContext& context)
{
    struct Chain
    {
        unsigned head;
        std::vector<SavedEffect> effects;
    };
    std::vector<Chain> chains;
    unsigned live = 0;
    unsigned used = 0;
    std::bitset<AttachmentSlots> taken;
    VisitAttachmentOwners([&](const AttachmentHeads& owner, unsigned) {
        if (!owner) return true;
        auto& chain = chains.emplace_back();
        chain.head = SavedAttachmentHead(owner);
        taken.set(chain.head);
        used = std::max(used, chain.head + 1);
        const auto flags = [](const auto& node) {
            return (node.mDontDrawIfParentHidden ? 0x40u : 0u) | (node.mDontPropogateColor ? 0x80u : 0u);
        };
        for (auto* node = FirstReanim(owner.reanim); node; node = node->Next())
        {
            chain.effects.push_back({Effects::animations->IndexOf(&node->mAnimation),
                                     SavedReanim | flags(*node), node->mOffset});
        }
        for (auto* node = FirstParticle(owner.particle); node; node = node->Next())
        {
            SexyTransform2D offset;
            offset.LoadIdentity();
            offset.m02 = node->mOffset.x;
            offset.m12 = node->mOffset.y;
            chain.effects.push_back({node->ID(), SavedParticle | flags(*node), offset});
        }
        live += static_cast<unsigned>(chain.effects.size());
        return true;
    });
    std::sort(chains.begin(), chains.end(), [](auto& a, auto& b) { return a.head < b.head; });
    used = std::max(used, live);
    context.SyncUint(used);
    context.SyncUint(live);
    auto bytes = SyncRecordBlock(context, chains.size() * 3 + live * (EffectBytes + 2));
    if (context.mFailed) return;
    PoolFields<false> write(bytes.data(), bytes.size());
    unsigned next = 0;
    for (const auto& chain : chains)
    {
        write(chain.head, static_cast<std::uint8_t>(LinkedAttachment | chain.effects.size()));
        for (auto it = chain.effects.rbegin(); it != chain.effects.rend(); ++it)
        {
            if (it != chain.effects.rbegin())
            {
                while (taken[next]) ++next;
                write(static_cast<std::uint16_t>(next++));
            }
            write(it->id, static_cast<std::uint8_t>(it->flags), it->offset.m);
        }
    }
    write.Finish();
}

struct SavedAttachments
{
    // Legacy saves and lineup editors assigned child animations ordinary slots.
    std::bitset<ReanimationHolder::Capacity> animations;
    std::vector<std::uint16_t> legacyParticleSlots;
    std::vector<std::vector<SavedEffect>> chains;
    std::vector<unsigned> trackOrder;

    // Validate old 16-bit generations before narrowing a reference to 12 bits.
    std::array<std::uint16_t, PLANT_POOL_CAPACITY> plantKeys{};
    std::array<std::uint16_t, ZOMBIE_POOL_CAPACITY> zombieKeys{};

    // Older levels stored actor bodies among ordinary animations. Remap them
    // before constructing tracks so no live attachment pointers have to move.
    std::array<std::uint16_t, ReanimationHolder::PlantBase> bodySlots{};

    // Previous split pools stored actor bodies immediately after 1024 + 1024 slots.
    static constexpr unsigned oldBodyBase = 2048;
    std::bitset<2 * ReanimationHolder::BodyCapacity> oldBodies;
    std::bitset<2 * ReanimationHolder::BodyCapacity> bodyOwners;
    void MapBody(unsigned saved, unsigned slot)
    {
        if (saved == REANIMATIONID_NULL) return;
        bodyOwners.set(slot - ReanimationHolder::PlantBase);
        if (saved == slot) return;
        if (saved == oldBodyBase + (slot - ReanimationHolder::PlantBase))
        {
            oldBodies.set(saved - oldBodyBase);
            return;
        }
        if (saved >= animations.size() || animations[saved] || bodySlots[saved])
            throw std::runtime_error("Invalid actor animation binding");
        bodySlots[saved] = static_cast<std::uint16_t>(slot);
    }

    // Older pickup records linked their animation alongside any particles.
    // Restore it directly into the owner's slot before deserializing tracks.
    void MapPickupBodies()
    {
        auto& pickups = BoardState::pickups;
        for (unsigned slot = 0; slot < pickups.AllocationEnd(); ++slot)
        {
            if (!pickups.IsAllocated(slot)) continue;
            auto& pickup = pickups[slot];
            if (!pickup.IsSun() && !pickup.IsMoney()) continue;
            const unsigned key = std::bit_cast<unsigned>(pickup.mAttachments);
            if (key == UINT32_MAX) continue;
            auto& chain = chains.at(key);
            const auto child = std::find_if(chain.begin(), chain.end(), [](const SavedEffect& effect) {
                return (effect.flags & 63) == SavedReanim;
            });
            if (child == chain.end()) continue;
            auto& body = bodySlots.at(child->id);
            if (body) throw std::runtime_error("Duplicate pickup animation");
            body = static_cast<std::uint16_t>(ReanimationHolder::PickupBase + slot);
            chain.erase(child);
        }
    }

    unsigned AnimationSlot(unsigned slot) const
    {
        if (slot >= oldBodyBase && slot - oldBodyBase < oldBodies.size() && oldBodies[slot - oldBodyBase])
            return ReanimationHolder::PlantBase + (slot - oldBodyBase);
        if (slot < bodySlots.size() && bodySlots[slot]) return bodySlots[slot];
        if (slot >= animations.size()) return slot;
        return animations[slot] ? slot + ReanimationHolder::Capacity : slot;
    }

    // Records are ordered by slot. Restore ordinary slots first so that old
    // upper-range IDs can reuse holes without moving any board-owned cluster.
    unsigned RestoreCluster(ParticleClusterPool& pool, unsigned slot)
    {
        if (slot < PARTICLE_CLUSTER_CAPACITY)
            return pool.RestoreAt(slot);
        if (legacyParticleSlots.empty())
            legacyParticleSlots.resize(SavedOwners::ClusterIdLimit - PARTICLE_CLUSTER_CAPACITY, pool.InvalidID);
        if (pool.Size() == pool.SlotCount)
            return pool.InvalidID;
        const auto restored = pool.Alloc();
        legacyParticleSlots[slot - PARTICLE_CLUSTER_CAPACITY] = restored;
        return restored;
    }

    bool Read(std::span<const LegacyByte> bytes, unsigned used, unsigned live, SavedOwners& owners)
    {
        if (used > AttachmentSlots || live > used) return false;
        chains.resize(used);
        std::bitset<AttachmentSlots> seen;
        std::bitset<ReanimationHolder::AttachedCapacity> children;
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
            auto& chain = chains[slot];
            for (unsigned i = 0; i < count; ++i)
            {
                if (slot >= used || seen[slot] || bytes.size() < EffectBytes) return false;
                seen.set(slot);
                const unsigned kind = bytes[4] & 63;
                const unsigned id = Dat64TimeSchema::Read(bytes, 0, 4);
                if (id != UINT32_MAX && (kind == SavedReanim || kind == SavedParticle))
                {
                    if (kind == SavedParticle)
                    {
                        if (id >= SavedOwners::ClusterIdLimit || !owners.attachedClusters[id]) return false;
                        owners.attachedClusters.reset(id);
                    }
                    else
                    {
                        const auto local = id < ReanimationHolder::Capacity ? id : id - ReanimationHolder::Capacity;
                        if (local >= children.size() || children[local]) return false;
                        children.set(local);
                        if (id < ReanimationHolder::Capacity) animations.set(id);
                    }
                    auto& effect = chain.emplace_back();
                    effect.id = id;
                    effect.flags = bytes[4];
                    std::memcpy(effect.offset.m, bytes.data() + 5, sizeof(effect.offset.m));
                }
                else if (kind > 4) return false;
                bytes = bytes.subspan(EffectBytes);
                if (linked && i + 1 < count)
                {
                    if (bytes.size() < 2) return false;
                    slot = Dat64TimeSchema::Read(bytes, 0, 2);
                    bytes = bytes.subspan(2);
                }
                else ++slot;
            }
            if (linked) std::reverse(chain.begin(), chain.end());
        }
        return bytes.empty();
    }

    bool Bind()
    {
        std::vector<unsigned> parents(ReanimationHolder::SlotCount, UINT32_MAX);
        auto& holder = *Effects::animations;
        return VisitAttachmentOwners([&](AttachmentHeads& owner, unsigned parent) {
            const auto key = std::bit_cast<unsigned>(owner);
            owner = {};
            if (key == UINT32_MAX) return true;
            if (key >= chains.size()) return false;
            for (const auto& effect : chains[key])
            {
                const auto apply = [&](auto* node) {
                    if (!node) return false;
                    node->mDontDrawIfParentHidden = (effect.flags & 0x40) != 0;
                    node->mDontPropogateColor = (effect.flags & 0x80) != 0;
                    return true;
                };
                if ((effect.flags & 63) == SavedParticle)
                {
                    const auto id = static_cast<ParticleClusterID>(effect.id < PARTICLE_CLUSTER_CAPACITY
                        ? effect.id : legacyParticleSlots.at(effect.id - PARTICLE_CLUSTER_CAPACITY));
                    if (!apply(LinkParticle(owner, id, effect.offset.m02, effect.offset.m12))) return false;
                }
                else
                {
                    const auto slot = AnimationSlot(effect.id);
                    if (!holder.IsAllocated(slot)) return false;
                    for (auto ancestor = parent; ancestor != UINT32_MAX; ancestor = parents[ancestor])
                        if (ancestor == slot) return false;
                    parents[slot] = parent;
                    auto* node = LinkReanim(owner, &holder[slot], 0, 0);
                    if (!apply(node)) return false;
                    node->mOffset = effect.offset;
                }
            }
            return true;
        });
    }
};

template<class T> constexpr size_t FreeStackBytes(unsigned used, unsigned live)
{
    if constexpr (std::is_same_v<T, ParticleSlot>) return 0;
    return (used - live) * sizeof(std::uint16_t);
}

// DAT64 6.9 stores generation-tagged pickup references. Only the save stream
// needs the tag now; a freshly written pool uses generation 1 for every card.
template<class Pool>
constexpr bool StoresPoolKeys = Pool::TracksGenerations;

template<class Pool>
constexpr bool HasWireGeneration = StoresPoolKeys<Pool> || std::is_same_v<typename Pool::value_type, Pickup>;
constexpr unsigned savedPickupKey = 1u << 16;

template<class Pool>
bool ValidatePoolRecords(std::span<const LegacyByte> bytes, unsigned used, unsigned live, SavedOwners& owners)
{
	using T = typename Pool::value_type;
	const size_t freeBytes = FreeStackBytes<T>(used, live);
	if (bytes.size() < freeBytes)
		return false;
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
			index = id & UINT16_MAX;
		else
			index = id;
		if ((HasWireGeneration<Pool> && !(id >> 16)) || index < next || index >= used || (freeBytes && seen[index]))
			return false;
		next = index + 1;
		bytes = bytes.subspan(4);
        {
            if constexpr (std::is_same_v<T, ParticleSlot>)
            {
                constexpr auto sourceOffset = PoolRecordBytes<ParticleSlot> - sizeof(std::int64_t) - sizeof(std::uint32_t);
                const auto source = Dat64TimeSchema::Read(bytes, sourceOffset, sizeof(std::uint32_t));
                if (source != UINT32_MAX)
                {
                    if (source >= used || source == index) return false;
                    if (owners.particleFades.empty()) owners.particleFades.resize(used);
                    owners.particleFades[index].source = static_cast<std::uint16_t>(source);
                }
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
	length += live * (4 + Dat64Layout<T>::Size());
	if constexpr (std::is_same_v<T, Reanimation>)
		length += sceneSlots.size_bytes();

	auto bytes = SyncRecordBlock(context, length);
	if (context.mFailed)
		return;
	auto* out = bytes.data() + freeBytes;
	if constexpr (!std::is_same_v<T, ParticleSlot>)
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
	const auto writeSlot = [&](unsigned poolSlot)
	{
		unsigned id = poolSlot;
		if constexpr (StoresPoolKeys<Pool>) id = SavedActorID(pool.PackedID(poolSlot));
        else if constexpr (std::is_same_v<T, Pickup>) id |= savedPickupKey;
		std::memcpy(out, &id, 4);
		out += 4;
		const auto& item = pool[poolSlot];
		{
			std::int64_t sample = sampleTime;
            if constexpr (std::is_same_v<T, ParticleSlot>)
                sample = particleTimes[std::get<TodParticle>(item).mParticleEmitter->mParticleCluster->mSlot];
			WriteLevelRecord(out, item, sample);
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
	static_assert(Pool::SlotCount <= DATA_ARRAY_MAX_SIZE);
	using T = typename Pool::value_type;
	if (context.mFailed)
		return;
	unsigned nextKey = 0;
	unsigned used = pool.AllocationEnd();
	unsigned live = pool.Size();
	// Keep the 6.9 header word for existing readers. Live IDs contain their own generation.
	if constexpr (HasWireGeneration<Pool>)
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
	const size_t freeBytes = FreeStackBytes<T>(used, live);
	// Free order is implicit. Only live records need construction.
	in += freeBytes;
	for (unsigned i = 0; i < live; ++i)
	{
		unsigned id;
		std::memcpy(&id, in, sizeof(id));
		in += sizeof(id);
		if constexpr (std::is_same_v<T, Pickup>)
            {
                slots[id & UINT16_MAX] = static_cast<std::uint16_t>(id >> 16);
                id &= UINT16_MAX;
            }
            if constexpr (std::is_same_v<T, Reanimation>)
            {
                id = slots->AnimationSlot(id);
                if (id >= ReanimationHolder::PickupBase)
                {
                    auto* pickup = board->PickupAtSlot(id - ReanimationHolder::PickupBase);
                    if (!pickup || (!pickup->IsSun() && !pickup->IsMoney()))
                        throw std::runtime_error("Orphaned pickup animation");
                }
                else if (id >= ReanimationHolder::PlantBase &&
                    !slots->bodyOwners.test(id - ReanimationHolder::PlantBase))
                    throw std::runtime_error("Orphaned actor animation");
                slots->trackOrder.push_back(id);
            }
            const auto restored = [&] {
            if constexpr (StoresPoolKeys<Pool>)
            {
                const auto slot = id & UINT16_MAX;
                const auto key = static_cast<std::uint16_t>(id >> 16);
                if constexpr (std::is_same_v<T, Plant>)
                    slots->plantKeys[slot] = key;
                else
                    slots->zombieKeys[slot] = key;
                return pool.RestoreID(id & DATA_ARRAY_ID_MASK);
            }
            else
                return pool.RestoreAt(id);
        }();
		if (restored == Pool::InvalidID)
		{
			context.mFailed = true;
			return;
		}
		const auto slot = Pool::SlotOf(restored);
		if constexpr (StoresPoolKeys<Pool>)
		{
			ReanimationID body;
			TransferPoolRecord(PoolFields<true>(in, PoolRecordBytes<T>), pool[slot], board, nullptr, 0, &body);
			constexpr auto base = std::is_same_v<T, Plant> ? ReanimationHolder::PlantBase : ReanimationHolder::ZombieBase;
			slots->MapBody(body, base + slot);
		}
		else if constexpr (std::is_same_v<T, GridItem> || std::is_same_v<T, Pickup>)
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
			if (!Effects::animations->InsertIndependent(LoadedAnimationID(slots->AnimationSlot(slot))))
				throw std::runtime_error("Invalid animation in scene index");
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
	if (track.mAttachments) mask |= Attached;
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
	static_assert(sizeof(AttachmentHeads) == 4 && sizeof(int) == 4);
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
	if (mask & Attached)
    {
        if constexpr (Reading) field(track.mAttachments);
        else
        {
            auto head = SavedAttachmentHead(track.mAttachments);
            field(head);
        }
    }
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

void SyncDat64TrackInstances(SaveGameContext& context, Reanimation& animation, int count)
{
	// DAT64 retains the pre-reorder ladder, hand, forearm, upper arm and rear hand.
	const auto runtimeTrack = [&](int index) {
		static constexpr int ladder[] = {17, 18, 19, 15, 16};
		if (animation.mReanimationType == REANIM_LADDER && index >= 15 && index < 20)
			return ladder[index - 15];
		return index;
	};
	auto masks = SyncRecordBlock(context, count);
	if (context.mFailed) return;
	const auto offset = masks.data() - context.mBuffer.mData.data();
	size_t length = 0;
	for (int i = 0; i < count; ++i)
	{
		if (!context.mReading)
			masks[i] = static_cast<LegacyByte>(TrackMask(animation.ReadTrack(runtimeTrack(i))));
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
    if (context.mReading)
    {
        // Existing files encode the effective flag per track. Recover the common
        // setting before allocating any states. Options is the last payload byte.
        auto* scan = cursor;
        bool keep = true;
        for (int i = 0; i < count; ++i)
        {
            if (!(tags[i] & Options)) { keep = false; break; }
            scan += TrackBytes(tags[i]);
            if (scan[-1] & 2) { keep = false; break; }
        }
        animation.SetTruncateDisappearingFramesAll(!keep);
    }
    for (int i = 0; i < count; ++i)
    {
        if (!tags[i]) continue;
        if (context.mReading)
        {
            ReanimatorTrackInstance state;
            if (!SyncTrackFields<true>(state, tags[i], cursor))
            {
                context.mFailed = true;
                return;
            }
            if (!state.IsDefault(!animation.mKeepDisappearingFrames))
                animation.EditTrack(runtimeTrack(i)) = state;
        }
        else
        {
            auto state = animation.ReadTrack(runtimeTrack(i));
            SyncTrackFields<false>(state, tags[i], cursor);
        }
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
    if (!holder.mClusters.mCustomDefinitions.empty())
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

// A fade chain has exactly one terminal target. Walking back from each
// terminal must consume all edges, including those spanning several emitters.
static bool ValidateParticleFades(std::span<const SavedOwners::ParticleFade> fades)
{
    if (fades.empty()) return true;
    std::bitset<PARTICLE_POOL_CAPACITY> hasTarget;
    for (const auto& fade : fades)
    {
        if (fade.source == NO_PARTICLE_SLOT) continue;
        if (hasTarget[fade.source] || fades[fade.source].cluster != fade.cluster) return false;
        hasTarget.set(fade.source);
    }
    auto remaining = hasTarget.count();
    for (unsigned slot = 0; slot < fades.size(); ++slot)
    {
        if (hasTarget[slot]) continue;
        for (auto source = fades[slot].source; source != NO_PARTICLE_SLOT; source = fades[source].source)
            --remaining;
    }
    return remaining == 0;
}

static bool ReadEmitterBlocks(std::span<const LegacyByte> block, SavedOwners* owners, TodParticleHolder* holder,
    SavedAttachments* attachments = nullptr)
{
    PoolFields<true> read(block.data(), block.size());
    unsigned previousEnd = 0, liveEmitters = 0, liveClusters = 0;
    while (read.Remaining())
    {
        if (read.Remaining() < ClusterHeaderBytes) return false;
        unsigned id;
        std::uint8_t capacity, count;
        read(id, capacity, count);
        const unsigned first = id;
        if (++liveClusters > PARTICLE_CLUSTER_CAPACITY || first >= SavedOwners::ClusterIdLimit ||
            !std::has_single_bit(capacity) ||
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
            else if (!header.mIsAttachment && first < owners->boardClusters.size())
                owners->boardClusters.reset(first);
        }
        TodParticleCluster* group = nullptr;
        if (holder)
        {
            const unsigned slot = attachments->RestoreCluster(holder->mClusters, first);
            if (slot == ParticleClusterPool::InvalidID)
                return false;
            holder->mClusters.mLiveSlots.set(slot, true);
            group = &holder->mClusters[slot];
            header.mSlot = static_cast<std::uint16_t>(slot);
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
                if (owners && !owners->particleFades.empty())
                    owners->particleFades[particleID].cluster = static_cast<std::uint16_t>(first);
            }
            if (holder)
            {
                if (holder->mEmitters.Size() == PARTICLE_EMITTER_CAPACITY) return false;
                const auto slot = holder->mEmitters.Alloc();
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
    return !owners || (!owners->outstanding && owners->boardClusters.none() &&
        ValidateParticleFades(owners->particleFades));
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
	if (theContext.mReading && theReanimation->mTrackCount != 0)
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
        aTrackCount > kReanimTrackCapacity)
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
		pending.reset(theReanimation);
	}
	if (aTrackCount)
		SyncDat64TrackInstances(theContext, *theReanimation, aTrackCount);
	if (theContext.mFailed)
		return;
	if (theContext.mReading)
	{
		pending.release();
		theReanimation->RebuildTrackActivity();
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

bool ValidateDat64PoolHeaders(const LegacyByte*, size_t, const Board&, DataArrayKind&, SavedAttachments&);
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

// Resolve saved slots after both pools are populated. Attached animations
// receive fresh generations and absent references become null before reuse.
static void BindAnimationReferences(Board& board, const SavedAttachments& attachments)
{
    const auto bind = [&](ReanimationID& id) { id = LoadedAnimationID(attachments.AnimationSlot(id)); };
    for (auto& row : board.mFwooshID)
        for (auto& id : row)
            bind(id);
    bind(board.mCursorObject->mReanimCursorID);
    bind(board.mAdvice->mTextReanimID);
    bind(board.mChallenge->mReanimChallenge);
    for (auto& cloud : board.mChallenge->mReanimClouds)
        bind(cloud);
    for (auto& boss : BoardState::zomBossStates)
        if (boss.boardSlotInUse)
        {
            bind(boss.driver);
            bind(boss.mBossFireBallReanimID);
        }
    for (unsigned i = 0; i < BoardState::zombies.AllocationEnd(); ++i)
    {
        if (!BoardState::zombies.IsAllocated(i)) continue;
        auto& zombie = BoardState::zombies[i];
        bind(zombie.mMoweredReanimID);
        if (zombie.mZombieType == ZOMBIE_SQUASH_HEAD)
            bind(zombie.mLaunchedSquashID);
    }
    for (unsigned i = 0; i < BoardState::plants.AllocationEnd(); ++i)
    {
        if (!BoardState::plants.IsAllocated(i)) continue;
        auto& plant = BoardState::plants[i];
        bind(plant.mBlinkReanimID);
        bind(plant.mSleepingReanimID);
        if (Plant::HasPeaHeads(plant.mSeedType))
            for (auto& id : plant.mHeads.ids)
                bind(id);
        else if (plant.mSeedType == SEED_POTATOMINE)
            bind(plant.mPotatoLight);
    }
    for (unsigned i = 0; i < BoardState::lawnMowers.AllocationEnd(); ++i)
        if (BoardState::lawnMowers.IsAllocated(i))
        {
            auto& mower = BoardState::lawnMowers[i];
            bind(mower.mReanimID);
            // Earlier saves allocated a paused animation even for parked mowers.
            if (mower.mMowerState == MOWER_READY || mower.mMowerState == MOWER_ROLLING_IN)
                Effects::ReleaseOwnedReanimation(mower.mReanimID);
        }
    for (unsigned i = 0; i < BoardState::gridItems.AllocationEnd(); ++i)
        if (BoardState::gridItems.IsAllocated(i))
        {
            bind(BoardState::gridItems[i].mGridItemReanimID);
            bind(BoardState::gridItems[i].mRootReanimID);
        }
}

// DAT64 stores generations for occupied slots only. A stale reference must
// not become valid when the first new actor fills a hole after a reload.
static void RestoreActorReferences(Board& board, const SavedAttachments& saved)
{
    using namespace BoardState;
    const auto restore = [](unsigned id, const auto& keys) {
        const unsigned slot = id & UINT16_MAX;
        const unsigned key = id >> 16;
        if (!key || slot >= keys.size() || keys[slot] != key)
            return UINT32_MAX;
        return id & DATA_ARRAY_ID_MASK;
    };
    const auto checkZombie = [&](ZombieID& id) {
        id = static_cast<ZombieID>(restore(id, saved.zombieKeys));
    };
    const auto checkPlant = [&](PlantID& id) {
        id = static_cast<PlantID>(restore(id, saved.plantKeys));
    };
    for (unsigned slot = 0; slot < zombies.AllocationEnd(); ++slot)
    {
        if (!zombies.IsAllocated(slot)) continue;
        auto& zombie = zombies[slot];
        checkZombie(zombie.mRelatedZombieID);
        if (zombie.mZombieType == ZOMBIE_BUNGEE)
            checkPlant(zombie.mBungee.mTargetPlantID);
        if (zombie.mZombieType == ZOMBIE_DANCER || zombie.mZombieType == ZOMBIE_BOBSLED)
            for (auto& id : zombie.mFollowerZombieID)
                checkZombie(id);
    }
    for (auto& boss : zomBossStates)
        if (boss.boardSlotInUse)
            for (auto& id : boss.mFollowerZombieID)
                checkZombie(id);
    for (unsigned slot = 0; slot < plants.AllocationEnd(); ++slot)
    {
        if (!plants.IsAllocated(slot)) continue;
        auto& plant = plants[slot];
        if (plant.mSeedType == SEED_TANGLEKELP)
            checkZombie(plant.mKelpTarget);
        else if (plant.mSeedType == SEED_SQUASH)
            checkZombie(plant.mSquash.target);
    }
    for (unsigned slot = 0; slot < projectiles.AllocationEnd(); ++slot)
        if (projectiles.IsAllocated(slot) && projectiles[slot].mMotionType == MOTION_HOMING &&
            projectiles[slot].mProjectileType != PROJECTILE_COBBIG)
            checkZombie(projectiles[slot].mTargetZombieID);
    checkPlant(board.mCursorObject->mGlovePlantID);
    checkPlant(board.mCursorObject->mDuplicatorPlantID);
    checkPlant(board.mCursorObject->mCobCannonPlantID);
}

//0x4819D0
void SyncBoard(SaveGameContext& theContext, Board* theBoard)
{
    SavedAttachments attachments;
	if (theContext.mFailed)
		return;
	if (theContext.mReading)
	{
		DataArrayKind failedPool = DataArrayKind::Unknown;
		const auto& buffer = theContext.mBuffer;
		const size_t start = buffer.mReadBitPos / 8;
		if (start >= buffer.mData.size() ||
			!ValidateDat64PoolHeaders(buffer.mData.data() + start, buffer.mData.size() - start, *theBoard, failedPool, attachments))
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
		SyncDat64DataArray(theContext, BoardState::zombies, theBoard, &attachments);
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
        SyncDat64DataArray(theContext, BoardState::plants, theBoard, &attachments);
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
            if (!ReadEmitterBlocks(ReadPoolBlock(theContext), nullptr, &holder, &attachments))
            {
                theContext.mFailed = true;
                return;
            }
        }
        else WriteEmitterBlocks(theContext, holder, particleTimes);
		auto& animations = *Effects::animations;
		if (theContext.mReading)
		{
            // Cutscene and Dave handles are outside the serialized board records.
            if (theBoard->mCutScene) theBoard->mCutScene->mZombiesWonReanimID = REANIMATIONID_NULL;
            CrazyDave::reanimID = REANIMATIONID_NULL;
            CrazyDave::blinkReanimID = REANIMATIONID_NULL;
            attachments.MapPickupBodies();
        animations.ReleaseAll();
		}
        SyncDat64DataArray(theContext, animations, theBoard, &attachments);
        if (theContext.mFailed) return;
        if (theContext.mReading)
        {
            // This block was decoded by the structural pass before pool restoration.
            theContext.mBuffer.mReadBitPos += 8 * 8;
            ReadPoolBlock(theContext);
        }
        else WriteAttachments(theContext);
        for (auto& boss : BoardState::zomBossStates)
            if (boss.boardSlotInUse)
                SyncDat64Object(theContext, boss);
	}
	if (theContext.mFailed)
	{
		return;
	}

	{
        auto& animationPool = *Effects::animations;
        if (theContext.mReading)
        {
            for (auto slot : attachments.trackOrder)
            {
                SyncReanimation(theBoard, &animationPool[slot], theContext);
                if (theContext.mFailed) return;
            }
            if (!attachments.Bind())
            {
                theContext.mFailed = true;
                return;
            }
        }
        else
        {
            for (unsigned slot = 0; slot < animationPool.AllocationEnd(); ++slot)
            {
                if (!animationPool.IsAllocated(slot)) continue;
                SyncReanimation(theBoard, &animationPool[slot], theContext);
                if (theContext.mFailed) return;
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
                const unsigned slot = static_cast<unsigned>(cursor.mPickupID) & UINT16_MAX;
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
            savedCursor.mGlovePlantID = static_cast<PlantID>(SavedActorID(cursor.mGlovePlantID));
            savedCursor.mDuplicatorPlantID = static_cast<PlantID>(SavedActorID(cursor.mDuplicatorPlantID));
            savedCursor.mCobCannonPlantID = static_cast<PlantID>(SavedActorID(cursor.mCobCannonPlantID));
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
        RestoreActorReferences(*theBoard, attachments);
        BindAnimationReferences(*theBoard, attachments);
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
        for (const auto slot : holder.mClusters.mLiveSlots)
            if (theBoard->mCutScene && holder.mClusters[slot].mDrawAsCutsceneParticle)
                theBoard->mCutScene->mVisualParticleIDs.push_back(static_cast<ParticleClusterID>(slot));
        const auto samples = ParticleSampleTimes(*theBoard);
        TodParticleCluster* system = nullptr;
        for (const auto poolSlot : holder.mClusters.mLiveSlots)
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
                    auto& [particle, links] = holder.mParticles[ids[j]];
                    if (links.fadeSource != NO_PARTICLE_SLOT)
                        std::get<ParticleLinks>(holder.mParticles[links.fadeSource]).fadeTarget = static_cast<std::uint16_t>(ids[j]);
                    particle.mBirthTimeNs = ReanimClock::Add(now, particle.mBirthTimeNs);
                    particle.mAnimationBirthTimeNs = ReanimClock::Add(now, particle.mAnimationBirthTimeNs);
                    RefreshParticleLifeFraction(particle, now);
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
	if (theBoard->mAdvice->mEndTimeNs)
		SaveClockProjection::Bind(*theBoard->mAdvice);
	SaveClockProjection::Bind(*theBoard->mSeedBank);
	theBoard->mChallenge->mBoard = theBoard;
	Lawn::music->mMusicInterface = App::musicInterface;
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
    const Board& theBoard, DataArrayKind& theFailedPool, SavedAttachments& attachments)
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
    const auto checkAttachments = [&] {
        theFailedPool = DataArrayKind::Attachments;
        if (thePayloadSize - anOffset < 12) return false;
        const std::span header(thePayload + anOffset, 12);
        const auto used = Dat64TimeSchema::Read(header, 0, 4);
        const auto live = Dat64TimeSchema::Read(header, 4, 4);
        const auto size = Dat64TimeSchema::Read(header, 8, 4);
        anOffset += 12;
        if (size > thePayloadSize - anOffset) return false;
        const std::span bytes(thePayload + anOffset, size);
        anOffset += size;
        return attachments.Read(bytes, used, live, owners);
    };
    return CheckBlock(DataArrayKind::MagnetItems, ReadMagnetBlock) &&
        Check(BoardState::plants, DataArrayKind::Plants) && Check(BoardState::giftPlants, DataArrayKind::GiftPlants) &&
        Check(BoardState::projectiles, DataArrayKind::Projectiles) && Check(BoardState::pickups, DataArrayKind::Pickups) && !owners.outstanding &&
        Check(BoardState::lawnMowers, DataArrayKind::LawnMowers) && Check(BoardState::gridItems, DataArrayKind::GridItems) &&
        Check(Effects::particles->mParticles, DataArrayKind::Particles) &&
        CheckBlock(DataArrayKind::ParticleEmitters, [](auto block, auto* owners, auto) {
            return ReadEmitterBlocks(block, owners, nullptr);
        }) &&
        Check(*Effects::animations, DataArrayKind::Reanimations) && checkAttachments() &&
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
	// A nested callback must never free its caller or serialize a half-finished death.
	if (BoardState::plants.HasPending() || BoardState::zombies.HasPending())
		return false;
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
	// 关卡放行门（与 Lawn::StartPlaying 同语义，2026-10-09 用户规格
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
	if (!App::ReadBufferFromFile(theFilePath, &aFileBuffer, false))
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
	return App::WriteBufferToFile(theFilePath, &aFileBuffer);
}
