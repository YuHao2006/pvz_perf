#pragma once

#include "DataArray.h"

namespace PoolDetail
{
    struct NoGenerations {};

    // Checked IDs use 0xGGGPPSSS. Public slots use 0x00PP0SSS for both pools.
    template<bool Checked, unsigned SlotsPerPage, template<unsigned> class... Tables>
    class PagedPool final
    {
        static_assert(SlotsPerPage > 0 && SlotsPerPage <= DATA_ARRAY_MAX_SIZE);

        static constexpr unsigned PageSize = SlotsPerPage;
        static constexpr unsigned PageCount = 256;
        static constexpr unsigned SlotPageShift = 16;
        static constexpr unsigned IdPageShift = 12;
        static constexpr unsigned IdKeyShift = 20;

    public:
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

        void AdvancePage() noexcept;
        Page& Acquire(unsigned page);
        Page& Storage(unsigned slot) const;
        void RetainSpare(unsigned page) noexcept;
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
        bool IsValid(std::uint32_t id) const;
        // With 4096 slots per page every checked ID is usable, including UINT32_MAX.
        std::uint32_t PackedID(unsigned slot) const;
        template<template<unsigned> class Target = DefaultTarget, class... Args>
        [[nodiscard]] std::uint32_t Alloc(Args&&... args); // Throws std::bad_alloc at capacity.
        bool Free(std::uint32_t id);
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
using PagedObjectPool = PoolDetail::PagedPool<false, PageSize, Tables...>;

template<unsigned PageSize, template<unsigned> class... Tables>
using PagedDataArray = PoolDetail::PagedPool<true, PageSize, Tables...>;
