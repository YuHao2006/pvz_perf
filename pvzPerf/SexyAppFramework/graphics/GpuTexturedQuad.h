#pragma once

#include "GpuTypes.h"
#include "misc/SexyVector.h"
#include <cstdint>

namespace Sexy {

struct GpuTexturedQuad {
    const SexyVector2 (&points)[4];
    float u0, v0, u1, v1;
    uint32_t tint, samplingFlags, sampler;
};

}
