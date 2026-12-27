/**
 * Places at which a skill happens
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_PLACE_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_PLACE_H

#include "../../stdlib/Stdlib.h"

// Place of a skill: around the figure that uses it, at a target in front of it or from the figure forwards
enum ParticleSkillPlace : byte {
    PARTICLE_SKILL_PLACE_FIGURE,
    PARTICLE_SKILL_PLACE_TARGET,
    PARTICLE_SKILL_PLACE_FORWARD,
};

#endif
