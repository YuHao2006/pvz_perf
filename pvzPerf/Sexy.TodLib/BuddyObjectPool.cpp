#include "BuddyObjectPool.h"
#ifndef PVZ_TEST_BUDDY_OBJECT_POOL
#include "Reanimator.h"
#endif
#include <algorithm>
#include <cassert>
#include <cstring>
#include <memory>

template<class T, unsigned N, unsigned M>
BuddyObjectPool<T, N, M>::BuddyObjectPool()
{
    mHeads.fill(None);
}

template<class T, unsigned N, unsigned M>
unsigned BuddyObjectPool<T, N, M>::Size() const noexcept
{
    return mSize;
}

template<class T, unsigned N, unsigned M>
unsigned BuddyObjectPool<T, N, M>::AllocationEnd() const noexcept
{
    return mEnd;
}

template<class T, unsigned N, unsigned M>
T* BuddyObjectPool<T, N, M>::Address(unsigned slot) noexcept
{
    return reinterpret_cast<T*>(mStorage + sizeof(T) * slot);
}

template<class T, unsigned N, unsigned M>
auto BuddyObjectPool<T, N, M>::Read(unsigned slot) const noexcept -> Link
{
    Link link;
    std::memcpy(&link, mStorage + sizeof(T) * slot, sizeof(link));
    return link;
}

template<class T, unsigned N, unsigned M>
void BuddyObjectPool<T, N, M>::Write(unsigned slot, Link link) noexcept
{
    std::memcpy(mStorage + sizeof(T) * slot, &link, sizeof(link));
}

template<class T, unsigned N, unsigned M>
void BuddyObjectPool<T, N, M>::Add(unsigned first, unsigned order) noexcept
{
    const auto slot = static_cast<Index>(first);
    const auto old = mHeads[order];
    Write(first, {None, old});
    if (old != None)
        Write(old, {slot, Read(old).next});
    mHeads[order] = slot;
    mTags[first] = static_cast<Tag>(-1 - int(order));
}

template<class T, unsigned N, unsigned M>
void BuddyObjectPool<T, N, M>::Remove(unsigned first, unsigned order) noexcept
{
    const auto [prev, next] = Read(first);
    if (prev == None)
        mHeads[order] = next;
    else
        Write(prev, {Read(prev).prev, next});
    if (next != None)
        Write(next, {prev, Read(next).next});
    mTags[first] = 0;
}

template<class T, unsigned N, unsigned M>
void BuddyObjectPool<T, N, M>::ReturnBlock(unsigned first, unsigned order) noexcept
{
    while (order < MaxOrder)
    {
        const unsigned buddy = first ^ (1u << order);
        if (mTags[buddy] != -1 - int(order))
            break;
        Remove(buddy, order);
        first = (std::min)(first, buddy);
        ++order;
    }
    if (order != MaxOrder || first + M != mEnd)
    {
        Add(first, order);
        return;
    }

    // Only complete, aligned tail blocks leave the active arena.
    mEnd = first;
    while (mEnd && mTags[mEnd - M] == -1 - int(MaxOrder))
    {
        mEnd -= M;
        Remove(mEnd, MaxOrder);
    }
}

namespace
{
template<class T>
void InitializeBlock(T* first, unsigned count)
{
    if constexpr (requires { T::InitializeRun(first, count); })
    {
        static_assert(noexcept(T::InitializeRun(first, count)));
        T::InitializeRun(first, count);
    }
    else
        std::uninitialized_value_construct_n(first, count);
}
}

template<class T, unsigned N, unsigned M>
void BuddyObjectPool<T, N, M>::Construct(unsigned first, unsigned count, unsigned order)
{
    // Reserve the full block before invoking constructors. Padding stays raw.
    mSize += 1u << order;
    try
    {
        InitializeBlock(Address(first), count);
    }
    catch (...)
    {
        mSize -= 1u << order;
        ReturnBlock(first, order);
        throw;
    }
    mTags[first] = static_cast<Tag>(count);
}

template<class T, unsigned N, unsigned M>
unsigned BuddyObjectPool<T, N, M>::Alloc(unsigned count)
{
    if (!count || count > M)
        return InvalidID;
    const unsigned wanted = std::bit_width(count - 1u);
    unsigned first;
    unsigned order = wanted;
    while (order <= MaxOrder && mHeads[order] == None)
        ++order;
    if (order <= MaxOrder)
    {
        first = mHeads[order];
        Remove(first, order);
    }
    else
    {
        if (mEnd == N)
            return InvalidID;
        order = MaxOrder;
        first = mEnd;
        mEnd += M;
    }
    while (order > wanted)
    {
        --order;
        Add(first + (1u << order), order);
    }
    Construct(first, count, wanted);
    return first;
}

template<class T, unsigned N, unsigned M>
unsigned BuddyObjectPool<T, N, M>::RestoreAt(unsigned first, unsigned count)
{
    if (!count || count > M || first >= N || first % std::bit_ceil(count))
        return InvalidID;
    const unsigned wanted = std::bit_width(count - 1u);
    unsigned order = wanted;
    if (first >= mEnd)
    {
        while (mEnd + M <= first)
        {
            Add(mEnd, MaxOrder);
            mEnd += M;
        }
        mEnd += M;
        order = MaxOrder;
    }
    else
    {
        // Find a single free ancestor. Failure leaves the arena untouched.
        while (order <= MaxOrder && mTags[(first >> order) << order] != -1 - int(order))
            ++order;
        if (order > MaxOrder)
            return InvalidID;
        Remove((first >> order) << order, order);
    }
    while (order > wanted)
    {
        --order;
        Add(((first >> order) ^ 1u) << order, order);
    }
    Construct(first, count, wanted);
    return first;
}

template<class T, unsigned N, unsigned M>
bool BuddyObjectPool<T, N, M>::GrowInPlace(unsigned first, unsigned width)
{
    if (!IsHead(first) || !std::has_single_bit(width) || width > M || first % width)
        return false;
    const unsigned old = mTags[first];
    if (!std::has_single_bit(old) || width <= old)
        return false;

    // A stable head can absorb only its right buddies. Check the entire chain
    // before unlinking anything so a blocked growth leaves the pool intact.
    const unsigned begin = std::countr_zero(old);
    const unsigned end = std::countr_zero(width);
    for (unsigned order = begin; order < end; ++order)
        if (mTags[first + (1u << order)] != -1 - int(order))
            return false;
    for (unsigned order = begin; order < end; ++order)
        Remove(first + (1u << order), order);
    try
    {
        InitializeBlock(Address(first + old), width - old);
    }
    catch (...)
    {
        for (unsigned order = begin; order < end; ++order)
            Add(first + (1u << order), order);
        throw;
    }
    mTags[first] = static_cast<Tag>(width);
    mSize += width - old;
    return true;
}

template<class T, unsigned N, unsigned M>
bool BuddyObjectPool<T, N, M>::Free(unsigned first)
{
    if (!IsHead(first))
        return false;
    const unsigned count = mTags[first];
    mTags[first] = 0;
    if constexpr (!std::is_trivially_destructible_v<T>)
        for (unsigned i = count; i; --i)
            std::destroy_at(Address(first + i - 1));
    mSize -= std::bit_ceil(count);
    ReturnBlock(first, std::bit_width(count - 1u));
    return true;
}

template<class T, unsigned N, unsigned M>
bool BuddyObjectPool<T, N, M>::IsHead(unsigned slot) const noexcept
{
    return slot < mEnd && mTags[slot] > 0;
}

template<class T, unsigned N, unsigned M>
T* BuddyObjectPool<T, N, M>::Head(unsigned slot) noexcept
{
    return IsHead(slot) ? Address(slot) : nullptr;
}

// External references can address an interior slot, but never block padding.
template<class T, unsigned N, unsigned M>
T* BuddyObjectPool<T, N, M>::TryMember(unsigned slot) noexcept
{
    if (slot >= mEnd)
        return nullptr;
    unsigned first = slot;
    while (mTags[first] == 0 && first % M)
        first &= first - 1;
    return mTags[first] > 0 && slot - first < unsigned(mTags[first]) ? Address(slot) : nullptr;
}

template<class T, unsigned N, unsigned M>
std::span<T> BuddyObjectPool<T, N, M>::Run(unsigned first)
{
    if (!IsHead(first))
        return {};
    return {Address(first), static_cast<unsigned>(mTags[first])};
}

template<class T, unsigned N, unsigned M>
unsigned BuddyObjectPool<T, N, M>::Append(unsigned first)
{
    if (!IsHead(first))
        return InvalidID;
    const unsigned count = mTags[first];
    if (std::has_single_bit(count))
        return InvalidID;
    InitializeBlock(Address(first + count), 1);
    ++mTags[first];
    return first + count;
}

template<class T, unsigned N, unsigned M>
unsigned BuddyObjectPool<T, N, M>::IndexOf(const T* item) const noexcept
{
    const auto bytes = reinterpret_cast<std::uintptr_t>(item) - reinterpret_cast<std::uintptr_t>(mStorage);
    if (bytes >= sizeof(T) * mEnd || bytes % sizeof(T))
        return InvalidID;
    return static_cast<unsigned>(bytes / sizeof(T));
}

template<class T, unsigned N, unsigned M>
T& BuddyObjectPool<T, N, M>::operator[](unsigned slot) noexcept
{
    assert(slot < mEnd);
    return *Address(slot);
}

template<class T, unsigned N, unsigned M>
const T& BuddyObjectPool<T, N, M>::operator[](unsigned slot) const noexcept
{
    assert(slot < mEnd);
    return *reinterpret_cast<const T*>(mStorage + sizeof(T) * slot);
}

#ifdef PVZ_TEST_BUDDY_OBJECT_POOL
template class BuddyObjectPool<std::uint64_t, 65536, 64>;
#else
template class BuddyObjectPool<ReanimatorTrackInstance, ReanimationHolder::TrackPool::MaxSize(), kReanimActiveMaskCapacityBits>;
#endif
