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
	static_assert(sizeof(Pool::DataArrayItem) == sizeof(DataArray<RunItem>::DataArrayItem));
	Pool pool;
	pool.DataArrayInitialize(2048, DataArrayKind::Attachments);
	Require(pool.Kind() == DataArrayKind::Attachments);
	Require(!pool.DataArrayAllocContiguous(3));

	// An unaligned save spans multiple buddy blocks. Overlap after a free prefix
	// must roll back the entire prefix without disturbing the restored ID.
	const unsigned saved = (42U << 16) | 63U;
	Require(pool.DataArrayRestoreContiguous(saved, 16));
	Require(!pool.DataArrayRestoreContiguous(saved - 7, 8));
	Require(pool.DataArrayTryToGet(saved) && pool.mSize == 16 && pool.mNextKey == 1001);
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
	Require(!RunItem::live && !pool.mSize);

	RunItem::failAt = 3;
	try
	{
		pool.DataArrayAllocContiguous(16);
		std::abort();
	}
	catch (const std::runtime_error&)
	{
		Require(!pool.mSize && !RunItem::live);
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
		Require(pool.mSize == 37 && !pool.DataArrayAllocContiguous(1));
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
	auto owner = pool.DataArrayRunHandle(id);
	auto slots = pool.DataArrayRun(owner);
	Require(slots.size() == 8 && slots.data() == pool.DataArrayRun(id).data());
	Require(pool.DataArrayRun(id + 1).empty());
	pool.DataArrayRunItem(slots.front().mItem, 7).value = 9;
	Require(slots.back().mItem.value == 9);
	pool.DataArrayFreeContiguous(owner);
	Require(!pool.mSize && pool.DataArrayRun(owner).empty());
	const auto replacement = pool.DataArrayAllocContiguous(8);
	Require(pool.DataArrayRun(id).empty() && pool.DataArrayRun(replacement).size() == 8);
	pool.DataArrayFreeContiguous(owner);
	Require(pool.mSize == 8);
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
	Require(pool.DataArrayRestoreContiguous(restored, 5) == &pool.mBlock[62].mItem);
	Require(!pool.DataArrayRestoreContiguous(restored - 1, 2));
	Require(!pool.DataArrayRestoreContiguous(restored + 3, 2));
	Require(!pool.DataArrayRestoreContiguous(0, 1) && !pool.DataArrayRestoreContiguous(restored, 100));
	Require(pool.mSize == 5 && pool.mNextKey == 1001 && pool.mBlock[62].mEnd == 67);
	Require(pool.DataArrayFreeContiguous(restored));
	Require(!pool.DataArrayAllocContiguous(0));
	Require(!pool.DataArrayAllocContiguous(256));
	const unsigned first = pool.DataArrayAllocContiguous(64);
	const unsigned middle = pool.DataArrayAllocContiguous(32);
	const unsigned last = pool.DataArrayAllocContiguous(32);
	Require(first == (1001U << 16) && middle == ((1002U << 16) | 64));
	Require(pool.mSize == 128 && RunItem::live == 128 && !pool.DataArrayAllocContiguous(1));
	Require(pool.mBlock[64].mEnd == 96 && pool.mBlock[96].mEnd == 128);
	Require(pool.DataArrayGetID(&pool.mBlock[64].mItem) == middle);
	for (unsigned i = 65; i < 96; ++i)
		Require(pool.mBlock[i].mEnd == 0 && pool.mBlock[i].mGeneration == 0);
	Require(!pool.DataArrayFreeContiguous(middle + 1));
	Require(pool.DataArrayFreeContiguous(middle) && !pool.DataArrayFreeContiguous(middle));
	Require(!pool.DataArrayAllocContiguous(64));
	Require(pool.DataArrayFreeContiguous(last));
	const unsigned merged = pool.DataArrayAllocContiguous(64);
	Require((merged & DATA_ARRAY_INDEX_MASK) == 64 && !pool.DataArrayTryToGet(middle));
	Require(!pool.DataArrayFreeContiguous(middle) && pool.mBlock[64].mEnd == 128);
	RunItem* item = nullptr;
	Require(pool.IterateNext(item) && item == pool.DataArrayTryToGet(first));
	Require(pool.IterateNext(item) && item == pool.DataArrayTryToGet(merged));
	Require(!pool.IterateNext(item));
	pool.DataArrayFreeAll();
	Require(!RunItem::live && !pool.mSize && !pool.mMaxUsedCount);
	RunItem::failAt = 64;
	try
	{
		pool.DataArrayAllocContiguous(128);
		std::abort();
	}
	catch (const std::runtime_error&)
	{
		Require(!RunItem::live && !pool.mSize && !pool.mMaxUsedCount);
	}
	RunItem::failAt = -1;
	Require(pool.DataArrayAllocContiguous(128) && RunItem::live == 128);
	pool.DataArrayDispose();
	Require(!RunItem::live);
}

template <typename T>
struct OldSlot
{
	T item;
	unsigned int id;
};

template <typename T>
void CheckLayout()
{
	using Slot = typename DataArray<T>::DataArrayItem;
	using SmallPool = DataArray<T, 32>;
	static_assert(std::is_same_v<typename SmallPool::FreeStorage, std::array<unsigned short, 33>>);
	static_assert(sizeof(Slot) == sizeof(OldSlot<T>));
	static_assert(alignof(Slot) == alignof(OldSlot<T>));
	static_assert(offsetof(Slot, mEnd) == offsetof(OldSlot<T>, id));
	static_assert(offsetof(Slot, mGeneration) == offsetof(Slot, mEnd) + 2);
}
}

int main()
{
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
		Require(!pool.mBlock);
	}
	pool.DataArrayInitialize(8);
	pool.mBlock[0].mEnd = 0xbeef;
	pool.mBlock[1].mEnd = 0xcafe;
	Item* first = pool.DataArrayAlloc();
	Item* second = pool.DataArrayAlloc();
	const unsigned int firstID = pool.DataArrayGetID(first);
	const unsigned int secondID = pool.DataArrayGetID(second);
	Require(firstID == (1001U << 16));
	Require(secondID == ((1002U << 16) | 1U));
	Require(pool.DataArrayTryToGet(secondID) == second);
	Require(pool.mBlock[1].mEnd == 0xcafe);
	pool.DataArrayFree(first);
	Require(pool.DataArrayTryToGet(firstID) == nullptr);
	Require(pool.LegacyFreeHead() == 0 && pool.mBlock[0].mGeneration == 0);
	Item* reused = pool.DataArrayAlloc();
	Require(pool.mBlock[0].mEnd == 0xbeef);
	Require(reused == first && reused->value == 17);
	Require(pool.DataArrayGetID(reused) == (1003U << 16));
	Item* current = nullptr;
	Require(pool.IterateNext(current) && current == reused);
	Require(pool.IterateNext(current) && current == second);
	Require(!pool.IterateNext(current));
	pool.mNextKey = 65535;
	Item* lastGeneration = pool.DataArrayAlloc();
	Require(pool.DataArrayGetID(lastGeneration) == 0xffff0002U);
	Require(pool.mNextKey == 1);
	Item* wrapped = pool.DataArrayAlloc();
	Require(pool.DataArrayGetID(wrapped) == 0x00010003U);

	pool.DataArrayFreeAll();
	pool.mMaxUsedCount = 3;
	pool.mSize = 2;
	Require(pool.DataArrayPrepareItemForLoad(0, 0x12340000U) != nullptr);
	Require(pool.DataArrayPrepareItemForLoad(1, 3U) == nullptr);
	Require(pool.DataArrayPrepareItemForLoad(2, 0xabcd0002U) != nullptr);
	Require(pool.mBlock[0].PackedID(0) == 0x12340000U);
	Require(!pool.mBlock[1].mGeneration && pool.mBlock[1].mEnd == 0xcafe);
	Require(pool.mBlock[2].PackedID(2) == 0xabcd0002U);
	pool.DataArrayRepairAfterFailedLoad();
	Require(pool.mSize == 2 && pool.LegacyFreeHead() == 1);
	Require(!pool.mBlock[1].mGeneration && pool.mBlock[1].mEnd == 0xcafe);
	Require(pool.DataArrayAlloc() == &pool.mBlock[1].mItem);
	pool.DataArrayFreeAll();

	pool.mMaxUsedCount = 5;
	pool.mSize = 2;
	Require(pool.DataArrayPrepareItemForLoad(0, 0x12340000U) != nullptr);
	Require(pool.DataArrayPrepareItemForLoad(1, 4) == nullptr);
	Require(pool.DataArrayPrepareItemForLoad(2, 1) == nullptr);
	Require(pool.DataArrayPrepareItemForLoad(3, 0x12350003U) != nullptr);
	Require(pool.DataArrayPrepareItemForLoad(4, 5) == nullptr);
	const unsigned links[] = {0, 4, 1, 0, 5};
	pool.DataArrayRestoreFreeStack(2, [&](unsigned i) { return links[i]; });
	const auto freeSlots = pool.FreeSlots();
	Require(freeSlots.size() == 3 && freeSlots[0] == 4 && freeSlots[1] == 1 && freeSlots[2] == 2);
	Require(pool.DataArrayAlloc() == &pool.mBlock[2].mItem);
	Require(pool.DataArrayAlloc() == &pool.mBlock[1].mItem);
	Require(pool.DataArrayAlloc() == &pool.mBlock[4].mItem);
	Require(pool.DataArrayAlloc() == &pool.mBlock[5].mItem);
	pool.DataArrayFreeAll();

	DataArray<ThrowingItem> throwing;
	throwing.DataArrayInitialize(2);
	try
	{
		throwing.DataArrayAlloc();
		std::abort();
	}
	catch (const std::runtime_error&)
	{
		Require(throwing.mSize == 0 && throwing.mMaxUsedCount == 0);
		Require(throwing.mBlock[0].mGeneration == 0);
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
		Require(reentrant.mSize == 1 && reentrant.mMaxUsedCount == 2 && reentrant.LegacyFreeHead() == 0);
		Require(reentrant.DataArrayAlloc() == &reentrant.mBlock[0].mItem);
	}
	std::puts("PASS: contiguous runs, layouts, IDs, generation wrap, LIFO, legacy load and reentrant failed construction");
}
