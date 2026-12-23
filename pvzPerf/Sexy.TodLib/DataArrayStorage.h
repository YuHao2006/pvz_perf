#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <bitset>
#include <vector>
#include <stdexcept>
#include <type_traits>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <span>
#include <optional>
#include <ranges>
#include <concepts>
#include <utility>
#include "TodDebug.h"

enum
{
	DATA_ARRAY_INDEX_MASK = 65535,
	DATA_ARRAY_KEY_MASK = -65536,
	DATA_ARRAY_KEY_SHIFT = 16,
	DATA_ARRAY_MAX_SIZE = 65536,
	DATA_ARRAY_KEY_FIRST = 1
};

// A zero key means unpublished. Slot-only pools store this fact in one bit;
// their runtime IDs are the unmodified indices, including slot zero.
template<unsigned Capacity, bool Generational>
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
	void ClearRange(unsigned first, unsigned end)
	{
		std::fill(generation.begin() + first, generation.begin() + end, 0);
	}
};

template<unsigned Capacity>
struct SlotKeys<Capacity, false>
{
	std::bitset<Capacity> published;

	void Reset() { published.reset(); }
	static constexpr std::uint16_t NextKey() { return 1001; }
	static void RestoreNextKey(std::uint16_t) {}
	static constexpr std::uint16_t TakeKey() { return 1; }
	std::uint16_t Get(unsigned slot) const { return published[slot]; }
	bool Matches(unsigned slot, unsigned) const { return published[slot]; }
	void Set(unsigned slot, std::uint16_t key) { published[slot] = key != 0; }
	void ClearRange(unsigned first, unsigned end)
	{
		for (unsigned i = first; i < end; ++i)
			published.reset(i);
	}
};

// Shared slot identity and object lifetime management. The two public
// pools supply distinct free storage and allocation interfaces.
template<class T, unsigned Capacity, class Storage, bool Generational>
class DataArrayStorage
{
	friend Storage;
	static constexpr bool Buddy = Storage::IsBuddy;

protected:
	// std::allocator reserves a T array without constructing its elements.
	// Only constructed objects have a live T. Keys hide padding and unpublished members.
	T* mBlock = nullptr;
	unsigned mMaxUsedCount = 0;
	unsigned mSize = 0;

	Storage mFree;
	SlotKeys<Capacity, Generational> mKeys;

public:
	static constexpr std::uint32_t InvalidID = Generational ? 0u : UINT32_MAX;

	static constexpr unsigned SlotOf(unsigned id) noexcept
	{
		if constexpr (Generational)
			return id & DATA_ARRAY_INDEX_MASK;
		return id;
	}

	static constexpr bool TracksGenerations = Generational;
	using value_type = T;
	using FreeStorage = Storage;

	unsigned PackedID(unsigned index) const noexcept
	{
		if constexpr (!Generational)
			return index;
		return (static_cast<unsigned>(mKeys.Get(index)) << DATA_ARRAY_KEY_SHIFT) | index;
	}

private:
	static constexpr std::size_t StorageCount()
	{
		if constexpr (Buddy)
			return std::size_t{Capacity} * (1 + Storage::template LinkStride<T>);
		return Capacity;
	}

protected:
	template<class... Args>
	T* ConstructItem(unsigned index, Args&&... args)
	{
		// Clear reused storage once before construction, never on release.
		void* storage = mBlock + index;
		std::memset(storage, 0, sizeof(T));
		if constexpr (sizeof...(Args) == 0)
			return ::new (storage) T;
		else
			return std::construct_at(mBlock + index, std::forward<Args>(args)...);
	}

public:
	unsigned Size() const noexcept { return mSize; }
	static constexpr unsigned MaxSize() noexcept { return Capacity; }
	unsigned AllocationEnd() const noexcept { return mMaxUsedCount; }
	unsigned NextKey() const noexcept { return mKeys.NextKey(); }
	bool IsInitialized() const noexcept { return mBlock != nullptr; }

	// Single-slot access for owners of a valid index, including unpublished run members.
	T& operator[](unsigned slot) noexcept
	{
		TOD_ASSERT(slot < Capacity);
		return mBlock[slot];
	}

	const T& operator[](unsigned slot) const noexcept
	{
		TOD_ASSERT(slot < Capacity);
		return mBlock[slot];
	}

	// Standalone objects can also use board services. Check ownership before indexing.
	std::optional<unsigned> TryIndexOf(const T* item) const noexcept
	{
		const auto offset = reinterpret_cast<std::uintptr_t>(item) - reinterpret_cast<std::uintptr_t>(mBlock);
		if (!mBlock || offset >= sizeof(T) * Capacity || offset % sizeof(T))
			return std::nullopt;
		return static_cast<unsigned>(offset / sizeof(T));
	}

protected:
	DataArrayStorage() = default;

	~DataArrayStorage()
	{
		DataArrayDispose();
	}

	DataArrayStorage(const DataArrayStorage&) = delete;
	DataArrayStorage& operator=(const DataArrayStorage&) = delete;

public:
	void DataArrayInitialize()
	{
		TOD_ASSERT(!mBlock);
		mBlock = std::allocator<T>{}.allocate(StorageCount());
		mKeys.Reset();
		if constexpr (Buddy)
			mFree.Initialize(*this);
	}

	void DataArrayDispose()
	{
		if (mBlock != nullptr)
		{
			DataArrayFreeAll();
			std::allocator<T>{}.deallocate(mBlock, StorageCount());
			mBlock = nullptr;
		}
	}

	unsigned int DataArrayIndexOf(const T* theItem) const
	{
		const std::uintptr_t aBlockAddress =
			reinterpret_cast<std::uintptr_t>(mBlock);
		const std::uintptr_t anItemAddress =
			reinterpret_cast<std::uintptr_t>(theItem);
		TOD_ASSERT(theItem != nullptr && anItemAddress >= aBlockAddress);
		const std::uintptr_t anOffset = anItemAddress - aBlockAddress;
		TOD_ASSERT(anOffset % sizeof(T) == 0U);
		const unsigned int anIndex =
			static_cast<unsigned int>(anOffset / sizeof(T));
		TOD_ASSERT(anIndex < Capacity);
		return anIndex;
	}

	unsigned TryGetID(const T* item) const noexcept
	{
		const auto slot = TryIndexOf(item);
		return slot && mKeys.Get(*slot) ? PackedID(*slot) : InvalidID;
	}

	bool DataArrayFree(unsigned id)
	{
		if (!DataArrayTryToGet(id))
			return false;
		const unsigned slot = SlotOf(id);
		if constexpr (Buddy)
			if (!mFree.mEnd[slot])
				return false;
		mFree.Destroy(*this, slot);
		if constexpr (!Buddy)
			mFree.slots[mFree.count++] = static_cast<typename Storage::Index>(slot);
		return true;
	}

	void DataArrayFreeAll()
	{
		for (unsigned i = 0; i < mMaxUsedCount; ++i)
		{
			if (mKeys.Get(i) == 0)
				continue;
			mFree.Destroy(*this, i);
		}

		if constexpr (!Buddy)
			mFree.count = 0;
		mMaxUsedCount = 0U;
		mSize = 0U;
	}

	inline unsigned int DataArrayGetID(T* theItem)
	{
		const unsigned int anIndex = DataArrayIndexOf(theItem);
		TOD_ASSERT(DataArrayGet(PackedID(anIndex)) == theItem,
			"Failed: DataArrayGetID(%p) capacity=%u", static_cast<void*>(theItem), Capacity);
		return PackedID(anIndex);
	}

	void RestoreNextKey(unsigned nextKey)
	{
		TOD_ASSERT(nextKey && nextKey <= UINT16_MAX);
		mKeys.RestoreNextKey(static_cast<std::uint16_t>(nextKey));
	}

	void BeginLoad(unsigned used, unsigned nextKey)
	{
		TOD_ASSERT(used <= Capacity);
		DataArrayFreeAll();
		mMaxUsedCount = used;
		RestoreNextKey(nextKey);
	}

	T* DataArrayTryToGet(unsigned int theId)
	{
		const unsigned index = SlotOf(theId);
		if (index >= mMaxUsedCount || theId == InvalidID)
			return nullptr;
		if constexpr (!Generational)
			return mKeys.Get(index) ? mBlock + index : nullptr;
		if (!(theId & DATA_ARRAY_KEY_MASK))
			return nullptr;
		return mKeys.Matches(index, theId >> DATA_ARRAY_KEY_SHIFT)
			? mBlock + index : nullptr;
	}

	T* DataArrayGet(unsigned int theId)
	{
		TOD_ASSERT(DataArrayTryToGet(theId) != nullptr,
			"Failed: DataArrayGet(0x%x) capacity=%u", theId, Capacity);
		return mBlock + SlotOf(theId);
	}
};
