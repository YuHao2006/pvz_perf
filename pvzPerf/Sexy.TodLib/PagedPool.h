#pragma once

#include "DataArray.h"
#include <bit>

namespace PoolDetail
{
    struct NoGenerations {};
    inline constexpr unsigned MaxPages = 256;

    // Checked IDs always use 0xGGGPPSSS. Compact slots number rows
    // consecutively. The default slot encoding keeps the page in bits 16..23.
    template<bool Checked, unsigned SlotsPerPage, bool Compact, template<unsigned> class... Tables>
    class PagedPool
    {
        static_assert(SlotsPerPage > 0 && SlotsPerPage <= DATA_ARRAY_MAX_SIZE);
        static_assert(!Compact || (std::has_single_bit(SlotsPerPage) && SlotsPerPage >= 64));

    public:
        static constexpr unsigned PageSize = SlotsPerPage;
        static constexpr unsigned PageCount = MaxPages;
        static constexpr unsigned SlotPageShift = Compact ? std::countr_zero(PageSize) : 16;
        static constexpr unsigned LocalMask = (1u << SlotPageShift) - 1;
        static constexpr unsigned IdPageShift = 12;
        static constexpr unsigned IdKeyShift = 20;

        // Capacity counts usable slots. The high-water mark is in encoded slot space.
        static constexpr unsigned SlotCount = PageCount * PageSize;
        static constexpr bool TracksGenerations = Checked;
        using SlotIndex = std::uint32_t;
        using Fields = Columns<Tables<PageSize>...>;
        using value_type = typename Value<Fields>::type;

    private:
        using LocalPool = std::conditional_t<Checked,
            DataArray<PageSize, Tables...>, ObjectPool<PageSize, Tables...>>;
        struct Page final : LocalPool
        {
            using LocalPool::Reserve;
            using LocalPool::ReserveAt;
            using LocalPool::ConstructReserved;
        };

        std::array<Page*, PageCount> mPages{};
        // An evicted DataArray page keeps only its keys, so a stale ID stays stale.
        using Keys = std::array<std::uint16_t, PageSize>;
        std::conditional_t<Checked, std::array<Keys*, PageCount>, NoGenerations> mRetiredKeys{};
        std::uint8_t mFirstAvailable = 0;
        std::uint8_t mLastActive = 0;
        unsigned mSize = 0;

        // At most one page can be both resident and empty.
        unsigned mSpare = PageCount;
        std::array<std::uint64_t, PageCount> mCreated{};
        std::uint64_t mSerial = 0;

    protected:
        Page& Storage(unsigned slot) const;
        template<class Visitor> void ForEachActivePage(Visitor&& visit);

    private:
        void AdvancePage() noexcept;
        Page& Acquire(unsigned page);
        void RetainSpare(unsigned page) noexcept;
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
        static unsigned SlotOf(std::uint32_t id) noexcept;
        unsigned AllocationEnd() const noexcept;
        std::uint64_t AllocatedMask(unsigned group) const;
        bool IsAllocated(unsigned slot) const;
        bool NextAllocated(SlotScan& scan) const noexcept;
        bool IsValid(std::uint32_t id) const;
        // With 4096 slots per page every checked ID is usable, including UINT32_MAX.
        std::uint32_t PackedID(unsigned slot) const;
        template<template<unsigned> class Target = DefaultTarget, class... Args>
        [[nodiscard]] std::uint32_t Alloc(Args&&... args); // Throws std::bad_alloc at capacity.
        template<template<unsigned> class Target = DefaultTarget, class... Args>
        [[nodiscard]] std::uint32_t AllocSlot(Args&&... args) requires Checked;
        bool RestoreAt(unsigned slot);
        bool FreeSlot(unsigned slot) requires Checked;
        bool Free(std::uint32_t id);
        unsigned Locate(const void* item) const noexcept requires (!std::is_void_v<value_type>);
        unsigned IndexOf(const value_type* item) const noexcept requires (!std::is_void_v<value_type>);
        template<class Member> unsigned IndexOf(const Member* member) const noexcept
            requires requires(value_type& item) { std::get<Member>(item); };
        std::uint32_t IDOf(const value_type* item) const requires (Checked && !std::is_void_v<value_type>);
        std::uint32_t RestoreID(std::uint32_t id) requires (Checked && Compact);
        // Slot access checks storage bounds and residency, independent of occupancy.
        std::add_lvalue_reference_t<value_type> operator[](unsigned slot) requires (!std::is_void_v<value_type>);
        std::add_lvalue_reference_t<const value_type> operator[](unsigned slot) const requires (!std::is_void_v<value_type>);
        template<class Member> decltype(auto) Field(unsigned slot, Member member);
        template<class Member> decltype(auto) Field(unsigned slot, Member member) const;
        value_type* Find(std::uint32_t id) requires (Checked && !std::is_void_v<value_type>);
        const value_type* Find(std::uint32_t id) const requires (Checked && !std::is_void_v<value_type>);
    };
}

// SlotOf converts a checked ID to the same subscript used by the raw pool.
template<unsigned PageSize, template<unsigned> class... Tables>
using PagedObjectPool = PoolDetail::PagedPool<false, PageSize, false, Tables...>;

template<unsigned PageSize, template<unsigned> class... Tables>
using PagedDataArray = PoolDetail::PagedPool<true, PageSize, false, Tables...>;

// Each game table selects its own page length. Compact slots retain the
// original dense numbering across pages for draw indexes and DAT64.
template<bool Checked, unsigned SlotsPerPage, template<unsigned> class... Tables>
class GamePagedPool : public PoolDetail::PagedPool<Checked, SlotsPerPage, true, Tables...>
{
public:
    using PageStorage = PoolDetail::PagedPool<Checked, SlotsPerPage, true, Tables...>;
    static constexpr unsigned InvalidID = UINT32_MAX;
    unsigned RestoreAt(unsigned slot);
};
