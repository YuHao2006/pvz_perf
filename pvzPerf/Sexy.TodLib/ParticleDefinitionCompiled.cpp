#include "ParticleDefinitionCompiled.h"
#include "TodParticle.h"
#include "generated/GeneratedDefinitions.h"
#include "generated/ParticleEmitters.h"
#include <array>
#include <cstring>
#include <span>
#include "paklib/PakInterface.h"
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace ParticleMotion
{
#include "generated/ParticleCurves.inc"
}

namespace
{
constexpr FloatParameterTrack TodEmitterDefinition::* systemTracks[] = {
    &TodEmitterDefinition::mSystemDuration, &TodEmitterDefinition::mCrossFadeDuration,
    &TodEmitterDefinition::mSpawnRate, &TodEmitterDefinition::mSpawnMinActive,
    &TodEmitterDefinition::mSpawnMaxActive, &TodEmitterDefinition::mSpawnMaxLaunched,
    &TodEmitterDefinition::mEmitterRadius, &TodEmitterDefinition::mEmitterOffsetX,
    &TodEmitterDefinition::mEmitterOffsetY, &TodEmitterDefinition::mEmitterBoxX,
    &TodEmitterDefinition::mEmitterBoxY, &TodEmitterDefinition::mEmitterSkewX,
    &TodEmitterDefinition::mEmitterSkewY, &TodEmitterDefinition::mEmitterPath,
    &TodEmitterDefinition::mParticleDuration, &TodEmitterDefinition::mLaunchSpeed,
    &TodEmitterDefinition::mLaunchAngle};
static_assert(GeneratedDefinitions::ParticleCount == ParticleLayout::count);
std::array<ParticleField, ParticleLayout::totals.field> catalogFields{};
using ParticleMotion::catalogNodes;
using ParticleMotion::curveStarts;
using ParticleMotion::motionPlans;
using ParticleMotion::motionIndex;
using ParticleMotion::ParticleMotionCurve;

// Detached records (e.g. the standalone validator) retain independent storage.
unsigned CatalogIndex(const TodParticleDefinition& definition)
{
    const auto begin = reinterpret_cast<std::uintptr_t>(GeneratedDefinitions::Particles);
    const auto address = reinterpret_cast<std::uintptr_t>(&definition);
    if (address < begin || address - begin >= sizeof(GeneratedDefinitions::Particles))
        return ParticleLayout::count;
    return static_cast<unsigned>((address - begin) / sizeof(TodParticleDefinition));
}

struct Reader
{
    PFILE* file;
    std::size_t remaining;
    const char* path;
    bool catalog = false;
    std::span<const typename decltype(curveStarts)::value_type> curves{};
    std::span<ParticleField> forces{};

    void require(bool condition)
    {
        if (!condition) throw std::runtime_error(std::string("Invalid compiled particle data: ") + path);
    }
    void bytes(void* target, std::size_t count)
    {
        require(count <= remaining && count <= 0x7fffffff);
        require(!count || p_fread(target, 1, int(count), file) == count);
        remaining -= count;
    }
    template<class T> T value()
    {
        T result{};
        bytes(&result, sizeof(result));
        return result;
    }
    unsigned word() { return value<std::uint32_t>(); }
    void track(FloatParameterTrack& result)
    {
        const auto count = word();
        require(count <= 100000 && count <= remaining / 24);
        if (!count)
        {
            result = {};
            return;
        }
        result.mCountNodes = int(count);
        if (catalog)
        {
            require(!curves.empty());
            const unsigned first = curves.front();
            curves = curves.subspan(1);
            require(first <= catalogNodes.size() && count <= catalogNodes.size() - first);
            result.mNodes = catalogNodes.data() + first;
            // An incompatible package must never silently substitute compiled behavior.
            for (unsigned i = 0; i < count; ++i)
            {
                FloatParameterTrackNode input;
                bytes(&input, sizeof(input));
                require(std::memcmp(&input, &result.mNodes[i], sizeof(input)) == 0);
            }
            return;
        }
        auto* nodes = new FloatParameterTrackNode[count]{};
        result.mNodes = nodes;
        for (unsigned i = 0; i < count; ++i)
        {
            auto& node = nodes[i];
            node.mTime = value<double>();
            node.mLow = value<float>(); node.mHigh = value<float>();
            node.mCurveType = int(word()); node.mDistribution = int(word());
            require(std::isfinite(node.mTime) &&
                std::isfinite(node.mLow) && std::isfinite(node.mHigh) &&
                node.mCurveType >= 0 && node.mCurveType < 14 &&
                node.mDistribution >= 0 && node.mDistribution < 14);
        }
    }
    void fields(EmitterFieldArray& result)
    {
        const auto count = word();
        require(count <= MAX_PARTICLE_FIELDS && count <= remaining / 12);
        if (catalog)
        {
            require(count <= forces.size());
            result.Fields = count ? forces.data() : nullptr;
            forces = forces.subspan(count);
        }
        else
            result.Fields = count ? new ParticleField[count]{} : nullptr;
        result.count = int(count);
        for (unsigned i = 0; i < count; ++i)
        {
            auto& field = result.Fields[i];
            const auto type = word();
            require(type > FIELD_INVALID && type < PARTICLE_FIELD_COUNT);
            field.mFieldType = static_cast<ParticleFieldType>(type);
            track(field.mX); track(field.mY);
        }
    }
};
}

void TodParticleFreeCompiledDefinition(TodParticleDefinition& definition)
{
    for (unsigned v = 0; v < definition.mVariantCount && definition.mTextures; ++v)
        DefinitionUnbindAtlas(definition.mTextures[v]);
    const bool catalog = CatalogIndex(definition) != ParticleLayout::count;
    for (int i = 0; i < definition.mEmitterDefCount && definition.mEmitterDefs; ++i)
    {
        auto& emitter = definition.mEmitterDefs[i];
        if (catalog)
        {
            emitter = TodEmitterDefinition{};
            continue;
        }
        for (auto member : systemTracks) delete[] (emitter.*member).mNodes;
        for (auto member : {&TodEmitterDefinition::mSystemRed, &TodEmitterDefinition::mSystemGreen,
            &TodEmitterDefinition::mSystemBlue, &TodEmitterDefinition::mSystemAlpha,
            &TodEmitterDefinition::mSystemBrightness, &TodEmitterDefinition::mParticleRed,
            &TodEmitterDefinition::mParticleGreen, &TodEmitterDefinition::mParticleBlue,
            &TodEmitterDefinition::mParticleAlpha, &TodEmitterDefinition::mParticleBrightness,
            &TodEmitterDefinition::mParticleScale, &TodEmitterDefinition::mParticleStretch,
            &TodEmitterDefinition::mClipLeft, &TodEmitterDefinition::mClipRight,
            &TodEmitterDefinition::mClipTop, &TodEmitterDefinition::mClipBottom,
            &TodEmitterDefinition::mParticleSpinAngle,
            &TodEmitterDefinition::mParticleSpinSpeed, &TodEmitterDefinition::mCollisionReflect,
            &TodEmitterDefinition::mCollisionSpin, &TodEmitterDefinition::mAnimationRate})
            delete[] (emitter.*member).mNodes;
        for (auto* fields : {&emitter.mParticleFields, &emitter.mSystemFields})
        {
            for (int f = 0; f < fields->count; ++f)
            {
                delete[] fields->Fields[f].mX.mNodes;
                delete[] fields->Fields[f].mY.mNodes;
            }
            delete[] fields->Fields;
        }
    }
    delete[] definition.mTextures;
    delete[] definition.mImageRects;
    if (!catalog) delete[] definition.mEmitterDefs;
    definition = TodParticleDefinition{};
}

void TodParticleLoadCompiledDefinition(TodParticleDefinition& definition, const char* path)
{
    if (definition.mEmitterDefs || definition.mTextures)
        throw std::logic_error("Particle definition is already loaded");
    auto* file = p_fopen(path, "rb");
    if (!file) throw std::runtime_error(std::string("Missing compiled particle data: ") + path);
    try
    {
        if (p_fseek(file, 0, SEEK_END)) throw std::runtime_error("Particle data seek failed");
        const int length = p_ftell(file);
        if (length < 24 || length > 256 * 1024 * 1024 || p_fseek(file, 0, SEEK_SET))
            throw std::runtime_error("Invalid particle data length");
        Reader reader{file, std::size_t(length), path};
        const unsigned format = reader.word();
        const bool localOrigin = format == 0x34435450;
        const bool bakedPivots = localOrigin || format == 0x33435450;
        const bool trimmedFormat = bakedPivots || format == 0x32435450;
        reader.require((trimmedFormat || format == 0x31435450) &&
            reader.word() == ParticleEmitterWire::kParticleEmitterNameCount + 1 &&
            reader.word() == ParticleEmitterWire::kParticleEmitterNameTableHash);
        const unsigned emitters = reader.word(), variants = reader.word(), slots = reader.word();
        reader.require(emitters <= 1000 && variants > 0 && variants <= 4096 &&
            slots <= 100000 && std::uint64_t(variants) * slots <= reader.remaining / (trimmedFormat ? 40 : 24));
        const auto index = CatalogIndex(definition);
        if (index < ParticleLayout::count)
        {
            const auto first = ParticleLayout::offsets[index];
            const auto end = ParticleLayout::offsets[index + 1];
            reader.require(emitters == end.emitter - first.emitter);
            reader.catalog = true;
            reader.curves = std::span(curveStarts).subspan(first.curve, end.curve - first.curve);
            reader.forces = std::span(catalogFields).subspan(first.field, end.field - first.field);
            definition.mEmitterDefs = ParticleLayout::emitters + first.emitter;
        }
        else
            definition.mEmitterDefs = new TodEmitterDefinition[emitters]{};
        definition.mEmitterDefCount = static_cast<std::uint16_t>(emitters);
        definition.mTextures = new Sexy::GpuTexture*[variants]{};
        definition.mVariantCount = static_cast<std::uint16_t>(variants);
        auto* rectangles = new ParticleRegion[std::size_t(variants) * slots]{};
        definition.mImageRects = rectangles;
        definition.mImageRectCount = slots;
        unsigned nextSlot = 0;
        for (unsigned i = 0; i < emitters; ++i)
        {
            auto& emitter = definition.mEmitterDefs[i];
            emitter.mImageRectOffset = reader.word();
            emitter.mImageRectCount = int(reader.word());
            emitter.mImageFrames = reader.value<std::int32_t>();
            emitter.mAnimated = reader.value<std::int32_t>();
            emitter.mParticleFlags = reader.value<std::int32_t>();
            const auto type = reader.word(), name = reader.word(), duration = reader.word();
            // 渲染通道掩码随 CPU 绘制路径一并恢复读取（GPU/测试 oracle 不再独占）。
            emitter.mRenderTrackMask = reader.word();
            reader.require(emitter.mImageRectOffset == nextSlot && emitter.mImageRectCount >= 0 &&
                unsigned(emitter.mImageRectCount) <= slots - nextSlot && emitter.mImageFrames > 0 &&
                unsigned(emitter.mAnimated) <= 1 &&
                emitter.mParticleFlags >= 0 && emitter.mParticleFlags < (1 << 12) &&
                type <= 4 && name <= ParticleEmitterWire::kParticleEmitterNameCount &&
                (duration == 0xffffffff || duration < emitters));
            nextSlot += unsigned(emitter.mImageRectCount);
            emitter.mEmitterType = static_cast<EmitterType>(type);
            emitter.mOnDurationEmitterIndex = duration == 0xffffffff ? -1 : int(duration);
            for (auto member : systemTracks) reader.track(emitter.*member);
            reader.track(emitter.mSystemRed);
            reader.track(emitter.mSystemGreen);
            reader.track(emitter.mSystemBlue);
            reader.track(emitter.mSystemAlpha);
            reader.track(emitter.mSystemBrightness);
            reader.fields(emitter.mParticleFields); reader.fields(emitter.mSystemFields);
            reader.track(emitter.mParticleRed);
            reader.track(emitter.mParticleGreen);
            reader.track(emitter.mParticleBlue);
            reader.track(emitter.mParticleAlpha);
            reader.track(emitter.mParticleBrightness);
            reader.track(emitter.mParticleSpinAngle);
            reader.track(emitter.mParticleSpinSpeed);
            reader.track(emitter.mParticleScale);
            reader.track(emitter.mParticleStretch);
            reader.track(emitter.mCollisionReflect);
            reader.track(emitter.mCollisionSpin);
            reader.track(emitter.mClipTop);
            reader.track(emitter.mClipBottom);
            reader.track(emitter.mClipLeft);
            reader.track(emitter.mClipRight);
            reader.track(emitter.mAnimationRate);
            if (reader.catalog)
            {
                const auto id = ParticleLayout::offsets[index].emitter + i;
                const auto& motion = motionPlans[motionIndex[id]];
                const auto matches = [](const FloatParameterTrack& track, ParticleMotionCurve curve) {
                    return unsigned(track.mCountNodes) == curve.count &&
                        (!curve.count || track.mNodes == catalogNodes.data() + curve.first);
                };
                reader.require(matches(emitter.mParticleSpinAngle, motion.angle) &&
                               matches(emitter.mParticleSpinSpeed, motion.speed) &&
                               unsigned(emitter.mParticleFields.count) == motion.count);
                for (unsigned j = 0; j < motion.count; ++j)
                {
                    const auto& field = emitter.mParticleFields.Fields[j];
                    const auto& plan = motion.fields[j];
                    reader.require(unsigned(field.mFieldType) == plan.kind &&
                                   matches(field.mX, plan.x) && matches(field.mY, plan.y));
                }
            }
        }
        reader.require(nextSlot == slots && reader.curves.empty() && reader.forces.empty());
        for (unsigned v = 0; v < variants; ++v)
        {
            const auto width = reader.word(), height = reader.word(), pathLength = reader.word();
            reader.require(width <= 16384 && height <= 16384 && pathLength <= 4096);
            std::string atlasPath(pathLength, '\0');
            reader.bytes(atlasPath.data(), pathLength);
            reader.require(atlasPath.find('\0') == std::string::npos &&
                ((width && height && pathLength) || (!width && !height && !pathLength)));
            for (unsigned slot = 0; slot < slots; ++slot)
            {
                auto& rect = rectangles[std::size_t(v) * slots + slot];
                rect.mU0 = reader.value<float>(); rect.mV0 = reader.value<float>();
                rect.mU1 = reader.value<float>(); rect.mV1 = reader.value<float>();
                const int x = reader.value<std::int32_t>();
                const int y = reader.value<std::int32_t>();
                reader.require(unsigned(x) <= 65535 && unsigned(y) <= 65535);
                if (localOrigin)
                {
                    rect.mLeft = static_cast<std::uint16_t>(x);
                    rect.mTop = static_cast<std::uint16_t>(y);
                    rect.mWidth = reader.value<std::int32_t>();
                    rect.mHeight = reader.value<std::int32_t>();
                    rect.mLocalX = reader.value<float>();
                    rect.mLocalY = reader.value<float>();
                }
                else
                {
                    // PTC1–3 begin with the original canvas dimensions.
                    rect.mWidth = x;
                    rect.mHeight = y;
                    float left = 0, top = 0;
                    if (bakedPivots)
                    {
                        rect.mWidth = reader.value<std::int32_t>();
                        rect.mHeight = reader.value<std::int32_t>();
                        left = reader.value<float>() + (float(x) - rect.mWidth) * 0.5f;
                        top = reader.value<float>() + (float(y) - rect.mHeight) * 0.5f;
                    }
                    else if (trimmedFormat)
                    {
                        const int l = reader.value<std::int32_t>(), t = reader.value<std::int32_t>();
                        const int w = reader.value<std::int32_t>(), h = reader.value<std::int32_t>();
                        reader.require(l >= 0 && t >= 0 && w >= 0 && h >= 0 &&
                            std::int64_t(l) + w <= x && std::int64_t(t) + h <= y && ((w == 0) == (h == 0)));
                        if (w)
                        {
                            rect.mWidth = w;
                            rect.mHeight = h;
                            left = float(l);
                            top = float(t);
                        }
                    }
                    reader.require(left >= 0 && top >= 0 && left <= x && top <= y &&
                        left == std::floor(left) && top == std::floor(top));
                    rect.mLeft = static_cast<std::uint16_t>(left);
                    rect.mTop = static_cast<std::uint16_t>(top);
                    rect.mLocalX = left - x * 0.5f;
                    rect.mLocalY = top - y * 0.5f;
                }
                const float canvasWidth = 2 * (rect.mLeft - rect.mLocalX);
                const float canvasHeight = 2 * (rect.mTop - rect.mLocalY);
                reader.require(canvasWidth <= 65535 && canvasHeight <= 65535 &&
                               canvasWidth >= rect.mLeft + float(rect.mWidth) &&
                               canvasHeight >= rect.mTop + float(rect.mHeight));
                reader.require(std::isfinite(rect.mU0) && std::isfinite(rect.mV0) &&
                    std::isfinite(rect.mU1) && std::isfinite(rect.mV1) &&
                    rect.mU0 >= 0 && rect.mV0 >= 0 && rect.mU1 >= rect.mU0 && rect.mV1 >= rect.mV0 &&
                    rect.mU1 <= 1 && rect.mV1 <= 1 &&
                    unsigned(rect.mWidth) <= width && unsigned(rect.mHeight) <= height);
            }
            if (pathLength) DefinitionBindAtlasPath(definition.mTextures[v], int(width), int(height), atlasPath.c_str());
        }
        reader.require(reader.remaining == 0);
    }
    catch (...)
    {
        p_fclose(file);
        TodParticleFreeCompiledDefinition(definition);
        throw;
    }
    p_fclose(file);
}
