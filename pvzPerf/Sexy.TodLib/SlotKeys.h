#pragma once

// Flat handles keep two 12-bit fields in the low bits of each halfword.
inline constexpr unsigned DATA_ARRAY_MAX_SIZE = 4096;
inline constexpr unsigned DATA_ARRAY_INDEX_MASK = DATA_ARRAY_MAX_SIZE - 1;
inline constexpr unsigned DATA_ARRAY_KEY_SHIFT = 16;
inline constexpr unsigned DATA_ARRAY_GENERATION_MASK = 0xFFFu;
inline constexpr unsigned DATA_ARRAY_KEY_MASK = DATA_ARRAY_GENERATION_MASK << DATA_ARRAY_KEY_SHIFT;
inline constexpr unsigned DATA_ARRAY_ID_MASK = DATA_ARRAY_KEY_MASK | DATA_ARRAY_INDEX_MASK;
