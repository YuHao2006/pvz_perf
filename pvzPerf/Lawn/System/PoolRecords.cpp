#include "PoolRecords.h"
#include "Sexy.TodLib/PagedPool.inl"

namespace SaveRecordMapping
{
// Basic actor IDs remain byte-for-byte compatible with the level roster.
// Only explicit overrides use a form tag above the catalog byte. Old readers
// reject those IDs instead of silently changing the actor on resume.
template<bool Reading, typename CatalogID, typename Form>
void TransferActorType(PoolFields<Reading>& fields, CatalogID& type, Form& form, ActorRoster roster)
{
    constexpr int stride = 256;
    constexpr bool plant = std::is_same_v<CatalogID, SeedType>;
    constexpr int limit = plant ? int(NUM_SEED_TYPES) : int(NUM_ZOMBIE_TYPES);
    constexpr int first = plant ? int(SEED_NONE) : int(ZOMBIE_NORMAL);
    static_assert(limit <= stride);
    std::int32_t code = 0;
    if constexpr (!Reading)
    {
        code = static_cast<int>(type);
        if (code < first || code >= limit || !ActorTypes::Valid(type, form))
            throw std::runtime_error("Invalid actor type");
        if (form != ActorTypes::Resolve(type, roster).form)
            code += (static_cast<int>(form) + 1) * stride;
    }
    fields(code);
    if constexpr (Reading)
    {
        // SEED_NONE (-1) decodes to catalog ID -1 with a zero tag.
        const auto index = code % stride;
        const auto tag = code / stride;
        if (code < first || index >= limit || tag > stride)
            throw std::runtime_error("Invalid actor type");
        type = static_cast<CatalogID>(index);
        form = tag ? static_cast<Form>(tag - 1) : ActorTypes::Resolve(type, roster).form;
        // The first preview allowed explicit paper plants (tag 3) and a
        // bowling pole vaulter (tag 4). Both now use the ordinary behavior.
        if constexpr (plant)
        {
            // Older mixed boards tagged the two inherently rolling seeds.
            if (tag == 2 && ActorTypes::AlwaysRolls(type))
                form = PlantForm::Normal;
            else if (tag == 3 && type != SEED_NONE && ActorTypes::Resolve(type, ActorRoster::IZombie).form == PlantForm::Normal)
                form = PlantForm::Normal;
        }
        else if (tag == 4 && type == ZOMBIE_POLEVAULTER)
            form = ZombieForm::Normal;
        if (!ActorTypes::Valid(type, form))
            throw std::runtime_error("Invalid actor form");
    }
}

template void TransferActorType(PoolFields<false>&, SeedType&, PlantForm&, ActorRoster);
template void TransferActorType(PoolFields<true>&, SeedType&, PlantForm&, ActorRoster);
template void TransferActorType(PoolFields<false>&, ZombieType&, ZombieForm&, ActorRoster);
template void TransferActorType(PoolFields<true>&, ZombieType&, ZombieForm&, ActorRoster);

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
