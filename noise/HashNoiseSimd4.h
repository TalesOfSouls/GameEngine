/**
 * SSE/NEON path of the hash noise (HashNoise.h): 4 values at once
 *
 * Part of HashNoise.h (included by it with __SSE4_2__ or __ARM_NEON, uses its includes), not a standalone header.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_NOISE_HASH_NOISE_SIMD4_H
#define COMS_NOISE_HASH_NOISE_SIMD4_H

// Same operations as noise_hash13() (no fma)
FORCE_INLINE
f32_4 noise_hash13_4(f32_4 x, f32_4 y, f32_4 z) NO_EXCEPT
{
    x = fract(x * 0.1031f);
    y = fract(y * 0.1031f);
    z = fract(z * 0.1031f);

    const f32_4 c = init_value_f32_4(31.32f);
    const f32_4 d = x * (z + c) + y * (y + c) + z * (x + c);
    x = x + d;
    y = y + d;
    z = z + d;

    return fract((x + y) * z);
}

// x component of noise_hash33() (e.g. to skip most positions), same operations
FORCE_INLINE
f32_4 noise_hash33x_4(f32_4 x, f32_4 y, f32_4 z) NO_EXCEPT
{
    x = fract(x * 0.1031f);
    y = fract(y * 0.1030f);
    z = fract(z * 0.0973f);

    const f32_4 c = init_value_f32_4(33.33f);
    const f32_4 d = x * (y + c) + y * (x + c) + z * (z + c);
    x = x + d;
    y = y + d;
    z = z + d;

    return fract((x + y) * z);
}

// Same as noise_value_3d()
inline
f32_4 noise_value_3d_4(f32_4 x, f32_4 y, f32_4 z) NO_EXCEPT
{
    const f32_4 ix = floor(x);
    const f32_4 iy = floor(y);
    const f32_4 iz = floor(z);
    const f32_4 one = init_value_f32_4(1.0f);
    const f32_4 three = init_value_f32_4(3.0f);

    f32_4 fx = x - ix;
    f32_4 fy = y - iy;
    f32_4 fz = z - iz;
    fx = fx * fx * (three - (fx + fx));
    fy = fy * fy * (three - (fy + fy));
    fz = fz * fz * (three - (fz + fz));

    const f32_4 ix1 = ix + one;
    const f32_4 iy1 = iy + one;
    const f32_4 iz1 = iz + one;

    const f32_4 n00 = simd_lerp(noise_hash13_4(ix, iy, iz), noise_hash13_4(ix1, iy, iz), fx);
    const f32_4 n10 = simd_lerp(noise_hash13_4(ix, iy1, iz), noise_hash13_4(ix1, iy1, iz), fx);
    const f32_4 n01 = simd_lerp(noise_hash13_4(ix, iy, iz1), noise_hash13_4(ix1, iy, iz1), fx);
    const f32_4 n11 = simd_lerp(noise_hash13_4(ix, iy1, iz1), noise_hash13_4(ix1, iy1, iz1), fx);

    return simd_lerp(simd_lerp(n00, n10, fy), simd_lerp(n01, n11, fy), fz);
}

#endif
