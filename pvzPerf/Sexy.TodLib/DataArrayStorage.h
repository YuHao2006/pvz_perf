#pragma once
#include <algorithm>
#include <array>
#include <bit>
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

// Diagnostic identity only. Stored alongside the generation counter.
enum class DataArrayKind : std::uint16_t
{
	Unknown = 0,
	Zombies = 1,
	Plants = 2,
	Projectiles = 3,
	Pickups = 4,
	LawnMowers = 5,
	GridItems = 6,
	ParticleClusters = 7,
	ParticleEmitters = 8,
	Particles = 9,
	Reanimations = 10,
	Attachments = 11,
    MagnetItems = 12,
    GiftPlants = 13
};


// Shared slot identity, lifetime and pending-release checks. The two public
// pools supply distinct free storage and allocation interfaces.
template<class T, unsigned Capacity, class Storage>
class DataArrayStorage
{
	friend Storage;
	static constexpr bool Buddy = Storage::IsBuddy;

protected:
	// std::allocator reserves a T array without constructing its elements.
	// Only allocated slots have a live T. A zero generation hides padding.
	T* mBlock = nullptr;
	unsigned mMaxUsedCount = 0;
	unsigned mSize = 0;
	std::uint16_t mNextKey = 1;
	DataArrayKind mKind = DataArrayKind::Unknown;

	Storage mFree;
	std::array<std::uint16_t, Capacity> mGeneration;

	// Ordinary pools grow the free stack from the left and pending slots
	// from the right. Buddy pools mark only run heads, never their members.
	std::array<std::uint64_t, (Capacity + 63) / 64> mDead{};
	unsigned mPendingCount = 0;
	bool mReleasing = false;

private:
	static constexpr std::uint64_t DeadBit(unsigned slot) noexcept
	{
		return std::uint64_t{1} << (slot % 64);
	}

	void ClearMark(unsigned slot) noexcept
	{
		mDead[slot / 64] &= ~DeadBit(slot);
	}

protected:
	void CancelPending(unsigned slot)
	{
		if (!IsDeadAt(slot))
			return;
		ClearMark(slot);
		if constexpr (Buddy)
			--mPendingCount;
		else
		{
			// Only an explicit free of a queued object takes this path.
			auto end = mFree.slots.end();
			auto top = end - mPendingCount;
			auto entry = std::find(top, end, slot);
			if (entry != end)
			{
				*entry = *top;
				--mPendingCount;
			}
		}
	}

private:
	void ReleaseSlot(unsigned slot, bool fromBatch)
	{
		mFree.Destroy(*this, slot);
		if (fromBatch)
		{
			ClearMark(slot);
			if constexpr (Buddy)
				--mPendingCount;
		}
		else
			CancelPending(slot);
		if constexpr (!Buddy)
			mFree.slots[mFree.count++] = static_cast<std::uint16_t>(slot);
	}

public:
	bool IsDeadAt(unsigned slot) const noexcept
	{
		return slot < Capacity && (mDead[slot / 64] & DeadBit(slot));
	}

	bool IsDead(unsigned id) const noexcept
	{
		const unsigned slot = id & DATA_ARRAY_INDEX_MASK;
		return IsDeadAt(slot) && (id & DATA_ARRAY_KEY_MASK) && PackedID(slot) == id;
	}

	bool MarkDead(unsigned id)
	{
		const unsigned slot = id & DATA_ARRAY_INDEX_MASK;
		if (!DataArrayTryToGet(id) || IsDeadAt(slot))
			return false;
		if constexpr (Buddy)
		{
			if (!mFree.mEnd[slot])
				return false;
		}
		else
		{
			TOD_ASSERT(mFree.count + mPendingCount < Capacity);
			mFree.slots[Capacity - 1 - mPendingCount] = static_cast<std::uint16_t>(slot);
		}
		++mPendingCount;
		mDead[slot / 64] |= DeadBit(slot);
		return true;
	}

	void ClearPending() noexcept
	{
		mDead.fill(0);
		mPendingCount = 0;
	}

	void ReleasePending()
	{
		ReleasePending([](T*) {});
	}

	template<class BeforeFree>
	void ReleasePending(BeforeFree beforeFree)
	{
		if (!mPendingCount || mReleasing)
			return;

		// Freeze this batch before callbacks can mark new deaths or recycle a
		// later slot. Keep the mark visible through the object's destructor.
		std::array<unsigned, Capacity> batch;
		const unsigned count = mPendingCount;
		if constexpr (Buddy)
		{
			unsigned next = 0;
			for (unsigned i = 0; i < mDead.size(); ++i)
				for (auto word = mDead[i]; word; word &= word - 1)
					batch[next++] = PackedID(i * 64 + std::countr_zero(word));
			TOD_ASSERT(next == count);
		}
		else
		{
			auto first = mFree.slots.end() - count;
			if (count > 1)
				std::sort(first, mFree.slots.end());
			for (unsigned i = 0; i < count; ++i)
				batch[i] = PackedID(first[i]);
			mPendingCount = 0;
		}

		mReleasing = true;
		unsigned i = 0;
		try
		{
			for (; i < count; ++i)
			{
				const unsigned id = batch[i];
				if (!IsDead(id))
					continue;
				const unsigned slot = id & DATA_ARRAY_INDEX_MASK;
				beforeFree(mBlock + slot);
				if (IsDead(id))
					ReleaseSlot(slot, true);
			}
		}
		catch (...)
		{
			// A callback may fail after earlier slots have already been reused.
			if constexpr (!Buddy)
				for (; i < count; ++i)
					if (IsDead(batch[i]))
						mFree.slots[Capacity - 1 - mPendingCount++] = static_cast<std::uint16_t>(batch[i]);
			mReleasing = false;
			throw;
		}
		mReleasing = false;
	}

	using value_type = T;
	using FreeStorage = Storage;

	unsigned PackedID(unsigned index) const noexcept
	{
		return (static_cast<unsigned>(mGeneration[index]) << DATA_ARRAY_KEY_SHIFT) | index;
	}

private:
	static constexpr unsigned StorageCount()
	{
		if constexpr (Buddy)
			return Capacity * (1 + Storage::template LinkStride<T>);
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

	unsigned short NextGeneration() noexcept
	{
		const auto generation = mNextKey;
		if (++mNextKey == 0)
			mNextKey = 1;
		return generation;
	}

public:
	unsigned Size() const noexcept { return mSize; }
	static constexpr unsigned MaxSize() noexcept { return Capacity; }
	unsigned AllocationEnd() const noexcept { return mMaxUsedCount; }
	unsigned NextKey() const noexcept { return mNextKey; }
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
	void DataArrayInitialize(DataArrayKind kind = DataArrayKind::Unknown)
	{
		TOD_ASSERT(!mBlock);
		mBlock = std::allocator<T>{}.allocate(StorageCount());
		mGeneration.fill(0);
		if constexpr (Buddy)
			mFree.Initialize(*this);
		mKind = kind;
		mNextKey = 1001;
	}

	DataArrayKind Kind() const noexcept { return mKind; }

	void DataArrayDispose()
	{
		if (mBlock != nullptr)
		{
			DataArrayFreeAll();
			std::allocator<T>{}.deallocate(mBlock, StorageCount());
			mBlock = nullptr;
			mKind = DataArrayKind::Unknown;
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
		return slot && mGeneration[*slot] ? PackedID(*slot) : 0;
	}

	bool DataArrayFree(unsigned id)
	{
		if (!DataArrayTryToGet(id))
			return false;
		const unsigned slot = id & DATA_ARRAY_INDEX_MASK;
		if constexpr (Buddy)
			if (!mFree.mEnd[slot])
				return false;
		ReleaseSlot(slot, false);
		return true;
	}

	void DataArrayFreeAll()
	{
		for (unsigned i = 0; i < mMaxUsedCount; ++i)
		{
			if (mGeneration[i] == 0)
				continue;
			mFree.Destroy(*this, i);
		}

		if constexpr (!Buddy)
			mFree.count = 0;
		ClearPending();
		mMaxUsedCount = 0U;
		mSize = 0U;
	}

	inline unsigned int DataArrayGetID(T* theItem)
	{
		const unsigned int anIndex = DataArrayIndexOf(theItem);
		TOD_ASSERT(DataArrayGet(PackedID(anIndex)) == theItem,
			"Failed: DataArrayGetID(%p) for %llu", static_cast<void*>(theItem),
			static_cast<unsigned long long>(Kind()));
		return PackedID(anIndex);
	}

	void RestoreNextKey(unsigned nextKey)
	{
		TOD_ASSERT(nextKey && nextKey <= UINT16_MAX);
		mNextKey = static_cast<std::uint16_t>(nextKey);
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
		if (!(theId & DATA_ARRAY_KEY_MASK) || (theId & DATA_ARRAY_INDEX_MASK) >= mMaxUsedCount)
			return nullptr;

		const unsigned index = theId & DATA_ARRAY_INDEX_MASK;
		return mGeneration[index] == (theId >> DATA_ARRAY_KEY_SHIFT)
			? mBlock + index : nullptr;
	}

	T* DataArrayGet(unsigned int theId)
	{
		TOD_ASSERT(DataArrayTryToGet(theId) != nullptr,
			"Failed: DataArrayGet(0x%x) for %llu", theId,
			static_cast<unsigned long long>(Kind()));
		return mBlock + (theId & DATA_ARRAY_INDEX_MASK);
	}
};
