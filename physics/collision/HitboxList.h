/**
 * Hitboxes around the player (Hitbox.h), collected from the objects + living entities of a map
 *
 * The static objects are only collected again if the objects, the models or the area around the player changed.
 * The living entities move, their hitboxes are created every tick behind the static ones.
 *
 * The movement of the player adds the pushes (Hitbox::pushed), the owner of the objects applies them.
 *
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PHYSICS_COLLISION_HITBOX_LIST_H
#define COMS_PHYSICS_COLLISION_HITBOX_LIST_H

#include "../../stdlib/Stdlib.h"
#include "../../object/Model.h"
#include "../../entity/MapEntityWorld.h"
#include "Hitbox.h"
#include <math.h>

// Max. hitboxes around the player, further ones don't block
#define HITBOX_LIST_STATIC_MAX 512
#define HITBOX_LIST_ENTITY_MAX 128

// Hitboxes within this distance of the player are collected, must be larger than the movement of one tick [world units]
#define HITBOX_LIST_DISTANCE 6.0f

// The static hitboxes are collected again after the player moved this far [world units]
#define HITBOX_LIST_MOVE_DISTANCE 4.0f

struct HitboxList {
    // Static objects, then the living entities
    Hitbox hitboxes[HITBOX_LIST_STATIC_MAX + HITBOX_LIST_ENTITY_MAX];
    int32 count;
    int32 static_count;

    // State of the last collection of the static objects
    bool is_valid;
    uint32 objects_version;
    uint32 models_version;
    f32 center[2];

    // Object that was pushed last + where it ended, pushing it further is the same undo action
    uint64 push_id;
    f32 push_position[3];
};

/**
 * Model space box of the hitbox of a model
 *
 * The box around the world shapes of the hitbox the model uses ("usehit"), without them the bounds of the model.
 * Shapes that follow a bone are ignored.
 *
 * @param const ModelFile*  model   Model
 * @param ObjectBounds*     bounds  Box (output)
 *
 * @return void
 */
inline
void hitbox_model_bounds(const ModelFile* const __restrict model, ObjectBounds* const __restrict bounds) NO_EXCEPT
{
    bool has_shape = false;

    for (uint32 i = 0; model->hitbox != MODEL_INVALID_ID && i < model->hitbox_count; ++i) {
        const ModelHitbox* const hitbox = &model->hitboxes[i];
        if (hitbox->id != model->hitbox) {
            continue;
        }

        const ModelShape* const shapes = model_hitbox_shapes(model, hitbox);
        for (uint32 j = 0; j < hitbox->shape_count; ++j) {
            const ModelShape* const shape = &shapes[j];
            if (shape->layer != MODEL_HIT_LAYER_WORLD || shape->bone) {
                continue;
            }

            f32 lo[3];
            f32 hi[3];
            if (shape->type == MODEL_SHAPE_BOX) {
                const ObjectBounds box = {
                    { -shape->b.x, -shape->b.y, -shape->b.z },
                    { shape->b.x, shape->b.y, shape->b.z }
                };
                const f32 rotation[4] = { shape->rotation.x, shape->rotation.y, shape->rotation.z, shape->rotation.w };
                const f32 one[3] = { 1.0f, 1.0f, 1.0f };
                object_box(&box, shape->a.vec, rotation, one, lo, hi);
            } else {
                const v3_f32 end = shape->type == MODEL_SHAPE_CAPSULE ? shape->b : shape->a;
                for (int32 k = 0; k < 3; ++k) {
                    lo[k] = oms_min(shape->a.vec[k], end.vec[k]) - shape->radius;
                    hi[k] = oms_max(shape->a.vec[k], end.vec[k]) + shape->radius;
                }
            }

            for (int32 k = 0; k < 3; ++k) {
                bounds->min[k] = has_shape ? oms_min(bounds->min[k], lo[k]) : lo[k];
                bounds->max[k] = has_shape ? oms_max(bounds->max[k], hi[k]) : hi[k];
            }
            has_shape = true;
        }
    }

    if (!has_shape) {
        memcpy(bounds->min, model->bounds_min.vec, sizeof(bounds->min));
        memcpy(bounds->max, model->bounds_max.vec, sizeof(bounds->max));
    }
}

/**
 * Adds a hitbox if it is close enough
 *
 * @param HitboxList*   list        List
 * @param int32         max         Max. number of hitboxes in the list
 * @param const Hitbox* hitbox      Hitbox
 * @param f32           x           Center x
 * @param f32           z           Center z
 * @param f32           distance    Max. distance
 *
 * @return void
 */
static inline
void hitbox_list_add(
    HitboxList* const __restrict list, int32 max,
    const Hitbox* const __restrict hitbox,
    f32 x, f32 z, f32 distance
) NO_EXCEPT
{
    if (list->count < max && hitbox_has_footprint(hitbox, x, z, distance)) {
        list->hitboxes[list->count++] = *hitbox;
    }
}

/**
 * Drag coefficient of the hitbox of an object
 *
 * @param const MapObject* object Object
 *
 * @return f32 0 = can't be pushed
 */
FORCE_INLINE
f32 hitbox_object_drag(const MapObject* const object) NO_EXCEPT
{
    return (object->flags & MAP_OBJECT_FLAG_LOCKED) ? 0.0f : object->drag;
}

/**
 * Collects the hitboxes around the player (every tick, before the player moves)
 *
 * @param HitboxList*               list            List
 * @param const MapEntitySource*    source          Objects
 * @param const ObjectBounds*       bounds          Model space box of the hitbox per object type
 * @param uint32                    bounds_version  Has to change with every change of the boxes
 * @param const MapEntityWorld*     entities        Living entities
 * @param f32                       x               Player x
 * @param f32                       z               Player z
 *
 * @return void
 */
inline
void hitbox_list_update(
    HitboxList* const __restrict list,
    const MapEntitySource* const __restrict source,
    const ObjectBounds* const __restrict bounds, uint32 bounds_version,
    const MapEntityWorld* const __restrict entities,
    f32 x, f32 z
) NO_EXCEPT
{
    if (!list->is_valid
        || list->objects_version != source->version
        || list->models_version != bounds_version
        || fabsf(x - list->center[0]) > HITBOX_LIST_MOVE_DISTANCE
        || fabsf(z - list->center[1]) > HITBOX_LIST_MOVE_DISTANCE
    ) {
        list->is_valid = true;
        list->objects_version = source->version;
        list->models_version = bounds_version;
        list->center[0] = x;
        list->center[1] = z;
        list->count = 0;

        for (int32 i = 0; i < source->count; ++i) {
            const MapObject* const object = &source->objects[i];
            if (!object->id || !(object->flags & MAP_OBJECT_FLAG_HITBOX) || source->brain_get(source->app, object->type)) {
                continue;
            }

            Hitbox hitbox;
            hitbox_create(&bounds[object->type], object->position, object->rotation, object->scale, &hitbox);
            hitbox.drag = hitbox_object_drag(object);
            hitbox.slot = i;
            hitbox_list_add(
                list, HITBOX_LIST_STATIC_MAX, &hitbox, x, z, HITBOX_LIST_DISTANCE + HITBOX_LIST_MOVE_DISTANCE
            );
        }

        list->static_count = list->count;
    }

    list->count = list->static_count;
    for (int32 i = 0; i < entities->count; ++i) {
        const MapEntity* const entity = &entities->entities[i];
        const MapObject* const object = &source->objects[entity->object_slot];

        // The object can be removed since the last update of the entities
        if (object->id != entity->object_id || !(object->flags & MAP_OBJECT_FLAG_HITBOX)) {
            continue;
        }

        f32 rotation[4] = {};
        SINCOSF(entity->yaw * 0.5f, rotation[1], rotation[3]);

        Hitbox hitbox;
        hitbox_create(&bounds[object->type], entity->position, rotation, object->scale, &hitbox);
        hitbox.drag = hitbox_object_drag(object);
        hitbox.slot = entity->object_slot;
        hitbox.is_entity = true;
        hitbox_list_add(list, (int32) ARRAY_COUNT(list->hitboxes), &hitbox, x, z, HITBOX_LIST_DISTANCE);
    }
}

#endif
