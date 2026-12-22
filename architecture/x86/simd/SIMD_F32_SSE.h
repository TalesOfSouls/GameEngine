/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_STDLIB_SIMD_F32_SSE_H
#define COMS_STDLIB_SIMD_F32_SSE_H

#include <immintrin.h>
#include <xmmintrin.h>

#include "../../../stdlib/Stdlib.h"
#include "SIMD_SVML_SSE.h"
#include "SIMD_I32_SSE.h"

struct f32_4 {
    union {
        #ifdef __aarch64__
            svfloat32_t s;
        #else
            __m128 s;
        #endif

        f32 v[4];
    };
};

inline f32_4 load_f32_4(const f32* mem)
{
    f32_4 simd;
    simd.s = _mm_load_ps(mem);

    return simd;
}

inline f32_4 init_f32_4(const f32* mem)
{
    f32_4 simd;
    simd.s = _mm_setr_ps(mem[0], mem[1], mem[2], mem[3]);

    return simd;
}

inline void unload_f32_4(f32_4 a, f32 *array) { _mm_store_ps(array, a.s); }

// Only changes the lanes of the mask (SSE has no masked store -> all 4 lanes are read + written, no alignment requirement)
inline void unload_masked_f32_4(f32_4 a, f32* array, f32_4 mask)
{
    _mm_storeu_ps(array, _mm_blendv_ps(_mm_loadu_ps(array), a.s, mask.s));
}

inline f32_4 init_zero_f32_4()
{
    f32_4 simd;
    simd.s = _mm_setzero_ps();

    return simd;
}

inline f32_4 init_value_f32_4(f32 value)
{
    f32_4 simd;
    simd.s = _mm_set1_ps(value);

    return simd;
}

inline f32_4 init_values_f32_4(f32 a, f32 b, f32 c, f32 d)
{
    f32_4 simd;
    simd.s = _mm_setr_ps(a, b, c, d);

    return simd;
}

// 0, 1, 2, 3
inline f32_4 init_lanes_f32_4()
{
    f32_4 simd;
    simd.s = _mm_setr_ps(0.0f, 1.0f, 2.0f, 3.0f);

    return simd;
}

inline f32_4 operator+(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_add_ps(a.s, b.s);

    return simd;
}

inline f32_4 operator-(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_sub_ps(a.s, b.s);

    return simd;
}

inline f32_4 operator-(f32_4 a) { return init_zero_f32_4() - a; }

inline f32_4 operator*(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_mul_ps(a.s, b.s);

    return simd;
}

inline f32_4 operator/(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_div_ps(a.s, b.s);

    return simd;
}

inline f32_4 operator^(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_xor_ps(a.s, b.s);

    return simd;
}

inline f32_4 &operator-=(f32_4 &a, f32_4 b)
{
    a = a - b;

    return a;
}

inline f32_4 &operator+=(f32_4 &a, f32_4 b)
{
    a = a + b;

    return a;
}

inline f32_4 &operator*=(f32_4 &a, f32_4 b)
{
    a = a * b;

    return a;
}

inline f32_4 &operator/=(f32_4 &a, f32_4 b)
{
    a = a / b;

    return a;
}

inline f32_4 &operator^=(f32_4 &a, f32_4 b)
{
    a = a ^ b;

    return a;
}

// Vector op scalar (the scalar is used for every lane)
inline f32_4 operator+(f32_4 a, f32 b) { return a + init_value_f32_4(b); }
inline f32_4 operator+(f32 a, f32_4 b) { return init_value_f32_4(a) + b; }
inline f32_4 operator-(f32_4 a, f32 b) { return a - init_value_f32_4(b); }
inline f32_4 operator-(f32 a, f32_4 b) { return init_value_f32_4(a) - b; }
inline f32_4 operator*(f32_4 a, f32 b) { return a * init_value_f32_4(b); }
inline f32_4 operator*(f32 a, f32_4 b) { return init_value_f32_4(a) * b; }
inline f32_4 operator/(f32_4 a, f32 b) { return a / init_value_f32_4(b); }
inline f32_4 operator/(f32 a, f32_4 b) { return init_value_f32_4(a) / b; }

inline f32_4 &operator+=(f32_4 &a, f32 b) { a = a + b; return a; }
inline f32_4 &operator-=(f32_4 &a, f32 b) { a = a - b; return a; }
inline f32_4 &operator*=(f32_4 &a, f32 b) { a = a * b; return a; }
inline f32_4 &operator/=(f32_4 &a, f32 b) { a = a / b; return a; }

inline f32_4 operator<(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_cmplt_ps(a.s, b.s);

    return simd;
}

inline f32_4 operator<=(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_cmple_ps(a.s, b.s);

    return simd;
}

inline f32_4 operator>(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_cmpgt_ps(a.s, b.s);

    return simd;
}

inline f32_4 operator>=(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_cmpge_ps(a.s, b.s);

    return simd;
}

inline f32_4 operator==(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_cmpeq_ps(a.s, b.s);

    return simd;
}

inline f32_4 operator!=(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_cmpneq_ps(a.s, b.s);

    return simd;
}

inline f32_4 operator<(f32_4 a, f32 b) { return a < init_value_f32_4(b); }
inline f32_4 operator<=(f32_4 a, f32 b) { return a <= init_value_f32_4(b); }
inline f32_4 operator>(f32_4 a, f32 b) { return a > init_value_f32_4(b); }
inline f32_4 operator>=(f32_4 a, f32 b) { return a >= init_value_f32_4(b); }

inline f32_4 operator&(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_and_ps(a.s, b.s);

    return simd;
}

inline f32_4 operator|(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_or_ps(a.s, b.s);

    return simd;
}

inline f32_4 &operator&=(f32_4 &a, f32_4 b)
{
    a = a & b;

    return a;
}

inline f32_4 &operator|=(f32_4 &a, f32_4 b)
{
    a = a | b;

    return a;
}

// ~a & b (e.g. remove the lanes of mask a from mask b)
inline f32_4 simd_andnot(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_andnot_ps(a.s, b.s);

    return simd;
}

inline f32_4 abs(f32_4 a)
{
    f32_4 simd;
    simd.s = _mm_andnot_ps(_mm_set1_ps(-0.0f), a.s);

    return simd;
}

inline f32_4 simd_min(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_min_ps(a.s, b.s);

    return simd;
}

inline f32_4 simd_max(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_max_ps(a.s, b.s);

    return simd;
}

inline f32_4 sign(f32_4 a)
{
    uint32 umask = (uint32) (1U << 31);
    __m128 mask        = _mm_set1_ps(*(f32 *) &umask);

    f32_4 signBit;
    signBit.s = _mm_and_ps(a.s, mask);

    f32_4 b;
    b.s = _mm_set1_ps(1.0f);

    f32_4 simd = b | signBit;

    return simd;
}

inline f32_4 floor(f32_4 a)
{
    f32_4 simd;
    simd.s = _mm_floor_ps(a.s);

    return simd;
}

inline f32_4 ceil(f32_4 a)
{
    f32_4 simd;
    simd.s = _mm_ceil_ps(a.s);

    return simd;
}

inline f32_4 sqrt(f32_4 a)
{
    f32_4 simd;
    simd.s = _mm_sqrt_ps(a.s);

    return simd;
}

// a - floor(a)
inline f32_4 fract(f32_4 a) { return a - floor(a); }

inline f32_4 sqrt_inv_approx(f32_4 a)
{
    f32_4 simd;
    simd.s = _mm_rsqrt_ps(a.s);

    return simd;
}

inline f32_4 one_over_approx(f32_4 a)
{
    f32_4 simd;
    simd.s = _mm_rcp_ps(a.s);

    return simd;
}

inline f32_4 clamp(f32_4 min_value, f32_4 a, f32_4 max_value)
{
    return simd_min(simd_max(a, min_value), max_value);
}

inline f32_4 clamp(f32 min_value, f32_4 a, f32 max_value)
{
    return clamp(init_value_f32_4(min_value), a, init_value_f32_4(max_value));
}

// a * b + c (only fused if the build has FMA, cpus without AVX2 don't support it)
inline f32_4 simd_fma(f32_4 a, f32_4 b, f32_4 c)
{
    f32_4 simd;

    #if defined(__FMA__)
        simd.s = _mm_fmadd_ps(a.s, b.s, c.s);
    #else
        simd.s = _mm_add_ps(_mm_mul_ps(a.s, b.s), c.s);
    #endif

    return simd;
}

inline f32_4 simd_fma(f32_4 a, f32 b, f32_4 c) { return simd_fma(a, init_value_f32_4(b), c); }
inline f32_4 simd_fma(f32_4 a, f32_4 b, f32 c) { return simd_fma(a, b, init_value_f32_4(c)); }
inline f32_4 simd_fma(f32_4 a, f32 b, f32 c) { return simd_fma(a, init_value_f32_4(b), init_value_f32_4(c)); }

// mask ? a : b per lane
inline f32_4 simd_select(f32_4 mask, f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = _mm_blendv_ps(b.s, a.s, mask.s);

    return simd;
}

// a + (b - a) * t
inline f32_4 simd_lerp(f32_4 a, f32_4 b, f32_4 t) { return simd_fma(b - a, t, a); }
inline f32_4 simd_lerp(f32 a, f32 b, f32_4 t) { return simd_fma(t, b - a, a); }

// Conversions + bit casts with int32_4
////////////////////////////////////////

// Truncation towards 0
inline int32_4 to_int32_4(f32_4 a)
{
    int32_4 simd;
    simd.s = _mm_cvttps_epi32(a.s);

    return simd;
}

inline f32_4 to_f32_4(int32_4 a)
{
    f32_4 simd;
    simd.s = _mm_cvtepi32_ps(a.s);

    return simd;
}

// Same bits (e.g. masks of comparisons)
inline int32_4 bits_int32_4(f32_4 a)
{
    int32_4 simd;
    simd.s = _mm_castps_si128(a.s);

    return simd;
}

inline f32_4 bits_f32_4(int32_4 a)
{
    f32_4 simd;
    simd.s = _mm_castsi128_ps(a.s);

    return simd;
}

// base[index] per lane (SSE has no gather -> one load per lane)
inline f32_4 gather_f32_4(const f32* base, int32_4 index)
{
    return init_values_f32_4(
        base[_mm_cvtsi128_si32(index.s)], base[_mm_extract_epi32(index.s, 1)],
        base[_mm_extract_epi32(index.s, 2)], base[_mm_extract_epi32(index.s, 3)]
    );
}

// Bit per lane (bit 0 = lane 0) of a mask
inline int32 which_true(f32_4 a)
{
    return _mm_movemask_ps(a.s);
}

inline bool any_true(f32_4 a)
{
    return _mm_movemask_ps(a.s) > 0;
}

inline bool all_true(f32_4 a)
{
    return _mm_movemask_ps(a.s) == 15;
}

inline bool all_false(f32_4 a)
{
    return _mm_movemask_ps(a.s) == 0;
}

inline
f32_4 simd_sin(f32_4 a)
{
    f32_4 simd;
    simd.s = _mm_sin_ps(a.s);

    return simd;
}

inline
f32_4 simd_cos(f32_4 a)
{
    f32_4 simd;
    simd.s = _mm_cos_ps(a.s);

    return simd;
}

inline
f32_4 simd_asin(f32_4 a)
{
    f32_4 simd;
    simd.s = _mm_asin_ps(a.s);

    return simd;
}

inline
f32_4 simd_acos(f32_4 a)
{
    f32_4 simd;
    simd.s = _mm_acos_ps(a.s);

    return simd;
}

// @todo implement more trigonometry function

#endif
