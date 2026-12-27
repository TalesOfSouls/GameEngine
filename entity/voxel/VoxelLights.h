/**
 * Lights of the glowing material voxels (neon) around the camera
 *
 * Same cells as the lights of the glowing liquids (VoxelLiquidLights.h): every cell with a visible face of a glowing
 * voxel is one soft light in front of these faces.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_LIGHTS_H
#define COMS_ENTITY_VOXEL_VOXEL_LIGHTS_H

#include "../../stdlib/Stdlib.h"
#include "VoxelLiquidLights.h"
#include "VoxelMaterial.h"

/**
 * Collects the lights of the glowing voxels, the closest chunks first
 *
 * @param VoxelStore*       store   Voxels
 * @param VoxelLiquidLight* lights  Output, kind = VOXEL_LIQUID_KIND_COUNT + voxel type
 * @param int32             max     Size of the output
 *
 * @return int32 Number of lights
 */
inline
int32 voxel_lights_find(
    VoxelStore* const __restrict store,
    VoxelLiquidLight* const __restrict lights,
    int32 max
) NO_EXCEPT
{
    CONSTEXPR int32 CELLS = VOXEL_LIQUID_LIGHT_CHUNK_CELLS * VOXEL_LIQUID_LIGHT_CHUNK_CELLS
        * VOXEL_LIQUID_LIGHT_CHUNK_CELLS;
    int32 count = 0;

    for (int32 ring = 0; ring <= VOXEL_CACHE_RADIUS && store->material_chunks; ++ring)
    for (int32 dz = -ring; dz <= ring; ++dz)
    for (int32 dx = -ring; dx <= ring; ++dx) {
        if (oms_max(OMS_ABS_I32(dx), OMS_ABS_I32(dz)) != ring) {
            continue;
        }

        for (int32 dy = -VOXEL_CACHE_RADIUS_Y; dy <= VOXEL_CACHE_RADIUS_Y; ++dy) {
            const v3_int32 chunk = { store->center.x + dx, store->center.y + dy, store->center.z + dz };
            const VoxelSlot* const slot = voxel_store_chunk(store, chunk);
            if (!slot || !slot->has_materials) {
                continue;
            }

            VoxelLiquidLightCell cells[CELLS] = {};
            for (int32 i = 0; i < VOXEL_CHUNK_VOXELS; ++i) {
                const uint32 type = slot->voxels[i];
                if (!voxel_is_material(type) || voxel_material(type)->glow <= 0.0f) {
                    continue;
                }

                const v3_int32 local = {
                    i & VOXEL_CHUNK_MASK,
                    i >> (2 * VOXEL_CHUNK_SHIFT),
                    (i >> VOXEL_CHUNK_SHIFT) & VOXEL_CHUNK_MASK
                };
                const int32 index = ((local.y / VOXEL_LIQUID_LIGHT_CELL) * VOXEL_LIQUID_LIGHT_CHUNK_CELLS
                    + local.z / VOXEL_LIQUID_LIGHT_CELL) * VOXEL_LIQUID_LIGHT_CHUNK_CELLS + local.x / VOXEL_LIQUID_LIGHT_CELL;

                for (int32 face = 0; face < 6; ++face) {
                    const int32 axis = face >> 1;
                    const int32 sign = face & 1 ? -1 : 1;
                    v3_int32 voxel = {
                        chunk.x * CHUNK_SIZE + local.x, chunk.y * CHUNK_SIZE + local.y, chunk.z * CHUNK_SIZE + local.z
                    };
                    v3_f32 center;
                    v3_f32 half;
                    for (int32 j = 0; j < 3; ++j) {
                        center.vec[j] = (f32) voxel.vec[j] * VOXEL_WORLD_SIZE;
                        half.vec[j] = 0.5f * VOXEL_WORLD_SIZE;
                    }
                    center.vec[axis] += 0.5f * (f32) sign * VOXEL_WORLD_SIZE;
                    half.vec[axis] = 0.0f;

                    voxel.vec[axis] += sign;
                    const int32 neighbor = voxel_store_get(store, voxel.x, voxel.y, voxel.z);
                    if (neighbor < 0
                        || (uint32) neighbor == type
                        || (voxel_flags((uint32) neighbor) & VOXEL_FLAG_OCCLUDES)
                    ) {
                        continue;
                    }

                    v3_f32 normal = {};
                    normal.vec[axis] = (f32) sign;
                    cells[index].kind = VOXEL_LIQUID_KIND_COUNT + (int32) type;
                    voxel_liquid_light_cell_add(&cells[index], center, half, normal, 1);
                }
            }

            for (int32 i = 0; i < CELLS; ++i) {
                if (!cells[i].faces) {
                    continue;
                }

                if (count >= max) {
                    return count;
                }
                voxel_liquid_light_create(&cells[i], &lights[count++]);
            }
        }
    }

    return count;
}

#endif
