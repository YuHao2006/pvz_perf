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
inline LawnApp* scheduleApp=nullptr;
inline void Require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}
inline void Near(float value, float expected, const char* message)
{
    Require(std::abs(value - expected) < .001f, message);
}
template<class Step>
void Schedule(int frequency, std::int64_t total, Step step)
{
    std::mt19937_64 random(0x510165);
    for (std::int64_t elapsed = 0, n = 1; elapsed < total; ++n)
    {
        const auto end = frequency ? std::min(total, n * 1'000'000'000 / frequency) :
            std::min(total, elapsed + static_cast<std::int64_t>(random() % 71'000'003 + 1));
        Sexy::gUpdateIntervalNs = end - elapsed;
        Sexy::gUpdateTicks = double(end - elapsed) / 10'000'000;
        scheduleApp->mEffectSystem->mReanimationHolder->mVisualTimeNs+=end-elapsed;
        step();
        elapsed = end;
    }
}
inline void Initialize(Pickup& pickup, LawnApp& app, Board& board, PickupMotion motion)
{
    scheduleApp=&app;
    pickup.mVisible = true;
    pickup.mType = PickupType::PICKUP_SUN;
    pickup.mPickupMotion = motion;
    pickup.mX = 310.125f; pickup.mY = 100.25f;
    pickup.mOrigin.x = pickup.mOrigin.y = 0;
    pickup.mVelX = .125f; pickup.mVelY = -2.375f;
    pickup.mWidth = pickup.mHeight = 60;
    pickup.mGroundY = 10000;
    pickup.mScale = 1;
    pickup.mAttachmentID = AttachmentID::ATTACHMENTID_NULL;
    pickup.mNeedsBouncyArrow = pickup.mHasBouncyArrow = false;
    pickup.mHitGround = false;
    pickup.mIsBeingCollected = false;
    pickup.mDisappearStartTimeNs=INT64_MAX;pickup.mBirthTimeNs=app.mEffectSystem->mReanimationHolder->mVisualTimeNs;pickup.mFadeEndTimeNs=0;
    pickup.mCollectionDistance = 0;
    PottedPlant discarded;
    discarded.InitializePottedPlant(SeedType::SEED_NONE);
}
inline auto State(const Pickup& pickup, LawnApp& app)
{
    return std::array<std::uint64_t, 6>{
        std::bit_cast<std::uint32_t>(pickup.mX), std::bit_cast<std::uint32_t>(pickup.mY),
        std::bit_cast<std::uint32_t>(pickup.mVelX), std::bit_cast<std::uint32_t>(pickup.mVelY),
        static_cast<std::uint64_t>(pickup.mDisappearStartTimeNs==INT64_MAX ? 0 : app.mEffectSystem->mReanimationHolder->mVisualTimeNs-pickup.mDisappearStartTimeNs),
        std::bit_cast<std::uint32_t>(pickup.mScale)};
}
inline void Check(LawnApp& app, Board& board)
{
    struct Restore
    {
        LawnApp& app; GameMode mode; unsigned long long interval; double ticks;
        ~Restore() { Lawn::gameMode = mode; Sexy::gUpdateIntervalNs = interval; Sexy::gUpdateTicks = ticks; }
    } restore{app, Lawn::gameMode, Sexy::gUpdateIntervalNs, Sexy::gUpdateTicks};
    Lawn::gameMode = GameMode::GAMEMODE_MINIGAME_WALLNUT_BOWLING;
    for (const auto motion : {PickupMotion::PICKUP_MOTION_FROM_PLANT, PickupMotion::PICKUP_MOTION_TOSS,
        PickupMotion::PICKUP_MOTION_FROM_BOSS, PickupMotion::PICKUP_MOTION_FROM_SKY,
        PickupMotion::PICKUP_MOTION_FROM_SKY_SLOW, PickupMotion::PICKUP_MOTION_FROM_PRESENT})
    {
        Pickup pickup;
        Initialize(pickup, app, board, motion);
        Schedule(100, 10'000'000, [&] { pickup.UpdateFall(*board.mApp, &board); });
        Near(pickup.mX, 310.25f, "Legacy 10ms pickup x movement changed");
        Near(pickup.mY, 97.875f, "Legacy 10ms pickup y movement changed");
        const bool present = motion == PickupMotion::PICKUP_MOTION_FROM_PRESENT;
        const float acceleration = motion == PickupMotion::PICKUP_MOTION_FROM_PLANT ? .09f :
            motion == PickupMotion::PICKUP_MOTION_TOSS || motion == PickupMotion::PICKUP_MOTION_FROM_BOSS ? .15f : 0;
        Near(pickup.mVelX, present ? .11875f : .125f, "Pickup horizontal damping changed");
        Near(pickup.mVelY, present ? -2.25625f : -2.375f + acceleration,
            "Pickup gravity must follow its position update");
        Require(pickup.mDisappearStartTimeNs==INT64_MAX, "Airborne pickup advanced ground disappearance timer");
        Schedule(400, 2'500'000, [&] { pickup.UpdateFall(*board.mApp, &board); });
        const auto saved = SaveRecordMapping::WriteSaveRecord(pickup, app.mEffectSystem->mReanimationHolder->mVisualTimeNs);
        const auto saveVisualTime=app.mEffectSystem->mReanimationHolder->mVisualTimeNs;
        Pickup restored;
        Initialize(restored, app, board, motion);
        SaveRecordMapping::ReadSaveRecord(restored, saved.data());
        SaveClockProjection::Bind(restored, app.mEffectSystem->mReanimationHolder->mVisualTimeNs);
        Schedule(240, 81'234'567, [&] { pickup.UpdateFall(*board.mApp, &board); });
        app.mEffectSystem->mReanimationHolder->mVisualTimeNs=saveVisualTime;
        Schedule(240, 81'234'567, [&] { restored.UpdateFall(*board.mApp, &board); });
        Require(State(pickup, app) == State(restored, app), "Discrete pickup flight changed after save/reload");
        restored.mX = 412.25f; restored.mY = 51.5f;
        restored.mVelX = -.25f; restored.mVelY = -1.25f;
        Schedule(400, 2'500'000, [&] { restored.UpdateFall(*board.mApp, &board); });
        Near(restored.mX, 412.1875f, "Pickup ignored a public horizontal edit");
        Near(restored.mY, 51.1875f, "Pickup ignored a public vertical edit");
        const auto before = State(restored, app);
        Sexy::gUpdateIntervalNs = 0; Sexy::gUpdateTicks = 0;
        restored.UpdateFall(*board.mApp, &board);
        Require(State(restored, app) == before, "Zero-step pickup motion changed state");
    }
    Pickup partial;
    Initialize(partial, app, board, PickupMotion::PICKUP_MOTION_FROM_PLANT);
    Schedule(400, 2'500'000, [&] { partial.UpdateFall(*board.mApp, &board); });
    Near(partial.mX, 310.15625f, "Pickup ignored fractional horizontal step");
    Near(partial.mY, 99.65625f, "Pickup ignored fractional vertical step");
    Near(partial.mVelY, -2.3525f, "Pickup gravity ignored fractional step");

    Pickup landed;
    Initialize(landed, app, board, PickupMotion::PICKUP_MOTION_FROM_SKY);
    landed.mY = 100; landed.mVelY = 3; landed.mGroundY = 110;
    Schedule(100, 67'123'457, [&] { landed.UpdateFall(*board.mApp, &board); });
    Require(landed.mY == 110 && landed.mX == 311 && landed.mHitGround &&
        (app.mEffectSystem->mReanimationHolder->mVisualTimeNs-landed.mDisappearStartTimeNs) == 37'123'457,
        "Legacy landing order or ground disappearance nanoseconds changed");
    for (const bool right : {false,true})
    {
        Pickup pickup;
        Initialize(pickup, app, board, PickupMotion::PICKUP_MOTION_TOSS);
        pickup.mX = right ? 739.75f : .25f;
        pickup.mVelX = right ? .5f : -.5f;
        Schedule(100,10'000'000,[&]{pickup.UpdateFall(*board.mApp, &board);});
        Require(pickup.mX == (right ? 740.f : 0.f) &&
            (right ? pickup.mVelX < 0 : pickup.mVelX > 0), "Pickup wall clamp/reversal failed");
    }
    Pickup boundary;
    Initialize(boundary, app, board, PickupMotion::PICKUP_MOTION_TOSS);
    boundary.mX = 739.5f; boundary.mVelX = .5f;
    Schedule(100,10'000'000,[&]{boundary.UpdateFall(*board.mApp, &board);});
    Require(boundary.mX == 740 && boundary.mVelX == .5f,
        "Pickup wall bounced on equality instead of strict crossing");
    Pickup tie;
    Initialize(tie, app, board, PickupMotion::PICKUP_MOTION_TOSS);
    tie.mX=739.75f; tie.mVelX=.5f; tie.mY=100; tie.mVelY=3; tie.mGroundY=103;
    Schedule(100,10'000'000,[&]{tie.UpdateFall(*board.mApp, &board);});
    Require(tie.mX == 740 && tie.mY == 103 && tie.mVelX == .5f && tie.mVelY == 3,
        "Landing did not precede same-step wall movement");
    Pickup boss;
    Initialize(boss, app, board, PickupMotion::PICKUP_MOTION_FROM_BOSS);
    boss.mX=750; boss.mVelX=3;
    Schedule(100,10'000'000,[&]{boss.UpdateFall(*board.mApp, &board);});
    Require(boss.mX==753 && boss.mVelX==3,"Boss pickup lost right-wall exemption");
    for (const auto type : {PickupType::PICKUP_SMALLSUN,PickupType::PICKUP_SUN,PickupType::PICKUP_LARGESUN})
    {
        Pickup pickup;
        Initialize(pickup,app,board,PickupMotion::PICKUP_MOTION_FROM_PLANT);
        pickup.mType=type; pickup.mScale=.4f*pickup.GetSunScale();
        const auto scale=pickup.mScale;
        Schedule(400,2'500'000,[&]{pickup.UpdateFall(*board.mApp, &board);});
        Near(pickup.mScale,scale+.005f,"Plant sun growth ignored the actual step");
        Schedule(240,1'000'000'000,[&]{pickup.UpdateFall(*board.mApp, &board);});
        Require(pickup.mScale==pickup.GetSunScale(),"Plant sun growth did not clamp to final scale");
        pickup.mScale=.25f*pickup.GetSunScale();
        Schedule(100,10'000'000,[&]{pickup.UpdateFall(*board.mApp, &board);});
        Near(pickup.mScale,.25f*pickup.GetSunScale()+.02f,"Plant sun scale edit was overwritten by old origin");
    }
}
}
