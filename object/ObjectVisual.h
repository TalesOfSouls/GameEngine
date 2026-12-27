/**
 * Look of an object instance that depends on its state (e.g. light on/off), the model stays the same
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_OBJECT_VISUAL_H
#define COMS_OBJECT_VISUAL_H

#include "../stdlib/Stdlib.h"

// Visual state of an object instance (computed by the entity class from the state bytes, part of the render data)
enum ObjectVisualFlag : uint32 {
    // Emissive materials are not emissive
    OBJECT_VISUAL_NO_EMISSIVE = 1 << 0,

    // No particles
    OBJECT_VISUAL_NO_PARTICLES = 1 << 1,

    // The lights of the model are off
    OBJECT_VISUAL_NO_LIGHTS = 1 << 2,

    // Drawn in the highlight color (debug views)
    OBJECT_VISUAL_HIGHLIGHT = 1 << 3,

    // The model isn't drawn
    OBJECT_VISUAL_HIDDEN = 1 << 4,

    // The object doesn't throw a shadow
    OBJECT_VISUAL_NO_SHADOW = 1 << 5,
};

#define OBJECT_VISUAL_OFF (OBJECT_VISUAL_NO_EMISSIVE | OBJECT_VISUAL_NO_PARTICLES | OBJECT_VISUAL_NO_LIGHTS)

struct ObjectVisual {
    // Linear rgb multiplier of the emissive materials, particles and lights
    f32 tint[3];

    // Multiplier of the emissive materials, particles and light intensity
    f32 brightness;

    // Animation speed (1 = authored speed)
    f32 anim_speed;

    // Visibility of the model + its lights and of its particles at the end of the visible distance (0.0 - 1.0)
    f32 fade;
    f32 particle_fade;

    // @type ObjectVisualFlag
    uint32 flags;
};

/**
 * Default visual state (no class)
 *
 * @param ObjectVisual* visual Visual state
 *
 * @return void
 */
FORCE_INLINE
void object_visual_default(ObjectVisual* const visual) NO_EXCEPT
{
    visual->tint[0] = 1.0f;
    visual->tint[1] = 1.0f;
    visual->tint[2] = 1.0f;
    visual->brightness = 1.0f;
    visual->anim_speed = 1.0f;
    visual->fade = 1.0f;
    visual->particle_fade = 1.0f;
    visual->flags = 0;
}

#endif
