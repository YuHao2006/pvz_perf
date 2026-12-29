#include "PoolRecords.h"
#include "Sexy.TodLib/PagedPool.inl"

namespace SaveRecordMapping
{
void WriteBlendPose(unsigned char* output, const ReanimatorTransform& pose)
{
    const float channels[] = {pose.mTransX, pose.mTransY, pose.mSkewX, pose.mSkewY,
                              pose.mScaleX, pose.mScaleY, static_cast<float>(pose.mFrame), pose.mAlpha};
    static_assert(sizeof(channels) == 32);
    std::memcpy(output, channels, sizeof(channels));
}

bool ReadBlendPose(ReanimatorTransform& pose, const unsigned char* input)
{
    float channels[8];
    std::memcpy(channels, input, sizeof(channels));
    const float frame = channels[6];
    if (!(frame >= INT16_MIN && frame <= INT16_MAX) || std::trunc(frame) != frame)
        return false;
    pose = {channels[0], channels[1], channels[2], channels[3], channels[4], channels[5],
            static_cast<std::int16_t>(frame), 0, channels[7]};
    return true;
}

// v6.10 records use the old catalog numbers. These five credits-only
// containers never appeared in a battle. Both copies of the type on disk
// must retain the same number even after removing definitions from the table.
static constexpr unsigned retiredMovies[] = {99, 100, 127, 133, 134};

unsigned SavedReanimationType(ReanimationType type) noexcept
{
    if (type >= NUM_REANIMS) return UINT32_MAX;
    unsigned saved = type;
    for (const auto gap : retiredMovies)
        if (saved >= gap) ++saved;
    return saved;
}

ReanimationType RuntimeReanimationType(unsigned saved)
{
    unsigned index = saved;
    for (const auto gap : retiredMovies)
    {
        if (saved == gap) throw std::runtime_error("Retired movie in level save");
        if (saved > gap) --index;
    }
    if (index >= NUM_REANIMS) throw std::runtime_error("Invalid animation type in level save");
    return static_cast<ReanimationType>(index);
}

unsigned SavedActorID(ZombieID id) noexcept
{
    using Pool = decltype(BoardState::zombies);
    const auto slot = Pool::SlotOf(id);
    if (slot == UINT32_MAX) return 0;
    return SavedActorID(((id >> Pool::IdKeyShift) << DATA_ARRAY_KEY_SHIFT) | slot);
}

unsigned SavedActorID(unsigned id) noexcept
{
    if (id == UINT32_MAX)
        return 0;
    // The first positive wire generation that decodes to generation zero.
    constexpr unsigned zeroKey = (DATA_ARRAY_GENERATION_MASK + 1u) << DATA_ARRAY_KEY_SHIFT;
    return id & DATA_ARRAY_KEY_MASK ? id : zeroKey | id;
}

template<bool Reading, class T>
void TransferActorPlacement(PoolFields<Reading>& fields, T& value)
{
    auto& position = [&]() -> auto& {
        if constexpr (std::is_same_v<std::remove_cv_t<T>, Zombie>) return value.Visuals();
        else return value;
    }();
    fields(position.mX, position.mY, value.mWidth, value.mHeight);
    if constexpr (std::is_same_v<std::remove_cv_t<T>, Zombie>)
        fields(position.mVisible);
    else
    {
        // DAT64 6.11 reserves the original visibility byte.
        bool legacyVisible = true;
        fields(legacyVisible);
    }
    int placement = 0;
    if constexpr (!Reading) placement = value.LegacyPlacementOrder();
    fields(value.mRow, placement);
    if constexpr (Reading) value.RestoreLegacyPlacementOrder(placement);
}

template void TransferActorPlacement(PoolFields<true>&, Plant&);
template void TransferActorPlacement(PoolFields<false>&, const Plant&);
template void TransferActorPlacement(PoolFields<true>&, Zombie&);
template void TransferActorPlacement(PoolFields<false>&, const Zombie&);
#ifndef PVZ_GIFT_POOL_ONLY
template void TransferActorPlacement(PoolFields<true>&, Projectile&);
template void TransferActorPlacement(PoolFields<false>&, const Projectile&);
#endif
}
