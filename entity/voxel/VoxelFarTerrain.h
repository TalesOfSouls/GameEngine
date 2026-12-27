/**
 * Far terrain of every map: the terrain behind the map window up to the view distance
 *
 * The voxel terrain only covers the map window. Behind it the far terrain continues as height field, built from
 * the coarse samples of the base tiles (the unmodified terrain of the map files), outside of the map bounds and
 * where a region has no base tile the open sea:
 *      level 0: base coarse level 0 (16 m per sample), 256 x 256 samples =  4 km around the camera
 *      level 1: base coarse level 1 (64 m per sample), 256 x 256 samples = 16 km around the camera
 * The renderer draws each level as grid (farterrain.vs/fs) and skips the area of the
 * finer level + the map window.
 *
 * Threads:
 *      update thread: decides when a new set is needed
 *      pool job:      builds the set (own storage, the map jobs use the storage of the map at the same time)
 *      render thread: uploads the published set once (version), afterwards the job may build the other set
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_FAR_TERRAIN_H
#define COMS_ENTITY_VOXEL_VOXEL_FAR_TERRAIN_H

#include "../../stdlib/Stdlib.h"
#include "../../thread/Atomic.h"
#include "VoxelWorldConfig.h"
#include "VoxelTypes.h"
#include "WorldSource.h"
#include "VoxelTerrainStorage.h"
#include "VoxelLiquid.h"

#define VOXEL_FAR_TERRAIN_LEVELS 2

// Samples per level side (vertices of the render grid)
#define VOXEL_FAR_TERRAIN_DIM 256

// The center snaps to this many samples of the level (fewer rebuilds, the grid doesn't swim)
#define VOXEL_FAR_TERRAIN_SNAP 16

// A new set is built once the camera is this many level 0 samples away from the center of the current one
#define VOXEL_FAR_TERRAIN_REBUILD_SAMPLES 32

// Type value of water samples (the height is the water surface)
#define VOXEL_FAR_TERRAIN_WATER 255.0f

// Voxels between two samples of a level (= the spacing of the base coarse level)
FORCE_INLINE
int32 voxel_far_terrain_spacing(int32 level) NO_EXCEPT
{
    return VOXEL_REGION_COLUMNS / voxel_base_coarse_dim(level);
}

static_assert(VOXEL_FAR_TERRAIN_LEVELS == VOXEL_BASE_COARSE_LEVELS, "Every far terrain level reads one coarse level");

struct VoxelFarTerrainLevel {
    // Absolute voxel coordinate of sample (0, 0) + voxels between two samples
    int32 origin_x;
    int32 origin_z;
    int32 spacing;

    // VOXEL_FAR_TERRAIN_DIM^2 x 4 floats (RGBA32F texture):
    //      x = y of the top face in local voxels (sea surface = VOXEL_WORLD_SEA_Y), y = VoxelType
    //          (VOXEL_FAR_TERRAIN_WATER = water surface), z = water depth in voxels,
    //          w = VoxelLiquidKind of a water surface (0 = land)
    f32* samples;
};

struct VoxelFarTerrainSet {
    VoxelFarTerrainLevel levels[VOXEL_FAR_TERRAIN_LEVELS];

    // Absolute voxel position the set was built around
    int32 center_x;
    int32 center_z;
};

struct VoxelFarTerrain {
    // Own storage (the map jobs use the storage of the map at the same time), reads the base tiles of storage_map
    VoxelTerrainStorage* storage;
    char storage_map[VOXEL_MAP_NAME_LENGTH];

    VoxelFarTerrainSet sets[2];

    // Set the render thread uses (-1 = none) + version of every publish
    atomic<int32> published;
    atomic<uint32> version;

    // Version the render thread uploaded (the published set isn't read anymore afterwards)
    atomic<uint32> uploaded;

    // A build job runs (update thread starts it, the job clears it)
    atomic<uint32> running;

    // Set of the last publish (never written by a build until the render thread uploaded a newer one)
    int32 last_set;

    // Map generation the published set belongs to (a new map/teleport = new generation)
    uint32 generation;
    uint32 published_generation;

    // Job input
    int32 build_set;
    int32 build_x;
    int32 build_z;
    uint32 build_generation;

    // Map of the build
    char build_map[VOXEL_MAP_NAME_LENGTH];
};

FORCE_INLINE
size_t voxel_far_terrain_memory_size() NO_EXCEPT
{
    return ALIGN_UP(sizeof(VoxelTerrainStorage), 64)
        + 2 * VOXEL_FAR_TERRAIN_LEVELS * ALIGN_UP(sizeof(f32) * 4 * VOXEL_FAR_TERRAIN_DIM * VOXEL_FAR_TERRAIN_DIM, 64);
}

inline
void voxel_far_terrain_init(VoxelFarTerrain* const __restrict far_terrain, byte* __restrict memory) NO_EXCEPT
{
    far_terrain->storage = (VoxelTerrainStorage *) memory;
    memory += ALIGN_UP(sizeof(VoxelTerrainStorage), 64);
    memset(far_terrain->storage, 0, sizeof(VoxelTerrainStorage));
    far_terrain->storage_map[0] = '\0';

    for (int32 s = 0; s < 2; ++s) {
        for (int32 l = 0; l < VOXEL_FAR_TERRAIN_LEVELS; ++l) {
            VoxelFarTerrainLevel* const level = &far_terrain->sets[s].levels[l];
            level->origin_x = 0;
            level->origin_z = 0;
            level->spacing = 1;
            level->samples = (f32 *) memory;
            memory += ALIGN_UP(sizeof(f32) * 4 * VOXEL_FAR_TERRAIN_DIM * VOXEL_FAR_TERRAIN_DIM, 64);
        }
    }

    far_terrain->published.store(-1);
    far_terrain->last_set = 1;
    far_terrain->version.store(0);
    far_terrain->uploaded.store(0);
    far_terrain->running.store(0);
    far_terrain->generation = 1;
    far_terrain->published_generation = 0;
}

/**
 * Invalidates the far terrain (map switch, teleport, the map isn't ready)
 * Only called by the update thread while no job runs
 *
 * @return void
 */
inline
void voxel_far_terrain_reset(VoxelFarTerrain* const far_terrain) NO_EXCEPT
{
    ++far_terrain->generation;
    far_terrain->published.store(-1, memory_order_release);
}

/**
 * Far terrain sample of a base terrain column
 *
 * @param f32*                          out     Sample (4 floats, layout of VoxelFarTerrainLevel::samples)
 * @param const VoxelBaseCoarseSample*  column  Column (NULL = open sea)
 *
 * @return void
 */
static inline
void voxel_far_terrain_sample(f32* const __restrict out, const VoxelBaseCoarseSample* const __restrict column) NO_EXCEPT
{
    if (!column) {
        out[0] = (f32) VOXEL_WORLD_SEA_Y;
        out[1] = VOXEL_FAR_TERRAIN_WATER;
        out[2] = (f32) (40 * WORLD_VOXELS_PER_METER);
        out[3] = (f32) VOXEL_LIQUID_WATER;

        return;
    }

    // Liquid above the column: top face of the liquid = level
    const int32 level = voxel_liquid_level(column->top, column->liquid);
    if (level > column->top + 1) {
        out[0] = (f32) level;
        out[1] = VOXEL_FAR_TERRAIN_WATER;
        out[2] = (f32) (level - 1 - column->top);
        out[3] = (f32) voxel_liquid_kind(column->liquid);
    } else {
        out[0] = (f32) (column->top + 1);
        out[1] = (f32) column->type;
        out[2] = 0.0f;
        out[3] = 0.0f;
    }
}

/**
 * Builds one level of a set from the coarse samples of the base tiles
 *
 * @return void
 */
static inline
void voxel_far_terrain_level_build(
    VoxelFarTerrain* const __restrict far_terrain,
    VoxelFarTerrainLevel* const __restrict level,
    int32 index,
    int32 center_x, int32 center_z
) NO_EXCEPT
{
    const int32 spacing = voxel_far_terrain_spacing(index);
    const int32 dim = voxel_base_coarse_dim(index);

    // First sample, snapped (the grid of a level only moves in steps of VOXEL_FAR_TERRAIN_SNAP samples)
    int32 sx0 = voxel_floor_div(center_x, spacing) - VOXEL_FAR_TERRAIN_DIM / 2;
    int32 sz0 = voxel_floor_div(center_z, spacing) - VOXEL_FAR_TERRAIN_DIM / 2;
    sx0 = voxel_floor_div(sx0, VOXEL_FAR_TERRAIN_SNAP) * VOXEL_FAR_TERRAIN_SNAP;
    sz0 = voxel_floor_div(sz0, VOXEL_FAR_TERRAIN_SNAP) * VOXEL_FAR_TERRAIN_SNAP;

    level->origin_x = sx0 * spacing;
    level->origin_z = sz0 * spacing;
    level->spacing = spacing;

    // Region by region: sample s belongs to region floor(s / dim), its coarse sample s - region * dim
    VoxelBaseCoarseSample coarse[VOXEL_BASE_COARSE_DIM_0 * VOXEL_BASE_COARSE_DIM_0];
    const int32 ax0 = voxel_floor_div(sx0, dim);
    const int32 az0 = voxel_floor_div(sz0, dim);
    const int32 ax1 = voxel_floor_div(sx0 + VOXEL_FAR_TERRAIN_DIM - 1, dim);
    const int32 az1 = voxel_floor_div(sz0 + VOXEL_FAR_TERRAIN_DIM - 1, dim);

    for (int32 az = az0; az <= az1; ++az) {
        for (int32 ax = ax0; ax <= ax1; ++ax) {
            const bool valid = voxel_terrain_base_coarse_read(far_terrain->storage, ax, az, index, coarse);

            for (int32 cz = 0; cz < dim; ++cz) {
                const int32 z = az * dim + cz - sz0;
                if ((uint32) z >= (uint32) VOXEL_FAR_TERRAIN_DIM) {
                    continue;
                }

                for (int32 cx = 0; cx < dim; ++cx) {
                    const int32 x = ax * dim + cx - sx0;
                    if ((uint32) x >= (uint32) VOXEL_FAR_TERRAIN_DIM) {
                        continue;
                    }

                    voxel_far_terrain_sample(
                        &level->samples[(z * VOXEL_FAR_TERRAIN_DIM + x) * 4],
                        valid ? &coarse[cz * dim + cx] : NULL
                    );
                }
            }
        }
    }
}

/**
 * Builds the set far_terrain->build_set around build_x/z (pool job)
 *
 * @param VoxelFarTerrain* far_terrain Far terrain
 *
 * @return bool
 */
inline
bool voxel_far_terrain_build(VoxelFarTerrain* const far_terrain) NO_EXCEPT
{
    // Another map: the storage reads its base tiles
    if (str_compare(far_terrain->storage_map, far_terrain->build_map) != 0) {
        voxel_terrain_storage_close(far_terrain->storage);
        voxel_terrain_storage_init(far_terrain->storage, far_terrain->build_map);
        memcpy(far_terrain->storage_map, far_terrain->build_map, sizeof(far_terrain->storage_map));
    }

    VoxelFarTerrainSet* const set = &far_terrain->sets[far_terrain->build_set];
    set->center_x = far_terrain->build_x;
    set->center_z = far_terrain->build_z;

    for (int32 l = 0; l < VOXEL_FAR_TERRAIN_LEVELS; ++l) {
        voxel_far_terrain_level_build(far_terrain, &set->levels[l], l, far_terrain->build_x, far_terrain->build_z);
    }

    return true;
}

/**
 * Does the update thread need to start a new build?
 *
 * @param const VoxelFarTerrain*    far_terrain Far terrain
 * @param int32                     x           Absolute voxel position of the camera
 * @param int32                     z           Absolute voxel position of the camera
 *
 * @return bool
 */
inline
bool voxel_far_terrain_is_needed(const VoxelFarTerrain* const far_terrain, int32 x, int32 z) NO_EXCEPT
{
    if (far_terrain->running.load(memory_order_acquire)) {
        return false;
    }

    const int32 published = far_terrain->published.load(memory_order_acquire);
    if (published < 0 || far_terrain->published_generation != far_terrain->generation) {
        return true;
    }

    // The render thread still reads the published set -> the other set can't be built yet
    // (the published set itself is never written while it is published)
    const int32 dx = x - far_terrain->sets[published].center_x;
    const int32 dz = z - far_terrain->sets[published].center_z;
    const int32 limit = VOXEL_FAR_TERRAIN_REBUILD_SAMPLES * voxel_far_terrain_spacing(0);

    // Unsigned range checks: dx > limit || dx < -limit (one comparison per axis)
    return ((uint32) (dx + limit) > (uint32) (2 * limit)) | ((uint32) (dz + limit) > (uint32) (2 * limit));
}

/**
 * Prepares a build (update thread): the set that isn't published, the position + the map
 *
 * @param VoxelFarTerrain*  far_terrain Far terrain
 * @param int32             x           Absolute voxel position of the camera
 * @param int32             z           Absolute voxel position of the camera
 * @param const char*       map_name    Map (its base tiles are read)
 *
 * @return bool false if the render thread still reads the other set
 */
inline
bool voxel_far_terrain_prepare(
    VoxelFarTerrain* const __restrict far_terrain,
    int32 x, int32 z,
    const char* const __restrict map_name
) NO_EXCEPT
{
    // The other set is free once the render thread uploaded the current version (it doesn't read the old set anymore)
    // Also after a reset: the render thread may still upload the last published set
    if (far_terrain->uploaded.load(memory_order_acquire) != far_terrain->version.load(memory_order_acquire)) {
        return false;
    }

    far_terrain->build_set = far_terrain->last_set == 0 ? 1 : 0;
    far_terrain->build_x = x;
    far_terrain->build_z = z;
    far_terrain->build_generation = far_terrain->generation;
    str_copy(far_terrain->build_map, map_name, (int32) str_length(map_name, sizeof(far_terrain->build_map) - 1));
    far_terrain->running.store(1, memory_order_release);

    return true;
}

/**
 * Publishes the built set (update thread, after the job finished)
 *
 * @return void
 */
inline
void voxel_far_terrain_publish(VoxelFarTerrain* const far_terrain, bool success) NO_EXCEPT
{
    if (success && far_terrain->build_generation == far_terrain->generation) {
        far_terrain->published_generation = far_terrain->build_generation;
        far_terrain->last_set = far_terrain->build_set;
        far_terrain->published.store(far_terrain->build_set, memory_order_release);
        far_terrain->version.fetch_add(1, memory_order_release);
    }

    far_terrain->running.store(0, memory_order_release);
}

#endif
