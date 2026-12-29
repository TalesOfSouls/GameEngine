/**
 * Configuration of the voxel world (compile time + the runtime map window size)
 *
 * An application can define its own sizes before this file is included.
 *
 * The map files store their dimensions, a map can only be opened if they match.
 * All engine coordinates are local to the map window, x/z of the window move over a world map.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_WORLD_CONFIG_H
#define COMS_ENTITY_VOXEL_VOXEL_WORLD_CONFIG_H

#include "../../stdlib/Stdlib.h"
#include "SparseChunk.h"

// Map window = the square of chunks around the camera that is loaded (surface, voxels, objects, static LODs)
// Centered around 0/0 in local coordinates, it moves over the map when the camera gets close to its border.
// Its size follows the render distance: the farthest LOD ring must stay
// inside of it from any camera position until the window moves -> a smaller render distance = less memory.
// Max. window = the window of the max. render distance: capacity of the per region arrays + reserve of the world memory
#ifndef VOXEL_WORLD_CHUNKS_MAX
    #define VOXEL_WORLD_CHUNKS_MAX 128
#endif

// Min. window (the near area + its shift margin)
#ifndef VOXEL_WORLD_CHUNKS_MIN
    #define VOXEL_WORLD_CHUNKS_MIN 64
#endif

// Size of generated maps (generator terrain/flat) in chunks
#ifndef VOXEL_MAP_GENERATED_CHUNKS
    #define VOXEL_MAP_GENERATED_CHUNKS 128
#endif

// Chunks per region and axis (map files, window regions)
#ifndef VOXEL_REGION_SIZE
    #define VOXEL_REGION_SIZE 16
#endif

// Vertical frame (the same for all maps, no vertical window):
//      local voxel y 0 .. VOXEL_WORLD_MAX_HEIGHT - 1, chunk y 0 .. VOXEL_WORLD_CHUNKS_Y - 1
//      The chunks are sparse in y (only chunks with terrain/edits exist), so the
//      vertical extent costs no memory. 32768 voxels = 4 km: heights fit into int16/uint16 surfaces and 17 bit faces.
#ifndef VOXEL_WORLD_CHUNKS_Y
    #define VOXEL_WORLD_CHUNKS_Y 1024
#endif

// Max. length of a map name incl. \0
#define VOXEL_MAP_NAME_LENGTH 32

// Default generator settings of a new map
#ifndef VOXEL_WORLD_SEED
    #define VOXEL_WORLD_SEED 1337
#endif

// Terrain generator: chunk y 0 of the old 4 chunk high maps = chunk y VOXEL_WORLD_GENERATOR_CHUNK_Y
#define VOXEL_WORLD_GENERATOR_CHUNK_Y 255
#define VOXEL_WORLD_GENERATOR_Y (VOXEL_WORLD_GENERATOR_CHUNK_Y * 32)

// Highest voxel + 2 of the terrain generator
#define VOXEL_WORLD_GENERATOR_MAX_HEIGHT (VOXEL_WORLD_GENERATOR_Y + 128)

// Highest water voxel (sea level), the water surface is at VOXEL_WORLD_WATER_LEVEL + 1
// (generated maps: 40 voxels above their bottom, world maps: world source height 0)
#define VOXEL_WORLD_WATER_LEVEL (VOXEL_WORLD_GENERATOR_Y + 40)
#define VOXEL_WORLD_SNOW_LEVEL (VOXEL_WORLD_GENERATOR_Y + 88)

// Local y of the world source height 0 (= the water surface)
#define VOXEL_WORLD_SEA_Y (VOXEL_WORLD_WATER_LEVEL + 1)

// Height of the flat generator (top voxel)
#define VOXEL_WORLD_FLAT_HEIGHT (VOXEL_WORLD_GENERATOR_Y + 44)

// World space size of one voxel [m] (world units = meters, 2 voxels per meter)
// Voxels are 2.0 apart in the voxel shader and scaled by VOXEL_WORLD_SIZE / 2 in the model matrix
// WARNING: The shaders contain the same value (VOXEL_WORLD_SIZE in voxel.fs, water.vs/fs, grass.vs, figure.vs/fs,
//          object.vs, weather.vs, farterrain.vs)
#ifndef VOXEL_WORLD_SIZE
    #define VOXEL_WORLD_SIZE 0.5f
#endif

// Chunk coordinate y of the window min. corner (no vertical window)
#define VOXEL_WORLD_ORIGIN_Y 0

// Height of the vertical frame in voxels
#define VOXEL_WORLD_MAX_HEIGHT (VOXEL_WORLD_CHUNKS_Y * CHUNK_SIZE)

// Max. window in voxels/regions (capacities)
#define VOXEL_WORLD_VOXELS_MAX (VOXEL_WORLD_CHUNKS_MAX * CHUNK_SIZE)
#define VOXEL_REGIONS_MAX (VOXEL_WORLD_CHUNKS_MAX / VOXEL_REGION_SIZE)
#define VOXEL_REGION_COUNT_MAX (VOXEL_REGIONS_MAX * VOXEL_REGIONS_MAX)

// Size of the map window, the same for the whole map session (a new size = the world memory is laid out again)
struct VoxelWindowSize {
    // Chunks per axis
    int32 chunks_x;
    int32 chunks_z;

    // Voxels (= surface columns) per axis
    int32 voxels_x;
    int32 voxels_z;

    // Chunk coordinate of the window min. corner (-chunks / 2, the window is centered around 0/0)
    int32 origin_x;
    int32 origin_z;

    // Regions per axis + total (index = rz * regions_x + rx)
    int32 regions_x;
    int32 regions_z;
    int32 region_count;
};

/**
 * Window of a size in chunks (square)
 *
 * @param int32 chunks Chunks per axis (VOXEL_WORLD_CHUNKS_MIN..VOXEL_WORLD_CHUNKS_MAX, whole pairs of regions)
 *
 * @return VoxelWindowSize
 */
inline
VoxelWindowSize voxel_window_size(int32 chunks) NO_EXCEPT
{
    ASSERT_TRUE(chunks >= VOXEL_WORLD_CHUNKS_MIN && chunks <= VOXEL_WORLD_CHUNKS_MAX);
    ASSERT_TRUE(chunks % (2 * VOXEL_REGION_SIZE) == 0);

    VoxelWindowSize size;
    size.chunks_x = chunks;
    size.chunks_z = chunks;
    size.voxels_x = chunks * CHUNK_SIZE;
    size.voxels_z = chunks * CHUNK_SIZE;
    size.origin_x = -chunks / 2;
    size.origin_z = -chunks / 2;
    size.regions_x = chunks / VOXEL_REGION_SIZE;
    size.regions_z = chunks / VOXEL_REGION_SIZE;
    size.region_count = size.regions_x * size.regions_z;

    return size;
}

static_assert(VOXEL_WORLD_CHUNKS_MAX % (2 * VOXEL_REGION_SIZE) == 0, "The window must consist of whole pairs of regions");
static_assert(VOXEL_WORLD_CHUNKS_MIN % (2 * VOXEL_REGION_SIZE) == 0, "The window must consist of whole pairs of regions");
static_assert(VOXEL_MAP_GENERATED_CHUNKS >= VOXEL_WORLD_CHUNKS_MAX, "A generated map must be at least as large as the max. window");
static_assert(VOXEL_REGION_COUNT_MAX <= 64, "The dirty surface tiles are a 64 bit mask");

static_assert(VOXEL_WORLD_GENERATOR_Y == VOXEL_WORLD_GENERATOR_CHUNK_Y * CHUNK_SIZE, "CHUNK_SIZE changed");
static_assert(VOXEL_WORLD_MAX_HEIGHT <= 32768, "The surface heights are int16");

#endif
