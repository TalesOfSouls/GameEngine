/**
 * Affinities that change the element of a skill
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_AFFINITY_H
#define COMS_PARTICLE_SKILL_PARTICLE_AFFINITY_H

#include "../../stdlib/Stdlib.h"
#include "../ParticleKind.h"

// Damage or magic of a skill, it replaces the original one (e.g. because of a modification of the player)
// Stored in the maps -> new ones have to be added at the end
enum ParticleAffinity : byte {
    // The original one of the skill
    PARTICLE_AFFINITY_OWN,
    PARTICLE_AFFINITY_FIRE,
    PARTICLE_AFFINITY_WATER,
    PARTICLE_AFFINITY_EARTH,
    PARTICLE_AFFINITY_LIGHTNING,
    PARTICLE_AFFINITY_POISON,
    PARTICLE_AFFINITY_HOLY,
    PARTICLE_AFFINITY_PHYSICAL,
    PARTICLE_AFFINITY_ARCANE,
    PARTICLE_AFFINITY_PLANT,
    PARTICLE_AFFINITY_CORRUPT,
    PARTICLE_AFFINITY_COUNT,
};

// Kinds with a replaceable element, the skills + the areas on the ground that warn of them
#define PARTICLE_AFFINITY_BITS (PARTICLE_BIT(PARTICLE_SKILL) | PARTICLE_BIT(PARTICLE_WARNING))

#endif
