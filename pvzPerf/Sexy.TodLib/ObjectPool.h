#pragma once

#include "SlotKeys.h"
#include "AllocatedSlots.inl"
#include <array>
#include <cstdint>
#include <tuple>
#include <type_traits>

// Dense slots concatenate pages. Encoded slots reserve bits 16..23 for
// the page so the low halfword can also identify owner animation bodies.
enum class SlotEncoding { Dense, PageInHighWord };

template<class Page, SlotEncoding Encoding = SlotEncoding::Dense>
class PagedPool;

// A column of objects with per-slot lifetimes. Numeric columns can instead
// declare their own named arrays without any per-slot construction hooks.
template<class T>
struct Objects
{
    template<unsigned Capacity>
    class Column
    {
        union Slot
        {
            T value;
            Slot() noexcept;
            ~Slot();
        };
        using Storage = std::conditional_t<std::is_trivial_v<T>, T, Slot>;
        std::array<Storage, Capacity> mSlots;

    public:
        using value_type = T;
        T* Address(unsigned slot) noexcept;
        const T* Address(unsigned slot) const noexcept;
        std::uint16_t Locate(const void* item) const noexcept;
        template<class... Args>
        void Construct(unsigned slot, Args&&... args) requires std::is_constructible_v<T, Args...>;
        void Destroy(unsigned slot) noexcept;
        void ConstructRun(unsigned first, unsigned count) requires std::is_trivial_v<T>;
    };
};

template<unsigned Capacity, template<unsigned> class... Columns>
class ObjectPool;

// The zero-column base owns only the slot map. Both ID policies use exactly
// the same reservations, including constructor rollback and tail shrinking.
template<unsigned Capacity>
class ObjectPool<Capacity>
{
    static_assert(Capacity > 0 && Capacity <= DATA_ARRAY_MAX_SIZE);
    std::array<std::uint64_t, (Capacity + 63) / 64> mFreeMask{};
    std::uint64_t mFreeGroups = 0;
    std::uint16_t mEnd = 0;
    std::uint16_t mSize = 0;

    template<class, SlotEncoding> friend class PagedPool;
    void MarkHole(unsigned index) noexcept;

protected:
    ObjectPool() = default;
    void ReturnSlot(unsigned index) noexcept;
    std::uint16_t Reserve();
    std::uint16_t ReserveAt(unsigned slot);
    std::uint16_t ReserveRun(unsigned count);

public:
    using Scan = PoolDetail::SlotScan;
    using SlotIndex = std::uint16_t;
    static constexpr SlotIndex InvalidID = UINT16_MAX;
    static constexpr unsigned SlotCount = Capacity;
    static constexpr bool TracksGenerations = false;

    ObjectPool(const ObjectPool&) = delete;
    ObjectPool& operator=(const ObjectPool&) = delete;
    static unsigned MaxSize();
    static SlotIndex SlotOf(unsigned id);
    unsigned Size() const;
    unsigned AllocationEnd() const;
    bool IsAllocated(unsigned index) const;
    bool NextAllocated(PoolDetail::SlotScan& scan) const noexcept;
    std::uint64_t AllocatedMask(unsigned group) const;
};

namespace PoolDetail
{
    // Unqualified indexing is available only when one column supplies a
    // unique value_type. Named numeric arrays need no object column at all.
    template<class... Tables>
    struct Columns : Tables... {};

    template<class Tables, class = void>
    struct Value { using type = void; };

    template<class Tables>
    struct Value<Tables, std::void_t<typename Tables::value_type>>
    {
        using type = typename Tables::value_type;
    };

    template<unsigned N, template<unsigned> class... Tables>
    using RowValue = typename Value<Columns<Tables<N>...>>::type;

    template<unsigned N, template<unsigned> class... Tables>
    concept HasRowValue = !std::is_void_v<RowValue<N, Tables...>>;

    template<unsigned> struct DefaultTarget;

    template<unsigned Capacity, template<unsigned> class... Tables>
    class Rows : public ObjectPool<Capacity>, public Columns<Tables<Capacity>...>
    {
        template<class, SlotEncoding> friend class ::PagedPool;
        using Slots = ObjectPool<Capacity>;
        using ColumnsType = Columns<Tables<Capacity>...>;
        using T = RowValue<Capacity, Tables...>;

    protected:
        template<template<unsigned> class Target, class... Args>
        std::uint16_t ConstructReserved(std::uint16_t slot, unsigned baseSlot, Args&&... args);
        std::uint16_t CreateRun(unsigned count);
        void ReleaseRow(unsigned slot);

    public:
        using value_type = T;
        using Fields = ColumnsType;
        // Check storage bounds only. The caller owns the object's lifetime.
        std::add_lvalue_reference_t<T> operator[](unsigned slot) requires PoolDetail::HasRowValue<Capacity, Tables...>;
        std::add_lvalue_reference_t<const T> operator[](unsigned slot) const requires PoolDetail::HasRowValue<Capacity, Tables...>;
        template<class Member> decltype(auto) Field(unsigned slot, Member member);
        template<class Member> decltype(auto) Field(unsigned slot, Member member) const;
        std::uint16_t IndexOf(const T* item) const noexcept requires PoolDetail::HasRowValue<Capacity, Tables...>;
        template<class Member>
        std::uint16_t IndexOf(const Member* member) const noexcept
            requires requires(PoolDetail::RowValue<Capacity, Tables...>& item) { std::get<Member>(item); };
    };
}

// Only the owner releases a slot. Named arrays have the lifetime of the
// pool. Columns with Construct/Destroy participate in each slot's lifetime.
template<unsigned Capacity, template<unsigned> class... Columns>
class ObjectPool : public PoolDetail::Rows<Capacity, Columns...>
{
public:
    ObjectPool() = default;
    template<template<unsigned> class Target = PoolDetail::DefaultTarget, class... Args>
    std::uint16_t Alloc(Args&&... args); // Throws std::bad_alloc at capacity.
    std::uint16_t AllocContiguous(unsigned count);
    std::uint16_t RestoreAt(unsigned slot);
    std::uint16_t AllocAt(unsigned slot);
    bool Free(unsigned slot);
};
