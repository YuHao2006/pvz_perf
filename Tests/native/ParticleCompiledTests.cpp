#include "Sexy.TodLib/generated/GeneratedDefinitions.h"
#include <stdexcept>

namespace
{
int bindings = 0;
bool simulateFailure = true;

void Require(bool condition)
{
    if (!condition) throw std::runtime_error("Static particle catalog assertion failed");
}
}

void DefinitionBindAtlasPath(Sexy::GpuTexture*& texture, int width, int height, const char* path)
{
    Require(!texture && width > 0 && height > 0 && path && *path);
    if (simulateFailure && bindings == 2)
        throw std::runtime_error("Atlas upload failed");
    texture = reinterpret_cast<Sexy::GpuTexture*>(1);
    ++bindings;
}

void DefinitionUnbindAtlasRange(Sexy::GpuTexture** textures, unsigned count)
{
    for (unsigned i = 0; i < count; ++i)
    {
        if (textures[i]) --bindings;
        textures[i] = nullptr;
    }
}

int main()
{
    using namespace GeneratedDefinitions;
    static_assert(ParticleCount == ParticleLayout::count);
    const auto checkDefinitions = [] {
        for (unsigned i = 0; i < ParticleCount; ++i)
        {
            const auto& particle = Particles[i];
            const auto first = ParticleLayout::offsets[i].emitter;
            Require(particle.mEmitterDefs == ParticleLayout::emitters + first);
            Require(first + particle.mEmitterDefCount == ParticleLayout::offsets[i + 1].emitter);
            Require(particle.mImageRectCount == 0 || (particle.mImageRects && particle.mTextures));
        }
    };
    checkDefinitions();
    try
    {
        LoadParticleImages();
        return 1;
    }
    catch (const std::runtime_error&)
    {
        Require(bindings == 0);
    }
    simulateFailure = false;
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        LoadParticleImages();
        const auto loaded = bindings;
        Require(loaded > 0);
        LoadParticleImages();
        Require(bindings == loaded);
        ReleaseParticleImages();
        Require(bindings == 0);
        checkDefinitions();
    }
}
