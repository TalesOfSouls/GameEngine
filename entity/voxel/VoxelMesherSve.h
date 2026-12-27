/**
 * SVE path of the voxel mesher (VoxelMesher.h): one row of 32 voxels at once with 256 bit vectors or larger
 *
 * Same results as the scalar functions, only used for vectors larger than NEON: with 128 bit vectors the
 * NEON path is faster (the bits of a predicate can only be read through the memory).
 * Part of VoxelMesher.h (included by it with __ARM_FEATURE_SVE, uses its definitions), not a standalone header.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_MESHER_SVE_H
#define COMS_ENTITY_VOXEL_VOXEL_MESHER_SVE_H

// Predicates have one bit per byte of the vector -> a stored predicate = the bit mask of a row
// Size: the largest predicate (2048 bit vectors -> 32 byte) stored behind the first part of a row
#define VOXEL_MESH_SVE_MASK_SIZE 64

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
uint32 voxel_mesh_row_faces_sve(
    const VoxelMeshTables* const __restrict tables,
    const uint8* const __restrict voxels,
    const uint8* const __restrict neighbors
) NO_EXCEPT
{
    alignas(16) uint8 mask[VOXEL_MESH_SVE_MASK_SIZE];

    for (int32 a = 0; a < CHUNK_SIZE; a += (int32) svcntb()) {
        const svbool_t pg = svwhilelt_b8_s32(a, CHUNK_SIZE);
        const svuint8_t v = svld1_u8(pg, voxels + a);
        const svuint8_t n = svld1_u8(pg, neighbors + a);

        // Visible && the neighbor neither hides the face nor has the same type (merged)
        svbool_t faces = svcmpne_n_u8(pg, voxel_table_lookup_sve(tables->visible, v), 0);
        faces = svcmpeq_n_u8(faces, voxel_table_lookup_sve(tables->occludes, n), 0);
        faces = svcmpne_u8(faces, v, n);

        *((svbool_t *) (mask + a / 8)) = faces;
    }

    uint32 bits;
    memcpy(&bits, mask, sizeof(bits));

    return bits;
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
uint32 voxel_mesh_row_surface_sve(
    const VoxelMeshTables* const __restrict tables,
    const uint8* const __restrict voxels
) NO_EXCEPT
{
    alignas(16) uint8 mask[VOXEL_MESH_SVE_MASK_SIZE];

    for (int32 a = 0; a < CHUNK_SIZE; a += (int32) svcntb()) {
        const svbool_t pg = svwhilelt_b8_s32(a, CHUNK_SIZE);

        *((svbool_t *) (mask + a / 8)) = svcmpne_n_u8(
            pg,
            voxel_table_lookup_sve(tables->surface, svld1_u8(pg, voxels + a)),
            0
        );
    }

    uint32 bits;
    memcpy(&bits, mask, sizeof(bits));

    return bits;
}

#endif
