/**
 * Areas in which the particles of an emitter start
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_AREA_H
#define COMS_PARTICLE_AREA_H

#include "../stdlib/Stdlib.h"

// Shape of the area in which the particles start at random positions
enum ParticleArea : byte {
    // Radius = spread
    PARTICLE_AREA_CIRCLE,

    // width x depth around the emitter, rotated with the emitter
    PARTICLE_AREA_BOX,
    PARTICLE_AREA_COUNT,
};

#endif
