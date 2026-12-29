/**
 * Surface of the map window: highest solid voxel + its type per column
 *
 * Derived from the voxels (the voxels are the source data) and persisted per region.
 * The base surface is the terrain without modifications (read from the base tiles): regions without a stored
 * tile use it, chunks that were never stored are built from it.
 * Used for everything that needs the terrain of the whole map without loading its voxels:
 * the static (far) LODs, the coarse LOD of the near area, the shadows, the player/weather ground height.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_TERRAIN_SURFACE_H
#define COMS_ENTITY_VOXEL_VOXEL_TERRAIN_SURFACE_H

#include "../../stdlib/Stdlib.h"
#include "../../thread/Atomic.h"
#include "VoxelWorldConfig.h"
#include "VoxelTypes.h"
#include "VoxelTerrainStorage.h"
#include "VoxelLiquid.h"
#include "VoxelSurfaceGap.h"

struct VoxelTerrainSurface {
    // width * depth entries (the map window), index = (z - min_z) * width + (x - min_x)
    // Highest solid voxel (-1 = no solid voxel in the column)
    int16* heights;

    // Type of the highest solid voxel
    uint8* types;

    // Base terrain (without modifications), same layout
    int16* base_heights;
    uint8* base_types;

    // Liquid of the base terrain (packed, relative to base_heights), same layout
    // Not editable yet -> no modified copy, not stored in the tiles (generated with the base terrain)
    uint16* base_liquids;

    // Highest placed liquid (voxels) above the highest solid voxel (packed, relative to heights), same layout
    // The liquid voxels are only in memory around the camera, everything farther away is drawn from this
    uint16* liquids;

    // Number of columns with a placed liquid per chunk of the window (row major)
    uint16* liquid_columns;

    // Empty space below tree crowns, bridges, ... (the distant LODs only draw the solid parts of these columns)
    VoxelSurfaceGaps gaps;

    // Voxel coordinate of heights[0]
    int32 min_x;
    int32 min_z;

    int32 width;
    int32 depth;

    // Regions with changed columns (bit = rz * regions_x + rx, regions_x = width / VOXEL_REGION_COLUMNS), saved with the next save
    atomic<uint64> tile_dirty;

    // Incremented by every change (e.g. the static LODs are rebuilt if it changed)
    atomic<uint32> version;

    // Incremented by every change of the placed liquids
    atomic<uint32> liquid_version;
};

/**
 * Returns the memory required for the surface
 *
 * @param const VoxelWindowSize* size Map window
 *
 * @return size_t
 */
FORCE_INLINE
size_t voxel_terrain_surface_memory_size(const VoxelWindowSize* const size) NO_EXCEPT
{
    const size_t columns = (size_t) size->voxels_x * size->voxels_z;

    return 2 * (ALIGN_UP(sizeof(int16) * columns, 64) + ALIGN_UP(sizeof(uint8) * columns, 64))
        + 2 * ALIGN_UP(sizeof(uint16) * columns, 64)
        + ALIGN_UP(sizeof(uint16) * (columns >> div_pow2(CHUNK_SIZE * CHUNK_SIZE)), 64)
        + voxel_surface_gaps_memory_size(size);
}

/**
 * Initializes the surface inside of a caller provided memory block of voxel_terrain_surface_memory_size() bytes
 *
 * @param VoxelTerrainSurface*      surface Surface
 * @param byte*                     memory  Memory (64 byte aligned)
 * @param const VoxelWindowSize*    size    Map window
 *
 * @return void
 */
inline
void voxel_terrain_surface_init(
    VoxelTerrainSurface* const __restrict surface, byte* __restrict memory, const VoxelWindowSize* const __restrict size
) NO_EXCEPT
{
    const size_t columns = (size_t) size->voxels_x * size->voxels_z;

    surface->heights = (int16 *) memory;
    memory += ALIGN_UP(sizeof(int16) * columns, 64);
    surface->types = (uint8 *) memory;
    memory += ALIGN_UP(sizeof(uint8) * columns, 64);
    surface->base_heights = (int16 *) memory;
    memory += ALIGN_UP(sizeof(int16) * columns, 64);
    surface->base_types = (uint8 *) memory;
    memory += ALIGN_UP(sizeof(uint8) * columns, 64);
    surface->base_liquids = (uint16 *) memory;
    memory += ALIGN_UP(sizeof(uint16) * columns, 64);
    surface->liquids = (uint16 *) memory;
    memory += ALIGN_UP(sizeof(uint16) * columns, 64);
    surface->liquid_columns = (uint16 *) memory;
    memory += ALIGN_UP(sizeof(uint16) * (columns >> div_pow2(CHUNK_SIZE * CHUNK_SIZE)), 64);
    voxel_surface_gaps_init(&surface->gaps, memory, size);

    surface->min_x = size->origin_x * CHUNK_SIZE;
    surface->min_z = size->origin_z * CHUNK_SIZE;
    surface->width = size->voxels_x;
    surface->depth = size->voxels_z;
    surface->tile_dirty.store(0);
    surface->version.store(0);

    // Not reset, the liquids of another map must have another version
    surface->liquid_version.fetch_add(1);

    memset(surface->heights, 0xFF, sizeof(int16) * columns);
    memset(surface->types, 0, sizeof(uint8) * columns);
    memset(surface->base_heights, 0xFF, sizeof(int16) * columns);
    memset(surface->base_types, 0, sizeof(uint8) * columns);
    memset(surface->base_liquids, 0, sizeof(uint16) * columns);
    memset(surface->liquids, 0, sizeof(uint16) * columns);
    memset(surface->liquid_columns, 0, sizeof(uint16) * (columns >> div_pow2(CHUNK_SIZE * CHUNK_SIZE)));
}

/**
 * Index of a column, -1 outside of the window
 *
 * @param const VoxelTerrainSurface*    surface Surface
 * @param int32                         x       Voxel x
 * @param int32                         z       Voxel z
 *
 * @return int32
 */
FORCE_INLINE
int32 voxel_terrain_surface_index(const VoxelTerrainSurface* const surface, int32 x, int32 z) NO_EXCEPT
{
    const int32 lx = x - surface->min_x;
    const int32 lz = z - surface->min_z;

    if ((uint32) lx >= (uint32) surface->width || (uint32) lz >= (uint32) surface->depth) {
        return -1;
    }

    return lz * surface->width + lx;
}

/**
 * Highest solid voxel of the base terrain
 *
 * @param const VoxelTerrainSurface*    surface Surface
 * @param int32                         x       Voxel x
 * @param int32                         z       Voxel z
 *
 * @return int32 -1 outside of the window
 */
FORCE_INLINE
int32 voxel_terrain_surface_base_height(const VoxelTerrainSurface* const surface, int32 x, int32 z) NO_EXCEPT
{
    const int32 index = voxel_terrain_surface_index(surface, x, z);

    return index < 0 ? -1 : surface->base_heights[index];
}

/**
 * Liquid surface of a column
 *
 * @param const VoxelTerrainSurface*    surface Surface
 * @param int32                         x       Voxel x
 * @param int32                         z       Voxel z
 * @param int32*                        kind    VoxelLiquidKind (output, optional)
 *
 * @return int32 y of the top face of the liquid, 0 = no liquid (or outside of the window)
 */
FORCE_INLINE
int32 voxel_terrain_surface_liquid(
    const VoxelTerrainSurface* const surface,
    int32 x,
    int32 z,
    int32* const kind = NULL
) NO_EXCEPT
{
    const int32 index = voxel_terrain_surface_index(surface, x, z);
    const uint16 liquid = index < 0 ? 0 : surface->base_liquids[index];

    if (kind) {
        *kind = voxel_liquid_kind(liquid);
    }

    return liquid ? voxel_liquid_level(surface->base_heights[index], liquid) : 0;
}

/**
 * Returns the highest solid voxel of a column
 *
 * @param const VoxelTerrainSurface*    surface Surface
 * @param int32                         x       World voxel x
 * @param int32                         z       World voxel z
 *
 * @return int32 -1 if the column is empty or outside of the map
 */
FORCE_INLINE
int32 voxel_terrain_surface_height(const VoxelTerrainSurface* const surface, int32 x, int32 z) NO_EXCEPT
{
    const int32 lx = x - surface->min_x;
    const int32 lz = z - surface->min_z;

    if ((uint32) lx >= (uint32) surface->width || (uint32) lz >= (uint32) surface->depth) {
        return -1;
    }

    return surface->heights[lz * surface->width + lx];
}

/**
 * Sets a column (marks its region dirty if it changed)
 *
 * @param VoxelTerrainSurface*  surface Surface
 * @param int32                 x       World voxel x
 * @param int32                 z       World voxel z
 * @param int32                 height  Highest solid voxel (-1 = empty)
 * @param uint8                 type    Type of the highest solid voxel
 *
 * @return bool The column changed
 */
inline
bool voxel_terrain_surface_set(VoxelTerrainSurface* const surface, int32 x, int32 z, int32 height, uint8 type) NO_EXCEPT
{
    const int32 lx = x - surface->min_x;
    const int32 lz = z - surface->min_z;

    if ((uint32) lx >= (uint32) surface->width || (uint32) lz >= (uint32) surface->depth) {
        return false;
    }

    const int32 index = lz * surface->width + lx;
    if (surface->heights[index] == (int16) height && surface->types[index] == type) {
        return false;
    }

    surface->heights[index] = (int16) height;
    surface->types[index] = type;

    const int32 rx = lx / VOXEL_REGION_COLUMNS;
    const int32 rz = lz / VOXEL_REGION_COLUMNS;
    surface->tile_dirty.fetch_or(1ULL << (rz * (surface->width / VOXEL_REGION_COLUMNS) + rx));
    surface->version.fetch_add(1);

    return true;
}

/**
 * Placed liquid of a column
 *
 * @param const VoxelTerrainSurface*    surface Surface
 * @param int32                         index   Column (voxel_terrain_surface_index)
 * @param int32*                        kind    VoxelLiquidKind (output)
 *
 * @return int32 y of the top face of the liquid, 0 = no liquid
 */
FORCE_INLINE
int32 voxel_terrain_surface_placed_liquid(
    const VoxelTerrainSurface* const surface,
    int32 index,
    int32* const kind
) NO_EXCEPT
{
    const uint16 liquid = surface->liquids[index];
    *kind = voxel_liquid_kind(liquid);

    return voxel_liquid_level(surface->heights[index], liquid);
}

/**
 * Sets the placed liquid of a column (marks its region dirty if it changed)
 *
 * @param VoxelTerrainSurface*  surface Surface
 * @param int32                 index   Column (voxel_terrain_surface_index)
 * @param int32                 kind    VoxelLiquidKind, VOXEL_LIQUID_NONE = no liquid
 * @param int32                 level   y of the top face of the liquid
 *
 * @return bool The column changed
 */
inline
bool voxel_terrain_surface_placed_liquid_set(
    VoxelTerrainSurface* const surface,
    int32 index,
    int32 kind,
    int32 level
) NO_EXCEPT
{
    const uint16 liquid = voxel_liquid_from_level(kind, surface->heights[index], level);
    const uint16 previous = surface->liquids[index];
    if (liquid == previous) {
        return false;
    }

    const int32 x = index % surface->width;
    const int32 z = index / surface->width;
    uint16* const count = &surface->liquid_columns[z / CHUNK_SIZE * (surface->width / CHUNK_SIZE) + x / CHUNK_SIZE];
    *count = (uint16) (*count + (liquid != 0) - (previous != 0));
    surface->liquids[index] = liquid;

    surface->tile_dirty.fetch_or(1ULL << (z / VOXEL_REGION_COLUMNS * (surface->width / VOXEL_REGION_COLUMNS) + x / VOXEL_REGION_COLUMNS));
    surface->liquid_version.fetch_add(1);

    return true;
}

/**
 * Counts the columns with a placed liquid of all chunks of a region
 *
 * @param VoxelTerrainSurface*  surface Surface
 * @param int32                 rx      Window region x
 * @param int32                 rz      Window region z
 *
 * @return void
 */
inline
void voxel_terrain_surface_liquids_count(VoxelTerrainSurface* const surface, int32 rx, int32 rz) NO_EXCEPT
{
    for (int32 cz = rz * VOXEL_REGION_SIZE; cz < (rz + 1) * VOXEL_REGION_SIZE; ++cz)
    for (int32 cx = rx * VOXEL_REGION_SIZE; cx < (rx + 1) * VOXEL_REGION_SIZE; ++cx) {
        int32 count = 0;
        for (int32 z = 0; z < CHUNK_SIZE; ++z) {
            const uint16* const row = surface->liquids + (size_t) (cz * CHUNK_SIZE + z) * surface->width
                + (size_t) cx * CHUNK_SIZE;
            for (int32 x = 0; x < CHUNK_SIZE; ++x) {
                count += row[x] != 0;
            }
        }
        surface->liquid_columns[cz * (surface->width / CHUNK_SIZE) + cx] = (uint16) count;
    }

    surface->liquid_version.fetch_add(1);
}

/**
 * Finds the placed liquids of a region in its stored chunks
 *
 * Only needed if the surface tile doesn't have them. The heights of the region must be set, its liquids must be 0
 *
 * @param VoxelTerrainSurface*  surface Surface
 * @param VoxelTerrainStorage*  storage Storage
 * @param int32                 rx      Window region x
 * @param int32                 rz      Window region z
 *
 * @return bool false if the region has no placed liquids
 */
inline
bool voxel_terrain_surface_liquids_rebuild(
    VoxelTerrainSurface* const __restrict surface, VoxelTerrainStorage* const __restrict storage, int32 rx, int32 rz
) NO_EXCEPT
{
    const size_t offset = (size_t) rz * VOXEL_REGION_COLUMNS * surface->width + (size_t) rx * VOXEL_REGION_COLUMNS;
    int32 lowest = VOXEL_WORLD_MAX_HEIGHT - 1;
    int32 highest = 0;
    for (int32 z = 0; z < VOXEL_REGION_COLUMNS; ++z)
    for (int32 x = 0; x < VOXEL_REGION_COLUMNS; ++x) {
        const int32 height = oms_max((int32) surface->heights[offset + (size_t) z * surface->width + x], 0);
        lowest = oms_min(lowest, height);
        highest = oms_max(highest, height);
    }

    int32 ax, az;
    voxel_terrain_region_absolute(storage, rx, rz, &ax, &az);

    // Liquids need something solid around them -> not more than one region above the terrain
    const int32 region_height = VOXEL_REGION_SIZE_Y * CHUNK_SIZE;
    const int32 first = oms_min(highest / region_height + 1, VOXEL_WORLD_CHUNKS_Y / VOXEL_REGION_SIZE_Y - 1);

    // Scratch that isn't used by the chunk decoder
    uint8* const voxels = storage->surface_raw;
    static_assert(sizeof(storage->surface_raw) >= VOXEL_CHUNK_VOXELS, "The scratch must fit a chunk");

    // The first liquid from the top is the highest one
    bool is_found = false;
    for (int32 ry = first; ry >= lowest / region_height; --ry) {
        if (!voxel_region_get(storage, VOXEL_REGION_KIND_CHUNKS, ax, ry, az, false)) {
            continue;
        }

        for (int32 cy = (ry + 1) * VOXEL_REGION_SIZE_Y - 1; cy >= oms_max(
            ry * VOXEL_REGION_SIZE_Y,
            lowest / CHUNK_SIZE
        ); --cy)
        for (int32 cz = 0; cz < VOXEL_REGION_SIZE; ++cz)
        for (int32 cx = 0; cx < VOXEL_REGION_SIZE; ++cx) {
            const v3_int32 chunk = {
                storage->origin_x + rx * VOXEL_REGION_SIZE + cx, cy,
                storage->origin_z + rz * VOXEL_REGION_SIZE + cz
            };
            if (!voxel_terrain_chunk_revision(storage, chunk)
                || voxel_terrain_chunk_read(storage, chunk, voxels) != VOXEL_CHUNK_READ_OK
            ) {
                continue;
            }

            for (int32 z = 0; z < CHUNK_SIZE; ++z)
            for (int32 x = 0; x < CHUNK_SIZE; ++x) {
                const size_t index = offset + (size_t) (cz * CHUNK_SIZE + z) * surface->width
                    + (size_t) (cx * CHUNK_SIZE + x);
                const int32 height = surface->heights[index];
                for (int32 y = CHUNK_SIZE - 1; y >= 0 && cy * CHUNK_SIZE + y > height && !surface->liquids[index]; --y) {
                    surface->liquids[index] = voxel_liquid_from_level(
                        voxel_liquid_kind_of_voxel(voxels[voxel_index(x, y, z)]), height, cy * CHUNK_SIZE + y + 1
                    );
                    is_found |= surface->liquids[index] != 0;
                }
            }
        }
    }

    return is_found;
}

/**
 * Finds the gaps of a region in its stored chunks
 *
 * Only needed if the surface tile doesn't have them. The heights of the region must be set.
 *
 * @param VoxelTerrainSurface*  surface Surface
 * @param VoxelTerrainStorage*  storage Storage
 * @param int32                 rx      Window region x
 * @param int32                 rz      Window region z
 *
 * @return void
 */
inline
void voxel_terrain_surface_gaps_rebuild(
    VoxelTerrainSurface* const __restrict surface, VoxelTerrainStorage* const __restrict storage, int32 rx, int32 rz
) NO_EXCEPT
{
    // Scratch that isn't used by the chunk decoder
    uint8* const scratch = storage->surface_raw;
    static_assert(
        sizeof(storage->surface_raw) >= (size_t) VOXEL_SURFACE_GAP_CHUNKS * VOXEL_CHUNK_VOXELS,
        "The scratch must fit a chunk column"
    );

    for (int32 cz = rz * VOXEL_REGION_SIZE; cz < (rz + 1) * VOXEL_REGION_SIZE; ++cz)
    for (int32 cx = rx * VOXEL_REGION_SIZE; cx < (rx + 1) * VOXEL_REGION_SIZE; ++cx) {
        const size_t offset = (size_t) cz * CHUNK_SIZE * surface->width + (size_t) cx * CHUNK_SIZE;
        const int32 top = voxel_surface_gaps_chunk_top(
            surface->heights + offset, surface->types + offset, surface->base_heights + offset, surface->width
        );
        if (top < 0) {
            voxel_surface_gap_page_set(&surface->gaps, cx, cz, NULL);
            continue;
        }

        VoxelSurfaceGapVoxels voxels;
        voxels.first = top / CHUNK_SIZE;
        for (int32 i = 0; i < VOXEL_SURFACE_GAP_CHUNKS; ++i) {
            voxels.voxels[i] = NULL;
            voxels.types[i] = VOXEL_SURFACE_GAP_VOXEL_BASE;

            const v3_int32 chunk = { storage->origin_x + cx, voxels.first - i, storage->origin_z + cz };
            uint8* const chunk_voxels = scratch + (size_t) i * VOXEL_CHUNK_VOXELS;
            if (chunk.y >= 0
                && voxel_terrain_chunk_revision(storage, chunk)
                && voxel_terrain_chunk_read(storage, chunk, chunk_voxels) == VOXEL_CHUNK_READ_OK
            ) {
                voxels.voxels[i] = chunk_voxels;
            }
        }

        voxel_surface_gaps_chunk_update(
            &surface->gaps,
            cx,
            cz,
            &voxels,
            surface->heights + offset,
            surface->types + offset,
            surface->base_heights + offset,
            surface->base_types + offset,
            surface->width
        );
    }
}

/**
 * Removes the gaps of a region
 *
 * @param VoxelTerrainSurface*  surface Surface
 * @param int32                 rx      Window region x
 * @param int32                 rz      Window region z
 *
 * @return void
 */
inline
void voxel_terrain_surface_gaps_clear(VoxelTerrainSurface* const surface, int32 rx, int32 rz) NO_EXCEPT
{
    for (int32 cz = rz * VOXEL_REGION_SIZE; cz < (rz + 1) * VOXEL_REGION_SIZE; ++cz)
    for (int32 cx = rx * VOXEL_REGION_SIZE; cx < (rx + 1) * VOXEL_REGION_SIZE; ++cx) {
        voxel_surface_gap_page_set(&surface->gaps, cx, cz, NULL);
    }
}

/**
 * Copies the base surface of a region into the surface
 *
 * @param VoxelTerrainSurface*  surface Surface
 * @param int32                 rx      Window region x
 * @param int32                 rz      Window region z
 *
 * @return void
 */
inline
void voxel_terrain_surface_region_reset(VoxelTerrainSurface* const surface, int32 rx, int32 rz) NO_EXCEPT
{
    for (int32 z = 0; z < VOXEL_REGION_COLUMNS; ++z) {
        const size_t offset = (size_t) (rz * VOXEL_REGION_COLUMNS + z) * surface->width
            + (size_t) rx * VOXEL_REGION_COLUMNS;
        memcpy(surface->heights + offset, surface->base_heights + offset, sizeof(int16) * VOXEL_REGION_COLUMNS);
        memcpy(surface->types + offset, surface->base_types + offset, sizeof(uint8) * VOXEL_REGION_COLUMNS);
        memset(surface->liquids + offset, 0, sizeof(uint16) * VOXEL_REGION_COLUMNS);
    }

    voxel_terrain_surface_gaps_clear(surface, rx, rz);
}

/**
 * Loads the stored surface tile of a region, regions without a tile get the base surface
 *
 * @param VoxelTerrainSurface*  surface Surface (base surface of the region is set)
 * @param VoxelTerrainStorage*  storage Storage
 * @param int32                 rx      Window region x
 * @param int32                 rz      Window region z
 *
 * @return bool false if the region has no (valid) tile
 */
inline
bool voxel_terrain_surface_region_load(
    VoxelTerrainSurface* const __restrict surface,
    VoxelTerrainStorage* const __restrict storage,
    int32 rx,
    int32 rz
) NO_EXCEPT
{
    const size_t offset = (size_t) rz * VOXEL_REGION_COLUMNS * surface->width + (size_t) rx * VOXEL_REGION_COLUMNS;
    bool has_liquids;
    bool has_gaps;
    const bool is_loaded = voxel_terrain_surface_read(
        storage, rx, rz,
        surface->heights + offset, surface->types + offset, surface->liquids + offset, &surface->gaps, surface->width,
        &has_liquids, &has_gaps
    );
    if (!is_loaded) {
        voxel_terrain_surface_region_reset(surface, rx, rz);
    }

    if (!has_liquids) {
        if (is_loaded) {
            for (int32 z = 0; z < VOXEL_REGION_COLUMNS; ++z) {
                memset(
                    surface->liquids + offset + (size_t) z * surface->width,
                    0,
                    sizeof(uint16) * VOXEL_REGION_COLUMNS
                );
            }
        }

        // The next save adds the liquids to the tile, regions without modifications don't need a tile
        if (voxel_terrain_surface_liquids_rebuild(surface, storage, rx, rz) || is_loaded) {
            surface->tile_dirty.fetch_or(1ULL << (rz * (surface->width / VOXEL_REGION_COLUMNS) + rx));
        }
    }
    voxel_terrain_surface_liquids_count(surface, rx, rz);

    if (is_loaded && !has_gaps) {
        voxel_terrain_surface_gaps_rebuild(surface, storage, rx, rz);
        surface->tile_dirty.fetch_or(1ULL << (rz * (surface->width / VOXEL_REGION_COLUMNS) + rx));
    }

    return is_loaded;
}

/**
 * Loads the surface of all regions (base surface must be set)
 *
 * @param VoxelTerrainSurface* surface Surface
 * @param VoxelTerrainStorage* storage Storage
 * @param uint64* missing Regions without (valid) surface tile (output, bit = rz * regions_x + rx)
 *
 * @return int32 Number of regions without (valid) surface tile
 */
inline
int32 voxel_terrain_surface_load(
    VoxelTerrainSurface* const __restrict surface,
    VoxelTerrainStorage* const __restrict storage,
    uint64* const __restrict missing_mask = NULL
) NO_EXCEPT
{
    const int32 regions_x = surface->width / VOXEL_REGION_COLUMNS;
    const int32 regions_z = surface->depth / VOXEL_REGION_COLUMNS;

    int32 missing = 0;
    uint64 mask = 0;

    surface->tile_dirty.store(0);

    for (int32 rz = 0; rz < regions_z; ++rz) {
        for (int32 rx = 0; rx < regions_x; ++rx) {
            if (!voxel_terrain_surface_region_load(surface, storage, rx, rz)) {
                ++missing;
                mask |= 1ULL << (rz * regions_x + rx);
            }
        }
    }

    if (missing_mask) {
        *missing_mask = mask;
    }

    surface->version.fetch_add(1);

    return missing;
}

/**
 * Moves the surface data with the map window (the regions that stay in the window keep their data)
 *
 * The new regions have to be filled by the caller.
 *
 * @param VoxelTerrainSurface*  surface Surface
 * @param int32                 drx     Window movement in regions (x)
 * @param int32                 drz     Window movement in regions (z)
 *
 * @return void
 */
inline
void voxel_terrain_surface_shift(VoxelTerrainSurface* const surface, int32 drx, int32 drz) NO_EXCEPT
{
    // New region (rx, rz) = old region (rx + drx, rz + drz)
    int16* const arrays16[4] = {
        surface->heights, surface->base_heights, (int16 *) surface->base_liquids, (int16 *) surface->liquids
    };
    uint8* const arrays8[2] = { surface->types, surface->base_types };

    const int32 dx = drx * VOXEL_REGION_COLUMNS;
    const int32 dz = drz * VOXEL_REGION_COLUMNS;
    const int32 width = surface->width;
    const int32 depth = surface->depth;

    const int32 copy_x0 = oms_max(0, -dx);
    const int32 copy_x1 = oms_min(width, width - dx);

    if (copy_x1 > copy_x0) {
        // Rows in the direction that doesn't overwrite unread rows
        for (int32 i = 0; i < depth; ++i) {
            const int32 z = dz >= 0 ? i : depth - 1 - i;
            const int32 src_z = z + dz;
            if (src_z < 0 || src_z >= depth) {
                continue;
            }

            for (int32 a = 0; a < 4; ++a) {
                memmove(
                    arrays16[a] + (size_t) z * width + copy_x0,
                    arrays16[a] + (size_t) src_z * width + copy_x0 + dx,
                    sizeof(int16) * (copy_x1 - copy_x0)
                );
            }

            for (int32 a = 0; a < 2; ++a) {
                memmove(
                    arrays8[a] + (size_t) z * width + copy_x0,
                    arrays8[a] + (size_t) src_z * width + copy_x0 + dx,
                    sizeof(uint8) * (copy_x1 - copy_x0)
                );
            }
        }
    }

    voxel_surface_gaps_shift(&surface->gaps, drx * VOXEL_REGION_SIZE, drz * VOXEL_REGION_SIZE);

    // Dirty tiles move with their regions (the regions that leave the window must be clean)
    const int32 regions_x = width / VOXEL_REGION_COLUMNS;
    const int32 regions_z = depth / VOXEL_REGION_COLUMNS;
    const uint64 dirty = surface->tile_dirty.load();
    uint64 moved = 0;
    for (int32 rz = 0; rz < regions_z; ++rz) {
        for (int32 rx = 0; rx < regions_x; ++rx) {
            const int32 sx = rx + drx;
            const int32 sz = rz + drz;
            if ((uint32) sx < (uint32) regions_x
                && (uint32) sz < (uint32) regions_z
                && (dirty & (1ULL << (sz * regions_x + sx)))
            ) {
                moved |= 1ULL << (rz * regions_x + rx);
            }
        }
    }

    surface->tile_dirty.store(moved);
    surface->version.fetch_add(1);

    // The new regions are counted when they are loaded
    for (int32 rz = 0; rz < regions_z; ++rz)
    for (int32 rx = 0; rx < regions_x; ++rx) {
        voxel_terrain_surface_liquids_count(surface, rx, rz);
    }
}

/**
 * Saves the dirty surface tiles
 *
 * @param VoxelTerrainSurface*  surface Surface
 * @param VoxelTerrainStorage*  storage Storage
 * @param uint64                tiles   Tiles to save (bit mask)
 *
 * @return uint64 Tiles that failed
 */
inline
uint64 voxel_terrain_surface_save(
    VoxelTerrainSurface* const __restrict surface,
    VoxelTerrainStorage* const __restrict storage,
    uint64 tiles
) NO_EXCEPT
{
    const int32 regions_x = surface->width / VOXEL_REGION_COLUMNS;
    const int32 region_count = regions_x * (surface->depth / VOXEL_REGION_COLUMNS);

    uint64 failed = 0;

    for (int32 i = 0; i < region_count; ++i) {
        if (!(tiles & (1ULL << i))) {
            continue;
        }

        const int32 rx = i % regions_x;
        const int32 rz = i / regions_x;
        const size_t offset = (size_t) rz * VOXEL_REGION_COLUMNS * surface->width + (size_t) rx * VOXEL_REGION_COLUMNS;

        if (!voxel_terrain_surface_write(
            storage,
            rx,
            rz,
            surface->heights + offset,
            surface->types + offset,
            surface->liquids + offset,
            &surface->gaps,
            surface->width
        )) {
            failed |= 1ULL << i;
        }
    }

    return failed;
}

#endif
