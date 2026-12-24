#pragma once
#include "ConstEnums.h"
#include <cstdint>

class LawnApp;
class Reanimation;
struct BoardDrawPlacement;
namespace Sexy { class Graphics; }

namespace ActorVisuals
{
    void AttachPeaHeads(LawnApp& app, Reanimation& body, SeedType seed, BoardDrawPlacement placement,
                        std::int64_t now, ReanimationID* heads);
    Reanimation* AttachBlink(LawnApp& app, SeedType seed, std::int64_t now, Reanimation* body,
                             const ReanimationID* splitHeads);
    void DrawPlantShadow(Sexy::Graphics* g, SeedType seed, float x, float y, bool night, float sunScale);
    void StartZombieIdle(Reanimation& body);
    void AttachFlag(LawnApp& app, Reanimation& body, std::int64_t now);
    void AttachPropeller(LawnApp& app, Reanimation& body, std::int64_t now);
    ReanimationID AttachDriver(LawnApp& app, Reanimation& body, std::int64_t now);
    void ZombieImageOffset(ZombieType type, float& x, float& y);
    void AdjustZombieShadow(ZombieType type, bool backwards, ReanimationID body, float& x, float& y, float& scale);
    void DrawBungeeCord(Sexy::Graphics* g, float x, float y, float scale, float anchorY);
}
