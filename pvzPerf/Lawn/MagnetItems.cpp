#include "Plant.h"

void Plant::ReleaseMagnetItems() noexcept
{
    if (mMagnet.runID == MagnetPool::InvalidID)
        return;
    for (unsigned i = 0; i < MagnetItemCount(mSeedType); ++i)
        mMagnet.pool->Free(mMagnet.runID + i);
    mMagnet.runID = MagnetPool::InvalidID;
}

bool Plant::EnsureMagnetItems()
{
    const auto count = MagnetItemCount(mSeedType);
    if (!count)
        return false;
    if (mMagnet.runID != MagnetPool::InvalidID)
        return true;

    auto& pool = *mMagnet.pool;
    if (count == 1)
        mMagnet.runID = pool.Alloc();
    else
    {
        // A full tail is a normal retry condition. Leave all coins on the board.
        if (count > MagnetCapacity - pool.AllocationEnd())
            return false;
        mMagnet.runID = pool.AllocContiguous(static_cast<unsigned>(count));
    }
    return mMagnet.runID != MagnetPool::InvalidID;
}

std::span<MagnetItem> Plant::MagnetItems() noexcept
{
    const auto count = MagnetItemCount(mSeedType);
    if (!count || mMagnet.runID == MagnetPool::InvalidID)
        return {};
    return {&(*mMagnet.pool)[mMagnet.runID], count};
}

std::span<const MagnetItem> Plant::MagnetItems() const noexcept
{
    const auto count = MagnetItemCount(mSeedType);
    if (!count || mMagnet.runID == MagnetPool::InvalidID)
        return {};
    return {&(*mMagnet.pool)[mMagnet.runID], count};
}
