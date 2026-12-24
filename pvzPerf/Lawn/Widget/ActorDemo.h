#pragma once
#include "ConstEnums.h"
#include "misc/SimulationTime.h"

class LawnApp;
class Reanimation;
namespace Sexy { class Graphics; }

// Each preview owns its root. Attached animations follow the root's lifetime.
class PlantDemo
{
public:
    PlantDemo(LawnApp& app, SeedType seed, std::int64_t now);
    ~PlantDemo();
    PlantDemo(const PlantDemo&) = delete;
    PlantDemo& operator=(const PlantDemo&) = delete;

    void Update(LawnApp& app, std::int64_t now);
    void Draw(Sexy::Graphics& g, float x, float y, std::int64_t now) const;

    SeedType mSeedType;
    ReanimationID mBodyReanimID = REANIMATIONID_NULL;
    std::int64_t mNextBlinkTimeNs = 0;

private:
    void UpdateBlink(LawnApp& app, Reanimation& body, std::int64_t now);
    ReanimationID mBlinkID = REANIMATIONID_NULL;
    // Borrowed from the two heads sharing the same attachment track.
    ReanimationID mSplitHeads[2] = {REANIMATIONID_NULL, REANIMATIONID_NULL};
};

class ZombieDemo
{
public:
    ZombieDemo(LawnApp& app, ZombieType type, std::int64_t now);
    ~ZombieDemo();
    ZombieDemo(const ZombieDemo&) = delete;
    ZombieDemo& operator=(const ZombieDemo&) = delete;

    void Update(std::int64_t now);
    void Draw(Sexy::Graphics& g, float x, float y, bool shadow) const;

    ZombieType mZombieType;
    ReanimationID mBodyReanimID = REANIMATIONID_NULL;

private:
    Sexy::Deadline mMotion{};
    float mAltitude = 0;
};
