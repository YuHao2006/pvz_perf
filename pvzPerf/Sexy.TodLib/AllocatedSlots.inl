#pragma once
#include <cstdint>
#include <iterator>

namespace PoolDetail
{
    // A scan owns only its position. Never retain an occupancy snapshot across
    // game callbacks: the next slot may have been freed or newly allocated.
    struct SlotScan
    {
        unsigned base = 0;
        unsigned slot = 0;
        std::uint64_t suffix = UINT64_MAX;
    };

    // Keep base and suffix local to a page. Only the returned slot uses
    // the pool's external numbering. A callback can evict the page itself.
    struct PagedSlotScan : SlotScan
    {
        unsigned page = 0;

        void NextPage() noexcept
        {
            ++page;
            base = 0;
            suffix = UINT64_MAX;
        }
    };
}

// Ascending occupied slots only. The caller decides whether a pending actor
// can participate and when to release it. Slot zero is a valid result.
template<class Pool>
struct AllocatedSlots
{
    explicit constexpr AllocatedSlots(const Pool& source) : pool(source) {}

    const Pool& pool;

    struct Iterator
    {
        const Pool& pool;
        typename Pool::Scan scan;
        bool valid;

        unsigned operator*() const { return scan.slot; }
        void operator++() { valid = pool.NextAllocated(scan); }
        bool operator!=(std::default_sentinel_t) const { return valid; }
    };

    Iterator begin() const
    {
        Iterator it{pool, {}, false};
        ++it;
        return it;
    }
    std::default_sentinel_t end() const { return {}; }
};
