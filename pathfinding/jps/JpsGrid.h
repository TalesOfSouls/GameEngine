/**
 * Traversability grid of the jump point search (one grid per movement profile and region)
 *
 * The world is not searched directly: for a region (e.g. the area around a monster and its target) and a movement
 * profile (what a monster type can walk on, how high it can step/jump/drop, ...) a grid is built first
 * (JpsHeightfield.h does that for voxel terrain, other worlds can fill it manually). The grid is read only during a search,
 * so it can be shared by every monster with the same profile and by several threads.
 *
 * Layout:
 *      Cells: x = 0 ... width - 1, y = 0 ... height - 1, layer = 0 ... layer_count - 1
 *      cell index = (layer * height + y) * width + x
 *      Layers are 2D grids on top of each other (e.g. cave below the surface, bridge above a valley).
 *      Moving inside of a layer is a grid move, moving between layers is a special edge.
 *
 * Every cell has:
 *      walkable bit    A monster can stand there
 *      link mask       Grid moves to the 8 neighbors of the same layer (bit = JpsDirection)
 *                      Straight moves cost 1, diagonal moves sqrt(2). The links must be symmetric (a -> b == b -> a).
 *      special edges   Directed moves with an arbitrary cost >= the 2D octile distance of the move
 *                      (drop down, jump up, change of layer, ladder, ...).
 *                      Only directed and non-uniform moves belong here, everything else should be a link.
 *      stop bit        Computed by jps_grid_finalize(), explained below
 *
 * Why stop bits:
 *      JPS skips cells based on the assumption that every cell behaves like a uniform cost grid cell with symmetric
 *      moves: walkable cells are connected to every walkable neighbor (diagonals without corner cutting).
 *      Height differences (cliffs), layer seams and special edges break that assumption.
 *      Every cell whose 3x3 neighborhood isn't a "clean" grid (a link differs from the walkability rule) or that has
 *      special edges becomes a stop cell: jumps stop there and the cell is expanded like A* does (all links + edges).
 *      This keeps the search optimal, flat/regular areas are still jumped over.
 *      Uneven terrain only costs speed (more stop cells), never correctness.
 *
 * The walkability and stop bits are stored twice (row major + column major), so that straight jumps in every
 * direction can scan 64 cells at once (block based jumping, Harabor & Grastien 2014).
 * Every row/column has a padding of 64 cells on both sides and there is a padding row/column on every side
 * (all blocked) -> the scans don't need bounds checks.
 *
 * Usage:
 *      jps_grid_memory_size() + jps_grid_init()
 *      jps_grid_clear()
 *      jps_grid_walkable_set() + jps_grid_links_set() (or jps_grid_links_default()) + jps_grid_edge_add()
 *      jps_grid_finalize()
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PATHFINDING_JPS_GRID_H
#define COMS_PATHFINDING_JPS_GRID_H

#include "../../stdlib/Stdlib.h"
#include "../../memory/BufferMemory.cpp"
#include "../../sort/Sort.h"

// Grid directions, the index is the bit in the link mask
enum JpsDirection : uint8 {
    JPS_DIRECTION_RIGHT,        // +x
    JPS_DIRECTION_LEFT,         // -x
    JPS_DIRECTION_DOWN,         // +y
    JPS_DIRECTION_UP,           // -y
    JPS_DIRECTION_RIGHT_DOWN,   // +x +y
    JPS_DIRECTION_RIGHT_UP,     // +x -y
    JPS_DIRECTION_LEFT_DOWN,    // -x +y
    JPS_DIRECTION_LEFT_UP,      // -x -y

    JPS_DIRECTION_COUNT,

    // No grid direction (start node, reached through a special edge)
    JPS_DIRECTION_NONE = 0xFF,
};

static const int8 JPS_DIRECTION_X[JPS_DIRECTION_COUNT] = { 1, -1, 0, 0, 1, 1, -1, -1 };
static const int8 JPS_DIRECTION_Y[JPS_DIRECTION_COUNT] = { 0, 0, 1, -1, 1, -1, 1, -1 };

// Directed move that is not a grid move
struct JpsEdge {
    int32 from;
    int32 to;

    // >= 2D octile distance between from and to (keeps the heuristic admissible)
    f32 cost;
};

struct JpsGrid {
    // Current dimension, <= the dimension of jps_grid_init()
    int32 width;
    int32 height;
    int32 layer_count;

    // uint64 words of one padded row (x) / column (y)
    int32 row_words;
    int32 col_words;

    // Row major bits: [layer][y + 1][row_words], bit = x + 64
    uint64* walkable_rows;
    uint64* stop_rows;

    // Column major bits: [layer][x + 1][col_words], bit = y + 64
    uint64* walkable_cols;
    uint64* stop_cols;

    // [cell] bit = JpsDirection
    uint8* links;

    // Sorted by from after jps_grid_finalize()
    JpsEdge* edges;
    int32 edge_count;
    int32 edge_capacity;

    // Dimension of the memory
    int32 width_max;
    int32 height_max;
    int32 layer_count_max;
};

FORCE_INLINE
int32 jps_grid_cell(const JpsGrid* const grid, int32 x, int32 y, int32 layer) NO_EXCEPT
{
    return (layer * grid->height + y) * grid->width + x;
}

FORCE_INLINE
int32 jps_grid_cell_count(const JpsGrid* const grid) NO_EXCEPT
{
    return grid->width * grid->height * grid->layer_count;
}

FORCE_INLINE
uint64* jps_grid_row(const JpsGrid* const grid, uint64* const bits, int32 y, int32 layer) NO_EXCEPT
{
    return bits + (size_t) ((layer * (grid->height + 2) + y + 1) * grid->row_words);
}

FORCE_INLINE
uint64* jps_grid_col(const JpsGrid* const grid, uint64* const bits, int32 x, int32 layer) NO_EXCEPT
{
    return bits + (size_t) ((layer * (grid->width + 2) + x + 1) * grid->col_words);
}

/**
 * Reads 64 bits, bit 0 = bit at position pos
 *
 * @param const uint64* bits    Padded row/column
 * @param int32         pos     Bit position (cell + 64)
 *
 * @return uint64
 */
FORCE_INLINE
uint64 jps_bits_read(const uint64* const bits, int32 pos) NO_EXCEPT
{
    const int32 word = pos >> 6;
    const int32 shift = pos & 63;

    // The 2 step shift avoids the undefined shift by 64 for shift == 0
    return (bits[word] >> shift) | ((bits[word + 1] << (63 - shift)) << 1);
}

FORCE_INLINE
bool jps_bits_get(const uint64* const bits, int32 pos) NO_EXCEPT
{
    return (bits[pos >> 6] >> (pos & 63)) & 1;
}

FORCE_INLINE
void jps_bits_set(uint64* const bits, int32 pos, bool value) NO_EXCEPT
{
    const uint64 mask = 1ULL << (pos & 63);
    bits[pos >> 6] = (bits[pos >> 6] & ~mask) | ((uint64) value << (pos & 63));
}

/**
 * Checks if a cell can be entered (false outside of the grid)
 *
 * @param const JpsGrid*    grid    Grid
 * @param int32             x       Cell x
 * @param int32             y       Cell y
 * @param int32             layer   Layer
 *
 * @return bool
 */
FORCE_INLINE
bool jps_grid_is_walkable(const JpsGrid* const grid, int32 x, int32 y, int32 layer) NO_EXCEPT
{
    // Unsigned range checks (x >= 0 && x < width ...), the bounds must stay a guard of the bit read
    return ((uint32) x < (uint32) grid->width) & ((uint32) y < (uint32) grid->height)
        && jps_bits_get(jps_grid_row(grid, grid->walkable_rows, y, layer), x + 64);
}

FORCE_INLINE
bool jps_grid_stop(const JpsGrid* const grid, int32 x, int32 y, int32 layer) NO_EXCEPT
{
    return jps_bits_get(jps_grid_row(grid, grid->stop_rows, y, layer), x + 64);
}

/**
 * Memory needed by jps_grid_init()
 *
 * @param int32 width           Max. cells in x
 * @param int32 height          Max. cells in y
 * @param int32 layer_count     Max. layers
 * @param int32 edge_capacity   Max. special edges
 *
 * @return size_t
 */
CONSTEXPR inline
size_t jps_grid_memory_size(int32 width, int32 height, int32 layer_count, int32 edge_capacity) NO_EXCEPT
{
    // 64 padding bits on both sides + 1 word since jps_bits_read always reads 2 words
    const size_t row_words = (size_t) ((width + 127) / 64 + 1);
    const size_t col_words = (size_t) ((height + 127) / 64 + 1);

    return sizeof(uint64) * row_words * (height + 2) * layer_count * 2 + ASSUMED_CACHE_LINE_SIZE * 2
        + sizeof(uint64) * col_words * (width + 2) * layer_count * 2 + ASSUMED_CACHE_LINE_SIZE * 2
        + sizeof(uint8) * width * height * layer_count + ASSUMED_CACHE_LINE_SIZE
        + sizeof(JpsEdge) * edge_capacity + ASSUMED_CACHE_LINE_SIZE;
}

/**
 * Initializes the grid with caller provided memory of jps_grid_memory_size() bytes
 *
 * The dimension is the max. region size, jps_grid_resize() selects a smaller one for grids that are rebuilt for
 * different regions.
 *
 * @param JpsGrid*      grid            Grid
 * @param BufferMemory* buf             Memory
 * @param int32         width           Cells in x
 * @param int32         height          Cells in y
 * @param int32         layer_count     Layers
 * @param int32         edge_capacity   Max. special edges
 *
 * @return void
 */
inline
void jps_grid_init(
    JpsGrid* const grid, BufferMemory* const buf,
    int32 width, int32 height, int32 layer_count, int32 edge_capacity
) NO_EXCEPT
{
    ASSERT_TRUE(width > 0 && height > 0 && layer_count > 0);

    grid->width = width;
    grid->height = height;
    grid->layer_count = layer_count;
    grid->row_words = (width + 127) / 64 + 1;
    grid->col_words = (height + 127) / 64 + 1;

    const size_t row_size = sizeof(uint64) * grid->row_words * (height + 2) * layer_count;
    const size_t col_size = sizeof(uint64) * grid->col_words * (width + 2) * layer_count;

    grid->walkable_rows = (uint64 *) memory_get(buf, row_size, ASSUMED_CACHE_LINE_SIZE);
    grid->stop_rows = (uint64 *) memory_get(buf, row_size, ASSUMED_CACHE_LINE_SIZE);
    grid->walkable_cols = (uint64 *) memory_get(buf, col_size, ASSUMED_CACHE_LINE_SIZE);
    grid->stop_cols = (uint64 *) memory_get(buf, col_size, ASSUMED_CACHE_LINE_SIZE);
    grid->links = (uint8 *) memory_get(buf, sizeof(uint8) * width * height * layer_count, ASSUMED_CACHE_LINE_SIZE);
    grid->edges = (JpsEdge *) memory_get(buf, sizeof(JpsEdge) * edge_capacity, ASSUMED_CACHE_LINE_SIZE);
    grid->edge_capacity = edge_capacity;
    grid->edge_count = 0;

    grid->width_max = width;
    grid->height_max = height;
    grid->layer_count_max = layer_count;
}

/**
 * Changes the dimension, the grid has to be built again afterwards (small regions = faster to build)
 *
 * @param JpsGrid*  grid        Grid
 * @param int32     width       Cells in x, <= the width of jps_grid_init()
 * @param int32     height      Cells in y, <= the height of jps_grid_init()
 * @param int32     layer_count Layers, <= the layers of jps_grid_init()
 *
 * @return void
 */
inline
void jps_grid_resize(JpsGrid* const grid, int32 width, int32 height, int32 layer_count) NO_EXCEPT
{
    ASSERT_TRUE(width > 0 && height > 0 && layer_count > 0);
    ASSERT_TRUE(width <= grid->width_max && height <= grid->height_max && layer_count <= grid->layer_count_max);

    grid->width = width;
    grid->height = height;
    grid->layer_count = layer_count;
    grid->row_words = (width + 127) / 64 + 1;
    grid->col_words = (height + 127) / 64 + 1;
    grid->edge_count = 0;
}

/**
 * Makes every cell blocked and removes all links + edges
 *
 * @param JpsGrid* grid Grid
 *
 * @return void
 */
inline
void jps_grid_clear(JpsGrid* const grid) NO_EXCEPT
{
    const size_t row_size = sizeof(uint64) * grid->row_words * (grid->height + 2) * grid->layer_count;
    const size_t col_size = sizeof(uint64) * grid->col_words * (grid->width + 2) * grid->layer_count;

    memset(grid->walkable_rows, 0, row_size);
    memset(grid->stop_rows, 0, row_size);
    memset(grid->walkable_cols, 0, col_size);
    memset(grid->stop_cols, 0, col_size);
    memset(grid->links, 0, sizeof(uint8) * jps_grid_cell_count(grid));
    grid->edge_count = 0;
}

FORCE_INLINE
void jps_grid_walkable_set(JpsGrid* const grid, int32 x, int32 y, int32 layer, bool walkable) NO_EXCEPT
{
    ASSERT_TRUE((uint32) x < (uint32) grid->width && (uint32) y < (uint32) grid->height);
    jps_bits_set(jps_grid_row(grid, grid->walkable_rows, y, layer), x + 64, walkable);
}

FORCE_INLINE
void jps_grid_links_set(JpsGrid* const grid, int32 x, int32 y, int32 layer, uint8 links) NO_EXCEPT
{
    grid->links[jps_grid_cell(grid, x, y, layer)] = links;
}

/**
 * Adds a directed special edge (any order, jps_grid_finalize() sorts them)
 *
 * @param JpsGrid*  grid    Grid
 * @param int32     from    Cell index
 * @param int32     to      Cell index
 * @param f32       cost    >= 2D octile distance of the move
 *
 * @return bool false = no capacity left
 */
inline
bool jps_grid_edge_add(JpsGrid* const grid, int32 from, int32 to, f32 cost) NO_EXCEPT
{
    if (grid->edge_count >= grid->edge_capacity) {
        return false;
    }

    grid->edges[grid->edge_count++] = { from, to, cost };

    return true;
}

/**
 * Plain grid rule: can a monster move from (x, y) in direction d if only the walkability is known
 * (diagonals without corner cutting)
 */
FORCE_INLINE
bool jps_grid_move_plain(const JpsGrid* const grid, int32 x, int32 y, int32 layer, int32 d) NO_EXCEPT
{
    const int32 dx = JPS_DIRECTION_X[d];
    const int32 dy = JPS_DIRECTION_Y[d];

    return jps_grid_is_walkable(grid, x + dx, y + dy, layer)
        && (!(dx & dy) || (jps_grid_is_walkable(grid, x + dx, y, layer) && jps_grid_is_walkable(grid, x, y + dy, layer)));
}

/**
 * Links of a plain grid: every walkable neighbor of the same layer, diagonals without corner cutting
 *
 * For grids without heights (or where every height difference is walkable).
 * Call after all cells are set.
 *
 * @param JpsGrid* grid Grid
 *
 * @return void
 */
inline
void jps_grid_links_default(JpsGrid* const grid) NO_EXCEPT
{
    for (int32 layer = 0; layer < grid->layer_count; ++layer) {
        for (int32 y = 0; y < grid->height; ++y) {
            for (int32 x = 0; x < grid->width; ++x) {
                uint8 links = 0;

                if (jps_grid_is_walkable(grid, x, y, layer)) {
                    for (int32 d = 0; d < JPS_DIRECTION_COUNT; ++d) {
                        links |= (uint8) ((uint8) jps_grid_move_plain(grid, x, y, layer, d) << d);
                    }
                }

                grid->links[jps_grid_cell(grid, x, y, layer)] = links;
            }
        }
    }
}

static
int32 jps_edge_compare(const void* __restrict a, const void* __restrict b) NO_EXCEPT
{
    const JpsEdge* const ea = (const JpsEdge *) a;
    const JpsEdge* const eb = (const JpsEdge *) b;

    return (ea->from > eb->from) - (ea->from < eb->from);
}

/**
 * Marks every walkable cell whose 3x3 neighborhood contains both (x, y) and (x + dx, y + dy) as stop cell
 */
static inline
void jps_grid_stop_pair(JpsGrid* const grid, int32 x, int32 y, int32 layer, int32 dx, int32 dy) NO_EXCEPT
{
    for (int32 cy = y - 1; cy <= y + 1; ++cy) {
        for (int32 cx = x - 1; cx <= x + 1; ++cx) {
            const int32 ox = cx - (x + dx);
            const int32 oy = cy - (y + dy);

            // Unsigned range checks (ox >= -1 && ox <= 1 ...)
            if (((uint32) (ox + 1) > 2) | ((uint32) (oy + 1) > 2)
                || !jps_grid_is_walkable(grid, cx, cy, layer)
            ) {
                continue;
            }

            jps_bits_set(jps_grid_row(grid, grid->stop_rows, cy, layer), cx + 64, true);
        }
    }
}

/**
 * Finishes the grid: sorts the edges, computes the stop cells and the column major copies
 *
 * Must be called after every change of the grid (cells, links, edges).
 *
 * @param JpsGrid* grid Grid
 *
 * @return void
 */
inline
void jps_grid_finalize(JpsGrid* const grid) NO_EXCEPT
{
    if (grid->edge_count > 1) {
        sort_introsort(grid->edges, grid->edge_count, sizeof(JpsEdge), jps_edge_compare);
    }

    const size_t row_size = sizeof(uint64) * grid->row_words * (grid->height + 2) * grid->layer_count;
    memset(grid->stop_rows, 0, row_size);

    // Cells with special edges
    for (int32 i = 0; i < grid->edge_count; ++i) {
        const int32 from = grid->edges[i].from;
        const int32 x = from % grid->width;
        const int32 y = (from / grid->width) % grid->height;
        const int32 layer = from / (grid->width * grid->height);

        ASSERT_TRUE(jps_grid_is_walkable(grid, x, y, layer));
        jps_bits_set(jps_grid_row(grid, grid->stop_rows, y, layer), x + 64, true);
    }

    // Links that differ from the plain grid rule -> every cell that "sees" that pair in its 3x3 neighborhood
    for (int32 layer = 0; layer < grid->layer_count; ++layer) {
        for (int32 y = 0; y < grid->height; ++y) {
            for (int32 x = 0; x < grid->width; ++x) {
                const uint8 links = grid->links[jps_grid_cell(grid, x, y, layer)];

                if (!jps_grid_is_walkable(grid, x, y, layer)) {
                    ASSERT_TRUE(links == 0);
                    continue;
                }

                for (int32 d = 0; d < JPS_DIRECTION_COUNT; ++d) {
                    const bool expected = jps_grid_move_plain(grid, x, y, layer, d);
                    const bool linked = (links >> d) & 1;

                    // A link may only remove moves, never add moves the plain grid doesn't allow
                    ASSERT_TRUE(expected || !linked);

                    if (expected != linked) {
                        jps_grid_stop_pair(grid, x, y, layer, JPS_DIRECTION_X[d], JPS_DIRECTION_Y[d]);
                    }
                }
            }
        }
    }

    // Column major copies
    for (int32 layer = 0; layer < grid->layer_count; ++layer) {
        for (int32 x = -1; x <= grid->width; ++x) {
            uint64* const walkable_col = jps_grid_col(grid, grid->walkable_cols, x, layer);
            uint64* const stop_col = jps_grid_col(grid, grid->stop_cols, x, layer);
            memset(walkable_col, 0, sizeof(uint64) * grid->col_words);
            memset(stop_col, 0, sizeof(uint64) * grid->col_words);

            if (x < 0 || x >= grid->width) {
                continue;
            }

            for (int32 y = 0; y < grid->height; ++y) {
                jps_bits_set(walkable_col, y + 64, jps_bits_get(jps_grid_row(grid, grid->walkable_rows, y, layer), x + 64));
                jps_bits_set(stop_col, y + 64, jps_bits_get(jps_grid_row(grid, grid->stop_rows, y, layer), x + 64));
            }
        }
    }
}

#endif
