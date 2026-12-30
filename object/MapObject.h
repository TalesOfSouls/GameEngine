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
#include "../math/matrix/Quaternion.h"
#include "ObjectTransform.h"

#define MAP_OBJECT_PROPERTY_SIZE 224
#define MAP_OBJECT_META_SIZE 16

// Max. number of color sections of a model (MODEL_SECTION_MAX)
#define MAP_OBJECT_SECTION_MAX 16

// MapObject::section_colors: the section has its own color, otherwise the one of the model
#define MAP_OBJECT_SECTION_COLOR_SET 0x01000000

// Other material than the one of the model, e.g. an iron version of a clay pot
#define MAP_OBJECT_SECTION_METAL 0x02000000
#define MAP_OBJECT_SECTION_MATTE 0x04000000
#define MAP_OBJECT_SECTION_MATERIAL (MAP_OBJECT_SECTION_METAL | MAP_OBJECT_SECTION_MATTE)

// Max. drag coefficient of an object (MapObject::drag)
#define MAP_OBJECT_DRAG_MAX 10.0f

enum MapObjectFlag : uint32 {
    MAP_OBJECT_FLAG_HIDDEN = 1 << 0,
    MAP_OBJECT_FLAG_LOCKED = 1 << 1,

    // The object doesn't throw a shadow
    MAP_OBJECT_FLAG_NO_SHADOW = 1 << 2,

    // The object blocks the player (physics/collision/Hitbox.h)
    MAP_OBJECT_FLAG_HITBOX = 1 << 3,

    // MapObject::parent is a voxel of the map (map_object_parent_voxel), otherwise an object id
    MAP_OBJECT_FLAG_PARENT_VOXEL = 1 << 4,

    // The object stays in its rest position: default animation, moving parts + chains of the model
    MAP_OBJECT_FLAG_NO_ANIMATION = 1 << 5,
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

    // Object this one belongs to (e.g. the lamp post of a light), 0 = none
    // The object follows every change of the transform of its parent (map_object_child_update)
    uint64 parent;

    // Transform relative to the parent, the position is in the unscaled space of the parent
    f32 parent_position[3];
    f32 parent_rotation[4];
    f32 parent_scale[3];

    // Name hash of the bone of the parent model this object follows while it is animated, 0 = none
    uint32 parent_bone;

    // Type of the voxel (MAP_OBJECT_FLAG_PARENT_VOXEL), the link ends if the voxel is replaced by another type
    uint32 parent_type;

    uint32 reserved[2];

    // Colors of the sections of the model (index = ModelFile::sections), sRGB 0xRRGGBB | MAP_OBJECT_SECTION_COLOR_SET
    // 0 = color of the model
    uint32 section_colors[MAP_OBJECT_SECTION_MAX];
};
static_assert(sizeof(MapObject) == 448, "Object record size changed");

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
 * Checks if an object has other colors than its model
 *
 * @param const uint32* section_colors MapObject::section_colors
 *
 * @return bool
 */
inline
bool map_object_has_section_colors(const uint32* const section_colors) NO_EXCEPT
{
    uint32 colors = 0;
    for (int32 i = 0; i < MAP_OBJECT_SECTION_MAX; ++i) {
        colors |= section_colors[i];
    }

    return (colors & MAP_OBJECT_SECTION_COLOR_SET) != 0;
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

/**
 * Parent id of a voxel (MAP_OBJECT_FLAG_PARENT_VOXEL)
 *
 * @param int32 x   Voxel in the whole map, max. +/- 8388607
 * @param int32 y   Max. +/- 32767
 * @param int32 z   Max. +/- 8388607
 *
 * @return uint64 Never 0
 */
CONSTEXPR FORCE_INLINE
uint64 map_object_parent_voxel(int32 x, int32 y, int32 z) NO_EXCEPT
{
    return ((uint64) ((uint32) (x + (1 << 23)) & 0xFFFFFF) << 40)
        | ((uint64) ((uint32) (z + (1 << 23)) & 0xFFFFFF) << 16)
        | (uint64) ((uint32) (y + (1 << 15)) & 0xFFFF);
}

/**
 * Voxel of a parent id
 *
 * @param uint64 parent     map_object_parent_voxel()
 * @param int32* voxel      Voxel in the whole map (x, y, z)
 *
 * @return void
 */
FORCE_INLINE
void map_object_parent_voxel_get(uint64 parent, int32* const voxel) NO_EXCEPT
{
    voxel[0] = (int32) (parent >> 40) - (1 << 23);
    voxel[1] = (int32) (parent & 0xFFFF) - (1 << 15);
    voxel[2] = (int32) ((parent >> 16) & 0xFFFFFF) - (1 << 23);
}

/**
 * Moves an object to its place relative to the parent
 *
 * @param MapObject*        child   Object
 * @param const MapObject*  parent  Parent
 *
 * @return void
 */
inline
void map_object_child_update(
    MapObject* const __restrict child,
    const MapObject* const __restrict parent
) NO_EXCEPT
{
    const quaternion parent_rotation = {
        parent->rotation[0], parent->rotation[1], parent->rotation[2], parent->rotation[3]
    };
    const v3_f32 offset = quat_rotate_vec3(
        parent_rotation,
        {
            child->parent_position[0] * parent->scale[0],
            child->parent_position[1] * parent->scale[1],
            child->parent_position[2] * parent->scale[2]
        }
    );
    const quaternion rotation = quat_mul(
        parent_rotation,
        {child->parent_rotation[0], child->parent_rotation[1], child->parent_rotation[2], child->parent_rotation[3]}
    );

    for (int32 i = 0; i < 3; ++i) {
        child->position[i] = parent->position[i] + offset.vec[i];
        child->scale[i] = parent->scale[i] * child->parent_scale[i];
    }

    child->rotation[0] = rotation.x;
    child->rotation[1] = rotation.y;
    child->rotation[2] = rotation.z;
    child->rotation[3] = rotation.w;
}

/**
 * Stores the current transform of an object relative to its parent (after the object was moved on its own)
 *
 * @param MapObject*        child   Object
 * @param const MapObject*  parent  Parent
 *
 * @return void
 */
inline
void map_object_child_link(
    MapObject* const __restrict child,
    const MapObject* const __restrict parent
) NO_EXCEPT
{
    const quaternion inverse = {
        -parent->rotation[0], -parent->rotation[1], -parent->rotation[2], parent->rotation[3]
    };
    const v3_f32 offset = quat_rotate_vec3(
        inverse,
        {
            child->position[0] - parent->position[0],
            child->position[1] - parent->position[1],
            child->position[2] - parent->position[2]
        }
    );
    const quaternion rotation = quat_mul(
        inverse, {child->rotation[0], child->rotation[1], child->rotation[2], child->rotation[3]}
    );

    for (int32 i = 0; i < 3; ++i) {
        child->parent_position[i] = offset.vec[i] / parent->scale[i];
        child->parent_scale[i] = child->scale[i] / parent->scale[i];
    }

    child->parent_rotation[0] = rotation.x;
    child->parent_rotation[1] = rotation.y;
    child->parent_rotation[2] = rotation.z;
    child->parent_rotation[3] = rotation.w;
}

/**
 * Separates an object from its parent, it stays where it is
 *
 * @param MapObject* object Object
 *
 * @return void
 */
inline
void map_object_child_detach(MapObject* const object) NO_EXCEPT
{
    object->flags &= ~(uint32) MAP_OBJECT_FLAG_PARENT_VOXEL;
    object->parent = 0;
    memset(object->parent_position, 0, sizeof(object->parent_position));
    memset(object->parent_rotation, 0, sizeof(object->parent_rotation));
    memset(object->parent_scale, 0, sizeof(object->parent_scale));
    object->parent_bone = 0;
    object->parent_type = 0;
}

#endif
