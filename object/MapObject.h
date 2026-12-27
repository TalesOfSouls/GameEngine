/**
 * Object that is placed in a world: type, transform, flags + the custom state of its type
 *
 * All objects have the same size, everything special is in the properties (EntityProperty.h)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_OBJECT_MAP_OBJECT_H
#define COMS_OBJECT_MAP_OBJECT_H

#include "../stdlib/Stdlib.h"
#include "ObjectTransform.h"

#define MAP_OBJECT_PROPERTY_SIZE 224
#define MAP_OBJECT_META_SIZE 16

// Max. drag coefficient of an object (MapObject::drag)
#define MAP_OBJECT_DRAG_MAX 10.0f

enum MapObjectFlag : uint32 {
    MAP_OBJECT_FLAG_HIDDEN = 1 << 0,
    MAP_OBJECT_FLAG_LOCKED = 1 << 1,

    // The object doesn't throw a shadow
    MAP_OBJECT_FLAG_NO_SHADOW = 1 << 2,

    // The object blocks the player (physics/collision/Hitbox.h)
    MAP_OBJECT_FLAG_HITBOX = 1 << 3,
};

// Plain data, can be stored in a file as it is (little endian)
struct MapObject {
    // Persistent unique id, 0 = free slot
    uint64 id;

    // Defined by the app, 0 = none
    uint32 type;

    // Incremented by every change
    uint32 revision;

    // World units, bottom center of the object
    f32 position[3];

    // Quaternion (x, y, z, w)
    f32 rotation[4];

    f32 scale[3];

    // Unix time of the last change [s]
    uint64 modified;

    // @type MapObjectFlag
    uint32 flags;

    // Used bytes of properties
    uint16 property_size;

    // Actions of the object: handle of a list that is stored by the app, 0 = none
    uint16 actions;

    // Custom entity state (interpreted by the entity class of the type)
    // property_size = memory the model file of the type declares
    byte properties[MAP_OBJECT_PROPERTY_SIZE];

    // The object is visible up to this distance, 0 = object distance of the graphics settings [world units]
    // The particle + light emitters have their own distance in the entity state
    f32 visible_distance;

    // Drag coefficient while the player pushes the object, 0 = can't be pushed
    // The player pushes with walk speed / (1 + drag), only objects with MAP_OBJECT_FLAG_HITBOX have something to push against
    f32 drag;

    // Optional name/tag (null terminated)
    char meta[MAP_OBJECT_META_SIZE];
};
static_assert(sizeof(MapObject) == 320, "Object record size changed");

/**
 * Initializes an object with the default transform
 *
 * @param MapObject*    object      Object
 * @param int32         type        Type of the object, defined by the app
 * @param const f32*    position    World position
 * @param f32           yaw         Rotation around y (radians)
 *
 * @return void
 */
inline
void map_object_init(
    MapObject* const __restrict object,
    int32 type,
    const f32* const __restrict position,
    f32 yaw
) NO_EXCEPT
{
    ZERO_PTR(object);
    object->type = (uint32) type;
    object->position[0] = position[0];
    object->position[1] = position[1];
    object->position[2] = position[2];

    object->rotation[0] = 0.0f;
    object->rotation[2] = 0.0f;
    SINCOSF(yaw * 0.5f, object->rotation[1], object->rotation[3]);

    object->scale[0] = 1.0f;
    object->scale[1] = 1.0f;
    object->scale[2] = 1.0f;
}

/**
 * Validates a loaded object
 *
 * @param const MapObject*  object      Object
 * @param uint32            type_count  Number of object types, valid types are smaller
 *
 * @return bool
 */
inline
bool map_object_is_valid(const MapObject* const object, uint32 type_count) NO_EXCEPT
{
    if (!object->id || object->type == 0 || object->type >= type_count) {
        return false;
    }

    for (int32 i = 0; i < 3; ++i) {
        // NaN check + sane range
        if (!(object->position[i] > -100000.0f && object->position[i] < 100000.0f)
            || !(object->scale[i] > 0.001f && object->scale[i] < 1000.0f)
        ) {
            return false;
        }
    }

    return true;
}

/**
 * Ray vs. object box (axis aligned box of the object, good enough for picking)
 *
 * @param const MapObject*      object          Object
 * @param const ObjectBounds*   bounds          Model bounds of the object type
 * @param const f32*            origin          Ray origin
 * @param const f32*            dir             Ray direction (normalized)
 * @param f32                   max_distance    Max. distance
 *
 * @return f32 Hit distance, < 0 = no hit
 */
inline
f32 map_object_ray_hit(
    const MapObject* const __restrict object,
    const ObjectBounds* const __restrict bounds,
    const f32* const __restrict origin,
    const f32* const __restrict dir,
    f32 max_distance
) NO_EXCEPT
{
    f32 lo[3];
    f32 hi[3];
    object_box(bounds, object->position, object->rotation, object->scale, lo, hi);

    f32 t0 = 0.0f;
    f32 t1 = max_distance;

    for (int32 i = 0; i < 3; ++i) {
        if (dir[i] > -1e-8f && dir[i] < 1e-8f) {
            if (origin[i] < lo[i] || origin[i] > hi[i]) {
                return -1.0f;
            }

            continue;
        }

        const f32 inv = 1.0f / dir[i];
        f32 a = (lo[i] - origin[i]) * inv;
        f32 b = (hi[i] - origin[i]) * inv;
        if (a > b) {
            const f32 t = a;
            a = b;
            b = t;
        }

        t0 = a > t0 ? a : t0;
        t1 = b < t1 ? b : t1;

        if (t0 > t1) {
            return -1.0f;
        }
    }

    return t0;
}

#endif
