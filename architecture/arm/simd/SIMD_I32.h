/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ARCHITECTURE_ARM_SIMD_I32_H
#define COMS_ARCHITECTURE_ARM_SIMD_I32_H

#include "../../../stdlib/Stdlib.h"

#ifdef __ARM_NEON
    #include "SIMD_I32_NEON.h"
#endif

// Swaps the byte order of count values (val == result is allowed)
inline
void endian_swap(const uint32* val, uint32* result, int32 count, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    int32 i = 0;

    #if defined(__ARM_FEATURE_SVE)
        if (steps >= 4) {
            for (; i < count; i += (int32) svcntw()) {
                const svbool_t pg = svwhilelt_b32_s32(i, count);
                svst1_u32(pg, result + i, svrevb_u32_x(pg, svld1_u32(pg, val + i)));
            }
        }
    #elif defined(__ARM_NEON)
        if (steps >= 4) {
            for (; i + 4 <= count; i += 4) {
                const uint8x16_t v = vreinterpretq_u8_u32(vld1q_u32(val + i));
                vst1q_u32(result + i, vreinterpretq_u32_u8(vrev32q_u8(v)));
            }
        }
    #endif

    for (; i < count; ++i) {
        const uint32 v = val[i];
        result[i] = (v << 24) | ((v & 0xFF00) << 8) | ((v >> 8) & 0xFF00) | (v >> 24);
    }
}

inline
void endian_swap(const int32* val, int32* result, int32 count, int32 steps = 4) NO_EXCEPT
{
    endian_swap((const uint32 *) val, (uint32 *) result, count, steps);
}

inline
void endian_swap(const uint16* val, uint16* result, int32 count, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    int32 i = 0;

    #if defined(__ARM_FEATURE_SVE)
        if (steps >= 4) {
            for (; i < count; i += (int32) svcnth()) {
                const svbool_t pg = svwhilelt_b16_s32(i, count);
                svst1_u16(pg, result + i, svrevb_u16_x(pg, svld1_u16(pg, val + i)));
            }
        }
    #elif defined(__ARM_NEON)
        if (steps >= 4) {
            for (; i + 8 <= count; i += 8) {
                const uint8x16_t v = vreinterpretq_u8_u16(vld1q_u16(val + i));
                vst1q_u16(result + i, vreinterpretq_u16_u8(vrev16q_u8(v)));
            }
        }
    #endif

    for (; i < count; ++i) {
        const uint16 v = val[i];
        result[i] = (uint16) ((v << 8) | (v >> 8));
    }
}

inline
void endian_swap(const int16* val, int16* result, int32 count, int32 steps = 4) NO_EXCEPT
{
    endian_swap((const uint16 *) val, (uint16 *) result, count, steps);
}

#endif
