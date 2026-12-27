/**
 * AVX512 paths of the world source (WorldSource.h): 16 columns of a row at once
 *
 * Same operations in the same order as the scalar functions -> same results as world_noise()/world_column()
 * per column. Only with /fp:fast (release) the last digits can be different, since the compiler reorders/fuses
 * the operations of every version differently.
 * Part of WorldSource.h (included by it with __AVX512F__, uses its definitions), not a standalone header.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_WORLD_SOURCE_AVX512_H
#define COMS_ENTITY_VOXEL_WORLD_SOURCE_AVX512_H

/**
 * Lattice cells of 16 positions
 *
 * @param const f64*    x   Positions in lattice units
 * @param int32_16*     ix  Lattice cells
 * @param f32_16*       tx  Positions inside of the cells (0 .. 1)
 *
 * @return void
 */
FORCE_INLINE
void world_noise_cell16(const f64* const x, int32_16* const ix, f32_16* const tx) NO_EXCEPT
{
    alignas(64) int32 cells[16];
    alignas(64) f32 fractions[16];

    for (int32 i = 0; i < 16; i += 8) {
        const __m512d a = _mm512_loadu_pd(x + i);
        const __m512d floor_a = _mm512_roundscale_pd(a, _MM_FROUND_TO_NEG_INF | _MM_FROUND_NO_EXC);

        _mm256_store_si256((__m256i *) (cells + i), _mm512_cvttpd_epi32(floor_a));
        _mm256_store_ps(fractions + i, _mm512_cvtpd_ps(_mm512_sub_pd(a, floor_a)));
    }

    *ix = load_int32_16(cells);
    *tx = load_f32_16(fractions);
}

// table[hash & 7]
FORCE_INLINE
f32_16 world_noise_gradient16(const f32 table[8], int32_16 hash) NO_EXCEPT
{
    return gather_f32_16(table, hash & 7);
}

/**
 * world_hash(), only the z + seed part is precomputed
 *
 * @param int32_16 x   Lattice x * 0x8DA6B343
 * @param int32     zs  Combined z + seed part
 */
FORCE_INLINE
int32_16 world_hash16(int32_16 x, int32 zs) NO_EXCEPT
{
    // The shift of the vectors is arithmetic -> the mask removes the sign bits
    int32_16 h = x ^ init_value_int32_16(zs);
    h = h ^ ((h >> 15) & 0x1FFFF);
    h = h * 0x2C1B3C6D;
    h = h ^ ((h >> 12) & 0xFFFFF);
    h = h * 0x297A2D39;

    return h ^ ((h >> 15) & 0x1FFFF);
}

/**
 * world_noise_row() for the first positions of the row (multiple of 16)
 *
 * The corners are hashed per position, a cache per lattice cell would need more time than the hash.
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
int32 world_noise_row16(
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

    int32 c = 0;
    for (; c + 16 <= count; c += 16) {
        int32_16 ix;
        f32_16 tx;
        world_noise_cell16(x + c, &ix, &tx);

        const int32_16 hx0 = ix * (int32) 0x8DA6B343U;
        const int32_16 hx1 = hx0 + (int32) 0x8DA6B343U;
        const int32_16 h0 = world_hash16(hx0, zs0);
        const int32_16 h1 = world_hash16(hx1, zs0);
        const int32_16 h2 = world_hash16(hx0, zs1);
        const int32_16 h3 = world_hash16(hx1, zs1);

        const f32_16 dx1 = tx - 1.0f;
        const f32_16 g0 = world_noise_gradient16(WORLD_NOISE_GRADIENT_X, h0) * tx
            + world_noise_gradient16(WORLD_NOISE_GRADIENT_Z, h0) * dz0;
        const f32_16 g1 = world_noise_gradient16(WORLD_NOISE_GRADIENT_X, h1) * dx1
            + world_noise_gradient16(WORLD_NOISE_GRADIENT_Z, h1) * dz0;
        const f32_16 g2 = world_noise_gradient16(WORLD_NOISE_GRADIENT_X, h2) * tx
            + world_noise_gradient16(WORLD_NOISE_GRADIENT_Z, h2) * dz1;
        const f32_16 g3 = world_noise_gradient16(WORLD_NOISE_GRADIENT_X, h3) * dx1
            + world_noise_gradient16(WORLD_NOISE_GRADIENT_Z, h3) * dz1;

        // world_smooth()
        const f32_16 sx = tx * tx * tx * (tx * (tx * 6.0f - 15.0f) + 10.0f);
        const f32_16 a = g0 + (g1 - g0) * sx;
        const f32_16 b = g2 + (g3 - g2) * sx;

        unload_f32_16((a + (b - a) * sz) * 1.414f, out + c);
    }

    return c;
}

/**
 * world_column_finish() for the first columns of a row (multiple of 16) without features (towers, cities)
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
int32 world_column_finish_row16(
    const WorldSampleGrid* const __restrict grid,
    int32 vx, int32 vz,
    const WorldColumnNoiseRow* const __restrict noise,
    int32 count,
    WorldColumn* const __restrict out
) NO_EXCEPT
{
    alignas(64) static const int32 lanes[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };

    const int32_16 zero = init_zero_int32_16();
    const int32_16 x_last = init_value_int32_16(grid->width - 1);
    const int32_16 z_last = init_value_int32_16(grid->depth - 1);
    const int32_16 dry = init_value_int32_16(WORLD_NO_WATER);
    const f32_16 one = init_value_f32_16(1.0f);

    const f32 fz = (f32) (vz - grid->origin_z) / (f32) WORLD_SAMPLE_SPACING;
    const int32 z0 = oms_clamp((int32) floorf(fz), 0, grid->depth - 2);
    const f32 tz = oms_clamp(fz - (f32) z0, 0.0f, 1.0f);

    int32 c = 0;
    for (; c + 16 <= count; c += 16) {
        const f32_16 fx = to_f32_16(load_int32_16(lanes) + (vx + c - grid->origin_x)) / (f32) WORLD_SAMPLE_SPACING;
        const int32_16 x0 = clamp(zero, to_int32_16(floor(fx)), x_last - 1);
        const f32_16 tx = clamp(0.0f, fx - to_f32_16(x0), 1.0f);

        // Samples: top left, top right, bottom left, bottom right
        const int32_16 i00 = x0 + z0 * grid->width;
        const int32_16 index[4] = { i00, i00 + 1, i00 + grid->width, i00 + (grid->width + 1) };

        f32_16 h[4];
        for (int32 i = 0; i < 4; ++i) {
            h[i] = to_f32_16(gather_int32_16(grid->height, index[i]));
        }

        const f32_16 top = h[0] + (h[1] - h[0]) * tx;
        const f32_16 bottom = h[2] + (h[3] - h[2]) * tx;
        const f32_16 height = top + (bottom - top) * tz;

        // Nearest sample of the jittered position
        const f32_16 jitter_x = load_f32_16(noise->jitter1_x + c) * 0.7f + load_f32_16(noise->jitter2_x + c) * 0.15f;
        const f32_16 jitter_z = load_f32_16(noise->jitter1_z + c) * 0.7f + load_f32_16(noise->jitter2_z + c) * 0.15f;
        const int32_16 nx = clamp(zero, to_int32_16(floor(fx + jitter_x + 0.5f)), x_last);
        const int32_16 nz = clamp(zero, to_int32_16(floor(fz + jitter_z + 0.5f)), z_last);

        alignas(64) int32 nearest[16];
        unload_int32_16(nz * grid->width + nx, nearest);

        // Water level + the wet sample with the largest weight
        const f32_16 weight[4] = { (one - tx) * (1.0f - tz), tx * (1.0f - tz), (one - tx) * tz, tx * tz };
        f32_16 water = init_zero_f32_16();
        f32_16 wet_weight = init_value_f32_16(-1.0f);
        int32_16 wet_index = zero;
        for (int32 i = 0; i < 4; ++i) {
            const int32_16 level = gather_int32_16(grid->water, index[i]);
            const f32_16 wet = bits_f32_16(level != dry);
            water = water + weight[i] * simd_select(wet, to_f32_16(level), h[i]);

            const f32_16 larger = wet & (weight[i] > wet_weight);
            wet_weight = simd_select(larger, weight[i], wet_weight);
            wet_index = simd_select(bits_int32_16(larger), index[i], wet_index);
        }

        const f32_16 has_water = wet_weight >= 0.0f;
        const int32 wet_bits = which_true(has_water);

        alignas(64) int32 water_level[16];
        alignas(64) int32 water_index[16];
        unload_int32_16(simd_select(bits_int32_16(has_water), to_int32_16(floor(water + 0.5f)), dry), water_level);
        unload_int32_16(wet_index, water_index);

        // Biome + flags of the nearest sample (bytes, no gather)
        alignas(64) f32 amplitude[16];
        alignas(64) f32 smoothing[16];
        for (int32 l = 0; l < 16; ++l) {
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

        const f32_16 slope_x = ((h[1] - h[0]) + (h[3] - h[2])) * 0.5f / (f32) WORLD_SAMPLE_SPACING;
        const f32_16 slope_z = ((h[2] - h[0]) + (h[3] - h[1])) * 0.5f / (f32) WORLD_SAMPLE_SPACING;
        const f32_16 detail_noise = load_f32_16(noise->detail + c);
        const f32_16 detail = load_f32_16(amplitude) * detail_noise * load_f32_16(smoothing);

        alignas(64) int32 column_height[16];
        alignas(64) f32 slope[16];
        unload_int32_16(to_int32_16(floor(height + detail)), column_height);
        unload_f32_16(sqrt(slope_x * slope_x + slope_z * slope_z) + abs(detail_noise) * 0.2f, slope);

        for (int32 l = 0; l < 16; ++l) {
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
