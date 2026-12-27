/**
 * SSE paths of the voxel store (VoxelStore.h): 16 voxels at once
 *
 * Same results as the scalar functions.
 * Part of VoxelStore.h (included by it with __SSE4_2__, uses its definitions), not a standalone header.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_STORE_SSE_H
#define COMS_ENTITY_VOXEL_VOXEL_STORE_SSE_H

#include <immintrin.h>

/**
 * Looks up voxel types in a type table (VOXEL_TABLE_SIZE entries), larger ids return 0
 *
 * The byte shuffle returns 0 for indices with the high bit: the saturated sum sets it for all types >= 16.
 * The other parts of the table use their types as 0 - 15 (xor with the first type of the part).
 *
 * @param const uint8*  table   Type table
 * @param __m128i       v       Voxel types
 *
 * @return __m128i
 */
FORCE_INLINE
__m128i voxel_table_lookup_16(const uint8* const table, __m128i v) NO_EXCEPT
{
    const __m128i high = _mm_set1_epi8(0x70);
    const __m128i first = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i *) table), _mm_adds_epu8(v, high));
    const __m128i second = _mm_shuffle_epi8(
        _mm_loadu_si128((const __m128i *) (table + 16)),
        _mm_adds_epu8(_mm_xor_si128(v, _mm_set1_epi8(16)), high)
    );
    const __m128i third = _mm_shuffle_epi8(
        _mm_loadu_si128((const __m128i *) (table + 32)),
        _mm_adds_epu8(_mm_xor_si128(v, _mm_set1_epi8(32)), high)
    );
    const __m128i fourth = _mm_shuffle_epi8(
        _mm_loadu_si128((const __m128i *) (table + 48)),
        _mm_adds_epu8(_mm_xor_si128(v, _mm_set1_epi8(48)), high)
    );
    const __m128i fifth = _mm_shuffle_epi8(
        _mm_loadu_si128((const __m128i *) (table + 64)),
        _mm_adds_epu8(_mm_xor_si128(v, _mm_set1_epi8(64)), high)
    );

    return _mm_or_si128(_mm_or_si128(_mm_or_si128(first, second), _mm_or_si128(third, fourth)), fifth);
}

/**
 * Checks if a chunk contains a voxel type of a type table
 *
 * @param const uint8* voxels Chunk voxels (VOXEL_CHUNK_VOXELS)
 * @param const uint8* table  0xFF per type that is searched, VOXEL_TABLE_SIZE entries
 *
 * @return bool
 */
inline
bool voxel_chunk_has_type_16(const uint8* const __restrict voxels, const uint8* const __restrict table) NO_EXCEPT
{
    // Early out per 1 KiB (most chunks with such a voxel have it near other ones)
    for (int32 i = 0; i < VOXEL_CHUNK_VOXELS; i += 1024) {
        __m128i hit = _mm_setzero_si128();

        for (int32 k = 0; k < 1024; k += 16) {
            const __m128i v = _mm_loadu_si128((const __m128i *) (voxels + i + k));
            hit = _mm_or_si128(hit, voxel_table_lookup_16(table, v));
        }

        if (!_mm_testz_si128(hit, hit)) {
            return true;
        }
    }

    return false;
}

/**
 * Voxels of a row of a chunk generated from the surface, SSE version of voxel_surface_row()
 *
 * @param uint8*        out         Row (CHUNK_SIZE voxels)
 * @param const int8*   rel         Column tops relative to the chunk bottom (clamped)
 * @param const uint8*  top_types   Type of the top voxel per column
 * @param const uint8*  sub_types   Type of the 3 voxels below the top per column
 * @param int32         y           Local y of the row
 *
 * @return void
 */
FORCE_INLINE
void voxel_surface_row_16(
    uint8* const __restrict out,
    const int8* const __restrict rel,
    const uint8* const __restrict top_types,
    const uint8* const __restrict sub_types,
    int32 y
) NO_EXCEPT
{
    static_assert(CHUNK_SIZE % 16 == 0, "The rows must be a multiple of 16 voxels");

    const __m128i vy = _mm_set1_epi8((char) y);
    const __m128i vy4 = _mm_set1_epi8((char) (y + 4));

    for (int32 x = 0; x < CHUNK_SIZE; x += 16) {
        const __m128i r = _mm_loadu_si128((const __m128i *) (rel + x));

        // Depth = r - y: < 0 air, 0 top type, 1 - 3 sub type, >= 4 stone
        const __m128i air = _mm_cmpgt_epi8(vy, r);
        const __m128i top = _mm_cmpeq_epi8(r, vy);
        const __m128i sub = _mm_cmpgt_epi8(vy4, r);

        __m128i v = _mm_set1_epi8((char) VOXEL_STONE);
        v = _mm_blendv_epi8(v, _mm_loadu_si128((const __m128i *) (sub_types + x)), sub);
        v = _mm_blendv_epi8(v, _mm_loadu_si128((const __m128i *) (top_types + x)), top);
        v = _mm_blendv_epi8(v, _mm_set1_epi8((char) VOXEL_AIR), air);

        _mm_storeu_si128((__m128i *) (out + x), v);
    }
}

#endif
