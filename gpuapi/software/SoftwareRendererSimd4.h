/**
 * SSE + NEON path of the software rasterizer: spans of 4 pixels (f32_4/int32_4 of stdlib/Simd.h)
 *
 * f32_4/int32_4 have the same functions for SSE and NEON -> one file for both instruction sets.
 * x86 cpus only use it without AVX2 (fallback).
 *
 * soft_raster_tri4() = soft_raster_tri() for 4 pixels at once, the shaders implement fragment4() for it
 * (see the shader interface in SoftwareRenderer.h). Selected at runtime by soft_shader_set() (SoftRenderer::steps >= 4).
 *
 * Also used by cpus with SVE: the SVE types have no compile time size -> no struct members/arrays (SoftFragment4, planes, ...),
 * every cpu with SVE supports NEON.
 *
 * Part of SoftwareRenderer.h (included by it with __SSE4_2__ or __ARM_NEON, uses its definitions), not a standalone header.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_SOFTWARE_RENDERER_SIMD4_H
#define COMS_GPUAPI_SOFTWARE_RENDERER_SIMD4_H

#include "../../stdlib/Simd.h"

// Pixels per span (lanes of f32_4/int32_4)
#define SOFT_LANES_4 4

/**
 * Blends (optional), encodes to sRGB and writes the covered pixels of a span
 *
 * @return void
 */
FORCE_INLINE
void soft_output4(
    const SoftRenderer* const r,
    const SoftDrawState* const state,
    uint32* const dst,
    f32_4 mask,
    f32_4 cr, f32_4 cg, f32_4 cb, f32_4 ca
) NO_EXCEPT
{
    const f32_4 zero = init_value_f32_4(0.0f);
    const f32_4 one = init_value_f32_4(1.0f);

    if (state->blend) {
        const int32_4 d = load_int32_4((const int32 *) dst);
        const int32_4 byte_mask = init_value_int32_4(0xFF);
        const f32_4 dr = gather_f32_4(r->srgb_decode, d >> 16 & byte_mask);
        const f32_4 dg = gather_f32_4(r->srgb_decode, d >> 8 & byte_mask);
        const f32_4 db = gather_f32_4(r->srgb_decode, d & byte_mask);

        ca = clamp(zero, ca, one);
        cr = simd_lerp(dr, cr, ca);
        cg = simd_lerp(dg, cg, ca);
        cb = simd_lerp(db, cb, ca);
    }

    const f32_4 scale = init_value_f32_4((f32) (SOFT_SRGB_ENCODE_SIZE - 1));
    const f32_4 half = init_value_f32_4(0.5f);
    const int32_4 ir = to_int32_4(simd_fma(clamp(zero, cr, one), scale, half));
    const int32_4 ig = to_int32_4(simd_fma(clamp(zero, cg, one), scale, half));
    const int32_4 ib = to_int32_4(simd_fma(clamp(zero, cb, one), scale, half));

    const int32_4 pixel = init_value_int32_4((int32) 0xFF000000) | gather_int32_4((const int32 *) r->srgb_encode, ir) << 16 | gather_int32_4((const int32 *) r->srgb_encode, ig) << 8 | gather_int32_4((const int32 *) r->srgb_encode, ib);

    unload_masked_int32_4(pixel, (int32 *) dst, bits_int32_4(mask));
}

// Input of the SSE/NEON pixel shader: 4 pixels of a row (lane i = pixel x + i)
struct SoftFragment4 {
    const SoftRenderer* r;
    const SoftTri* tri;
    const void* uniforms;

    // Covered lanes that passed the depth test
    f32_4 mask;

    // Pixel centers
    f32_4 x;
    f32_4 y;

    // Depth (larger = closer) + view depth (PERSPECTIVE, otherwise 1)
    f32_4 depth;
    f32_4 w;

    // Pixel of lane 0 (x is a multiple of SOFT_LANES_4)
    int32 px;
    int32 py;
};

/**
 * Interpolated varying i (SoftVertex::varying)
 */
FORCE_INLINE
f32_4 soft_varying(const SoftFragment4& f, int32 i) NO_EXCEPT
{
    const f32* const p = f.tri->varying[i];

    return simd_fma(f.x, p[0], simd_fma(f.y, p[1], p[2])) * f.w;
}

/**
 * Ordered dither threshold of the 4 pixels (0 .. 15/16)
 */
FORCE_INLINE
f32_4 soft_bayer(const SoftFragment4& f) NO_EXCEPT
{
    return load_f32_4(SOFT_BAYER[f.py & 3]);
}

/**
 * Texels + weights of a bilinear sample (clamp to edge) of 4 pixels
 */
struct SoftBilinear4 {
    // Texel indices: top left, top right, bottom left, bottom right
    int32_4 index[4];

    // Position between the texels
    f32_4 tx;
    f32_4 ty;
};

FORCE_INLINE
SoftBilinear4 soft_bilinear4(const SoftTexture* const tex, f32_4 u, f32_4 v) NO_EXCEPT
{
    const f32_4 fx = u * (f32) tex->width - 0.5f;
    const f32_4 fy = v * (f32) tex->height - 0.5f;
    const f32_4 x0f = floor(fx);
    const f32_4 y0f = floor(fy);

    const int32_4 zero = init_zero_int32_4();
    const int32_4 one = init_value_int32_4(1);
    const int32_4 x_max = init_value_int32_4(tex->width - 1);
    const int32_4 y_max = init_value_int32_4(tex->height - 1);
    const int32_4 xi = to_int32_4(x0f);
    const int32_4 yi = to_int32_4(y0f);

    const int32_4 x0 = clamp(zero, xi, x_max);
    const int32_4 x1 = clamp(zero, xi + one, x_max);
    const int32_4 row0 = clamp(zero, yi, y_max) * tex->width;
    const int32_4 row1 = clamp(zero, yi + one, y_max) * tex->width;

    SoftBilinear4 out;
    out.index[0] = row0 + x0;
    out.index[1] = row0 + x1;
    out.index[2] = row1 + x0;
    out.index[3] = row1 + x1;
    out.tx = fx - x0f;
    out.ty = fy - y0f;

    return out;
}

/**
 * soft_sample_alpha() for the lanes of mask (other lanes = 0)
 */
static inline
f32_4 soft_sample_alpha4(const SoftTexture* const tex, f32_4 u, f32_4 v, f32_4 mask) NO_EXCEPT
{
    const SoftBilinear4 s = soft_bilinear4(tex, u, v);
    const int32* const texels = (const int32 *) tex->pixels;

    // Alpha = highest byte of the (little endian) texel
    f32_4 a[4];
    for (int32 i = 0; i < 4; ++i) {
        a[i] = to_f32_4((gather_int32_4(texels, s.index[i]) >> 24) & 0xFF);
    }

    const f32_4 top = a[0] + (a[1] - a[0]) * s.tx;
    const f32_4 bottom = a[2] + (a[3] - a[2]) * s.tx;

    return ((top + (bottom - top) * s.ty) * (1.0f / 255.0f)) & mask;
}

/**
 * soft_sample_rgba() for the lanes of mask (other lanes = 0), rgba = 4 vectors
 */
static inline
void soft_sample_rgba4(
    const SoftRenderer* const r, const SoftTexture* const tex,
    f32_4 u, f32_4 v, f32_4 mask, f32_4* const rgba
) NO_EXCEPT
{
    const SoftBilinear4 s = soft_bilinear4(tex, u, v);
    const int32* const texels = (const int32 *) tex->pixels;

    const f32_4 one = init_value_f32_4(1.0f);
    const f32_4 weights[4] = {
        (one - s.tx) * (one - s.ty),
        s.tx * (one - s.ty),
        (one - s.tx) * s.ty,
        s.tx * s.ty
    };

    for (int32 c = 0; c < 4; ++c) {
        rgba[c] = init_zero_f32_4();
    }

    for (int32 i = 0; i < 4; ++i) {
        const int32_4 texel = gather_int32_4(texels, s.index[i]);

        rgba[0] = rgba[0] + gather_f32_4(r->srgb_decode, texel & 0xFF) * weights[i];
        rgba[1] = rgba[1] + gather_f32_4(r->srgb_decode, (texel >> 8) & 0xFF) * weights[i];
        rgba[2] = rgba[2] + gather_f32_4(r->srgb_decode, (texel >> 16) & 0xFF) * weights[i];
        rgba[3] = rgba[3] + to_f32_4((texel >> 24) & 0xFF) * weights[i];
    }

    for (int32 c = 0; c < 3; ++c) {
        rgba[c] = rgba[c] & mask;
    }

    rgba[3] = (rgba[3] * (1.0f / 255.0f)) & mask;
}

/**
 * soft_raster_tri() for spans of 4 pixels (SSE/NEON)
 *
 * @return void
 */
template <typename Shader>
static
void soft_raster_tri4(
    const SoftRenderer* const r,
    const SoftTri* const tri,
    const SoftDrawState* const state,
    int32 tile_x, int32 tile_y
) NO_EXCEPT
{
    // Spans start at multiples of 4 (the tiles are multiples of 4 too) -> never cross the tile
    const int32 xs = oms_max((int32) tri->min_x, tile_x) & ~(SOFT_LANES_4 - 1);
    const int32 xe = oms_min((int32) tri->max_x, tile_x + SOFT_TILE_SIZE - 1);
    const int32 ys = oms_max((int32) tri->min_y, tile_y);
    const int32 ye = oms_min((int32) tri->max_y, tile_y + SOFT_TILE_SIZE - 1);
    if ((xs > xe) | (ys > ye)) {
        return;
    }

    f32_4 ea[4];
    f32_4 eb[4];
    f32_4 ec[4];
    f32_4 bias[4];
    for (int32 i = 0; i < 4; ++i) {
        ea[i] = init_value_f32_4(tri->edge[i][0]);
        eb[i] = init_value_f32_4(tri->edge[i][1]);
        ec[i] = init_value_f32_4(tri->edge[i][2]);
        bias[i] = init_value_f32_4(tri->edge_bias[i]);
    }

    const f32_4 da = init_value_f32_4(tri->depth[0]);
    const f32_4 db = init_value_f32_4(tri->depth[1]);
    const f32_4 dc = init_value_f32_4(tri->depth[2]);

    const f32_4 wa = init_value_f32_4(tri->inv_w[0]);
    const f32_4 wb = init_value_f32_4(tri->inv_w[1]);
    const f32_4 wc = init_value_f32_4(tri->inv_w[2]);

    const f32_4 lanes = init_lanes_f32_4() + 0.5f;
    const f32_4 one = init_value_f32_4(1.0f);

    // FLAT: same color for every pixel
    f32_4 flat_rgba[4];
    for (int32 c = 0; c < 4; ++c) {
        flat_rgba[c] = init_value_f32_4(tri->color[c]);
    }

    const int32_4 flat_pixel = init_value_int32_4(Shader::FLAT && !state->blend ? (int32) soft_color_encode(r, tri->color[0], tri->color[1], tri->color[2]) : 0);

    SoftFragment4 f;
    f.r = r;
    f.tri = tri;
    f.uniforms = state->uniforms;
    f.w = one;

    for (int32 y = ys; y <= ye; ++y) {
        f.py = y;
        f.y = init_value_f32_4((f32) y + 0.5f);

        // Row part of the edge functions (same operation order for every primitive)
        f32_4 er[4];
        for (int32 i = 0; i < 4; ++i) {
            er[i] = simd_fma(eb[i], f.y, ec[i]);
        }

        const f32_4 dr = simd_fma(db, f.y, dc);
        const f32_4 wr = simd_fma(wb, f.y, wc);

        uint32* const color_row = &r->color[(size_t) y * r->buffer_width];
        f32* const depth_row = &r->depth[(size_t) y * r->buffer_width];

        for (int32 x = xs; x <= xe; x += SOFT_LANES_4) {
            const f32_4 px = ((f32) x) + lanes;

            f32_4 mask = simd_fma(ea[0], px, er[0]) > bias[0] & simd_fma(ea[1], px, er[1]) > bias[1] & simd_fma(ea[2], px, er[2]) > bias[2] & simd_fma(ea[3], px, er[3]) > bias[3];

            if (!which_true(mask)) {
                continue;
            }

            const f32_4 depth = simd_fma(da, px, dr);
            if (state->depth_test) {
                mask = mask & depth >= load_f32_4(&depth_row[x]);
                if (!which_true(mask)) {
                    continue;
                }
            }

            f32_4 rgba[4];
            if constexpr (Shader::FLAT) {
                rgba[0] = flat_rgba[0];
                rgba[1] = flat_rgba[1];
                rgba[2] = flat_rgba[2];
                rgba[3] = flat_rgba[3];
            } else {
                f.mask = mask;
                f.x = px;
                f.px = x;
                f.depth = depth;

                if constexpr (Shader::PERSPECTIVE) {
                    f.w = one / simd_fma(wa, px, wr);
                }

                mask = mask & Shader::fragment4(f, rgba);
                if (!which_true(mask)) {
                    continue;
                }
            }

            if (state->depth_write) {
                unload_masked_f32_4(depth, &depth_row[x], mask);
            }

            if constexpr (Shader::FLAT) {
                if (!state->blend) {
                    unload_masked_int32_4(flat_pixel, (int32 *) &color_row[x], bits_int32_4(mask));

                    continue;
                }
            }

            soft_output4(r, state, &color_row[x], mask, rgba[0], rgba[1], rgba[2], rgba[3]);
        }
    }
}

#endif
