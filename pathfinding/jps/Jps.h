/**
 * Jump point search (JPS) on layered grids with directed special edges
 *
 * A* on a uniform cost grid (8 neighbors, straight 1, diagonal sqrt(2), no corner cutting), but instead of adding every
 * neighbor to the open list the search "jumps" along straight and diagonal lines and only adds the cells where the
 * optimal path may turn. The result is optimal (same cost as A*), the open list only contains a few cells.
 *
 * Online improvements of Harabor & Grastien 2014 ("Improving Jump Point Search"):
 *      Block based jumping     Straight jumps test 64 cells at once with bit operations on the walkability bits
 *                              (row major + column major copy of the grid, @see JpsGrid.h).
 *                              Diagonal jumps are still cell by cell (but every straight scan from them is block based).
 *      Pruned intermediates    Diagonal jumps don't stop at intermediate turning points (cells without forced
 *                              neighbors from where a straight jump point is reachable). The straight jump points are
 *                              generated directly as successors of the node the diagonal jump started from.
 *                              The cells in between are reconstructed diagonal first (@see jps_path_expand).
 *      Not used: JPS+ (pre-computed jump distances), it requires a static map + pre-computation per map.
 *
 * Extensions for 3D worlds with monster specific movement (@see JpsGrid.h, JpsHeightfield.h):
 *      Layers, directed special edges (drop down, jump up, layer changes, ...) and links that differ from the
 *      walkability rule (height differences). Cells around such irregularities are stop cells: jumps stop there and the
 *      cells are expanded without pruning (all links + edges), like A* does. A node reached through a special edge is
 *      expanded without pruning as well (no grid direction). The search stays optimal, irregular areas are just slower.
 *      The heuristic is the 2D octile distance (the layer is ignored), special edges must cost >= their 2D distance.
 *
 * Large worlds:
 *      The search never touches the world itself, only a grid built for a region + movement profile.
 *      For long distances search in a region around the monster: if the goal is outside of the region, clamp it to
 *      the walkable border cell closest to it, the monster follows the path and searches again from the next region.
 *      If the goal is unreachable (or the search hits max_expansions) allow_partial returns the path to the generated
 *      node closest to the goal. Only jump points are generated, so that node is "close", not the closest cell.
 *
 * Memory:
 *      Provided by the caller (jps_memory_size() + jps_init()), one node per grid cell.
 *      The nodes are not reset between searches (generation counter) -> a search only touches the cells it visits.
 *      One JpsSearch per thread, the grid can be shared (read only).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PATHFINDING_JPS_H
#define COMS_PATHFINDING_JPS_H

#include "../../stdlib/Stdlib.h"
#include "../../memory/BufferMemory.cpp"

#include "JpsGrid.h"
#include "JpsNode.h"

// Entry of the open list (binary min heap ordered by f = g + h)
struct JpsOpenEntry {
    f32 f;
    int32 node;
};

struct JpsSearch {
    // One node per grid cell (index = cell index of the grid)
    JpsNode* nodes;
    int32 node_capacity;

    // Every node is at most once in the open list (decrease key instead of duplicates)
    // -> the capacity is the node capacity
    JpsOpenEntry* open;
    int32 open_count;

    // Incremented by every search, a node belongs to the current search if its generation matches
    uint16 generation;

    // Settings (set by the caller after jps_init())
    // Max. expanded nodes per search, 0 = unlimited
    int32 max_expansions;

    // Result of the last search
    int32 expanded;
    f32 cost;
    bool goal_reached;

    // Node closest to the goal (partial path)
    int32 best_node;
    f32 best_h;

    // Current search
    const JpsGrid* grid;
    v3_int32 goal;
};

/**
 * Memory needed by jps_init()
 *
 * @param int32 node_capacity   Max. cells of a grid (width * height * layer_count)
 *
 * @return size_t
 */
CONSTEXPR inline
size_t jps_memory_size(int32 node_capacity) NO_EXCEPT
{
    return sizeof(JpsNode) * node_capacity + ASSUMED_CACHE_LINE_SIZE
        + sizeof(JpsOpenEntry) * node_capacity + ASSUMED_CACHE_LINE_SIZE;
}

/**
 * Initializes the search with caller provided memory (jps_memory_size())
 *
 * @param JpsSearch*    search          Search
 * @param BufferMemory* buf             Memory
 * @param int32         node_capacity   Max. cells of a grid (width * height * layer_count)
 *
 * @return void
 */
inline
void jps_init(JpsSearch* const search, BufferMemory* const buf, int32 node_capacity) NO_EXCEPT
{
    ASSERT_TRUE(node_capacity > 0);

    memset(search, 0, sizeof(*search));
    search->nodes = (JpsNode *) memory_get(buf, sizeof(JpsNode) * node_capacity, ASSUMED_CACHE_LINE_SIZE);
    search->open = (JpsOpenEntry *) memory_get(buf, sizeof(JpsOpenEntry) * node_capacity, ASSUMED_CACHE_LINE_SIZE);
    search->node_capacity = node_capacity;

    // generation 0 = never visited (the first search uses 1)
    memset(search->nodes, 0, sizeof(JpsNode) * node_capacity);
}

/**
 * Octile distance (straight cost 1, diagonal cost sqrt(2))
 *
 * Exact cost of a jump (straight/diagonal line or diagonal first) and admissible heuristic.
 *
 * @param int32 dx  Distance x
 * @param int32 dy  Distance y
 *
 * @return f32
 */
FORCE_INLINE
f32 jps_octile(int32 dx, int32 dy) NO_EXCEPT
{
    dx = oms_max(dx, -dx);
    dy = oms_max(dy, -dy);

    return (f32) oms_max(dx, dy) + (SQRT_2F - 1.0f) * (f32) oms_min(dx, dy);
}

// Open list (binary min heap, JpsNode::heap_index = position of the node in the heap)
////////////////////////////////////////

static FORCE_INLINE
void jps_open_set(JpsSearch* const search, int32 index, JpsOpenEntry entry) NO_EXCEPT
{
    search->open[index] = entry;
    search->nodes[entry.node].heap_index = index;
}

static inline
void jps_open_up(JpsSearch* const search, int32 index) NO_EXCEPT
{
    const JpsOpenEntry entry = search->open[index];

    while (index > 0) {
        const int32 parent = (index - 1) >> 1;
        if (search->open[parent].f <= entry.f) {
            break;
        }

        jps_open_set(search, index, search->open[parent]);
        index = parent;
    }

    jps_open_set(search, index, entry);
}

static inline
void jps_open_down(JpsSearch* const search, int32 index) NO_EXCEPT
{
    const JpsOpenEntry entry = search->open[index];
    const int32 count = search->open_count;

    while (true) {
        int32 child = index * 2 + 1;
        if (child >= count) {
            break;
        }

        // The smaller child
        child += (child + 1 < count) & (search->open[child + 1].f < search->open[child].f);
        if (entry.f <= search->open[child].f) {
            break;
        }

        jps_open_set(search, index, search->open[child]);
        index = child;
    }

    jps_open_set(search, index, entry);
}

/**
 * Removes the node with the smallest f from the open list, the node is marked as closed
 *
 * @return int32 Node index
 */
static inline
int32 jps_open_pop(JpsSearch* const search) NO_EXCEPT
{
    const int32 node = search->open[0].node;
    search->nodes[node].heap_index = JPS_NODE_CLOSED;

    if (--search->open_count > 0) {
        search->open[0] = search->open[search->open_count];
        jps_open_down(search, 0);
    }

    return node;
}

/**
 * Adds a node to the open list or lowers its cost
 *
 * @param JpsSearch*    search      Search
 * @param int32         cell        Cell index
 * @param int32         x           Cell x
 * @param int32         y           Cell y
 * @param f32           g           Cost from the start
 * @param int32         parent      Node the cell was generated from
 * @param uint8         direction   Last grid move into the cell (JpsDirection)
 *
 * @return void
 */
static inline
void jps_relax(JpsSearch* const search, int32 cell, int32 x, int32 y, f32 g, int32 parent, uint8 direction) NO_EXCEPT
{
    JpsNode* const node = &search->nodes[cell];
    const bool visited = node->generation == search->generation;

    // Closed nodes can't get cheaper (consistent heuristic)
    if (visited && (node->heap_index == JPS_NODE_CLOSED || g >= node->g)) {
        return;
    }

    node->g = g;
    node->parent = parent;
    node->direction = direction;

    const f32 h = jps_octile(search->goal.x - x, search->goal.y - y);
    if (visited) {
        search->open[node->heap_index].f = g + h;
        jps_open_up(search, node->heap_index);
    } else {
        ASSERT_TRUE(search->open_count < search->node_capacity);

        node->generation = search->generation;
        const int32 index = search->open_count++;
        search->open[index] = { g + h, cell };
        jps_open_up(search, index);
    }

    // Closest node to the goal (partial path), ties -> cheaper node
    if (h < search->best_h || (h == search->best_h && g < search->nodes[search->best_node].g)) {
        search->best_h = h;
        search->best_node = cell;
    }
}

// Jumps
////////////////////////////////////////

/**
 * Block based straight jump along a padded bit line (row or column)
 *
 * Stops at the first cell that is
 *      blocked                         -> dead end
 *      a stop cell or the goal         -> jump point
 *      next to a forced neighbor       -> jump point
 *          (a cell of a side line is free while the cell behind it is blocked: the optimal path may turn here)
 *
 * The window overlaps by 1 bit because the forced neighbor test of a cell needs the cell behind it.
 *
 * @param const uint64* line        Walkability of the line
 * @param const uint64* side_a      Walkability of the line on one side
 * @param const uint64* side_b      Walkability of the line on the other side
 * @param const uint64* stop        Stop cells of the line
 * @param int32         pos         Bit position of the cell the jump starts from (not tested)
 * @param int32         step        1 or -1
 * @param int32         goal_pos    Bit position of the goal on this line, -1 = not on this line
 *
 * @return int32 Bit position of the jump point, -1 = dead end
 */
static inline
int32 jps_scan(
    const uint64* const __restrict line,
    const uint64* const __restrict side_a,
    const uint64* const __restrict side_b,
    const uint64* const __restrict stop,
    int32 pos, int32 step, int32 goal_pos
) NO_EXCEPT
{
    if (step > 0) {
        // Bit 0 = pos, bits 1 ... 63 are tested
        while (true) {
            const uint64 blocked = ~jps_bits_read(line, pos);
            const uint64 blocked_a = ~jps_bits_read(side_a, pos);
            const uint64 blocked_b = ~jps_bits_read(side_b, pos);

            // forced: blocked[i - 1] && !blocked[i]
            uint64 stops = ((blocked_a << 1) & ~blocked_a)
                | ((blocked_b << 1) & ~blocked_b)
                | blocked
                | jps_bits_read(stop, pos);

            // Unsigned range check (goal_bit >= 1 && goal_bit <= 63)
            const int32 goal_bit = goal_pos - pos;
            stops |= (uint64) ((uint32) (goal_bit - 1) < 63) << (goal_bit & 63);
            stops &= ~1ULL;

            if (stops) {
                const int32 bit = compiler_find_first_bit_r2l(stops);

                return ((blocked >> bit) & 1) ? -1 : pos + bit;
            }

            pos += 63;
        }
    }

    // Bit 63 = pos, bits 62 ... 0 are tested
    while (true) {
        const int32 start = pos - 63;
        const uint64 blocked = ~jps_bits_read(line, start);
        const uint64 blocked_a = ~jps_bits_read(side_a, start);
        const uint64 blocked_b = ~jps_bits_read(side_b, start);

        // forced: blocked[i + 1] && !blocked[i]
        uint64 stops = ((blocked_a >> 1) & ~blocked_a)
            | ((blocked_b >> 1) & ~blocked_b)
            | blocked
            | jps_bits_read(stop, start);

        // Unsigned range check (goal_bit >= 0 && goal_bit <= 62)
        const int32 goal_bit = goal_pos - start;
        stops |= (uint64) ((uint32) goal_bit < 63) << (goal_bit & 63);
        stops &= ~(1ULL << 63);

        if (stops) {
            const int32 bit = compiler_find_first_bit_l2r(stops);

            return ((blocked >> bit) & 1) ? -1 : start + bit;
        }

        pos -= 63;
    }
}

/**
 * Straight jump from (x, y) in direction d, generates the jump point (if any)
 *
 * The first move must already be validated (link of the node or plain rule).
 *
 * @param JpsSearch*    search  Search
 * @param int32         x       Cell the jump starts from
 * @param int32         y       Cell the jump starts from
 * @param int32         layer   Layer
 * @param int32         d       Straight direction
 * @param int32         parent  Node the jump belongs to
 * @param f32           g       Cost of (x, y)
 *
 * @return void
 */
static inline
void jps_jump_straight(JpsSearch* const search, int32 x, int32 y, int32 layer, int32 d, int32 parent, f32 g) NO_EXCEPT
{
    const JpsGrid* const grid = search->grid;
    const int32 dx = JPS_DIRECTION_X[d];
    const int32 dy = JPS_DIRECTION_Y[d];
    const bool goal_layer = search->goal.z == layer;

    if (dx) {
        const int32 jump = jps_scan(
            jps_grid_row(grid, grid->walkable_rows, y, layer),
            jps_grid_row(grid, grid->walkable_rows, y - 1, layer),
            jps_grid_row(grid, grid->walkable_rows, y + 1, layer),
            jps_grid_row(grid, grid->stop_rows, y, layer),
            x + 64, dx,
            goal_layer && search->goal.y == y ? search->goal.x + 64 : -1
        );

        if (jump >= 0) {
            const int32 jx = jump - 64;
            jps_relax(search, jps_grid_cell(grid, jx, y, layer), jx, y, g + (f32) ((jx - x) * dx), parent, (uint8) d);
        }
    } else {
        const int32 jump = jps_scan(
            jps_grid_col(grid, grid->walkable_cols, x, layer),
            jps_grid_col(grid, grid->walkable_cols, x - 1, layer),
            jps_grid_col(grid, grid->walkable_cols, x + 1, layer),
            jps_grid_col(grid, grid->stop_cols, x, layer),
            y + 64, dy,
            goal_layer && search->goal.x == x ? search->goal.y + 64 : -1
        );

        if (jump >= 0) {
            const int32 jy = jump - 64;
            jps_relax(search, jps_grid_cell(grid, x, jy, layer), x, jy, g + (f32) ((jy - y) * dy), parent, (uint8) d);
        }
    }
}

/**
 * Diagonal jump from (x, y) in direction d (pruned intermediate jump points)
 *
 * Every diagonal cell scans both straight directions, found jump points are generated directly as successors of
 * the node (instead of the diagonal cell). The diagonal stops at blocked cells, stop cells and the goal.
 * No corner cutting -> diagonal cells never have forced neighbors.
 *
 * The first move must already be validated (link of the node or plain rule).
 *
 * @param JpsSearch*    search  Search
 * @param int32         x       Node
 * @param int32         y       Node
 * @param int32         layer   Layer
 * @param int32         d       Diagonal direction
 * @param int32         parent  Node index
 * @param f32           g       Cost of the node
 *
 * @return void
 */
static inline
void jps_jump_diagonal(JpsSearch* const search, int32 x, int32 y, int32 layer, int32 d, int32 parent, f32 g) NO_EXCEPT
{
    const JpsGrid* const grid = search->grid;
    const int32 dx = JPS_DIRECTION_X[d];
    const int32 dy = JPS_DIRECTION_Y[d];
    const int32 d_x = dx > 0 ? JPS_DIRECTION_RIGHT : JPS_DIRECTION_LEFT;
    const int32 d_y = dy > 0 ? JPS_DIRECTION_DOWN : JPS_DIRECTION_UP;

    int32 cx = x + dx;
    int32 cy = y + dy;
    f32 cg = g + SQRT_2F;

    while (true) {
        if (jps_grid_stop(grid, cx, cy, layer)
            || ((cx == search->goal.x) & (cy == search->goal.y) & (layer == search->goal.z))
        ) {
            jps_relax(search, jps_grid_cell(grid, cx, cy, layer), cx, cy, cg, parent, (uint8) d);

            return;
        }

        // (cx, cy) is a regular cell -> the plain grid rule is valid for all its moves
        if (jps_grid_is_walkable(grid, cx + dx, cy, layer)) {
            jps_jump_straight(search, cx, cy, layer, d_x, parent, cg);
        }

        if (jps_grid_is_walkable(grid, cx, cy + dy, layer)) {
            jps_jump_straight(search, cx, cy, layer, d_y, parent, cg);
        }

        if (!jps_grid_move_plain(grid, cx, cy, layer, d)) {
            return;
        }

        cx += dx;
        cy += dy;
        cg += SQRT_2F;
    }
}

static FORCE_INLINE
void jps_jump(JpsSearch* const search, int32 x, int32 y, int32 layer, int32 d, int32 parent, f32 g) NO_EXCEPT
{
    if (d < JPS_DIRECTION_RIGHT_DOWN) {
        jps_jump_straight(search, x, y, layer, d, parent, g);
    } else {
        jps_jump_diagonal(search, x, y, layer, d, parent, g);
    }
}

static FORCE_INLINE
int32 jps_direction(int32 dx, int32 dy) NO_EXCEPT
{
    // dx/dy: -1, 0, 1
    static const uint8 DIRECTIONS[9] = {
        JPS_DIRECTION_LEFT_UP, JPS_DIRECTION_UP, JPS_DIRECTION_RIGHT_UP,
        JPS_DIRECTION_LEFT, JPS_DIRECTION_NONE, JPS_DIRECTION_RIGHT,
        JPS_DIRECTION_LEFT_DOWN, JPS_DIRECTION_DOWN, JPS_DIRECTION_RIGHT_DOWN,
    };

    return DIRECTIONS[(dy + 1) * 3 + dx + 1];
}

/**
 * Generates the successors of an expanded node
 *
 * Stop cells, the start and nodes reached through special edges: every link + every special edge (like A*).
 * Regular cells: only the directions an optimal path can continue in (pruned neighbors, no corner cutting).
 */
static inline
void jps_expand(JpsSearch* const search, int32 cell) NO_EXCEPT
{
    const JpsGrid* const grid = search->grid;
    const JpsNode* const node = &search->nodes[cell];
    const f32 g = node->g;
    const int32 x = cell % grid->width;
    const int32 y = (cell / grid->width) % grid->height;
    const int32 layer = cell / (grid->width * grid->height);

    if (node->direction == JPS_DIRECTION_NONE || jps_grid_stop(grid, x, y, layer)) {
        uint32 links = grid->links[cell];
        while (links) {
            const int32 d = compiler_find_first_bit_r2l(links);
            links &= links - 1;

            jps_jump(search, x, y, layer, d, cell, g);
        }

        // Special edges (sorted by from) -> binary search of the first edge
        int32 low = 0;
        int32 high = grid->edge_count;
        while (low < high) {
            const int32 mid = (low + high) >> 1;
            if (grid->edges[mid].from < cell) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }

        for (int32 i = low; i < grid->edge_count && grid->edges[i].from == cell; ++i) {
            const int32 to = grid->edges[i].to;
            const int32 tx = to % grid->width;
            const int32 ty = (to / grid->width) % grid->height;

            ASSERT_TRUE(grid->edges[i].cost >= jps_octile(tx - x, ty - y) - 0.001f);

            jps_relax(search, to, tx, ty, g + grid->edges[i].cost, cell, JPS_DIRECTION_NONE);
        }

        return;
    }

    // Regular cell -> pruned neighbors (the plain grid rule is valid for all moves of this cell)
    const int32 dx = JPS_DIRECTION_X[node->direction];
    const int32 dy = JPS_DIRECTION_Y[node->direction];

    if (dx & dy) {
        // Diagonal: both straight parts + the diagonal itself
        // (only for completeness, diagonal jumps only stop at stop cells and the goal)
        const int32 directions[3] = { jps_direction(dx, 0), jps_direction(0, dy), node->direction };
        for (int32 i = 0; i < 3; ++i) {
            if (jps_grid_move_plain(grid, x, y, layer, directions[i])) {
                jps_jump(search, x, y, layer, directions[i], cell, g);
            }
        }

        return;
    }

    // Straight: straight on, both sides (forced neighbors) and the diagonals between them
    const int32 directions[5] = {
        node->direction,
        jps_direction(dy, dx), jps_direction(-dy, -dx),
        jps_direction(dx - dy, dy + dx), jps_direction(dx + dy, dy - dx),
    };

    for (int32 i = 0; i < 5; ++i) {
        if (jps_grid_move_plain(grid, x, y, layer, directions[i])) {
            jps_jump(search, x, y, layer, directions[i], cell, g);
        }
    }
}

// Search
////////////////////////////////////////

/**
 * Finds the cheapest path from start to goal
 *
 * The path is written as jump points (start first). Two consecutive points are either connected by a special edge
 * (different layer or neighbors) or by grid moves (same layer, diagonal first, @see jps_path_expand).
 * If the path has more points than capacity nothing is written, the return value tells the required capacity.
 *
 * Result details in the search: goal_reached, cost (of the returned path), expanded
 *
 * @param JpsSearch*        search          Search state (jps_init(), node_capacity >= cell count of the grid)
 * @param const JpsGrid*    grid            Grid (finalized)
 * @param v3_int32          start           Start cell (z = layer)
 * @param v3_int32          goal            Goal cell (z = layer)
 * @param v3_int32*         path            Jump points (output, z = layer)
 * @param int32             capacity        Capacity of path
 * @param bool              allow_partial   No path to the goal (unreachable, max_expansions):
 *                                          return the path to the generated node (jump point) closest to the goal
 *
 * @return int32 Number of points, 0 = no path (blocked start or unreachable goal without allow_partial)
 */
inline
int32 jps_find_path(
    JpsSearch* const __restrict search,
    const JpsGrid* const __restrict grid,
    v3_int32 start, v3_int32 goal,
    v3_int32* const __restrict path, int32 capacity,
    bool allow_partial = false
) NO_EXCEPT
{
    ASSERT_TRUE(jps_grid_cell_count(grid) <= search->node_capacity);

    search->open_count = 0;
    search->expanded = 0;
    search->goal_reached = false;
    search->cost = 0.0f;

    const bool goal_valid = (uint32) goal.z < (uint32) grid->layer_count && jps_grid_is_walkable(grid, goal.x, goal.y, goal.z);
    if ((uint32) start.z >= (uint32) grid->layer_count
        || !jps_grid_is_walkable(grid, start.x, start.y, start.z)
        || (!goal_valid && !allow_partial)
    ) {
        return 0;
    }

    // New search: all nodes of older searches are unvisited
    if (++search->generation == 0) {
        memset(search->nodes, 0, sizeof(JpsNode) * search->node_capacity);
        search->generation = 1;
    }

    search->grid = grid;
    search->goal = goal;

    const int32 start_index = jps_grid_cell(grid, start.x, start.y, start.z);
    const int32 goal_index = goal_valid ? jps_grid_cell(grid, goal.x, goal.y, goal.z) : -1;

    // Start: expanded without pruning
    JpsNode* const start_node = &search->nodes[start_index];
    start_node->g = 0.0f;
    start_node->parent = -1;
    start_node->direction = JPS_DIRECTION_NONE;
    start_node->generation = search->generation;
    search->open[0] = { 0.0f, start_index };
    start_node->heap_index = 0;
    search->open_count = 1;

    search->best_node = start_index;
    search->best_h = jps_octile(goal.x - start.x, goal.y - start.y);

    int32 end = -1;
    while (search->open_count > 0) {
        const int32 current = jps_open_pop(search);
        if (current == goal_index) {
            end = current;
            search->goal_reached = true;
            break;
        }

        if (search->max_expansions > 0 && search->expanded >= search->max_expansions) {
            break;
        }

        ++search->expanded;
        jps_expand(search, current);
    }

    if (end < 0) {
        if (!allow_partial) {
            return 0;
        }

        end = search->best_node;
    }

    search->cost = search->nodes[end].g;

    // Path length (end -> start)
    int32 count = 0;
    for (int32 n = end; n >= 0; n = search->nodes[n].parent) {
        ++count;
    }

    if (count > capacity) {
        return count;
    }

    // Written backwards -> start first
    int32 i = count;
    for (int32 n = end; n >= 0; n = search->nodes[n].parent) {
        path[--i] = {
            n % grid->width,
            (n / grid->width) % grid->height,
            n / (grid->width * grid->height)
        };
    }

    return count;
}

/**
 * Expands jump points into every cell of the path
 *
 * Points on the same layer are connected diagonal first (all diagonal steps as early as possible),
 * that is exactly the way the search jumped. Points on different layers are connected by a special edge.
 * Special edges inside of the same layer must connect neighbor cells (otherwise they are expanded as a walk).
 *
 * @param const v3_int32*   points      Jump points (jps_find_path())
 * @param int32             point_count Number of jump points
 * @param v3_int32*         cells       Cells (output, start ... end)
 * @param int32             capacity    Capacity of cells
 *
 * @return int32 Number of cells, nothing is written if it is > capacity
 */
inline
int32 jps_path_expand(
    const v3_int32* const __restrict points, int32 point_count,
    v3_int32* const __restrict cells, int32 capacity
) NO_EXCEPT
{
    if (point_count <= 0) {
        return 0;
    }

    // Same layer: diagonal first segment -> steps = chebyshev distance, other layer: 1 step
    int32 count = 1;
    for (int32 i = 1; i < point_count; ++i) {
        const int32 dx = points[i].x - points[i - 1].x;
        const int32 dy = points[i].y - points[i - 1].y;
        count += points[i].z == points[i - 1].z ? oms_max(oms_max(dx, -dx), oms_max(dy, -dy)) : 1;
    }

    if (count > capacity) {
        return count;
    }

    int32 c = 0;
    cells[c++] = points[0];

    for (int32 i = 1; i < point_count; ++i) {
        v3_int32 cell = points[i - 1];

        if (cell.z == points[i].z) {
            while ((cell.x != points[i].x) | (cell.y != points[i].y)) {
                cell.x += (points[i].x > cell.x) - (points[i].x < cell.x);
                cell.y += (points[i].y > cell.y) - (points[i].y < cell.y);
                cells[c++] = cell;
            }
        }

        if (cell.z != points[i].z) {
            cells[c++] = points[i];
        }
    }

    return c;
}

#endif
