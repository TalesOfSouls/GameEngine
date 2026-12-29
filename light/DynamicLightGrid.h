/**
 * Light grid: which lights reach which area around the camera (top view)
 *
 * The shaders only calculate the lights that reach the cell of the pixel.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_LIGHT_DYNAMIC_LIGHT_GRID_H
#define COMS_LIGHT_DYNAMIC_LIGHT_GRID_H

#include "../stdlib/Stdlib.h"
#include "../stdlib/GameMathTypes.h"
#include "DynamicLight.h"

/**
 * Fills the light grid
 *
 * @param DynamicLightBuffer*   buffer      Buffer with the final lights of the frame
 * @param v3_f32                focus       Center of the grid
 * @param f32                   distance    Max. distance of the lights to the center [world units]
 *
 * @return void
 */
inline
void dynamic_light_grid_create(DynamicLightBuffer* const buffer, v3_f32 focus, f32 distance) NO_EXCEPT
{
    if (!buffer->count[0]) {
        return;
    }

    // A short light distance has smaller cells = fewer lights per cell
    const f32 half = distance + DYNAMIC_LIGHT_GRID_MARGIN;
    const f32 cell = 2.0f * half / (f32) DYNAMIC_LIGHT_GRID_SIZE;
    buffer->grid[0] = focus.x - half;
    buffer->grid[1] = focus.z - half;
    buffer->grid[2] = 1.0f / cell;
    buffer->grid[3] = 0.0f;
    memset(buffer->masks, 0, sizeof(buffer->masks));
    memset(buffer->near_masks, 0, sizeof(buffer->near_masks));

    for (uint32 i = 0; i < buffer->count[0]; ++i) {
        const f32* const position = buffer->lights[i].position;
        const f32 x = position[0] - buffer->grid[0];
        const f32 z = position[2] - buffer->grid[1];
        const f32 range = position[3];
        const f32 range_near = oms_min(range, DYNAMIC_LIGHT_NEAR_END);

        const int32 x0 = oms_max((int32) floorf((x - range) * buffer->grid[2]), 0);
        const int32 x1 = oms_min((int32) floorf((x + range) * buffer->grid[2]), DYNAMIC_LIGHT_GRID_SIZE - 1);
        const int32 z0 = oms_max((int32) floorf((z - range) * buffer->grid[2]), 0);
        const int32 z1 = oms_min((int32) floorf((z + range) * buffer->grid[2]), DYNAMIC_LIGHT_GRID_SIZE - 1);

        for (int32 cz = z0; cz <= z1; ++cz)
        for (int32 cx = x0; cx <= x1; ++cx) {
            // Distance to the closest point of the cell
            const f32 dx = x - oms_clamp(x, (f32) cx * cell, (f32) (cx + 1) * cell);
            const f32 dz = z - oms_clamp(z, (f32) cz * cell, (f32) (cz + 1) * cell);
            const f32 distance2 = dx * dx + dz * dz;
            if (distance2 < range * range) {
                buffer->masks[cz * DYNAMIC_LIGHT_GRID_SIZE + cx][i >> 5] |= 1U << (i & 31);
            }

            if (distance2 < range_near * range_near) {
                buffer->near_masks[cz * DYNAMIC_LIGHT_GRID_SIZE + cx][i >> 5] |= 1U << (i & 31);
            }
        }
    }
}

#endif
