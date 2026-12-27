/**
 * SSE/NEON paths of the world source (WorldSource.h): 4 columns of a row at once
 *
 * Same operations in the same order as the scalar functions -> same results as world_noise()/world_column()
 * per column. Only with /fp:fast (release) the last digits can be different, since the compiler reorders/fuses
 * the operations of every version differently.
 * Part of WorldSource.h (included by it with __SSE4_2__ or __ARM_NEON, uses its definitions), not a standalone header.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_WORLD_SOURCE_SIMD4_H
#define COMS_ENTITY_VOXEL_WORLD_SOURCE_SIMD4_H

/**
 * Lattice cells of 4 positions
 *
 * @param const f64*    x   Positions in lattice units
 * @param int32_4*      ix  Lattice cells
 * @param f32_4*        tx  Positions inside of the cells (0 .. 1)
 *
 * @return void
 */
FORCE_INLINE
void world_noise_cell4(const f64* const x, int32_4* const ix, f32_4* const tx) NO_EXCEPT
{
    #if defined(__ARM_NEON)
        const float64x2_t a = vld1q_f64(x);
        const float64x2_t b = vld1q_f64(x + 2);
        const float64x2_t floor_a = vrndmq_f64(a);
        const float64x2_t floor_b = vrndmq_f64(b);

        ix->s = vcombine_s32(vmovn_s64(vcvtq_s64_f64(floor_a)), vmovn_s64(vcvtq_s64_f64(floor_b)));
        tx->s = vcombine_f32(vcvt_f32_f64(vsubq_f64(a, floor_a)), vcvt_f32_f64(vsubq_f64(b, floor_b)));
    #else
        const __m128d a = _mm_loadu_pd(x);
        const __m128d b = _mm_loadu_pd(x + 2);
        const __m128d floor_a = _mm_floor_pd(a);
        const __m128d floor_b = _mm_floor_pd(b);

        ix->s = _mm_unpacklo_epi64(_mm_cvttpd_epi32(floor_a), _mm_cvttpd_epi32(floor_b));
        tx->s = _mm_movelh_ps(_mm_cvtpd_ps(_mm_sub_pd(a, floor_a)), _mm_cvtpd_ps(_mm_sub_pd(b, floor_b)));
    #endif
}

// table[hash & 7]
FORCE_INLINE
f32_4 world_noise_gradient4(const f32 table[8], int32_4 hash) NO_EXCEPT
{
    f32_4 simd;

    #if defined(__ARM_NEON)
        // Byte indices of the f32
        const uint8x16x2_t bytes = { {
            vreinterpretq_u8_f32(vld1q_f32(table)),
            vreinterpretq_u8_f32(vld1q_f32(table + 4))
        } };
        const int32x4_t index = vaddq_s32(
            vmulq_s32((hash & 7).s, vdupq_n_s32(0x04040404)),
            vdupq_n_s32(0x03020100)
        );
        simd.s = vreinterpretq_f32_u8(vqtbl2q_u8(bytes, vreinterpretq_u8_s32(index)));
    #else
        // Byte indices of the f32 in one half of the table, bit 2 selects the half
        const __m128i index = _mm_add_epi32(
            _mm_mullo_epi32(_mm_and_si128(hash.s, _mm_set1_epi32(3)), _mm_set1_epi32(0x04040404)),
            _mm_set1_epi32(0x03020100)
        );
        simd.s = _mm_blendv_ps(
            _mm_castsi128_ps(_mm_shuffle_epi8(_mm_loadu_si128((const __m128i *) table), index)),
            _mm_castsi128_ps(_mm_shuffle_epi8(_mm_loadu_si128((const __m128i *) (table + 4)), index)),
            _mm_castsi128_ps(_mm_slli_epi32(hash.s, 29))
        );
    #endif

    return simd;
}

/**
 * world_hash(), only the z + seed part is precomputed
 *
 * @param int32_4 x   Lattice x * 0x8DA6B343
 * @param int32     zs  Combined z + seed part
 */
FORCE_INLINE
int32_4 world_hash4(int32_4 x, int32 zs) NO_EXCEPT
{
    // The shift of the vectors is arithmetic -> the mask removes the sign bits
    int32_4 h = x ^ init_value_int32_4(zs);
    h = h ^ ((h >> 15) & 0x1FFFF);
    h = h * 0x2C1B3C6D;
    h = h ^ ((h >> 12) & 0xFFFFF);
    h = h * 0x297A2D39;

    return h ^ ((h >> 15) & 0x1FFFF);
}

/**
 * world_noise_row() for the first positions of the row (multiple of 4)
 *
 * The gradients are only calculated again if the 4 positions are not in the same lattice cell as the previous ones.
 *
 * @param const f64*    x       Positions in lattice units
 * @param int32         count   Number of positions
 * @param f64           z       Position in lattice units
 * @param uint32        seed    Seed
 * @param f32*          out     Results (aligned to the vectors)
 *
 * @return int32 Number of finished positions
 */
inline
int32 world_noise_row4(
    const f64* const __restrict x,
    int32 count,
    f64 z,
    uint32 seed,
    f32* const __restrict out
) NO_EXCEPT
{
    const f64 fz = floor(z);
    const int32 iz = (int32) (int64) fz;
    const f32 tz = (f32) (z - fz);
    const f32 sz = world_smooth(tz);
    const f32 dz0 = tz;
    const f32 dz1 = tz - 1.0f;

    const int32 zs0 = (int32) ((uint32) iz * 0xD8163841U ^ seed * 0xCB1AB31FU);
    const int32 zs1 = (int32) ((uint32) (iz + 1) * 0xD8163841U ^ seed * 0xCB1AB31FU);

    // Lattice cell of the gradients if all 4 positions are inside of the same cell
    int32 cell = 0;
    bool is_same_cell = false;
    f32_4 gx[4];
    f32_4 gz[4];

    int32 c = 0;
    for (; c + 4 <= count; c += 4) {
        int32_4 ix;
        f32_4 tx;
        world_noise_cell4(x + c, &ix, &tx);

        // The positions are increasing -> only the first and last cell have to be compared
        alignas(16) int32 cells[4];
        unload_int32_4(ix, cells);
        if (!is_same_cell || cells[0] != cell || cells[3] != cell) {
            cell = cells[0];
            is_same_cell = cells[0] == cells[3];

            const int32_4 hx0 = ix * (int32) 0x8DA6B343U;
            const int32_4 hx1 = hx0 + (int32) 0x8DA6B343U;
            const int32_4 hashes[4] = {
                world_hash4(hx0, zs0), world_hash4(hx1, zs0), world_hash4(hx0, zs1), world_hash4(hx1, zs1)
            };

            for (int32 i = 0; i < 4; ++i) {
                gx[i] = world_noise_gradient4(WORLD_NOISE_GRADIENT_X, hashes[i]);
                gz[i] = world_noise_gradient4(WORLD_NOISE_GRADIENT_Z, hashes[i]);
            }
        }

        const f32_4 dx1 = tx - 1.0f;
        const f32_4 g0 = gx[0] * tx + gz[0] * dz0;
        const f32_4 g1 = gx[1] * dx1 + gz[1] * dz0;
        const f32_4 g2 = gx[2] * tx + gz[2] * dz1;
        const f32_4 g3 = gx[3] * dx1 + gz[3] * dz1;

        // world_smooth()
        const f32_4 sx = tx * tx * tx * (tx * (tx * 6.0f - 15.0f) + 10.0f);
        const f32_4 a = g0 + (g1 - g0) * sx;
        const f32_4 b = g2 + (g3 - g2) * sx;

        unload_f32_4((a + (b - a) * sz) * 1.414f, out + c);
    }

    return c;
}

/**
 * world_column_finish() for the first columns of a row (multiple of 4) without features (towers, cities)
 *
 * @param const WorldSampleGrid*        grid    Level 0 samples (the features are ignored)
 * @param int32                         vx      First voxel x
 * @param int32                         vz      Voxel z
 * @param const WorldColumnNoiseRow*    noise   Noise values of the columns (aligned to the vectors)
 * @param int32                         count   Number of columns
 * @param WorldColumn*                  out     Columns
 *
 * @return int32 Number of finished columns
 */
inline
int32 world_column_finish_row4(
    const WorldSampleGrid* const __restrict grid,
    int32 vx, int32 vz,
    const WorldColumnNoiseRow* const __restrict noise,
    int32 count,
    WorldColumn* const __restrict out
) NO_EXCEPT
{
    alignas(16) static const int32 lanes[4] = { 0, 1, 2, 3 };

    const int32_4 zero = init_zero_int32_4();
    const int32_4 x_last = init_value_int32_4(grid->width - 1);
    const int32_4 z_last = init_value_int32_4(grid->depth - 1);
    const int32_4 dry = init_value_int32_4(WORLD_NO_WATER);
    const f32_4 one = init_value_f32_4(1.0f);

    const f32 fz = (f32) (vz - grid->origin_z) / (f32) WORLD_SAMPLE_SPACING;
    const int32 z0 = oms_clamp((int32) floorf(fz), 0, grid->depth - 2);
    const f32 tz = oms_clamp(fz - (f32) z0, 0.0f, 1.0f);

    int32 c = 0;
    for (; c + 4 <= count; c += 4) {
        const f32_4 fx = to_f32_4(load_int32_4(lanes) + (vx + c - grid->origin_x)) / (f32) WORLD_SAMPLE_SPACING;
        const int32_4 x0 = clamp(zero, to_int32_4(floor(fx)), x_last - 1);
        const f32_4 tx = clamp(0.0f, fx - to_f32_4(x0), 1.0f);

        // Samples: top left, top right, bottom left, bottom right
        const int32_4 i00 = x0 + z0 * grid->width;
        const int32_4 index[4] = { i00, i00 + 1, i00 + grid->width, i00 + (grid->width + 1) };

        f32_4 h[4];
        for (int32 i = 0; i < 4; ++i) {
            h[i] = to_f32_4(gather_int32_4(grid->height, index[i]));
        }

        const f32_4 top = h[0] + (h[1] - h[0]) * tx;
        const f32_4 bottom = h[2] + (h[3] - h[2]) * tx;
        const f32_4 height = top + (bottom - top) * tz;

        // Nearest sample of the jittered position
        const f32_4 jitter_x = load_f32_4(noise->jitter1_x + c) * 0.7f + load_f32_4(noise->jitter2_x + c) * 0.15f;
        const f32_4 jitter_z = load_f32_4(noise->jitter1_z + c) * 0.7f + load_f32_4(noise->jitter2_z + c) * 0.15f;
        const int32_4 nx = clamp(zero, to_int32_4(floor(fx + jitter_x + 0.5f)), x_last);
        const int32_4 nz = clamp(zero, to_int32_4(floor(fz + jitter_z + 0.5f)), z_last);

        alignas(16) int32 nearest[4];
        unload_int32_4(nz * grid->width + nx, nearest);

        // Water level + the wet sample with the largest weight
        const f32_4 weight[4] = { (one - tx) * (1.0f - tz), tx * (1.0f - tz), (one - tx) * tz, tx * tz };
        f32_4 water = init_zero_f32_4();
        f32_4 wet_weight = init_value_f32_4(-1.0f);
        int32_4 wet_index = zero;
        for (int32 i = 0; i < 4; ++i) {
            const int32_4 level = gather_int32_4(grid->water, index[i]);
            const f32_4 wet = bits_f32_4(level != dry);
            water = water + weight[i] * simd_select(wet, to_f32_4(level), h[i]);

            const f32_4 larger = wet & (weight[i] > wet_weight);
            wet_weight = simd_select(larger, weight[i], wet_weight);
            wet_index = simd_select(bits_int32_4(larger), index[i], wet_index);
        }

        const f32_4 has_water = wet_weight >= 0.0f;
        const int32 wet_bits = which_true(has_water);

        alignas(16) int32 water_level[4];
        alignas(16) int32 water_index[4];
        unload_int32_4(simd_select(bits_int32_4(has_water), to_int32_4(floor(water + 0.5f)), dry), water_level);
        unload_int32_4(wet_index, water_index);

        // Biome + flags of the nearest sample (bytes, no gather)
        alignas(16) f32 amplitude[4];
        alignas(16) f32 smoothing[4];
        for (int32 l = 0; l < 4; ++l) {
            WorldColumn* const column = &out[c + l];
            column->biome = grid->biome[nearest[l]];
            column->flags = grid->flags[nearest[l]];
            column->water = water_level[l];
            column->water_biome = (wet_bits & (1 << l)) ? grid->biome[water_index[l]] : 0;

            amplitude[l] = WORLD_DETAIL_AMPLITUDE[column->biome] * WORLD_VOXEL_SCALE;
            smoothing[l] = column->flags
                & (WORLD_SAMPLE_FLAG_CITY | WORLD_SAMPLE_FLAG_RIVER | WORLD_SAMPLE_FLAG_LAKE | WORLD_SAMPLE_FLAG_POND)
                ? 0.15f : 1.0f;

            // Only paved areas (features) are cities
            column->flags &= (uint8) ~WORLD_SAMPLE_FLAG_CITY;
        }

        const f32_4 slope_x = ((h[1] - h[0]) + (h[3] - h[2])) * 0.5f / (f32) WORLD_SAMPLE_SPACING;
        const f32_4 slope_z = ((h[2] - h[0]) + (h[3] - h[1])) * 0.5f / (f32) WORLD_SAMPLE_SPACING;
        const f32_4 detail_noise = load_f32_4(noise->detail + c);
        const f32_4 detail = load_f32_4(amplitude) * detail_noise * load_f32_4(smoothing);

        alignas(16) int32 column_height[4];
        alignas(16) f32 slope[4];
        unload_int32_4(to_int32_4(floor(height + detail)), column_height);
        unload_f32_4(sqrt(slope_x * slope_x + slope_z * slope_z) + abs(detail_noise) * 0.2f, slope);

        for (int32 l = 0; l < 4; ++l) {
            WorldColumn* const column = &out[c + l];
            column->height = column_height[l];
            column->type = world_column_type(
                column->biome, column->flags,
                column->height, column->water,
                slope[l], noise->type[c + l]
            );
        }
    }

    return c;
}

#endif
