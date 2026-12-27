/**
 * On/off settings of a particle emitter (ParticleEmitterState::flags)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_EMITTER_FLAG_H
#define COMS_PARTICLE_EMITTER_FLAG_H

#include "../stdlib/Stdlib.h"

enum ParticleEmitterFlag : byte {
    PARTICLE_EMITTER_FLAG_ON = 1 << 0,

    // The particles only add light, otherwise they cover the background + are lit by the suns
    PARTICLE_EMITTER_FLAG_GLOW = 1 << 1,

    // The rate is the amount per square meter of the area, the density doesn't depend on the size of the area
    PARTICLE_EMITTER_FLAG_PER_AREA = 1 << 2,

    // The wind of the weather moves the particles, otherwise the own wind of the emitter replaces it
    PARTICLE_EMITTER_FLAG_WEATHER_WIND = 1 << 3,

    // The particles light up their surroundings (particle_emitter_lights)
    PARTICLE_EMITTER_FLAG_ILLUMINATING = 1 << 4,

    // Bubbles in a liquid pop at its surface, otherwise they leave it and rise further
    PARTICLE_EMITTER_FLAG_SURFACE_LIMITED = 1 << 5,

    // The particles follow the figure at the position of the emitter, only for PARTICLE_SPELL_BITS
    PARTICLE_EMITTER_FLAG_ATTACHED = 1 << 6,
};

#endif
