/**
 * Occupancy of the voxels around the camera: 1 bit per voxel, 1 = the voxel blocks light
 *
 * The light probes of the renderer check it if a wall is between them and a light (scene2_light_probes_opengl.h).
 * The update thread writes it (the voxels are only readable there), the render thread uploads the chunks that changed
 * (VoxelWorldNear::occupancy, triple buffer).
 *
 * The chunks are stored toroidally (chunk mod box size) -> a chunk stays at the same place while the box moves
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_OCCUPANCY_H
#define COMS_ENTITY_VOXEL_VOXEL_OCCUPANCY_H

#include "../../stdlib/Stdlib.h"
#include "VoxelWorld.h"
#include "VoxelStore.h"
#include "VoxelTypes.h"

// The box moves if the camera is farther away from its center [chunks]
// More than half a chunk, otherwise it moves back and forth if the camera is close to a border
#define VOXEL_OCCUPANCY_MOVE_DISTANCE 0.75f

/**
 * First chunk of the box for a camera position
 *
 * @param v3_int32  current     Current first chunk
 * @param bool      has_current false = there is no box yet
 * @param v3_f32    camera      Camera position [world units]
 *
 * @return v3_int32
 */
inline
v3_int32 voxel_occupancy_origin(v3_int32 current, bool has_current, v3_f32 camera) NO_EXCEPT
{
    const int32 half[3] = { VOXEL_OCCUPANCY_CHUNKS_X / 2, VOXEL_OCCUPANCY_CHUNKS_Y / 2, VOXEL_OCCUPANCY_CHUNKS_Z / 2 };

    v3_int32 origin = current;
    for (int32 i = 0; i < 3; ++i) {
        const f32 chunk = camera.vec[i] / (VOXEL_WORLD_SIZE * (f32) CHUNK_SIZE);
        if (!has_current || fabsf(chunk - (f32) (current.vec[i] + half[i])) > VOXEL_OCCUPANCY_MOVE_DISTANCE) {
            origin.vec[i] = (int32) floorf(chunk + 0.5f) - half[i];
        }
    }

    return origin;
}

/**
 * Bits of a chunk
 *
 * @param const uint8*  voxels  Voxels of the chunk
 * @param uint32*       bits    Output: 1 word per row along x (bit = x), index = z * CHUNK_SIZE + y
 *
 * @return void
 */
inline
void voxel_occupancy_chunk(const uint8* const __restrict voxels, uint32* const __restrict bits) NO_EXCEPT
{
    uint8 is_occluder[256];
    for (int32 i = 0; i < 256; ++i) {
        is_occluder[i] = i < VOXEL_TYPE_COUNT && (voxel_flags((uint32) i) & VOXEL_FLAG_OCCLUDES) != 0;
    }

    uint8 type;
    if (voxel_chunk_uniform(voxels, &type)) {
        memset(bits, is_occluder[type] ? 0xFF : 0, sizeof(uint32) * CHUNK_SIZE * CHUNK_SIZE);

        return;
    }

    for (int32 y = 0; y < CHUNK_SIZE; ++y)
    for (int32 z = 0; z < CHUNK_SIZE; ++z) {
        const uint8* const line = voxels + voxel_index(0, y, z);

        uint32 word = 0;
        for (int32 x = 0; x < CHUNK_SIZE; ++x) {
            word |= (uint32) is_occluder[line[x]] << x;
        }
        bits[z * CHUNK_SIZE + y] = word;
    }
}

/**
 * Updates the chunks that changed since this buffer was written
 *
 * @param VoxelOccupancy*   occupancy   Buffer
 * @param VoxelStore*       store       Voxels
 * @param v3_int32          origin      First chunk of the box
 *
 * @return void
 */
inline
void voxel_occupancy_update(
    VoxelOccupancy* const __restrict occupancy, VoxelStore* const __restrict store, v3_int32 origin
) NO_EXCEPT
{
    occupancy->origin = origin;
    occupancy->is_valid = true;

    for (int32 y = origin.y; y < origin.y + VOXEL_OCCUPANCY_CHUNKS_Y; ++y)
    for (int32 z = origin.z; z < origin.z + VOXEL_OCCUPANCY_CHUNKS_Z; ++z)
    for (int32 x = origin.x; x < origin.x + VOXEL_OCCUPANCY_CHUNKS_X; ++x) {
        const v3_int32 chunk = { x, y, z };
        const int32 index = voxel_occupancy_index(chunk);

        // Chunks that aren't loaded are empty
        const VoxelSlot* const slot = voxel_store_chunk(store, chunk);
        const uint64 stamp = slot ? slot->stamp : VOXEL_OCCUPANCY_STAMP_EMPTY;
        if (occupancy->stamps[index] == stamp) {
            continue;
        }

        occupancy->stamps[index] = stamp;
        if (slot) {
            voxel_occupancy_chunk(slot->voxels, occupancy->bits[index]);
        } else {
            memset(occupancy->bits[index], 0, sizeof(occupancy->bits[index]));
        }
    }
}

#endif
