/**
 * Default sizes of the shapes
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_LOOK_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_LOOK_H

#include "../../stdlib/Stdlib.h"
#include "ParticleSkillShape.h"

// Settings of a shape, they replace the ones of the skill
struct ParticleShapeLook {
    // Duration, 0 = the one of the skill [s]
    f32 life;

    // Radius of the area or of one hit, 0 = the one of the skill [world units]
    f32 spread;

    // Fall or height of the parts, PARTICLE_SHAPE_JUMPING_BITS: max. distance between two targets [world units]
    f32 height;

    // Radius of a projectile [world units]
    f32 size;

    // Values for distance + parts = 0
    f32 distance;
    int32 parts;

    // Only for PARTICLE_SHAPE_MULTIPLIER, value for generations = 0
    int32 generations = 0;
};

// Index = ParticleSkillShape
static const ParticleShapeLook PARTICLE_SHAPE_LOOKS[PARTICLE_SHAPE_COUNT] = {
    {},
    {2.8f, 1.2f, 1.5f, 0.2f, 7.0f, 1},
    {3.4f, 0.8f, 1.5f, 0.15f, 7.0f, 5},
    {2.8f, 1.9f, 8.0f, 0.34f, 7.0f, 1},
    {3.0f, 0.8f, 1.5f, 0.12f, 7.0f, 1},
    {2.8f, 0.8f, 1.5f, 0.16f, 5.0f, 1},
    {4.2f, 2.8f, 8.0f, 0.18f, 7.0f, 16},
    {3.6f, 2.8f, 1.9f, 0.18f, 7.0f, 9},
    {5.0f, 3.2f, 2.2f, 0.18f, 4.0f, 13},
    {3.4f, 1.3f, 1.3f, 0.16f, 7.0f, 9},
    {2.8f, 0.7f, 1.5f, 0.15f, 6.0f, 7},
    {5.0f, 1.25f, 1.75f, 0.14f, 1.0f, 12},
    {4.0f, 0.9f, 1.5f, 0.15f, 3.5f, 8},
    {0.0f, 0.0f, 1.8f, 0.18f, 6.0f, 1},
    {4.8f, 3.2f, 6.0f, 0.18f, 7.0f, 7},
    {2.8f, 1.2f, 1.5f, 0.2f, 7.0f, 1},
    {3.4f, 0.8f, 1.3f, 0.16f, 7.0f, 5},
    {3.2f, 0.9f, 1.1f, 0.16f, 7.0f, 1},
    {3.2f, 0.8f, 1.5f, 0.16f, 5.0f, 5},
    {3.0f, 0.7f, 1.3f, 0.15f, 6.0f, 7},
    {3.6f, 0.9f, 1.3f, 0.15f, 4.5f, 8},
    {5.0f, 0.8f, 0.7f, 0.16f, 6.0f, 1},
    {3.4f, 0.8f, 1.3f, 0.16f, 4.5f, 5},
    {6.0f, 2.4f, 0.65f, 0.12f, 1.0f, 10},

    // The time of the jumps is added to the duration (particle_emitter_state_prepare)
    {2.3f, 0.8f, 4.0f, 0.16f, 5.0f, 5},
    {2.3f, 0.8f, 4.0f, 0.18f, 5.0f, 2, 3},
};

#endif
