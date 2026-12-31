#pragma once
#include "PagedPool.h"
#include "ObjectPool.inl"
#include "IndexedDataArray.inl"
#include <cassert>
#include <new>

template<class Page, SlotEncoding Encoding>
PagedPool<Page, Encoding>::~PagedPool()
{
    // Live rows have owner-managed lifetimes, just like a fixed ObjectPool.
    assert(mSize == 0);
    while (mAllocatedEnd)
        delete mPages[--mAllocatedEnd];
}

template<class Page, SlotEncoding Encoding>
unsigned PagedPool<Page, Encoding>::MaxSize() noexcept
{
    return SlotCount;
}

template<class Page, SlotEncoding Encoding>
unsigned PagedPool<Page, Encoding>::Size() const noexcept
{
    return mSize;
}

template<class Page, SlotEncoding Encoding>
unsigned PagedPool<Page, Encoding>::SlotOf(std::uint32_t id) noexcept
{
    if constexpr (Checked)
    {
        const unsigned local = id & DATA_ARRAY_INDEX_MASK;
        const unsigned page = (id >> IdPageShift) & (PageCount - 1);
        return local < PageSize ? (page << SlotPageShift) | local : UINT32_MAX;
    }
    return (id >> SlotPageShift) < PageCount && (id & LocalMask) < PageSize ? id : UINT32_MAX;
}

template<class Page, SlotEncoding Encoding>
unsigned PagedPool<Page, Encoding>::ActivePageCount() const noexcept
{
    return mActiveEnd;
}

template<class Page, SlotEncoding Encoding>
unsigned PagedPool<Page, Encoding>::AllocationEnd() const noexcept
{
    if (!mActiveEnd)
        return 0;
    const unsigned last = mActiveEnd - 1;
    return (last << SlotPageShift) + mPages[last]->AllocationEnd();
}

template<class Page, SlotEncoding Encoding>
bool PagedPool<Page, Encoding>::NextAllocated(Scan& scan) const noexcept
{
    for (; scan.page < mActiveEnd; scan.NextPage())
    {
        if (!mPages[scan.page]->NextAllocated(scan))
            continue;
        scan.slot += scan.page << SlotPageShift;
        return true;
    }
    return false;
}

template<class Page, SlotEncoding Encoding>
std::uint64_t PagedPool<Page, Encoding>::AllocatedMask(unsigned group) const
{
    constexpr unsigned groupsPerPage = (1u << SlotPageShift) / 64;
    const unsigned page = group / groupsPerPage;
    if (page >= mActiveEnd)
        return 0;
    return mPages[page]->AllocatedMask(group % groupsPerPage);
}

template<class Page, SlotEncoding Encoding>
void PagedPool<Page, Encoding>::AdvancePage() noexcept
{
    // Pages below mFirstAvailable are full. Freeing a lower slot moves it back.
    // Saturate at page 255. Its ObjectPool reports exhaustion on the next allocation.
    unsigned page = mFirstAvailable;
    while (page + 1 < PageCount)
    {
        ++page;
        if (page >= mActiveEnd || mPages[page]->Size() < PageSize)
            break;
    }
    mFirstAvailable = static_cast<std::uint8_t>(page);
}

template<class Page, SlotEncoding Encoding>
void PagedPool<Page, Encoding>::GrowTo(unsigned page)
{
    // Allocation appends one page. Out-of-order restore may span several.
    unsigned end = mAllocatedEnd;
    try
    {
        for (; end <= page; ++end)
            mPages[end] = new Page;
    }
    catch (...)
    {
        while (end > mAllocatedEnd)
            delete mPages[--end];
        throw;
    }
    mAllocatedEnd = static_cast<std::uint16_t>(end);
}

template<class Page, SlotEncoding Encoding>
void PagedPool<Page, Encoding>::TrimTail() noexcept
{
    while (mActiveEnd && !mPages[mActiveEnd - 1]->Size())
        --mActiveEnd;
    // Generations live only as long as the page, including the spare.
    while (mAllocatedEnd > mActiveEnd + 1)
        delete mPages[--mAllocatedEnd];
}

template<class Page, SlotEncoding Encoding>
std::uint32_t PagedPool<Page, Encoding>::Pack(unsigned page, unsigned localID) noexcept
{
    if constexpr (Checked)
        return ((localID >> DATA_ARRAY_KEY_SHIFT) << IdKeyShift) |
            (page << IdPageShift) | (localID & DATA_ARRAY_INDEX_MASK);
    return (page << SlotPageShift) | localID;
}

template<class Page, SlotEncoding Encoding>
std::uint32_t PagedPool<Page, Encoding>::LocalID(std::uint32_t id) noexcept
{
    if constexpr (Checked)
        return ((id >> IdKeyShift) << DATA_ARRAY_KEY_SHIFT) | (id & DATA_ARRAY_INDEX_MASK);
    return id & LocalMask;
}

template<class Page, SlotEncoding Encoding>
template<template<unsigned> class Target, class... Args>
std::uint32_t PagedPool<Page, Encoding>::Alloc(Args&&... args)
{
    return Allocate<Checked, Target>(std::forward<Args>(args)...);
}

template<class Page, SlotEncoding Encoding>
template<template<unsigned> class Target, class... Args>
std::uint32_t PagedPool<Page, Encoding>::AllocSlot(Args&&... args) requires Page::TracksGenerations
{
    return Allocate<false, Target>(std::forward<Args>(args)...);
}

template<class Page, SlotEncoding Encoding>
template<bool WithKey, template<unsigned> class Target, class... Args>
std::uint32_t PagedPool<Page, Encoding>::Allocate(Args&&... args)
{
    const auto page = mFirstAvailable;
    if (page == mAllocatedEnd) [[unlikely]]
        GrowTo(page);
    auto& pool = *mPages[page];
    const auto local = pool.Reserve();
    Construct<Target>(pool, page, local, std::forward<Args>(args)...);
    if constexpr (WithKey)
        return Pack(page, pool.PackSlot(local));
    return (unsigned{page} << SlotPageShift) | local;
}

template<class Page, SlotEncoding Encoding>
template<template<unsigned> class Target, class... Args>
void PagedPool<Page, Encoding>::Construct(Page& pool, unsigned page, std::uint16_t local, Args&&... args)
{
    // Publish the reservation before running a potentially reentrant constructor.
    if (page >= mActiveEnd)
        mActiveEnd = static_cast<std::uint16_t>(page + 1);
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
template<class Page, SlotEncoding Encoding>
auto PagedPool<Page, Encoding>::RestoreAt(unsigned slot) -> RestoreResult
{
    if constexpr (Compact)
        return RestoreSlot(slot) ? PackedID(slot) : InvalidID;
    else
        return RestoreSlot(slot);
}

template<class Page, SlotEncoding Encoding>
bool PagedPool<Page, Encoding>::RestoreSlot(unsigned slot)
{
    if (slot >> SlotPageShift >= PageCount || (slot & LocalMask) >= PageSize || IsAllocated(slot))
        return false;
    const unsigned page = slot >> SlotPageShift;
    if (page >= mAllocatedEnd)
        GrowTo(page);
    auto& pool = *mPages[page];
    Construct<PoolDetail::DefaultTarget>(pool, page, pool.ReserveAt(slot & LocalMask));
    return true;
}

template<class Page, SlotEncoding Encoding>
bool PagedPool<Page, Encoding>::IsAllocated(unsigned slot) const
{
    const unsigned page = slot >> SlotPageShift;
    return page < mActiveEnd && mPages[page]->IsAllocated(slot & LocalMask);
}

template<class Page, SlotEncoding Encoding>
bool PagedPool<Page, Encoding>::IsValid(std::uint32_t id) const
{
    if constexpr (Checked)
    {
        const unsigned page = (id >> IdPageShift) & (PageCount - 1);
        return page < mActiveEnd && mPages[page]->IsValid(LocalID(id));
    }
    return IsAllocated(id);
}

template<class Page, SlotEncoding Encoding>
std::uint32_t PagedPool<Page, Encoding>::PackedID(unsigned slot) const
{
    if (!IsAllocated(slot))
        throw std::out_of_range("Unallocated paged pool slot");
    if constexpr (Checked)
    {
        const unsigned page = slot >> SlotPageShift;
        const auto localID = mPages[page]->PackedID(slot & LocalMask);
        if (localID == Page::InvalidID)
            throw std::out_of_range("Paged pool slot is being released");
        return Pack(page, localID);
    }
    return slot;
}

template<class Page, SlotEncoding Encoding>
bool PagedPool<Page, Encoding>::Free(std::uint32_t id)
{
    const unsigned page = SlotOf(id) >> SlotPageShift;
    if (page >= mActiveEnd)
        return false;
    if (!mPages[page]->Free(LocalID(id)))
        return false;
    AfterFree(page);
    return true;
}

template<class Page, SlotEncoding Encoding>
bool PagedPool<Page, Encoding>::FreeSlot(unsigned slot) requires Page::TracksGenerations
{
    const unsigned page = slot >> SlotPageShift;
    if (page >= mActiveEnd || !mPages[page]->FreeSlot(slot & LocalMask))
        return false;
    AfterFree(page);
    return true;
}

template<class Page, SlotEncoding Encoding>
void PagedPool<Page, Encoding>::AfterFree(unsigned page) noexcept
{
    --mSize;
    if (page < mFirstAvailable)
        mFirstAvailable = static_cast<std::uint8_t>(page);
    if (page + 1 == mActiveEnd && !mPages[page]->Size())
        TrimTail();
}

template<class Page, SlotEncoding Encoding>
unsigned PagedPool<Page, Encoding>::Locate(const void* item) const noexcept
    requires PoolDetail::HasPageValue<Page>
{
    for (unsigned page = 0; page < mActiveEnd; ++page)
    {
        const auto local = mPages[page]->Locate(item);
        if (local < PageSize)
            return (page << SlotPageShift) | local;
    }
    return UINT32_MAX;
}

template<class Page, SlotEncoding Encoding>
auto PagedPool<Page, Encoding>::Storage(unsigned slot) const -> Page&
{
    const unsigned page = slot >> SlotPageShift;
    if (page >= mAllocatedEnd) [[unlikely]]
        throw std::out_of_range("Paged pool slot has no storage");
    return *mPages[page];
}

template<class Page, SlotEncoding Encoding>
auto PagedPool<Page, Encoding>::operator[](unsigned slot)
    -> std::add_lvalue_reference_t<value_type> requires PoolDetail::HasPageValue<Page>
{
    return Storage(slot)[slot & LocalMask];
}

template<class Page, SlotEncoding Encoding>
auto PagedPool<Page, Encoding>::operator[](unsigned slot) const
    -> std::add_lvalue_reference_t<const value_type> requires PoolDetail::HasPageValue<Page>
{
    return std::as_const(Storage(slot))[slot & LocalMask];
}

template<class Page, SlotEncoding Encoding>
template<class Member>
decltype(auto) PagedPool<Page, Encoding>::Field(unsigned slot, Member member)
{
    return Storage(slot).Field(slot & LocalMask, member);
}

template<class Page, SlotEncoding Encoding>
template<class Member>
decltype(auto) PagedPool<Page, Encoding>::Field(unsigned slot, Member member) const
{
    return std::as_const(Storage(slot)).Field(slot & LocalMask, member);
}

template<class Page, SlotEncoding Encoding>
auto PagedPool<Page, Encoding>::Find(std::uint32_t id)
    -> value_type* requires (Page::TracksGenerations && PoolDetail::HasPageValue<Page>)
{
    const auto page = (id >> IdPageShift) & (PageCount - 1);
    return page < mActiveEnd ? mPages[page]->Find(LocalID(id)) : nullptr;
}

template<class Page, SlotEncoding Encoding>
auto PagedPool<Page, Encoding>::Find(std::uint32_t id) const
    -> const value_type* requires (Page::TracksGenerations && PoolDetail::HasPageValue<Page>)
{
    const auto page = (id >> IdPageShift) & (PageCount - 1);
    return page < mActiveEnd ? mPages[page]->Find(LocalID(id)) : nullptr;
}

template<class Page, SlotEncoding Encoding>
unsigned PagedPool<Page, Encoding>::IndexOf(const value_type* item) const noexcept
    requires PoolDetail::HasPageValue<Page>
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

template<class Page, SlotEncoding Encoding>
template<class Member>
unsigned PagedPool<Page, Encoding>::IndexOf(const Member* member) const noexcept
    requires requires(typename Page::value_type& item) { std::get<Member>(item); }
{
    const auto slot = Locate(member);
    return IsAllocated(slot) && &std::get<Member>((*this)[slot]) == member ? slot : UINT32_MAX;
}

template<class Page, SlotEncoding Encoding>
std::uint32_t PagedPool<Page, Encoding>::IDOf(const value_type* item) const
    requires (Page::TracksGenerations && PoolDetail::HasPageValue<Page>)
{
    const unsigned slot = IndexOf(item);
    return slot == UINT32_MAX ? UINT32_MAX : PackedID(slot);
}

template<class Page, SlotEncoding Encoding>
std::uint32_t PagedPool<Page, Encoding>::RestoreID(std::uint32_t id) requires (Page::TracksGenerations && Encoding == SlotEncoding::Dense)
{
    const auto slot = SlotOf(id);
    if (!RestoreSlot(slot))
        return UINT32_MAX;
    Storage(slot).mGeneration[slot & LocalMask] = static_cast<std::uint16_t>(id >> IdKeyShift);
    return id;
}

template<class Page, SlotEncoding Encoding>
void PagedPool<Page, Encoding>::SetIndex(unsigned slot, unsigned group, unsigned row) requires PoolDetail::IndexedPage<Page>
{
    Storage(slot).SetIndex(slot & LocalMask, group, row);
}

template<class Page, SlotEncoding Encoding>
void PagedPool<Page, Encoding>::Unindex(unsigned slot) requires PoolDetail::IndexedPage<Page>
{
    Storage(slot).Unindex(slot & LocalMask);
}

template<class Page, SlotEncoding Encoding>
bool PagedPool<Page, Encoding>::Indexed(unsigned slot) const requires PoolDetail::IndexedPage<Page>
{
    return (slot >> SlotPageShift) < ActivePageCount() &&
        Storage(slot).Indexed(slot & LocalMask);
}

template<class Page, SlotEncoding Encoding>
auto PagedPool<Page, Encoding>::IndexSlots(unsigned group, unsigned row) const noexcept -> IndexRange requires PoolDetail::IndexedPage<Page>
{
    if (group >= Page::IndexGroups || row >= Page::IndexRows)
        return {};
    return {this, group, row};
}

template<class Page, SlotEncoding Encoding>
auto PagedPool<Page, Encoding>::PageSlots(unsigned page, unsigned group, unsigned row) const
    -> std::span<const LocalSlot> requires PoolDetail::IndexedPage<Page>
{
    if (page >= ActivePageCount())
        return {};
    return Storage(page << SlotPageShift).IndexSlots(group, row);
}

template<class Page, SlotEncoding Encoding>
void PagedPool<Page, Encoding>::ClearIndexes() noexcept requires PoolDetail::IndexedPage<Page>
{
    for (unsigned page = 0; page < mActiveEnd; ++page)
        if (mPages[page]->Size())
            mPages[page]->ClearIndexes();
}
