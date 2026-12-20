/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_UTILS_MATH_UTILS_H
#define COMS_UTILS_MATH_UTILS_H

#include "../stdlib/Stdlib.h"

// WARNING: Don't use any of these functions yet. They are too imprecise and too slow
//          Compilers use internal intrinsics based on input value at compile time to use the fastest possible solutions

/**
 * base^exponent at compile time (pow/powf aren't constexpr), e.g. constants of authored colors
 *
 * Not affected by the warning above: only evaluated by the compiler (speed doesn't matter), series in f64 without
 * bit tricks (allowed in constant expressions), relative error ~1e-15, ~1e-12 for extreme values (e.g. 10^300).
 *
 * @param f64 base      Base (> 0)
 * @param f64 exponent  Exponent
 *
 * @return f64
 */
CONSTEVAL
f64 pow_const(f64 base, f64 exponent) NO_EXCEPT
{
    // ln(base) = ln(m) + k * ln(2), m in [0.5, 1]
    int32 k = 0;
    while (base < 0.5) {
        base *= 2.0;
        --k;
    }

    while (base > 1.0) {
        base *= 0.5;
        ++k;
    }

    // ln(m) = 2 * atanh(y), y = (m - 1) / (m + 1), |y| <= 1/3
    const f64 y = (base - 1.0) / (base + 1.0);
    const f64 y2 = y * y;
    f64 term = y;
    f64 ln = 0.0;
    for (int32 i = 1; i < 64; i += 2) {
        ln += term / i;
        term *= y2;
    }

    ln = 2.0 * ln + k * 0.69314718055994530942;

    // e^z = (e^(z / 2^n))^(2^n), halved until |z| <= 0.5 (short series for any exponent)
    f64 z = exponent * ln;
    int32 n = 0;
    while (z > 0.5 || z < -0.5) {
        z *= 0.5;
        ++n;
    }

    f64 result = 1.0;
    f64 t = 1.0;
    for (int32 i = 1; i < 24; ++i) {
        t *= z / i;
        result += t;
    }

    for (int32 i = 0; i < n; ++i) {
        result *= result;
    }

    return result;
}

CONSTEXPR inline
f64 factorial(int32 n) NO_EXCEPT
{
    f64 result = 1.0;
    for (int32 i = 1; i <= n; ++i) {
        result *= i;
    }

    return result;
}

inline
f32 rsqrt_approx(f32 a) NO_EXCEPT
{
    ASSERT_TRUE(a >= 0.0);

    // Initial guess using magic number (Quake III hack)
    f32 x = a;
    uint32 i = *((uint32 *) &x);
    i = 0x5F3759DF - (i >> 1); // Magic number for initial guess
    x = *(f32 *) &i;

    // Newton-Raphson iterations
    x = x * (1.5f - 0.5f * a * x * x);
    x = x * (1.5f - 0.5f * a * x * x);
    x = x * (1.5f - 0.5f * a * x * x);

    return x;
}

inline
f64 rsqrt_approx(f64 a) NO_EXCEPT
{
    ASSERT_TRUE(a >= 0.0);

    // Initial guess using magic number (Quake III hack)
    f64 x = a;
    uint64 i = *((uint64 *) &x);
    i = 0x5fe6eb50c7b537a9 - (i >> 1); // Magic number for initial guess
    x = *(f64 *) &i;

    // Newton-Raphson iterations
    x = x * (1.5 - 0.5 * a * x * x);
    x = x * (1.5 - 0.5 * a * x * x);
    x = x * (1.5 - 0.5 * a * x * x);

    return x;
}

#endif
