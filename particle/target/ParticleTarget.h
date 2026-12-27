/**
 * Figure that can be hit by the projectiles of a skill
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_TARGET_PARTICLE_TARGET_H
#define COMS_PARTICLE_TARGET_PARTICLE_TARGET_H

#include "../../stdlib/Stdlib.h"

struct ParticleTarget {
    // Feet of the figure [world units]
    f32 position[3];

    // Height of the point that is hit above the feet [world units]
    f32 center;

    // Defined by the owner, e.g. the slot of the object
    uint32 id;
};

#endif
