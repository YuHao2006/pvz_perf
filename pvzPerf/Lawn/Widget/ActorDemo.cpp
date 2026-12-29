#include "ActorDemo.h"
#include "Sexy.TodLib/AllocatedSlots.inl"
#include "Lawn/Board.h"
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
#include <utility>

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

PlantDemo::PlantDemo(SeedType seed, std::int64_t now) : mSeedType(seed)
{
    const auto& def = GetPlantDefinition(seed);
    const auto type = def.mReanimationType;
    const float dy = PlantDrawHeightOffset(now, nullptr, nullptr, seed, 0, 0);
    // Keep the shared random stream aligned with the former sprite clock and launch draw.
    (void)Sexy::Rand();
    const auto bodyID = Effects::NewReanimation(0, dy, BoardDrawPlacement::BeforeBackdrop(), type, now);
    auto* body = Effects::ReanimationGet(bodyID);
    mBodyReanimID = bodyID;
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
            ActorVisuals::AttachPeaHeads(*body, seed, BoardDrawPlacement::BeforeBackdrop(), now, mHeads);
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
    if (mBodyReanimID != REANIMATIONID_NULL)
        Effects::animations->Release(mBodyReanimID);
}

void PlantDemo::UpdateBlink(Reanimation& body, std::int64_t now)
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
    const auto blink = ActorVisuals::AttachBlink(mSeedType, now, &body, mHeads);
    if (blink != REANIMATIONID_NULL)
        mBlinkID = blink;
    body.ApplyLook(ReanimLook::Blink);
}

void PlantDemo::Update(std::int64_t now)
{
    auto* body = Effects::ReanimationGet(mBodyReanimID);
    body->PrepareTimeAt(now);
    if (mBlinkID != REANIMATIONID_NULL)
        Effects::animations->PrepareTimeAt(mBlinkID, now);
    float x = 0;
    if ((mSeedType == SEED_CHERRYBOMB || mSeedType == SEED_JALAPENO) && Lawn::gameMode != GAMEMODE_LIMBO_ZEN_GARDEN)
    {
        x = RandRangeFloat(-1.0f, 1.0f);
        (void)Sexy::Rand(); // Original vertical shake draw.
    }
    UpdateBlink(*body, now);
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

void SetZombiePose(Reanimation& body, ZombieType type, float altitude, float scale)
{
    float dx, dy;
    ActorVisuals::ZombieImageOffset(type, dx, dy);
    if (type == ZOMBIE_BUNGEE)
        dx -= 18;
    body.mOverlayMatrix.m00 = body.mOverlayMatrix.m11 = scale;
    body.mOverlayMatrix.m02 = dx + 15.0f + 30.0f - scale * 30.0f;
    body.mOverlayMatrix.m12 = dy - altitude - 28.0f + 20.0f + 120.0f - scale * 120.0f;
}

void DrawDemoShadow(Graphics& g, ZombieType type, ReanimationID body, float scale, float altitude)
{
    float x, y;
    ActorVisuals::ZombieImageOffset(type, x, y);
    y -= altitude;
    x += scale * 20.0f - 20.0f;
    ActorVisuals::AdjustZombieShadow(type, false, body, x, y, scale);
    if (type == ZOMBIE_NEWSPAPER)
        y += 4;
    else if (type == ZOMBIE_BALLOON)
        y += 13;
    ReanimSprites::PlantShadow.DrawCenterScaled(&g, x, y + 92.0f, scale, scale);
}
}

ZombieDemo::ZombieDemo(ZombieType type, std::int64_t now)
    : mZombieType(type), mScale(PreviewScale(type))
{
    // Preserve the spawn, groan and speed draws preceding the random idle pose.
    (void)Sexy::Rand();
    (void)Sexy::Rand();
    if (type != ZOMBIE_YETI && type != ZOMBIE_DANCER && type != ZOMBIE_BACKUP_DANCER &&
        type != ZOMBIE_POGO && type != ZOMBIE_FLAG && !(type == ZOMBIE_IMP && Lawn::IsIZombieLevel()))
        (void)Sexy::Rand();

    const auto animation = GetZombieDefinition(type).mReanimationType;
    const auto bodyID = Effects::NewReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), animation, now);
    auto* body = Effects::ReanimationGet(bodyID);
    mBodyReanimID = bodyID;
    try
    {
        body->ChangeLoopType(REANIM_LOOP);
        ActorVisuals::StartZombieIdle(*body);
        if (animation == REANIM_ZOMBIE)
            Zombie::SetupBodyAppearance(body, type);
        switch (type)
        {
        case ZOMBIE_FLAG:
            ActorVisuals::AttachFlag(*body, now);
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
            ActorVisuals::AttachPropeller(*body, now);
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
            ActorVisuals::AttachDriver(*body, now);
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
        SetZombiePose(*body, type, mAltitude, mScale);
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
    if (mBodyReanimID != REANIMATIONID_NULL)
        Effects::animations->Release(mBodyReanimID);
}

void ZombieDemo::Update(std::int64_t now)
{
    auto& body = *Effects::ReanimationGet(mBodyReanimID);
    if (mZombieType == ZOMBIE_BUNGEE)
    {
        mAltitude = TodAnimateCurveNs(2'000'000'000, 0, mMotion.Remaining(now), 40, 0, Curves::SinWave);
        if (mMotion.Due(now))
            mMotion.Arm(now, 200);
        SetZombiePose(body, mZombieType, mAltitude, mScale);
    }
    else if (mZombieType == ZOMBIE_POGO)
    {
        mAltitude = TodAnimateCurveNs(Sexy::TicksToNs(POGO_BOUNCE_TIME), 0, mMotion.Remaining(now), 9.0f, 49.0f, Curves::BounceSlowMiddle);
        if (mMotion.Crossed(now, 7))
            body.SeekRatio(0.0f);
        if (mMotion.Due(now))
            mMotion.Arm(now, POGO_BOUNCE_TIME);
        SetZombiePose(body, mZombieType, mAltitude, mScale);
    }
    body.UpdateAt(now, Sexy::gUpdateIntervalNs, onStreet);
}

void ZombieDemo::Draw(Graphics& g, float x, float y, bool shadow) const
{
    auto* body = Effects::animations->Find(mBodyReanimID);
    if (!body) return;
    Graphics local(g);
    local.TranslateF(x, y);
    if (shadow)
    {
        DrawDemoShadow(local, mZombieType, mBodyReanimID, mScale,
                       mZombieType == ZOMBIE_BOBSLED ? -10.0f : 0.0f);
        // The portrait bounds clip the shadow. The card frame covers the body edges.
        local.ClearClipRect();
    }

    switch (mZombieType)
    {
    case ZOMBIE_BUNGEE: {
        SexyTransform2D matrix;
        body->GetTrackMatrix(body->FindTrackIndex(ReanimTrackId::Zombie_bungi_body), matrix);
        ActorVisuals::DrawBungeeCord(&local, -22, y, 1.0f, matrix.m12 + y);
        body->Draw(&local);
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

PlantDemo::PlantDemo(SeedType seed, std::int64_t now, ReanimAction action) : mSeedType(seed)
{
    const auto bodyID = Effects::NewReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(),
        GetPlantDefinition(seed).mReanimationType, now);
    auto* body = Effects::ReanimationGet(bodyID);
    mBodyReanimID = bodyID;
    try
    {
        body->ChangeLoopType(REANIM_LOOP);
        body->ApplyRate(12.0f);
        body->PrepareTimeAt(now);
        if (!body->IsAnimPlaying(action))
        {
            body->StartBlend(200ms);
            body->SetFramesForLayer(action);
        }
    }
    catch (...)
    {
        Effects::ReleaseOwnedReanimation(mBodyReanimID);
        throw;
    }
}

Reanimation& PlantDemo::UpdateCredits(std::int64_t now, std::uint64_t delta)
{
    auto* body = Effects::ReanimationGet(mBodyReanimID);
    body->PrepareTimeAt(now);
    body->AdvanceAt(now, delta);
    return *body;
}

void PlantDemo::DrawCredits(Sexy::Graphics& g) const
{
    Effects::ReanimationGet(mBodyReanimID)->Draw(&g);
}

ZombieDemo::ZombieDemo(StandaloneZombie& preview)
    : mZombieType(preview.Visuals().mZombieType), mBodyReanimID(preview.BodyReanimID()),
      mX(preview.Visuals().mX), mY(preview.Visuals().mY), layer(preview.Visuals().mSceneDrawSlot),
      hasShadow(preview.HasShadow()), onStreet(true), mMotion(preview.mPhaseCounter),
      mAltitude(preview.Visuals().mAltitude), mScale(preview.Visuals().mScaleZombie),
      localRect(preview.mZombieRect), shield(preview.Visuals().mShieldType)
{
    preview.BindStandaloneBody(REANIMATIONID_NULL);
    if (preview.IsWalkingBackwards())
        localRect.mX = preview.mWidth - localRect.mX - localRect.mWidth;
}

Rect ZombieDemo::HitRect() const
{
    Rect target = localRect;
    target.mX += static_cast<int>(mX);
    target.mY += static_cast<int>(mY - mAltitude);
    return target;
}

void ZombieDemo::DrawShadow(Graphics& g) const
{
    const float altitude = mZombieType == ZOMBIE_BALLOON || mZombieType == ZOMBIE_POGO ? 0 : mAltitude;
    DrawDemoShadow(g, mZombieType, mBodyReanimID, mScale, altitude);
}

void ZombieDemo::DrawStreet(Graphics& g) const
{
    if (Lawn::gameMode == GAMEMODE_MINIGAME_INVISIGHOUL)
        return;
    auto& body = *Effects::ReanimationGet(mBodyReanimID);
    if (mZombieType == ZOMBIE_BOBSLED)
    {
        float dx, dy;
        ActorVisuals::ZombieImageOffset(mZombieType, dx, dy);
        const float sledX = dx - 76.0f;
        g.DrawImageF(IMAGE_ZOMBIE_BOBSLED_INSIDE, sledX + 89.0f, 15);
        body.Draw(&g);
        g.DrawImageF(IMAGE_ZOMBIE_BOBSLED1, sledX, 15);
    }
    else if (mZombieType == ZOMBIE_BUNGEE)
    {
        SexyTransform2D matrix;
        body.GetTrackMatrix(body.FindTrackIndex(ReanimTrackId::Zombie_bungi_body), matrix);
        ActorVisuals::DrawBungeeCord(&g, -22, mY, mScale, matrix.m12 + mY);
        body.DrawRanges(&g, ReanimRanges::Zombie_bungi::Body);
        body.DrawRanges(&g, ReanimRanges::Zombie_bungi::Arms);
    }
    else if (shield != SHIELDTYPE_NONE)
    {
        ReanimatorFrameTime frame;
        body.GetFrameTime(&frame);
        std::span<const ReanimRange> equipment, hands;
        ActorVisuals::DrawShieldLayers(&g, body, shield, frame, equipment, hands);
        body.DrawRanges(&g, equipment, frame);
        body.DrawRanges(&g, hands, frame);
    }
    else if (mZombieType == ZOMBIE_BOSS)
        body.DrawRanges(&g, ReanimRanges::Zombie_boss::Body);
    else
        body.Draw(&g);
}

namespace Lawn
{
    PlantDemoPool plantDemos;
    ZombieDemoPool zombieDemos;

    template<auto& Pool>
    DemoHandle<Pool>::~DemoHandle()
    {
        reset();
    }

    template<auto& Pool>
    template<class... Args>
    void DemoHandle<Pool>::emplace(Args... args)
    {
        reset();
        slot = Pool.Alloc(args...);
    }

    template<auto& Pool>
    void DemoHandle<Pool>::reset()
    {
        if (slot != Pool.InvalidID)
            Pool.Free(std::exchange(slot, Pool.InvalidID));
    }

    template<auto& Pool>
    DemoHandle<Pool>::operator bool() const
    {
        return slot != Pool.InvalidID;
    }

    template<auto& Pool>
    auto DemoHandle<Pool>::operator*() const -> Actor&
    {
        return Pool[slot];
    }

    template<auto& Pool>
    auto DemoHandle<Pool>::operator->() const -> Actor*
    {
        return &Pool[slot];
    }

    template class DemoHandle<plantDemos>;
    template class DemoHandle<zombieDemos>;
    template void PlantDemoHandle::emplace(SeedType, std::int64_t);
    template void PlantDemoHandle::emplace(SeedType, std::int64_t, ReanimAction);
    template void ZombieDemoHandle::emplace(ZombieType, std::int64_t);

    void UpdateStreetZombies()
    {
        const auto now = Effects::animations->mVisualTimeNs;
        for (const auto slot : AllocatedSlots(zombieDemos))
        {
            auto& preview = zombieDemos[slot];
            if (preview.onStreet)
                preview.Update(now);
        }
    }

    void ClearStreetZombies()
    {
        for (const auto slot : AllocatedSlots(zombieDemos))
            if (zombieDemos[slot].onStreet)
                zombieDemos.Free(slot);
    }

    const ZombieDemo* StreetHitTest(int x, int y)
    {
        const ZombieDemo* hit = nullptr;
        for (const auto slot : AllocatedSlots(zombieDemos))
        {
            const auto& preview = zombieDemos[slot];
            if (!preview.onStreet || Zombie::IsZombotany(preview.mZombieType))
                continue;
            if ((!hit || preview.mY > hit->mY) && preview.HitRect().Contains(x, y))
                hit = &preview;
        }
        return hit;
    }
}
