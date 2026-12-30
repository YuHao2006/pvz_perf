#include "ActorTypes.h"

namespace ActorTypes
{
    PlantType Resolve(SeedType seed, ActorRoster roster)
    {
        switch (seed)
        {
        case SEED_WALLNUT:
            if (roster == ActorRoster::Bowling) return BowlingWallnut;
            if (roster == ActorRoster::IZombie) return IZombieWallnut;
            break;
        case SEED_SUNFLOWER:
            if (roster == ActorRoster::IZombie) return DisguisedSunflower;
            break;
        case SEED_TALLNUT:
            if (roster == ActorRoster::IZombie) return IZombieTallnut;
            break;
        case SEED_PUMPKINSHELL:
            if (roster == ActorRoster::IZombie) return IZombiePumpkin;
            break;
        default: break;
        }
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
