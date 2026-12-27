/**
 * Effect that happens once, e.g. the splash of a figure or the pieces of a destroyed voxel
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_EFFECT_H
#define COMS_PARTICLE_EFFECT_H

#include "../stdlib/Stdlib.h"
#include "skill/ParticleSkillSettings.h"

struct ParticleEffect {
    // [s], same clock as the renderer, 0 = no effect
    f64 start;

    // [world units]
    f32 position[3];

    // Speed + size relative to the default settings
    f32 strength;

    // Debris: height of the voxel above the ground [world units]
    f32 height;

    // sRGB 0xRRGGBB
    uint32 color;

    // @type ParticleKind (PARTICLE_BURST_BITS or PARTICLE_CAST_BITS)
    byte kind;
    byte glow;

    // Only for PARTICLE_CAST_BITS: type of the kind (particle_emitter_state_variant_set) + direction [rad], 0 = +z
    // They have the colors of their type
    byte variant;

    // Only for PARTICLE_AFFINITY_BITS, 0 = the one of the skill or the red ground warning
    // @type ParticleAffinity
    byte affinity;
    f32 yaw;

    // Only for PARTICLE_SKILL
    ParticleSkillSettings skill;
};

#endif
