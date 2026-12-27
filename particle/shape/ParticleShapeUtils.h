/**
 * Values of a shape that only depend on its settings: distance, number of parts + hits
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_UTILS_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_UTILS_H

#include "../../stdlib/Stdlib.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterState.h"
#include "../ParticleKind.h"
#include "ParticleShapeLook.h"
#include "ParticleSkillShape.h"

// Way from the figure to the target of a skill with a shape [world units]
FORCE_INLINE
f32 particle_shape_distance(const ParticleEmitterState* const state) NO_EXCEPT
{
    return state->skill.distance > 0.0f ? state->skill.distance : PARTICLE_SHAPE_LOOKS[state->skill.shape].distance;
}

FORCE_INLINE
int32 particle_shape_parts(const ParticleEmitterState* const state) NO_EXCEPT
{
    return state->skill.parts
        ? oms_min((int32) state->skill.parts, PARTICLE_SHAPE_PARTS_MAX)
        : PARTICLE_SHAPE_LOOKS[state->skill.shape].parts;
}

FORCE_INLINE
bool particle_shape_is_jumping(const ParticleEmitterState* const state) NO_EXCEPT
{
    return state->kind == PARTICLE_SKILL
        && state->skill.shape < PARTICLE_SHAPE_COUNT
        && ((PARTICLE_SHAPE_JUMPING_BITS >> state->skill.shape) & 1U);
}

// Max. distance between two targets of PARTICLE_SHAPE_JUMPING_BITS [world units]
FORCE_INLINE
f32 particle_shape_jump(const ParticleEmitterState* const state) NO_EXCEPT
{
    return state->skill.jump > 0.0f
        ? oms_clamp(state->skill.jump, 0.5f, PARTICLE_SHAPE_JUMP_MAX)
        : PARTICLE_SHAPE_LOOKS[state->skill.shape].height;
}

// Number of projectiles that come out of every hit, a chain never becomes more
FORCE_INLINE
int32 particle_shape_multiplier(const ParticleEmitterState* const state) NO_EXCEPT
{
    return state->skill.shape == PARTICLE_SHAPE_CHAIN ? 1 : particle_shape_parts(state);
}

// Number of jumps after the first hit
FORCE_INLINE
int32 particle_shape_generations(const ParticleEmitterState* const state) NO_EXCEPT
{
    if (state->skill.shape == PARTICLE_SHAPE_CHAIN) {
        return particle_shape_parts(state) - 1;
    }

    return state->skill.generations
        ? oms_min(
            (int32) state->skill.generations,
            PARTICLE_SHAPE_GENERATIONS_MAX
        ) : PARTICLE_SHAPE_LOOKS[state->skill.shape].generations;
}

/**
 * Number of hits of a skill that jumps, the children of hit i are the hits i * multiplier + 1 to i * multiplier + multiplier
 *
 * @param const ParticleEmitterState* state Settings (PARTICLE_SHAPE_JUMPING_BITS)
 *
 * @return int32 1 - PARTICLE_SHAPE_HITS_MAX
 */
inline
int32 particle_shape_hits(const ParticleEmitterState* const state) NO_EXCEPT
{
    const int32 multiplier = particle_shape_multiplier(state);
    const int32 generations = particle_shape_generations(state);
    int32 count = 1;
    int32 projectiles = 1;
    for (int32 i = 0; i < generations && count < PARTICLE_SHAPE_HITS_MAX; ++i) {
        projectiles *= multiplier;
        count += projectiles;
    }

    return oms_min(count, PARTICLE_SHAPE_HITS_MAX);
}

/**
 * Time a part of a shape needs for its way
 *
 * @param f32 length    Way [world units]
 * @param f32 speed     Speed without the factor [world units/s]
 * @param f32 factor    Factor of the speed (particle_skill_speed)
 *
 * @return f32 [s]
 */
FORCE_INLINE
f32 particle_shape_way_time(f32 length, f32 speed, f32 factor) NO_EXCEPT
{
    return oms_clamp(length / (speed * factor), 0.05f, PARTICLE_SHAPE_FLIGHT_MAX / oms_min(factor, 1.0f));
}

#endif
