/**
 * Light of a light or particle emitter + the flickering of flames
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_LIGHT_EMITTER_LIGHT_H
#define COMS_LIGHT_EMITTER_LIGHT_H

#include "../stdlib/Stdlib.h"
#include <math.h>

// Flames: the light flickers by this part of its brightness + moves by this part of its range
#define LIGHT_FLAME_FLICKER 0.15f
#define LIGHT_FLAME_MOVEMENT 0.008f

// Light with the values the renderer needs
struct EmitterLight {
    f32 position[3];

    // Linear color * intensity
    f32 color[3];
    f32 range;

    // Radius^2 of the area the light comes from, 0 = point light
    f32 softness;
};

/**
 * Movement of the light of a flame
 *
 * Every value has two waves without a common period -> the movement never repeats visibly
 *
 * @param f64   time    Time + phase of the flame [s]
 * @param f32   size    Max. horizontal movement [world units]
 * @param f32*  offset  Output: movement [world units]
 *
 * @return f32 Factor of the brightness
 */
inline
f32 light_flame(f64 time, f32 size, f32 offset[3]) NO_EXCEPT
{
    offset[0] = size * (f32) (0.6 * sin(time * 5.3) + 0.4 * sin(time * 12.7 + 1.0));
    offset[1] = size * (f32) (0.4 * sin(time * 7.9) + 0.3 * sin(time * 17.3 + 2.0));
    offset[2] = size * (f32) (0.6 * sin(time * 6.1 + 3.0) + 0.4 * sin(time * 14.9));

    return 1.0f + LIGHT_FLAME_FLICKER * (f32) (0.6 * sin(time * 11.3) + 0.4 * sin(time * 27.1));
}

#endif
