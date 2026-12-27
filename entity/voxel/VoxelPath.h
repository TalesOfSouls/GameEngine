/**
 * Paths of the living entities: jump point search (cOMS/pathfinding/jps) on the voxels of the map
 *
 * The search works on a grid of a region around the entity and its target (max. VOXEL_PATH_REGION_MAX voxels per side):
 *      voxels -> standing positions per column (JpsSpan, several floors per column: bridges, caves, houses)
 *      -> grid (JpsHeightfield.h, height of the entity, steps, jumps, drops) -> jump points -> waypoints
 * The search starts with a small region, the large one is only used if the target can't be reached in the small one.
 * Targets outside of the region: the entity walks to the border of the region and searches again.
 *
 * The jump points only have 45 degree angles. Waypoints that aren't necessary are removed (voxel_path_line_is_free),
 * the entity walks straight across open terrain.
 *
 * Obstacles are the solid voxels, deep water, lava and poison. Objects are no obstacles (same as for the player).
 *
 * One pathfinder is shared by all entities. A search needs some milliseconds in large + complicated regions, therefore
 * the entities only request it (voxel_path_request) and a job executes it (voxel_path_request_run). There is one request
 * at a time, the other entities wait. A lost request is requested again by its entity.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_PATH_H
#define COMS_ENTITY_VOXEL_VOXEL_PATH_H

#include "../../stdlib/Stdlib.h"
#include "../../memory/BufferMemory.cpp"
#include "../../thread/Atomic.h"
#include "../../pathfinding/jps/Jps.h"
#include "../../pathfinding/jps/JpsHeightfield.h"
#include "VoxelStore.h"
#include "VoxelTerrainSurface.h"
#include "VoxelLiquid.h"

// Max. size of the searched region [voxels] + floors above each other
#define VOXEL_PATH_REGION_MAX 128
#define VOXEL_PATH_LAYERS 4
#define VOXEL_PATH_CELLS_MAX (VOXEL_PATH_REGION_MAX * VOXEL_PATH_REGION_MAX * VOXEL_PATH_LAYERS)
#define VOXEL_PATH_EDGES_MAX (32 * 1024)

// Space around the entity + its target in the first search [voxels]
#define VOXEL_PATH_REGION_MARGIN 12

// Height of the region above + below the entity and its target [voxels]
#define VOXEL_PATH_REGION_HEIGHT 32

// Max. height difference between the entity and a far target that is part of the region [voxels]
#define VOXEL_PATH_TARGET_HEIGHT 64

// Jump points of a search
#define VOXEL_PATH_POINTS_MAX 2048

// Waypoints of an entity, a longer path is searched again at the last waypoint
#define VOXEL_PATH_WAYPOINTS 32

// An entity inside of a wall can leave it if there is free space in this distance [voxels]
#define VOXEL_PATH_START_DISTANCE 8

// A far target has to get closer by this distance with every search, otherwise it can't be reached [voxels]
#define VOXEL_PATH_PROGRESS_MIN 8

// Movement of the entities [voxels]: stairs like the player, higher steps + drops only if the way around them is longer
#define VOXEL_PATH_STEP 1
#define VOXEL_PATH_JUMP 2
#define VOXEL_PATH_DROP 3
#define VOXEL_PATH_JUMP_COST 6.0f
#define VOXEL_PATH_DROP_COST 4.0f

// Deeper water can't be entered [voxels]
#define VOXEL_PATH_WATER_DEPTH 1

// JpsSpan::flags
#define VOXEL_PATH_FLAG_LIQUID 1U

enum VoxelPathResult : byte {
    // The path ends at the target
    VOXEL_PATH_REACHED,

    // The path is a part of the way, the next search starts at its end
    VOXEL_PATH_CONTINUE,

    // The target can't be reached, the path ends close to it (or has no waypoints)
    VOXEL_PATH_CLOSEST,
};

#define VOXEL_PATH_MEMORY_SIZE ( \
    jps_grid_memory_size(VOXEL_PATH_REGION_MAX, VOXEL_PATH_REGION_MAX, VOXEL_PATH_LAYERS, VOXEL_PATH_EDGES_MAX) \
    + jps_memory_size(VOXEL_PATH_CELLS_MAX) \
)

enum VoxelPathRequestState : uint32 {
    // The update thread can request a path
    VOXEL_PATH_REQUEST_NONE,

    // The job owns the pathfinder from its start until the request is done
    VOXEL_PATH_REQUEST_WAITING,

    // The entity can read the result
    VOXEL_PATH_REQUEST_DONE,
};

struct VoxelPathRequest {
    // Number of the request, never 0
    uint32 id;

    // Voxel of the feet of the entity + voxel above the ground
    v3_int32 start;
    v3_int32 target;

    // Height of the entity [voxels]
    int32 height;

    // Voxel of the spawn point, the waypoints are relative to it -> they stay valid if the map window moves
    v3_int32 home;

    // Result
    VoxelPathResult result;
    int32 count;
    v3_int32 waypoints[VOXEL_PATH_WAYPOINTS];

    // VoxelStore::version of the search
    uint32 version;
};

struct VoxelPathfinder {
    JpsGrid grid;
    JpsSearch search;

    // Min. corner of the region [voxels]
    v3_int32 origin;

    // @type VoxelPathRequestState
    atomic<uint32> request_state;
    VoxelPathRequest request;

    // Standing positions of the region (same index as the grid cells), heights relative to the origin
    JpsSpan spans[VOXEL_PATH_CELLS_MAX];

    v3_int32 points[VOXEL_PATH_POINTS_MAX];

    // Jump points + the corners between them
    v3_int32 corners[VOXEL_PATH_POINTS_MAX * 2];

    alignas(64) byte memory[VOXEL_PATH_MEMORY_SIZE];
};

/**
 * Initializes the pathfinder (zeroed memory)
 *
 * @param VoxelPathfinder* finder Pathfinder
 *
 * @return void
 */
inline
void voxel_pathfinder_init(VoxelPathfinder* const finder) NO_EXCEPT
{
    BufferMemory buf = {};
    buffer_init(&buf, finder->memory, sizeof(finder->memory), sizeof(size_t), 64);
    jps_grid_init(
        &finder->grid, &buf,
        VOXEL_PATH_REGION_MAX, VOXEL_PATH_REGION_MAX, VOXEL_PATH_LAYERS, VOXEL_PATH_EDGES_MAX
    );
    jps_init(&finder->search, &buf, VOXEL_PATH_CELLS_MAX);
    finder->request.id = 0;
    finder->request_state.store(VOXEL_PATH_REQUEST_NONE);
}

/**
 * Reads the standing positions of the region from the map
 *
 * @param VoxelPathfinder* finder  Pathfinder (origin + size of the grid are set)
 * @param VoxelStore*        voxels     Voxels of the map
 * @param const VoxelTerrainSurface*        surface     Surface of the map window
 * @param int32             size_y  Height of the region [voxels]
 * @param int32             height  Height of the entity [voxels]
 *
 * @return void The number of layers of the grid is reduced to the used ones
 */
inline
void voxel_path_spans_read(
    VoxelPathfinder* const __restrict finder,
    VoxelStore* const __restrict voxels, const VoxelTerrainSurface* const __restrict surface,
    int32 size_y, int32 height
) NO_EXCEPT
{
    JpsGrid* const grid = &finder->grid;
    const v3_int32 lo = finder->origin;
    const v3_int32 hi = { lo.x + grid->width - 1, lo.y + size_y - 1, lo.z + grid->height - 1 };

    const int32 cell_count = jps_grid_cell_count(grid);
    for (int32 i = 0; i < cell_count; ++i) {
        finder->spans[i] = { JPS_SPAN_EMPTY, 0, 0 };
    }

    int32 layers = 1;
    const v3_int32 chunk_lo = voxel_chunk_of(lo.x, lo.y, lo.z);
    const v3_int32 chunk_hi = voxel_chunk_of(hi.x, hi.y, hi.z);

    // Chunks of a chunk column, the lookup is only done once for all columns of the chunk
    const uint8* chunks[(2 * VOXEL_PATH_REGION_HEIGHT + VOXEL_PATH_TARGET_HEIGHT) / CHUNK_SIZE + 2];
    int32 types[ARRAY_COUNT(chunks)];
    ASSERT_TRUE(chunk_hi.y - chunk_lo.y < (int32) ARRAY_COUNT(chunks));

    for (int32 cz = chunk_lo.z; cz <= chunk_hi.z; ++cz)
    for (int32 cx = chunk_lo.x; cx <= chunk_hi.x; ++cx) {
        for (int32 cy = chunk_lo.y; cy <= chunk_hi.y; ++cy) {
            const int32 index = cy - chunk_lo.y;
            types[index] = VOXEL_UNKNOWN;
            chunks[index] = voxel_store_chunk_voxels(voxels, {cx, cy, cz}, &types[index]);
        }

        const int32 z_end = oms_min(hi.z, (cz << VOXEL_CHUNK_SHIFT) + CHUNK_SIZE - 1);
        const int32 x_end = oms_min(hi.x, (cx << VOXEL_CHUNK_SHIFT) + CHUNK_SIZE - 1);

        for (int32 z = oms_max(lo.z, cz << VOXEL_CHUNK_SHIFT); z <= z_end; ++z)
        for (int32 x = oms_max(lo.x, cx << VOXEL_CHUNK_SHIFT); x <= x_end; ++x) {
            const int32 top = voxel_terrain_surface_height(surface, x, z);
            int32 liquid_kind;
            const int32 liquid = voxel_terrain_surface_liquid(surface, x, z, &liquid_kind);

            // The space above the region is free if its highest voxel is free
            int32 ceiling = hi.y + 1 + height;
            bool was_solid = false;
            int32 layer = 0;

            for (int32 y = hi.y; y >= lo.y && layer < VOXEL_PATH_LAYERS; --y) {
                const int32 index = (y >> VOXEL_CHUNK_SHIFT) - chunk_lo.y;

                // Chunks that aren't in memory only have a surface
                const bool is_solid = chunks[index]
                    ? voxel_type_is_solid(chunks[index][voxel_index(
                        x & VOXEL_CHUNK_MASK, y & VOXEL_CHUNK_MASK, z & VOXEL_CHUNK_MASK
                    )])
                    : (types[index] == VOXEL_UNKNOWN ? y <= top : voxel_type_is_solid((uint32) types[index]));

                if (is_solid == was_solid) {
                    continue;
                }
                was_solid = is_solid;

                if (!is_solid) {
                    ceiling = y + 1;
                    continue;
                }

                const int32 floor = y + 1;
                if (ceiling - floor < height || floor > hi.y) {
                    continue;
                }

                // Frozen water is solid ground. The ground above the liquid (bridge) and caves far below it are dry
                const int32 depth_max = VOXEL_LIQUIDS[liquid_kind].path_depth;
                bool is_liquid = liquid && liquid_kind != VOXEL_LIQUID_NONE && liquid_kind != VOXEL_LIQUID_ICE
                    && liquid - floor > depth_max && ceiling > liquid;

                // Liquid voxels: some liquids are never crossed, the others are too deep if the voxel above the max. depth is still liquid
                for (int32 depth = 0; depth <= VOXEL_PATH_WATER_DEPTH; ++depth) {
                    const int32 above = floor + depth;
                    const int32 above_index = (above >> VOXEL_CHUNK_SHIFT) - chunk_lo.y;
                    if (above_index > chunk_hi.y - chunk_lo.y || !chunks[above_index]) {
                        continue;
                    }

                    const uint8 type = chunks[above_index][voxel_index(
                        x & VOXEL_CHUNK_MASK, above & VOXEL_CHUNK_MASK, z & VOXEL_CHUNK_MASK
                    )];
                    is_liquid |= voxel_is_liquid(type)
                        && depth >= VOXEL_LIQUIDS[voxel_liquid_kind_of_voxel(type)].path_depth;
                }

                finder->spans[jps_grid_cell(grid, x - lo.x, z - lo.z, layer)] = {
                    (int16) (floor - lo.y), (int16) (ceiling - lo.y), is_liquid ? VOXEL_PATH_FLAG_LIQUID : 0U
                };
                ++layer;
                layers = oms_max(layers, layer);
            }
        }
    }

    jps_grid_resize(grid, grid->width, grid->height, layers);
}

/**
 * Standing position close to a position: the closest floor of the column or the closest column that has one
 *
 * @param const VoxelPathfinder*    finder      Pathfinder (grid is built)
 * @param v3_int32                  cell        Column (x, y) + height (z) relative to the region
 * @param int32                     distance    Max. distance to another column
 *
 * @return v3_int32 Cell (z = layer), layer -1 = none
 */
inline
v3_int32 voxel_path_cell_find(const VoxelPathfinder* const finder, v3_int32 cell, int32 distance) NO_EXCEPT
{
    const JpsGrid* const grid = &finder->grid;
    v3_int32 best = { 0, 0, -1 };
    int32 best_height = INT32_MAX;

    for (int32 layer = 0; layer < grid->layer_count; ++layer) {
        if (!jps_grid_is_walkable(grid, cell.x, cell.y, layer)) {
            continue;
        }

        const int32 height = finder->spans[jps_grid_cell(grid, cell.x, cell.y, layer)].floor - cell.z;
        if (oms_max(height, -height) < best_height) {
            best_height = oms_max(height, -height);
            best = { cell.x, cell.y, layer };
        }
    }

    if (best.z >= 0) {
        return best;
    }

    int32 best_distance = INT32_MAX;
    for (int32 layer = 0; layer < grid->layer_count; ++layer)
    for (int32 y = oms_max(cell.y - distance, 0); y <= oms_min(cell.y + distance, grid->height - 1); ++y)
    for (int32 x = oms_max(cell.x - distance, 0); x <= oms_min(cell.x + distance, grid->width - 1); ++x) {
        if (!jps_grid_is_walkable(grid, x, y, layer)) {
            continue;
        }

        const int32 dx = x - cell.x;
        const int32 dy = y - cell.y;
        const int32 dz = finder->spans[jps_grid_cell(grid, x, y, layer)].floor - cell.z;
        if (dx * dx + dy * dy + dz * dz < best_distance) {
            best_distance = dx * dx + dy * dy + dz * dz;
            best = { x, y, layer };
        }
    }

    return best;
}

/**
 * Can an entity walk in a straight line between two cells of the same layer
 *
 * The cells next to the line have to be free as well, otherwise the entity would touch the corners of walls.
 *
 * @param const JpsGrid*    grid    Grid
 * @param v3_int32          start   Cell
 * @param v3_int32          end     Cell
 *
 * @return bool
 */
inline
bool voxel_path_line_is_free(const JpsGrid* const grid, v3_int32 start, v3_int32 end) NO_EXCEPT
{
    if (start.z != end.z) {
        return false;
    }

    const int32 step_x = (end.x > start.x) - (end.x < start.x);
    const int32 step_y = (end.y > start.y) - (end.y < start.y);
    const int32 nx = (end.x - start.x) * step_x;
    const int32 ny = (end.y - start.y) * step_y;

    // Only grid moves (straight or diagonal) never leave the center of the cells
    const bool is_grid_line = !nx || !ny || nx == ny;
    const uint8 sides = (1 << JPS_DIRECTION_RIGHT) | (1 << JPS_DIRECTION_LEFT) | (1 << JPS_DIRECTION_DOWN) | (1 << JPS_DIRECTION_UP);

    int32 x = start.x;
    int32 y = start.y;
    int32 ix = 0;
    int32 iy = 0;
    while (true) {
        const uint8 links = grid->links[jps_grid_cell(grid, x, y, start.z)];
        if (!is_grid_line && (links & sides) != sides) {
            return false;
        }

        if (ix == nx && iy == ny) {
            return true;
        }

        // Which border of the cell is crossed first: 0 = the corner
        const int32 decision = (1 + 2 * ix) * ny - (1 + 2 * iy) * nx;
        const int32 dx = decision <= 0 ? step_x : 0;
        const int32 dy = decision >= 0 ? step_y : 0;
        if (!((links >> jps_direction(dx, dy)) & 1)) {
            return false;
        }

        x += dx;
        y += dy;
        ix += dx != 0;
        iy += dy != 0;
    }
}

/**
 * Searches a path in the grid + removes the waypoints that aren't necessary
 *
 * @param VoxelPathfinder*  finder      Pathfinder (grid is built)
 * @param v3_int32          start       Cell (z = layer)
 * @param v3_int32          goal        Cell (z = layer)
 * @param v3_int32*         waypoints   Output: cells after the start (z = layer)
 * @param int32             capacity    Max. number of waypoints
 *
 * @return int32 Number of waypoints, can be larger than the capacity (only the first ones are written)
 */
inline
int32 voxel_path_solve(
    VoxelPathfinder* const __restrict finder,
    v3_int32 start, v3_int32 goal,
    v3_int32* const __restrict waypoints, int32 capacity
) NO_EXCEPT
{
    const JpsGrid* const grid = &finder->grid;
    const int32 point_count = jps_find_path(
        &finder->search,
        grid,
        start,
        goal,
        finder->points,
        VOXEL_PATH_POINTS_MAX,
        true
    );
    if (point_count < 2 || point_count > VOXEL_PATH_POINTS_MAX) {
        return 0;
    }

    // Two jump points can have a corner between them (diagonal first)
    int32 corner_count = 0;
    finder->corners[corner_count++] = finder->points[0];
    for (int32 i = 1; i < point_count; ++i) {
        const v3_int32 a = finder->points[i - 1];
        const v3_int32 b = finder->points[i];
        const int32 dx = b.x - a.x;
        const int32 dy = b.y - a.y;
        const int32 diagonal = oms_min(oms_max(dx, -dx), oms_max(dy, -dy));
        if (a.z == b.z && diagonal && oms_max(dx, -dx) != oms_max(dy, -dy)) {
            finder->corners[corner_count++] = {
                a.x + (dx > 0 ? diagonal : -diagonal),
                a.y + (dy > 0 ? diagonal : -diagonal),
                a.z
            };
        }

        finder->corners[corner_count++] = b;
    }

    int32 count = 0;
    int32 current = 0;
    while (current < corner_count - 1) {
        int32 next = current + 1;
        while (next + 1 < corner_count
            && voxel_path_line_is_free(grid, finder->corners[current], finder->corners[next + 1])
        ) {
            ++next;
        }

        if (count < capacity) {
            waypoints[count] = finder->corners[next];
        }
        ++count;
        current = next;
    }

    return count;
}

/**
 * Searches a path between two voxels of the map
 *
 * @param VoxelPathfinder* finder      Pathfinder
 * @param VoxelStore*        voxels         Voxels of the map
 * @param const VoxelTerrainSurface*        surface         Surface of the map window
 * @param v3_int32          start       Voxel of the feet of the entity
 * @param v3_int32          target      Voxel above the ground
 * @param int32             height      Height of the entity [voxels]
 * @param v3_int32*         waypoints   Output: voxels, VOXEL_PATH_WAYPOINTS entries
 * @param int32*            count       Output: number of waypoints
 *
 * @return VoxelPathResult
 */
inline
VoxelPathResult voxel_path_find(
    VoxelPathfinder* const __restrict finder,
    VoxelStore* const __restrict voxels, const VoxelTerrainSurface* const __restrict surface,
    v3_int32 start, v3_int32 target, int32 height,
    v3_int32* const __restrict waypoints, int32* const __restrict count
) NO_EXCEPT
{
    JpsMoveProfile profile = {};
    profile.height = (int16) height;
    profile.step = VOXEL_PATH_STEP;
    profile.jump_up = VOXEL_PATH_JUMP;
    profile.drop_down = VOXEL_PATH_DROP;
    profile.jump_cost = VOXEL_PATH_JUMP_COST;
    profile.drop_cost = VOXEL_PATH_DROP_COST;
    profile.blocked_flags = VOXEL_PATH_FLAG_LIQUID;

    const v3_int32 distance = { target.x - start.x, target.y - start.y, target.z - start.z };
    const int32 distance_max = oms_max(oms_max(distance.x, -distance.x), oms_max(distance.z, -distance.z));
    const bool is_far = distance_max + 2 * VOXEL_PATH_REGION_MARGIN + 1 > VOXEL_PATH_REGION_MAX;

    // Far targets: the entity is VOXEL_PATH_REGION_MARGIN voxels away from the border behind it
    const int32 half = VOXEL_PATH_REGION_MAX / 2;
    const int32 shift_max = half - VOXEL_PATH_REGION_MARGIN;
    const v3_int32 center = {
        start.x + oms_clamp(distance.x / 2, -shift_max, shift_max), 0,
        start.z + oms_clamp(distance.z / 2, -shift_max, shift_max)
    };

    const int32 target_y = start.y + oms_clamp(distance.y, -VOXEL_PATH_TARGET_HEIGHT, VOXEL_PATH_TARGET_HEIGHT);
    const int32 size_y = oms_max(start.y, target_y) - oms_min(start.y, target_y) + 2 * VOXEL_PATH_REGION_HEIGHT;
    finder->origin.y = oms_min(start.y, target_y) - VOXEL_PATH_REGION_HEIGHT;

    *count = 0;
    for (int32 attempt = is_far ? 1 : 0; attempt < 2; ++attempt) {
        int32 size_x = VOXEL_PATH_REGION_MAX;
        int32 size_z = VOXEL_PATH_REGION_MAX;
        finder->origin.x = center.x - half;
        finder->origin.z = center.z - half;
        if (!attempt) {
            size_x = oms_max(distance.x, -distance.x) + 2 * VOXEL_PATH_REGION_MARGIN + 1;
            size_z = oms_max(distance.z, -distance.z) + 2 * VOXEL_PATH_REGION_MARGIN + 1;
            finder->origin.x = oms_min(start.x, target.x) - VOXEL_PATH_REGION_MARGIN;
            finder->origin.z = oms_min(start.z, target.z) - VOXEL_PATH_REGION_MARGIN;
        }

        jps_grid_resize(&finder->grid, size_x, size_z, VOXEL_PATH_LAYERS);
        voxel_path_spans_read(finder, voxels, surface, size_y, height);

        // Missing special edges (extremely rough terrain) only make the path longer
        jps_heightfield_build(&finder->grid, finder->spans, &profile);

        // The grid is horizontal: y of the grid = z of the map
        const v3_int32 origin = finder->origin;
        const v3_int32 target_local = {
            oms_clamp(target.x - origin.x, (int32) 0, size_x - 1),
            oms_clamp(target.z - origin.z, (int32) 0, size_z - 1),
            target_y - origin.y
        };
        const v3_int32 start_cell = voxel_path_cell_find(
            finder, { start.x - origin.x, start.z - origin.z, start.y - origin.y }, VOXEL_PATH_START_DISTANCE
        );
        const v3_int32 goal_cell = voxel_path_cell_find(finder, target_local, VOXEL_PATH_REGION_MAX);
        if (start_cell.z < 0 || goal_cell.z < 0) {
            continue;
        }

        const int32 waypoint_count = voxel_path_solve(finder, start_cell, goal_cell, waypoints, VOXEL_PATH_WAYPOINTS);
        const bool is_reached = finder->search.goal_reached;
        if (!is_reached && attempt == 0) {
            continue;
        }

        *count = oms_min(waypoint_count, VOXEL_PATH_WAYPOINTS);
        for (int32 i = 0; i < *count; ++i) {
            const int32 floor = finder->spans[jps_grid_cell(
                &finder->grid,
                waypoints[i].x,
                waypoints[i].y,
                waypoints[i].z
            )].floor;
            waypoints[i] = { waypoints[i].x + origin.x, floor + origin.y, waypoints[i].y + origin.z };
        }

        // More jump points than expected
        if (!waypoint_count
            && (start_cell.x != goal_cell.x || start_cell.y != goal_cell.y || start_cell.z != goal_cell.z)
        ) {
            return VOXEL_PATH_CLOSEST;
        }

        if (is_reached && waypoint_count > VOXEL_PATH_WAYPOINTS) {
            return VOXEL_PATH_CONTINUE;
        }

        if (!is_far) {
            return is_reached && goal_cell.x == target_local.x && goal_cell.y == target_local.y
                ? VOXEL_PATH_REACHED
                : VOXEL_PATH_CLOSEST;
        }

        if (!*count) {
            return VOXEL_PATH_CLOSEST;
        }

        const v3_int32 end = waypoints[*count - 1];
        const f32 left_x = (f32) (target.x - end.x);
        const f32 left_z = (f32) (target.z - end.z);
        const f32 left = sqrtf(left_x * left_x + left_z * left_z);
        const f32 before = sqrtf((f32) distance.x * (f32) distance.x + (f32) distance.z * (f32) distance.z);

        return left + (f32) VOXEL_PATH_PROGRESS_MIN <= before ? VOXEL_PATH_CONTINUE : VOXEL_PATH_CLOSEST;
    }

    return VOXEL_PATH_CLOSEST;
}

/**
 * Requests a path (update thread, only without another request)
 *
 * @param VoxelPathfinder*  finder  Pathfinder
 * @param v3_int32          start   Voxel of the feet of the entity
 * @param v3_int32          target  Voxel above the ground
 * @param v3_int32          home    Voxel of the spawn point
 * @param int32             height  Height of the entity [voxels]
 *
 * @return uint32 Number of the request
 */
inline
uint32 voxel_path_request(
    VoxelPathfinder* const finder,
    v3_int32 start,
    v3_int32 target,
    v3_int32 home,
    int32 height
) NO_EXCEPT
{
    ASSERT_TRUE(finder->request_state.load() == VOXEL_PATH_REQUEST_NONE);

    VoxelPathRequest* const request = &finder->request;
    request->id += request->id == UINT32_MAX ? 2 : 1;
    request->start = start;
    request->target = target;
    request->home = home;
    request->height = height;
    finder->request_state.store(VOXEL_PATH_REQUEST_WAITING, memory_order_release);

    return request->id;
}

/**
 * Executes the waiting request (job, the voxels + surface must not change during the call)
 *
 * @param VoxelPathfinder* finder  Pathfinder
 * @param VoxelStore*        voxels     Voxels of the map
 * @param const VoxelTerrainSurface*        surface     Surface of the map window
 *
 * @return void
 */
inline
void voxel_path_request_run(
    VoxelPathfinder* const __restrict finder,
    VoxelStore* const __restrict voxels, const VoxelTerrainSurface* const __restrict surface
) NO_EXCEPT
{
    VoxelPathRequest* const request = &finder->request;
    request->version = voxels->version;
    request->result = voxel_path_find(
        finder, voxels, surface, request->start, request->target, request->height, request->waypoints, &request->count
    );

    for (int32 i = 0; i < request->count; ++i) {
        request->waypoints[i].x -= request->home.x;
        request->waypoints[i].y -= request->home.y;
        request->waypoints[i].z -= request->home.z;
    }

    finder->request_state.store(VOXEL_PATH_REQUEST_DONE, memory_order_release);
}

/**
 * Drops the request (update thread, only while no path job runs), e.g. because the coordinates of the map changed
 *
 * @param VoxelPathfinder* finder Pathfinder
 *
 * @return void
 */
inline
void voxel_path_request_cancel(VoxelPathfinder* const finder) NO_EXCEPT
{
    finder->request_state.store(VOXEL_PATH_REQUEST_NONE);
}

#endif
