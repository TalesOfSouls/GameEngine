/**
 * Shapes of the skills: every PARTICLE_SKILL can also be a projectile, a beam, a wall, ... + groups of shapes with the same behavior
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SKILL_SHAPE_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SKILL_SHAPE_H

#include "../../stdlib/Stdlib.h"

// How a skill is delivered, the same skill can have different ones (e.g. because of a modification of the player)
// The emitter is always the figure that uses the skill, stored in the maps -> new ones have to be added at the end
enum ParticleSkillShape : byte {
    // The own effect of the skill
    PARTICLE_SHAPE_OWN,
    PARTICLE_SHAPE_PROJECTILE,

    // Several ones next to each other to the same target
    PARTICLE_SHAPE_VOLLEY,
    PARTICLE_SHAPE_SKY_PROJECTILE,
    PARTICLE_SHAPE_BEAM,
    PARTICLE_SHAPE_CONE,

    // Whole circle around the target
    PARTICLE_SHAPE_SKY_AREA,
    PARTICLE_SHAPE_GROUND_AREA,

    // Across the direction of the figure
    PARTICLE_SHAPE_WALL,

    // Runs over the ground from the figure to the target
    PARTICLE_SHAPE_LINE,
    PARTICLE_SHAPE_FAN,
    PARTICLE_SHAPE_SHIELD,

    // Single attacks into all directions around the figure at the same time
    PARTICLE_SHAPE_RING_ATTACKS,
    PARTICLE_SHAPE_TARGET,

    // Single hits at random places around the target
    PARTICLE_SHAPE_SCATTER,

    // The same as the shapes above but nothing flies, the element runs over the ground
    PARTICLE_SHAPE_GROUND_PROJECTILE,
    PARTICLE_SHAPE_GROUND_VOLLEY,
    PARTICLE_SHAPE_GROUND_BEAM,
    PARTICLE_SHAPE_GROUND_CONE,
    PARTICLE_SHAPE_GROUND_FAN,
    PARTICLE_SHAPE_GROUND_RING,

    // Stays on the ground behind the figure
    PARTICLE_SHAPE_TRAIL,

    // Circle on the ground that spreads out from the figure
    PARTICLE_SHAPE_NOVA,

    // Surrounds the figure on the ground until it is turned off, nothing stays behind the figure
    PARTICLE_SHAPE_AURA,

    // Jumps from one target to the next one close to it (target/ParticleTargetsChoose.h)
    PARTICLE_SHAPE_CHAIN,

    // Several projectiles come out of every hit + fly to the next targets
    PARTICLE_SHAPE_MULTIPLIER,
    PARTICLE_SHAPE_COUNT,
};

#define PARTICLE_SHAPE_BIT(shape) (1U << (shape))
#define PARTICLE_SHAPE_JUMPING_BITS (PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_CHAIN) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_MULTIPLIER))

// Shapes with something that flies or runs from one place to another
#define PARTICLE_SHAPE_FLYING_BITS \
    (PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_PROJECTILE) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_VOLLEY) \
        | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_FAN) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_RING_ATTACKS) | PARTICLE_SHAPE_JUMPING_BITS)
#define PARTICLE_SHAPE_SKY_BITS (PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_SKY_PROJECTILE) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_SKY_AREA))
#define PARTICLE_SHAPE_RUNNING_BITS \
    (PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_GROUND_PROJECTILE) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_GROUND_VOLLEY) \
        | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_GROUND_FAN) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_GROUND_RING))
#define PARTICLE_SHAPE_BEAM_BITS \
    (PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_BEAM) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_GROUND_BEAM) \
        | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_LINE))

// Shapes whose projectiles have their own way (ParticleTargets::lanes), only the flying ones can leave the ground
#define PARTICLE_SHAPE_LANE_BITS (PARTICLE_SHAPE_FLYING_BITS & ~PARTICLE_SHAPE_JUMPING_BITS)
#define PARTICLE_SHAPE_WAY_BITS (PARTICLE_SHAPE_LANE_BITS | PARTICLE_SHAPE_RUNNING_BITS)

// Shapes that can flow from the target to the figure (PARTICLE_SKILL_FLAG_REVERSED)
#define PARTICLE_SHAPE_REVERSE_BITS \
    (PARTICLE_SHAPE_WAY_BITS | PARTICLE_SHAPE_BEAM_BITS \
        | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_CONE) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_GROUND_CONE))

// Shapes with single hits, something can happen there (explosion, second skill, ...)
#define PARTICLE_SHAPE_HIT_BITS \
    (PARTICLE_SHAPE_WAY_BITS | PARTICLE_SHAPE_JUMPING_BITS | PARTICLE_SHAPE_SKY_BITS | PARTICLE_SHAPE_BEAM_BITS \
        | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_TARGET) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_SCATTER) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_GROUND_AREA))

// They stay with the figure until they are turned off, nothing can be repeated
#define PARTICLE_SHAPE_ENDLESS_BITS (PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_TRAIL) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_AURA))

// These ones last longer if they are channeled, all others start again
#define PARTICLE_SHAPE_LASTING_BITS \
    (PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_BEAM) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_CONE) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_WALL) \
        | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_SHIELD) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_GROUND_BEAM))

// The direction of the figure doesn't matter
#define PARTICLE_SHAPE_ROUND_BITS \
    (PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_SHIELD) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_RING_ATTACKS) \
        | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_GROUND_RING) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_NOVA) | PARTICLE_SHAPE_ENDLESS_BITS)

#endif
