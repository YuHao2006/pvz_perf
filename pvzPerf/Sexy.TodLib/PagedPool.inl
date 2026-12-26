#pragma once
#include "PagedPool.h"
#include "ObjectPool.inl"
#include <algorithm>
#include <cassert>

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
        for (auto* keys : mKeys)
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
    if constexpr (!Checked)
        return id;

    // A packed ID reserves 12 bits per local offset, including on short pages.
    // Reject padding before converting to the dense public slot range.
    constexpr unsigned offsetMask = (1u << PageShift) - 1;
    const unsigned local = id & offsetMask;
    const unsigned page = (id >> PageShift) & (PageCount - 1);
    return local < N ? page * N + local : UINT32_MAX;
}

template<bool Checked, unsigned N, template<unsigned> class... C>
unsigned PagedPool<Checked, N, C...>::AllocationEnd() const noexcept
{
    return mSize ? mLastActive * N + mPages[mLastActive]->AllocationEnd() : 0;
}

template<bool Checked, unsigned N, template<unsigned> class... C>
std::uint64_t PagedPool<Checked, N, C...>::AllocatedMask(unsigned group) const
{
    if (group >= (SlotCount + 63) / 64)
        return 0;
    const unsigned first = group * 64;
    if constexpr (N % 64 == 0)
    {
        const Page* page = mPages[first / N];
        return page ? page->AllocatedMask((first % N) / 64) : 0;
    }

    // A logical word can cross both physical page and local bitmap boundaries.
    std::uint64_t mask = 0;
    unsigned written = 0;
    while (written < 64 && first + written < SlotCount)
    {
        const unsigned slot = first + written;
        const unsigned local = slot % N;
        const unsigned offset = local % 64;
        if (const Page* page = mPages[slot / N])
            mask |= (page->AllocatedMask(local / 64) >> offset) << written;
        written += (std::min)(N - local, 64u - offset);
    }
    return mask;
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
        if constexpr (Checked)
        {
            if (!mKeys[page])
            {
                mKeys[page] = new Keys;
                mKeys[page]->fill(0);
            }
        }
        mPages[page] = new Page;
        mCreated[page] = ++mSerial;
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
    delete std::exchange(mPages[page], nullptr);
}

template<bool Checked, unsigned N, template<unsigned> class... C>
std::uint32_t PagedPool<Checked, N, C...>::Pack(unsigned page, unsigned local) const noexcept
{
    if constexpr (Checked)
        return (std::uint32_t{(*mKeys[page])[local]} << KeyShift) | (page << PageShift) | local;
    return page * N + local;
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
            pool.Reserve(), page * N, std::forward<Args>(args)...);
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
    return slot < SlotCount && mPages[slot / N] && mPages[slot / N]->IsAllocated(slot % N);
}

template<bool Checked, unsigned N, template<unsigned> class... C>
bool PagedPool<Checked, N, C...>::IsValid(std::uint32_t id) const
{
    const unsigned slot = SlotOf(id);
    if (!IsAllocated(slot))
        return false;
    if constexpr (Checked)
        return (*mKeys[slot / N])[slot % N] == (id >> KeyShift);
    return true;
}

template<bool Checked, unsigned N, template<unsigned> class... C>
std::uint32_t PagedPool<Checked, N, C...>::PackedID(unsigned slot) const
{
    if (!IsAllocated(slot))
        throw std::out_of_range("Unallocated paged pool slot");
    if constexpr (Checked)
    {
        if ((*mKeys[slot / N])[slot % N] == UINT16_MAX)
            throw std::out_of_range("Paged pool slot is being released");
    }
    return Pack(slot / N, slot % N);
}

template<bool Checked, unsigned N, template<unsigned> class... C>
bool PagedPool<Checked, N, C...>::Free(std::uint32_t id)
{
    if (!IsValid(id))
        return false;
    const unsigned slot = SlotOf(id);
    const unsigned page = slot / N;
    const unsigned local = slot % N;
    auto& pool = *mPages[page];
    if constexpr (Checked)
        (*mKeys[page])[local] = UINT16_MAX; // Temporarily hide the ID during destruction.
    pool.ReleaseRow(local);
    if constexpr (Checked)
    {
        const auto key = id >> KeyShift;
        (*mKeys[page])[local] = static_cast<std::uint16_t>((key + 1) & MaxKey);
    }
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
    if (slot >= SlotCount || !mPages[slot / N]) [[unlikely]]
        throw std::out_of_range("Paged pool slot has no storage");
    return *mPages[slot / N];
}

template<bool Checked, unsigned N, template<unsigned> class... C>
auto PagedPool<Checked, N, C...>::operator[](unsigned slot)
    -> std::add_lvalue_reference_t<value_type> requires (!std::is_void_v<value_type>)
{
    return Storage(slot)[slot % N];
}

template<bool Checked, unsigned N, template<unsigned> class... C>
auto PagedPool<Checked, N, C...>::operator[](unsigned slot) const
    -> std::add_lvalue_reference_t<const value_type> requires (!std::is_void_v<value_type>)
{
    return std::as_const(Storage(slot))[slot % N];
}

template<bool Checked, unsigned N, template<unsigned> class... C>
template<class Member>
decltype(auto) PagedPool<Checked, N, C...>::Field(unsigned slot, Member member)
{
    return Storage(slot).Field(slot % N, member);
}

template<bool Checked, unsigned N, template<unsigned> class... C>
template<class Member>
decltype(auto) PagedPool<Checked, N, C...>::Field(unsigned slot, Member member) const
{
    return std::as_const(Storage(slot)).Field(slot % N, member);
}

template<bool Checked, unsigned N, template<unsigned> class... C>
auto PagedPool<Checked, N, C...>::Find(std::uint32_t id)
    -> value_type* requires (Checked && !std::is_void_v<value_type>)
{
    if (!IsValid(id))
        return nullptr;
    const unsigned slot = SlotOf(id);
    return mPages[slot / N]->Address(slot % N);
}

template<bool Checked, unsigned N, template<unsigned> class... C>
auto PagedPool<Checked, N, C...>::Find(std::uint32_t id) const
    -> const value_type* requires (Checked && !std::is_void_v<value_type>)
{
    if (!IsValid(id))
        return nullptr;
    const unsigned slot = SlotOf(id);
    return mPages[slot / N]->Address(slot % N);
}
}
