/**
 * World source: baked control data of the large streaming world
 *
 * The world is far too large to store every voxel column (1.06M x 0.70M columns). Instead the
 * terrain is a deterministic function of:
 *      baked grid      one sample every WORLD_SAMPLE_SPACING voxels (16 m): height, water level, biome, flags
 *                      (baked from assets/world/world_biomes.png + world_features.txt)
 *      detail noise    everything below the sample spacing
 *      features        analytic shapes with sharp edges (e.g. the tower structure)
 * Only the edits of the user are stored per region (later).
 *
 * Heights are int32 voxels relative to the sea level (0), there is no height limit.
 *
 * File (.omsworld), little endian:
 *      WorldSourceHeader       256 B
 *      WorldSourceTile[]       tile table, all levels (level 0 first, row major per level)
 *      WorldFeature[]          feature_count entries
 *      tile data               LZ4 blocks
 *
 * Tile = WORLD_TILE_SIZE x WORLD_TILE_SIZE samples (edge tiles are padded with the last sample), raw layout:
 *      int32 height[n]         delta encoded per row (first value of a row = delta to the first value of the previous row)
 *      int32 water[n]          same encoding, WORLD_NO_WATER = no water surface
 *      uint8 biome[n]          WorldBiome
 *      uint8 flags[n]          WorldSampleFlag
 * Level n has a sample spacing of WORLD_SAMPLE_SPACING << n (height/water = max of the 2x2 samples, flags = or).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_WORLD_SOURCE_H
#define COMS_ENTITY_VOXEL_WORLD_SOURCE_H

#include "../../stdlib/Stdlib.h"
#include "../../stdlib/Simd.h"
#include "../../compression/LZ4.h"
#include "VoxelTypes.h"

#define WORLD_SOURCE_VERSION 3

// Voxels per meter (VOXEL_WORLD_SIZE = 0.5)
#define WORLD_VOXELS_PER_METER 2

// Voxels between two samples of level 0 (16 m)
#define WORLD_SAMPLE_SPACING (16 * WORLD_VOXELS_PER_METER)

// Noise periods/amplitudes below were tuned at 8 voxels per meter -> scaled so they stay the same in meters
#define WORLD_VOXEL_SCALE ((f32) WORLD_VOXELS_PER_METER / 8.0f)

// Samples per tile side
#define WORLD_TILE_SIZE 256
#define WORLD_TILE_SAMPLES (WORLD_TILE_SIZE * WORLD_TILE_SIZE)
#define WORLD_TILE_RAW_SIZE (WORLD_TILE_SAMPLES * (4 + 4 + 1 + 1))

// Water level of a sample without water
#define WORLD_NO_WATER INT32_MIN

// Same order as the palette of world_biomes.png
enum WorldBiome : uint8 {
    WORLD_BIOME_OCEAN,
    WORLD_BIOME_GRASS,
    WORLD_BIOME_SNOW,
    WORLD_BIOME_DESERT,
    WORLD_BIOME_MOUNTAIN,
    WORLD_BIOME_CANYON,
    WORLD_BIOME_LAVA,
    WORLD_BIOME_UNDEAD,
    WORLD_BIOME_MARSH,
    WORLD_BIOME_RIVER,
    WORLD_BIOME_CRATER,
    WORLD_BIOME_TOWER,
    WORLD_BIOME_COUNT,
};

enum WorldSampleFlag : uint8 {
    // Water surfaces (the water level of the sample is set)
    WORLD_SAMPLE_FLAG_OCEAN = 1 << 0,
    WORLD_SAMPLE_FLAG_LAKE = 1 << 1,
    WORLD_SAMPLE_FLAG_RIVER = 1 << 2,
    WORLD_SAMPLE_FLAG_POND = 1 << 3,

    // Flattened city area
    WORLD_SAMPLE_FLAG_CITY = 1 << 4,

    // Lava pool (lava land), @todo lava voxel type
    WORLD_SAMPLE_FLAG_LAVA = 1 << 5,
};

enum WorldFeatureType : uint32 {
    WORLD_FEATURE_CITY,

    // radius = tower radius, height = tower height above the plateau, param = plateau height (voxels)
    WORLD_FEATURE_TOWER,

    // radius = crater radius
    WORLD_FEATURE_CRATER,
};

// All coordinates/sizes in voxels
struct WorldFeature {
    uint32 type;
    int32 x;
    int32 z;
    int32 radius;
    int32 height;
    int32 param;
    int32 reserved[2];
};

struct WorldSourceTile {
    uint64 offset;
    uint32 compressed_size;
    uint32 raw_size;
};

struct WorldSourceHeader {
    uint16 version;
    uint16 header_size;

    uint32 seed;

    uint64 tile_table_offset;
    uint64 feature_offset;
    uint64 file_size;

    // Voxels between two samples of level 0
    int32 sample_spacing;

    // Samples per tile side
    int32 tile_size;

    // Samples of level 0
    int32 width;
    int32 depth;

    // Voxel coordinate of sample (0, 0)
    int32 origin_x;
    int32 origin_z;

    int32 sea_level;

    // Lowest/highest sample height (voxels)
    int32 height_min;
    int32 height_max;

    int32 levels;
    int32 tile_count;
    int32 feature_count;

    byte reserved[256 - 2 - 2 - 4 - 8 * 3 - 4 * 12];
};

static_assert(sizeof(WorldSourceHeader) == 256, "WorldSourceHeader must be 256 B");

static_assert(sizeof(WorldFeature) == 32, "WorldFeature must be 32 B");
static_assert(sizeof(WorldSourceTile) == 16, "WorldSourceTile must be 16 B");

// Samples of a level
FORCE_INLINE
int32 world_source_level_size(int32 size, int32 level) NO_EXCEPT
{
    return oms_max((size + (1 << level) - 1) >> level, 1);
}

FORCE_INLINE
int32 world_source_level_tiles(int32 size, int32 level) NO_EXCEPT
{
    return (world_source_level_size(size, level) + WORLD_TILE_SIZE - 1) / WORLD_TILE_SIZE;
}

// Index of the first tile of a level in the tile table
inline
int32 world_source_level_first_tile(const WorldSourceHeader* const header, int32 level) NO_EXCEPT
{
    int32 first = 0;
    for (int32 i = 0; i < level; ++i) {
        first += world_source_level_tiles(header->width, i) * world_source_level_tiles(header->depth, i);
    }

    return first;
}

/**
 * Encodes a raw tile (in place delta encoding of height + water layout above)
 */
inline
void world_source_tile_delta_encode(byte* const raw) NO_EXCEPT
{
    for (int32 plane = 0; plane < 2; ++plane) {
        int32* const values = (int32 *) (raw + (size_t) plane * WORLD_TILE_SAMPLES * 4);

        for (int32 row = WORLD_TILE_SIZE - 1; row >= 0; --row) {
            int32* const r = values + row * WORLD_TILE_SIZE;
            for (int32 i = WORLD_TILE_SIZE - 1; i > 0; --i) {
                r[i] = (int32) ((uint32) r[i] - (uint32) r[i - 1]);
            }

            if (row > 0) {
                r[0] = (int32) ((uint32) r[0] - (uint32) values[(row - 1) * WORLD_TILE_SIZE]);
            }
        }
    }
}

inline
void world_source_tile_delta_decode(byte* const raw) NO_EXCEPT
{
    for (int32 plane = 0; plane < 2; ++plane) {
        int32* const values = (int32 *) (raw + (size_t) plane * WORLD_TILE_SAMPLES * 4);

        for (int32 row = 0; row < WORLD_TILE_SIZE; ++row) {
            int32* const r = values + row * WORLD_TILE_SIZE;
            if (row > 0) {
                r[0] = (int32) ((uint32) r[0] + (uint32) values[(row - 1) * WORLD_TILE_SIZE]);
            }

            for (int32 i = 1; i < WORLD_TILE_SIZE; ++i) {
                r[i] = (int32) ((uint32) r[i] + (uint32) r[i - 1]);
            }
        }
    }
}

/**
 * Decompresses a tile
 *
 * @param const byte*   compressed  Tile data (WorldSourceTile::compressed_size bytes)
 * @param byte*         raw         Output (WORLD_TILE_RAW_SIZE bytes)
 *
 * @return bool
 */
inline
bool world_source_tile_decode(
    const byte* const compressed,
    uint32 compressed_size,
    byte raw[WORLD_TILE_RAW_SIZE]
) NO_EXCEPT
{
    if (lz4_decode_safe(compressed, compressed_size, raw, WORLD_TILE_RAW_SIZE) != WORLD_TILE_RAW_SIZE) {
        return false;
    }

    world_source_tile_delta_decode(raw);

    return true;
}

// Noise
////////////////////////////////////////
// Deterministic, platform independent (integer lattice hash), shared by the baker and the runtime

FORCE_INLINE
uint32 world_hash(int32 x, int32 z, uint32 seed) NO_EXCEPT
{
    uint32 h = (uint32) x * 0x8DA6B343U ^ (uint32) z * 0xD8163841U ^ seed * 0xCB1AB31FU;
    h ^= h >> 15;
    h *= 0x2C1B3C6DU;
    h ^= h >> 12;
    h *= 0x297A2D39U;
    h ^= h >> 15;

    return h;
}

FORCE_INLINE
f32 world_smooth(f32 t) NO_EXCEPT
{
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

/**
 * Gradient noise, -1 .. 1 (approximately)
 *
 * @param f64 x Position in lattice units (f64 -> no precision loss in a world of 1M voxels)
 */
inline
f32 world_noise(f64 x, f64 z, uint32 seed) NO_EXCEPT
{
    const f64 fx = floor(x);
    const f64 fz = floor(z);
    const int32 ix = (int32) (int64) fx;
    const int32 iz = (int32) (int64) fz;
    const f32 tx = (f32) (x - fx);
    const f32 tz = (f32) (z - fz);

    f32 g[4];
    for (int32 i = 0; i < 4; ++i) {
        const int32 cx = ix + (i & 1);
        const int32 cz = iz + (i >> 1);
        const uint32 h = world_hash(cx, cz, seed);

        // 8 gradient directions
        static const f32 gx[8] = { 1.0f, -1.0f, 0.0f, 0.0f, 0.7071f, -0.7071f, 0.7071f, -0.7071f };
        static const f32 gz[8] = { 0.0f, 0.0f, 1.0f, -1.0f, 0.7071f, 0.7071f, -0.7071f, -0.7071f };
        g[i] = gx[h & 7] * (tx - (f32) (i & 1)) + gz[h & 7] * (tz - (f32) (i >> 1));
    }

    const f32 sx = world_smooth(tx);
    const f32 sz = world_smooth(tz);
    const f32 a = g[0] + (g[1] - g[0]) * sx;
    const f32 b = g[2] + (g[3] - g[2]) * sx;

    return (a + (b - a) * sz) * 1.414f;
}

/**
 * Fractal noise, -1 .. 1 (approximately)
 *
 * @param f64 wavelength Wavelength of the first octave (same unit as x/z)
 */
inline
f32 world_fbm(f64 x, f64 z, f64 wavelength, int32 octaves, uint32 seed) NO_EXCEPT
{
    f32 sum = 0.0f;
    f32 amplitude = 1.0f;
    f32 norm = 0.0f;
    f64 frequency = 1.0 / wavelength;

    for (int32 i = 0; i < octaves; ++i) {
        sum += world_noise(x * frequency, z * frequency, seed + (uint32) i * 101) * amplitude;
        norm += amplitude;
        amplitude *= 0.5f;
        frequency *= 2.0;
    }

    return sum / norm;
}

/**
 * Ridged noise (sharp crests), 0 .. 1
 */
inline
f32 world_ridged(f64 x, f64 z, f64 wavelength, int32 octaves, uint32 seed) NO_EXCEPT
{
    f32 sum = 0.0f;
    f32 amplitude = 1.0f;
    f32 norm = 0.0f;
    f32 weight = 1.0f;
    f64 frequency = 1.0 / wavelength;

    for (int32 i = 0; i < octaves; ++i) {
        f32 n = 1.0f - fabsf(world_noise(x * frequency, z * frequency, seed + (uint32) i * 131));
        n *= n * weight;
        weight = n < 1.0f ? n : 1.0f;

        sum += n * amplitude;
        norm += amplitude;
        amplitude *= 0.5f;
        frequency *= 2.0;
    }

    return sum / norm;
}

// Runtime column
////////////////////////////////////////

// Level 0 samples in memory (used by the baker and later by the tile cache of the streaming world)
struct WorldSampleGrid {
    const int32* height;
    const int32* water;
    const uint8* biome;
    const uint8* flags;

    int32 width;
    int32 depth;

    // Voxel coordinate of sample (0, 0)
    int32 origin_x;
    int32 origin_z;

    uint32 seed;

    const WorldFeature* features;
    int32 feature_count;
};

struct WorldColumn {
    // Highest solid voxel
    int32 height;

    // Water surface (WORLD_NO_WATER = none), interpolated like the height
    int32 water;

    // VoxelType of the top voxel
    uint16 type;

    uint8 biome;
    uint8 flags;

    // Biome of the sample the water belongs to (the wet sample with the largest weight, e.g. lava lake)
    uint8 water_biome;
};

// Detail noise amplitude per biome (voxels), wavelength 64 + 16 voxels
static const f32 WORLD_DETAIL_AMPLITUDE[WORLD_BIOME_COUNT] = {
    3.0f,  // ocean floor
    6.0f,  // grass
    12.0f, // snow
    4.0f,  // desert
    24.0f, // mountain
    10.0f, // canyon
    14.0f, // lava
    16.0f, // undead
    2.0f,  // marsh
    3.0f,  // river
    10.0f, // crater
    0.0f,  // tower plateau
};

/**
 * Voxel type of the top voxel
 *
 * @param int32 height  Height (voxels above the sea level)
 * @param f32   slope   Height difference per horizontal distance
 */
inline
uint16 world_column_type(uint8 biome, uint8 flags, int32 height, int32 water, f32 slope, f32 noise) NO_EXCEPT
{
    const int32 meters = height / WORLD_VOXELS_PER_METER;

    if (flags & WORLD_SAMPLE_FLAG_CITY) {
        return VOXEL_COBBLESTONE;
    }

    // Under water
    if (water != WORLD_NO_WATER && height < water) {
        if (flags & (WORLD_SAMPLE_FLAG_RIVER | WORLD_SAMPLE_FLAG_LAKE | WORLD_SAMPLE_FLAG_POND)) {
            return noise > 0.0f ? VOXEL_CLAY : VOXEL_GRAVEL;
        }

        return water - height < 6 * WORLD_VOXELS_PER_METER ? VOXEL_SAND : VOXEL_GRAVEL;
    }

    switch (biome) {
        case WORLD_BIOME_GRASS:
        case WORLD_BIOME_RIVER: {
            if (meters < 2) {
                return VOXEL_SAND;
            }

            if (meters > 950) {
                return VOXEL_SNOW;
            }

            if (slope > 1.2f) {
                return VOXEL_STONE;
            }

            return slope > 0.7f ? VOXEL_DIRT : VOXEL_GRASS;
        }
        case WORLD_BIOME_SNOW: {
            return slope > 1.4f ? VOXEL_STONE : (meters < 3 ? VOXEL_GRAVEL : VOXEL_SNOW);
        }
        case WORLD_BIOME_DESERT: {
            return slope > 1.0f ? VOXEL_CLAY : VOXEL_SAND;
        }
        case WORLD_BIOME_MOUNTAIN: {
            if ((meters > 850) & (slope < 1.6f)) {
                return VOXEL_SNOW;
            }

            return (slope > 0.5f) | (noise > 0.3f) ? VOXEL_STONE : VOXEL_GRAVEL;
        }
        case WORLD_BIOME_CANYON: {
            return slope > 0.6f ? VOXEL_CLAY : (noise > 0.2f ? VOXEL_SAND : VOXEL_GRAVEL);
        }
        case WORLD_BIOME_LAVA: {
            return VOXEL_BASALT;
        }
        case WORLD_BIOME_UNDEAD: {
            return noise > 0.0f ? VOXEL_BASALT : VOXEL_GRAVEL;
        }
        case WORLD_BIOME_MARSH: {
            if (meters < 1) {
                return VOXEL_CLAY;
            }

            return noise > 0.25f ? VOXEL_DIRT : VOXEL_GRASS;
        }
        case WORLD_BIOME_CRATER: {
            return slope > 0.8f ? VOXEL_STONE : VOXEL_BASALT;
        }
        case WORLD_BIOME_TOWER: {
            // Plateau around the tower (the courtyard next to the tower is cobblestone)
            return slope > 0.8f ? VOXEL_DIRT : VOXEL_GRASS;
        }
        default: {
            return VOXEL_GRAVEL;
        }
    }
}

/**
 * Simple tower structure: solid round stone tower with battlements on top
 *
 * @return bool true if the column is part of the tower (height + type are set)
 */
inline
bool world_column_tower(const WorldFeature* const tower, int32 vx, int32 vz, WorldColumn* const column) NO_EXCEPT
{
    const f32 dx = (f32) (vx - tower->x);
    const f32 dz = (f32) (vz - tower->z);
    const f32 radius = (f32) tower->radius;
    const f32 distance2 = dx * dx + dz * dz;
    if (distance2 > radius * radius) {
        return false;
    }

    const f32 distance = sqrtf(distance2);
    int32 height = tower->param + tower->height;

    // Wall ring (4 m) with battlements (4 m merlons, 4 m gaps, 3 m high)
    const f32 wall = 4.0f * WORLD_VOXELS_PER_METER;
    if (distance > radius - wall) {
        const f32 angle = atan2f(dz, dx) + OMS_PI_F32;
        const int32 segment = (int32) (angle * radius / (4.0f * WORLD_VOXELS_PER_METER));
        if (segment & 1) {
            height += 3 * WORLD_VOXELS_PER_METER;
        }

        column->type = VOXEL_BRICK;
    } else {
        column->type = VOXEL_COBBLESTONE;
    }

    column->height = height;
    column->water = WORLD_NO_WATER;
    column->water_biome = 0;
    column->biome = WORLD_BIOME_TOWER;
    column->flags = 0;

    return true;
}

// Noise values of a column, separated from the rest so that they can be evaluated
// for several columns at once
struct WorldColumnNoise {
    // Biome border jitter (2 octaves per axis)
    f32 jitter1_x;
    f32 jitter2_x;
    f32 jitter1_z;
    f32 jitter2_z;

    // Detail noise (fractal, 3 octaves)
    f32 detail;

    // Voxel type variation
    f32 type;
};

// Wavelengths/seeds of the column noise (in voxels)
#define WORLD_COLUMN_JITTER1_WAVELENGTH (40.0 * WORLD_VOXEL_SCALE)
#define WORLD_COLUMN_JITTER2_WAVELENGTH (9.0 * WORLD_VOXEL_SCALE)
#define WORLD_COLUMN_DETAIL_WAVELENGTH (64.0 * WORLD_VOXEL_SCALE)
#define WORLD_COLUMN_DETAIL_OCTAVES 3
#define WORLD_COLUMN_TYPE_WAVELENGTH (24.0 * WORLD_VOXEL_SCALE)

/**
 * Noise values of a column (scalar)
 *
 * @param uint32    seed    Seed of the world
 * @param int32     vx      Voxel x
 * @param int32     vz      Voxel z
 *
 * @return WorldColumnNoise
 */
inline
WorldColumnNoise world_column_noise(uint32 seed, int32 vx, int32 vz) NO_EXCEPT
{
    const f64 j1 = WORLD_COLUMN_JITTER1_WAVELENGTH;
    const f64 j2 = WORLD_COLUMN_JITTER2_WAVELENGTH;

    WorldColumnNoise noise;
    noise.jitter1_x = world_noise((f64) vx / j1, (f64) vz / j1, seed + 13);
    noise.jitter2_x = world_noise((f64) vx / j2, (f64) vz / j2, seed + 15);
    noise.jitter1_z = world_noise((f64) vx / j1, (f64) vz / j1, seed + 14);
    noise.jitter2_z = world_noise((f64) vx / j2, (f64) vz / j2, seed + 16);
    noise.detail = world_fbm((f64) vx, (f64) vz, WORLD_COLUMN_DETAIL_WAVELENGTH, WORLD_COLUMN_DETAIL_OCTAVES, seed + 7);
    noise.type = world_noise(
        (f64) vx / WORLD_COLUMN_TYPE_WAVELENGTH,
        (f64) vz / WORLD_COLUMN_TYPE_WAVELENGTH,
        seed + 11
    );

    return noise;
}

/**
 * Terrain column at a voxel position with precomputed noise values
 *
 * @param const WorldSampleGrid*    grid    Level 0 samples
 * @param int32                     vx      Voxel x
 * @param int32                     vz      Voxel z
 * @param const WorldColumnNoise*   noise   Noise values of the column
 *
 * @return WorldColumn
 */
inline
WorldColumn world_column_finish(
    const WorldSampleGrid* const __restrict grid,
    int32 vx,
    int32 vz,
    const WorldColumnNoise* const __restrict noise
) NO_EXCEPT
{
    WorldColumn column;

    // Tower + its courtyard (cobblestone ring of 0.6 x the tower radius), city areas (cobblestone)
    // @performance the streaming world needs a spatial lookup once there are many features
    bool paved = false;
    for (int32 i = 0; i < grid->feature_count; ++i) {
        const WorldFeature* const feature = &grid->features[i];
        if (feature->type == WORLD_FEATURE_TOWER && world_column_tower(feature, vx, vz, &column)) {
            return column;
        }

        if (feature->type != WORLD_FEATURE_TOWER && feature->type != WORLD_FEATURE_CITY) {
            continue;
        }

        const f32 dx = (f32) (vx - feature->x);
        const f32 dz = (f32) (vz - feature->z);
        const f32 r = (f32) feature->radius * (feature->type == WORLD_FEATURE_TOWER ? 1.6f : 1.0f);
        paved |= dx * dx + dz * dz < r * r;
    }

    const f32 fx = (f32) (vx - grid->origin_x) / (f32) WORLD_SAMPLE_SPACING;
    const f32 fz = (f32) (vz - grid->origin_z) / (f32) WORLD_SAMPLE_SPACING;
    const int32 x0 = oms_clamp((int32) floorf(fx), 0, grid->width - 2);
    const int32 z0 = oms_clamp((int32) floorf(fz), 0, grid->depth - 2);
    const f32 tx = oms_clamp(fx - (f32) x0, 0.0f, 1.0f);
    const f32 tz = oms_clamp(fz - (f32) z0, 0.0f, 1.0f);

    const size_t i00 = (size_t) z0 * grid->width + x0;
    const f32 h00 = (f32) grid->height[i00];
    const f32 h10 = (f32) grid->height[i00 + 1];
    const f32 h01 = (f32) grid->height[i00 + grid->width];
    const f32 h11 = (f32) grid->height[i00 + grid->width + 1];

    const f32 top = h00 + (h10 - h00) * tx;
    const f32 bottom = h01 + (h11 - h01) * tx;
    const f32 height = top + (bottom - top) * tz;

    // Nearest sample of a jittered position -> organic (not blocky) biome borders and shore lines
    const f32 jitter_x = noise->jitter1_x * 0.7f + noise->jitter2_x * 0.15f;
    const f32 jitter_z = noise->jitter1_z * 0.7f + noise->jitter2_z * 0.15f;
    const int32 nx = oms_clamp((int32) floorf(fx + jitter_x + 0.5f), 0, grid->width - 1);
    const int32 nz = oms_clamp((int32) floorf(fz + jitter_z + 0.5f), 0, grid->depth - 1);
    const size_t nearest = (size_t) nz * grid->width + nx;
    column.biome = grid->biome[nearest];
    column.flags = grid->flags[nearest];

    // Water level: bilinear like the height, a dry sample counts with its ground height (water depth 0)
    // Why: The water of the nearest (jittered) sample ended at the border of its sample area, not at the terrain
    //      -> vertical walls of water where the area ended above lower ground, steps of meters between the samples
    //      of a river. Interpolated, the shore follows the terrain (the depth runs out to 0 towards dry samples)
    //      and a river surface follows its slope.
    const int32 wet[4] = {
        grid->water[i00], grid->water[i00 + 1], grid->water[i00 + grid->width], grid->water[i00 + grid->width + 1]
    };
    const f32 ground[4] = { h00, h10, h01, h11 };
    const f32 weight[4] = { (1.0f - tx) * (1.0f - tz), tx * (1.0f - tz), (1.0f - tx) * tz, tx * tz };
    const size_t sample_index[4] = { i00, i00 + 1, i00 + grid->width, i00 + grid->width + 1 };

    f32 water = 0.0f;
    f32 wet_weight = -1.0f;
    column.water = WORLD_NO_WATER;
    column.water_biome = 0;
    for (int32 i = 0; i < 4; ++i) {
        water += weight[i] * (wet[i] != WORLD_NO_WATER ? (f32) wet[i] : ground[i]);

        if (wet[i] != WORLD_NO_WATER && weight[i] > wet_weight) {
            wet_weight = weight[i];
            column.water_biome = grid->biome[sample_index[i]];
        }
    }

    if (wet_weight >= 0.0f) {
        column.water = (int32) floorf(water + 0.5f);
    }

    // Slope of the sample cell (voxels per voxel)
    const f32 slope_x = ((h10 - h00) + (h11 - h01)) * 0.5f / (f32) WORLD_SAMPLE_SPACING;
    const f32 slope_z = ((h01 - h00) + (h11 - h10)) * 0.5f / (f32) WORLD_SAMPLE_SPACING;
    const f32 slope = sqrtf(slope_x * slope_x + slope_z * slope_z);

    // Detail below the sample spacing (flattened areas + water beds stay smooth)
    const f32 detail_noise = noise->detail;
    f32 detail = WORLD_DETAIL_AMPLITUDE[column.biome] * WORLD_VOXEL_SCALE * detail_noise;
    if (column.flags & (WORLD_SAMPLE_FLAG_CITY | WORLD_SAMPLE_FLAG_RIVER | WORLD_SAMPLE_FLAG_LAKE | WORLD_SAMPLE_FLAG_POND)) {
        detail *= 0.15f;
    }

    // Paved areas are flat, the city flag of the samples only smooths the terrain around them
    if (paved) {
        detail = 0.0f;
        column.flags |= WORLD_SAMPLE_FLAG_CITY;
        column.water = WORLD_NO_WATER;
    } else {
        column.flags &= (uint8) ~WORLD_SAMPLE_FLAG_CITY;
    }

    column.height = (int32) floorf(height + detail);
    column.type = world_column_type(
        column.biome, column.flags,
        column.height, column.water,
        slope + fabsf(detail_noise) * 0.2f,
        noise->type
    );

    return column;
}

/**
 * Terrain column at a voxel position
 *      bilinear interpolation of the samples + detail noise, biome/flags of the nearest sample,
 *      water level interpolated like the height, analytic features (tower) on top
 *
 * @param const WorldSampleGrid*    grid    Level 0 samples
 * @param int32                     vx      Voxel x
 * @param int32                     vz      Voxel z
 *
 * @return WorldColumn
 */
inline
WorldColumn world_column(const WorldSampleGrid* const grid, int32 vx, int32 vz) NO_EXCEPT
{
    const WorldColumnNoise noise = world_column_noise(grid->seed, vx, vz);

    return world_column_finish(grid, vx, vz, &noise);
}

// Gradient directions of world_noise (index = hash & 7)
static const f32 WORLD_NOISE_GRADIENT_X[8] = { 1.0f, -1.0f, 0.0f, 0.0f, 0.7071f, -0.7071f, 0.7071f, -0.7071f };
static const f32 WORLD_NOISE_GRADIENT_Z[8] = { 0.0f, 0.0f, 1.0f, -1.0f, 0.7071f, 0.7071f, -0.7071f, -0.7071f };

// Noise values of a row of columns (one array per value, see WorldColumnNoise)
struct WorldColumnNoiseRow {
    const f32* jitter1_x;
    const f32* jitter2_x;
    const f32* jitter1_z;
    const f32* jitter2_z;
    const f32* detail;
    const f32* type;
};

#if defined(__SSE4_2__) || defined(__ARM_NEON)
    #include "WorldSourceSimd4.h"
#endif

#if defined(__AVX2__)
    #include "WorldSourceAvx2.h"
#endif

#if defined(__AVX512F__)
    #include "WorldSourceAvx512.h"
#endif

/**
 * world_noise for a row of positions with the same z (same operations as world_noise per position)
 *
 * The z part (lattice row, fraction, smoothing) is computed once, the 4 corner gradients only when x enters
 * another lattice cell (the positions are increasing -> a cell covers several consecutive positions).
 *
 * @param const f64*    x       Positions in lattice units (increasing)
 * @param int32         count   Number of positions
 * @param f64           z       Position in lattice units
 * @param uint32        seed    Seed
 * @param f32*          out     Results (count), aligned to the vectors (64 bytes)
 * @param int32         steps   Runtime SIMD step size, >= 16 = AVX512, >= 8 = AVX2, >= 4 = SSE/NEON path
 *
 * @return void
 */
inline
void world_noise_row(
    const f64* __restrict x,
    int32 count,
    f64 z,
    uint32 seed,
    f32* __restrict out,
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    int32 done = 0;

    #if defined(__AVX512F__)
        if (steps >= 16) {
            done = world_noise_row16(x, count, z, seed, out);
        }
    #endif

    #if defined(__AVX2__)
        if (steps >= 8) {
            done += world_noise_row8(x + done, count - done, z, seed, out + done);
        }
    #endif

    #if defined(__SSE4_2__) || defined(__ARM_NEON)
        if (steps >= 4) {
            done += world_noise_row4(x + done, count - done, z, seed, out + done);
        }
    #endif

    if (done == count) {
        return;
    }

    x += done;
    out += done;
    count -= done;

    const f64 fz = floor(z);
    const int32 iz = (int32) (int64) fz;
    const f32 tz = (f32) (z - fz);
    const f32 sz = world_smooth(tz);

    // Same terms as in world_noise: tz - (f32) (i >> 1)
    const f32 dz0 = tz - 0.0f;
    const f32 dz1 = tz - 1.0f;

    int32 cell = 0x7FFFFFFF;
    f32 gx[4] = {};
    f32 gz[4] = {};

    for (int32 c = 0; c < count; ++c) {
        const f64 fx = floor(x[c]);
        const int32 ix = (int32) (int64) fx;
        const f32 tx = (f32) (x[c] - fx);

        if (ix != cell) {
            cell = ix;
            for (int32 i = 0; i < 4; ++i) {
                const uint32 h = world_hash(ix + (i & 1), iz + (i >> 1), seed);
                gx[i] = WORLD_NOISE_GRADIENT_X[h & 7];
                gz[i] = WORLD_NOISE_GRADIENT_Z[h & 7];
            }
        }

        const f32 dx0 = tx - 0.0f;
        const f32 dx1 = tx - 1.0f;
        const f32 g0 = gx[0] * dx0 + gz[0] * dz0;
        const f32 g1 = gx[1] * dx1 + gz[1] * dz0;
        const f32 g2 = gx[2] * dx0 + gz[2] * dz1;
        const f32 g3 = gx[3] * dx1 + gz[3] * dz1;

        const f32 sx = world_smooth(tx);
        const f32 a = g0 + (g1 - g0) * sx;
        const f32 b = g2 + (g3 - g2) * sx;

        out[c] = (a + (b - a) * sz) * 1.414f;
    }
}

// Max. columns of world_column_row per call
#define WORLD_COLUMN_ROW_MAX 512

/**
 * Copies the features that can change the columns of an area (the others don't have to be tested per column)
 *
 * @param const WorldSampleGrid*    grid        Level 0 samples
 * @param int32                     x0          Min. voxel x
 * @param int32                     z0          Min. voxel z
 * @param int32                     x1          Max. voxel x
 * @param int32                     z1          Max. voxel z
 * @param WorldFeature*             out         Output
 * @param int32                     capacity    Output capacity
 *
 * @return int32 Number of features, -1 if they don't fit (use all features then)
 */
inline
int32 world_features_in_area(
    const WorldSampleGrid* const __restrict grid,
    int32 x0, int32 z0, int32 x1, int32 z1,
    WorldFeature* const __restrict out, int32 capacity
) NO_EXCEPT
{
    int32 count = 0;
    for (int32 i = 0; i < grid->feature_count; ++i) {
        const WorldFeature* const feature = &grid->features[i];

        // Only towers + cities change columns, the tower pavement reaches 1.6 x its radius
        if (feature->type != WORLD_FEATURE_TOWER && feature->type != WORLD_FEATURE_CITY) {
            continue;
        }

        const int32 reach = feature->type == WORLD_FEATURE_TOWER
            ? (int32) ceilf((f32) feature->radius * 1.6f) + 1
            : feature->radius + 1;

        if (feature->x + reach < x0 || feature->x - reach > x1 || feature->z + reach < z0 || feature->z - reach > z1) {
            continue;
        }

        if (count >= capacity) {
            return -1;
        }

        out[count++] = *feature;
    }

    return count;
}

/**
 * A row of terrain columns (same calculation as world_column per column), the noise is evaluated per row
 *: the z part once per row, the lattice corners once per lattice cell
 *
 * @param const WorldSampleGrid*    grid    Level 0 samples
 * @param int32                     vx      First voxel x
 * @param int32                     vz      Voxel z
 * @param int32                     count   Number of columns (<= WORLD_COLUMN_ROW_MAX)
 * @param WorldColumn*              out     Columns (count)
 * @param int32                     steps   Runtime SIMD step size, >= 16 = AVX512, >= 8 = AVX2, >= 4 = SSE/NEON path
 *
 * @return void
 */
inline
void world_column_row(
    const WorldSampleGrid* const __restrict grid,
    int32 vx, int32 vz, int32 count,
    WorldColumn* const __restrict out,
    int32 steps
) NO_EXCEPT
{
    ASSERT_TRUE(count <= WORLD_COLUMN_ROW_MAX);

    const uint32 seed = grid->seed;
    const f64 j1 = WORLD_COLUMN_JITTER1_WAVELENGTH;
    const f64 j2 = WORLD_COLUMN_JITTER2_WAVELENGTH;

    f64 x[WORLD_COLUMN_ROW_MAX];
    alignas(64) f32 jitter1_x[WORLD_COLUMN_ROW_MAX];
    alignas(64) f32 jitter2_x[WORLD_COLUMN_ROW_MAX];
    alignas(64) f32 jitter1_z[WORLD_COLUMN_ROW_MAX];
    alignas(64) f32 jitter2_z[WORLD_COLUMN_ROW_MAX];
    alignas(64) f32 type[WORLD_COLUMN_ROW_MAX];
    alignas(64) f32 detail[WORLD_COLUMN_ROW_MAX];

    // Same position expressions as world_column_noise
    for (int32 c = 0; c < count; ++c) {
        x[c] = (f64) (vx + c) / j1;
    }
    world_noise_row(x, count, (f64) vz / j1, seed + 13, jitter1_x, steps);
    world_noise_row(x, count, (f64) vz / j1, seed + 14, jitter1_z, steps);

    for (int32 c = 0; c < count; ++c) {
        x[c] = (f64) (vx + c) / j2;
    }
    world_noise_row(x, count, (f64) vz / j2, seed + 15, jitter2_x, steps);
    world_noise_row(x, count, (f64) vz / j2, seed + 16, jitter2_z, steps);

    for (int32 c = 0; c < count; ++c) {
        x[c] = (f64) (vx + c) / WORLD_COLUMN_TYPE_WAVELENGTH;
    }
    world_noise_row(x, count, (f64) vz / WORLD_COLUMN_TYPE_WAVELENGTH, seed + 11, type, steps);

    // Same accumulation as world_fbm (octave by octave -> the same order of the additions per column)
    {
        alignas(64) f32 octave[WORLD_COLUMN_ROW_MAX];
        f32 amplitude = 1.0f;
        f32 norm = 0.0f;
        f64 frequency = 1.0 / WORLD_COLUMN_DETAIL_WAVELENGTH;

        for (int32 c = 0; c < count; ++c) {
            detail[c] = 0.0f;
        }

        for (int32 o = 0; o < WORLD_COLUMN_DETAIL_OCTAVES; ++o) {
            for (int32 c = 0; c < count; ++c) {
                x[c] = (f64) (vx + c) * frequency;
            }
            world_noise_row(x, count, (f64) vz * frequency, seed + 7 + (uint32) o * 101, octave, steps);

            for (int32 c = 0; c < count; ++c) {
                detail[c] += octave[c] * amplitude;
            }

            norm += amplitude;
            amplitude *= 0.5f;
            frequency *= 2.0;
        }

        for (int32 c = 0; c < count; ++c) {
            detail[c] = detail[c] / norm;
        }
    }

    int32 done = 0;

    #if defined(__SSE4_2__) || defined(__ARM_NEON)
        // Rows without towers/cities (almost all of them)
        WorldFeature features[1];
        if (steps >= 4
            && (!grid->feature_count
                || !world_features_in_area(grid, vx, vz, vx + count - 1, vz, features, ARRAY_COUNT(features))
            )
        ) {
            const WorldColumnNoiseRow noise = { jitter1_x, jitter2_x, jitter1_z, jitter2_z, detail, type };

            #if defined(__AVX512F__)
                if (steps >= 16) {
                    done = world_column_finish_row16(grid, vx, vz, &noise, count, out);
                }
            #endif

            #if defined(__AVX2__)
                if (steps >= 8 && !done) {
                    done = world_column_finish_row8(grid, vx, vz, &noise, count, out);
                }
            #endif

            if (!done) {
                done = world_column_finish_row4(grid, vx, vz, &noise, count, out);
            }
        }
    #endif

    for (int32 c = done; c < count; ++c) {
        WorldColumnNoise noise;
        noise.jitter1_x = jitter1_x[c];
        noise.jitter2_x = jitter2_x[c];
        noise.jitter1_z = jitter1_z[c];
        noise.jitter2_z = jitter2_z[c];
        noise.detail = detail[c];
        noise.type = type[c];

        out[c] = world_column_finish(grid, vx + c, vz, &noise);
    }
}

#endif
