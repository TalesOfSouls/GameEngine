/**
 * SSE path of the voxel mesher (VoxelMesher.h): one row of 32 voxels = two registers
 *
 * Same results as the scalar functions.
 * Part of VoxelMesher.h (included by it with __SSE4_2__, uses its definitions), not a standalone header.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_MESHER_SSE_H
#define COMS_ENTITY_VOXEL_VOXEL_MESHER_SSE_H

#include <immintrin.h>

/**
 * Voxels of a row that have a visible face towards their neighbors
 *
 * @param const VoxelMeshTables*    tables      Type tables
 * @param const uint8*              voxels      Row (CHUNK_SIZE voxels)
 * @param const uint8*              neighbors   Neighbor of every voxel of the row (CHUNK_SIZE voxels)
 *
 * @return uint32 Bit a = voxels[a] has a face
 */
FORCE_INLINE
uint32 voxel_mesh_row_faces_16(
    const VoxelMeshTables* const __restrict tables,
    const uint8* const __restrict voxels,
    const uint8* const __restrict neighbors
) NO_EXCEPT
{
    const __m128i v0 = _mm_loadu_si128((const __m128i *) voxels);
    const __m128i v1 = _mm_loadu_si128((const __m128i *) (voxels + 16));
    const __m128i n0 = _mm_loadu_si128((const __m128i *) neighbors);
    const __m128i n1 = _mm_loadu_si128((const __m128i *) (neighbors + 16));

    // Visible && the neighbor neither hides the face nor has the same type (merged)
    const __m128i hidden0 = _mm_or_si128(voxel_table_lookup_16(tables->occludes, n0), _mm_cmpeq_epi8(v0, n0));
    const __m128i hidden1 = _mm_or_si128(voxel_table_lookup_16(tables->occludes, n1), _mm_cmpeq_epi8(v1, n1));

    const uint32 lo = (uint32) _mm_movemask_epi8(_mm_andnot_si128(hidden0, voxel_table_lookup_16(tables->visible, v0)));
    const uint32 hi = (uint32) _mm_movemask_epi8(_mm_andnot_si128(hidden1, voxel_table_lookup_16(tables->visible, v1)));

    return lo | (hi << 16);
}

/**
 * Voxels of a row that are solid for the surface
 *
 * @param const VoxelMeshTables*    tables  Type tables
 * @param const uint8*              voxels  Row (CHUNK_SIZE voxels)
 *
 * @return uint32 Bit a = voxels[a] is solid
 */
FORCE_INLINE
uint32 voxel_mesh_row_surface_16(
    const VoxelMeshTables* const __restrict tables,
    const uint8* const __restrict voxels
) NO_EXCEPT
{
    const __m128i v0 = _mm_loadu_si128((const __m128i *) voxels);
    const __m128i v1 = _mm_loadu_si128((const __m128i *) (voxels + 16));

    const uint32 lo = (uint32) _mm_movemask_epi8(voxel_table_lookup_16(tables->surface, v0));
    const uint32 hi = (uint32) _mm_movemask_epi8(voxel_table_lookup_16(tables->surface, v1));

    return lo | (hi << 16);
}

#endif
