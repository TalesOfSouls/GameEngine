/**
 * Jingga
 *
 * Creation of a new map: writes the base tile of every region of the map bounds (+ the map view image)
 *
 * The map files are the only terrain source. The input of a new map (terrain generator, flat
 * generator or a baked world source) is only read here, once: every region is generated at voxel level and
 * stored as base tile. Opening, moving the window, the far terrain and the map
 * view only read the map files afterwards.
 *
 * The regions are generated in blocks (block_regions x block_regions regions, the size of the map window buffers),
 * the generation of a block runs in parallel, the tiles are written by the calling thread.
 * Regions that already have a base tile are skipped: an interrupted creation continues where it stopped.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_MAP_CREATE_H
#define COMS_ENTITY_VOXEL_VOXEL_MAP_CREATE_H

#include "../../stdlib/Stdlib.h"
#include "VoxelWorldConfig.h"
#include "VoxelWorld.h"
#include "VoxelLiquid.h"
#include "WorldSource.h"
#include "WorldTileCache.h"
#include "VoxelTerrainStorage.h"
#include "VoxelWorldMapImage.h"

// Parallel loop (the scene runs it on the thread pool, the map converter on its own threads)
// work(arg, index) is called once for every index 0..count-1
typedef void (*VoxelMapWorkFunc)(void* arg, int32 index);
typedef void (*VoxelMapParallelFunc)(void* user, VoxelMapWorkFunc work, void* arg, int32 count);

// Progress of a creation (regions done of total)
typedef void (*VoxelMapProgressFunc)(void* user, int32 done, int32 total);

// File of the map view image in the map directory
#define VOXEL_MAP_IMAGE_FILE "map_image.omsi"

/**
 * World source of a world map: stored in the map directory (maps/<map>/<world>.omsworld)
 *
 * The map directory contains everything the map needs: header, modified terrain/surface/objects
 * + the baked world source (base terrain, mip levels for the map view). The source is copied from the
 * world baker output the first time the map is opened.
 *
 * WARNING: The unmodified terrain is NOT stored as voxels, it is generated from the world source
 *          (133 x 87 km at 0.125 m would be several hundred GB of region files)
 *
 * @param const char*   map_name    Map name
 * @param const char*   world       World source name
 * @param char*         path        Output (PATH_MAX_LENGTH)
 *
 * @return bool The world source exists
 */
static inline
bool voxel_map_world_source(
    const char* const __restrict map_name,
    const char* const __restrict world,
    char* const __restrict path
) NO_EXCEPT
{
    char file[VOXEL_WORLD_SOURCE_NAME_LENGTH + 16];
    sprintf_fast(file, (int32) sizeof(file), "%s.omsworld", world);
    voxel_map_path(path, map_name, file);

    // An outdated copy (e.g. another voxel scale) is replaced by the current baker output
    if (world_source_file_is_valid(path)) {
        return true;
    }

    char source[PATH_MAX_LENGTH];
    if (!world_source_path(world, source)) {
        return false;
    }

    char directory[PATH_MAX_LENGTH];
    voxel_map_path(directory, map_name, NULL);
    if (!directory_exists(directory)) {
        directory_tree_create(directory);
    }

    if (file_copy(source, path) && file_exists(path)) {
        LOG_1("[INFO] Map: world source copied into the map directory (%s)", path);

        return true;
    }

    // Read only/full drive: the map still works with the baker output
    LOG_1("[WARN] Map: the world source couldn't be copied into the map directory (%s)", path);
    memcpy(path, source, PATH_MAX_LENGTH);

    return true;
}

/**
 * Generates the base terrain of a region from the input of a new map
 *
 * World source: world_column (grid = samples around the region),
 * terrain/flat generator: the generator at the absolute position.
 *
 * @param const VoxelMapHeader*     header  Header (generator)
 * @param const WorldSampleGrid*    grid    Samples around the region (world source)
 * @param int32                     ax0     Absolute voxel x of the region min. corner
 * @param int32                     az0     Absolute voxel z of the region min. corner
 * @param int16*                    heights Output (row stride = stride)
 * @param uint8*                    types   Output (row stride = stride)
 * @param uint16*                   liquids Output (row stride = stride)
 * @param int32                     stride  Row stride
 * @param int32                     steps   Runtime SIMD step size (VoxelStore::simd_steps)
 *
 * @return void
 */
inline
void voxel_map_create_region(
    const VoxelMapHeader* const __restrict header,
    const WorldSampleGrid* const __restrict grid,
    int32 ax0, int32 az0,
    int16* const __restrict heights,
    uint8* const __restrict types,
    uint16* const __restrict liquids,
    int32 stride,
    int32 steps
) NO_EXCEPT
{
    if (header->generator == VOXEL_MAP_GENERATOR_WORLD) {
        // Only the features that reach the region are tested per column (usually none)
        WorldFeature features[64];
        WorldSampleGrid region_grid = *grid;
        const int32 feature_count = world_features_in_area(
            grid, ax0, az0, ax0 + VOXEL_REGION_COLUMNS - 1, az0 + VOXEL_REGION_COLUMNS - 1,
            features, ARRAY_COUNT(features)
        );

        if (feature_count >= 0) {
            region_grid.features = features;
            region_grid.feature_count = feature_count;
        }

        WorldColumn row[VOXEL_REGION_COLUMNS];

        for (int32 z = 0; z < VOXEL_REGION_COLUMNS; ++z) {
            world_column_row(&region_grid, ax0, az0 + z, VOXEL_REGION_COLUMNS, row, steps);

            for (int32 x = 0; x < VOXEL_REGION_COLUMNS; ++x) {
                const WorldColumn column = row[x];
                const int32 h = oms_clamp(column.height + VOXEL_WORLD_SEA_Y, 0, VOXEL_WORLD_MAX_HEIGHT - 1);

                heights[z * stride + x] = (int16) h;
                types[z * stride + x] = (uint8) column.type;

                // Water level w of the world source = liquid surface VOXEL_WORLD_SEA_Y + w (the sea = 0)
                liquids[z * stride + x] = column.water == WORLD_NO_WATER
                    ? 0
                    : voxel_liquid_from_level(
                        voxel_liquid_kind_of_biome(column.water_biome),
                        h,
                        column.water + VOXEL_WORLD_SEA_Y
                    );
            }
        }

        return;
    }

    if (header->generator == VOXEL_MAP_GENERATOR_FLAT) {
        for (int32 z = 0; z < VOXEL_REGION_COLUMNS; ++z) {
            for (int32 x = 0; x < VOXEL_REGION_COLUMNS; ++x) {
                heights[z * stride + x] = VOXEL_WORLD_FLAT_HEIGHT;
                types[z * stride + x] = (uint8) voxel_world_voxel_type(
                    VOXEL_WORLD_FLAT_HEIGHT,
                    VOXEL_WORLD_FLAT_HEIGHT
                );
                liquids[z * stride + x] = 0;
            }
        }

        return;
    }

    // Terrain generator (absolute coordinates)
    VoxelWorldHeightmap strip;
    strip.min_x = ax0;
    strip.min_z = az0;
    strip.width = stride;
    strip.depth = VOXEL_REGION_COLUMNS;
    strip.scale = 1;
    strip.max_height = VOXEL_WORLD_GENERATOR_MAX_HEIGHT;
    strip.heights = heights;
    strip.types = NULL;
    strip.fine = &strip;
    strip.border_x = NULL;
    strip.border_z = NULL;

    // The generator writes whole rows of the stride -> region by region with the stride of a region
    if (stride != VOXEL_REGION_COLUMNS) {
        strip.width = VOXEL_REGION_COLUMNS;
        for (int32 z = 0; z < VOXEL_REGION_COLUMNS; z += VOXEL_WORLD_HEIGHT_GRID) {
            int16 rows[VOXEL_WORLD_HEIGHT_GRID * VOXEL_REGION_COLUMNS];
            strip.min_z = az0 + z;
            strip.depth = VOXEL_WORLD_HEIGHT_GRID;
            strip.heights = rows;
            voxel_world_heightmap_generate(&strip);

            for (int32 r = 0; r < VOXEL_WORLD_HEIGHT_GRID; ++r) {
                memcpy(
                    heights + (size_t) (z + r) * stride,
                    rows + r * VOXEL_REGION_COLUMNS,
                    sizeof(int16) * VOXEL_REGION_COLUMNS
                );
            }
        }
    } else {
        voxel_world_heightmap_generate(&strip);
    }

    for (int32 z = 0; z < VOXEL_REGION_COLUMNS; ++z) {
        for (int32 x = 0; x < VOXEL_REGION_COLUMNS; ++x) {
            const int32 h = heights[z * stride + x];
            types[z * stride + x] = (uint8) voxel_world_voxel_type(h, h);

            // Terrain generator: the sea up to the water level
            liquids[z * stride + x] = voxel_liquid_from_level(VOXEL_LIQUID_WATER, h, VOXEL_WORLD_WATER_LEVEL + 1);
        }
    }
}


struct VoxelMapCreate {
    // Header of the new map (bounds + input: generator, seed)
    const VoxelMapHeader* header;

    // Opened world source (generator VOXEL_MAP_GENERATOR_WORLD) + sample grid of a block
    WorldTileCache* world;
    WorldGridBuffer* grid;

    // Storage of the map (the base tiles are written), map view image
    VoxelTerrainStorage* storage;
    VoxelWorldMapImage* image;

    // Block buffers: block_regions^2 regions, row stride = block_regions * VOXEL_REGION_COLUMNS
    // (block_regions * VOXEL_REGION_COLUMNS must fit into the world sample grid = WORLD_GRID_MAX_DIM)
    int32 block_regions;
    int16* heights;
    uint8* types;
    uint16* liquids;

    // Parallel loop (NULL = serial) + progress (NULL = none)
    VoxelMapParallelFunc parallel;
    void* parallel_user;
    VoxelMapProgressFunc progress;
    void* progress_user;

    // Runtime SIMD step size (VoxelStore::simd_steps)
    int32 simd_steps;
};

struct VoxelMapCreateWork {
    const VoxelMapHeader* header;
    const WorldSampleGrid* grid;

    // Absolute voxel of the block min. corner, regions per block row, row stride
    int32 x0;
    int32 z0;
    int32 regions_x;
    int32 stride;

    int16* heights;
    uint8* types;
    uint16* liquids;

    // Runtime SIMD step size
    int32 simd_steps;
};

/**
 * Parallel work item: base terrain of one region of a block
 *
 * @param void* arg     VoxelMapCreateWork*
 * @param int32 index   Region index in the block (row major, regions_x per row)
 *
 * @return void
 */
static
void voxel_map_create_work(void* arg, int32 index) NO_EXCEPT
{
    const VoxelMapCreateWork* const work = (const VoxelMapCreateWork *) arg;
    const int32 rx = index % work->regions_x;
    const int32 rz = index / work->regions_x;
    const size_t offset = (size_t) rz * VOXEL_REGION_COLUMNS * work->stride + (size_t) rx * VOXEL_REGION_COLUMNS;

    voxel_map_create_region(
        work->header, work->grid,
        work->x0 + rx * VOXEL_REGION_COLUMNS, work->z0 + rz * VOXEL_REGION_COLUMNS,
        work->heights + offset, work->types + offset, work->liquids + offset, work->stride,
        work->simd_steps
    );
}

/**
 * Regions of the map bounds (absolute region coordinates, only regions that are completely inside of the bounds,
 * the map window never reaches the others since editor_map_window_bounds rounds inwards)
 *
 * @param const VoxelMapHeader* header  Header
 * @param int32*                r0x     First region x (output)
 * @param int32*                r0z     First region z (output)
 * @param int32*                r1x     End region x, exclusive (output)
 * @param int32*                r1z     End region z, exclusive (output)
 *
 * @return void
 */
inline
void voxel_map_create_regions(
    const VoxelMapHeader* const __restrict header,
    int32* const __restrict r0x, int32* const __restrict r0z,
    int32* const __restrict r1x, int32* const __restrict r1z
) NO_EXCEPT
{
    *r0x = voxel_floor_div(header->origin[0] + VOXEL_REGION_SIZE - 1, VOXEL_REGION_SIZE);
    *r0z = voxel_floor_div(header->origin[2] + VOXEL_REGION_SIZE - 1, VOXEL_REGION_SIZE);
    *r1x = oms_max(voxel_floor_div(header->origin[0] + header->chunks[0], VOXEL_REGION_SIZE), *r0x);
    *r1z = oms_max(voxel_floor_div(header->origin[2] + header->chunks[2], VOXEL_REGION_SIZE), *r0z);
}

/**
 * Writes the base tile of every region of the map bounds + the map view image (new map)
 *
 * World source: the image is built from its mip levels (+ cities/tower), generators: painted from the regions.
 *
 * @param VoxelMapCreate* create Creation (all members set)
 *
 * @return bool
 */
inline
bool voxel_map_create_tiles(VoxelMapCreate* const create) NO_EXCEPT
{
    const VoxelMapHeader* const header = create->header;
    const bool world = header->generator == VOXEL_MAP_GENERATOR_WORLD;
    if (world && (!create->world || !create->world->open)) {
        return false;
    }

    int32 r0x, r0z, r1x, r1z;
    voxel_map_create_regions(header, &r0x, &r0z, &r1x, &r1z);

    const int32 total = (r1x - r0x) * (r1z - r0z);
    const int32 block = create->block_regions;
    const int32 stride = block * VOXEL_REGION_COLUMNS;

    // Map view image
    if (world) {
        if (!voxel_world_map_image_world(create->image, create->world)) {
            LOG_1("[WARN] Map: the map view image couldn't be built");
        }
    } else {
        voxel_world_map_image_layout(
            create->image,
            r0x * VOXEL_REGION_COLUMNS, r0z * VOXEL_REGION_COLUMNS,
            (r1x - r0x) * VOXEL_REGION_COLUMNS, (r1z - r0z) * VOXEL_REGION_COLUMNS
        );
    }

    int32 done = 0;
    for (int32 bz = r0z; bz < r1z; bz += block) {
        for (int32 bx = r0x; bx < r1x; bx += block) {
            const int32 nx = oms_min(block, r1x - bx);
            const int32 nz = oms_min(block, r1z - bz);

            // Already written (interrupted creation): the block is skipped completely
            // (the image of a generated map is painted from the tiles of skipped blocks)
            int32 missing = 0;
            for (int32 rz = 0; rz < nz; ++rz) {
                for (int32 rx = 0; rx < nx; ++rx) {
                    missing += voxel_terrain_base_exists(create->storage, bx + rx, bz + rz) ? 0 : 1;
                }
            }

            const int32 x0 = bx * VOXEL_REGION_COLUMNS;
            const int32 z0 = bz * VOXEL_REGION_COLUMNS;

            if (missing) {
                if (world && !world_tile_cache_grid(
                    create->world,
                    x0,
                    z0,
                    x0 + nx * VOXEL_REGION_COLUMNS - 1,
                    z0 + nz * VOXEL_REGION_COLUMNS - 1,
                    create->grid
                )
                ) {
                    return false;
                }

                VoxelMapCreateWork work;
                work.header = header;
                work.grid = &create->grid->grid;
                work.x0 = x0;
                work.z0 = z0;
                work.regions_x = nx;
                work.stride = stride;
                work.heights = create->heights;
                work.types = create->types;
                work.liquids = create->liquids;
                work.simd_steps = create->simd_steps;

                if (create->parallel) {
                    create->parallel(create->parallel_user, voxel_map_create_work, &work, nx * nz);
                } else {
                    for (int32 i = 0; i < nx * nz; ++i) {
                        voxel_map_create_work(&work, i);
                    }
                }
            }

            for (int32 rz = 0; rz < nz; ++rz) {
                for (int32 rx = 0; rx < nx; ++rx) {
                    const size_t offset = (size_t) rz * VOXEL_REGION_COLUMNS * stride
                        + (size_t) rx * VOXEL_REGION_COLUMNS;
                    int16* const heights = create->heights + offset;
                    uint8* const types = create->types + offset;
                    uint16* const liquids = create->liquids + offset;

                    if (!missing) {
                        if (!world
                            && !voxel_terrain_base_read(
                                create->storage,
                                bx + rx,
                                bz + rz,
                                heights,
                                types,
                                liquids,
                                stride
                            )
                        ) {
                            return false;
                        }
                    } else if (!voxel_terrain_base_exists(create->storage, bx + rx, bz + rz)
                        && !voxel_terrain_base_write(create->storage, bx + rx, bz + rz, heights, types, liquids, stride)
                    ) {
                        LOG_1("[ERROR] Map: base tile %d %d couldn't be written", bx + rx, bz + rz);

                        return false;
                    }
                }
            }

            if (!world) {
                voxel_world_map_image_paint(
                    create->image, create->heights, create->types, create->heights, create->liquids,
                    stride, nx * VOXEL_REGION_COLUMNS, nz * VOXEL_REGION_COLUMNS, x0, z0
                );
            }

            done += nx * nz;
            if (create->progress) {
                create->progress(create->progress_user, done, total);
            }
        }
    }

    // Writes the headers of the written region files + closes them (the storage stays usable)
    voxel_terrain_storage_close(create->storage);

    char path[PATH_MAX_LENGTH];
    sprintf_fast(path, (int32) sizeof(path), "%s/%s", create->storage->directory, VOXEL_MAP_IMAGE_FILE);
    if (!voxel_world_map_image_write(create->image, path)) {
        LOG_1("[WARN] Map: the map view image couldn't be written");
    }

    return true;
}

#endif
