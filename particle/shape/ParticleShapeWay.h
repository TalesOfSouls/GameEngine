/**
 * Way of a projectile of a skill: curves, spirals + hops between the points it hits
 *
 * A way is a list of legs, every point is reached at a fixed time. The position is a function of the time since the launch, therefore
 * the head, the trail + the loose particles behind it all use the same way. All positions are relative to the figure that uses the skill.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_WAY_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_WAY_H

#include "../../stdlib/Stdlib.h"
#include "../ParticleConfig.h"

// What happens at a point of a way
enum ParticleWayPoint : byte {
    PARTICLE_WAY_START,

    // The projectile flies on
    PARTICLE_WAY_PASS,
    PARTICLE_WAY_WALL,

    // Last hit
    PARTICLE_WAY_HIT,

    // Back in the hands of the figure
    PARTICLE_WAY_CAUGHT,
};

struct ParticleShapeWay {
    int32 legs;

    // legs + 1 points: position, ground below it [world units], time since the launch [s]
    v3_f32 points[PARTICLE_WAY_LEGS_MAX + 1];
    f32 grounds[PARTICLE_WAY_LEGS_MAX + 1];
    f32 times[PARTICLE_WAY_LEGS_MAX + 1];

    // @type ParticleWayPoint
    byte kinds[PARTICLE_WAY_LEGS_MAX + 1];

    // Control point of the curve + hops over the ground per leg
    v3_f32 controls[PARTICLE_WAY_LEGS_MAX];
    byte hops[PARTICLE_WAY_LEGS_MAX];

    // @type ParticleSkillPath
    byte path;

    // Size of the path [world units] + its angle at the start [rad]
    f32 swing;
    f32 phase;

    // Radius of the projectile, it doesn't sink into the ground [world units]
    f32 radius;

    // false = straight line with one leg
    bool is_curved;
};

#endif
