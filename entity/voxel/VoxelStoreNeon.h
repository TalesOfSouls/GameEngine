/**
 * NEON paths of the voxel store (VoxelStore.h): 16 voxels at once
 *
 * Same results as the scalar functions.
 * Part of VoxelStore.h (included by it with __ARM_NEON, uses its definitions), not a standalone header.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_STORE_NEON_H
#define COMS_ENTITY_VOXEL_VOXEL_STORE_NEON_H

/**
 * Looks up voxel types in a type table (VOXEL_TABLE_SIZE entries), larger ids return 0
 *
 * @param const uint8*  table   Type table
 * @param uint8x16_t    v       Voxel types
 *
 * @return uint8x16_t
 */
FORCE_INLINE
uint8x16_t voxel_table_lookup_neon(const uint8* const table, uint8x16_t v) NO_EXCEPT
{
    const uint8x16x4_t lut = { { vld1q_u8(table), vld1q_u8(table + 16), vld1q_u8(table + 32), vld1q_u8(table + 48) } };

    // Types outside of a lookup return 0, the difference of the small types wraps around to more than 15
    return vorrq_u8(vqtbl4q_u8(lut, v), vqtbl1q_u8(vld1q_u8(table + 64), vsubq_u8(v, vdupq_n_u8(64))));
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
bool voxel_chunk_has_type_neon(const uint8* const __restrict voxels, const uint8* const __restrict table) NO_EXCEPT
{
    // Early out per 1 KiB (most chunks with such a voxel have it near other ones)
    for (int32 i = 0; i < VOXEL_CHUNK_VOXELS; i += 1024) {
        uint8x16_t hit = vdupq_n_u8(0);

        for (int32 k = 0; k < 1024; k += 16) {
            hit = vorrq_u8(hit, voxel_table_lookup_neon(table, vld1q_u8(voxels + i + k)));
        }

        if (vmaxvq_u8(hit)) {
            return true;
        }
    }

    return false;
}

/**
 * Voxels of a row of a chunk generated from the surface, NEON version of voxel_surface_row()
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
void voxel_surface_row_neon(
    uint8* const __restrict out,
    const int8* const __restrict rel,
    const uint8* const __restrict top_types,
    const uint8* const __restrict sub_types,
    int32 y
) NO_EXCEPT
{
    static_assert(CHUNK_SIZE % 16 == 0, "The rows must be a multiple of 16 voxels");

    const int8x16_t vy = vdupq_n_s8((int8) y);
    const int8x16_t vy4 = vdupq_n_s8((int8) (y + 4));

    for (int32 x = 0; x < CHUNK_SIZE; x += 16) {
        const int8x16_t r = vld1q_s8(rel + x);

        // Depth = r - y: < 0 air, 0 top type, 1 - 3 sub type, >= 4 stone
        uint8x16_t v = vdupq_n_u8((uint8) VOXEL_STONE);
        v = vbslq_u8(vcltq_s8(r, vy4), vld1q_u8(sub_types + x), v);
        v = vbslq_u8(vceqq_s8(r, vy), vld1q_u8(top_types + x), v);
        v = vbslq_u8(vcltq_s8(r, vy), vdupq_n_u8((uint8) VOXEL_AIR), v);

        vst1q_u8(out + x, v);
    }
}

#endif
