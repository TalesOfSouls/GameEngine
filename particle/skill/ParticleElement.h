/**
 * Elements that the shapes of the skills consist of
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_ELEMENT_H
#define COMS_PARTICLE_SKILL_PARTICLE_ELEMENT_H

#include "../../stdlib/Stdlib.h"

// What a skill consists of, the shapes are built with it
enum ParticleElement : byte {
    PARTICLE_ELEMENT_FIRE,
    PARTICLE_ELEMENT_ICE,
    PARTICLE_ELEMENT_LIGHTNING,
    PARTICLE_ELEMENT_HOLY,
    PARTICLE_ELEMENT_SHADOW,
    PARTICLE_ELEMENT_NATURE,
    PARTICLE_ELEMENT_POISON,
    PARTICLE_ELEMENT_WATER,
    PARTICLE_ELEMENT_BLOOD,
    PARTICLE_ELEMENT_ARCANE,
    PARTICLE_ELEMENT_WIND,

    // Matter, these ones don't glow
    PARTICLE_ELEMENT_EARTH,
    PARTICLE_ELEMENT_BONE,
    PARTICLE_ELEMENT_ARROWS,
    PARTICLE_ELEMENT_BLADES,
};

#endif
