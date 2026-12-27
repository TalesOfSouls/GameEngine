/**
 * AVX2 path of the voxel mesher (VoxelMesher.h): one row of 32 voxels at once
 *
 * Same results as the scalar functions with the same name without the 32 suffix.
 * Part of VoxelMesher.h (included by it with __AVX2__, uses its definitions), not a standalone header.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_MESHER_AVX2_H
#define COMS_ENTITY_VOXEL_VOXEL_MESHER_AVX2_H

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
uint32 voxel_mesh_row_faces_32(
    const VoxelMeshTables* const __restrict tables,
    const uint8* const __restrict voxels,
    const uint8* const __restrict neighbors
) NO_EXCEPT
{
    const __m256i v = _mm256_loadu_si256((const __m256i *) voxels);
    const __m256i n = _mm256_loadu_si256((const __m256i *) neighbors);

    const __m256i visible = voxel_table_lookup_32(tables->visible, v);
    const __m256i occludes = voxel_table_lookup_32(tables->occludes, n);

    // Visible && the neighbor neither hides the face nor has the same type (merged)
    const __m256i hidden = _mm256_or_si256(occludes, _mm256_cmpeq_epi8(v, n));

    return (uint32) _mm256_movemask_epi8(_mm256_andnot_si256(hidden, visible));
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
uint32 voxel_mesh_row_surface_32(
    const VoxelMeshTables* const __restrict tables,
    const uint8* const __restrict voxels
) NO_EXCEPT
{
    const __m256i v = _mm256_loadu_si256((const __m256i *) voxels);

    return (uint32) _mm256_movemask_epi8(voxel_table_lookup_32(tables->surface, v));
}

#endif
