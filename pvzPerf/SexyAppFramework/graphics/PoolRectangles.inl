#pragma once

#include "GpuPool.h"
#include "GpuRectangle.h"

namespace Sexy {
// The live layer is a 15 x 5 grid with linear repeat. Other mesh layers
// and draws that cannot fit in the current stream retain the mesh path.
template<class Renderer, class Texture>
bool TrySubmitCausticRectangles(Renderer& renderer, Texture* texture, const GpuPoolParams& p)
{
    if (p.layer != 2 || p.sampler != 3) return false;
    typename Renderer::RectangleRun run;
    if (!renderer.BeginRectangleRun(run, texture, p.samplingFlags | GpuRectangle::Caustic,
            p.blend, &p.clip, false))
        return false;
    constexpr auto cells = GpuPoolIndices.size() / 6;
    if (run.end - run.next < static_cast<std::ptrdiff_t>(cells)) {
        renderer.EndRectangleRun(run);
        return false;
    }

    // Reuse the four attributes for origin/grid coordinates, night/material,
    // time and the phases at opposite corners. Keep the original cell order.
    run.material |= GpuRectangle::Caustic;
    for (unsigned i = 0; i < cells; ++i) {
        const auto& a = GpuPoolVertices[GpuPoolIndices[i * 6]];
        const auto& b = GpuPoolVertices[GpuPoolIndices[i * 6 + 2]];
        *run.next++ = {{p.transX, p.transY, a.x, a.y, 0, 0}, p.night, run.material,
            p.time1, p.time2, p.time3, p.time5, a.phaseX, a.phaseY, b.phaseX, b.phaseY};
    }
    renderer.EndRectangleRun(run);
    return true;
}
}
