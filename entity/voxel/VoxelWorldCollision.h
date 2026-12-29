/**
 * Collision of figures + objects with the voxel world: ground, walls and liquids in world units
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_WORLD_COLLISION_H
#define COMS_ENTITY_VOXEL_VOXEL_WORLD_COLLISION_H

#include "../../stdlib/Stdlib.h"
#include "../../physics/collision/Hitbox.h"
#include "VoxelLiquid.h"
#include "VoxelSpace.h"
#include "VoxelWorld.h"

// Height of a column without ground + of a position that isn't inside of a liquid, below every map [world units]
#define VOXEL_WORLD_NO_SURFACE -1000000.0f

/**
 * Returns the ground (top face of the highest solid voxel) of a voxel column in world units
 *
 * Only voxels at or below max_y count (e.g. the player walks below an overhang instead of on top of it).
 *
 * @param const VoxelWorldQuery* world Terrain queries
 * @param int32                  vx    Voxel x coordinate
 * @param int32                  vz    Voxel z coordinate
 * @param int32                  max_y Highest voxel that counts as ground
 *
 * @return f32 VOXEL_WORLD_NO_SURFACE if there is no ground
 */
static inline
f32 voxel_world_column_surface(
    const VoxelWorldQuery* const world,
    int32 vx, int32 vz, int32 max_y = 0x7FFFFFFF
) NO_EXCEPT
{
    int32 height = voxel_world_column_height(world, vx, vz, max_y);

    // Frozen liquid: the ice is solid ground (its top voxel = liquid surface - 1)
    int32 kind;
    const int32 liquid = voxel_world_liquid_level(world, vx, vz, &kind);
    if (kind == VOXEL_LIQUID_ICE && liquid - 1 > height && liquid - 1 <= max_y) {
        height = liquid - 1;
    }

    if (height < 0) {
        return VOXEL_WORLD_NO_SURFACE;
    }

    // The voxel v covers [v - 0.5, v + 0.5] * VOXEL_WORLD_SIZE
    return ((f32) height + 0.5f) * VOXEL_WORLD_SIZE;
}

/**
 * Checks if solid voxels block a square footprint between y_min and y_max
 *
 * @param const VoxelWorldQuery* world  Terrain queries
 * @param f32                    x      Center x
 * @param f32                    z      Center z
 * @param f32                    radius Half size of the footprint
 * @param f32                    y_min  Bottom of the checked range (world units)
 * @param f32                    y_max  Top of the checked range (world units)
 *
 * @return bool
 */
static inline
bool voxel_world_footprint_is_blocked(
    const VoxelWorldQuery* const world,
    f32 x, f32 z, f32 radius, f32 y_min, f32 y_max
) NO_EXCEPT
{
    return voxel_world_box_is_solid(
        world,
        { voxel_coord(x - radius), voxel_coord(y_min), voxel_coord(z - radius) },
        { voxel_coord(x + radius), voxel_coord(y_max), voxel_coord(z + radius) }
    );
}

/**
 * Surface of the liquid you can swim in (all except ice) above a position that is inside of it
 *
 * @param const VoxelWorldQuery* world      Terrain queries
 * @param v3_f32                 position   World position
 * @param int32*                 kind       VoxelLiquidKind (output)
 *
 * @return f32 World units, VOXEL_WORLD_NO_SURFACE if the position isn't inside of such a liquid
 */
static inline
f32 voxel_world_liquid_surface(const VoxelWorldQuery* const world, v3_f32 position, int32* const kind) NO_EXCEPT
{
    const int32 level = voxel_world_liquid_at(world, voxel_coord(position), kind);
    if (!voxel_liquid_is_fluid(*kind)) {
        return VOXEL_WORLD_NO_SURFACE;
    }

    // The liquid surface is the top face of the voxel level - 1 (the voxel v covers [v - 0.5, v + 0.5])
    return ((f32) level - 0.5f) * VOXEL_WORLD_SIZE;
}

/**
 * Voxels a hitbox covers
 *
 * @param const Hitbox* hitbox  Hitbox
 * @param f32           margin  Part of the sides that can overlap with the voxels (world units)
 * @param f32           y_min   Bottom of the range (world units)
 * @param f32           y_max   Top of the range (world units)
 * @param v3_int32*     lo      Lowest voxel (output)
 * @param v3_int32*     hi      Highest voxel (output)
 *
 * @return void
 */
static inline
void voxel_world_hitbox_voxels(
    const Hitbox* const __restrict hitbox, f32 margin, f32 y_min, f32 y_max,
    v3_int32* const __restrict lo, v3_int32* const __restrict hi
) NO_EXCEPT
{
    const f32 s = fabsf(hitbox->sin_yaw);
    const f32 c = fabsf(hitbox->cos_yaw);
    const f32 half_x = oms_max(c * hitbox->half[0] + s * hitbox->half[1] - margin, 0.0f);
    const f32 half_z = oms_max(s * hitbox->half[0] + c * hitbox->half[1] - margin, 0.0f);

    *lo = {
        voxel_coord(hitbox->center[0] - half_x), voxel_coord(y_min), voxel_coord(hitbox->center[1] - half_z)
    };
    *hi = {
        voxel_coord(hitbox->center[0] + half_x), voxel_coord(y_max), voxel_coord(hitbox->center[1] + half_z)
    };
}

/**
 * Highest ground below a hitbox: terrain or the top of another hitbox
 *
 * @param const VoxelWorldQuery*    world   Terrain queries
 * @param const Hitbox*             hitbox  Hitbox (its position can differ from the one in the list)
 * @param int32                     index   Index of the hitbox in the list
 * @param f32                       margin  Part of the sides that can overlap with the voxels (world units)
 * @param f32                       max_y   Highest ground that counts (world units)
 *
 * @return f32 VOXEL_WORLD_NO_SURFACE if there is no ground
 */
static inline
f32 voxel_world_hitbox_ground(
    const VoxelWorldQuery* const world, const Hitbox* const hitbox, int32 index, f32 margin, f32 max_y
) NO_EXCEPT
{
    v3_int32 lo;
    v3_int32 hi;
    voxel_world_hitbox_voxels(hitbox, margin, 0.0f, 0.0f, &lo, &hi);

    // Voxel v counts if its top (v + 0.5) * size <= max_y
    const int32 max_v = floor_to_int32(max_y / VOXEL_WORLD_SIZE - 0.5f + 0.001f);

    f32 ground = VOXEL_WORLD_NO_SURFACE;
    for (int32 vz = lo.z; vz <= hi.z; ++vz) {
        for (int32 vx = lo.x; vx <= hi.x; ++vx) {
            ground = oms_max(ground, voxel_world_column_surface(world, vx, vz, max_v));
        }
    }

    for (int32 i = 0; i < world->hitbox_count; ++i) {
        const Hitbox* const other = &world->hitboxes[i];
        if (i != index && other->top <= max_y && other->top > ground && hitbox_has_overlap(hitbox, other)) {
            ground = other->top;
        }
    }

    return ground;
}

#endif
