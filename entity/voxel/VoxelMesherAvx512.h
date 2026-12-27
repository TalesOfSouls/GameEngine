/**
 * AVX512 path of the voxel mesher (VoxelMesher.h): two rows of 32 voxels at once
 *
 * Same results as the scalar functions, AVX512BW is required
 * (part of every AVX512 cpu except Xeon Phi, /arch:AVX512 and -march=x86-64-v4 enable it).
 * Part of VoxelMesher.h (included by it with __AVX512F__, uses its definitions), not a standalone header.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_MESHER_AVX512_H
#define COMS_ENTITY_VOXEL_VOXEL_MESHER_AVX512_H

#include <immintrin.h>

/**
 * Loads two rows (CHUNK_SIZE voxels each), row 0 = lower half
 *
 * @param const uint8*  row0    First row
 * @param const uint8*  row1    Second row
 *
 * @return __m512i
 */
FORCE_INLINE
__m512i voxel_mesh_rows_load(const uint8* const row0, const uint8* const row1) NO_EXCEPT
{
    return _mm512_inserti64x4(
        _mm512_castsi256_si512(_mm256_loadu_si256((const __m256i *) row0)),
        _mm256_loadu_si256((const __m256i *) row1), 1
    );
}

/**
 * Voxels of two rows that have a visible face towards their neighbors
 *
 * @param const VoxelMeshTables*    tables  Type tables
 * @param __m512i                   v       Voxels of the rows from voxel_mesh_rows_load()
 * @param __m512i                   n       Neighbor of every voxel of the rows
 *
 * @return uint64 Bit a = voxel a has a face (bits 0..31 = first row, 32..63 = second row)
 */
FORCE_INLINE
uint64 voxel_mesh_row_faces_64(const VoxelMeshTables* const tables, __m512i v, __m512i n) NO_EXCEPT
{
    const __mmask64 visible = _mm512_movepi8_mask(voxel_table_lookup_64(tables->visible, v));
    const __mmask64 occludes = _mm512_movepi8_mask(voxel_table_lookup_64(tables->occludes, n));

    // Visible && the neighbor neither hides the face nor has the same type (merged)
    return (uint64) (visible & ~occludes & _mm512_cmpneq_epi8_mask(v, n));
}

/**
 * Voxels of two rows that are solid for the surface
 *
 * @param const VoxelMeshTables*    tables  Type tables
 * @param __m512i                   v       Voxels of the rows from voxel_mesh_rows_load()
 *
 * @return uint64 Bit a = voxel a is solid (bits 0..31 = first row, 32..63 = second row)
 */
FORCE_INLINE
uint64 voxel_mesh_row_surface_64(const VoxelMeshTables* const tables, __m512i v) NO_EXCEPT
{
    return (uint64) _mm512_movepi8_mask(voxel_table_lookup_64(tables->surface, v));
}

#endif
