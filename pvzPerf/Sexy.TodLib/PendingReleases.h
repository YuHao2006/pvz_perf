#pragma once

#include "DataArray.h"

// Owned by the update stage. A queued ID stays readable until its owner
// finishes the pass. Direct release and reuse must never kill a replacement.
template<unsigned Capacity>
class PendingReleases
{
	// Each slot appears in the stack at most once. Zero means unmarked.
	std::array<std::uint16_t, Capacity> mSlots;
	std::array<std::uint16_t, Capacity> mGenerations{};
	unsigned mCount = 0;

public:
	bool Contains(unsigned id) const noexcept
	{
		const unsigned slot = id & DATA_ARRAY_INDEX_MASK;
		return slot < Capacity && mGenerations[slot] && mGenerations[slot] == (id >> DATA_ARRAY_KEY_SHIFT);
	}

	// The caller is visiting a current pool slot. A queued ID may belong
	// to a previous occupant if the owner freed and reused it directly.
	template<class T>
	bool ContainsSlot(const DataArray<T, Capacity>& pool, unsigned slot) const noexcept
	{
		return slot < pool.AllocationEnd() && mGenerations[slot] &&
			mGenerations[slot] == (pool.PackedID(slot) >> DATA_ARRAY_KEY_SHIFT);
	}

	bool Contains(const auto& pool, const auto* item) const noexcept
	{
		return Contains(pool.TryGetID(item));
	}

	bool Push(auto& pool, unsigned id)
	{
		const unsigned slot = id & DATA_ARRAY_INDEX_MASK;
		if (slot >= Capacity || Contains(id) || !pool.DataArrayTryToGet(id))
			return false;
		if constexpr (requires { pool.DataArrayRun(id); })
			if (pool.DataArrayRun(id).empty())
				return false;

		if (!mGenerations[slot])
			mSlots[mCount++] = static_cast<std::uint16_t>(slot);
		mGenerations[slot] = static_cast<std::uint16_t>(id >> DATA_ARRAY_KEY_SHIFT);
		return true;
	}

	void Clear()
	{
		while (mCount)
			mGenerations[mSlots[--mCount]] = 0;
	}

	void DrainIndexed(auto& pool, auto& slots)
	{
		DrainIndexed(pool, slots, [](auto*) {});
	}

	void DrainIndexed(auto& pool, auto& slots, auto beforeFree)
	{
		Drain(pool, [&](auto* item) {
			beforeFree(item);
			slots.set(pool.DataArrayIndexOf(item), false);
		});
	}

	void Drain(auto& pool)
	{
		Drain(pool, [](auto*) {});
	}

	void Drain(auto& pool, auto beforeFree)
	{
		if (!mCount)
			return;

		// Consume just this batch. Destructors may queue additional objects.
		const unsigned count = std::exchange(mCount, 0u);
		std::array<std::uint16_t, Capacity> batch;
		std::copy_n(mSlots.begin(), count, batch.begin());
		if (count > 1)
			std::sort(batch.begin(), batch.begin() + count);
		for (unsigned i = 0; i < count; ++i)
		{
			const unsigned slot = batch[i];
			const unsigned id = (static_cast<unsigned>(mGenerations[slot]) << DATA_ARRAY_KEY_SHIFT) | slot;
			if (auto* item = pool.DataArrayTryToGet(id))
			{
				beforeFree(item);
				pool.DataArrayFree(id);
			}
			// Keep the mark through destruction, including child cleanup.
			mGenerations[slot] = 0;
		}
	}
};
