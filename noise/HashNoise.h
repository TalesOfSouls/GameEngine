/**
 * Hash + value noise without a table, the same functions exist in the shaders (sky.fs)
 *
 * The hashes are "Hash without Sine" by Dave Hoskins (https://www.shadertoy.com/view/4djSRW).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_NOISE_HASH_NOISE_H
#define COMS_NOISE_HASH_NOISE_H

#include <math.h>
#include "../stdlib/Stdlib.h"
#include "../stdlib/GameMathTypes.h"
#include "../animation/Animation.h"

/**
 * Hash of a position
 *
 * @param v3_f32 p Position
 *
 * @return f32 0.0 - 1.0
 */
inline
f32 noise_hash13(v3_f32 p) NO_EXCEPT
{
    p = { p.x * 0.1031f, p.y * 0.1031f, p.z * 0.1031f };
    p = { p.x - floorf(p.x), p.y - floorf(p.y), p.z - floorf(p.z) };

    // p += dot(p, p.zyx + 31.32)
    const f32 d = p.x * (p.z + 31.32f) + p.y * (p.y + 31.32f) + p.z * (p.x + 31.32f);
    p.x += d;
    p.y += d;
    p.z += d;

    const f32 hash = (p.x + p.y) * p.z;

    return hash - floorf(hash);
}

/**
 * Three hashes of a position
 *
 * @param v3_f32 p Position
 *
 * @return v3_f32 0.0 - 1.0
 */
inline
v3_f32 noise_hash33(v3_f32 p) NO_EXCEPT
{
    p = { p.x * 0.1031f, p.y * 0.1030f, p.z * 0.0973f };
    p = { p.x - floorf(p.x), p.y - floorf(p.y), p.z - floorf(p.z) };

    // p += dot(p, p.yxz + 33.33)
    const f32 d = p.x * (p.y + 33.33f) + p.y * (p.x + 33.33f) + p.z * (p.z + 33.33f);
    p.x += d;
    p.y += d;
    p.z += d;

    // fract((p.xxy + p.yxx) * p.zyx)
    const v3_f32 hash = { (p.x + p.y) * p.z, (p.x + p.x) * p.y, (p.y + p.x) * p.x };

    return { hash.x - floorf(hash.x), hash.y - floorf(hash.y), hash.z - floorf(hash.z) };
}

/**
 * Smooth noise between the hashes of the integer positions
 *
 * @param v3_f32 p Position
 *
 * @return f32 0.0 - 1.0
 */
inline
f32 noise_value_3d(v3_f32 p) NO_EXCEPT
{
    const v3_f32 i = { floorf(p.x), floorf(p.y), floorf(p.z) };
    const f32 fx = smoothstep(p.x - i.x);
    const f32 fy = smoothstep(p.y - i.y);
    const f32 fz = smoothstep(p.z - i.z);

    const f32 n000 = noise_hash13(i);
    const f32 n100 = noise_hash13({ i.x + 1.0f, i.y, i.z });
    const f32 n010 = noise_hash13({ i.x, i.y + 1.0f, i.z });
    const f32 n110 = noise_hash13({ i.x + 1.0f, i.y + 1.0f, i.z });
    const f32 n001 = noise_hash13({ i.x, i.y, i.z + 1.0f });
    const f32 n101 = noise_hash13({ i.x + 1.0f, i.y, i.z + 1.0f });
    const f32 n011 = noise_hash13({ i.x, i.y + 1.0f, i.z + 1.0f });
    const f32 n111 = noise_hash13({ i.x + 1.0f, i.y + 1.0f, i.z + 1.0f });

    const f32 n00 = n000 + (n100 - n000) * fx;
    const f32 n10 = n010 + (n110 - n010) * fx;
    const f32 n01 = n001 + (n101 - n001) * fx;
    const f32 n11 = n011 + (n111 - n011) * fx;
    const f32 n0 = n00 + (n10 - n00) * fy;
    const f32 n1 = n01 + (n11 - n01) * fy;

    return n0 + (n1 - n0) * fz;
}

// SIMD paths (AVX2: 8 values at once, AVX512: 16 values, SSE/NEON: 4 values), one file per vector size
#ifdef __AVX2__
    #include "HashNoiseAvx2.h"
#endif

#ifdef __AVX512F__
    #include "HashNoiseAvx512.h"
#endif

#if defined(__SSE4_2__) || defined(__ARM_NEON)
    #include "HashNoiseSimd4.h"
#endif

#endif
