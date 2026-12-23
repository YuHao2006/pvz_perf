#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <stdexcept>
#include <type_traits>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <span>
#include <optional>
#include <ranges>
#include <concepts>
#include <utility>
#include "TodDebug.h"

enum
{
	DATA_ARRAY_INDEX_MASK = 65535,
	DATA_ARRAY_KEY_MASK = -65536,
	DATA_ARRAY_KEY_SHIFT = 16,
	DATA_ARRAY_MAX_SIZE = 65536,
	DATA_ARRAY_KEY_FIRST = 1
};

// Diagnostic identity only. Stored alongside the generation counter.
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

template<unsigned Capacity, unsigned MaxRun>
concept ValidDataArrayConfig = std::has_single_bit(MaxRun) && MaxRun <= Capacity &&
	Capacity <= DATA_ARRAY_MAX_SIZE;

// Free blocks store links in the inactive payload. Only a free head has
// generation == 0 and mEnd == order + 1; interior slots have both fields zero.
template<unsigned Capacity, unsigned MaxRun = std::bit_floor(Capacity)>
	requires ValidDataArrayConfig<Capacity, MaxRun>
class DataArrayBuddy
{
public:
	// Slot 65535 is valid in a full-size pool. Both None and the
	// exclusive end of the last run must be representable.
	using Index = std::conditional_t<Capacity == DATA_ARRAY_MAX_SIZE, std::uint32_t, std::uint16_t>;
private:
	static constexpr Index None = static_cast<Index>(-1);
	static constexpr unsigned MaxOrder = std::countr_zero(MaxRun);
	struct Link { Index prev, next; };
	std::array<Index, MaxOrder + 1> mHeads;
	// A cached run has zero generation and zero mEnd. It cannot merge
	// until flushed into the buddy lists. Bound the work per size class.
	static constexpr unsigned CacheLimit = 128;
	struct Cache
	{
		Index first;
		std::uint8_t count;
	};
	std::array<Cache, MaxOrder + 1> mRecent{};
	unsigned mOrders = 0;

	// Store links only in inactive storage. Tiny elements need a separate
	// region after the payload array because a link would overwrite a neighbour.
	template<class T>
	static void* LinkStorage(T* block, unsigned index)
	{
		if constexpr (LinkStride<T> != 0)
			return block + Capacity + index * LinkStride<T>;
		else
			return block + index;
	}

	static Link Read(const auto& pool, unsigned index)
	{
		Link link;
		std::memcpy(&link, LinkStorage(pool.mBlock, index), sizeof(link));
		return link;
	}

	static void Write(auto& pool, unsigned index, Link link)
	{
		std::memcpy(LinkStorage(pool.mBlock, index), &link, sizeof(link));
	}

	void Add(auto& pool, unsigned order, Index first)
	{
		const Index head = mHeads[order];
		mEnd[first] = static_cast<Index>(order + 1);
		Write(pool, first, {None, head});
		if (head != None)
			Write(pool, head, {first, Read(pool, head).next});
		mHeads[order] = first;
		mOrders |= 1U << order;
	}

	void Remove(auto& pool, unsigned order, Index first)
	{
		const auto [prev, next] = Read(pool, first);
		if (prev != None)
			Write(pool, prev, {Read(pool, prev).prev, next});
		else
			mHeads[order] = next;
		if (next != None)
			Write(pool, next, {prev, Read(pool, next).next});
		if (mHeads[order] == None)
			mOrders &= ~(1U << order);
		mEnd[first] = 0;
	}

	bool Free(const auto& pool, unsigned index, unsigned order) const
	{
		return !pool.mGeneration[index] && mEnd[index] == order + 1;
	}

	void ReleaseBlock(auto& pool, unsigned first, unsigned order)
	{
		while (order < MaxOrder)
		{
			const unsigned partner = first ^ (1U << order);
			if constexpr (Capacity % MaxRun != 0)
			{
				if (partner >= Capacity)
					break;
			}
			if (!Free(pool, partner, order))
				break;
			Remove(pool, order, static_cast<Index>(partner));
			first = (std::min)(first, partner);
			++order;
		}
		Add(pool, order, static_cast<Index>(first));
	}

	Index PopRecent(auto& pool, unsigned order)
	{
		auto& recent = mRecent[order];
		const Index first = recent.first;
		recent.first = Read(pool, first).next;
		--recent.count;
		return first;
	}

	void FlushRecent(auto& pool)
	{
		for (unsigned order = 0; order <= MaxOrder; ++order)
			while (mRecent[order].count)
				ReleaseBlock(pool, PopRecent(pool, order), order);
	}

public:
	template<class T>
	static constexpr unsigned LinkStride = sizeof(T) < sizeof(Link) ? (sizeof(Link) + sizeof(T) - 1) / sizeof(T) : 0;

	// Exclusive end for a live head, order + 1 for a free head, zero elsewhere.
	std::array<Index, Capacity> mEnd;

	void Initialize(auto& pool)
	{
		mRecent.fill({});
		mOrders = 0;
		mHeads.fill(None);
		mEnd.fill(0);
		// Split the partial tail into aligned blocks, keeping every slot usable.
		unsigned end = Capacity;
		while (end % MaxRun)
		{
			const unsigned order = std::countr_zero(end);
			end -= 1U << order;
			Add(pool, order, static_cast<Index>(end));
		}
		for (; end; end -= MaxRun)
			Add(pool, MaxOrder, static_cast<Index>(end - MaxRun));
	}

	template<bool ReserveLastBlock = false>
	unsigned Take(auto& pool, unsigned count)
	{
		TOD_ASSERT(std::has_single_bit(count));
		const unsigned wanted = std::countr_zero(count);
		const auto& recent = mRecent[wanted];
		if (recent.count)
		{
			// Only the largest size may reuse the reserved tail directly.
			const bool inTail = recent.first >= Capacity - MaxRun;
			if (!ReserveLastBlock || inTail == (count == MaxRun))
				return PopRecent(pool, wanted);
		}

		unsigned fits = mOrders & (~0U << wanted);
		// Restore full coalescing when an empty pool changes size class,
		// before reporting exhaustion, or when reserving the last block.
		if (!fits || ReserveLastBlock || !pool.mSize)
		{
			FlushRecent(pool);
			fits = mOrders & (~0U << wanted);
			if (!fits)
				return Capacity;
		}
		unsigned order = std::countr_zero(fits);
		Index first = mHeads[order];
        if constexpr (ReserveLastBlock)
        {
            // Never split the last aligned block. Full runs prefer it so that
            // smaller allocations can continue using all other blocks.
            static_assert(Capacity % MaxRun == 0);
            constexpr Index last = Capacity - MaxRun;
            if (order == MaxOrder)
            {
                if (count == MaxRun && Free(pool, last, MaxOrder))
                    first = last;
                else if (count < MaxRun && first == last)
                {
                    first = Read(pool, first).next;
                    if (first == None)
                        return Capacity;
                }
            }
        }
		Remove(pool, order, first);
		while (order > wanted)
		{
			--order;
			Add(pool, order, static_cast<Index>(first + (1U << order)));
		}
		return first;
	}

	// An older save may span several unaligned blocks. Claim exact pool,
	// returning any already claimed prefix on overlap.
	bool Restore(auto& pool, unsigned first, unsigned count)
	{
		FlushRecent(pool);
		for (unsigned i = first; i < first + count; ++i)
		{
			unsigned order = 0;
			while (order <= MaxOrder && !Free(pool, (i >> order) << order, order))
				++order;
			if (order > MaxOrder)
			{
				Release(pool, first, i - first);
				return false;
			}
			Remove(pool, order, static_cast<Index>((i >> order) << order));
			while (order)
			{
				--order;
				Add(pool, order, static_cast<Index>(((i >> order) ^ 1U) << order));
			}
		}
		return true;
	}

	void Release(auto& pool, unsigned first, unsigned count)
	{
		if (std::has_single_bit(count) && !(first & (count - 1)))
		{
			const unsigned order = std::countr_zero(count);
			auto& recent = mRecent[order];
			if (recent.count < CacheLimit)
			{
				Write(pool, first, {None, recent.first});
				recent.first = static_cast<Index>(first);
				++recent.count;
			}
			else
				ReleaseBlock(pool, first, order);
			return;
		}
		// Splits and unaligned restores can return part of a block.
		while (count)
		{
			unsigned width = std::bit_floor((std::min)(count, MaxRun));
			if (first)
				width = (std::min)(width, first & (0u - first));
			ReleaseBlock(pool, first, std::countr_zero(width));
			first += width;
			count -= width;
		}
	}
};

template<unsigned Capacity>
struct DataArrayFreeStack
{
	unsigned count = 0; // Can reach 65536 even though each slot fits in 16 bits.
	std::array<std::uint16_t, Capacity> slots;
};

template <typename T, unsigned Capacity = 1024, unsigned MaxRun = 1>
	requires ValidDataArrayConfig<Capacity, MaxRun>
class DataArray
{
	static constexpr bool Buddy = MaxRun > 1;

	friend class DataArrayBuddy<Capacity, MaxRun>;

	// std::allocator reserves a T array without constructing its elements.
	// Only allocated slots have a live T. A zero generation hides padding.
	T* mBlock = nullptr;
	unsigned mMaxUsedCount = 0;
	unsigned mSize = 0;
	std::uint16_t mNextKey = 1;
	DataArrayKind mKind = DataArrayKind::Unknown;

public:
	using FreeStorage = std::conditional_t<Buddy,
		DataArrayBuddy<Capacity, MaxRun>, DataArrayFreeStack<Capacity>>;
private:
	FreeStorage mFree;
	std::array<std::uint16_t, Capacity> mGeneration;

public:
	using value_type = T;

	unsigned PackedID(unsigned index) const noexcept
	{
		return (static_cast<unsigned>(mGeneration[index]) << DATA_ARRAY_KEY_SHIFT) | index;
	}

private:
	static constexpr unsigned StorageCount()
	{
		if constexpr (Buddy)
			return Capacity * (1 + FreeStorage::template LinkStride<T>);
		return Capacity;
	}

	T* ConstructItem(unsigned index)
	{
		// Clear reused storage once before construction, never on release.
		void* storage = mBlock + index;
		std::memset(storage, 0, sizeof(T));
		return ::new (storage) T;
	}

	void DestroySlot(unsigned slot) requires (!Buddy)
	{
		std::destroy_at(mBlock + slot);
		mGeneration[slot] = 0;
		--mSize;
	}

public:
	unsigned Size() const noexcept { return mSize; }
	static constexpr unsigned MaxSize() noexcept { return Capacity; }
	unsigned AllocationEnd() const noexcept { return mMaxUsedCount; }
	unsigned NextKey() const noexcept { return mNextKey; }
	bool IsInitialized() const noexcept { return mBlock != nullptr; }

	// Ordinary pools use generation zero for empty slots, including gaps.
	bool IsAllocated(unsigned slot) const noexcept requires (!Buddy)
	{
		return slot < mMaxUsedCount && mGeneration[slot] != 0;
	}

	// Single-slot access for owners of a valid index, including unpublished run members.
	T& operator[](unsigned slot) noexcept
	{
		TOD_ASSERT(slot < Capacity);
		return mBlock[slot];
	}

	const T& operator[](unsigned slot) const noexcept
	{
		TOD_ASSERT(slot < Capacity);
		return mBlock[slot];
	}

	// Standalone objects can also use board services. Check ownership before indexing.
	std::optional<unsigned> TryIndexOf(const T* item) const noexcept
	{
		const auto offset = reinterpret_cast<std::uintptr_t>(item) - reinterpret_cast<std::uintptr_t>(mBlock);
		if (!mBlock || offset >= sizeof(T) * Capacity || offset % sizeof(T))
			return std::nullopt;
		return static_cast<unsigned>(offset / sizeof(T));
	}

	DataArray() = default;

	~DataArray()
	{
		DataArrayDispose();
	}

	DataArray(const DataArray&) = delete;
	DataArray& operator=(const DataArray&) = delete;

	void DataArrayInitialize(DataArrayKind kind = DataArrayKind::Unknown)
	{
		TOD_ASSERT(!mBlock);
		mBlock = std::allocator<T>{}.allocate(StorageCount());
		mGeneration.fill(0);
		if constexpr (Buddy)
			mFree.Initialize(*this);
		mKind = kind;
		mNextKey = 1001;
	}

	DataArrayKind Kind() const noexcept { return mKind; }

	unsigned int LegacyFreeHead() const noexcept requires (!Buddy)
	{
		return mFree.count ? mFree.slots[mFree.count - 1] : mMaxUsedCount;
	}

	auto FreeSlots() const noexcept requires (!Buddy)
	{
		return std::span(mFree.slots.data(), mFree.count);
	}

	void CopyFreeSlots(void* out) const requires (!Buddy)
	{
		std::memcpy(out, mFree.slots.data(), mFree.count * sizeof(unsigned short));
	}

	void DataArrayDispose()
	{
		if (mBlock != nullptr)
		{
			DataArrayFreeAll();
			std::allocator<T>{}.deallocate(mBlock, StorageCount());
			mBlock = nullptr;
			mKind = DataArrayKind::Unknown;
		}
	}

	unsigned int DataArrayIndexOf(const T* theItem) const
	{
		const std::uintptr_t aBlockAddress =
			reinterpret_cast<std::uintptr_t>(mBlock);
		const std::uintptr_t anItemAddress =
			reinterpret_cast<std::uintptr_t>(theItem);
		TOD_ASSERT(theItem != nullptr && anItemAddress >= aBlockAddress);
		const std::uintptr_t anOffset = anItemAddress - aBlockAddress;
		TOD_ASSERT(anOffset % sizeof(T) == 0U);
		const unsigned int anIndex =
			static_cast<unsigned int>(anOffset / sizeof(T));
		TOD_ASSERT(anIndex < Capacity);
		return anIndex;
	}

	unsigned TryGetID(const T* item) const noexcept
	{
		const auto slot = TryIndexOf(item);
		return slot && mGeneration[*slot] ? PackedID(*slot) : 0;
	}

	bool DataArrayFree(unsigned id) requires (!Buddy)
	{
		if (!DataArrayTryToGet(id))
			return false;
		const auto anIndex = id & DATA_ARRAY_INDEX_MASK;
		DestroySlot(anIndex);
		mFree.slots[mFree.count++] = static_cast<unsigned short>(anIndex);
		return true;
	}

	void DataArrayFreeAll()
	{
		for (unsigned i = 0; i < mMaxUsedCount; ++i)
		{
			if (mGeneration[i] == 0)
				continue;
			if constexpr (Buddy)
				DestroyRun(i);
			else
			{
				std::destroy_at(mBlock + i);
				mGeneration[i] = 0;
			}
		}

		if constexpr (!Buddy)
			mFree.count = 0;
		mMaxUsedCount = 0U;
		mSize = 0U;
	}

	inline unsigned int DataArrayGetID(T* theItem)
	{
		const unsigned int anIndex = DataArrayIndexOf(theItem);
		TOD_ASSERT(DataArrayGet(PackedID(anIndex)) == theItem,
			"Failed: DataArrayGetID(%p) for %llu", static_cast<void*>(theItem),
			static_cast<unsigned long long>(Kind()));
		return PackedID(anIndex);
	}

	// Zero is the invalid ID for both ordinary and contiguous allocation.
	unsigned DataArrayAlloc() requires (!Buddy)
	{
		if (!mBlock || (mMaxUsedCount == Capacity && mFree.count == 0))
		{
			TodTrace("DataArrayAlloc full: %llu (size=%u)\n",
				static_cast<unsigned long long>(Kind()), mSize);
			return 0;
		}
		const bool aFromUnusedTail = mFree.count == 0;
		const unsigned int aNext = aFromUnusedTail ? mMaxUsedCount++ : mFree.slots[--mFree.count];

		try
		{
			ConstructItem(aNext);
		}
		catch (...)
		{
			// Keep the successful path's reserve-before-constructor ordering.
			// If the constructor allocated another item in this same pool,
			// retain that item and its key; return only our failed reservation.
			if (aFromUnusedTail && mMaxUsedCount == aNext + 1U &&
				mFree.count == 0)
			{
				mMaxUsedCount = aNext;
			}
			else
			{
				mFree.slots[mFree.count++] = static_cast<unsigned short>(aNext);
			}
			throw;
		}
		mGeneration[aNext] = NextGeneration();
		mSize++;
		return PackedID(aNext);
	}

	// The owner already has the run head and logical length. Reserved padding is excluded.
	std::span<T> RunAt(unsigned first, unsigned count) requires Buddy
	{
		TOD_ASSERT(first < Capacity && mGeneration[first] && first + count <= mFree.mEnd[first]);
		return {mBlock + first, count};
	}

	// mEnd bounds constructed objects. The rest of the rounded block is raw storage.
	std::span<T> DataArrayRun(unsigned id) requires Buddy
	{
		const unsigned first = id & DATA_ARRAY_INDEX_MASK;
		if (!DataArrayTryToGet(id) || !mFree.mEnd[first])
			return {};
		return {mBlock + first, mFree.mEnd[first] - first};
	}

	// A head already resolved by the owner can walk its slots without
	// looking up a global pool. The caller bounds the index by its live count.
	static T& DataArrayRunItem(T& head, unsigned index) requires Buddy
	{
		return std::addressof(head)[index];
	}

	static const T& DataArrayRunItem(const T& head, unsigned index) requires Buddy
	{
		return std::addressof(head)[index];
	}

	// Published members share the head generation but retain distinct IDs.
	// Only the head owns the allocation. Padding slots remain invisible.
	template<bool ReserveLastBlock = false>
	unsigned int DataArrayAlloc(unsigned int count = 1, unsigned published = 1) requires Buddy
	{
		if (!mBlock || !published || published > count || count > MaxRun)
			return 0;
		const unsigned capacity = std::bit_ceil(count);
		if (capacity > Capacity - mSize)
			return 0;
		const unsigned first = mFree.template Take<ReserveLastBlock>(*this, capacity);
		if (first == Capacity)
			return 0;

		return ConstructRun(first, count, capacity, 0, published);
	}

	// Restore an exact slot ID without consuming the next runtime generation.
	// A run may not claim any slot already owned by another head.
	T* DataArrayRestoreContiguous(unsigned int id, unsigned int count, unsigned published = 1) requires Buddy
	{
		const unsigned int first = id & DATA_ARRAY_INDEX_MASK;
		if (!mBlock || !(id & DATA_ARRAY_KEY_MASK) || !published || published > count || count > MaxRun || first >= Capacity)
			return nullptr;
		const unsigned capacity = std::bit_ceil(count);
		if (capacity > Capacity - first || !mFree.Restore(*this, first, capacity))
			return nullptr;
		ConstructRun(first, count, capacity, static_cast<unsigned short>(id >> DATA_ARRAY_KEY_SHIFT), published);
		return &mBlock[first];
	}

	// Grow within an existing reservation. Only the head owns the new member.
	T* ConstructReservedMember(unsigned id) requires Buddy
	{
		const auto run = DataArrayRun(id);
		const auto count = run.size();
		if (count == 0 || std::has_single_bit(count))
			return nullptr;
		const unsigned first = id & DATA_ARRAY_INDEX_MASK;
		auto& end = mFree.mEnd[first];
		T* item = ConstructItem(end);
		++end;
		return item;
	}

	bool DataArrayFree(unsigned int id) requires Buddy
	{
		const unsigned int first = id & DATA_ARRAY_INDEX_MASK;
		if (!DataArrayTryToGet(id) || !mFree.mEnd[first])
			return false;
		DestroyRun(first);
		return true;
	}

	// Reassemble a run saved as individual IDs, without moving live items.
	bool DataArrayJoinContiguous(unsigned id, unsigned published) requires Buddy
	{
		const unsigned first = id & DATA_ARRAY_INDEX_MASK;
		if (published < 2 || published > MaxRun || !DataArrayTryToGet(id))
			return false;
		const unsigned capacity = std::bit_ceil(published);
		if (first % capacity || first + capacity > Capacity)
			return false;
		for (unsigned i = first; i < first + published; ++i)
			if (mGeneration[i] != mGeneration[first] || mFree.mEnd[i] != i + 1)
				return false;

		// The saved prefix already exists. Reserve padding without creating objects.
		const unsigned tail = capacity - published;
		if (tail && !mFree.Restore(*this, first + published, tail))
			return false;
		mSize += tail;
		mMaxUsedCount = (std::max)(mMaxUsedCount, first + capacity);
		mFree.mEnd[first] = static_cast<typename FreeStorage::Index>(first + published);
		for (unsigned i = first + 1; i < first + published; ++i)
			mFree.mEnd[i] = 0;
		return true;
	}

	// Convert a published prefix into independent singletons in place.
	// No live object moves, and all previously published IDs stay valid.
	void DataArraySplitContiguous(unsigned id) requires Buddy
	{
		auto slots = DataArrayRun(id);
		if (slots.size() <= 1)
			return;
		const unsigned first = id & DATA_ARRAY_INDEX_MASK;
		unsigned used = 0;
		while (used < slots.size() && mGeneration[first + used])
		{
			mFree.mEnd[first + used] = static_cast<typename FreeStorage::Index>(first + used + 1);
			++used;
		}
		const unsigned tail = std::bit_ceil(static_cast<unsigned>(slots.size())) - used;
		if (tail)
		{
			for (unsigned i = used; i < slots.size(); ++i)
				std::destroy_at(slots.data() + i);
			mFree.Release(*this, first + used, tail);
			mSize -= tail;
		}
	}

private:
	unsigned int ConstructRun(unsigned first, unsigned count, unsigned capacity, unsigned short generation, unsigned published) requires Buddy
	{
		const unsigned int end = first + count;
		const unsigned int previousUsed = mMaxUsedCount;
		mMaxUsedCount = (std::max)(previousUsed, first + capacity);
		mSize += capacity;
		unsigned int next = first;
		try
		{
			for (; next < end; ++next)
				ConstructItem(next);
		}
		catch (...)
		{
			while (next > first)
				std::destroy_at(mBlock + --next);
			mFree.Release(*this, first, capacity);
			mSize -= capacity;
			if (mMaxUsedCount == first + capacity)
				mMaxUsedCount = previousUsed;
			throw;
		}
		mFree.mEnd[first] = static_cast<typename FreeStorage::Index>(end);
		mGeneration[first] = generation ? generation : NextGeneration();
		for (unsigned i = 1; i < published; ++i)
			mGeneration[first + i] = mGeneration[first];
		return PackedID(first);
	}

	unsigned short NextGeneration() noexcept
	{
		const auto generation = mNextKey;
		if (++mNextKey == 0)
			mNextKey = 1;
		return generation;
	}

	void DestroyRun(unsigned int first) requires Buddy
	{
		const unsigned int end = mFree.mEnd[first];
		mGeneration[first] = 0;
		mFree.mEnd[first] = 0;
		if constexpr (std::is_trivially_destructible_v<T>)
		{
			// Published IDs form a prefix. Head-only runs need no further writes.
			if (first + 1 < end && mGeneration[first + 1])
				std::fill(mGeneration.begin() + first + 1, mGeneration.begin() + end, 0);
		}
		else
		{
			for (unsigned i = end; i > first;)
			{
				mGeneration[--i] = 0;
				std::destroy_at(mBlock + i);
			}
		}
		const unsigned capacity = std::bit_ceil(end - first);
		mFree.Release(*this, first, capacity);
		mSize -= capacity;
	}

public:
	void RestoreNextKey(unsigned nextKey)
	{
		TOD_ASSERT(nextKey && nextKey <= UINT16_MAX);
		mNextKey = static_cast<std::uint16_t>(nextKey);
	}

	void BeginLoad(unsigned used, unsigned nextKey)
	{
		TOD_ASSERT(used <= Capacity);
		DataArrayFreeAll();
		mMaxUsedCount = used;
		RestoreNextKey(nextKey);
	}

	void RestoreFreeSlots(const void* bytes, unsigned count) requires (!Buddy)
	{
		TOD_ASSERT(count <= mMaxUsedCount);
		mFree.count = count;
		if (count)
			std::memcpy(mFree.slots.data(), bytes, count * sizeof(unsigned short));
	}

	// The save reader validates the complete legacy chain before staging slots.
	template<class ReadNext>
	void DataArrayRestoreFreeStack(unsigned int theHead, ReadNext readNext) requires (!Buddy)
	{
		mFree.count = mMaxUsedCount - mSize;
		for (unsigned int i = mFree.count; i > 0; --i)
		{
			mFree.slots[i - 1] = static_cast<unsigned short>(theHead);
			theHead = readNext(theHead);
		}
	}

	// Rebuild one slot while reading dat/dat64. Constructors establish a real
	// T lifetime; layout readers then overwrite the serialized fields exactly
	// as before. Inactive slots have no live object.
	T* DataArrayPrepareItemForLoad(unsigned int theIndex, unsigned int theID) requires (!Buddy)
	{
		TOD_ASSERT(theIndex < Capacity);
		if (mGeneration[theIndex] != 0)
		{
			DestroySlot(theIndex);
		}
		// A valid ID must never advertise an object whose constructor failed.
		mGeneration[theIndex] = 0;
		if (!(theID & DATA_ARRAY_KEY_MASK))
			return nullptr;
		T* aValue = ConstructItem(theIndex);
		++mSize;
		mGeneration[theIndex] = static_cast<unsigned short>(theID >> DATA_ARRAY_KEY_SHIFT);
		return aValue;
	}

	// Reconstruct metadata from constructed slots for a staged write or an
	// interrupted load. Successful reads retain the serialized stack order.
	void DataArrayRebuildFreeStack() noexcept requires (!Buddy)
	{
		mFree.count = 0;
		mSize = 0U;
		for (unsigned int i = mMaxUsedCount; i-- > 0U;)
		{
			if (mGeneration[i] != 0)
				++mSize;
			else
			{
				mFree.slots[mFree.count++] = static_cast<unsigned short>(i);
			}
		}
	}

	void DataArrayRepairAfterFailedLoad() noexcept requires (!Buddy)
	{
		DataArrayRebuildFreeStack();
	}

	T* DataArrayTryToGet(unsigned int theId)
	{
		if (!(theId & DATA_ARRAY_KEY_MASK) || (theId & DATA_ARRAY_INDEX_MASK) >= mMaxUsedCount)
			return nullptr;

		const unsigned index = theId & DATA_ARRAY_INDEX_MASK;
		return mGeneration[index] == (theId >> DATA_ARRAY_KEY_SHIFT)
			? mBlock + index : nullptr;
	}

	T* DataArrayGet(unsigned int theId)
	{
		TOD_ASSERT(DataArrayTryToGet(theId) != nullptr,
			"Failed: DataArrayGet(0x%x) for %llu", theId,
			static_cast<unsigned long long>(Kind()));
		return mBlock + (theId & DATA_ARRAY_INDEX_MASK);
	}
};

