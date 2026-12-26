#pragma once
#include <array>
#include <cstdint>

namespace legacy
{
enum
{
	DATA_ARRAY_INDEX_MASK = 65535,
	DATA_ARRAY_KEY_MASK = -65536,
	DATA_ARRAY_KEY_SHIFT = 16,
	DATA_ARRAY_MAX_SIZE = 65536,
	DATA_ARRAY_KEY_FIRST = 1
};

// A zero generation marks an unused slot.
template<unsigned Capacity>
struct SlotKeys
{
	std::array<std::uint16_t, Capacity> generation;
	std::uint16_t next = 1;

	void Reset()
	{
		generation.fill(0);
		next = 1001;
	}
	std::uint16_t NextKey() const { return next; }
	void RestoreNextKey(std::uint16_t key) { next = key; }
	std::uint16_t TakeKey()
	{
		const auto key = next;
		if (++next == 0)
			next = 1;
		return key;
	}
	std::uint16_t Get(unsigned slot) const { return generation[slot]; }
	bool Matches(unsigned slot, unsigned key) const { return generation[slot] == key; }
	void Set(unsigned slot, std::uint16_t key) { generation[slot] = key; }
};
}
