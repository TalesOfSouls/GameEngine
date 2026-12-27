/**
 * Figures + walls that are hit by the projectiles of a skill (particle_skill_has_targets)
 *
 * Lanes: projectiles that fly through figures, turn to them or bounce off walls have a list of points they reach one after the other.
 *
 * Jumps (PARTICLE_SHAPE_CHAIN + PARTICLE_SHAPE_MULTIPLIER): all hits are a tree: hit 0 is the target of the figure, every hit has particle_shape_multiplier children. A chain is a tree with
 * one child per hit. The figures are chosen once per cast because the order must not change while the skill is on its way,
 * afterwards only the positions follow the figures. The owner of the figures (e.g. the map) does both.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_TARGET_PARTICLE_TARGETS_H
#define COMS_PARTICLE_TARGET_PARTICLE_TARGETS_H

#include "../../stdlib/Stdlib.h"
#include "../ParticleConfig.h"
#include "ParticleTarget.h"

static_assert(PARTICLE_TARGETS_MAX <= 32, "Every figure needs a bit in particle_targets_choose");

// The hit has no target, its projectile + everything after it doesn't exist
#define PARTICLE_TARGET_NONE 0xFF

// Step of a lane that is a point of ParticleTargets::points and not a figure, the lower bits are its index
#define PARTICLE_LANE_POINT 0xF0

struct ParticleTargets {
    // 0 = there is nobody, the skill hits places around its target
    int32 count;
    ParticleTarget targets[PARTICLE_TARGETS_MAX];

    // Index in targets per direction of the cast (ParticleSkillMirror) + hit, only for PARTICLE_SHAPE_JUMPING_BITS
    byte hits[PARTICLE_SKILL_DIRECTIONS_MAX][PARTICLE_SHAPE_HITS_MAX];

    // Way of every projectile (direction * number of projectiles + projectile): indices in targets or PARTICLE_LANE_POINT + index in points
    // The first unused step is PARTICLE_TARGET_NONE, only for PARTICLE_SHAPE_WAY_BITS
    byte lanes[PARTICLE_LANES_MAX][PARTICLE_LANE_STEPS_MAX];

    // Relative to the position of the emitter [world units], the owner adds the walls (particle_targets_lane_wall_add)
    byte wall_counts[PARTICLE_LANES_MAX];
    f32 points[PARTICLE_LANES_MAX][PARTICLE_LANE_POINTS_MAX][3];
};

#endif
