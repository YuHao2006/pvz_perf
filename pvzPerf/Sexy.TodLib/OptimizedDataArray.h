#pragma once
#include "ObjectPool.h"
#include "SlotKeys.h"

// Occupancy belongs to ObjectPool. Each slot keeps its generation across
// holes, tail shrinkage and restoration into the same pool.
template<unsigned Capacity>
struct SlotGenerations
{
    std::array<std::uint16_t, Capacity> mGeneration;
};

// Extra columns stay accessible by name. Keep the keys and all raw allocation
// operations private even when a caller adds further columns.
template<class T, unsigned Capacity, template<unsigned> class... Columns>
class OptimizedDataArray final : public OptimizedDataArray<T, Capacity>, public Columns<Capacity>...
{
};

template<class T, unsigned Capacity>
class OptimizedDataArray<T, Capacity> : private ObjectPool<T, Capacity, SlotGenerations>
{
    using Base = ObjectPool<T, Capacity, SlotGenerations>;
    using Base::mGeneration;

    std::uint32_t PackSlot(unsigned slot) const;

public:
    using typename Base::value_type;
    using Base::Size;
    using Base::MaxSize;
    using Base::SlotCount;
    using Base::AllocationEnd;
    using Base::IsAllocated;
    using Base::IndexOf;
    using Base::operator[];

    static constexpr std::uint32_t InvalidID = UINT32_MAX;
    static constexpr bool TracksGenerations = true;
    OptimizedDataArray();

    // Only the owner of a live slot may convert it to a current ID.
    static unsigned SlotOf(std::uint32_t id);
    std::uint32_t PackedID(unsigned slot) const;
    std::uint32_t IDOf(const T* item) const;
    template<class... Args>
    [[nodiscard]] std::uint32_t Alloc(Args&&... args);
    [[nodiscard]] std::uint32_t RestoreAt(unsigned slot);
    [[nodiscard]] std::uint32_t RestoreID(std::uint32_t id);
    T* Find(std::uint32_t id);
    bool Free(std::uint32_t id);
};
