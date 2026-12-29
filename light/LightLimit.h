/**
 * Limit of the point lights per frame: lights fade out before they are dropped
 *
 * Only the nearest lights can be used. Many lights only exist for a moment (particles) or move, the number of lights
 * changes all the time -> a light at the end of the list would be dropped + added again every few frames.
 *
 * All lights fade out towards one radius around the camera. The radius keeps a part of the list free + only moves slowly,
 * it doesn't grow while the number of lights goes up and down.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_LIGHT_LIGHT_LIMIT_H
#define COMS_LIGHT_LIGHT_LIMIT_H

#include "../stdlib/Stdlib.h"
#include "../animation/Animation.h"
#include "../sort/RadixSort.h"

// This part of the list stays free for lights that only exist for a moment (1 / n)
#define LIGHT_LIMIT_RESERVE 8

// The lights fade out over the last part of the radius (0.0 - 1.0)
#define LIGHT_LIMIT_FADE 0.2f

// The radius shrinks within about this time [s]
#define LIGHT_LIMIT_SHRINK 0.5f

// The radius grows by this part of itself per second after there was room for more lights for some time [s]
// A new light needs FADE / GROWTH seconds until it has its full brightness
#define LIGHT_LIMIT_GROWTH 0.15f
#define LIGHT_LIMIT_GROWTH_DELAY 1.5

// A longer time between two frames (e.g. loading) sets the radius immediately [s]
#define LIGHT_LIMIT_PAUSE 1.0

struct LightLimit {
    // [world units], 0 = not calculated yet
    f32 radius;

    // Time of the last frame + of the last frame without room for more lights [s]
    f64 time;
    f64 time_full;
};

/**
 * Orders lights from the nearest to the farthest one
 *
 * @param const f32*    distances2  Squared distance of every light to the camera
 * @param int32         count       Number of lights (max. 65536)
 * @param uint32*       order       Output: index of the lights in the lower 16 bits (2 * count values, the second half is scratch memory)
 *
 * @return void
 */
inline
void light_limit_sort(const f32* const __restrict distances2, int32 count, uint32* const __restrict order) NO_EXCEPT
{
    ASSERT_TRUE(count <= 65536);

    for (int32 i = 0; i < count; ++i) {
        // The bits of positive floats have the same order as their values
        uint32 bits;
        memcpy(&bits, &distances2[i], sizeof(bits));
        order[i] = ((bits >> 15) << 16) | (uint32) i;
    }

    radixsort_key16(order, order + count, count);
}

/**
 * Moves the radius for the lights of a frame
 *
 * @param LightLimit*   limit           Limit
 * @param const f32*    distances2      Squared distance of every light to the camera
 * @param const uint32* order           Order of the lights (light_limit_sort)
 * @param int32         count           Number of lights
 * @param int32         max             Max. usable lights
 * @param f32           distance_max    Max. radius [world units]
 * @param f64           time            Time [s]
 *
 * @return f32 Radius, max. "max" lights are closer
 */
inline
f32 light_limit_update(
    LightLimit* const __restrict limit,
    const f32* const __restrict distances2, const uint32* const __restrict order,
    int32 count, int32 max, f32 distance_max, f64 time
) NO_EXCEPT
{
    const int32 wanted = max - max / LIGHT_LIMIT_RESERVE;
    const f32 target = count > wanted
        ? oms_min(sqrtf(distances2[order[wanted] & 0xFFFF]), distance_max)
        : distance_max;

    const f64 delta = time - limit->time;
    limit->time = time;

    if (limit->radius <= 0.0f || delta < 0.0 || delta > LIGHT_LIMIT_PAUSE) {
        limit->radius = target;
        limit->time_full = time;
    } else if (target <= limit->radius) {
        limit->radius += (target - limit->radius) * (1.0f - expf(-(f32) delta / LIGHT_LIMIT_SHRINK));
        limit->time_full = time;
    } else if (time - limit->time_full >= LIGHT_LIMIT_GROWTH_DELAY) {
        limit->radius = oms_min(limit->radius * (1.0f + LIGHT_LIMIT_GROWTH * (f32) delta), target);
    }

    // The lights increased faster than the radius can shrink, the free part of the list is also used up
    if (count > max) {
        limit->radius = oms_min(limit->radius, sqrtf(distances2[order[max] & 0xFFFF]));
    }

    return limit->radius;
}

/**
 * Brightness of a light because of its distance to the camera
 *
 * @param f32 distance  Distance [world units]
 * @param f32 radius    Radius of the frame (light_limit_update)
 *
 * @return f32 0.0 - 1.0
 */
inline
f32 light_limit_fade(f32 distance, f32 radius) NO_EXCEPT
{
    if (distance >= radius) {
        return 0.0f;
    }

    return smoothstep(oms_min((radius - distance) / (radius * LIGHT_LIMIT_FADE), 1.0f));
}

#endif
