/**
 * Collects the point lights of a frame + selects the nearest ones
 *
 *       dynamic_light_list_start()   once per frame
 *       dynamic_light_list_add()     for every light
 *       dynamic_light_list_select()  copies the nearest lights, the farthest ones fade out (LightLimit.h)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_LIGHT_DYNAMIC_LIGHT_LIST_H
#define COMS_LIGHT_DYNAMIC_LIGHT_LIST_H

#include "../stdlib/Stdlib.h"
#include "../stdlib/GameMathTypes.h"
#include "DynamicLight.h"
#include "EmitterLight.h"
#include "LightLimit.h"

template<int32 MAX>
struct DynamicLightList {
    static_assert(MAX > 0 && MAX <= 65536, "light_limit_sort() has 16 bits for the index of a light");

    // Position the distances are measured from, lights that are farther away than the distance are ignored [world units]
    v3_f32 focus;
    f32 distance;

    int32 count;
    DynamicLight lights[MAX];

    // Squared distances to the focus, the order is scratch memory of light_limit_sort()
    f32 distances2[MAX];
    uint32 order[2 * MAX];

    // Stays valid between the frames
    LightLimit limit;
};

/**
 * Starts the list of a frame
 *
 * @param DynamicLightList* list        List
 * @param v3_f32            focus       Position the distances are measured from
 * @param f32               distance    Max. distance of a light [world units]
 *
 * @return void
 */
template<int32 MAX>
inline
void dynamic_light_list_start(DynamicLightList<MAX>* const list, v3_f32 focus, f32 distance) NO_EXCEPT
{
    list->focus = focus;
    list->distance = distance;
    list->count = 0;
}

/**
 * Adds a light, lights that aren't visible or too far away are ignored
 *
 * @param DynamicLightList* list        List
 * @param const f32*        position    World position
 * @param f32               range       Range
 * @param const f32*        color       Linear color * intensity
 * @param f32               softness    DynamicLight::color[3]
 * @param const f32*        plane       DynamicLight::plane, NULL = all directions
 *
 * @return void
 */
template<int32 MAX>
inline
void dynamic_light_list_add(
    DynamicLightList<MAX>* const __restrict list,
    const f32* const __restrict position, f32 range,
    const f32* const __restrict color,
    f32 softness = 0.0f, const f32* const __restrict plane = NULL
) NO_EXCEPT
{
    const f32 dx = position[0] - list->focus.x;
    const f32 dy = position[1] - list->focus.y;
    const f32 dz = position[2] - list->focus.z;
    const f32 distance2 = dx * dx + dy * dy + dz * dz;

    if (distance2 >= list->distance * list->distance || range <= 0.0f
        || color[0] + color[1] + color[2] <= 0.0001f
        || list->count >= MAX
    ) {
        return;
    }

    list->distances2[list->count] = distance2;

    DynamicLight* const light = &list->lights[list->count++];
    light->position[0] = position[0];
    light->position[1] = position[1];
    light->position[2] = position[2];
    light->position[3] = range;
    light->color[0] = color[0];
    light->color[1] = color[1];
    light->color[2] = color[2];
    light->color[3] = softness;
    light->plane[0] = plane ? plane[0] : 0.0f;
    light->plane[1] = plane ? plane[1] : 0.0f;
    light->plane[2] = plane ? plane[2] : 0.0f;
    light->plane[3] = plane ? plane[3] : 1.0f;
}

template<int32 MAX>
inline
void dynamic_light_list_add(
    DynamicLightList<MAX>* const __restrict list, const EmitterLight* const __restrict light
) NO_EXCEPT
{
    dynamic_light_list_add(list, light->position, light->range, light->color, light->softness);
}

/**
 * Selects the nearest lights, the farthest ones fade out
 *
 * @param DynamicLightList* list    List
 * @param int32             max     Max. number of selected lights
 * @param f64               time    Frame time [s]
 * @param DynamicLight*     out     Output: selected lights, sorted by their distance (max values)
 *
 * @return int32 Number of selected lights
 */
template<int32 MAX>
inline
int32 dynamic_light_list_select(
    DynamicLightList<MAX>* const __restrict list, int32 max, f64 time, DynamicLight* const __restrict out
) NO_EXCEPT
{
    light_limit_sort(list->distances2, list->count, list->order);

    const f32 radius = light_limit_update(
        &list->limit, list->distances2, list->order,
        list->count, max, list->distance, time
    );

    int32 selected = 0;
    for (int32 i = 0; i < list->count && selected < max; ++i) {
        const uint32 index = list->order[i] & 0xFFFF;
        const f32 fade = light_limit_fade(sqrtf(list->distances2[index]), radius);
        if (fade <= 0.0f) {
            continue;
        }

        DynamicLight* const light = &out[selected++];
        *light = list->lights[index];
        light->color[0] *= fade;
        light->color[1] *= fade;
        light->color[2] *= fade;
    }

    return selected;
}

#endif
