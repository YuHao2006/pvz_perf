#pragma once
#include "PagedPool.h"
#include "ObjectPool.inl"
#include <cassert>
#include <new>

namespace PoolDetail
{
template<bool Checked, unsigned N, template<unsigned> class... C>
PagedPool<Checked, N, C...>::~PagedPool()
{
    // Live rows have owner-managed lifetimes, just like a fixed ObjectPool.
    assert(mSize == 0);
    for (auto* page : mPages)
        delete page;
    if constexpr (Checked)
        for (auto* keys : mRetiredKeys)
            delete keys;
}

template<bool Checked, unsigned N, template<unsigned> class... C>
unsigned PagedPool<Checked, N, C...>::MaxSize() noexcept
{
    return SlotCount;
}

template<bool Checked, unsigned N, template<unsigned> class... C>
unsigned PagedPool<Checked, N, C...>::Size() const noexcept
{
    return mSize;
}

template<bool Checked, unsigned N, template<unsigned> class... C>
unsigned PagedPool<Checked, N, C...>::SlotOf(std::uint32_t id) noexcept
{
    if constexpr (Checked)
    {
        const unsigned local = id & DATA_ARRAY_INDEX_MASK;
        const unsigned page = (id >> IdPageShift) & (PageCount - 1);
        return local < N ? (page << SlotPageShift) | local : UINT32_MAX;
    }
    return (id >> SlotPageShift) < PageCount && (id & UINT16_MAX) < N ? id : UINT32_MAX;
}

template<bool Checked, unsigned N, template<unsigned> class... C>
unsigned PagedPool<Checked, N, C...>::AllocationEnd() const noexcept
{
    return mSize ? (unsigned{mLastActive} << SlotPageShift) + mPages[mLastActive]->AllocationEnd() : 0;
}

template<bool Checked, unsigned N, template<unsigned> class... C>
std::uint64_t PagedPool<Checked, N, C...>::AllocatedMask(unsigned group) const
{
    constexpr unsigned groupsPerPage = (1u << SlotPageShift) / 64;
    const unsigned page = group / groupsPerPage;
    if (page >= PageCount || !mPages[page])
        return 0;
    return mPages[page]->AllocatedMask(group % groupsPerPage);
}

template<bool Checked, unsigned N, template<unsigned> class... C>
void PagedPool<Checked, N, C...>::AdvancePage() noexcept
{
    // Saturate at page 255. Its ObjectPool reports exhaustion on the next allocation.
    unsigned page = mFirstAvailable;
    while (page + 1 < PageCount)
    {
        ++page;
        if (!mPages[page] || mPages[page]->Size() < PageSize)
            break;
    }
    mFirstAvailable = static_cast<std::uint8_t>(page);
}

template<bool Checked, unsigned N, template<unsigned> class... C>
auto PagedPool<Checked, N, C...>::Acquire(unsigned page) -> Page&
{
    if (!mPages[page])
    {
        mPages[page] = new Page;
        mCreated[page] = ++mSerial;
        if constexpr (Checked)
        {
            if (mRetiredKeys[page])
            {
                mPages[page]->mGeneration = *mRetiredKeys[page];
                delete std::exchange(mRetiredKeys[page], nullptr);
            }
        }
    }
    if (page > mLastActive)
        mLastActive = static_cast<std::uint8_t>(page);
    if (page == mSpare)
        mSpare = PageCount;
    return *mPages[page];
}

template<bool Checked, unsigned N, template<unsigned> class... C>
void PagedPool<Checked, N, C...>::RetainSpare(unsigned page) noexcept
{
    if (page == mLastActive)
    {
        while (mLastActive && (!mPages[mLastActive] || !mPages[mLastActive]->Size()))
            --mLastActive;
    }
    if (mSpare == PageCount)
    {
        mSpare = page;
        return;
    }
    if (mCreated[page] < mCreated[mSpare])
        std::swap(page, mSpare);
    if constexpr (Checked)
    {
        auto* keys = new (std::nothrow) Keys(mPages[page]->mGeneration);
        if (!keys)
            return; // Keep the page resident if eviction cannot preserve the keys.
        mRetiredKeys[page] = keys;
    }
    delete std::exchange(mPages[page], nullptr);
}

template<bool Checked, unsigned N, template<unsigned> class... C>
std::uint32_t PagedPool<Checked, N, C...>::Pack(unsigned page, unsigned localID) noexcept
{
    if constexpr (Checked)
        return ((localID >> DATA_ARRAY_KEY_SHIFT) << IdKeyShift) |
            (page << IdPageShift) | (localID & DATA_ARRAY_INDEX_MASK);
    return (page << SlotPageShift) | localID;
}

template<bool Checked, unsigned N, template<unsigned> class... C>
std::uint32_t PagedPool<Checked, N, C...>::LocalID(std::uint32_t id) noexcept
{
    if constexpr (Checked)
        return ((id >> IdKeyShift) << DATA_ARRAY_KEY_SHIFT) | (id & DATA_ARRAY_INDEX_MASK);
    return id & UINT16_MAX;
}

template<bool Checked, unsigned N, template<unsigned> class... C>
template<template<unsigned> class Target, class... Args>
std::uint32_t PagedPool<Checked, N, C...>::Alloc(Args&&... args)
{
    const auto page = mFirstAvailable;
    auto& pool = Acquire(page);
    // An object's constructor may allocate again. Advance before entering it.
    ++mSize;
    if (pool.Size() + 1 == PageSize)
        AdvancePage();
    try
    {
        const auto local = pool.template ConstructReserved<Target>(
            pool.Reserve(), unsigned{page} << SlotPageShift, std::forward<Args>(args)...);
        if constexpr (Checked)
            return Pack(page, pool.PackSlot(local));
        return Pack(page, local);
    }
    catch (...)
    {
        --mSize;
        if (page < mFirstAvailable)
            mFirstAvailable = page;
        if (!pool.Size())
            RetainSpare(page);
        throw;
    }
}

template<bool Checked, unsigned N, template<unsigned> class... C>
bool PagedPool<Checked, N, C...>::IsAllocated(unsigned slot) const
{
    const unsigned page = slot >> SlotPageShift;
    return page < PageCount && mPages[page] && mPages[page]->IsAllocated(slot & UINT16_MAX);
}

template<bool Checked, unsigned N, template<unsigned> class... C>
bool PagedPool<Checked, N, C...>::IsValid(std::uint32_t id) const
{
    if constexpr (Checked)
    {
        const unsigned page = (id >> IdPageShift) & (PageCount - 1);
        return mPages[page] && mPages[page]->IsValid(LocalID(id));
    }
    return IsAllocated(id);
}

template<bool Checked, unsigned N, template<unsigned> class... C>
std::uint32_t PagedPool<Checked, N, C...>::PackedID(unsigned slot) const
{
    if (!IsAllocated(slot))
        throw std::out_of_range("Unallocated paged pool slot");
    if constexpr (Checked)
    {
        const unsigned page = slot >> SlotPageShift;
        const auto localID = mPages[page]->PackedID(slot & UINT16_MAX);
        if (localID == LocalPool::InvalidID)
            throw std::out_of_range("Paged pool slot is being released");
        return Pack(page, localID);
    }
    return slot;
}

template<bool Checked, unsigned N, template<unsigned> class... C>
bool PagedPool<Checked, N, C...>::Free(std::uint32_t id)
{
    const unsigned page = SlotOf(id) >> SlotPageShift;
    if (page >= PageCount || !mPages[page])
        return false;
    auto& pool = *mPages[page];
    if (!pool.Free(LocalID(id)))
        return false;
    --mSize;
    if (page < mFirstAvailable)
        mFirstAvailable = static_cast<std::uint8_t>(page);
    if (!pool.Size())
        RetainSpare(page);
    return true;
}

template<bool Checked, unsigned N, template<unsigned> class... C>
auto PagedPool<Checked, N, C...>::Storage(unsigned slot) const -> Page&
{
    const unsigned page = slot >> SlotPageShift;
    if (page >= PageCount || !mPages[page]) [[unlikely]]
        throw std::out_of_range("Paged pool slot has no storage");
    return *mPages[page];
}

template<bool Checked, unsigned N, template<unsigned> class... C>
auto PagedPool<Checked, N, C...>::operator[](unsigned slot)
    -> std::add_lvalue_reference_t<value_type> requires (!std::is_void_v<value_type>)
{
    return Storage(slot)[slot & UINT16_MAX];
}

template<bool Checked, unsigned N, template<unsigned> class... C>
auto PagedPool<Checked, N, C...>::operator[](unsigned slot) const
    -> std::add_lvalue_reference_t<const value_type> requires (!std::is_void_v<value_type>)
{
    return std::as_const(Storage(slot))[slot & UINT16_MAX];
}

template<bool Checked, unsigned N, template<unsigned> class... C>
template<class Member>
decltype(auto) PagedPool<Checked, N, C...>::Field(unsigned slot, Member member)
{
    return Storage(slot).Field(slot & UINT16_MAX, member);
}

template<bool Checked, unsigned N, template<unsigned> class... C>
template<class Member>
decltype(auto) PagedPool<Checked, N, C...>::Field(unsigned slot, Member member) const
{
    return std::as_const(Storage(slot)).Field(slot & UINT16_MAX, member);
}

template<bool Checked, unsigned N, template<unsigned> class... C>
auto PagedPool<Checked, N, C...>::Find(std::uint32_t id)
    -> value_type* requires (Checked && !std::is_void_v<value_type>)
{
    const auto page = (id >> IdPageShift) & (PageCount - 1);
    return mPages[page] ? mPages[page]->Find(LocalID(id)) : nullptr;
}

template<bool Checked, unsigned N, template<unsigned> class... C>
auto PagedPool<Checked, N, C...>::Find(std::uint32_t id) const
    -> const value_type* requires (Checked && !std::is_void_v<value_type>)
{
    const auto page = (id >> IdPageShift) & (PageCount - 1);
    return mPages[page] ? mPages[page]->Find(LocalID(id)) : nullptr;
}
}
