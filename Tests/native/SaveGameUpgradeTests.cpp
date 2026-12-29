#include "GameConstants.h"
#include "ReanimClock.h"
#include "LawnApp.h"
#include "Lawn/System/SaveGame.h"
#include "Lawn/System/LevelSaveFormat.h"
#include "Lawn/System/Music.h"
#include "Lawn/System/PlayerInfo.h"
#include "ScopedBoard.h"
#include "Lawn/Plant.h"
#include "Lawn/Projectile.h"
#include "Lawn/CursorObject.h"
#include "Lawn/Zombie.h"
#include "Resources.h"
#include "Sexy.TodLib/Attachment.h"
#include "Sexy.TodLib/Reanimator.h"
#include "Sexy.TodLib/TodParticle.h"
#include "Sexy.TodLib/generated/ParticleEmitters.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "Sexy.TodLib/TodCommon.h"
#include "SexyAppFramework/graphics/DDInterface.h"
#include "SexyAppFramework/graphics/RenderInterface.h"
#include "SexyAppFramework/misc/ResourceManager.h"
#include "SexyAppFramework/paklib/PakInterface.h"
#include "SexyAppFramework/sound/DummyMusicInterface.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <array>
#include <bit>
#include <iostream>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace std::chrono_literals;

namespace
{
LONG CALLBACK SuppressFixtureCrashDialogs(EXCEPTION_POINTERS* exception)
{
    const DWORD code = exception->ExceptionRecord->ExceptionCode;
    if (code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_IN_PAGE_ERROR ||
        code == EXCEPTION_ILLEGAL_INSTRUCTION || code == EXCEPTION_STACK_OVERFLOW ||
        code == EXCEPTION_INT_DIVIDE_BY_ZERO)
    {
        std::fprintf(stderr, "FAIL save-upgrade fixture: hardware exception %08lX\n", code);
        std::fflush(stderr);
        TerminateProcess(GetCurrentProcess(), code);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
void Require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}
class HiddenWindow
{
public:
    HWND handle = nullptr;
    HiddenWindow()
    {
        WNDCLASSW type{};
        type.style = CS_OWNDC;
        type.lpfnWndProc = DefWindowProcW;
        type.hInstance = GetModuleHandleW(nullptr);
        type.lpszClassName = L"PvzSaveRuntimeTests";
        Require(RegisterClassW(&type) != 0, "Cannot register hidden fixture window");
        handle = CreateWindowExW(0, type.lpszClassName, L"Save runtime tests",
            WS_POPUP, 0, 0, 64, 64, nullptr, nullptr, type.hInstance, nullptr);
        Require(handle != nullptr, "Cannot create hidden fixture window");
    }
    ~HiddenWindow()
    {
        if (handle) DestroyWindow(handle);
        UnregisterClassW(L"PvzSaveRuntimeTests", GetModuleHandleW(nullptr));
    }
};
void LoadCurrentWithResources(HiddenWindow& window, const char* save, const char* pak,
    bool expectVariantRejection)
{
    std::cout << "Fixture: initialize native renderer" << std::endl;
    App::primaryThreadId = CurrentNativeThreadIdentity();
    App::scaleHDREnabled = false;
    Require(Pak::Mount(pak), "Cannot mount resource package");
    App::resolution = Sexy::RenderResolution::FromPackage();
    std::cout << "Fixture: pack height " << App::resolution.height << std::endl;
    App::noSoundNeeded = true;
    App::width = 800;
    App::height = 600;
    App::screenBounds = Sexy::Rect(0, 0, 800, 600);
#if defined(PVZ_GPU_OPENGL) || defined(PVZ_GPU_D3D9)
    App::gpuContext = std::make_unique<GpuContext>(window.handle, false, false);
#else
    VulkanInitConfig init{};
    init.appInfo.pApplicationName = "Save runtime tests";
    init.features.shaderFloat64 = VK_TRUE;
    VkSwapchainCreateInfoKHR swapchain{
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .imageFormat = VK_FORMAT_B8G8R8A8_UNORM,
        .imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR,
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = VK_PRESENT_MODE_FIFO_KHR,
        .clipped = VK_TRUE};
    App::gpuContext = std::make_unique<GpuContext>(init, window.handle, swapchain);
#endif
    App::ddInterface = new Sexy::DDInterface();
    Require(App::ddInterface->Init(window.handle, true) == Sexy::DDInterface::RESULT_OK,
        "Cannot initialize hidden native renderer");
    if (!App::resourceManager->ParseResourcesFile("compiled/resources.compiled"))
    {
        const auto& error = App::resourceManager->mError;
        std::cerr << "Manifest error: reason=" << int(error.reason) << " record=" << error.record
            << " value=" << error.value << " offset=" << error.offset << '\n';
        throw std::runtime_error("Cannot parse the compiled resource manifest");
    }
    std::cout << "Fixture: load resident resources" << std::endl;
    for (auto group : {ResourceGroupId::Init, ResourceGroupId::LoadingFonts, ResourceGroupId::LoadingImages})
    {
        Require(App::resourceManager->LoadResources(group), "Cannot load fixture resources");
    }
    App::musicInterface = new DummyMusicInterface;
    Lawn::music = new Music;
    Lawn::soundSystem = new TodFoley;
    Effects::sessionStorage.emplace();
    PlayerInfo profile;
    profile.mLevel = 1;
    Lawn::playerInfo = &profile;

    struct Cleanup
    {
        ~Cleanup()
        {
            UI::board = nullptr;
            Lawn::playerInfo = nullptr;
            Effects::sessionStorage.reset();
            TodParticleFreeDefinitions();
            ReanimatorFreeDefinitions();
            DefinitionFreeAtlasImages();

        }
    } cleanup{};
    std::cout << "Fixture: load reanimation and particle definitions" << std::endl;
    ReanimatorLoadDefinitions(gLawnReanimationArray, ReanimationType::NUM_REANIMS);
    ReanimatorLoadAllDefinitionData();
    std::cout << "Fixture: reanimation definitions resident; load particles" << std::endl;
    TodParticleLoadDefinitions(gLawnParticleArray, ParticleEffect::NUM_PARTICLES);
    std::cout << "Fixture: particle definitions resident; drain textures" << std::endl;
    TodWarmDrainAll();
    std::cout << "Fixture: construct Board and load save" << std::endl;
    ScopedBoard level;
    Board& board = level;
    if (expectVariantRejection)
    {
        Require(!LawnLoadGame(&board, save), "Out-of-range appearance variant was accepted");
        std::cout << "PASS production loader rejects out-of-range variant before drawing\n";
        return;
    }
    Require(LawnLoadGame(&board, save), "Full production v4 save load failed");
    if (std::getenv("PVZ_SAVE_ALL_REANIMS"))
    {
        for (int type = 0; type < static_cast<int>(ReanimationType::NUM_REANIMS); ++type)
            Require(Effects::NewReanimation(0, 0, BoardDrawPlacement::BeforeBackdrop(), static_cast<ReanimationType>(type),
                Effects::animations->mBattleTimeNs) != REANIMATIONID_INVALID,
                "Cannot create the all-definition compatibility probe");
        std::cout << "Fixture: all reanimation roots included in compatibility save" << std::endl;
    }
    Require(!board.mPoolIntroVisual, "Loaded board restarted the first-entry Visual water clock");
    Require(Lawn::gameScene == GameScenes::SCENE_PLAYING, "Save load did not publish the playing scene");
    auto& particles = *Effects::particles;
    TodParticleCluster* particle = nullptr;
    unsigned variants = 0;
    std::vector<std::pair<int, std::uint32_t>> particleAppearances;
    for (const auto poolSlot : AllocatedSlots(particles.mClusters))
    {
        particle = &particles.mClusters[poolSlot];
        Require(particle->Definition() == &GeneratedDefinitions::Particles[particle->mEffectType],
            "Loaded particle identity does not bind its definition");
        Require(particle->mVariant < particle->Definition()->mVariantCount,
            "Loaded particle appearance index exceeds its root");
        particleAppearances.emplace_back(static_cast<int>(particle->mEffectType), particle->mVariant);
        for (int i = 0; i < particle->EmitterRosterCount(); ++i)
        {
            auto* emitter = particle->EmitterRosterEmitterAt(i);
            Require(emitter->mParticleCluster == particle &&
                ParticleLayout::Contains(particle->mEffectType, emitter->mDefinitionIndex) &&
                emitter->EmitterDefinition() == &ParticleLayout::emitters[emitter->mDefinitionIndex] &&
                emitter->EmitterDefinition() >= particle->Definition()->mEmitterDefs &&
                emitter->EmitterDefinition() < particle->Definition()->mEmitterDefs + particle->Definition()->mEmitterDefCount,
                "Loaded emitter definition/owner is inconsistent");
        }
        ++variants;
    }
    const auto appearanceSnapshot = [&] {
        std::vector<std::pair<int, std::uint32_t>> snapshot;
        Reanimation* reanimation = nullptr;
        for (const unsigned poolSlot : AllocatedSlots(*Effects::animations))
        {
            reanimation = &(*Effects::animations)[poolSlot];
            Require(reanimation->mReanimationType >= 0 &&
                reanimation->mReanimationType < ReanimationType::NUM_REANIMS &&
                reanimation->Definition() == &GeneratedDefinitions::Reanimations[reanimation->mReanimationType] &&
                reanimation->ValidAppearance(),
                "Loaded reanimation root/variant identity is inconsistent");
            snapshot.emplace_back(static_cast<int>(reanimation->mReanimationType), reanimation->mVariant);
        }
        return snapshot;
    };
    // Exercise nonzero exact-state tails rather than only zero-initialized
    // migration state. Definition identity and existing world positions remain.
    auto& holder = Effects::animations;
    holder->mBattleTimeNs = static_cast<std::int64_t>(board.mLevelTimeNs);
    Reanimation* advanced = nullptr;
    for (unsigned poolSlot = 0; poolSlot < holder->AllocationEnd(); ++poolSlot)
    {
        if (!holder->IsAllocated(poolSlot))
            continue;
        advanced = &(*holder)[poolSlot];
        if (advanced->mLoopType == ReanimLoopType::REANIM_LOOP && !holder->IsIndependent(*advanced))
        {
            advanced->ApplyRate(13.3072289f);
            break;
        }
    }
    // Explicit forward, reverse and paused probes exercise real absolute-clock
    // records; the visual probe also crosses a session clock rebase on reload.
    Reanimation* visualProbe = nullptr;
    for (float rate : {13.3072289f, -6.65361445f, 0.0f})
    {
        auto* probe = Effects::NewReanimationPtr(0, 0, BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_WALLNUT, Effects::animations->mBattleTimeNs);
        probe->ChangeLoopType(ReanimLoopType::REANIM_LOOP);
        probe->ApplyRate(rate);
        probe->SeekRatio(0.3372819f);
        if (!visualProbe)
        {
            visualProbe = probe;
            { holder->InsertIndependent(Effects::ReanimationGetID(visualProbe)); visualProbe->RebaseTime(holder->mVisualTimeNs); }
        }
        if (rate == 0)
            { holder->InsertIndependent(Effects::ReanimationGetID(probe)); probe->RebaseTime(holder->mVisualTimeNs); }
    }
    board.mLevelTimeNs += 123'456'789;
    holder->mBattleTimeNs = static_cast<std::int64_t>(board.mLevelTimeNs);
    holder->mVisualTimeNs += 123'456'789;
    advanced = nullptr;
    for (unsigned poolSlot = 0; poolSlot < holder->AllocationEnd(); ++poolSlot)
    {
        if (!holder->IsAllocated(poolSlot))
            continue;
        advanced = &(*holder)[poolSlot];
        advanced->UpdateAt(!holder->IsIndependent(*advanced)
            ? holder->mBattleTimeNs : holder->mVisualTimeNs, Sexy::gUpdateIntervalNs);
    }
    particle = nullptr;
    if (particles.mClusters.Size())
    {
        particle = &particles.mClusters[*AllocatedSlots(particles.mClusters).begin()];
        particle->mRandomState = 0x173ABC29U;
    }
    Plant* coordinateProbe = nullptr;
    for (unsigned slot = 0; slot < BoardState::plants.AllocationEnd(); ++slot)
    {
        if (!BoardState::plants.IsAllocated(slot))
            continue;
        coordinateProbe = &BoardState::plants[slot];
        break;
    }
    if (coordinateProbe)
    {
        coordinateProbe->mX = 123.456789f;
        coordinateProbe->mY = -0.000123456789f;
        if (coordinateProbe->IsBowlingNut())
        {
            coordinateProbe->Ability().mBowling.mRootOriginX = 123.456789012345;
            coordinateProbe->Ability().mBowling.mRootScale = 1.3372819f;
        }
        const auto now = static_cast<std::int64_t>(board.mLevelTimeNs);
        coordinateProbe->NextLaunchTimeNs() = now + 217'123'456;
        coordinateProbe->LaunchWindowStartNs() = now - 4'567'888;
        if (Plant::MagnetItemCount(coordinateProbe->mSeedType)) coordinateProbe->Ability().mMagnet.startTimeNs = now - 400'123'457;
        coordinateProbe->Ability().mWakeUpEndTimeNs = now + 12'345'679;
    }
    // Keep a real pool object with nonzero velocity-segment state so the
    // production writer/reader checks its double origin and integer clock too.
    auto* motionProbe = BoardState::zombies.Find(BoardState::zombies.Alloc());
    motionProbe->Visuals().mZombieType = ZombieType::ZOMBIE_NORMAL;
    motionProbe->Visuals().mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;
    motionProbe->mRow = 2;
    motionProbe->Visuals().mX = 432.123456f;
    motionProbe->Visuals().mY = 251.987654f;
    motionProbe->Visuals().mScaleZombie = 1.3372819f;
    motionProbe->mRootOriginX = -0.000123456789;
    motionProbe->mBirthTimeNs = static_cast<std::int64_t>(board.mLevelTimeNs)-987'654'321;
    motionProbe->Visuals().mShotFlashEndTimeNs = static_cast<std::int64_t>(board.mLevelTimeNs)+123'456'789;
    // The shield clocks must survive even when the owner has no animation.
    motionProbe->Visuals().shield = {6'123'456'789, 5'987'654'321};
    motionProbe->Visuals().mChilledEndTimeNs = static_cast<std::int64_t>(board.mLevelTimeNs)+456'789'123;
    AdvanceVelocity(motionProbe->Visuals().mX, -0.123456789f, 123'456'789, static_cast<std::int64_t>(board.mLevelTimeNs), motionProbe->mVelocityX);
    AdvanceVelocity(motionProbe->Visuals().mY, 0.000123456789f, 987'654'321, static_cast<std::int64_t>(board.mLevelTimeNs), motionProbe->mVelocityY);
    // A separate live root walker exercises nonzero v4 root-cycle state. Keep
    // the existing linear probe above: these are independent persistence paths.
    auto* rootProbe = BoardState::zombies.Find(BoardState::zombies.Alloc());
    rootProbe->Visuals().mZombieType = ZombieType::ZOMBIE_NORMAL;
    rootProbe->Visuals().mZombiePhase = ZombiePhase::PHASE_ZOMBIE_NORMAL;
    rootProbe->Visuals().mZombieHeight = ZombieHeight::HEIGHT_ZOMBIE_NORMAL;
    rootProbe->Visuals().mFromWave = 0;
    rootProbe->mRow = 2;
    rootProbe->Visuals().mX = 712.349243f;
    rootProbe->Visuals().mY = 251.125f;
    rootProbe->Visuals().mScaleZombie = 1.3372819f;
    const auto rootSlot = BoardState::zombies.IndexOf(rootProbe);
    auto* rootAnimation = Effects::animations->CreateBody(ReanimationHolder::ZombieSlot(rootSlot), 0,
        BoardDrawPlacement::BeforeBackdrop(), ReanimationType::REANIM_ZOMBIE, Effects::animations->mBattleTimeNs);
    rootAnimation->PlayReanim(ReanimActions::ZombieBody::anim_walk(rootAnimation->mReanimationType), ReanimLoopType::REANIM_LOOP, 0ms, 13.3072289f);
    Require(rootAnimation->mPeriodNs > 2'000'003 && rootAnimation->mFramePeriodNs > 5'123'457,
        "Root save probe clip cannot straddle one cycle boundary with a small step");
    rootAnimation->Seek(rootAnimation->mPeriodNs - 2'000'003, rootAnimation->mPeriodNs);
    rootProbe->mRootBindingGeneration = 0;
    const float rootSignedScale = -rootProbe->Visuals().mScaleZombie;
    rootProbe->Visuals().mX = CheckedPosition(rootProbe->RootPosition(*rootAnimation, rootSignedScale));
    const double initialRootBase = rootProbe->mRootOriginX;
    // Exercise actual frame wrapping before saving: completed displacement is
    // retained by the reanimation, while the actor keeps a fixed world intercept.
    const auto rootClockBefore = holder->mBattleTimeNs;
    const auto rootAdvance = rootAnimation->mPeriodNs * 3;
    for (std::int64_t elapsed = rootAnimation->mFramePeriodNs; elapsed <= rootAdvance;
         elapsed += rootAnimation->mFramePeriodNs)
    {
        holder->mBattleTimeNs = ReanimClock::Add(rootClockBefore, elapsed);
        rootAnimation->UpdateAt(holder->mBattleTimeNs, Sexy::gUpdateIntervalNs);
        rootProbe->Visuals().mX = CheckedPosition(rootProbe->RootPosition(*rootAnimation, rootSignedScale));
    }
    rootAnimation->mStartTimeNs = ReanimClock::Subtract(rootAnimation->mStartTimeNs, rootAdvance);
    holder->mBattleTimeNs = rootClockBefore;
    Require(rootAnimation->mRootDisplacement != 0 &&
        rootProbe->mRootBindingGeneration == rootAnimation->mPlaybackGeneration &&
        rootProbe->mRootOriginX == initialRootBase,
        "Root save probe did not settle nonzero displacement with a fixed actor intercept");
    const auto rootProbeId = BoardState::zombies.IDOf(rootProbe);
    // Real live shots exercise both timestamp anchors and the original float
    // trajectory parameters, rather than merely roundtripping an empty pool.
    std::vector<unsigned int> projectileProbeIds;
    for (auto type : {ProjectileType::PROJECTILE_PEA, ProjectileType::PROJECTILE_KERNEL})
    {
        int x = 121, y = 151, row = 1;
        auto placement = BoardDrawPlacement::BeforeBackdrop();
        const auto slot = BoardState::projectiles.Alloc(x, y, placement, row, type);
        Require(slot != BoardState::projectiles.InvalidID, "Projectile probe allocation failed");
        auto* shot = &BoardState::projectiles[slot];
        const auto now = static_cast<std::int64_t>(board.mLevelTimeNs);
        shot->mCreationTimeNs = now - 217'123'456;
        shot->mRotationSpeed = 0.013372819f;
        shot->mVelX = 2.7137289f;
        shot->mVelY = 0.031372819f;
        if (type == ProjectileType::PROJECTILE_KERNEL)
        {
            shot->mMotionType = ProjectileMotion::MOTION_LOBBED;
            shot->mVelZ = -7.13372819f;
            shot->mAccZ = 0.115f;
        }
        shot->mDamageRangeFlags = 1 << int(DamageRangeFlags::DAMAGES_GROUND);
        Require(!shot->UpdateMotion(board.StageHasRoof()), "Projectile save probe unexpectedly impacted during setup");
        projectileProbeIds.push_back(slot);
    }
    const auto projectileState = [](const Projectile& shot) {
        const auto bits = [](float value) { return std::int64_t(std::bit_cast<std::uint32_t>(value)); };
        return std::vector<std::int64_t>{
            shot.mCreationTimeNs,
            bits(shot.mPosX), bits(shot.mPosY), bits(shot.mPosZ),
            bits(shot.mVelX), bits(shot.mVelY), bits(shot.mVelZ), bits(shot.mAccZ),
            bits(shot.mRotation), bits(shot.mRotationSpeed), bits(shot.mShadowY),
            bits(shot.mX), bits(shot.mY), shot.mRow};
    };
    // A real rooted definition keeps this probe saveable by the normal loader.
    // The ordinary discrete state must survive save/load and continue identically.
    TodParticle* linearParticle=nullptr;
    for (int effect=0;effect<GeneratedDefinitions::ActiveParticleCount && !linearParticle;++effect)
    {
        auto& definition=GeneratedDefinitions::Particles[effect];
        if (!definition.mEmitterDefCount || definition.mEmitterDefs[0].mParticleFields.count ||
            definition.mEmitterDefs[0].mParticleSpinSpeed.mCountNodes>1)
            continue;
        auto* system=Effects::particles->FindCluster(Effects::particles->AllocParticleCluster(
            100,200,BoardDrawPlacement::BeforeBackdrop(),static_cast<ParticleEffect>(effect), static_cast<std::int64_t>(board.mLevelTimeNs)));
        Require(system && system->EmitterRosterCount(),"Cannot allocate linear particle save probe");
        auto* emitter=system->EmitterRosterEmitterAt(0);
        emitter->mSystemDurationNs=60'000'000'000;
        linearParticle=emitter->SpawnParticle(0,1,static_cast<std::int64_t>(board.mLevelTimeNs));
        Require(linearParticle!=nullptr,"Cannot spawn linear particle save probe");
        auto* hole = emitter->SpawnParticle(0, 1, board.mLevelTimeNs);
        auto* survivor = emitter->SpawnParticle(0, 1, board.mLevelTimeNs);
        Require(hole && survivor, "Cannot create particle hole probe");
        survivor->mParticleDurationNs = 60'000'000'000;
        emitter->DeleteParticle(hole);
        linearParticle->mParticleDurationNs=60'000'000'000;
        linearParticle->mPosition = {1'048'576.f,-1'048'576.f};
        linearParticle->mVelocity={.125f,-.125f};
        linearParticle->mSpinPosition = 1'048'576.f;
        linearParticle->mSpinVelocity=.125f;
        const auto ownerNow = static_cast<std::int64_t>(board.mLevelTimeNs);
        Require(!system->Update(16'000'000, ownerNow + 16'000'000, ownerNow), "Save probe expired unexpectedly");
        system->RebaseClock(ownerNow + 16'000'000, ownerNow);
        Require(ParticleLifeAgeAt(ownerNow, linearParticle->mBirthTimeNs, linearParticle->mParticleDurationNs)==16'000'000,
            "Particle save probe did not advance its lifetime");
    }
    Require(linearParticle!=nullptr,"No field-free production particle definition for save probe");
    TodParticle* accelerationParticle=nullptr;
    for (int effect=0;effect<GeneratedDefinitions::ActiveParticleCount && !accelerationParticle;++effect)
    {
        auto& definition=GeneratedDefinitions::Particles[effect];
        if (!definition.mEmitterDefCount) continue;
        const auto& fields=definition.mEmitterDefs[0].mParticleFields;
        if (!fields.count) continue;
        bool constant=true;
        for (int i=0;i<fields.count;++i)
            constant &= fields.Fields[i].mFieldType==FIELD_ACCELERATION &&
                fields.Fields[i].mX.mCountNodes<=1 && fields.Fields[i].mY.mCountNodes<=1;
        if (!constant) continue;
        auto* system=Effects::particles->FindCluster(Effects::particles->AllocParticleCluster(
            100,200,BoardDrawPlacement::BeforeBackdrop(),static_cast<ParticleEffect>(effect), static_cast<std::int64_t>(board.mLevelTimeNs)));
        Require(system && system->EmitterRosterCount(),"Cannot allocate acceleration save probe");
        auto* emitter=system->EmitterRosterEmitterAt(0);
        emitter->mSystemDurationNs=60'000'000'000;
        accelerationParticle=emitter->SpawnParticle(0,1,static_cast<std::int64_t>(board.mLevelTimeNs));
        Require(accelerationParticle!=nullptr,"Cannot spawn acceleration save probe");
        accelerationParticle->mParticleDurationNs=60'000'000'000;
        accelerationParticle->mPosition = {1'048'576.f,-1'048'576.f};
        accelerationParticle->mVelocity={.125f,-.25f};
        const auto ownerNow = static_cast<std::int64_t>(board.mLevelTimeNs);
        Require(!system->Update(16'000'003, ownerNow + 16'000'003, ownerNow), "Save probe expired unexpectedly");
        system->RebaseClock(ownerNow + 16'000'003, ownerNow);
        Require(ParticleLifeAgeAt(ownerNow, accelerationParticle->mBirthTimeNs, accelerationParticle->mParticleDurationNs)==16'000'003,
            "Acceleration save probe did not advance its lifetime");
    }
    Require(accelerationParticle!=nullptr,"No constant acceleration production definition for save probe");
    int positionType=-1;
    for (int effect=0;effect<GeneratedDefinitions::ActiveParticleCount;++effect)
    {
        const auto& definition=GeneratedDefinitions::Particles[effect];
        if (positionType>=0 && definition.mEmitterDefCount>=GeneratedDefinitions::Particles[positionType].mEmitterDefCount)
            continue;
        for (int emitter=0;emitter<definition.mEmitterDefCount;++emitter)
            if (definition.mEmitterDefs[emitter].mSystemFields.count)
            {
                positionType=effect;
                break;
            }
    }
    Require(positionType>=0,"No production system-position definition for save probe");
    auto* positionSystem=Effects::particles->FindCluster(Effects::particles->AllocParticleCluster(
        100,200,BoardDrawPlacement::BeforeBackdrop(),static_cast<ParticleEffect>(positionType), static_cast<std::int64_t>(board.mLevelTimeNs)));
    Require(positionSystem!=nullptr,"Cannot allocate system-position save probe");
    bool positionBound=false;
    for (int i=0;i<positionSystem->EmitterRosterCount();++i)
    {
        auto* emitter=positionSystem->EmitterRosterEmitterAt(i);
        if (!emitter->EmitterDefinition()->mSystemFields.count) continue;
        emitter->mSystemDurationNs=60'000'000'000;
        const auto ownerNow = static_cast<std::int64_t>(board.mLevelTimeNs);
        Require(!positionSystem->Update(16'000'000, ownerNow + 16'000'000, ownerNow),
            "System-position probe expired early");
        positionSystem->RebaseClock(ownerNow + 16'000'000, ownerNow);
        Require(emitter->mSystemPositionBound==1 &&
            std::isfinite(emitter->mSystemPositionOriginX) && std::isfinite(emitter->mSystemPositionOriginY),
            "System-position save probe did not retain its previous curve sample");
        positionBound=true;
        break;
    }
    Require(positionBound,"System-position save probe had no live emitter");
    // Both an expired physical leader and a gap between live slots must survive reload.
    const auto checkEmitterChain = [&](ParticleEffect effect, std::int64_t age, int head, int next) {
        const auto now = static_cast<std::int64_t>(board.mLevelTimeNs);
        const auto id = particles.AllocParticleCluster(100, 200, BoardDrawPlacement::BeforeBackdrop(), effect, now - age);
        auto* group = particles.FindCluster(id);
        Require(group && !group->Update(age, now, now - age) && group->EmitterRosterCount() &&
            group->EmitterRosterEmitterAt(0)->mLocalSlot == head, "Unexpected live emitter head");
        auto* second = group->EmitterRosterEmitterAt(1);
        Require(second ? second->mLocalSlot == next : next == 2, "Unexpected live emitter successor");
    };
    checkEmitterChain(PARTICLE_ICE_TRAP, 300'000'000, 1, 2);
    checkEmitterChain(PARTICLE_ZAMBONI_EXPLOSION, 800'000'000, 0, 5);
    {
        using namespace ParticleEmitters::SnowPeaTrail;
        const auto now = static_cast<std::int64_t>(board.mLevelTimeNs);
        constexpr std::int64_t elapsed = 30'000'000;
        const auto start = now - elapsed;
        const auto trail = particles.AllocParticleCluster(100, 200, BoardDrawPlacement::BeforeBackdrop(),
            PARTICLE_SNOWPEA_TRAIL, start);
        auto* group = particles.FindCluster(trail);
        auto* source = group ? group->FindEmitter(unnamed.slot) : nullptr;
        Require(source && source->SpawnParticle(0, 1, start), "Cannot create snow trail fade probe");
        const auto slot = source->mParticleFirst;
        group->FadeEmitterTo(unnamed.slot, fadeout.definition, start);
        Require(!group->Update(elapsed, now, start) &&
            std::get<ParticleLinks>(particles.mParticles[slot]).fadeTarget != NO_PARTICLE_SLOT,
            "Snow trail fade probe did not pair its particles");
    }
    particleAppearances.clear();
    particle=nullptr;
    for (const auto poolSlot : AllocatedSlots(particles.mClusters))
    {
        particle = &particles.mClusters[poolSlot];
        particleAppearances.emplace_back(static_cast<int>(particle->mEffectType),particle->mVariant);
    }
    variants=static_cast<unsigned>(particleAppearances.size());
    // The fixture owns its synthetic continuation clocks, just as a real
    // component supplies time to particles. No processed timestamp lives in a system.
    std::vector<std::int64_t> particleTimes;
    const auto resetParticleTimes = [&] {
        particleTimes.assign(PARTICLE_CLUSTER_CAPACITY, static_cast<std::int64_t>(board.mLevelTimeNs));
        Reanimation* animation = nullptr;
        for (unsigned poolSlot = 0; poolSlot < holder->AllocationEnd(); ++poolSlot)
        {
            if (!holder->IsAllocated(poolSlot))
                continue;
            animation = &(*holder)[poolSlot];
            for (unsigned i = 0; i < animation->mTrackLimit; ++i)
            {
                auto* track = animation->FindTrack(i);
                if (!track) continue;
                const auto* list = track->mAttachments.Get();
                if (!list) continue;
                for (unsigned n = 0; n < list->top; ++n)
                    if (list->Values()[n] & AttachmentHandle::Particle)
                        particleTimes[AttachmentHandle::ParticleSlot(list->Values()[n])] = animation->mStartTimeNs + animation->mFrameAgeNs;
            }
        }
    };
    resetParticleTimes();
    const auto exactSnapshot = [&] {
        std::vector<std::int64_t> state;
        const auto append = [&](auto... values) {
            const auto bits = [](auto value) -> std::int64_t {
                using T = decltype(value);
                if constexpr (std::is_same_v<T, float>)
                    return std::bit_cast<std::uint32_t>(value);
                else if constexpr (std::is_same_v<T, double>)
                    return std::bit_cast<std::int64_t>(value);
                else return static_cast<std::int64_t>(value);
            };
            (state.push_back(bits(values)), ...);
        };
        Reanimation* animation = nullptr;
        for (const unsigned poolSlot : AllocatedSlots(*Effects::animations))
        {
            animation = &(*Effects::animations)[poolSlot];
            const auto position = animation->SamplePlayback();
            const auto independent = holder->IsIndependent(*animation);
            const auto now = animation->mStartTimeNs + animation->mFrameAgeNs;
            // Absolute timestamps can change between sessions. Preserve the
            // pose relative to its last supplied timestamp, even if its owner's
            // current clock has advanced without updating this animation.
            append(independent,
                animation->mStartTimeNs - now,
                animation->mCurrentFrame, animation->mFramePeriodNs, animation->mPeriodNs,
                animation->mCycleCrossings, std::bit_cast<std::uint32_t>(animation->mAnimRate),
                position.phaseNs, position.cycles,
                animation->mLastFrameNs, std::bit_cast<std::int64_t>(animation->mRootDisplacement), animation->mHasLastFrame,
                animation->mPlaybackGeneration);
        }
        Plant* plant = nullptr;
        for (unsigned poolSlot = 0; poolSlot < BoardState::plants.AllocationEnd(); ++poolSlot)
        {
            if (!BoardState::plants.IsAllocated(poolSlot))
                continue;
            plant = &BoardState::plants[poolSlot];
            const auto bowling = plant->IsBowlingNut() ? plant->Ability().mBowling : Plant::BowlingState{};
            append(plant->mX, plant->mY, bowling.mRootOriginX,
                bowling.mRootBindingGeneration, bowling.mRootScale, bowling.arrivalTimeNs,
                plant->NextLaunchTimeNs(),
                plant->LaunchWindowStartNs(),
                ReanimClock::Subtract(static_cast<std::int64_t>(board.mLevelTimeNs),Plant::MagnetItemCount(plant->mSeedType) ? plant->Ability().mMagnet.startTimeNs : 0),
                plant->Ability().mWakeUpEndTimeNs==0?0:std::max<std::int64_t>(0,ReanimClock::Subtract(plant->Ability().mWakeUpEndTimeNs,static_cast<std::int64_t>(board.mLevelTimeNs))));
        }
        Projectile* shot = nullptr;
        for (unsigned poolSlot = 0; poolSlot < BoardState::projectiles.AllocationEnd(); ++poolSlot)
        {
            if (!BoardState::projectiles.IsAllocated(poolSlot))
                continue;
            shot = &BoardState::projectiles[poolSlot];
            const auto fields = projectileState(*shot);
            state.insert(state.end(), fields.begin(), fields.end());
        }
        Zombie* zombie = nullptr;
        for (unsigned poolSlot = 0; poolSlot < BoardState::zombies.AllocationEnd(); ++poolSlot)
        {
            if (!BoardState::zombies.IsAllocated(poolSlot))
                continue;
            zombie = &BoardState::zombies[poolSlot];
            const auto& visual = zombie->Visuals();
            append(visual.shield.flashEndNs, visual.shield.recoilEndNs);
            append(visual.mX, visual.mY, zombie->mRootOriginX,
                zombie->mRootBindingGeneration, zombie->mRootScale,
                ReanimClock::Subtract(static_cast<std::int64_t>(board.mLevelTimeNs),zombie->mBirthTimeNs),
                zombie->Visuals().mShotFlashEndTimeNs==0?0:std::max<std::int64_t>(0,ReanimClock::Subtract(zombie->Visuals().mShotFlashEndTimeNs,static_cast<std::int64_t>(board.mLevelTimeNs))),
                zombie->Visuals().mChilledEndTimeNs==0?0:std::max<std::int64_t>(0,ReanimClock::Subtract(zombie->Visuals().mChilledEndTimeNs,static_cast<std::int64_t>(board.mLevelTimeNs))));
            for (const auto* motion : {&zombie->mVelocityX, &zombie->mVelocityY, &zombie->mAltitudeMotion})
            {
                // Unbound origins have no local age. Flat-tire X uses the same
                // field as an explicitly persisted absolute speed-ramp anchor.
                const auto temporalState = !motion->bound ? 0 :
                    zombie->HasFlatTires() && motion == &zombie->mVelocityX ? motion->startTimeNs :
                    ReanimClock::Subtract(static_cast<std::int64_t>(board.mLevelTimeNs), motion->startTimeNs);
                append(motion->origin, temporalState, motion->rate, motion->bound);
            }
        }
        TodParticleCluster* system = nullptr;
        for (const auto poolSlot : AllocatedSlots(particles.mClusters))
        {
            system = &particles.mClusters[poolSlot];
            append(system->mRandomState, system->mEmitterCount);
            for (int e = 0; e < system->EmitterRosterCount(); ++e)
            {
                auto* emitter = system->EmitterRosterEmitterAt(e);
                append(emitter->mLocalSlot, emitter->mParticleFirst,
                    ParticleLifeAgeAt(particleTimes[system->mSlot], emitter->mBirthTimeNs, emitter->mSystemDurationNs),
                    emitter->mCrossFadeEndTimeNs == 0 ? 0 : std::max<std::int64_t>(0,ReanimClock::Subtract(emitter->mCrossFadeEndTimeNs,particleTimes[system->mSlot])),
                    emitter->mSpawnRemainder,
                    emitter->mSystemPositionOriginX, emitter->mSystemPositionOriginY,
                    emitter->mSystemPositionBound);
                for (int p = 0; p < emitter->ParticleRosterCount(); ++p)
                {
                    auto* item = emitter->ParticleRosterParticleAt(p);
                    append(ParticleLifeAgeAt(particleTimes[system->mSlot], item->mBirthTimeNs, item->mParticleDurationNs),
                        ReanimClock::Subtract(particleTimes[system->mSlot], item->mAnimationBirthTimeNs), item->mAnimationSampleIntegral, item->mRandomSeed,
                        item->mPosition.x, item->mPosition.y,
                        item->mVelocity.x, item->mVelocity.y,
                        item->mSpinPosition, item->mSpinVelocity);
                }
            }
        }
        return state;
    };
    board.mEffectTimeNs = 9'876'543'210;
    // Saving must preserve the last processed pose, including paused probes,
    // while the manager's visual clock advances without sampling animations.
    holder->mVisualTimeNs = ReanimClock::Add(holder->mVisualTimeNs, 9'123'456'789);
    const auto exactBefore = exactSnapshot();
    const auto beforeSave = appearanceSnapshot();
    const auto nondefault = std::count_if(beforeSave.begin(), beforeSave.end(),
        [](const auto& entry) { return entry.second != 0; });
    const auto& plants = BoardState::plants;
    const auto plantIDs = [&] {
        std::vector<unsigned> ids;
        for (unsigned slot = 0; slot < plants.AllocationEnd(); ++slot)
            ids.push_back(plants.PackedID(slot));
        return ids;
    };
    const auto savedPlants = plantIDs();
    const auto clusterOrder = [&] {
        std::vector<ParticleClusterID> ids;
        for (auto slot : particles.BoardDrawSlots())
            ids.push_back(particles.mClusters[slot].ID());
        return ids;
    };
    const auto savedOrder = clusterOrder();
    const auto particleRuns = [&] {
        auto& pool = particles.mParticles;
        std::vector<unsigned> ends{pool.AllocationEnd(), pool.Size()};
        for (unsigned slot = 0; slot < pool.AllocationEnd(); ++slot)
        {
            if (pool.IsAllocated(slot))
            {
                ends.push_back(slot);
                const auto& links = std::get<ParticleLinks>(pool[slot]);
                ends.insert(ends.end(), {links.previous, links.next, links.fadeSource, links.fadeTarget});
            }
        }
        return ends;
    };
    const auto savedRuns = particleRuns();
    Require(particles.mParticles.Size() > 1,
        "Save probe must include multiple particles");
    const std::string roundtrip = std::string(save) + ".runtime-roundtrip.dat64";
    Require(LawnSaveGame(&board, roundtrip), "Production v4 save writer failed");
    std::ifstream saved(roundtrip, std::ios::binary);
    const std::vector<std::uint8_t> savedBytes{
        std::istreambuf_iterator<char>(saved), std::istreambuf_iterator<char>()};
    Require(LevelSaveFormat::IsCurrentDat64Header(savedBytes), "Production writer did not emit the current format");
    saved.close();
    const auto continueParticles = [&] {
        particles.ForEachCluster([&](TodParticleCluster& system) {
            auto& now = particleTimes[system.mSlot];
            const auto previous = now;
            now += 17'123'457;
            if (system.Update(17'123'457, now, previous))
                particles.FreeParticleCluster(system.ID());
        });
        return exactSnapshot();
    };
    const auto continuedParticleState = continueParticles();
    // Advance only this root walker. The temporary shared time is restored on
    // both success and failure; particle/projectile continuation uses its own
    // unchanged clock setup. Resolve pool IDs anew so reload cannot reuse stale pointers.
    const auto continueRoot = [&] {
        auto* zombie = BoardState::zombies.Find(rootProbeId);
        Require(zombie != nullptr, "Root continuation lost its live pool object");
        auto* animation = Effects::ReanimationTryToGet(zombie->BodyReanimID());
        Require(animation && BoardState::zombies.bodies.IsAllocated(rootSlot) &&
            animation == &BoardState::zombies.bodies[rootSlot], "Root continuation lost its same-slot body");
        const auto previousTime = holder->mBattleTimeNs;
        const auto nextTime = ReanimClock::Add(previousTime, 5'123'457);
        const double previousBase = zombie->mRootOriginX;
        const double previousDisplacement = animation->mRootDisplacement;
        holder->mBattleTimeNs = nextTime;
        try
        {
            // Actor updates explicitly prepare their animation timestamp before
            // sampling root motion; advancing the holder alone cannot sample it.
            animation->PrepareTimeAt(nextTime);
            const double beforeConsume = zombie->RootPosition(*animation, -zombie->Visuals().mScaleZombie);
            Require(zombie->RootPosition(*animation, -zombie->Visuals().mScaleZombie) == beforeConsume,
                "Repeated root sampling changed position before consuming the frame");
            animation->UpdateAt(nextTime, Sexy::gUpdateIntervalNs);
            const double afterConsume = zombie->RootPosition(*animation, -zombie->Visuals().mScaleZombie);
            Require(afterConsume == beforeConsume &&
                zombie->RootPosition(*animation, -zombie->Visuals().mScaleZombie) == afterConsume,
                "Root position changed across consuming the same timestamp");
            zombie->Visuals().mX = CheckedPosition(afterConsume);
            const auto frame = animation->SampleFrameAt(nextTime);
            Require(animation->mCycleCrossings == 1 && animation->mCurrentFrame == 0 &&
                animation->mRootDisplacement != previousDisplacement &&
                zombie->mRootOriginX == previousBase,
                "Root continuation did not settle one wrap while retaining the actor intercept");
            const std::array<std::int64_t, 8> result{
                std::int64_t(std::bit_cast<std::uint32_t>(zombie->Visuals().mX)),
                std::bit_cast<std::int64_t>(zombie->mRootOriginX),
                animation->mCycleCrossings,
                std::bit_cast<std::int64_t>(animation->mRootDisplacement),
                animation->mCurrentFrame, frame.frame, frame.ageNs, frame.cycles};
            holder->mBattleTimeNs = previousTime;
            return result;
        }
        catch (...)
        {
            holder->mBattleTimeNs = previousTime;
            throw;
        }
    };
    const auto continuedRootState = continueRoot();
    // Sample a future point on independent copies. Reloaded live objects must
    // reach the identical float results, including rotation and roof/shadow
    // correction, from the saved absolute time anchors.
    constexpr std::int64_t continuationNs = 23'456'789;
    const auto savedBoardTime = board.mLevelTimeNs;
    const auto savedInterval = Sexy::gUpdateIntervalNs;
    const auto savedTicks = Sexy::gUpdateTicks;
    std::vector<std::vector<std::int64_t>> continuedProjectiles;
    board.mLevelTimeNs += continuationNs;
    Sexy::gUpdateIntervalNs = continuationNs;
    Sexy::gUpdateTicks = double(continuationNs) / 10'000'000;
    for (const auto id : projectileProbeIds)
    {
        Projectile shot = BoardState::projectiles[id];
        shot.mAttachments = {};
        Require(!shot.UpdateMotion(board.StageHasRoof()), "Projectile continuation probe unexpectedly impacted");
        continuedProjectiles.push_back(projectileState(shot));
    }
    board.mLevelTimeNs = savedBoardTime;
    Sexy::gUpdateIntervalNs = savedInterval;
    Sexy::gUpdateTicks = savedTicks;
    holder->mVisualTimeNs += 17'123'456'789;
    Require(LawnLoadGame(&board, roundtrip), "Production v4 roundtrip reload failed");
    Require(board.mLevelTimeNs == savedBoardTime &&
        board.mEffectTimeNs == 9'876'543'210,
        "Raw level-clock load overwrote its adjacent effect counter with a removed previous sample");
    resetParticleTimes();
    Require(plantIDs() == savedPlants, "Plant IDs or sparse slots changed after reload");
    Require(clusterOrder() == savedOrder, "Reload changed particle head IDs or draw order");
    Require(particleRuns() == savedRuns, "Reload changed particle links or pool occupancy");
    Require(exactSnapshot() == exactBefore, "Native v4 reload changed exact time, motion or random state");
    if (coordinateProbe)
    {
        Plant* restoredProbe = nullptr;
        for (unsigned slot = 0; slot < BoardState::plants.AllocationEnd(); ++slot)
        {
            if (!BoardState::plants.IsAllocated(slot))
                continue;
            restoredProbe = &BoardState::plants[slot];
            break;
        }
        Require(restoredProbe && restoredProbe &&
            restoredProbe->NextLaunchTimeNs() -
                static_cast<std::int64_t>(board.mLevelTimeNs) == 217'123'456,
            "Native reload rounded the exact future launch deadline through legacy ticks");
    }
    Require(appearanceSnapshot() == beforeSave, "Reanimation appearance changed through native save/reload");
    std::vector<std::pair<int, std::uint32_t>> particlesAfterReload;
    particle = nullptr;
    for (const auto poolSlot : AllocatedSlots(Effects::particles->mClusters))
    {
        particle = &Effects::particles->mClusters[poolSlot];
        particlesAfterReload.emplace_back(static_cast<int>(particle->mEffectType), particle->mVariant);
    }
    Require(particlesAfterReload == particleAppearances,
        "Particle base/appearance changed through native save/reload");
    const auto reloadedParticleState = continueParticles();
    if (reloadedParticleState != continuedParticleState)
    {
        std::fprintf(stderr, "Particle continuation sizes: %zu / %zu\n", continuedParticleState.size(), reloadedParticleState.size());
        for (std::size_t i = 0, printed = 0; i < std::min(continuedParticleState.size(), reloadedParticleState.size()) && printed < 12; ++i)
            if (continuedParticleState[i] != reloadedParticleState[i])
            {
                std::fprintf(stderr, "Continuation mismatch [%zu]: %lld / %lld\n", i,
                    static_cast<long long>(continuedParticleState[i]), static_cast<long long>(reloadedParticleState[i]));
                ++printed;
            }
    }
    Require(reloadedParticleState == continuedParticleState,
        "Native reload changed the continued variable-step particle state");
    Require(continueRoot() == continuedRootState,
        "Native v4 reload changed root position/base/cycle/coefficient or cached-frame continuation");
    board.mLevelTimeNs += continuationNs;
    holder->mBattleTimeNs = static_cast<std::int64_t>(board.mLevelTimeNs);
    Sexy::gUpdateIntervalNs = continuationNs;
    Sexy::gUpdateTicks = double(continuationNs) / 10'000'000;
    for (std::size_t i = 0; i < projectileProbeIds.size(); ++i)
    {
        Require(BoardState::projectiles.IsAllocated(projectileProbeIds[i]), "Projectile probe missing on reload");
        const auto slot = projectileProbeIds[i];
        auto& shot = BoardState::projectiles[slot];
        shot.UpdateMotion(board.StageHasRoof());
        Require(projectileState(shot) == continuedProjectiles[i],
            "Native reload changed the continued projectile trajectory");
    }
    Sexy::gUpdateIntervalNs = savedInterval;
    Sexy::gUpdateTicks = savedTicks;
    // A raw owner slot, a checked target ID and an animation handle use
    // different encodings. Exercise the last page without filling the gaps.
    constexpr auto lastZombie = ZOMBIE_POOL_CAPACITY - 1u;
    constexpr auto lastShot = PROJECTILE_POOL_CAPACITY - 1;
    constexpr auto lastPickup = PICKUP_POOL_CAPACITY - 1;
    auto& zombies = BoardState::zombies;
    auto& shots = BoardState::projectiles;
    auto& pickups = BoardState::pickups;
    const auto targetID = static_cast<ZombieID>(zombies.RestoreAt(lastZombie));
    Require(zombies.SlotOf(targetID) == lastZombie && zombies.Find(targetID), "Missing high zombie");
    auto& target = zombies[lastZombie];
    target.Visuals().mZombieType = ZOMBIE_NORMAL;
    target.mRow = 0;
    target.Visuals().mFromWave = 0;
    holder->CreateBody(ReanimationHolder::ZombieSlot(lastZombie), 0, BoardDrawPlacement::BeforeBackdrop(),
        REANIM_ZOMBIE, holder->mBattleTimeNs);
    Require(shots.RestoreAt(lastShot) == lastShot && pickups.RestoreAt(lastPickup) == lastPickup, "High owner slot unavailable");
    // RestoreAt reserves storage; a real load would also populate the trajectory and flags.
    shots[lastShot].ProjectileInitialize(121, 151, BoardDrawPlacement::BeforeBackdrop(),
        0, PROJECTILE_PEA, board.mLevelTimeNs);
    shots[lastShot].mMotionType = MOTION_HOMING;
    shots[lastShot].mTargetZombieID = targetID;
    shots[lastShot].mRotation = 1.25f;
    pickups[lastPickup].PickupInitialize(&board, 200, 200, PICKUP_SUN, PICKUP_MOTION_TOSS, board.mLevelTimeNs, lastPickup);
    constexpr unsigned cardSlot = 1u << 16;
    Require(pickups.RestoreAt(cardSlot) == cardSlot, "Cannot restore wide pickup ID");
    auto& card = pickups[cardSlot];
    card.PickupInitialize(&board, 200, 200, PICKUP_USABLE_SEED_PACKET, PICKUP_MOTION_TOSS,
        board.mLevelTimeNs, cardSlot);
    card.mCard.seed = SEED_PEASHOOTER;
    card.mIsBeingCollected = true;
    board.mCursorObject->mCursorType = CURSOR_TYPE_PLANT_FROM_PICKUP;
    board.mCursorObject->mPickupID = static_cast<PickupID>(cardSlot);
    const auto paged = std::string(save) + ".paged.dat64";
    Require(LawnSaveGame(&board, paged) && LawnLoadGame(&board, paged), "Sparse last-page save roundtrip failed");
    Require(board.mCursorObject->mPickupID == cardSlot && pickups[cardSlot].mIsBeingCollected &&
        pickups[cardSlot].mCard.seed == SEED_PEASHOOTER, "Held card aliased a lower pickup slot");
    Require(zombies.Find(targetID) == &zombies[lastZombie] && shots[lastShot].mTargetZombieID == targetID &&
        shots[lastShot].mRotation == 1.25f && zombies[lastZombie].BodyReanim() == holder->Find(ReanimationHolder::ZombieSlot(lastZombie)) &&
        zombies[lastZombie].BodyReanim() && pickups.bodies.IsAllocated(lastPickup) &&
        holder->Find(ReanimationHolder::PickupSlot(lastPickup)) == &pickups.bodies[lastPickup],
        "Cross-page actor, homing target or body lost on reload");
    std::cout << "PASS sparse last-page owners, animation handles and homing target\n";
    std::cout << "PASS complete production current-save load and write/reload with resident resources: level="
        << board.mLevel << " particleClusters=" << variants << " zombies=" << BoardState::zombies.Size()
        << " plants=" << BoardState::plants.Size() << " reanimations=" << beforeSave.size()
        << " nondefaultAppearances=" << nondefault << " nondefaultParticleAppearances="
        << std::count_if(particleAppearances.begin(), particleAppearances.end(),
            [](const auto& entry) { return entry.second != 0; }) << '\n';
}
}
int main(int argc, char** argv)
{
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    AddVectoredExceptionHandler(1, SuppressFixtureCrashDialogs);
    try
    {
        Require(argc >= 2 && argc <= 5, "Pass a DAT64 test copy and optionally the resource package, game mode and rejection mode");
        std::unique_ptr<HiddenWindow> window;
        Lawn::Initialize();
        struct ReleaseSession { ~ReleaseSession() { Lawn::Release(); } } releaseSession;
        App::readFromRegistry = false;
        if (argc >= 3)
        {
            if (argc >= 4)
            {
                const int mode = std::stoi(argv[3]);
                Require(mode >= 0 && mode < GameMode::NUM_GAME_MODES, "Invalid fixture game mode");
                Lawn::gameMode = static_cast<GameMode>(mode);
            }
            window = std::make_unique<HiddenWindow>();
            if (argc == 5) Require(std::string(argv[4]) == "reject-variant", "Unknown fixture mode");
            LoadCurrentWithResources(*window, argv[1], argv[2], argc == 5);
            return 0;
        }
        // A supported old header must be classified before any Board or pool
        // is touched. No game resources, window, player profile or sound opens.
        try
        {
            LawnLoadGame(nullptr, argv[1]);
        }
        catch (const SaveGameUpgradeRequired& error)
        {
            const std::string message = error.what();
            Require(message.find("Incompatible level save") != std::string::npos,
                "Older save did not receive the incompatible format result");
            std::cout << "PASS production old-save rejection before Board access:\n" << message << '\n';
            return 0;
        }
        throw std::runtime_error("Older DAT64 input did not report SaveGameUpgradeRequired");
    }
    catch (const std::exception& error)
    {
        std::cerr << "FAIL save-upgrade fixture: " << error.what() << '\n';
        return 1;
    }
}
