#pragma once
#include "DataArrayStorage.h"

template<unsigned Capacity>
struct DataArrayFreeStack
{
	unsigned count = 0; // Can reach 65536 even though each slot fits in 16 bits.
	std::array<std::uint16_t, Capacity> slots;
	static constexpr bool IsBuddy = false;

	static void Destroy(auto& pool, unsigned slot)
	{
		std::destroy_at(pool.mBlock + slot);
		pool.mGeneration[slot] = 0;
		--pool.mSize;
	}
};

template<class T, unsigned Capacity = 1024>
	requires (Capacity > 0 && Capacity <= DATA_ARRAY_MAX_SIZE)
class DataArray final : public DataArrayStorage<T, Capacity, DataArrayFreeStack<Capacity>>
{
public:
	DataArray() = default;

	// Ordinary pools use generation zero for empty slots, including gaps.
	bool IsAllocated(unsigned slot) const noexcept
	{
		return slot < this->mMaxUsedCount && this->mGeneration[slot] != 0;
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
		std::memcpy(out, this->mFree.slots.data(), this->mFree.count * sizeof(unsigned short));
	}

	// Zero is the invalid ID for both ordinary and contiguous allocation.
	template<class... Args>
		requires std::constructible_from<T, Args...>
	unsigned DataArrayAlloc(Args&&... args)
	{
		if (!this->mBlock || (this->mMaxUsedCount == Capacity && this->mFree.count == 0))
		{
			TodTrace("DataArrayAlloc full: %llu (size=%u)\n",
				static_cast<unsigned long long>(this->Kind()), this->mSize);
			return 0;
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
				this->mFree.slots[this->mFree.count++] = static_cast<unsigned short>(aNext);
			}
			throw;
		}
		this->mGeneration[aNext] = this->NextGeneration();
		this->mSize++;
		return this->PackedID(aNext);
	}

	void RestoreFreeSlots(const void* bytes, unsigned count)
	{
		TOD_ASSERT(count <= this->mMaxUsedCount);
		this->mFree.count = count;
		if (count)
			std::memcpy(this->mFree.slots.data(), bytes, count * sizeof(unsigned short));
	}

	// The save reader validates the complete legacy chain before staging slots.
	template<class ReadNext>
	void DataArrayRestoreFreeStack(unsigned int theHead, ReadNext readNext)
	{
		this->mFree.count = this->mMaxUsedCount - this->mSize;
		for (unsigned int i = this->mFree.count; i > 0; --i)
		{
			this->mFree.slots[i - 1] = static_cast<unsigned short>(theHead);
			theHead = readNext(theHead);
		}
	}

	// Rebuild one slot while reading dat/dat64. Constructors establish a real
	// T lifetime; layout readers then overwrite the serialized fields exactly
	// as before. Inactive slots have no live object.
	T* DataArrayPrepareItemForLoad(unsigned int theIndex, unsigned int theID)
	{
		TOD_ASSERT(theIndex < Capacity);
		if (this->mGeneration[theIndex] != 0)
		{
			this->mFree.Destroy(*this, theIndex);
			this->CancelPending(theIndex);
		}
		// A valid ID must never advertise an object whose constructor failed.
		this->mGeneration[theIndex] = 0;
		if (!(theID & DATA_ARRAY_KEY_MASK))
			return nullptr;
		T* aValue = this->ConstructItem(theIndex);
		++this->mSize;
		this->mGeneration[theIndex] = static_cast<unsigned short>(theID >> DATA_ARRAY_KEY_SHIFT);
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
			if (this->mGeneration[i] != 0)
				++this->mSize;
			else
			{
				this->mFree.slots[this->mFree.count++] = static_cast<unsigned short>(i);
			}
		}
	}

	void DataArrayRepairAfterFailedLoad() noexcept
	{
		DataArrayRebuildFreeStack();
	}
};
