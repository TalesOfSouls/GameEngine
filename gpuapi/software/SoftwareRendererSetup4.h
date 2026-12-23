/**
 * SSE/NEON path of the primitive setup of the software renderer: the 4 vertices of a primitive at once
 *
 * A primitive has at most 4 vertices -> a wider vector (AVX2, AVX512) has no advantage, those cpus use this path as well.
 * The coordinates of a triangle repeat the first vertex, the additional edge has no length and is replaced.
 *
 * Part of SoftwareRenderer.h (included by it with __SSE4_2__ or __ARM_NEON, uses its definitions), not a standalone header.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_SOFTWARE_RENDERER_SETUP4_H
#define COMS_GPUAPI_SOFTWARE_RENDERER_SETUP4_H

#include "../../stdlib/Simd.h"

// a0 b0 a1 b1
FORCE_INLINE
f32_4 soft_zip_low4(f32_4 a, f32_4 b) NO_EXCEPT
{
    f32_4 simd;

    #if defined(__ARM_NEON)
        simd.s = vzip1q_f32(a.s, b.s);
    #else
        simd.s = _mm_unpacklo_ps(a.s, b.s);
    #endif

    return simd;
}

// a2 b2 a3 b3
FORCE_INLINE
f32_4 soft_zip_high4(f32_4 a, f32_4 b) NO_EXCEPT
{
    f32_4 simd;

    #if defined(__ARM_NEON)
        simd.s = vzip2q_f32(a.s, b.s);
    #else
        simd.s = _mm_unpackhi_ps(a.s, b.s);
    #endif

    return simd;
}

// a1 a2 a3 a0
FORCE_INLINE
f32_4 soft_next4(f32_4 a) NO_EXCEPT
{
    f32_4 simd;

    #if defined(__ARM_NEON)
        simd.s = vextq_f32(a.s, a.s, 1);
    #else
        simd.s = _mm_shuffle_ps(a.s, a.s, _MM_SHUFFLE(0, 3, 2, 1));
    #endif

    return simd;
}

FORCE_INLINE
f32_4 soft_loadu4(const f32* const mem) NO_EXCEPT
{
    f32_4 simd;

    #if defined(__ARM_NEON)
        simd.s = vld1q_f32(mem);
    #else
        simd.s = _mm_loadu_ps(mem);
    #endif

    return simd;
}

FORCE_INLINE
void soft_storeu4(f32_4 a, f32* const mem) NO_EXCEPT
{
    #if defined(__ARM_NEON)
        vst1q_f32(mem, a.s);
    #else
        _mm_storeu_ps(mem, a.s);
    #endif
}

/**
 * Clip space positions of 4 vertices, one vector per component
 */
FORCE_INLINE
void soft_vertex_load4(
    const SoftVertex* const v0, const SoftVertex* const v1, const SoftVertex* const v2, const SoftVertex* const v3,
    f32_4* const x, f32_4* const y, f32_4* const w
) NO_EXCEPT
{
    const f32_4 a = soft_loadu4(&v0->x);
    const f32_4 b = soft_loadu4(&v1->x);
    const f32_4 c = soft_loadu4(&v2->x);
    const f32_4 d = soft_loadu4(&v3->x);

    const f32_4 ac_xy = soft_zip_low4(a, c);
    const f32_4 bd_xy = soft_zip_low4(b, d);

    *x = soft_zip_low4(ac_xy, bd_xy);
    *y = soft_zip_high4(ac_xy, bd_xy);
    *w = soft_zip_high4(soft_zip_high4(a, c), soft_zip_high4(b, d));
}

/**
 * Clip planes the vertices of a primitive are outside of
 *
 * @param const SoftPrimitive*  prim    Primitive
 * @param uint32*               all     Planes all vertices are outside of (bit = plane)
 * @param uint32*               any     Planes at least one vertex is outside of
 *
 * @return void
 */
FORCE_INLINE
void soft_outcodes4(const SoftPrimitive* const __restrict prim, uint32* const __restrict all, uint32* const __restrict any) NO_EXCEPT
{
    f32_4 x, y, w;
    soft_vertex_load4(
        &prim->v[0], &prim->v[1], &prim->v[2], prim->vertex_count > 3 ? &prim->v[3] : &prim->v[0],
        &x, &y, &w
    );

    const f32_4 guard = w * SOFT_GUARD_BAND;
    const int32 outside[5] = {
        which_true(w - SOFT_W_MIN < 0.0f),
        which_true(guard - x < 0.0f),
        which_true(guard + x < 0.0f),
        which_true(guard - y < 0.0f),
        which_true(guard + y < 0.0f),
    };

    uint32 all_planes = 0;
    uint32 any_planes = 0;
    for (int32 p = 0; p < 5; ++p) {
        all_planes |= (uint32) (outside[p] == 0xF) << p;
        any_planes |= (uint32) (outside[p] != 0) << p;
    }

    *all = all_planes;
    *any = any_planes;
}

/**
 * Screen coordinates (snapped to 1/256 pixel) + their bounds, same calculation as in soft_setup_polygon()
 *
 * @param const SoftVertex* const*  v       Vertices
 * @param int32                     n       Number of vertices (3 or 4)
 * @param f32                       half_w  Half of the screen width
 * @param f32                       half_h  Half of the screen height
 * @param f32*                      sx      Screen x (aligned)
 * @param f32*                      sy      Screen y (aligned)
 * @param f32*                      inv_w   1 / w (aligned)
 * @param f32*                      bounds  min x, min y, max x, max y (aligned)
 *
 * @return void
 */
FORCE_INLINE
void soft_project4(
    const SoftVertex* const* const v, int32 n,
    f32 half_w, f32 half_h,
    f32 sx[4], f32 sy[4], f32 inv_w[4], f32 bounds[4]
) NO_EXCEPT
{
    f32_4 x, y, w;
    soft_vertex_load4(v[0], v[1], v[2], n > 3 ? v[3] : v[0], &x, &y, &w);

    const f32_4 inv = 1.0f / w;
    x = floor(((x * inv) * half_w + half_w) * 256.0f + 0.5f) * (1.0f / 256.0f);
    y = floor((half_h - (y * inv) * half_h) * 256.0f + 0.5f) * (1.0f / 256.0f);

    unload_f32_4(x, sx);
    unload_f32_4(y, sy);
    unload_f32_4(inv, inv_w);

    // x0 y0 x1 y1 + x2 y2 x3 y3
    const f32_4 low = soft_zip_low4(x, y);
    const f32_4 high = soft_zip_high4(x, y);
    const f32_4 min_xy = simd_min(low, high);
    const f32_4 max_xy = simd_max(low, high);

    #if defined(__ARM_NEON)
        const float32x2_t min_low = vmin_f32(vget_low_f32(min_xy.s), vget_high_f32(min_xy.s));
        const float32x2_t max_low = vmax_f32(vget_low_f32(max_xy.s), vget_high_f32(max_xy.s));
        vst1q_f32(bounds, vcombine_f32(min_low, max_low));
    #else
        const __m128 min_low = _mm_min_ps(min_xy.s, _mm_movehl_ps(min_xy.s, min_xy.s));
        const __m128 max_low = _mm_max_ps(max_xy.s, _mm_movehl_ps(max_xy.s, max_xy.s));
        _mm_store_ps(bounds, _mm_movelh_ps(min_low, max_low));
    #endif
}

/**
 * Cross products of the neighbouring vertices: x[i] * y[i + 1] - x[i + 1] * y[i] (exact in f64)
 *
 * @param const f32*    sx      Screen x (aligned)
 * @param const f32*    sy      Screen y (aligned)
 * @param f64*          cross   Cross products (aligned)
 *
 * @return void
 */
FORCE_INLINE
void soft_cross4(const f32 sx[4], const f32 sy[4], f64 cross[4]) NO_EXCEPT
{
    const f32_4 x = load_f32_4(sx);
    const f32_4 y = load_f32_4(sy);
    const f32_4 next_x = soft_next4(x);
    const f32_4 next_y = soft_next4(y);

    #if defined(__ARM_NEON)
        vst1q_f64(cross, vsubq_f64(
            vmulq_f64(vcvt_f64_f32(vget_low_f32(x.s)), vcvt_f64_f32(vget_low_f32(next_y.s))),
            vmulq_f64(vcvt_f64_f32(vget_low_f32(next_x.s)), vcvt_f64_f32(vget_low_f32(y.s)))
        ));
        vst1q_f64(cross + 2, vsubq_f64(
            vmulq_f64(vcvt_f64_f32(vget_high_f32(x.s)), vcvt_f64_f32(vget_high_f32(next_y.s))),
            vmulq_f64(vcvt_f64_f32(vget_high_f32(next_x.s)), vcvt_f64_f32(vget_high_f32(y.s)))
        ));
    #else
        _mm_store_pd(cross, _mm_sub_pd(
            _mm_mul_pd(_mm_cvtps_pd(x.s), _mm_cvtps_pd(next_y.s)),
            _mm_mul_pd(_mm_cvtps_pd(next_x.s), _mm_cvtps_pd(y.s))
        ));
        _mm_store_pd(cross + 2, _mm_sub_pd(
            _mm_mul_pd(_mm_cvtps_pd(_mm_movehl_ps(x.s, x.s)), _mm_cvtps_pd(_mm_movehl_ps(next_y.s, next_y.s))),
            _mm_mul_pd(_mm_cvtps_pd(_mm_movehl_ps(next_x.s, next_x.s)), _mm_cvtps_pd(_mm_movehl_ps(y.s, y.s)))
        ));
    #endif
}

/**
 * Edge functions of a primitive, same calculation as in soft_setup_polygon()
 *
 * @param SoftTri*      tri     Setup primitive
 * @param const f32*    sx      Screen x (aligned)
 * @param const f32*    sy      Screen y (aligned)
 * @param const f64*    cross   Cross products from soft_cross4()
 * @param f32           sign    1 = front face, -1 = back face
 * @param int32         n       Number of vertices (3 or 4)
 *
 * @return void
 */
FORCE_INLINE
void soft_edges4(SoftTri* const tri, const f32 sx[4], const f32 sy[4], const f64 cross[4], f32 sign, int32 n) NO_EXCEPT
{
    const f32_4 x = load_f32_4(sx);
    const f32_4 y = load_f32_4(sy);

    const f32_4 a = (y - soft_next4(y)) * sign;
    const f32_4 b = (soft_next4(x) - x) * sign;

    alignas(16) f32 products[4];
    for (int32 i = 0; i < 4; ++i) {
        products[i] = (f32) (cross[i] * sign);
    }
    const f32_4 c = load_f32_4(products);

    // One edge per vector, the 4. value is overwritten by the next edge/the bias
    const f32_4 ac_low = soft_zip_low4(a, c);
    const f32_4 ac_high = soft_zip_high4(a, c);
    const f32_4 b_low = soft_zip_low4(b, b);
    const f32_4 b_high = soft_zip_high4(b, b);

    f32* const edges = &tri->edge[0][0];
    soft_storeu4(soft_zip_low4(ac_low, b_low), edges);
    soft_storeu4(soft_zip_high4(ac_low, b_low), edges + 3);
    soft_storeu4(soft_zip_low4(ac_high, b_high), edges + 6);
    soft_storeu4(soft_zip_high4(ac_high, b_high), edges + 9);

    // Top-left rule
    const f32_4 zero = init_zero_f32_4();
    const f32_4 owned = (a > zero) | ((a == zero) & (b > zero));
    soft_storeu4(owned & init_value_f32_4(-FLT_MIN), tri->edge_bias);

    if (n < 4) {
        // Unused edge of a triangle: always inside
        tri->edge[3][0] = 0.0f;
        tri->edge[3][1] = 0.0f;
        tri->edge[3][2] = 1.0f;
        tri->edge_bias[3] = 0.0f;
    }
}

#endif
