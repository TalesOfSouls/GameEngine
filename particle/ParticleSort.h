/**
 * Order in which the particles are drawn
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SORT_H
#define COMS_PARTICLE_SORT_H

#include "../stdlib/Stdlib.h"
#include "../sort/RadixSort.h"
#include "Particle.h"
#include "ParticleFlag.h"

/**
 * Moves the particles on the other side of the liquid surfaces (seen from the camera) to the front of the list
 *
 * The surfaces are transparent + write depth. The particles behind them have to be drawn before them, the particles in
 * front of them afterwards, otherwise the surface or the backdrop of the liquid covers them.
 *
 * @param Particle* particles           Particles, their order changes (particles_sort both parts afterwards)
 * @param int32     count               Number of particles
 * @param bool      is_camera_submerged The camera is inside of a liquid
 *
 * @return int32 Number of particles behind the surfaces
 */
inline
int32 particles_surface_split(Particle* const particles, int32 count, bool is_camera_submerged) NO_EXCEPT
{
    int32 behind = 0;
    for (int32 i = 0; i < count; ++i) {
        const bool is_submerged = ((uint32) particles[i].params[1] & PARTICLE_FLAG_SUBMERGED) != 0;
        if (is_submerged == is_camera_submerged) {
            continue;
        }

        const Particle particle = particles[i];
        particles[i] = particles[behind];
        particles[behind++] = particle;
    }

    return behind;
}

/**
 * Orders the particles of all emitters from the farthest to the nearest one
 *
 * They are transparent -> a particle has to be drawn after everything behind it, also if that belongs to another emitter
 * (otherwise e.g. fog behind a fire covers its flames).
 *
 * @param const Particle*   particles   Particles
 * @param int32             count       Number of particles (max. 65536)
 * @param const f32*        camera      Camera position
 * @param uint32*           order       Scratch memory (2 * count values)
 * @param Particle*         out         Output (count particles)
 *
 * @return void
 */
inline
void particles_sort(
    const Particle* const __restrict particles, int32 count,
    const f32 camera[3],
    uint32* const __restrict order,
    Particle* const __restrict out
) NO_EXCEPT
{
    ASSERT_TRUE(count <= 65536);

    for (int32 i = 0; i < count; ++i) {
        const f32 x = particles[i].position[0] - camera[0];
        const f32 y = particles[i].position[1] - camera[1];
        const f32 z = particles[i].position[2] - camera[2];
        const f32 distance2 = x * x + y * y + z * z;

        // The bits of positive floats have the same order as their values, the upper 16 bits (without the sign) are
        // exact to 0.2 % of the distance. Inverted -> the farthest particle is the first one
        uint32 bits;
        memcpy(&bits, &distance2, sizeof(bits));
        order[i] = ((0xFFFF - (bits >> 15)) << 16) | (uint32) i;
    }

    radixsort_key16(order, order + count, count);

    for (int32 i = 0; i < count; ++i) {
        out[i] = particles[order[i] & 0xFFFF];
    }
}

#endif
