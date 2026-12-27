/**
 * SVE paths of the voxel store (VoxelStore.h): one vector (16 - 256 voxels, depends on the cpu) at once
 *
 * Same results as the scalar functions.
 * Part of VoxelStore.h (included by it with __ARM_FEATURE_SVE, uses its definitions), not a standalone header.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_STORE_SVE_H
#define COMS_ENTITY_VOXEL_VOXEL_STORE_SVE_H

/**
 * Looks up voxel types in a type table (VOXEL_TABLE_SIZE entries), larger ids return 0
 *
 * A vector can be too small for the whole table -> five parts. The inactive lanes of the loads + indices beyond the
 * vector return 0.
 *
 * @param const uint8*  table   Type table
 * @param svuint8_t     v       Voxel types
 *
 * @return svuint8_t
 */
FORCE_INLINE
svuint8_t voxel_table_lookup_sve(const uint8* const table, svuint8_t v) NO_EXCEPT
{
    const svbool_t all = svptrue_b8();
    const svbool_t part = svwhilelt_b8_s32(0, 16);
    const svuint8_t first = svtbl_u8(svld1_u8(part, table), v);
    const svuint8_t second = svtbl_u8(svld1_u8(part, table + 16), svsub_n_u8_x(all, v, 16));
    const svuint8_t third = svtbl_u8(svld1_u8(part, table + 32), svsub_n_u8_x(all, v, 32));
    const svuint8_t fourth = svtbl_u8(svld1_u8(part, table + 48), svsub_n_u8_x(all, v, 48));
    const svuint8_t fifth = svtbl_u8(svld1_u8(part, table + 64), svsub_n_u8_x(all, v, 64));

    return svorr_u8_x(all, svorr_u8_x(all, svorr_u8_x(all, first, second), svorr_u8_x(all, third, fourth)), fifth);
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
bool voxel_chunk_has_type_sve(const uint8* const __restrict voxels, const uint8* const __restrict table) NO_EXCEPT
{
    // Early out per 1 KiB (most chunks with such a voxel have it near other ones)
    for (int32 i = 0; i < VOXEL_CHUNK_VOXELS; i += 1024) {
        svuint8_t hit = svdup_n_u8(0);

        for (int32 k = 0; k < 1024; k += (int32) svcntb()) {
            const svbool_t pg = svwhilelt_b8_s32(k, 1024);

            // Inactive lanes of the load are voxel 0 -> merging keeps their hits of the other iterations
            hit = svorr_u8_m(pg, hit, voxel_table_lookup_sve(table, svld1_u8(pg, voxels + i + k)));
        }

        if (svptest_any(svptrue_b8(), svcmpne_n_u8(svptrue_b8(), hit, 0))) {
            return true;
        }
    }

    return false;
}

/**
 * Voxels of consecutive rows of a chunk generated from the surface, SVE version of voxel_surface_row()
 *
 * @param uint8*        out         Rows (count voxels)
 * @param const int8*   rel         Column tops relative to the chunk bottom (clamped)
 * @param const uint8*  top_types   Type of the top voxel per column
 * @param const uint8*  sub_types   Type of the 3 voxels below the top per column
 * @param int32         count       Number of columns (all rows)
 * @param int32         y           Local y of the rows
 *
 * @return void
 */
inline
void voxel_surface_rows_sve(
    uint8* const __restrict out,
    const int8* const __restrict rel,
    const uint8* const __restrict top_types,
    const uint8* const __restrict sub_types,
    int32 count, int32 y
) NO_EXCEPT
{
    for (int32 i = 0; i < count; i += (int32) svcntb()) {
        const svbool_t pg = svwhilelt_b8_s32(i, count);
        const svint8_t r = svld1_s8(pg, rel + i);

        // Depth = r - y: < 0 air, 0 top type, 1 - 3 sub type, >= 4 stone
        svuint8_t v = svdup_n_u8((uint8) VOXEL_STONE);
        v = svsel_u8(svcmplt_n_s8(pg, r, (int8) (y + 4)), svld1_u8(pg, sub_types + i), v);
        v = svsel_u8(svcmpeq_n_s8(pg, r, (int8) y), svld1_u8(pg, top_types + i), v);
        v = svsel_u8(svcmplt_n_s8(pg, r, (int8) y), svdup_n_u8((uint8) VOXEL_AIR), v);

        svst1_u8(pg, out + i, v);
    }
}

#endif
