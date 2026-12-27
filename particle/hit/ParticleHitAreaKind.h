/**
 * Shapes of the area in which a skill hits
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_HIT_PARTICLE_HIT_AREA_KIND_H
#define COMS_PARTICLE_HIT_PARTICLE_HIT_AREA_KIND_H

#include "../../stdlib/Stdlib.h"

// Shape of the area in which a skill hits (ParticleHitArea.h)
enum ParticleHitAreaKind : byte {
    // The areas of the visual effect
    PARTICLE_HIT_AREA_EFFECT,

    // The skill is only an effect
    PARTICLE_HIT_AREA_NONE,

    // One area instead of the ones of the visual effect
    PARTICLE_HIT_AREA_CIRCLE,
    PARTICLE_HIT_AREA_CONE,
    PARTICLE_HIT_AREA_LINE,
    PARTICLE_HIT_AREA_COUNT,

    // Line across the direction of the skill, only for the visual effects
    PARTICLE_HIT_AREA_WALL = PARTICLE_HIT_AREA_COUNT,
};

#endif
