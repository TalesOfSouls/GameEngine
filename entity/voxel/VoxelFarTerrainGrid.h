/**
 * Far terrain of world maps, the gpu api independent part
 *
 * The update side builds sets of height samples (VoxelFarTerrain), the renderers upload the published
 * set once (one RGBA32F texture per level) and draw every level as voxel columns (one instance per sample).
 * The area of the finer level and the map window (voxel terrain) is skipped in the fragment shader.
 *
 * Every frame the gpu api renderers call voxel_far_terrain_changes() to check if a new set was published. If so they
 * upload the levels and confirm it with voxel_far_terrain_uploaded(). voxel_far_terrain_grid() then returns the
 * window/grid/inner rects of the levels (uniforms of farterrain.vs/fs).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_FAR_TERRAIN_GRID_H
#define COMS_ENTITY_VOXEL_VOXEL_FAR_TERRAIN_GRID_H

#include "../../stdlib/Stdlib.h"
#include "VoxelWorld.h"
#include "VoxelFarTerrain.h"

// The finer level is skipped this many of its samples inside of its border (the levels overlap a little, no gaps)
#define VOXEL_FAR_TERRAIN_OVERLAP 2

// Vertical step of the land heights in voxels (1 = off), continues VOXEL_WORLD_LOD_HEIGHT_STEP
// (was half the sample spacing: level 0 = 16, level 1 = 64)
#define VOXEL_FAR_TERRAIN_HEIGHT_STEP 1

// Vertices per sample: every sample is a voxel column (top quad + walls towards +x and +z)
#define VOXEL_FAR_TERRAIN_COLUMN_VERTICES 18

// Uploaded far terrain set of a renderer
struct VoxelFarTerrainState {
    // VoxelFarTerrain::version of the uploaded set
    uint32 version;

    // Per level: x, z of the first sample (absolute voxels), sample spacing (voxels)
    int32 origin[VOXEL_FAR_TERRAIN_LEVELS][3];

    // A set is uploaded and belongs to the current map (false after a reset until the new set arrives)
    bool valid;
};

// Uniforms of one frame (voxel coordinates relative to the map window)
struct VoxelFarTerrainGrid {
    // Part of the map window that the voxel terrain covers (absolute voxels: min x, min z, max x, max z)
    f32 window[4];

    // Per level: x, z of the first sample, sample spacing, samples per side
    f32 grid[VOXEL_FAR_TERRAIN_LEVELS][4];

    // Per level: area of the finer level (min x, min z, max x, max z), level 0 = empty
    f32 inner[VOXEL_FAR_TERRAIN_LEVELS][4];
};

/**
 * Checks if a new set has to be uploaded
 *
 * @param const VoxelFarTerrainState*   state       Uploaded set
 * @param VoxelFarTerrain*              far_terrain Far terrain of the map (NULL = none)
 * @param uint32*                       version     Current version of the far terrain
 * @param int32*                        published   Published set (-1 = none, e.g. after a reset)
 *
 * @return bool true = the version changed -> voxel_far_terrain_uploaded() after the upload of the published set
 *              (if published >= 0)
 */
static inline
bool voxel_far_terrain_changes(
    const VoxelFarTerrainState* const __restrict state,
    VoxelFarTerrain* const __restrict far_terrain,
    uint32* const __restrict version,
    int32* const __restrict published
) NO_EXCEPT
{
    *version = state->version;
    *published = -1;

    if (!far_terrain) {
        return false;
    }

    *version = far_terrain->version.load(memory_order_acquire);
    *published = far_terrain->published.load(memory_order_acquire);

    return *version != state->version;
}

/**
 * Stores the uploaded set + tells the update side that the set was read (it may build the other set now)
 *
 * @param VoxelFarTerrainState* state       Uploaded set
 * @param VoxelFarTerrain*      far_terrain Far terrain of the map
 * @param uint32                version     Version of voxel_far_terrain_changes()
 * @param int32                 published   Published set of voxel_far_terrain_changes() (-1 = nothing uploaded)
 *
 * @return void
 */
static inline
void voxel_far_terrain_uploaded(
    VoxelFarTerrainState* const __restrict state,
    VoxelFarTerrain* const __restrict far_terrain,
    uint32 version,
    int32 published
) NO_EXCEPT
{
    if (published >= 0) {
        const VoxelFarTerrainSet* const set = &far_terrain->sets[published];
        for (int32 l = 0; l < VOXEL_FAR_TERRAIN_LEVELS; ++l) {
            const VoxelFarTerrainLevel* const level = &set->levels[l];

            state->origin[l][0] = level->origin_x;
            state->origin[l][1] = level->origin_z;
            state->origin[l][2] = level->spacing;
        }
    }

    state->version = version;
    far_terrain->uploaded.store(version, memory_order_release);
}

/**
 * Calculates the uniforms of the levels
 *
 * Only the part of the window that the voxel terrain really covers is skipped:
 * After a window movement the static LODs of the previous window are drawn moved until their replacement is ready
 * -> the strip that just entered the window has no voxel terrain yet, the far terrain
 * fills it meanwhile (otherwise it is see-through until the rebuild is done)
 *
 * @param const VoxelFarTerrainState*   state           Uploaded set
 * @param int32                         window_x        Current map window (chunks)
 * @param int32                         window_z        Current map window (chunks)
 * @param int32                         static_window_x Map window of the drawn static LODs (chunks)
 * @param int32                         static_window_z Map window of the drawn static LODs (chunks)
 * @param const VoxelWindowSize*        static_size     Window size of the drawn static LODs
 * @param VoxelFarTerrainGrid*          grid            Uniforms
 *
 * @return void
 */
static inline
void voxel_far_terrain_grid(
    const VoxelFarTerrainState* const __restrict state,
    int32 window_x, int32 window_z,
    int32 static_window_x, int32 static_window_z,
    const VoxelWindowSize* const __restrict static_size,
    VoxelFarTerrainGrid* const __restrict grid
) NO_EXCEPT
{
    // Local voxel coordinates = absolute - window
    const int32 base_x = window_x * CHUNK_SIZE;
    const int32 base_z = window_z * CHUNK_SIZE;

    const int32 static_x = (static_window_x - window_x) * CHUNK_SIZE;
    const int32 static_z = (static_window_z - window_z) * CHUNK_SIZE;

    grid->window[0] = (f32) (static_size->origin_x * CHUNK_SIZE + oms_max(static_x, 0));
    grid->window[1] = (f32) (static_size->origin_z * CHUNK_SIZE + oms_max(static_z, 0));
    grid->window[2] = (f32) (static_size->origin_x * CHUNK_SIZE + static_size->voxels_x + oms_min(static_x, 0));
    grid->window[3] = (f32) (static_size->origin_z * CHUNK_SIZE + static_size->voxels_z + oms_min(static_z, 0));

    // Level 0: no finer level (empty rect)
    grid->grid[0][0] = (f32) (state->origin[0][0] - base_x);
    grid->grid[0][1] = (f32) (state->origin[0][1] - base_z);
    grid->grid[0][2] = (f32) state->origin[0][2];
    grid->grid[0][3] = (f32) VOXEL_FAR_TERRAIN_DIM;

    grid->inner[0][0] = 0.0f;
    grid->inner[0][1] = 0.0f;
    grid->inner[0][2] = 0.0f;
    grid->inner[0][3] = 0.0f;

    for (int32 l = 1; l < VOXEL_FAR_TERRAIN_LEVELS; ++l) {
        const int32* const origin = state->origin[l];

        grid->grid[l][0] = (f32) (origin[0] - base_x);
        grid->grid[l][1] = (f32) (origin[1] - base_z);
        grid->grid[l][2] = (f32) origin[2];
        grid->grid[l][3] = (f32) VOXEL_FAR_TERRAIN_DIM;

        // The finer level covers its area (minus a small overlap)
        const int32* const fine = state->origin[l - 1];
        const f32 margin = (f32) (fine[2] * VOXEL_FAR_TERRAIN_OVERLAP);
        const f32 extent = (f32) (fine[2] * (VOXEL_FAR_TERRAIN_DIM - 1));

        grid->inner[l][0] = (f32) (fine[0] - base_x) + margin;
        grid->inner[l][1] = (f32) (fine[1] - base_z) + margin;
        grid->inner[l][2] = (f32) (fine[0] - base_x) + extent - margin;
        grid->inner[l][3] = (f32) (fine[1] - base_z) + extent - margin;
    }
}

#endif
