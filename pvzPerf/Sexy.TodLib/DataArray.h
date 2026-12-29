#pragma once
#include "ObjectPool.h"
#include "SlotKeys.h"

namespace PoolDetail
{
    template<bool Checked, unsigned SlotsPerPage, bool Compact, template<unsigned> class... Tables>
    class PagedPool;
}

// The slot map is shared with ObjectPool. An ID can only free its own
// generation, even when the owner destroys other objects recursively.
template<unsigned Capacity, template<unsigned> class... Columns>
class DataArray : public PoolDetail::Rows<Capacity, Columns...>
{
    template<bool, unsigned, bool, template<unsigned> class...>
    friend class PoolDetail::PagedPool;

    using Base = PoolDetail::Rows<Capacity, Columns...>;
    using T = typename Base::value_type;
    // One independent 12-bit generation per slot, stored in a halfword.
    std::array<std::uint16_t, Capacity> mGeneration{};
    std::uint32_t PackSlot(unsigned slot) const;
    void ReleaseSlot(unsigned slot);

public:
    static constexpr std::uint32_t InvalidID = UINT32_MAX;
    static constexpr bool TracksGenerations = true;
    DataArray() = default;
    static std::uint16_t SlotOf(std::uint32_t id);
    std::uint32_t PackedID(unsigned slot) const;
    std::uint32_t IDOf(const T* item) const requires (!std::is_void_v<T>);
    template<template<unsigned> class Target = PoolDetail::DefaultTarget, class... Args>
    [[nodiscard]] std::uint32_t Alloc(Args&&... args); // Throws std::bad_alloc at capacity.
    // Only for owners controlling the lifetime of the current occupant.
    template<template<unsigned> class Target = PoolDetail::DefaultTarget, class... Args>
    [[nodiscard]] std::uint16_t AllocSlot(Args&&... args);
    bool FreeSlot(unsigned slot);
    [[nodiscard]] std::uint32_t RestoreAt(unsigned slot);
    [[nodiscard]] std::uint32_t RestoreID(std::uint32_t id);
    bool IsValid(std::uint32_t id) const;
    T* Find(std::uint32_t id) requires (!std::is_void_v<T>);
    const T* Find(std::uint32_t id) const requires (!std::is_void_v<T>);
    bool Free(std::uint32_t id);
};
