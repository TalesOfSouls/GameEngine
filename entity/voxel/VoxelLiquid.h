/**
 * Liquid layer of the terrain: one liquid surface per column (sea, lakes, rivers, lava, swamps, frozen water, ...)
 *
 * Every column of the map window has a packed uint16 (base_liquids):
 *      bits  0..11 = depth: liquid surface - top face of the base terrain in voxels (1..4095, 0 = no liquid)
 *      bits 12..15 = kind (0 = no liquid)
 * The liquid belongs to the base terrain (base tiles) and is relative to its height
 * -> editing the terrain (digging a hole into a lake bed) doesn't move the liquid surface.
 *
 * The renderer gets the absolute liquid surface + kind per column (GPU format RG16: r = surface y, g = kind):
 *      near area: per voxel column (liquid)
 *      whole map: per shadow cell (liquid), the highest liquid surface of the cell
 *
 * Limitation: one liquid surface per column (no liquid below an overhang/inside of caves). Placed liquids can be anywhere,
 * they consist of voxels (VoxelLiquidInfo::voxel, VoxelLiquidFill.h).
 * Everything that is different between the liquids is in VOXEL_LIQUIDS, only their look is part of the renderer.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_LIQUID_H
#define COMS_ENTITY_VOXEL_VOXEL_LIQUID_H

#include "../../stdlib/Stdlib.h"
#include "VoxelWorldConfig.h"
#include "WorldSource.h"
#include "VoxelTypes.h"

// WARNING: Same values in the water + advanced_liquid shaders (LIQUID_* + the tables per kind), max. 15 (4 bit)
enum VoxelLiquidKind : byte {
    VOXEL_LIQUID_NONE,
    VOXEL_LIQUID_WATER,

    // Frozen water: solid surface (walkable), no waves
    VOXEL_LIQUID_ICE,
    VOXEL_LIQUID_LAVA,
    VOXEL_LIQUID_SWAMP,

    // Only placed (voxels), the generator doesn't have the following liquids
    VOXEL_LIQUID_POISON,

    // Same order as the voxel types
    VOXEL_LIQUID_TAR,
    VOXEL_LIQUID_SLIME,
    VOXEL_LIQUID_QUICKSAND,
    VOXEL_LIQUID_BOILING_MUD,
    VOXEL_LIQUID_BLOOD,
    VOXEL_LIQUID_OIL,
    VOXEL_LIQUID_MANA,
    VOXEL_LIQUID_QUICKSILVER,

    VOXEL_LIQUID_KIND_COUNT,
};
static_assert(VOXEL_LIQUID_KIND_COUNT <= 16, "The kind of a liquid has 4 bit");
static_assert(
    VOXEL_QUICKSILVER - VOXEL_TAR == VOXEL_LIQUID_QUICKSILVER - VOXEL_LIQUID_TAR,
    "The liquids need the same order as their voxel types"
);

// Movement inside of a liquid, the speeds are in m/s
struct VoxelLiquidMotion {
    // Factor of the walking speed + how fast the velocity follows the input [1/s]
    f32 speed;
    f32 control;

    // Factor of the gravity, negative = the body rises to the surface
    f32 gravity;
    f32 sink_speed;
    f32 swim_speed;

    // Factor of the sink speed while the body moves, > 1 = swimming up is only possible without any other movement
    f32 struggle;

    // Part of the velocity that is left after a fall onto the surface, 0 = no bounce
    f32 bounce;
};

struct VoxelLiquidInfo {
    // Voxel of the placed liquid (VoxelType)
    uint8 voxel;

    // Two different liquids share one face, it belongs to the one with the higher value -> every liquid has its own value.
    // The less transparent liquids have higher ones
    uint8 opacity;

    // Distance it spreads on open ground [voxels]
    uint8 spread;

    // Depth an NPC walks through [voxels], 0 = never
    uint8 path_depth;

    // The liquid lights up its surroundings: 1..VOXEL_LIQUID_GLOW_COUNT (every one is different), 0 = no light
    uint8 glow;

    VoxelLiquidMotion motion;
};

#define VOXEL_LIQUID_GLOW_COUNT 3

// Index = VoxelLiquidKind
static CONSTEXPR VoxelLiquidInfo VOXEL_LIQUIDS[VOXEL_LIQUID_KIND_COUNT] = {
    {},
    {VOXEL_WATER, 1, 7, 1, 0, {0.50f, 8.0f, 0.24f, 3.0f, 2.5f, 1.0f, 0.0f}},
    {VOXEL_ICE, 0, 0, 0, 0, {}},
    {VOXEL_LAVA, 12, 3, 0, 1, {0.50f, 8.0f, 0.24f, 3.0f, 2.5f, 1.0f, 0.0f}},
    {VOXEL_SWAMP, 3, 7, 1, 0, {0.50f, 8.0f, 0.24f, 3.0f, 2.5f, 1.0f, 0.0f}},
    {VOXEL_POISON, 7, 7, 0, 2, {0.50f, 8.0f, 0.24f, 3.0f, 2.5f, 1.0f, 0.0f}},
    {VOXEL_TAR, 10, 2, 0, 0, {0.15f, 5.0f, 0.10f, 0.5f, 0.7f, 1.0f, 0.0f}},
    {VOXEL_SLIME, 4, 3, 0, 0, {0.35f, 6.0f, 0.20f, 1.5f, 2.0f, 1.0f, 0.7f}},
    {VOXEL_QUICKSAND, 8, 2, 0, 0, {0.12f, 6.0f, 0.05f, 0.2f, 0.4f, 4.0f, 0.0f}},
    {VOXEL_BOILING_MUD, 9, 3, 0, 0, {0.30f, 6.0f, 0.15f, 1.0f, 1.2f, 1.0f, 0.0f}},
    {VOXEL_BLOOD, 5, 6, 1, 0, {0.45f, 7.0f, 0.22f, 2.5f, 2.3f, 1.0f, 0.0f}},

    // Slippery: the body keeps its velocity for a long time
    {VOXEL_OIL, 6, 9, 1, 0, {0.50f, 1.2f, 0.24f, 3.0f, 2.0f, 1.0f, 0.0f}},
    {VOXEL_MANA, 2, 7, 1, 3, {0.70f, 8.0f, 0.15f, 1.5f, 3.5f, 1.0f, 0.0f}},

    // Heavier than the body
    {VOXEL_QUICKSILVER, 11, 5, 0, 0, {0.60f, 4.0f, -0.35f, 2.0f, 1.2f, 1.0f, 0.0f}},
};

// How strong the wind waves are (1 = water), index = VoxelLiquidKind
// WARNING: Same values as LIQUID_WAVES of the water shaders
static CONSTEXPR f32 VOXEL_LIQUID_WAVES[VOXEL_LIQUID_KIND_COUNT] = {
    0.0f, 1.0f, 0.0f, 0.0f, 0.5f, 0.5f, 0.04f, 0.12f, 0.0f, 0.06f, 0.4f, 0.35f, 0.6f, 0.5f
};

// Max. depth of a liquid in voxels (12 bit)
#define VOXEL_LIQUID_DEPTH_MAX 4095

// Distance of the visible surface of placed liquids to the top of their voxel [voxels]
// WARNING: Same value as FACE_SURFACE in water.vs
#define VOXEL_LIQUID_SURFACE_GAP 0.15f

/**
 * Packs a liquid (base_liquids)
 *
 * @param int32 kind    VoxelLiquidKind
 * @param int32 depth   Liquid surface - top face of the terrain in voxels (<= 0 = no liquid)
 *
 * @return uint16
 */
FORCE_INLINE
uint16 voxel_liquid_pack(int32 kind, int32 depth) NO_EXCEPT
{
    if (kind == VOXEL_LIQUID_NONE || depth <= 0) {
        return 0;
    }

    return (uint16) (((uint32) kind << 12) | (uint32) oms_min(depth, VOXEL_LIQUID_DEPTH_MAX));
}

FORCE_INLINE
int32 voxel_liquid_kind(uint16 liquid) NO_EXCEPT
{
    return (int32) (liquid >> 12);
}

/**
 * Liquid surface of a column (y of the top face of the liquid in voxels)
 *
 * @param int32     base_height Highest solid voxel of the base terrain
 * @param uint16    liquid      Packed liquid
 *
 * @return int32 0 = no liquid
 */
FORCE_INLINE
int32 voxel_liquid_level(int32 base_height, uint16 liquid) NO_EXCEPT
{
    return liquid ? base_height + 1 + (int32) (liquid & 0xFFF) : 0;
}

/**
 * Liquid of a column from a liquid surface (y of the top face of the liquid)
 *
 * @param int32 kind        VoxelLiquidKind
 * @param int32 base_height Highest solid voxel of the base terrain
 * @param int32 level       Liquid surface
 *
 * @return uint16
 */
FORCE_INLINE
uint16 voxel_liquid_from_level(int32 kind, int32 base_height, int32 level) NO_EXCEPT
{
    return voxel_liquid_pack(kind, level - (base_height + 1));
}

/**
 * Liquid of a water surface of the world source (the world source only stores water levels)
 *
 * @param uint8 biome WorldBiome of the column
 *
 * @return int32 VoxelLiquidKind
 */
FORCE_INLINE
int32 voxel_liquid_kind_of_biome(uint8 biome) NO_EXCEPT
{
    switch (biome) {
        case WORLD_BIOME_LAVA: return VOXEL_LIQUID_LAVA;
        case WORLD_BIOME_UNDEAD: return VOXEL_LIQUID_SWAMP;
        case WORLD_BIOME_SNOW: return VOXEL_LIQUID_ICE;
        default: return VOXEL_LIQUID_WATER;
    }
}

/**
 * Liquid of a voxel type
 *
 * @param uint32 type Voxel type
 *
 * @return int32 VoxelLiquidKind, VOXEL_LIQUID_NONE = the voxel isn't a liquid
 */
FORCE_INLINE
int32 voxel_liquid_kind_of_voxel(uint32 type) NO_EXCEPT
{
    if (type >= VOXEL_TAR && type <= VOXEL_QUICKSILVER) {
        return (int32) (type - VOXEL_TAR) + VOXEL_LIQUID_TAR;
    }

    switch (type) {
        case VOXEL_WATER: return VOXEL_LIQUID_WATER;
        case VOXEL_SWAMP: return VOXEL_LIQUID_SWAMP;
        case VOXEL_LAVA: return VOXEL_LIQUID_LAVA;
        case VOXEL_POISON: return VOXEL_LIQUID_POISON;
        default: return VOXEL_LIQUID_NONE;
    }
}

/**
 * Can the player swim in the liquid (ice is solid)
 *
 * @param int32 kind VoxelLiquidKind
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_liquid_is_fluid(int32 kind) NO_EXCEPT
{
    return (kind != VOXEL_LIQUID_NONE) & (kind != VOXEL_LIQUID_ICE);
}

/**
 * Liquids of a row of columns for the renderer: pairs (surface y, kind)
 *
 * @param uint16*       out             Output pairs (2 * count)
 * @param const int16*  base_heights    Base terrain heights
 * @param const uint16* liquids         Packed liquids
 * @param int32         count           Number of columns
 * @param int32         steps           Runtime SIMD step size, >= 16 = AVX512, >= 8 = AVX2, >= 4 = SSE/NEON path
 *
 * @return void
 */
inline
void voxel_liquid_levels(
    uint16* const __restrict out,
    const int16* const __restrict base_heights,
    const uint16* const __restrict liquids,
    int32 count,
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    int32 i = 0;

    // The level fits into 16 bits. Only levels of columns below 0 can be negative (-> 0),
    // the sign bit of all others is part of the value
    #if defined(__ARM_NEON)
        if (steps >= 4) {
            for (; i + 8 <= count; i += 8) {
                const uint16x8_t liquid = vld1q_u16(liquids + i);
                const int16x8_t h = vld1q_s16(base_heights + i);
                const int16x8_t level = vaddq_s16(
                    vaddq_s16(h, vdupq_n_s16(1)),
                    vreinterpretq_s16_u16(vandq_u16(liquid, vdupq_n_u16(0xFFF)))
                );
                const uint16x8_t negative = vreinterpretq_u16_s16(vshrq_n_s16(vandq_s16(h, level), 15));
                const uint16x8_t dry = vceqq_u16(liquid, vdupq_n_u16(0));

                uint16x8x2_t pairs;
                pairs.val[0] = vbicq_u16(vreinterpretq_u16_s16(level), vorrq_u16(negative, dry));
                pairs.val[1] = vshrq_n_u16(liquid, 12);
                vst2q_u16(out + i * 2, pairs);
            }
        }
    #endif

    #if defined(__AVX512F__)
        if (steps >= 16) {
            for (; i + 32 <= count; i += 32) {
                const __m512i liquid = _mm512_loadu_si512((const void *) (liquids + i));
                const __m512i h = _mm512_loadu_si512((const void *) (base_heights + i));
                __m512i level = _mm512_add_epi16(
                    _mm512_add_epi16(h, _mm512_set1_epi16(1)),
                    _mm512_and_si512(liquid, _mm512_set1_epi16(0xFFF))
                );
                level = _mm512_andnot_si512(_mm512_srai_epi16(_mm512_and_si512(h, level), 15), level);
                level = _mm512_maskz_mov_epi16(_mm512_test_epi16_mask(liquid, liquid), level);

                const __m512i kind = _mm512_srli_epi16(liquid, 12);
                const __m512i lo = _mm512_unpacklo_epi16(level, kind);
                const __m512i hi = _mm512_unpackhi_epi16(level, kind);
                _mm512_storeu_si512(
                    (void *) (out + i * 2),
                    _mm512_permutex2var_epi64(lo, _mm512_setr_epi64(0, 1, 8, 9, 2, 3, 10, 11), hi)
                );
                _mm512_storeu_si512(
                    (void *) (out + i * 2 + 32),
                    _mm512_permutex2var_epi64(lo, _mm512_setr_epi64(4, 5, 12, 13, 6, 7, 14, 15), hi)
                );
            }
        }
    #endif

    #if defined(__AVX2__)
        if (steps >= 8) {
            for (; i + 16 <= count; i += 16) {
                const __m256i liquid = _mm256_loadu_si256((const __m256i *) (liquids + i));
                const __m256i h = _mm256_loadu_si256((const __m256i *) (base_heights + i));
                __m256i level = _mm256_add_epi16(
                    _mm256_add_epi16(h, _mm256_set1_epi16(1)),
                    _mm256_and_si256(liquid, _mm256_set1_epi16(0xFFF))
                );
                level = _mm256_andnot_si256(_mm256_srai_epi16(_mm256_and_si256(h, level), 15), level);
                level = _mm256_andnot_si256(_mm256_cmpeq_epi16(liquid, _mm256_setzero_si256()), level);

                const __m256i kind = _mm256_srli_epi16(liquid, 12);
                const __m256i lo = _mm256_unpacklo_epi16(level, kind);
                const __m256i hi = _mm256_unpackhi_epi16(level, kind);
                _mm256_storeu_si256((__m256i *) (out + i * 2), _mm256_permute2x128_si256(lo, hi, 0x20));
                _mm256_storeu_si256((__m256i *) (out + i * 2 + 16), _mm256_permute2x128_si256(lo, hi, 0x31));
            }
        }
    #endif

    #if defined(__SSE4_2__)
        if (steps >= 4) {
            for (; i + 8 <= count; i += 8) {
                const __m128i liquid = _mm_loadu_si128((const __m128i *) (liquids + i));
                const __m128i h = _mm_loadu_si128((const __m128i *) (base_heights + i));
                __m128i level = _mm_add_epi16(
                    _mm_add_epi16(h, _mm_set1_epi16(1)),
                    _mm_and_si128(liquid, _mm_set1_epi16(0xFFF))
                );
                level = _mm_andnot_si128(_mm_srai_epi16(_mm_and_si128(h, level), 15), level);
                level = _mm_andnot_si128(_mm_cmpeq_epi16(liquid, _mm_setzero_si128()), level);

                const __m128i kind = _mm_srli_epi16(liquid, 12);
                _mm_storeu_si128((__m128i *) (out + i * 2), _mm_unpacklo_epi16(level, kind));
                _mm_storeu_si128((__m128i *) (out + i * 2 + 8), _mm_unpackhi_epi16(level, kind));
            }
        }
    #endif

    for (; i < count; ++i) {
        const uint16 liquid = liquids[i];
        out[i * 2] = (uint16) oms_clamp(voxel_liquid_level(base_heights[i], liquid), 0, 0xFFFF);
        out[i * 2 + 1] = (uint16) voxel_liquid_kind(liquid);
    }
}

/**
 * Highest liquid per cell of (1 << shift) x (1 << shift) columns (the renderer's liquid map of the whole window)
 *
 * @param uint16*       dst             Output pairs (surface y, kind), (width >> shift) x (depth >> shift) cells
 * @param const int16*  base_heights    Base terrain heights (width x depth)
 * @param const uint16* liquids         Packed liquids (width x depth)
 * @param int32         width           Columns (x)
 * @param int32         depth           Columns (z)
 * @param int32         shift           Cell size (log2)
 *
 * @return void
 */
inline
void voxel_liquid_downsample(
    uint16* const __restrict dst,
    const int16* const __restrict base_heights,
    const uint16* const __restrict liquids,
    int32 width, int32 depth,
    int32 shift
) NO_EXCEPT
{
    const int32 cell = 1 << shift;
    const int32 cells_x = width >> shift;
    const int32 cells_z = depth >> shift;

    for (int32 cz = 0; cz < cells_z; ++cz) {
        for (int32 cx = 0; cx < cells_x; ++cx) {
            int32 best = 0;
            int32 kind = VOXEL_LIQUID_NONE;

            for (int32 z = 0; z < cell; ++z) {
                const size_t row = (size_t) ((cz << shift) + z) * width + (cx << shift);

                for (int32 x = 0; x < cell; ++x) {
                    const uint16 liquid = liquids[row + x];
                    if (!liquid) {
                        continue;
                    }

                    const int32 level = voxel_liquid_level(base_heights[row + x], liquid);
                    if (level > best) {
                        best = level;
                        kind = voxel_liquid_kind(liquid);
                    }
                }
            }

            uint16* const out = &dst[((size_t) cz * cells_x + cx) * 2];
            out[0] = (uint16) oms_clamp(best, 0, 0xFFFF);
            out[1] = (uint16) kind;
        }
    }
}

#endif
