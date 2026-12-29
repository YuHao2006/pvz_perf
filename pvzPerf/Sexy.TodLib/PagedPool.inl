#pragma once
#include "PagedPool.h"
#include "ObjectPool.inl"
#include <cassert>
#include <new>

namespace PoolDetail
{
template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
PagedPool<Checked, N, Compact, C...>::~PagedPool()
{
    // Live rows have owner-managed lifetimes, just like a fixed ObjectPool.
    assert(mSize == 0);
    for (auto* page : mPages)
        delete page;
    if constexpr (Checked)
        for (auto* keys : mRetiredKeys)
            delete keys;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
unsigned PagedPool<Checked, N, Compact, C...>::MaxSize() noexcept
{
    return SlotCount;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
unsigned PagedPool<Checked, N, Compact, C...>::Size() const noexcept
{
    return mSize;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
unsigned PagedPool<Checked, N, Compact, C...>::SlotOf(std::uint32_t id) noexcept
{
    if constexpr (Checked)
    {
        const unsigned local = id & DATA_ARRAY_INDEX_MASK;
        const unsigned page = (id >> IdPageShift) & (PageCount - 1);
        return local < N ? (page << SlotPageShift) | local : UINT32_MAX;
    }
    return (id >> SlotPageShift) < PageCount && (id & LocalMask) < N ? id : UINT32_MAX;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
unsigned PagedPool<Checked, N, Compact, C...>::AllocationEnd() const noexcept
{
    return mSize ? (unsigned{mLastActive} << SlotPageShift) + mPages[mLastActive]->AllocationEnd() : 0;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
bool PagedPool<Checked, N, Compact, C...>::NextAllocated(SlotScan& scan) const noexcept
{
    for (unsigned page = scan.base >> SlotPageShift; page <= mLastActive; ++page)
    {
        if (mPages[page] && scan.NextIn(*mPages[page], page << SlotPageShift))
            return true;
    }
    return false;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
std::uint64_t PagedPool<Checked, N, Compact, C...>::AllocatedMask(unsigned group) const
{
    constexpr unsigned groupsPerPage = (1u << SlotPageShift) / 64;
    const unsigned page = group / groupsPerPage;
    if (page >= PageCount || !mPages[page])
        return 0;
    return mPages[page]->AllocatedMask(group % groupsPerPage);
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
void PagedPool<Checked, N, Compact, C...>::AdvancePage() noexcept
{
    // Pages below mFirstAvailable are full. Freeing a lower slot moves it back.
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

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
auto PagedPool<Checked, N, Compact, C...>::Acquire(unsigned page) -> Page&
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

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
void PagedPool<Checked, N, Compact, C...>::RetainSpare(unsigned page) noexcept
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

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
std::uint32_t PagedPool<Checked, N, Compact, C...>::Pack(unsigned page, unsigned localID) noexcept
{
    if constexpr (Checked)
        return ((localID >> DATA_ARRAY_KEY_SHIFT) << IdKeyShift) |
            (page << IdPageShift) | (localID & DATA_ARRAY_INDEX_MASK);
    return (page << SlotPageShift) | localID;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
std::uint32_t PagedPool<Checked, N, Compact, C...>::LocalID(std::uint32_t id) noexcept
{
    if constexpr (Checked)
        return ((id >> IdKeyShift) << DATA_ARRAY_KEY_SHIFT) | (id & DATA_ARRAY_INDEX_MASK);
    return id & LocalMask;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
template<template<unsigned> class Target, class... Args>
std::uint32_t PagedPool<Checked, N, Compact, C...>::Alloc(Args&&... args)
{
    return Allocate<Checked, Target>(std::forward<Args>(args)...);
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
template<template<unsigned> class Target, class... Args>
std::uint32_t PagedPool<Checked, N, Compact, C...>::AllocSlot(Args&&... args) requires Checked
{
    return Allocate<false, Target>(std::forward<Args>(args)...);
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
template<bool WithKey, template<unsigned> class Target, class... Args>
std::uint32_t PagedPool<Checked, N, Compact, C...>::Allocate(Args&&... args)
{
    const auto page = mFirstAvailable;
    auto& pool = Acquire(page);
    const auto local = pool.Reserve();
    Construct<Target>(pool, page, local, std::forward<Args>(args)...);
    if constexpr (WithKey)
        return Pack(page, pool.PackSlot(local));
    return (unsigned{page} << SlotPageShift) | local;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
template<template<unsigned> class Target, class... Args>
void PagedPool<Checked, N, Compact, C...>::Construct(Page& pool, unsigned page, std::uint16_t local, Args&&... args)
{
    // Publish the reservation before running a potentially reentrant constructor.
    ++mSize;
    if (page == mFirstAvailable && pool.Size() == PageSize)
        AdvancePage();
    try
    {
        pool.template ConstructReserved<Target>(local, page << SlotPageShift, std::forward<Args>(args)...);
    }
    catch (...)
    {
        // ConstructReserved has already returned the row to the local bitmap.
        AfterFree(page);
        throw;
    }
}

// Saved slots arrive in owner order. A later owner may fill a hole below the water mark.
template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
bool PagedPool<Checked, N, Compact, C...>::RestoreAt(unsigned slot)
{
    if (slot >> SlotPageShift >= PageCount || (slot & LocalMask) >= N || IsAllocated(slot))
        return false;
    const unsigned page = slot >> SlotPageShift;
    auto& pool = Acquire(page);
    Construct<DefaultTarget>(pool, page, pool.ReserveAt(slot & LocalMask));
    return true;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
bool PagedPool<Checked, N, Compact, C...>::IsAllocated(unsigned slot) const
{
    const unsigned page = slot >> SlotPageShift;
    return page < PageCount && mPages[page] && mPages[page]->IsAllocated(slot & LocalMask);
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
bool PagedPool<Checked, N, Compact, C...>::IsValid(std::uint32_t id) const
{
    if constexpr (Checked)
    {
        const unsigned page = (id >> IdPageShift) & (PageCount - 1);
        return mPages[page] && mPages[page]->IsValid(LocalID(id));
    }
    return IsAllocated(id);
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
std::uint32_t PagedPool<Checked, N, Compact, C...>::PackedID(unsigned slot) const
{
    if (!IsAllocated(slot))
        throw std::out_of_range("Unallocated paged pool slot");
    if constexpr (Checked)
    {
        const unsigned page = slot >> SlotPageShift;
        const auto localID = mPages[page]->PackedID(slot & LocalMask);
        if (localID == LocalPool::InvalidID)
            throw std::out_of_range("Paged pool slot is being released");
        return Pack(page, localID);
    }
    return slot;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
bool PagedPool<Checked, N, Compact, C...>::Free(std::uint32_t id)
{
    const unsigned page = SlotOf(id) >> SlotPageShift;
    if (page >= PageCount || !mPages[page])
        return false;
    if (!mPages[page]->Free(LocalID(id)))
        return false;
    AfterFree(page);
    return true;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
bool PagedPool<Checked, N, Compact, C...>::FreeSlot(unsigned slot) requires Checked
{
    const unsigned page = slot >> SlotPageShift;
    if (page >= PageCount || !mPages[page] || !mPages[page]->FreeSlot(slot & LocalMask))
        return false;
    AfterFree(page);
    return true;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
void PagedPool<Checked, N, Compact, C...>::AfterFree(unsigned page) noexcept
{
    --mSize;
    if (page < mFirstAvailable)
        mFirstAvailable = static_cast<std::uint8_t>(page);
    if (!mPages[page]->Size())
        RetainSpare(page);
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
unsigned PagedPool<Checked, N, Compact, C...>::Locate(const void* item) const noexcept
    requires (!std::is_void_v<value_type>)
{
    for (unsigned page = 0; page <= mLastActive; ++page)
    {
        if (!mPages[page]) continue;
        const auto local = mPages[page]->Locate(item);
        if (local < N)
            return (page << SlotPageShift) | local;
    }
    return UINT32_MAX;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
auto PagedPool<Checked, N, Compact, C...>::Storage(unsigned slot) const -> Page&
{
    const unsigned page = slot >> SlotPageShift;
    if (page >= PageCount || !mPages[page]) [[unlikely]]
        throw std::out_of_range("Paged pool slot has no storage");
    return *mPages[page];
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
auto PagedPool<Checked, N, Compact, C...>::operator[](unsigned slot)
    -> std::add_lvalue_reference_t<value_type> requires (!std::is_void_v<value_type>)
{
    return Storage(slot)[slot & LocalMask];
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
auto PagedPool<Checked, N, Compact, C...>::operator[](unsigned slot) const
    -> std::add_lvalue_reference_t<const value_type> requires (!std::is_void_v<value_type>)
{
    return std::as_const(Storage(slot))[slot & LocalMask];
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
template<class Member>
decltype(auto) PagedPool<Checked, N, Compact, C...>::Field(unsigned slot, Member member)
{
    return Storage(slot).Field(slot & LocalMask, member);
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
template<class Member>
decltype(auto) PagedPool<Checked, N, Compact, C...>::Field(unsigned slot, Member member) const
{
    return std::as_const(Storage(slot)).Field(slot & LocalMask, member);
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
auto PagedPool<Checked, N, Compact, C...>::Find(std::uint32_t id)
    -> value_type* requires (Checked && !std::is_void_v<value_type>)
{
    const auto page = (id >> IdPageShift) & (PageCount - 1);
    return mPages[page] ? mPages[page]->Find(LocalID(id)) : nullptr;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
auto PagedPool<Checked, N, Compact, C...>::Find(std::uint32_t id) const
    -> const value_type* requires (Checked && !std::is_void_v<value_type>)
{
    const auto page = (id >> IdPageShift) & (PageCount - 1);
    return mPages[page] ? mPages[page]->Find(LocalID(id)) : nullptr;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
template<class Visitor>
void PagedPool<Checked, N, Compact, C...>::ForEachActivePage(Visitor&& visit)
{
    for (unsigned page = 0; page <= mLastActive; ++page)
        if (mPages[page] && mPages[page]->Size())
            visit(*mPages[page], page == mLastActive ? mPages[page]->AllocationEnd() : PageSize);
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
unsigned PagedPool<Checked, N, Compact, C...>::IndexOf(const value_type* item) const noexcept
    requires (!std::is_void_v<value_type>)
{
    if constexpr (requires { item->mActorSlot; })
    {
        if (!item || !IsAllocated(item->mActorSlot) || &(*this)[item->mActorSlot] != item)
            return UINT32_MAX;
        return item->mActorSlot;
    }
    const auto slot = Locate(item);
    return IsAllocated(slot) && &(*this)[slot] == item ? slot : UINT32_MAX;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
template<class Member>
unsigned PagedPool<Checked, N, Compact, C...>::IndexOf(const Member* member) const noexcept
    requires requires(value_type& item) { std::get<Member>(item); }
{
    const auto slot = Locate(member);
    return IsAllocated(slot) && &std::get<Member>((*this)[slot]) == member ? slot : UINT32_MAX;
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
std::uint32_t PagedPool<Checked, N, Compact, C...>::IDOf(const value_type* item) const
    requires (Checked && !std::is_void_v<value_type>)
{
    const unsigned slot = IndexOf(item);
    return slot == UINT32_MAX ? UINT32_MAX : PackedID(slot);
}

template<bool Checked, unsigned N, bool Compact, template<unsigned> class... C>
std::uint32_t PagedPool<Checked, N, Compact, C...>::RestoreID(std::uint32_t id) requires (Checked && Compact)
{
    const auto slot = SlotOf(id);
    if (!RestoreAt(slot))
        return UINT32_MAX;
    Storage(slot).mGeneration[slot & LocalMask] = static_cast<std::uint16_t>(id >> IdKeyShift);
    return id;
}
}

template<bool Checked, unsigned N, template<unsigned> class... Tables>
unsigned GamePagedPool<Checked, N, Tables...>::RestoreAt(unsigned slot)
{
    return PageStorage::RestoreAt(slot) ? this->PackedID(slot) : InvalidID;
}
