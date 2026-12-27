/**
 * AVX512 paths of the voxel store (VoxelStore.h): 64 voxels at once
 *
 * Same results as the scalar functions. The byte compares/shuffles are AVX512BW
 * (part of every AVX512 cpu except Xeon Phi, /arch:AVX512 and -march=x86-64-v4 enable it).
 * Part of VoxelStore.h (included by it with __AVX512F__, uses its definitions), not a standalone header.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_STORE_AVX512_H
#define COMS_ENTITY_VOXEL_VOXEL_STORE_AVX512_H

#include <immintrin.h>

/**
 * Looks up voxel types in a type table (VOXEL_TABLE_SIZE entries), larger ids return 0
 *
 * The byte shuffle returns 0 for indices with the high bit: the saturated sum sets it for all types >= 16.
 * The other parts of the table use their types as 0 - 15 (xor with the first type of the part).
 *
 * @param const uint8*  table   Type table
 * @param __m512i       v       Voxel types
 *
 * @return __m512i
 */
FORCE_INLINE
__m512i voxel_table_lookup_64(const uint8* const table, __m512i v) NO_EXCEPT
{
    const __m512i high = _mm512_set1_epi8(0x70);
    const __m512i first = _mm512_shuffle_epi8(
        _mm512_broadcast_i32x4(_mm_loadu_si128((const __m128i *) table)),
        _mm512_adds_epu8(v, high)
    );
    const __m512i second = _mm512_shuffle_epi8(
        _mm512_broadcast_i32x4(_mm_loadu_si128((const __m128i *) (table + 16))),
        _mm512_adds_epu8(_mm512_xor_si512(v, _mm512_set1_epi8(16)), high)
    );
    const __m512i third = _mm512_shuffle_epi8(
        _mm512_broadcast_i32x4(_mm_loadu_si128((const __m128i *) (table + 32))),
        _mm512_adds_epu8(_mm512_xor_si512(v, _mm512_set1_epi8(32)), high)
    );
    const __m512i fourth = _mm512_shuffle_epi8(
        _mm512_broadcast_i32x4(_mm_loadu_si128((const __m128i *) (table + 48))),
        _mm512_adds_epu8(_mm512_xor_si512(v, _mm512_set1_epi8(48)), high)
    );
    const __m512i fifth = _mm512_shuffle_epi8(
        _mm512_broadcast_i32x4(_mm_loadu_si128((const __m128i *) (table + 64))),
        _mm512_adds_epu8(_mm512_xor_si512(v, _mm512_set1_epi8(64)), high)
    );

    return _mm512_or_si512(_mm512_or_si512(_mm512_or_si512(first, second), _mm512_or_si512(third, fourth)), fifth);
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
bool voxel_chunk_has_type_64(const uint8* const __restrict voxels, const uint8* const __restrict table) NO_EXCEPT
{
    // Early out per 1 KiB (most chunks with such a voxel have it near other ones)
    for (int32 i = 0; i < VOXEL_CHUNK_VOXELS; i += 1024) {
        __mmask64 hit = 0;

        for (int32 k = 0; k < 1024; k += 64) {
            const __m512i v = _mm512_loadu_si512((const void *) (voxels + i + k));
            hit |= _mm512_movepi8_mask(voxel_table_lookup_64(table, v));
        }

        if (hit) {
            return true;
        }
    }

    return false;
}

/**
 * Voxels of two consecutive rows of a chunk generated from the surface, AVX512 version of voxel_surface_row()
 *
 * @param uint8*        out         Rows (2 * CHUNK_SIZE voxels)
 * @param const int8*   rel         Column tops relative to the chunk bottom (clamped)
 * @param const uint8*  top_types   Type of the top voxel per column
 * @param const uint8*  sub_types   Type of the 3 voxels below the top per column
 * @param int32         y           Local y of the rows
 *
 * @return void
 */
FORCE_INLINE
void voxel_surface_row_64(
    uint8* const __restrict out,
    const int8* const __restrict rel,
    const uint8* const __restrict top_types,
    const uint8* const __restrict sub_types,
    int32 y
) NO_EXCEPT
{
    const __m512i r = _mm512_loadu_si512((const void *) rel);
    const __m512i vy = _mm512_set1_epi8((char) y);

    // Depth = r - y: < 0 air, 0 top type, 1 - 3 sub type, >= 4 stone
    const __mmask64 air = _mm512_cmpgt_epi8_mask(vy, r);
    const __mmask64 top = _mm512_cmpeq_epi8_mask(r, vy);
    const __mmask64 sub = _mm512_cmpgt_epi8_mask(_mm512_add_epi8(vy, _mm512_set1_epi8(4)), r);

    __m512i v = _mm512_set1_epi8((char) VOXEL_STONE);
    v = _mm512_mask_blend_epi8(sub, v, _mm512_loadu_si512((const void *) sub_types));
    v = _mm512_mask_blend_epi8(top, v, _mm512_loadu_si512((const void *) top_types));
    v = _mm512_mask_blend_epi8(air, v, _mm512_set1_epi8((char) VOXEL_AIR));

    _mm512_storeu_si512((void *) out, v);
}

#endif
