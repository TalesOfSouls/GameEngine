/**
 * Colors of the affinities
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_AFFINITY_LOOK_H
#define COMS_PARTICLE_SKILL_PARTICLE_AFFINITY_LOOK_H

#include "../../stdlib/Stdlib.h"
#include "ParticleAffinity.h"
#include "ParticleElement.h"

struct ParticleAffinityLook {
    // What the parts consist of
    // @type ParticleElement
    byte element;

    // 1 = it consists of light, it lights up its surroundings
    byte glow;
    uint32 color_start;
    uint32 color_end;
};

// Index = ParticleAffinity
static const ParticleAffinityLook PARTICLE_AFFINITY_LOOKS[PARTICLE_AFFINITY_COUNT] = {
    {},
    {PARTICLE_ELEMENT_FIRE, 1, 0xFFD868, 0xFF4808},
    {PARTICLE_ELEMENT_WATER, 1, 0xD8F6FF, 0x1C78D8},
    {PARTICLE_ELEMENT_EARTH, 0, 0xA08A68, 0x5E4A34},
    {PARTICLE_ELEMENT_LIGHTNING, 1, 0xF4F8FF, 0x6090FF},
    {PARTICLE_ELEMENT_POISON, 1, 0xC8F040, 0x4C9410},
    {PARTICLE_ELEMENT_HOLY, 1, 0xFFFFE8, 0xFFD060},
    {PARTICLE_ELEMENT_BLADES, 0, 0xE8ECF4, 0x8C94A4},
    {PARTICLE_ELEMENT_ARCANE, 1, 0xECC0FF, 0x7030FF},
    {PARTICLE_ELEMENT_NATURE, 0, 0x8CC848, 0x3E6A24},
    {PARTICLE_ELEMENT_SHADOW, 1, 0xE04090, 0x5A0A4C},
};

#endif
