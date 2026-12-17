#pragma once

static inline float4 pvz_sample_scene(texture2d<float> scene, sampler linearClamp, float2 uv)
{
    float2 footprint = fwidth(uv);
    if (footprint.y * float(scene.get_height()) <= 2.01f)
        return scene.sample(linearClamp, uv, level(0.0f));

    float2 d = footprint * 0.25f;
    float2 other = float2(d.x, -d.y);
    return 0.25f * (scene.sample(linearClamp, uv - d, level(0.0f)) +
                    scene.sample(linearClamp, uv + d, level(0.0f)) +
                    scene.sample(linearClamp, uv - other, level(0.0f)) +
                    scene.sample(linearClamp, uv + other, level(0.0f)));
}
