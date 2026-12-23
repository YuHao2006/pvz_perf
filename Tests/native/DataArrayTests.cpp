#include "Sexy.TodLib/MemoryPool.h"
#include "Sexy.TodLib/OrderedSlotIndex.h"
#include "Sexy.TodLib/PendingReleases.h"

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
	DataArray<Item, 32, 8> pool;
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
	auto pool = std::make_unique<DataArray<RunItem, 65536, 128>>();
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
	using TrackPool = DataArray<RunItem, 25536, 128>;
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
	PendingReleases<16> pending;
	DataArray<RunItem, 16, 16> pool;
	pool.DataArrayInitialize(DataArrayKind::Attachments);
	for (unsigned size = 1; size <= 16; ++size)
	{
		const auto id = pool.DataArrayAlloc(size, size);
		Require(id && pool.Size() == std::bit_ceil(size) && pool.DataArrayRun(id).size() == size);
		Require(RunItem::live == static_cast<int>(size));
		for (unsigned i = 0; i < size; ++i)
			Require(pool.DataArrayTryToGet(id + i) == &pool[i]);
		Require(pending.Push(pool, id));
		Require(pool.DataArrayRun(id).size() == size);
		if (size > 1)
		{
			Require(pool.DataArrayRun(id + 1).empty());
			Require(!pending.Push(pool, id + 1) && !pool.DataArrayFree(id + 1));
		}
		pending.Drain(pool);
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
	Require(full && !pool.DataArrayFree(nine) && !pending.Push(pool, nine));
	Require(pool.DataArrayFree(full));

	DataArray<Item, 1> single;
	single.DataArrayInitialize(DataArrayKind::Attachments);
	const auto old = single.DataArrayAlloc();
	Require(single.DataArrayFree(old));
	const auto current = single.DataArrayAlloc();
	Require(current && old != current && !single.DataArrayTryToGet(old));
	Require(!single.DataArrayFree(old) && !pending.Push(single, old));
	Require(single.DataArrayFree(current));
}

void CheckBuddyRuns()
{
	using Pool = DataArray<RunItem, 2048, 2048>;
	static_assert(std::is_same_v<Pool::FreeStorage, DataArrayBuddy<2048>>);
	static_assert(std::is_same_v<Pool::value_type*, RunItem*>);
	Pool pool;
	pool.DataArrayInitialize(DataArrayKind::Attachments);
	Require(pool.Kind() == DataArrayKind::Attachments);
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
	Require(!RunItem::live && pool.Kind() == DataArrayKind::Unknown);
	pool.DataArrayInitialize();
	Require(pool.DataArrayAlloc(2048));
	pool.DataArrayFreeAll();
}

template<unsigned Capacity, unsigned MaxRun>
concept CanFormPool = requires { typename DataArray<Item, Capacity, MaxRun>; };

static_assert(std::is_same_v<DataArray<Item, 37>, DataArray<Item, 37, 1>>);
static_assert(std::is_same_v<DataArray<Item, 37, 1>::FreeStorage, DataArrayFreeStack<37>>);
static_assert(std::is_same_v<DataArray<Item, 37, 2>::FreeStorage, DataArrayBuddy<37, 2>>);
static_assert(CanFormPool<65536, 1>);
static_assert(CanFormPool<65536, 2>);
static_assert(!CanFormPool<0, 1>);
static_assert(!CanFormPool<37, 0>);
static_assert(!CanFormPool<37, 12>);
static_assert(!CanFormPool<37, 64>);

void CheckPartialBuddyTail()
{
	DataArray<RunItem, 37, 16> pool;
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
static_assert(HasRunAccess<DataArray<Item, 32, 8>>);

void CheckRunAccess()
{
	DataArray<Item, 32, 8> pool;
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
	DataArray<RunItem, 128, 16> pool;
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
	DataArray<RunItem, 128, 128> pool;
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

	DataArray<RunItem, 16, 8> runs;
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

void CheckDeferredFree()
{
	PendingReleases<128> pending;
	DataArray<Item, 128> pool;
	pool.DataArrayInitialize();
	for (int i = 0; i < 128; ++i)
		pool.DataArrayGet(pool.DataArrayAlloc())->value = i;
	pool.DataArrayFree(pool.PackedID(3));
	const auto oldID = pool.PackedID(9);
	pending.Push(pool, pool.PackedID(2));
	pending.Push(pool, pool.PackedID(9));
	Require(!pending.Push(pool, pool.PackedID(9)) && pending.Contains(pool, &pool[9]));
	Require(pending.ContainsSlot(pool, 9) && !pending.ContainsSlot(pool, pool.MaxSize()));
	Item* visible = nullptr;
	unsigned live = 0;
	for (unsigned slot = 0; slot < 128; ++slot)
	{
		if (slot == 3) continue;
		visible = &pool[slot];
		Require(pending.ContainsSlot(pool, slot) == pending.Contains(pool, visible));
		if (pending.ContainsSlot(pool, slot))
			continue;
		Require(visible->value != 2 && visible->value != 9);
		++live;
	}
	Require(live == 125);
	Require(pool.Size() == 127 && pool.DataArrayTryToGet(oldID) == &pool[9]);
	Require(pool.DataArrayGet(pool.DataArrayAlloc()) == &pool[3]);
	Require(pool.LegacyFreeHead() == 128 && pool.FreeSlots().empty());
	std::array<int, 2> order{};
	unsigned seen = 0;
	pending.Drain(pool, [&](Item* item) { order[seen++] = item->value; });
	Require(seen == 2 && order[0] == 2 && order[1] == 9);
	Require(!pool.DataArrayTryToGet(oldID) && pool.DataArrayGet(pool.DataArrayAlloc()) == &pool[9]);
	Require(pool.DataArrayGet(pool.DataArrayAlloc()) == &pool[2]);

	// Immediate release of a queued item must not retire its replacement.
	pending.Push(pool, pool.PackedID(4));
	pending.Push(pool, pool.PackedID(5));
	pool.DataArrayFree(pool.PackedID(4));
	auto* replacement = pool.DataArrayGet(pool.DataArrayAlloc());
	Require(replacement == &pool[4]);
	Require(!pending.ContainsSlot(pool, 4) && pending.ContainsSlot(pool, 5));
	pending.Drain(pool);
	Require(pool.Size() == 127 && pool.DataArrayGet(pool.DataArrayAlloc()) == &pool[5]);

	// Unordered batches with holes across the 64-slot boundary.
	for (unsigned count : {10u, 11u, 95u})
	{
		for (unsigned i = 0; i < count; ++i)
			pending.Push(pool, pool.PackedID((i * 53 + 63) % 128));
		pending.Drain(pool);
		const auto slots = pool.FreeSlots();
		Require(slots.size() == count && std::is_sorted(slots.begin(), slots.end()));
		Require(std::adjacent_find(slots.begin(), slots.end()) == slots.end());
		for (unsigned i = 0; i < count; ++i)
			Require(!pool.DataArrayTryToGet(pool.PackedID((i * 53 + 63) % 128)));
		for (unsigned i = count; i > 0; --i)
			Require(pool.DataArrayGet(pool.DataArrayAlloc()) == &pool[slots[i - 1]]);
	}

	// Fill the entire pending stack in scrambled order.
	for (unsigned i = 0; i < 128; ++i)
		pending.Push(pool, pool.PackedID((i * 53) % 128));
	seen = 0;
	pending.Drain(pool, [&](Item* item) { Require(pool.DataArrayIndexOf(item) == seen++); });
	Require(seen == 128 && !pool.Size() && pool.AllocationEnd() == 128);
	for (unsigned i = 128; i-- > 0;)
		Require(pool.DataArrayGet(pool.DataArrayAlloc()) == &pool[i]);

	pending.Push(pool, pool.PackedID(0));
	pending.Clear();
	// A callback can add another death while the old batch is being drained.
	const auto first = pool.PackedID(0);
	const auto second = pool.PackedID(1);
	Require(pending.Push(pool, first));
	pending.Drain(pool, [&](Item*) {
		Require(pending.Contains(first) && pending.Push(pool, second));
	});
	Require(!pending.Contains(first) && pending.Contains(second) && pool.DataArrayTryToGet(second));
	pending.Drain(pool);
	Require(!pool.DataArrayTryToGet(second));

	Require(pending.Push(pool, pool.PackedID(2)));
	pending.Clear();
	pool.BeginLoad(1, 2);
	pool.DataArrayPrepareItemForLoad(0, 0x10000U);
	pending.Drain(pool);
	Require(pool.Size() == 1 && pool.AllocationEnd() == 1);
}

void CheckDeferredRuns()
{
	PendingReleases<2048> pending;
    DataArray<Item, 2048, 16> pool;
    pool.DataArrayInitialize();
    const auto a = pool.DataArrayAlloc(16);
    const auto b = pool.DataArrayAlloc(4);
    const auto c = pool.DataArrayAlloc(1);
    Require(pending.Push(pool, c));
    Require(pending.Push(pool, b));
    Require(pending.Push(pool, a));
    Require(pool.DataArrayRun(a).size() == 16 && pool.DataArrayRun(b).size() == 4);
    Require(pool.DataArrayFree(b));
    const auto reused = pool.DataArrayAlloc(4);
    Require(reused != b && !pool.DataArrayTryToGet(b));
    unsigned released = 0;
    pending.Drain(pool, [&](Item* head) {
        Require(pool.DataArrayGetID(head) == (released++ ? c : a));
    });
    Require(released == 2 && pool.Size() == 4 && pool.DataArrayRun(reused).size() == 4);
    pool.DataArrayFreeAll();
    for (unsigned i = 0; i < 2048; ++i)
        Require(pending.Push(pool, pool.DataArrayAlloc(1)));
    pending.Drain(pool);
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
static_assert(!HasAllocationCheck<DataArray<Item, 8, 4>>);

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
}

int main()
{
	CheckAllocationFrontier();
	CheckDeferredFree();
	CheckDeferredRuns();
	CheckOwnerUpdates();
	CheckIndexed();
	CheckLayout<Item>();
	CheckBuddyRunIDs();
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
