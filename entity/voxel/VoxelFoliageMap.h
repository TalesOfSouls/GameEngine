/**
 * Foliage map: clipmap of the ground columns around the camera that the foliage (grass) is generated on
 *
 * Independent of the voxel LODs and of the near area: a fixed window of VOXEL_FOLIAGE_MAP_DIM^2 absolute
 * columns around the camera, filled from the terrain surface of the map (highest solid voxel + its type).
 * Per column: y of the top face (0 = no ground) + the foliage kind growing on it (0 = none).
 * Per patch (VOXEL_FOLIAGE_MAP_PATCH^2 columns): 1 = at least one column with foliage (culling on the CPU).
 *
 * The window is addressed toroidally (texel = absolute column mod VOXEL_FOLIAGE_MAP_DIM), so a camera
 * movement only rewrites the columns that entered the window, the rest keeps its texel.
 * The update compares the window with the surface and only marks the blocks (VOXEL_FOLIAGE_MAP_BLOCK^2)
 * that changed -> the render thread only uploads those (a few KB per camera movement or edit).
 *
 * Threads:
 *      update thread: moves the window with the camera, compares it with the surface after changes,
 *                     publishes the changed blocks (pending = 1)
 *      render thread: uploads the changed blocks + copies their patch flags, then clears the dirty blocks and
 *                     pending (the update thread doesn't touch the data while pending is set)
 *
 * @todo foliage presets (grass kinds, flowers) instead of the voxel type: only voxel_foliage_map_kind changes
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_FOLIAGE_MAP_H
#define COMS_ENTITY_VOXEL_VOXEL_FOLIAGE_MAP_H

#include "../../stdlib/Stdlib.h"
#include "../../thread/Atomic.h"
#include "VoxelWorldConfig.h"
#include "VoxelTypes.h"
#include "VoxelLiquid.h"
#include "VoxelTerrainStorage.h"
#include "VoxelTerrainSurface.h"

// Columns per side of the window
// Covers the max. grass distance (512 voxels = SCENE2_GRASS_DISTANCE_MAX) + the movement hysteresis
#define VOXEL_FOLIAGE_MAP_DIM 1152

// Columns per side of a dirty block (upload unit), the window origin snaps to it
#define VOXEL_FOLIAGE_MAP_BLOCK 32
#define VOXEL_FOLIAGE_MAP_BLOCKS (VOXEL_FOLIAGE_MAP_DIM / VOXEL_FOLIAGE_MAP_BLOCK)

// Columns per side of a patch (same as SCENE2_GRASS_PATCH_SIZE)
#define VOXEL_FOLIAGE_MAP_PATCH 16
#define VOXEL_FOLIAGE_MAP_PATCHES (VOXEL_FOLIAGE_MAP_DIM / VOXEL_FOLIAGE_MAP_PATCH)

// Min. distance of the camera to the window border [columns], the window moves once the camera is closer
// Must be > the max. grass distance
#define VOXEL_FOLIAGE_MAP_MARGIN 528

// Block rows that are compared with the surface per update, the whole window at once would be a noticeable part of a tick
#define VOXEL_FOLIAGE_MAP_UPDATE_ROWS 4

static_assert(VOXEL_FOLIAGE_MAP_DIM % VOXEL_FOLIAGE_MAP_BLOCK == 0);
static_assert(VOXEL_FOLIAGE_MAP_BLOCK % VOXEL_FOLIAGE_MAP_PATCH == 0);
static_assert(VOXEL_FOLIAGE_MAP_BLOCKS <= 64);
static_assert(VOXEL_FOLIAGE_MAP_DIM - 2 * VOXEL_FOLIAGE_MAP_MARGIN >= VOXEL_FOLIAGE_MAP_BLOCK);

// Foliage kinds (G channel of the texture, the grass shaders only draw blades on FOLIAGE_GRASS)
enum VoxelFoliageKind : uint32 {
    VOXEL_FOLIAGE_NONE,
    VOXEL_FOLIAGE_GRASS,
};

struct VoxelFoliageMap {
    // VOXEL_FOLIAGE_MAP_DIM^2 texels (toroidal), low 16 bit = y of the top face (0 = no ground), high 16 bit = VoxelFoliageKind
    // Same layout as the RG16UI texture
    uint32* texels;

    // Patch flags (toroidal, VOXEL_FOLIAGE_MAP_PATCHES^2), 1 = the patch has foliage
    uint8* patches;

    // Copy of the patch flags of the uploaded data (only used by the render thread, its culling reads them)
    uint8* render_patches;

    // Changed blocks, bit bx of row bz (VOXEL_FOLIAGE_MAP_BLOCKS entries)
    uint64* dirty;

    // Absolute voxel coordinate of the first column of the window (multiple of VOXEL_FOLIAGE_MAP_BLOCK)
    int32 origin_x;
    int32 origin_z;

    // State at the start of the last comparison with the surface (update thread)
    uint32 surface_version;
    int32 window_x;
    int32 window_z;
    bool valid;

    // Running comparison: the next block row, the origin of the window + what has to be published at the end
    bool is_comparing;
    int32 compare_row;
    int32 compare_x;
    int32 compare_z;
    bool compare_full;
    bool compare_changed;

    // 1 = changed blocks/origin are published, the render thread uploads them and resets it to 0
    atomic<uint32> pending;

    // The render thread needs the whole window again (new texture), the next update publishes everything
    atomic<uint32> request_full;
};

FORCE_INLINE
size_t voxel_foliage_map_memory_size() NO_EXCEPT
{
    return ALIGN_UP(sizeof(uint32) * VOXEL_FOLIAGE_MAP_DIM * VOXEL_FOLIAGE_MAP_DIM, 64)
        + 2 * ALIGN_UP(sizeof(uint8) * VOXEL_FOLIAGE_MAP_PATCHES * VOXEL_FOLIAGE_MAP_PATCHES, 64)
        + ALIGN_UP(sizeof(uint64) * VOXEL_FOLIAGE_MAP_BLOCKS, 64);
}

/**
 * Initializes the foliage map inside of a caller provided memory block of voxel_foliage_map_memory_size() bytes (zeroed)
 *
 * @param VoxelFoliageMap*  foliage Foliage map
 * @param byte*             memory  Memory (64 byte aligned, zeroed)
 *
 * @return void
 */
inline
void voxel_foliage_map_init(VoxelFoliageMap* const __restrict foliage, byte* __restrict memory) NO_EXCEPT
{
    foliage->texels = (uint32 *) memory;
    memory += ALIGN_UP(sizeof(uint32) * VOXEL_FOLIAGE_MAP_DIM * VOXEL_FOLIAGE_MAP_DIM, 64);
    foliage->patches = memory;
    memory += ALIGN_UP(sizeof(uint8) * VOXEL_FOLIAGE_MAP_PATCHES * VOXEL_FOLIAGE_MAP_PATCHES, 64);
    foliage->render_patches = memory;
    memory += ALIGN_UP(sizeof(uint8) * VOXEL_FOLIAGE_MAP_PATCHES * VOXEL_FOLIAGE_MAP_PATCHES, 64);
    foliage->dirty = (uint64 *) memory;

    foliage->origin_x = 0;
    foliage->origin_z = 0;
    foliage->surface_version = 0;
    foliage->window_x = 0;
    foliage->window_z = 0;
    foliage->valid = false;
    foliage->is_comparing = false;
    foliage->pending.store(0);
    foliage->request_full.store(0);
}

/**
 * Foliage kind growing on a column
 *
 * @param int32 height  Highest solid voxel (-1 = none)
 * @param uint8 type    VoxelType of the highest solid voxel
 * @param int32 liquid  y of the top face of the liquid (0 = no liquid)
 *
 * @return uint32 VoxelFoliageKind
 */
FORCE_INLINE
uint32 voxel_foliage_map_kind(int32 height, uint8 type, int32 liquid) NO_EXCEPT
{
    // Nothing grows under water
    if (height < 0 || liquid > height + 1) {
        return VOXEL_FOLIAGE_NONE;
    }

    return type == VOXEL_GRASS ? VOXEL_FOLIAGE_GRASS : VOXEL_FOLIAGE_NONE;
}

/**
 * Rewrites one row of a block with the surface columns (SIMD part of voxel_foliage_map_blocks_update())
 *
 * Only the vectors that changed are written (most of the texels don't change, the update is limited by the memory).
 *
 * @param uint32*       row             Texels of the row (VOXEL_FOLIAGE_MAP_BLOCK)
 * @param const int16*  heights         Highest solid voxel per column
 * @param const uint8*  types           Type of the highest solid voxel per column
 * @param const int16*  base_heights    Base terrain heights
 * @param const uint16* base_liquids    Liquids of the base terrain
 * @param uint8*        patch_flags     Flags of the two patches of the row, set to 1 if they have foliage
 * @param int32         steps           Runtime SIMD step size, >= 16 = AVX512, >= 8 = AVX2, >= 4 = SSE/NEON path
 *
 * @return bool The row changed
 */
#if defined(__ARM_NEON) || defined(__SSE4_2__)
inline
bool voxel_foliage_map_row_update(
    uint32* const __restrict row,
    const int16* const __restrict heights,
    const uint8* const __restrict types,
    const int16* const __restrict base_heights,
    const uint16* const __restrict base_liquids,
    uint8 patch_flags[2],
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    static_assert(VOXEL_FOLIAGE_MAP_BLOCK == 32 && VOXEL_FOLIAGE_MAP_PATCH == 16);
    static_assert(VOXEL_FOLIAGE_GRASS == 1 && VOXEL_FOLIAGE_NONE == 0);

    // Same rules as voxel_foliage_map_kind():
    // The liquid level is compared as uint16 (saturated subtraction = 0 -> not above the ground).
    // Levels of columns below 0 can be negative (= no liquid above the ground).
    // Texel = height + 1 as int32 (the high half is only != 0 for heights < -1) | kind << 16
    #if defined(__ARM_NEON)
        bool changed = false;

        for (int32 i = 0; i < 32; i += 8) {
            const int16x8_t h = vld1q_s16(heights + i);
            const int16x8_t surface = vaddq_s16(h, vdupq_n_s16(1));
            const int16x8_t base = vld1q_s16(base_heights + i);
            const uint16x8_t liquid = vld1q_u16(base_liquids + i);
            const int16x8_t level = vaddq_s16(
                vaddq_s16(base, vdupq_n_s16(1)),
                vreinterpretq_s16_u16(vandq_u16(liquid, vdupq_n_u16(0xFFF)))
            );
            const uint16x8_t dry = vorrq_u16(
                vceqq_u16(liquid, vdupq_n_u16(0)),
                vreinterpretq_u16_s16(vshrq_n_s16(vandq_s16(base, level), 15))
            );
            const uint16x8_t above = vorrq_u16(
                dry, vcleq_u16(vreinterpretq_u16_s16(level), vreinterpretq_u16_s16(surface))
            );
            const uint16x8_t grass_type = vceqq_u16(vmovl_u8(vld1_u8(types + i)), vdupq_n_u16((uint16) VOXEL_GRASS));
            const uint16x8_t grass = vandq_u16(vandq_u16(above, grass_type), vcgeq_s16(h, vdupq_n_s16(0)));

            patch_flags[i >> 4] |= (uint8) (vmaxvq_u16(grass) & 1);

            const uint16x8_t high = vorrq_u16(vcltq_s16(h, vdupq_n_s16(-1)), vandq_u16(grass, vdupq_n_u16(1)));
            const uint32x4_t a = vreinterpretq_u32_u16(vzip1q_u16(vreinterpretq_u16_s16(surface), high));
            const uint32x4_t b = vreinterpretq_u32_u16(vzip2q_u16(vreinterpretq_u16_s16(surface), high));

            const uint32x4_t diff = vorrq_u32(veorq_u32(a, vld1q_u32(row + i)), veorq_u32(b, vld1q_u32(row + i + 4)));
            if (vmaxvq_u32(diff)) UNLIKELY {
                vst1q_u32(row + i, a);
                vst1q_u32(row + i + 4, b);
                changed = true;
            }
        }

        return changed;
    #else
        #if defined(__AVX512F__)
            if (steps >= 16) {
                const __m512i h = _mm512_loadu_si512((const void *) heights);
                const __m512i surface = _mm512_add_epi16(h, _mm512_set1_epi16(1));
                const __m512i base = _mm512_loadu_si512((const void *) base_heights);
                const __m512i liquid = _mm512_loadu_si512((const void *) base_liquids);
                const __m512i level = _mm512_add_epi16(
                    _mm512_add_epi16(base, _mm512_set1_epi16(1)),
                    _mm512_and_si512(liquid, _mm512_set1_epi16(0xFFF))
                );
                const __mmask32 wet = _mm512_test_epi16_mask(liquid, liquid)
                    & ~_mm512_movepi16_mask(_mm512_and_si512(base, level));
                const __mmask32 grass = ~(wet & _mm512_cmpgt_epu16_mask(level, surface))
                    & _mm512_cmpge_epi16_mask(h, _mm512_setzero_si512())
                    & _mm256_movemask_epi8(_mm256_cmpeq_epi8(
                        _mm256_loadu_si256((const __m256i *) types), _mm256_set1_epi8((char) VOXEL_GRASS)
                    ));

                patch_flags[0] |= (uint8) ((grass & 0xFFFF) != 0);
                patch_flags[1] |= (uint8) ((grass >> 16) != 0);

                const __m512i high = _mm512_or_si512(
                    _mm512_movm_epi16(_mm512_cmpgt_epi16_mask(_mm512_set1_epi16(-1), h)),
                    _mm512_maskz_mov_epi16(grass, _mm512_set1_epi16(1))
                );
                const __m512i lo = _mm512_unpacklo_epi16(surface, high);
                const __m512i hi = _mm512_unpackhi_epi16(surface, high);
                const __m512i a = _mm512_permutex2var_epi64(lo, _mm512_setr_epi64(0, 1, 8, 9, 2, 3, 10, 11), hi);
                const __m512i b = _mm512_permutex2var_epi64(lo, _mm512_setr_epi64(4, 5, 12, 13, 6, 7, 14, 15), hi);

                const __mmask16 diff = _mm512_cmpneq_epi32_mask(a, _mm512_loadu_si512((const void *) row))
                    | _mm512_cmpneq_epi32_mask(b, _mm512_loadu_si512((const void *) (row + 16)));
                if (!diff) LIKELY {
                    return false;
                }

                _mm512_storeu_si512((void *) row, a);
                _mm512_storeu_si512((void *) (row + 16), b);

                return true;
            }
        #endif

        #if defined(__AVX2__)
            if (steps >= 8) {
                bool changed = false;

                for (int32 i = 0; i < 32; i += 16) {
                    const __m256i h = _mm256_loadu_si256((const __m256i *) (heights + i));
                    const __m256i surface = _mm256_add_epi16(h, _mm256_set1_epi16(1));
                    const __m256i base = _mm256_loadu_si256((const __m256i *) (base_heights + i));
                    const __m256i liquid = _mm256_loadu_si256((const __m256i *) (base_liquids + i));
                    const __m256i level = _mm256_add_epi16(
                        _mm256_add_epi16(base, _mm256_set1_epi16(1)),
                        _mm256_and_si256(liquid, _mm256_set1_epi16(0xFFF))
                    );
                    const __m256i dry = _mm256_or_si256(
                        _mm256_cmpeq_epi16(liquid, _mm256_setzero_si256()),
                        _mm256_srai_epi16(_mm256_and_si256(base, level), 15)
                    );
                    const __m256i above = _mm256_or_si256(
                        dry, _mm256_cmpeq_epi16(_mm256_subs_epu16(level, surface), _mm256_setzero_si256())
                    );
                    const __m256i grass_type = _mm256_cvtepi8_epi16(_mm_cmpeq_epi8(
                        _mm_loadu_si128((const __m128i *) (types + i)), _mm_set1_epi8((char) VOXEL_GRASS)
                    ));
                    const __m256i grass = _mm256_andnot_si256(
                        _mm256_srai_epi16(h, 15),
                        _mm256_and_si256(above, grass_type)
                    );

                    patch_flags[i >> 4] |= (uint8) !_mm256_testz_si256(grass, grass);

                    const __m256i high = _mm256_or_si256(
                        _mm256_cmpgt_epi16(_mm256_set1_epi16(-1), h),
                        _mm256_srli_epi16(grass, 15)
                    );
                    const __m256i lo = _mm256_unpacklo_epi16(surface, high);
                    const __m256i hi = _mm256_unpackhi_epi16(surface, high);
                    const __m256i a = _mm256_permute2x128_si256(lo, hi, 0x20);
                    const __m256i b = _mm256_permute2x128_si256(lo, hi, 0x31);

                    const __m256i diff = _mm256_or_si256(
                        _mm256_xor_si256(a, _mm256_loadu_si256((const __m256i *) (row + i))),
                        _mm256_xor_si256(b, _mm256_loadu_si256((const __m256i *) (row + i + 8)))
                    );
                    if (!_mm256_testz_si256(diff, diff)) UNLIKELY {
                        _mm256_storeu_si256((__m256i *) (row + i), a);
                        _mm256_storeu_si256((__m256i *) (row + i + 8), b);
                        changed = true;
                    }
                }

                return changed;
            }
        #endif

        bool changed = false;

        for (int32 i = 0; i < 32; i += 8) {
            const __m128i h = _mm_loadu_si128((const __m128i *) (heights + i));
            const __m128i surface = _mm_add_epi16(h, _mm_set1_epi16(1));
            const __m128i base = _mm_loadu_si128((const __m128i *) (base_heights + i));
            const __m128i liquid = _mm_loadu_si128((const __m128i *) (base_liquids + i));
            const __m128i level = _mm_add_epi16(
                _mm_add_epi16(base, _mm_set1_epi16(1)),
                _mm_and_si128(liquid, _mm_set1_epi16(0xFFF))
            );
            const __m128i dry = _mm_or_si128(
                _mm_cmpeq_epi16(liquid, _mm_setzero_si128()),
                _mm_srai_epi16(_mm_and_si128(base, level), 15)
            );
            const __m128i above = _mm_or_si128(
                dry,
                _mm_cmpeq_epi16(_mm_subs_epu16(level, surface), _mm_setzero_si128())
            );
            const __m128i grass_type = _mm_cvtepi8_epi16(_mm_cmpeq_epi8(
                _mm_loadl_epi64((const __m128i *) (types + i)), _mm_set1_epi8((char) VOXEL_GRASS)
            ));
            const __m128i grass = _mm_andnot_si128(_mm_srai_epi16(h, 15), _mm_and_si128(above, grass_type));

            patch_flags[i >> 4] |= (uint8) !_mm_testz_si128(grass, grass);

            const __m128i high = _mm_or_si128(_mm_cmpgt_epi16(_mm_set1_epi16(-1), h), _mm_srli_epi16(grass, 15));
            const __m128i a = _mm_unpacklo_epi16(surface, high);
            const __m128i b = _mm_unpackhi_epi16(surface, high);

            const __m128i diff = _mm_or_si128(
                _mm_xor_si128(a, _mm_loadu_si128((const __m128i *) (row + i))),
                _mm_xor_si128(b, _mm_loadu_si128((const __m128i *) (row + i + 4)))
            );
            if (!_mm_testz_si128(diff, diff)) UNLIKELY {
                _mm_storeu_si128((__m128i *) (row + i), a);
                _mm_storeu_si128((__m128i *) (row + i + 4), b);
                changed = true;
            }
        }

        return changed;
    #endif
}
#endif

/**
 * Rewrites one row of blocks of the window with the surface columns
 *
 * The columns are processed line by line over all blocks (not block by block): the surface + texels are much larger
 * than the cpu cache, only long continuous reads can be prefetched.
 *
 * @param VoxelFoliageMap*              foliage     Foliage map
 * @param const VoxelTerrainSurface*    surface     Surface
 * @param int32                         base_x      Absolute voxel x of the surface column min_x
 * @param int32                         base_z      Absolute voxel z of the surface column min_z
 * @param int32                         origin_x    Absolute voxel x of the window
 * @param int32                         z0          Absolute voxel z of the blocks
 * @param int32                         steps       Runtime SIMD step size, >= 16 = AVX512, >= 8 = AVX2, >= 4 = SSE/NEON path
 *
 * @return uint64 Changed blocks (bit = block x in the texture)
 */
static
uint64 voxel_foliage_map_blocks_update(
    VoxelFoliageMap* const __restrict foliage,
    const VoxelTerrainSurface* const __restrict surface,
    int32 base_x, int32 base_z,
    int32 origin_x, int32 z0,
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    CONSTEXPR int32 BLOCK_PATCHES = VOXEL_FOLIAGE_MAP_BLOCK / VOXEL_FOLIAGE_MAP_PATCH;

    const int32 tz0 = voxel_mod(z0, VOXEL_FOLIAGE_MAP_DIM);

    uint64 changed = 0;
    uint8 patch_flags[BLOCK_PATCHES][VOXEL_FOLIAGE_MAP_PATCHES] = {};

    for (int32 z = 0; z < VOXEL_FOLIAGE_MAP_BLOCK; ++z) {
        uint32* const texels = foliage->texels + (size_t) (tz0 + z) * VOXEL_FOLIAGE_MAP_DIM;
        uint8* const row_flags = patch_flags[z / VOXEL_FOLIAGE_MAP_PATCH];

        const int32 sz = z0 + z - base_z;
        const bool row_inside = (uint32) sz < (uint32) surface->depth;

        for (int32 bx = 0; bx < VOXEL_FOLIAGE_MAP_BLOCKS; ++bx) {
            const int32 x0 = origin_x + bx * VOXEL_FOLIAGE_MAP_BLOCK;
            const int32 tx0 = voxel_mod(x0, VOXEL_FOLIAGE_MAP_DIM);
            const int32 sx0 = x0 - base_x;

            uint32* const row = texels + tx0;
            uint8* const flags = row_flags + tx0 / VOXEL_FOLIAGE_MAP_PATCH;
            bool row_changed = false;

            #if defined(__ARM_NEON) || defined(__SSE4_2__)
                // Blocks + surface are aligned to chunks -> a block that is only partly inside is an exception
                if (steps >= 4 && row_inside && sx0 >= 0 && sx0 + VOXEL_FOLIAGE_MAP_BLOCK <= surface->width) {
                    const size_t index = (size_t) sz * surface->width + sx0;
                    row_changed = voxel_foliage_map_row_update(
                        row,
                        surface->heights + index, surface->types + index,
                        surface->base_heights + index, surface->base_liquids + index,
                        flags,
                        steps
                    );
                    changed |= (uint64) row_changed << (tx0 / VOXEL_FOLIAGE_MAP_BLOCK);

                    continue;
                }
            #endif

            for (int32 x = 0; x < VOXEL_FOLIAGE_MAP_BLOCK; ++x) {
                uint32 value = 0;

                const int32 sx = sx0 + x;
                if (row_inside && (uint32) sx < (uint32) surface->width) {
                    const size_t index = (size_t) sz * surface->width + sx;
                    const int32 height = surface->heights[index];
                    const uint16 liquid = surface->base_liquids[index];

                    const uint32 kind = voxel_foliage_map_kind(
                        height, surface->types[index],
                        voxel_liquid_level(surface->base_heights[index], liquid)
                    );

                    value = (uint32) (height + 1) | (kind << 16);
                    flags[x / VOXEL_FOLIAGE_MAP_PATCH] |= (uint8) (kind != VOXEL_FOLIAGE_NONE);
                }

                row_changed |= row[x] != value;
                row[x] = value;
            }

            changed |= (uint64) row_changed << (tx0 / VOXEL_FOLIAGE_MAP_BLOCK);
        }
    }

    // The window covers every texel column once -> complete rows of patches
    memcpy(
        foliage->patches + (size_t) (tz0 / VOXEL_FOLIAGE_MAP_PATCH) * VOXEL_FOLIAGE_MAP_PATCHES,
        patch_flags,
        sizeof(patch_flags)
    );

    return changed;
}

/**
 * Moves the window with the camera + compares it with the surface after changes (update thread)
 *
 * The surface must not be moved/replaced during the call (no map open/window shift running).
 *
 * @param VoxelFoliageMap*              foliage     Foliage map
 * @param const VoxelTerrainSurface*    surface     Surface of the map window
 * @param int32                         window_x    Map window (chunks)
 * @param int32                         window_z    Map window (chunks)
 * @param int32                         cam_x       Absolute voxel x of the camera
 * @param int32                         cam_z       Absolute voxel z of the camera
 * @param int32                         steps       Runtime SIMD step size (VoxelStore::simd_steps)
 *
 * @return void
 */
inline
void voxel_foliage_map_update(
    VoxelFoliageMap* const __restrict foliage,
    const VoxelTerrainSurface* const __restrict surface,
    int32 window_x, int32 window_z,
    int32 cam_x, int32 cam_z,
    int32 steps
) NO_EXCEPT
{
    // The render thread didn't upload the last publish yet
    if (foliage->pending.load(memory_order_acquire)) {
        return;
    }

    if (!foliage->is_comparing) {
        const bool full = foliage->request_full.exchange(0) != 0;

        // The window only moves once the camera comes too close to its border
        int32 origin_x = foliage->origin_x;
        int32 origin_z = foliage->origin_z;

        if (!foliage->valid
            || cam_x - origin_x < VOXEL_FOLIAGE_MAP_MARGIN
            || origin_x + VOXEL_FOLIAGE_MAP_DIM - cam_x <= VOXEL_FOLIAGE_MAP_MARGIN
            || cam_z - origin_z < VOXEL_FOLIAGE_MAP_MARGIN
            || origin_z + VOXEL_FOLIAGE_MAP_DIM - cam_z <= VOXEL_FOLIAGE_MAP_MARGIN
        ) {
            origin_x = (voxel_floor_div(
                cam_x,
                VOXEL_FOLIAGE_MAP_BLOCK
            ) - VOXEL_FOLIAGE_MAP_BLOCKS / 2) * VOXEL_FOLIAGE_MAP_BLOCK;
            origin_z = (voxel_floor_div(
                cam_z,
                VOXEL_FOLIAGE_MAP_BLOCK
            ) - VOXEL_FOLIAGE_MAP_BLOCKS / 2) * VOXEL_FOLIAGE_MAP_BLOCK;
        }

        // Read before the comparison: changes during the comparison are caught by the next one
        const uint32 version = surface->version.load();

        const bool moved = !foliage->valid || origin_x != foliage->origin_x || origin_z != foliage->origin_z;
        if (!full && !moved
            && version == foliage->surface_version
            && window_x == foliage->window_x && window_z == foliage->window_z
        ) {
            return;
        }

        foliage->is_comparing = true;
        foliage->compare_row = 0;
        foliage->compare_x = origin_x;
        foliage->compare_z = origin_z;
        foliage->compare_full = full;
        foliage->compare_changed = moved;
        foliage->surface_version = version;
        foliage->window_x = window_x;
        foliage->window_z = window_z;
    }

    // Absolute voxel coordinate of the first surface column (the map window can move during the comparison)
    const int32 base_x = window_x * CHUNK_SIZE + surface->min_x;
    const int32 base_z = window_z * CHUNK_SIZE + surface->min_z;

    // The whole window is compared: the texels that wrapped around still contain the columns that left the window,
    // they differ and are marked dirty, identical ones don't have to be uploaded
    const int32 row_end = oms_min(
        foliage->compare_row + VOXEL_FOLIAGE_MAP_UPDATE_ROWS,
        (int32) VOXEL_FOLIAGE_MAP_BLOCKS
    );
    for (; foliage->compare_row < row_end; ++foliage->compare_row) {
        const int32 z0 = foliage->compare_z + foliage->compare_row * VOXEL_FOLIAGE_MAP_BLOCK;

        uint64 blocks = voxel_foliage_map_blocks_update(
            foliage,
            surface,
            base_x,
            base_z,
            foliage->compare_x,
            z0,
            steps
        );
        if (foliage->compare_full) {
            blocks = ~0ULL >> (64 - VOXEL_FOLIAGE_MAP_BLOCKS);
        }

        foliage->dirty[voxel_mod(z0, VOXEL_FOLIAGE_MAP_DIM) / VOXEL_FOLIAGE_MAP_BLOCK] |= blocks;
        foliage->compare_changed |= blocks != 0;
    }

    // The render thread keeps the previous window until everything is compared
    if (foliage->compare_row < VOXEL_FOLIAGE_MAP_BLOCKS) {
        return;
    }

    foliage->is_comparing = false;
    foliage->origin_x = foliage->compare_x;
    foliage->origin_z = foliage->compare_z;
    foliage->valid = true;

    // A new origin is published even without changed texels (the render thread maps the columns with it)
    if (foliage->compare_changed) {
        foliage->pending.store(1, memory_order_release);
    }
}

#endif
