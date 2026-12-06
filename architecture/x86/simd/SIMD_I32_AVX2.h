/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_STDLIB_SIMD_I32_AVX2_H
#define COMS_STDLIB_SIMD_I32_AVX2_H

#include <immintrin.h>
#include <xmmintrin.h>
#include <emmintrin.h>

#include "../../../stdlib/Stdlib.h"

// @todo a lot of sse functions require high level (e.g. sse4.1) this needs to be changed to be more general
//      or better create alternative functions for the available sse version.

// 8 lane int32 vector (lane 0 = first element in memory)
// Comparisons return masks (all bits set = true per lane)
struct int32_8 {
    union {
        #ifdef __aarch64__
            svint32_t s;
        #else
            __m256i s;
        #endif

        int32 v[8];
    };
};

inline int32_8 load_int32_8(const int32* mem)
{
    int32_8 simd;
    simd.s = _mm256_load_si256((__m256i *) mem);

    return simd;
}

// Unaligned load
inline int32_8 init_int32_8(const int32* mem)
{
    int32_8 simd;
    simd.s = _mm256_loadu_si256((const __m256i *) mem);

    return simd;
}

// Aligned store (32 bytes)
inline void unload_int32_8(int32_8 a, int32 *array) { _mm256_store_si256((__m256i *) array, a.s); }

// Stores the lanes of the mask only (no alignment needed)
inline void unload_masked_int32_8(int32_8 a, int32* array, int32_8 mask)
{
    _mm256_maskstore_epi32((int *) array, mask.s, a.s);
}

inline int32_8 init_zero_int32_8()
{
    int32_8 simd;
    simd.s = _mm256_setzero_si256();

    return simd;
}

inline int32_8 init_value_int32_8(int32 value)
{
    int32_8 simd;
    simd.s = _mm256_set1_epi32(value);

    return simd;
}

inline int32_8 init_values_int32_8(
    int32 a, int32 b, int32 c, int32 d,
    int32 e, int32 f, int32 g, int32 h
)
{
    int32_8 simd;
    simd.s = _mm256_setr_epi32(a, b, c, d, e, f, g, h);

    return simd;
}

inline int32_8 operator+(int32_8 a, int32_8 b)
{
    int32_8 simd;
    simd.s = _mm256_add_epi32(a.s, b.s);

    return simd;
}

inline int32_8 operator-(int32_8 a, int32_8 b)
{
    int32_8 simd;
    simd.s = _mm256_sub_epi32(a.s, b.s);

    return simd;
}

inline int32_8 operator-(int32_8 a) { return init_zero_int32_8() - a; }

inline int32_8 operator*(int32_8 a, int32_8 b)
{
    int32_8 simd;
    simd.s = _mm256_mullo_epi32(a.s, b.s);

    return simd;
}

inline int32_8 operator^(int32_8 a, int32_8 b)
{
    int32_8 simd;
    simd.s = _mm256_xor_si256(a.s, b.s);

    return simd;
}

inline int32_8 &operator-=(int32_8 &a, int32_8 b)
{
    a = a - b;

    return a;
}

inline int32_8 &operator+=(int32_8 &a, int32_8 b)
{
    a = a + b;

    return a;
}

inline int32_8 &operator*=(int32_8 &a, int32_8 b)
{
    a = a * b;

    return a;
}

inline int32_8 &operator^=(int32_8 &a, int32_8 b)
{
    a = a ^ b;

    return a;
}

inline int32_8 operator<(int32_8 a, int32_8 b)
{
    int32_8 simd;
    simd.s = _mm256_cmpgt_epi32(b.s, a.s);

    return simd;
}

inline int32_8 operator<=(int32_8 a, int32_8 b)
{
    int32_8 simd;
    simd.s = _mm256_andnot_si256(_mm256_cmpgt_epi32(a.s, b.s), _mm256_set1_epi32(-1));

    return simd;
}

inline int32_8 operator>(int32_8 a, int32_8 b)
{
    int32_8 simd;
    simd.s = _mm256_cmpgt_epi32(a.s, b.s);

    return simd;
}

inline int32_8 operator>=(int32_8 a, int32_8 b)
{
    int32_8 simd;
    simd.s = _mm256_andnot_si256(_mm256_cmpgt_epi32(b.s, a.s), _mm256_set1_epi32(-1));

    return simd;
}

inline int32_8 operator==(int32_8 a, int32_8 b)
{
    int32_8 simd;
    simd.s = _mm256_cmpeq_epi32(a.s, b.s);

    return simd;
}

inline int32_8 operator!=(int32_8 a, int32_8 b)
{
    int32_8 simd;
    simd.s = _mm256_xor_si256(_mm256_cmpeq_epi32(a.s, b.s), _mm256_set1_epi32(-1));

    return simd;
}

inline int32_8 operator&(int32_8 a, int32_8 b)
{
    int32_8 simd;
    simd.s = _mm256_and_si256(a.s, b.s);

    return simd;
}

inline int32_8 operator|(int32_8 a, int32_8 b)
{
    int32_8 simd;
    simd.s = _mm256_or_si256(a.s, b.s);

    return simd;
}

inline int32_8 &operator&=(int32_8 &a, int32_8 b)
{
    a = a & b;

    return a;
}

inline int32_8 &operator|=(int32_8 &a, int32_8 b)
{
    a = a | b;

    return a;
}

// Vector op scalar (the scalar is used for every lane)
inline int32_8 operator+(int32_8 a, int32 b) { return a + init_value_int32_8(b); }
inline int32_8 operator-(int32_8 a, int32 b) { return a - init_value_int32_8(b); }
inline int32_8 operator*(int32_8 a, int32 b) { return a * init_value_int32_8(b); }
inline int32_8 operator&(int32_8 a, int32 b) { return a & init_value_int32_8(b); }
inline int32_8 operator|(int32_8 a, int32 b) { return a | init_value_int32_8(b); }

// Shifts of all lanes by n bits (>> is arithmetic like for int32)
inline int32_8 operator<<(int32_8 a, int32 n)
{
    int32_8 simd;
    simd.s = _mm256_sll_epi32(a.s, _mm_cvtsi32_si128(n));

    return simd;
}

inline int32_8 operator>>(int32_8 a, int32 n)
{
    int32_8 simd;
    simd.s = _mm256_sra_epi32(a.s, _mm_cvtsi32_si128(n));

    return simd;
}

// ~a & b
inline int32_8 simd_andnot(int32_8 a, int32_8 b)
{
    int32_8 simd;
    simd.s = _mm256_andnot_si256(a.s, b.s);

    return simd;
}

// mask ? a : b per lane
inline int32_8 simd_select(int32_8 mask, int32_8 a, int32_8 b)
{
    int32_8 simd;
    simd.s = _mm256_blendv_epi8(b.s, a.s, mask.s);

    return simd;
}

// base[index] per lane
inline int32_8 gather_int32_8(const int32* base, int32_8 index)
{
    int32_8 simd;
    simd.s = _mm256_i32gather_epi32((const int *) base, index.s, 4);

    return simd;
}

inline int32_8 abs(int32_8 a)
{
    int32_8 simd;
    simd.s = _mm256_abs_epi32(a.s);

    return simd;
}

inline int32_8 simd_min(int32_8 a, int32_8 b)
{
    int32_8 simd;
    simd.s = _mm256_min_epi32(a.s, b.s);

    return simd;
}

inline int32_8 simd_max(int32_8 a, int32_8 b)
{
    int32_8 simd;
    simd.s = _mm256_max_epi32(a.s, b.s);

    return simd;
}

inline int32_8 sign(int32_8 a)
{
    __m256i mask = _mm256_set1_epi32(0x80000000);
    __m256i signBit = _mm256_and_si256(a.s, mask);
    __m256i b = _mm256_set1_epi32(1);

    int32_8 simd;
    simd.s = _mm256_or_si256(b, signBit);

    return simd;
}

inline int32_8 clamp(int32_8 min_value, int32_8 a, int32_8 max_value)
{
    return simd_min(simd_max(a, min_value), max_value);
}

// Bit per lane (bit 0 = lane 0) of a mask
inline int32 which_true(int32_8 a)
{
    return _mm256_movemask_ps(_mm256_castsi256_ps(a.s));
}

inline bool any_true(int32_8 a) { return which_true(a) != 0; }
inline bool all_true(int32_8 a) { return which_true(a) == 255; }
inline bool all_false(int32_8 a) { return which_true(a) == 0; }

#endif
