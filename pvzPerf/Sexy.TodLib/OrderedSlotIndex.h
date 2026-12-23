#pragma once

#include "DataArray.h"

template<unsigned Capacity>
class OrderedSlotIndex
{
	using Slot = std::conditional_t<(Capacity <= 256), std::uint8_t, std::uint16_t>;
	std::array<Slot, Capacity> mSlots;
	unsigned mCount = 0;

public:
	auto begin() const { return mSlots.begin(); }
	auto end() const { return begin() + mCount; }
	unsigned size() const { return mCount; }
	unsigned operator[](unsigned pos) const { return mSlots[pos]; }
	void clear() { mCount = 0; }
	bool contains(unsigned slot) const noexcept
    {
        if (mCount == 0)
            return false;
        if (mCount == 1)
            return mSlots[0] == slot;
        return std::binary_search(begin(), end(), slot);
    }

	// Register only after allocation succeeds. Zero is the invalid ID.
	unsigned record(unsigned id)
	{
		if (id)
			set(id & DATA_ARRAY_INDEX_MASK, true);
		return id;
	}

	// Updates may insert a lower slot or retire the current one. Resume at
	// the first greater slot so newly created higher slots run this pass.
	unsigned after(unsigned pos, unsigned slot) const
	{
		if (pos < mCount && mSlots[pos] == slot)
			return pos + 1;
		return static_cast<unsigned>(std::upper_bound(begin(), end(), slot) - begin());
	}

	void set(unsigned slot, bool present)
	{
		TOD_ASSERT(slot < Capacity);
		auto last = mSlots.begin() + mCount;
		auto pos = last;
		if (mCount && last[-1] >= slot)
			pos = std::lower_bound(mSlots.begin(), last, slot);
		if (pos != last && *pos == slot)
		{
			if (!present)
			{
				std::move(pos + 1, last, pos);
				--mCount;
			}
		}
		else if (present)
		{
			TOD_ASSERT(mCount < Capacity);
			if (pos != last)
				std::move_backward(pos, last, last + 1);
			*pos = static_cast<Slot>(slot);
			++mCount;
		}
	}
};

// These are owner operations. The allocator has no reference to any index.
inline bool FreeIndexed(auto& pool, auto& slots, unsigned id)
{
	if (!pool.DataArrayFree(id))
		return false;
	slots.set(pool.SlotOf(id), false);
	return true;
}

inline void ClearIndexed(auto& pool, auto& slots)
{
	pool.DataArrayFreeAll();
	slots.clear();
}
