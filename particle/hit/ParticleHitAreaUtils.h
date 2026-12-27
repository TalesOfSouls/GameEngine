/**
 * Size of the hit areas + check if a figure is inside of one
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_HIT_PARTICLE_HIT_AREA_UTILS_H
#define COMS_PARTICLE_HIT_PARTICLE_HIT_AREA_UTILS_H

#include "../../stdlib/Stdlib.h"
#include "../ParticleConfig.h"
#include "ParticleHitArea.h"
#include "ParticleHitAreaKind.h"

// Factor of the length or the width of the area compared to the visual effect
FORCE_INLINE
f32 particle_hit_area_factor(f32 value) NO_EXCEPT
{
    return value > 0.0f ? oms_clamp(value, PARTICLE_SKILL_HIT_SIZE_MIN, PARTICLE_SKILL_HIT_SIZE_MAX) : 1.0f;
}

FORCE_INLINE
bool particle_hit_area_is_active(const ParticleHitArea* const area) NO_EXCEPT
{
    return area->start <= 0.0f && area->end > 0.0f;
}

/**
 * Is a figure in the area?
 *
 * @param const ParticleHitArea*    area        Area
 * @param const f32*                position    Feet of the figure [world units]
 * @param f32                       radius      Radius of the figure [world units]
 * @param f32                       height      Height of the figure [world units]
 *
 * @return bool Independent of the time (particle_hit_area_is_active)
 */
inline
bool particle_hit_area_has_figure(
    const ParticleHitArea* const __restrict area, const f32 position[3], f32 radius, f32 height
) NO_EXCEPT
{
    const f32 above = position[1] - area->position[1];
    if (above > PARTICLE_HIT_AREA_HEIGHT || above + height < -PARTICLE_HIT_AREA_DEPTH) {
        return false;
    }

    // Way in the direction of the area + to its side, both sides are the same
    const f32 x = position[0] - area->position[0];
    const f32 z = position[2] - area->position[2];
    const f32 ahead = x * area->direction[0] + z * area->direction[1];
    const f32 side = fabsf(x * area->direction[1] - z * area->direction[0]);
    if (area->kind == PARTICLE_HIT_AREA_LINE) {
        const f32 rest_ahead = ahead - oms_clamp(ahead, 0.0f, area->length);
        const f32 rest_side = oms_max(side - 0.5f * area->width, 0.0f);

        return rest_ahead * rest_ahead + rest_side * rest_side <= radius * radius;
    }

    const f32 reach = area->length + radius;
    if (x * x + z * z > reach * reach) {
        return false;
    }
    if (area->kind == PARTICLE_HIT_AREA_CIRCLE || atan2f(side, ahead) <= area->width) {
        return true;
    }

    // Outside of the angle of the cone, the figure can still touch its border
    f32 sin_a;
    f32 cos_a;
    SINCOSF(area->width, sin_a, cos_a);
    const f32 along = oms_clamp(side * sin_a + ahead * cos_a, 0.0f, area->length);
    const f32 rest_x = side - along * sin_a;
    const f32 rest_z = ahead - along * cos_a;

    return rest_x * rest_x + rest_z * rest_z <= radius * radius;
}

#endif
