#pragma once

#include "FastMath.inl"
#include <cstdint>

#if defined(_M_ARM64) && !defined(__clang__)
#include <arm64_neon.h>
#elif defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#elif defined(__AVX__) || defined(__SSE4_1__)
#include <smmintrin.h>
#elif defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>
#endif

namespace Sexy
{
struct SkewAxes
{
    float xx, xy, yx, yy;
};

// Use the same negative angles as MatrixFromTransform. The outer lanes compute
// cosine via sin(pi/2 - abs(x)), the inner lanes compute sin(Y) and -sin(X).
inline SkewAxes MakeSkewAxes(float skewX, float skewY, float scaleX, float scaleY)
{
    if (skewX == 0.0f && skewY == 0.0f)
        return {scaleX, 0.0f, 0.0f, scaleY};

    constexpr float radians = 0.017453292f;
#if defined(__aarch64__) || defined(_M_ARM64)
    const float degrees[] = {-skewX, -skewY, -skewX, -skewY};
    const auto angles = vmulq_n_f32(vld1q_f32(degrees), radians);
    auto phase = vaddq_f32(vmulq_n_f32(angles, FastMathDetail::InvTau), vdupq_n_f32(0.5f));
    phase = vsubq_f32(phase, vrndmq_f32(phase));
    const auto reduced = vmulq_n_f32(vsubq_f32(phase, vdupq_n_f32(0.5f)), FastMathDetail::Tau);

    const std::uint32_t cosineLanes[] = {UINT32_MAX, 0, 0, UINT32_MAX};
    const auto cosineArg = vsubq_f32(vdupq_n_f32(FastMathDetail::HalfPi), vabsq_f32(reduced));
    const auto x = vbslq_f32(vld1q_u32(cosineLanes), cosineArg, reduced);
    const auto square = vmulq_f32(x, x);
    const auto factor = FastMathDetail::SinFactor([](float value) { return vdupq_n_f32(value); },
        [square](float32x4_t p, float32x4_t c) { return vaddq_f32(vmulq_f32(p, square), c); });

    const float scales[] = {scaleX, scaleY, -scaleX, scaleY};
    float values[4];
    vst1q_f32(values, vmulq_f32(vmulq_f32(x, factor), vld1q_f32(scales)));
    return {values[0], values[1], values[2], values[3]};
#elif defined(_M_X64) || defined(__SSE2__)
    const auto half = _mm_set1_ps(0.5f);
    const auto angles = _mm_mul_ps(_mm_setr_ps(-skewX, -skewY, -skewX, -skewY), _mm_set1_ps(radians));
    auto phase = _mm_add_ps(_mm_mul_ps(angles, _mm_set1_ps(FastMathDetail::InvTau)), half);
#if defined(__AVX__) || defined(__SSE4_1__)
    phase = _mm_sub_ps(phase, _mm_floor_ps(phase));
#else
    // SSE2 truncates toward zero. Mask integral floats outside the fractional
    // range before conversion, then wrap negative fractions back into [0, 1).
    const auto magnitude = _mm_andnot_ps(_mm_set1_ps(-0.0f), phase);
    phase = _mm_and_ps(phase, _mm_cmplt_ps(magnitude, _mm_set1_ps(0x1p23f)));
    const auto fraction = _mm_sub_ps(phase, _mm_cvtepi32_ps(_mm_cvttps_epi32(phase)));
    phase = _mm_add_ps(fraction, _mm_and_ps(_mm_cmplt_ps(fraction, _mm_setzero_ps()), _mm_set1_ps(1.0f)));
#endif
    const auto reduced = _mm_mul_ps(_mm_sub_ps(phase, half), _mm_set1_ps(FastMathDetail::Tau));
    const auto cosineLanes = _mm_castsi128_ps(_mm_setr_epi32(-1, 0, 0, -1));
    const auto cosineArg = _mm_sub_ps(_mm_set1_ps(FastMathDetail::HalfPi), _mm_andnot_ps(_mm_set1_ps(-0.0f), reduced));
    const auto x = _mm_or_ps(_mm_and_ps(cosineLanes, cosineArg), _mm_andnot_ps(cosineLanes, reduced));
    const auto square = _mm_mul_ps(x, x);
    const auto factor = FastMathDetail::SinFactor([](float value) { return _mm_set1_ps(value); },
        [square](__m128 p, __m128 c) { return _mm_add_ps(_mm_mul_ps(p, square), c); });

    const auto scales = _mm_setr_ps(scaleX, scaleY, -scaleX, scaleY);
    float values[4];
    _mm_storeu_ps(values, _mm_mul_ps(_mm_mul_ps(x, factor), scales));
    return {values[0], values[1], values[2], values[3]};
#else
    const float x = FastMathDetail::ReduceRadians(-skewX * radians);
    const float y = FastMathDetail::ReduceRadians(-skewY * radians);
    return {FastMathDetail::SinPolynomial(FastMathDetail::HalfPi - std::abs(x)) * scaleX,
            FastMathDetail::SinPolynomial(y) * scaleY,
            -FastMathDetail::SinPolynomial(x) * scaleX,
            FastMathDetail::SinPolynomial(FastMathDetail::HalfPi - std::abs(y)) * scaleY};
#endif
}
}
