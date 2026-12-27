/**
 * Voxel raycast (3D DDA, Amanatides & Woo)
 *
 * Walks the voxels along a ray in order and stops at the first solid voxel. Returns the hit voxel, the empty voxel
 * in front of the hit face (placement position) and the face normal.
 * Baked objects are hit if the ray hits the box of their model, they have no face normal (nothing can be placed on them).
 *
 * Coordinates: voxel v covers the world range [(v - 0.5) * S, (v + 0.5) * S] with S = VOXEL_WORLD_SIZE
 * (the voxel at v covers [2v - 1, 2v + 1] in model space, model scale 0.0625).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_RAYCAST_H
#define COMS_ENTITY_VOXEL_VOXEL_RAYCAST_H

#include "../../stdlib/Stdlib.h"
#include "VoxelModel.h"
#include "VoxelStore.h"

enum VoxelRaycastResult : byte {
    // Nothing hit within the distance
    VOXEL_RAYCAST_NONE,

    VOXEL_RAYCAST_HIT,

    // The ray reached voxels that are not in memory (outside of the cached area)
    VOXEL_RAYCAST_UNKNOWN,
};

struct VoxelRaycast {
    // @type VoxelRaycastResult
    byte result;

    // Hit voxel (solid or baked object)
    v3_int32 voxel;

    // Voxel in front of the hit face (= voxel + normal), the hit voxel itself if there is no normal
    v3_int32 previous;

    // Normal of the hit face (axis aligned, 0 if the ray started inside of the voxel or for a baked object)
    v3_int32 normal;

    int32 type;

    // Distance to the hit face (world units)
    f32 distance;
};

/**
 * Converts a world position into the continuous voxel space (voxel v = [v, v + 1))
 *
 * @param f32 w World coordinate
 *
 * @return f32
 */
FORCE_INLINE
f32 voxel_space(f32 w) NO_EXCEPT
{
    return w / VOXEL_WORLD_SIZE + 0.5f;
}

/**
 * Converts a voxel coordinate into the world position of its center
 *
 * @param int32 v Voxel coordinate
 *
 * @return f32
 */
FORCE_INLINE
f32 voxel_world(int32 v) NO_EXCEPT
{
    return (f32) v * VOXEL_WORLD_SIZE;
}

/**
 * Casts a ray through the voxel cache
 *
 * Solid voxels in the start voxel are ignored (e.g. the camera is inside of a voxel).
 *
 * @param VoxelStore*           store           Voxel store
 * @param const uint16*         model_objects   Object type per baked model (VOXEL_MODEL_COUNT entries)
 * @param const ObjectBounds*   bounds          Model bounds per object type (baked objects)
 * @param const f32*            origin          Ray origin (world)
 * @param const f32*            direction       Ray direction (world, normalized)
 * @param f32                   max_distance    Max. distance (world units)
 * @param VoxelRaycast*         hit             Result
 * @param bool                  has_liquids     Liquids are also hit, unless the ray starts inside of one
 *
 * @return bool true if a voxel was hit
 */
inline
bool voxel_raycast(
    VoxelStore* const __restrict store,
    const uint16* const __restrict model_objects,
    const ObjectBounds* const __restrict bounds,
    const f32* const __restrict origin,
    const f32* const __restrict direction,
    f32 max_distance,
    VoxelRaycast* const __restrict hit,
    bool has_liquids = false
) NO_EXCEPT
{
    hit->result = VOXEL_RAYCAST_NONE;
    hit->type = VOXEL_AIR;
    hit->distance = 0.0f;
    hit->normal = {0, 0, 0};

    const f32 p[3] = {
        voxel_space(origin[0]),
        voxel_space(origin[1]),
        voxel_space(origin[2]),
    };

    int32 v[3] = {
        voxel_world_floor(p[0]),
        voxel_world_floor(p[1]),
        voxel_world_floor(p[2]),
    };

    if (has_liquids) {
        const int32 start = voxel_store_get(store, v[0], v[1], v[2]);
        has_liquids = start == VOXEL_UNKNOWN || !voxel_is_liquid((uint32) start);
    }

    int32 step[3];
    f32 t_max[3];
    f32 t_delta[3];

    for (int32 i = 0; i < 3; ++i) {
        const f32 d = direction[i];

        if (d > 1e-7f) {
            step[i] = 1;
            t_delta[i] = 1.0f / d;
            t_max[i] = ((f32) (v[i] + 1) - p[i]) / d;
        } else if (d < -1e-7f) {
            step[i] = -1;
            t_delta[i] = -1.0f / d;
            t_max[i] = ((f32) v[i] - p[i]) / d;
        } else {
            step[i] = 0;
            t_delta[i] = 1e30f;
            t_max[i] = 1e30f;
        }
    }

    // In voxel units
    const f32 max_t = max_distance / VOXEL_WORLD_SIZE;
    int32 last_axis = -1;
    f32 t = 0.0f;

    // Max. steps = voxels crossed by the longest possible ray
    const int32 max_steps = (int32) (max_t * 3.0f) + 3;

    // Chunk of the last lookup: the ray crosses many voxels per chunk -> the slot lookup only happens per chunk
    v3_int32 chunk = { INT32_MIN, INT32_MIN, INT32_MIN };
    const uint8* chunk_voxels = NULL;
    int32 chunk_type = VOXEL_AIR;

    for (int32 s = 0; s < max_steps; ++s) {
        if (last_axis >= 0) {
            const v3_int32 c = voxel_chunk_of(v[0], v[1], v[2]);
            if (c.x != chunk.x || c.y != chunk.y || c.z != chunk.z) {
                chunk = c;
                chunk_voxels = voxel_store_chunk_voxels(store, chunk, &chunk_type);
            }

            const int32 type = chunk_voxels
                ? (int32) chunk_voxels[voxel_index(
                    v[0] & VOXEL_CHUNK_MASK,
                    v[1] & VOXEL_CHUNK_MASK,
                    v[2] & VOXEL_CHUNK_MASK
                )]
                : chunk_type;

            if (type == VOXEL_UNKNOWN) {
                hit->result = VOXEL_RAYCAST_UNKNOWN;

                return false;
            }

            if (voxel_is_model((uint32) type)) {
                MapObject object;
                voxel_model_object(model_objects, (uint32) type, { v[0], v[1], v[2] }, &object);

                const f32 distance = map_object_ray_hit(&object, &bounds[object.type], origin, direction, max_distance);
                if (distance >= 0.0f) {
                    hit->result = VOXEL_RAYCAST_HIT;
                    hit->voxel = { v[0], v[1], v[2] };
                    hit->previous = hit->voxel;
                    hit->type = type;
                    hit->distance = distance;

                    return true;
                }
            } else if (voxel_type_is_solid((uint32) type) || (has_liquids && voxel_is_liquid((uint32) type))) {
                hit->result = VOXEL_RAYCAST_HIT;
                hit->voxel = { v[0], v[1], v[2] };
                hit->type = type;
                hit->distance = t * VOXEL_WORLD_SIZE;

                int32 n[3] = {0, 0, 0};
                n[last_axis] = -step[last_axis];
                hit->normal = { n[0], n[1], n[2] };
                hit->previous = { v[0] + n[0], v[1] + n[1], v[2] + n[2] };

                return true;
            }
        }

        // Next voxel boundary
        int32 axis = 0;
        if (t_max[1] < t_max[axis]) {
            axis = 1;
        }
        if (t_max[2] < t_max[axis]) {
            axis = 2;
        }

        t = t_max[axis];
        if (t > max_t) {
            break;
        }

        v[axis] += step[axis];
        t_max[axis] += t_delta[axis];
        last_axis = axis;

        // Below the map there is nothing to edit
        if (v[1] < VOXEL_WORLD_ORIGIN_Y * CHUNK_SIZE - 1 && step[1] <= 0) {
            break;
        }
    }

    return false;
}

#endif
