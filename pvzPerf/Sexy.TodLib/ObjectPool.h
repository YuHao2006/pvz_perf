#pragma once

#include <array>
#include <cstdint>
#include <type_traits>

// A single owner releases each slot immediately. An old slot number cannot
// distinguish a replacement object. Owners must Free each object before teardown.
// Instantiate each supported type and constructor signature in ObjectPool.cpp.
template<class T, unsigned Capacity>
class ObjectPool
{
    static_assert(Capacity > 0 && Capacity <= 64 * 64);
    // Inactive slots contain no T. Allocation and restore start its lifetime.
    union Slot
    {
        T value;
        Slot() noexcept;
        ~Slot();
    };
    // Trivial values form a real T array so owners can take spans across slots.
    using Storage = std::conditional_t<std::is_trivial_v<T>, T, Slot>;
    std::array<Storage, Capacity> mSlots;
    T* Address(unsigned index) noexcept;
    // A set bit marks a hole below mEnd. The summary indexes nonempty words.
    std::array<std::uint64_t, (Capacity + 63) / 64> mFreeMask{};
    std::uint64_t mFreeGroups = 0;
    std::uint16_t mEnd = 0;
    std::uint16_t mSize = 0;

    void MarkHole(unsigned index) noexcept;
    void ReturnSlot(unsigned index) noexcept;

public:
    using value_type = T;
    using SlotIndex = std::uint16_t;
    static constexpr SlotIndex InvalidID = UINT16_MAX;
    static constexpr bool TracksGenerations = false;
    static constexpr unsigned SlotCount = Capacity;
    static unsigned MaxSize();
    static SlotIndex SlotOf(unsigned id);
    unsigned Size() const;
    unsigned AllocationEnd() const;

    ObjectPool();
    ObjectPool(const ObjectPool&) = delete;
    ObjectPool& operator=(const ObjectPool&) = delete;
    ~ObjectPool();

    template<class... Args>
    SlotIndex Alloc(Args&&... args);
    // Append exactly count default-initialized slots. Free them individually.
    SlotIndex AllocContiguous(unsigned count);
    bool IsAllocated(unsigned index) const;
    T& operator[](unsigned index);
    const T& operator[](unsigned index) const;
    SlotIndex IndexOf(const T* value) const noexcept;
    bool Free(unsigned index);
    SlotIndex RestoreAt(unsigned index);
};
