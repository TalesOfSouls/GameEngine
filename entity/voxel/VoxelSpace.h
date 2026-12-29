/**
 * Conversion between world positions + voxel coordinates
 *
 * The voxel v covers [(v - 0.5) * VOXEL_WORLD_SIZE, (v + 0.5) * VOXEL_WORLD_SIZE] of the world.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_SPACE_H
#define COMS_ENTITY_VOXEL_VOXEL_SPACE_H

#include "../../stdlib/Stdlib.h"
#include "../../stdlib/GameMathTypes.h"
#include "VoxelWorldConfig.h"

/**
 * Converts a world position into the continuous voxel space (voxel v = [v, v + 1))
 *
 * @param f32 w World coordinate
 *
 * @return f32
 */
FORCE_INLINE
f32 voxel_space(f32 w) NO_EXCEPT
{
    return w / VOXEL_WORLD_SIZE + 0.5f;
}

FORCE_INLINE
v3_f32 voxel_space(v3_f32 position) NO_EXCEPT
{
    return {
        position.x / VOXEL_WORLD_SIZE + 0.5f,
        position.y / VOXEL_WORLD_SIZE + 0.5f,
        position.z / VOXEL_WORLD_SIZE + 0.5f
    };
}

/**
 * Returns the voxel coordinate of a world coordinate
 *
 * @param f32 w World coordinate
 *
 * @return int32
 */
FORCE_INLINE
int32 voxel_coord(f32 w) NO_EXCEPT
{
    return floor_to_int32(w / VOXEL_WORLD_SIZE + 0.5f);
}

FORCE_INLINE
v3_int32 voxel_coord(v3_f32 position) NO_EXCEPT
{
    return { voxel_coord(position.x), voxel_coord(position.y), voxel_coord(position.z) };
}

/**
 * Returns the voxel of the feet of a figure
 *
 * The feet are on the border of two voxels, a position a bit above the ground always returns the upper one.
 *
 * @param const f32* position Position of the feet
 *
 * @return v3_int32
 */
FORCE_INLINE
v3_int32 voxel_coord_feet(const f32* const position) NO_EXCEPT
{
    return {
        voxel_coord(position[0]),
        floor_to_int32(voxel_space(position[1]) + 0.25f),
        voxel_coord(position[2])
    };
}

/**
 * Converts a voxel coordinate into the world position of its center
 *
 * @param int32 v Voxel coordinate
 *
 * @return f32
 */
FORCE_INLINE
f32 voxel_world(int32 v) NO_EXCEPT
{
    return (f32) v * VOXEL_WORLD_SIZE;
}

#endif
