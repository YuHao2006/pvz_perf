#include "Sexy.TodLib/MemoryPool.h"
#include "Sexy.TodLib/ObjectPool.h"
#include "GameConstants.h"
#include "Lawn/System/PlayerInfo.h"
#include "Sexy.TodLib/OrderedSlotIndex.h"
#include "Sexy.TodLib/DataArray.h"
#include "Sexy.TodLib/BuddyPool.h"

#include <bit>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

namespace
{
void Require(bool condition)
{
	if (!condition)
		std::abort();
}

struct Item
{
	int value = 17;
};

struct ByteItem
{
	char value;
};

struct ForwardedItem
{
	int& owner;
	std::unique_ptr<int> payload;

	ForwardedItem(int& owner, std::unique_ptr<int>&& payload)
		: owner(owner), payload(std::move(payload))
	{
		if (!this->payload)
			throw std::runtime_error("missing payload");
	}
};

template<class... Args>
concept CanAllocateForwarded = requires(DataArray<ForwardedItem, 1>& pool, Args&&... args)
{
	pool.DataArrayAlloc(std::forward<Args>(args)...);
};
static_assert(CanAllocateForwarded<int&, std::unique_ptr<int>>);
static_assert(!CanAllocateForwarded<>);
static_assert(!CanAllocateForwarded<int, std::unique_ptr<int>>);
static_assert(!CanAllocateForwarded<int&, std::unique_ptr<int>&>);

void CheckForwardedConstruction()
{
	DataArray<ForwardedItem, 1> pool;
	pool.DataArrayInitialize();
	int owner = 0;
	auto payload = std::make_unique<int>(42);
	const auto first = pool.DataArrayAlloc(owner, std::move(payload));
	Require(first && !payload && &pool[0].owner == &owner && *pool[0].payload == 42);
	auto next = std::make_unique<int>(7);
	Require(!pool.DataArrayAlloc(owner, std::move(next)) && next);
	Require(pool.DataArrayFree(first));
	const auto key = pool.NextKey();
	try
	{
		pool.DataArrayAlloc(owner, std::unique_ptr<int>{});
		std::abort();
	}
	catch (const std::runtime_error&)
	{
		Require(!pool.Size() && pool.NextKey() == key && pool.FreeSlots().size() == 1);
	}
	const auto second = pool.DataArrayAlloc(owner, std::move(next));
	Require(second && second != first && *pool[0].payload == 7);
}

struct ThrowingItem
{
	ThrowingItem() { throw std::runtime_error("constructor"); }
};

struct ReentrantItem
{
	static inline DataArray<ReentrantItem, 3>* sPool = nullptr;
	static inline bool sFailAfterAllocating = false;

	ReentrantItem()
	{
		if (sFailAfterAllocating)
		{
			sFailAfterAllocating = false;
			Require(sPool->DataArrayAlloc() != 0);
			throw std::runtime_error("constructor after reentrant allocation");
		}
	}
};

struct RunItem
{
	static inline int live = 0;
	static inline int failAt = -1;
	RunItem()
	{
		if (live == failAt)
			throw std::runtime_error("partial run");
		++live;
	}
	~RunItem() { --live; }
};

void CheckMemoryPool()
{
	MemoryPool<RunItem, 128, 5> pool;
	RunItem::failAt = 3;
	try
	{
		pool.Alloc(5);
		std::abort();
	}
	catch (const std::runtime_error&)
	{
		Require(RunItem::live == 0);
	}
	RunItem::failAt = -1;
	auto* first = pool.Alloc(5);
	pool.Free(first, 5);
	auto* single = pool.Alloc();
	Require(single != first);
	Require(pool.Alloc(5) == first);
	pool.Free(first, 5);
	pool.Free(single);
	Require(!RunItem::live);

	struct alignas(64) Aligned { int value = 7; };
	MemoryPool<Aligned> aligned;
	std::array<Aligned*, 129> items;
	for (auto& item : items)
	{
		item = aligned.Alloc();
		Require(reinterpret_cast<std::uintptr_t>(item) % alignof(Aligned) == 0);
		item->value = 11;
	}
	Require(items[127] == items[0] + 127);
	aligned.Free(items[0]);
	auto* reused = aligned.Alloc();
	Require(reused == items[0] && reused->value == 7);
	for (auto* item : items)
		aligned.Free(item);
}

void CheckDeferredCoalescing()
{
	BuddyPool<Item, 32, 8> pool;
	pool.DataArrayInitialize();
	const unsigned a = pool.DataArrayAlloc<true>(3, 3);
	const unsigned b = pool.DataArrayAlloc<true>(2);
	const unsigned gold = pool.DataArrayAlloc<true>(5);
	Require(a && b && (gold & DATA_ARRAY_INDEX_MASK) == 24);
	Require(pool.DataArrayFree(a) && pool.DataArrayFree(b) && pool.DataArrayFree(gold));
	Require(!pool.DataArrayTryToGet(a + 2));

	// Restore across two recently released runs, then recover the whole pool.
	const unsigned restored = (100U << 16) | 3;
	Require(pool.DataArrayRestoreContiguous(restored, 2));
	Require(!pool.DataArrayRestoreContiguous(restored + 1, 1));
	Require(pool.DataArrayFree(restored));
	for (unsigned i = 0; i < 4; ++i)
		Require(pool.DataArrayAlloc(8));
	pool.DataArrayFreeAll();

	// Smaller runs must leave one full block available for gold magnets.
	for (unsigned i = 0; i < 24; ++i)
		Require(pool.DataArrayAlloc<true>(1));
	Require(!pool.DataArrayAlloc<true>(1));
	const unsigned last = pool.DataArrayAlloc<true>(5);
	Require(last && (last & DATA_ARRAY_INDEX_MASK) == 24);
	Require(pool.DataArrayFree(last));
	Require(!pool.DataArrayAlloc<true>(1));
	Require(pool.DataArrayAlloc<true>(5));
}

void CheckLastBuddySlot()
{
	auto pool = std::make_unique<BuddyPool<RunItem, 65536, 128>>();
	pool->DataArrayInitialize();
	const unsigned last = 0xffffffffu;
	Require(pool->DataArrayRestoreContiguous(last, 1) != nullptr);
	Require(pool->DataArrayRun(last).size() == 1);
	Require(pool->DataArrayFree(last));
	const unsigned reused = pool->DataArrayAlloc();
	Require((reused & DATA_ARRAY_INDEX_MASK) == 65535 && reused != last);
	Require(pool->DataArrayFree(reused));
	for (unsigned i = 0; i < 512; ++i)
	{
		const unsigned head = pool->DataArrayAlloc(128);
		Require(head && pool->DataArrayRun(head).size() == 128);
	}
	Require(pool->Size() == 65536 && !pool->DataArrayAlloc());
	pool->DataArrayFreeAll();
	Require(!RunItem::live);
}

void CheckTrackPoolCapacity()
{
	using TrackPool = BuddyPool<RunItem, 25536, 128>;
	TrackPool pool;
	pool.DataArrayInitialize();
	const unsigned anchor = pool.DataArrayAlloc(30);
	const unsigned old = pool.DataArrayAlloc(30);
	Require(anchor && old && pool.Size() == 64);
	Require(pool.DataArrayFree(old));
	for (unsigned i = 1; i <= 65535; ++i)
	{
		const unsigned id = pool.DataArrayAlloc(30);
		Require(id && (id == old) == (i == 65535));
		Require(pool.DataArrayRun(anchor).size() == 30);
		Require(pool.DataArrayFree(id));
	}
	Require(pool.DataArrayFree(anchor));
	std::array<unsigned, 798> ids{};
	for (auto& id : ids)
	{
		id = pool.DataArrayAlloc(30);
		Require(id && pool.DataArrayRun(id).size() == 30);
	}
	Require(pool.Size() == 25536 && !pool.DataArrayAlloc());
	for (unsigned i = 0; i < ids.size(); i += 2)
		Require(pool.DataArrayFree(ids[i]));
	Require(pool.Size() == 12768 && !pool.DataArrayAlloc(64));
	for (unsigned i = 1; i < ids.size(); i += 2)
		Require(pool.DataArrayFree(ids[i]));
	for (unsigned i = 0; i < 199; ++i)
		Require(pool.DataArrayAlloc(90) != 0);
	Require(!pool.DataArrayAlloc(90) && pool.DataArrayAlloc(64));
	pool.DataArrayFreeAll();
	Require(pool.Size() == 0 && RunItem::live == 0);
}

void CheckPaddedRuns()
{
	BuddyPool<RunItem, 16, 16> pool;
	pool.DataArrayInitialize();
	for (unsigned size = 1; size <= 16; ++size)
	{
		const auto id = pool.DataArrayAlloc(size, size);
		Require(id && pool.Size() == std::bit_ceil(size) && pool.DataArrayRun(id).size() == size);
		Require(RunItem::live == static_cast<int>(size));
		for (unsigned i = 0; i < size; ++i)
			Require(pool.DataArrayTryToGet(id + i) == &pool[i]);
		Require(pool.MarkDead(id));
		Require(pool.DataArrayRun(id).size() == size);
		if (size > 1)
		{
			Require(pool.DataArrayRun(id + 1).empty());
			Require(!pool.MarkDead(id + 1) && !pool.DataArrayFree(id + 1));
		}
		pool.ReleasePending();
		Require(!pool.Size() && !RunItem::live);
	}

	const auto nine = pool.DataArrayAlloc(9, 9);
	Require(nine && pool.Size() == 16 && RunItem::live == 9 && !pool.DataArrayAlloc());
	Require(!pool.DataArrayTryToGet(nine + 9) && !pool.DataArrayRestoreContiguous(nine + 9, 1));
	pool.DataArraySplitContiguous(nine);
	Require(pool.Size() == 9 && RunItem::live == 9);
	Require(pool.DataArrayJoinContiguous(nine, 9));
	Require(pool.Size() == 16 && RunItem::live == 9 && pool.DataArrayRun(nine).size() == 9);
	Require(pool.DataArrayFree(nine) && !RunItem::live);

	const unsigned restored = 42u << DATA_ARRAY_KEY_SHIFT;
	Require(pool.DataArrayRestoreContiguous(restored, 9));
	Require(pool.Size() == 16 && RunItem::live == 9);
	RunItem::failAt = 9;
	try
	{
		pool.ConstructReservedMember(restored);
		Require(false);
	}
	catch (const std::runtime_error&) {}
	RunItem::failAt = -1;
	Require(pool.DataArrayRun(restored).size() == 9 && RunItem::live == 9);
	for (unsigned i = 9; i < 16; ++i)
		Require(pool.ConstructReservedMember(restored) == &pool[i]);
	Require(!pool.ConstructReservedMember(restored) && RunItem::live == 16);
	Require(pool.DataArrayFree(restored) && !RunItem::live);
	RunItem::failAt = 7;
	try
	{
		pool.DataArrayAlloc(9);
		Require(false);
	}
	catch (const std::runtime_error&) {}
	RunItem::failAt = -1;
	Require(!RunItem::live && !pool.Size());
	const auto full = pool.DataArrayAlloc(16, 16);
	Require(full && !pool.DataArrayFree(nine) && !pool.MarkDead(nine));
	Require(pool.DataArrayFree(full));

	DataArray<Item, 1> single;
	single.DataArrayInitialize();
	const auto old = single.DataArrayAlloc();
	Require(single.DataArrayFree(old));
	const auto current = single.DataArrayAlloc();
	Require(current && old != current && !single.DataArrayTryToGet(old));
	Require(!single.DataArrayFree(old));
	Require(single.DataArrayFree(current));
}

void CheckBuddyRuns()
{
	using Pool = BuddyPool<RunItem, 2048, 2048>;
	static_assert(std::is_same_v<Pool::FreeStorage, BuddyFreeList<2048>>);
	static_assert(std::is_same_v<Pool::value_type*, RunItem*>);
	Pool pool;
	pool.DataArrayInitialize();
	Require(!pool.DataArrayAlloc(3, 4));

	// An unaligned save spans multiple buddy blocks. Overlap after a free prefix
	// must roll back the entire prefix without disturbing the restored ID.
	const unsigned saved = (42U << 16) | 63U;
	Require(pool.DataArrayRestoreContiguous(saved, 16));
	Require(!pool.DataArrayRestoreContiguous(saved - 7, 8));
	Require(pool.DataArrayTryToGet(saved) && pool.Size() == 16 && pool.NextKey() == 1001);
	Require(pool.DataArrayFree(saved));
	Require(!pool.DataArrayFree(saved));

	std::array<unsigned, 2048> ids{};
	for (auto& id : ids)
	{
		id = pool.DataArrayAlloc(1);
		Require(id != 0);
	}
	Require(!pool.DataArrayAlloc(1));
	for (unsigned i = 0; i < ids.size(); i += 2)
		Require(pool.DataArrayFree(ids[i]));
	Require(!pool.DataArrayAlloc(2));
	for (unsigned i = 1; i < ids.size(); i += 2)
		Require(pool.DataArrayFree(ids[i]));
	Require(!RunItem::live && !pool.Size());

	RunItem::failAt = 3;
	try
	{
		pool.DataArrayAlloc(16);
		std::abort();
	}
	catch (const std::runtime_error&)
	{
		Require(!pool.Size() && !RunItem::live);
	}
	RunItem::failAt = -1;
	Require(pool.DataArrayAlloc(2048));
	pool.DataArrayFreeAll();
	Require(pool.DataArrayAlloc(2048));
	pool.DataArrayDispose();
	Require(!RunItem::live && !pool.IsInitialized());
	pool.DataArrayInitialize();
	Require(pool.DataArrayAlloc(2048));
	pool.DataArrayFreeAll();
}

template<unsigned Capacity, unsigned MaxRun>
concept CanFormPool = requires { typename BuddyPool<Item, Capacity, MaxRun>; };

template<unsigned Capacity>
concept CanFormOrdinaryPool = requires { typename DataArray<Item, Capacity>; };

static_assert(CanFormOrdinaryPool<65536>);
static_assert(!CanFormOrdinaryPool<0>);
static_assert(!CanFormOrdinaryPool<65537>);
static_assert(std::is_same_v<DataArray<Item, 37>::FreeStorage, DataArrayFreeStack<37>>);
static_assert(std::is_same_v<BuddyPool<Item, 37, 2>::FreeStorage, BuddyFreeList<37, 2>>);
static_assert(!CanFormPool<65536, 1>);
static_assert(CanFormPool<65536, 2>);
static_assert(!CanFormPool<0, 2>);
static_assert(!CanFormPool<37, 0>);
static_assert(!CanFormPool<37, 12>);
static_assert(!CanFormPool<37, 64>);

void CheckPartialBuddyTail()
{
	BuddyPool<RunItem, 37, 16> pool;
	pool.DataArrayInitialize();
	Require(!pool.DataArrayRestoreContiguous(42U << 16, 17));
	for (int pass = 0; pass < 2; ++pass)
	{
		for (unsigned count : {16U, 16U, 4U, 1U})
			Require(pool.DataArrayAlloc(count));
		Require(pool.Size() == 37 && !pool.DataArrayAlloc(1));
		pool.DataArrayFreeAll();
		Require(!RunItem::live);
	}
}

template<class Pool>
concept HasRunAccess = requires(Pool& pool) { pool.DataArrayRun(1U); };
static_assert(!HasRunAccess<DataArray<Item, 32>>);
static_assert(HasRunAccess<BuddyPool<Item, 32, 8>>);

void CheckRunAccess()
{
	BuddyPool<Item, 32, 8> pool;
	pool.DataArrayInitialize();
	const auto id = pool.DataArrayAlloc(8);
	auto slots = pool.DataArrayRun(id);
	Require(slots.size() == 8 && slots.data() == &pool[id & DATA_ARRAY_INDEX_MASK]);
	Require(pool.DataArrayRun(id + 1).empty());
	pool.DataArrayRunItem(slots.front(), 7).value = 9;
	Require(slots.back().value == 9);
	Require(pool.DataArrayFree(id));
	Require(!pool.Size() && pool.DataArrayRun(id).empty());
	const auto replacement = pool.DataArrayAlloc(8);
	Require(pool.DataArrayRun(id).empty() && pool.DataArrayRun(replacement).size() == 8);
	Require(!pool.DataArrayFree(id));
	Require(pool.Size() == 8);
}

void CheckCappedBuddy()
{
	BuddyPool<RunItem, 128, 16> pool;
	pool.DataArrayInitialize();
	Require(!pool.DataArrayAlloc(32));
	for (unsigned first = 0; first <= 112; ++first)
	{
		const unsigned id = (42U << 16) | first;
		Require(pool.DataArrayRestoreContiguous(id, 16));
		if (first)
			Require(!pool.DataArrayRestoreContiguous(id - 1, 2));
		Require(pool.DataArrayFree(id));
	}
	for (int i = 0; i < 8; ++i)
		Require(pool.DataArrayAlloc(16));
	Require(!pool.DataArrayAlloc(1));
	pool.DataArrayFreeAll();
	Require(!RunItem::live);
}

void CheckBuddyRunIDs()
{
	BuddyPool<RunItem, 128, 128> pool;
	pool.DataArrayInitialize();
	const unsigned restored = (42U << 16) | 62U;
	Require(pool.DataArrayRestoreContiguous(restored, 5) == &pool[62]);
	Require(!pool.DataArrayRestoreContiguous(restored - 1, 2));
	Require(!pool.DataArrayRestoreContiguous(restored + 3, 2));
	Require(!pool.DataArrayRestoreContiguous(0, 1) && !pool.DataArrayRestoreContiguous(restored, 100));
	Require(pool.Size() == 8 && pool.NextKey() == 1001 && pool.DataArrayRun(restored).size() == 5);
	Require(pool.DataArrayFree(restored));
	Require(!pool.DataArrayAlloc(0));
	Require(!pool.DataArrayAlloc(256));
	const unsigned first = pool.DataArrayAlloc(64);
	const unsigned middle = pool.DataArrayAlloc(32);
	const unsigned last = pool.DataArrayAlloc(32);
	Require(first == (1001U << 16) && middle == ((1002U << 16) | 64));
	Require(pool.Size() == 128 && RunItem::live == 128 && !pool.DataArrayAlloc(1));
	Require(pool.DataArrayRun(middle).size() == 32 && pool.DataArrayRun(last).size() == 32);
	Require(pool.DataArrayGetID(&pool[64]) == middle);
	for (unsigned i = 65; i < 96; ++i)
		Require(pool.DataArrayRun(middle + i - 64).empty() && (pool.PackedID(i) & DATA_ARRAY_KEY_MASK) == 0);
	Require(!pool.DataArrayFree(middle + 1));
	Require(pool.DataArrayFree(middle) && !pool.DataArrayFree(middle));
	Require(!pool.DataArrayAlloc(64));
	Require(pool.DataArrayFree(last));
	Require(pool.AllocationEnd() == 128);
	const unsigned merged = pool.DataArrayAlloc(64);
	Require((merged & DATA_ARRAY_INDEX_MASK) == 64 && !pool.DataArrayTryToGet(middle));
	Require(!pool.DataArrayFree(middle) && pool.DataArrayRun(merged).size() == 64);
	Require(pool.DataArrayTryToGet(first) == &pool[0]);
	Require(pool.DataArrayTryToGet(merged) == &pool[64]);
	pool.DataArrayFreeAll();
	Require(!RunItem::live && !pool.Size() && !pool.AllocationEnd());
	RunItem::failAt = 64;
	try
	{
		pool.DataArrayAlloc(128);
		std::abort();
	}
	catch (const std::runtime_error&)
	{
		Require(!RunItem::live && !pool.Size() && !pool.AllocationEnd());
	}
	RunItem::failAt = -1;
	Require(pool.DataArrayAlloc(128) && RunItem::live == 128);
	pool.DataArrayDispose();
	Require(!RunItem::live);
}

template <typename T>
void CheckLayout()
{
	using SmallPool = DataArray<T, 32>;
	static_assert(std::is_same_v<typename SmallPool::FreeStorage, DataArrayFreeStack<32>>);
	static_assert(std::is_same_v<typename SmallPool::value_type*, T*>);
	static_assert(std::is_standard_layout_v<SmallPool>);
}

void CheckAllocationFrontier()
{
	DataArray<Item, 16> pool;
	pool.DataArrayInitialize();
	for (unsigned i = 0; i < 16; ++i)
		Require(pool.DataArrayAlloc());
	for (unsigned i = 2; i < 16; ++i)
		Require(pool.DataArrayFree(pool.PackedID(i)));
	Require(pool.AllocationEnd() == 16 && pool.FreeSlots().size() == 14);
	for (unsigned i = 16; i-- > 2;)
		Require((pool.DataArrayAlloc() & DATA_ARRAY_INDEX_MASK) == i);

	BuddyPool<RunItem, 16, 8> runs;
	runs.DataArrayInitialize();
	const auto first = runs.DataArrayAlloc(8, 2);
	const auto last = runs.DataArrayAlloc(8);
	Require(first && last && runs.DataArrayFree(last));
	runs.DataArraySplitContiguous(first);
	Require(runs.Size() == 2 && runs.AllocationEnd() == 16);
	Require(runs.DataArrayAlloc(8));
	runs.DataArrayFreeAll();
	Require(!RunItem::live && !runs.Size() && !runs.AllocationEnd());
}

template<class Pool>
void CheckReentrantRelease()
{
	Pool pool;
	pool.DataArrayInitialize();
	const unsigned first = pool.DataArrayAlloc();
	const unsigned next = pool.DataArrayAlloc();
	const unsigned last = pool.DataArrayAlloc();
	Require(pool.MarkDead(first) && pool.MarkDead(next));
	unsigned replacement = 0;
	pool.ReleasePending([&](Item* item) {
		Require(pool.DataArrayGetID(item) == first);
		Require(pool.DataArrayFree(next));
		replacement = pool.DataArrayAlloc();
		Require((replacement != next) == Pool::TracksGenerations);
		Require(pool.MarkDead(replacement));
		pool.ReleasePending();
	});
	Require(pool.Size() == 2 && pool.IsDead(replacement));
	if constexpr (Pool::TracksGenerations)
		Require(!pool.IsDead(next));
	try
	{
		pool.ReleasePending([&](Item*) {
			Require(pool.MarkDead(last));
			throw std::runtime_error("release callback");
		});
		std::abort();
	}
	catch (const std::runtime_error&)
	{
		Require(pool.IsDead(replacement) && pool.IsDead(last));
	}
	pool.ReleasePending();
	Require(pool.Size() == 0);
}

void CheckSlotOnlyBuddyLoad()
{
	BuddyPool<Item, 128, 8, false> magnets;
	magnets.DataArrayInitialize();
	Require(magnets.DataArrayRestoreContiguous(0, 5));
	Require(magnets.DataArrayRun(0).size() == 5 && magnets.Size() == 8);
	Require(!magnets.DataArrayTryToGet(1));
	Require(magnets.DataArrayFree(0) && !magnets.Size());
}

void CheckSlotBoundaries()
{
	constexpr unsigned high = 65536;
	using Ordinary = DataArray<Item, high>;
	static_assert(Ordinary::TracksGenerations && Ordinary::InvalidID == 0);
	auto pool = std::make_unique<Ordinary>();
	pool->DataArrayInitialize();
	for (unsigned i = 0; i < high; ++i)
		Require(Ordinary::SlotOf(pool->DataArrayAlloc()) == i);
	Require(pool->DataArrayAlloc() == Ordinary::InvalidID);
	const auto last = pool->PackedID(high - 1);
	Require(pool->DataArrayFree(last));
	Require(pool->FreeSlots().front() == high - 1);
	const auto reused = pool->DataArrayAlloc();
	Require(Ordinary::SlotOf(reused) == high - 1 && !pool->DataArrayTryToGet(last));
	Require(pool->DataArrayTryToGet(reused) == &(*pool)[high - 1]);

	auto runs = std::make_unique<BuddyPool<Item, high + 8, 8, false>>();
	runs->DataArrayInitialize();
	Require(runs->DataArrayRestoreContiguous(0, 8));
	Require(runs->DataArrayRestoreContiguous(high, 8, 8));
	Require(runs->DataArrayRun(high).size() == 8);
	Require(runs->DataArrayGetID(&(*runs)[high + 7]) == high + 7);
	runs->DataArraySplitContiguous(high);
	Require(runs->DataArrayJoinContiguous(high, 8));
	Require(runs->MarkDead(high) && !runs->IsDead(0));
	runs->ReleasePending();
	Require(runs->DataArrayAlloc(8) == high && runs->DataArrayTryToGet(0));
	Require(runs->DataArrayAlloc(9) == UINT32_MAX);
}

void CheckDeferredFree()
{
    DataArray<Item, 128> pool;
    OrderedSlotIndex<128> pending;
    pool.DataArrayInitialize();
    for (unsigned slot = 0; slot < 128; ++slot)
        Require(pool.SlotOf(pool.DataArrayAlloc()) == slot);

    const auto release = [&] {
        for (auto slot : pending)
            Require(pool.DataArrayFree(pool.PackedID(slot)));
        pending.clear();
    };
    pending.set(9, true);
    pending.set(2, true);
    pending.set(9, true);
    Require(pending.size() == 2 && pending.contains(9) && !pending.contains(3));
    const auto old = pool.PackedID(9);
    Require(pool.Size() == 128 && pool.DataArrayTryToGet(old));
    release();
    Require(!pool.DataArrayTryToGet(old) && !pending.size());
    Require(pool.SlotOf(pool.DataArrayAlloc()) == 9 && pool.SlotOf(pool.DataArrayAlloc()) == 2);

    pending.set(4, true);
    pending.set(5, true);
    Require(FreeIndexed(pool, pending, pool.PackedID(4)));
    const auto replacement = pool.DataArrayAlloc();
    Require(pool.SlotOf(replacement) == 4 && pending.size() == 1 && pending.contains(5));
    release();
    Require(pool.DataArrayTryToGet(replacement) && pool.SlotOf(pool.DataArrayAlloc()) == 5);

    for (unsigned count : {0u, 1u, 10u, 11u, 95u, 128u})
    {
        for (unsigned i = 0; i < count; ++i)
            pending.set((i * 53 + 63) % 128, true);
        release();
        const auto slots = pool.FreeSlots();
        Require(slots.size() == count && std::is_sorted(slots.begin(), slots.end()));
        for (unsigned i = count; i > 0; --i)
            Require(pool.SlotOf(pool.DataArrayAlloc()) == slots[i - 1]);
    }
    pending.set(0, true);
    ClearIndexed(pool, pending);
    pool.BeginLoad(1, 2);
    pool.DataArrayPrepareItemForLoad(0, 0x10000U);
    release();
    Require(pool.Size() == 1 && pool.AllocationEnd() == 1);
}

void CheckDeferredRuns()
{
    BuddyPool<Item, 2048, 16> pool;
    pool.DataArrayInitialize();
    const auto a = pool.DataArrayAlloc(16);
    const auto b = pool.DataArrayAlloc(4);
    const auto c = pool.DataArrayAlloc(1);
    Require(pool.MarkDead(c));
    Require(pool.MarkDead(b));
    Require(pool.MarkDead(a));
    Require(pool.DataArrayRun(a).size() == 16 && pool.DataArrayRun(b).size() == 4);
    Require(pool.DataArrayFree(b));
    const auto reused = pool.DataArrayAlloc(4);
    Require(reused != b && !pool.DataArrayTryToGet(b));
    unsigned released = 0;
    pool.ReleasePending([&](Item* head) {
        Require(pool.DataArrayGetID(head) == (released++ ? c : a));
    });
    Require(released == 2 && pool.Size() == 4 && pool.DataArrayRun(reused).size() == 4);
    pool.DataArrayFreeAll();
    for (unsigned i = 0; i < 2048; ++i)
        Require(pool.MarkDead(pool.DataArrayAlloc(1)));
    pool.ReleasePending();
    Require(pool.Size() == 0 && pool.DataArrayAlloc(16));
}

void CheckIndexed()
{
	DataArray<Item, 8> pool;
	pool.DataArrayInitialize();
	auto* first = pool.DataArrayGet(pool.DataArrayAlloc());
	auto* gap = pool.DataArrayGet(pool.DataArrayAlloc());
	auto* last = pool.DataArrayGet(pool.DataArrayAlloc());
	pool.DataArrayFree(pool.DataArrayGetID(gap));
	const std::uint16_t slots[] = {2, 0, 2};
	static_assert(std::is_same_v<decltype(pool[0]), Item&>);
	for (auto slot : slots)
		++pool[slot].value;
	const auto& readOnly = pool;
	static_assert(std::is_same_v<decltype(readOnly[0]), const Item&>);
	Require(&readOnly[2] == last && &pool[0] == first);
	Require(first->value == 18 && last->value == 19);
}

template<class Pool>
concept HasAllocationCheck = requires(const Pool& pool) { pool.IsAllocated(0); };
static_assert(HasAllocationCheck<DataArray<Item, 8>>);
static_assert(!HasAllocationCheck<BuddyPool<Item, 8, 4>>);

void CheckOwnerUpdates()
{
	DataArray<Item, 8> pool;
	pool.DataArrayInitialize();
	const auto first = pool.DataArrayAlloc();
	const auto gap = pool.DataArrayAlloc();
	pool.DataArrayAlloc();
	Require(pool.DataArrayFree(gap));
	Require(!pool.IsAllocated(1) && !pool.IsAllocated(pool.AllocationEnd()) && !pool.IsAllocated(pool.MaxSize()));
	std::array<unsigned, 3> visited{};
	unsigned count = 0;
	for (unsigned slot = 0; slot < pool.AllocationEnd(); ++slot)
	{
		if (!pool.IsAllocated(slot))
			continue;
		Require(count < visited.size());
		visited[count++] = slot;
		if (slot == 0)
		{
			Require(pool.DataArrayFree(first));
			pool.DataArrayAlloc();
		}
		if (slot == 2)
		{
			pool.DataArrayAlloc();
			pool.DataArrayAlloc();
		}
	}
	Require(count == 3 && visited == std::array<unsigned, 3>{0, 2, 3});
}

void CheckObjectPoolGroups()
{
    ObjectPool<unsigned, 4096> pool;
    static_assert(std::is_same_v<decltype(pool.Alloc()), std::uint16_t>);
    Require(pool.SlotOf(65536) == pool.InvalidID && pool.RestoreAt(65536) == pool.InvalidID);
    Require(pool.AllocContiguous(63) == 0);
    Require(pool.Free(8) && pool.Free(9));
    Require(pool.AllocContiguous(5) == 63 && pool.Size() == 66);
    Require(pool.Alloc() == 8);
    for (unsigned i : {64u, 66u, 67u, 63u, 65u})
        Require(pool.Free(i));
    Require(pool.AllocationEnd() == 63 && pool.Alloc() == 9);
    for (unsigned i = 0; i < 63; ++i)
        Require(pool.Free(i));

    Require(pool.RestoreAt(4095) == 4095);
    try
    {
        pool.AllocContiguous(1);
        Require(false);
    }
    catch (const std::bad_alloc&)
    {
        Require(pool.Size() == 1 && pool.AllocationEnd() == 4096);
    }
    for (unsigned i = 0; i < 4095; ++i)
        Require(pool.Alloc() == i);
    Require(pool.Alloc() == pool.InvalidID);
    for (unsigned i : {4094u, 4032u, 127u, 64u, 63u, 0u})
        Require(pool.Free(i) && !pool.Free(i));
    for (unsigned i : {0u, 63u, 64u, 127u, 4032u, 4094u})
        Require(pool.Alloc() == i);

    Require(pool.Free(31));
    for (unsigned i = 64; i < 4095; ++i)
        Require(pool.Free(i));
    Require(pool.Free(4095) && pool.AllocationEnd() == 64);
    Require(pool.Alloc() == 31 && pool.Alloc() == 64);
    for (unsigned i = 0; i < 65; ++i)
        Require(pool.Free(i));
    Require(!pool.AllocationEnd() && !pool.Size());
}

void CheckObjectPool()
{
    ObjectPool<PottedPlant, GARDEN_GIFT_CAPACITY> pool;
    for (unsigned i = 0; i < GARDEN_GIFT_CAPACITY; ++i)
        Require(pool.Alloc() == i);
    Require(pool.Alloc() == pool.InvalidID);
    Require(pool.Free(1) && !pool.Free(1) && !pool.Free(pool.InvalidID));
    Require(pool.Size() == GARDEN_GIFT_CAPACITY - 1 && pool.Alloc() == 1);

    for (unsigned i = 0; i < GARDEN_GIFT_CAPACITY; ++i)
        Require(pool.Free(i));
    Require(!pool.Size() && !pool.AllocationEnd());
    Require(pool.RestoreAt(GARDEN_GIFT_CAPACITY) == pool.InvalidID);

    // Refill the first hole and trim a suffix without losing an interior hole.
    for (unsigned i = 0; i < 10; ++i)
        Require(pool.Alloc() == i);
    for (unsigned i : {1u, 8u, 3u, 7u})
        Require(pool.Free(i));
    Require(pool.Alloc() == 1 && pool.Free(6) && !pool.Free(7));
    Require(pool.Free(9) && pool.AllocationEnd() == 6);
    Require(pool.Alloc() == 3 && pool.Alloc() == 6);
    for (unsigned i = 7; i > 0; --i)
        Require(pool.Free(i - 1));

    // Exercise every hole pattern, including an entirely free suffix.
    for (unsigned mask = 0; mask < 256; ++mask)
    {
        for (unsigned i = 0; i < 8; ++i)
        {
            if (!(mask & (1u << i))) continue;
            Require(pool.RestoreAt(i) == i);
            Require(pool.RestoreAt(i) == pool.InvalidID);
            pool[i].mX = i;
        }
        Require(pool.AllocationEnd() == std::bit_width(mask));
        for (unsigned i = 0; i < 8; ++i)
            if (mask & (1u << i)) Require(pool[i].mX == int(i));
            else Require(!pool.IsAllocated(i) && pool.Alloc() == i);
        unsigned occupied = 255;
        for (unsigned i : {3u, 5u, 1u, 6u, 2u, 0u, 4u, 7u})
        {
            if (mask & (1u << i)) continue;
            occupied &= ~(1u << i);
            Require(pool.Free(i) && pool.AllocationEnd() == std::bit_width(occupied));
        }
        for (unsigned i = 0; i < 8; ++i)
            if (!(mask & (1u << i))) Require(pool.Alloc() == i);
        for (unsigned i = 0; i < 8; ++i)
            Require(pool.Free(i));
    }
}

}

int main()
{
    CheckObjectPool();
    CheckObjectPoolGroups();
	CheckAllocationFrontier();
	CheckReentrantRelease<BuddyPool<Item, 4, 4>>();
	CheckReentrantRelease<BuddyPool<Item, 4, 4, false>>();
	CheckSlotOnlyBuddyLoad();
	CheckSlotBoundaries();
	CheckDeferredFree();
	CheckDeferredRuns();
	CheckOwnerUpdates();
	CheckIndexed();
	CheckLayout<Item>();
	CheckBuddyRunIDs();
	CheckForwardedConstruction();
	CheckMemoryPool();
	CheckDeferredCoalescing();
	CheckLastBuddySlot();
	CheckTrackPoolCapacity();
	CheckPaddedRuns();
	CheckBuddyRuns();
	CheckCappedBuddy();
	CheckRunAccess();
	CheckPartialBuddyTail();
	CheckLayout<ByteItem>();
	static_assert(std::endian::native == std::endian::little);
	DataArray<Item, 8> pool;
	static_assert(decltype(pool)::MaxSize() == 8);
	Require(!pool.IsInitialized() && !pool.DataArrayTryToGet(0x10000u));
	pool.DataArrayInitialize();
	Item* first = pool.DataArrayGet(pool.DataArrayAlloc());
	Item* second = pool.DataArrayGet(pool.DataArrayAlloc());
	const unsigned int firstID = pool.DataArrayGetID(first);
	const unsigned int secondID = pool.DataArrayGetID(second);
	Require(firstID == (1001U << 16));
	Require(secondID == ((1002U << 16) | 1U));
	Require(pool.DataArrayTryToGet(secondID) == second);
	pool.DataArrayFree(pool.DataArrayGetID(first));
	Require(pool.DataArrayTryToGet(firstID) == nullptr);
	Require(pool.LegacyFreeHead() == 0 && (pool.PackedID(0) & DATA_ARRAY_KEY_MASK) == 0);
	Item* reused = pool.DataArrayGet(pool.DataArrayAlloc());
	Require(reused == first && reused->value == 17);
	Require(pool.DataArrayGetID(reused) == (1003U << 16));
	Require(&pool[0] == reused && &pool[1] == second);
	pool.RestoreNextKey(65535);
	Item* lastGeneration = pool.DataArrayGet(pool.DataArrayAlloc());
	Require(pool.DataArrayGetID(lastGeneration) == 0xffff0002U);
	Require(pool.NextKey() == 1);
	Item* wrapped = pool.DataArrayGet(pool.DataArrayAlloc());
	Require(pool.DataArrayGetID(wrapped) == 0x00010003U);

	pool.BeginLoad(3, pool.NextKey());
	Require(pool.DataArrayPrepareItemForLoad(0, 0x12340000U) != nullptr);
	Require(pool.DataArrayPrepareItemForLoad(1, 0x12340001U));
	Require(pool.DataArrayPrepareItemForLoad(1, 3U) == nullptr);
	Require(pool.Size() == 1 && pool.DataArrayTryToGet(0x12340000U));
	Require(pool.DataArrayPrepareItemForLoad(2, 0xabcd0002U) != nullptr);
	Require(pool.PackedID(0) == 0x12340000U);
	Require(!(pool.PackedID(1) & DATA_ARRAY_KEY_MASK));
	Require(pool.PackedID(2) == 0xabcd0002U);
	pool.DataArrayRepairAfterFailedLoad();
	Require(pool.Size() == 2 && pool.LegacyFreeHead() == 1);
	Require(!(pool.PackedID(1) & DATA_ARRAY_KEY_MASK));
	Require(pool.DataArrayGet(pool.DataArrayAlloc()) == &pool[1]);
	pool.BeginLoad(5, pool.NextKey());
	Require(pool.DataArrayPrepareItemForLoad(0, 0x12340000U) != nullptr);
	Require(pool.DataArrayPrepareItemForLoad(1, 4) == nullptr);
	Require(pool.DataArrayPrepareItemForLoad(2, 1) == nullptr);
	Require(pool.DataArrayPrepareItemForLoad(3, 0x12350003U) != nullptr);
	Require(pool.DataArrayPrepareItemForLoad(4, 5) == nullptr);
	const unsigned links[] = {0, 4, 1, 0, 5};
	pool.DataArrayRestoreFreeStack(2, [&](unsigned i) { return links[i]; });
	const auto freeSlots = pool.FreeSlots();
	Require(freeSlots.size() == 3 && freeSlots[0] == 4 && freeSlots[1] == 1 && freeSlots[2] == 2);
	Require(pool.DataArrayGet(pool.DataArrayAlloc()) == &pool[2]);
	Require(pool.DataArrayGet(pool.DataArrayAlloc()) == &pool[1]);
	Require(pool.DataArrayGet(pool.DataArrayAlloc()) == &pool[4]);
	Require(pool.DataArrayGet(pool.DataArrayAlloc()) == &pool[5]);
	pool.DataArrayFree(pool.PackedID(4));
	pool.DataArrayFree(pool.PackedID(5));
	Require(pool.AllocationEnd() == 6);
	Require(pool.DataArrayGet(pool.DataArrayAlloc()) == &pool[5] && pool.AllocationEnd() == 6);
	Require(pool.DataArrayGet(pool.DataArrayAlloc()) == &pool[4]);
	pool.DataArrayFreeAll();
	Require(pool.AllocationEnd() == 0);

	DataArray<ThrowingItem, 2> throwing;
	throwing.DataArrayInitialize();
	try
	{
		throwing.DataArrayAlloc();
		std::abort();
	}
	catch (const std::runtime_error&)
	{
		Require(throwing.Size() == 0 && throwing.AllocationEnd() == 0);
		Require((throwing.PackedID(0) & DATA_ARRAY_KEY_MASK) == 0);
	}

	DataArray<ReentrantItem, 3> reentrant;
	reentrant.DataArrayInitialize();
	ReentrantItem::sPool = &reentrant;
	ReentrantItem::sFailAfterAllocating = true;
	try
	{
		reentrant.DataArrayAlloc();
		std::abort();
	}
	catch (const std::runtime_error&)
	{
		Require(reentrant.Size() == 1 && reentrant.AllocationEnd() == 2 && reentrant.LegacyFreeHead() == 0);
		Require(reentrant.DataArrayGet(reentrant.DataArrayAlloc()) == &reentrant[0]);
	}
	std::puts("PASS: contiguous runs, layouts, IDs, generation wrap, LIFO, legacy load and reentrant failed construction");
}
