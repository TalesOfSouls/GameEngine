/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ARCHITECTURE_ARM_SIMD_I32_NEON_H
#define COMS_ARCHITECTURE_ARM_SIMD_I32_NEON_H

// arm_neon.h is included by Types.h
#include "../../../stdlib/Stdlib.h"

// 4 lane int32 vector (lane 0 = first element in memory), same functions as the x86 types (e.g. int32_8)
// Comparisons return masks (all bits set = true per lane)
struct int32_4 {
    union {
        int32x4_t s;

        int32 v[4];
    };
};

// NEON loads/stores have no alignment requirement
inline int32_4 load_int32_4(const int32* mem)
{
    int32_4 simd;
    simd.s = vld1q_s32(mem);

    return simd;
}

inline int32_4 init_int32_4(const int32* mem) { return load_int32_4(mem); }

inline void unload_int32_4(int32_4 a, int32* array) { vst1q_s32(array, a.s); }

// Only changes the lanes of the mask (NEON has no masked store -> all 4 lanes are read + written)
inline void unload_masked_int32_4(int32_4 a, int32* array, int32_4 mask)
{
    vst1q_s32(array, vbslq_s32(vreinterpretq_u32_s32(mask.s), a.s, vld1q_s32(array)));
}

inline int32_4 init_zero_int32_4()
{
    int32_4 simd;
    simd.s = vdupq_n_s32(0);

    return simd;
}

inline int32_4 init_value_int32_4(int32 value)
{
    int32_4 simd;
    simd.s = vdupq_n_s32(value);

    return simd;
}

inline int32_4 init_values_int32_4(int32 a, int32 b, int32 c, int32 d)
{
    // No brace initialization of the vector types (msvc defines them as unions)
    const int32 values[4] = {a, b, c, d};

    return load_int32_4(values);
}

inline int32_4 operator+(int32_4 a, int32_4 b)
{
    int32_4 simd;
    simd.s = vaddq_s32(a.s, b.s);

    return simd;
}

inline int32_4 operator-(int32_4 a, int32_4 b)
{
    int32_4 simd;
    simd.s = vsubq_s32(a.s, b.s);

    return simd;
}

inline int32_4 operator*(int32_4 a, int32_4 b)
{
    int32_4 simd;
    simd.s = vmulq_s32(a.s, b.s);

    return simd;
}

inline int32_4 operator^(int32_4 a, int32_4 b)
{
    int32_4 simd;
    simd.s = veorq_s32(a.s, b.s);

    return simd;
}

inline int32_4 operator&(int32_4 a, int32_4 b)
{
    int32_4 simd;
    simd.s = vandq_s32(a.s, b.s);

    return simd;
}

inline int32_4 operator|(int32_4 a, int32_4 b)
{
    int32_4 simd;
    simd.s = vorrq_s32(a.s, b.s);

    return simd;
}

inline int32_4 operator-(int32_4 a)
{
    int32_4 simd;
    simd.s = vnegq_s32(a.s);

    return simd;
}

inline int32_4 &operator+=(int32_4 &a, int32_4 b) { a = a + b; return a; }
inline int32_4 &operator-=(int32_4 &a, int32_4 b) { a = a - b; return a; }
inline int32_4 &operator*=(int32_4 &a, int32_4 b) { a = a * b; return a; }
inline int32_4 &operator^=(int32_4 &a, int32_4 b) { a = a ^ b; return a; }
inline int32_4 &operator&=(int32_4 &a, int32_4 b) { a = a & b; return a; }
inline int32_4 &operator|=(int32_4 &a, int32_4 b) { a = a | b; return a; }

inline int32_4 operator<(int32_4 a, int32_4 b)
{
    int32_4 simd;
    simd.s = vreinterpretq_s32_u32(vcltq_s32(a.s, b.s));

    return simd;
}

inline int32_4 operator<=(int32_4 a, int32_4 b)
{
    int32_4 simd;
    simd.s = vreinterpretq_s32_u32(vcleq_s32(a.s, b.s));

    return simd;
}

inline int32_4 operator>(int32_4 a, int32_4 b)
{
    int32_4 simd;
    simd.s = vreinterpretq_s32_u32(vcgtq_s32(a.s, b.s));

    return simd;
}

inline int32_4 operator>=(int32_4 a, int32_4 b)
{
    int32_4 simd;
    simd.s = vreinterpretq_s32_u32(vcgeq_s32(a.s, b.s));

    return simd;
}

inline int32_4 operator==(int32_4 a, int32_4 b)
{
    int32_4 simd;
    simd.s = vreinterpretq_s32_u32(vceqq_s32(a.s, b.s));

    return simd;
}

inline int32_4 operator!=(int32_4 a, int32_4 b)
{
    int32_4 simd;
    simd.s = vreinterpretq_s32_u32(vmvnq_u32(vceqq_s32(a.s, b.s)));

    return simd;
}

// Vector op scalar (the scalar is used for every lane)
inline int32_4 operator+(int32_4 a, int32 b) { return a + init_value_int32_4(b); }
inline int32_4 operator-(int32_4 a, int32 b) { return a - init_value_int32_4(b); }
inline int32_4 operator*(int32_4 a, int32 b) { return a * init_value_int32_4(b); }
inline int32_4 operator&(int32_4 a, int32 b) { return a & init_value_int32_4(b); }
inline int32_4 operator|(int32_4 a, int32 b) { return a | init_value_int32_4(b); }

// Shifts of all lanes by n bits (>> is arithmetic like for int32), a negative count shifts to the right
inline int32_4 operator<<(int32_4 a, int32 n)
{
    int32_4 simd;
    simd.s = vshlq_s32(a.s, vdupq_n_s32(n));

    return simd;
}

inline int32_4 operator>>(int32_4 a, int32 n)
{
    int32_4 simd;
    simd.s = vshlq_s32(a.s, vdupq_n_s32(-n));

    return simd;
}

// ~a & b
inline int32_4 simd_andnot(int32_4 a, int32_4 b)
{
    int32_4 simd;
    simd.s = vbicq_s32(b.s, a.s);

    return simd;
}

// mask ? a : b per lane
inline int32_4 simd_select(int32_4 mask, int32_4 a, int32_4 b)
{
    int32_4 simd;
    simd.s = vbslq_s32(vreinterpretq_u32_s32(mask.s), a.s, b.s);

    return simd;
}

// base[index] per lane (NEON has no gather -> one load per lane)
inline int32_4 gather_int32_4(const int32* base, int32_4 index)
{
    int32x4_t r = vld1q_dup_s32(base + vgetq_lane_s32(index.s, 0));
    r = vld1q_lane_s32(base + vgetq_lane_s32(index.s, 1), r, 1);
    r = vld1q_lane_s32(base + vgetq_lane_s32(index.s, 2), r, 2);
    r = vld1q_lane_s32(base + vgetq_lane_s32(index.s, 3), r, 3);

    int32_4 simd;
    simd.s = r;

    return simd;
}

inline int32_4 abs(int32_4 a)
{
    int32_4 simd;
    simd.s = vabsq_s32(a.s);

    return simd;
}

inline int32_4 simd_min(int32_4 a, int32_4 b)
{
    int32_4 simd;
    simd.s = vminq_s32(a.s, b.s);

    return simd;
}

inline int32_4 simd_max(int32_4 a, int32_4 b)
{
    int32_4 simd;
    simd.s = vmaxq_s32(a.s, b.s);

    return simd;
}

inline int32_4 clamp(int32_4 min_value, int32_4 a, int32_4 max_value)
{
    return simd_min(simd_max(a, min_value), max_value);
}

// Bit per lane (bit 0 = lane 0) of a mask (NEON has no movemask -> sum of one bit value per lane)
inline int32 which_true(int32_4 a)
{
    static const uint32 LANE_BITS[4] = {1, 2, 4, 8};

    return (int32) vaddvq_u32(vandq_u32(vreinterpretq_u32_s32(a.s), vld1q_u32(LANE_BITS)));
}

inline bool any_true(int32_4 a) { return vmaxvq_u32(vreinterpretq_u32_s32(a.s)) != 0; }
inline bool all_true(int32_4 a) { return vminvq_u32(vreinterpretq_u32_s32(a.s)) != 0; }
inline bool all_false(int32_4 a) { return !any_true(a); }

#endif
