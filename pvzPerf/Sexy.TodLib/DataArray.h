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

// Diagnostic identity only; keep the former pointer field's size and alignment.
enum class DataArrayKind : std::uintptr_t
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
static_assert(sizeof(DataArrayKind) == sizeof(const char*));
static_assert(alignof(DataArrayKind) == alignof(const char*));

template<unsigned Capacity, unsigned MaxRun>
concept ValidDataArrayConfig = std::has_single_bit(MaxRun) && MaxRun <= Capacity &&
	Capacity <= (MaxRun == 1 ? DATA_ARRAY_MAX_SIZE : UINT16_MAX);

// Free blocks store links in the inactive payload. Only a free head has
// generation == 0 and mEnd == order + 1; interior slots have both fields zero.
template<unsigned Capacity, unsigned MaxRun = std::bit_floor(Capacity)>
	requires ValidDataArrayConfig<Capacity, MaxRun>
class DataArrayBuddy
{
	static_assert(Capacity <= UINT16_MAX);
	using Index = std::uint16_t;
	static constexpr Index None = UINT16_MAX;
	static constexpr unsigned MaxOrder = std::countr_zero(MaxRun);
	struct Link { Index prev, next; };
	std::array<Index, MaxOrder + 1> mHeads;
	// Keep the last single-slot release available for immediate reuse.
	// Flush it before any larger or fixed-position request needs coalescing.
	Index mSingle = None;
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

	void FlushSingle(auto& pool)
	{
		if (mSingle != None)
		{
			ReleaseBlock(pool, mSingle, 0);
			mSingle = None;
		}
	}

public:
	template<class T>
	static constexpr unsigned LinkStride = sizeof(T) < sizeof(Link) ? (sizeof(Link) + sizeof(T) - 1) / sizeof(T) : 0;

	// Exclusive end for a live head, order + 1 for a free head, zero elsewhere.
	std::array<Index, Capacity> mEnd;
	DataArrayKind mKind = DataArrayKind::Unknown;

	void Initialize(auto& pool, DataArrayKind kind)
	{
		mKind = kind;
		mSingle = None;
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
		if (mSingle != None)
		{
			if (count == 1)
			{
				const Index first = mSingle;
				mSingle = None;
				return first;
			}
			FlushSingle(pool);
		}
		const unsigned wanted = std::countr_zero(count);
		const unsigned fits = mOrders & (~0U << wanted);
		if (!fits)
			return Capacity;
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
		FlushSingle(pool);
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
		if (count == 1)
		{
			FlushSingle(pool);
			mSingle = static_cast<Index>(first);
			return;
		}
		if (count <= MaxRun && std::has_single_bit(count) && !(first & (count - 1)))
			ReleaseBlock(pool, first, std::countr_zero(count));
		else
			for (unsigned i = first; i < first + count; ++i)
				ReleaseBlock(pool, i, 0);
	}
};

enum class PoolTrimPolicy
{
	Original, // Traverse the historical allocation frontier.
	ScanOnly, // Skip tail holes while preserving every recycled slot.
	Compact   // Also discard the free tail below one quarter utilization by span.
};

template <typename T, unsigned Capacity = 1024, unsigned MaxRun = 1,
	PoolTrimPolicy Policy = PoolTrimPolicy::ScanOnly>
	requires ValidDataArrayConfig<Capacity, MaxRun>
class DataArray
{
	static constexpr bool Buddy = MaxRun > 1;

	friend class DataArrayBuddy<Capacity, MaxRun>;

	// std::allocator reserves a T array without constructing its elements.
	// Only allocated slots have a live T. A zero generation hides padding.
	T*						mBlock;
	unsigned int			mMaxUsedCount;
	unsigned int			mMaxSize;
	// Ordinary pool: free stack depth. Unused by buddy pools.
	unsigned int			mFreeCount;
	unsigned int			mSize;
	unsigned int			mNextKey;
	// Ordinary pools reserve index zero for Kind() and stack free slot indices after it.
public:
	using FreeStorage = std::conditional_t<Buddy,
		DataArrayBuddy<Capacity, MaxRun>,
		std::array<unsigned short, Capacity + 1>>;
private:
	FreeStorage				mFreeSlots;
	std::array<std::uint16_t, Capacity> mGeneration;

public:
	using value_type = T;

	unsigned PackedID(unsigned index) const noexcept
	{
		return (static_cast<unsigned>(mGeneration[index]) << DATA_ARRAY_KEY_SHIFT) | index;
	}

private:
	// The allocation frontier includes the LIFO free stack. Traversal only
	// needs the occupied prefix, including any tail reserved by a buddy run.
	unsigned mScanEnd = 0;

	void ExtendScanEnd(unsigned end)
	{
		if constexpr (Policy != PoolTrimPolicy::Original)
			mScanEnd = (std::max)(mScanEnd, end);
	}

	void TrimScanEnd(unsigned first)
	{
		mScanEnd = mSize ? first : 0;
		while (mScanEnd)
		{
			const auto slot = mScanEnd - 1;
			if (mGeneration[slot])
			{
				if constexpr (!Buddy)
					return;
				else if (mFreeSlots.mEnd[slot])
				{
					mScanEnd = mFreeSlots.mEnd[slot];
					return;
				}
			}
			--mScanEnd;
		}
	}

	void ReleaseTail(unsigned first, unsigned end)
	{
		if constexpr (Policy == PoolTrimPolicy::Original)
			return;
		if (end != mScanEnd)
			return;
		TrimScanEnd(first);
		if constexpr (Policy == PoolTrimPolicy::Compact)
		{
			if (4 * mScanEnd >= mMaxUsedCount)
				return;
			if constexpr (!Buddy)
			{
				// A reentrant constructor can still own an unpublished slot.
				if (mSize + mFreeCount != mMaxUsedCount)
					return;
				unsigned kept = 0;
				for (auto slot : FreeSlots())
					if (slot < mScanEnd)
						mFreeSlots[++kept] = slot;
				mFreeCount = kept;
			}
			mMaxUsedCount = mScanEnd;
		}
	}

	static constexpr unsigned StorageCount(unsigned capacity)
	{
		if constexpr (Buddy)
			return capacity * (1 + FreeStorage::template LinkStride<T>);
		return capacity;
	}

	T* ConstructItem(unsigned index)
	{
		// Preserve zero-before-construction, including on reuse.
		void* storage = mBlock + index;
		std::memset(storage, 0, sizeof(T));
		return std::construct_at(mBlock + index);
	}

public:
	unsigned Size() const noexcept { return mSize; }
	unsigned MaxSize() const noexcept { return mMaxSize; }
	unsigned AllocationEnd() const noexcept { return mMaxUsedCount; }
	unsigned NextKey() const noexcept { return mNextKey; }
	bool IsInitialized() const noexcept { return mBlock != nullptr; }

	// Single-slot access for owners of a valid index, including unpublished run members.
	T& operator[](unsigned slot) noexcept
	{
		TOD_ASSERT(slot < mMaxSize);
		return mBlock[slot];
	}

	const T& operator[](unsigned slot) const noexcept
	{
		TOD_ASSERT(slot < mMaxSize);
		return mBlock[slot];
	}

	// Standalone objects can also use board services. Check ownership before indexing.
	std::optional<unsigned> TryIndexOf(const T* item) const noexcept
	{
		const auto offset = reinterpret_cast<std::uintptr_t>(item) - reinterpret_cast<std::uintptr_t>(mBlock);
		if (offset >= sizeof(T) * mMaxSize || offset % sizeof(T))
			return std::nullopt;
		return static_cast<unsigned>(offset / sizeof(T));
	}

	unsigned PublishedCount() const noexcept requires Buddy
	{
		unsigned count = 0;
		for (unsigned i = 0; i < ScanEnd(); ++i)
			count += mGeneration[i] != 0;
		return count;
	}

	unsigned ScanEnd() const noexcept
	{
		if constexpr (Policy == PoolTrimPolicy::Original)
			return mMaxUsedCount;
		return mScanEnd;
	}

	DataArray()
	{
		mBlock = nullptr;
		mMaxUsedCount = 0U;
		mMaxSize = 0U;
		mFreeCount = 0U;
		mSize = 0U;
		mNextKey = 1U;
	}

	~DataArray()
	{
		DataArrayDispose();
	}

	DataArray(const DataArray&) = delete;
	DataArray& operator=(const DataArray&) = delete;

	void DataArrayInitialize(unsigned int theMaxSize, DataArrayKind theKind = DataArrayKind::Unknown)
	{
		TOD_ASSERT(mBlock == nullptr);
		if (!theMaxSize || theMaxSize > Capacity || (Buddy && theMaxSize != Capacity))
			throw std::length_error("Invalid DataArray capacity");

		mBlock = std::allocator<T>{}.allocate(StorageCount(theMaxSize));
		std::fill_n(mGeneration.begin(), theMaxSize, 0);
		if constexpr (Buddy)
			mFreeSlots.Initialize(*this, theKind);
		else
			mFreeSlots[0] = static_cast<unsigned short>(theKind);
		mMaxUsedCount = 0U;
		mMaxSize = theMaxSize;
		mFreeCount = 0U;
		mSize = 0U;
		mNextKey = 1001U;
	}

	DataArrayKind Kind() const noexcept
	{
		if (!mBlock)
			return DataArrayKind::Unknown;
		if constexpr (Buddy)
			return mFreeSlots.mKind;
		else
			return static_cast<DataArrayKind>(mFreeSlots[0]);
	}

	unsigned int LegacyFreeHead() const noexcept requires (!Buddy)
	{
		return mFreeCount ? mFreeSlots[mFreeCount] : mMaxUsedCount;
	}

	std::span<const unsigned short> FreeSlots() const noexcept requires (!Buddy)
	{
		return mFreeCount ? std::span<const unsigned short>(mFreeSlots.data() + 1, mFreeCount)
			: std::span<const unsigned short>();
	}

	void DataArrayDispose()
	{
		if (mBlock != nullptr)
		{
			DataArrayFreeAll();
			std::allocator<T>{}.deallocate(mBlock, StorageCount(mMaxSize));
			mBlock = nullptr;
			mMaxUsedCount = 0U;
			mMaxSize = 0U;
			mFreeCount = 0U;
			mSize = 0U;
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
		TOD_ASSERT(anIndex < mMaxSize);
		return anIndex;
	}

	void DataArrayFree(T* theItem) requires (!Buddy)
	{
		const unsigned int anIndex = DataArrayIndexOf(theItem);
		TOD_ASSERT(DataArrayGet(PackedID(anIndex)) == theItem,
			"Failed: DataArrayFree(%p) in %llu", static_cast<void*>(theItem),
			static_cast<unsigned long long>(Kind()));
		std::destroy_at(theItem);
		mGeneration[anIndex] = 0;
		mFreeSlots[++mFreeCount] = static_cast<unsigned short>(anIndex);
		mSize--;
		ReleaseTail(anIndex, anIndex + 1);
	}

	void DataArrayFreeAll()
	{
		for (unsigned int i = 0; i < ScanEnd(); ++i)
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

		mFreeCount = 0U;
		mMaxUsedCount = 0U;
		mScanEnd = 0;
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

	// Read a live, strictly increasing index. A callback can delete its slot
	// or insert earlier slots, so only resume by position if it still matches.
	template<class Index, class Visitor>
	void ForEachIndexed(const Index& slots, Visitor&& visit)
	{
		unsigned pos = 0;
		while (pos < slots.size())
		{
			const unsigned slot = slots[pos];
			TOD_ASSERT(slot < mMaxSize && mGeneration[slot]);
			visit(slot, mBlock[slot]);
			if (pos < slots.size() && slots[pos] == slot)
				++pos;
			else
				pos = static_cast<unsigned>(std::upper_bound(slots.begin(), slots.end(), slot) - slots.begin());
		}
	}

	// Borrow an ordered list of allocated slot numbers. Keep the list and its
	// slots valid throughout traversal. Dead objects are visible until freed.
	template<std::ranges::viewable_range Slots = std::span<const std::uint16_t>>
		requires std::same_as<std::ranges::range_value_t<Slots>, std::uint16_t>
	[[nodiscard]] auto Indexed(Slots&& slots)
	{
		return std::views::transform(std::forward<Slots>(slots), [this](std::uint16_t slot) -> T& {
			TOD_ASSERT(slot < mMaxSize && mGeneration[slot]);
			return mBlock[slot];
		});
	}

	template<std::ranges::viewable_range Slots = std::span<const std::uint16_t>>
		requires std::same_as<std::ranges::range_value_t<Slots>, std::uint16_t>
	[[nodiscard]] auto Indexed(Slots&& slots) const
	{
		return std::views::transform(std::forward<Slots>(slots), [this](std::uint16_t slot) -> const T& {
			TOD_ASSERT(slot < mMaxSize && mGeneration[slot]);
			return mBlock[slot];
		});
	}

	// The cursor belongs to the caller. Recheck the high-water mark after
	// each visit so allocations later in this pass remain visible.
	bool IterateNext(unsigned& cursor, T*& item)
	{
		while (cursor < ScanEnd())
		{
			const unsigned index = cursor++;
			if (mGeneration[index])
			{
				item = &mBlock[index];
				return true;
			}
		}
		return false;
	}

	bool IterateLive(unsigned& cursor, T*& item)
	{
		while (IterateNext(cursor, item))
			if (!item->mDead)
				return true;
		item = reinterpret_cast<T*>(-1);
		return false;
	}

	T* DataArrayAlloc() requires (!Buddy)
	{
		// TOD_ASSERT 在 Release 下编译为空；满员时若继续分配会越过
		// mMaxSize 写越界（堆损坏）。原版 1073 在动画满 1024 时通过删除
		// 部分僵尸动画避免走到这里；本复刻当前没有会触达该状态的调用方
		// （僵尸生成被 AddZombieInRow 的 1023 上限挡住），这里改为干净
		// 返回空指针 + 一次性日志，把潜在堆损坏变成确定性的可查事件。
		if (mMaxUsedCount == mMaxSize && mFreeCount == 0)
		{
			TodTrace("DataArrayAlloc full: %llu (size=%u)\n",
				static_cast<unsigned long long>(Kind()), mSize);
			return nullptr;
		}
		const bool aFromUnusedTail = mFreeCount == 0;
		const unsigned int aNext = aFromUnusedTail ? mMaxUsedCount++ : mFreeSlots[mFreeCount--];

		T* aValue;
		try
		{
			aValue = ConstructItem(aNext);
		}
		catch (...)
		{
			// Keep the successful path's reserve-before-constructor ordering.
			// If the constructor allocated another item in this same pool,
			// retain that item and its key; return only our failed reservation.
			if (aFromUnusedTail && mMaxUsedCount == aNext + 1U &&
				mFreeCount == 0)
			{
				mMaxUsedCount = aNext;
			}
			else
			{
				mFreeSlots[++mFreeCount] = static_cast<unsigned short>(aNext);
			}
			throw;
		}
		mGeneration[aNext] = NextGeneration();
		ExtendScanEnd(aNext + 1);
		mSize++;
		return aValue;
	}

	// The owner already has the run head and logical length. Reserved padding is excluded.
	std::span<T> RunAt(unsigned first, unsigned count) requires Buddy
	{
		TOD_ASSERT(first < mMaxSize && mGeneration[first] && first + count <= mFreeSlots.mEnd[first]);
		return {mBlock + first, count};
	}

	// Only a current head ID may resolve the complete allocation.
	std::span<T> DataArrayRun(unsigned id) requires Buddy
	{
		const unsigned first = id & DATA_ARRAY_INDEX_MASK;
		if (!DataArrayTryToGet(id) || !mFreeSlots.mEnd[first])
			return {};
		return {mBlock + first, mFreeSlots.mEnd[first] - first};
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
	unsigned int DataArrayAllocContiguous(unsigned int count, unsigned published = 1) requires Buddy
	{
		if (!published || published > count || !std::has_single_bit(count) || count > MaxRun || count > mMaxSize - mSize)
			return 0;
		const unsigned first = mFreeSlots.template Take<ReserveLastBlock>(*this, count);
		if (first == mMaxSize)
			return 0;

		return ConstructRun(first, count, 0, published);
	}

	// Restore an exact slot ID without consuming the next runtime generation.
	// A run may not claim any slot already owned by another head.
	T* DataArrayRestoreContiguous(unsigned int id, unsigned int count, unsigned published = 1) requires Buddy
	{
		const unsigned int first = id & DATA_ARRAY_INDEX_MASK;
		if (!(id & DATA_ARRAY_KEY_MASK) || !published || published > count || count > MaxRun || first >= mMaxSize || count > mMaxSize - first)
			return nullptr;
		if (!mFreeSlots.Restore(*this, first, count))
			return nullptr;
		ConstructRun(first, count, static_cast<unsigned short>(id >> DATA_ARRAY_KEY_SHIFT), published);
		return &mBlock[first];
	}

	bool DataArrayFreeContiguous(unsigned int id) requires Buddy
	{
		const unsigned int first = id & DATA_ARRAY_INDEX_MASK;
		if (!DataArrayTryToGet(id) || !mFreeSlots.mEnd[first])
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
		if (first % capacity || first + capacity > mMaxUsedCount)
			return false;
		for (unsigned i = first; i < first + published; ++i)
			if (mGeneration[i] != mGeneration[first] || mFreeSlots.mEnd[i] != i + 1)
				return false;

		if (capacity > published)
		{
			if (!DataArrayRestoreContiguous(id + published, capacity - published))
				return false;
			mGeneration[first + published] = 0;
		}
		mFreeSlots.mEnd[first] = static_cast<unsigned short>(first + capacity);
		for (unsigned i = first + 1; i < first + capacity; ++i)
			mFreeSlots.mEnd[i] = 0;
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
			mFreeSlots.mEnd[first + used] = static_cast<unsigned short>(first + used + 1);
			++used;
		}
		const unsigned tail = static_cast<unsigned>(slots.size()) - used;
		if (tail)
		{
			for (unsigned i = used; i < slots.size(); ++i)
				std::destroy_at(slots.data() + i);
			mFreeSlots.Release(*this, first + used, tail);
			mSize -= tail;
			ReleaseTail(first + used, first + static_cast<unsigned>(slots.size()));
		}
	}

private:
	unsigned int ConstructRun(unsigned int first, unsigned int count, unsigned short generation, unsigned published) requires Buddy
	{
		const unsigned int end = first + count;
		const unsigned int previousUsed = mMaxUsedCount;
		if (end > mMaxUsedCount)
			mMaxUsedCount = end;
		mSize += count;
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
			mFreeSlots.Release(*this, first, end - first);
			mSize -= count;
			if (end > previousUsed && mMaxUsedCount == end)
				mMaxUsedCount = previousUsed;
			throw;
		}
		ExtendScanEnd(end);
		mFreeSlots.mEnd[first] = static_cast<unsigned short>(end);
		mGeneration[first] = generation ? generation : NextGeneration();
		for (unsigned i = 1; i < published; ++i)
			mGeneration[first + i] = mGeneration[first];
		return PackedID(first);
	}

	unsigned short NextGeneration() noexcept
	{
		const auto generation = static_cast<unsigned short>(mNextKey++);
		if (mNextKey == DATA_ARRAY_MAX_SIZE)
			mNextKey = 1U;
		return generation;
	}

	void DestroyRun(unsigned int first) requires Buddy
	{
		const unsigned int end = mFreeSlots.mEnd[first];
		mGeneration[first] = 0;
		mFreeSlots.mEnd[first] = 0;
		for (unsigned int i = end; i > first;)
		{
			mGeneration[--i] = 0;
			std::destroy_at(mBlock + i);
		}
		mFreeSlots.Release(*this, first, end - first);
		mSize -= end - first;
		ReleaseTail(first, end);
	}

public:
	void RestoreNextKey(unsigned nextKey)
	{
		TOD_ASSERT(nextKey && nextKey <= UINT16_MAX);
		mNextKey = nextKey;
	}

	void BeginLoad(unsigned used, unsigned nextKey)
	{
		TOD_ASSERT(used <= mMaxSize);
		DataArrayFreeAll();
		mMaxUsedCount = used;
		RestoreNextKey(nextKey);
	}

	void RestoreFreeSlots(const void* bytes, unsigned count) requires (!Buddy)
	{
		TOD_ASSERT(count <= mMaxUsedCount);
		mFreeCount = count;
		if (count)
			std::memcpy(mFreeSlots.data() + 1, bytes, count * sizeof(unsigned short));
	}

	// The save reader validates the complete legacy chain before staging slots.
	template<class ReadNext>
	void DataArrayRestoreFreeStack(unsigned int theHead, ReadNext readNext) requires (!Buddy)
	{
		mFreeCount = mMaxUsedCount - mSize;
		for (unsigned int i = mFreeCount; i > 0; --i)
		{
			mFreeSlots[i] = static_cast<unsigned short>(theHead);
			theHead = readNext(theHead);
		}
	}

	// Rebuild one slot while reading dat/dat64. Constructors establish a real
	// T lifetime; layout readers then overwrite the serialized fields exactly
	// as before. Inactive slots have no live object.
	T* DataArrayPrepareItemForLoad(unsigned int theIndex, unsigned int theID) requires (!Buddy)
	{
		TOD_ASSERT(theIndex < mMaxSize);
		if (mGeneration[theIndex] != 0)
		{
			std::destroy_at(mBlock + theIndex);
			--mSize;
		}
		// A valid ID must never advertise an object whose constructor failed.
		mGeneration[theIndex] = 0;
		if (theIndex + 1 == mScanEnd)
			TrimScanEnd(theIndex);
		if (!(theID & DATA_ARRAY_KEY_MASK))
			return nullptr;
		T* aValue = ConstructItem(theIndex);
		++mSize;
		mGeneration[theIndex] = static_cast<unsigned short>(theID >> DATA_ARRAY_KEY_SHIFT);
		ExtendScanEnd(theIndex + 1);
		return aValue;
	}

	// Reconstruct metadata from constructed slots for a staged write or an
	// interrupted load. Successful reads retain the serialized stack order.
	void DataArrayRebuildFreeStack() noexcept requires (!Buddy)
	{
		mFreeCount = 0;
		mSize = 0U;
		for (unsigned int i = mMaxUsedCount; i-- > 0U;)
		{
			if (mGeneration[i] != 0)
				++mSize;
			else
			{
				mFreeSlots[++mFreeCount] = static_cast<unsigned short>(i);
			}
		}
	}

	void DataArrayRepairAfterFailedLoad() noexcept requires (!Buddy)
	{
		DataArrayRebuildFreeStack();
	}

	T* DataArrayTryToGet(unsigned int theId)
	{
		if (!(theId & DATA_ARRAY_KEY_MASK) || (theId & DATA_ARRAY_INDEX_MASK) >= mMaxSize)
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

