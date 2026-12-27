#include "../TestFramework.h"
#include "../../pathfinding/jps/Jps.h"
#include "../../pathfinding/jps/JpsHeightfield.h"

#define JPS_TEST_MAX_CELLS (160 * 80 * 2)
#define JPS_TEST_MAX_EDGES (JPS_TEST_MAX_CELLS * 4)

// Reference search + path buffers (too large for the stack)
struct JpsTestHeapEntry {
    f32 dist;
    int32 cell;
};

static f32 _jps_test_dist[JPS_TEST_MAX_CELLS];
static JpsTestHeapEntry _jps_test_heap[JPS_TEST_MAX_CELLS * 12];
static v3_int32 _jps_test_points[JPS_TEST_MAX_CELLS];
static v3_int32 _jps_test_cells[JPS_TEST_MAX_CELLS * 4];
static JpsSpan _jps_test_spans[JPS_TEST_MAX_CELLS];

// Costs are summed in a different order (search vs. reference) -> small float differences
static bool jps_test_cost_equal(f32 a, f32 b) {
    return oms_max(a - b, b - a) < 0.01f;
}

// Deterministic random numbers (the grids must be the same in every run)
static uint32 jps_test_random(uint32* const state) {
    *state = *state * 1664525u + 1013904223u;

    return *state >> 8;
}

struct JpsTestContext {
    BufferMemory mem;
    JpsGrid grid;
    JpsSearch search;
};

static void jps_test_context_create(JpsTestContext* const ctx, int32 width, int32 height, int32 layer_count) {
    const size_t size = jps_grid_memory_size(width, height, layer_count, JPS_TEST_MAX_EDGES)
        + jps_memory_size(width * height * layer_count);

    buffer_alloc(&ctx->mem, size, size);
    jps_grid_init(&ctx->grid, &ctx->mem, width, height, layer_count, JPS_TEST_MAX_EDGES);
    jps_init(&ctx->search, &ctx->mem, width * height * layer_count);
}

// Plain 2D grid from a walkability array (row major, != 0 = walkable)
static void jps_test_grid_plain(JpsGrid* const grid, const uint8* const walkable) {
    jps_grid_clear(grid);

    for (int32 y = 0; y < grid->height; ++y) {
        for (int32 x = 0; x < grid->width; ++x) {
            jps_grid_walkable_set(grid, x, y, 0, walkable[y * grid->width + x] != 0);
        }
    }

    jps_grid_links_default(grid);
    jps_grid_finalize(grid);
}

static void jps_test_heap_push(int32* const count, f32 dist, int32 cell) {
    int32 i = (*count)++;
    ASSERT_TRUE(i < (int32) ARRAY_COUNT(_jps_test_heap));

    while (i > 0 && _jps_test_heap[(i - 1) / 2].dist > dist) {
        _jps_test_heap[i] = _jps_test_heap[(i - 1) / 2];
        i = (i - 1) / 2;
    }

    _jps_test_heap[i] = { dist, cell };
}

static JpsTestHeapEntry jps_test_heap_pop(int32* const count) {
    const JpsTestHeapEntry top = _jps_test_heap[0];
    const JpsTestHeapEntry last = _jps_test_heap[--(*count)];

    int32 i = 0;
    while (true) {
        int32 child = i * 2 + 1;
        if (child >= *count) {
            break;
        }

        if (child + 1 < *count && _jps_test_heap[child + 1].dist < _jps_test_heap[child].dist) {
            ++child;
        }

        if (last.dist <= _jps_test_heap[child].dist) {
            break;
        }

        _jps_test_heap[i] = _jps_test_heap[child];
        i = child;
    }

    _jps_test_heap[i] = last;

    return top;
}

/**
 * Reference: Dijkstra over the explicit graph (links + special edges)
 *
 * @return f32 Cost, < 0 = unreachable
 */
static f32 jps_test_reference_cost(const JpsGrid* const grid, v3_int32 start, v3_int32 goal) {
    const int32 cells = jps_grid_cell_count(grid);
    for (int32 i = 0; i < cells; ++i) {
        _jps_test_dist[i] = 1.0e30f;
    }

    const int32 start_cell = jps_grid_cell(grid, start.x, start.y, start.z);
    const int32 goal_cell = jps_grid_cell(grid, goal.x, goal.y, goal.z);

    int32 count = 0;
    _jps_test_dist[start_cell] = 0.0f;
    jps_test_heap_push(&count, 0.0f, start_cell);

    while (count > 0) {
        const JpsTestHeapEntry entry = jps_test_heap_pop(&count);
        if (entry.dist > _jps_test_dist[entry.cell]) {
            continue;
        }

        if (entry.cell == goal_cell) {
            return entry.dist;
        }

        const int32 x = entry.cell % grid->width;
        const int32 y = (entry.cell / grid->width) % grid->height;
        const int32 layer = entry.cell / (grid->width * grid->height);

        for (int32 d = 0; d < JPS_DIRECTION_COUNT; ++d) {
            if (!((grid->links[entry.cell] >> d) & 1)) {
                continue;
            }

            const int32 n = jps_grid_cell(grid, x + JPS_DIRECTION_X[d], y + JPS_DIRECTION_Y[d], layer);
            const f32 dist = entry.dist + (d >= JPS_DIRECTION_RIGHT_DOWN ? SQRT_2F : 1.0f);
            if (dist < _jps_test_dist[n]) {
                _jps_test_dist[n] = dist;
                jps_test_heap_push(&count, dist, n);
            }
        }

        for (int32 i = 0; i < grid->edge_count; ++i) {
            if (grid->edges[i].from != entry.cell) {
                continue;
            }

            const int32 n = grid->edges[i].to;
            const f32 dist = entry.dist + grid->edges[i].cost;
            if (dist < _jps_test_dist[n]) {
                _jps_test_dist[n] = dist;
                jps_test_heap_push(&count, dist, n);
            }
        }
    }

    return -1.0f;
}

/**
 * Checks a path: start/end, every step is a link or a special edge, cost = sum of the steps
 */
static bool jps_test_path_is_valid(
    const JpsGrid* const grid,
    const v3_int32* const points, int32 count,
    v3_int32 start, v3_int32 end,
    f32 cost
) {
    if (count < 1
        || points[0].x != start.x || points[0].y != start.y || points[0].z != start.z
        || points[count - 1].x != end.x || points[count - 1].y != end.y || points[count - 1].z != end.z
    ) {
        return false;
    }

    const int32 cell_count = jps_path_expand(points, count, _jps_test_cells, ARRAY_COUNT(_jps_test_cells));
    if (cell_count > (int32) ARRAY_COUNT(_jps_test_cells)) {
        return false;
    }

    f32 sum = 0.0f;
    for (int32 i = 1; i < cell_count; ++i) {
        const v3_int32 a = _jps_test_cells[i - 1];
        const v3_int32 b = _jps_test_cells[i];
        const int32 from = jps_grid_cell(grid, a.x, a.y, a.z);
        const int32 to = jps_grid_cell(grid, b.x, b.y, b.z);

        // Grid move
        const int32 dx = b.x - a.x;
        const int32 dy = b.y - a.y;
        if (a.z == b.z && dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1) {
            const int32 d = jps_direction(dx, dy);
            if (d != JPS_DIRECTION_NONE && ((grid->links[from] >> d) & 1)) {
                sum += d >= JPS_DIRECTION_RIGHT_DOWN ? SQRT_2F : 1.0f;
                continue;
            }
        }

        // Special edge
        bool found = false;
        for (int32 e = 0; e < grid->edge_count; ++e) {
            if (grid->edges[e].from == from && grid->edges[e].to == to) {
                sum += grid->edges[e].cost;
                found = true;
                break;
            }
        }

        if (!found) {
            return false;
        }
    }

    return jps_test_cost_equal(sum, cost);
}

static void test_jps_open_grid() {
    JpsTestContext ctx = {};
    jps_test_context_create(&ctx, 200, 150, 1);

    uint8 walkable[200 * 150];
    memset(walkable, 1, sizeof(walkable));
    jps_test_grid_plain(&ctx.grid, walkable);

    v3_int32 path[16];

    // Straight lines across several 64 bit blocks: only start + goal
    int32 count = jps_find_path(&ctx.search, &ctx.grid, {2, 5, 0}, {190, 5, 0}, path, ARRAY_COUNT(path));
    TEST_EQUALS(count, 2);
    TEST_EQUALS_WITH_DELTA(ctx.search.cost, 188.0f, 0.0001f);

    count = jps_find_path(&ctx.search, &ctx.grid, {199, 7, 0}, {0, 7, 0}, path, ARRAY_COUNT(path));
    TEST_EQUALS(count, 2);
    TEST_EQUALS_WITH_DELTA(ctx.search.cost, 199.0f, 0.0001f);

    count = jps_find_path(&ctx.search, &ctx.grid, {3, 149, 0}, {3, 0, 0}, path, ARRAY_COUNT(path));
    TEST_EQUALS(count, 2);
    TEST_EQUALS_WITH_DELTA(ctx.search.cost, 149.0f, 0.0001f);

    // Diagonal
    count = jps_find_path(&ctx.search, &ctx.grid, {0, 0, 0}, {100, 100, 0}, path, ARRAY_COUNT(path));
    TEST_EQUALS(count, 2);
    TEST_EQUALS_WITH_DELTA(ctx.search.cost, 100.0f * SQRT_2F, 0.001f);

    // Diagonal + straight (pruned intermediate jump point -> still 2 points)
    count = jps_find_path(&ctx.search, &ctx.grid, {0, 0, 0}, {150, 40, 0}, path, ARRAY_COUNT(path));
    TEST_EQUALS(count, 2);
    TEST_TRUE(jps_test_path_is_valid(&ctx.grid, path, count, {0, 0, 0}, {150, 40, 0}, ctx.search.cost));
    TEST_EQUALS_WITH_DELTA(ctx.search.cost, jps_octile(150, 40), 0.001f);

    // Start == goal
    count = jps_find_path(&ctx.search, &ctx.grid, {3, 3, 0}, {3, 3, 0}, path, ARRAY_COUNT(path));
    TEST_EQUALS(count, 1);
    TEST_TRUE(ctx.search.goal_reached);
    TEST_EQUALS_WITH_DELTA(ctx.search.cost, 0.0f, 0.0001f);

    buffer_free(&ctx.mem);
}

static void test_jps_blocked() {
    JpsTestContext ctx = {};
    jps_test_context_create(&ctx, 24, 24, 1);

    uint8 walkable[24 * 24];
    memset(walkable, 1, sizeof(walkable));
    walkable[5 * 24 + 5] = 0;
    jps_test_grid_plain(&ctx.grid, walkable);

    v3_int32 path[16];

    // Blocked start / goal, outside of the grid
    TEST_EQUALS(jps_find_path(&ctx.search, &ctx.grid, {5, 5, 0}, {10, 10, 0}, path, ARRAY_COUNT(path)), 0);
    TEST_EQUALS(jps_find_path(&ctx.search, &ctx.grid, {10, 10, 0}, {5, 5, 0}, path, ARRAY_COUNT(path)), 0);
    TEST_EQUALS(jps_find_path(&ctx.search, &ctx.grid, {-1, 0, 0}, {10, 10, 0}, path, ARRAY_COUNT(path)), 0);
    TEST_EQUALS(jps_find_path(&ctx.search, &ctx.grid, {0, 0, 0}, {24, 0, 0}, path, ARRAY_COUNT(path)), 0);
    TEST_EQUALS(jps_find_path(&ctx.search, &ctx.grid, {0, 0, 1}, {10, 10, 0}, path, ARRAY_COUNT(path)), 0);

    // Wall across the whole grid -> unreachable
    memset(walkable, 1, sizeof(walkable));
    for (int32 y = 0; y < 24; ++y) {
        walkable[y * 24 + 12] = 0;
    }
    jps_test_grid_plain(&ctx.grid, walkable);
    TEST_EQUALS(jps_find_path(&ctx.search, &ctx.grid, {0, 0, 0}, {20, 20, 0}, path, ARRAY_COUNT(path)), 0);
    TEST_FALSE(ctx.search.goal_reached);

    // Two walls that only touch at corners are not passable (no corner cutting)
    memset(walkable, 1, sizeof(walkable));
    for (int32 y = 0; y < 24; ++y) {
        for (int32 x = 0; x < 24; ++x) {
            if (x + y == 12 || x + y == 13) {
                walkable[y * 24 + x] = 0;
            }
        }
    }
    jps_test_grid_plain(&ctx.grid, walkable);
    TEST_EQUALS(jps_find_path(&ctx.search, &ctx.grid, {0, 0, 0}, {20, 20, 0}, path, ARRAY_COUNT(path)), 0);

    buffer_free(&ctx.mem);
}

static void test_jps_capacity() {
    JpsTestContext ctx = {};
    jps_test_context_create(&ctx, 24, 24, 1);

    // Zig-zag walls -> many jump points
    uint8 walkable[24 * 24];
    memset(walkable, 1, sizeof(walkable));
    for (int32 x = 2; x < 24; x += 4) {
        for (int32 y = 0; y < 23; ++y) {
            walkable[(x % 8 == 2 ? y : y + 1) * 24 + x] = 0;
        }
    }
    jps_test_grid_plain(&ctx.grid, walkable);

    v3_int32 path[64];
    const int32 count = jps_find_path(&ctx.search, &ctx.grid, {0, 0, 0}, {23, 0, 0}, path, ARRAY_COUNT(path));
    TEST_GREATER_THAN(count, 2);
    TEST_TRUE(jps_test_path_is_valid(&ctx.grid, path, count, {0, 0, 0}, {23, 0, 0}, ctx.search.cost));

    // Too small -> nothing is written, the required capacity is returned
    v3_int32 small_path[2] = { {-7, -7, -7}, {-7, -7, -7} };
    TEST_EQUALS(jps_find_path(&ctx.search, &ctx.grid, {0, 0, 0}, {23, 0, 0}, small_path, ARRAY_COUNT(small_path)), count);
    TEST_EQUALS(small_path[0].x, -7);

    buffer_free(&ctx.mem);
}

// Random plain grids (several 64 bit blocks wide): same cost as the reference (optimal) or no path if unreachable
static void test_jps_random_plain() {
    const int32 width = 150;
    const int32 height = 70;

    JpsTestContext ctx = {};
    jps_test_context_create(&ctx, width, height, 1);

    static uint8 walkable[150 * 70];
    uint32 seed = 12345;
    int32 errors = 0;
    int32 found = 0;

    for (int32 trial = 0; trial < 120; ++trial) {
        // 5 - 40 % obstacles, some trials with long walls (forced neighbors far away from the start)
        const uint32 density = 5 + (uint32) trial % 36;
        for (int32 i = 0; i < width * height; ++i) {
            walkable[i] = (jps_test_random(&seed) % 100) >= density;
        }

        if (trial % 3 == 0) {
            for (int32 w = 0; w < 6; ++w) {
                const int32 wx = (int32) (jps_test_random(&seed) % width);
                const int32 wy = (int32) (jps_test_random(&seed) % height);
                const bool horizontal = jps_test_random(&seed) & 1;
                for (int32 i = 0; i < 60; ++i) {
                    const int32 x = horizontal ? wx + i : wx;
                    const int32 y = horizontal ? wy : wy + i;
                    if (x < width && y < height) {
                        walkable[y * width + x] = 0;
                    }
                }
            }
        }

        const v3_int32 start = { (int32) (jps_test_random(&seed) % width), (int32) (jps_test_random(&seed) % height), 0 };
        const v3_int32 goal = { (int32) (jps_test_random(&seed) % width), (int32) (jps_test_random(&seed) % height), 0 };
        walkable[start.y * width + start.x] = 1;
        walkable[goal.y * width + goal.x] = 1;
        jps_test_grid_plain(&ctx.grid, walkable);

        const int32 count = jps_find_path(&ctx.search, &ctx.grid, start, goal, _jps_test_points, ARRAY_COUNT(_jps_test_points));
        const f32 reference = jps_test_reference_cost(&ctx.grid, start, goal);

        if (reference < 0.0f) {
            errors += count != 0;
            continue;
        }

        ++found;
        errors += count == 0
            || !jps_test_path_is_valid(&ctx.grid, _jps_test_points, count, start, goal, ctx.search.cost)
            || !jps_test_cost_equal(ctx.search.cost, reference);
    }

    TEST_EQUALS(errors, 0);

    // The grids must actually test something
    TEST_GREATER_THAN(found, 60);

    buffer_free(&ctx.mem);
}

/**
 * Random 2 layer terrain: hills, cliffs, holes, water, caves below + bridges above the surface
 */
static void jps_test_terrain(JpsSpan* const spans, int32 width, int32 height, uint32* const seed) {
    const f32 fx = 0.05f + (f32) (jps_test_random(seed) % 100) * 0.002f;
    const f32 fy = 0.05f + (f32) (jps_test_random(seed) % 100) * 0.002f;

    for (int32 y = 0; y < height; ++y) {
        for (int32 x = 0; x < width; ++x) {
            JpsSpan* const ground = &spans[y * width + x];
            JpsSpan* const upper = &spans[(height + y) * width + x];

            int16 floor = (int16) (8.0f + 5.0f * sinf((f32) x * fx) + 4.0f * sinf((f32) y * fy));
            const uint32 r = jps_test_random(seed) % 100;

            // Cliffs + holes + water
            if (r < 6) {
                floor = (int16) (floor + 2 + (int16) (jps_test_random(seed) % 5));
            }

            ground->floor = r >= 6 && r < 10 ? (int16) JPS_SPAN_EMPTY : floor;
            ground->ceiling = 1000;
            ground->flags = r >= 10 && r < 14 ? 1 : 0;

            upper->floor = (int16) JPS_SPAN_EMPTY;
            upper->ceiling = 1000;
            upper->flags = 0;
        }
    }

    // Caves (below the ground) and bridges (above the ground)
    for (int32 i = 0; i < 4; ++i) {
        const int32 rx = (int32) (jps_test_random(seed) % width);
        const int32 ry = (int32) (jps_test_random(seed) % height);
        const int32 rw = 5 + (int32) (jps_test_random(seed) % 30);
        const int32 rh = 2 + (int32) (jps_test_random(seed) % 15);
        const bool cave = jps_test_random(seed) & 1;

        for (int32 y = ry; y < oms_min(ry + rh, height); ++y) {
            for (int32 x = rx; x < oms_min(rx + rw, width); ++x) {
                JpsSpan* const ground = &spans[y * width + x];
                JpsSpan* const upper = &spans[(height + y) * width + x];

                if (ground->floor == JPS_SPAN_EMPTY) {
                    continue;
                }

                if (cave) {
                    // The cave becomes layer 0, the ground above layer 1 (layer order is arbitrary)
                    *upper = *ground;
                    ground->floor = (int16) (ground->floor - 3 - (int16) ((x - rx) % 3));
                    ground->ceiling = (int16) (upper->floor - 1);
                    ground->flags = 0;
                } else {
                    upper->floor = (int16) (ground->floor + 4);
                    upper->ceiling = 1000;
                    ground->ceiling = (int16) (upper->floor - 1);
                }
            }
        }
    }
}

// Random terrain + random movement profiles: same cost as the reference (optimal) or no path if unreachable
static void test_jps_random_heightfield() {
    const int32 width = 100;
    const int32 height = 70;

    JpsTestContext ctx = {};
    jps_test_context_create(&ctx, width, height, 2);

    uint32 seed = 777;
    int32 errors = 0;
    int32 found = 0;
    int32 edges = 0;

    for (int32 trial = 0; trial < 80; ++trial) {
        jps_test_terrain(_jps_test_spans, width, height, &seed);

        JpsMoveProfile profile = {};
        profile.height = 2;
        profile.step = (int16) (1 + jps_test_random(&seed) % 2);
        profile.jump_up = (int16) (jps_test_random(&seed) % 2 ? 3 + jps_test_random(&seed) % 2 : 0);
        profile.drop_down = (int16) (jps_test_random(&seed) % 4 ? 3 + jps_test_random(&seed) % 4 : 0);
        profile.jump_cost = 2.5f;
        profile.drop_cost = 1.5f;
        profile.blocked_flags = jps_test_random(&seed) & 1;

        // Burrowing monster: height differences don't matter
        if (trial % 8 == 7) {
            profile.step = JPS_HEIGHT_ANY;
        }

        TEST_TRUE(jps_heightfield_build(&ctx.grid, _jps_test_spans, &profile));
        edges += ctx.grid.edge_count;

        // Random walkable start + goal
        v3_int32 points[2];
        for (int32 p = 0; p < 2; ++p) {
            do {
                points[p] = {
                    (int32) (jps_test_random(&seed) % width),
                    (int32) (jps_test_random(&seed) % height),
                    (int32) (jps_test_random(&seed) % 2)
                };
            } while (!jps_grid_is_walkable(&ctx.grid, points[p].x, points[p].y, points[p].z));
        }

        const int32 count = jps_find_path(&ctx.search, &ctx.grid, points[0], points[1], _jps_test_points, ARRAY_COUNT(_jps_test_points));
        const f32 reference = jps_test_reference_cost(&ctx.grid, points[0], points[1]);

        if (reference < 0.0f) {
            errors += count != 0;
            continue;
        }

        ++found;
        errors += count == 0
            || !jps_test_path_is_valid(&ctx.grid, _jps_test_points, count, points[0], points[1], ctx.search.cost)
            || !jps_test_cost_equal(ctx.search.cost, reference);
    }

    TEST_EQUALS(errors, 0);
    TEST_GREATER_THAN(found, 40);

    // Layer changes / jumps / drops must actually exist
    TEST_GREATER_THAN(edges, 1000);

    buffer_free(&ctx.mem);
}

// Directed moves: dropping down a cliff is possible, climbing it depends on the jump height of the monster
static void test_jps_directional() {
    const int32 width = 40;
    const int32 height = 10;

    JpsTestContext ctx = {};
    jps_test_context_create(&ctx, width, height, 1);

    // Plateau (height 5) on the left, ground (height 0) on the right
    for (int32 y = 0; y < height; ++y) {
        for (int32 x = 0; x < width; ++x) {
            _jps_test_spans[y * width + x] = { (int16) (x < 20 ? 5 : 0), 1000, 0 };
        }
    }

    JpsMoveProfile walker = {};
    walker.height = 2;
    walker.step = 1;
    walker.jump_up = 1;
    walker.drop_down = 6;
    walker.jump_cost = 3.0f;
    walker.drop_cost = 2.0f;

    v3_int32 path[32];

    // Down: drop over the cliff
    jps_heightfield_build(&ctx.grid, _jps_test_spans, &walker);
    TEST_GREATER_THAN(jps_find_path(&ctx.search, &ctx.grid, {10, 5, 0}, {30, 5, 0}, path, ARRAY_COUNT(path)), 0);
    TEST_EQUALS_WITH_DELTA(ctx.search.cost, 19.0f + 2.0f, 0.001f);

    // Up: not possible
    TEST_EQUALS(jps_find_path(&ctx.search, &ctx.grid, {30, 5, 0}, {10, 5, 0}, path, ARRAY_COUNT(path)), 0);

    // Up with a ramp at the top border: walk to the ramp, up and back
    for (int32 x = 15; x < 25; ++x) {
        _jps_test_spans[x] = { (int16) oms_clamp(5 - (x - 19), 0, 5), 1000, 0 };
    }
    jps_heightfield_build(&ctx.grid, _jps_test_spans, &walker);
    TEST_GREATER_THAN(jps_find_path(&ctx.search, &ctx.grid, {30, 5, 0}, {10, 5, 0}, path, ARRAY_COUNT(path)), 0);
    TEST_GREATER_THAN(ctx.search.cost, 20.0f);
    TEST_TRUE(jps_test_cost_equal(ctx.search.cost, jps_test_reference_cost(&ctx.grid, {30, 5, 0}, {10, 5, 0})));

    // A monster that can jump 5 blocks takes the direct way up
    JpsMoveProfile jumper = walker;
    jumper.jump_up = 5;
    jps_heightfield_build(&ctx.grid, _jps_test_spans, &jumper);
    TEST_GREATER_THAN(jps_find_path(&ctx.search, &ctx.grid, {30, 5, 0}, {10, 5, 0}, path, ARRAY_COUNT(path)), 0);
    TEST_EQUALS_WITH_DELTA(ctx.search.cost, 19.0f + 3.0f, 0.001f);

    // A burrowing monster ignores the height difference completely
    JpsMoveProfile burrower = walker;
    burrower.step = JPS_HEIGHT_ANY;
    jps_heightfield_build(&ctx.grid, _jps_test_spans, &burrower);
    TEST_EQUALS(jps_find_path(&ctx.search, &ctx.grid, {30, 5, 0}, {10, 5, 0}, path, ARRAY_COUNT(path)), 2);
    TEST_EQUALS_WITH_DELTA(ctx.search.cost, 20.0f, 0.001f);

    // Blocked surface (e.g. water) depends on the profile as well
    for (int32 y = 0; y < height; ++y) {
        _jps_test_spans[y * width + 25].flags = 1;
    }
    burrower.blocked_flags = 1;
    jps_heightfield_build(&ctx.grid, _jps_test_spans, &burrower);
    TEST_EQUALS(jps_find_path(&ctx.search, &ctx.grid, {30, 5, 0}, {10, 5, 0}, path, ARRAY_COUNT(path)), 0);

    buffer_free(&ctx.mem);
}

static void test_jps_partial() {
    JpsTestContext ctx = {};
    jps_test_context_create(&ctx, 40, 40, 1);

    // Goal enclosed by walls
    uint8 walkable[40 * 40];
    memset(walkable, 1, sizeof(walkable));
    for (int32 i = 25; i <= 35; ++i) {
        walkable[25 * 40 + i] = 0;
        walkable[35 * 40 + i] = 0;
        walkable[i * 40 + 25] = 0;
        walkable[i * 40 + 35] = 0;
    }
    jps_test_grid_plain(&ctx.grid, walkable);

    v3_int32 path[32];
    TEST_EQUALS(jps_find_path(&ctx.search, &ctx.grid, {0, 0, 0}, {30, 30, 0}, path, ARRAY_COUNT(path)), 0);

    // Partial: path to the generated node (jump point) closest to the goal = a corner of the walls
    int32 count = jps_find_path(&ctx.search, &ctx.grid, {0, 0, 0}, {30, 30, 0}, path, ARRAY_COUNT(path), true);
    TEST_GREATER_THAN(count, 0);
    TEST_FALSE(ctx.search.goal_reached);
    TEST_LESSER_THAN(jps_octile(30 - path[count - 1].x, 30 - path[count - 1].y), 9.0f);
    TEST_TRUE(jps_test_path_is_valid(&ctx.grid, path, count, {0, 0, 0}, path[count - 1], ctx.search.cost));

    // Goal outside of the region (e.g. in the next region of a large world): clamped to the region border
    count = jps_find_path(&ctx.search, &ctx.grid, {0, 0, 0}, {39, 10, 0}, path, ARRAY_COUNT(path), true);
    TEST_GREATER_THAN(count, 0);
    TEST_TRUE(ctx.search.goal_reached);
    TEST_EQUALS(path[count - 1].x, 39);

    // Expansion budget
    ctx.search.max_expansions = 1;
    count = jps_find_path(&ctx.search, &ctx.grid, {0, 0, 0}, {30, 30, 0}, path, ARRAY_COUNT(path), true);
    TEST_GREATER_THAN(count, 0);
    TEST_EQUALS(ctx.search.expanded, 1);
    TEST_FALSE(ctx.search.goal_reached);

    buffer_free(&ctx.mem);
}

// The generation counter wraps around -> the nodes are reset, old data must not be used
static void test_jps_generation_wrap() {
    JpsTestContext ctx = {};
    jps_test_context_create(&ctx, 24, 24, 1);

    uint8 walkable[24 * 24];
    memset(walkable, 1, sizeof(walkable));
    jps_test_grid_plain(&ctx.grid, walkable);

    v3_int32 path[16];
    jps_find_path(&ctx.search, &ctx.grid, {0, 0, 0}, {20, 20, 0}, path, ARRAY_COUNT(path));

    ctx.search.generation = 0xFFFF;
    const int32 count = jps_find_path(&ctx.search, &ctx.grid, {0, 0, 0}, {20, 3, 0}, path, ARRAY_COUNT(path));
    TEST_EQUALS(ctx.search.generation, 1);
    TEST_TRUE(jps_test_path_is_valid(&ctx.grid, path, count, {0, 0, 0}, {20, 3, 0}, ctx.search.cost));
    TEST_EQUALS_WITH_DELTA(ctx.search.cost, jps_octile(20, 3), 0.001f);

    buffer_free(&ctx.mem);
}

static void test_jps_resize() {
    JpsTestContext ctx = {};
    jps_test_context_create(&ctx, 100, 70, 2);

    // Smaller grids in the same memory, the nodes of the previous searches must not matter
    const v3_int32 sizes[4] = { { 100, 70, 2 }, { 9, 70, 1 }, { 65, 3, 2 }, { 100, 70, 2 } };
    for (int32 i = 0; i < 4; ++i) {
        const int32 width = sizes[i].x;
        const int32 height = sizes[i].y;
        jps_grid_resize(&ctx.grid, width, height, sizes[i].z);
        jps_grid_clear(&ctx.grid);
        for (int32 y = 0; y < height; ++y)
        for (int32 x = 0; x < width; ++x) {
            // Wall with a gap at the bottom
            jps_grid_walkable_set(&ctx.grid, x, y, 0, x != 4 || y == height - 1);
        }
        jps_grid_links_default(&ctx.grid);
        jps_grid_finalize(&ctx.grid);

        v3_int32 path[16];
        const int32 count = jps_find_path(&ctx.search, &ctx.grid, { 0, 0, 0 }, { 8, 0, 0 }, path, 16);
        TEST_TRUE(count > 2 && ctx.search.goal_reached);

        // No corner cutting -> straight through the gap
        const f32 expected = 2.0f * jps_octile(3, height - 1) + 2.0f;
        TEST_EQUALS_WITH_DELTA(ctx.search.cost, expected, 0.01f);
    }

    buffer_free(&ctx.mem);
}

static void test_jps_path_expand() {
    const v3_int32 points[] = { {0, 0, 0}, {5, 3, 0}, {6, 3, 1}, {6, 5, 1} };
    v3_int32 cells[16];

    // 5 (diagonal first) + 1 (layer change) + 2
    const int32 count = jps_path_expand(points, ARRAY_COUNT(points), cells, ARRAY_COUNT(cells));
    TEST_EQUALS(count, 1 + 5 + 1 + 2);
    TEST_EQUALS(cells[3].x, 3);
    TEST_EQUALS(cells[3].y, 3);
    TEST_EQUALS(cells[6].z, 1);
    TEST_EQUALS(cells[count - 1].x, 6);
    TEST_EQUALS(cells[count - 1].y, 5);

    // Too small -> required capacity
    TEST_EQUALS(jps_path_expand(points, ARRAY_COUNT(points), cells, 4), 9);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main PathfindingJpsTest
#endif

int main() {
    TEST_INIT(256);

    TEST_RUN(test_jps_open_grid);
    TEST_RUN(test_jps_blocked);
    TEST_RUN(test_jps_capacity);
    TEST_RUN(test_jps_random_plain);
    TEST_RUN(test_jps_random_heightfield);
    TEST_RUN(test_jps_directional);
    TEST_RUN(test_jps_partial);
    TEST_RUN(test_jps_generation_wrap);
    TEST_RUN(test_jps_resize);
    TEST_RUN(test_jps_path_expand);

    TEST_FINALIZE();

    return 0;
}
