#pragma once

#include "IndexedDataArray.h"
#include <algorithm>
#include <bit>
#include <cassert>
#include <stdexcept>

template<unsigned N>
void SlotSelection<N>::Construct(unsigned slot) noexcept
{
    assert((words[slot / 64] & (std::uint64_t{1} << (slot % 64))) == 0);
}

template<unsigned N>
void SlotSelection<N>::Destroy(unsigned slot) noexcept
{
    Select(slot, false);
}

template<unsigned N>
void SlotSelection<N>::Select(unsigned slot, bool present) noexcept
{
    auto& word = words[slot / 64];
    const auto bit = std::uint64_t{1} << (slot % 64);
    if (present)
        word |= bit;
    else
        word &= ~bit;
}

template<unsigned N>
unsigned SlotSelection<N>::NextSelected(unsigned first, unsigned end) const noexcept
{
    assert(end <= N);
    while (first < end)
    {
        const auto live = words[first / 64] & (UINT64_MAX << (first % 64));
        if (live)
            return std::min(end, (first & ~63u) + std::countr_zero(live));
        first = (first | 63u) + 1;
    }
    return end;
}

template<unsigned G, unsigned R>
template<unsigned N>
void SlotIndexTable<G, R>::Column<N>::Construct(unsigned slot) noexcept
{
    membership[slot] = 0;
}

template<unsigned G, unsigned R>
template<unsigned N>
void SlotIndexTable<G, R>::Column<N>::Destroy(unsigned slot) noexcept
{
    Unindex(slot);
}

template<unsigned G, unsigned R>
template<unsigned N>
void SlotIndexTable<G, R>::Column<N>::SetIndex(unsigned slot, unsigned group, unsigned row)
{
    if (slot >= N || group >= G || row >= R)
        throw std::out_of_range("Slot index outside table");
    const auto bucket = static_cast<Bucket>(group * R + row + 1);
    if (membership[slot] == bucket)
        return;

    // Publish the new membership only after insertion succeeds. A failed
    // allocation must leave the old row intact.
    auto& dest = buckets[group][row];
    const auto key = static_cast<LocalSlot>(slot);
    if (dest.empty() || dest.back() < key)
        dest.push_back(key);
    else
        dest.insert(std::lower_bound(dest.begin(), dest.end(), key), key);
    Unindex(slot);
    membership[slot] = bucket;
}

template<unsigned G, unsigned R>
template<unsigned N>
void SlotIndexTable<G, R>::Column<N>::Unindex(unsigned slot) noexcept
{
    if (!Indexed(slot))
        return;
    const unsigned bucket = membership[slot] - 1;
    auto& source = buckets[bucket / R][bucket % R];
    const auto pos = std::lower_bound(source.begin(), source.end(), static_cast<LocalSlot>(slot));
    assert(pos != source.end() && *pos == slot);
    source.erase(pos);
    membership[slot] = 0;
}

template<unsigned G, unsigned R>
template<unsigned N>
bool SlotIndexTable<G, R>::Column<N>::Indexed(unsigned slot) const noexcept
{
    return slot < N && membership[slot] != 0;
}

template<unsigned G, unsigned R>
template<unsigned N>
auto SlotIndexTable<G, R>::Column<N>::IndexSlots(unsigned group, unsigned row) const noexcept
    -> std::span<const LocalSlot>
{
    if (group >= G || row >= R)
        return {};
    return buckets[group][row];
}

template<unsigned G, unsigned R>
template<unsigned N>
void SlotIndexTable<G, R>::Column<N>::ClearIndexes() noexcept
{
    for (auto& group : buckets)
        for (auto& row : group)
            row.clear();
    membership.fill(0);
}

template<class Pool>
void SlotIndexRange<Pool>::Iterator::SeekPage()
{
    const auto pages = pool->ActivePageCount();
    while (page < pages)
    {
        remaining = pool->PageSlots(page, group, row);
        if (!remaining.empty())
            return;
        ++page;
    }
}

template<class Pool>
unsigned SlotIndexRange<Pool>::Iterator::operator*() const
{
    return (page << Pool::SlotPageShift) + remaining.front();
}

template<class Pool>
auto SlotIndexRange<Pool>::Iterator::operator++() -> Iterator&
{
    remaining = remaining.subspan(1);
    if (remaining.empty())
    {
        ++page;
        SeekPage();
    }
    return *this;
}

template<class Pool>
void SlotIndexRange<Pool>::Iterator::operator++(int)
{
    ++*this;
}

template<class Pool>
bool SlotIndexRange<Pool>::Iterator::operator==(std::default_sentinel_t) const
{
    return remaining.empty();
}

template<class Pool>
auto SlotIndexRange<Pool>::begin() const -> Iterator
{
    Iterator it{pool, group, row, 0, {}};
    if (pool)
        it.SeekPage();
    return it;
}

template<class Pool>
std::default_sentinel_t SlotIndexRange<Pool>::end() const
{
    return {};
}

template<class Pool>
unsigned SlotIndexRange<Pool>::front() const
{
    return *begin();
}

template<class Pool>
bool SlotIndexRange<Pool>::empty() const
{
    if (!pool)
        return true;
    const auto pages = pool->ActivePageCount();
    for (unsigned page = 0; page < pages; ++page)
        if (!pool->PageSlots(page, group, row).empty())
            return false;
    return true;
}

template<class Pool>
unsigned SlotIndexRange<Pool>::size() const
{
    if (!pool)
        return 0;
    const auto pages = pool->ActivePageCount();
    unsigned count = 0;
    for (unsigned page = 0; page < pages; ++page)
        count += static_cast<unsigned>(pool->PageSlots(page, group, row).size());
    return count;
}
