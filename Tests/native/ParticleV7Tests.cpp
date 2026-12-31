#include "GameConstants.h"
#include "SexyAppBase.h"
#include "Sexy.TodLib/Reanimator.h"
#include "ReanimClock.h"
// Standalone production-runtime fixture. Link TodParticle.cpp, Definition.cpp
// and graphics/Color.cpp with function-section dead stripping. Only the global
// seed source, diagnostics and curve dispatch are substituted; all simulation,
// allocation, node interpolation, random scheduling and input sampling are real.
#include "Sexy.TodLib/Definition.h"
#include "Sexy.TodLib/EffectSystem.h"
#include "Sexy.TodLib/generated/GeneratedDefinitions.h"
#include "SexyAppFramework/graphics/RenderInterface.h"
#include "SexyAppFramework/graphics/Image.h"
#include "SexyAppFramework/imagelib/ImageLib.h"
#include "SexyAppFramework/misc/SexyMatrix.h"
#include <bit>
#include <cmath>
#include <cstdarg>
#include <iostream>
#include <stdexcept>

#ifdef PVZ_PARTICLE_POOL_ONLY
void UnlinkParticle(unsigned, unsigned)
{
    throw std::logic_error("Standalone particle fixture cannot own attachments");
}
#endif
#include <string>
#include <vector>
#include <unordered_map>

namespace
{
unsigned globalRandomCalls;
float Linear(double t, float a, float b) { return static_cast<float>(a + (b - a) * t); }
float Constant(double, float a, float) { return a; }
float UnsupportedCurve(double, float, float) { throw std::runtime_error("fixture contains unsupported curve"); }
void Require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}

void RequireExhausted(auto allocate)
{
    try
    {
        allocate();
    }
    catch (const std::bad_alloc&)
    {
        return;
    }
    throw std::runtime_error("Exhausted paged pool did not throw");
}
}
namespace Sexy
{
std::uint32_t RenderState::imageSamplingFlags = 0;
namespace App {
    bool sessionOpen = false;
    DDInterface* ddInterface = nullptr;
    std::atomic<int> completedLoadingThreadTasks{};
    NativeThreadId primaryThreadId{};
    RenderResolution resolution{};
}
unsigned CurrentNativeThreadIdentity() noexcept { return 0; }
SexyMatrix3::SexyMatrix3() {}
// The emitter fixture never renders. Award-light and atlas paths reference
// these operations even when the renderer is absent from this test binary.
ImageMetadata::~ImageMetadata() = default;
Image::~Image() = default;
Graphics::Graphics(const Graphics&) { throw std::runtime_error("unexpected graphics copy"); }
Graphics::~Graphics() = default;
bool RenderInterface::PreDraw() { throw std::runtime_error("unexpected rendering"); }
Image* RenderInterface::CreateRenderImage(int, int) { throw std::runtime_error("unexpected render target"); }
GpuTexture* RenderInterface::CreateImageTexture(Image*) { throw std::runtime_error("unexpected upload"); }
void RenderInterface::SelectDrawSurface(Image*) { throw std::runtime_error("unexpected draw surface"); }
void RenderInterface::FillRect(const Rect&, const Color&, int) { throw std::runtime_error("unexpected rendering"); }
void RenderInterface::StretchBlt(Image*, const FRect&, const Rect&, const Rect*, const Color&, int, bool)
{
    throw std::runtime_error("unexpected rendering");
}
void DrawAtlasImage(Graphics*, const TextureSource&, const TextureRegion&, float, float)
{
    throw std::runtime_error("unexpected rendering");
}
void Graphics::FillRect(int, int, int, int) { throw std::runtime_error("unexpected rendering"); }
GpuTexture* RenderInterface::UploadAtlasTexture(ImageLib::Image*&) { throw std::runtime_error("unexpected atlas upload"); }
void RenderInterface::FreeAtlasTextures() { throw std::runtime_error("unexpected atlas release"); }
int Rand(int range)
{
    ++globalRandomCalls;
    return range > 0 ? 0x12345678 % range : 0;
}
}
#ifndef TodTrace
void TodTrace(const char*, ...) {}
#endif
#ifndef TodTraceAndLog
void TodTraceAndLog(const char*, ...) {}
#endif
#ifndef TodTraceWithoutSpamming
void TodTraceWithoutSpamming(const char*, ...) {}
#endif
void TodScaleRotateTransformMatrix(Sexy::SexyMatrix3&, float, float, float, float, float)
{
    throw std::runtime_error("unexpected rendering");
}
#if defined(PVZ_GPU_RECTANGLES)
Sexy::RectangleWriteRange* Sexy::RectangleBatch::Select(Image&, const TextureSource&, const Rect*, int, bool, bool)
{
    throw std::runtime_error("unexpected rendering");
}
void Sexy::RectangleBatch::Finish() {}
Sexy::SexyVector2 Sexy::SexyMatrix3::operator*(const SexyVector2&) const
{
    throw std::runtime_error("unexpected rendering");
}
#endif
TodQuadGroup::TodQuadGroup() {}
void TodQuadGroup::DrawGroup(Sexy::Graphics*) { throw std::runtime_error("unexpected rendering"); }
void TodQuadGroup::AddQuad(Sexy::Graphics*, const Sexy::TextureSource&,
    const Sexy::SexyMatrix3&, const Sexy::Rect&, const Sexy::Color&, int, const Sexy::TextureRegion&, float, float)
{
    throw std::runtime_error("unexpected rendering");
}
TodEmitterDefinition ParticleLayout::emitters[ParticleLayout::totals.emitter]{};

namespace GeneratedDefinitions
{
TodParticleDefinition Particles[ParticleCount];
void LoadParticleImages() { throw std::runtime_error("unexpected image load"); }
void ReleaseParticleImages() { throw std::runtime_error("unexpected image release"); }
void ReleaseImages() { throw std::runtime_error("unexpected image release"); }
}
namespace ImageLib
{
Image::~Image() {}
Image* GetImage(const std::string&, bool) { throw std::runtime_error("unexpected image load"); }
}
float TodEvaluateCurve(int curve, double progress, float start, float end)
{
    switch (curve)
    {
    case 0:
    case 8:
        return Constant(progress, start, end);
    case 1:
        return Linear(progress, start, end);
    default:
        return UnsupportedCurve(progress, start, end);
    }
}

namespace
{
std::unordered_map<const TodParticleCluster*, std::int64_t> ownerTimes;
std::int64_t& OwnerTime(const TodParticleCluster* system) { return ownerTimes[system]; }
void StepSystem(TodParticleCluster* system, std::uint64_t delta, std::int64_t now)
{
    const auto previous = OwnerTime(system);
    Require(!system->Update(delta, now, previous), "Test system unexpectedly expired");
    OwnerTime(system) = now;
}

const ParticleLinks& Links(const TodParticle* particle)
{
    auto& pool = particle->mParticleEmitter->mParticleCluster->mParticleHolder->mParticles;
    return std::get<ParticleLinks>(pool[pool.IndexOf(particle)]);
}

// Each live fixture borrows a distinct range in this executable's test catalog.
// The capacity tests use the first range alone and populate up to 64 emitters.
struct FixtureCatalog
{
    static ParticleEffect Acquire()
    {
        GeneratedDefinitions::ActiveParticleCount = ParticleLayout::count;
        unsigned next = 0;
        for (unsigned i = 0; i < ParticleLayout::count; ++i)
        {
            const auto first = ParticleLayout::offsets[i].emitter;
            if (first < next || first + 2 > ParticleLayout::totals.emitter)
                continue;
            if (!GeneratedDefinitions::Particles[i].mEmitterDefs)
                return static_cast<ParticleEffect>(i);
            next = first + 2;
        }
        throw std::runtime_error("Fixture catalog exhausted");
    }

    const ParticleEffect effect = Acquire();
    TodParticleDefinition& definition = GeneratedDefinitions::Particles[effect];
    TodEmitterDefinition* const definitions = ParticleLayout::emitters + ParticleLayout::offsets[effect].emitter;
    TodEmitterDefinition& emitter = definitions[0];

    FixtureCatalog()
    {
        definition.mEmitterDefs = definitions;
        definitions[0] = {};
        definitions[1] = {};
    }
    ~FixtureCatalog() { definition = {}; }
};

struct Scene : FixtureCatalog
{
    FloatParameterTrackNode values[12]{
        {0.0, 300.0f, 300.0f, 1, 1}, // system 300 ticks
        {0.0, 130.125f, 130.125f, 1, 1}, // particle 130.125 ticks
        {0.0, 31.125f, 31.125f, 1, 1},
        {1.0 / 3.0, 127.5f, 127.5f, 1, 1},
        {1.0, 17.75f, 17.75f, 1, 1},
        {0.0, -1.0f, -1.0f, 1, 1}, // unconstrained active count
        {0.0, 100.0f, 250.0f, 1, 1}, // launch speed
        {0.0, -180.0f, 180.0f, 1, 1},
        {0.0, 1.7537289f, 1.7537289f, 1, 1}, // image cycles / sec
        {0.0, 0.8f, 0.8f, 1, 1},
        {0.0, 0.02f, 0.02f, 1, 1},
        {0.0, 3.0f, 3.0f, 1, 1}
    };
    ParticleField fields[4]{};
    ParticleField systemField{};
    std::unique_ptr<TodParticleData> storage = std::make_unique<TodParticleData>();
    TodParticleData& data = *storage;
    TodParticleHolder holder{&data};
    TodParticleCluster* system;
    explicit Scene(int fieldSet = -1, bool loop = false, float rate = 0, bool withFade = false)
    {
        emitter.mSystemDuration = {values, 1};
        emitter.mParticleDuration = {values + 1, 1};
        emitter.mSpawnRate = {values + 2, 3};
        if (fieldSet < 0)
        {
            values[2].mLow = values[2].mHigh = rate;
            emitter.mSpawnRate.mCountNodes = 1;
        }
        emitter.mSpawnMinActive = {values + 5, 1};
        emitter.mSpawnMaxActive = {values + 5, 1};
        emitter.mLaunchSpeed = {values + 6, 1};
        emitter.mLaunchAngle = {values + 7, 1};
        emitter.mAnimationRate = {values + 8, 1};
        emitter.mCollisionReflect = {values + 9, 1};
        emitter.mCollisionSpin = {values + 10, 1};
        emitter.mImageFrames = 8;
        emitter.mEmitterType = EmitterType::EMITTER_BOX;
        emitter.mParticleFlags = 1 << static_cast<int>(ParticleFlags::PARTICLE_CLUSTER_LOOPS);
        if (loop)
            emitter.mParticleFlags |= 1 << static_cast<int>(ParticleFlags::PARTICLE_PARTICLE_LOOPS);
        const ParticleFieldType sets[][4]{
            {FIELD_FRICTION, FIELD_ACCELERATION, FIELD_SHAKE, FIELD_GROUND_CONSTRAINT},
            {FIELD_ATTRACTOR, FIELD_MAX_VELOCITY, FIELD_VELOCITY, FIELD_POSITION},
            {FIELD_CIRCLE, FIELD_AWAY, FIELD_SHAKE, FIELD_GROUND_CONSTRAINT}
        };
        for (int i = 0; i < 4; ++i)
        {
            fields[i].mFieldType = fieldSet < 0 ? FIELD_INVALID : sets[fieldSet][i];
            fields[i].mX = {values + (fields[i].mFieldType == FIELD_FRICTION ? 10 : 11), 1};
            fields[i].mY = fields[i].mX;
        }
        emitter.mParticleFields = {fields, 4};
        systemField.mFieldType = FIELD_SYSTEM_POSITION;
        systemField.mX = {values + 11, 1};
        systemField.mY = systemField.mX;
        emitter.mSystemFields = {&systemField, 1};
        if (fieldSet < 0)
        {
            emitter.mParticleFields.count = 0;
            emitter.mSystemFields.count = 0;
            emitter.mLaunchSpeed = {};
        }
        definitions[1] = emitter;
        definitions[1].mCrossFadeDuration = {values, 1};
        definition.mEmitterDefCount = withFade ? 2 : 1;
        definition.mVariantCount = 1;
        data.Initialize();
        system = holder.FindCluster(holder.AllocParticleCluster(100, 200, BoardDrawPlacement::BeforeBackdrop(), effect, 0));
        OwnerTime(system) = 0;
    }
    TodParticleEmitter* Emitter() const { return system->FindEmitter(0); }
    TodParticle* Spawn() { return Emitter()->SpawnParticle(0, 1, OwnerTime(system)); }
};

std::vector<std::uint64_t> Snapshot(const Scene& scene)
{
    std::vector<std::uint64_t> result;
    auto integer = [&](auto n) { result.push_back(static_cast<std::uint64_t>(n)); };
    auto number = [&](float n) { integer(std::bit_cast<std::uint32_t>(n)); };
    auto vector = [&](const SexyVector2& n) { number(n.x); number(n.y); };
    integer(scene.system->mRandomState);
    integer(!scene.holder.FindCluster(scene.system->ID()));
    integer(scene.system->EmitterRosterCount());
    for (int e = 0; e < scene.system->EmitterRosterCount(); ++e)
    {
        const auto& emitter = *scene.system->EmitterRosterEmitterAt(e);
        integer(ParticleLifeAgeAt(OwnerTime(emitter.mParticleCluster), emitter.mBirthTimeNs, emitter.mSystemDurationNs));
        integer(emitter.mSystemDurationNs);
        const auto emitterAge = ParticleLifeAgeAt(OwnerTime(scene.system), emitter.mBirthTimeNs, emitter.mSystemDurationNs);
        Require(emitter.mLifeFraction ==
            (emitterAge < 0 ? -1.0 : double(emitterAge) / std::max<std::int64_t>(1, emitter.mSystemDurationNs)),
            "stale emitter life cache");
        integer(std::bit_cast<std::uint64_t>(emitter.mSystemPositionOriginX));
        integer(std::bit_cast<std::uint64_t>(emitter.mSystemPositionOriginY));
        integer(emitter.mSystemPositionBound);
        integer(emitter.mSpawnRemainder);
        integer(emitter.mParticlesSpawned);
        integer(emitter.mNextEmitter);
        vector(emitter.mSystemCenter);
        integer(emitter.ParticleRosterCount());
        for (int p = 0; p < emitter.ParticleRosterCount(); ++p)
        {
            const auto& particle = *emitter.ParticleRosterParticleAt(p);
            integer(particle.mParticleDurationNs);
            const auto particleAge = ParticleLifeAgeAt(OwnerTime(scene.system), particle.mBirthTimeNs, particle.mParticleDurationNs);
            Require(particle.mLifeFraction ==
                (particleAge < 0 ? -1.0 : double(particleAge) / std::max<std::int64_t>(1, particle.mParticleDurationNs)),
                "stale particle life cache");
            integer(ParticleLifeAgeAt(OwnerTime(particle.mParticleEmitter->mParticleCluster), particle.mBirthTimeNs, particle.mParticleDurationNs));
            integer(ReanimClock::Subtract(OwnerTime(particle.mParticleEmitter->mParticleCluster), particle.mAnimationBirthTimeNs));
            integer(particle.mAnimationSampleIntegral);
            integer(TodParticleAnimationPhase(particle, emitter.EmitterDefinition()->mAnimationRate, OwnerTime(scene.system)));
            integer(particle.mRandomSeed);
            integer(particle.mImageFrame);
            vector(particle.mPosition);
            vector(particle.mVelocity);
            number(particle.mSpinPosition);
            number(particle.mSpinVelocity);
            for (float n : particle.Interpolation().values) number(n);
        }
    }
    return result;
}

void Advance(Scene& scene, std::uint64_t duration, int frequency, std::uint32_t& random)
{
    std::uint64_t remaining = duration;
    while (remaining)
    {
        random = random * 1664525U + 1013904223U;
        auto delta = frequency ? 1'000'000'000ULL / frequency
            : static_cast<std::uint64_t>(1 + random % 73'000'000);
        delta = std::min<std::uint64_t>(delta, remaining);
        // Explicit intervals must take precedence over ambient frame settings.
        Sexy::gUpdateTicks = 317;
        Sexy::gUpdateIntervalNs = 999;
        StepSystem(scene.system, delta, ReanimClock::Add(OwnerTime(scene.system), static_cast<std::int64_t>(delta)));
        remaining -= delta;
    }
}

void Near(float actual, float expected, const char* message, float tolerance = 0.0001f)
{
    Require(std::abs(actual - expected) <= tolerance, message);
}

void Field(Scene& scene, ParticleFieldType type, float x, float y)
{
    scene.values[10].mLow = scene.values[10].mHigh = x;
    scene.values[11].mLow = scene.values[11].mHigh = y;
    scene.fields[0].mFieldType = type;
    scene.fields[0].mX = {scene.values + 10, 1};
    scene.fields[0].mY = {scene.values + 11, 1};
    scene.emitter.mParticleFields = {scene.fields, 1};
}

void TestActualDelta()
{
    Scene scene;
    auto* p = scene.Spawn();
    Require(ParticleLifeAgeAt(OwnerTime(p->mParticleEmitter->mParticleCluster), p->mBirthTimeNs, p->mParticleDurationNs) == 0 && ReanimClock::Subtract(OwnerTime(p->mParticleEmitter->mParticleCluster), p->mAnimationBirthTimeNs) == 0,
        "birth received hidden time");
    p->mPosition = {0, 0};
    p->mVelocity = {2, -4};
    StepSystem(scene.system, 1'250'000, ReanimClock::Add(OwnerTime(scene.system), static_cast<std::int64_t>(1'250'000)));
    Require(ParticleLifeAgeAt(OwnerTime(p->mParticleEmitter->mParticleCluster), p->mBirthTimeNs, p->mParticleDurationNs) == 1'250'000, "sub-10ms lifetime did not advance");
    Near(p->mPosition.x, 0.25f, "sub-10ms velocity displacement");
    Near(p->mPosition.y, -0.5f, "sub-10ms vertical displacement");
    Require(ReanimClock::Subtract(OwnerTime(p->mParticleEmitter->mParticleCluster), p->mAnimationBirthTimeNs) == 1'250'000, "sub-10ms animation did not advance");
    const auto globalBefore = globalRandomCalls;
    scene.system->SystemMove(150, 275);
    const auto held = Snapshot(scene);
    StepSystem(scene.system, 0, ReanimClock::Add(OwnerTime(scene.system), static_cast<std::int64_t>(0)));
    Require(Snapshot(scene) == held, "zero update sampled input/state/RNG");
    scene.system->mDontUpdate = true;
    StepSystem(scene.system, 123'456'789, ReanimClock::Add(OwnerTime(scene.system), static_cast<std::int64_t>(123'456'789)));
    Require(Snapshot(scene) == held, "paused update sampled input/state/RNG");
    Require(globalBefore == globalRandomCalls, "updates consumed global RNG");
    scene.system->mDontUpdate = false;
    StepSystem(scene.system, 1'000'000, ReanimClock::Add(OwnerTime(scene.system), static_cast<std::int64_t>(1'000'000)));
    Near(p->mPosition.x, 50.45f, "held move was not applied once");
    Near(p->mPosition.y, 74.1f, "held move vertical displacement");
    StepSystem(scene.system, 1'000'000, ReanimClock::Add(OwnerTime(scene.system), static_cast<std::int64_t>(1'000'000)));
    Near(p->mPosition.x, 50.65f, "held move was applied twice");
    Require(ParticleLifeAgeAt(OwnerTime(scene.system), scene.Emitter()->mBirthTimeNs, scene.Emitter()->mSystemDurationNs) == 3'250'000,
        "emitter age used ambient step settings");
    for (int frequency : {30, 60, 100, 144, 200, 240, 1000, 0})
    {
        Scene motion;
        auto* moving = motion.Spawn();
        moving->mPosition = {0, 0};
        moving->mVelocity = {2, -4};
        std::uint32_t random = 711;
        Advance(motion, 1'000'000'000, frequency, random);
        Near(moving->mPosition.x, 200, "constant velocity total elapsed displacement", 0.01f);
        Near(moving->mPosition.y, -400, "constant vertical total elapsed displacement", 0.02f);
        Require(moving->mAnimationSampleIntegral == 0,
            "constant animation rate accumulated sampled increments");
    }

    Scene acceleration;
    Field(acceleration, FIELD_ACCELERATION, 8, -4);
    acceleration.values[7].mLow = acceleration.values[7].mHigh = -135.f;
    auto* a = acceleration.Spawn();
    // Zero launch speed produces two negative zeroes for this angle. The birth
    // acceleration adds +0 on X and -0 on Y, which is observable in DAT64.
    Require(!std::signbit(a->mVelocity.x) && std::signbit(a->mVelocity.y),
        "stationary particle birth lost the signs of zero velocity");
    a->mVelocity = {0, 0};
    StepSystem(acceleration.system, 2'500'000, ReanimClock::Add(OwnerTime(acceleration.system), static_cast<std::int64_t>(2'500'000)));
    Near(a->mVelocity.x, 0.02f, "acceleration did not scale with dt");
    Near(a->mVelocity.y, -0.01f, "vertical acceleration did not scale with dt");

    Scene attractor;
    Field(attractor, FIELD_ATTRACTOR, 3, 0);
    auto* b = attractor.Spawn();
    b->mPosition = {110, 200};
    b->mVelocity = {0, 0};
    StepSystem(attractor.system, 50'000'000, ReanimClock::Add(OwnerTime(attractor.system), static_cast<std::int64_t>(50'000'000)));
    Near(b->mVelocity.x, -0.35f, "main step was split into private force steps");
    Near(b->mPosition.x, 108.25f, "main step did not use a single field pass");

    Scene friction;
    Field(friction, FIELD_FRICTION, 0.2f, 1.0f);
    auto* f = friction.Spawn();
    f->mVelocity = {4, 5};
    friction.Emitter()->UpdateParticle(f, 0, OwnerTime(friction.system));
    Near(f->mVelocity.x, 4, "friction changed x velocity at zero dt");
    Near(f->mVelocity.y, 5, "friction 1 changed velocity at zero dt");
    StepSystem(friction.system, 25'000'000, ReanimClock::Add(OwnerTime(friction.system), static_cast<std::int64_t>(25'000'000)));
    Near(f->mVelocity.x, 2, "friction did not integrate the actual 25ms step");
    Near(f->mVelocity.y, 0, "friction 1 did not stop velocity");

    Scene frictionOriginalStep;
    Field(frictionOriginalStep, FIELD_FRICTION, 0.2f, 1);
    auto* fo = frictionOriginalStep.Spawn();
    fo->mVelocity = {4, 5};
    StepSystem(frictionOriginalStep.system, 10'000'000, ReanimClock::Add(OwnerTime(frictionOriginalStep.system), static_cast<std::int64_t>(10'000'000)));
    Near(fo->mVelocity.x, 3.2f, "10ms friction changed original velocity multiplier");
    Near(fo->mVelocity.y, 0, "10ms friction 1 did not stop velocity");

    Scene frictionSplit;
    Field(frictionSplit, FIELD_FRICTION, 0.2f, 1);
    auto* fs = frictionSplit.Spawn();
    fs->mVelocity = {4, 5};
    StepSystem(frictionSplit.system, 7'000'000, ReanimClock::Add(OwnerTime(frictionSplit.system), static_cast<std::int64_t>(7'000'000)));
    Near(fs->mVelocity.x, 3.44f, "friction did not integrate the first 7ms step");
    Near(fs->mVelocity.y, 1.5f, "friction 1 ignored the partial step");
    StepSystem(frictionSplit.system, 18'000'000, ReanimClock::Add(OwnerTime(frictionSplit.system), static_cast<std::int64_t>(18'000'000)));
    // Discrete friction integrates each update independently, so splitting a step changes its result.
    Near(fs->mVelocity.x, 2.2016f, "friction did not integrate the second 18ms step");
    Near(fs->mVelocity.y, 0, "split friction did not clamp the second step");

    Scene frictionLargeStep;
    Field(frictionLargeStep, FIELD_FRICTION, 0.2f, 1);
    auto* fl = frictionLargeStep.Spawn();
    fl->mVelocity = {-4, 5};
    StepSystem(frictionLargeStep.system, 100'000'000, ReanimClock::Add(OwnerTime(frictionLargeStep.system), static_cast<std::int64_t>(100'000'000)));
    Near(fl->mVelocity.x, 0, "large friction step reversed negative velocity");
    Near(fl->mVelocity.y, 0, "large friction step reversed positive velocity");

    Scene spin;
    spin.emitter.mParticleSpinSpeed = {spin.values + 11, 1};
    auto* s = spin.Spawn();
    s->mSpinVelocity = 0.4f;
    StepSystem(spin.system, 50'000'000, ReanimClock::Add(OwnerTime(spin.system), static_cast<std::int64_t>(50'000'000)));
    Near(s->mSpinPosition, 2 + 0.15f * 3.14159265358979323846f / 180,
        "spin speed or collision spin did not scale with dt");
}

void TestDiscreteMotion()
{
    Scene scene(-1, true);
    Field(scene, FIELD_ACCELERATION, 8, -4);
    auto* particle = scene.Spawn();
    particle->mPosition = {10, 20};
    particle->mVelocity = {2, -1};
    particle->mSpinPosition = 7.25f;
    particle->mSpinVelocity = .125f;
    SexyVector2 expectedPosition = particle->mPosition;
    SexyVector2 expectedVelocity = particle->mVelocity;
    float expectedSpin = particle->mSpinPosition;
    for (const auto delta : {1'250'000ULL, 10'000'000ULL, 17'500'000ULL, 0ULL})
    {
        expectedVelocity.x += static_cast<float>(.08f * static_cast<double>(delta) / 10'000'000);
        expectedVelocity.y += static_cast<float>(-.04f * static_cast<double>(delta) / 10'000'000);
        expectedPosition.x += static_cast<float>(expectedVelocity.x * static_cast<double>(delta) / 10'000'000);
        expectedPosition.y += static_cast<float>(expectedVelocity.y * static_cast<double>(delta) / 10'000'000);
        expectedSpin += static_cast<float>(.125f * static_cast<double>(delta) / 10'000'000);
        StepSystem(scene.system, delta, ReanimClock::Add(OwnerTime(scene.system), static_cast<std::int64_t>(delta)));
        Near(particle->mVelocity.x, expectedVelocity.x, "discrete acceleration x");
        Near(particle->mVelocity.y, expectedVelocity.y, "discrete acceleration y");
        Near(particle->mPosition.x, expectedPosition.x, "discrete velocity-first position x");
        Near(particle->mPosition.y, expectedPosition.y, "discrete velocity-first position y");
        Near(particle->mSpinPosition, expectedSpin, "discrete spin accumulation");
    }
    particle->mPosition.x = 100;
    particle->mSpinPosition = 10;
    const auto velocity = particle->mVelocity;
    StepSystem(scene.system, 10'000'000, ReanimClock::Add(OwnerTime(scene.system), static_cast<std::int64_t>(10'000'000)));
    Near(particle->mPosition.x, 100 + velocity.x + .08f,
        "public position edit did not continue discrete motion");
    Near(particle->mSpinPosition, 10.125f,
        "public spin edit did not continue discrete rotation");
}

void TestLifetimesAndTracks()
{
    Scene scene;
    auto* p = scene.Spawn();
    Require(p->mParticleDurationNs == 1'301'250'000,
        "fractional authored duration was truncated");
    StepSystem(scene.system, 1'301'249'999, ReanimClock::Add(OwnerTime(scene.system), static_cast<std::int64_t>(1'301'249'999)));
    Require(scene.Emitter()->ParticleRosterCount() == 1, "particle died before ns boundary");
    StepSystem(scene.system, 1, ReanimClock::Add(OwnerTime(scene.system), static_cast<std::int64_t>(1)));
    Require(scene.Emitter()->ParticleRosterCount() == 0, "particle survived exact duration boundary");

    Scene looping(-1, true);
    auto* loop = looping.Spawn();
    loop->mParticleDurationNs = 12'345'679;
    RefreshParticleLifeFraction(*loop, OwnerTime(loop->mParticleEmitter->mParticleCluster));
    StepSystem(looping.system, 40'000'000, ReanimClock::Add(OwnerTime(looping.system), static_cast<std::int64_t>(40'000'000)));
    Require(ParticleLifeAgeAt(OwnerTime(loop->mParticleEmitter->mParticleCluster), loop->mBirthTimeNs, loop->mParticleDurationNs) == 2'962'963, "particle loop lost ns overshoot");
    Require(ReanimClock::Subtract(OwnerTime(loop->mParticleEmitter->mParticleCluster), loop->mAnimationBirthTimeNs) == 40'000'000, "loop reset animation elapsed");
    looping.Emitter()->mSystemDurationNs = 17'000'003;
    RefreshParticleLifeFraction(*looping.Emitter(), OwnerTime(looping.system));
    StepSystem(looping.system, 50'000'000, ReanimClock::Add(OwnerTime(looping.system), static_cast<std::int64_t>(50'000'000)));
    Require(ParticleLifeAgeAt(OwnerTime(looping.system), looping.Emitter()->mBirthTimeNs, looping.Emitter()->mSystemDurationNs) == 4'999'985,
        "emitter loop lost ns overshoot");

    Scene position;
    FloatParameterTrackNode offsets[]{{0.0, 3, 3, 1, 1}, {1.0, 13, 13, 1, 1}};
    Field(position, FIELD_POSITION, 0, 0);
    position.fields[0].mX = {offsets, 2};
    auto* q = position.Spawn();
    Near(q->mPosition.x, 103, "birth offset was not sampled at zero age");
    q->mParticleDurationNs = 100'000'000;
    RefreshParticleLifeFraction(*q, OwnerTime(q->mParticleEmitter->mParticleCluster));
    StepSystem(position.system, 25'000'000, ReanimClock::Add(OwnerTime(position.system), static_cast<std::int64_t>(25'000'000)));
    Near(q->mPosition.x, 105.5f, "lifetime fraction did not use full duration");
    FloatParameterTrackNode rates[]{{0.0, 1, 1, 1, 1}, {1.0, 3, 3, 1, 1}};
    position.emitter.mAnimationRate = {rates, 2};
    StepSystem(position.system, 25'000'000, ReanimClock::Add(OwnerTime(position.system), static_cast<std::int64_t>(25'000'000)));
    Require(q->mAnimationSampleIntegral == 50'000'000'000,
        "variable animation rate did not integrate actual dt");

    Scene random;
    random.emitter.mParticleFlags |= 1 << static_cast<int>(ParticleFlags::PARTICLE_RANDOM_START_TIME);
    random.emitter.mLaunchSpeed = {random.values + 6, 1};
    random.values[7].mLow = random.values[7].mHigh = 90.f;
    random.emitter.mParticleSpinAngle = {offsets, 2};
    Field(random, FIELD_MAX_VELOCITY, 0.125f, 0.125f);
    auto* r = random.Spawn();
    const double life = double(OwnerTime(random.system) - r->mBirthTimeNs) / r->mParticleDurationNs;
    Require(r->mLifeFraction == life,
        "random initial age missing from the birth sample");
    Near(r->mVelocity.x, 0.125f, "birth velocity limit was skipped");
    Near(r->mSpinPosition, float((3 + 10 * life) * 0.017453292), "birth spin ignored random initial age");
    Require(ParticleLifeAgeAt(OwnerTime(r->mParticleEmitter->mParticleCluster), r->mBirthTimeNs, r->mParticleDurationNs) >= 0 &&
        ParticleLifeAgeAt(OwnerTime(r->mParticleEmitter->mParticleCluster), r->mBirthTimeNs, r->mParticleDurationNs) < r->mParticleDurationNs &&
        ParticleLifeAgeAt(OwnerTime(r->mParticleEmitter->mParticleCluster), r->mBirthTimeNs, r->mParticleDurationNs) % 10'000'000 != 0,
        "random initial age retained legacy tick grid");
}

void TestExplicitParticleTime()
{
    // Deliberately leave the system boundary clock unrelated to the supplied
    // timestamp. Births, fields, fading and image phase must use the argument.
    Scene scene(0, false, 0, true);
    constexpr std::int64_t birth = 123'456'789;
    OwnerTime(scene.system) = -9'000'000'000;
    auto* particle = scene.Emitter()->SpawnParticle(0, 1, birth);
    Require(particle && particle->mBirthTimeNs == birth &&
        particle->mAnimationBirthTimeNs == birth,
        "particle birth consulted the system's cached clock");
    constexpr std::int64_t elapsed = 87'654'321;
    const auto now = birth + elapsed;
    Require(TodParticleAnimationPhase(*particle, scene.emitter.mAnimationRate, now) ==
        ParticleClock::ConstantRatePhase(elapsed, scene.values[8].mLow),
        "particle image phase ignored the explicit timestamp");

    Scene reference(0);
    OwnerTime(reference.system) = birth;
    auto* expected = reference.Emitter()->SpawnParticle(0, 1, birth);
    Require(reference.Emitter()->UpdateParticle(expected, elapsed, now, 0) &&
        scene.Emitter()->UpdateParticle(particle, elapsed, now, 0),
        "explicit-time particle unexpectedly expired");
    Require(particle->mPosition.x == expected->mPosition.x &&
        particle->mPosition.y == expected->mPosition.y &&
        particle->mVelocity.x == expected->mVelocity.x &&
        particle->mVelocity.y == expected->mVelocity.y &&
        particle->mSpinPosition == expected->mSpinPosition,
        "particle fields depended on a stored system timestamp");
    Require(OwnerTime(scene.system) == -9'000'000'000,
        "particle evaluation unexpectedly wrote the system clock");

    auto& targetDef = scene.definitions[1];
    targetDef = scene.emitter;
    FloatParameterTrackNode fadeNode[]{ {0.0, 25.0f, 25.0f, 1, 1} };
    targetDef.mCrossFadeDuration = {fadeNode, 1};
    const auto targetSlot = scene.system->AppendEmitter();
    Require(targetSlot != ParticleEmitterPool::InvalidID, "Failed to append emitter");
    auto* target = &scene.holder.mEmitters[targetSlot];
    target->TodEmitterInitialize(100, 200, scene.system, now, 1);
    Require(target->mBirthTimeNs == now,
        "crossfade emitter did not use the explicit birth timestamp");
    scene.Emitter()->CrossFadeEmitter(1, now);
    Require(scene.Emitter()->mCrossFadeEndTimeNs == now + 250'000'000 &&
        target->ParticleRosterCount() == 1 &&
        target->ParticleRosterParticleAt(0)->mAnimationBirthTimeNs == now,
        "crossfade deadline or target birth consulted the system clock");
}

void TestEmission()
{
    constexpr std::int64_t elapsed = 5'123'456'789;
    constexpr std::int64_t anchor = 987'654'321'123;
    for (float rate : {1.0f, 31.125f, 1.7537289f})
      for (auto saved : {std::int64_t(0), anchor, -anchor})
      {
        const auto exact = ParticleClock::ConstantRateIntegral(elapsed, rate);
        const auto expected = exact.whole + (exact.fraction + saved) / ParticleClock::Cycle
            - ((exact.whole + (exact.fraction + saved) / ParticleClock::Cycle > 0 &&
                (exact.fraction + saved) % ParticleClock::Cycle < 0) ? 1 : 0);
        for (int frequency : {30, 60, 100, 144, 200, 240, 1000, 0})
        {
            Scene scene(-1, false, rate);
            scene.Emitter()->mSpawnRemainder = saved;
            std::uint32_t random = 0x7171U;
            Advance(scene, elapsed, frequency, random);
            Require(scene.Emitter()->mParticlesSpawned == expected,
                "constant-rate emission total depends on ns partition/phase anchor");
        }
      }
    const auto exact = ParticleClock::ConstantRateIntegral(1'234'567'891, 31.125f);
    Require(exact.whole == 38 && exact.fraction == 425'925'607'375,
        "constant rate integral failed independent exact rational golden");
    const auto neg = ParticleClock::ConstantRateIntegral(1'234'567'891, -31.125f);
    Require(neg.whole == -38 && neg.fraction == -425'925'607'375,
        "negative rate integral sign changed");
    const auto large = ParticleClock::ConstantRateIntegral(INT64_MAX,
        std::bit_cast<float>(1071675952U));
    Require(large.whole == 16'175'293'788 && large.fraction == 212'690'942'246,
        "128-bit rate integral failed exact long-time golden");
    Scene wrap(-1, false, 1);
    StepSystem(wrap.system, 900'000'000, ReanimClock::Add(OwnerTime(wrap.system), static_cast<std::int64_t>(900'000'000)));
    Require(wrap.Emitter()->mParticlesSpawned == 0, "fractional emission spawned early");
    StepSystem(wrap.system, 200'000'000, ReanimClock::Add(OwnerTime(wrap.system), static_cast<std::int64_t>(200'000'000)));
    Require(wrap.Emitter()->mParticlesSpawned == 1 &&
        wrap.Emitter()->mSpawnRemainder == 100'000'000'000, "constant emission phase wrap");
    Require(wrap.Emitter()->ParticleRosterParticleAt(0)->mBirthTimeNs == 1'000'000'000,
        "fractional emission lost its intra-step birth");

    for (int frequency : {10, 30, 60, 100, 144, 200, 240, 1000, 0})
    {
        Scene timed(-1, false, 150);
        std::uint32_t random = 0x7171U;
        Advance(timed, 100'000'000, frequency, random);
        auto* emitter = timed.Emitter();
        Require(emitter->ParticleRosterCount() == 15 && emitter->mSpawnRemainder == 0,
            "150/s emission lost a crossing");
        for (int i = 1; i <= 15; ++i)
        {
            const auto birth = (i * 1'000'000'000LL + 149) / 150;
            auto* p = emitter->ParticleRosterParticleAt(i - 1);
            Require(p->mBirthTimeNs == birth && p->mAnimationBirthTimeNs == birth &&
                p->mLifeFraction ==
                    double(100'000'000 - birth) / p->mParticleDurationNs,
                "rate birth or first lifetime sample depends on step partition");
        }
    }
    Scene limited(-1, false, 200);
    FloatParameterTrackNode maximum{0, 15, 15, 1, 1};
    limited.emitter.mSpawnMaxLaunched = {&maximum, 1};
    StepSystem(limited.system, 100'000'000, 100'000'000);
    Require(limited.Emitter()->ParticleRosterCount() == 15 &&
        limited.Emitter()->ParticleRosterParticleAt(14)->mBirthTimeNs == 75'000'000,
        "lifetime emission limit delayed the last admitted birth");

    Scene shortLived(-1, false, 100);
    shortLived.values[1].mLow = shortLived.values[1].mHigh = 2;
    StepSystem(shortLived.system, 100'000'000, 100'000'000);
    Require(shortLived.Emitter()->ParticleRosterCount() == 2 && shortLived.Emitter()->mParticlesSpawned == 10,
        "particles already expired inside the step survived");

    Scene trail(-1, false, 20);
    trail.values[1].mLow = trail.values[1].mHigh = 20;
    for (int i = 1; i <= 100; ++i)
    {
        StepSystem(trail.system, 50'000'000, i * 50'000'000LL);
        auto* e = trail.Emitter();
        Require(e->ParticleRosterCount() == std::min(i, 4) &&
            e->mParticleFirst == (i - 1) % 4 && std::get<TodParticle>(trail.holder.mParticles[e->mParticleFirst]).mBirthTimeNs == i * 50'000'000LL,
            "fixed lifetime trail failed to reuse the expired slot");
    }
}

void TestExplicitFadeOut()
{
    Scene scene(-1, false, 0, true);
    auto& cluster = *scene.system;
    auto* particle = scene.Spawn();
    Require(particle && cluster.EmitterRosterCount() == 1, "reserved fade slot must start inactive");
    constexpr std::int64_t now = 40'000'000;
    cluster.FadeEmitterTo(1, 1, now);
    cluster.FadeEmitterTo(0, 2, now);
    cluster.FadeEmitterTo(0, 0, now);
    Require(cluster.EmitterRosterCount() == 1 && !scene.Emitter()->mCrossFadeEmitterID,
        "invalid slots or non-fade definitions must be ignored");
    cluster.FadeEmitterTo(0, 1, now);
    Require(cluster.EmitterRosterCount() == 2, "exactly one fade target expected");
    const auto& target = *cluster.FindEmitter(1);
    Require(target.EmitterDefinition() == &scene.definitions[1] && target.mBirthTimeNs == now &&
        target.ParticleRosterCount() == 1, "incorrect explicit fade target or birth time");
    cluster.OverrideScale(1.25f);
    cluster.OverrideFrame(3);
    for (const auto& emitter : cluster.Emitters())
        Require(emitter.mScaleOverride == 1.25f && emitter.mFrameOverride == 3,
            "whole-cluster override missed a live emitter");

    // A deferred definition can precede its source. Live slots then differ from both declaration indices.
    Scene reversed(-1, false, 0, true);
    std::swap(reversed.definitions[0], reversed.definitions[1]);
    auto* reordered = reversed.holder.FindCluster(reversed.holder.AllocParticleCluster(0, 0, BoardDrawPlacement::BeforeBackdrop(),
        reversed.effect, 0));
    Require(reordered && reordered->EmitterRosterCount() == 1 &&
        reordered->FindEmitter(0)->EmitterDefinition() == &reversed.definitions[1], "wrong initial slot");
    reordered->FadeEmitterTo(0, 0, now);
    Require(reordered->EmitterRosterCount() == 2 && reordered->FindEmitter(0)->mCrossFadeEmitterID == 2 &&
        reordered->FindEmitter(1)->EmitterDefinition() == &reversed.definitions[0], "wrong deferred slot");
}

void TestEmitterUpdateOrder()
{
    Scene scene(-1, false, 0, true);
    FloatParameterTrackNode ramp[]{{0.0, 0, 0, 1, 1}, {1.0, 200, 200, 1, 1}};
    scene.definitions[1].mSpawnRate = {ramp, 2};
    scene.system->FadeEmitterTo(0, 1, 0);
    auto* source = scene.Emitter();
    auto* target = scene.system->FindEmitter(1);
    Require(target && scene.system->EmitterRosterEmitterAt(0) == source &&
        scene.system->EmitterRosterEmitterAt(1) == target, "Fade target must follow its source");
    target->mSystemDurationNs = 100'000'000;

    // The source sees the target's initial zero. The target then wraps to 5%.
    StepSystem(scene.system, 105'000'000, 105'000'000);
    Require(source->mParticlesSpawned == 0 && target->mParticlesSpawned == 1,
        "Fade source sampled the target before its turn");
    StepSystem(scene.system, 100'000'000, 205'000'000);
    Require(source->mParticlesSpawned == 1 && target->mParticlesSpawned == 3,
        "Fade source lost the target's previously published phase");
}

void TestCrossfade()
{
    Scene scene(-1, false, 0, true);
    auto* definitions = scene.definitions;
    FloatParameterTrackNode fade{0.0, 10, 10, 1, 1};
    definitions[1].mCrossFadeDuration = {&fade, 1};
    definitions[0].mOnDurationEmitterIndex = 1;
    scene.definition.mEmitterDefCount = 2;
    Require(scene.Emitter()->EmitterDefinition() == definitions, "Wrong catalog emitter index");
    auto* source = scene.Spawn();
    // OnDuration must run even when the source emitter expires on this step.
    scene.emitter.mParticleFlags = 0;
    scene.Emitter()->mSystemDurationNs = 50'000'000;
    source->mParticleDurationNs = 100'000'000;
    RefreshParticleLifeFraction(*source, OwnerTime(source->mParticleEmitter->mParticleCluster));
    source->mBirthTimeNs = OwnerTime(scene.system) - 90'000'000;
    RefreshParticleLifeFraction(*source, OwnerTime(source->mParticleEmitter->mParticleCluster));
    StepSystem(scene.system, 50'000'000, ReanimClock::Add(OwnerTime(scene.system), static_cast<std::int64_t>(50'000'000)));
    Require(scene.system->EmitterRosterCount() == 2, "OnDuration did not create target emitter");
    auto* target = scene.system->FindEmitter(1);
    Require(target->ParticleRosterCount() == 1 &&
        ParticleLifeAgeAt(OwnerTime(scene.system), target->ParticleRosterParticleAt(0)->mBirthTimeNs, target->ParticleRosterParticleAt(0)->mParticleDurationNs) == 0 &&
        ParticleLifeAgeAt(OwnerTime(target->mParticleCluster), target->mBirthTimeNs, target->mSystemDurationNs) == 0, "duration target received hidden residual/full step");
    Require(ParticleLifeAgeAt(OwnerTime(source->mParticleEmitter->mParticleCluster), source->mBirthTimeNs, source->mParticleDurationNs) == 100'000'000,
        "nonloop crossfade source age did not clamp at duration");
    StepSystem(scene.system, 5'000'000, ReanimClock::Add(OwnerTime(scene.system), static_cast<std::int64_t>(5'000'000)));
    Require(ParticleLifeAgeAt(OwnerTime(scene.system), target->ParticleRosterParticleAt(0)->mBirthTimeNs, target->ParticleRosterParticleAt(0)->mParticleDurationNs) == 5'000'000,
        "crossfade target failed next actual delta");

    Scene existing(-1, false, 100, true);
    auto& targetDef = existing.definitions[1];
    targetDef = existing.emitter;
    targetDef.mCrossFadeDuration = {&fade, 1};
    const auto targetEmitterSlot = existing.system->AppendEmitter();
    Require(targetEmitterSlot != ParticleEmitterPool::InvalidID, "Failed to append emitter");
    auto* targetEmitter = &existing.holder.mEmitters[targetEmitterSlot];
    targetEmitter->TodEmitterInitialize(100, 200, existing.system, OwnerTime(existing.system), 1);
    existing.Emitter()->CrossFadeEmitter(1, OwnerTime(existing.system));
    StepSystem(existing.system, 20'000'000, ReanimClock::Add(OwnerTime(existing.system), static_cast<std::int64_t>(20'000'000)));
    Require(existing.Emitter()->mCrossFadeEndTimeNs - OwnerTime(existing.system) == 80'000'000,
        "crossfade countdown did not use actual ns");
    existing.system->mDontUpdate = true;
    StepSystem(existing.system, 500'000'000, OwnerTime(existing.system) + 500'000'000);
    Require(existing.Emitter()->mCrossFadeEndTimeNs - OwnerTime(existing.system) == 80'000'000,
        "frozen fade deadline expired against the advancing visual clock");
    existing.system->mDontUpdate = false;
    // The source creates two fade targets at the endpoint before the
    // target emits its own stream at 10 and 20 ms.
    Require(targetEmitter->ParticleRosterCount() == 4, "incorrect fade and rate birth count");
    for (int i = 0; i < 4; ++i)
    {
        auto* p = targetEmitter->ParticleRosterParticleAt(i);
        Require((Links(p).fadeSource != NO_PARTICLE_SLOT) == (i < 2) &&
            ParticleLifeAgeAt(OwnerTime(existing.system), p->mBirthTimeNs, p->mParticleDurationNs) ==
                (i == 2 ? 10'000'000 : 0), "fade or continuous birth advanced twice");
    }
    StepSystem(existing.system, 100'000'000, ReanimClock::Add(OwnerTime(existing.system), static_cast<std::int64_t>(100'000'000)));
    Require(existing.Emitter()->mParticlesSpawned == 10,
        "crossfade emission was not clipped to active fade time");
    StepSystem(existing.system, 5'000'000, ReanimClock::Add(OwnerTime(existing.system), static_cast<std::int64_t>(5'000'000)));
    Require(existing.Emitter()->mParticlesSpawned == 10,
        "completed crossfade source resumed emission");
}

void TestSystemPositionDeltas()
{
    FloatParameterTrackNode xNodes[]{{0.0, 3, 3, 1, 1}, {1.0, 13, 13, 1, 1}};
    FloatParameterTrackNode yNodes[]{{0.0, -5, -5, 1, 1}, {1.0, -17, -17, 1, 1}};
    FloatParameterTrackNode second[]{{0.0, .25f, .25f, 1, 1}, {1.0, 2.75f, 2.75f, 1, 1}};
    Scene scene;
    ParticleField fields[2]{};
    fields[0].mFieldType = fields[1].mFieldType = FIELD_SYSTEM_POSITION;
    fields[0].mX = {xNodes, 2};
    fields[0].mY = {yNodes, 2};
    fields[1].mX = fields[1].mY = {second, 2};
    scene.emitter.mSystemFields = {fields, 2};
    auto* emitter = scene.Emitter();
    emitter->TodEmitterInitialize(1000, -1000, scene.system, OwnerTime(scene.system), 0);
    // Two authored position fields sum to (3.25 + 12.5*t, -4.75 - 9.5*t).
    // Birth applies the first sample once. Later calls add sample differences
    // to the current float center; they do not reconstruct an absolute origin.
    Near(emitter->mSystemCenter.x, 1003.25f, "birth omitted initial system-position sample");
    Near(emitter->mSystemCenter.y, -1004.75f, "birth omitted initial vertical sample");
    emitter->SampleSystemPosition(.25);
    Near(emitter->mSystemCenter.x, 1006.375f, "system-position x sample difference");
    Near(emitter->mSystemCenter.y, -1007.125f, "system-position y sample difference");
    emitter->mSystemCenter += SexyVector2(13, -7);
    emitter->SampleSystemPosition(.75);
    Near(emitter->mSystemCenter.x, 1025.625f, "system-position replaced an external center edit");
    Near(emitter->mSystemCenter.y, -1018.875f, "vertical sample replaced an external center edit");
    const auto held = emitter->mSystemCenter;
    emitter->SampleSystemPosition(.75);
    Require(emitter->mSystemCenter.x == held.x && emitter->mSystemCenter.y == held.y,
        "repeated system-position sample moved center twice");

    auto* particle = scene.Spawn();
    particle->mPosition = {10, 20};
    particle->mVelocity = {0, 0};
    const auto beforeMove = emitter->mSystemCenter;
    scene.system->SystemMove(50, 75);
    Near(emitter->mSystemCenter.x, 50, "SystemMove was deferred instead of immediate");
    Near(emitter->mSystemCenter.y, 75, "vertical SystemMove was deferred");
    Near(particle->mPosition.x, 10 + 50 - beforeMove.x, "following particle missed external move x");
    Near(particle->mPosition.y, 20 + 75 - beforeMove.y, "following particle missed external move y");
    emitter->SampleSystemPosition(1.0);
    Near(emitter->mSystemCenter.x, 53.125f, "external move reset the curve sample baseline");
    Near(emitter->mSystemCenter.y, 72.625f, "vertical external move reset the curve baseline");

    scene.emitter.mParticleFlags |= 1 << static_cast<int>(ParticleFlags::PARTICLE_PARTICLES_DONT_FOLLOW);
    const auto stationary = particle->mPosition;
    scene.system->SystemMove(-25, 40);
    Require(particle->mPosition.x == stationary.x && particle->mPosition.y == stationary.y,
        "DONT_FOLLOW particle moved with its emitter");
    Near(emitter->mSystemCenter.x, -25, "DONT_FOLLOW prevented emitter movement");
    Near(emitter->mSystemCenter.y, 40, "DONT_FOLLOW prevented vertical emitter movement");
    // Looping from the final authored sample to the first is a negative sample
    // difference, rather than an extra copy of the initial absolute offset.
    emitter->SampleSystemPosition(0.0);
    Near(emitter->mSystemCenter.x, -37.5f, "looped system-position x delta");
    Near(emitter->mSystemCenter.y, 49.5f, "looped system-position y delta");

    const auto beforeZero = Snapshot(scene);
    StepSystem(scene.system, 0, ReanimClock::Add(OwnerTime(scene.system), static_cast<std::int64_t>(0)));
    scene.system->mDontUpdate = true;
    StepSystem(scene.system, 17'123'457, ReanimClock::Add(OwnerTime(scene.system), static_cast<std::int64_t>(17'123'457)));
    Require(Snapshot(scene) == beforeZero, "paused/zero system-position update changed state");
    scene.system->mDontUpdate = false;
    emitter->mSystemPositionBound = 0;
    const auto beforeBinding = emitter->mSystemCenter;
    emitter->SampleSystemPosition(.5);
    Require(emitter->mSystemPositionBound == 1 &&
        emitter->mSystemCenter.x == beforeBinding.x && emitter->mSystemCenter.y == beforeBinding.y,
        "unbound system-position baseline replayed a saved offset");
    emitter->SampleSystemPosition(.75);
    Near(emitter->mSystemCenter.x, beforeBinding.x + 3.125f, "rebound system-position x delta");
    Near(emitter->mSystemCenter.y, beforeBinding.y - 2.375f, "rebound system-position y delta");
    std::cout << "PASS system-position sample deltas: birth, combined fields, public center edits, "
        "external moves, DONT_FOLLOW, loop, zero/pause and lazy baseline\n";
}

void TestLifeFractionRefresh()
{
    Scene scene;
    auto& particle = *scene.Spawn();
    particle.mBirthTimeNs=1'000; particle.mParticleDurationNs=3'000;
    RefreshParticleLifeFraction(particle,2'000);
    Require(particle.mLifeFraction == 1.0/3.0, "particle cache lost double precision");
    RefreshParticleLifeFraction(particle,10'000);
    Require(particle.mLifeFraction == 1.0, "particle cache failed endpoint clamp");
    RefreshParticleLifeFraction(particle,999);
    Require(particle.mLifeFraction == -1.0, "particle cache failed prebirth sentinel");
    auto& emitter = *scene.Emitter();
    emitter.mBirthTimeNs=particle.mBirthTimeNs; emitter.mSystemDurationNs=3'000;
    RefreshParticleLifeFraction(emitter,2'000);
    Require(emitter.mLifeFraction == 1.0/3.0, "emitter cache lost double precision");
}

void TestBoardDrawSlots()
{
    Scene scene;
    auto& holder = *scene.system->mParticleHolder;
    const auto slot = scene.system->mSlot;
    Require(holder.BoardDrawSlots().size() == 1 && holder.BoardDrawSlots().front() == slot,
        "new independent particle was omitted from Board drawing");

    auto& crumb = GeneratedDefinitions::Particles[PARTICLE_WALLNUT_EAT_SMALL];
    crumb.mEmitterDefs = ParticleLayout::emitters + ParticleLayout::offsets[PARTICLE_WALLNUT_EAT_SMALL].emitter;
    crumb.mEmitterDefs[0] = scene.emitter;
    crumb.mEmitterDefCount = crumb.mVariantCount = 1;
    scene.system->mEffectType = PARTICLE_WALLNUT_EAT_SMALL;
    scene.system->SetBoardDrawPlacement(BoardDrawPlacement::LawnRow(2, BoardDrawPlacement::kProjectile));
    Require(holder.BoardDrawSlots().empty() && holder.NutCrumbDrawSlots(2).size() == 1 &&
        holder.NutCrumbDrawSlots(2).front() == slot, "crumb did not move into its row");
    scene.system->SetBoardDrawPlacement(BoardDrawPlacement::LawnRow(4, BoardDrawPlacement::kProjectile));
    Require(holder.NutCrumbDrawSlots(2).empty() && holder.NutCrumbDrawSlots(4).size() == 1,
        "crumb relocation left a stale row entry");

    const auto createCrumb = [&](ParticleOwner owner) {
        holder.FreeParticleCluster(scene.system->ID());
        scene.system = holder.FindCluster(holder.AllocParticleCluster(100, 200,
            BoardDrawPlacement::LawnRow(4, BoardDrawPlacement::kProjectile),
            PARTICLE_WALLNUT_EAT_SMALL, 0, 0, owner));
        Require(scene.system && scene.system->mSlot == slot, "Owners did not reuse the same cluster slot");
    };
    createCrumb(ParticleOwner::Object);
    Require(holder.mClusters.NextSceneSlot(0) == ParticleClusterPool::InvalidID,
        "An attachment was scheduled for a second update");
    Require(holder.BoardDrawSlots().empty() && holder.NutCrumbDrawSlots(4).empty(),
        "attached crumb still draws through Board");
    scene.system->ReturnToScene();
    Require(holder.mClusters.NextSceneSlot(0) == slot, "Detached crumb did not resume scene updates");
    Require(holder.NutCrumbDrawSlots(4).size() == 1 &&
        holder.NutCrumbDrawSlots(4).front() == slot,
        "Detached crumb changed slot when returned to its row");
    createCrumb(ParticleOwner::Board);
    holder.RebuildBoardDrawSlots();
    Require(holder.mClusters.NextSceneSlot(0) == ParticleClusterPool::InvalidID &&
        holder.NutCrumbDrawSlots(4).size() == 1, "Board owner lost its clock or draw group");
    createCrumb(ParticleOwner::Cutscene);
    holder.RebuildBoardDrawSlots();
    Require(holder.mClusters.NextSceneSlot(0) == ParticleClusterPool::InvalidID,
        "Rebuilding draw groups changed the cutscene clock");
    Require(holder.BoardDrawSlots().size() == 1 && holder.NutCrumbDrawSlots(4).empty(),
        "cutscene attachment must remain in the ordinary Board list after rebuild");

    auto id = scene.system->ID();
    Require(holder.FindCluster(id) == scene.system, "Group ID does not resolve to its leader");
    auto owned = id;
    holder.ReleaseOwned(owned);
    Require(owned == PARTICLECLUSTERID_NULL && !holder.FindCluster(id), "Released head remained live");
    Require(holder.BoardDrawSlots().empty(), "dead particle still draws through Board");
    crumb = {};
    scene.system = holder.FindCluster(holder.AllocParticleCluster(100, 200, BoardDrawPlacement::BeforeBackdrop(),
        scene.effect, 0));
    holder.ReleaseOwned(owned);
    Require(holder.FindCluster(id) == scene.system, "Repeated cleanup destroyed a replacement");
    Require(holder.BoardDrawSlots().size() == 1 && holder.BoardDrawSlots().front() == slot,
        "recycled particle did not regain its drawing entry");
}

void TestCustomParticleTracks()
{
    FloatParameterTrackNode fast{0, 150, 150, 1, 1};
    FloatParameterTrackNode longer{0, 80, 80, 1, 1};
    Scene scene(-1, false, 20);
    scene.values[1].mLow = scene.values[1].mHigh = 20;
    StepSystem(scene.system, 50'000'000, 50'000'000);
    auto* emitter = scene.Emitter();
    auto* original = emitter->ParticleRosterParticleAt(0);
    Require(original && original->mParticleDurationNs == 200'000'000, "Initial lifetime");
    Require(scene.holder.mParticles.Size() == 1,
        "Only one live birth should occupy the pool");
    scene.emitter.mSpawnRate = {&fast, 1};
    scene.emitter.mParticleDuration = {&longer, 1};
    StepSystem(scene.system, 100'000'000, 150'000'000);
    Require(emitter->ParticleRosterCount() == 16 && emitter->ParticleRosterParticleAt(0) == original &&
        original->mParticleDurationNs == 200'000'000 &&
        emitter->ParticleRosterParticleAt(15)->mParticleDurationNs == 800'000'000,
        "Rebinding custom tracks changed a survivor or clipped later births");
    for (int i = 2; i <= 8; ++i)
        StepSystem(scene.system, 100'000'000, i * 100'000'000LL + 50'000'000);
    Require(emitter->ParticleRosterCount() == 120 && scene.holder.mParticles.Size() == 120,
        "Custom tracks lost live births");
    emitter->DeleteAll();
    scene.emitter.mSpawnRate = {scene.values + 2, 1};
    scene.emitter.mParticleDuration = {scene.values + 1, 1};
    Require(scene.Spawn() && scene.holder.mParticles.Size() == 1,
        "An empty emitter must use its current tracks on reallocation");
}

void TestParticleHoles()
{
    Scene scene;
    auto* emitter = scene.Emitter();
    auto& pool = scene.holder.mParticles;
    scene.values[5].mLow = scene.values[5].mHigh = 6;
    emitter->UpdateSpawning(0, OwnerTime(scene.system));
    scene.values[5].mLow = scene.values[5].mHigh = -1;
    ParticleID ids[6]{};
    emitter->CollectParticleIDs(ids);
    Require(pool.Size() == 6 && scene.data.mLiveParticles == 6 && emitter->mParticleFirst == ids[5],
        "Births must prepend individual slots");
    emitter->DeleteParticle(scene.holder.FindParticle(ids[2]));
    Require(!scene.holder.FindParticle(ids[2]) && scene.data.mLiveParticles == 5,
        "Released particle is still visible");
    Require(std::get<ParticleLinks>(pool[ids[3]]).next == ids[1] &&
        std::get<ParticleLinks>(pool[ids[1]]).previous == ids[3], "Middle deletion broke the roster");
    auto* reused = scene.Spawn();
    Require(reused && pool.IndexOf(reused) == ids[2], "Lowest hole not reused");
    Require(emitter->mParticleFirst == ids[2] && Links(reused).previous == NO_PARTICLE_SLOT &&
        Links(reused).next == ids[5] && std::get<ParticleLinks>(pool[ids[5]]).previous == ids[2],
        "Reused slot was not prepended");
    for (int i = 0; i < 5; ++i)
        Require(emitter->ParticleRosterIDAt(i) == ids[i < 2 ? i : i + 1], "Survivor changed order");
    const auto duration = emitter->ParticleRosterParticleAt(0)->mParticleDurationNs;
    StepSystem(scene.system, duration, OwnerTime(scene.system) + duration);
    Require(!pool.Size() && !scene.data.mLiveParticles && !emitter->mParticleCount, "Expired run leaked slots");
}

void TestParticleInstanceScale()
{
    Scene scene(-1, false, 0, true);
    auto& holder = scene.holder;
    FloatParameterTrackNode ramp[]{{0, 3, 3, 1, 1}, {1, 13, 13, 1, 1}};
    FloatParameterTrackNode minimum{0, 3.75f, 3.75f, 1, 1};
    FloatParameterTrackNode total{0, 2.75f, 2.75f, 1, 1};
    Field(scene, FIELD_POSITION, 0, 4);
    scene.fields[0].mX = {ramp, 2};
    scene.emitter.mSpawnMinActive = {&minimum, 1};
    scene.emitter.mSpawnMaxLaunched = {&total, 1};
    const auto create = [&](unsigned flags, float scale) {
        holder.FreeParticleCluster(scene.system->ID());
        scene.emitter.mParticleFlags = flags;
        scene.system = holder.FindCluster(holder.AllocParticleCluster(100, 200, BoardDrawPlacement::BeforeBackdrop(),
            scene.effect, 0, 0, ParticleOwner::Board, scale));
        OwnerTime(scene.system) = 0;
    };
    constexpr auto position = 1u << PARTICLE_SCALE_POSITION_X;
    constexpr auto count = 1u << PARTICLE_SCALE_SPAWN_COUNT;
    for (unsigned flags : {0u, position, count, position | count})
    {
        create(flags, 2.0f);
        auto* emitter = scene.Emitter();
        Require(emitter->ParticleRosterCount() == (flags & count ? 6 : 2), "Initial count or limit scaled after truncation");
        auto* p = emitter->ParticleRosterParticleAt(0);
        const float k = flags & position ? 2.0f : 1.0f;
        Near(p->mPosition.x, 100 + 3 * k, "Initial position scale");
        Near(p->mPosition.y, 204, "Instance scale changed Y");
        StepSystem(scene.system, 100'000'000, 100'000'000);
        Near(p->mPosition.x, 100 + k * FloatTrackEvaluate(scene.fields[0].mX, p->mLifeFraction, 0),
             "Position delta scale");
        Require(emitter->mScaleOverride == 1.0f, "Instance scale changed sprite scale");
    }
    scene.system->FadeEmitterTo(0, 1, OwnerTime(scene.system));
    Require(scene.system->FindEmitter(1) && scene.system->FindEmitter(1)->mInstanceScale == 2.0f,
            "Deferred emitter lost the cluster parameter");
    create(count, 0.5f);
    Require(scene.Emitter()->ParticleRosterCount() == 1, "Fractional instance count");
    create(count, 1.0f);
    Require(scene.Emitter()->ParticleRosterCount() == 2, "Unit scale changed legacy truncation on reuse");
    scene.emitter.mSpawnMaxLaunched = {};
    create(count, 2.0f);
    Require(scene.Emitter()->ParticleRosterCount() == 8, "Unexpected launch limit on absent track");
    create(count, 100.0f);
    Require(scene.Emitter()->ParticleRosterCount() == MAX_PARTICLES_PER_EMITTER, "Emitter limit exceeded");
}

void TestMinimumActiveAtExpiry()
{
    // Match PlantingPool: the entire batch expires with its emitter.
    for (const auto overshoot : {0, 1'000'000})
    {
        Scene scene;
        auto* emitter = scene.Emitter();
        FloatParameterTrackNode minimum{0.0, 16, 16, 1, 1};
        scene.emitter.mSpawnMinActive = {&minimum, 1};
        scene.emitter.mParticleDuration = scene.emitter.mSystemDuration;
        emitter->UpdateSpawning(0, 0);
        const auto duration = emitter->mSystemDurationNs;
        Require(emitter->ParticleRosterCount() == 16, "minimum-active birth");

        StepSystem(scene.system, duration, duration);
        Require(scene.Emitter() == emitter && emitter->ParticleRosterCount() == 16 && emitter->mParticlesSpawned == 32,
            "a looping emitter must refill on wrap");

        scene.emitter.mParticleFlags = 0;
        const auto random = scene.system->mRandomState;
        Require(scene.system->Update(duration + overshoot, 2 * duration + overshoot, duration) &&
            scene.holder.FindCluster(scene.system->ID()) == scene.system, "Natural completion must leave reclamation to the caller");
        Require(!scene.holder.mEmitters.Size() &&
            scene.system->mRandomState == random, "expired emitter refilled before cleanup");
        scene.holder.FreeParticleCluster(scene.system->ID());
        Require(!scene.holder.mEmitters.Size() && !scene.holder.mParticles.Size() && !scene.data.mLiveParticles,
            "Expired batch still alive");
    }
}

void TestPendingParticleDeletion()
{
    // The source runs before the target removes a fading particle.
    Scene scene(-1, false, 0, true);
    auto* source = scene.Emitter();
    const auto targetSlot = scene.system->AppendEmitter();
    Require(targetSlot != ParticleEmitterPool::InvalidID, "Failed to append emitter");
    auto* target = &scene.holder.mEmitters[targetSlot];
    target->TodEmitterInitialize(100, 200, scene.system, 0, 1);
    scene.values[5].mLow = scene.values[5].mHigh = 6;
    source->UpdateSpawning(0, 0);
    scene.values[5].mLow = scene.values[5].mHigh = -1;
    Require(source->ParticleRosterCount() == 6,
        "expected six live source slots");
    ParticleID ids[6];
    source->CollectParticleIDs(ids);
    source->CrossFadeEmitter(target->mLocalSlot, 0);
    Require(target->ParticleRosterCount() == 6, "crossfade lost particles");
    for (int i = 0; i < 6; ++i)
    {
        auto* destination = target->ParticleRosterParticleAt(i);
        auto* fading = scene.holder.FindParticle(ids[5 - i]);
        Require(Links(destination).fadeSource == ids[5 - i] &&
            Links(fading).fadeTarget == scene.holder.mParticles.IndexOf(destination), "fade order changed");
    }

    target->ParticleRosterParticleAt(0)->mParticleDurationNs = 10'000'000;
    StepSystem(scene.system, 10'000'000, 10'000'000);
    auto& pool = scene.holder.mParticles;
    Require(!scene.holder.FindParticle(ids[5]) && source->ParticleRosterCount() == 5, "pending tail survived expiry");
    for (int i = 0; i < 5; ++i)
    {
        auto* survivor = scene.holder.FindParticle(ids[i]);
        Require(survivor->mLifeFraction ==
            10'000'000.0 / survivor->mParticleDurationNs, "pending survivor skipped after tail deletion");
    }

    auto* fading = scene.holder.FindParticle(ids[0]);
    auto* destination = target->ParticleRosterParticleAt(4);
    Require(Links(destination).fadeSource == ids[0], "Missing fade pair");
    source->DeleteParticle(fading);
    Require(Links(destination).fadeSource == NO_PARTICLE_SLOT, "Source deletion left a stale link");
    auto* replacement = source->SpawnParticle(0, 1, 10'000'000);
    Require(replacement && scene.holder.FindParticle(ids[0]) == replacement &&
        Links(replacement).fadeTarget == NO_PARTICLE_SLOT, "Reused particle inherited an old fade");
    const auto replacementID = pool.IndexOf(replacement);
    auto* remaining = target->ParticleRosterParticleAt(3);
    source->DeleteParticle(scene.holder.FindParticle(ids[1]));
    Require(Links(remaining).fadeSource == NO_PARTICLE_SLOT && target->UpdateParticle(remaining, 1, 10'000'001),
        "A removed fade source must unlink without killing its target");
    target->DeleteParticle(destination);
    Require(scene.holder.FindParticle(replacementID) == replacement, "Old fade target destroyed a reused particle");

    // A second fade can lead back to the original emitter through a different particle.
    auto* middle = target->ParticleRosterParticleAt(0);
    const auto middleSlot = pool.IndexOf(middle);
    const auto original = Links(middle).fadeSource;
    const auto before = pool.Size();
    scene.emitter.mCrossFadeDuration = {scene.values, 1};
    Require(original != NO_PARTICLE_SLOT && target->CrossFadeParticle(middle, source, 10'000'001),
        "Cannot extend the fade chain");
    const auto last = Links(middle).fadeTarget;
    source->DeleteParticle(scene.holder.FindParticle(last));
    Require(!pool.IsAllocated(last) && !pool.IsAllocated(middleSlot) && !pool.IsAllocated(original) &&
        pool.Size() == before - 2 && scene.holder.FindParticle(replacementID) == replacement,
        "Cascade deleted the wrong particles");
}

void TestParticleCapacity()
{
    {
        Scene burst(-1, false, 150);
        auto* emitter = burst.Emitter();
        emitter->UpdateSpawning(5'000'000'000ULL, 5'000'000'000LL);
        Require(emitter->ParticleRosterCount() == 128 && emitter->mParticlesSpawned == 128 && burst.holder.mParticles.Size() == 128,
            "Long step must cap the burst at 128");
        auto* lower = emitter->ParticleRosterParticleAt(63);
        auto* upper = emitter->ParticleRosterParticleAt(64);
        emitter->DeleteParticle(lower);
        emitter->DeleteParticle(upper);
        emitter->UpdateSpawning(0, 5'000'000'000LL);
        Require(emitter->ParticleRosterCount() == 126, "Dropped births must not become debt");
        burst.values[5].mLow = burst.values[5].mHigh = 200;
        emitter->UpdateSpawning(0, 5'000'000'000LL);
        Require(emitter->ParticleRosterCount() == 128 && emitter->ParticleRosterIDAt(126) == 63 &&
            emitter->ParticleRosterIDAt(127) == 64, "Refill across slots 63/64 failed");
    }
    Scene scene;
    auto& holder = scene.holder;
    constexpr int emitterCount = MAX_EMITTERS_PER_CLUSTER;
    constexpr int clusterCount = PARTICLE_POOL_CAPACITY / (emitterCount * MAX_PARTICLES_PER_EMITTER);
    static_assert(clusterCount * emitterCount * MAX_PARTICLES_PER_EMITTER == PARTICLE_POOL_CAPACITY);
    static_assert(ParticleLayout::totals.emitter >= emitterCount);
    auto* defs = scene.definitions;
    Require(defs == ParticleLayout::emitters, "Capacity fixture must own the first range");
    std::fill_n(defs, emitterCount, scene.emitter);
    scene.definition.mEmitterDefCount = emitterCount;
    std::array<TodParticleCluster*, clusterCount> clusters;
    for (auto& cluster : clusters)
    {
        cluster = holder.FindCluster(holder.AllocParticleCluster(100, 200,
            BoardDrawPlacement::BeforeBackdrop(), scene.effect, 0));
        Require(cluster != nullptr, "Cannot create capacity fixture");
        for (int i = 0; i < emitterCount; ++i)
        {
            auto* emitter = cluster->EmitterRosterEmitterAt(i);
            for (unsigned j = 0; j < MAX_PARTICLES_PER_EMITTER; ++j)
                Require(emitter->SpawnParticle(0, 1, 0) != nullptr, "Particle capacity lost");
            Require(!emitter->SpawnParticle(0, 1, 0), "Exceeded emitter limit");
        }
    }
    RequireExhausted([&] { scene.Spawn(); });
    Require(holder.mParticles.Size() == PARTICLE_POOL_CAPACITY &&
            scene.data.mPeakParticles == PARTICLE_POOL_CAPACITY, "Pool overflow or incorrect peak");
    auto* cluster = clusters.back();
    auto* last = cluster->EmitterRosterEmitterAt(emitterCount - 1);
    const auto expired = last->ParticleRosterIDAt(0);
    const auto surviving = last->ParticleRosterIDAt(MAX_PARTICLES_PER_EMITTER - 1);
    while (last->ParticleRosterCount() > 32)
        last->DeleteParticle(last->ParticleRosterParticleAt(0));
    Require(!holder.FindParticle(expired) && last->ParticleRosterIDAt(31) == surviving,
            "Shrinking a roster changed particle identity");
    Require(last->SpawnParticle(0, 1, 0) && last->ParticleRosterIDAt(31) == surviving &&
        last->mParticleFirst == expired && holder.FindParticle(expired), "Filling a lower hole moved a surviving particle");
    (void)cluster->Update(1, 1, 0);
    for (auto* group : clusters) holder.FreeParticleCluster(group->ID());
    Require(!holder.mParticles.Size() &&
            scene.data.mPeakParticles == PARTICLE_POOL_CAPACITY, "Particle teardown or peak lost");
}

void TestEmitterSlotOrder()
{
    Scene scene;
    auto& pool = scene.holder.mEmitters;
    scene.holder.FreeParticleCluster(scene.system->ID());
    static_assert(ParticleLayout::totals.emitter >= MAX_EMITTERS_PER_CLUSTER);
    auto* defs = scene.definitions;
    Require(defs == ParticleLayout::emitters, "Capacity fixture must own the first range");
    std::fill_n(defs, MAX_EMITTERS_PER_CLUSTER, scene.emitter);
    auto create = [&](int count, ParticleOwner owner = ParticleOwner::Scene) {
        scene.definition.mEmitterDefCount = count;
        return scene.holder.FindCluster(scene.holder.AllocParticleCluster(100, 200, BoardDrawPlacement::BeforeBackdrop(),
            scene.effect, 0, 0, owner));
    };
    for (unsigned count = 1; count <= MAX_EMITTERS_PER_CLUSTER; ++count)
    {
        auto* system = create(count);
        Require(system && system->mEmitterCount == count, "Emitter count changed");
        Require(pool.Size() == count, "Reserved extra emitter slots");
        for (unsigned i = 0; i < count; ++i)
            Require(system->EmitterRosterEmitterAt(i)->EmitterDefinition() == &defs[i], "Emitter order changed");
        if (count == MAX_EMITTERS_PER_CLUSTER)
            Require(system->AppendEmitter() == pool.InvalidID, "Exceeded cluster limit");
        scene.holder.FreeParticleCluster(system->ID());
        Require(!pool.Size(), "Emitter block leaked");
    }

    for (unsigned i = 0; i < PARTICLE_CLUSTER_CAPACITY; ++i)
        Require(create(1, i % 2 ? ParticleOwner::Object : ParticleOwner::Scene), "Cluster capacity lost");
    unsigned expectedSlot = 0;
    for (const auto slot : scene.holder.BoardDrawSlots())
    {
        Require(slot == expectedSlot, "Scene particle order changed across pages");
        Require(scene.holder.mClusters.NextSceneSlot(slot ? slot - 1 : 0) == slot,
            "Scene update index lost a slot across page boundaries");
        expectedSlot += 2;
    }
    Require(expectedSlot == PARTICLE_CLUSTER_CAPACITY, "Particle index skipped a page");
    RequireExhausted([&] { create(1); });
    RequireExhausted([&] { create(1, ParticleOwner::Object); });
    Require(pool.Size() == PARTICLE_CLUSTER_CAPACITY, "Cluster owners exceeded the shared limit");
    scene.holder.FreeParticleCluster(static_cast<ParticleClusterID>(1));
    auto* reused = create(1);
    Require(reused && reused->mSlot == 1 && !reused->mIsAttachment && reused->mAttachment == NO_ATTACHMENT,
        "An independent cluster could not reuse the released attachment slot");
    scene.holder.ClearParticleClusters();
    for (unsigned i = 0; i < PARTICLE_EMITTER_CAPACITY; ++i)
        Require(pool.Alloc() == i, "Emitter capacity lost");
    RequireExhausted([&] { create(1); });
    pool.Free(0);
    RequireExhausted([&] { create(2); });
    Require(pool.Size() == PARTICLE_EMITTER_CAPACITY - 1 && !scene.holder.mClusters.Size(),
        "Partial creation leaked slots");
    for (unsigned i = 2; i < PARTICLE_EMITTER_CAPACITY; i += 2)
        Require(pool.Free(i), "Cannot scatter slots");
    auto* scattered = create(4);
    Require(scattered && pool.Size() == PARTICLE_EMITTER_CAPACITY / 2 + 4, "Could not reuse scattered holes");
    scene.holder.FreeParticleCluster(scattered->ID());
    for (unsigned i = 1; i < PARTICLE_EMITTER_CAPACITY; i += 2)
        Require(pool.Free(i), "Freed another owner's slot");
    auto* system = create(4);
    Require(system && pool.Size() == 4, "Cannot reuse coalesced space");

    // Keep two equal-layer groups alive while replacing another block.
    auto* middle = create(4);
    auto* last = create(4);
    Require(middle && last, "Could not allocate peer blocks");
    const auto firstID = system->ID(), lastID = last->ID();
    const auto drawOrder = [&] {
        std::vector<ParticleClusterID> ids;
        for (auto slot : scene.holder.BoardDrawSlots())
            ids.push_back(scene.holder.mClusters[slot].ID());
        return ids;
    };
    const auto initial = drawOrder();
    Require(initial.size() == 3 && firstID == scene.holder.mClusters.IndexOf(system),
        "Cluster ID must resolve independently");
    for (unsigned i = 0; i < 3; ++i)
    {
        defs[i].mParticleFlags = 0;
        system->EmitterRosterEmitterAt(i)->mSystemDurationNs = i ? 10'000'000 : 20'000'000;
    }
    auto expected = initial;
    for (std::int64_t frame = 1; frame <= 256; ++frame)
    {
        const auto retired = middle->ID();
        scene.holder.FreeParticleCluster(middle->ID());
        middle = create(4);
        Require(middle && middle->mSlot == retired &&
            scene.holder.FindCluster(retired) == middle, "Reused head failed to resolve");
        std::replace(expected.begin(), expected.end(), retired, middle->ID());
        scene.holder.ForEachCluster([&](TodParticleCluster& group) {
            if (group.Update(10'000'000, frame * 10'000'000, (frame - 1) * 10'000'000)) scene.holder.FreeParticleCluster(group.ID());
        });
        Require(system->mEmitterCount == (frame == 1 ? 2 : 1) &&
            system->EmitterRosterEmitterAt(0)->mLocalSlot == (frame == 1 ? 0 : 3) &&
            system->FindEmitter(3)->mNextEmitter == NO_PARTICLE_SLOT, "Unlinked wrong emitter");
        Require(drawOrder() == expected && scene.holder.FindCluster(firstID) == system &&
            scene.holder.FindCluster(lastID) == last, "Replacing a peer moved a surviving group");
    }
    defs[3].mParticleFlags = 0;
    system->FindEmitter(3)->mSystemDurationNs = 2'570'000'000;
    Require(system->Update(10'000'000, 2'570'000'000, 2'560'000'000) &&
        system->mFirstEmitter == NO_PARTICLE_SLOT, "Empty chain did not report completion");
    scene.holder.RebuildBoardDrawSlots();
    Require(drawOrder() == expected, "Rebuilding the draw list changed layer order");
    scene.holder.ClearParticleClusters();
    Require(!pool.Size() && scene.holder.BoardDrawSlots().empty(), "Clearing skipped a dead emitter head");
}

void TestParticleColumnOwnership()
{
    Scene first, second;
    auto* a=first.Spawn(); auto* b=second.Spawn();
    auto& ah=*first.system->mParticleHolder;
    auto& bh=*second.system->mParticleHolder;
    const auto as=ah.mParticles.IndexOf(a), bs=bh.mParticles.IndexOf(b);
    Require(as==bs, "isolation fixture did not use matching slots");
    a->mBirthTimeNs=-100; a->mParticleDurationNs=1'000;
    b->mBirthTimeNs=-700; b->mParticleDurationNs=1'000;
    RefreshParticleLifeFraction(*a,0); RefreshParticleLifeFraction(*b,0);
    Require(a->mLifeFraction==.1 && b->mLifeFraction==.7,
        "independent particle pools shared a life fraction");
    auto* ae=first.Emitter(); auto* be=second.Emitter();
    ae->mBirthTimeNs=-200; ae->mSystemDurationNs=1'000;
    be->mBirthTimeNs=-800; be->mSystemDurationNs=1'000;
    RefreshParticleLifeFraction(*ae,0); RefreshParticleLifeFraction(*be,0);
    Require(ae->mLifeFraction==.2 && be->mLifeFraction==.8,
        "independent emitter pools shared a life fraction");
    TodParticleHolder alias(ah.mData);
    Require(alias.mClusters.IsAllocated(first.system->ID()) &&
        &alias.mParticles.Interpolation(as) == &a->Interpolation() &&
        &alias.mEmitters.Interpolation(ah.mEmitters.IndexOf(ae)) == &ae->Interpolation() &&
        &a->Interpolation() != &b->Interpolation() && &ae->Interpolation() != &be->Interpolation(),
        "Runtime columns lost their pool ownership");
    first.system->mParticleHolder=&alias;
    RefreshParticleLifeFraction(*a,400);
    first.system->mParticleHolder=&ah;
    Require(a->mLifeFraction==.5,
        "holders borrowing the same pool did not share cache");
    first.Emitter()->DeleteAll();
    auto* recycled=first.Spawn();
    Require(ah.mParticles.IndexOf(recycled)==as &&
        recycled->mLifeFraction==0,
        "recycled particle slot retained old life cache");
    const auto emitterSlot=ah.mEmitters.IndexOf(first.Emitter());
    ah.FreeParticleCluster(first.system->ID());
    Require(!alias.mClusters.Size() &&
        alias.BoardDrawSlots().empty(), "Cluster release left borrowed indexes populated");
    first.system=ah.FindCluster(ah.AllocParticleCluster(100,200,BoardDrawPlacement::BeforeBackdrop(),first.effect, 0));
    Require(ah.mEmitters.IndexOf(first.Emitter())==emitterSlot &&
        first.Emitter()->mLifeFraction==0,
        "recycled emitter slot retained old life cache");
}

void TestAbsoluteBirthClock()
{
    Scene scene;
    auto* p = scene.Spawn();
    p->mVelocity = {2, 0};
    p->mPosition = {0, 0};
    const auto birth = p->mBirthTimeNs;
    // Lifetime follows the supplied timestamp, while velocity integration uses delta.
    StepSystem(scene.system, 1'000'000, birth + 50'000'000);
    Require(p->mBirthTimeNs == birth &&
        ParticleLifeAgeAt(OwnerTime(scene.system), p->mBirthTimeNs, p->mParticleDurationNs) == 50'000'000,
        "lifetime accumulated delta instead of sampling the supplied timestamp");
    Near(p->mPosition.x, .2f, "simulation ignored the supplied integration delta");
    const auto emitterBirth = scene.Emitter()->mBirthTimeNs;
    scene.system->mDontUpdate = true;
    StepSystem(scene.system, 100'000'000, birth + 150'000'000);
    Require(p->mBirthTimeNs == birth + 100'000'000 &&
        scene.Emitter()->mBirthTimeNs == emitterBirth + 100'000'000,
        "local freeze did not translate birth origins");
    scene.system->mDontUpdate = false;
    StepSystem(scene.system, 1'000'000, birth + 151'000'000);
    Require(ParticleLifeAgeAt(OwnerTime(scene.system), p->mBirthTimeNs, p->mParticleDurationNs) == 51'000'000,
        "local freeze replayed elapsed wall time");
    StepSystem(scene.system, 0, birth + 500'000'000);
    Require(ParticleLifeAgeAt(OwnerTime(scene.system), p->mBirthTimeNs, p->mParticleDurationNs) == 51'000'000,
        "paused board clock translation changed particle age");
}

void TestContinuation()
{
    Scene original(0, true), resumed(0, true);
    std::uint32_t random = 1;
    Advance(original, 123'456'789, 144, random);
    auto* from = original.Emitter();
    auto* to = resumed.Emitter();
    to->DeleteAll();
    for (int i = 0; i < from->ParticleRosterCount(); ++i)
    {
        auto* copy = resumed.Spawn();
        *copy = *from->ParticleRosterParticleAt(i);
        copy->mParticleEmitter = to;
    }
    to->mBirthTimeNs = from->mBirthTimeNs;
    OwnerTime(resumed.system) = OwnerTime(original.system);
    RefreshParticleLifeFraction(*to, OwnerTime(resumed.system));
    for (int i=0; i<to->ParticleRosterCount(); ++i)
        RefreshParticleLifeFraction(*to->ParticleRosterParticleAt(i), OwnerTime(resumed.system));
    to->mSystemPositionOriginX = from->mSystemPositionOriginX;
    to->mSystemPositionOriginY = from->mSystemPositionOriginY;
    to->mSystemPositionBound = from->mSystemPositionBound;
    to->mSpawnRemainder = from->mSpawnRemainder;
    to->mParticlesSpawned = from->mParticlesSpawned;
    to->mSystemCenter = from->mSystemCenter;
    resumed.system->mRandomState = original.system->mRandomState;
    to->mInterpolationSeed = from->mInterpolationSeed;
    to->Interpolation() = {};
    std::vector<ParticleID> roster(to->ParticleRosterCount());
    to->CollectParticleIDs(roster.data());
    for (const auto id : roster)
        resumed.holder.FindParticle(id)->Interpolation() = {};
    to->RestoreInterpolation(roster, resumed.holder.mEmitters.IndexOf(to));
    const auto& expected = from->Interpolation();
    const auto& actual = to->Interpolation();
    Require(expected.values == actual.values,
        "emitter interpolation changed after restore");
    Require(Snapshot(resumed) == Snapshot(original), "copied continuation state differs");
    for (auto delta : {1ULL, 1'234'567ULL, 35'555'555ULL})
    {
        StepSystem(original.system, delta, ReanimClock::Add(OwnerTime(original.system), static_cast<std::int64_t>(delta)));
        StepSystem(resumed.system, delta, ReanimClock::Add(OwnerTime(resumed.system), static_cast<std::int64_t>(delta)));
        Require(Snapshot(resumed) == Snapshot(original), "particle state failed saved-field continuation");
    }
}
}

int main()
{
    try
    {
        FloatParameterTrackNode rationalNodes[]{
            {0.0, 0, 0, 1, 1}, {1.0 / 3.0, 1, 1, 1, 1},
            {1.0, 2, 2, 1, 1}};
        FloatParameterTrack rational{rationalNodes, 3};
        Require(FloatTrackEvaluate(rational, 1.0 / 3.0, 0.0f) == 1.0f,
            "implicit third was rounded to thousandths");
        Require(FloatTrackEvaluate(rational, 2.0 / 3.0, 0.0f) == 1.5f,
            "rational-node interpolation changed");
        FloatParameterTrackNode preciseNode[]{ {0.0, 0.123456789f, 0.123456789f, 1, 1} };
        FloatParameterTrack precise{preciseNode, 1};
        Require(FloatTrackEvaluate(precise, 0.5, 0.0f) == 0.123456789f,
            "ordinary authored float was quantized to thousandths");
        // Expected values were calculated independently with arbitrary-precision
        // integer arithmetic from the exact IEEE-754 source bits.
        const struct { std::uint32_t rateBits; std::int64_t elapsed, phase; } phaseCases[]{
            {1071675952U, 1'234'567'891, 165'097'348'195},
            {3219159600U, 1'234'567'891, 834'902'651'805},
            {1071675952U, 9'007'199'254'740'993, 340'051'457'753},
            {3219159600U, 9'223'372'036'854'775'807, 787'309'057'754},
            {507307272U, 9'223'372'036'854'775'807, 92},
            {1621981420U, 9'223'372'036'854'775'807, 150'357'504'000},
            {1U, 9'223'372'036'854'775'807, 0}
        };
        for (const auto& test : phaseCases)
        {
            preciseNode[0].mLow = preciseNode[0].mHigh = std::bit_cast<float>(test.rateBits);
            TodParticle clock{};
            clock.mAnimationBirthTimeNs = 0 - (test.elapsed);
            clock.mAnimationSampleIntegral = 17;
            Require(TodParticleAnimationPhase(clock, precise, 0) ==
                (test.phase + 17) % 1'000'000'000'000LL,
                "constant float animation rate lost precision in total elapsed phase");
        }
        TestDiscreteMotion();
        TestActualDelta();
        TestLifetimesAndTracks();
        TestExplicitParticleTime();
        TestEmission();
        TestExplicitFadeOut();
        TestEmitterUpdateOrder();
        TestCrossfade();
        TestSystemPositionDeltas();
        TestContinuation();
        TestAbsoluteBirthClock();
        TestLifeFractionRefresh();
        TestParticleColumnOwnership();
        TestCustomParticleTracks();
        TestParticleHoles();
        TestParticleInstanceScale();
        TestMinimumActiveAtExpiry();
        TestPendingParticleDeletion();
        TestParticleCapacity();
        TestEmitterSlotOrder();
        TestBoardDrawSlots();
        std::cout << "Particle v7 production runtime: actual-delta fields, ns lifetimes, "
            "8-schedule exact constant emission, zero/pause/input behavior, endpoint "
            "crossfades, continuation and exact long-time animation phase passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "FAIL particle v7: " << error.what() << '\n';
        return 1;
    }
}
