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
#include "Sexy.TodLib/TodDebug.h"

#include "SlotKeys.h"

namespace legacy
{
template<class Value, unsigned Capacity>
struct DataArrayColumn
{
    std::array<Value, Capacity> values{};
    void ReleaseSlot(unsigned slot) { values[slot] = Value{}; }
};

template<class T, unsigned Capacity, class Storage, class... Columns>
class DataArrayStorage : public DataArrayColumn<Columns, Capacity>...
{
	friend Storage;

	void ReleaseColumns(unsigned slot)
	{
		(DataArrayColumn<Columns, Capacity>::ReleaseSlot(slot), ...);
	}

protected:
	// std::allocator reserves a T array without constructing its elements.
	// Only constructed objects have a live T. Keys hide unused slots.
	T* mBlock = nullptr;
	unsigned mMaxUsedCount = 0;
	unsigned mSize = 0;

	Storage mFree;
	SlotKeys<Capacity> mKeys;

public:
    template<class Value>
    auto& Column() noexcept { return DataArrayColumn<Value, Capacity>::values; }
    template<class Value>
    const auto& Column() const noexcept { return DataArrayColumn<Value, Capacity>::values; }

	static constexpr std::uint32_t InvalidID = 0u;

	static constexpr unsigned SlotOf(unsigned id) noexcept
	{
		return id & DATA_ARRAY_INDEX_MASK;
	}

	static constexpr bool TracksGenerations = true;
	using value_type = T;
	using FreeStorage = Storage;

	unsigned PackedID(unsigned index) const noexcept
	{
		return (static_cast<unsigned>(mKeys.Get(index)) << DATA_ARRAY_KEY_SHIFT) | index;
	}

protected:
	template<class... Args>
	T* ConstructItem(unsigned index, Args&&... args)
	{
		// Clear reused storage once before construction, never on release.
		void* storage = mBlock + index;
		std::memset(storage, 0, sizeof(T));
        T* item;
        if constexpr (sizeof...(Args) == 0)
            item = ::new (storage) T;
        else
            item = std::construct_at(mBlock + index, std::forward<Args>(args)...);
        if constexpr (requires { item->BindPoolSlot(index); })
        {
            static_assert(noexcept(item->BindPoolSlot(index)));
            item->BindPoolSlot(index);
        }
        return item;
	}

public:
	unsigned Size() const noexcept { return mSize; }
	static constexpr unsigned MaxSize() noexcept { return Capacity; }
	unsigned AllocationEnd() const noexcept { return mMaxUsedCount; }
	unsigned NextKey() const noexcept { return mKeys.NextKey(); }
	bool IsInitialized() const noexcept { return mBlock != nullptr; }

	// Single-slot access for owners of a valid index.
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
		mBlock = std::allocator<T>{}.allocate(Capacity);
		mKeys.Reset();
	}

	void DataArrayDispose()
	{
		if (mBlock != nullptr)
		{
			DataArrayFreeAll();
			std::allocator<T>{}.deallocate(mBlock, Capacity);
			mBlock = nullptr;
		}
	}

	unsigned int DataArrayIndexOf(const T* theItem) const
	{
        if constexpr (requires { theItem->mActorSlot; })
        {
            TOD_ASSERT(theItem && theItem->mActorSlot < Capacity && &mBlock[theItem->mActorSlot] == theItem);
            return theItem->mActorSlot;
        }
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

    bool HasPending() const noexcept { return mFree.pending != Capacity; }

    bool IsPending(unsigned slot) const noexcept
    {
        return HasPending() && std::binary_search(mFree.slots.begin() + mFree.pending, mFree.slots.end(), slot);
    }

    // Both ends grow into the same array. The sorted suffix stays live until
    // collection so its slots cannot be handed out by DataArrayAlloc.
    bool DeferFree(unsigned id)
    {
        if (!DataArrayTryToGet(id)) return false;
        const auto slot = SlotOf(id);
        auto first = mFree.slots.begin() + mFree.pending;
        auto end = mFree.slots.end();
        auto pos = std::lower_bound(first, end, slot);
        if (pos != end && *pos == slot) return false;
        TOD_ASSERT(mFree.pending > mFree.count);
        std::move(first, pos, first - 1);
        *(pos - 1) = static_cast<typename Storage::Index>(slot);
        --mFree.pending;
        return true;
    }

    template<class BeforeFree>
    void CollectPending(BeforeFree beforeFree)
    {
        while (HasPending())
        {
            const auto slot = mFree.slots[mFree.pending];
            beforeFree(slot, mBlock[slot]);
            ++mFree.pending;
            mFree.Destroy(*this, slot);
            mFree.slots[mFree.count++] = slot;
        }
    }

	bool DataArrayFree(unsigned id)
	{
		if (!DataArrayTryToGet(id))
			return false;
		const unsigned slot = SlotOf(id);
        if (HasPending())
        {
            auto first = mFree.slots.begin() + mFree.pending;
            auto pos = std::lower_bound(first, mFree.slots.end(), slot);
            if (pos != mFree.slots.end() && *pos == slot)
            {
                std::move_backward(first, pos, pos + 1);
                ++mFree.pending;
            }
        }
		mFree.Destroy(*this, slot);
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

		mFree.count = 0;
        mFree.pending = Capacity;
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
}
