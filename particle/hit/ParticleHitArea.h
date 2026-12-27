/**
 * Hit areas of the skills: where a figure is hit, independent of the particles
 *
 * By default the areas are the ones of the visual effect (particle_spell_areas in spell/ParticleSpellCreate.h creates them together with the skill).
 * ParticleSkillSettings::hit_area, hit_length, hit_width + hit_offset change them without changing the effect.
 * The game uses the areas to find the figures that are hit, the editor draws them.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_HIT_PARTICLE_HIT_AREA_H
#define COMS_PARTICLE_HIT_PARTICLE_HIT_AREA_H

#include "../../stdlib/Stdlib.h"

struct ParticleHitArea {
    // Center of the circle, tip of the cone or middle of the side at which the line starts, on the ground [world units]
    f32 position[3];

    // Horizontal direction of the cone or the line (x, z), length = 1
    f32 direction[2];

    // Radius of the circle + the cone or length of the line [world units]
    f32 length;

    // Cone: half of its angle [rad], line: width [world units]
    f32 width;

    // Time until the area hits + until it ends, both are negative afterwards [s]
    f32 start;
    f32 end;

    // It doesn't change as long as the skill is active, a figure is only hit once by the same area
    uint32 id;

    // @type ParticleHitAreaKind (PARTICLE_HIT_AREA_CIRCLE, _CONE or _LINE)
    byte kind;

    // @type ParticleHitAreaUse
    byte use;
};

// Output for the areas of a skill
struct ParticleHitAreas {
    ParticleHitArea* areas;
    int32 count;
    int32 max;

    // Time since the start of the current cast [s]
    f32 age;
};

#endif
