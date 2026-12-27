/**
 * Tile cache of a baked world source (claude/streaming-world.md phase 2)
 *
 * The world source file (~100 MB) is never loaded completely: the tile table + features are read when the
 * world is opened, the tiles (256 x 256 samples = 4 km at level 0) are decoded on demand into a small LRU cache.
 *
 * The map works with a sample grid of its window: the level 0 samples that cover
 * the window + a margin (bilinear interpolation + the jitter of world_column), copied out of the cached tiles.
 * The terrain of a column is world_column(grid, absolute voxel x, absolute voxel z).
 *
 * Thread safety: one thread at a time (the voxel job lane of the map).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_WORLD_TILE_CACHE_H
#define COMS_ENTITY_VOXEL_WORLD_TILE_CACHE_H

#include "../../stdlib/Stdlib.h"
#include "../../system/FileUtils.cpp"
#include "WorldSource.h"

// Decoded tiles in memory (655 KB each)
#define WORLD_TILE_CACHE_SLOTS 12

// Max. entries of the tile table (all levels) and features
#define WORLD_TILE_TABLE_MAX 16384
#define WORLD_FEATURE_MAX 256

// Max. compressed tile size (LZ4 worst case of the raw tile)
#define WORLD_TILE_COMPRESSED_MAX (WORLD_TILE_RAW_SIZE + WORLD_TILE_RAW_SIZE / 255 + 64)

// Samples around the requested area of a grid (bilinear neighbor + jitter of world_column)
#define WORLD_GRID_MARGIN 3

// Max. samples per grid side: the map window (4096 voxels = 128 samples) + margins
#define WORLD_GRID_MAX_DIM 144

struct WorldTileCacheSlot {
    int32 level;
    int32 tx;
    int32 tz;
    bool valid;
    uint64 last_use;

    // WORLD_TILE_RAW_SIZE bytes, layout
    byte* raw;
};

// Level 0 samples of an area (owner of the WorldSampleGrid arrays)
struct WorldGridBuffer {
    int32 height[WORLD_GRID_MAX_DIM * WORLD_GRID_MAX_DIM];
    int32 water[WORLD_GRID_MAX_DIM * WORLD_GRID_MAX_DIM];
    uint8 biome[WORLD_GRID_MAX_DIM * WORLD_GRID_MAX_DIM];
    uint8 flags[WORLD_GRID_MAX_DIM * WORLD_GRID_MAX_DIM];

    // Features that can influence the area (world_column loops over them for every column)
    WorldFeature features[WORLD_FEATURE_MAX];

    WorldSampleGrid grid;
};

struct WorldTileCache {
    FileHandle fh;
    bool open;

    WorldSourceHeader header;

    WorldSourceTile* tiles;
    WorldFeature* features;

    byte* compressed;

    WorldTileCacheSlot slots[WORLD_TILE_CACHE_SLOTS];
    uint64 use_counter;

    // Statistics
    uint32 decoded;
    uint32 errors;
};

/**
 * Memory of the tile cache (tile table, features, compressed buffer, decoded tiles)
 *
 * @return size_t
 */
FORCE_INLINE
size_t world_tile_cache_memory_size() NO_EXCEPT
{
    return ALIGN_UP(sizeof(WorldSourceTile) * WORLD_TILE_TABLE_MAX, 64)
        + ALIGN_UP(sizeof(WorldFeature) * WORLD_FEATURE_MAX, 64)
        + ALIGN_UP(WORLD_TILE_COMPRESSED_MAX, 64)
        + (size_t) WORLD_TILE_CACHE_SLOTS * ALIGN_UP(WORLD_TILE_RAW_SIZE, 64);
}

/**
 * Initializes the cache inside of a memory block of world_tile_cache_memory_size() bytes (64 byte aligned)
 *
 * @param WorldTileCache*   cache   Cache
 * @param byte*             memory  Memory
 *
 * @return void
 */
inline
void world_tile_cache_init(WorldTileCache* const __restrict cache, byte* __restrict memory) NO_EXCEPT
{
    ZERO_PTR(cache);
    cache->fh = 0;

    cache->tiles = (WorldSourceTile *) memory;
    memory += ALIGN_UP(sizeof(WorldSourceTile) * WORLD_TILE_TABLE_MAX, 64);

    cache->features = (WorldFeature *) memory;
    memory += ALIGN_UP(sizeof(WorldFeature) * WORLD_FEATURE_MAX, 64);

    cache->compressed = memory;
    memory += ALIGN_UP(WORLD_TILE_COMPRESSED_MAX, 64);

    for (int32 i = 0; i < WORLD_TILE_CACHE_SLOTS; ++i) {
        cache->slots[i].valid = false;
        cache->slots[i].raw = memory;
        memory += ALIGN_UP(WORLD_TILE_RAW_SIZE, 64);
    }
}

/**
 * Closes the world source
 *
 * @param WorldTileCache* cache Cache
 *
 * @return void
 */
inline
void world_tile_cache_close(WorldTileCache* const cache) NO_EXCEPT
{
    if (cache->open) {
        file_close_handle(cache->fh);
    }

    cache->fh = 0;
    cache->open = false;

    for (int32 i = 0; i < WORLD_TILE_CACHE_SLOTS; ++i) {
        cache->slots[i].valid = false;
    }
}

/**
 * Checks the header of a world source file (exists + current version + voxel scale)
 * Outdated files (e.g. baked with another WORLD_VOXELS_PER_METER) are ignored and baked/copied again
 *
 * @param const char* path File path
 *
 * @return bool
 */
inline
bool world_source_file_is_valid(const char* const path) NO_EXCEPT
{
    FileHandle fh = file_read_handle_shared(path);
    if (!fh) {
        return false;
    }

    WorldSourceHeader header;
    const bool valid = file_read_at(fh, 0, &header, sizeof(header)) == sizeof(header)
        && header.version == WORLD_SOURCE_VERSION
        && header.sample_spacing == WORLD_SAMPLE_SPACING;

    file_close_handle(fh);

    return valid;
}

/**
 * Absolute path of a world source (worlds/<name>.omsworld next to the executable, otherwise ../world/<name>.omsworld)
 *
 * @param const char*   name    World name
 * @param char*         path    Output (PATH_MAX_LENGTH)
 *
 * @return bool The file exists
 */
inline
bool world_source_path(const char* const __restrict name, char* const __restrict path) NO_EXCEPT
{
    static const char* const DIRECTORIES[] = { "./worlds", "../world" };

    for (int32 i = 0; i < ARRAY_COUNT(DIRECTORIES); ++i) {
        char relative[PATH_MAX_LENGTH];
        sprintf_fast(relative, (int32) sizeof(relative), "%s/%s.omsworld", DIRECTORIES[i], name);
        relative_to_absolute(relative, path);

        if (world_source_file_is_valid(path)) {
            return true;
        }
    }

    return false;
}

/**
 * Opens a world source file (reads + validates the header, tile table and features)
 *
 * @param WorldTileCache*   cache   Cache
 * @param const char*       path    File path
 *
 * @return bool
 */
inline
bool world_tile_cache_open(WorldTileCache* const __restrict cache, const char* const __restrict path) NO_EXCEPT
{
    world_tile_cache_close(cache);

    FileHandle fh = file_read_handle_shared(path);
    if (!fh) {
        return false;
    }

    WorldSourceHeader* const header = &cache->header;
    const uint64 fh_size = file_size(fh);

    bool valid = file_read_at(fh, 0, header, sizeof(*header)) == sizeof(*header)
        && header->version == WORLD_SOURCE_VERSION
        && header->header_size == sizeof(WorldSourceHeader)
        && header->sample_spacing == WORLD_SAMPLE_SPACING
        && header->tile_size == WORLD_TILE_SIZE
        && header->width > 1 && header->depth > 1
        && header->levels > 0
        && header->tile_count > 0 && header->tile_count <= WORLD_TILE_TABLE_MAX
        && header->feature_count >= 0 && header->feature_count <= WORLD_FEATURE_MAX
        && header->file_size == fh_size;

    // The tile table must match the dimensions of the levels
    valid = valid && world_source_level_first_tile(header, header->levels) == header->tile_count;

    const uint32 table_size = valid ? (uint32) (sizeof(WorldSourceTile) * header->tile_count) : 0;
    const uint32 feature_size = valid ? (uint32) (sizeof(WorldFeature) * header->feature_count) : 0;

    valid = valid
        && file_read_at(fh, header->tile_table_offset, cache->tiles, table_size) == table_size
        && (feature_size == 0
            || file_read_at(fh, header->feature_offset, cache->features, feature_size) == feature_size
        );

    for (int32 i = 0; valid && i < header->tile_count; ++i) {
        const WorldSourceTile* const tile = &cache->tiles[i];
        valid = tile->raw_size == WORLD_TILE_RAW_SIZE
            && tile->compressed_size <= WORLD_TILE_COMPRESSED_MAX
            && tile->offset + tile->compressed_size <= fh_size;
    }

    if (!valid) {
        file_close_handle(fh);
        LOG_1("[ERROR] World source: invalid file %s", path);

        return false;
    }

    cache->fh = fh;
    cache->open = true;
    cache->use_counter = 0;

    return true;
}

/**
 * Returns a decoded tile (loads it into the LRU slot if necessary)
 *
 * @param WorldTileCache*   cache   Cache
 * @param int32             level   Mip level
 * @param int32             tx      Tile x
 * @param int32             tz      Tile z
 *
 * @return const byte* Raw tile, NULL on failure / outside of the world
 */
inline
const byte* world_tile_cache_tile(WorldTileCache* const cache, int32 level, int32 tx, int32 tz) NO_EXCEPT
{
    const WorldSourceHeader* const header = &cache->header;
    if (!cache->open || level < 0 || level >= header->levels) {
        return NULL;
    }

    const int32 tiles_x = world_source_level_tiles(header->width, level);
    const int32 tiles_z = world_source_level_tiles(header->depth, level);
    if ((uint32) tx >= (uint32) tiles_x || (uint32) tz >= (uint32) tiles_z) {
        return NULL;
    }

    ++cache->use_counter;

    WorldTileCacheSlot* lru = &cache->slots[0];
    for (int32 i = 0; i < WORLD_TILE_CACHE_SLOTS; ++i) {
        WorldTileCacheSlot* const slot = &cache->slots[i];
        if (slot->valid && slot->level == level && slot->tx == tx && slot->tz == tz) {
            slot->last_use = cache->use_counter;

            return slot->raw;
        }

        if (!slot->valid || (lru->valid && slot->last_use < lru->last_use)) {
            lru = slot;
        }
    }

    const WorldSourceTile* const tile = &cache->tiles[world_source_level_first_tile(header, level) + tz * tiles_x + tx];

    lru->valid = false;
    if (file_read_at(cache->fh, tile->offset, cache->compressed, tile->compressed_size) != tile->compressed_size
        || !world_source_tile_decode(cache->compressed, tile->compressed_size, lru->raw)
    ) {
        ++cache->errors;
        LOG_1("[ERROR] World source: corrupted tile %d %d (level %d)", tx, tz, level);

        return NULL;
    }

    lru->valid = true;
    lru->level = level;
    lru->tx = tx;
    lru->tz = tz;
    lru->last_use = cache->use_counter;
    ++cache->decoded;

    return lru->raw;
}

/**
 * Fills a sample grid with the level 0 samples that cover a voxel area (+ WORLD_GRID_MARGIN samples)
 *
 * Samples outside of the world repeat the border samples (same as world_column clamps on the whole grid).
 * The grid can be used with world_column for every column of the area.
 *
 * @param WorldTileCache*   cache   Cache
 * @param int32             min_vx  Absolute voxel x (inclusive)
 * @param int32             min_vz  Absolute voxel z (inclusive)
 * @param int32             max_vx  Absolute voxel x (inclusive)
 * @param int32             max_vz  Absolute voxel z (inclusive)
 * @param WorldGridBuffer*  out     Output
 *
 * @return bool false if the area is too large or a tile couldn't be read
 */
inline
bool world_tile_cache_grid(
    WorldTileCache* const __restrict cache,
    int32 min_vx, int32 min_vz,
    int32 max_vx, int32 max_vz,
    WorldGridBuffer* const __restrict out
) NO_EXCEPT
{
    const WorldSourceHeader* const header = &cache->header;
    if (!cache->open) {
        return false;
    }

    // Sample range (floor division, the voxels can be negative)
    const int32 s0x = (int32) floor((f64) (min_vx - header->origin_x) / WORLD_SAMPLE_SPACING) - WORLD_GRID_MARGIN;
    const int32 s0z = (int32) floor((f64) (min_vz - header->origin_z) / WORLD_SAMPLE_SPACING) - WORLD_GRID_MARGIN;
    const int32 s1x = (int32) floor((f64) (max_vx - header->origin_x) / WORLD_SAMPLE_SPACING) + WORLD_GRID_MARGIN;
    const int32 s1z = (int32) floor((f64) (max_vz - header->origin_z) / WORLD_SAMPLE_SPACING) + WORLD_GRID_MARGIN;

    const int32 width = s1x - s0x + 1;
    const int32 depth = s1z - s0z + 1;
    if (width > WORLD_GRID_MAX_DIM || depth > WORLD_GRID_MAX_DIM || width < 2 || depth < 2) {
        return false;
    }

    for (int32 z = 0; z < depth; ++z) {
        const int32 sz = oms_clamp(s0z + z, 0, header->depth - 1);

        for (int32 x = 0; x < width; ++x) {
            const int32 sx = oms_clamp(s0x + x, 0, header->width - 1);

            const byte* const raw = world_tile_cache_tile(cache, 0, sx / WORLD_TILE_SIZE, sz / WORLD_TILE_SIZE);
            if (!raw) {
                return false;
            }

            const int32 i = (sz % WORLD_TILE_SIZE) * WORLD_TILE_SIZE + sx % WORLD_TILE_SIZE;
            const int32 o = z * width + x;

            out->height[o] = ((const int32 *) raw)[i];
            out->water[o] = ((const int32 *) (raw + (size_t) WORLD_TILE_SAMPLES * 4))[i];
            out->biome[o] = raw[(size_t) WORLD_TILE_SAMPLES * 8 + i];
            out->flags[o] = raw[(size_t) WORLD_TILE_SAMPLES * 9 + i];
        }
    }

    WorldSampleGrid* const grid = &out->grid;
    grid->height = out->height;
    grid->water = out->water;
    grid->biome = out->biome;
    grid->flags = out->flags;
    grid->width = width;
    grid->depth = depth;
    grid->origin_x = header->origin_x + s0x * WORLD_SAMPLE_SPACING;
    grid->origin_z = header->origin_z + s0z * WORLD_SAMPLE_SPACING;
    grid->seed = header->seed;

    // Only the features that reach into the area (paved radius = 1.6 x the tower radius)
    int32 feature_count = 0;
    for (int32 i = 0; i < header->feature_count; ++i) {
        const WorldFeature* const feature = &cache->features[i];
        const int32 reach = feature->radius * 2 + WORLD_SAMPLE_SPACING;

        if (feature->x + reach < min_vx || feature->x - reach > max_vx
            || feature->z + reach < min_vz || feature->z - reach > max_vz
        ) {
            continue;
        }

        out->features[feature_count++] = *feature;
    }

    grid->features = out->features;
    grid->feature_count = feature_count;

    return true;
}

#endif
