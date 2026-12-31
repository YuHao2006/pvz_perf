#pragma once

#include "IndexedDataArray.h"
#include <bit>

namespace PoolDetail
{
    inline constexpr unsigned MaxPages = 256;

    template<class Page>
    concept IndexedPage = requires { Page::IndexGroups; Page::IndexRows; };

    template<class Page>
    concept HasPageValue = !std::is_void_v<typename Page::value_type>;
}

// The page supplies object lifetimes, generation policy and optional columns.
// The directory owns page allocation and translates public slots and IDs.
template<class Page, SlotEncoding Encoding>
class PagedPool
{
    static constexpr bool Compact = Encoding == SlotEncoding::Dense;
    static constexpr bool Checked = Page::TracksGenerations;
    static_assert(!Compact || (std::has_single_bit(Page::SlotCount) && Page::SlotCount >= 64));

public:
    using PageType = Page;
    static constexpr unsigned PageSize = Page::SlotCount;
    static constexpr unsigned PageCount = PoolDetail::MaxPages;
    static constexpr unsigned SlotPageShift = Compact ? std::countr_zero(PageSize) : 16;
    static constexpr unsigned LocalMask = (1u << SlotPageShift) - 1;
    static constexpr unsigned IdPageShift = 12;
    static constexpr unsigned IdKeyShift = 20;
    static constexpr unsigned SlotCount = PageCount * PageSize;
    static constexpr bool TracksGenerations = Checked;
    static constexpr unsigned InvalidID = UINT32_MAX;
    using Scan = PoolDetail::PagedSlotScan;
    using SlotIndex = std::uint32_t;
    using Fields = typename Page::Fields;
    using value_type = typename Page::value_type;

private:
    // Both ends are exclusive. Every page below mAllocatedEnd exists,
    // including empty interior pages and at most one spare at the tail.
    std::array<Page*, PageCount> mPages;
    std::uint8_t mFirstAvailable = 0;
    std::uint16_t mActiveEnd = 0;
    std::uint16_t mAllocatedEnd = 0;
    unsigned mSize = 0;

protected:
    Page& Storage(unsigned slot) const;

private:
    bool RestoreSlot(unsigned slot);
    void AdvancePage() noexcept;
    void GrowTo(unsigned page);
    void TrimTail() noexcept;
    void AfterFree(unsigned page) noexcept;
    template<template<unsigned> class Target, class... Args>
    void Construct(Page& pool, unsigned page, std::uint16_t local, Args&&... args);
    template<bool WithKey, template<unsigned> class Target, class... Args>
    std::uint32_t Allocate(Args&&... args);
    static std::uint32_t Pack(unsigned page, unsigned localID) noexcept;
    static std::uint32_t LocalID(std::uint32_t id) noexcept;

public:
    PagedPool() = default;
    ~PagedPool();
    PagedPool(const PagedPool&) = delete;
    PagedPool& operator=(const PagedPool&) = delete;

    static unsigned MaxSize() noexcept;
    unsigned Size() const noexcept;
    unsigned ActivePageCount() const noexcept;
    static unsigned SlotOf(std::uint32_t id) noexcept;
    unsigned AllocationEnd() const noexcept;
    std::uint64_t AllocatedMask(unsigned group) const;
    bool IsAllocated(unsigned slot) const;
    bool NextAllocated(Scan& scan) const noexcept;
    bool IsValid(std::uint32_t id) const;
    // With 4096 slots per page every checked ID is usable, including UINT32_MAX.
    std::uint32_t PackedID(unsigned slot) const;
    template<template<unsigned> class Target = PoolDetail::DefaultTarget, class... Args>
    [[nodiscard]] std::uint32_t Alloc(Args&&... args); // Throws std::bad_alloc at capacity.
    template<template<unsigned> class Target = PoolDetail::DefaultTarget, class... Args>
    [[nodiscard]] std::uint32_t AllocSlot(Args&&... args) requires Page::TracksGenerations;
    // Encoded pools can use every ID, including UINT32_MAX, and report
    // restore success separately. Dense game slots retain the DAT64 interface.
    using RestoreResult = std::conditional_t<Compact, std::uint32_t, bool>;
    RestoreResult RestoreAt(unsigned slot);
    bool FreeSlot(unsigned slot) requires Page::TracksGenerations;
    bool Free(std::uint32_t id);
    unsigned Locate(const void* item) const noexcept requires PoolDetail::HasPageValue<Page>;
    unsigned IndexOf(const value_type* item) const noexcept requires PoolDetail::HasPageValue<Page>;
    template<class Member> unsigned IndexOf(const Member* member) const noexcept
        requires requires(typename Page::value_type& item) { std::get<Member>(item); };
    std::uint32_t IDOf(const value_type* item) const requires (Page::TracksGenerations && PoolDetail::HasPageValue<Page>);
    std::uint32_t RestoreID(std::uint32_t id) requires (Page::TracksGenerations && Encoding == SlotEncoding::Dense);
    // Slot access checks storage bounds and residency, independent of occupancy.
    std::add_lvalue_reference_t<value_type> operator[](unsigned slot) requires PoolDetail::HasPageValue<Page>;
    std::add_lvalue_reference_t<const value_type> operator[](unsigned slot) const requires PoolDetail::HasPageValue<Page>;
    template<class Member> decltype(auto) Field(unsigned slot, Member member);
    template<class Member> decltype(auto) Field(unsigned slot, Member member) const;
    value_type* Find(std::uint32_t id) requires (Page::TracksGenerations && PoolDetail::HasPageValue<Page>);
    const value_type* Find(std::uint32_t id) const requires (Page::TracksGenerations && PoolDetail::HasPageValue<Page>);

    // Exposed only for pages that carry a SlotIndexTable column.
    using LocalSlot = IndexSlot<PageSize>;
    using IndexRange = SlotIndexRange<PagedPool>;
    void SetIndex(unsigned slot, unsigned group, unsigned row) requires PoolDetail::IndexedPage<Page>;
    void Unindex(unsigned slot) requires PoolDetail::IndexedPage<Page>;
    bool Indexed(unsigned slot) const requires PoolDetail::IndexedPage<Page>;
    IndexRange IndexSlots(unsigned group, unsigned row) const noexcept requires PoolDetail::IndexedPage<Page>;
    std::span<const LocalSlot> PageSlots(unsigned page, unsigned group, unsigned row) const requires PoolDetail::IndexedPage<Page>;
    void ClearIndexes() noexcept requires PoolDetail::IndexedPage<Page>;
};

// Existing page/halfword slot layouts use the same directory.
template<unsigned N, template<unsigned> class... Columns>
using PagedObjectPool = PagedPool<ObjectPool<N, Columns...>, SlotEncoding::PageInHighWord>;

template<unsigned N, template<unsigned> class... Columns>
using PagedDataArray = PagedPool<DataArray<N, Columns...>, SlotEncoding::PageInHighWord>;
