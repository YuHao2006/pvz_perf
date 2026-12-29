#pragma once
// Game-linked checks of Pickup::UpdateFall using discrete motion and actual step sizes.
#include "Lawn/Pickup.h"
#include "LawnApp.h"
#include "Lawn/Board.h"
#include "Lawn/System/SaveRecordMapping.h"
#include <array>
#include <bit>
#include <cmath>
#include <random>
#include <stdexcept>

namespace PickupFallRuntime
{
inline void Require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}
inline void Near(float value, float expected, const char* message)
{
    Require(std::abs(value - expected) < .001f, message);
}
template<class Step>
void Schedule(Board& board, int frequency, std::int64_t total, Step step)
{
    std::mt19937_64 random(0x510165);
    for (std::int64_t elapsed = 0, n = 1; elapsed < total; ++n)
    {
        const auto end = frequency ? std::min(total, n * 1'000'000'000 / frequency) :
            std::min(total, elapsed + static_cast<std::int64_t>(random() % 71'000'003 + 1));
        Sexy::gUpdateIntervalNs = end - elapsed;
        Sexy::gUpdateTicks = double(end - elapsed) / 10'000'000;
        board.mLevelTimeNs+=end-elapsed;
        step();
        elapsed = end;
    }
}
inline void Initialize(Pickup& pickup, Board& board, PickupMotion motion)
{

    pickup.mType = PickupType::PICKUP_SUN;
    pickup.mPickupMotion = motion;
    pickup.mX = 310.125f; pickup.mY = 100.25f;
    pickup.mVelocity = {};
    pickup.mVelocity.x = .125f; pickup.mVelocity.y = -2.375f;
    pickup.mWidth = pickup.mHeight = 60;
    pickup.mGroundY = 10000;
    pickup.mScale = 1;
    pickup.mAttachments = {};
    pickup.mNeedsBouncyArrow = pickup.mHasBouncyArrow = false;
    pickup.mHitGround = false;
    pickup.mIsBeingCollected = false;
    pickup.mDisappearStartTimeNs=INT64_MAX;pickup.mBirthTimeNs=board.mLevelTimeNs;pickup.mFadeEndTimeNs=0;
    pickup.mCollectionDistance = 0;
    PottedPlant discarded;
    discarded.InitializePottedPlant(SeedType::SEED_NONE);
}
inline auto State(const Board& board, const Pickup& pickup)
{
    return std::array<std::uint64_t, 6>{
        std::bit_cast<std::uint32_t>(pickup.mX), std::bit_cast<std::uint32_t>(pickup.mY),
        std::bit_cast<std::uint32_t>(pickup.mVelocity.x), std::bit_cast<std::uint32_t>(pickup.mVelocity.y),
        static_cast<std::uint64_t>(pickup.mDisappearStartTimeNs==INT64_MAX ? 0 : board.mLevelTimeNs-pickup.mDisappearStartTimeNs),
        std::bit_cast<std::uint32_t>(pickup.mScale)};
}
inline void Check(Board& board)
{
    struct Restore
    {
        GameMode mode; unsigned long long interval; double ticks;
        Board& board; std::uint64_t battleTime;
        ~Restore() { board.mLevelTimeNs = battleTime; Lawn::gameMode = mode; Sexy::gUpdateIntervalNs = interval; Sexy::gUpdateTicks = ticks; }
    } restore{ Lawn::gameMode, Sexy::gUpdateIntervalNs, Sexy::gUpdateTicks, board, board.mLevelTimeNs};
    Lawn::gameMode = GameMode::GAMEMODE_MINIGAME_WALLNUT_BOWLING;
    for (const auto motion : {PickupMotion::PICKUP_MOTION_FROM_PLANT, PickupMotion::PICKUP_MOTION_TOSS,
        PickupMotion::PICKUP_MOTION_FROM_BOSS, PickupMotion::PICKUP_MOTION_FROM_SKY,
        PickupMotion::PICKUP_MOTION_FROM_SKY_SLOW, PickupMotion::PICKUP_MOTION_FROM_PRESENT})
    {
        Pickup pickup;
        Initialize(pickup, board, motion);
        Schedule(board, 100, 10'000'000, [&] { pickup.UpdateFall(&board); });
        Near(pickup.mX, 310.25f, "Legacy 10ms pickup x movement changed");
        Near(pickup.mY, 97.875f, "Legacy 10ms pickup y movement changed");
        const bool present = motion == PickupMotion::PICKUP_MOTION_FROM_PRESENT;
        const float acceleration = motion == PickupMotion::PICKUP_MOTION_FROM_PLANT ? .09f :
            motion == PickupMotion::PICKUP_MOTION_TOSS || motion == PickupMotion::PICKUP_MOTION_FROM_BOSS ? .15f : 0;
        Near(pickup.mVelocity.x, present ? .11875f : .125f, "Pickup horizontal damping changed");
        Near(pickup.mVelocity.y, present ? -2.25625f : -2.375f + acceleration,
            "Pickup gravity must follow its position update");
        Require(pickup.mDisappearStartTimeNs==INT64_MAX, "Airborne pickup advanced ground disappearance timer");
        Schedule(board, 400, 2'500'000, [&] { pickup.UpdateFall(&board); });
        const auto saved = SaveRecordMapping::WriteSaveRecord(pickup, board.mLevelTimeNs);
        const auto saveBattleTime=board.mLevelTimeNs;
        Pickup restored;
        Initialize(restored, board, motion);
        SaveRecordMapping::ReadSaveRecord(restored, saved.data());
        SaveClockProjection::Bind(restored, board.mLevelTimeNs);
        Schedule(board, 240, 81'234'567, [&] { pickup.UpdateFall(&board); });
        board.mLevelTimeNs=saveBattleTime;
        Schedule(board, 240, 81'234'567, [&] { restored.UpdateFall(&board); });
        Require(State(board, pickup) == State(board, restored), "Discrete pickup flight changed after save/reload");
        restored.mX = 412.25f; restored.mY = 51.5f;
        restored.mVelocity.x = -.25f; restored.mVelocity.y = -1.25f;
        Schedule(board, 400, 2'500'000, [&] { restored.UpdateFall(&board); });
        Near(restored.mX, 412.1875f, "Pickup ignored a public horizontal edit");
        Near(restored.mY, 51.1875f, "Pickup ignored a public vertical edit");
        const auto before = State(board, restored);
        Sexy::gUpdateIntervalNs = 0; Sexy::gUpdateTicks = 0;
        restored.UpdateFall(&board);
        Require(State(board, restored) == before, "Zero-step pickup motion changed state");
    }
    Pickup partial;
    Initialize(partial, board, PickupMotion::PICKUP_MOTION_FROM_PLANT);
    Schedule(board, 400, 2'500'000, [&] { partial.UpdateFall(&board); });
    Near(partial.mX, 310.15625f, "Pickup ignored fractional horizontal step");
    Near(partial.mY, 99.65625f, "Pickup ignored fractional vertical step");
    Near(partial.mVelocity.y, -2.3525f, "Pickup gravity ignored fractional step");

    Pickup landed;
    Initialize(landed, board, PickupMotion::PICKUP_MOTION_FROM_SKY);
    landed.mY = 100; landed.mVelocity.y = 3; landed.mGroundY = 110;
    Schedule(board, 100, 67'123'457, [&] { landed.UpdateFall(&board); });
    Require(landed.mY == 110 && landed.mX == 311 && landed.mHitGround &&
        (board.mLevelTimeNs-landed.mDisappearStartTimeNs) == 37'123'457,
        "Legacy landing order or ground disappearance nanoseconds changed");
    for (const bool right : {false,true})
    {
        Pickup pickup;
        Initialize(pickup, board, PickupMotion::PICKUP_MOTION_TOSS);
        pickup.mX = right ? 739.75f : .25f;
        pickup.mVelocity.x = right ? .5f : -.5f;
        Schedule(board, 100,10'000'000,[&]{pickup.UpdateFall(&board);});
        Require(pickup.mX == (right ? 740.f : 0.f) &&
            (right ? pickup.mVelocity.x < 0 : pickup.mVelocity.x > 0), "Pickup wall clamp/reversal failed");
    }
    Pickup boundary;
    Initialize(boundary, board, PickupMotion::PICKUP_MOTION_TOSS);
    boundary.mX = 739.5f; boundary.mVelocity.x = .5f;
    Schedule(board, 100,10'000'000,[&]{boundary.UpdateFall(&board);});
    Require(boundary.mX == 740 && boundary.mVelocity.x == .5f,
        "Pickup wall bounced on equality instead of strict crossing");
    Pickup tie;
    Initialize(tie, board, PickupMotion::PICKUP_MOTION_TOSS);
    tie.mX=739.75f; tie.mVelocity.x=.5f; tie.mY=100; tie.mVelocity.y=3; tie.mGroundY=103;
    Schedule(board, 100,10'000'000,[&]{tie.UpdateFall(&board);});
    Require(tie.mX == 740 && tie.mY == 103 && tie.mVelocity.x == .5f && tie.mVelocity.y == 3,
        "Landing did not precede same-step wall movement");
    Pickup boss;
    Initialize(boss, board, PickupMotion::PICKUP_MOTION_FROM_BOSS);
    boss.mX=750; boss.mVelocity.x=3;
    Schedule(board, 100,10'000'000,[&]{boss.UpdateFall(&board);});
    Require(boss.mX==753 && boss.mVelocity.x==3,"Boss pickup lost right-wall exemption");
    for (const auto type : {PickupType::PICKUP_SMALLSUN,PickupType::PICKUP_SUN,PickupType::PICKUP_LARGESUN})
    {
        Pickup pickup;
        Initialize(pickup,board,PickupMotion::PICKUP_MOTION_FROM_PLANT);
        pickup.mType=type; pickup.mScale=.4f*pickup.GetSunScale();
        const auto scale=pickup.mScale;
        Schedule(board, 400,2'500'000,[&]{pickup.UpdateFall(&board);});
        Near(pickup.mScale,scale+.005f,"Plant sun growth ignored the actual step");
        Schedule(board, 240,1'000'000'000,[&]{pickup.UpdateFall(&board);});
        Require(pickup.mScale==pickup.GetSunScale(),"Plant sun growth did not clamp to final scale");
        pickup.mScale=.25f*pickup.GetSunScale();
        Schedule(board, 100,10'000'000,[&]{pickup.UpdateFall(&board);});
        Near(pickup.mScale,.25f*pickup.GetSunScale()+.02f,"Plant sun scale edit was overwritten by old origin");
    }
}
}
