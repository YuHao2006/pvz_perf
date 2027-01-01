#pragma once

#include <cmath>

namespace FastMathDetail
{
inline constexpr float InvTau = 0.15915494f;
inline constexpr float Tau = 6.2831853f;
inline constexpr float HalfPi = 1.57079633f;

// Keep the scalar and four-lane paths on the same polynomial and evaluation order.
// Each step computes p * x² + coefficient. The caller supplies the final factor x.
template<class Splat, class Step>
inline auto SinFactor(Splat splat, Step step)
{
    auto p = splat(-2.05342445e-08f);
    p = step(p, splat(2.70405121e-06f));
    p = step(p, splat(-0.000198125755f));
    p = step(p, splat(0.008332558f));
    p = step(p, splat(-0.166665772f));
    return step(p, splat(0.999999707f));
}

inline float SinPolynomial(float x)
{
    const float square = x * x;
    return x * SinFactor([](float value) { return value; },
        [square](float p, float coefficient) { return p * square + coefficient; });
}

// Negative turns need floor, not truncation, to stay in [-pi, pi).
inline float ReduceRadians(float radians)
{
    const float phase = radians * InvTau + 0.5f;
    return (phase - std::floor(phase) - 0.5f) * Tau;
}
}
