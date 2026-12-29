#pragma once

#include "DataArray.h"
#include <iterator>
#include <span>
#include <vector>

// Optional page column for membership in a single ordered subset.
template<unsigned Capacity>
class SlotSelection
{
    std::array<std::uint64_t, (Capacity + 63) / 64> words{};

public:
    void Construct(unsigned slot) noexcept;
    void Destroy(unsigned slot) noexcept;
    void Select(unsigned slot, bool present) noexcept;
    unsigned NextSelected(unsigned first, unsigned end) const noexcept;
};

template<unsigned Capacity>
using IndexSlot = std::conditional_t<(Capacity <= 256), std::uint8_t, std::uint16_t>;

// One sorted bucket per (group, row). An object can belong to at most one
// bucket, and may remain unindexed until its owner finishes initialization.
template<unsigned Groups, unsigned Rows>
struct SlotIndexTable
{
    static_assert(Groups && Rows && Groups <= UINT16_MAX / Rows);

    template<unsigned Capacity>
    class Column
    {
    public:
        static constexpr unsigned IndexGroups = Groups;
        static constexpr unsigned IndexRows = Rows;
        using LocalSlot = IndexSlot<Capacity>;

        void Construct(unsigned slot) noexcept;
        void Destroy(unsigned slot) noexcept;
        void SetIndex(unsigned slot, unsigned group, unsigned row);
        void Unindex(unsigned slot) noexcept;
        bool Indexed(unsigned slot) const noexcept;
        std::span<const LocalSlot> IndexSlots(unsigned group, unsigned row) const noexcept;
        void ClearIndexes() noexcept;

    private:
        using Bucket = std::conditional_t<(Groups * Rows <= UINT8_MAX), std::uint8_t, std::uint16_t>;
        std::array<std::array<std::vector<LocalSlot>, Rows>, Groups> buckets;
        // Zero is unindexed. This records the bucket, never a vector position.
        std::array<Bucket, Capacity> membership{};
    };
};

template<unsigned Capacity, unsigned Groups, unsigned Rows, template<unsigned> class... Tables>
using IndexedDataArray = DataArray<Capacity, Tables..., SlotIndexTable<Groups, Rows>::template Column>;

// Read-only traversal. Changes to the selected bucket invalidate iterators.
template<class Pool>
struct SlotIndexRange
{
    const Pool* pool = nullptr;
    unsigned group = 0;
    unsigned row = 0;

    struct Iterator
    {
        using value_type = unsigned;
        using difference_type = std::ptrdiff_t;
        using iterator_concept = std::input_iterator_tag;

        const Pool* pool;
        unsigned group;
        unsigned row;
        unsigned page = 0;
        std::span<const typename Pool::LocalSlot> remaining;

        void SeekPage();
        unsigned operator*() const;
        Iterator& operator++();
        void operator++(int);
        bool operator==(std::default_sentinel_t) const;
    };

    Iterator begin() const;
    std::default_sentinel_t end() const;
    unsigned front() const;
    bool empty() const;
    unsigned size() const;
};
