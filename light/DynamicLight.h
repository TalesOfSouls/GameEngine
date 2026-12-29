/**
 * Point lights of a frame in the layout of the shaders
 *
 * The shaders only calculate the lights that reach the cell of a pixel (DynamicLightGrid.h).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_LIGHT_DYNAMIC_LIGHT_H
#define COMS_LIGHT_DYNAMIC_LIGHT_H

#include "../stdlib/Stdlib.h"

// Max. point lights per frame
// WARNING: The light grid has one bit per light (DYNAMIC_LIGHT_GRID_WORDS), the shaders need the same values
#define DYNAMIC_LIGHTS_MAX 256

// Grid around the camera with the lights that reach each cell (top view), covers the distance of the lights
// + a part of their range [world units], the size of the cells depends on it
#define DYNAMIC_LIGHT_GRID_SIZE 32
#define DYNAMIC_LIGHT_GRID_MARGIN 16.0f
#define DYNAMIC_LIGHT_GRID_WORDS (DYNAMIC_LIGHTS_MAX / 32)

// Light probes: the pixels calculate the lights that are closer than this [world units]
#define DYNAMIC_LIGHT_NEAR_END 4.0f

// Same layout as DynamicLight in the shaders
struct DynamicLight {
    // xyz = world position, w = range
    f32 position[4];

    // rgb = linear color * intensity
    // w = softness, larger = no bright spot next to the light (large surfaces like lava)
    f32 color[4];

    // dot(plane.xyz, position) + plane.w = brightness (0..1), xyz = 0 + w = 1: all directions
    f32 plane[4];
};

// Same layout as the DynamicLights buffer of the shaders
struct DynamicLightBuffer {
    // x = number of lights
    uint32 count[4];

    // Box of the valid light probes [world units], probe_min.w = 0: the probes aren't used
    f32 probe_min[4];
    f32 probe_max[4];

    // xy = world position (x, z) of the first cell, z = 1 / cell size
    f32 grid[4];

    // One bit per light, index = z * DYNAMIC_LIGHT_GRID_SIZE + x
    uint32 masks[DYNAMIC_LIGHT_GRID_SIZE * DYNAMIC_LIGHT_GRID_SIZE][DYNAMIC_LIGHT_GRID_WORDS];

    // Same, only the lights that are closer than DYNAMIC_LIGHT_NEAR_END
    uint32 near_masks[DYNAMIC_LIGHT_GRID_SIZE * DYNAMIC_LIGHT_GRID_SIZE][DYNAMIC_LIGHT_GRID_WORDS];
    DynamicLight lights[DYNAMIC_LIGHTS_MAX];
};

#endif
