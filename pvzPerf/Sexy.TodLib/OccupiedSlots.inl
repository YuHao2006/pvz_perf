#pragma once

#include <cstdint>
#include <cstring>
#if defined(__AVX__)
#include <immintrin.h>
#elif defined(__wasm_simd128__)
#include <wasm_simd128.h>
#elif defined(__aarch64__) && defined(__ARM_NEON)
#include <arm_neon.h>
#endif

// Raw slots have a clear sign bit. UINT32_MAX denotes an empty slot.
// Only use this with unversioned slots, never with generation-bearing IDs.
namespace OccupiedSlots
{
    inline unsigned Mask8(const void* slots)
    {
#if defined(__AVX__)
        __m256 lanes;
        std::memcpy(&lanes, slots, sizeof(lanes));
        return 0xffu ^ static_cast<unsigned>(_mm256_movemask_ps(lanes));
#elif defined(__wasm_simd128__)
        const auto* bytes = static_cast<const unsigned char*>(slots);
        const auto lo = wasm_i32x4_bitmask(wasm_v128_load(bytes));
        const auto hi = wasm_i32x4_bitmask(wasm_v128_load(bytes + 16));
        return 0xffu ^ (lo | (hi << 4));
#elif defined(__aarch64__) && defined(__ARM_NEON)
        const auto* bytes = static_cast<const unsigned char*>(slots);
        const auto lo = vreinterpretq_s32_u8(vld1q_u8(bytes));
        const auto hi = vreinterpretq_s32_u8(vld1q_u8(bytes + 16));
        const uint32x4_t weights = {1, 2, 4, 8};
        const auto low = vandq_u32(vcgezq_s32(lo), weights);
        const auto high = vandq_u32(vcgezq_s32(hi), vshlq_n_u32(weights, 4));
        return vaddvq_u32(vorrq_u32(low, high));
#else
        std::uint32_t lanes[8];
        std::memcpy(lanes, slots, sizeof(lanes));
        unsigned mask = 0;
        for (unsigned i = 0; i < 8; ++i)
            mask |= unsigned(lanes[i] != UINT32_MAX) << i;
        return mask;
#endif
    }
}
