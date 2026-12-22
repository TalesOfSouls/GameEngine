/**
 * AVX2 path of the software rasterizer: spans of 8 pixels (f32_8/int32_8 of stdlib/Simd.h)
 *
 * soft_raster_tri8() = soft_raster_tri() for 8 pixels at once, the shaders implement fragment8() for it
 * (see the shader interface in SoftwareRenderer.h). Selected at runtime by soft_shader_set() (SoftRenderer::steps >= 8).
 *
 * All loads/stores are aligned (32 bytes): the color/depth rows start cache line aligned (buffer_width is a multiple of
 * SOFT_TILE_SIZE), spans start at multiples of SOFT_LANES, lane arrays on the stack are alignas(32).
 *
 * Part of SoftwareRenderer.h (included by it with __AVX2__, uses its definitions), not a standalone header.
 * Another vector size gets its own file (SoftwareRendererSimd4.h: SSE + NEON) with the same functions + a branch in soft_shader_set().
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_SOFTWARE_RENDERER_AVX2_H
#define COMS_GPUAPI_SOFTWARE_RENDERER_AVX2_H

#include "../../stdlib/Simd.h"

// Pixels per span (lanes of f32_8/int32_8)
#define SOFT_LANES 8

/**
 * Blends (optional), encodes to sRGB and writes the covered pixels of a span
 *
 * @return void
 */
FORCE_INLINE
void soft_output8(
    const SoftRenderer* const r,
    const SoftDrawState* const state,
    uint32* const dst,
    f32_8 mask,
    f32_8 cr, f32_8 cg, f32_8 cb, f32_8 ca
) NO_EXCEPT
{
    const f32_8 zero = init_value_f32_8(0.0f);
    const f32_8 one = init_value_f32_8(1.0f);

    if (state->blend) {
        const int32_8 d = load_int32_8((const int32 *) dst);
        const int32_8 byte_mask = init_value_int32_8(0xFF);
        const f32_8 dr = gather_f32_8(r->srgb_decode, d >> 16 & byte_mask);
        const f32_8 dg = gather_f32_8(r->srgb_decode, d >> 8 & byte_mask);
        const f32_8 db = gather_f32_8(r->srgb_decode, d & byte_mask);

        ca = clamp(zero, ca, one);
        cr = simd_lerp(dr, cr, ca);
        cg = simd_lerp(dg, cg, ca);
        cb = simd_lerp(db, cb, ca);
    }

    const f32_8 scale = init_value_f32_8((f32) (SOFT_SRGB_ENCODE_SIZE - 1));
    const f32_8 half = init_value_f32_8(0.5f);
    const int32_8 ir = to_int32_8(simd_fma(clamp(zero, cr, one), scale, half));
    const int32_8 ig = to_int32_8(simd_fma(clamp(zero, cg, one), scale, half));
    const int32_8 ib = to_int32_8(simd_fma(clamp(zero, cb, one), scale, half));

    const int32_8 pixel = init_value_int32_8((int32) 0xFF000000) | gather_int32_8((const int32 *) r->srgb_encode, ir) << 16 | gather_int32_8((const int32 *) r->srgb_encode, ig) << 8 | gather_int32_8((const int32 *) r->srgb_encode, ib);

    unload_masked_int32_8(pixel, (int32 *) dst, bits_int32_8(mask));
}

// Input of the AVX2 pixel shader: 8 pixels of a row (lane i = pixel x + i)
struct SoftFragment {
    const SoftRenderer* r;
    const SoftTri* tri;
    const void* uniforms;

    // Covered lanes that passed the depth test
    f32_8 mask;

    // Pixel centers
    f32_8 x;
    f32_8 y;

    // Depth (larger = closer) + view depth (PERSPECTIVE, otherwise 1)
    f32_8 depth;
    f32_8 w;

    // Pixel of lane 0 (x is a multiple of SOFT_LANES)
    int32 px;
    int32 py;
};

/**
 * Interpolated varying i (SoftVertex::varying)
 */
FORCE_INLINE
f32_8 soft_varying(const SoftFragment& f, int32 i) NO_EXCEPT
{
    const f32* const p = f.tri->varying[i];

    return simd_fma(f.x, p[0], simd_fma(f.y, p[1], p[2])) * f.w;
}

/**
 * Ordered dither threshold of the 8 pixels (0 .. 15/16)
 */
FORCE_INLINE
f32_8 soft_bayer(const SoftFragment& f) NO_EXCEPT
{
    return load_f32_8(SOFT_BAYER[f.py & 3]);
}

/**
 * soft_sample_alpha() for the lanes of mask (other lanes = 0)
 */
static inline
f32_8 soft_sample_alpha8(const SoftTexture* const tex, f32_8 u, f32_8 v, f32_8 mask) NO_EXCEPT
{
    alignas(32) f32 us[SOFT_LANES];
    alignas(32) f32 vs[SOFT_LANES];
    alignas(32) f32 out[SOFT_LANES];
    unload_f32_8(u, us);
    unload_f32_8(v, vs);

    const int32 bits = which_true(mask);
    for (int32 l = 0; l < SOFT_LANES; ++l) {
        out[l] = (bits & (1 << l)) ? soft_sample_alpha(tex, us[l], vs[l]) : 0.0f;
    }

    return load_f32_8(out);
}

/**
 * soft_sample_rgba() for the lanes of mask (other lanes = 0), rgba = 4 vectors
 */
static inline
void soft_sample_rgba8(
    const SoftRenderer* const r, const SoftTexture* const tex,
    f32_8 u, f32_8 v, f32_8 mask, f32_8* const rgba
) NO_EXCEPT
{
    alignas(32) f32 us[SOFT_LANES];
    alignas(32) f32 vs[SOFT_LANES];
    alignas(32) f32 out[4][SOFT_LANES];
    unload_f32_8(u, us);
    unload_f32_8(v, vs);

    const int32 bits = which_true(mask);
    for (int32 l = 0; l < SOFT_LANES; ++l) {
        f32 texel[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        if (bits & (1 << l)) {
            soft_sample_rgba(r, tex, us[l], vs[l], texel);
        }

        out[0][l] = texel[0];
        out[1][l] = texel[1];
        out[2][l] = texel[2];
        out[3][l] = texel[3];
    }

    for (int32 c = 0; c < 4; ++c) {
        rgba[c] = load_f32_8(out[c]);
    }
}

/**
 * soft_raster_tri() for spans of 8 pixels (AVX2)
 *
 * @return void
 */
template <typename Shader>
static
void soft_raster_tri8(
    const SoftRenderer* const r,
    const SoftTri* const tri,
    const SoftDrawState* const state,
    int32 tile_x, int32 tile_y
) NO_EXCEPT
{
    // Spans start at multiples of 8 (the tiles are multiples of 8 too) -> aligned + never cross the tile
    const int32 xs = oms_max((int32) tri->min_x, tile_x) & ~(SOFT_LANES - 1);
    const int32 xe = oms_min((int32) tri->max_x, tile_x + SOFT_TILE_SIZE - 1);
    const int32 ys = oms_max((int32) tri->min_y, tile_y);
    const int32 ye = oms_min((int32) tri->max_y, tile_y + SOFT_TILE_SIZE - 1);
    if ((xs > xe) | (ys > ye)) {
        return;
    }

    f32_8 ea[4];
    f32_8 eb[4];
    f32_8 ec[4];
    f32_8 bias[4];
    for (int32 i = 0; i < 4; ++i) {
        ea[i] = init_value_f32_8(tri->edge[i][0]);
        eb[i] = init_value_f32_8(tri->edge[i][1]);
        ec[i] = init_value_f32_8(tri->edge[i][2]);
        bias[i] = init_value_f32_8(tri->edge_bias[i]);
    }

    const f32_8 da = init_value_f32_8(tri->depth[0]);
    const f32_8 db = init_value_f32_8(tri->depth[1]);
    const f32_8 dc = init_value_f32_8(tri->depth[2]);

    const f32_8 wa = init_value_f32_8(tri->inv_w[0]);
    const f32_8 wb = init_value_f32_8(tri->inv_w[1]);
    const f32_8 wc = init_value_f32_8(tri->inv_w[2]);

    const f32_8 lanes = init_lanes_f32_8() + 0.5f;
    const f32_8 one = init_value_f32_8(1.0f);

    // FLAT: same color for every pixel
    f32_8 flat_rgba[4];
    for (int32 c = 0; c < 4; ++c) {
        flat_rgba[c] = init_value_f32_8(tri->color[c]);
    }

    const int32_8 flat_pixel = init_value_int32_8(Shader::FLAT && !state->blend ? (int32) soft_color_encode(r, tri->color[0], tri->color[1], tri->color[2]) : 0);

    SoftFragment f;
    f.r = r;
    f.tri = tri;
    f.uniforms = state->uniforms;
    f.w = one;

    for (int32 y = ys; y <= ye; ++y) {
        f.py = y;
        f.y = init_value_f32_8((f32) y + 0.5f);

        // Row part of the edge functions (same operation order for every primitive, see soft_setup_polygon())
        f32_8 er[4];
        for (int32 i = 0; i < 4; ++i) {
            er[i] = simd_fma(eb[i], f.y, ec[i]);
        }

        const f32_8 dr = simd_fma(db, f.y, dc);
        const f32_8 wr = simd_fma(wb, f.y, wc);

        uint32* const color_row = &r->color[(size_t) y * r->buffer_width];
        f32* const depth_row = &r->depth[(size_t) y * r->buffer_width];

        for (int32 x = xs; x <= xe; x += SOFT_LANES) {
            const f32_8 px = ((f32) x) + lanes;

            f32_8 mask = simd_fma(ea[0], px, er[0]) > bias[0] & simd_fma(ea[1], px, er[1]) > bias[1] & simd_fma(ea[2], px, er[2]) > bias[2] & simd_fma(ea[3], px, er[3]) > bias[3];

            if (!which_true(mask)) {
                continue;
            }

            const f32_8 depth = simd_fma(da, px, dr);
            if (state->depth_test) {
                mask = mask & depth >= load_f32_8(&depth_row[x]);
                if (!which_true(mask)) {
                    continue;
                }
            }

            f32_8 rgba[4];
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

                mask = mask & Shader::fragment8(f, rgba);
                if (!which_true(mask)) {
                    continue;
                }
            }

            if (state->depth_write) {
                unload_masked_f32_8(depth, &depth_row[x], mask);
            }

            if constexpr (Shader::FLAT) {
                if (!state->blend) {
                    unload_masked_int32_8(flat_pixel, (int32 *) &color_row[x], bits_int32_8(mask));

                    continue;
                }
            }

            soft_output8(r, state, &color_row[x], mask, rgba[0], rgba[1], rgba[2], rgba[3]);
        }
    }
}

#endif
