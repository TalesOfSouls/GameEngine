/**
 * Ways of the projectiles of a skill
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_PATH_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_PATH_H

#include "../../stdlib/Stdlib.h"

// How a projectile moves around its straight way
enum ParticleSkillPath : byte {
    PARTICLE_PATH_STRAIGHT,

    // The projectiles circle around each other
    PARTICLE_PATH_SPIRAL,

    // From side to side
    PARTICLE_PATH_WAVE,
    PARTICLE_PATH_COUNT,
};

#endif
