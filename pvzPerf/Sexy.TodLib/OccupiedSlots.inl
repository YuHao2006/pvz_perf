#pragma once

#include <cstdint>
#include <cstring>
#if defined(__AVX__)
#include <immintrin.h>
#elif defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>
#elif defined(__wasm_simd128__)
#include <wasm_simd128.h>
#elif defined(__aarch64__) && defined(__ARM_NEON)
#include <arm_neon.h>
#endif

// Raw slots have a clear sign bit. UINT32_MAX denotes an empty slot.
// Only use this with unversioned slots, never with generation-bearing IDs.
namespace OccupiedSlots
{
    inline unsigned Mask4(const std::uint32_t* slots)
    {
#if defined(_M_X64) || defined(__SSE2__)
        __m128 lanes;
        std::memcpy(&lanes, slots, sizeof(lanes));
        return 0xfu ^ static_cast<unsigned>(_mm_movemask_ps(lanes));
#elif defined(__wasm_simd128__)
        return 0xfu ^ wasm_i32x4_bitmask(wasm_v128_load(slots));
#elif defined(__aarch64__) && defined(__ARM_NEON)
        const uint32x4_t weights = {1, 2, 4, 8};
        return vaddvq_u32(vandq_u32(vcltq_u32(vld1q_u32(slots), vdupq_n_u32(0x80000000u)), weights));
#else
        unsigned mask = 0;
        for (unsigned i = 0; i < 4; ++i)
            mask |= unsigned(slots[i] != UINT32_MAX) << i;
        return mask;
#endif
    }

    inline unsigned Mask8(const std::uint32_t* slots)
    {
#if defined(__AVX__)
        __m256 lanes;
        std::memcpy(&lanes, slots, sizeof(lanes));
        return 0xffu ^ static_cast<unsigned>(_mm256_movemask_ps(lanes));
#elif defined(__aarch64__) && defined(__ARM_NEON)
        const auto lo = vreinterpretq_s32_u32(vld1q_u32(slots));
        const auto hi = vreinterpretq_s32_u32(vld1q_u32(slots + 4));
        const uint32x4_t weights = {1, 2, 4, 8};
        const auto low = vandq_u32(vcgezq_s32(lo), weights);
        const auto high = vandq_u32(vcgezq_s32(hi), vshlq_n_u32(weights, 4));
        return vaddvq_u32(vorrq_u32(low, high));
#else
        return Mask4(slots) | (Mask4(slots + 4) << 4);
#endif
    }
}
