#pragma once

#include <array>
#include <vector>
#include <cstdint>
#include <type_traits>
#include <algorithm>
#include "SlotKeys.h"
#include "TodDebug.h"

template<unsigned Capacity>
class OrderedSlotIndex
{
	using Slot = std::conditional_t<(Capacity <= 256), std::uint8_t,
		std::conditional_t<(Capacity <= 65536), std::uint16_t, std::uint32_t>>;
	static constexpr bool dynamic = Capacity > DATA_ARRAY_MAX_SIZE;
	std::conditional_t<dynamic, std::vector<Slot>, std::array<Slot, Capacity>> mSlots;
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

	// Register only after allocation succeeds. Slot and generation zero are valid.
	unsigned record(unsigned id)
	{
		if (id != UINT32_MAX)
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
		if constexpr (dynamic)
		{
			if (present && mCount == mSlots.size())
				mSlots.emplace_back();
		}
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
