/**
 * Reasons for a hit area
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_HIT_PARTICLE_HIT_AREA_USE_H
#define COMS_PARTICLE_HIT_PARTICLE_HIT_AREA_USE_H

#include "../../stdlib/Stdlib.h"

// What happens to the figures in the area
enum ParticleHitAreaUse : byte {
    // The skill itself, the settings of the hit area can replace it
    PARTICLE_HIT_USE_SKILL,

    // ParticleSkillSettings::explosion, ground_time, push + second_skill at every hit
    PARTICLE_HIT_USE_EXPLOSION,
    PARTICLE_HIT_USE_GROUND,
    PARTICLE_HIT_USE_PUSH,
    PARTICLE_HIT_USE_SECOND,
    PARTICLE_HIT_USE_COUNT,
};

#endif
