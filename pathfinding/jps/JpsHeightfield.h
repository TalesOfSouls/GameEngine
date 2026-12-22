/**
 * Builds a jump point search grid from a layered heightfield + movement profile (voxel terrain)
 *
 * The application extracts the standing positions of a region from its world (e.g. voxel chunks) as spans:
 *      span = a position a monster could stand on: floor height (first free voxel above solid ground) and
 *             ceiling height (first solid voxel above the floor) + application defined surface flags (water, lava, ...)
 *      A column (x, y) can have several spans (cave below a hill, bridge above a valley), one per layer.
 *      Which span goes into which layer is up to the application (e.g. n-th span from the top), the search stays
 *      correct with any assignment: moves between layers are special edges. Fewer layer changes along walkable
 *      terrain = fewer stop cells = faster searches.
 *
 * The movement profile decides what a monster type can do (one grid per profile, shared by all monsters using it):
 *      height          Headroom the monster needs
 *      step            Height difference it can walk up AND down -> regular grid move (symmetric)
 *      jump_up         Max. height it can climb with a jump (> step)     -> directed special edge (jump_cost)
 *      drop_down       Max. height it can drop down (> step)             -> directed special edge (drop_cost)
 *      blocked_flags   Spans with any of these flags can't be entered (e.g. water for monsters that can't swim)
 *
 *      Burrowing monsters (height differences don't matter): step = JPS_HEIGHT_ANY, spans = their own surface.
 *      Flying monsters need a 3D search (not covered here).
 *
 * Moves:
 *      Straight grid move      |height difference| <= step and enough headroom in both columns
 *      Diagonal grid move      Both straight cells walkable + linked to start and target (no corner cutting)
 *      Layer change            Neighbor column, other layer, |height difference| <= step -> special edge, cost 1
 *      Jump up / drop down     Neighbor column (straight only), any layer -> special edge
 *
 * Diagonal layer changes / jumps / drops are not generated (the path takes 2 straight moves instead).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PATHFINDING_JPS_HEIGHTFIELD_H
#define COMS_PATHFINDING_JPS_HEIGHTFIELD_H

#include "../../stdlib/Stdlib.h"
#include "JpsGrid.h"

// JpsSpan::floor of an empty cell (no standing position in this layer)
#define JPS_SPAN_EMPTY INT16_MIN

// JpsMoveProfile::step of monsters that ignore height differences
#define JPS_HEIGHT_ANY INT16_MAX

struct JpsSpan {
    // Height of the standing position, JPS_SPAN_EMPTY = no span
    int16 floor;

    // First blocked height above the floor (headroom = ceiling - floor)
    int16 ceiling;

    // Application defined surface flags, a monster can't enter the span if one of them is in its JpsMoveProfile::blocked_flags
    uint32 flags;
};

struct JpsMoveProfile {
    // Headroom needed
    int16 height;

    // Height difference that can be walked up and down
    int16 step;

    // Max. height difference that can be climbed with a jump (<= step = no jumping)
    int16 jump_up;

    // Max. height difference that can be dropped (<= step = no dropping)
    int16 drop_down;

    // Cost of a jump/drop (>= 1, a walking step costs 1)
    f32 jump_cost;
    f32 drop_cost;

    // Spans with any of these flags can't be entered
    uint32 blocked_flags;
};

FORCE_INLINE
bool jps_span_is_walkable(const JpsSpan* const span, const JpsMoveProfile* const profile) NO_EXCEPT
{
    return span->floor != JPS_SPAN_EMPTY
        && !(span->flags & profile->blocked_flags)
        && (int32) span->ceiling - (int32) span->floor >= profile->height;
}

/**
 * Walking from a to b (no jump/drop): small height difference + headroom for the whole move
 */
FORCE_INLINE
bool jps_span_walk(const JpsSpan* const a, const JpsSpan* const b, const JpsMoveProfile* const profile) NO_EXCEPT
{
    const int32 dh = (int32) b->floor - (int32) a->floor;

    return oms_max(dh, -dh) <= profile->step
        && oms_max((int32) a->floor, (int32) b->floor) + profile->height <= oms_min((int32) a->ceiling, (int32) b->ceiling);
}

/**
 * Builds the grid (clear + walkability + links + special edges + finalize)
 *
 * @param JpsGrid*              grid        Grid (jps_grid_init() with the dimension of the spans)
 * @param const JpsSpan*        spans       [layer][y][x] (same index as the grid cells)
 * @param const JpsMoveProfile* profile     Movement profile
 *
 * @return bool false = not enough edge capacity (the grid is usable but misses edges)
 */
inline
bool jps_heightfield_build(
    JpsGrid* const __restrict grid,
    const JpsSpan* const __restrict spans,
    const JpsMoveProfile* const __restrict profile
) NO_EXCEPT
{
    ASSERT_TRUE(profile->jump_cost >= 1.0f && profile->drop_cost >= 1.0f);

    jps_grid_clear(grid);

    const int32 width = grid->width;
    const int32 height = grid->height;

    // Walkability
    for (int32 layer = 0; layer < grid->layer_count; ++layer) {
        for (int32 y = 0; y < height; ++y) {
            for (int32 x = 0; x < width; ++x) {
                jps_grid_walkable_set(grid, x, y, layer, jps_span_is_walkable(&spans[jps_grid_cell(grid, x, y, layer)], profile));
            }
        }
    }

    // Straight links (symmetric)
    for (int32 layer = 0; layer < grid->layer_count; ++layer) {
        for (int32 y = 0; y < height; ++y) {
            for (int32 x = 0; x < width; ++x) {
                if (!jps_grid_is_walkable(grid, x, y, layer)) {
                    continue;
                }

                const int32 cell = jps_grid_cell(grid, x, y, layer);
                uint8 links = 0;

                for (int32 d = 0; d < JPS_DIRECTION_RIGHT_DOWN; ++d) {
                    const int32 nx = x + JPS_DIRECTION_X[d];
                    const int32 ny = y + JPS_DIRECTION_Y[d];

                    if (jps_grid_is_walkable(grid, nx, ny, layer)
                        && jps_span_walk(&spans[cell], &spans[jps_grid_cell(grid, nx, ny, layer)], profile)
                    ) {
                        links |= (uint8) (1 << d);
                    }
                }

                grid->links[cell] = links;
            }
        }
    }

    // Diagonal links: both straight cells linked to the start and the target (no corner cutting)
    for (int32 layer = 0; layer < grid->layer_count; ++layer) {
        for (int32 y = 0; y < height; ++y) {
            for (int32 x = 0; x < width; ++x) {
                if (!jps_grid_is_walkable(grid, x, y, layer)) {
                    continue;
                }

                const int32 cell = jps_grid_cell(grid, x, y, layer);
                const uint8 straight = grid->links[cell];
                uint8 links = straight;

                for (int32 d = JPS_DIRECTION_RIGHT_DOWN; d < JPS_DIRECTION_COUNT; ++d) {
                    const int32 dx = JPS_DIRECTION_X[d];
                    const int32 dy = JPS_DIRECTION_Y[d];
                    const int32 d_x = dx > 0 ? JPS_DIRECTION_RIGHT : JPS_DIRECTION_LEFT;
                    const int32 d_y = dy > 0 ? JPS_DIRECTION_DOWN : JPS_DIRECTION_UP;

                    // start -> (x + dx, y) -> target and start -> (x, y + dy) -> target
                    if (!((straight >> d_x) & 1) || !((straight >> d_y) & 1)
                        || !((grid->links[jps_grid_cell(grid, x + dx, y, layer)] >> d_y) & 1)
                        || !((grid->links[jps_grid_cell(grid, x, y + dy, layer)] >> d_x) & 1)
                        || !jps_span_walk(&spans[cell], &spans[jps_grid_cell(grid, x + dx, y + dy, layer)], profile)
                    ) {
                        continue;
                    }

                    links |= (uint8) (1 << d);
                }

                grid->links[cell] = links;
            }
        }
    }

    // Special edges: layer changes, jumps, drops (straight neighbors only)
    bool complete = true;
    for (int32 layer = 0; layer < grid->layer_count; ++layer) {
        for (int32 y = 0; y < height; ++y) {
            for (int32 x = 0; x < width; ++x) {
                if (!jps_grid_is_walkable(grid, x, y, layer)) {
                    continue;
                }

                const int32 cell = jps_grid_cell(grid, x, y, layer);
                const JpsSpan* const a = &spans[cell];

                for (int32 d = 0; d < JPS_DIRECTION_RIGHT_DOWN; ++d) {
                    const int32 nx = x + JPS_DIRECTION_X[d];
                    const int32 ny = y + JPS_DIRECTION_Y[d];

                    if (((uint32) nx >= (uint32) width) | ((uint32) ny >= (uint32) height)) {
                        continue;
                    }

                    for (int32 target_layer = 0; target_layer < grid->layer_count; ++target_layer) {
                        if (!jps_grid_is_walkable(grid, nx, ny, target_layer)
                            || (target_layer == layer && ((grid->links[cell] >> d) & 1))
                        ) {
                            continue;
                        }

                        const int32 target = jps_grid_cell(grid, nx, ny, target_layer);
                        const JpsSpan* const b = &spans[target];
                        const int32 dh = (int32) b->floor - (int32) a->floor;

                        f32 cost = 0.0f;
                        if (oms_max(dh, -dh) <= profile->step) {
                            // Walk into another layer (same layer + not linked = not enough headroom)
                            if (target_layer != layer && jps_span_walk(a, b, profile)) {
                                cost = 1.0f;
                            }
                        } else if (dh > 0) {
                            // Jump up: headroom for the raised monster in both columns
                            if (dh <= profile->jump_up
                                && (int32) b->floor + profile->height <= oms_min((int32) a->ceiling, (int32) b->ceiling)
                            ) {
                                cost = profile->jump_cost;
                            }
                        } else {
                            // Drop down: the monster moves over b at its old height and falls down
                            if (-dh <= profile->drop_down && (int32) a->floor + profile->height <= (int32) b->ceiling) {
                                cost = profile->drop_cost;
                            }
                        }

                        if (cost > 0.0f && !jps_grid_edge_add(grid, cell, target, cost)) {
                            complete = false;
                        }
                    }
                }
            }
        }
    }

    jps_grid_finalize(grid);

    return complete;
}

#endif
