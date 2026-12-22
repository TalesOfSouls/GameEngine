/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_STDLIB_SIMD_F32_AVX2_H
#define COMS_STDLIB_SIMD_F32_AVX2_H

#include <immintrin.h>
#include <xmmintrin.h>

#include "../../../stdlib/Stdlib.h"
#include "SIMD_SVML_AVX2.h"
#include "SIMD_I32_AVX2.h"

// 8 lane f32 vector (lane 0 = first element in memory)
// Comparisons return masks (all bits set = true per lane), evaluate them with which_true() or pick lanes with simd_select()

struct f32_8 {
    union {
        #ifdef __aarch64__
            svfloat32_t s;
        #else
            __m256 s;
        #endif

        f32 v[8];
    };
};

inline f32_8 load_f32_8(const f32* mem)
{
    f32_8 simd;
    simd.s = _mm256_load_ps(mem);

    return simd;
}

// Unaligned load
inline f32_8 init_f32_8(const f32* mem)
{
    f32_8 simd;
    simd.s = _mm256_loadu_ps(mem);

    return simd;
}

// Aligned store (32 bytes)
inline void unload_f32_8(f32_8 a, f32 *array) { _mm256_store_ps(array, a.s); }

// Stores the lanes of the mask only (no alignment needed)
inline void unload_masked_f32_8(f32_8 a, f32* array, f32_8 mask)
{
    _mm256_maskstore_ps(array, _mm256_castps_si256(mask.s), a.s);
}

inline f32_8 init_zero_f32_8()
{
    f32_8 simd;
    simd.s = _mm256_setzero_ps();

    return simd;
}

inline f32_8 init_value_f32_8(f32 value)
{
    f32_8 simd;
    simd.s = _mm256_set1_ps(value);

    return simd;
}

inline f32_8 init_values_f32_8(
    f32 a, f32 b, f32 c, f32 d,
    f32 e, f32 f, f32 g, f32 h
)
{
    f32_8 simd;
    simd.s = _mm256_setr_ps(a, b, c, d, e, f, g, h);

    return simd;
}

// 0, 1, ..., 7
inline f32_8 init_lanes_f32_8()
{
    f32_8 simd;
    simd.s = _mm256_setr_ps(0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f);

    return simd;
}

inline f32_8 operator+(f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_add_ps(a.s, b.s);

    return simd;
}

inline f32_8 operator-(f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_sub_ps(a.s, b.s);

    return simd;
}

inline f32_8 operator-(f32_8 a) { return init_zero_f32_8() - a; }

inline f32_8 operator*(f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_mul_ps(a.s, b.s);

    return simd;
}

inline f32_8 operator/(f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_div_ps(a.s, b.s);

    return simd;
}

inline f32_8 operator^(f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_xor_ps(a.s, b.s);

    return simd;
}

inline f32_8 &operator-=(f32_8 &a, f32_8 b)
{
    a = a - b;

    return a;
}

inline f32_8 &operator+=(f32_8 &a, f32_8 b)
{
    a = a + b;

    return a;
}

inline f32_8 &operator*=(f32_8 &a, f32_8 b)
{
    a = a * b;

    return a;
}

inline f32_8 &operator/=(f32_8 &a, f32_8 b)
{
    a = a / b;

    return a;
}

inline f32_8 &operator^=(f32_8 &a, f32_8 b)
{
    a = a ^ b;

    return a;
}

// Vector op scalar (the scalar is used for every lane)
inline f32_8 operator+(f32_8 a, f32 b) { return a + init_value_f32_8(b); }
inline f32_8 operator+(f32 a, f32_8 b) { return init_value_f32_8(a) + b; }
inline f32_8 operator-(f32_8 a, f32 b) { return a - init_value_f32_8(b); }
inline f32_8 operator-(f32 a, f32_8 b) { return init_value_f32_8(a) - b; }
inline f32_8 operator*(f32_8 a, f32 b) { return a * init_value_f32_8(b); }
inline f32_8 operator*(f32 a, f32_8 b) { return init_value_f32_8(a) * b; }
inline f32_8 operator/(f32_8 a, f32 b) { return a / init_value_f32_8(b); }
inline f32_8 operator/(f32 a, f32_8 b) { return init_value_f32_8(a) / b; }

inline f32_8 &operator+=(f32_8 &a, f32 b) { a = a + b; return a; }
inline f32_8 &operator-=(f32_8 &a, f32 b) { a = a - b; return a; }
inline f32_8 &operator*=(f32_8 &a, f32 b) { a = a * b; return a; }
inline f32_8 &operator/=(f32_8 &a, f32 b) { a = a / b; return a; }

inline f32_8 operator<(f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_cmp_ps(a.s, b.s, _CMP_LT_OQ);

    return simd;
}

inline f32_8 operator<=(f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_cmp_ps(a.s, b.s, _CMP_LE_OQ);

    return simd;
}

inline f32_8 operator>(f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_cmp_ps(a.s, b.s, _CMP_GT_OQ);

    return simd;
}

inline f32_8 operator>=(f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_cmp_ps(a.s, b.s, _CMP_GE_OQ);

    return simd;
}

inline f32_8 operator==(f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_cmp_ps(a.s, b.s, _CMP_EQ_OQ);

    return simd;
}

inline f32_8 operator!=(f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_cmp_ps(a.s, b.s, _CMP_NEQ_OQ);

    return simd;
}

inline f32_8 operator<(f32_8 a, f32 b) { return a < init_value_f32_8(b); }
inline f32_8 operator<=(f32_8 a, f32 b) { return a <= init_value_f32_8(b); }
inline f32_8 operator>(f32_8 a, f32 b) { return a > init_value_f32_8(b); }
inline f32_8 operator>=(f32_8 a, f32 b) { return a >= init_value_f32_8(b); }

inline f32_8 operator&(f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_and_ps(a.s, b.s);

    return simd;
}

inline f32_8 operator|(f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_or_ps(a.s, b.s);

    return simd;
}

inline f32_8 &operator&=(f32_8 &a, f32_8 b)
{
    a = a & b;

    return a;
}

inline f32_8 &operator|=(f32_8 &a, f32_8 b)
{
    a = a | b;

    return a;
}

// ~a & b (e.g. remove the lanes of mask a from mask b)
inline f32_8 simd_andnot(f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_andnot_ps(a.s, b.s);

    return simd;
}

inline f32_8 abs(f32_8 a)
{
    // Clears the sign bit
    f32_8 simd;
    simd.s = _mm256_andnot_ps(_mm256_set1_ps(-0.0f), a.s);

    return simd;
}

inline f32_8 simd_min(f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_min_ps(a.s, b.s);

    return simd;
}

inline f32_8 simd_max(f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_max_ps(a.s, b.s);

    return simd;
}

inline f32_8 sign(f32_8 a)
{
    uint32 umask = (uint32) (1U << 31);
    __m256 mask        = _mm256_set1_ps(*(f32 *) &umask);

    f32_8 signBit;
    signBit.s = _mm256_and_ps(a.s, mask);

    f32_8 b;
    b.s = _mm256_set1_ps(1.0f);

    f32_8 simd = b | signBit;

    return simd;
}

inline f32_8 floor(f32_8 a)
{
    f32_8 simd;
    simd.s = _mm256_floor_ps(a.s);

    return simd;
}

inline f32_8 ceil(f32_8 a)
{
    f32_8 simd;
    simd.s = _mm256_ceil_ps(a.s);

    return simd;
}

inline f32_8 sqrt(f32_8 a)
{
    f32_8 simd;
    simd.s = _mm256_sqrt_ps(a.s);

    return simd;
}

// a - floor(a)
inline f32_8 fract(f32_8 a) { return a - floor(a); }

inline f32_8 sqrt_inv_approx(f32_8 a)
{
    f32_8 simd;
    simd.s = _mm256_rsqrt_ps(a.s);

    return simd;
}

inline f32_8 one_over_approx(f32_8 a)
{
    f32_8 simd;
    simd.s = _mm256_rcp_ps(a.s);

    return simd;
}

inline f32_8 clamp(f32_8 min_value, f32_8 a, f32_8 max_value)
{
    return simd_min(simd_max(a, min_value), max_value);
}

inline f32_8 clamp(f32 min_value, f32_8 a, f32 max_value)
{
    return simd_min(simd_max(a, init_value_f32_8(min_value)), init_value_f32_8(max_value));
}

// a * b + c (fused, one rounding)
inline f32_8 simd_fma(f32_8 a, f32_8 b, f32_8 c)
{
    f32_8 simd;
    simd.s = _mm256_fmadd_ps(a.s, b.s, c.s);

    return simd;
}

inline f32_8 simd_fma(f32_8 a, f32 b, f32_8 c) { return simd_fma(a, init_value_f32_8(b), c); }
inline f32_8 simd_fma(f32_8 a, f32_8 b, f32 c) { return simd_fma(a, b, init_value_f32_8(c)); }
inline f32_8 simd_fma(f32_8 a, f32 b, f32 c) { return simd_fma(a, init_value_f32_8(b), init_value_f32_8(c)); }

// mask ? a : b per lane
inline f32_8 simd_select(f32_8 mask, f32_8 a, f32_8 b)
{
    f32_8 simd;
    simd.s = _mm256_blendv_ps(b.s, a.s, mask.s);

    return simd;
}

// a + (b - a) * t
inline f32_8 simd_lerp(f32_8 a, f32_8 b, f32_8 t) { return simd_fma(b - a, t, a); }
inline f32_8 simd_lerp(f32 a, f32 b, f32_8 t) { return simd_fma(t, b - a, a); }

// Conversions + bit casts with int32_8
////////////////////////////////////////

// Truncation towards 0
inline int32_8 to_int32_8(f32_8 a)
{
    int32_8 simd;
    simd.s = _mm256_cvttps_epi32(a.s);

    return simd;
}

inline f32_8 to_f32_8(int32_8 a)
{
    f32_8 simd;
    simd.s = _mm256_cvtepi32_ps(a.s);

    return simd;
}

// Same bits (e.g. masks of comparisons)
inline int32_8 bits_int32_8(f32_8 a)
{
    int32_8 simd;
    simd.s = _mm256_castps_si256(a.s);

    return simd;
}

inline f32_8 bits_f32_8(int32_8 a)
{
    f32_8 simd;
    simd.s = _mm256_castsi256_ps(a.s);

    return simd;
}

// base[index] per lane
inline f32_8 gather_f32_8(const f32* base, int32_8 index)
{
    f32_8 simd;
    simd.s = _mm256_i32gather_ps(base, index.s, 4);

    return simd;
}

// Bit per lane (bit 0 = lane 0) of a mask
inline int32 which_true(f32_8 a)
{
    return _mm256_movemask_ps(a.s);
}

inline bool any_true(f32_8 a)
{
    return _mm256_movemask_ps(a.s) != 0;
}

inline bool all_true(f32_8 a)
{
    return _mm256_movemask_ps(a.s) == 255;
}

inline bool all_false(f32_8 a)
{
    return _mm256_movemask_ps(a.s) == 0;
}

inline
void simd_cmp_le(const __m256* __restrict a, f32 b, bool* __restrict result, int32 count)
{
    __m256 b_8 = _mm256_set1_ps(b);

    for (int32 i = 0; i < count; ++i) {
        int32 mask = _mm256_movemask_ps(_mm256_cmp_ps(a[i], b_8, _CMP_LE_OQ));

        for (int32 j = 0; j < 8; ++j) {
            result[i * 8 + j] = (mask & (1 << j)) != 0;
        }
    }
}

inline
f32_8 simd_sin(f32_8 a)
{
    f32_8 simd;
    simd.s = _mm256_sin_ps(a.s);

    return simd;
}

inline
f32_8 simd_cos(f32_8 a)
{
    f32_8 simd;
    simd.s = _mm256_cos_ps(a.s);

    return simd;
}

inline
f32_8 simd_asin(f32_8 a)
{
    f32_8 simd;
    simd.s = _mm256_asin_ps(a.s);

    return simd;
}

inline
f32_8 simd_acos(f32_8 a)
{
    f32_8 simd;
    simd.s = _mm256_acos_ps(a.s);

    return simd;
}

inline
void simd_div(const f32* __restrict a, f32 b, __m256* __restrict result, int32 count)
{
    int32 i = 0;
    int32 j = 0;

    // @todo this his how all the functions should be implemented that take in baseic types and output basic types
    __m256 a_8;
    __m256 b_8 = _mm256_set1_ps(b);
    __m256 result_8;

    for (; i <= count - 8; i += 8) {
        a_8 = _mm256_load_ps(a);
        result_8 = _mm256_div_ps(a_8, b_8);
        result[j] = result_8;

        a += 8;
        ++j;
    }

    int32 diff = count - i;
    alignas(32) f32 temp[8];

    for (int32 k = 0; k < diff; k++) {
        temp[k] = a[i + k] / b;
    }

    result[j] = _mm256_load_ps(temp);
}

#endif
