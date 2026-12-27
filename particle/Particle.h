/**
 * Particle as it is uploaded to the gpu
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_H
#define COMS_PARTICLE_H

#include "../stdlib/Stdlib.h"

// Same layout as Particle in the shader (particle.vs)
struct Particle {
    // xyz = world position, w = size
    f32 position[4];

    // linear rgb + alpha
    f32 color[4];

    // x = rotation, y = ParticleFlag
    f32 params[4];
};

#endif
