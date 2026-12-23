#pragma once
#include "DataArrayStorage.h"

template<unsigned Capacity, unsigned MaxRun>
concept ValidBuddyPoolConfig = MaxRun > 1 && std::has_single_bit(MaxRun) && MaxRun <= Capacity;

// Free blocks store links in the inactive payload. Only a free head has
// generation == 0 and mEnd == order + 1; interior slots have both fields zero.
template<unsigned Capacity, unsigned MaxRun = std::bit_floor(Capacity)>
	requires ValidBuddyPoolConfig<Capacity, MaxRun>
class BuddyFreeList
{
public:
	// Slot 65535 is valid in a full-size pool. Both None and the
	// exclusive end of the last run must be representable.
	using Index = std::conditional_t<Capacity >= DATA_ARRAY_MAX_SIZE, std::uint32_t, std::uint16_t>;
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
			return block + Capacity + std::size_t{index} * LinkStride<T>;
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
		return !pool.mKeys.Get(index) && mEnd[index] == order + 1;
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
    std::array<std::uint64_t, (std::size_t{Capacity} + 63) / 64> pending{};
    unsigned pendingCount = 0;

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

	static constexpr bool IsBuddy = true;

	template<class Pool>
	void Destroy(Pool& pool, unsigned first)
	{
		const unsigned int end = mEnd[first];
		pool.mKeys.Set(first, 0);
		mEnd[first] = 0;
		if constexpr (std::is_trivially_destructible_v<typename Pool::value_type>)
		{
			// Published IDs form a prefix. Head-only runs need no further writes.
			if (first + 1 < end && pool.mKeys.Get(first + 1))
				pool.mKeys.ClearRange(first + 1, end);
		}
		else
		{
			for (unsigned i = end; i > first;)
			{
				pool.mKeys.Set(--i, 0);
				std::destroy_at(pool.mBlock + i);
			}
		}
		const unsigned capacity = std::bit_ceil(end - first);
		Release(pool, first, capacity);
		pool.mSize -= capacity;
        auto& word = pending[first / 64];
        const auto bit = std::uint64_t{1} << (first % 64);
        if (word & bit)
        {
            word &= ~bit;
            --pendingCount;
        }
	}
};

template<class T, unsigned Capacity, unsigned MaxRun, bool Generational = true>
	requires ValidBuddyPoolConfig<Capacity, MaxRun> && (!Generational || Capacity <= DATA_ARRAY_MAX_SIZE)
class BuddyPool final : public DataArrayStorage<T, Capacity, BuddyFreeList<Capacity, MaxRun>, Generational>
{
	using Index = typename BuddyFreeList<Capacity, MaxRun>::Index;
public:
	BuddyPool() = default;

private:
    static constexpr bool Wide = Capacity > DATA_ARRAY_MAX_SIZE;
    using NewMarks = std::conditional_t<Wide, std::vector<bool>, std::bitset<Capacity>>;
    std::conditional_t<Generational, bool, NewMarks*> mReleasing{};

public:
    bool IsDeadAt(unsigned slot) const noexcept
    {
        return slot < Capacity && (this->mFree.pending[slot / 64] & (std::uint64_t{1} << (slot % 64)));
    }

    bool IsDead(unsigned id) const noexcept
    {
        const unsigned slot = this->SlotOf(id);
        return IsDeadAt(slot) && this->PackedID(slot) == id;
    }

    bool MarkDead(unsigned id)
    {
        const unsigned slot = this->SlotOf(id);
        if (!this->DataArrayTryToGet(id) || !this->mFree.mEnd[slot] || IsDeadAt(slot))
            return false;
        if constexpr (!Generational)
            if (mReleasing)
                (*mReleasing)[slot] = true;
        ++this->mFree.pendingCount;
        this->mFree.pending[slot / 64] |= std::uint64_t{1} << (slot % 64);
        return true;
    }

    void ClearPending() noexcept
    {
        this->mFree.pending.fill(0);
        this->mFree.pendingCount = 0;
    }

    void ReleasePending()
    {
        ReleasePending([](T*) {});
    }

    template<class BeforeFree>
    void ReleasePending(BeforeFree beforeFree)
    {
        const unsigned count = this->mFree.pendingCount;
        if (!count || mReleasing)
            return;

        // Effects can release other runs and reuse their slots during callbacks.
        std::conditional_t<Wide, std::vector<unsigned>, std::array<unsigned, Capacity>> batch;
        std::conditional_t<Generational, bool, NewMarks> newMarks{};
        if constexpr (Wide)
        {
            batch.resize(count);
            newMarks.resize(Capacity);
        }
        unsigned next = 0;
        for (unsigned i = 0; i < this->mFree.pending.size(); ++i)
            for (auto word = this->mFree.pending[i]; word; word &= word - 1)
                batch[next++] = this->PackedID(i * 64 + std::countr_zero(word));
        TOD_ASSERT(next == count);

        if constexpr (Generational)
            mReleasing = true;
        else
            mReleasing = &newMarks;
        const auto stillPending = [&](unsigned id) {
            if constexpr (!Generational)
                if (newMarks[id])
                    return false;
            return IsDead(id);
        };
        try
        {
            for (unsigned i = 0; i < count; ++i)
            {
                const unsigned id = batch[i];
                if (!stillPending(id))
                    continue;
                beforeFree(this->mBlock + this->SlotOf(id));
                if (stillPending(id))
                    this->DataArrayFree(id);
            }
        }
        catch (...)
        {
            mReleasing = {};
            throw;
        }
        mReleasing = {};
    }

	// The owner already has the run head and logical length. Reserved padding is excluded.
	std::span<T> RunAt(unsigned first, unsigned count)
	{
		TOD_ASSERT(first < Capacity && this->mKeys.Get(first) && std::size_t{first} + count <= this->mFree.mEnd[first]);
		return {this->mBlock + first, count};
	}

	// mEnd bounds constructed objects. The rest of the rounded block is raw storage.
	std::span<T> DataArrayRun(unsigned id)
	{
		const unsigned first = this->SlotOf(id);
		if (!this->DataArrayTryToGet(id) || !this->mFree.mEnd[first])
			return {};
		return {this->mBlock + first, this->mFree.mEnd[first] - first};
	}

	// A head already resolved by the owner can walk its slots without
	// looking up a global pool. The caller bounds the index by its live count.
	static T& DataArrayRunItem(T& head, unsigned index)
	{
		return std::addressof(head)[index];
	}

	static const T& DataArrayRunItem(const T& head, unsigned index)
	{
		return std::addressof(head)[index];
	}

	// Published members share the head generation but retain distinct IDs.
	// Only the head owns the allocation. Padding slots remain invisible.
	template<bool ReserveLastBlock = false>
	unsigned int DataArrayAlloc(unsigned int count = 1, unsigned published = 1)
	{
		if (!this->mBlock || !published || published > count || count > MaxRun)
			return this->InvalidID;
		const unsigned capacity = std::bit_ceil(count);
		if (capacity > Capacity - this->mSize)
			return this->InvalidID;
		const unsigned first = this->mFree.template Take<ReserveLastBlock>(*this, capacity);
		if (first == Capacity)
			return this->InvalidID;

		return ConstructRun(first, count, capacity, 0, published);
	}

	// Restore an exact slot ID without consuming the next runtime generation.
	// A run may not claim any slot already owned by another head.
	T* DataArrayRestoreContiguous(unsigned int id, unsigned int count, unsigned published = 1)
	{
		const unsigned int first = this->SlotOf(id);
		if (!this->mBlock || (Generational && !(id & DATA_ARRAY_KEY_MASK)) || !published || published > count || count > MaxRun || first >= Capacity)
			return nullptr;
		const unsigned capacity = std::bit_ceil(count);
		if (capacity > Capacity - first || !this->mFree.Restore(*this, first, capacity))
			return nullptr;
		ConstructRun(first, count, capacity, Generational ? static_cast<unsigned short>(id >> DATA_ARRAY_KEY_SHIFT) : 1, published);
		return &this->mBlock[first];
	}

	// Grow within an existing reservation. Only the head owns the new member.
	T* ConstructReservedMember(unsigned id)
	{
		const auto run = DataArrayRun(id);
		const auto count = run.size();
		if (count == 0 || std::has_single_bit(count))
			return nullptr;
		const unsigned first = this->SlotOf(id);
		auto& end = this->mFree.mEnd[first];
		T* item = this->ConstructItem(end);
		++end;
		return item;
	}

	// Reassemble a run saved as individual IDs, without moving live items.
	bool DataArrayJoinContiguous(unsigned id, unsigned published)
	{
		const unsigned first = this->SlotOf(id);
		if (published < 2 || published > MaxRun || !this->DataArrayTryToGet(id))
			return false;
		const unsigned capacity = std::bit_ceil(published);
		if (first % capacity || capacity > Capacity - first)
			return false;
		for (unsigned i = first; i < first + published; ++i)
			if (this->mKeys.Get(i) != this->mKeys.Get(first) || this->mFree.mEnd[i] != i + 1)
				return false;

		// The saved prefix already exists. Reserve padding without creating objects.
		const unsigned tail = capacity - published;
		if (tail && !this->mFree.Restore(*this, first + published, tail))
			return false;
		this->mSize += tail;
		this->mMaxUsedCount = (std::max)(this->mMaxUsedCount, first + capacity);
		this->mFree.mEnd[first] = static_cast<Index>(first + published);
		for (unsigned i = first + 1; i < first + published; ++i)
			this->mFree.mEnd[i] = 0;
		return true;
	}

	// Convert a published prefix into independent singletons in place.
	// No live object moves, and all previously published IDs stay valid.
	void DataArraySplitContiguous(unsigned id)
	{
		auto slots = DataArrayRun(id);
		if (slots.size() <= 1)
			return;
		const unsigned first = this->SlotOf(id);
		unsigned used = 0;
		while (used < slots.size() && this->mKeys.Get(first + used))
		{
			this->mFree.mEnd[first + used] = static_cast<Index>(first + used + 1);
			++used;
		}
		const unsigned tail = std::bit_ceil(static_cast<unsigned>(slots.size())) - used;
		if (tail)
		{
			for (unsigned i = used; i < slots.size(); ++i)
				std::destroy_at(slots.data() + i);
			this->mFree.Release(*this, first + used, tail);
			this->mSize -= tail;
		}
	}

private:
	unsigned int ConstructRun(unsigned first, unsigned count, unsigned capacity, unsigned short generation, unsigned published)
	{
		const unsigned int end = first + count;
		const unsigned int previousUsed = this->mMaxUsedCount;
		this->mMaxUsedCount = (std::max)(previousUsed, first + capacity);
		this->mSize += capacity;
		unsigned int next = first;
		try
		{
			for (; next < end; ++next)
				this->ConstructItem(next);
		}
		catch (...)
		{
			while (next > first)
				std::destroy_at(this->mBlock + --next);
			this->mFree.Release(*this, first, capacity);
			this->mSize -= capacity;
			if (this->mMaxUsedCount == first + capacity)
				this->mMaxUsedCount = previousUsed;
			throw;
		}
		this->mFree.mEnd[first] = static_cast<Index>(end);
		const auto key = generation ? generation : this->mKeys.TakeKey();
		for (unsigned i = 0; i < published; ++i)
			this->mKeys.Set(first + i, key);
		return this->PackedID(first);
	}
};
