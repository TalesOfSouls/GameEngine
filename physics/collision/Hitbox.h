/**
 * Upright boxes that block the movement of a body (e.g. the player)
 *
 * A hitbox is rotated around y like its object, so a diagonal fence doesn't block a large square.
 * A tilted object gets the upright box around it.
 *
 * A hitbox with a drag coefficient can be pushed: the body moves the box, the owner of the object applies Hitbox::pushed.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PHYSICS_COLLISION_HITBOX_H
#define COMS_PHYSICS_COLLISION_HITBOX_H

#include "../../stdlib/Stdlib.h"
#include "../../object/ObjectTransform.h"
#include <math.h>

struct Hitbox {
    // World position of the center (x, z)
    f32 center[2];

    // Half size along the rotated x + z axis
    f32 half[2];

    // World height of the bottom + top
    f32 bottom;
    f32 top;

    // Rotation around y
    f32 sin_yaw;
    f32 cos_yaw;

    // World height of the origin of the object, normally the height of the ground it stands on
    f32 base;

    // Drag coefficient (MapObject::drag), 0 = can't be pushed
    f32 drag;

    // Movement by the player that isn't applied to the object yet
    f32 pushed[3];

    // Index of the object, defined by the app, -1 = the hitbox doesn't belong to an object
    int32 slot;

    // Living entities walk up a step while they are pushed, objects are stopped by it
    bool is_entity;
};

// Hitboxes that only touch each other don't overlap [world units]
#define HITBOX_TOLERANCE 0.01f

/**
 * Creates the hitbox of an object
 *
 * @param const ObjectBounds*   bounds      Model space box
 * @param const f32*            position    World position
 * @param const f32*            rotation    Quaternion (x, y, z, w)
 * @param const f32*            scale       Scale
 * @param Hitbox*               hitbox      Hitbox (output)
 *
 * @return void
 */
inline
void hitbox_create(
    const ObjectBounds* const __restrict bounds,
    const f32* const __restrict position,
    const f32* const __restrict rotation,
    const f32* const __restrict scale,
    Hitbox* const __restrict hitbox
) NO_EXCEPT
{
    f32 m[12];
    object_matrix(position, rotation, scale, m);

    // Direction of the model z axis on the ground, an axis that points straight up has none
    const f32 length = sqrtf(m[6] * m[6] + m[8] * m[8]);
    const f32 s = length > 0.0001f ? m[6] / length : 0.0f;
    const f32 c = length > 0.0001f ? m[8] / length : 1.0f;

    // Every model axis adds its smaller/larger end to the extents along the axes of the hitbox
    const f32 axes[3][3] = { { c, 0.0f, -s }, { 0.0f, 1.0f, 0.0f }, { s, 0.0f, c } };
    f32 lo[3] = {};
    f32 hi[3] = {};
    for (int32 i = 0; i < 3; ++i) {
        for (int32 j = 0; j < 3; ++j) {
            const f32 extent = m[j * 3] * axes[i][0] + m[j * 3 + 1] * axes[i][1] + m[j * 3 + 2] * axes[i][2];
            const f32 a = extent * bounds->min[j];
            const f32 b = extent * bounds->max[j];
            lo[i] += oms_min(a, b);
            hi[i] += oms_max(a, b);
        }
    }

    const f32 x = (lo[0] + hi[0]) * 0.5f;
    const f32 z = (lo[2] + hi[2]) * 0.5f;
    hitbox->center[0] = position[0] + x * c + z * s;
    hitbox->center[1] = position[2] - x * s + z * c;
    hitbox->half[0] = (hi[0] - lo[0]) * 0.5f;
    hitbox->half[1] = (hi[2] - lo[2]) * 0.5f;
    hitbox->bottom = position[1] + lo[1];
    hitbox->top = position[1] + hi[1];
    hitbox->sin_yaw = s;
    hitbox->cos_yaw = c;
    hitbox->base = position[1];
    hitbox->drag = 0.0f;
    hitbox->pushed[0] = 0.0f;
    hitbox->pushed[1] = 0.0f;
    hitbox->pushed[2] = 0.0f;
    hitbox->slot = -1;
    hitbox->is_entity = false;
}

/**
 * Checks if two hitboxes overlap when they are seen from above
 *
 * @param const Hitbox* a Hitbox
 * @param const Hitbox* b Hitbox
 *
 * @return bool
 */
inline
bool hitbox_has_overlap(const Hitbox* const a, const Hitbox* const b) NO_EXCEPT
{
    const f32 dx = b->center[0] - a->center[0];
    const f32 dz = b->center[1] - a->center[1];

    // Rotation between the boxes
    const f32 c = fabsf(a->cos_yaw * b->cos_yaw + a->sin_yaw * b->sin_yaw);
    const f32 s = fabsf(a->sin_yaw * b->cos_yaw - a->cos_yaw * b->sin_yaw);

    // Two rectangles only overlap if they overlap along the axes of both
    return fabsf(dx * a->cos_yaw - dz * a->sin_yaw) < a->half[0] + c * b->half[0] + s * b->half[1]
        && fabsf(dx * a->sin_yaw + dz * a->cos_yaw) < a->half[1] + s * b->half[0] + c * b->half[1]
        && fabsf(dx * b->cos_yaw - dz * b->sin_yaw) < b->half[0] + c * a->half[0] + s * a->half[1]
        && fabsf(dx * b->sin_yaw + dz * b->cos_yaw) < b->half[1] + s * a->half[0] + c * a->half[1];
}

/**
 * Checks if a square footprint (not rotated) is above, inside of or below a hitbox
 *
 * @param const Hitbox* hitbox  Hitbox
 * @param f32           x       Center x
 * @param f32           z       Center z
 * @param f32           radius  Half size of the footprint
 *
 * @return bool
 */
FORCE_INLINE
bool hitbox_has_footprint(const Hitbox* const hitbox, f32 x, f32 z, f32 radius) NO_EXCEPT
{
    const f32 dx = x - hitbox->center[0];
    const f32 dz = z - hitbox->center[1];
    const f32 s = fabsf(hitbox->sin_yaw);
    const f32 c = fabsf(hitbox->cos_yaw);

    // Two rectangles only overlap if they overlap along the axes of both
    const f32 rotated_radius = radius * (s + c);

    return fabsf(dx) < radius + c * hitbox->half[0] + s * hitbox->half[1]
        && fabsf(dz) < radius + s * hitbox->half[0] + c * hitbox->half[1]
        && fabsf(dx * hitbox->cos_yaw - dz * hitbox->sin_yaw) < hitbox->half[0] + rotated_radius
        && fabsf(dx * hitbox->sin_yaw + dz * hitbox->cos_yaw) < hitbox->half[1] + rotated_radius;
}

/**
 * Highest top of the hitboxes below a square footprint
 *
 * @param const Hitbox* hitboxes    Hitboxes
 * @param int32         count       Number of hitboxes
 * @param f32           x           Center x
 * @param f32           z           Center z
 * @param f32           radius      Half size of the footprint
 * @param f32           max_y       Highest top that counts
 *
 * @return f32 Very low if there is no hitbox
 */
inline
f32 hitbox_ground(const Hitbox* const hitboxes, int32 count, f32 x, f32 z, f32 radius, f32 max_y) NO_EXCEPT
{
    f32 ground = -1000000.0f;
    for (int32 i = 0; i < count; ++i) {
        const Hitbox* const hitbox = &hitboxes[i];
        if (hitbox->top <= max_y && hitbox->top > ground && hitbox_has_footprint(hitbox, x, z, radius)) {
            ground = hitbox->top;
        }
    }

    return ground;
}

/**
 * Checks if a hitbox blocks a movement
 *
 * A body can already be inside of a hitbox (a NPC walked into it, the hitbox was just switched on).
 * It can always leave the hitbox, only the way towards the center is blocked.
 *
 * @param const Hitbox* hitboxes    Hitboxes
 * @param int32         count       Number of hitboxes
 * @param const f32*    from        Current position (x, z)
 * @param const f32*    to          Next position (x, z)
 * @param f32           radius      Half size of the footprint
 * @param f32           y_min       Bottom of the body
 * @param f32           y_max       Top of the body
 *
 * @return bool
 */
inline
bool hitbox_is_blocking(
    const Hitbox* const hitboxes, int32 count,
    const f32 from[2], const f32 to[2], f32 radius, f32 y_min, f32 y_max
) NO_EXCEPT
{
    for (int32 i = 0; i < count; ++i) {
        const Hitbox* const hitbox = &hitboxes[i];
        if (y_min >= hitbox->top || y_max <= hitbox->bottom || !hitbox_has_footprint(hitbox, to[0], to[1], radius)) {
            continue;
        }

        if (!hitbox_has_footprint(hitbox, from[0], from[1], radius)) {
            return true;
        }

        const f32 from_x = from[0] - hitbox->center[0];
        const f32 from_z = from[1] - hitbox->center[1];
        const f32 to_x = to[0] - hitbox->center[0];
        const f32 to_z = to[1] - hitbox->center[1];
        if (to_x * to_x + to_z * to_z < from_x * from_x + from_z * from_z) {
            return true;
        }
    }

    return false;
}

#endif
