#pragma once
#include "DataArrayStorage.h"

template<unsigned Capacity>
struct DataArrayFreeStack
{
	using Index = std::conditional_t<(Capacity <= DATA_ARRAY_MAX_SIZE), std::uint16_t, std::uint32_t>;
	unsigned count = 0;
	std::array<Index, Capacity> slots;
	static constexpr bool IsBuddy = false;

	static void Destroy(auto& pool, unsigned slot)
	{
		std::destroy_at(pool.mBlock + slot);
		pool.mKeys.Set(slot, 0);
		--pool.mSize;
	}
};

template<class T, unsigned Capacity = 1024, bool Generational = true>
	requires (Capacity > 0 && (!Generational || Capacity <= DATA_ARRAY_MAX_SIZE))
class DataArray final : public DataArrayStorage<T, Capacity, DataArrayFreeStack<Capacity>, Generational>
{
	using Index = typename DataArrayFreeStack<Capacity>::Index;
public:
	DataArray() = default;

	// Ordinary pools use key zero for empty slots, including gaps.
	bool IsAllocated(unsigned slot) const noexcept
	{
		return slot < this->mMaxUsedCount && this->mKeys.Get(slot) != 0;
	}

	unsigned int LegacyFreeHead() const noexcept
	{
		return this->mFree.count ? this->mFree.slots[this->mFree.count - 1] : this->mMaxUsedCount;
	}

	auto FreeSlots() const noexcept
	{
		return std::span(this->mFree.slots.data(), this->mFree.count);
	}

	void CopyFreeSlots(void* out) const
	{
		std::memcpy(out, this->mFree.slots.data(), this->mFree.count * sizeof(Index));
	}

	template<class... Args>
		requires std::constructible_from<T, Args...>
	unsigned DataArrayAlloc(Args&&... args)
	{
		if (!this->mBlock || (this->mMaxUsedCount == Capacity && this->mFree.count == 0))
		{
			TodTrace("DataArrayAlloc full: capacity=%u (size=%u)\n", Capacity, this->mSize);
			return this->InvalidID;
		}
		const bool aFromUnusedTail = this->mFree.count == 0;
		const unsigned int aNext = aFromUnusedTail ? this->mMaxUsedCount++ : this->mFree.slots[--this->mFree.count];

		try
		{
			this->ConstructItem(aNext, std::forward<Args>(args)...);
		}
		catch (...)
		{
			// Keep the successful path's reserve-before-constructor ordering.
			// If the constructor allocated another item in this same pool,
			// retain that item and its key; return only our failed reservation.
			if (aFromUnusedTail && this->mMaxUsedCount == aNext + 1U &&
				this->mFree.count == 0)
			{
				this->mMaxUsedCount = aNext;
			}
			else
			{
				this->mFree.slots[this->mFree.count++] = static_cast<Index>(aNext);
			}
			throw;
		}
		this->mKeys.Set(aNext, this->mKeys.TakeKey());
		this->mSize++;
		return this->PackedID(aNext);
	}

	void RestoreFreeSlots(const void* bytes, unsigned count)
	{
		TOD_ASSERT(count <= this->mMaxUsedCount);
		this->mFree.count = count;
		if (count)
			std::memcpy(this->mFree.slots.data(), bytes, count * sizeof(Index));
	}

	// The save reader validates the complete legacy chain before staging slots.
	template<class ReadNext>
	void DataArrayRestoreFreeStack(unsigned int theHead, ReadNext readNext)
	{
		this->mFree.count = this->mMaxUsedCount - this->mSize;
		for (unsigned int i = this->mFree.count; i > 0; --i)
		{
			this->mFree.slots[i - 1] = static_cast<Index>(theHead);
			theHead = readNext(theHead);
		}
	}

	// Rebuild one slot while reading dat/dat64. Constructors establish a real
	// T lifetime; layout readers then overwrite the serialized fields exactly
	// as before. Inactive slots have no live object.
	T* DataArrayPrepareItemForLoad(unsigned int theIndex, unsigned int theID)
	{
		TOD_ASSERT(theIndex < Capacity);
		if (this->mKeys.Get(theIndex) != 0)
		{
			this->mFree.Destroy(*this, theIndex);
			this->CancelPending(theIndex);
		}
		// A valid ID must never advertise an object whose constructor failed.
		this->mKeys.Set(theIndex, 0);
		if (Generational ? !(theID & DATA_ARRAY_KEY_MASK) : theID != theIndex)
			return nullptr;
		T* aValue = this->ConstructItem(theIndex);
		++this->mSize;
		this->mKeys.Set(theIndex, Generational ? static_cast<unsigned short>(theID >> DATA_ARRAY_KEY_SHIFT) : 1);
		return aValue;
	}

	// Reconstruct metadata from constructed slots for a staged write or an
	// interrupted load. Successful reads retain the serialized stack order.
	void DataArrayRebuildFreeStack() noexcept
	{
		this->mFree.count = 0;
		this->mSize = 0U;
		for (unsigned int i = this->mMaxUsedCount; i-- > 0U;)
		{
			if (this->mKeys.Get(i) != 0)
				++this->mSize;
			else
			{
				this->mFree.slots[this->mFree.count++] = static_cast<Index>(i);
			}
		}
	}

	void DataArrayRepairAfterFailedLoad() noexcept
	{
		DataArrayRebuildFreeStack();
	}
};
