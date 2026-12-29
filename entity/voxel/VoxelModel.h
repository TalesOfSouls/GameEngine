/**
 * Objects that are baked into the terrain (e.g. a crate or a candle with a light + particles)
 *
 * An object that fits into one voxel and still has its default settings can be converted into a voxel type. It is then
 * stored in the voxel chunk (no object record, id or state) and drawn as the model of its object type.
 * Only the position, the model and the rotation in 90 degree steps remain -> converting it back is always possible.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_MODEL_H
#define COMS_ENTITY_VOXEL_VOXEL_MODEL_H

#include "../../stdlib/Stdlib.h"
#include "../../object/ObjectStore.h"
#include "VoxelTypes.h"
#include "VoxelWorldConfig.h"
#include "VoxelWorld.h"

// The model of the object may be slightly larger than the voxel [world units]
#define VOXEL_MODEL_TOLERANCE 0.02f

/**
 * Model of a baked object
 *
 * @param uint32 type Voxel type (voxel_is_model)
 *
 * @return uint32 Index of the model
 */
FORCE_INLINE
uint32 voxel_model(uint32 type) NO_EXCEPT
{
    ASSERT_TRUE(voxel_is_model(type) && voxel_type_is_valid(type));

    return (type - VOXEL_MODEL_FIRST) / VOXEL_MODEL_ROTATIONS;
}

/**
 * Checks if objects of a type can be baked
 *
 * @param const uint16*     model_objects   Object type per baked model (VOXEL_MODEL_COUNT entries)
 * @param uint32            object_type     Object type
 *
 * @return bool
 */
inline
bool voxel_model_has_object(const uint16* const model_objects, uint32 object_type) NO_EXCEPT
{
    for (int32 i = 0; i < VOXEL_MODEL_COUNT; ++i) {
        if (model_objects[i] == object_type) {
            return true;
        }
    }

    return false;
}

/**
 * Object of a baked voxel (without id + entity state)
 *
 * @param const uint16* model_objects   Object type per baked model (VOXEL_MODEL_COUNT entries)
 * @param uint32        type            Voxel type (voxel_is_model)
 * @param v3_int32      voxel           Voxel
 * @param MapObject*    object          Output
 *
 * @return void
 */
inline
void voxel_model_object(
    const uint16* const __restrict model_objects,
    uint32 type, v3_int32 voxel, MapObject* const __restrict object
) NO_EXCEPT
{
    // The model stands on the bottom face of the voxel, voxel v covers [(v - 0.5) * S, (v + 0.5) * S]
    const f32 position[3] = {
        (f32) voxel.x * VOXEL_WORLD_SIZE,
        ((f32) voxel.y - 0.5f) * VOXEL_WORLD_SIZE,
        (f32) voxel.z * VOXEL_WORLD_SIZE
    };

    const f32 yaw = (f32) ((type - VOXEL_MODEL_FIRST) % VOXEL_MODEL_ROTATIONS) * OMS_PI_OVER_TWO_F32;
    map_object_init(object, model_objects[voxel_model(type)], position, yaw);
}

/**
 * Voxel + voxel type of an object, the position and rotation are snapped to the grid
 *
 * The entity state isn't checked here, the caller has to do that.
 *
 * @param const uint16*         model_objects   Object type per baked model (VOXEL_MODEL_COUNT entries)
 * @param const MapObject*      object          Object
 * @param const ObjectBounds*   bounds          Model bounds of the object type
 * @param v3_int32*             voxel           Voxel that contains the center of the object (output)
 * @param uint8*                type            Voxel type (output)
 *
 * @return const char* NULL or the reason why the object can't be baked
 */
inline
const char* voxel_model_from_object(
    const uint16* const __restrict model_objects,
    const MapObject* const __restrict object,
    const ObjectBounds* const __restrict bounds,
    v3_int32* const __restrict voxel,
    uint8* const __restrict type
) NO_EXCEPT
{
    int32 model = 0;
    while (model < VOXEL_MODEL_COUNT && model_objects[model] != object->type) {
        ++model;
    }

    if (model == VOXEL_MODEL_COUNT) {
        return "This type of object can't be baked";
    } else if (object->flags & MAP_OBJECT_FLAG_NO_SHADOW) {
        return "An object without a shadow can't be baked";
    } else if (object->flags || object->meta[0]) {
        return "An object with a name or flags can't be baked";
    } else if (object->visible_distance > 0.0f) {
        return "An object with its own visible distance can't be baked";
    } else if (object->drag > 0.0f) {
        return "An object that can be pushed can't be baked";
    } else if (map_object_has_section_colors(object->section_colors)) {
        return "An object with its own colors can't be baked";
    }

    for (int32 i = 0; i < 3; ++i) {
        if (object->scale[i] < 0.999f || object->scale[i] > 1.001f) {
            return "Only an object with the scale 1 can be baked";
        }
    }

    const f32* const q = object->rotation;
    if (fabsf(q[0]) > 0.001f || fabsf(q[2]) > 0.001f) {
        return "A tilted object can't be baked";
    }

    // Nearest 90 degree step
    const f32 sin_yaw = 2.0f * q[1] * q[3];
    const f32 cos_yaw = 1.0f - 2.0f * q[1] * q[1];
    int32 rotation;
    if (fabsf(cos_yaw) >= fabsf(sin_yaw)) {
        rotation = cos_yaw >= 0.0f ? 0 : 2;
    } else {
        rotation = sin_yaw >= 0.0f ? 1 : 3;
    }

    f32 lo[3];
    f32 hi[3];
    object_box(bounds, object->position, object->rotation, object->scale, lo, hi);
    voxel->x = voxel_world_floor((lo[0] + hi[0]) * 0.5f / VOXEL_WORLD_SIZE + 0.5f);
    voxel->y = voxel_world_floor((lo[1] + hi[1]) * 0.5f / VOXEL_WORLD_SIZE + 0.5f);
    voxel->z = voxel_world_floor((lo[2] + hi[2]) * 0.5f / VOXEL_WORLD_SIZE + 0.5f);
    *type = (uint8) (VOXEL_MODEL_FIRST + model * VOXEL_MODEL_ROTATIONS + rotation);

    // The snapped object has to stay inside of its voxel
    MapObject snapped;
    voxel_model_object(model_objects, *type, *voxel, &snapped);
    object_box(bounds, snapped.position, snapped.rotation, snapped.scale, lo, hi);

    const f32 center[3] = {
        (f32) voxel->x * VOXEL_WORLD_SIZE,
        (f32) voxel->y * VOXEL_WORLD_SIZE,
        (f32) voxel->z * VOXEL_WORLD_SIZE
    };
    const f32 half = VOXEL_WORLD_SIZE * 0.5f + VOXEL_MODEL_TOLERANCE;
    for (int32 i = 0; i < 3; ++i) {
        if (lo[i] < center[i] - half || hi[i] > center[i] + half) {
            return "The object is larger than a voxel";
        }
    }

    return NULL;
}

#endif
