#version 450
#extension GL_GOOGLE_include_directive : require
#include "texture_bindings.glsl"
// Adapted from PvZ-Portable GLInterface.cpp SHADER_CODE, commit
// 396f1c7fcf0507dcd1b79dc1ffad139eea2fb6ca (LGPL-3.0; see PvZ-Portable.LICENSE.txt).
// https://github.com/wszqkzqk/PvZ-Portable
// Match its GLES precision and textured, non-mixed fragment computation.
// Vulkan retains bindless descriptors and separate fixed-function blend modes.
// The single-output blend state consumes straight RGB.
precision mediump float;
precision highp int;
layout(set = 0, binding = 0) uniform texture2D images[PVZ_IMAGE_COUNT];
layout(set = 1, binding = 0) uniform sampler samplers[PVZ_SAMPLER_COUNT];
layout(location = 0) in vec4 v_color;
layout(location = 1) in vec2 v_uv;
layout(location = 2) flat in uint slot;
layout(location = 3) flat in uint samplerIndex;
layout(location = 0) out vec4 outColor;
#include "sprite_sampling.glsl"

void main()
{
    vec4 source = sampleSprite(v_uv);
    if ((slot & 0xb0000000u) != 0u)
        source.rgb = source.a > 0.0 ? source.rgb / source.a : vec3(0.0);
    outColor = source * v_color;
}
