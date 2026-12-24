#include "ActorDemo.h"
#include "Lawn/ActorVisuals.h"
#include "Lawn/Plant.h"
#include "Lawn/PlantLaunchClock.h"
#include "Lawn/Zombie.h"
#include "LawnApp.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/TodCommon.h"
#include "Sexy.TodLib/generated/ReanimVariantOptions.h"
#include "Sexy.TodLib/generated/ReanimSprites.h"
#include <chrono>

using namespace std::chrono_literals;

namespace
{
std::int64_t BlinkDeadline(std::int64_t now, int ticks)
{
    return ReanimClock::Add(now, Sexy::TicksToNs(ticks + Sexy::Rand(ticks)));
}

void SetPlantPose(Reanimation& body, SeedType seed, float x, float y, bool big)
{
    float scale = 1.0f;
    if (big && (seed == SEED_WALLNUT || seed == SEED_SUNFLOWER || seed == SEED_MARIGOLD))
    {
        scale = 1.5f;
        x -= 20;
        y -= 40;
    }
    else if (seed == SEED_INSTANT_COFFEE || seed == SEED_POTATOMINE)
    {
        scale = 0.8f;
        x += 12;
        y += seed == SEED_POTATOMINE ? 12 : 10;
    }
    body.mOverlayMatrix.m00 = body.mOverlayMatrix.m11 = scale;
    body.mOverlayMatrix.m02 = x;
    body.mOverlayMatrix.m12 = y;
}
}

PlantDemo::PlantDemo(LawnApp& app, SeedType seed, std::int64_t now) : mSeedType(seed)
{
    const auto& def = GetPlantDefinition(seed);
    const auto type = def.mReanimationType;
    const float dy = PlantDrawHeightOffset(now, nullptr, nullptr, seed, 0, 0);
    // Keep the shared random stream aligned with the former sprite clock and launch draw.
    (void)Sexy::Rand();
    auto* body = Effects::NewReanimationPtr(0, dy, BoardDrawPlacement::BeforeBackdrop(), type, now);
    mBodyReanimID = Effects::ReanimationGetID(body);
    try
    {
        body->ChangeLoopType(REANIM_LOOP);
        body->ApplyRate(RandRangeFloat(10.0f, 15.0f));
        if (const auto idle = ReanimActions::Common::anim_idle(type); idle.Valid())
            body->SetFramesForLayer(idle);
        mNextBlinkTimeNs = BlinkDeadline(now, 400);
        if (def.mLaunchPeriodNs > 0)
        {
            const bool sun = seed == SEED_SUNFLOWER || seed == SEED_TWINSUNFLOWER || seed == SEED_SUNSHROOM;
            (void)PlantLaunchClock::Uniform(sun ? 300 * PlantLaunchClock::Tick : 0,
                sun ? def.mLaunchPeriodNs / 2 : def.mLaunchPeriodNs, [] { return Sexy::Rand(); });
        }

        if (Plant::HasPeaHeads(seed))
        {
            ReanimationID heads[3]{};
            ActorVisuals::AttachPeaHeads(app, *body, seed, BoardDrawPlacement::BeforeBackdrop(), now, heads);
            if (seed == SEED_SPLITPEA)
            {
                mSplitHeads[0] = heads[0];
                mSplitHeads[1] = heads[1];
            }
        }
        switch (seed)
        {
        case SEED_WALLNUT:
        case SEED_TALLNUT:
            mNextBlinkTimeNs = BlinkDeadline(now, 1000);
            break;
        case SEED_POTATOMINE:
            body->ApplyRate(12.0f);
            body->SetFramesForLayer(ReanimActions::PotatoMine::anim_armed);
            break;
        case SEED_SUNSHROOM:
            body->mFrameBasePose = 6;
            body->SetFramesForLayer(ReanimActions::SunShroom::anim_bigidle);
            break;
        case SEED_TANGLEKELP:
        case SEED_MAGNETSHROOM:
        case SEED_GOLD_MAGNET:
        case SEED_GARLIC:
            body->SetTruncateDisappearingFramesAll(false);
            break;
        case SEED_PLANTERN:
            // The fog particle used one draw but was never rendered by the dialog.
            (void)Sexy::Rand();
            break;
        case SEED_BLOVER:
            body->ApplyRate(10.0f);
            break;
        case SEED_KERNELPULT:
            body->ApplyLook(ReanimLook::Kernel);
            break;
        case SEED_MARIGOLD:
            body->ApplyRate(RandRangeFloat(15.0f, 20.0f));
            break;
        case SEED_IMITATER:
            body->ApplyRate(RandRangeFloat(25.0f, 30.0f));
            break;
        default:
            break;
        }
    }
    catch (...)
    {
        Effects::ReleaseOwnedReanimation(mBodyReanimID);
        throw;
    }
}

PlantDemo::~PlantDemo()
{
    Effects::animations->ReleaseOwned(mBodyReanimID);
}

void PlantDemo::UpdateBlink(LawnApp& app, Reanimation& body, std::int64_t now)
{
    if (mBlinkID != REANIMATIONID_NULL)
    {
        auto* blink = Effects::ReanimationTryToGet(mBlinkID);
        if (!blink || blink->mLoopCount > 0 || now >= mNextBlinkTimeNs)
        {
            Effects::RemoveReanimation(mBlinkID);
            mBlinkID = REANIMATIONID_NULL;
            body.ApplyLook(ReanimLook::OpenEyes);
        }
    }
    if (now < mNextBlinkTimeNs)
        return;
    mNextBlinkTimeNs = BlinkDeadline(now, 400);
    if (mSeedType == SEED_WALLNUT || mSeedType == SEED_TALLNUT)
        mNextBlinkTimeNs = BlinkDeadline(now, 1000);
    if (auto* blink = ActorVisuals::AttachBlink(app, mSeedType, now, &body, mSplitHeads))
        mBlinkID = Effects::ReanimationGetID(blink);
    body.ApplyLook(ReanimLook::Blink);
}

void PlantDemo::Update(LawnApp& app, std::int64_t now)
{
    auto* body = Effects::ReanimationGet(mBodyReanimID);
    body->PrepareTimeAt(now);
    Effects::animations->PrepareTimeAt(mBlinkID, now);
    float x = 0;
    if ((mSeedType == SEED_CHERRYBOMB || mSeedType == SEED_JALAPENO) && Lawn::gameMode != GAMEMODE_LIMBO_ZEN_GARDEN)
    {
        x = RandRangeFloat(-1.0f, 1.0f);
        (void)Sexy::Rand(); // Original vertical shake draw.
    }
    UpdateBlink(app, *body, now);
    body->UpdateAt(now, Sexy::gUpdateIntervalNs);
    SetPlantPose(*body, mSeedType, x, PlantDrawHeightOffset(now, nullptr, nullptr, mSeedType, 0, 0),
                 Lawn::gameMode == GAMEMODE_LIMBO_BIG_TIME);
}

void PlantDemo::Draw(Graphics& g, float x, float y, std::int64_t now) const
{
    auto* body = Effects::animations->Find(mBodyReanimID);
    if (!body) return;
    Graphics local(g);
    local.TranslateF(x, y);
    const auto height = PlantDrawHeightOffset(now, nullptr, nullptr, mSeedType, 0, 0);
    ActorVisuals::DrawPlantShadow(&local, mSeedType, 0, height, false, 0.5f);
    body->Draw(&local);
}

namespace
{
float PreviewScale(ZombieType type)
{
    return type == ZOMBIE_DANCER || type == ZOMBIE_BACKUP_DANCER ? 0.8f : 1.0f;
}

void SetZombiePose(Reanimation& body, ZombieType type, float altitude)
{
    float dx, dy;
    ActorVisuals::ZombieImageOffset(type, dx, dy);
    if (type == ZOMBIE_BUNGEE)
        dx -= 18;
    const float scale = PreviewScale(type);
    body.mOverlayMatrix.m00 = body.mOverlayMatrix.m11 = scale;
    body.mOverlayMatrix.m02 = dx + 15.0f + 30.0f - scale * 30.0f;
    body.mOverlayMatrix.m12 = dy - altitude - 28.0f + 20.0f + 120.0f - scale * 120.0f;
}

void DrawDemoShadow(Graphics& g, ZombieType type, ReanimationID body)
{
    float x, y;
    ActorVisuals::ZombieImageOffset(type, x, y);
    float scale = PreviewScale(type);
    x += scale * 20.0f - 20.0f;
    ActorVisuals::AdjustZombieShadow(type, false, body, x, y, scale);
    if (type == ZOMBIE_NEWSPAPER)
        y += 4;
    else if (type == ZOMBIE_BALLOON)
        y += 13;
    else if (type == ZOMBIE_BOBSLED)
        y += 10;
    ReanimSprites::PlantShadow.DrawCenterScaled(&g, x, y + 92.0f, scale, scale);
}
}

ZombieDemo::ZombieDemo(LawnApp& app, ZombieType type, std::int64_t now) : mZombieType(type)
{
    // Preserve the spawn, groan and speed draws preceding the random idle pose.
    (void)Sexy::Rand();
    (void)Sexy::Rand();
    if (type != ZOMBIE_YETI && type != ZOMBIE_DANCER && type != ZOMBIE_BACKUP_DANCER &&
        type != ZOMBIE_POGO && type != ZOMBIE_FLAG && !(type == ZOMBIE_IMP && Lawn::IsIZombieLevel()))
        (void)Sexy::Rand();

    const auto animation = GetZombieDefinition(type).mReanimationType;
    auto* body = Effects::NewReanimationPtr(0, 0, BoardDrawPlacement::BeforeBackdrop(), animation, now);
    mBodyReanimID = Effects::ReanimationGetID(body);
    try
    {
        body->ChangeLoopType(REANIM_LOOP);
        ActorVisuals::StartZombieIdle(*body);
        if (animation == REANIM_ZOMBIE)
            Zombie::SetupBodyAppearance(body, type);
        switch (type)
        {
        case ZOMBIE_FLAG:
            ActorVisuals::AttachFlag(app, *body, now);
            break;
        case ZOMBIE_FOOTBALL:
            body->ApplyLook(ReanimLook::Helmet);
            break;
        case ZOMBIE_DANCER:
            body->PlayReanim(ReanimActions::Zombie_disco::anim_armraise, REANIM_LOOP, 0ms, 12);
            break;
        case ZOMBIE_BACKUP_DANCER:
            body->PlayReanim(ReanimActions::Zombie_backup::anim_armraise, REANIM_LOOP, 0ms, 12);
            break;
        case ZOMBIE_ZAMBONI:
            (void)Sexy::Rand();
            body->PlayReanim(ReanimActions::Zombie_zamboni::anim_drive, REANIM_LOOP, 0ms, 12);
            break;
        case ZOMBIE_BOBSLED:
            mAltitude = -10;
            break;
        case ZOMBIE_BALLOON:
            body->SetTruncateDisappearingFramesAll(false);
            body->ApplyRate(RandRangeFloat(8.0f, 10.0f));
            ActorVisuals::AttachPropeller(app, *body, now);
            break;
        case ZOMBIE_DIGGER:
            body->SetTruncateDisappearingFramesAll(false);
            break;
        case ZOMBIE_POGO:
            mMotion.Arm(now, Sexy::Rand(POGO_BOUNCE_TIME) + 1);
            body->PlayReanim(ReanimActions::Zombie_pogo::anim_pogo, REANIM_PLAY_ONCE_AND_HOLD, 0ms, 40);
            body->SeekRatio(1.0f);
            break;
        case ZOMBIE_BUNGEE:
            mAltitude = BUNGEE_ZOMBIE_HEIGHT + RandRangeInt(0, 150);
            mMotion.Arm(now, RandRangeInt(0, 200));
            body->PlayReanim(ReanimActions::Zombie_bungi::anim_drop, REANIM_LOOP, 0ms, 24);
            body->SetTruncateDisappearingFramesAll(false);
            break;
        case ZOMBIE_CATAPULT:
            (void)Sexy::Rand();
            body->PlayReanim(ReanimActions::Zombie_catapult::anim_idle, REANIM_LOOP, 0ms, 8);
            body->SetVariantOptionAt(ReanimTracks::Zombie_catapult::Zombie_catapult_pole,
                ReanimOptions::Zombie_catapult::Zombie_catapult_pole::ZOMBIE_CATAPULT_POLE_WITHBALL);
            break;
        case ZOMBIE_IMP:
            body->PlayReanim(ReanimActions::Zombie_imp::anim_walk, REANIM_LOOP, 0ms, 12);
            break;
        case ZOMBIE_BOSS:
            body->PlayReanim(ReanimActions::Zombie_boss::anim_head_idle, REANIM_LOOP, 0ms, 12);
            ActorVisuals::AttachDriver(app, *body, now);
            break;
        case ZOMBIE_POLEVAULTER:
        case ZOMBIE_YETI:
            (void)Sexy::Rand();
            break;
        case ZOMBIE_JACK_IN_THE_BOX:
        case ZOMBIE_GARGANTUAR:
            (void)Sexy::Rand();
            (void)Sexy::Rand();
            break;
        default:
            break;
        }
        SetZombiePose(*body, type, mAltitude);
        body->UpdateAt(now, Sexy::gUpdateIntervalNs);
    }
    catch (...)
    {
        Effects::ReleaseOwnedReanimation(mBodyReanimID);
        throw;
    }
}

ZombieDemo::~ZombieDemo()
{
    Effects::animations->ReleaseOwned(mBodyReanimID);
}

void ZombieDemo::Update(std::int64_t now)
{
    auto* body = Effects::animations->Find(mBodyReanimID);
    if (mZombieType == ZOMBIE_BUNGEE)
    {
        mAltitude = TodAnimateCurveNs(2'000'000'000, 0, mMotion.Remaining(now), 40, 0, Curves::SinWave);
        if (mMotion.Due(now))
            mMotion.Arm(now, 200);
        SetZombiePose(*body, mZombieType, mAltitude);
    }
    else if (mZombieType == ZOMBIE_POGO)
    {
        mAltitude = TodAnimateCurveNs(Sexy::TicksToNs(POGO_BOUNCE_TIME), 0, mMotion.Remaining(now), 9.0f, 49.0f, Curves::BounceSlowMiddle);
        if (mMotion.Crossed(now, 7))
            body->SeekRatio(0.0f);
        if (mMotion.Due(now))
            mMotion.Arm(now, POGO_BOUNCE_TIME);
        SetZombiePose(*body, mZombieType, mAltitude);
    }
    body->UpdateAt(now, Sexy::gUpdateIntervalNs);
}

void ZombieDemo::Draw(Graphics& g, float x, float y, bool shadow) const
{
    auto* body = Effects::animations->Find(mBodyReanimID);
    if (!body) return;
    Graphics local(g);
    local.TranslateF(x, y);
    if (shadow)
    {
        DrawDemoShadow(local, mZombieType, mBodyReanimID);
        // The portrait bounds clip the shadow. The card frame covers the body edges.
        local.ClearClipRect();
    }

    switch (mZombieType)
    {
    case ZOMBIE_DOOR:
        body->DrawRanges(&local, ReanimRanges::Zombie::BehindDoor);
        body->DrawRanges(&local, ReanimRanges::Zombie::Door);
        body->DrawRanges(&local, ReanimRanges::Zombie::Hand);
        break;
    case ZOMBIE_LADDER:
        body->DrawRanges(&local, ReanimRanges::Zombie_ladder::Carrier);
        body->DrawRanges(&local, ReanimRanges::Zombie_ladder::Ladder);
        body->DrawRanges(&local, ReanimRanges::Zombie_ladder::Hand);
        break;
    case ZOMBIE_BUNGEE: {
        SexyTransform2D matrix;
        body->GetTrackMatrix(body->FindTrackIndex(ReanimTrackId::Zombie_bungi_body), matrix);
        ActorVisuals::DrawBungeeCord(&local, -22, y, 1.0f, matrix.m12 + y);
        body->DrawRanges(&local, ReanimRanges::Zombie_bungi::Body);
        body->DrawRanges(&local, ReanimRanges::Zombie_bungi::Arms);
        break;
    }
    case ZOMBIE_BOSS:
        body->DrawRanges(&local, ReanimRanges::Zombie_boss::Body);
        break;
    default:
        body->Draw(&local);
        break;
    }
}
