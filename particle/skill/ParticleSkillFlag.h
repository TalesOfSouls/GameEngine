/**
 * On/off settings of a skill (ParticleSkillSettings::flags)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_FLAG_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_FLAG_H

#include "../../stdlib/Stdlib.h"

enum ParticleSkillFlag : byte {
    // The projectiles fly back to the figure, they hit everybody again on their way
    PARTICLE_SKILL_FLAG_RETURNING = 1 << 0,

    // Every second projectile, attack or jump has the second element, otherwise it is added at every hit
    PARTICLE_SKILL_FLAG_ALTERNATING = 1 << 1,
};

#endif
