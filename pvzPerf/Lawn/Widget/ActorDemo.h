#pragma once
#include "ConstEnums.h"
#include "misc/SimulationTime.h"
#include "misc/Rect.h"
#include "Sexy.TodLib/ObjectPool.h"

class StandaloneZombie;
enum class ZombieSceneDrawSlot : std::uint8_t;
class Reanimation;
struct ReanimAction;
namespace Sexy { class Graphics; }

// Each preview owns its root. Attached animations follow the root's lifetime.
class PlantDemo
{
public:
    PlantDemo() = default;
    PlantDemo(SeedType seed, std::int64_t now);
    PlantDemo(SeedType seed, std::int64_t now, ReanimAction action);
    Reanimation& UpdateCredits(std::int64_t now, std::uint64_t delta);
    void DrawCredits(Sexy::Graphics& g) const;
    ~PlantDemo();
    PlantDemo(const PlantDemo&) = delete;
    PlantDemo& operator=(const PlantDemo&) = delete;

    void Update(std::int64_t now);
    void Draw(Sexy::Graphics& g, float x, float y, std::int64_t now) const;

    SeedType mSeedType = SEED_NONE;
    ReanimationID mBodyReanimID = REANIMATIONID_NULL;
    std::int64_t mNextBlinkTimeNs = 0;

private:
    void UpdateBlink(Reanimation& body, std::int64_t now);
    ReanimationID mBlinkID = REANIMATIONID_NULL;
    // Borrowed child IDs for selecting the blinking head.
    ReanimationID mHeads[3] = {REANIMATIONID_NULL, REANIMATIONID_NULL, REANIMATIONID_NULL};
};

class ZombieDemo
{
public:
    ZombieDemo() = default;
    ZombieDemo(ZombieType type, std::int64_t now);
    explicit ZombieDemo(StandaloneZombie& preview);
    ~ZombieDemo();
    ZombieDemo(const ZombieDemo&) = delete;
    ZombieDemo& operator=(const ZombieDemo&) = delete;

    void Update(std::int64_t now);
    void Draw(Sexy::Graphics& g, float x, float y, bool shadow) const;
    void DrawStreet(Sexy::Graphics& g) const;
    void DrawShadow(Sexy::Graphics& g) const;
    Sexy::Rect HitRect() const;

    ZombieType mZombieType = ZOMBIE_INVALID;
    ReanimationID mBodyReanimID = REANIMATIONID_NULL;

    // The almanac owns its own update and draw while the street is paused.
    float mX = 0, mY = 0;
    ZombieSceneDrawSlot layer{};
    bool hasShadow = false;
    bool onStreet = false;

private:
    Sexy::Deadline mMotion{};
    float mAltitude = 0;
    float mScale = 1;
    Sexy::Rect localRect{};
    ShieldType shield = SHIELDTYPE_NONE;
};

namespace Lawn
{
    inline constexpr unsigned DemoCapacity = 64;
    using PlantDemoPool = ObjectPool<DemoCapacity, Objects<PlantDemo>::Column>;
    using ZombieDemoPool = ObjectPool<DemoCapacity, Objects<ZombieDemo>::Column>;
    extern PlantDemoPool plantDemos;
    extern ZombieDemoPool zombieDemos;

    // The pool is selected at compile time. A dialog or cast owns just one slot.
    template<auto& Pool>
    class DemoHandle
    {
        using Actor = typename std::remove_reference_t<decltype(Pool)>::value_type;
        std::uint16_t slot = Pool.InvalidID;

    public:
        DemoHandle() = default;
        ~DemoHandle();
        DemoHandle(const DemoHandle&) = delete;
        DemoHandle& operator=(const DemoHandle&) = delete;

        template<class... Args> void emplace(Args... args);
        void reset();
        explicit operator bool() const;
        Actor& operator*() const;
        Actor* operator->() const;
    };
    using PlantDemoHandle = DemoHandle<plantDemos>;
    using ZombieDemoHandle = DemoHandle<zombieDemos>;

    void UpdateStreetZombies();
    void ClearStreetZombies();
    const ZombieDemo* StreetHitTest(int x, int y);
}
