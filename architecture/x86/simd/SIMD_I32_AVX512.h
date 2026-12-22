/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_STDLIB_SIMD_I32_AVX512_H
#define COMS_STDLIB_SIMD_I32_AVX512_H

#include <immintrin.h>
#include <xmmintrin.h>
#include <emmintrin.h>

#include "../../../stdlib/Stdlib.h"
#include "SIMD_SVML_AVX512.h"

// @todo a lot of sse functions require high level (e.g. sse4.1) this needs to be changed to be more general
//      or better create alternative functions for the available sse version.

// @question why are we passing structs by value?
// 16 lane int32 vector (lane 0 = first element in memory)
// Comparisons return masks (all bits set = true per lane)
struct int32_16 {
    union {
        #ifdef __aarch64__
            svint32_t s;
        #else
            __m512i s;
        #endif

        int32 v[16];
    };
};

inline int32_16 load_int32_16(const int32* mem)
{
    int32_16 simd;
    simd.s = _mm512_load_epi32(mem);

    return simd;
}

// Unaligned load
inline int32_16 init_int32_16(const int32* mem)
{
    int32_16 simd;
    simd.s = _mm512_loadu_si512((const void *) mem);

    return simd;
}

// Aligned store (64 bytes)
inline void unload_int32_16(int32_16 a, int32 *array) { _mm512_store_epi32(array, a.s); }

// Stores the lanes of the mask only (no alignment needed)
inline void unload_masked_int32_16(int32_16 a, int32* array, int32_16 mask)
{
    _mm512_mask_storeu_epi32(array, _mm512_movepi32_mask(mask.s), a.s);
}

inline int32_16 init_zero_int32_16()
{
    int32_16 simd;
    simd.s = _mm512_setzero_epi32();

    return simd;
}

inline int32_16 init_value_int32_16(int32 value)
{
    int32_16 simd;
    simd.s = _mm512_set1_epi32(value);

    return simd;
}

inline int32_16 init_values_int32_16(
    int32 a, int32 b, int32 c, int32 d,
    int32 e, int32 f, int32 g, int32 h,
    int32 i, int32 j, int32 k, int32 l,
    int32 m, int32 n, int32 o, int32 p
)
{
    int32_16 simd;
    simd.s = _mm512_setr_epi32(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p);

    return simd;
}

inline int32_16 operator+(int32_16 a, int32_16 b)
{
    int32_16 simd;
    simd.s = _mm512_add_epi32(a.s, b.s);

    return simd;
}

inline int32_16 operator-(int32_16 a, int32_16 b)
{
    int32_16 simd;
    simd.s = _mm512_sub_epi32(a.s, b.s);

    return simd;
}

inline int32_16 operator-(int32_16 a) { return init_zero_int32_16() - a; }

inline int32_16 operator*(int32_16 a, int32_16 b)
{
    int32_16 simd;
    simd.s = _mm512_mullo_epi32(a.s, b.s);

    return simd;
}

inline int32_16 operator/(int32_16 a, int32_16 b)
{
    int32_16 simd;
    simd.s = _mm512_div_epi32(a.s, b.s);

    return simd;
}

inline int32_16 operator^(int32_16 a, int32_16 b)
{
    int32_16 simd;
    simd.s = _mm512_xor_epi32(a.s, b.s);

    return simd;
}

inline int32_16 &operator-=(int32_16 &a, int32_16 b)
{
    a = a - b;

    return a;
}

inline int32_16 &operator+=(int32_16 &a, int32_16 b)
{
    a = a + b;

    return a;
}

inline int32_16 &operator*=(int32_16 &a, int32_16 b)
{
    a = a * b;

    return a;
}

inline int32_16 &operator/=(int32_16 &a, int32_16 b)
{
    a.s = (a / b).s;

    return a;
}

inline int32_16 &operator^=(int32_16 &a, int32_16 b)
{
    a = a ^ b;

    return a;
}

// AVX512 comparisons return a bit per lane -> lane mask (all bits set = true) like int32_8
inline int32_16 lane_mask_int32_16(__mmask16 mask)
{
    int32_16 simd;
    simd.s = _mm512_movm_epi32(mask);

    return simd;
}

inline int32_16 operator<(int32_16 a, int32_16 b)
{
    return lane_mask_int32_16(_mm512_cmplt_epi32_mask(a.s, b.s));
}

inline int32_16 operator<=(int32_16 a, int32_16 b)
{
    return lane_mask_int32_16(_mm512_cmple_epi32_mask(a.s, b.s));
}

inline int32_16 operator>(int32_16 a, int32_16 b)
{
    return lane_mask_int32_16(_mm512_cmpgt_epi32_mask(a.s, b.s));
}

inline int32_16 operator>=(int32_16 a, int32_16 b)
{
    return lane_mask_int32_16(_mm512_cmpge_epi32_mask(a.s, b.s));
}

inline int32_16 operator==(int32_16 a, int32_16 b)
{
    return lane_mask_int32_16(_mm512_cmpeq_epi32_mask(a.s, b.s));
}

inline int32_16 operator!=(int32_16 a, int32_16 b)
{
    return lane_mask_int32_16(_mm512_cmp_epi32_mask(a.s, b.s, _MM_CMPINT_NE));
}

inline int32_16 operator&(int32_16 a, int32_16 b)
{
    int32_16 simd;
    simd.s = _mm512_and_si512(a.s, b.s);

    return simd;
}

inline int32_16 operator|(int32_16 a, int32_16 b)
{
    int32_16 simd;
    simd.s = _mm512_or_epi32(a.s, b.s);

    return simd;
}

inline int32_16 &operator&=(int32_16 &a, int32_16 b)
{
    a = a & b;

    return a;
}

inline int32_16 &operator|=(int32_16 &a, int32_16 b)
{
    a = a | b;

    return a;
}

// Vector op scalar (the scalar is used for every lane)
inline int32_16 operator+(int32_16 a, int32 b) { return a + init_value_int32_16(b); }
inline int32_16 operator-(int32_16 a, int32 b) { return a - init_value_int32_16(b); }
inline int32_16 operator*(int32_16 a, int32 b) { return a * init_value_int32_16(b); }
inline int32_16 operator&(int32_16 a, int32 b) { return a & init_value_int32_16(b); }
inline int32_16 operator|(int32_16 a, int32 b) { return a | init_value_int32_16(b); }

// Shifts of all lanes by n bits (>> is arithmetic like for int32)
inline int32_16 operator<<(int32_16 a, int32 n)
{
    int32_16 simd;
    simd.s = _mm512_sll_epi32(a.s, _mm_cvtsi32_si128(n));

    return simd;
}

inline int32_16 operator>>(int32_16 a, int32 n)
{
    int32_16 simd;
    simd.s = _mm512_sra_epi32(a.s, _mm_cvtsi32_si128(n));

    return simd;
}

// ~a & b
inline int32_16 simd_andnot(int32_16 a, int32_16 b)
{
    int32_16 simd;
    simd.s = _mm512_andnot_si512(a.s, b.s);

    return simd;
}

// mask ? a : b per lane
inline int32_16 simd_select(int32_16 mask, int32_16 a, int32_16 b)
{
    int32_16 simd;
    simd.s = _mm512_mask_blend_epi32(_mm512_movepi32_mask(mask.s), b.s, a.s);

    return simd;
}

// base[index] per lane
inline int32_16 gather_int32_16(const int32* base, int32_16 index)
{
    int32_16 simd;
    simd.s = _mm512_i32gather_epi32(index.s, (const int *) base, 4);

    return simd;
}

inline int32_16 abs(int32_16 a)
{
    int32_16 simd;
    simd.s = _mm512_abs_epi32(a.s);

    return simd;
}

inline int32_16 simd_min(int32_16 a, int32_16 b)
{
    int32_16 simd;
    simd.s = _mm512_min_epi32(a.s, b.s);

    return simd;
}

inline int32_16 simd_max(int32_16 a, int32_16 b)
{
    int32_16 simd;
    simd.s = _mm512_max_epi32(a.s, b.s);

    return simd;
}

inline int32_16 sign(int32_16 a)
{
    __m512i mask = _mm512_set1_epi32(0x80000000);
    __m512i signBit = _mm512_and_si512(a.s, mask);
    __m512i b = _mm512_set1_epi32(1);
    int32_16 simd;

    simd.s = _mm512_or_si512(b, signBit);

    return simd;
}

inline int32_16 clamp(int32_16 min_value, int32_16 a, int32_16 max_value)
{
    return simd_min(simd_max(a, min_value), max_value);
}

// Bit per lane (bit 0 = lane 0) of a mask
inline int32 which_true(int32_16 a)
{
    return _mm512_movepi32_mask(a.s);
}

inline bool any_true(int32_16 a)
{
    return _mm512_movepi32_mask(a.s) > 0;
}

inline bool all_true(int32_16 a)
{
    return _mm512_movepi32_mask(a.s) == 65535;
}

inline bool all_false(int32_16 a)
{
    return _mm512_movepi32_mask(a.s) == 0;
}

#endif
