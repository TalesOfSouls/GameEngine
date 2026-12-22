/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_STDLIB_SIMD_F32_AVX512_H
#define COMS_STDLIB_SIMD_F32_AVX512_H

#include <immintrin.h>
#include <xmmintrin.h>

#include "../../../stdlib/Stdlib.h"
#include "SIMD_SVML_AVX512.h"
#include "SIMD_I32_AVX512.h"

// 16 lane f32 vector (lane 0 = first element in memory)
// Comparisons return masks (all bits set = true per lane), evaluate them with which_true() or pick lanes with simd_select()

struct f32_16 {
    union {
        #ifdef __aarch64__
            svfloat32_t s;
        #else
            __m512 s;
        #endif

        f32 v[16];
    };
};

inline f32_16 load_f32_16(const f32* mem)
{
    f32_16 simd;
    simd.s = _mm512_load_ps(mem);

    return simd;
}

// Unaligned load
inline f32_16 init_f32_16(const f32* mem)
{
    f32_16 simd;
    simd.s = _mm512_loadu_ps(mem);

    return simd;
}

// Aligned store (64 bytes)
inline void unload_f32_16(f32_16 a, f32 *array) { _mm512_store_ps(array, a.s); }

// Stores the lanes of the mask only (no alignment needed)
inline void unload_masked_f32_16(f32_16 a, f32* array, f32_16 mask)
{
    _mm512_mask_storeu_ps(array, _mm512_movepi32_mask(_mm512_castps_si512(mask.s)), a.s);
}

inline f32_16 init_zero_f32_16()
{
    f32_16 simd;
    simd.s = _mm512_setzero_ps();

    return simd;
}

inline f32_16 init_value_f32_16(f32 value)
{
    f32_16 simd;
    simd.s = _mm512_set1_ps(value);

    return simd;
}

inline f32_16 init_values_f32_16(
    f32 a, f32 b, f32 c, f32 d,
    f32 e, f32 f, f32 g, f32 h,
    f32 i, f32 j, f32 k, f32 l,
    f32 m, f32 n, f32 o, f32 p
)
{
    f32_16 simd;
    simd.s = _mm512_setr_ps(a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p);

    return simd;
}

// 0, 1, ..., 15
inline f32_16 init_lanes_f32_16()
{
    f32_16 simd;
    simd.s = _mm512_setr_ps(
        0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f,
        8.0f, 9.0f, 10.0f, 11.0f, 12.0f, 13.0f, 14.0f, 15.0f
    );

    return simd;
}

inline f32_16 operator+(f32_16 a, f32_16 b)
{
    f32_16 simd;
    simd.s = _mm512_add_ps(a.s, b.s);

    return simd;
}

inline f32_16 operator-(f32_16 a, f32_16 b)
{
    f32_16 simd;
    simd.s = _mm512_sub_ps(a.s, b.s);

    return simd;
}

inline f32_16 operator-(f32_16 a) { return init_zero_f32_16() - a; }

inline f32_16 operator*(f32_16 a, f32_16 b)
{
    f32_16 simd;
    simd.s = _mm512_mul_ps(a.s, b.s);

    return simd;
}

inline f32_16 operator/(f32_16 a, f32_16 b)
{
    f32_16 simd;
    simd.s = _mm512_div_ps(a.s, b.s);

    return simd;
}

inline f32_16 operator^(f32_16 a, f32_16 b)
{
    f32_16 simd;
    simd.s = _mm512_xor_ps(a.s, b.s);

    return simd;
}

inline f32_16 &operator-=(f32_16 &a, f32_16 b)
{
    a = a - b;

    return a;
}

inline f32_16 &operator+=(f32_16 &a, f32_16 b)
{
    a = a + b;

    return a;
}

inline f32_16 &operator*=(f32_16 &a, f32_16 b)
{
    a = a * b;

    return a;
}

inline f32_16 &operator/=(f32_16 &a, f32_16 b)
{
    a = a / b;

    return a;
}

inline f32_16 &operator^=(f32_16 &a, f32_16 b)
{
    a = a ^ b;

    return a;
}

// Vector op scalar (the scalar is used for every lane)
inline f32_16 operator+(f32_16 a, f32 b) { return a + init_value_f32_16(b); }
inline f32_16 operator+(f32 a, f32_16 b) { return init_value_f32_16(a) + b; }
inline f32_16 operator-(f32_16 a, f32 b) { return a - init_value_f32_16(b); }
inline f32_16 operator-(f32 a, f32_16 b) { return init_value_f32_16(a) - b; }
inline f32_16 operator*(f32_16 a, f32 b) { return a * init_value_f32_16(b); }
inline f32_16 operator*(f32 a, f32_16 b) { return init_value_f32_16(a) * b; }
inline f32_16 operator/(f32_16 a, f32 b) { return a / init_value_f32_16(b); }
inline f32_16 operator/(f32 a, f32_16 b) { return init_value_f32_16(a) / b; }

inline f32_16 &operator+=(f32_16 &a, f32 b) { a = a + b; return a; }
inline f32_16 &operator-=(f32_16 &a, f32 b) { a = a - b; return a; }
inline f32_16 &operator*=(f32_16 &a, f32 b) { a = a * b; return a; }
inline f32_16 &operator/=(f32_16 &a, f32 b) { a = a / b; return a; }

// AVX512 comparisons return a bit per lane -> lane mask (all bits set = true) like f32_8
inline f32_16 lane_mask_f32_16(__mmask16 mask)
{
    f32_16 simd;
    simd.s = _mm512_castsi512_ps(_mm512_movm_epi32(mask));

    return simd;
}

inline f32_16 operator<(f32_16 a, f32_16 b)
{
    return lane_mask_f32_16(_mm512_cmp_ps_mask(a.s, b.s, _CMP_LT_OQ));
}

inline f32_16 operator<=(f32_16 a, f32_16 b)
{
    return lane_mask_f32_16(_mm512_cmp_ps_mask(a.s, b.s, _CMP_LE_OQ));
}

inline f32_16 operator>(f32_16 a, f32_16 b)
{
    return lane_mask_f32_16(_mm512_cmp_ps_mask(a.s, b.s, _CMP_GT_OQ));
}

inline f32_16 operator>=(f32_16 a, f32_16 b)
{
    return lane_mask_f32_16(_mm512_cmp_ps_mask(a.s, b.s, _CMP_GE_OQ));
}

inline f32_16 operator==(f32_16 a, f32_16 b)
{
    return lane_mask_f32_16(_mm512_cmp_ps_mask(a.s, b.s, _CMP_EQ_OQ));
}

inline f32_16 operator!=(f32_16 a, f32_16 b)
{
    return lane_mask_f32_16(_mm512_cmp_ps_mask(a.s, b.s, _CMP_NEQ_OQ));
}

inline f32_16 operator<(f32_16 a, f32 b) { return a < init_value_f32_16(b); }
inline f32_16 operator<=(f32_16 a, f32 b) { return a <= init_value_f32_16(b); }
inline f32_16 operator>(f32_16 a, f32 b) { return a > init_value_f32_16(b); }
inline f32_16 operator>=(f32_16 a, f32 b) { return a >= init_value_f32_16(b); }

inline f32_16 operator&(f32_16 a, f32_16 b)
{
    f32_16 simd;
    simd.s = _mm512_and_ps(a.s, b.s);

    return simd;
}

inline f32_16 operator|(f32_16 a, f32_16 b)
{
    f32_16 simd;
    simd.s = _mm512_or_ps(a.s, b.s);

    return simd;
}

inline f32_16 &operator&=(f32_16 &a, f32_16 b)
{
    a = a & b;

    return a;
}

inline f32_16 &operator|=(f32_16 &a, f32_16 b)
{
    a = a | b;

    return a;
}

// ~a & b (e.g. remove the lanes of mask a from mask b)
inline f32_16 simd_andnot(f32_16 a, f32_16 b)
{
    f32_16 simd;
    simd.s = _mm512_andnot_ps(a.s, b.s);

    return simd;
}

inline f32_16 abs(f32_16 a)
{
    f32_16 simd;
    simd.s = _mm512_abs_ps(a.s);

    return simd;
}

inline f32_16 simd_min(f32_16 a, f32_16 b)
{
    f32_16 simd;
    simd.s = _mm512_min_ps(a.s, b.s);

    return simd;
}

inline f32_16 simd_max(f32_16 a, f32_16 b)
{
    f32_16 simd;
    simd.s = _mm512_max_ps(a.s, b.s);

    return simd;
}

inline f32_16 sign(f32_16 a)
{
    uint32 umask = (uint32) (1U << 31);
    __m512 mask        = _mm512_set1_ps(*(f32 *) &umask);

    f32_16 signBit;
    signBit.s = _mm512_and_ps(a.s, mask);

    f32_16 b;
    b.s = _mm512_set1_ps(1.0f);

    f32_16 simd = b | signBit;

    return simd;
}

// _mm512_floor_ps/_mm512_ceil_ps are SVML function calls with MSVC, roundscale is a single instruction
inline f32_16 floor(f32_16 a)
{
    f32_16 simd;
    simd.s = _mm512_roundscale_ps(a.s, _MM_FROUND_TO_NEG_INF | _MM_FROUND_NO_EXC);

    return simd;
}

inline f32_16 ceil(f32_16 a)
{
    f32_16 simd;
    simd.s = _mm512_roundscale_ps(a.s, _MM_FROUND_TO_POS_INF | _MM_FROUND_NO_EXC);

    return simd;
}

inline f32_16 sqrt(f32_16 a)
{
    f32_16 simd;
    simd.s = _mm512_sqrt_ps(a.s);

    return simd;
}

// a - floor(a)
inline f32_16 fract(f32_16 a) { return a - floor(a); }

inline f32_16 sqrt_inv_approx(f32_16 a)
{
    f32_16 simd;
    simd.s = _mm512_rsqrt14_ps(a.s);

    return simd;
}

inline f32_16 one_over_approx(f32_16 a)
{
    f32_16 simd;
    simd.s = _mm512_rcp14_ps(a.s);

    return simd;
}

inline f32_16 clamp(f32_16 min_value, f32_16 a, f32_16 max_value)
{
    return simd_min(simd_max(a, min_value), max_value);
}

inline f32_16 clamp(f32 min_value, f32_16 a, f32 max_value)
{
    return simd_min(simd_max(a, init_value_f32_16(min_value)), init_value_f32_16(max_value));
}

// a * b + c (fused, one rounding)
inline f32_16 simd_fma(f32_16 a, f32_16 b, f32_16 c)
{
    f32_16 simd;
    simd.s = _mm512_fmadd_ps(a.s, b.s, c.s);

    return simd;
}

inline f32_16 simd_fma(f32_16 a, f32 b, f32_16 c) { return simd_fma(a, init_value_f32_16(b), c); }
inline f32_16 simd_fma(f32_16 a, f32_16 b, f32 c) { return simd_fma(a, b, init_value_f32_16(c)); }
inline f32_16 simd_fma(f32_16 a, f32 b, f32 c) { return simd_fma(a, init_value_f32_16(b), init_value_f32_16(c)); }

// mask ? a : b per lane
inline f32_16 simd_select(f32_16 mask, f32_16 a, f32_16 b)
{
    f32_16 simd;
    simd.s = _mm512_mask_blend_ps(_mm512_movepi32_mask(_mm512_castps_si512(mask.s)), b.s, a.s);

    return simd;
}

// a + (b - a) * t
inline f32_16 simd_lerp(f32_16 a, f32_16 b, f32_16 t) { return simd_fma(b - a, t, a); }
inline f32_16 simd_lerp(f32 a, f32 b, f32_16 t) { return simd_fma(t, b - a, a); }

// Conversions + bit casts with int32_16
////////////////////////////////////////

// Truncation towards 0
inline int32_16 to_int32_16(f32_16 a)
{
    int32_16 simd;
    simd.s = _mm512_cvttps_epi32(a.s);

    return simd;
}

inline f32_16 to_f32_16(int32_16 a)
{
    f32_16 simd;
    simd.s = _mm512_cvtepi32_ps(a.s);

    return simd;
}

// Same bits (e.g. masks of comparisons)
inline int32_16 bits_int32_16(f32_16 a)
{
    int32_16 simd;
    simd.s = _mm512_castps_si512(a.s);

    return simd;
}

inline f32_16 bits_f32_16(int32_16 a)
{
    f32_16 simd;
    simd.s = _mm512_castsi512_ps(a.s);

    return simd;
}

// base[index] per lane
inline f32_16 gather_f32_16(const f32* base, int32_16 index)
{
    f32_16 simd;
    simd.s = _mm512_i32gather_ps(index.s, base, 4);

    return simd;
}

// Bit per lane (bit 0 = lane 0) of a mask
inline int32 which_true(f32_16 a)
{
    return _mm512_movepi32_mask(_mm512_castps_si512(a.s));
}

inline bool any_true(f32_16 a)
{
    return _mm512_movepi32_mask(_mm512_castps_si512(a.s)) > 0;
}

inline bool all_true(f32_16 a)
{
    return _mm512_movepi32_mask(_mm512_castps_si512(a.s)) == 65535;
}

inline bool all_false(f32_16 a)
{
    return _mm512_movepi32_mask(_mm512_castps_si512(a.s)) == 0;
}

inline
f32_16 simd_sin(f32_16 a)
{
    f32_16 simd;
    simd.s = _mm512_sin_ps(a.s);

    return simd;
}

inline
f32_16 simd_cos(f32_16 a)
{
    f32_16 simd;
    simd.s = _mm512_cos_ps(a.s);

    return simd;
}

inline
f32_16 simd_asin(f32_16 a)
{
    f32_16 simd;
    simd.s = _mm512_asin_ps(a.s);

    return simd;
}

inline
f32_16 simd_acos(f32_16 a)
{
    f32_16 simd;
    simd.s = _mm512_acos_ps(a.s);

    return simd;
}

// @todo implement more trigonometry function

#endif
