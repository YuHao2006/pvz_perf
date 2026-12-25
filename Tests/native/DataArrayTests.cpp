#include "Sexy.TodLib/MemoryPool.h"
#include "Sexy.TodLib/ObjectPool.h"
#include "Sexy.TodLib/OptimizedDataArray.h"
#include "GameConstants.h"
#include "Lawn/System/PlayerInfo.h"
#include "Sexy.TodLib/OrderedSlotIndex.h"
#include "Sexy.TodLib/DataArray.h"
#include "Sexy.TodLib/Attachment.h"
#include "Sexy.TodLib/BuddyObjectPool.h"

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

void TestBuddyObjectPool()
{
    auto storage = std::make_unique<BuddyObjectPool<std::uint64_t, 65536, 64>>();
    auto& pool = *storage;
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

void CheckAttachmentPool()
{
    ParticleClusterPool pool;
    for (unsigned i = 0; i < pool.MaxSize(); ++i)
    {
        Require(pool.Alloc() == i);
        Require(!pool[i].mIncoming && pool[i].mNext == AttachParticleID::None);
    }
    Require(pool.Alloc() == pool.InvalidID);
    pool[5].mNext = static_cast<AttachParticleID>(3);
    pool[5].mDontDrawIfParentHidden = true;
    Require(pool.Free(5) && pool.Alloc() == 5);
    Require(!pool[5].mDontDrawIfParentHidden && pool[5].mNext == AttachParticleID::None);
    for (unsigned i = 0; i < pool.MaxSize(); ++i)
        Require(pool.Free(i));
    Require(!pool.Size() && !pool.AllocationEnd());
}

template<unsigned Capacity>
concept CanFormOrdinaryPool = requires { typename DataArray<Item, Capacity>; };

static_assert(CanFormOrdinaryPool<65536>);
static_assert(!CanFormOrdinaryPool<0>);
static_assert(!CanFormOrdinaryPool<65537>);
static_assert(std::is_same_v<DataArray<Item, 37>::FreeStorage, DataArrayFreeStack<37>>);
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
}

void CheckDeferredFree()
{
    DataArray<Item, 128, unsigned> pool;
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

void CheckOptimizedDataArray()
{
    using Pool = OptimizedDataArray<unsigned, 4096, Positions, Velocities>;
    static_assert(!std::is_polymorphic_v<Pool> && !std::has_virtual_destructor_v<Pool>);
    static_assert(!std::is_convertible_v<Pool*, ObjectPool<unsigned, 4096>*>);
    Pool pool;
    const auto first = pool.Alloc();
    const auto second = pool.Alloc();
    const auto tail = pool.RestoreAt(4095);
    constexpr unsigned generationStep = 1u << DATA_ARRAY_KEY_SHIFT;
    Require(first == generationStep && second == first + 1 && tail == first + 4095);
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
    for (unsigned generation = 2; generation <= UINT16_MAX; ++generation)
    {
        Require(next == generation * generationStep && pool.Free(next));
        next = pool.Alloc();
    }
    Require(next == first && pool.Find(next), "A wrapping generation must skip zero");
    const auto cold = pool.Alloc();
    Require(cold == second + generationStep && !pool.Find(second) && pool.Free(cold),
        "Reusing another slot advanced the idle slot generation");
    Require(pool.Free(next) && !pool.AllocationEnd());

    std::array<unsigned, 4096> ids;
    for (auto& id : ids)
        id = pool.Alloc();
    Require(pool.Alloc() == Pool::InvalidID && pool.Size() == ids.size());
    for (auto id : ids)
        Require(pool.Free(id));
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
    CheckOptimizedDataArray();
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
