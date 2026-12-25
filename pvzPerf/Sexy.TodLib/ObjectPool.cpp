#include "ObjectPool.h"
#include "OptimizedDataArray.h"
#include "TodParticle.h"
#include "Attachment.h"
#ifndef PVZ_PARTICLE_POOL_ONLY
#ifndef PVZ_GIFT_POOL_ONLY
#include "Lawn/Board.h"
#include "Reanimator.h"
#endif
#include "GameConstants.h"
#include "Lawn/Plant.h"
#include "Lawn/System/PlayerInfo.h"

#endif
#include <cassert>
#include <bit>
#include <memory>
#include <stdexcept>
#include <utility>

template<class T, unsigned Capacity>
ObjectPool<T, Capacity>::Slot::Slot() noexcept
{
}

// Active values have caller-managed lifetimes. Only Free invokes ~T().
template<class T, unsigned Capacity>
ObjectPool<T, Capacity>::Slot::~Slot()
{
}

template<class T, unsigned Capacity>
ObjectPool<T, Capacity>::ObjectPool() = default;

template<class T, unsigned Capacity>
ObjectPool<T, Capacity>::~ObjectPool() = default;

template<class T, unsigned Capacity>
unsigned ObjectPool<T, Capacity>::MaxSize()
{
    return Capacity;
}

template<class T, unsigned Capacity>
std::uint16_t ObjectPool<T, Capacity>::SlotOf(unsigned id)
{
    return id < Capacity ? static_cast<SlotIndex>(id) : InvalidID;
}

template<class T, unsigned Capacity>
unsigned ObjectPool<T, Capacity>::Size() const
{
    return mSize;
}

template<class T, unsigned Capacity>
unsigned ObjectPool<T, Capacity>::AllocationEnd() const
{
    return mEnd;
}

template<class T, unsigned Capacity>
T* ObjectPool<T, Capacity>::Address(unsigned index) noexcept
{
    if constexpr (std::is_trivial_v<T>)
        return &mSlots[index];
    else
        return &mSlots[index].value;
}

template<class T, unsigned Capacity>
void ObjectPool<T, Capacity>::MarkHole(unsigned index) noexcept
{
    const unsigned group = index / 64;
    mFreeMask[group] |= std::uint64_t{1} << (index % 64);
    mFreeGroups |= std::uint64_t{1} << group;
}

template<class T, unsigned Capacity>
void ObjectPool<T, Capacity>::ReturnSlot(unsigned index) noexcept
{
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

template<class T, unsigned Capacity>
template<class... Args>
std::uint16_t ObjectPool<T, Capacity>::Alloc(Args&&... args)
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
        if (mEnd == Capacity)
            return InvalidID;
        index = mEnd++;
    }
    try
    {
        std::construct_at(Address(index), std::forward<Args>(args)...);
    }
    catch (...)
    {
        ReturnSlot(index);
        throw;
    }
    ++mSize;
    return static_cast<SlotIndex>(index);
}

template<class T, unsigned Capacity>
std::uint16_t ObjectPool<T, Capacity>::AllocContiguous(unsigned count)
{
    if (count == 0)
        throw std::invalid_argument("Empty object pool allocation");
    if (count > Capacity - mEnd)
        throw std::bad_alloc();

    const unsigned first = mEnd;
    mEnd += static_cast<std::uint16_t>(count);
    unsigned constructed = 0;
    try
    {
        // Only trivial payloads have contiguous T storage. MagnetItem{} is
        // entirely zero, so the five-slot batch can use a single zero fill.
        if constexpr (std::is_trivial_v<T>)
            std::uninitialized_value_construct_n(Address(first), count);
        else
            for (; constructed < count; ++constructed)
                std::construct_at(Address(first + constructed));
    }
    catch (...)
    {
        while (constructed)
            std::destroy_at(Address(first + --constructed));
        for (unsigned i = count; i; --i)
            ReturnSlot(first + i - 1);
        throw;
    }
    mSize += static_cast<std::uint16_t>(count);
    return static_cast<SlotIndex>(first);
}

template<class T, unsigned Capacity>
bool ObjectPool<T, Capacity>::IsAllocated(unsigned index) const
{
    return index < mEnd && !(mFreeMask[index / 64] & (std::uint64_t{1} << (index % 64)));
}

template<class T, unsigned Capacity>
T& ObjectPool<T, Capacity>::operator[](unsigned index)
{
    assert(IsAllocated(index));
    return *Address(index);
}

template<class T, unsigned Capacity>
const T& ObjectPool<T, Capacity>::operator[](unsigned index) const
{
    assert(IsAllocated(index));
    if constexpr (std::is_trivial_v<T>)
        return mSlots[index];
    else
        return mSlots[index].value;
}

// The value is the first member of the slot. Stack previews and other pools
// can pass through the same animation entry points.
template<class T, unsigned Capacity>
std::uint16_t ObjectPool<T, Capacity>::IndexOf(const T* value) const noexcept
{
    const auto offset = reinterpret_cast<std::uintptr_t>(value) -
        reinterpret_cast<std::uintptr_t>(mSlots.data());
    if (offset >= sizeof(Storage) * mEnd || offset % sizeof(Storage))
        return InvalidID;
    return static_cast<SlotIndex>(offset / sizeof(Storage));
}

// Tuple member order is implementation-defined. Locate the containing slot
// by stride, then verify the member address without assuming a fixed offset.
template<class T, unsigned Capacity>
template<class Member> requires requires(T& slot) { std::get<Member>(slot); }
std::uint16_t ObjectPool<T, Capacity>::IndexOf(const Member* member) const noexcept
{
    const auto offset = reinterpret_cast<std::uintptr_t>(member) -
        reinterpret_cast<std::uintptr_t>(mSlots.data());
    if (offset >= sizeof(Storage) * mEnd)
        return InvalidID;
    const auto slot = static_cast<SlotIndex>(offset / sizeof(Storage));
    if (!IsAllocated(slot) || &std::get<Member>((*this)[slot]) != member)
        return InvalidID;
    return slot;
}

template<class T, unsigned Capacity>
bool ObjectPool<T, Capacity>::Free(unsigned index)
{
    if (!IsAllocated(index))
        return false;
    std::destroy_at(Address(index));
    --mSize;
    ReturnSlot(index);
    return true;
}

// Save records arrive in increasing slot order. Recreate only live objects.
template<class T, unsigned Capacity>
std::uint16_t ObjectPool<T, Capacity>::RestoreAt(unsigned index)
{
    if (index < mEnd || index >= Capacity)
        return InvalidID;
    std::construct_at(Address(index));
    for (unsigned i = mEnd; i < index; ++i)
        MarkHole(i);
    mEnd = static_cast<std::uint16_t>(index + 1);
    ++mSize;
    return static_cast<SlotIndex>(index);
}

template<class T, unsigned Capacity>
std::uint16_t ObjectPool<T, Capacity>::AllocAt(unsigned index) requires std::is_default_constructible_v<T>
{
    if (index >= mEnd)
        return RestoreAt(index);
    if (IsAllocated(index))
        return InvalidID;
    std::construct_at(Address(index));
    const auto group = index / 64;
    mFreeMask[group] &= ~(std::uint64_t{1} << (index % 64));
    if (!mFreeMask[group])
        mFreeGroups &= ~(std::uint64_t{1} << group);
    ++mSize;
    return static_cast<SlotIndex>(index);
}

template<class T, unsigned Capacity>
OptimizedDataArray<T, Capacity>::OptimizedDataArray()
{
    mGeneration.fill(DATA_ARRAY_KEY_FIRST);
}

template<class T, unsigned Capacity>
unsigned OptimizedDataArray<T, Capacity>::SlotOf(std::uint32_t id)
{
    return id & DATA_ARRAY_INDEX_MASK;
}

template<class T, unsigned Capacity>
std::uint32_t OptimizedDataArray<T, Capacity>::PackedID(unsigned slot) const
{
    if (!Base::IsAllocated(slot) || !mGeneration[slot])
        return InvalidID;
    return PackSlot(slot);
}

template<class T, unsigned Capacity>
std::uint32_t OptimizedDataArray<T, Capacity>::IDOf(const T* item) const
{
    if constexpr (requires { item->mActorSlot; })
    {
        if (!item || !Base::IsAllocated(item->mActorSlot) || &Base::operator[](item->mActorSlot) != item)
            return InvalidID;
        return PackSlot(item->mActorSlot);
    }
    return PackedID(Base::IndexOf(item));
}

template<class T, unsigned Capacity>
std::uint32_t OptimizedDataArray<T, Capacity>::PackSlot(unsigned slot) const
{
    if (slot == Base::InvalidID)
        return InvalidID;
    return (std::uint32_t{mGeneration[slot]} << DATA_ARRAY_KEY_SHIFT) | slot;
}

template<class T, unsigned Capacity>
template<class... Args>
std::uint32_t OptimizedDataArray<T, Capacity>::Alloc(Args&&... args)
{
    const auto slot = Base::Alloc(std::forward<Args>(args)...);
    if constexpr (requires(T& value) { value.BindPoolSlot(slot); })
        if (slot != Base::InvalidID)
            Base::operator[](slot).BindPoolSlot(slot);
    return PackSlot(slot);
}

template<class T, unsigned Capacity>
std::uint32_t OptimizedDataArray<T, Capacity>::RestoreAt(unsigned slot)
{
    const auto restored = Base::RestoreAt(slot);
    if constexpr (requires(T& value) { value.BindPoolSlot(slot); })
        if (restored != Base::InvalidID)
            Base::operator[](restored).BindPoolSlot(restored);
    return PackSlot(restored);
}

template<class T, unsigned Capacity>
std::uint32_t OptimizedDataArray<T, Capacity>::RestoreID(std::uint32_t id)
{
    const auto slot = SlotOf(id);
    const auto generation = static_cast<std::uint16_t>(id >> DATA_ARRAY_KEY_SHIFT);
    if (!generation || RestoreAt(slot) == InvalidID)
        return InvalidID;
    mGeneration[slot] = generation;
    return id;
}

template<class T, unsigned Capacity>
T* OptimizedDataArray<T, Capacity>::Find(std::uint32_t id)
{
    const auto slot = SlotOf(id);
    const auto key = id >> DATA_ARRAY_KEY_SHIFT;
    if (!key || !Base::IsAllocated(slot) || mGeneration[slot] != key)
        return nullptr;
    return &Base::operator[](slot);
}

template<class T, unsigned Capacity>
bool OptimizedDataArray<T, Capacity>::Free(std::uint32_t id)
{
    if (!Find(id))
        return false;
    const auto slot = SlotOf(id);
    // Hide this ID during recursive child destruction. Only this slot advances.
    auto next = mGeneration[slot];
    mGeneration[slot] = 0;
    const bool released = Base::Free(slot);
    if (++next == 0)
        next = DATA_ARRAY_KEY_FIRST;
    mGeneration[slot] = next;
    return released;
}

template class ObjectPool<TodParticleCluster, PARTICLE_CLUSTER_CAPACITY>;
template std::uint16_t ObjectPool<TodParticleCluster, PARTICLE_CLUSTER_CAPACITY>::Alloc<>();
template class ObjectPool<TodParticleEmitter, PARTICLE_EMITTER_CAPACITY>;
template std::uint16_t ObjectPool<TodParticleEmitter, PARTICLE_EMITTER_CAPACITY>::Alloc<>();
template class ObjectPool<ParticleSlot, PARTICLE_POOL_CAPACITY>;
template std::uint16_t ObjectPool<ParticleSlot, PARTICLE_POOL_CAPACITY>::Alloc<>();
template std::uint16_t ObjectPool<ParticleSlot, PARTICLE_POOL_CAPACITY>::IndexOf<TodParticle>(const TodParticle*) const noexcept;

#ifndef PVZ_PARTICLE_POOL_ONLY

static_assert(std::is_trivial_v<MagnetItem>);
template class ObjectPool<MagnetItem, Plant::MagnetCapacity>;
template std::uint16_t ObjectPool<MagnetItem, Plant::MagnetCapacity>::Alloc<>();

template class ObjectPool<PottedPlant, GARDEN_GIFT_CAPACITY>;
template std::uint16_t ObjectPool<PottedPlant, GARDEN_GIFT_CAPACITY>::Alloc<>();

#ifdef PVZ_GIFT_POOL_ONLY
template class ObjectPool<unsigned, 4096>;
template std::uint16_t ObjectPool<unsigned, 4096>::Alloc<>();
template class OptimizedDataArray<unsigned, 4096>;
template std::uint32_t OptimizedDataArray<unsigned, 4096>::Alloc<>();
#else
template class ObjectPool<Plant, PLANT_POOL_CAPACITY>;
template class ObjectPool<Zombie, ZOMBIE_POOL_CAPACITY>;
template std::uint16_t ObjectPool<Plant, PLANT_POOL_CAPACITY>::Alloc<>();
template std::uint16_t ObjectPool<Zombie, ZOMBIE_POOL_CAPACITY>::Alloc<>();
template class OptimizedDataArray<Plant, PLANT_POOL_CAPACITY>;
template class OptimizedDataArray<Zombie, ZOMBIE_POOL_CAPACITY>;
template std::uint32_t OptimizedDataArray<Plant, PLANT_POOL_CAPACITY>::Alloc<>();
template std::uint32_t OptimizedDataArray<Zombie, ZOMBIE_POOL_CAPACITY>::Alloc<>();
template class ObjectPool<AttachReanim, ReanimationHolder::AttachedCapacity>;
template std::uint16_t ObjectPool<AttachReanim, ReanimationHolder::AttachedCapacity>::Alloc(
    ReanimationHolder&, ReanimationType&, float&, float&, BoardDrawPlacement&, std::int64_t&);
template class OptimizedDataArray<AttachReanim, ReanimationHolder::AttachedCapacity>;
template std::uint32_t OptimizedDataArray<AttachReanim, ReanimationHolder::AttachedCapacity>::Alloc(
    ReanimationHolder&, ReanimationType&, float&, float&, BoardDrawPlacement&, std::int64_t&);
template class ObjectPool<Reanimation, ReanimationHolder::BodyCapacity>;
template class ObjectPool<Reanimation, ReanimationHolder::PickupCapacity>;
template class ObjectPool<Reanimation, ReanimationHolder::Capacity>;
template std::uint16_t ObjectPool<Reanimation, ReanimationHolder::Capacity>::Alloc(
    ReanimationHolder&, ReanimationType&, float&, float&, BoardDrawPlacement&, std::int64_t&);
template std::uint16_t ObjectPool<Reanimation, ReanimationHolder::Capacity>::Alloc<>();
template class ObjectPool<Pickup, PICKUP_POOL_CAPACITY>;
template std::uint16_t ObjectPool<Pickup, PICKUP_POOL_CAPACITY>::Alloc<>();
template class ObjectPool<GridItem, GRID_ITEM_POOL_CAPACITY>;
template std::uint16_t ObjectPool<GridItem, GRID_ITEM_POOL_CAPACITY>::Alloc(Board&, GridItemType&, int&, int&);
template class ObjectPool<Projectile, PROJECTILE_POOL_CAPACITY>;
template std::uint16_t ObjectPool<Projectile, PROJECTILE_POOL_CAPACITY>::Alloc(
    int&, int&, BoardDrawPlacement&, int&, ProjectileType&);
template std::uint16_t ObjectPool<Projectile, PROJECTILE_POOL_CAPACITY>::Alloc(
    int&, int&, BoardDrawPlacement&, int&, ProjectileType&, std::int64_t&);
template class ObjectPool<LawnMower, LAWNMOWER_POOL_CAPACITY>;
template std::uint16_t ObjectPool<LawnMower, LAWNMOWER_POOL_CAPACITY>::Alloc(Board&, int&);
template std::uint16_t ObjectPool<LawnMower, LAWNMOWER_POOL_CAPACITY>::Alloc<>();
#endif

#endif
