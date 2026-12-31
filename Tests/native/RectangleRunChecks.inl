#pragma once

#include "SexyAppFramework/graphics/GpuRectangle.inl"
#include "SexyAppFramework/graphics/GpuTypes.h"
#include <stdexcept>

namespace Sexy {
// Two records share a writable range. The clipped draw must finish before
// the target is sampled, and the self-blit must see both previous runs.
template<class Renderer>
void CheckRectangleRuns(Renderer& renderer)
{
    auto* target = renderer.CreateRenderImage(8, 4);
    renderer.SetRenderImage(target);
    if (!renderer.BeginScene()) throw std::runtime_error("Cannot begin rectangle target");

    typename Renderer::RectangleRun run;
    const GpuClip outside{8, 0, 2, 4};
    if (renderer.BeginRectangleRun(run, renderer.whiteTexture, 0, GpuBlend::Normal, &outside, false) || run.next)
        throw std::runtime_error("Empty scissor acquired rectangle storage");
    if (!renderer.BeginRectangleRun(run, renderer.whiteTexture, 0, GpuBlend::Opaque, nullptr, false) ||
        run.end - run.next < 2)
        throw std::runtime_error("Missing writable rectangle pair");

    const TextureRegion region{0, 0, 1, 1, 4, 4};
    WriteRectangleLayers(run, {}, 1, 0, 0, 1, region, 0, 0, 0xffff0000);
    WriteRectangleLayers(run, {4, 0}, 1, 0, 0, 1, region, 0, 0, 0xff0000ff);
    renderer.EndRectangleRun(run);

    const GpuClip clip{3, 0, 2, 4};
    if (!renderer.BeginRectangleRun(run, renderer.whiteTexture, GpuRectangle::AlternateDiagonal,
            GpuBlend::Opaque, &clip, false))
        throw std::runtime_error("Missing clipped rectangle range");
    WriteRectangleLayers(run, {2, 0}, 1, 0, 0, 1, region, 0, 0, 0xff00ff00);
    renderer.EndRectangleRun(run);

    if (!renderer.BeginRectangleRun(run, target, 0, GpuBlend::Opaque, nullptr, false))
        throw std::runtime_error("Missing feedback rectangle range");
    WriteRectangleLayers(run, {1, 0}, 1, 0, 0, 1, {0, 0, 1, 1, 8, 4}, 0, 0, 0xffffffff);
    renderer.EndRectangleRun(run);
    renderer.EndSceneAndPresent();
    renderer.SetRenderImage(nullptr);

    const auto image = renderer.ReadTexturePixels(target);
    renderer.DestroyTexture(target);
    for (unsigned i = 0; i < 32; ++i) {
        const auto x = i % 8;
        const auto expected = x < 4 ? 0xffff0000u : x < 6 ? 0xff00ff00u : 0xff0000ffu;
        if (image.pixels.at(i) != expected)
            throw std::runtime_error("Rectangle range lost order, scissor or target snapshot");
    }

    // Leave an odd number of records. A range for two-layer sprites must
    // end on a complete pair, including when capacity is about to run out.
    if (!renderer.BeginScene()) throw std::runtime_error("Cannot begin layered rectangle scene");
    const auto layer = [&](GpuBlend blend, std::uint32_t color) {
        if (!renderer.BeginRectangleRun(run, renderer.whiteTexture, 0, blend, nullptr, false))
            throw std::runtime_error("Missing single-layer range");
        WriteRectangleLayers(run, {}, 1, 0, 0, 1, region, 0, 0, color);
        renderer.EndRectangleRun(run);
    };
    layer(GpuBlend::Opaque, 0xff000000);
    if (renderer.BeginRectangleRun(run, renderer.whiteTexture, 0, GpuBlend::Normal, nullptr, true)) {
        const auto room = run.end - run.next;
        if (room < 2 || room % 2) throw std::runtime_error("Partial additive pair in rectangle range");
        WriteRectangleLayers(run, {}, 1, 0, 0, 1, region, 0, 0, 0xffff0000, true, 0xff0000ff);
        renderer.EndRectangleRun(run);
    } else {
        layer(GpuBlend::Normal, 0xffff0000);
        layer(GpuBlend::Additive, 0xff0000ff);
    }
    renderer.EndSceneAndPresent();
    if ((renderer.ReadScenePixels().at(0) & 0xffffffu) != 0xff00ffu)
        throw std::runtime_error("Normal and additive rectangle layers lost their order");

    // Rotate a scaled, off-centre particle and follow it with a normal image
    // in the same range. Only the particle should interpret the axes as an offset.
    if (!renderer.BeginScene() ||
        !renderer.BeginRectangleRun(run, renderer.whiteTexture, 0, GpuBlend::Normal, nullptr, false))
        throw std::runtime_error("Missing particle rectangle range");
    WriteRectangleLayers(run, {}, 1, 0, 0, 1, {0, 0, 1, 1, 8, 4}, 0, 0, 0xff000000);
    WriteParticleLayers(run, {6, 2, 90, 0, 2, 1}, {0, 0, 1, 1, 2, 2}, -1, 1, 0xffff0000, false);
    WriteRectangleLayers(run, {5, 0}, 1, 0, 0, 1, {0, 0, 1, 1, 3, 4}, 0, 0, 0xff00ff00);
    renderer.EndRectangleRun(run);
    renderer.EndSceneAndPresent();
    const auto rotated = renderer.ReadScenePixels();
    for (unsigned x = 0; x < 8; ++x) {
        const auto expected = x < 3 ? 0u : x < 5 ? 0xff0000u : 0x00ff00u;
        if ((rotated.at(x) & 0xffffffu) != expected)
            throw std::runtime_error("Particle pivot, rotation or adjacent image changed");
    }

    // A half-transparent red sprite should become half-bright white and then
    // return to red, including on the dual-source path. Apply alpha only once.
    const unsigned int red = 0x80ff0000u;
    auto* sprite = renderer.CreateTexture(1, 1, &red, 4);
    if (!renderer.BeginScene()) throw std::runtime_error("Cannot begin filtered sprite scene");
    layer(GpuBlend::Opaque, 0xff000000);
    for (unsigned x = 0; x < 3; ++x) {
        const auto filter = x == 1 ? 1u << 28 : 0u;
        if (!renderer.BeginRectangleRun(run, sprite, filter, GpuBlend::Normal, nullptr, false))
            throw std::runtime_error("Missing sprite filter range");
        WriteRectangleLayers(run, {float(x), 0}, 1, 0, 0, 1, {0, 0, 1, 1, 1, 1}, 0, 0, 0xffffffff);
        renderer.EndRectangleRun(run);
    }
    renderer.EndSceneAndPresent();
    const auto sprites = renderer.ReadScenePixels();
    renderer.DestroyTexture(sprite);
    for (unsigned x = 0; x < 3; ++x) {
        const auto expected = x == 1 ? 0x808080u : 0x800000u;
        if ((sprites.at(x) & 0xffffffu) != expected)
            throw std::runtime_error("Sprite filter changed adjacent colours or applied alpha twice");
    }
}
}
