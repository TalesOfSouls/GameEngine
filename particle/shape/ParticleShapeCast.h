/**
 * One cast of a skill with a shape: hits + the settings of a part of it
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_CAST_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_CAST_H

#include "../../stdlib/Stdlib.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitter.h"
#include "../spell/ParticleSpell.h"

// One spell that is a part of a shape
struct ParticleShapePart {
    ParticleEmitter emitter;
    ParticleSpell spell;
};

// Place where something of the skill hits
struct ParticleShapeHit {
    // Relative to the figure, height of the ground below it [world units]
    v3_f32 position;
    f32 ground;

    // Direction of the projectile, length = 1
    v3_f32 direction;

    // Time since the cast [s]
    f32 time;

    // Number of the hit, it doesn't change while the skill is active
    int32 index;
    uint32 hash;
};

// One cast of a skill with a shape into one direction
struct ParticleShapeCast {
    // Direction of the cast (ParticleSkillMirror)
    int32 direction;

    // The skill with its second element, ParticleSkillSecondUse of it
    bool has_second;
    bool is_alternating;
    ParticleShapePart second;

    // Everything that happens at the hits is added after the shape (particle_shape_hits_effects)
    int32 hit_count;
    ParticleShapeHit hits[PARTICLE_SHAPE_HITS_MAX];
};

#endif
