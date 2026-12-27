/**
 * Directions in which a skill is cast at the same time
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_MIRROR_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_MIRROR_H

#include "../../stdlib/Stdlib.h"

// Additional directions of a cast
enum ParticleSkillMirror : byte {
    PARTICLE_MIRROR_NONE,
    PARTICLE_MIRROR_BACK,
    PARTICLE_MIRROR_SIDES,
    PARTICLE_MIRROR_ALL,
    PARTICLE_MIRROR_COUNT,
};

#endif
