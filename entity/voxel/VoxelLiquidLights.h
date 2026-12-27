/**
 * Lights of the glowing liquids (VoxelLiquidInfo::glow) around the camera, they light up the scenery next to the liquid
 *
 * The visible surface is divided into cells, every cell with a glowing liquid is one soft light above its surface.
 * The lights have no shadows. Everything behind the surface of the cell stays dark, otherwise a lake would light up
 * the caves below it.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_LIQUID_LIGHTS_H
#define COMS_ENTITY_VOXEL_VOXEL_LIQUID_LIGHTS_H

#include "../../stdlib/Stdlib.h"
#include "VoxelWorld.h"
#include "VoxelStore.h"
#include "VoxelTerrainSurface.h"
#include "VoxelLiquid.h"

// Size of a cell [voxels], a chunk consists of whole cells
#define VOXEL_LIQUID_LIGHT_CELL 8
#define VOXEL_LIQUID_LIGHT_CHUNK_CELLS (CHUNK_SIZE / VOXEL_LIQUID_LIGHT_CELL)

// Distance of the light to the surface [m]
#define VOXEL_LIQUID_LIGHT_HEIGHT 1.0f

// Cells whose faces point into opposite directions (e.g. a thin waterfall) light up all sides
#define VOXEL_LIQUID_LIGHT_DIRECTION_MIN 0.35f

// Surface of a cell while its faces are collected
struct VoxelLiquidLightCell {
    int32 kind;
    int32 faces;

    // Sum of the face centers + directions
    v3_f32 center;
    v3_f32 normal;

    // Bounds of the faces
    v3_f32 min;
    v3_f32 max;
};

/**
 * Does a liquid light up its surroundings
 *
 * @param int32 kind VoxelLiquidKind
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_liquid_is_glowing(int32 kind) NO_EXCEPT
{
    return VOXEL_LIQUIDS[kind].glow != 0;
}

/**
 * Adds faces with the same direction to a cell
 *
 * @param VoxelLiquidLightCell* cell    Cell
 * @param v3_f32                center  Center of the faces [m]
 * @param v3_f32                half    Half size of the faces [m]
 * @param v3_f32                normal  Direction of the faces
 * @param int32                 count   Number of faces
 *
 * @return void
 */
inline
void voxel_liquid_light_cell_add(
    VoxelLiquidLightCell* const cell, v3_f32 center, v3_f32 half, v3_f32 normal, int32 count
) NO_EXCEPT
{
    for (int32 i = 0; i < 3; ++i) {
        const f32 lo = center.vec[i] - half.vec[i];
        const f32 hi = center.vec[i] + half.vec[i];
        cell->min.vec[i] = cell->faces ? oms_min(cell->min.vec[i], lo) : lo;
        cell->max.vec[i] = cell->faces ? oms_max(cell->max.vec[i], hi) : hi;
        cell->center.vec[i] += center.vec[i] * (f32) count;
        cell->normal.vec[i] += normal.vec[i] * (f32) count;
    }

    cell->faces += count;
}

/**
 * Creates the light of a cell
 *
 * @param const VoxelLiquidLightCell*   cell    Cell with at least one face
 * @param VoxelLiquidLight*             light   Output
 *
 * @return void
 */
inline
void voxel_liquid_light_create(
    const VoxelLiquidLightCell* const __restrict cell, VoxelLiquidLight* const __restrict light
) NO_EXCEPT
{
    const f32 inv = 1.0f / (f32) cell->faces;
    const f32 length = sqrtf(
        cell->normal.x * cell->normal.x + cell->normal.y * cell->normal.y + cell->normal.z * cell->normal.z
    );

    light->kind = (uint32) cell->kind;

    // The square root keeps single voxels visible
    light->strength = sqrtf(oms_min(
        (f32) cell->faces / (f32) (VOXEL_LIQUID_LIGHT_CELL * VOXEL_LIQUID_LIGHT_CELL),
        1.0f
    ));

    const bool has_direction = length * inv >= VOXEL_LIQUID_LIGHT_DIRECTION_MIN;
    f32 behind = 0.0f;
    for (int32 i = 0; i < 3; ++i) {
        const f32 n = has_direction ? cell->normal.vec[i] / length : 0.0f;
        light->plane[i] = n;
        light->position[i] = cell->center.vec[i] * inv + n * VOXEL_LIQUID_LIGHT_HEIGHT;

        // Corner of the bounds that is the farthest one behind the surface
        behind += n * (n > 0.0f ? cell->min.vec[i] : cell->max.vec[i]);
    }

    // Brightness 1 in front of the surface, 0 at 1 m behind it
    light->plane[3] = 1.0f - behind;
}

/**
 * Collects the lights of the liquid voxels
 *
 * @param const VoxelLiquidFace*    faces       Visible faces (voxel_liquid_faces_find, the faces of a chunk follow each other)
 * @param int32                     face_count  Number of faces
 * @param VoxelLiquidLight*         lights      Output
 * @param int32                     max         Size of the output
 *
 * @return int32 Number of lights
 */
inline
int32 voxel_liquid_lights_find(
    const VoxelLiquidFace* const __restrict faces, int32 face_count,
    VoxelLiquidLight* const __restrict lights, int32 max
) NO_EXCEPT
{
    CONSTEXPR int32 CELLS = VOXEL_LIQUID_LIGHT_CHUNK_CELLS * VOXEL_LIQUID_LIGHT_CHUNK_CELLS
        * VOXEL_LIQUID_LIGHT_CHUNK_CELLS;

    // Different liquids can be in the same cell
    VoxelLiquidLightCell cells[CELLS * VOXEL_LIQUID_GLOW_COUNT] = {};
    v3_int32 chunk = {};
    bool has_cells = false;
    int32 count = 0;

    for (int32 i = 0; i <= face_count; ++i) {
        const VoxelLiquidFace* const face = i < face_count ? &faces[i] : NULL;
        const int32 kind = face
            ? (int32) ((face->data >> VOXEL_LIQUID_FACE_KIND_SHIFT) & VOXEL_LIQUID_FACE_KIND_MASK)
            : VOXEL_LIQUID_NONE;
        const int32 direction = face ? (int32) (face->data & 7) : 0;

        // Faces towards the ground don't light up anything that is visible
        if (face && (!voxel_liquid_is_glowing(kind) || direction == 3)) {
            continue;
        }

        const v3_int32 face_chunk = face
            ? voxel_chunk_of(face->voxel.x, face->voxel.y, face->voxel.z)
            : v3_int32{};

        if (has_cells
            && (!face || face_chunk.x != chunk.x || face_chunk.y != chunk.y || face_chunk.z != chunk.z)
        ) {
            for (int32 j = 0; j < (int32) ARRAY_COUNT(cells) && count < max; ++j) {
                if (cells[j].faces) {
                    voxel_liquid_light_create(&cells[j], &lights[count++]);
                }
            }

            memset(cells, 0, sizeof(cells));
            has_cells = false;
        }

        if (!face || count >= max) {
            break;
        }
        chunk = face_chunk;
        has_cells = true;

        const int32 axis = direction >> 1;
        const int32 row = axis == 0 ? 2 : 0;
        const f32 sign = direction & 1 ? -1.0f : 1.0f;
        v3_f32 normal = {};
        normal.vec[axis] = sign;

        // The row is split at the borders of the cells
        int32 length = (int32) ((face->data >> VOXEL_LIQUID_FACE_LENGTH_SHIFT) & 31) + 1;
        v3_int32 voxel = face->voxel;
        while (length > 0) {
            const int32 part = oms_min(
                length,
                VOXEL_LIQUID_LIGHT_CELL - (voxel.vec[row] & (VOXEL_LIQUID_LIGHT_CELL - 1))
            );

            v3_f32 center;
            v3_f32 half;
            for (int32 j = 0; j < 3; ++j) {
                center.vec[j] = (f32) voxel.vec[j] * VOXEL_WORLD_SIZE;
                half.vec[j] = 0.5f * VOXEL_WORLD_SIZE;
            }
            center.vec[row] += 0.5f * (f32) (part - 1) * VOXEL_WORLD_SIZE;
            half.vec[row] *= (f32) part;
            center.vec[axis] += sign * 0.5f * VOXEL_WORLD_SIZE;
            half.vec[axis] = 0.0f;

            const int32 x = (voxel.x & (CHUNK_SIZE - 1)) / VOXEL_LIQUID_LIGHT_CELL;
            const int32 y = (voxel.y & (CHUNK_SIZE - 1)) / VOXEL_LIQUID_LIGHT_CELL;
            const int32 z = (voxel.z & (CHUNK_SIZE - 1)) / VOXEL_LIQUID_LIGHT_CELL;
            const int32 index = (y * VOXEL_LIQUID_LIGHT_CHUNK_CELLS + z) * VOXEL_LIQUID_LIGHT_CHUNK_CELLS + x;

            VoxelLiquidLightCell* const cell = &cells[index + (VOXEL_LIQUIDS[kind].glow - 1) * CELLS];
            cell->kind = kind;
            voxel_liquid_light_cell_add(cell, center, half, normal, part);

            voxel.vec[row] += part;
            length -= part;
        }
    }

    return count;
}

/**
 * Collects the lights of the liquid layer (lava lakes of the generator) around a chunk, from the center outwards
 *
 * Only the shores have lights, there is nothing to light up in the middle of a lava lake.
 *
 * @param const VoxelTerrainSurface*    surface Surface
 * @param v3_int32                      chunk   Center
 * @param VoxelLiquidLight*             lights  Output
 * @param int32                         max     Size of the output
 *
 * @return int32 Number of lights
 */
inline
int32 voxel_liquid_layer_lights_find(
    const VoxelTerrainSurface* const __restrict surface, v3_int32 chunk,
    VoxelLiquidLight* const __restrict lights, int32 max
) NO_EXCEPT
{
    CONSTEXPR int32 STEP = 2;
    CONSTEXPR int32 RADIUS = VOXEL_CACHE_RADIUS * VOXEL_LIQUID_LIGHT_CHUNK_CELLS;
    int32 count = 0;

    for (int32 ring = 0; ring <= RADIUS; ++ring)
    for (int32 dz = -ring; dz <= ring; ++dz)
    for (int32 dx = -ring; dx <= ring; dx += OMS_ABS_I32(dz) == ring ? 1 : 2 * ring) {
        const int32 cell_x = chunk.x * CHUNK_SIZE + CHUNK_SIZE / 2 + dx * VOXEL_LIQUID_LIGHT_CELL;
        const int32 cell_z = chunk.z * CHUNK_SIZE + CHUNK_SIZE / 2 + dz * VOXEL_LIQUID_LIGHT_CELL;

        VoxelLiquidLightCell cell = {};
        bool is_shore = false;

        // Including the columns next to the cell
        for (int32 z = -STEP; z < VOXEL_LIQUID_LIGHT_CELL + STEP; z += STEP)
        for (int32 x = -STEP; x < VOXEL_LIQUID_LIGHT_CELL + STEP; x += STEP) {
            int32 kind;
            const int32 level = voxel_terrain_surface_liquid(surface, cell_x + x, cell_z + z, &kind);
            if (!voxel_liquid_is_glowing(kind)
                || voxel_terrain_surface_height(surface, cell_x + x, cell_z + z) >= level
            ) {
                is_shore = true;
                continue;
            }

            if (x < 0 || z < 0 || x >= VOXEL_LIQUID_LIGHT_CELL || z >= VOXEL_LIQUID_LIGHT_CELL) {
                continue;
            }

            cell.kind = kind;
            const f32 half = 0.5f * (f32) STEP * VOXEL_WORLD_SIZE;
            voxel_liquid_light_cell_add(
                &cell,
                {
                    (f32) (cell_x + x) * VOXEL_WORLD_SIZE + half - 0.5f * VOXEL_WORLD_SIZE,
                    ((f32) level - 0.5f) * VOXEL_WORLD_SIZE,
                    (f32) (cell_z + z) * VOXEL_WORLD_SIZE + half - 0.5f * VOXEL_WORLD_SIZE
                },
                { half, 0.0f, half }, { 0.0f, 1.0f, 0.0f }, STEP * STEP
            );
        }

        if (!cell.faces || !is_shore) {
            continue;
        }

        if (count >= max) {
            return count;
        }
        voxel_liquid_light_create(&cell, &lights[count++]);
    }

    return count;
}

#endif
