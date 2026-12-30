#include "ActorTypes.h"

namespace ActorTypes
{
    PlantType Resolve(SeedType seed, ActorRoster roster)
    {
        if (seed == SEED_WALLNUT && roster == ActorRoster::Bowling)
            return BowlingWallnut;
        if (seed == SEED_SUNFLOWER && roster == ActorRoster::IZombie)
            return DisguisedSunflower;
        return {seed};
    }

    ZombieSpawn Resolve(ZombieType type, ActorRoster roster)
    {
        if (roster == ActorRoster::IZombie)
        {
            if (type == ZOMBIE_IMP)
                return IZombieImp;
            if (type == ZOMBIE_DIGGER)
                return IZombieDigger;
        }
        return {type};
    }

    bool Valid(SeedType seed, PlantForm form)
    {
        return form == PlantForm::Normal || form == Resolve(seed, ActorRoster::IZombie).form ||
            form == Resolve(seed, ActorRoster::Bowling).form;
    }

    bool Valid(ZombieType type, ZombieForm form)
    {
        return form == ZombieForm::Normal || form == Resolve(type, ActorRoster::IZombie).form;
    }
}
