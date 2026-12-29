#include "Sexy.TodLib/MemoryPool.h"
#include "Sexy.TodLib/ObjectPool.h"
#include "Sexy.TodLib/PagedPool.inl"
#include "GameConstants.h"
#include "Lawn/System/PlayerInfo.h"
#include "Sexy.TodLib/OrderedSlotIndex.h"
#include "../reference/legacy-data-array/DataArray.h"
#include "Sexy.TodLib/Attachment.h"
#include "Sexy.TodLib/BuddyObjectPool.h"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

namespace
{
void Require(bool condition, const char* message = "Pool check failed")
{
    if (!condition)
    {
        std::fprintf(stderr, "%s\n", message);
        std::abort();
    }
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
concept CanAllocateForwarded = requires(legacy::DataArray<ForwardedItem, 1>& pool, Args&&... args)
{
	pool.DataArrayAlloc(std::forward<Args>(args)...);
};
static_assert(CanAllocateForwarded<int&, std::unique_ptr<int>>);
static_assert(!CanAllocateForwarded<>);
static_assert(!CanAllocateForwarded<int, std::unique_ptr<int>>);
static_assert(!CanAllocateForwarded<int&, std::unique_ptr<int>&>);

void CheckForwardedConstruction()
{
	legacy::DataArray<ForwardedItem, 1> pool;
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
	static inline legacy::DataArray<ReentrantItem, 3>* sPool = nullptr;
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

void CheckMissingStorage(auto& pool, unsigned slot)
{
    try
    {
        (void)pool[slot];
        std::abort();
    }
    catch (const std::out_of_range&) {}
}

void TestBuddyObjectPool()
{
    auto storage = std::make_unique<BuddyObjectPool<std::uint64_t, 65536, 64>>();
    auto& pool = *storage;
    CheckMissingStorage(pool, pool.MaxSize());
    CheckMissingStorage(std::as_const(pool), UINT32_MAX);
    Require(!pool.AllocationEnd() && !pool.Size(), "Pool must start empty");
    Require(pool.Alloc(4) == 0 && pool.Alloc(4) == 4 && !pool.GrowInPlace(0, 8) &&
        !pool.GrowInPlace(4, 8) && pool.Size() == 8, "Growth overlapped a live buddy");
    pool[0] = 42;
    Require(pool.Free(4) && pool.GrowInPlace(0, 64) && pool[0] == 42 &&
        pool.Size() == 64 && pool.Free(0) && !pool.AllocationEnd(), "Stable buddy growth failed");
    Require(pool.InvalidID == UINT32_MAX, "Allocation failure must return -1");
    Require(pool.Alloc(0) == pool.InvalidID && pool.Alloc(65) == pool.InvalidID, "Invalid block size");
    Require(pool.Alloc(9) == 0 && pool.Run(0).size() == 9 && pool.Size() == 16 &&
        pool.AllocationEnd() == 64 && !pool.Free(1) && !pool.Free(9), "Invalid padding or alignment");
    Require(pool.Alloc(48) == 64 && pool.Alloc(64) == 128, "Watermark growth failed");
    Require(pool.Free(64) && pool.AllocationEnd() == 192 && pool.Alloc(64) == 64,
        "Interior block was not reused");
    Require(pool.Free(64) && pool.Free(128) && pool.AllocationEnd() == 64,
        "Did not trim consecutive tail blocks");
    Require(pool.RestoreAt(65535, 1) == 65535 && pool.AllocationEnd() == 65536 &&
        pool.RestoreAt(65532, 3) == pool.InvalidID && pool.RestoreAt(9, 1) == pool.InvalidID && pool.RestoreAt(65535, 2) == pool.InvalidID,
        "Restore overlap or high slot failure");
    Require(pool.Free(65535) && pool.AllocationEnd() == 64 && pool.Free(0) &&
        !pool.AllocationEnd() && !pool.Size() && !pool.Free(0), "Tail did not collapse");

    // Exercise all sizes against an independent occupancy model.
    std::vector<bool> used(65536);
    std::vector<std::pair<unsigned, unsigned>> live;
    unsigned random = 42;
    const auto next = [&] { return random = random * 1664525u + 1013904223u; };
    unsigned reserved = 0;
    for (unsigned step = 0; step < 30000; ++step)
    {
        if (live.empty() || next() % 100 < 57)
        {
            const unsigned count = 1 + (next() >> 16) % 64;
            const unsigned width = std::bit_ceil(count);
            const unsigned first = pool.Alloc(count);
            if (first == pool.InvalidID)
            {
                for (unsigned i = 0; i < used.size(); i += width)
                    Require(std::find(used.begin()+i, used.begin()+i+width, true) != used.begin()+i+width,
                        "Missed an available aligned block");
                continue;
            }
            Require(first % width == 0 && first + width <= used.size(), "Misaligned run");
            for (unsigned i = first; i < first + width; ++i)
            {
                Require(!used[i], "Overlapping runs");
                used[i] = true;
            }
            live.emplace_back(first, width);
            reserved += width;
        }
        else
        {
            auto& entry = live[next() % live.size()];
            const auto [first, width] = entry;
            Require(pool.Free(first), "Run could not be freed");
            std::fill_n(used.begin()+first, width, false);
            reserved -= width;
            entry = live.back();
            live.pop_back();
        }
        const auto last = std::find(used.rbegin(), used.rend(), true);
        const auto end = used.size() - (last - used.rbegin());
        Require(pool.AllocationEnd() == ((end + 63) & ~size_t(63)) && pool.Size() == reserved,
            "Watermark or occupied count mismatch");
    }
    for (const auto& entry : live)
        Require(pool.Free(entry.first), "Failed to return final run");
    Require(!pool.AllocationEnd(), "Nonzero final watermark");
}

void CheckFullPool(auto& pool)
{
    Require(pool.Size() == pool.MaxSize());
    const auto end = pool.AllocationEnd();
    try
    {
        (void)pool.Alloc();
        std::abort();
    }
    catch (const std::bad_alloc&)
    {
        Require(pool.Size() == pool.MaxSize());
        Require(pool.AllocationEnd() == end);
    }
}

void CheckAttachmentPool()
{
    ParticleClusterPool pool;
    for (unsigned i = 0; i < pool.MaxSize(); ++i)
    {
        Require(pool.Alloc() == i);
        Require(pool[i].mAttachment == NO_ATTACHMENT);
    }
    CheckFullPool(pool);
    pool[5].mAttachment = 3;
    pool[5].mDontDrawIfParentHidden = true;
    Require(pool.Free(5) && pool.Alloc() == 5);
    Require(!pool[5].mDontDrawIfParentHidden && pool[5].mAttachment == NO_ATTACHMENT);
    for (unsigned i = 0; i < pool.MaxSize(); ++i)
        Require(pool.Free(i));
    Require(!pool.Size() && !pool.AllocationEnd());
}

template<unsigned Capacity>
concept CanFormOrdinaryPool = requires { typename legacy::DataArray<Item, Capacity>; };

static_assert(CanFormOrdinaryPool<65536>);
static_assert(!CanFormOrdinaryPool<0>);
static_assert(!CanFormOrdinaryPool<65537>);
static_assert(std::is_same_v<legacy::DataArray<Item, 37>::FreeStorage, legacy::DataArrayFreeStack<37>>);
template <typename T>
void CheckLayout()
{
	using SmallPool = legacy::DataArray<T, 32>;
	static_assert(std::is_same_v<typename SmallPool::FreeStorage, legacy::DataArrayFreeStack<32>>);
	static_assert(std::is_same_v<typename SmallPool::value_type*, T*>);
	static_assert(std::is_standard_layout_v<SmallPool>);
}

void CheckAllocationFrontier()
{
	legacy::DataArray<Item, 16> pool;
	pool.DataArrayInitialize();
	for (unsigned i = 0; i < 16; ++i)
		Require(pool.DataArrayAlloc());
	for (unsigned i = 2; i < 16; ++i)
		Require(pool.DataArrayFree(pool.PackedID(i)));
	Require(pool.AllocationEnd() == 16 && pool.FreeSlots().size() == 14);
	for (unsigned i = 16; i-- > 2;)
		Require((pool.DataArrayAlloc() & legacy::DATA_ARRAY_INDEX_MASK) == i);
}

void CheckSlotBoundaries()
{
	constexpr unsigned high = 65536;
	using Ordinary = legacy::DataArray<Item, high>;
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
}

void CheckDeferredFree()
{
    legacy::DataArray<Item, 128, unsigned> pool;
    pool.DataArrayInitialize();
    for (unsigned slot = 0; slot < 128; ++slot)
        Require(pool.SlotOf(pool.DataArrayAlloc()) == slot);

    const auto release = [&] {
        pool.CollectPending([](unsigned, Item&) {});
    };
    pool.Column<unsigned>()[9] = 77;
    Require(pool.DeferFree(pool.PackedID(9)) && pool.DeferFree(pool.PackedID(2)));
    Require(!pool.DeferFree(pool.PackedID(9)) && pool.IsPending(9) && !pool.IsPending(3));
    Require(pool.DataArrayAlloc() == pool.InvalidID && pool.Column<unsigned>()[9] == 77);
    const auto old = pool.PackedID(9);
    Require(pool.Size() == 128 && pool.DataArrayTryToGet(old));
    release();
    Require(!pool.DataArrayTryToGet(old) && !pool.HasPending() && pool.Column<unsigned>()[9] == 0);
    Require(pool.SlotOf(pool.DataArrayAlloc()) == 9 && pool.SlotOf(pool.DataArrayAlloc()) == 2);

    pool.DeferFree(pool.PackedID(4));
    pool.DeferFree(pool.PackedID(5));
    Require(pool.DataArrayFree(pool.PackedID(4)));
    const auto replacement = pool.DataArrayAlloc();
    Require(pool.SlotOf(replacement) == 4 && !pool.IsPending(4) && pool.IsPending(5));
    release();
    Require(pool.DataArrayTryToGet(replacement) && pool.SlotOf(pool.DataArrayAlloc()) == 5);

    for (unsigned count : {0u, 1u, 10u, 11u, 95u, 128u})
    {
        for (unsigned i = 0; i < count; ++i)
            pool.DeferFree(pool.PackedID((i * 53 + 63) % 128));
        release();
        const auto slots = pool.FreeSlots();
        Require(slots.size() == count && std::is_sorted(slots.begin(), slots.end()));
        for (unsigned i = count; i > 0; --i)
            Require(pool.SlotOf(pool.DataArrayAlloc()) == slots[i - 1]);
    }
    pool.DeferFree(pool.PackedID(0));
    pool.DataArrayFreeAll();
    pool.BeginLoad(1, 2);
    pool.DataArrayPrepareItemForLoad(0, 0x10000U);
    release();
    Require(pool.Size() == 1 && pool.AllocationEnd() == 1);
}

void CheckIndexed()
{
	legacy::DataArray<Item, 8> pool;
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
static_assert(HasAllocationCheck<legacy::DataArray<Item, 8>>);

void CheckOwnerUpdates()
{
	legacy::DataArray<Item, 8> pool;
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

template<unsigned Capacity>
struct Positions
{
    std::array<float, Capacity> x{};
};

template<unsigned Capacity>
struct Velocities
{
    std::array<float, Capacity> dx{};
};

template<unsigned Capacity>
struct Counters
{
    std::array<unsigned, Capacity> counters{};
    unsigned active = 0;
    void Construct(unsigned slot)
    {
        ++active;
        counters[slot] = 10;
    }
    void Destroy(unsigned slot) noexcept
    {
        --active;
        counters[slot] = 0;
    }
};

void CheckEqualColumns()
{
    ObjectPool<16, Positions, Velocities> motion;
    const auto slot = motion.Alloc();
    motion.x[slot] = 2;
    motion.dx[slot] = 3;
    Require(motion.x[slot] + motion.dx[slot] == 5 && motion.Free(slot));

    DataArray<16, Velocities, Positions> checked;
    const auto id = checked.Alloc();
    checked.x[checked.SlotOf(id)] = 4;
    Require(checked.IsValid(id) && checked.Free(id) && !checked.IsValid(id));

    using Pool = ObjectPool<8, Counters, Objects<ForwardedItem>::Column, Positions>;
    Pool pool;
    int owner = 0;
    try
    {
        (void)pool.Alloc<Objects<ForwardedItem>::Column>(owner, std::unique_ptr<int>{});
        std::abort();
    }
    catch (const std::runtime_error&)
    {
        Require(!pool.Size() && !pool.AllocationEnd() && !pool.active && !pool.counters[0]);
    }
    const auto item = pool.Alloc<Objects<ForwardedItem>::Column>(owner, std::make_unique<int>(42));
    Require(item == 0 && pool.active == 1 && pool.counters[item] == 10);
    Require(*pool[item].payload == 42 && pool.Free(item) && !pool.active);

    ObjectPool<8, Objects<unsigned>::Column, Objects<int>::Column> numbers;
    const auto pair = numbers.Alloc<Objects<int>::Column>(-19);
    Require(*static_cast<Objects<unsigned>::Column<8>&>(numbers).Address(pair) == 0);
    Require(*static_cast<Objects<int>::Column<8>&>(numbers).Address(pair) == -19);
    Require(numbers.Free(pair));

    ObjectPool<8, Counters, Objects<RunItem>::Column> run;
    RunItem::failAt = 2;
    try
    {
        run.AllocContiguous(5);
        std::abort();
    }
    catch (const std::runtime_error&)
    {
        Require(!run.Size() && !run.AllocationEnd() && !run.active && !RunItem::live);
    }
    RunItem::failAt = -1;
}

template<class Pool>
concept HasFind = requires(Pool& pool) { pool.Find(0u); };

template<class Pool>
void CheckDirectAccess()
{
    static_assert(HasFind<Pool> == Pool::TracksGenerations);
    static_assert(HasFind<const Pool> == Pool::TracksGenerations);
    static_assert(std::is_same_v<decltype(std::declval<Pool&>()[0]), unsigned&>);
    static_assert(std::is_same_v<decltype(std::declval<const Pool&>()[0]), const unsigned&>);
    Pool pool;
    const auto id = pool.Alloc();
    const unsigned slot = pool.SlotOf(id);
    const auto& readOnly = std::as_const(pool);
    pool[slot] = 42;
    Require(readOnly[slot] == 42);
    // Trivial storage already exists above the watermark in the first allocation.
    pool[3] = 17;
    Require(readOnly[3] == 17 && !pool.IsAllocated(3) && pool.AllocationEnd() == 1);
    CheckMissingStorage(pool, pool.MaxSize());
    CheckMissingStorage(readOnly, UINT32_MAX);
    Require(pool.Free(id));
    const auto next = pool.Alloc();
    Require(pool.SlotOf(next) == slot);
    if constexpr (Pool::TracksGenerations)
    {
        Require(!pool.Find(id) && !readOnly.Find(id));
        Require(pool.Find(next) == &pool[slot] && readOnly.Find(next) == &readOnly[slot]);
    }
    Require(pool.Free(next));
}

template<class Pool>
void CheckPageDirectory()
{
    constexpr unsigned pageSize = Pool::SlotCount / 256;
    constexpr auto slotFor = [](unsigned ordinal) {
        return ((ordinal / pageSize) << 16) | (ordinal % pageSize);
    };
    constexpr unsigned lastSlot = slotFor(Pool::SlotCount - 1);
    static_assert(!std::is_base_of_v<ObjectPool<pageSize>, Pool>);
    Pool pool;
    Require(!pool.Size() && !pool.AllocationEnd());
    CheckMissingStorage(pool, 0);
    Require(!pool.Free(UINT32_MAX) && !pool.IsValid(UINT32_MAX));
    try
    {
        (void)pool.PackedID(0);
        std::abort();
    }
    catch (const std::out_of_range&)
    {
        Require(!pool.Size());
    }
    std::vector<std::uint32_t> ids(Pool::SlotCount);
    for (unsigned i = 0; i < ids.size(); ++i)
    {
        const auto id = pool.Alloc();
        ids[i] = id;
        const auto slot = slotFor(i);
        Require(pool.SlotOf(id) == slot && pool.AllocationEnd() == slot + 1);
        Require(pool.PackedID(slot) == id && pool.IsValid(id));
        pool[slot] = i;
    }
    CheckFullPool(pool);
    Require(pool.AllocationEnd() == lastSlot + 1);
    for (unsigned page = 0; page < 256; ++page)
    {
        const unsigned firstGroup = (page << 16) / 64;
        for (unsigned local = 0; local < pageSize; local += 64)
        {
            const unsigned count = std::min(pageSize - local, 64u);
            Require(pool.AllocatedMask(firstGroup + local / 64) == (UINT64_MAX >> (64 - count)));
        }
        Require(!pool.AllocatedMask(firstGroup + (pageSize + 63) / 64));
    }
    Require(!pool.AllocatedMask(UINT32_MAX));
    Require(!pool.IsValid(UINT32_MAX) && !pool.Free(UINT32_MAX));
    for (unsigned invalid : {pageSize, 0x00001000u, 0x01000000u})
    {
        Require(!pool.IsAllocated(invalid));
        CheckMissingStorage(pool, invalid);
    }
    if constexpr (Pool::TracksGenerations)
    {
        constexpr auto last = (255u << 12) | (pageSize - 1);
        Require(ids[0] == 0 && ids.back() == last && ids[pageSize] == (1u << 12));
        if constexpr (pageSize < 4096)
            Require(!pool.Find(pageSize) && !pool.Free(pageSize));
        for (unsigned generation = 1; generation <= 4095; ++generation)
        {
            const auto previous = ids.back();
            Require(pool.Free(previous));
            ids.back() = pool.Alloc();
            Require(ids.back() == ((generation << 20) | last));
            Require(pool.Find(ids.back()) == &pool[lastSlot] && !pool.Find(previous));
            Require(pool.PackedID(lastSlot) == ids.back());
        }
        if constexpr (pageSize == 4096)
            Require(ids.back() == UINT32_MAX && pool.IsValid(UINT32_MAX));
        *pool.Find(ids.back()) = 99;
        CheckFullPool(pool);
        Require(*pool.Find(ids.back()) == 99 && pool.Free(ids.back()));
        ids.back() = pool.Alloc();
        Require(ids.back() == last && !pool.IsValid(UINT32_MAX) && !pool.Free(UINT32_MAX));
    }
    else
    {
        Require(ids[pageSize] == 0x00010000u && ids.back() == lastSlot);
        for (unsigned bad : {pageSize, 0x00001000u, 0x01000000u, lastSlot + 1})
            Require(!pool.IsValid(bad) && !pool.Free(bad));
    }

    constexpr auto middle = 127u * pageSize + pageSize / 2;
    for (auto index : {Pool::SlotCount - 1, middle, 0u})
        Require(pool.Free(ids[index]));
    Require(pool.AllocationEnd() == slotFor(Pool::SlotCount - 2) + 1);
    for (auto index : {0u, middle, Pool::SlotCount - 1})
    {
        const auto previous = ids[index];
        ids[index] = pool.Alloc();
        Require(pool.SlotOf(ids[index]) == slotFor(index));
        if constexpr (Pool::TracksGenerations)
            Require(!pool.IsValid(previous));
    }
    CheckFullPool(pool);
    auto& high = pool[lastSlot];
    high = 77;
    const auto releasePage = [&](unsigned page) {
        for (unsigned i = page * pageSize; i < (page + 1) * pageSize; ++i)
            Require(pool.Free(ids[i]));
    };
    auto* const middlePage = &pool[slotFor(18 * pageSize)];
    releasePage(18);
    releasePage(2);
    Require(&pool[slotFor(18 * pageSize)] == middlePage);
    Require(!pool.IsValid(ids[18 * pageSize]));
    for (unsigned p : {2u, 18u})
    {
        for (unsigned i = p * pageSize; i < (p + 1) * pageSize; ++i)
        {
            const auto previous = ids[i];
            ids[i] = pool.Alloc();
            Require(pool.SlotOf(ids[i]) == slotFor(i));
            if constexpr (Pool::TracksGenerations)
                Require(!pool.Find(previous));
        }
    }
    // Empty interior pages stay resident regardless of release order.
    releasePage(20);
    releasePage(18);
    Require(&pool[slotFor(18 * pageSize)] == middlePage);
    Require(&std::as_const(pool)[lastSlot] == &high && high == 77);
    unsigned visited = 0;
    for (const unsigned slot : AllocatedSlots(std::as_const(pool)))
    {
        if (visited == 18 * pageSize || visited == 20 * pageSize)
            visited += pageSize;
        Require(slot == slotFor(visited++), "Paged scan returned a hole or a packed ID");
    }
    Require(visited == ids.size());

    for (unsigned i = 0; i < ids.size(); ++i)
    {
        const auto slot = slotFor(i);
        const bool occupied = i / pageSize != 20 && i / pageSize != 18;
        Require(pool.IsAllocated(slot) == occupied);
        Require(((pool.AllocatedMask(slot / 64) >> (slot % 64)) & 1u) == occupied);
        if (occupied)
            Require(pool.Free(ids[i]));
    }
    Require(!pool.Size() && !pool.AllocationEnd());
    CheckMissingStorage(pool, slotFor(pageSize));
}

template<unsigned>
struct CountPages
{
    static inline unsigned live = 0;
    CountPages() { ++live; }
    ~CountPages() { --live; }
};

template<bool Checked>
void CheckPageTail()
{
    using Page = std::conditional_t<Checked,
        DataArray<1, CountPages, Objects<unsigned>::Column>, ObjectPool<1, CountPages, Objects<unsigned>::Column>>;
    using Pool = PagedPool<Page, SlotEncoding::PageInHighWord>;
    constexpr unsigned stride = 1u << Pool::SlotPageShift;
    const auto& pages = CountPages<1>::live;
    {
        Pool pool;
        Require(!pages && pool.RestoreAt(4 * stride) && pages == 5);
        const auto lastID = pool.PackedID(4 * stride);
        for (unsigned i = 0; i < 4; ++i)
            Require(pool.SlotOf(pool.Alloc()) == i * stride);

        // 11111 -> 11101 -> 11100. Keep page 3 and release only page 4.
        const auto spareID = pool.PackedID(3 * stride);
        Require(pool.Free(spareID) && pages == 5);
        Require(pool.Free(lastID) && pages == 4 && pool.AllocationEnd() == 2 * stride + 1);
        CheckMissingStorage(pool, 4 * stride);
        const auto reused = pool.Alloc();
        Require(pool.SlotOf(reused) == 3 * stride && pages == 4);
        const auto recreated = pool.Alloc();
        Require(pool.SlotOf(recreated) == 4 * stride && pages == 5);
        if constexpr (Checked)
        {
            Require(reused != spareID && !pool.Find(spareID));
            Require(recreated == lastID && pool.Find(lastID) == &pool[4 * stride]);
        }

        for (unsigned slot : AllocatedSlots(pool))
            Require(pool.Free(pool.PackedID(slot)));
        Require(!pool.Size() && !pool.AllocationEnd() && pages == 1);
        Require(pool.RestoreAt(4 * stride) && pages == 5);
        Require(pool.Free(pool.PackedID(4 * stride)) && pages == 1);
    }
    Require(!pages);
}

struct BoundSlot
{
    unsigned slot;
    void BindPoolSlot(unsigned value) noexcept { slot = value; }
};

template<class Motion>
void CheckMotionFields()
{
    Motion motion;
    const auto first = motion.Alloc();
    const auto second = motion.Alloc();
    const auto slot = motion.SlotOf(second);
    motion.Field(slot, &Motion::Fields::x) = 1;
    motion.Field(slot, &Motion::Fields::dx) = 3;
    const auto& view = std::as_const(motion);
    Require(view.Field(slot, &Motion::Fields::x) + view.Field(slot, &Motion::Fields::dx) == 4);
    Require(view.Field(0, &Motion::Fields::x) == 0);
    Require(motion.Free(second) && motion.AllocationEnd() == 1 && motion.Free(first));
}

template<bool Checked, unsigned n>
void CheckGamePageOrder()
{
    using Page = std::conditional_t<Checked,
        DataArray<n, Objects<BoundSlot>::Column>, ObjectPool<n, Objects<BoundSlot>::Column>>;
    PagedPool<Page> pool;
    // An out-of-order restore leaves a full page between two partial pages.
    for (unsigned i = 3 * n; i-- > 0; )
        if (i != 2 && i != 65 && i != 2 * n + 1)
            Require(pool.RestoreAt(i) != pool.InvalidID);
    for (unsigned expected : {2u, 65u, 2 * n + 1})
    {
        const auto id = pool.Alloc();
        Require(pool.SlotOf(id) == expected && pool[expected].slot == expected);
    }
    const auto old = pool.PackedID(n + 4);
    Require(pool.Free(pool.PackedID(2 * n)) && pool.Free(old) && pool.Free(pool.PackedID(n + 7)));
    for (unsigned expected : {n + 4, n + 7, 2 * n})
        Require(pool.SlotOf(pool.Alloc()) == expected);
    if constexpr (Checked)
        Require(!pool.Find(old) && pool.Find(pool.PackedID(n + 4)) == &pool[n + 4]);
    unsigned next = 0;
    for (const auto slot : AllocatedSlots(pool))
        Require(slot == next++ && pool.Free(pool.PackedID(slot)));
    Require(next == 3 * n && !pool.Size() && !pool.AllocationEnd());

    // Mutate a word on the second page, then cross an empty page and trim the tail.
    for (const unsigned slot : {n + 70, n + 72, 3 * n + 4})
        Require(pool.SlotOf(pool.RestoreAt(slot)) == slot);
    constexpr unsigned expected[] = {n + 70, n + 71, 3 * n + 4};
    unsigned visited = 0;
    for (const auto slot : AllocatedSlots(pool))
    {
        Require(visited < std::size(expected) && slot == expected[visited++]);
        if (slot == n + 70)
        {
            Require(pool.Free(pool.PackedID(n + 72)));
            Require(pool.SlotOf(pool.RestoreAt(n + 71)) == n + 71);
        }
        Require(pool.Free(pool.PackedID(slot)));
    }
    Require(visited == std::size(expected) && !pool.Size() && !pool.AllocationEnd());
}

void CheckRowIndexes()
{
    IndexedDataArray<512, 2, 6, Objects<unsigned>::Column> flat;
    static_assert(sizeof(decltype(flat)::LocalSlot) == 2);
    const auto high = flat.RestoreAt(511);
    flat.SetIndex(511, 1, 5);
    Require(flat.IndexSlots(1, 5).front() == 511 && flat.Free(high) && flat.IndexSlots(1, 5).empty());

    struct TestPage final : IndexedDataArray<256, 2, 6, Objects<unsigned>::Column> {};
    PagedPool<TestPage> pool;
    static_assert(sizeof(decltype(pool)::LocalSlot) == 1);
    for (unsigned slot = 512; slot-- > 0;)
    {
        Require(pool.RestoreAt(slot) != pool.InvalidID);
        pool.SetIndex(slot, 0, 3);
    }
    for (unsigned page : {0u, 1u})
    {
        const auto entries = pool.PageSlots(page, 0, 3);
        Require(entries.size() == 256);
        for (unsigned i = 0; i < entries.size(); ++i)
            Require(entries[i] == i);
    }
    pool.SetIndex(511, 1, 2);
    pool.SetIndex(511, 1, 2);
    const unsigned expected[] = {511};
    Require(std::ranges::equal(pool.IndexSlots(1, 2), expected));
    Require(pool.IndexSlots(2, 0).empty() && pool.IndexSlots(0, 6).empty());
    Require(pool.PageSlots(0, 0, 3).size() == 256 && pool.PageSlots(1, 0, 3).size() == 255);
    Require(pool.PageSlots(1, 1, 2).size() == 1 && pool.PageSlots(1, 1, 2).front() == 255);
    for (const auto slot : AllocatedSlots(pool))
        Require(pool.FreeSlot(slot));
    Require(pool.ActivePageCount() == 0 && pool.PageSlots(1, 1, 2).empty());
    Require(pool.RestoreAt(511) != pool.InvalidID && pool.ActivePageCount() == 2);
    Require(pool.PageSlots(0, 0, 3).empty() && pool.PageSlots(1, 1, 2).empty());
    Require(!pool.Indexed(511) && pool.FreeSlot(511));
    Require(pool.RestoreAt(0) != pool.InvalidID && pool.RestoreAt(767) != pool.InvalidID);
    pool.SetIndex(767, 0, 0);
    pool.SetIndex(0, 0, 0);
    const unsigned sparse[] = {0, 767};
    Require(std::ranges::equal(pool.IndexSlots(0, 0), sparse));
    pool.ClearIndexes();
    Require(pool.IndexSlots(0, 0).empty() && !pool.Indexed(767) && pool.Size() == 2);
}

void CheckPagedColumns()
{
    CheckPageTail<false>();
    CheckPageTail<true>();
    CheckGamePageOrder<false, 128>();
    CheckGamePageOrder<true, 256>();
    CheckGamePageOrder<false, 512>();
    CheckGamePageOrder<false, 1024>();
    CheckGamePageOrder<false, 2048>();
    CheckGamePageOrder<false, 4096>();
    CheckDirectAccess<ObjectPool<8, Objects<unsigned>::Column>>();
    CheckDirectAccess<DataArray<8, Objects<unsigned>::Column>>();
    CheckDirectAccess<PagedObjectPool<8, Objects<unsigned>::Column>>();
    CheckDirectAccess<PagedDataArray<8, Objects<unsigned>::Column>>();
    CheckPageDirectory<PagedObjectPool<4096, Objects<unsigned>::Column>>();
    CheckPageDirectory<PagedDataArray<4096, Objects<unsigned>::Column>>();
    CheckPageDirectory<PagedObjectPool<65, Objects<unsigned>::Column>>();
    CheckPageDirectory<PagedDataArray<65, Objects<unsigned>::Column>>();
    CheckPageDirectory<PagedObjectPool<1, Objects<unsigned>::Column>>();
    CheckPageDirectory<PagedDataArray<1, Objects<unsigned>::Column>>();
    CheckMotionFields<DataArray<8, Positions, Velocities>>();
    CheckMotionFields<PagedDataArray<1, Positions, Velocities>>();
    PagedDataArray<1024, Positions, Velocities> motion;
    for (unsigned generation = 0; generation <= 4096; ++generation)
    {
        const auto id = motion.Alloc();
        Require(id == ((generation & 4095u) << 20) && motion.IsValid(id));
        Require(motion.Free(id) && !motion.IsValid(id));
    }

    PagedDataArray<3, Objects<BoundSlot>::Column> bound;
    const auto first = bound.Alloc();
    const auto second = bound.Alloc();
    const auto third = bound.Alloc();
    const auto fourth = bound.Alloc();
    Require(fourth == 0x00001000u && bound.SlotOf(fourth) == 0x00010000u);
    Require(bound.Find(fourth)->slot == 0x00010000u);
    Require(bound.Free(first) && bound.Free(second) && bound.Free(third) && bound.Free(fourth));

    DataArray<2, Objects<int>::Column> flat;
    static_assert(std::is_same_v<decltype(flat.AllocSlot(1)), std::uint16_t>);
    const auto raw = flat.AllocSlot(17);
    const auto old = flat.PackedID(raw);
    Require(flat[raw] == 17 && flat.FreeSlot(raw) && !flat.FreeSlot(raw));
    Require(flat.AllocSlot(42) == raw && flat[raw] == 42 && !flat.Find(old));
    Require(flat.PackedID(raw) == (1u << DATA_ARRAY_KEY_SHIFT));
    Require(!flat.FreeSlot(flat.PackedID(raw)) && flat.Free(flat.PackedID(raw)));

    PagedDataArray<1, Objects<BoundSlot>::Column> pages;
    static_assert(std::is_same_v<decltype(pages.AllocSlot()), std::uint32_t>);
    const auto lo = pages.AllocSlot();
    const auto hi = pages.AllocSlot();
    const auto previous = pages.PackedID(hi);
    Require(hi == 0x10000 && previous == 0x1000 && pages[hi].slot == hi);
    Require(!pages.FreeSlot(previous) && pages.FreeSlot(lo) && pages.FreeSlot(hi));
    Require(!pages.FreeSlot(hi) && pages.RestoreAt(hi) && !pages.RestoreAt(hi));
    // Both pages emptied, so only page zero survived. Page one starts at generation zero.
    Require(pages.PackedID(hi) == previous && pages.Find(previous) == &pages[hi]);
    Require(pages.Find(pages.PackedID(hi)) == &pages[hi] && pages.FreeSlot(hi));

    PagedObjectPool<4096, Counters, Objects<RunItem>::Column> objects;
    RunItem::failAt = 4095;
    for (unsigned i = 0; i < 4095; ++i)
        Require(objects.Alloc() == i);
    try
    {
        (void)objects.Alloc();
        std::abort();
    }
    catch (const std::runtime_error&)
    {
        Require(objects.Size() == 4095 && objects.AllocationEnd() == 4095 && RunItem::live == 4095);
    }
    RunItem::failAt = -1;
    Require(objects.Alloc() == 4095);
    for (unsigned i = 0; i < 4096; ++i)
        Require(objects.Free(i));
    Require(!RunItem::live);
}

void CheckDataArray()
{
    using Pool = DataArray<4096, Positions, Objects<unsigned>::Column, Velocities>;
    static_assert(!std::is_polymorphic_v<Pool> && !std::has_virtual_destructor_v<Pool>);
    static_assert(!std::is_convertible_v<Pool*, ObjectPool<4096, Objects<unsigned>::Column>*>);
    Pool pool;
    const auto first = pool.Alloc();
    const auto second = pool.Alloc();
    const auto tail = pool.RestoreAt(4095);
    constexpr unsigned generationStep = 1u << DATA_ARRAY_KEY_SHIFT;
    static_assert(PLANTID_NULL == UINT32_MAX && ZOMBIEID_NULL == UINT32_MAX);
    static_assert(generationStep == 0x10000u && DATA_ARRAY_ID_MASK == 0x0fff0fffu);
    static_assert(std::is_same_v<decltype(Pool::SlotOf(0)), std::uint16_t>);
    Require(Pool::SlotOf(0x0fff0fffu) == 0x0fffu && Pool::SlotOf(0x1000u) == UINT16_MAX);
    Require(first == 0 && second == 1 && tail == 4095 && pool.Find(0) == &pool[0]);
    for (auto padding : {0x1000u, 0x10000000u, 0xf000f000u})
        Require(!pool.Find(padding) && !pool.Free(padding) && pool.Find(0) == &pool[0]);
    Require(pool.Size() == 3 && pool.AllocationEnd() == 4096);
    Require(pool.RestoreAt(4095) == Pool::InvalidID && pool.Find(tail));
    pool.x[Pool::SlotOf(tail)] = 4;
    pool.dx[Pool::SlotOf(tail)] = 5;
    Require(pool.Free(first) && pool.Free(second));
    Require(!pool.Find(first + generationStep) && !pool.Free(first + generationStep),
        "A vacant slot accepted its upcoming generation");
    auto next = pool.Alloc();
    Require(next == first + generationStep && pool.PackedID(0) == next);
    Require(!pool.Find(0) && !pool.Find(first) && !pool.Free(first) && pool.Find(next));
    Require(!pool.Find(Pool::InvalidID) && pool.PackedID(1) == Pool::InvalidID);
    Require(pool.x[4095] + pool.dx[4095] == 9);
    Require(pool.Free(tail) && pool.AllocationEnd() == 1);
    const auto restored = pool.RestoreAt(4095);
    Require(restored == tail + generationStep && !pool.Find(tail) && pool.Free(restored),
        "Tail trimming or restoration reset a slot generation");

    // Cycle slot 0 through the wrap while slot 1 stays vacant.
    for (unsigned generation = 1; generation <= DATA_ARRAY_GENERATION_MASK; ++generation)
    {
        Require(next == generation * generationStep && pool.Free(next));
        next = pool.Alloc();
    }
    Require(next == 0 && pool.Find(next), "The 12-bit generation must wrap to zero");
    const auto cold = pool.Alloc();
    Require(cold == second + generationStep && !pool.Find(second) && pool.Free(cold),
        "Reusing another slot advanced the idle slot generation");
    Require(pool.Free(next) && !pool.AllocationEnd());

    Require(pool.RestoreID(0x10000000u) == Pool::InvalidID &&
            pool.RestoreID(0x00001000u) == Pool::InvalidID && !pool.Size());
    Require(pool.RestoreID(0) == 0 && pool.RestoreID(0x0fff0fffu) == 0x0fff0fffu);
    Require(pool.Find(0) && pool.Find(0x0fff0fffu) && pool.Free(0x0fff0fffu));
    Require(pool.RestoreAt(4095) == 4095 && pool.Free(4095) && pool.Free(0));

    std::array<unsigned, 4096> ids;
    for (auto& id : ids)
        id = pool.Alloc();
    CheckFullPool(pool);
    for (auto id : ids)
        Require(pool.Find(id) && pool.PackedID(Pool::SlotOf(id)) == id);
    const auto released = ids[123];
    Require(pool.Free(released));
    ids[123] = pool.Alloc();
    Require(Pool::SlotOf(ids[123]) == 123 && !pool.Find(released) && pool.Find(ids[123]));
    for (auto id : ids)
        Require(pool.Free(id));
}

void CheckSlotScan()
{
    ObjectPool<195, Objects<unsigned>::Column> pool;
    for (unsigned i : {0u, 3u, 63u, 64u, 65u, 193u})
        Require(pool.AllocAt(i) == i);

    // The next candidate can be removed or created in the current word.
    // Replacing an earlier slot must not revisit it, even across a nested scan.
    unsigned visited = 0;
    constexpr unsigned expected[] = {0, 1, 63, 65, 194};
    for (const unsigned slot : AllocatedSlots(pool))
    {
        Require(visited < std::size(expected) && slot == expected[visited++]);
        if (slot == 0)
            Require(pool.Free(3) && pool.AllocAt(1) == 1);
        if (slot == 1)
        {
            Require(pool.AllocAt(0) == 0);
            unsigned count = 0;
            for (const unsigned other : AllocatedSlots(pool))
            {
                Require(pool.IsAllocated(other));
                ++count;
            }
            Require(count == pool.Size());
        }
        if (slot == 63)
            Require(pool.Free(64));
        if (slot == 65)
            Require(pool.Free(193) && pool.AllocAt(194) == 194);
        Require(pool.Free(slot));
    }
    Require(visited == std::size(expected));
    Require(pool.Size() == 1 && pool.Free(0));
    for ([[maybe_unused]] const unsigned slot : AllocatedSlots(pool))
        Require(false, "Empty scan returned a slot");
}

void CheckObjectPoolGroups()
{
    ObjectPool<4096, Objects<unsigned>::Column> pool;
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
    CheckFullPool(pool);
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
    ObjectPool<GARDEN_GIFT_CAPACITY, Objects<PottedPlant>::Column> pool;
    for (unsigned i = 0; i < GARDEN_GIFT_CAPACITY; ++i)
        Require(pool.Alloc() == i);
    CheckFullPool(pool);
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
    CheckSlotScan();
    CheckObjectPoolGroups();
    CheckDataArray();
    CheckEqualColumns();
    CheckRowIndexes();
    CheckPagedColumns();
	CheckAllocationFrontier();
	TestBuddyObjectPool();
	CheckAttachmentPool();
	CheckSlotBoundaries();
	CheckDeferredFree();
	CheckOwnerUpdates();
	CheckIndexed();
	CheckLayout<Item>();
	CheckForwardedConstruction();
	CheckMemoryPool();
	CheckLayout<ByteItem>();
	static_assert(std::endian::native == std::endian::little);
	legacy::DataArray<Item, 8> pool;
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
	Require(pool.LegacyFreeHead() == 0 && (pool.PackedID(0) & legacy::DATA_ARRAY_KEY_MASK) == 0);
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
	Require(!(pool.PackedID(1) & legacy::DATA_ARRAY_KEY_MASK));
	Require(pool.PackedID(2) == 0xabcd0002U);
	pool.DataArrayRepairAfterFailedLoad();
	Require(pool.Size() == 2 && pool.LegacyFreeHead() == 1);
	Require(!(pool.PackedID(1) & legacy::DATA_ARRAY_KEY_MASK));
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

	legacy::DataArray<ThrowingItem, 2> throwing;
	throwing.DataArrayInitialize();
	try
	{
		throwing.DataArrayAlloc();
		std::abort();
	}
	catch (const std::runtime_error&)
	{
		Require(throwing.Size() == 0 && throwing.AllocationEnd() == 0);
		Require((throwing.PackedID(0) & legacy::DATA_ARRAY_KEY_MASK) == 0);
	}

	legacy::DataArray<ReentrantItem, 3> reentrant;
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
	std::puts("PASS: flat and paged columns, rollback, ID wrap, contiguous runs, LIFO and legacy load");
}
