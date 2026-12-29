/**
 * Jingga
 *
 * @package   Utils
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ANIMATION_H
#define COMS_ANIMATION_H

#include "../stdlib/Stdlib.h"

#include "AnimationEaseType.h"

CONSTEXPR FORCE_INLINE
f32 smoothstep(f32 t) NO_EXCEPT
{
    return t * t * (3 - 2 * t);
}

// Smooth transition from 0 (x <= edge0) to 1 (x >= edge1)
CONSTEXPR FORCE_INLINE
f32 smoothstep(f32 edge0, f32 edge1, f32 x) NO_EXCEPT
{
    return smoothstep(oms_clamp(oms_inverse_lerp(edge0, edge1, x), 0.0f, 1.0f));
}

CONSTEXPR FORCE_INLINE
f32 anim_discrete(f32 t) NO_EXCEPT
{
    return t >= 1.0f ? 1.0f : 0.0f;
}

CONSTEXPR FORCE_INLINE
f32 anim_ease_linear(f32 t) NO_EXCEPT
{
    return t;
}

FORCE_INLINE
f32 anim_ease_in_sine(f32 t) NO_EXCEPT
{
    return 1.0f - cosf((t * OMS_PI_F32) / 2.0f);
}

FORCE_INLINE
f32 anim_ease_out_sine(f32 t) NO_EXCEPT
{
    return sinf((t * OMS_PI_F32) / 2.0f);
}

FORCE_INLINE
f32 anim_ease_in_out_sine(f32 t) NO_EXCEPT
{
    return -(cosf(OMS_PI_F32 * t) - 1) / 2.0f;
}

CONSTEXPR FORCE_INLINE
f32 anim_ease_in_quad(f32 t) NO_EXCEPT
{
    return t * t;
}

CONSTEXPR FORCE_INLINE
f32 anim_ease_out_quad(f32 t) NO_EXCEPT
{
    return 1.0f - (1.0f - t) * (1.0f - t);
}

FORCE_INLINE
f32 anim_ease_in_out_quad(f32 t) NO_EXCEPT
{
    return t < 0.5f
        ? 2 * t * t
        : 1.0f - powf(-2 * t + 2, 2) / 2.0f;
}

CONSTEXPR FORCE_INLINE
f32 anim_ease_in_cubic(f32 t) NO_EXCEPT
{
    return t * t * t;
}

FORCE_INLINE
f32 anim_ease_out_cubic(f32 t) NO_EXCEPT
{
    return 1.0f - powf(1.0f - t, 3);
}

FORCE_INLINE
f32 anim_ease_in_out_cubic(f32 t) NO_EXCEPT
{
    return t < 0.5f
        ? 4 * t * t * t
        : 1.0f - powf(-2 * t + 2, 3) / 2.0f;
}

CONSTEXPR FORCE_INLINE
f32 anim_ease_in_quart(f32 t) NO_EXCEPT
{
    return t * t * t * t;
}

FORCE_INLINE
f32 anim_ease_out_quart(f32 t) NO_EXCEPT
{
    return 1.0f - powf(1.0f - t, 4);
}

CONSTEXPR FORCE_INLINE
f32 anim_ease_in_perlin(f32 t) NO_EXCEPT
{
    return t * t * t * (t * (t * 6 - 15) + 10);
}

FORCE_INLINE
f32 anim_ease_in_out_quart(f32 t) NO_EXCEPT
{
    return t < 0.5f
        ? 8 * t * t * t * t
        : 1.0f - powf(-2 * t + 2, 4) / 2.0f;
}

CONSTEXPR FORCE_INLINE
f32 anim_ease_in_quint(f32 t) NO_EXCEPT
{
    return t * t * t * t * t;
}

FORCE_INLINE
f32 anim_ease_out_quint(f32 t) NO_EXCEPT
{
    return 1.0f - powf(1.0f - t, 5);
}

FORCE_INLINE
f32 anim_ease_in_out_quint(f32 t) NO_EXCEPT
{
    return t < 0.5f
        ? 16 * t * t * t * t * t
        : 1.0f - powf(-2 * t + 2, 5) / 2.0f;
}

FORCE_INLINE
f32 anim_ease_in_expo(f32 t) NO_EXCEPT
{
    return t == 0.0f
        ? 0.0f
        : powf(2, 10 * t - 10);
}

FORCE_INLINE
f32 anim_ease_out_expo(f32 t) NO_EXCEPT
{
    return t == 1.0f
        ? 1.0f
        : 1.0f - powf(2, -10 * t);
}

FORCE_INLINE
f32 anim_ease_in_out_expo(f32 t) NO_EXCEPT
{
    if (t == 0.0f || t == 1.0f) {
        return t;
    }

    return t < 0.5f
        ? powf(2, 20 * t - 10) / 2.0f
        : (2 - powf(2, -20 * t + 10)) / 2.0f;
}

FORCE_INLINE
f32 anim_ease_in_circ(f32 t) NO_EXCEPT
{
    return 1.0f - intrin_sqrt_f32(1.0f - powf(t, 2));
}

FORCE_INLINE
f32 anim_ease_out_circ(f32 t) NO_EXCEPT
{
    return intrin_sqrt_f32(1.0f - powf(t - 1, 2));
}

FORCE_INLINE
f32 anim_ease_in_out_circ(f32 t) NO_EXCEPT
{
    return t < 0.5f
        ? (1.0f - intrin_sqrt_f32(1.0f - powf(2 * t, 2))) / 2.0f
        : (intrin_sqrt_f32(1.0f - powf(-2 * t + 2, 2)) + 1) / 2.0f;
}

CONSTEXPR FORCE_INLINE
f32 anim_ease_in_back(f32 t) NO_EXCEPT
{
    const f32 c1 = 1.70158f;
    const f32 c3 = c1 + 1.0f;

    return c3 * t * t * t - c1 * t * t;
}

FORCE_INLINE
f32 anim_ease_out_back(f32 t) NO_EXCEPT
{
    const f32 c1 = 1.70158f;
    const f32 c3 = c1 + 1.0f;

    return 1 + c3 * powf(t - 1, 3) + c1 * powf(t - 1, 2);
}

FORCE_INLINE
f32 anim_ease_in_out_back(f32 t) NO_EXCEPT
{
    const f32 c1 = 1.70158f;
    const f32 c2 = c1 * 1.525f;

    return t < 0.5f
        ? (powf(2 * t, 2) * ((c2 + 1) * 2 * t - c2)) / 2.0f
        : (powf(2 * t - 2, 2) * ((c2 + 1) * (t * 2 - 2) + c2) + 2) / 2.0f;
}

FORCE_INLINE
f32 anim_ease_in_elastic(f32 t) NO_EXCEPT
{
    const f32 c4 = OMS_TWO_PI_F32 / 3;

    if (t == 0.0f || t == 1.0f) {
        return t;
    }

    return -powf(2, 10 * t - 10) * sinf((t * 10 - 10.75f) * c4);
}

FORCE_INLINE
f32 anim_ease_out_elastic(f32 t) NO_EXCEPT
{
    const f32 c4 = OMS_TWO_PI_F32 / 3;

    if (t == 0.0f || t == 1.0f) {
        return t;
    }

    return powf(2, -10 * t) * sinf((t * 10 - 0.75f) * c4) + 1;
}

FORCE_INLINE
f32 anim_ease_in_out_elastic(f32 t) NO_EXCEPT
{
    const f32 c5 = OMS_TWO_PI_F32 / 4.5f;

    if (t == 0.0f || t == 1.0f) {
        return t;
    } else if (t < 0.5f) {
        return -(powf(2, 20 * t - 10) * sinf((20 * t - 11.125f) * c5)) / 2.0f;
    }

    return (powf(2, -20 * t + 10) * sinf((20 * t - 11.125f) * c5)) / 2.0f + 1.0f;
}

CONSTEXPR FORCE_INLINE
f32 anim_ease_out_bounce(f32 t) NO_EXCEPT
{
    const f32 n1 = 7.5625f;
    const f32 d1 = 2.75f;

    if (t < 1.0f / d1) {
        return n1 * t * t;
    } else if (t < 2.0f / d1) {
        // Separate statements: "(t -= x) * t" modifies and reads t without a sequence point (undefined behavior)
        t -= 1.5f / d1;

        return n1 * t * t + 0.75f;
    } else if (t < 2.5f / d1) {
        t -= 2.25f / d1;

        return n1 * t * t + 0.9375f;
    }

    t -= 2.625f / d1;

    return n1 * t * t + 0.984375f;
}

CONSTEXPR FORCE_INLINE
f32 anim_ease_in_bounce(f32 t) NO_EXCEPT
{
    return 1.0f - anim_ease_out_bounce(1.0f - t);
}

CONSTEXPR FORCE_INLINE
f32 anim_ease_in_out_bounce(f32 t) NO_EXCEPT
{
    return t < 0.5f
        ? (1.0f - anim_ease_out_bounce(1.0f - 2.0f * t)) / 2.0f
        : (1.0f + anim_ease_out_bounce(2.0f * t - 1.0f)) / 2.0f;
}

f32 anim_ease(f32 t, AnimationEaseType type) NO_EXCEPT
{
    switch(type) {
        case ANIMATION_EASE_DISCRETE: {
                return anim_discrete(t);
            };
        case ANIMATION_EASE_IN_SINE: {
                return anim_ease_in_sine(t);
            };
        case ANIMATION_EASE_OUT_SINE: {
                return anim_ease_out_sine(t);
            };
        case ANIMATION_EASE_IN_OUT_SINE: {
                return anim_ease_in_out_sine(t);
            };
        case ANIMATION_EASE_IN_QUAD: {
                return anim_ease_in_quad(t);
            };
        case ANIMATION_EASE_OUT_QUAD: {
                return anim_ease_out_quad(t);
            };
        case ANIMATION_EASE_IN_OUT_QUAD: {
                return anim_ease_in_out_quad(t);
            };
        case ANIMATION_EASE_IN_CUBIC: {
                return anim_ease_in_cubic(t);
            };
        case ANIMATION_EASE_OUT_CUBIC: {
                return anim_ease_out_cubic(t);
            };
        case ANIMATION_EASE_IN_OUT_CUBIC: {
                return anim_ease_in_out_cubic(t);
            };
        case ANIMATION_EASE_IN_QUART: {
                return anim_ease_in_quart(t);
            };
        case ANIMATION_EASE_OUT_QUART: {
                return anim_ease_out_quart(t);
            };
        case ANIMATION_EASE_IN_OUT_QUART: {
                return anim_ease_in_out_quart(t);
            };
        case ANIMATION_EASE_IN_QUINT: {
                return anim_ease_in_quint(t);
            };
        case ANIMATION_EASE_OUT_QUINT: {
                return anim_ease_out_quint(t);
            };
        case ANIMATION_EASE_IN_OUT_QUINT: {
                return anim_ease_in_out_quint(t);
            };
        case ANIMATION_EASE_IN_EXPO: {
                return anim_ease_in_expo(t);
            };
        case ANIMATION_EASE_OUT_EXPO: {
                return anim_ease_out_expo(t);
            };
        case ANIMATION_EASE_IN_OUT_EXPO: {
                return anim_ease_in_out_expo(t);
            };
        case ANIMATION_EASE_IN_CIRC: {
                return anim_ease_in_circ(t);
            };
        case ANIMATION_EASE_OUT_CIRC: {
                return anim_ease_out_circ(t);
            };
        case ANIMATION_EASE_IN_OUT_CIRC: {
                return anim_ease_in_out_circ(t);
            };
        case ANIMATION_EASE_IN_BACK: {
                return anim_ease_in_back(t);
            };
        case ANIMATION_EASE_OUT_BACK: {
                return anim_ease_out_back(t);
            };
        case ANIMATION_EASE_IN_OUT_BACK: {
                return anim_ease_in_out_back(t);
            };
        case ANIMATION_EASE_IN_ELASTIC: {
                return anim_ease_in_elastic(t);
            };
        case ANIMATION_EASE_OUT_ELASTIC: {
                return anim_ease_out_elastic(t);
            };
        case ANIMATION_EASE_IN_OUT_ELASTIC: {
                return anim_ease_in_out_elastic(t);
            };
        case ANIMATION_EASE_IN_BOUNCE: {
                return anim_ease_in_bounce(t);
            };
        case ANIMATION_EASE_OUT_BOUNCE: {
                return anim_ease_out_bounce(t);
            };
        case ANIMATION_EASE_IN_OUT_BOUNCE: {
                return anim_ease_in_out_bounce(t);
            };
        default:
            return t;
    }
}

#endif