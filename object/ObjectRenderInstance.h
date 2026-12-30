/**
 * Visible object or living entity of a map, input of the renderer (created by the update thread)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_OBJECT_RENDER_INSTANCE_H
#define COMS_OBJECT_RENDER_INSTANCE_H

#include "../stdlib/Stdlib.h"
#include "../animation/SlotAnimator.h"
#include "../physics/collision/Hitbox.h"
#include "ObjectVisual.h"

struct ObjectRenderInstance {
    // Column major 4x3 (the last row is 0 0 0 1): model space (object model voxels) -> world space
    f32 model[12];

    // Model of the object type
    uint32 model_id;

    // Seed of the object (e.g. animation phase, so placed objects don't animate in sync)
    uint32 flags;

    // Look of the object from its custom entity state (light on/off, tint, animation speed, ...)
    ObjectVisual visual;

    // Animation of a living entity
    SlotAnimationState animation;

    // The object is visible up to this distance [world units]
    f32 visible_distance;

    // World space box (picking, debug views)
    f32 hitbox_min[3];
    f32 hitbox_max[3];

    // Hitbox that blocks the player, only valid if the object has one (MAP_OBJECT_FLAG_HITBOX)
    Hitbox hitbox;
    uint32 has_hitbox;

    // 1 = living entity, 0 = static map object
    uint32 entity;

    // Object with its own material: index in the materials of the app + the shape that replaces the model (defined by the app)
    uint32 material;
    uint32 material_shape;

    // Cloth: index in the cloths of the app
    uint32 cloth;

    // Rope or chain: index in the ropes of the app
    uint32 rope;

    // Section colors that differ from the model: index in the section colors of the app
    uint32 sections;
};

// ObjectRenderInstance::material of all other objects
#define OBJECT_MATERIAL_NONE 0xFFFFFFFF

// ObjectRenderInstance::sections of the objects with the colors of their model
#define OBJECT_SECTIONS_NONE 0xFFFFFFFF

// ObjectRenderInstance::cloth of all other objects
#define OBJECT_CLOTH_NONE 0xFFFFFFFF

// ObjectRenderInstance::rope of all other objects
#define OBJECT_ROPE_NONE 0xFFFFFFFF

#endif
