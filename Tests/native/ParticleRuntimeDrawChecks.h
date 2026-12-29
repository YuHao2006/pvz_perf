#include "ReanimClock.h"
#pragma once
#include "ParticleDrawReference.h"
#include <algorithm>
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

// Check the original full draw order independently of the generated compact maps.
inline void CheckParticleWeights(TodParticleEmitter& emitter, TodParticle& particle, ParticleID id)
{
    const auto& def = *emitter.EmitterDefinition();
    const std::array systemTracks{
        &def.mSpawnRate, &def.mSpawnMinActive, &def.mSpawnMaxActive, &def.mSpawnMaxLaunched,
        &def.mEmitterPath, &def.mSystemRed, &def.mSystemGreen, &def.mSystemBlue,
        &def.mSystemAlpha, &def.mSystemBrightness};
    const std::array particleTracks{
        &def.mParticleRed, &def.mParticleGreen, &def.mParticleBlue, &def.mParticleAlpha,
        &def.mParticleBrightness, &def.mParticleSpinSpeed, &def.mParticleSpinAngle,
        &def.mParticleScale, &def.mParticleStretch, &def.mCollisionReflect, &def.mCollisionSpin,
        &def.mClipTop, &def.mClipBottom, &def.mClipLeft, &def.mClipRight, &def.mAnimationRate};
    static_assert(systemTracks.size() == NUM_SYSTEM_TRACKS && particleTracks.size() == NUM_PARTICLE_TRACKS);

    auto next = [](std::uint32_t& seed) { return seed = seed * 1664525u + 1013904223u; };
    emitter.mInterpolationSeed = 0xab012345u;
    constexpr std::uint32_t particleSeed = 0x98765432u;
    particle.mRandomSeed = particleSeed;
    for (int i = 0; i < 2 * def.mParticleFields.count + NUM_PARTICLE_TRACKS + 5; ++i)
        next(particle.mRandomSeed);
    emitter.RestoreInterpolation(std::span(&id, 1), emitter.mParticleCluster->mParticleHolder->mEmitters.IndexOf(&emitter));

    auto check = [&](const auto& cache, const auto& fields, const auto& tracks, std::uint32_t seed) {
        auto channel = [&](const FloatParameterTrack& track, unsigned index) {
            const float expected = static_cast<float>(next(seed) >> 8) * 0x1p-24f;
            for (int i = 0; i < track.mCountNodes; ++i)
                if (track.mNodes[i].mLow != track.mNodes[i].mHigh &&
                    cache.Weight(emitter.mDefinitionIndex, index) != expected)
                    throw std::runtime_error("Particle weight changed for emitter " +
                        std::to_string(emitter.mDefinitionIndex) + " channel " + std::to_string(index));
        };
        unsigned index = static_cast<unsigned>(tracks.size());
        for (int i = 0; i < fields.count; ++i)
        {
            channel(fields.Fields[i].mX, index++);
            channel(fields.Fields[i].mY, index++);
        }
        for (unsigned i = 0; i < tracks.size(); ++i)
            channel(*tracks[i], i);
    };
    check(emitter.Interpolation(), def.mSystemFields, systemTracks, emitter.mInterpolationSeed);
    check(particle.Interpolation(), def.mParticleFields, particleTracks, particleSeed);
}

// Compare actual authored resources and the production CPU drawing path against
// the frozen pre-migration CPU renderer. The game never links this evaluator.
inline void ParticleRuntimeDrawChecks(Sexy::RenderInterface& render)
{
    using namespace Sexy;
    auto particleStorage = std::make_unique<TodParticleData>();
    auto& data = *particleStorage;
    data.Initialize();
    struct Dispose { TodParticleData& data; ~Dispose() { data.Dispose(); } } dispose{data};
    TodParticleHolder holder{&data};
    Image* target = render.CreateRenderImage(256, 256);
    struct Release { Image* image; ~Release() { delete image; } } release{target};
    unsigned cases = 0, visibleCases = 0;
    const auto compare = [&](TodParticle& particle, const std::string& name, bool cropped, bool transformed=false) {
        const auto draw = [&](bool reference) {
            {
                GpuImageDrawScope destination(render, target);
                Graphics graphics(target);
                graphics.mColor = Color::Black;
                graphics.FillRect(Rect(0,0,256,256));
                graphics.mTransX = .25f; graphics.mTransY = .375f;
                if (cropped) graphics.mClipRect = Rect(85,81,84,91);
                if (transformed)
                {
                    SexyMatrix3 overlay;
                    TodScaleTransformMatrix(overlay,11.25f,-7.5f,.8f,1.1f);
                    render.PushTransform(overlay,false);
                }
                if (reference)
                {
                    ParticleDrawReference::ParticleRenderParams params{};
                    ParticleDrawReference::GetRenderParams(&particle, &params, 0);
                    const Color color(
                        ClampInt(FloatRoundToInt(params.mRed),0,255),
                        ClampInt(FloatRoundToInt(params.mGreen),0,255),
                        ClampInt(FloatRoundToInt(params.mBlue),0,255),
                        ClampInt(FloatRoundToInt(params.mAlpha),0,255));
                    params.mPosX += graphics.mTransX; params.mPosY += graphics.mTransY;
                    auto* source = &particle;
                    if (!source->mParticleEmitter->EmitterDefinition()->mImageRectCount)
                        source = holder.FindParticle(ParticleDrawReference::Links(source).fadeSource);
                    TodQuadGroup triangles;
                    if (source && color.mAlpha > 0)
                        ParticleDrawReference::RenderParticle(&graphics, source, color, &params, &triangles, 0);
                    triangles.DrawGroup(&graphics);
                }
                else
                {
                    TodQuadGroup triangles;
                    particle.mParticleEmitter->DrawParticle(&graphics, &particle, &triangles,
                        0);
                    triangles.DrawGroup(&graphics);
                }
                if (transformed) render.PopTransform();
            }
            render.Flush();
            return render.ReadImagePixels(*target).pixels;
        };
        const auto expected = draw(true), actual = draw(false);
        unsigned severe = 0, visible = 0, maximum = 0;
        std::uint64_t error = 0;
        for (std::size_t i = 0; i < expected.size(); ++i)
        {
            unsigned pixelError = 0;
            visible += (expected[i] & 0xffffffu) != 0;
            for (unsigned shift : {0u,8u,16u})
            {
                const unsigned difference = unsigned(std::abs(
                    int((actual[i] >> shift) & 255) - int((expected[i] >> shift) & 255)));
                maximum = std::max(maximum,difference);
                pixelError = std::max(pixelError,difference);
                error += difference;
            }
            severe += pixelError > 3;
        }
        // The frozen evaluator and the production renderer can round raster edges differently.
        // Large errors are restricted to a few rasterization boundary pixels.
        if (severe > std::max(4u,visible/200) || error > std::max<std::uint64_t>(32,visible*4))
            throw std::runtime_error("CPU particle pixel mismatch: "+name+
                " severe="+std::to_string(severe)+" max="+std::to_string(maximum)+
                " total="+std::to_string(error)+" visible="+std::to_string(visible));
        ++cases; visibleCases += visible != 0;
    };
    for (int d = 0; d < GeneratedDefinitions::ActiveParticleCount; ++d)
    {
        auto& definition = GeneratedDefinitions::Particles[d];
        TodParticleCluster system;
        struct Unbind { TodParticleCluster& system; ~Unbind() { system.mParticleHolder=nullptr; } } unbind{system};
        system.mEffectType = static_cast<ParticleEffect>(d); system.mParticleHolder = &holder;
        for (int e = 0; e < definition.mEmitterDefCount; ++e)
        {
            auto& emitterDefinition = definition.mEmitterDefs[e];
            const unsigned emitterId = holder.mEmitters.Alloc();
            auto& emitter = holder.mEmitters[emitterId];
            emitter.mParticleCluster = &system; emitter.mDefinitionIndex = system.EmitterIndex(e);
            emitter.mSystemDurationNs = 1'000'000'000;
            RefreshParticleLifeFraction(emitter, 0);
            emitter.mBirthTimeNs = 0 - (370'000'003);
            RefreshParticleLifeFraction(emitter, 0);
            emitter.mColorOverride = Color::White; emitter.mScaleOverride = 1;
            emitter.mFrameOverride = -1;
            const auto slot = holder.mParticles.Alloc();
            auto& particle = *holder.FindParticle(slot);
            particle.mParticleEmitter = &emitter;
            CheckParticleWeights(emitter, particle, static_cast<ParticleID>(slot));
            particle.mPosition = {128.25f,127.75f}; particle.mSpinPosition = .37f;
            particle.mParticleDurationNs = 1'000'000'000;
            RefreshParticleLifeFraction(particle, 0);
            particle.mBirthTimeNs = 0 - (370'000'003);
            RefreshParticleLifeFraction(particle, 0);
            particle.mAnimationBirthTimeNs = 0 - (1'234'567'891);
            particle.mImageFrame = std::max(0,emitterDefinition.mImageFrames-1);
            const bool drawable = emitterDefinition.mImageRectCount &&
                !TestBit(emitterDefinition.mParticleFlags, PARTICLE_SOFTWARE_ONLY);
            for (unsigned variant = 0; drawable && variant < definition.mVariantCount; ++variant)
            {
                system.mVariant = variant;
                const auto name = std::to_string(d)+"/"+std::to_string(e)+"/"+std::to_string(variant);
                compare(particle,name,false);
                if (cases%13 == 0) compare(particle,name+" clipped",true);
                if (cases%47 == 0) compare(particle,name+" overlay",true,true);
            }
            holder.mParticles.Free(slot);
            holder.mEmitters.Free(emitterId);
        }
    }
    bool testedChain=false, testedFallback=false;
    for (int d=0;d<GeneratedDefinitions::ActiveParticleCount && (!testedChain || !testedFallback);++d)
    {
        auto& definition=GeneratedDefinitions::Particles[d];
        for(int root=0;root<definition.mEmitterDefCount && (!testedChain || !testedFallback);++root)
            for(int source=0;source<definition.mEmitterDefCount && (!testedChain || !testedFallback);++source)
            {
                auto& to=definition.mEmitterDefs[root];
                auto& from=definition.mEmitterDefs[source];
                if(root==source || !from.mImageRectCount ||
                    !ParticleDrawReference::RenderData(to).mRenderTrackMask ||
                    TestBit(from.mParticleFlags,PARTICLE_FULLSCREEN) ||
                    TestBit(to.mParticleFlags,PARTICLE_SOFTWARE_ONLY) ||
                    TestBit(from.mParticleFlags,PARTICLE_SOFTWARE_ONLY)) continue;
                const bool fallback=to.mImageRectCount==0;
                if((fallback&&testedFallback)||(!fallback&&testedChain))continue;
                TodParticleCluster system;
                struct Unbind { TodParticleCluster& system; ~Unbind() { system.mParticleHolder=nullptr; } } unbind{system};
                system.mEffectType = static_cast<ParticleEffect>(d);system.mParticleHolder=&holder;
                TodParticleEmitter* emitters[3];
                for (unsigned i = 0; i < 3; ++i)
                    emitters[i] = &holder.mEmitters[holder.mEmitters.Alloc()];
                for(int i=0;i<3;++i)
                {
                    auto& emitter=*emitters[i];
                    emitter.mDefinitionIndex=system.EmitterIndex(i==0?root:source);emitter.mParticleCluster=&system;
                    emitter.mSystemDurationNs=1'000'000'000;emitter.mBirthTimeNs = 0 - (370'000'003);
                    RefreshParticleLifeFraction(emitter, 0);
                    emitter.mColorOverride=Color::White;emitter.mScaleOverride=1;emitter.mFrameOverride=-1;
                    emitter.Interpolation().values.fill(.37f);
                }
                auto& rootParticle=*holder.FindParticle(holder.mParticles.Alloc());
                auto* middle=holder.FindParticle(holder.mParticles.Alloc());
                auto* older=holder.FindParticle(holder.mParticles.Alloc());
                TodParticle* particles[]{&rootParticle,middle,older};
                for(int i=0;i<3;++i)
                {
                    auto& p=*particles[i];p.mParticleEmitter=emitters[i];
                    p.mPosition={float(120+i*9),float(134-i*8)};
                    p.mSpinPosition=.17f+i*.11f;
                    p.mParticleDurationNs=1'000'000'000;p.mBirthTimeNs = 0 - (250'000'003);
                    RefreshParticleLifeFraction(p, 0);
                    p.mAnimationBirthTimeNs = 0 - (1'234'567'891);
                    p.mCrossFadeDurationNs=i?1'000'000'000:0;
                    p.Interpolation().values.fill(.41f);
                }
                const auto link = [&](TodParticle* destination, TodParticle* source) {
                    ParticleDrawReference::Links(destination).fadeSource = holder.mParticles.IndexOf(source);
                    ParticleDrawReference::Links(source).fadeTarget = holder.mParticles.IndexOf(destination);
                };
                link(&rootParticle, middle);
                link(middle, older);
                compare(rootParticle,"chain "+std::to_string(d)+(fallback?" source-frame fallback":""),true);
                holder.mParticles.Free(holder.mParticles.IndexOf(&rootParticle));
                holder.mParticles.Free(holder.mParticles.IndexOf(middle));
                holder.mParticles.Free(holder.mParticles.IndexOf(older));
                for (auto* emitter : emitters) holder.mEmitters.Free(holder.mEmitters.IndexOf(emitter));
                if(fallback)testedFallback=true;else testedChain=true;
            }
    }
    if(!testedChain || !testedFallback)
        throw std::runtime_error("CPU particle crossfade/source fallback coverage was empty");
    if (!cases || !visibleCases) throw std::runtime_error("CPU particle pixel coverage was empty");

    // DancerRise fades fine dirt at 92% and clumps at 97%. Sample the same
    // cluster twice, comparing the batch path with standalone particle draws.
    auto* rise = holder.FindCluster(holder.AllocParticleCluster(128, 128, BoardDrawPlacement::BeforeBackdrop(),
        ParticleEffect::PARTICLE_DANCER_RISE, 0));
    constexpr std::int64_t start = 1'900'000'000;
    constexpr std::int64_t step = 60'000'000;
    if (!rise || rise->EmitterRosterCount() != 2)
        throw std::runtime_error("Missing DancerRise emitters");
    if (rise->Update(start, start, 0)) throw std::runtime_error("DancerRise expired before sampling");
    for (int i = 0; i < 2; ++i)
        if (!rise->EmitterRosterEmitterAt(0)->SpawnParticle(i, 2, start))
            throw std::runtime_error("Missing DancerRise dust");

    const auto drawRise = [&](std::int64_t now, bool batch) {
        {
            GpuImageDrawScope destination(render, target);
            Graphics graphics(target);
            graphics.mColor = Color::Black;
            graphics.FillRect(Rect(0, 0, 256, 256));
            if (batch)
            {
                rise->Draw(&graphics, now);
            }
            else
            {
                for (auto& emitter : rise->Emitters())
                {
                    TodQuadGroup triangles;
                    for (int i = emitter.ParticleRosterCount(); i-- > 0;)
                        emitter.DrawParticle(&graphics, emitter.ParticleRosterParticleAt(i), &triangles, now);
                    triangles.DrawGroup(&graphics);
                }
            }
        }
        render.Flush();
        return render.ReadImagePixels(*target).pixels;
    };
    for (const auto now : {start, start + step})
    {
        if (now != start && rise->Update(step, now, start))
            throw std::runtime_error("DancerRise expired early");
        if (rise->EmitterRosterEmitterAt(0)->ParticleRosterCount() < 2 ||
            !rise->EmitterRosterEmitterAt(1)->ParticleRosterCount())
            throw std::runtime_error("Expected both DancerRise emitters to be visible");
        const auto expected = drawRise(now, false);
        if (drawRise(now, true) != expected)
            throw std::runtime_error("Batched particles used another emitter's color or an earlier sample");
    }
    holder.FreeParticleCluster(rise->ID());

    std::cout << "PASS production CPU particle drawing: " << cases << " authored emitter/variant/clip cases, "
        << visibleCases << " visible, CPU oracle only in test code\n";
}
