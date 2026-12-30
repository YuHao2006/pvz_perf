#pragma once

#include "ConstEnums.h"
#include <cstdint>

// The seed or zombie catalog ID selects the art and card. The form is fixed at
// spawn so, for example, a stationary and a rolling wallnut can share a row.
// The numeric form codes also identify explicit overrides in DAT64.
enum class PlantForm : std::uint8_t
{
    Normal = 0,
    Rolling = 1,
    // Value 2 was the presentation-only paper form in the first preview.
    SunDecoy = 3,
    WeakArmor = 4
};

enum class ZombieForm : std::uint8_t
{
    Normal = 0,
    IZombieImp = 1,
    IZombieDigger = 2
};

struct PlantType
{
    SeedType seed;
    PlantForm form = PlantForm::Normal;
};

struct ZombieSpawn
{
    ZombieType type;
    ZombieForm form = ZombieForm::Normal;
};

enum class ActorRoster : std::uint8_t { Standard, Bowling, IZombie };

namespace ActorTypes
{
    // Only the ordinary wall-nut can be either stationary or rolling.
    constexpr bool AlwaysRolls(SeedType seed) noexcept
    {
        return seed == SEED_EXPLODE_O_NUT || seed == SEED_GIANT_WALLNUT;
    }

    inline constexpr PlantType BowlingWallnut{SEED_WALLNUT, PlantForm::Rolling};
    inline constexpr PlantType DisguisedSunflower{SEED_SUNFLOWER, PlantForm::SunDecoy};
    inline constexpr PlantType IZombieWallnut{SEED_WALLNUT, PlantForm::WeakArmor};
    inline constexpr PlantType IZombieTallnut{SEED_TALLNUT, PlantForm::WeakArmor};
    inline constexpr PlantType IZombiePumpkin{SEED_PUMPKINSHELL, PlantForm::WeakArmor};
    inline constexpr ZombieSpawn IZombieImp{ZOMBIE_IMP, ZombieForm::IZombieImp};
    inline constexpr ZombieSpawn IZombieDigger{ZOMBIE_DIGGER, ZombieForm::IZombieDigger};

    PlantType Resolve(SeedType seed, ActorRoster roster);
    ZombieSpawn Resolve(ZombieType type, ActorRoster roster);
    bool Valid(SeedType seed, PlantForm form);
    bool Valid(ZombieType type, ZombieForm form);
}
