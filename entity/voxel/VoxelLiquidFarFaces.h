/**
 * Faces of the placed liquids in the distance (water, swamp water, lava, poison)
 *
 * The liquid voxels are only in memory around the camera (VoxelLiquidFaces.h). Everything farther away is built from the
 * highest liquid of every column of the map window (VoxelTerrainSurface::liquids): the surface + the sides down to the
 * ground or the liquid next to it (waterfalls).
 *
 * Equal faces of a chunk are merged into rectangles, a lake only has a few of them. The faces of the whole window are built
 * once per change of the liquids, the ones around the camera are filtered afterwards
 * -> moving the camera doesn't read the columns again
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_LIQUID_FAR_FACES_H
#define COMS_ENTITY_VOXEL_VOXEL_LIQUID_FAR_FACES_H

#include "../../stdlib/Stdlib.h"
#include "VoxelWorld.h"
#include "VoxelStore.h"
#include "VoxelTerrainSurface.h"
#include "VoxelLiquid.h"

/**
 * Depth of a liquid for its color, only a few different values so that more columns can be merged
 *
 * @param int32 depth Depth [voxels]
 *
 * @return int32
 */
FORCE_INLINE
int32 voxel_liquid_far_depth(int32 depth) NO_EXCEPT
{
    if (depth <= 3) {
        return depth <= 1 ? 1 : 2;
    }

    return depth <= 7 ? 5 : 10;
}

/**
 * Faces of the surfaces of a chunk
 *
 * @param const VoxelTerrainSurface*    surface Surface
 * @param int32                         x0      First voxel of the chunk
 * @param int32                         z0      First voxel of the chunk
 * @param VoxelLiquidFace*              faces   Output
 * @param int32                         max     Size of the output
 *
 * @return int32 Number of faces
 */
inline
int32 voxel_liquid_far_tops_find(
    const VoxelTerrainSurface* const __restrict surface,
    int32 x0, int32 z0,
    VoxelLiquidFace* const __restrict faces, int32 max
) NO_EXCEPT
{
    // Level + look of every column, 0 = no liquid. The liquid layer of the terrain (sea, lakes) covers the placed liquid
    uint32 cells[CHUNK_SIZE][CHUNK_SIZE];
    for (int32 z = 0; z < CHUNK_SIZE; ++z)
    for (int32 x = 0; x < CHUNK_SIZE; ++x) {
        const int32 index = voxel_terrain_surface_index(surface, x0 + x, z0 + z);
        int32 kind;
        const int32 level = voxel_terrain_surface_placed_liquid(surface, index, &kind);
        cells[z][x] = level > voxel_terrain_surface_liquid(surface, x0 + x, z0 + z)
            ? (uint32) level | ((uint32) kind << 16) | ((uint32) voxel_liquid_far_depth(level - 1 - surface->heights[index]) << 20)
            : 0;
    }

    int32 count = 0;
    for (int32 z = 0; z < CHUNK_SIZE; ++z)
    for (int32 x = 0; x < CHUNK_SIZE; ++x) {
        const uint32 cell = cells[z][x];
        if (!cell) {
            continue;
        }

        int32 width = 1;
        while (x + width < CHUNK_SIZE && cells[z][x + width] == cell) {
            ++width;
        }

        int32 depth = 1;
        for (bool is_equal = true; is_equal && z + depth < CHUNK_SIZE; depth += is_equal) {
            for (int32 i = 0; i < width; ++i) {
                is_equal &= cells[z + depth][x + i] == cell;
            }
        }

        for (int32 i = 0; i < depth; ++i) {
            memset(&cells[z + i][x], 0, sizeof(uint32) * width);
        }

        if (count >= max) {
            return count;
        }

        faces[count++] = {
            { x0 + x, (int32) (cell & 0xFFFF) - 1, z0 + z },
            2U
                | ((uint32) (width - 1) << VOXEL_LIQUID_FACE_LENGTH_SHIFT)
                | ((cell >> 20) << VOXEL_LIQUID_FACE_DEPTH_SHIFT)
                | (((cell >> 16) & 0xF) << VOXEL_LIQUID_FACE_KIND_SHIFT)
                | ((uint32) (depth - 1) << VOXEL_LIQUID_FACE_SIZE_SHIFT)
                | VOXEL_LIQUID_FACE_LOWERED | VOXEL_LIQUID_FACE_FAR
        };
    }

    return count;
}

/**
 * Faces of the sides of a chunk
 *
 * @param const VoxelTerrainSurface*    surface Surface
 * @param int32                         x0      First voxel of the chunk
 * @param int32                         z0      First voxel of the chunk
 * @param VoxelLiquidFace*              faces   Output
 * @param int32                         max     Size of the output
 *
 * @return int32 Number of faces
 */
inline
int32 voxel_liquid_far_sides_find(
    const VoxelTerrainSurface* const __restrict surface,
    int32 x0, int32 z0,
    VoxelLiquidFace* const __restrict faces, int32 max
) NO_EXCEPT
{
    // Same directions as VoxelLiquidFace, the rows of the faces towards x go along z
    static const int32 DIRECTIONS[4] = { 0, 1, 4, 5 };

    int32 count = 0;
    for (int32 d = 0; d < 4; ++d)
    for (int32 b = 0; b < CHUNK_SIZE; ++b) {
        const int32 face = DIRECTIONS[d];
        const bool is_x = face < 2;
        bool is_row = false;

        for (int32 a = 0; a < CHUNK_SIZE; ++a) {
            const int32 x = x0 + (is_x ? b : a);
            const int32 z = z0 + (is_x ? a : b);
            const int32 nx = x + (face == 0) - (face == 1);
            const int32 nz = z + (face == 4) - (face == 5);
            const int32 index = voxel_terrain_surface_index(surface, x, z);
            const int32 next = voxel_terrain_surface_index(surface, nx, nz);

            int32 kind;
            int32 next_kind;
            const int32 level = voxel_terrain_surface_placed_liquid(surface, index, &kind);
            if (!level || next < 0) {
                is_row = false;
                continue;
            }

            // The side ends at the ground or at the liquid next to it
            const int32 next_level = oms_max(
                voxel_terrain_surface_placed_liquid(surface, next, &next_kind),
                voxel_terrain_surface_liquid(surface, nx, nz)
            );
            const int32 ground = oms_max(surface->heights[index], surface->heights[next]) + 1;
            const int32 bottom = oms_max(oms_max(ground, next_level), level - VOXEL_LIQUID_FACE_SIZE_MAX);
            if (bottom >= level) {
                is_row = false;
                continue;
            }

            const uint32 data = (uint32) face
                | ((uint32) kind << VOXEL_LIQUID_FACE_KIND_SHIFT)
                | ((uint32) (level - bottom - 1) << VOXEL_LIQUID_FACE_SIZE_SHIFT)
                | (next_level >= ground ? VOXEL_LIQUID_FACE_EXTENDED : 0)
                | VOXEL_LIQUID_FACE_LOWERED | VOXEL_LIQUID_FACE_FAR;

            VoxelLiquidFace* const last = is_row ? &faces[count - 1] : NULL;
            if (last && last->voxel.y == bottom && (last->data & ~(31U << VOXEL_LIQUID_FACE_LENGTH_SHIFT)) == data) {
                last->data += 1U << VOXEL_LIQUID_FACE_LENGTH_SHIFT;
                continue;
            }

            if (count >= max) {
                return count;
            }
            faces[count++] = { { x, bottom, z }, data };
            is_row = true;
        }
    }

    return count;
}

/**
 * Faces of all placed liquids of the map window, the chunks are visited from the center of the window outwards
 * -> the farthest ones are missing if there are too many
 *
 * @param const VoxelTerrainSurface*    surface Surface
 * @param VoxelLiquidFace*              faces   Output, no face is larger than its chunk (sides: any height)
 * @param int32                         max     Size of the output
 *
 * @return int32 Number of faces
 */
inline
int32 voxel_liquid_far_faces_find(
    const VoxelTerrainSurface* const __restrict surface,
    VoxelLiquidFace* const __restrict faces, int32 max
) NO_EXCEPT
{
    const int32 chunks_x = surface->width / CHUNK_SIZE;
    const int32 chunks_z = surface->depth / CHUNK_SIZE;

    int32 count = 0;
    for (int32 ring = 0; ring <= oms_max(chunks_x, chunks_z) / 2; ++ring)
    for (int32 cz = oms_max(chunks_z / 2 - ring, 0); cz <= oms_min(chunks_z / 2 + ring, chunks_z - 1); ++cz) {
        // Only the border of the ring, the chunks inside of it are done
        const bool is_row = OMS_ABS_I32(cz - chunks_z / 2) == ring;
        for (int32 cx = chunks_x / 2 - ring; cx <= chunks_x / 2 + ring; cx += is_row || !ring ? 1 : 2 * ring) {
            if ((uint32) cx >= (uint32) chunks_x || !surface->liquid_columns[cz * chunks_x + cx]) {
                continue;
            }

            const int32 x0 = surface->min_x + cx * CHUNK_SIZE;
            const int32 z0 = surface->min_z + cz * CHUNK_SIZE;
            count += voxel_liquid_far_tops_find(surface, x0, z0, faces + count, max - count);
            count += voxel_liquid_far_sides_find(surface, x0, z0, faces + count, max - count);
        }
    }

    return count;
}

/**
 * Copies the faces that aren't covered by the faces of the voxel cache
 *
 * @param const VoxelLiquidFace*    faces   Faces (voxel_liquid_far_faces_find)
 * @param int32                     count   Number of faces
 * @param v3_int32                  center  Center chunk of the voxel cache
 * @param int32                     radius  Chunks around the center with own faces (voxel_liquid_faces_find), -1 = none
 * @param VoxelLiquidFace*          out     Output (at least count entries)
 *
 * @return int32 Number of copied faces
 */
inline
int32 voxel_liquid_far_faces_filter(
    const VoxelLiquidFace* const __restrict faces, int32 count,
    v3_int32 center, int32 radius,
    VoxelLiquidFace* const __restrict out
) NO_EXCEPT
{
    int32 out_count = 0;
    for (int32 i = 0; i < count; ++i) {
        // Voxel of the surface, also for the sides (the voxel of a side is at its lower end)
        const VoxelLiquidFace* const face = &faces[i];
        const bool is_top = (face->data & 7) == 2;
        const int32 size = (int32) ((face->data >> VOXEL_LIQUID_FACE_SIZE_SHIFT) & (VOXEL_LIQUID_FACE_SIZE_MAX - 1));
        const v3_int32 chunk = voxel_chunk_of(face->voxel.x, face->voxel.y + (is_top ? 0 : size), face->voxel.z);

        // Same box as the loops of voxel_liquid_faces_find
        const bool is_near = OMS_ABS_I32(chunk.x - center.x) <= radius
            && OMS_ABS_I32(chunk.z - center.z) <= radius
            && OMS_ABS_I32(chunk.y - center.y) <= VOXEL_CACHE_RADIUS_Y;

        out[out_count] = *face;
        out_count += !is_near;
    }

    return out_count;
}

#endif
