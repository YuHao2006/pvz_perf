#include "Sexy.TodLib/DataArray.h"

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
	static inline DataArray<ReentrantItem>* sPool = nullptr;
	static inline bool sFailAfterAllocating = false;

	ReentrantItem()
	{
		if (sFailAfterAllocating)
		{
			sFailAfterAllocating = false;
			Require(sPool->DataArrayAlloc() != nullptr);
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

void CheckBuddyRuns()
{
	using Pool = DataArray<RunItem, 2048, 2048>;
	static_assert(std::is_same_v<Pool::FreeStorage, DataArrayBuddy<2048>>);
	static_assert(std::is_same_v<Pool::value_type*, RunItem*>);
	Pool pool;
	pool.DataArrayInitialize(2048, DataArrayKind::Attachments);
	Require(pool.Kind() == DataArrayKind::Attachments);
	Require(!pool.DataArrayAllocContiguous(3));

	// An unaligned save spans multiple buddy blocks. Overlap after a free prefix
	// must roll back the entire prefix without disturbing the restored ID.
	const unsigned saved = (42U << 16) | 63U;
	Require(pool.DataArrayRestoreContiguous(saved, 16));
	Require(!pool.DataArrayRestoreContiguous(saved - 7, 8));
	Require(pool.DataArrayTryToGet(saved) && pool.Size() == 16 && pool.NextKey() == 1001);
	Require(pool.DataArrayFreeContiguous(saved));
	Require(!pool.DataArrayFreeContiguous(saved));

	std::array<unsigned, 2048> ids{};
	for (auto& id : ids)
	{
		id = pool.DataArrayAllocContiguous(1);
		Require(id != 0);
	}
	Require(!pool.DataArrayAllocContiguous(1));
	for (unsigned i = 0; i < ids.size(); i += 2)
		Require(pool.DataArrayFreeContiguous(ids[i]));
	Require(!pool.DataArrayAllocContiguous(2));
	for (unsigned i = 1; i < ids.size(); i += 2)
		Require(pool.DataArrayFreeContiguous(ids[i]));
	Require(!RunItem::live && !pool.Size());

	RunItem::failAt = 3;
	try
	{
		pool.DataArrayAllocContiguous(16);
		std::abort();
	}
	catch (const std::runtime_error&)
	{
		Require(!pool.Size() && !RunItem::live);
	}
	RunItem::failAt = -1;
	Require(pool.DataArrayAllocContiguous(2048));
	pool.DataArrayFreeAll();
	Require(pool.DataArrayAllocContiguous(2048));
	pool.DataArrayDispose();
	Require(!RunItem::live && pool.Kind() == DataArrayKind::Unknown);
	pool.DataArrayInitialize(2048);
	Require(pool.DataArrayAllocContiguous(2048));
	pool.DataArrayFreeAll();
}

template<unsigned Capacity, unsigned MaxRun>
concept CanFormPool = requires { typename DataArray<Item, Capacity, MaxRun>; };

static_assert(std::is_same_v<DataArray<Item, 37>, DataArray<Item, 37, 1>>);
static_assert(std::is_same_v<DataArray<Item, 37, 1>::FreeStorage, std::array<unsigned short, 38>>);
static_assert(std::is_same_v<DataArray<Item, 37, 2>::FreeStorage, DataArrayBuddy<37, 2>>);
static_assert(CanFormPool<65536, 1>);
static_assert(!CanFormPool<65536, 2>);
static_assert(!CanFormPool<0, 1>);
static_assert(!CanFormPool<37, 0>);
static_assert(!CanFormPool<37, 12>);
static_assert(!CanFormPool<37, 64>);

void CheckPartialBuddyTail()
{
	DataArray<RunItem, 37, 16> pool;
	pool.DataArrayInitialize(37);
	Require(!pool.DataArrayRestoreContiguous(42U << 16, 17));
	for (int pass = 0; pass < 2; ++pass)
	{
		for (unsigned count : {16U, 16U, 4U, 1U})
			Require(pool.DataArrayAllocContiguous(count));
		Require(pool.Size() == 37 && !pool.DataArrayAllocContiguous(1));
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
	pool.DataArrayInitialize(32);
	const auto id = pool.DataArrayAllocContiguous(8);
	auto slots = pool.DataArrayRun(id);
	Require(slots.size() == 8 && slots.data() == &pool[id & DATA_ARRAY_INDEX_MASK]);
	Require(pool.DataArrayRun(id + 1).empty());
	pool.DataArrayRunItem(slots.front(), 7).value = 9;
	Require(slots.back().value == 9);
	Require(pool.DataArrayFreeContiguous(id));
	Require(!pool.Size() && pool.DataArrayRun(id).empty());
	const auto replacement = pool.DataArrayAllocContiguous(8);
	Require(pool.DataArrayRun(id).empty() && pool.DataArrayRun(replacement).size() == 8);
	Require(!pool.DataArrayFreeContiguous(id));
	Require(pool.Size() == 8);
}

void CheckCappedBuddy()
{
	DataArray<RunItem, 128, 16> pool;
	pool.DataArrayInitialize(128);
	Require(!pool.DataArrayAllocContiguous(32));
	for (unsigned first = 0; first <= 112; ++first)
	{
		const unsigned id = (42U << 16) | first;
		Require(pool.DataArrayRestoreContiguous(id, 16));
		if (first)
			Require(!pool.DataArrayRestoreContiguous(id - 1, 2));
		Require(pool.DataArrayFreeContiguous(id));
	}
	for (int i = 0; i < 8; ++i)
		Require(pool.DataArrayAllocContiguous(16));
	Require(!pool.DataArrayAllocContiguous(1));
	pool.DataArrayFreeAll();
	Require(!RunItem::live);
}

void CheckBuddyRunIDs()
{
	DataArray<RunItem, 128, 128> pool;
	pool.DataArrayInitialize(128);
	const unsigned restored = (42U << 16) | 62U;
	Require(pool.DataArrayRestoreContiguous(restored, 5) == &pool[62]);
	Require(!pool.DataArrayRestoreContiguous(restored - 1, 2));
	Require(!pool.DataArrayRestoreContiguous(restored + 3, 2));
	Require(!pool.DataArrayRestoreContiguous(0, 1) && !pool.DataArrayRestoreContiguous(restored, 100));
	Require(pool.Size() == 5 && pool.NextKey() == 1001 && pool.DataArrayRun(restored).size() == 5);
	Require(pool.DataArrayFreeContiguous(restored));
	Require(!pool.DataArrayAllocContiguous(0));
	Require(!pool.DataArrayAllocContiguous(256));
	const unsigned first = pool.DataArrayAllocContiguous(64);
	const unsigned middle = pool.DataArrayAllocContiguous(32);
	const unsigned last = pool.DataArrayAllocContiguous(32);
	Require(first == (1001U << 16) && middle == ((1002U << 16) | 64));
	Require(pool.Size() == 128 && RunItem::live == 128 && !pool.DataArrayAllocContiguous(1));
	Require(pool.DataArrayRun(middle).size() == 32 && pool.DataArrayRun(last).size() == 32);
	Require(pool.DataArrayGetID(&pool[64]) == middle);
	for (unsigned i = 65; i < 96; ++i)
		Require(pool.DataArrayRun(middle + i - 64).empty() && (pool.PackedID(i) & DATA_ARRAY_KEY_MASK) == 0);
	Require(!pool.DataArrayFreeContiguous(middle + 1));
	Require(pool.DataArrayFreeContiguous(middle) && !pool.DataArrayFreeContiguous(middle));
	Require(!pool.DataArrayAllocContiguous(64));
	Require(pool.DataArrayFreeContiguous(last));
	Require(pool.ScanEnd() == 64 && pool.AllocationEnd() == 128);
	const unsigned merged = pool.DataArrayAllocContiguous(64);
	Require((merged & DATA_ARRAY_INDEX_MASK) == 64 && !pool.DataArrayTryToGet(middle));
	Require(!pool.DataArrayFreeContiguous(middle) && pool.DataArrayRun(merged).size() == 64);
	RunItem* item = nullptr;
	unsigned scanCursor = 0;
	Require(pool.IterateNext(scanCursor, item) && item == pool.DataArrayTryToGet(first));
	Require(pool.IterateNext(scanCursor, item) && item == pool.DataArrayTryToGet(merged));
	Require(!pool.IterateNext(scanCursor, item));
	pool.DataArrayFreeAll();
	Require(!RunItem::live && !pool.Size() && !pool.AllocationEnd());
	RunItem::failAt = 64;
	try
	{
		pool.DataArrayAllocContiguous(128);
		std::abort();
	}
	catch (const std::runtime_error&)
	{
		Require(!RunItem::live && !pool.Size() && !pool.AllocationEnd());
	}
	RunItem::failAt = -1;
	Require(pool.DataArrayAllocContiguous(128) && RunItem::live == 128);
	pool.DataArrayDispose();
	Require(!RunItem::live);
}

template <typename T>
void CheckLayout()
{
	using SmallPool = DataArray<T, 32>;
	static_assert(std::is_same_v<typename SmallPool::FreeStorage, std::array<unsigned short, 33>>);
	static_assert(std::is_same_v<typename SmallPool::value_type*, T*>);
	static_assert(std::is_standard_layout_v<SmallPool>);
}

void CheckTrimPolicies()
{
	static_assert(std::is_same_v<DataArray<Item>, DataArray<Item, 1024, 1, PoolTrimPolicy::ScanOnly>>);
	DataArray<Item, 16, 1, PoolTrimPolicy::Original> original;
	original.DataArrayInitialize(16);
	auto* item = original.DataArrayAlloc();
	original.DataArrayFree(item);
	Require(original.ScanEnd() == 1 && original.DataArrayAlloc() == item);

	DataArray<Item, 16, 1, PoolTrimPolicy::Compact> compact;
	compact.DataArrayInitialize(16);
	for (unsigned i = 0; i < 16; ++i)
		compact.DataArrayAlloc();
	compact.DataArrayFree(&compact[0]);
	for (unsigned i = 4; i < 16; ++i)
		compact.DataArrayFree(&compact[i]);
	Require(compact.ScanEnd() == 4 && compact.AllocationEnd() == 16);
	compact.DataArrayFree(&compact[1]);
	compact.DataArrayFree(&compact[3]);
	Require(compact.ScanEnd() == 3 && compact.AllocationEnd() == 3 && compact.FreeSlots().size() == 2);
	Require(compact.DataArrayAlloc() == &compact[1]);
	Require(compact.DataArrayAlloc() == &compact[0]);
	Require(compact.DataArrayAlloc() == &compact[3]);

	DataArray<Item, 16, 8, PoolTrimPolicy::Compact> runs;
	runs.DataArrayInitialize(16);
	const auto first = runs.DataArrayAllocContiguous(8, 2);
	const auto last = runs.DataArrayAllocContiguous(8);
	Require(first && last && runs.DataArrayFreeContiguous(last));
	Require(runs.ScanEnd() == 8 && runs.AllocationEnd() == 16);
	runs.DataArraySplitContiguous(first);
	Require(runs.ScanEnd() == 2 && runs.AllocationEnd() == 2);
	Require(runs.DataArrayAllocContiguous(8) && runs.ScanEnd() == 16);
}

void CheckIndexed()
{
	DataArray<Item, 8> pool;
	pool.DataArrayInitialize(8);
	auto* first = pool.DataArrayAlloc();
	auto* gap = pool.DataArrayAlloc();
	auto* last = pool.DataArrayAlloc();
	pool.DataArrayFree(gap);
	const std::uint16_t slots[] = {2, 0, 2};
	static_assert(std::is_same_v<decltype(pool[0]), Item&>);
	auto items = pool.Indexed(slots);
	Require(items.size() == 3 && &items[0] == last && &items[1] == first);
	for (auto& item : items)
		++item.value;
	const auto& readOnly = pool;
	static_assert(std::is_same_v<decltype(readOnly[0]), const Item&>);
	Require(&readOnly[2] == last && &pool[0] == first);
	static_assert(std::is_same_v<decltype(readOnly.Indexed(slots)[0]), const Item&>);
	Require(readOnly.Indexed({}).empty());
	struct Draw { std::uint16_t position, slot; };
	const Draw draws[] = {{1, 2}, {3, 0}};
	auto projected = readOnly.Indexed(draws | std::views::transform(&Draw::slot));
	Require(projected.size() == 2 && &projected[0] == last && &projected[1] == first);
	Require(first->value == 18 && last->value == 19);
}

void CheckCursor()
{
	DataArray<Item, 8> pool;
	pool.DataArrayInitialize(8);
	auto* first = pool.DataArrayAlloc();
	auto* gap = pool.DataArrayAlloc();
	auto* last = pool.DataArrayAlloc();
	pool.DataArrayFree(gap);
	unsigned cursor = 0;
	Item* item = nullptr;
	Require(pool.IterateNext(cursor, item) && item == first);
	pool.DataArrayFree(first);
	Require(pool.DataArrayAlloc() == first);
	Require(pool.IterateNext(cursor, item) && item == last);
	Require(pool.DataArrayAlloc() == gap);
	auto* tail = pool.DataArrayAlloc();
	Require(pool.IterateNext(cursor, item) && item == tail);
	Require(!pool.IterateNext(cursor, item));
}
}

int main()
{
	CheckTrimPolicies();
	CheckCursor();
	CheckIndexed();
	CheckLayout<Item>();
	CheckBuddyRunIDs();
	CheckBuddyRuns();
	CheckCappedBuddy();
	CheckRunAccess();
	CheckPartialBuddyTail();
	CheckLayout<ByteItem>();
	static_assert(std::endian::native == std::endian::little);
	DataArray<Item, 8> pool;
	try
	{
		pool.DataArrayInitialize(9);
		std::abort();
	}
	catch (const std::length_error&)
	{
		Require(!pool.IsInitialized());
	}
	pool.DataArrayInitialize(8);
	Item* first = pool.DataArrayAlloc();
	Item* second = pool.DataArrayAlloc();
	const unsigned int firstID = pool.DataArrayGetID(first);
	const unsigned int secondID = pool.DataArrayGetID(second);
	Require(firstID == (1001U << 16));
	Require(secondID == ((1002U << 16) | 1U));
	Require(pool.DataArrayTryToGet(secondID) == second);
	pool.DataArrayFree(first);
	Require(pool.DataArrayTryToGet(firstID) == nullptr);
	Require(pool.LegacyFreeHead() == 0 && (pool.PackedID(0) & DATA_ARRAY_KEY_MASK) == 0);
	Item* reused = pool.DataArrayAlloc();
	Require(reused == first && reused->value == 17);
	Require(pool.DataArrayGetID(reused) == (1003U << 16));
	Item* current = nullptr;
	unsigned scanCursor = 0;
	Require(pool.IterateNext(scanCursor, current) && current == reused);
	Require(pool.IterateNext(scanCursor, current) && current == second);
	Require(!pool.IterateNext(scanCursor, current));
	pool.RestoreNextKey(65535);
	Item* lastGeneration = pool.DataArrayAlloc();
	Require(pool.DataArrayGetID(lastGeneration) == 0xffff0002U);
	Require(pool.NextKey() == 1);
	Item* wrapped = pool.DataArrayAlloc();
	Require(pool.DataArrayGetID(wrapped) == 0x00010003U);

	pool.BeginLoad(3, pool.NextKey());
	Require(pool.DataArrayPrepareItemForLoad(0, 0x12340000U) != nullptr);
	Require(pool.DataArrayPrepareItemForLoad(1, 3U) == nullptr);
	Require(pool.DataArrayPrepareItemForLoad(2, 0xabcd0002U) != nullptr);
	Require(pool.PackedID(0) == 0x12340000U);
	Require(!(pool.PackedID(1) & DATA_ARRAY_KEY_MASK));
	Require(pool.PackedID(2) == 0xabcd0002U);
	pool.DataArrayRepairAfterFailedLoad();
	Require(pool.Size() == 2 && pool.LegacyFreeHead() == 1);
	Require(!(pool.PackedID(1) & DATA_ARRAY_KEY_MASK));
	Require(pool.DataArrayAlloc() == &pool[1]);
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
	Require(pool.DataArrayAlloc() == &pool[2]);
	Require(pool.DataArrayAlloc() == &pool[1]);
	Require(pool.DataArrayAlloc() == &pool[4]);
	Require(pool.DataArrayAlloc() == &pool[5]);
	pool.DataArrayFree(&pool[4]);
	pool.DataArrayFree(&pool[5]);
	Require(pool.ScanEnd() == 4 && pool.AllocationEnd() == 6);
	Require(pool.DataArrayAlloc() == &pool[5] && pool.ScanEnd() == 6);
	Require(pool.DataArrayAlloc() == &pool[4]);
	pool.DataArrayFreeAll();
	Require(pool.ScanEnd() == 0);

	DataArray<ThrowingItem> throwing;
	throwing.DataArrayInitialize(2);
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

	DataArray<ReentrantItem> reentrant;
	reentrant.DataArrayInitialize(3);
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
		Require(reentrant.DataArrayAlloc() == &reentrant[0]);
	}
	std::puts("PASS: contiguous runs, layouts, IDs, generation wrap, LIFO, legacy load and reentrant failed construction");
}
