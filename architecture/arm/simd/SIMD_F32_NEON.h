/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ARCHITECTURE_ARM_SIMD_F32_NEON_H
#define COMS_ARCHITECTURE_ARM_SIMD_F32_NEON_H

#include "../../../stdlib/Stdlib.h"
#include "SIMD_I32_NEON.h"

// 4 lane f32 vector (lane 0 = first element in memory), same functions as the x86 types (e.g. f32_8)
// Comparisons return masks (all bits set = true per lane), evaluate them with which_true() or pick lanes with simd_select()
struct f32_4 {
    union {
        float32x4_t s;

        f32 v[4];
    };
};

// NEON loads/stores have no alignment requirement
inline f32_4 load_f32_4(const f32* mem)
{
    f32_4 simd;
    simd.s = vld1q_f32(mem);

    return simd;
}

inline f32_4 init_f32_4(const f32* mem) { return load_f32_4(mem); }

inline void unload_f32_4(f32_4 a, f32* array) { vst1q_f32(array, a.s); }

// Only changes the lanes of the mask (NEON has no masked store -> all 4 lanes are read + written)
inline void unload_masked_f32_4(f32_4 a, f32* array, f32_4 mask)
{
    vst1q_f32(array, vbslq_f32(vreinterpretq_u32_f32(mask.s), a.s, vld1q_f32(array)));
}

inline f32_4 init_zero_f32_4()
{
    f32_4 simd;
    simd.s = vdupq_n_f32(0.0f);

    return simd;
}

inline f32_4 init_value_f32_4(f32 value)
{
    f32_4 simd;
    simd.s = vdupq_n_f32(value);

    return simd;
}

inline f32_4 init_values_f32_4(f32 a, f32 b, f32 c, f32 d)
{
    // No brace initialization of the vector types (msvc defines them as unions)
    const f32 values[4] = {a, b, c, d};

    return load_f32_4(values);
}

// 0, 1, 2, 3
inline f32_4 init_lanes_f32_4()
{
    static const f32 LANES[4] = {0.0f, 1.0f, 2.0f, 3.0f};

    return load_f32_4(LANES);
}

inline f32_4 operator+(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = vaddq_f32(a.s, b.s);

    return simd;
}

inline f32_4 operator-(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = vsubq_f32(a.s, b.s);

    return simd;
}

inline f32_4 operator*(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = vmulq_f32(a.s, b.s);

    return simd;
}

inline f32_4 operator/(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = vdivq_f32(a.s, b.s);

    return simd;
}

inline f32_4 operator-(f32_4 a)
{
    f32_4 simd;
    simd.s = vnegq_f32(a.s);

    return simd;
}

inline f32_4 operator^(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = vreinterpretq_f32_u32(veorq_u32(vreinterpretq_u32_f32(a.s), vreinterpretq_u32_f32(b.s)));

    return simd;
}

inline f32_4 operator&(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(a.s), vreinterpretq_u32_f32(b.s)));

    return simd;
}

inline f32_4 operator|(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = vreinterpretq_f32_u32(vorrq_u32(vreinterpretq_u32_f32(a.s), vreinterpretq_u32_f32(b.s)));

    return simd;
}

inline f32_4 &operator+=(f32_4 &a, f32_4 b) { a = a + b; return a; }
inline f32_4 &operator-=(f32_4 &a, f32_4 b) { a = a - b; return a; }
inline f32_4 &operator*=(f32_4 &a, f32_4 b) { a = a * b; return a; }
inline f32_4 &operator/=(f32_4 &a, f32_4 b) { a = a / b; return a; }
inline f32_4 &operator^=(f32_4 &a, f32_4 b) { a = a ^ b; return a; }
inline f32_4 &operator&=(f32_4 &a, f32_4 b) { a = a & b; return a; }
inline f32_4 &operator|=(f32_4 &a, f32_4 b) { a = a | b; return a; }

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
    simd.s = vreinterpretq_f32_u32(vcltq_f32(a.s, b.s));

    return simd;
}

inline f32_4 operator<=(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = vreinterpretq_f32_u32(vcleq_f32(a.s, b.s));

    return simd;
}

inline f32_4 operator>(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = vreinterpretq_f32_u32(vcgtq_f32(a.s, b.s));

    return simd;
}

inline f32_4 operator>=(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = vreinterpretq_f32_u32(vcgeq_f32(a.s, b.s));

    return simd;
}

inline f32_4 operator==(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = vreinterpretq_f32_u32(vceqq_f32(a.s, b.s));

    return simd;
}

inline f32_4 operator!=(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = vreinterpretq_f32_u32(vmvnq_u32(vceqq_f32(a.s, b.s)));

    return simd;
}

inline f32_4 operator<(f32_4 a, f32 b) { return a < init_value_f32_4(b); }
inline f32_4 operator<=(f32_4 a, f32 b) { return a <= init_value_f32_4(b); }
inline f32_4 operator>(f32_4 a, f32 b) { return a > init_value_f32_4(b); }
inline f32_4 operator>=(f32_4 a, f32 b) { return a >= init_value_f32_4(b); }

// ~a & b (e.g. remove the lanes of mask a from mask b)
inline f32_4 simd_andnot(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(b.s), vreinterpretq_u32_f32(a.s)));

    return simd;
}

inline f32_4 abs(f32_4 a)
{
    f32_4 simd;
    simd.s = vabsq_f32(a.s);

    return simd;
}

inline f32_4 simd_min(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = vminq_f32(a.s, b.s);

    return simd;
}

inline f32_4 simd_max(f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = vmaxq_f32(a.s, b.s);

    return simd;
}

inline f32_4 floor(f32_4 a)
{
    f32_4 simd;
    simd.s = vrndmq_f32(a.s);

    return simd;
}

inline f32_4 ceil(f32_4 a)
{
    f32_4 simd;
    simd.s = vrndpq_f32(a.s);

    return simd;
}

inline f32_4 sqrt(f32_4 a)
{
    f32_4 simd;
    simd.s = vsqrtq_f32(a.s);

    return simd;
}

// a - floor(a)
inline f32_4 fract(f32_4 a) { return a - floor(a); }

inline f32_4 sqrt_inv_approx(f32_4 a)
{
    f32_4 simd;
    simd.s = vrsqrteq_f32(a.s);

    return simd;
}

inline f32_4 one_over_approx(f32_4 a)
{
    f32_4 simd;
    simd.s = vrecpeq_f32(a.s);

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

// a * b + c (fused, one rounding)
inline f32_4 simd_fma(f32_4 a, f32_4 b, f32_4 c)
{
    f32_4 simd;
    simd.s = vfmaq_f32(c.s, a.s, b.s);

    return simd;
}

inline f32_4 simd_fma(f32_4 a, f32 b, f32_4 c) { return simd_fma(a, init_value_f32_4(b), c); }
inline f32_4 simd_fma(f32_4 a, f32_4 b, f32 c) { return simd_fma(a, b, init_value_f32_4(c)); }
inline f32_4 simd_fma(f32_4 a, f32 b, f32 c) { return simd_fma(a, init_value_f32_4(b), init_value_f32_4(c)); }

// mask ? a : b per lane
inline f32_4 simd_select(f32_4 mask, f32_4 a, f32_4 b)
{
    f32_4 simd;
    simd.s = vbslq_f32(vreinterpretq_u32_f32(mask.s), a.s, b.s);

    return simd;
}

// a + (b - a) * t
inline f32_4 simd_lerp(f32_4 a, f32_4 b, f32_4 t) { return simd_fma(b - a, t, a); }
inline f32_4 simd_lerp(f32 a, f32 b, f32_4 t) { return simd_fma(t, b - a, a); }

// Conversions + bit casts with int32_4
////////////////////////////////////////

// Truncation towards 0 (out of range values saturate, x86 returns INT32_MIN)
inline int32_4 to_int32_4(f32_4 a)
{
    int32_4 simd;
    simd.s = vcvtq_s32_f32(a.s);

    return simd;
}

inline f32_4 to_f32_4(int32_4 a)
{
    f32_4 simd;
    simd.s = vcvtq_f32_s32(a.s);

    return simd;
}

// Same bits (e.g. masks of comparisons)
inline int32_4 bits_int32_4(f32_4 a)
{
    int32_4 simd;
    simd.s = vreinterpretq_s32_f32(a.s);

    return simd;
}

inline f32_4 bits_f32_4(int32_4 a)
{
    f32_4 simd;
    simd.s = vreinterpretq_f32_s32(a.s);

    return simd;
}

// base[index] per lane (NEON has no gather -> one load per lane)
inline f32_4 gather_f32_4(const f32* base, int32_4 index)
{
    float32x4_t r = vld1q_dup_f32(base + vgetq_lane_s32(index.s, 0));
    r = vld1q_lane_f32(base + vgetq_lane_s32(index.s, 1), r, 1);
    r = vld1q_lane_f32(base + vgetq_lane_s32(index.s, 2), r, 2);
    r = vld1q_lane_f32(base + vgetq_lane_s32(index.s, 3), r, 3);

    f32_4 simd;
    simd.s = r;

    return simd;
}

// Bit per lane (bit 0 = lane 0) of a mask
inline int32 which_true(f32_4 a) { return which_true(bits_int32_4(a)); }
inline bool any_true(f32_4 a) { return any_true(bits_int32_4(a)); }
inline bool all_true(f32_4 a) { return all_true(bits_int32_4(a)); }
inline bool all_false(f32_4 a) { return all_false(bits_int32_4(a)); }

#endif
