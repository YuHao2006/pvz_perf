// Included by ObjectPool.cpp for game instantiations and by the standalone
// pool tests for their own column types.
#pragma once
#include "DataArray.h"
#include <bit>
#include <cassert>
#include <memory>
#include <stdexcept>
#include <utility>

template<unsigned Capacity>
unsigned ObjectPool<Capacity>::MaxSize()
{
    return Capacity;
}

template<unsigned Capacity>
std::uint16_t ObjectPool<Capacity>::SlotOf(unsigned id)
{
    return id < Capacity ? static_cast<SlotIndex>(id) : InvalidID;
}

template<unsigned Capacity>
unsigned ObjectPool<Capacity>::Size() const
{
    return mSize;
}

template<unsigned Capacity>
unsigned ObjectPool<Capacity>::AllocationEnd() const
{
    return mEnd;
}

template<unsigned Capacity>
void ObjectPool<Capacity>::MarkHole(unsigned index) noexcept
{
    const unsigned group = index / 64;
    mFreeMask[group] |= std::uint64_t{1} << (index % 64);
    mFreeGroups |= std::uint64_t{1} << group;
}

template<unsigned Capacity>
void ObjectPool<Capacity>::ReturnSlot(unsigned index) noexcept
{
    --mSize;
    if (index + 1 != mEnd)
    {
        MarkHole(index);
        return;
    }

    // Trim the tail one word at a time. Bits beyond the new end must be
    // cleared so that Alloc cannot treat unused capacity as a recycled slot.
    mEnd = static_cast<std::uint16_t>(index);
    while (mEnd)
    {
        const unsigned group = (mEnd - 1) / 64;
        const auto last = std::uint64_t{1} << ((mEnd - 1) % 64);
        auto& holes = mFreeMask[group];
        if (!(holes & last))
            break;

        const auto liveBelow = (last - 1) & ~holes;
        const unsigned kept = std::bit_width(liveBelow);
        holes &= (std::uint64_t{1} << kept) - 1;
        if (!holes)
            mFreeGroups &= ~(std::uint64_t{1} << group);
        mEnd = static_cast<std::uint16_t>(group * 64 + kept);
        if (kept)
            break;
    }
}

template<unsigned Capacity>
std::uint16_t ObjectPool<Capacity>::Reserve()
{
    unsigned index;
    if (mFreeGroups)
    {
        const unsigned group = std::countr_zero(mFreeGroups);
        auto& holes = mFreeMask[group];
        index = group * 64 + std::countr_zero(holes);
        holes &= holes - 1;
        if (!holes)
            mFreeGroups &= ~(std::uint64_t{1} << group);
    }
    else
    {
        if (mEnd == Capacity) [[unlikely]]
            throw std::bad_alloc();
        index = mEnd++;
    }
    ++mSize;
    return static_cast<SlotIndex>(index);
}

template<unsigned Capacity>
std::uint16_t ObjectPool<Capacity>::ReserveRun(unsigned count)
{
    if (count == 0)
        throw std::invalid_argument("Empty object pool allocation");
    if (count > Capacity - mEnd)
        throw std::bad_alloc();

    const unsigned first = mEnd;
    mEnd += static_cast<std::uint16_t>(count);
    mSize += static_cast<std::uint16_t>(count);
    return static_cast<SlotIndex>(first);
}

template<unsigned Capacity>
bool ObjectPool<Capacity>::IsAllocated(unsigned index) const
{
    return index < mEnd && !(mFreeMask[index / 64] & (std::uint64_t{1} << (index % 64)));
}

template<unsigned Capacity>
bool ObjectPool<Capacity>::NextAllocated(PoolDetail::SlotScan& scan) const noexcept
{
    for (; scan.base < mEnd; scan.base += 64, scan.suffix = UINT64_MAX)
    {
        const auto live = ~mFreeMask[scan.base / 64] & scan.suffix;
        if (!live)
            continue;
        scan.slot = scan.base + std::countr_zero(live);
        // Mask through the lowest set bit. Re-read all higher bits next time.
        scan.suffix = ~(live ^ (live - 1));
        // Unused capacity above the high-water mark also has clear free bits.
        return scan.slot < mEnd;
    }
    return false;
}

template<unsigned Capacity>
std::uint64_t ObjectPool<Capacity>::AllocatedMask(unsigned group) const
{
    if (group >= mFreeMask.size() || group * 64 >= mEnd)
        return 0;
    const unsigned remaining = mEnd - group * 64;
    const auto allocated = ~mFreeMask[group];
    return remaining >= 64 ? allocated : allocated & ((std::uint64_t{1} << remaining) - 1);
}

template<unsigned Capacity>
std::uint16_t ObjectPool<Capacity>::ReserveAt(unsigned slot)
{
    if (slot >= Capacity || IsAllocated(slot))
        return InvalidID;
    if (slot >= mEnd)
    {
        for (unsigned i = mEnd; i < slot; ++i)
            MarkHole(i);
        mEnd = static_cast<std::uint16_t>(slot + 1);
    }
    else
    {
        const auto group = slot / 64;
        mFreeMask[group] &= ~(std::uint64_t{1} << (slot % 64));
        if (!mFreeMask[group])
            mFreeGroups &= ~(std::uint64_t{1} << group);
    }
    ++mSize;
    return static_cast<SlotIndex>(slot);
}

template<class T>
template<unsigned N>
Objects<T>::Column<N>::Slot::Slot() noexcept {}

template<class T>
template<unsigned N>
Objects<T>::Column<N>::Slot::~Slot() {}

template<class T>
template<unsigned N>
const T* Objects<T>::Column<N>::Address(unsigned slot) const noexcept
{
    if constexpr (std::is_trivial_v<T>)
        return &mSlots[slot];
    else
        return &mSlots[slot].value;
}

template<class T>
template<unsigned N>
T* Objects<T>::Column<N>::Address(unsigned slot) noexcept
{
    return const_cast<T*>(std::as_const(*this).Address(slot));
}

template<class T>
template<unsigned N>
std::uint16_t Objects<T>::Column<N>::Locate(const void* item) const noexcept
{
    const auto offset = reinterpret_cast<std::uintptr_t>(item) - reinterpret_cast<std::uintptr_t>(mSlots.data());
    return offset < sizeof(mSlots) ? static_cast<std::uint16_t>(offset / sizeof(Storage)) : UINT16_MAX;
}

template<class T>
template<unsigned N>
template<class... Args>
void Objects<T>::Column<N>::Construct(unsigned slot, Args&&... args) requires std::is_constructible_v<T, Args...>
{
    std::construct_at(Address(slot), std::forward<Args>(args)...);
}

template<class T>
template<unsigned N>
void Objects<T>::Column<N>::Destroy(unsigned slot) noexcept
{
    std::destroy_at(Address(slot));
}

template<class T>
template<unsigned N>
void Objects<T>::Column<N>::ConstructRun(unsigned first, unsigned count) requires std::is_trivial_v<T>
{
    std::uninitialized_value_construct_n(Address(first), count);
}

namespace PoolDetail
{
    // Constructor arguments belong to exactly one column. A named target
    // disambiguates pools with several independently constructed columns.
    template<class Column, class... Args>
    concept Accepts = requires(Column& column, unsigned slot, Args&&... args) {
        column.Construct(slot, std::forward<Args>(args)...);
    };

    template<class Column>
    void DestroyColumn(Column& column, unsigned slot) noexcept
    {
        if constexpr (requires { column.Destroy(slot); })
        {
            static_assert(noexcept(column.Destroy(slot)));
            column.Destroy(slot);
        }
    }

    template<class First, class... Rest>
    void DestroyColumns(auto& rows, unsigned slot) noexcept
    {
        if constexpr (sizeof...(Rest))
            DestroyColumns<Rest...>(rows, slot);
        DestroyColumn(static_cast<First&>(rows), slot);
    }

    template<class Target, class First, class... Rest>
    void ConstructColumns(auto& rows, unsigned slot, unsigned baseSlot, auto&&... args)
    {
        auto& column = static_cast<First&>(rows);
        if constexpr (std::is_same_v<First, Target> ||
            (std::is_void_v<Target> && Accepts<First, decltype(args)...>))
            column.Construct(slot, std::forward<decltype(args)>(args)...);
        else if constexpr (Accepts<First>)
            column.Construct(slot);
        else
            static_assert(!requires { column.Destroy(slot); }, "Column requires constructor arguments");

        // Storage and lifecycle hooks use the local index. Actors keep the public slot.
        if constexpr (requires { column.Address(slot)->BindPoolSlot(baseSlot + slot); })
        {
            static_assert(noexcept(column.Address(slot)->BindPoolSlot(baseSlot + slot)));
            column.Address(slot)->BindPoolSlot(baseSlot + slot);
        }

        if constexpr (sizeof...(Rest))
        {
            try
            {
                ConstructColumns<Target, Rest...>(rows, slot, baseSlot, std::forward<decltype(args)>(args)...);
            }
            catch (...)
            {
                DestroyColumn(column, slot);
                throw;
            }
        }
    }

    template<unsigned N, template<unsigned> class... C>
    template<template<unsigned> class Target, class... Args>
    std::uint16_t Rows<N, C...>::ConstructReserved(std::uint16_t slot, unsigned baseSlot, Args&&... args)
    {
        if (slot == Slots::InvalidID)
            return slot;
        using Selected = std::conditional_t<std::is_same_v<Target<N>, DefaultTarget<N>>, void, Target<N>>;
        if constexpr (!std::is_void_v<Selected>)
            static_assert((std::is_same_v<Selected, C<N>> || ...), "Unknown target column");
        else if constexpr (sizeof...(Args))
            static_assert((unsigned(Accepts<C<N>, Args...>) + ...) == 1, "Select one constructor column");
        try
        {
            ConstructColumns<Selected, C<N>...>(*this, slot, baseSlot, std::forward<Args>(args)...);
        }
        catch (...)
        {
            this->ReturnSlot(slot);
            throw;
        }
        return slot;
    }

    template<unsigned N, template<unsigned> class... C>
    std::uint16_t Rows<N, C...>::CreateRun(unsigned count)
    {
        const auto first = this->ReserveRun(count);
        unsigned constructed = 0;
        try
        {
            // One contiguous zero fill for the magnet run.
            if constexpr (sizeof...(C) == 1 && requires { this->ConstructRun(first, count); })
                this->ConstructRun(first, count);
            else
                for (; constructed < count; ++constructed)
                    ConstructColumns<void, C<N>...>(*this, first + constructed, 0);
        }
        catch (...)
        {
            while (constructed)
                DestroyColumns<C<N>...>(*this, first + --constructed);
            for (unsigned i = count; i; --i)
                this->ReturnSlot(first + i - 1);
            throw;
        }
        return first;
    }

    template<unsigned N, template<unsigned> class... C>
    void Rows<N, C...>::ReleaseRow(unsigned slot)
    {
        DestroyColumns<C<N>...>(*this, slot);
        this->ReturnSlot(slot);
    }

    template<unsigned N, template<unsigned> class... C>
    auto Rows<N, C...>::operator[](unsigned slot) -> std::add_lvalue_reference_t<T> requires PoolDetail::HasRowValue<N, C...>
    {
        if (slot >= N) [[unlikely]]
            throw std::out_of_range("Pool slot out of range");
        return *this->Address(slot);
    }

    template<unsigned N, template<unsigned> class... C>
    auto Rows<N, C...>::operator[](unsigned slot) const -> std::add_lvalue_reference_t<const T> requires PoolDetail::HasRowValue<N, C...>
    {
        if (slot >= N) [[unlikely]]
            throw std::out_of_range("Pool slot out of range");
        return *this->Address(slot);
    }

    template<unsigned N, template<unsigned> class... C>
    template<class Member>
    decltype(auto) Rows<N, C...>::Field(unsigned slot, Member member)
    {
        if (slot >= N) [[unlikely]]
            throw std::out_of_range("Pool slot out of range");
        return (this->*member)[slot];
    }

    template<unsigned N, template<unsigned> class... C>
    template<class Member>
    decltype(auto) Rows<N, C...>::Field(unsigned slot, Member member) const
    {
        if (slot >= N) [[unlikely]]
            throw std::out_of_range("Pool slot out of range");
        return (this->*member)[slot];
    }

    template<unsigned N, template<unsigned> class... C>
    std::uint16_t Rows<N, C...>::IndexOf(const T* item) const noexcept requires PoolDetail::HasRowValue<N, C...>
    {
        const auto slot = this->Locate(item);
        return slot < this->AllocationEnd() && this->Address(slot) == item ? slot : Slots::InvalidID;
    }

    template<unsigned N, template<unsigned> class... C>
    template<class Member>
    std::uint16_t Rows<N, C...>::IndexOf(const Member* member) const noexcept
        requires requires(PoolDetail::RowValue<N, C...>& item) { std::get<Member>(item); }
    {
        const auto slot = this->Locate(member);
        if (!this->IsAllocated(slot) || &std::get<Member>((*this)[slot]) != member)
            return Slots::InvalidID;
        return slot;
    }
}

template<unsigned N, template<unsigned> class... C>
template<template<unsigned> class Target, class... Args>
std::uint16_t ObjectPool<N, C...>::Alloc(Args&&... args)
{
    return this->template ConstructReserved<Target>(this->Reserve(), 0, std::forward<Args>(args)...);
}

template<unsigned N, template<unsigned> class... C>
std::uint16_t ObjectPool<N, C...>::AllocContiguous(unsigned count)
{
    return this->CreateRun(count);
}

template<unsigned N, template<unsigned> class... C>
std::uint16_t ObjectPool<N, C...>::RestoreAt(unsigned slot)
{
    return slot < this->AllocationEnd() ? this->InvalidID : AllocAt(slot);
}

template<unsigned N, template<unsigned> class... C>
std::uint16_t ObjectPool<N, C...>::AllocAt(unsigned slot)
{
    return this->template ConstructReserved<PoolDetail::DefaultTarget>(this->ReserveAt(slot), 0);
}

template<unsigned N, template<unsigned> class... C>
bool ObjectPool<N, C...>::Free(unsigned slot)
{
    if (!this->IsAllocated(slot))
        return false;
    this->ReleaseRow(slot);
    return true;
}

template<unsigned N, template<unsigned> class... C>
std::uint16_t DataArray<N, C...>::SlotOf(std::uint32_t id)
{
    return (id & ~DATA_ARRAY_ID_MASK) ? UINT16_MAX : static_cast<std::uint16_t>(id & DATA_ARRAY_INDEX_MASK);
}

template<unsigned N, template<unsigned> class... C>
std::uint32_t DataArray<N, C...>::PackedID(unsigned slot) const
{
    return this->IsAllocated(slot) && mGeneration[slot] != UINT16_MAX ? PackSlot(slot) : InvalidID;
}

template<unsigned N, template<unsigned> class... C>
std::uint32_t DataArray<N, C...>::IDOf(const T* item) const requires PoolDetail::HasRowValue<N, C...>
{
    if constexpr (requires { item->mActorSlot; })
    {
        if (!item || !this->IsAllocated(item->mActorSlot) || &(*this)[item->mActorSlot] != item)
            return InvalidID;
        return PackedID(item->mActorSlot);
    }
    return PackedID(this->IndexOf(item));
}

template<unsigned N, template<unsigned> class... C>
std::uint32_t DataArray<N, C...>::PackSlot(unsigned slot) const
{
    if (slot == Base::InvalidID)
        return InvalidID;
    return (std::uint32_t{mGeneration[slot]} << DATA_ARRAY_KEY_SHIFT) | slot;
}

template<unsigned N, template<unsigned> class... C>
template<template<unsigned> class Target, class... Args>
std::uint32_t DataArray<N, C...>::Alloc(Args&&... args)
{
    return PackSlot(AllocSlot<Target>(std::forward<Args>(args)...));
}

template<unsigned N, template<unsigned> class... C>
template<template<unsigned> class Target, class... Args>
std::uint16_t DataArray<N, C...>::AllocSlot(Args&&... args)
{
    return this->template ConstructReserved<Target>(this->Reserve(), 0, std::forward<Args>(args)...);
}

template<unsigned N, template<unsigned> class... C>
std::uint32_t DataArray<N, C...>::RestoreAt(unsigned slot)
{
    if (slot < this->AllocationEnd())
        return InvalidID;
    return PackSlot(this->template ConstructReserved<PoolDetail::DefaultTarget>(this->ReserveAt(slot), 0));
}

template<unsigned N, template<unsigned> class... C>
std::uint32_t DataArray<N, C...>::RestoreID(std::uint32_t id)
{
    const auto slot = SlotOf(id);
    const auto generation = static_cast<std::uint16_t>(id >> DATA_ARRAY_KEY_SHIFT);
    if (RestoreAt(slot) == InvalidID)
        return InvalidID;
    mGeneration[slot] = generation;
    return id;
}

template<unsigned N, template<unsigned> class... C>
bool DataArray<N, C...>::IsValid(std::uint32_t id) const
{
    const auto slot = SlotOf(id);
    const auto key = id >> DATA_ARRAY_KEY_SHIFT;
    return this->IsAllocated(slot) && mGeneration[slot] == key;
}

template<unsigned N, template<unsigned> class... C>
auto DataArray<N, C...>::Find(std::uint32_t id) -> T* requires PoolDetail::HasRowValue<N, C...>
{
    return IsValid(id) ? this->Address(SlotOf(id)) : nullptr;
}

template<unsigned N, template<unsigned> class... C>
auto DataArray<N, C...>::Find(std::uint32_t id) const -> const T* requires PoolDetail::HasRowValue<N, C...>
{
    return IsValid(id) ? this->Address(SlotOf(id)) : nullptr;
}

template<unsigned N, template<unsigned> class... C>
bool DataArray<N, C...>::Free(std::uint32_t id)
{
    if (!IsValid(id))
        return false;
    ReleaseSlot(SlotOf(id));
    return true;
}

template<unsigned N, template<unsigned> class... C>
bool DataArray<N, C...>::FreeSlot(unsigned slot)
{
    if (!this->IsAllocated(slot) || mGeneration[slot] == UINT16_MAX)
        return false;
    ReleaseSlot(slot);
    return true;
}

template<unsigned N, template<unsigned> class... C>
void DataArray<N, C...>::ReleaseSlot(unsigned slot)
{
    // Zero is a live generation. Hide this key until all destructors return.
    const auto generation = mGeneration[slot];
    mGeneration[slot] = UINT16_MAX;
    this->ReleaseRow(slot);
    mGeneration[slot] = (generation + 1u) & DATA_ARRAY_GENERATION_MASK;
}
