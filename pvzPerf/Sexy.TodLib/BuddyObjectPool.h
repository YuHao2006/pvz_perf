#pragma once

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

// One owner per aligned run. Only its head is an ID. The owner must release
// every run before teardown. Instantiate supported types in BuddyObjectPool.cpp.
template<class T, unsigned Capacity, unsigned MaxRun>
class BuddyObjectPool
{
    static_assert(Capacity > 0 && MaxRun > 0 && std::has_single_bit(MaxRun));
    static_assert(Capacity % MaxRun == 0 && MaxRun <= INT32_MAX);
    static constexpr unsigned MaxOrder = std::countr_zero(MaxRun);
    using Index = std::conditional_t<(Capacity <= UINT16_MAX), std::uint16_t, std::uint32_t>;
    using Tag = std::conditional_t<(MaxRun <= INT8_MAX), std::int8_t,
        std::conditional_t<(MaxRun <= INT16_MAX), std::int16_t, std::int32_t>>;
    static constexpr Index None = static_cast<Index>(-1);
    struct Link { Index prev, next; };
    static_assert(sizeof(T) >= sizeof(Link));

    // Positive: constructed length. Negative: -(free order + 1). Zero: interior.
    alignas(T) std::byte mStorage[sizeof(T) * std::size_t{Capacity}];
    std::array<Tag, Capacity> mTags{};
    std::array<Index, MaxOrder + 1> mHeads;
    unsigned mEnd = 0;
    unsigned mSize = 0;

    T* Address(unsigned slot) noexcept;
    Link Read(unsigned slot) const noexcept;
    void Write(unsigned slot, Link link) noexcept;
    void Add(unsigned first, unsigned order) noexcept;
    void Remove(unsigned first, unsigned order) noexcept;
    void ReturnBlock(unsigned first, unsigned order) noexcept;
    void Construct(unsigned first, unsigned count, unsigned order);

public:
    using value_type = T;
    static constexpr bool TracksGenerations = false;
    static constexpr unsigned MaxSize() noexcept { return Capacity; }
    static constexpr unsigned InvalidID = UINT32_MAX;
    BuddyObjectPool();
    BuddyObjectPool(const BuddyObjectPool&) = delete;
    BuddyObjectPool& operator=(const BuddyObjectPool&) = delete;
    unsigned Size() const noexcept;
    unsigned AllocationEnd() const noexcept;
    [[nodiscard]] unsigned Alloc(unsigned count);
    [[nodiscard]] unsigned RestoreAt(unsigned first, unsigned count);
    [[nodiscard]] bool GrowInPlace(unsigned first, unsigned width);
    bool Free(unsigned first);
    bool IsHead(unsigned slot) const noexcept;
    T* Head(unsigned slot) noexcept;
    T* TryMember(unsigned slot) noexcept;
    std::span<T> Run(unsigned first);
    unsigned Append(unsigned first);
    unsigned IndexOf(const T* item) const noexcept;
    T& operator[](unsigned slot) noexcept;
    const T& operator[](unsigned slot) const noexcept;
};
