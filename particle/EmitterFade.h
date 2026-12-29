/**
 * Visibility of particle + light emitters at the end of the distance up to which they are visible
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_EMITTER_FADE_H
#define COMS_PARTICLE_EMITTER_FADE_H

#include "../stdlib/Stdlib.h"
#include "../animation/Animation.h"
#include <math.h>
#include "ParticleConfig.h"

/**
 * Visibility of particles + lights at the end of their distance, eases in + out
 *
 * Dense emitters (fire, storm, fog) have many particles behind each other, they already look solid if every particle only
 * has a low opacity. The smooth step is squared so that they also start slowly.
 *
 * @param f32 rest      Remaining way until they are too far away [world units]
 * @param f32 distance  Distance up to which they are visible [world units]
 *
 * @return f32 0.0 (too far away) - 1.0
 */
inline
f32 particle_fade(f32 rest, f32 distance) NO_EXCEPT
{
    const f32 length = oms_min(oms_max(distance * EMITTER_FADE, EMITTER_FADE_LENGTH_MIN), distance * EMITTER_FADE_MAX);

    const f32 smooth = smoothstep(oms_clamp(rest / length, 0.0f, 1.0f));

    return smooth * smooth;
}

/**
 * Visibility of an emitter at the end of its distance
 *
 * @param const f32*    position    Position of the emitter
 * @param const f32*    camera      Camera position
 * @param f32           radius      Radius of the emitter, the distance starts at its border [world units]
 * @param f32           distance    Distance up to which it is visible [world units]
 *
 * @return f32 0.0 (too far away) - 1.0
 */
inline
f32 emitter_fade(const f32 position[3], const f32 camera[3], f32 radius, f32 distance) NO_EXCEPT
{
    const f32 x = position[0] - camera[0];
    const f32 y = position[1] - camera[1];
    const f32 z = position[2] - camera[2];

    return particle_fade(distance + radius - sqrtf(x * x + y * y + z * z), distance);
}

#endif
