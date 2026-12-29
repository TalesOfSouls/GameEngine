/**
 * Persistent terrain storage of a map
 *
 * Directory layout (relative to the directory of the executable):
 *
 *      maps/<name>/map.omsmap                                  map header, written atomically
 *      maps/<name>/terrain/<sx>_<sz>/r_<x>_<y>_<z>.omsr        chunk region files
 *      maps/<name>/base/<sx>_<sz>/b_<x>_<z>.omsb               base tiles (unmodified terrain of every region)
 *      maps/<name>/surface/<sx>_<sz>/s_<x>_<z>.omss            surface tiles (highest voxel per column of a region)
 *      maps/<name>/objects/<sx>_<sz>/o_<x>_<z>.omso            objects/entities per region
 *
 *      All coordinates in the file system are absolute region coordinates (region = 16 x 16 (x 16) chunks),
 *      the engine works with coordinates local to the map window (absolute chunk = local chunk + window, y is never
 *      shifted). <sx>_<sz> = region / VOXEL_REGION_SHARD (directory sharding, a world map
 *      has millions of possible regions, only the edited ones exist).
 *
 * Region file = VOXEL_REGION_SIZE x VOXEL_REGION_SIZE_Y x VOXEL_REGION_SIZE chunks (surface file = 1 tile):
 *
 *      VoxelRegionFileHeader  64 bytes
 *      VoxelRegionEntry[]     32 bytes per chunk (index = (y * REGION + z) * REGION + x), surface file: 1 entry
 *      data                    sectors of VOXEL_REGION_SECTOR_SIZE bytes
 *
 *      Every chunk is loaded/saved independently: an entry points to the sectors of its encoded voxels
 * and stores the size, a crc32, a revision counter and the modification time.
 *      Uniform chunks (all air / all stone) have no data, the entry stores the type.
 *      A chunk that was never written is built from the base tile of its region, only modified chunks are stored.
 *
 *      Updates are copy on write: the new data is written into free sectors, then the entry is updated and the
 *      old sectors become free. An interrupted save leaves the old version intact (the entry still points to it),
 *      the crc32 detects partially written data.
 *
 *      The surface tile is the highest solid voxel + its type per column of a region incl. the modifications,
 *      the placed liquids + the empty space below tree crowns, bridges, ... (VoxelSurfaceGap.h)
 *      (needed for the far LODs, the shadows and the player without loading all voxels of the map).
 *      Only regions with modifications have a tile (the others = base tile).
 *
 *      The base tile is the unmodified terrain of a region at voxel level: highest solid voxel, its type and the
 *      liquid per column (the voxels below follow from the depth with voxel_base_type) + coarse samples for
 *      the far terrain. Every region of the map bounds has one: the map files are the only terrain source, the
 *      inputs (world source, terrain/flat generator) are only used once when VoxelMapCreate.h creates the map.
 *      Base file = 3 entries: 0 = tile, 1/2 = coarse samples (VOXEL_BASE_COARSE_*).
 *
 * Why not SQLite (one row per chunk)?
 *      - Comparable random access per chunk, but the hot reloadable game library would need sqlite linked in
 *        (only the executable links it), and every chunk read would go through the SQL layer.
 *      - The custom format has no dependency, decodes straight into the voxel cache and keeps the per chunk
 *        revision/timestamp/checksum the multiplayer sync needs. The interface (read/write chunk by coordinate +
 *        revision) is small, a database or network backend can replace this file without touching the map code.
 *
 * Thread safety: one thread at a time (the voxel job lane).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_TERRAIN_STORAGE_H
#define COMS_ENTITY_VOXEL_VOXEL_TERRAIN_STORAGE_H

#include <time.h>

#include "../../stdlib/Stdlib.h"
#include "../../system/FileUtils.cpp"
#include "../../hash/Crc.h"
#include "../../compression/LZ4.h"
#include "VoxelWorldConfig.h"
#include "VoxelTypes.h"
#include "VoxelChunkCodec.h"
#include "VoxelSurfaceGap.h"

// Directory of all maps, relative to the executable like all other files (settings.cfg, themes, ...)
// WARNING: Never use this relative path directly for file access, it would be relative to the working directory,
//          which depends on how the application was started (IDE, shortcut, command line)
#define VOXEL_MAP_NAME_LENGTH 32

/**
 * Absolute path of the maps directory
 *
 * The path is created on the first call, the initialization of the function static is thread safe
 * (the map jobs run on pool workers)
 *
 * @return const char*
 */
inline
const char* voxel_maps_directory() NO_EXCEPT
{
    static char maps_path[PATH_MAX_LENGTH];
    static int32 maps_path_length = 0;

    if (!maps_path_length) {
        relative_to_absolute("./maps", maps_path);
        maps_path_length = (int32) str_length(maps_path);
    }

    return maps_path;
}

// 1 = old 4 chunk high map, 2 = vertical frame + window, 3 = base tiles of every region (converted)
#define VOXEL_MAP_VERSION 3

#define VOXEL_REGION_VERSION 2

// Chunks per region and axis (x/z: VOXEL_REGION_SIZE in VoxelWorldConfig.h)
#define VOXEL_REGION_SIZE_Y 16
#define VOXEL_REGION_SECTOR_SIZE 256

// Regions per directory and axis
#define VOXEL_REGION_SHARD 32

// Max. region file size = 64 MB (worst case all chunks incompressible = 128 MB -> the file is full, logged)
#define VOXEL_REGION_MAX_SECTORS (256 * 1024)

#define VOXEL_REGION_CHUNK_COUNT (VOXEL_REGION_SIZE * VOXEL_REGION_SIZE * VOXEL_REGION_SIZE_Y)
#define VOXEL_REGION_ENTRY_COUNT VOXEL_REGION_CHUNK_COUNT

// Columns per region and axis
#define VOXEL_REGION_COLUMNS (VOXEL_REGION_SIZE * CHUNK_SIZE)

// Open region files (LRU)
#define VOXEL_REGION_CACHE 8

enum VoxelRegionKind : byte {
    VOXEL_REGION_KIND_CHUNKS,
    VOXEL_REGION_KIND_SURFACE,
    VOXEL_REGION_KIND_BASE,
};

// Entries of a base file: tile + coarse sample levels
#define VOXEL_BASE_ENTRY_TILE 0
#define VOXEL_BASE_COARSE_LEVELS 2
#define VOXEL_BASE_ENTRY_COUNT (1 + VOXEL_BASE_COARSE_LEVELS)

// Coarse samples per region side of a level (level 0 = every 32 voxels, level 1 = every 128 voxels)
#define VOXEL_BASE_COARSE_DIM_0 16

FORCE_INLINE
int32 voxel_base_coarse_dim(int32 level) NO_EXCEPT
{
    return VOXEL_BASE_COARSE_DIM_0 >> (2 * level);
}

// One column of the base terrain at a coarse sample position
struct VoxelBaseCoarseSample {
    // Highest solid voxel (local y), its VoxelType + the liquid above it, packed by voxel_liquid_pack
    int16 top;
    uint16 liquid;
    uint8 type;
    uint8 reserved;
};

static_assert(sizeof(VoxelBaseCoarseSample) == 6, "Coarse sample size changed");

/**
 * Entries of a region file kind
 *
 * @param byte kind VoxelRegionKind
 *
 * @return uint32
 */
FORCE_INLINE
uint32 voxel_region_kind_entry_count(byte kind) NO_EXCEPT
{
    return kind == VOXEL_REGION_KIND_CHUNKS
        ? VOXEL_REGION_ENTRY_COUNT
        : (kind == VOXEL_REGION_KIND_BASE ? VOXEL_BASE_ENTRY_COUNT : 1);
}

static_assert(VOXEL_WORLD_CHUNKS_Y % VOXEL_REGION_SIZE_Y == 0, "The vertical frame must consist of whole regions");

enum VoxelMapGenerator : byte {
    // Plains + mountains (value noise)
    VOXEL_MAP_GENERATOR_TERRAIN,

    // Flat grass at VOXEL_WORLD_FLAT_HEIGHT
    VOXEL_MAP_GENERATOR_FLAT,

    // Streaming world from a baked world source (world)
    VOXEL_MAP_GENERATOR_WORLD,
};

#define VOXEL_WORLD_SOURCE_NAME_LENGTH 32

// map.omsmap (256 bytes, little endian)
struct VoxelMapHeader {
    uint16 version;
    uint16 header_size;

    char name[VOXEL_MAP_NAME_LENGTH];

    uint32 seed;

    // Unix time [s]
    uint64 created;
    uint64 modified;

    // Incremented by every save
    uint64 revision;

    // Next id of a new object
    uint64 next_object_id;

    byte generator;

    // Version of the object files, defined by the app, 0 = older than this field
    byte object_version;
    byte reserved0[2];

    // Bounds of the map in absolute chunk coordinates (min. corner + size)
    // Generated maps: VOXEL_MAP_GENERATED_CHUNKS around 0/0, world maps: the area of the world source
    int32 origin[3];
    int32 chunks[3];

    int32 chunk_size;
    int32 region_size;
    int32 water_level;
    int32 region_size_y;

    // Current map window: absolute chunk = local chunk + window (x/z, multiple of VOXEL_REGION_SIZE)
    int32 window[2];

    // Position of the camera when the map was saved (local to the window, world units)
    f32 camera[3];
    uint32 has_camera;

    // World maps: name of the world source (worlds/<world>.omsworld)
    char world[VOXEL_WORLD_SOURCE_NAME_LENGTH];

    byte reserved[256 - 2 - 2 - VOXEL_MAP_NAME_LENGTH - 4 - 8 * 4 - 4 - 12 - 12 - 16 - 8 - 16 - VOXEL_WORLD_SOURCE_NAME_LENGTH];
};
static_assert(sizeof(VoxelMapHeader) == 256, "Map header size changed");

struct VoxelRegionFileHeader {
    uint16 version;
    uint16 header_size;

    // Absolute region coordinate
    int32 region_x;
    int32 region_y;
    int32 region_z;

    uint16 chunks_x;
    uint16 chunks_y;
    uint16 chunks_z;
    uint16 sector_size;

    uint32 entry_count;

    // First sector of the data area
    uint32 data_sector;

    // Highest revision of the entries
    uint64 revision;

    // @type VoxelRegionKind
    uint32 kind;

    byte reserved[20];
};
static_assert(sizeof(VoxelRegionFileHeader) == 64, "Region header size changed");

/**
 * Reads the region header (offset 0)
 *
 * @return bool false if the header couldn't be read completely
 */
inline
bool voxel_region_header_read(FileHandle fh, VoxelRegionFileHeader* const header) NO_EXCEPT
{
    return file_read_at(fh, 0, header, sizeof(*header)) == sizeof(*header);
}

enum VoxelRegionEntryEncoding : uint16 {
    // Never written (a chunk without data is air)
    VOXEL_REGION_ENTRY_NONE,

    // All voxels have the type `uniform`, no data
    VOXEL_REGION_ENTRY_UNIFORM,

    // Encoded chunk
    VOXEL_REGION_ENTRY_CHUNK,

    // Encoded surface tile
    VOXEL_REGION_ENTRY_SURFACE,

    // Encoded base tile (surface tile + liquids)
    VOXEL_REGION_ENTRY_BASE,

    // Coarse samples of a base tile (VoxelBaseCoarseSample[], raw)
    VOXEL_REGION_ENTRY_COARSE,

    // Encoded surface tile + the placed liquids of its columns
    VOXEL_REGION_ENTRY_SURFACE_LIQUIDS,

    // Encoded surface tile + the placed liquids + the gaps of its columns
    VOXEL_REGION_ENTRY_SURFACE_GAPS,
};

struct VoxelRegionEntry {
    // First sector, 0 = no data
    uint32 sector;

    // Size of the data in bytes
    uint32 size;

    // crc32 of the data
    uint32 checksum;

    // Incremented by every save of this entry (conflict detection for a future multiplayer sync)
    uint32 revision;

    // Unix time of the last save [s]
    uint64 modified;

    // @type VoxelRegionEntryEncoding
    uint16 encoding;
    uint16 uniform;

    uint32 reserved;
};
static_assert(sizeof(VoxelRegionEntry) == 32, "Region entry size changed");

struct VoxelRegion {
    // Absolute region coordinate, valid = false: slot unused
    int32 x;
    int32 y;
    int32 z;
    byte kind;
    bool valid;

    FileHandle fh;

    // Opened for writing (the file exists)
    bool writable;

    uint64 last_use;

    // Entries of the file (VOXEL_REGION_ENTRY_COUNT or 1 for a surface file)
    uint32 entry_count;

    // Sectors of the file (incl. header + table)
    uint32 sector_count;
    uint32 data_sector;

    VoxelRegionFileHeader header;
    VoxelRegionEntry entries[VOXEL_REGION_ENTRY_COUNT];

    // 1 bit per sector
    uint64 used[VOXEL_REGION_MAX_SECTORS / 64];
};

// Max. raw size of a surface/base tile (height worst case 3 bytes + type + liquid 2 bytes + gap 4 bytes per column)
#define VOXEL_SURFACE_TILE_RAW_MAX (VOXEL_REGION_COLUMNS * VOXEL_REGION_COLUMNS * 10 + VOXEL_REGION_SIZE * VOXEL_REGION_SIZE + 16)

struct VoxelTerrainStorage {
    // maps/<name>
    char directory[PATH_MAX_LENGTH];

    // Map window: absolute chunk = local chunk + window (x/z)
    int32 window_x;
    int32 window_z;

    // Chunk coordinate of the window min. corner (VoxelWindowSize::origin_x/z)
    int32 origin_x;
    int32 origin_z;

    uint64 use_counter;

    // Runtime SIMD step size of the chunk/tile codecs (set by the owner, 0 = scalar)
    int32 simd_steps;

    // Errors since the map was opened (corrupted data, failed writes)
    uint32 error_count;

    VoxelRegion regions[VOXEL_REGION_CACHE];

    VoxelCodecScratch codec;
    byte chunk_buffer[VOXEL_CODEC_MAX_SIZE];

    byte surface_raw[VOXEL_SURFACE_TILE_RAW_MAX];
    byte surface_buffer[VOXEL_SURFACE_TILE_RAW_MAX + VOXEL_SURFACE_TILE_RAW_MAX / 255 + 16];
};

/**
 * Returns the current unix time
 *
 * @return uint64 Seconds
 */
FORCE_INLINE
uint64 voxel_map_time() NO_EXCEPT
{
    return (uint64) time(NULL);
}

/**
 * Checks if a map name is valid (a-z, 0-9, _ and -, 1..VOXEL_MAP_NAME_LENGTH-1 characters)
 *
 * The name is used as directory name.
 *
 * @param const char* name Map name
 *
 * @return bool
 */
inline
bool voxel_map_name_is_valid(const char* name) NO_EXCEPT
{
    int32 length = 0;
    for (const char* c = name; *c; ++c, ++length) {
        const bool valid = (*c >= 'a' && *c <= 'z')
            || (*c >= 'A' && *c <= 'Z')
            || (*c >= '0' && *c <= '9')
            || *c == '_' || *c == '-';

        if (!valid || length >= VOXEL_MAP_NAME_LENGTH - 1) {
            return false;
        }
    }

    return length > 0;
}

/**
 * Builds a path inside of the map directory
 *
 * @param char*         out         Output (PATH_MAX_LENGTH)
 * @param const char*   map_name    Map name
 * @param const char*   file        File inside of the map directory (NULL = the directory itself)
 *
 * @return void
 */
inline
void voxel_map_path(
    char* const __restrict out,
    const char* const __restrict map_name,
    const char* const __restrict file
) NO_EXCEPT
{
    if (file) {
        sprintf_fast(out, PATH_MAX_LENGTH, "%s/%s/%s", voxel_maps_directory(), map_name, file);
    } else {
        sprintf_fast(out, PATH_MAX_LENGTH, "%s/%s", voxel_maps_directory(), map_name);
    }
}

/**
 * Initializes a map header
 *
 * Generated maps: bounds = VOXEL_MAP_GENERATED_CHUNKS around 0/0, world maps: the caller sets the bounds + window
 *
 * @param VoxelMapHeader*   header      Header
 * @param const char*       name        Map name
 * @param uint32            seed        Generator seed
 * @param VoxelMapGenerator generator   Generator
 *
 * @return void
 */
inline
void voxel_map_header_init(
    VoxelMapHeader* const __restrict header,
    const char* const __restrict name,
    uint32 seed,
    VoxelMapGenerator generator
) NO_EXCEPT
{
    ZERO_PTR(header);
    header->version = VOXEL_MAP_VERSION;
    header->header_size = (uint16) sizeof(VoxelMapHeader);

    memcpy(header->name, name, str_length(name, sizeof(header->name) - 1));

    header->seed = seed;
    header->generator = generator;

    // Generated map: VOXEL_MAP_GENERATED_CHUNKS centered around 0/0
    header->origin[0] = -VOXEL_MAP_GENERATED_CHUNKS / 2;
    header->origin[1] = VOXEL_WORLD_ORIGIN_Y;
    header->origin[2] = -VOXEL_MAP_GENERATED_CHUNKS / 2;
    header->chunks[0] = VOXEL_MAP_GENERATED_CHUNKS;
    header->chunks[1] = VOXEL_WORLD_CHUNKS_Y;
    header->chunks[2] = VOXEL_MAP_GENERATED_CHUNKS;

    header->chunk_size = CHUNK_SIZE;
    header->region_size = VOXEL_REGION_SIZE;
    header->region_size_y = VOXEL_REGION_SIZE_Y;
    header->water_level = VOXEL_WORLD_WATER_LEVEL;

    header->created = voxel_map_time();
    header->modified = header->created;
    header->revision = 0;

    // Id 0 = no object
    header->next_object_id = 1;
}

/**
 * Writes the map header (atomic replace)
 *
 * @param const VoxelMapHeader* header Header
 *
 * @return bool
 */
inline
bool voxel_map_header_write(const VoxelMapHeader* const header) NO_EXCEPT
{
    char path[PATH_MAX_LENGTH];
    voxel_map_path(path, header->name, NULL);
    if (!directory_tree_create(path)) {
        return false;
    }

    voxel_map_path(path, header->name, "map.omsmap");

    FileBody file = {};
    file.size = sizeof(*header);
    file.content = (byte *) header;

    return file_write_atomic(path, &file);
}

/**
 * Reads + validates a map header
 *
 * @param const char*       map_name    Map name
 * @param VoxelMapHeader*   header      Output
 *
 * @return bool false if the map doesn't exist, is corrupted, has an old format (voxel_map_header_version tells which one)
 *              or was created with different dimensions
 */
inline
bool voxel_map_header_read(const char* const __restrict map_name, VoxelMapHeader* const __restrict header) NO_EXCEPT
{
    char path[PATH_MAX_LENGTH];
    voxel_map_path(path, map_name, "map.omsmap");

    if (file_read_buffer(path, header, sizeof(*header)) != (int64) sizeof(*header)) {
        return false;
    }

    if (header->header_size != sizeof(VoxelMapHeader)
        || header->chunk_size != CHUNK_SIZE
        || header->region_size != VOXEL_REGION_SIZE
    ) {
        return false;
    }

    return header->version == VOXEL_MAP_VERSION
        && header->chunks[1] == VOXEL_WORLD_CHUNKS_Y
        && header->region_size_y == VOXEL_REGION_SIZE_Y
        && header->generator <= VOXEL_MAP_GENERATOR_WORLD
        && header->window[0] % VOXEL_REGION_SIZE == 0
        && header->window[1] % VOXEL_REGION_SIZE == 0;
}

/**
 * Format version of a map without validating it (old formats can't be opened)
 *
 * @param const char* map_name Map name
 *
 * @return int32 Version, 0 if the header can't be read
 */
inline
int32 voxel_map_header_version(const char* const map_name) NO_EXCEPT
{
    char path[PATH_MAX_LENGTH];
    voxel_map_path(path, map_name, "map.omsmap");

    VoxelMapHeader header;
    if (file_read_buffer(path, &header, sizeof(header)) != (int64) sizeof(header)) {
        return 0;
    }

    return (int32) header.version;
}

// Map list
////////////////////////////////////////
// The maps are read from disk page by page (e.g. only the cached rows of a map table), there is no list in memory.
// Index = sub directory of the maps directory in the order of the file system,
// directories without a valid map header are part of the list (VoxelMapInfo::valid = false)

// Max. maps per voxel_map_list() call
#define VOXEL_MAP_LIST_BATCH 64

struct VoxelMapInfo {
    char name[VOXEL_MAP_NAME_LENGTH];
    uint32 seed;
    byte generator;

    // false = no valid map header (damaged map or another directory)
    bool valid;
};

/**
 * @return int32 Number of maps (sub directories of the maps directory)
 */
FORCE_INLINE
int32 voxel_map_count() NO_EXCEPT
{
    return directory_list_subdirectories(voxel_maps_directory(), NULL, VOXEL_MAP_NAME_LENGTH, 0);
}

/**
 * Reads the maps first .. first + count - 1
 *
 * @param VoxelMapInfo* maps    Output maps
 * @param int32         first   Index of the first map
 * @param int32         count   Max. number of maps (<= VOXEL_MAP_LIST_BATCH)
 *
 * @return int32 Number of maps written (less than count at the end of the list)
 */
inline
int32 voxel_map_list(VoxelMapInfo* const maps, int32 first, int32 count) NO_EXCEPT
{
    ASSERT_TRUE(first >= 0 && count <= VOXEL_MAP_LIST_BATCH);

    char names[VOXEL_MAP_LIST_BATCH][VOXEL_MAP_NAME_LENGTH];
    const int32 total = directory_list_subdirectories(
        voxel_maps_directory(),
        &names[0][0],
        VOXEL_MAP_NAME_LENGTH,
        count,
        first
    );
    count = oms_clamp(total - first, 0, count);

    for (int32 i = 0; i < count; ++i) {
        VoxelMapInfo* const map = &maps[i];
        ZERO_PTR(map);
        memcpy(map->name, names[i], sizeof(map->name));

        VoxelMapHeader header;
        if (!voxel_map_name_is_valid(map->name) || !voxel_map_header_read(map->name, &header)) {
            continue;
        }

        map->valid = true;
        map->seed = header.seed;
        map->generator = header.generator;
    }

    return count;
}

/**
 * @param const char* name Map name
 *
 * @return int32 Index of the map in the list or -1
 */
FORCE_INLINE
int32 voxel_map_find(const char* const name) NO_EXCEPT
{
    return directory_subdirectory_index(voxel_maps_directory(), name, VOXEL_MAP_NAME_LENGTH);
}

// Region files
////////////////////////////////////////

/**
 * Floor division
 *
 * @param int32 a Value
 * @param int32 b Divisor (> 0)
 *
 * @return int32
 */
FORCE_INLINE
int32 voxel_floor_div(int32 a, int32 b) NO_EXCEPT
{
    return (a >= 0 ? a : a - b + 1) / b;
}

/**
 * Positive modulo
 *
 * @param int32 a Value
 * @param int32 b Divisor (> 0)
 *
 * @return int32
 */
FORCE_INLINE
int32 voxel_mod(int32 a, int32 b) NO_EXCEPT
{
    const int32 m = a % b;

    return m < 0 ? m + b : m;
}

/**
 * Initializes the storage of a map (no files are opened yet)
 *
 * The window origin (origin_x/z) is set by the owner of the map.
 *
 * @param VoxelTerrainStorage*  storage     Storage
 * @param const char*           map_name    Map name
 *
 * @return void
 */
inline
void voxel_terrain_storage_init(
    VoxelTerrainStorage* const __restrict storage,
    const char* const __restrict map_name
) NO_EXCEPT
{
    voxel_map_path(storage->directory, map_name, NULL);
    storage->use_counter = 0;
    storage->error_count = 0;
    storage->window_x = 0;
    storage->window_z = 0;

    for (int32 i = 0; i < VOXEL_REGION_CACHE; ++i) {
        storage->regions[i].valid = false;
        storage->regions[i].fh = 0;
    }
}

/**
 * Absolute region coordinate (x/z) of a window region (0 .. VoxelWindowSize::regions_x/z - 1)
 *
 * @param const VoxelTerrainStorage*    storage Storage
 * @param int32                         rx      Window region x
 * @param int32                         rz      Window region z
 * @param int32*                        ax      Absolute region x (output)
 * @param int32*                        az      Absolute region z (output)
 *
 * @return void
 */
FORCE_INLINE
void voxel_terrain_region_absolute(
    const VoxelTerrainStorage* const storage,
    int32 rx,
    int32 rz,
    int32* const ax,
    int32* const az
) NO_EXCEPT
{
    *ax = voxel_floor_div(storage->origin_x + storage->window_x, VOXEL_REGION_SIZE) + rx;
    *az = voxel_floor_div(storage->origin_z + storage->window_z, VOXEL_REGION_SIZE) + rz;
}

/**
 * Builds the path of a region file (+ its directory)
 *
 * @param const VoxelTerrainStorage*    storage Storage
 * @param byte                          kind    VoxelRegionKind
 * @param int32                         rx      Absolute region x
 * @param int32                         ry      Absolute region y (chunk files)
 * @param int32                         rz      Absolute region z
 * @param char*                         path    Output (PATH_MAX_LENGTH)
 * @param char*                         dir     Directory of the file (optional output)
 *
 * @return void
 */
inline
void voxel_region_path(
    const VoxelTerrainStorage* const __restrict storage,
    byte kind, int32 rx, int32 ry, int32 rz,
    char* const __restrict path,
    char* const __restrict dir = NULL
) NO_EXCEPT
{
    char directory[PATH_MAX_LENGTH];
    sprintf_fast(
        directory, (int32) sizeof(directory), "%s/%s/%d_%d",
        storage->directory,
        kind == VOXEL_REGION_KIND_CHUNKS ? "terrain" : (kind == VOXEL_REGION_KIND_BASE ? "base" : "surface"),
        voxel_floor_div(rx, VOXEL_REGION_SHARD), voxel_floor_div(rz, VOXEL_REGION_SHARD)
    );

    if (kind == VOXEL_REGION_KIND_CHUNKS) {
        sprintf_fast(path, PATH_MAX_LENGTH, "%s/r_%d_%d_%d.omsr", directory, rx, ry, rz);
    } else if (kind == VOXEL_REGION_KIND_BASE) {
        sprintf_fast(path, PATH_MAX_LENGTH, "%s/b_%d_%d.omsb", directory, rx, rz);
    } else {
        sprintf_fast(path, PATH_MAX_LENGTH, "%s/s_%d_%d.omss", directory, rx, rz);
    }

    if (dir) {
        memcpy(dir, directory, sizeof(directory));
    }
}

/**
 * Marks sectors as used/free
 *
 * @param VoxelRegion*  region  Region
 * @param uint32        sector  First sector
 * @param uint32        count   Number of sectors
 * @param bool          used    Used or free
 *
 * @return void
 */
static inline
void voxel_region_sectors_mark(VoxelRegion* const region, uint32 sector, uint32 count, bool used) NO_EXCEPT
{
    for (uint32 s = sector; s < sector + count && s < VOXEL_REGION_MAX_SECTORS; ++s) {
        if (used) {
            region->used[s / 64] |= 1ULL << (s % 64);
        } else {
            region->used[s / 64] &= ~(1ULL << (s % 64));
        }
    }
}

/**
 * Finds free sectors (first fit), sectors at the end of the file are always free
 *
 * @param const VoxelRegion*    region  Region
 * @param uint32                count   Number of sectors
 *
 * @return uint32 First sector, 0 if the file would exceed VOXEL_REGION_MAX_SECTORS
 */
static inline
uint32 voxel_region_sectors_find(const VoxelRegion* const region, uint32 count) NO_EXCEPT
{
    uint32 run = 0;
    for (uint32 s = region->data_sector; s < VOXEL_REGION_MAX_SECTORS; ++s) {
        // Whole free words beyond the file end
        if (s >= region->sector_count) {
            return s - run + count <= VOXEL_REGION_MAX_SECTORS ? s - run : 0;
        }

        if (region->used[s / 64] & (1ULL << (s % 64))) {
            run = 0;
            continue;
        }

        if (++run == count) {
            return s + 1 - count;
        }
    }

    return 0;
}

/**
 * Closes a region slot
 *
 * @param VoxelRegion* region Region
 *
 * @return void
 */
inline
void voxel_region_close(VoxelRegion* const region) NO_EXCEPT
{
    if (region->fh) {
        file_close_handle(region->fh);
    }

    region->fh = 0;
    region->valid = false;
}

/**
 * Returns an open region (opens/creates the file if necessary)
 *
 * @param VoxelTerrainStorage*  storage Storage
 * @param byte                  kind    VoxelRegionKind
 * @param int32                 rx      Absolute region x
 * @param int32                 ry      Absolute region y (chunk files, 0 for surface files)
 * @param int32                 rz      Absolute region z
 * @param bool                  write   The region is going to be written (creates the file)
 *
 * @return VoxelRegion* NULL if the region doesn't exist (read) or the file can't be created/read
 */
static
VoxelRegion* voxel_region_get(
    VoxelTerrainStorage* const storage,
    byte kind,
    int32 rx,
    int32 ry,
    int32 rz,
    bool write
) NO_EXCEPT
{
    ++storage->use_counter;

    VoxelRegion* lru = &storage->regions[0];
    for (int32 i = 0; i < VOXEL_REGION_CACHE; ++i) {
        VoxelRegion* const region = &storage->regions[i];
        if (region->valid && region->kind == kind && region->x == rx && region->y == ry && region->z == rz) {
            if (write && !region->writable) {
                // Re-open for writing
                voxel_region_close(region);
                lru = region;

                break;
            }

            region->last_use = storage->use_counter;

            return region;
        }

        if (!region->valid || (lru->valid && region->last_use < lru->last_use)) {
            lru = region;
        }
    }

    VoxelRegion* const region = lru;
    if (region->valid) {
        voxel_region_close(region);
    }

    char path[PATH_MAX_LENGTH];
    char dir[PATH_MAX_LENGTH];
    voxel_region_path(storage, kind, rx, ry, rz, path, dir);

    const uint32 entry_count = voxel_region_kind_entry_count(kind);
    const uint32 table_size = (uint32) (sizeof(VoxelRegionFileHeader) + sizeof(VoxelRegionEntry) * entry_count);
    const uint32 data_sector = (table_size + VOXEL_REGION_SECTOR_SIZE - 1) / VOXEL_REGION_SECTOR_SIZE;

    FileHandle fh = write
        ? file_read_write_handle(path, FILE_OPEN_MODE_EXISTING)
        : file_read_handle_shared(path);
    bool created = false;

    if (!fh) {
        if (!write) {
            return NULL;
        }

        directory_tree_create(dir);

        fh = file_read_write_handle(path, FILE_OPEN_MODE_ALWAYS);
        if (!fh) {
            ++storage->error_count;
            LOG_1("[ERROR] Terrain storage: can't create %s", path);

            return NULL;
        }

        created = true;
    }

    region->fh = fh;
    region->x = rx;
    region->y = ry;
    region->z = rz;
    region->kind = kind;
    region->valid = true;
    region->writable = write;
    region->last_use = storage->use_counter;
    region->entry_count = entry_count;
    region->data_sector = data_sector;
    memset(region->used, 0, sizeof(region->used));

    const uint32 table_bytes = (uint32) (sizeof(VoxelRegionEntry) * entry_count);

    bool valid = !created && voxel_region_header_read(fh, &region->header);
    valid = valid
        && region->header.version == VOXEL_REGION_VERSION
        && region->header.entry_count == entry_count
        && region->header.kind == kind
        && region->header.sector_size == VOXEL_REGION_SECTOR_SIZE
        && region->header.data_sector == data_sector
        && file_read_at(fh, sizeof(VoxelRegionFileHeader), region->entries, table_bytes) == table_bytes;

    if (!valid) {
        if (!created) {
            ++storage->error_count;
            LOG_1("[ERROR] Terrain storage: invalid region file %s", path);
        }

        if (!write) {
            voxel_region_close(region);

            return NULL;
        }

        // New (or unreadable) region: empty table
        memset(&region->header, 0, sizeof(region->header));
        region->header.version = VOXEL_REGION_VERSION;
        region->header.header_size = (uint16) sizeof(VoxelRegionFileHeader);
        region->header.region_x = rx;
        region->header.region_y = ry;
        region->header.region_z = rz;
        region->header.kind = kind;
        region->header.chunks_x = kind == VOXEL_REGION_KIND_CHUNKS ? VOXEL_REGION_SIZE : 0;
        region->header.chunks_y = kind == VOXEL_REGION_KIND_CHUNKS ? VOXEL_REGION_SIZE_Y : 0;
        region->header.chunks_z = kind == VOXEL_REGION_KIND_CHUNKS ? VOXEL_REGION_SIZE : 0;
        region->header.sector_size = VOXEL_REGION_SECTOR_SIZE;
        region->header.entry_count = entry_count;
        region->header.data_sector = data_sector;
        memset(region->entries, 0, table_bytes);

        if (!file_write_at(fh, 0, &region->header, sizeof(region->header))
            || !file_write_at(fh, sizeof(VoxelRegionFileHeader), region->entries, table_bytes)
        ) {
            ++storage->error_count;
            voxel_region_close(region);

            return NULL;
        }
    }

    // Used sectors
    const uint64 fh_size = file_size(fh);
    region->sector_count = oms_max(
        data_sector,
        (uint32) ((fh_size + VOXEL_REGION_SECTOR_SIZE - 1) / VOXEL_REGION_SECTOR_SIZE)
    );

    voxel_region_sectors_mark(region, 0, data_sector, true);
    for (uint32 i = 0; i < entry_count; ++i) {
        const VoxelRegionEntry* const entry = &region->entries[i];
        if (entry->sector && entry->size) {
            voxel_region_sectors_mark(
                region, entry->sector,
                (entry->size + VOXEL_REGION_SECTOR_SIZE - 1) / VOXEL_REGION_SECTOR_SIZE,
                true
            );
        }
    }

    return region;
}

/**
 * Writes the data of an entry (copy on write: new sectors -> entry -> old sectors are freed)
 *
 * @param VoxelTerrainStorage*      storage     Storage
 * @param VoxelRegion*              region      Region
 * @param int32                     index       Entry index
 * @param const byte*               data        Data (NULL if size = 0)
 * @param uint32                    size        Data size
 * @param VoxelRegionEntryEncoding  encoding    Encoding
 * @param uint16                    uniform     Uniform type (VOXEL_REGION_ENTRY_UNIFORM)
 *
 * @return uint32 New revision of the entry, 0 on failure
 */
static
uint32 voxel_region_entry_write(
    VoxelTerrainStorage* const __restrict storage,
    VoxelRegion* const __restrict region,
    int32 index,
    const byte* const __restrict data, uint32 size,
    VoxelRegionEntryEncoding encoding,
    uint16 uniform
) NO_EXCEPT
{
    VoxelRegionEntry* const entry = &region->entries[index];
    VoxelRegionEntry updated = *entry;

    uint32 sector = 0;
    const uint32 sectors = (size + VOXEL_REGION_SECTOR_SIZE - 1) / VOXEL_REGION_SECTOR_SIZE;

    if (size) {
        sector = voxel_region_sectors_find(region, sectors);
        if (!sector) {
            ++storage->error_count;
            LOG_1("[ERROR] Terrain storage: region file is full");

            return 0;
        }

        if (!file_write_at(region->fh, (uint64) sector * VOXEL_REGION_SECTOR_SIZE, data, size)) {
            ++storage->error_count;
            LOG_1("[ERROR] Terrain storage: chunk write failed");

            return 0;
        }

        voxel_region_sectors_mark(region, sector, sectors, true);
        region->sector_count = oms_max(region->sector_count, sector + sectors);
    }

    updated.sector = sector;
    updated.size = size;
    updated.checksum = size ? crc32_hash(data, size) : 0;
    updated.revision = entry->revision + 1;
    updated.modified = voxel_map_time();
    updated.encoding = encoding;
    updated.uniform = uniform;
    updated.reserved = 0;

    if (!file_write_at(
            region->fh,
            sizeof(VoxelRegionFileHeader) + sizeof(VoxelRegionEntry) * (uint64) index,
            &updated, sizeof(updated)
        )
    ) {
        ++storage->error_count;
        LOG_1("[ERROR] Terrain storage: entry write failed");

        if (size) {
            voxel_region_sectors_mark(region, sector, sectors, false);
        }

        return 0;
    }

    // The old data is free now
    if (entry->sector && entry->size) {
        voxel_region_sectors_mark(
            region, entry->sector,
            (entry->size + VOXEL_REGION_SECTOR_SIZE - 1) / VOXEL_REGION_SECTOR_SIZE,
            false
        );
    }

    *entry = updated;

    if (updated.revision > region->header.revision) {
        region->header.revision = updated.revision;
    }

    return updated.revision;
}

/**
 * Reads the data of an entry + verifies the checksum
 *
 * @param VoxelRegion*  region      Region
 * @param int32         index       Entry index
 * @param byte*         out         Output
 * @param uint32        capacity    Output size
 *
 * @return int32 Data size, -1 on failure (too large, read error, checksum mismatch)
 */
static inline
int32 voxel_region_entry_read(
    VoxelRegion* const __restrict region,
    int32 index,
    byte* const __restrict out,
    uint32 capacity
) NO_EXCEPT
{
    const VoxelRegionEntry* const entry = &region->entries[index];
    if (!entry->sector || !entry->size || entry->size > capacity
        || file_read_at(region->fh, (uint64) entry->sector * VOXEL_REGION_SECTOR_SIZE, out, entry->size) != entry->size
        || crc32_hash(out, entry->size) != entry->checksum
    ) {
        return -1;
    }

    return (int32) entry->size;
}

/**
 * Converts a local chunk coordinate into the absolute region + entry index
 *
 * @param const VoxelTerrainStorage*    storage Storage (window)
 * @param v3_int32                      chunk   Chunk coordinate (local)
 * @param int32*                        rx      Region x
 * @param int32*                        ry      Region y
 * @param int32*                        rz      Region z
 *
 * @return int32 Entry index, -1 outside of the vertical frame
 */
FORCE_INLINE
int32 voxel_region_chunk_index(
    const VoxelTerrainStorage* const storage,
    v3_int32 chunk,
    int32* const rx,
    int32* const ry,
    int32* const rz
) NO_EXCEPT
{
    if ((uint32) chunk.y >= VOXEL_WORLD_CHUNKS_Y) {
        return -1;
    }

    const int32 ax = chunk.x + storage->window_x;
    const int32 az = chunk.z + storage->window_z;

    *rx = voxel_floor_div(ax, VOXEL_REGION_SIZE);
    *ry = chunk.y / VOXEL_REGION_SIZE_Y;
    *rz = voxel_floor_div(az, VOXEL_REGION_SIZE);

    return ((chunk.y % VOXEL_REGION_SIZE_Y) * VOXEL_REGION_SIZE + voxel_mod(az, VOXEL_REGION_SIZE)) * VOXEL_REGION_SIZE
        + voxel_mod(ax, VOXEL_REGION_SIZE);
}

enum VoxelChunkReadResult : byte {
    // The chunk was never written -> base terrain, voxels = air
    VOXEL_CHUNK_READ_EMPTY,
    VOXEL_CHUNK_READ_OK,

    // The data is corrupted or can't be read, the voxels are undefined
    VOXEL_CHUNK_READ_ERROR,
};

/**
 * Loads the voxels of a chunk
 *
 * @param VoxelTerrainStorage*  storage     Storage
 * @param v3_int32              chunk       Chunk coordinate (local)
 * @param uint8*                voxels      Output (VOXEL_CHUNK_VOXELS)
 * @param uint32*               revision    Revision of the stored chunk (optional)
 *
 * @return VoxelChunkReadResult
 */
inline
VoxelChunkReadResult voxel_terrain_chunk_read(
    VoxelTerrainStorage* const __restrict storage,
    v3_int32 chunk,
    uint8* const __restrict voxels,
    uint32* const __restrict revision = NULL
) NO_EXCEPT
{
    if (revision) {
        *revision = 0;
    }

    int32 rx, ry, rz;
    const int32 index = voxel_region_chunk_index(storage, chunk, &rx, &ry, &rz);

    VoxelRegion* const region = index >= 0
        ? voxel_region_get(storage, VOXEL_REGION_KIND_CHUNKS, rx, ry, rz, false)
        : NULL;
    const VoxelRegionEntry* const entry = region ? &region->entries[index] : NULL;

    if (!entry || entry->encoding == VOXEL_REGION_ENTRY_NONE) {
        memset(voxels, VOXEL_AIR, VOXEL_CHUNK_VOXELS);

        return VOXEL_CHUNK_READ_EMPTY;
    }

    if (revision) {
        *revision = entry->revision;
    }

    if (entry->encoding == VOXEL_REGION_ENTRY_UNIFORM) {
        memset(voxels, voxel_type_is_valid(entry->uniform) ? entry->uniform : VOXEL_AIR, VOXEL_CHUNK_VOXELS);

        return VOXEL_CHUNK_READ_OK;
    }

    const int32 size = entry->encoding == VOXEL_REGION_ENTRY_CHUNK
        ? voxel_region_entry_read(region, index, storage->chunk_buffer, sizeof(storage->chunk_buffer))
        : -1;

    if (size < 0
        || !voxel_chunk_decode(storage->chunk_buffer, (uint32) size, voxels, &storage->codec, storage->simd_steps)
    ) {
        ++storage->error_count;
        LOG_1(
            "[ERROR] Terrain storage: corrupted chunk %d %d %d",
            chunk.x, chunk.y, chunk.z
        );

        return VOXEL_CHUNK_READ_ERROR;
    }

    return VOXEL_CHUNK_READ_OK;
}

/**
 * Saves the voxels of a chunk
 *
 * @param VoxelTerrainStorage*  storage Storage
 * @param v3_int32              chunk   Chunk coordinate
 * @param const uint8*          voxels  Voxels
 *
 * @return uint32 New revision of the chunk, 0 on failure
 */
inline
uint32 voxel_terrain_chunk_write(
    VoxelTerrainStorage* const __restrict storage,
    v3_int32 chunk,
    const uint8* const __restrict voxels
) NO_EXCEPT
{
    int32 rx, ry, rz;
    const int32 index = voxel_region_chunk_index(storage, chunk, &rx, &ry, &rz);
    if (index < 0) {
        return 0;
    }

    VoxelRegion* const region = voxel_region_get(storage, VOXEL_REGION_KIND_CHUNKS, rx, ry, rz, true);
    if (!region) {
        return 0;
    }

    uint8 uniform;
    if (voxel_chunk_uniform(voxels, &uniform)) {
        return voxel_region_entry_write(storage, region, index, NULL, 0, VOXEL_REGION_ENTRY_UNIFORM, uniform);
    }

    const uint32 size = voxel_chunk_encode(voxels, storage->chunk_buffer, &storage->codec, storage->simd_steps);

    return voxel_region_entry_write(storage, region, index, storage->chunk_buffer, size, VOXEL_REGION_ENTRY_CHUNK, 0);
}

/**
 * Returns the stored revision of a chunk without loading it
 *
 * @param VoxelTerrainStorage*  storage Storage
 * @param v3_int32              chunk   Chunk coordinate
 *
 * @return uint32 0 = never saved
 */
inline
uint32 voxel_terrain_chunk_revision(VoxelTerrainStorage* const storage, v3_int32 chunk) NO_EXCEPT
{
    int32 rx, ry, rz;
    const int32 index = voxel_region_chunk_index(storage, chunk, &rx, &ry, &rz);
    VoxelRegion* const region = index >= 0
        ? voxel_region_get(storage, VOXEL_REGION_KIND_CHUNKS, rx, ry, rz, false)
        : NULL;

    return region ? region->entries[index].revision : 0;
}

/**
 * Flushes all open region files (call after a batch of writes)
 *
 * @param VoxelTerrainStorage* storage Storage
 *
 * @return void
 */
inline
void voxel_terrain_storage_flush(VoxelTerrainStorage* const storage) NO_EXCEPT
{
    for (int32 i = 0; i < VOXEL_REGION_CACHE; ++i) {
        VoxelRegion* const region = &storage->regions[i];
        if (!region->valid || !region->writable) {
            continue;
        }

        // The header only contains the revision summary
        file_write_at(region->fh, 0, &region->header, sizeof(region->header));
        file_flush(region->fh);
    }
}

/**
 * Closes all region files
 *
 * @param VoxelTerrainStorage* storage Storage
 *
 * @return void
 */
inline
void voxel_terrain_storage_close(VoxelTerrainStorage* const storage) NO_EXCEPT
{
    voxel_terrain_storage_flush(storage);

    for (int32 i = 0; i < VOXEL_REGION_CACHE; ++i) {
        if (storage->regions[i].valid) {
            voxel_region_close(&storage->regions[i]);
        }
    }
}

// Surface tiles
////////////////////////////////////////
// Encoding: per column the height difference to the column above (z - 1) as signed byte
// (0x80 + int16 for larger differences), followed by the top types, the liquids, the gaps
// (1 byte per chunk column: 1 = it has a page, then the pages), then LZ4.
// Smooth terrain = mostly 0/±1 -> compresses very well.

/**
 * Encodes the surface of a region
 *
 * @param const int16*  heights     Heights (row stride = stride)
 * @param const uint8*  types       Top types (row stride = stride)
 * @param const uint16* liquids     Liquids (row stride = stride, NULL = tile without liquids)
 * @param const VoxelSurfaceGaps* gaps Gaps of the window (NULL = tile without gaps)
 * @param int32         rx          Window region x of the gaps
 * @param int32         rz          Window region z of the gaps
 * @param int32         stride      Row stride of heights/types
 * @param byte*         raw         Scratch (VOXEL_SURFACE_TILE_RAW_MAX)
 * @param byte*         out         Output
 * @param uint32        capacity    Output size
 * @param uint32*       lz_table    LZ4 hash table
 *
 * @return uint32 Encoded size, 0 on failure
 */
inline
uint32 voxel_surface_tile_encode(
    const int16* const __restrict heights,
    const uint8* const __restrict types,
    const uint16* const __restrict liquids,
    const VoxelSurfaceGaps* const __restrict gaps,
    int32 rx, int32 rz,
    int32 stride,
    byte* const __restrict raw,
    byte* const __restrict out, uint32 capacity,
    uint32* const __restrict lz_table
) NO_EXCEPT
{
    uint32 pos = 0;

    for (int32 z = 0; z < VOXEL_REGION_COLUMNS; ++z) {
        for (int32 x = 0; x < VOXEL_REGION_COLUMNS; ++x) {
            const int32 h = heights[z * stride + x];
            const int32 prev = z > 0 ? heights[(z - 1) * stride + x] : 0;
            const int32 d = h - prev;

            if (d >= -127 && d <= 127) {
                raw[pos++] = (byte) (int8) d;
            } else {
                raw[pos++] = 0x80;
                raw[pos++] = (byte) (h & 0xFF);
                raw[pos++] = (byte) ((h >> 8) & 0xFF);
            }
        }
    }

    for (int32 z = 0; z < VOXEL_REGION_COLUMNS; ++z) {
        memcpy(raw + pos, types + z * stride, VOXEL_REGION_COLUMNS);
        pos += VOXEL_REGION_COLUMNS;
    }

    if (liquids) {
        for (int32 z = 0; z < VOXEL_REGION_COLUMNS; ++z) {
            memcpy(raw + pos, liquids + z * stride, sizeof(uint16) * VOXEL_REGION_COLUMNS);
            pos += (uint32) sizeof(uint16) * VOXEL_REGION_COLUMNS;
        }
    }

    if (gaps) {
        byte* const has_page = raw + pos;
        pos += VOXEL_REGION_SIZE * VOXEL_REGION_SIZE;

        for (int32 i = 0; i < VOXEL_REGION_SIZE * VOXEL_REGION_SIZE; ++i) {
            const uint32* const page = voxel_surface_gap_page(
                gaps, rx * VOXEL_REGION_SIZE + i % VOXEL_REGION_SIZE, rz * VOXEL_REGION_SIZE + i / VOXEL_REGION_SIZE
            );

            has_page[i] = page != NULL;
            if (page) {
                memcpy(raw + pos, page, sizeof(uint32) * VOXEL_SURFACE_GAP_COLUMNS);
                pos += (uint32) sizeof(uint32) * VOXEL_SURFACE_GAP_COLUMNS;
            }
        }
    }

    if (capacity < 8) {
        return 0;
    }

    out[0] = (byte) (pos & 0xFF);
    out[1] = (byte) ((pos >> 8) & 0xFF);
    out[2] = (byte) ((pos >> 16) & 0xFF);
    out[3] = (byte) ((pos >> 24) & 0xFF);

    const uint32 compressed = lz4_encode_fast(raw, pos, out + 4, capacity - 4, lz_table);

    return compressed ? compressed + 4 : 0;
}

/**
 * Heights of a row for as long as the differences are 8 bit (no 0x80 escape)
 *
 * @param const byte*   deltas  Differences to the previous row
 * @param const int16*  prev    Heights of the previous row
 * @param int16*        heights Output heights
 * @param int32         count   Max. number of heights (columns/bytes left)
 * @param int32         steps   Runtime SIMD step size, >= 16 = AVX512, >= 8 = AVX2, >= 4 = SSE/NEON path
 *
 * @return int32 Number of decoded heights (multiple of 16, the rest is up to the caller)
 */
inline
int32 voxel_surface_delta_row(
    MAYBE_UNUSED const byte* const __restrict deltas,
    MAYBE_UNUSED const int16* const __restrict prev,
    MAYBE_UNUSED int16* const __restrict heights,
    MAYBE_UNUSED int32 count,
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    int32 x = 0;

    #if defined(__ARM_NEON)
        if (steps >= 4) {
            for (; x + 16 <= count; x += 16) {
                const int8x16_t delta = vreinterpretq_s8_u8(vld1q_u8(deltas + x));
                if (vminvq_s8(delta) == -128) {
                    break;
                }

                vst1q_s16(heights + x, vaddq_s16(vld1q_s16(prev + x), vmovl_s8(vget_low_s8(delta))));
                vst1q_s16(heights + x + 8, vaddq_s16(vld1q_s16(prev + x + 8), vmovl_s8(vget_high_s8(delta))));
            }
        }
    #else
        #if defined(__AVX512F__)
            if (steps >= 16) {
                for (; x + 32 <= count; x += 32) {
                    const __m256i delta = _mm256_loadu_si256((const __m256i *) (deltas + x));
                    if (_mm256_movemask_epi8(_mm256_cmpeq_epi8(delta, _mm256_set1_epi8(-128)))) {
                        break;
                    }

                    _mm512_storeu_si512(
                        (void *) (heights + x),
                        _mm512_add_epi16(_mm512_loadu_si512((const void *) (prev + x)), _mm512_cvtepi8_epi16(delta))
                    );
                }
            }
        #endif

        #if defined(__AVX2__)
            if (steps >= 8) {
                for (; x + 16 <= count; x += 16) {
                    const __m128i delta = _mm_loadu_si128((const __m128i *) (deltas + x));
                    if (_mm_movemask_epi8(_mm_cmpeq_epi8(delta, _mm_set1_epi8(-128)))) {
                        break;
                    }

                    _mm256_storeu_si256(
                        (__m256i *) (heights + x),
                        _mm256_add_epi16(_mm256_loadu_si256((const __m256i *) (prev + x)), _mm256_cvtepi8_epi16(delta))
                    );
                }

                return x;
            }
        #endif

        #if defined(__SSE4_2__)
            if (steps >= 4) {
                for (; x + 16 <= count; x += 16) {
                    const __m128i delta = _mm_loadu_si128((const __m128i *) (deltas + x));
                    if (_mm_movemask_epi8(_mm_cmpeq_epi8(delta, _mm_set1_epi8(-128)))) {
                        break;
                    }

                    _mm_storeu_si128(
                        (__m128i *) (heights + x),
                        _mm_add_epi16(_mm_loadu_si128((const __m128i *) (prev + x)), _mm_cvtepi8_epi16(delta))
                    );
                    _mm_storeu_si128(
                        (__m128i *) (heights + x + 8),
                        _mm_add_epi16(
                            _mm_loadu_si128((const __m128i *) (prev + x + 8)),
                            _mm_cvtepi8_epi16(_mm_srli_si128(delta, 8))
                        )
                    );
                }
            }
        #endif
    #endif

    return x;
}

/**
 * Decodes the surface of a region
 *
 * @param const byte*   in      Encoded tile
 * @param uint32        size    Encoded size
 * @param int16*        heights Output heights (row stride = stride)
 * @param uint8*        types   Output top types (row stride = stride)
 * @param uint16*       liquids Output liquids (row stride = stride, NULL = tile without liquids)
 * @param VoxelSurfaceGaps* gaps Output gaps of the window (NULL = tile without gaps)
 * @param int32         rx      Window region x of the gaps
 * @param int32         rz      Window region z of the gaps
 * @param int32         stride  Row stride
 * @param byte*         raw     Scratch (VOXEL_SURFACE_TILE_RAW_MAX)
 * @param int32         steps   Runtime SIMD step size (VoxelTerrainStorage::simd_steps)
 *
 * @return bool
 */
inline
bool voxel_surface_tile_decode(
    const byte* const __restrict in, uint32 size,
    int16* const __restrict heights,
    uint8* const __restrict types,
    uint16* const __restrict liquids,
    VoxelSurfaceGaps* const __restrict gaps,
    int32 rx, int32 rz,
    int32 stride,
    byte* const __restrict raw,
    int32 steps
) NO_EXCEPT
{
    if (size < 4) {
        return false;
    }

    const uint32 raw_size = (uint32) in[0] | ((uint32) in[1] << 8) | ((uint32) in[2] << 16) | ((uint32) in[3] << 24);
    if (raw_size > VOXEL_SURFACE_TILE_RAW_MAX
        || lz4_decode_safe(in + 4, size - 4, raw, VOXEL_SURFACE_TILE_RAW_MAX) != (int32) raw_size
    ) {
        return false;
    }

    uint32 pos = 0;
    for (int32 z = 0; z < VOXEL_REGION_COLUMNS; ++z) {
        // After an escape the vectors continue with the next multiple of 16
        for (int32 x = 0; x < VOXEL_REGION_COLUMNS; ++x) {
            if (z > 0 && (x & 15) == 0) {
                const int32 count = voxel_surface_delta_row(
                    raw + pos,
                    heights + (z - 1) * stride + x, heights + z * stride + x,
                    (int32) oms_min((uint32) (VOXEL_REGION_COLUMNS - x), raw_size - pos),
                    steps
                );

                pos += (uint32) count;
                x += count;
                if (x == VOXEL_REGION_COLUMNS) {
                    break;
                }
            }

            if (pos >= raw_size) {
                return false;
            }

            const byte b = raw[pos++];
            int32 h;

            if (b == 0x80) {
                if (pos + 2 > raw_size) {
                    return false;
                }

                h = (int32) (int16) ((uint16) raw[pos] | ((uint16) raw[pos + 1] << 8));
                pos += 2;
            } else {
                const int32 prev = z > 0 ? heights[(z - 1) * stride + x] : 0;
                h = prev + (int8) b;
            }

            heights[z * stride + x] = (int16) h;
        }
    }

    const uint32 tail = (uint32) (VOXEL_REGION_COLUMNS * VOXEL_REGION_COLUMNS) * (liquids ? 3 : 1);
    if (!gaps && pos + tail != raw_size) {
        return false;
    } else if (gaps) {
        const uint32 flags = pos + tail;
        uint32 size_total = flags + VOXEL_REGION_SIZE * VOXEL_REGION_SIZE;
        if (size_total > raw_size) {
            return false;
        }

        for (int32 i = 0; i < VOXEL_REGION_SIZE * VOXEL_REGION_SIZE; ++i) {
            size_total += raw[flags + i] ? (uint32) sizeof(uint32) * VOXEL_SURFACE_GAP_COLUMNS : 0;
        }

        if (size_total != raw_size) {
            return false;
        }
    }

    for (int32 z = 0; z < VOXEL_REGION_COLUMNS; ++z) {
        memcpy(types + z * stride, raw + pos, VOXEL_REGION_COLUMNS);
        pos += VOXEL_REGION_COLUMNS;
    }

    if (liquids) {
        for (int32 z = 0; z < VOXEL_REGION_COLUMNS; ++z) {
            memcpy(liquids + z * stride, raw + pos, sizeof(uint16) * VOXEL_REGION_COLUMNS);
            pos += (uint32) sizeof(uint16) * VOXEL_REGION_COLUMNS;
        }
    }

    if (gaps) {
        const byte* const has_page = raw + pos;
        pos += VOXEL_REGION_SIZE * VOXEL_REGION_SIZE;

        for (int32 i = 0; i < VOXEL_REGION_SIZE * VOXEL_REGION_SIZE; ++i) {
            uint32 columns[VOXEL_SURFACE_GAP_COLUMNS];
            if (has_page[i]) {
                memcpy(columns, raw + pos, sizeof(columns));
                pos += (uint32) sizeof(columns);
            }

            voxel_surface_gap_page_set(
                gaps, rx * VOXEL_REGION_SIZE + i % VOXEL_REGION_SIZE, rz * VOXEL_REGION_SIZE + i / VOXEL_REGION_SIZE,
                has_page[i] ? columns : NULL
            );
        }
    }

    return true;
}

/**
 * Reads the surface tile of a region
 *
 * @param VoxelTerrainStorage* storage Storage
 * @param int32                 rx      Window region x (0 .. VoxelWindowSize::regions_x - 1)
 * @param int32                 rz      Window region z
 * @param int16*                heights Output heights (row stride = stride)
 * @param uint8*                types   Output top types (row stride = stride)
 * @param uint16*               liquids Output placed liquids (row stride = stride), only written if the tile has them
 * @param VoxelSurfaceGaps*    gaps    Output gaps of the window, only written if the tile has them
 * @param int32                 stride  Row stride
 * @param bool*                 has_liquids Output, false = the tile was saved without its liquids
 * @param bool*                 has_gaps Output, false = the tile was saved without its gaps
 *
 * @return bool false if the tile doesn't exist or is corrupted
 */
inline
bool voxel_terrain_surface_read(
    VoxelTerrainStorage* const __restrict storage,
    int32 rx, int32 rz,
    int16* const __restrict heights,
    uint8* const __restrict types,
    uint16* const __restrict liquids,
    VoxelSurfaceGaps* const __restrict gaps,
    int32 stride,
    bool* const __restrict has_liquids,
    bool* const __restrict has_gaps
) NO_EXCEPT
{
    *has_liquids = false;
    *has_gaps = false;

    int32 ax, az;
    voxel_terrain_region_absolute(storage, rx, rz, &ax, &az);

    VoxelRegion* const region = voxel_region_get(storage, VOXEL_REGION_KIND_SURFACE, ax, 0, az, false);
    const uint16 encoding = region ? region->entries[0].encoding : (uint16) VOXEL_REGION_ENTRY_NONE;
    if (encoding != VOXEL_REGION_ENTRY_SURFACE
        && encoding != VOXEL_REGION_ENTRY_SURFACE_LIQUIDS
        && encoding != VOXEL_REGION_ENTRY_SURFACE_GAPS
    ) {
        return false;
    }
    *has_gaps = encoding == VOXEL_REGION_ENTRY_SURFACE_GAPS;
    *has_liquids = *has_gaps || encoding == VOXEL_REGION_ENTRY_SURFACE_LIQUIDS;

    const int32 size = voxel_region_entry_read(
        region, 0,
        storage->surface_buffer, sizeof(storage->surface_buffer)
    );

    if (size < 0
        || !voxel_surface_tile_decode(
            storage->surface_buffer,
            (uint32) size,
            heights,
            types,
            *has_liquids ? liquids : NULL,
            *has_gaps ? gaps : NULL,
            rx,
            rz,
            stride,
            storage->surface_raw,
            storage->simd_steps
        )
    ) {
        ++storage->error_count;
        LOG_1("[ERROR] Terrain storage: corrupted surface tile %d %d", ax, az);
        *has_liquids = false;
        *has_gaps = false;

        return false;
    }

    return true;
}

/**
 * Writes the surface tile of a region
 *
 * @param VoxelTerrainStorage* storage Storage
 * @param int32                 rx      Window region x (0 .. VoxelWindowSize::regions_x - 1)
 * @param int32                 rz      Window region z
 * @param const int16*          heights Heights (row stride = stride)
 * @param const uint8*          types   Top types (row stride = stride)
 * @param const uint16*         liquids Placed liquids (row stride = stride)
 * @param const VoxelSurfaceGaps* gaps Gaps of the window
 * @param int32                 stride  Row stride
 *
 * @return bool
 */
inline
bool voxel_terrain_surface_write(
    VoxelTerrainStorage* const __restrict storage,
    int32 rx, int32 rz,
    const int16* const __restrict heights,
    const uint8* const __restrict types,
    const uint16* const __restrict liquids,
    const VoxelSurfaceGaps* const __restrict gaps,
    int32 stride
) NO_EXCEPT
{
    int32 ax, az;
    voxel_terrain_region_absolute(storage, rx, rz, &ax, &az);

    VoxelRegion* const region = voxel_region_get(storage, VOXEL_REGION_KIND_SURFACE, ax, 0, az, true);
    if (!region) {
        return false;
    }

    const uint32 size = voxel_surface_tile_encode(
        heights, types, liquids, gaps, rx, rz, stride,
        storage->surface_raw,
        storage->surface_buffer, sizeof(storage->surface_buffer),
        storage->codec.lz_table
    );

    return size
        && voxel_region_entry_write(
            storage,
            region,
            0,
            storage->surface_buffer,
            size,
            VOXEL_REGION_ENTRY_SURFACE_GAPS,
            0
        ) != 0;
}

// Base tiles
////////////////////////////////////////

/**
 * Does the base tile of a region exist (the conversion skips it)?
 *
 * @param const VoxelTerrainStorage*    storage Storage
 * @param int32                         ax      Absolute region x
 * @param int32                         az      Absolute region z
 *
 * @return bool
 */
inline
bool voxel_terrain_base_exists(const VoxelTerrainStorage* const storage, int32 ax, int32 az) NO_EXCEPT
{
    char path[PATH_MAX_LENGTH];
    voxel_region_path(storage, VOXEL_REGION_KIND_BASE, ax, 0, az, path);

    return file_exists(path);
}

/**
 * Writes the base tile of a region + its coarse samples
 *
 * @param VoxelTerrainStorage*  storage Storage
 * @param int32                 ax      Absolute region x
 * @param int32                 az      Absolute region z
 * @param const int16*          heights Heights (row stride = stride)
 * @param const uint8*          types   Top types (row stride = stride)
 * @param const uint16*         liquids Liquids (row stride = stride)
 * @param int32                 stride  Row stride
 *
 * @return bool
 */
inline
bool voxel_terrain_base_write(
    VoxelTerrainStorage* const __restrict storage,
    int32 ax, int32 az,
    const int16* const __restrict heights,
    const uint8* const __restrict types,
    const uint16* const __restrict liquids,
    int32 stride
) NO_EXCEPT
{
    VoxelRegion* const region = voxel_region_get(storage, VOXEL_REGION_KIND_BASE, ax, 0, az, true);
    if (!region) {
        return false;
    }

    const uint32 size = voxel_surface_tile_encode(
        heights, types, liquids, NULL, 0, 0, stride,
        storage->surface_raw,
        storage->surface_buffer, sizeof(storage->surface_buffer),
        storage->codec.lz_table
    );

    if (!size
        || !voxel_region_entry_write(
            storage,
            region,
            VOXEL_BASE_ENTRY_TILE,
            storage->surface_buffer,
            size,
            VOXEL_REGION_ENTRY_BASE,
            0
        )
    ) {
        return false;
    }

    // Coarse samples: the column at every n-th voxel (the far terrain samples the same positions)
    VoxelBaseCoarseSample samples[VOXEL_BASE_COARSE_DIM_0 * VOXEL_BASE_COARSE_DIM_0];
    for (int32 level = 0; level < VOXEL_BASE_COARSE_LEVELS; ++level) {
        const int32 dim = voxel_base_coarse_dim(level);
        const int32 spacing = VOXEL_REGION_COLUMNS / dim;

        for (int32 z = 0; z < dim; ++z) {
            for (int32 x = 0; x < dim; ++x) {
                const size_t i = (size_t) (z * spacing) * stride + (size_t) (x * spacing);
                VoxelBaseCoarseSample* const sample = &samples[z * dim + x];
                sample->top = heights[i];
                sample->liquid = liquids[i];
                sample->type = types[i];
                sample->reserved = 0;
            }
        }

        if (!voxel_region_entry_write(
            storage,
            region,
            1 + level,
            (const byte *) samples,
            (uint32) (sizeof(VoxelBaseCoarseSample) * dim * dim),
            VOXEL_REGION_ENTRY_COARSE,
            0
        )
        ) {
            return false;
        }
    }

    return true;
}

/**
 * Reads the base tile of a region
 *
 * @param VoxelTerrainStorage*  storage Storage
 * @param int32                 ax      Absolute region x
 * @param int32                 az      Absolute region z
 * @param int16*                heights Output heights (row stride = stride)
 * @param uint8*                types   Output top types (row stride = stride)
 * @param uint16*               liquids Output liquids (row stride = stride)
 * @param int32                 stride  Row stride
 *
 * @return bool false if the tile doesn't exist or is corrupted
 */
inline
bool voxel_terrain_base_read(
    VoxelTerrainStorage* const __restrict storage,
    int32 ax, int32 az,
    int16* const __restrict heights,
    uint8* const __restrict types,
    uint16* const __restrict liquids,
    int32 stride
) NO_EXCEPT
{
    VoxelRegion* const region = voxel_region_get(storage, VOXEL_REGION_KIND_BASE, ax, 0, az, false);
    if (!region || region->entries[VOXEL_BASE_ENTRY_TILE].encoding != VOXEL_REGION_ENTRY_BASE) {
        return false;
    }

    const int32 size = voxel_region_entry_read(
        region,
        VOXEL_BASE_ENTRY_TILE,
        storage->surface_buffer,
        sizeof(storage->surface_buffer)
    );
    if (size < 0
        || !voxel_surface_tile_decode(
            storage->surface_buffer,
            (uint32) size,
            heights,
            types,
            liquids,
            NULL,
            0,
            0,
            stride,
            storage->surface_raw,
            storage->simd_steps
        )
    ) {
        ++storage->error_count;
        LOG_1("[ERROR] Terrain storage: corrupted base tile %d %d", ax, az);

        return false;
    }

    return true;
}

/**
 * Reads the coarse samples of a base tile
 *
 * @param VoxelTerrainStorage*      storage Storage
 * @param int32                     ax      Absolute region x
 * @param int32                     az      Absolute region z
 * @param int32                     level   Coarse level (0 .. VOXEL_BASE_COARSE_LEVELS - 1)
 * @param VoxelBaseCoarseSample*    out     Output (voxel_base_coarse_dim(level)^2 samples, row major)
 *
 * @return bool false if the tile doesn't exist or is corrupted
 */
inline
bool voxel_terrain_base_coarse_read(
    VoxelTerrainStorage* const __restrict storage,
    int32 ax, int32 az, int32 level,
    VoxelBaseCoarseSample* const __restrict out
) NO_EXCEPT
{
    VoxelRegion* const region = voxel_region_get(storage, VOXEL_REGION_KIND_BASE, ax, 0, az, false);
    if (!region || region->entries[1 + level].encoding != VOXEL_REGION_ENTRY_COARSE) {
        return false;
    }

    const int32 dim = voxel_base_coarse_dim(level);
    const uint32 bytes = (uint32) (sizeof(VoxelBaseCoarseSample) * dim * dim);

    return voxel_region_entry_read(region, 1 + level, (byte *) out, bytes) == (int32) bytes;
}

#endif
