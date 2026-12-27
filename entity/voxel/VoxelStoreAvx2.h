/**
 * AVX2 paths of the voxel store (VoxelStore.h): 32 voxels at once
 *
 * Same results as the scalar functions with the same name without the 32 suffix.
 * Part of VoxelStore.h (included by it with __AVX2__, uses its definitions), not a standalone header.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_STORE_AVX2_H
#define COMS_ENTITY_VOXEL_VOXEL_STORE_AVX2_H

#include <immintrin.h>

/**
 * Looks up voxel types in a type table (VOXEL_TABLE_SIZE entries), larger ids return 0
 *
 * The byte shuffle returns 0 for indices with the high bit: the saturated sum sets it for all types >= 16.
 * The other parts of the table use their types as 0 - 15 (xor with the first type of the part).
 *
 * @param const uint8*  table   Type table
 * @param __m256i       v       Voxel types
 *
 * @return __m256i
 */
FORCE_INLINE
__m256i voxel_table_lookup_32(const uint8* const table, __m256i v) NO_EXCEPT
{
    const __m256i high = _mm256_set1_epi8(0x70);
    const __m256i first = _mm256_shuffle_epi8(
        _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i *) table)),
        _mm256_adds_epu8(v, high)
    );
    const __m256i second = _mm256_shuffle_epi8(
        _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i *) (table + 16))),
        _mm256_adds_epu8(_mm256_xor_si256(v, _mm256_set1_epi8(16)), high)
    );
    const __m256i third = _mm256_shuffle_epi8(
        _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i *) (table + 32))),
        _mm256_adds_epu8(_mm256_xor_si256(v, _mm256_set1_epi8(32)), high)
    );
    const __m256i fourth = _mm256_shuffle_epi8(
        _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i *) (table + 48))),
        _mm256_adds_epu8(_mm256_xor_si256(v, _mm256_set1_epi8(48)), high)
    );
    const __m256i fifth = _mm256_shuffle_epi8(
        _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i *) (table + 64))),
        _mm256_adds_epu8(_mm256_xor_si256(v, _mm256_set1_epi8(64)), high)
    );

    return _mm256_or_si256(_mm256_or_si256(_mm256_or_si256(first, second), _mm256_or_si256(third, fourth)), fifth);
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
bool voxel_chunk_has_type_32(const uint8* const __restrict voxels, const uint8* const __restrict table) NO_EXCEPT
{
    // Early out per 1 KiB (most chunks with such a voxel have it near other ones)
    for (int32 i = 0; i < VOXEL_CHUNK_VOXELS; i += 1024) {
        __m256i hit = _mm256_setzero_si256();

        for (int32 k = 0; k < 1024; k += 32) {
            const __m256i v = _mm256_loadu_si256((const __m256i *) (voxels + i + k));
            hit = _mm256_or_si256(hit, voxel_table_lookup_32(table, v));
        }

        if (!_mm256_testz_si256(hit, hit)) {
            return true;
        }
    }

    return false;
}

/**
 * Voxels of a row of a chunk generated from the surface, AVX2 version of voxel_surface_row()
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
void voxel_surface_row_32(
    uint8* const __restrict out,
    const int8* const __restrict rel,
    const uint8* const __restrict top_types,
    const uint8* const __restrict sub_types,
    int32 y
) NO_EXCEPT
{
    const __m256i r = _mm256_loadu_si256((const __m256i *) rel);
    const __m256i vy = _mm256_set1_epi8((char) y);

    // Depth = r - y: < 0 air, 0 top type, 1 - 3 sub type, >= 4 stone
    const __m256i air = _mm256_cmpgt_epi8(vy, r);
    const __m256i top = _mm256_cmpeq_epi8(r, vy);
    const __m256i sub = _mm256_cmpgt_epi8(_mm256_add_epi8(vy, _mm256_set1_epi8(4)), r);

    __m256i v = _mm256_set1_epi8((char) VOXEL_STONE);
    v = _mm256_blendv_epi8(v, _mm256_loadu_si256((const __m256i *) sub_types), sub);
    v = _mm256_blendv_epi8(v, _mm256_loadu_si256((const __m256i *) top_types), top);
    v = _mm256_blendv_epi8(v, _mm256_set1_epi8((char) VOXEL_AIR), air);

    _mm256_storeu_si256((__m256i *) out, v);
}

#endif
