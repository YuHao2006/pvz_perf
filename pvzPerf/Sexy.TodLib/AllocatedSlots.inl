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

        // A page or a body pool occupies a distinct interval of public slots.
        bool NextIn(const auto& pool, unsigned offset) noexcept
        {
            SlotScan local;
            if (base >= offset)
            {
                local.base = base - offset;
                local.suffix = suffix;
            }
            if (!pool.NextAllocated(local))
                return false;
            base = offset + local.base;
            suffix = local.suffix;
            slot = offset + local.slot;
            return true;
        }
    };
}

// Ascending occupied slots only. The caller decides whether a pending actor
// can participate and when to release it. Slot zero is a valid result.
template<class Pool>
struct AllocatedSlots
{
    const Pool& pool;

    struct Iterator
    {
        const Pool& pool;
        PoolDetail::SlotScan scan;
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
