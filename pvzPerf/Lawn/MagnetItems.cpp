#include "Board.h"

namespace
{
// Almanac previews and detached records cannot consume board slots.
Plant::MagnetPool detachedMagnets;
}

void Plant::ResetTypeState(SeedType type, MagnetPool* pool)
{
    ClearTypeState();
    if (MagnetItemCount(type))
    {
        std::construct_at(&Ability().mMagnet, MagnetState{pool ? pool : &detachedMagnets, 0});
        mSeedType = type;
        // Gold magnets have no items until the attraction keyframe.
        // If overlapping flights fill the pool, retry before taking metal.
        if (type == SEED_MAGNETSHROOM)
            EnsureMagnetItems();
        return;
    }
    else if (type == SEED_SQUASH)
        Ability().mSquash = {-1, 0, ZombieID::ZOMBIEID_NULL};
    else if (type == SEED_COBCANNON)
        Ability().mCannon = {-1, -1};
    else if (type == SEED_TANGLEKELP)
        Ability().mKelpTarget = ZombieID::ZOMBIEID_NULL;
    else if (HasPeaHeads(type))
        Ability().mHeads = {};
    else if (type == SEED_POTATOMINE)
        Ability().mPotatoLight = ReanimationID::REANIMATIONID_NULL;
    mSeedType = type;
}

void Plant::ReleaseMagnetItems() noexcept
{
    auto& magnet = Ability().mMagnet;
    if (magnet.runID == MagnetPool::InvalidID)
        return;
    for (unsigned i = 0; i < MagnetItemCount(mSeedType); ++i)
        magnet.pool->Free(magnet.runID + i);
    magnet.runID = MagnetPool::InvalidID;
}

bool Plant::EnsureMagnetItems()
{
    const auto count = MagnetItemCount(mSeedType);
    if (!count)
        return false;
    auto& magnet = Ability().mMagnet;
    if (magnet.runID != MagnetPool::InvalidID)
        return true;

    auto& pool = *magnet.pool;
    if (count == 1)
    {
        if (pool.Size() == MagnetCapacity)
            return false;
        magnet.runID = pool.Alloc();
    }
    else
    {
        // A full tail is a normal retry condition. Leave all coins on the board.
        if (count > MagnetCapacity - pool.AllocationEnd())
            return false;
        magnet.runID = pool.AllocContiguous(static_cast<unsigned>(count));
    }
    return true;
}

std::span<MagnetItem> Plant::MagnetItems() noexcept
{
    const auto count = MagnetItemCount(mSeedType);
    if (!count)
        return {};
    auto& magnet = Ability().mMagnet;
    if (magnet.runID == MagnetPool::InvalidID)
        return {};
    return {&(*magnet.pool)[magnet.runID], count};
}

std::span<const MagnetItem> Plant::MagnetItems() const noexcept
{
    const auto count = MagnetItemCount(mSeedType);
    if (!count)
        return {};
    auto& magnet = Ability().mMagnet;
    if (magnet.runID == MagnetPool::InvalidID)
        return {};
    return {&(*magnet.pool)[magnet.runID], count};
}
