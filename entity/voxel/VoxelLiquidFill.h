/**
 * Automatic filling of the terrain with a liquid: starts at a voxel of a liquid and spreads horizontally +
 * downwards. All liquids follow the same rules (below they are called water), thick ones only make smaller puddles.
 *
 * The water never gets above the level of the start voxel. Closed spaces (e.g. a cave below a lake) stay dry because the
 * water only moves through empty voxels.
 *
 * The levels are filled from the bottom to the top, every connected area of a level is one of these:
 *      closed      no way out -> filled completely, it carries the water above it -> the basin fills up level by level
 *      channel     a few outlets (max. VOXEL_LIQUID_FILL_OUTLETS voxels, e.g. a river bed that ends at a step)
 *                  -> filled completely, the water falls down at the outlets and continues there
 *      slope       many outlets (e.g. a terrace) -> only a brook to the closest outlet, it never gets wider than the
 *                  water that arrived there
 *      open        no end within the range (e.g. a plain) -> only a puddle (VoxelLiquidInfo::spread)
 * A basin that is full (the next level would be a slope or open) keeps its level, a lake never floods the land around it.
 *
 * The liquid layer of the terrain (sea, lakes of the generator) takes any amount of water, the fill ends there.
 * Existing water is handled like empty voxels -> filling again after a change of the terrain completes the water.
 * The voxels of other liquids are handled like solid ones -> liquids never mix or replace each other.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_LIQUID_FILL_H
#define COMS_ENTITY_VOXEL_VOXEL_LIQUID_FILL_H

#include "../../stdlib/Stdlib.h"
#include "VoxelTypes.h"
#include "VoxelStore.h"
#include "VoxelTerrainSurface.h"
#include "VoxelLiquid.h"

// Max. horizontal distance from the start voxel per axis + levels below it [voxels]
#define VOXEL_LIQUID_FILL_RANGE_MIN 8
#define VOXEL_LIQUID_FILL_RANGE_MAX 128
#define VOXEL_LIQUID_FILL_HEIGHT 128

// The rows are padded to whole 64 bit words
#define VOXEL_LIQUID_FILL_DIM (2 * VOXEL_LIQUID_FILL_RANGE_MAX + 1)
#define VOXEL_LIQUID_FILL_ROW_WORDS ((VOXEL_LIQUID_FILL_DIM + 63) / 64)
#define VOXEL_LIQUID_FILL_WORDS (VOXEL_LIQUID_FILL_HEIGHT * VOXEL_LIQUID_FILL_DIM * VOXEL_LIQUID_FILL_ROW_WORDS)
#define VOXEL_LIQUID_FILL_CELLS (VOXEL_LIQUID_FILL_DIM * VOXEL_LIQUID_FILL_DIM)

// Max. new water voxels of one fill (one undo action)
#define VOXEL_LIQUID_FILL_VOXELS_MAX (192 * 1024)

// Max. width of a river that is filled completely [voxels]
#define VOXEL_LIQUID_FILL_OUTLETS 16

#define VOXEL_LIQUID_FILL_ENTRIES 16384

enum VoxelLiquidCell : byte {
    // Solid voxel, baked object, another liquid or not editable
    VOXEL_LIQUID_CELL_BLOCKED,

    // Empty with ground (or full basin) below it
    VOXEL_LIQUID_CELL_GROUND,

    // Empty, the water falls down
    VOXEL_LIQUID_CELL_DROP,

    // Liquid layer of the terrain
    VOXEL_LIQUID_CELL_LAYER,

    // Outside of the range or of the editable area
    VOXEL_LIQUID_CELL_LIMIT,
};

enum VoxelLiquidFillFlag : uint32 {
    // Water stopped at the border of the range/editable area or below the max. height
    VOXEL_LIQUID_FILL_LIMIT_RANGE = 1 << 0,

    // More than VOXEL_LIQUID_FILL_VOXELS_MAX voxels
    VOXEL_LIQUID_FILL_LIMIT_VOXELS = 1 << 1,

    // Open ground, only a puddle (also a lake that is larger than the range)
    VOXEL_LIQUID_FILL_OPEN = 1 << 2,
};

// Water that arrives at a level
struct VoxelLiquidFillEntry {
    int16 x;
    int16 z;

    // Level, 0 = lowest one
    int16 y;

    // The basin below is full
    bool is_rising;
};

// Coordinates of the working area: x + z = 0 .. VOXEL_LIQUID_FILL_DIM - 1 (start voxel in the center),
// y = 0 .. VOXEL_LIQUID_FILL_HEIGHT - 1 (start voxel at the top)
struct VoxelLiquidFill {
    VoxelStore* voxels;
    const VoxelTerrainSurface* surface;

    // World voxel of the cell 0, 0, 0
    v3_int32 origin;
    int32 range;

    // VoxelType of the liquid + distance it spreads on open ground
    int32 type;
    int32 spread;

    // @type VoxelLiquidFillFlag
    uint32 flags;

    // Voxels that aren't water yet
    int32 count;

    int32 entry_count;
    VoxelLiquidFillEntry entries[VOXEL_LIQUID_FILL_ENTRIES];

    // Result
    uint64 filled[VOXEL_LIQUID_FILL_WORDS];

    // Full basins, they carry the water above them
    uint64 settled[VOXEL_LIQUID_FILL_WORDS];

    // Kinds of the cells of the current level + 1 (0 = unknown)
    // @type VoxelLiquidCell
    byte kinds[VOXEL_LIQUID_FILL_CELLS];

    // Current level: area (0 = not visited) + distances to the arriving water/to the closest outlet
    int32 region;
    int32 region_of[VOXEL_LIQUID_FILL_CELLS];
    int32 distance[VOXEL_LIQUID_FILL_CELLS];
    int32 outlet_distance[VOXEL_LIQUID_FILL_CELLS];

    // Cells of the current area, sorted by their distance to the arriving water + the outlets
    int32 cells[VOXEL_LIQUID_FILL_CELLS];
    int32 queue[VOXEL_LIQUID_FILL_CELLS];
};

static CONSTEXPR int32 VOXEL_LIQUID_FILL_STEPS[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

FORCE_INLINE
int32 voxel_liquid_fill_word(int32 x, int32 y, int32 z) NO_EXCEPT
{
    return (y * VOXEL_LIQUID_FILL_DIM + z) * VOXEL_LIQUID_FILL_ROW_WORDS + (x >> 6);
}

FORCE_INLINE
bool voxel_liquid_fill_has(const uint64* const bits, int32 x, int32 y, int32 z) NO_EXCEPT
{
    return (bits[voxel_liquid_fill_word(x, y, z)] >> (x & 63)) & 1;
}

/**
 * Kind of a cell
 *
 * @param const VoxelLiquidFill*    fill    Fill
 * @param int32                     x       Cell
 * @param int32                     y       Cell, can be below the working area
 * @param int32                     z       Cell
 *
 * @return VoxelLiquidCell
 */
inline
VoxelLiquidCell voxel_liquid_fill_cell(const VoxelLiquidFill* const fill, int32 x, int32 y, int32 z) NO_EXCEPT
{
    const int32 dx = x - VOXEL_LIQUID_FILL_RANGE_MAX;
    const int32 dz = z - VOXEL_LIQUID_FILL_RANGE_MAX;
    if (oms_max(OMS_ABS_I32(dx), OMS_ABS_I32(dz)) > fill->range) {
        return VOXEL_LIQUID_CELL_LIMIT;
    }

    const v3_int32 voxel = { fill->origin.x + x, fill->origin.y + y, fill->origin.z + z };
    const v3_int32 chunk = voxel_chunk_of(voxel.x, voxel.y, voxel.z);
    if (!voxel_chunk_is_editable(&fill->voxels->window_size, chunk, fill->voxels->center)) {
        return VOXEL_LIQUID_CELL_LIMIT;
    }

    const int32 type = voxel_store_get(fill->voxels, voxel.x, voxel.y, voxel.z);
    if (type == VOXEL_UNKNOWN) {
        return VOXEL_LIQUID_CELL_LIMIT;
    }

    if (type != VOXEL_AIR && type != fill->type) {
        return VOXEL_LIQUID_CELL_BLOCKED;
    }

    // Caves below the ground of the sea aren't part of the liquid layer
    if (voxel.y < voxel_terrain_surface_liquid(fill->surface, voxel.x, voxel.z)
        && voxel.y > voxel_terrain_surface_height(fill->surface, voxel.x, voxel.z)
    ) {
        return VOXEL_LIQUID_CELL_LAYER;
    }

    if (y > 0 && voxel_liquid_fill_has(fill->settled, x, y - 1, z)) {
        return VOXEL_LIQUID_CELL_GROUND;
    }

    const int32 below = voxel_store_get(fill->voxels, voxel.x, voxel.y - 1, voxel.z);

    return below == VOXEL_AIR || below == fill->type
        ? VOXEL_LIQUID_CELL_DROP
        : VOXEL_LIQUID_CELL_GROUND;
}

/**
 * Kind of a cell of the current level
 *
 * @param VoxelLiquidFill*  fill    Fill
 * @param int32             x       Cell, can be outside of the working area
 * @param int32             y       Current level
 * @param int32             z       Cell, can be outside of the working area
 *
 * @return VoxelLiquidCell
 */
FORCE_INLINE
VoxelLiquidCell voxel_liquid_fill_kind(VoxelLiquidFill* const fill, int32 x, int32 y, int32 z) NO_EXCEPT
{
    if ((uint32) x >= (uint32) VOXEL_LIQUID_FILL_DIM || (uint32) z >= (uint32) VOXEL_LIQUID_FILL_DIM) {
        return VOXEL_LIQUID_CELL_LIMIT;
    }

    byte* const kind = &fill->kinds[z * VOXEL_LIQUID_FILL_DIM + x];
    if (!*kind) {
        *kind = (byte) (voxel_liquid_fill_cell(fill, x, y, z) + 1);
    }

    return (VoxelLiquidCell) (*kind - 1);
}

/**
 * Fills a cell
 *
 * @param VoxelLiquidFill*  fill    Fill
 * @param int32             x       Cell
 * @param int32             y       Cell
 * @param int32             z       Cell
 *
 * @return bool false if there is no room for another voxel
 */
inline
bool voxel_liquid_fill_add(VoxelLiquidFill* const fill, int32 x, int32 y, int32 z) NO_EXCEPT
{
    uint64* const word = &fill->filled[voxel_liquid_fill_word(x, y, z)];
    const uint64 bit = 1ULL << (x & 63);
    if (*word & bit) {
        return true;
    }

    if (voxel_store_get(fill->voxels, fill->origin.x + x, fill->origin.y + y, fill->origin.z + z) == VOXEL_AIR) {
        if (fill->count >= VOXEL_LIQUID_FILL_VOXELS_MAX) {
            fill->flags |= VOXEL_LIQUID_FILL_LIMIT_VOXELS;

            return false;
        }
        ++fill->count;
    }
    *word |= bit;

    return true;
}

inline
void voxel_liquid_fill_entry_add(VoxelLiquidFill* const fill, int32 x, int32 y, int32 z, bool is_rising) NO_EXCEPT
{
    if (fill->entry_count >= VOXEL_LIQUID_FILL_ENTRIES) {
        fill->flags |= VOXEL_LIQUID_FILL_LIMIT_VOXELS;

        return;
    }

    fill->entries[fill->entry_count++] = { (int16) x, (int16) z, (int16) y, is_rising };
}

/**
 * Water falls straight down until it reaches the ground, other water or the liquid layer
 *
 * @param VoxelLiquidFill*  fill    Fill
 * @param int32             x       Cell
 * @param int32             y       Cell the water falls from
 * @param int32             z       Cell
 *
 * @return void
 */
inline
void voxel_liquid_fill_fall(VoxelLiquidFill* const fill, int32 x, int32 y, int32 z) NO_EXCEPT
{
    while (voxel_liquid_fill_add(fill, x, y, z)) {
        if (--y < 0) {
            fill->flags |= VOXEL_LIQUID_FILL_LIMIT_RANGE;

            return;
        }

        const VoxelLiquidCell cell = voxel_liquid_fill_cell(fill, x, y, z);
        if (cell == VOXEL_LIQUID_CELL_GROUND) {
            if (!voxel_liquid_fill_has(fill->filled, x, y, z) && voxel_liquid_fill_add(fill, x, y, z)) {
                voxel_liquid_fill_entry_add(fill, x, y, z, y > 0 && voxel_liquid_fill_has(fill->settled, x, y - 1, z));
            }

            return;
        }

        if (cell != VOXEL_LIQUID_CELL_DROP) {
            if (cell == VOXEL_LIQUID_CELL_LIMIT) {
                fill->flags |= VOXEL_LIQUID_FILL_LIMIT_RANGE;
            }

            return;
        }

        // This stream already continues below
        if (voxel_liquid_fill_has(fill->filled, x, y, z)) {
            return;
        }
    }
}

/**
 * Fills the connected area of a level
 *
 * @param VoxelLiquidFill*              fill    Fill
 * @param int32                         y       Level
 * @param const VoxelLiquidFillEntry*   entries Water that arrived at this level
 * @param int32                         count   Number of entries
 * @param int32                         first   First entry of the area
 *
 * @return void
 */
inline
void voxel_liquid_fill_region(
    VoxelLiquidFill* const __restrict fill,
    int32 y,
    const VoxelLiquidFillEntry* const __restrict entries, int32 count, int32 first
) NO_EXCEPT
{
    CONSTEXPR int32 DIM = VOXEL_LIQUID_FILL_DIM;

    // Size of the area: its cells, whether it is limited by the range + the entries that are part of it
    const int32 region = ++fill->region;
    int32 cell_count = 1;
    int32 outlet_count = 0;
    bool is_open = false;

    fill->cells[0] = entries[first].z * DIM + entries[first].x;
    fill->region_of[fill->cells[0]] = region;
    for (int32 i = 0; i < cell_count; ++i) {
        const int32 x = fill->cells[i] % DIM;
        const int32 z = fill->cells[i] / DIM;

        for (int32 s = 0; s < 4; ++s) {
            const int32 nx = x + VOXEL_LIQUID_FILL_STEPS[s][0];
            const int32 nz = z + VOXEL_LIQUID_FILL_STEPS[s][1];
            const VoxelLiquidCell cell = voxel_liquid_fill_kind(fill, nx, y, nz);

            is_open |= cell == VOXEL_LIQUID_CELL_LIMIT;
            if (cell == VOXEL_LIQUID_CELL_GROUND && fill->region_of[nz * DIM + nx] != region) {
                fill->region_of[nz * DIM + nx] = region;
                fill->cells[cell_count++] = nz * DIM + nx;
            }
        }
    }

    bool is_rising = true;
    for (int32 i = 0; i < count; ++i) {
        is_rising &= entries[i].is_rising || fill->region_of[entries[i].z * DIM + entries[i].x] != region;
    }

    // Distance to the closest outlet. The outlets are marked with the negative area, they are the start of the search
    int32 queue_count = 0;
    for (int32 i = 0; i < cell_count; ++i) {
        const int32 x = fill->cells[i] % DIM;
        const int32 z = fill->cells[i] / DIM;
        fill->distance[fill->cells[i]] = INT32_MAX;
        fill->outlet_distance[fill->cells[i]] = INT32_MAX;

        for (int32 s = 0; s < 4; ++s) {
            const int32 nx = x + VOXEL_LIQUID_FILL_STEPS[s][0];
            const int32 nz = z + VOXEL_LIQUID_FILL_STEPS[s][1];
            const VoxelLiquidCell cell = voxel_liquid_fill_kind(fill, nx, y, nz);
            if (cell != VOXEL_LIQUID_CELL_DROP && cell != VOXEL_LIQUID_CELL_LAYER) {
                continue;
            }

            const int32 index = nz * DIM + nx;
            if (fill->region_of[index] != -region) {
                fill->region_of[index] = -region;
                fill->outlet_distance[index] = 0;
                fill->queue[queue_count++] = index;
                ++outlet_count;
            }
        }
    }

    for (int32 i = 0; i < queue_count; ++i) {
        const int32 x = fill->queue[i] % DIM;
        const int32 z = fill->queue[i] / DIM;
        for (int32 s = 0; s < 4; ++s) {
            const int32 nx = x + VOXEL_LIQUID_FILL_STEPS[s][0];
            const int32 nz = z + VOXEL_LIQUID_FILL_STEPS[s][1];
            if ((uint32) nx >= (uint32) DIM || (uint32) nz >= (uint32) DIM) {
                continue;
            }

            const int32 index = nz * DIM + nx;
            if (fill->region_of[index] == region && fill->outlet_distance[index] == INT32_MAX) {
                fill->outlet_distance[index] = fill->outlet_distance[fill->queue[i]] + 1;
                fill->queue[queue_count++] = index;
            }
        }
    }

    // A long river leaves the range but isn't wide, everything else without an end is open ground
    const bool is_narrow = cell_count <= VOXEL_LIQUID_FILL_OUTLETS * fill->range;
    if (outlet_count <= VOXEL_LIQUID_FILL_OUTLETS && (!is_open || is_narrow)) {
        const bool is_closed = !outlet_count && !is_open;
        if (is_open) {
            fill->flags |= VOXEL_LIQUID_FILL_LIMIT_RANGE;
        }

        for (int32 i = 0; i < cell_count; ++i) {
            const int32 x = fill->cells[i] % DIM;
            const int32 z = fill->cells[i] / DIM;
            if (!voxel_liquid_fill_add(fill, x, y, z)) {
                return;
            }

            if (is_closed) {
                fill->settled[voxel_liquid_fill_word(x, y, z)] |= 1ULL << (x & 63);

                // The water above stands on the full basin now
                if (y + 1 < VOXEL_LIQUID_FILL_HEIGHT && voxel_liquid_fill_has(fill->filled, x, y + 1, z)) {
                    voxel_liquid_fill_entry_add(fill, x, y + 1, z, true);
                }
            }
        }

        for (int32 i = 0; i < outlet_count; ++i) {
            const int32 x = fill->queue[i] % DIM;
            const int32 z = fill->queue[i] / DIM;
            if (voxel_liquid_fill_kind(fill, x, y, z) == VOXEL_LIQUID_CELL_DROP) {
                voxel_liquid_fill_fall(fill, x, y, z);
            }
        }

        return;
    }

    // The basin below is full
    if (is_rising) {
        return;
    }

    int32 closest = INT32_MAX;
    for (int32 i = 0; i < count; ++i) {
        const int32 index = entries[i].z * DIM + entries[i].x;
        if (fill->region_of[index] == region && !entries[i].is_rising) {
            closest = oms_min(closest, fill->outlet_distance[index]);
        }
    }

    if (closest != INT32_MAX && (closest <= fill->spread || !is_open)) {
        for (int32 i = 0; i < count; ++i) {
            int32 x = entries[i].x;
            int32 z = entries[i].z;
            if (fill->region_of[z * DIM + x] != region || entries[i].is_rising) {
                continue;
            }

            // A brook to the closest outlet, it only changes its direction if it has to
            int32 direction = 0;
            for (int32 distance = fill->outlet_distance[z * DIM + x]; distance > 0; --distance) {
                if (!voxel_liquid_fill_add(fill, x, y, z)) {
                    return;
                }

                for (int32 s = 0; s < 4; ++s) {
                    const int32 d = (direction + s) % 4;
                    const int32 nx = x + VOXEL_LIQUID_FILL_STEPS[d][0];
                    const int32 nz = z + VOXEL_LIQUID_FILL_STEPS[d][1];
                    if ((uint32) nx < (uint32) DIM && (uint32) nz < (uint32) DIM
                        && OMS_ABS_I32(fill->region_of[nz * DIM + nx]) == region
                        && fill->outlet_distance[nz * DIM + nx] == distance - 1
                    ) {
                        x = nx;
                        z = nz;
                        direction = d;
                        break;
                    }
                }
            }

            if (voxel_liquid_fill_kind(fill, x, y, z) == VOXEL_LIQUID_CELL_DROP) {
                voxel_liquid_fill_fall(fill, x, y, z);
            }
        }

        return;
    }

    // Puddle
    fill->flags |= VOXEL_LIQUID_FILL_OPEN;
    queue_count = 0;
    for (int32 i = 0; i < count; ++i) {
        const int32 index = entries[i].z * DIM + entries[i].x;
        if (fill->region_of[index] == region && !entries[i].is_rising && fill->distance[index] == INT32_MAX) {
            fill->distance[index] = 0;
            fill->queue[queue_count++] = index;
        }
    }

    for (int32 i = 0; i < queue_count; ++i) {
        const int32 x = fill->queue[i] % DIM;
        const int32 z = fill->queue[i] / DIM;
        if (!voxel_liquid_fill_add(fill, x, y, z)) {
            return;
        }

        const int32 distance = fill->distance[fill->queue[i]];
        for (int32 s = 0; s < 4 && distance < fill->spread; ++s) {
            const int32 nx = x + VOXEL_LIQUID_FILL_STEPS[s][0];
            const int32 nz = z + VOXEL_LIQUID_FILL_STEPS[s][1];
            if ((uint32) nx >= (uint32) DIM || (uint32) nz >= (uint32) DIM) {
                continue;
            }

            const int32 index = nz * DIM + nx;
            if (fill->region_of[index] == region && fill->distance[index] == INT32_MAX) {
                fill->distance[index] = distance + 1;
                fill->queue[queue_count++] = index;
            }
        }
    }
}

/**
 * Finds all voxels that are filled (VoxelLiquidFill::filled), the map isn't changed
 *
 * @param VoxelLiquidFill*              fill    Working memory + result
 * @param VoxelStore*                   voxels  Voxel cache (must not change during the call)
 * @param const VoxelTerrainSurface*    surface Surface
 * @param v3_int32                      start   World voxel of the start
 * @param int32                         type    VoxelType of the liquid
 * @param int32                         range   Max. horizontal distance per axis [voxels]
 *
 * @return int32 Number of voxels that aren't water yet
 */
inline
int32 voxel_liquid_fill_find(
    VoxelLiquidFill* const __restrict fill,
    VoxelStore* const __restrict voxels,
    const VoxelTerrainSurface* const __restrict surface,
    v3_int32 start, int32 type, int32 range
) NO_EXCEPT
{
    fill->voxels = voxels;
    fill->surface = surface;
    fill->origin = {
        start.x - VOXEL_LIQUID_FILL_RANGE_MAX,
        start.y - VOXEL_LIQUID_FILL_HEIGHT + 1,
        start.z - VOXEL_LIQUID_FILL_RANGE_MAX
    };
    fill->range = oms_clamp(range, (int32) VOXEL_LIQUID_FILL_RANGE_MIN, (int32) VOXEL_LIQUID_FILL_RANGE_MAX);
    fill->type = type;
    fill->spread = VOXEL_LIQUIDS[voxel_liquid_kind_of_voxel((uint32) type)].spread;
    fill->flags = 0;
    fill->count = 0;
    fill->entry_count = 0;
    fill->region = 0;
    memset(fill->filled, 0, sizeof(fill->filled));
    memset(fill->settled, 0, sizeof(fill->settled));
    memset(fill->region_of, 0, sizeof(fill->region_of));

    const int32 top = VOXEL_LIQUID_FILL_HEIGHT - 1;
    const int32 center = VOXEL_LIQUID_FILL_RANGE_MAX;
    const VoxelLiquidCell cell = voxel_liquid_fill_cell(fill, center, top, center);
    if (cell == VOXEL_LIQUID_CELL_DROP) {
        voxel_liquid_fill_fall(fill, center, top, center);
    } else if (cell == VOXEL_LIQUID_CELL_GROUND) {
        voxel_liquid_fill_add(fill, center, top, center);
        voxel_liquid_fill_entry_add(fill, center, top, center, false);
    }

    // Always the lowest level first: the basins have to be full before the water above them can be handled
    while (fill->entry_count && !(fill->flags & VOXEL_LIQUID_FILL_LIMIT_VOXELS)) {
        int32 y = VOXEL_LIQUID_FILL_HEIGHT;
        for (int32 i = 0; i < fill->entry_count; ++i) {
            y = oms_min(y, (int32) fill->entries[i].y);
        }

        memset(fill->kinds, 0, sizeof(fill->kinds));

        // The entries of the level are moved to the end, new entries (other levels) are added after them
        int32 first = 0;
        for (int32 i = 0; i < fill->entry_count; ++i) {
            if (fill->entries[i].y != y) {
                const VoxelLiquidFillEntry entry = fill->entries[i];
                fill->entries[i] = fill->entries[first];
                fill->entries[first++] = entry;
            }
        }

        const int32 end = fill->entry_count;
        const int32 region = fill->region;
        for (int32 i = first; i < end; ++i) {
            // Areas of this level have a higher number than the ones of the previous levels
            const VoxelLiquidFillEntry* const entry = &fill->entries[i];
            if (fill->region_of[entry->z * VOXEL_LIQUID_FILL_DIM + entry->x] <= region
                && voxel_liquid_fill_kind(fill, entry->x, y, entry->z) == VOXEL_LIQUID_CELL_GROUND
            ) {
                voxel_liquid_fill_region(fill, y, fill->entries + first, end - first, i - first);
            }
        }

        // Only the new entries + the ones of the other levels remain
        memmove(fill->entries + first, fill->entries + end, sizeof(VoxelLiquidFillEntry) * (fill->entry_count - end));
        fill->entry_count -= end - first;
    }

    return fill->count;
}

#endif
