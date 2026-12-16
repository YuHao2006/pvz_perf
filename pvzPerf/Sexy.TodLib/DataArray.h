#pragma once
#include <algorithm>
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
#include "TodDebug.h"
#include "TodCommon.h"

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
	Coins = 4,
	LawnMowers = 5,
	GridItems = 6,
	ParticleClusters = 7,
	ParticleEmitters = 8,
	Particles = 9,
	Reanimations = 10,
	Attachments = 11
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

	static Link Read(const auto& slot)
	{
		Link link;
		std::memcpy(&link, slot.mStorage.data(), sizeof(link));
		return link;
	}

	static void Write(auto& slot, Link link)
	{
		static_assert(sizeof(slot.mStorage) >= sizeof(link));
		std::memcpy(slot.mStorage.data(), &link, sizeof(link));
	}

	void Add(auto* slots, unsigned order, Index first)
	{
		const Index head = mHeads[order];
		slots[first].mEnd = static_cast<Index>(order + 1);
		Write(slots[first], {None, head});
		if (head != None)
			Write(slots[head], {first, Read(slots[head]).next});
		mHeads[order] = first;
		mOrders |= 1U << order;
	}

	void Remove(auto* slots, unsigned order, Index first)
	{
		const auto [prev, next] = Read(slots[first]);
		if (prev != None)
			Write(slots[prev], {Read(slots[prev]).prev, next});
		else
			mHeads[order] = next;
		if (next != None)
			Write(slots[next], {prev, Read(slots[next]).next});
		if (mHeads[order] == None)
			mOrders &= ~(1U << order);
		slots[first].mEnd = 0;
	}

	static bool Free(const auto& slot, unsigned order)
	{
		return !slot.mGeneration && slot.mEnd == order + 1;
	}

	void ReleaseBlock(auto* slots, unsigned first, unsigned order)
	{
		while (order < MaxOrder)
		{
			const unsigned partner = first ^ (1U << order);
			if constexpr (Capacity % MaxRun != 0)
			{
				if (partner >= Capacity)
					break;
			}
			if (!Free(slots[partner], order))
				break;
			Remove(slots, order, static_cast<Index>(partner));
			first = std::min(first, partner);
			++order;
		}
		Add(slots, order, static_cast<Index>(first));
	}

	void FlushSingle(auto* slots)
	{
		if (mSingle != None)
		{
			ReleaseBlock(slots, mSingle, 0);
			mSingle = None;
		}
	}

public:
	DataArrayKind mKind = DataArrayKind::Unknown;

	void Initialize(auto* slots, DataArrayKind kind)
	{
		mKind = kind;
		mSingle = None;
		mOrders = 0;
		mHeads.fill(None);
		// Split the partial tail into aligned blocks, keeping every slot usable.
		unsigned end = Capacity;
		while (end % MaxRun)
		{
			const unsigned order = std::countr_zero(end);
			end -= 1U << order;
			Add(slots, order, static_cast<Index>(end));
		}
		for (; end; end -= MaxRun)
			Add(slots, MaxOrder, static_cast<Index>(end - MaxRun));
	}

	unsigned Take(auto* slots, unsigned count)
	{
		if (mSingle != None)
		{
			if (count == 1)
			{
				const Index first = mSingle;
				mSingle = None;
				return first;
			}
			FlushSingle(slots);
		}
		const unsigned wanted = std::countr_zero(count);
		const unsigned fits = mOrders & (~0U << wanted);
		if (!fits)
			return Capacity;
		unsigned order = std::countr_zero(fits);
		const Index first = mHeads[order];
		Remove(slots, order, first);
		while (order > wanted)
		{
			--order;
			Add(slots, order, static_cast<Index>(first + (1U << order)));
		}
		return first;
	}

	// An older save may span several unaligned blocks. Claim exact slots,
	// returning any already claimed prefix on overlap.
	bool Restore(auto* slots, unsigned first, unsigned count)
	{
		FlushSingle(slots);
		for (unsigned i = first; i < first + count; ++i)
		{
			unsigned order = 0;
			while (order <= MaxOrder && !Free(slots[(i >> order) << order], order))
				++order;
			if (order > MaxOrder)
			{
				Release(slots, first, i - first);
				return false;
			}
			Remove(slots, order, static_cast<Index>((i >> order) << order));
			while (order)
			{
				--order;
				Add(slots, order, static_cast<Index>(((i >> order) ^ 1U) << order));
			}
		}
		return true;
	}

	void Release(auto* slots, unsigned first, unsigned count)
	{
		if (count == 1)
		{
			FlushSingle(slots);
			mSingle = static_cast<Index>(first);
			return;
		}
		if (count <= MaxRun && std::has_single_bit(count) && !(first & (count - 1)))
			ReleaseBlock(slots, first, std::countr_zero(count));
		else
			for (unsigned i = first; i < first + count; ++i)
				ReleaseBlock(slots, i, 0);
	}
};

template <typename T, unsigned Capacity = 1024, unsigned MaxRun = 1>
	requires ValidDataArrayConfig<Capacity, MaxRun>
class DataArray
{
	static constexpr bool Buddy = MaxRun > 1;

public:
	// Keep the official slot stride (T followed by four metadata bytes), while
	// giving the slot itself a real lifetime. The byte storage is active for a
	// free slot; T is constructed only while the slot is allocated.
	class DataArrayItem
	{
	public:
		using Storage = std::array<std::byte, Buddy ? std::max(sizeof(T), sizeof(unsigned int)) : sizeof(T)>;
		union
		{
			T					mItem;
			Storage				mStorage;
		};
		// Live head: exclusive end. Free head: order + 1. Ordinary pools ignore this field.
		alignas(unsigned int) unsigned short mEnd;
		unsigned short			mGeneration;

		static_assert(sizeof(unsigned short) == 2 && sizeof(unsigned int) == 4);

		constexpr unsigned int PackedID(unsigned int index) const noexcept
		{
			return (static_cast<unsigned int>(mGeneration) << DATA_ARRAY_KEY_SHIFT) | index;
		}

		DataArrayItem() noexcept : mGeneration(0)
		{
			if constexpr (Buddy)
				mEnd = 0;
			// Default-initialize byte storage without clearing the whole pool.
			// A slot is zeroed only when it is actually allocated, matching 1073.
			::new (static_cast<void*>(std::addressof(mStorage))) Storage;
		}
		~DataArrayItem() {}

		DataArrayItem(const DataArrayItem&) = delete;
		DataArrayItem& operator=(const DataArrayItem&) = delete;

		T& ConstructItem()
		{
			std::memset(mStorage.data(), 0, mStorage.size());
			try
			{
				return *std::construct_at(std::addressof(mItem));
			}
			catch (...)
			{
				// T's failed constructor has already destroyed its completed
				// members. Restore byte-storage lifetime, never destroy T again.
				::new (static_cast<void*>(std::addressof(mStorage))) Storage;
				throw;
			}
		}

		void DestroyItem()
		{
			std::destroy_at(std::addressof(mItem));
			// Begin the lifetime of the inactive byte member without clearing it.
			// DataArrayAlloc performs the same zero-before-constructor operation as
			// 1073 when this slot is reused.
			::new (static_cast<void*>(std::addressof(mStorage))) Storage;
		}
	};

public:
	DataArrayItem*			mBlock;
	unsigned int			mMaxUsedCount;
	unsigned int			mMaxSize;
	// Ordinary pool: free stack depth. Unused by buddy pools.
	unsigned int			mFreeCount;
	unsigned int			mSize;
	unsigned int			mNextKey;
	// Ordinary pools reserve index zero for Kind() and stack free slot indices after it.
	using FreeStorage = std::conditional_t<Buddy,
		DataArrayBuddy<Capacity, MaxRun>,
		std::array<unsigned short, Capacity + 1>>;
	FreeStorage				mFreeSlots;

public:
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

		mBlock = new DataArrayItem[theMaxSize];
		if constexpr (Buddy)
			mFreeSlots.Initialize(mBlock, theKind);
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
			delete[] mBlock;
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
		TOD_ASSERT(anOffset % sizeof(DataArrayItem) == 0U);
		const unsigned int anIndex =
			static_cast<unsigned int>(anOffset / sizeof(DataArrayItem));
		TOD_ASSERT(anIndex < mMaxSize);
		return anIndex;
	}

	void DataArrayFree(T* theItem) requires (!Buddy)
	{
		const unsigned int anIndex = DataArrayIndexOf(theItem);
		DataArrayItem& aItem = mBlock[anIndex];
		TOD_ASSERT(DataArrayGet(aItem.PackedID(anIndex)) == theItem,
			"Failed: DataArrayFree(%p) in %llu", static_cast<void*>(theItem),
			static_cast<unsigned long long>(Kind()));
		aItem.DestroyItem();
		aItem.mGeneration = 0;
		mFreeSlots[++mFreeCount] = static_cast<unsigned short>(anIndex);
		mSize--;
	}

	void DataArrayFreeAll()
	{
		for (unsigned int i = 0; i < mMaxUsedCount; ++i)
		{
			DataArrayItem& aItem = mBlock[i];
			if (aItem.mGeneration == 0)
				continue;
			if constexpr (Buddy)
				DestroyRun(i);
			else
			{
				aItem.DestroyItem();
				aItem.mGeneration = 0;
			}
		}

		mFreeCount = 0U;
		mMaxUsedCount = 0U;
		mSize = 0U;
	}

	inline unsigned int DataArrayGetID(T* theItem)
	{
		const unsigned int anIndex = DataArrayIndexOf(theItem);
		DataArrayItem& aItem = mBlock[anIndex];
		TOD_ASSERT(DataArrayGet(aItem.PackedID(anIndex)) == theItem,
			"Failed: DataArrayGetID(%p) for %llu", static_cast<void*>(theItem),
			static_cast<unsigned long long>(Kind()));
		return aItem.PackedID(anIndex);
	}

	bool IterateNext(T*& theItem)
	{
		DataArrayItem* aSlot = theItem == nullptr
			? mBlock
			: std::launder(reinterpret_cast<DataArrayItem*>(theItem)) + 1;
		DataArrayItem* const anEnd = mBlock + mMaxUsedCount;
		while (aSlot < anEnd)
		{
			if (aSlot->mGeneration != 0)
			{
				theItem = std::addressof(aSlot->mItem);
				return true;
			}
			++aSlot;
		}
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

		DataArrayItem& aNewItem = mBlock[aNext];
		T* aValue;
		try
		{
			aValue = std::addressof(aNewItem.ConstructItem());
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
		aNewItem.mGeneration = NextGeneration();
		mSize++;
		return aValue;
	}

	// Compact reference for the sole owner. External references use the
	// generation-checked ID. Zero also represents an empty owner after load.
	class RunHandle
	{
		friend class DataArray;
		unsigned short mSlotPlusOne = 0;
	};

	RunHandle DataArrayRunHandle(unsigned id) requires Buddy
	{
		RunHandle handle;
		if (DataArrayTryToGet(id) && mBlock[id & DATA_ARRAY_INDEX_MASK].mEnd)
			handle.mSlotPlusOne = static_cast<unsigned short>((id & DATA_ARRAY_INDEX_MASK) + 1);
		return handle;
	}

	// The span covers slots, not T objects: each slot includes its metadata.
	std::span<DataArrayItem> DataArrayRun(RunHandle handle) const requires Buddy
	{
		if (!handle.mSlotPlusOne)
			return {};
		const unsigned first = handle.mSlotPlusOne - 1;
		if (first >= mMaxSize || !mBlock[first].mGeneration || !mBlock[first].mEnd)
			return {};
		return {mBlock + first, mBlock[first].mEnd - first};
	}

	std::span<DataArrayItem> DataArrayRun(unsigned id) requires Buddy
	{
		return DataArrayRun(DataArrayRunHandle(id));
	}

	void DataArrayFreeContiguous(RunHandle& handle) requires Buddy
	{
		if (handle.mSlotPlusOne)
		{
			const unsigned first = handle.mSlotPlusOne - 1;
			handle = {};
			if (first < mMaxSize && mBlock[first].mGeneration && mBlock[first].mEnd)
				DestroyRun(first);
		}
	}

	// A head already resolved by the owner can walk its slots without
	// looking up a global pool. The caller bounds the index by its live count.
	static T& DataArrayRunItem(T& head, unsigned index) requires Buddy
	{
		auto* slots = std::launder(reinterpret_cast<DataArrayItem*>(std::addressof(head)));
		return slots[index].mItem;
	}

	static const T& DataArrayRunItem(const T& head, unsigned index) requires Buddy
	{
		const auto* slots = std::launder(reinterpret_cast<const DataArrayItem*>(std::addressof(head)));
		return slots[index].mItem;
	}

	// Published members share the head generation but retain distinct IDs.
	// Only the head owns the allocation. Padding slots remain invisible.
	unsigned int DataArrayAllocContiguous(unsigned int count, unsigned published = 1) requires Buddy
	{
		if (!published || published > count || !std::has_single_bit(count) || count > MaxRun || count > mMaxSize - mSize)
			return 0;
		const unsigned first = mFreeSlots.Take(mBlock, count);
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
		if (!mFreeSlots.Restore(mBlock, first, count))
			return nullptr;
		ConstructRun(first, count, static_cast<unsigned short>(id >> DATA_ARRAY_KEY_SHIFT), published);
		return &mBlock[first].mItem;
	}

	bool DataArrayFreeContiguous(unsigned int id) requires Buddy
	{
		const unsigned int first = id & DATA_ARRAY_INDEX_MASK;
		if (!DataArrayTryToGet(id) || !mBlock[first].mEnd)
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
			if (mBlock[i].mGeneration != mBlock[first].mGeneration || mBlock[i].mEnd != i + 1)
				return false;

		if (capacity > published)
		{
			if (!DataArrayRestoreContiguous(id + published, capacity - published))
				return false;
			mBlock[first + published].mGeneration = 0;
		}
		mBlock[first].mEnd = static_cast<unsigned short>(first + capacity);
		for (unsigned i = first + 1; i < first + capacity; ++i)
			mBlock[i].mEnd = 0;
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
		while (used < slots.size() && slots[used].mGeneration)
		{
			slots[used].mEnd = static_cast<unsigned short>(first + used + 1);
			++used;
		}
		const unsigned tail = static_cast<unsigned>(slots.size()) - used;
		if (tail)
		{
			for (unsigned i = used; i < slots.size(); ++i)
				slots[i].DestroyItem();
			mFreeSlots.Release(mBlock, first + used, tail);
			mSize -= tail;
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
				mBlock[next].ConstructItem();
		}
		catch (...)
		{
			while (next > first)
				mBlock[--next].DestroyItem();
			mFreeSlots.Release(mBlock, first, end - first);
			mSize -= count;
			if (end > previousUsed && mMaxUsedCount == end)
				mMaxUsedCount = previousUsed;
			throw;
		}
		auto& head = mBlock[first];
		head.mEnd = static_cast<unsigned short>(end);
		head.mGeneration = generation ? generation : NextGeneration();
		for (unsigned i = 1; i < published; ++i)
			mBlock[first + i].mGeneration = head.mGeneration;
		return head.PackedID(first);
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
		auto& head = mBlock[first];
		const unsigned int end = head.mEnd;
		head.mGeneration = 0;
		head.mEnd = 0;
		for (unsigned int i = end; i > first;)
		{
			auto& slot = mBlock[--i];
			slot.mGeneration = 0;
			slot.DestroyItem();
		}
		mFreeSlots.Release(mBlock, first, end - first);
		mSize -= end - first;
	}

public:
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
	// as before. Inactive slots keep byte storage active, so stale pointers
	// from another process can never reach a destructor.
	T* DataArrayPrepareItemForLoad(unsigned int theIndex, unsigned int theID) requires (!Buddy)
	{
		TOD_ASSERT(theIndex < mMaxSize);
		DataArrayItem& aItem = mBlock[theIndex];
		if (aItem.mGeneration != 0)
			aItem.DestroyItem();
		// A valid ID must never advertise an object whose constructor failed.
		aItem.mGeneration = 0;
		if (!(theID & DATA_ARRAY_KEY_MASK))
			return nullptr;
		T* aValue = std::addressof(aItem.ConstructItem());
		aItem.mGeneration = static_cast<unsigned short>(theID >> DATA_ARRAY_KEY_SHIFT);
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
			DataArrayItem& aItem = mBlock[i];
			if (aItem.mGeneration != 0)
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

		DataArrayItem& aBlock = mBlock[theId & DATA_ARRAY_INDEX_MASK];
		return aBlock.mGeneration == (theId >> DATA_ARRAY_KEY_SHIFT)
			? std::addressof(aBlock.mItem) : nullptr;
	}

	T* DataArrayGet(unsigned int theId)
	{
		TOD_ASSERT(DataArrayTryToGet(theId) != nullptr,
			"Failed: DataArrayGet(0x%x) for %llu", theId,
			static_cast<unsigned long long>(Kind()));
		return std::addressof(mBlock[theId & DATA_ARRAY_INDEX_MASK].mItem);
	}
};

