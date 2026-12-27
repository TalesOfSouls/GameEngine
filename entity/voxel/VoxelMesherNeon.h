/**
 * NEON path of the voxel mesher (VoxelMesher.h): one row of 32 voxels = two registers
 *
 * Same results as the scalar functions.
 * Part of VoxelMesher.h (included by it with __ARM_NEON, uses its definitions), not a standalone header.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_MESHER_NEON_H
#define COMS_ENTITY_VOXEL_VOXEL_MESHER_NEON_H

/**
 * Bit per byte of two byte masks (NEON has no movemask)
 *
 * Every byte keeps the bit of its position, three pairwise additions combine 8 bytes to one byte.
 *
 * @param uint8x16_t    lo  Mask of the bytes 0 - 15 (0xFF = set)
 * @param uint8x16_t    hi  Mask of the bytes 16 - 31
 *
 * @return uint32
 */
FORCE_INLINE
uint32 voxel_mesh_mask_neon(uint8x16_t lo, uint8x16_t hi) NO_EXCEPT
{
    static const uint8 BIT_VALUES[16] = { 1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128 };
    const uint8x16_t bits = vld1q_u8(BIT_VALUES);

    uint8x16_t sum = vpaddq_u8(vandq_u8(lo, bits), vandq_u8(hi, bits));
    sum = vpaddq_u8(sum, sum);
    sum = vpaddq_u8(sum, sum);

    return vgetq_lane_u32(vreinterpretq_u32_u8(sum), 0);
}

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
uint32 voxel_mesh_row_faces_neon(
    const VoxelMeshTables* const __restrict tables,
    const uint8* const __restrict voxels,
    const uint8* const __restrict neighbors
) NO_EXCEPT
{
    const uint8x16_t v0 = vld1q_u8(voxels);
    const uint8x16_t v1 = vld1q_u8(voxels + 16);
    const uint8x16_t n0 = vld1q_u8(neighbors);
    const uint8x16_t n1 = vld1q_u8(neighbors + 16);

    // Visible && the neighbor neither hides the face nor has the same type (merged)
    const uint8x16_t hidden0 = vorrq_u8(voxel_table_lookup_neon(tables->occludes, n0), vceqq_u8(v0, n0));
    const uint8x16_t hidden1 = vorrq_u8(voxel_table_lookup_neon(tables->occludes, n1), vceqq_u8(v1, n1));

    return voxel_mesh_mask_neon(
        vbicq_u8(voxel_table_lookup_neon(tables->visible, v0), hidden0),
        vbicq_u8(voxel_table_lookup_neon(tables->visible, v1), hidden1)
    );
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
uint32 voxel_mesh_row_surface_neon(
    const VoxelMeshTables* const __restrict tables,
    const uint8* const __restrict voxels
) NO_EXCEPT
{
    return voxel_mesh_mask_neon(
        voxel_table_lookup_neon(tables->surface, vld1q_u8(voxels)),
        voxel_table_lookup_neon(tables->surface, vld1q_u8(voxels + 16))
    );
}

#endif
