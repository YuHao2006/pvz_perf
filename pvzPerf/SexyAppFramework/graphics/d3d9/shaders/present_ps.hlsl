#include "common.hlsl"

float4 sampleScene(float2 uv)
{
    float2 position = uv * sourceRect.zw;
    if (sampling.x == 0.0) return fetchSource(clamp(floor(position), 0.0, sourceRect.zw - 1.0));
    position -= 0.5;
    float2 base = floor(position);
    float2 weight = position - base;
    float4 a = fetchSource(clamp(base, 0.0, sourceRect.zw - 1.0));
    float4 b = fetchSource(clamp(base + float2(1, 0), 0.0, sourceRect.zw - 1.0));
    float4 c = fetchSource(clamp(base + float2(0, 1), 0.0, sourceRect.zw - 1.0));
    float4 d = fetchSource(clamp(base + float2(1, 1), 0.0, sourceRect.zw - 1.0));
    return lerp(lerp(a, b, weight.x), lerp(c, d, weight.x), weight.y);
}

float4 presentPS(float2 uv : TEXCOORD0) : COLOR0
{
    if (presentation.x != 0.0) uv.y = 1.0 - uv.y;
    float2 footprint = abs(ddx(uv)) + abs(ddy(uv));
    [branch] if (sampling.x == 0.0 || footprint.y * sourceRect.w <= 2.01)
        return sampleScene(uv);

    float2 d = footprint * 0.25;
    float2 other = float2(d.x, -d.y);
    return 0.25 * (sampleScene(uv - d) + sampleScene(uv + d) +
                   sampleScene(uv - other) + sampleScene(uv + other));
}
