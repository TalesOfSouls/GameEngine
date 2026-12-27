/**
 * Cloth (flag, banner, sheet) that hangs from its attachment and is moved by the wind
 *
 * The settings are the entity state of the object (ClothState)
 * The size is the scale of the object, the cloth hangs in the xy plane of the object
 *
 * The cloth is a grid of nodes that are connected by distance constraints. The node positions are relative to the object
 * and use the axes of the world, a moved map window or a moved object doesn't disturb the simulation.
 * Only the renderer simulates it: every node becomes a skinning matrix of the model (assets/objects/cloth*.modeltxt), this
 * way the depth + shadow passes don't need to know anything about cloth.
 *
 * The cloth doesn't collide with the terrain, other objects or itself.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PHYSICS_CLOTH_H
#define COMS_PHYSICS_CLOTH_H

#include "../stdlib/Stdlib.h"
#include "../math/matrix/Quaternion.h"
#include "../utils/RandomUtils.h"

// Where the cloth is held, stored in the map files -> only append
enum ClothAttachment : byte {
    // Banner, curtain
    CLOTH_ATTACHMENT_TOP,

    // Flag, the pole is on the -x side of the object
    CLOTH_ATTACHMENT_SIDE,

    // Laundry, sheet
    CLOTH_ATTACHMENT_CORNERS,

    CLOTH_ATTACHMENT_COUNT,
};

// Number of vertices, stored in the map files -> only append
// CLOTH_GRIDS contains the simulated nodes, a cloth with fewer vertices is also cheaper to simulate
enum ClothDetail : byte {
    // 0 = cloths of older maps
    CLOTH_DETAIL_425,
    CLOTH_DETAIL_117,
    CLOTH_DETAIL_35,
    CLOTH_DETAIL_12,
    CLOTH_DETAIL_6,

    CLOTH_DETAIL_COUNT,
};

struct ClothState {
    // @type ClothAttachment
    byte attachment;

    // 1 = the wind of the weather moves the cloth, 0 = the own wind of the cloth replaces it
    byte weather_wind;

    // @type ClothDetail
    byte detail;
    byte reserved[1];

    // sRGB 0xRRGGBB
    uint32 color;

    // Part of the wind speed that reaches the cloth, 0 = no wind (e.g. indoors), 1 = all of it, more = stronger than the weather
    f32 wind_influence;

    // Mass per area, the wind moves a heavy cloth less [kg/m^2]
    f32 weight;

    // Resistance against folds (0.0 = silk - 1.0 = canvas)
    f32 stiffness;

    // Strength of the waves in the wind (0.0 - 1.0)
    f32 flutter;

    // Own wind, only used without weather_wind [world units/s] + direction [degrees]
    f32 wind;
    f32 wind_direction;
};

// Nodes of the largest grid
#define CLOTH_COLUMNS_MAX 9
#define CLOTH_ROWS_MAX 13
#define CLOTH_NODES_MAX (CLOTH_COLUMNS_MAX * CLOTH_ROWS_MAX)

struct ClothGrid {
    int32 columns;
    int32 rows;
};

// Simulated nodes, node = row * columns + column, the first row is the lower edge
// Index = ClothDetail, the first model has additional vertices between the nodes, the others one vertex per node
// WARNING: The skins of the cloth*.modeltxt files use the same grids + size
static CONSTEXPR ClothGrid CLOTH_GRIDS[CLOTH_DETAIL_COUNT] = {
    { CLOTH_COLUMNS_MAX, CLOTH_ROWS_MAX },
    { 9, 13 },
    { 5, 7 },
    { 3, 4 },
    { 2, 3 },
};

// Size of the model at scale 1 [world units]
#define CLOTH_WIDTH 1.0f
#define CLOTH_HEIGHT 1.5f

// Simulation steps per second, many small steps need fewer iterations than a few large ones
// The renderer interpolates between the last two steps, the rate doesn't have to match the frame rate
#define CLOTH_STEP_RATE 120
#define CLOTH_ITERATIONS 2

// Max. steps per frame, below 15 fps the cloth moves in slow motion
#define CLOTH_STEPS_MAX 8

// A new cloth is simulated for this many steps before it is visible for the first time, otherwise it would fall into place
#define CLOTH_WARMUP_STEPS 180

#define CLOTH_GRAVITY 9.81f

// 0.5 * density of the air * drag coefficient, across + along the surface
#define CLOTH_DRAG 0.72f
#define CLOTH_FRICTION 0.04f

// Part of the speed that is lost per second (friction inside of the fabric)
#define CLOTH_DAMPING 0.6f

// Fastest node [world units/s]
#define CLOTH_SPEED_MAX 40.0f

// The waves of the wind are this long [world units] + move with this part of its speed
#define CLOTH_WAVE_LENGTH 1.3f
#define CLOTH_WAVE_SPEED 0.6f

// Added to the radius of the bounding sphere [world units]
#define CLOTH_BOUNDS_MARGIN 0.05f

// A cloth that hangs from two corners sags between them
#define CLOTH_CORNER_DISTANCE 0.92f

// Placed cloth with the values the renderer needs
struct Cloth {
    // Object id
    uint64 id;

    // Quaternion (x, y, z, w)
    f32 rotation[4];

    // [world units]
    f32 width;
    f32 height;

    // Grid of the nodes (CLOTH_GRIDS)
    int32 columns;
    int32 rows;

    // Linear
    f32 color[3];

    ClothState state;
};

struct ClothSimulation {
    // Object id, 0 = unused
    uint64 id;

    // Grid of the nodes, the simulation starts again if the detail of the cloth is changed
    int32 columns;
    int32 rows;

    // Time of the last frame that needed the cloth [s] + number of its last step
    f64 time;
    int64 step;

    // Position of the frame between the last two steps (0.0 = previous, 1.0 = position)
    f32 blend;

    // Phase of the waves in the wind
    f32 phase;

    // Remaining steps until the cloth hangs in the wind, 0 = follows the time of the frames
    int32 warmup;

    // Relative to the object position, the difference to the previous step is the velocity
    v3_f32 position[CLOTH_NODES_MAX];
    v3_f32 previous[CLOTH_NODES_MAX];
};

/**
 * Wind that reaches a cloth
 *
 * @param const Cloth*  cloth   Cloth
 * @param const f32*    weather Wind of the weather (x, z) [world units/s]
 * @param f32*          wind    Output: x, z [world units/s]
 *
 * @return void
 */
inline
void cloth_wind(const Cloth* const __restrict cloth, const f32 weather[2], f32 wind[2]) NO_EXCEPT
{
    if (cloth->state.weather_wind) {
        wind[0] = weather[0];
        wind[1] = weather[1];
    } else {
        SINCOSF(cloth->state.wind_direction * (OMS_PI_F32 / 180.0f), wind[0], wind[1]);
        wind[0] *= cloth->state.wind;
        wind[1] *= cloth->state.wind;
    }

    wind[0] *= cloth->state.wind_influence;
    wind[1] *= cloth->state.wind_influence;
}

/**
 * Position of a node without gravity + wind
 *
 * @param const Cloth*  cloth   Cloth
 * @param int32         column  Column
 * @param int32         row     Row
 *
 * @return v3_f32 Relative to the object position
 */
inline
v3_f32 cloth_node_rest(const Cloth* const cloth, int32 column, int32 row) NO_EXCEPT
{
    f32 x = ((f32) column / (f32) (cloth->columns - 1) - 0.5f) * cloth->width;
    if (cloth->state.attachment == CLOTH_ATTACHMENT_CORNERS) {
        x *= CLOTH_CORNER_DISTANCE;
    }

    const quaternion rotation = { cloth->rotation[0], cloth->rotation[1], cloth->rotation[2], cloth->rotation[3] };

    return quat_rotate_vec3(rotation, { x, (f32) row / (f32) (cloth->rows - 1) * cloth->height, 0.0f });
}

/**
 * Checks if a node is held by the attachment
 *
 * @param const Cloth*  cloth   Cloth
 * @param int32         column  Column
 * @param int32         row     Row
 *
 * @return bool
 */
FORCE_INLINE
bool cloth_node_is_fixed(const Cloth* const cloth, int32 column, int32 row) NO_EXCEPT
{
    const int32 attachment = cloth->state.attachment;
    if (attachment == CLOTH_ATTACHMENT_SIDE) {
        return column == 0;
    }

    return row == cloth->rows - 1
        && (attachment == CLOTH_ATTACHMENT_TOP || column == 0 || column == cloth->columns - 1);
}

/**
 * Sphere that contains the cloth for every wind (culling)
 *
 * @param const Cloth*  cloth   Cloth
 * @param f32*          center  Output: relative to the object position
 *
 * @return f32 Radius
 */
inline
f32 cloth_bounds(const Cloth* const __restrict cloth, f32 center[3]) NO_EXCEPT
{
    // The nodes can't be farther away from the center of the attachment than the opposite corner
    const bool is_side = cloth->state.attachment == CLOTH_ATTACHMENT_SIDE;
    const quaternion rotation = { cloth->rotation[0], cloth->rotation[1], cloth->rotation[2], cloth->rotation[3] };
    const v3_f32 middle = quat_rotate_vec3(
        rotation, { is_side ? -0.5f * cloth->width : 0.0f, is_side ? 0.5f * cloth->height : cloth->height, 0.0f }
    );
    center[0] = middle.x;
    center[1] = middle.y;
    center[2] = middle.z;

    const f32 x = is_side ? cloth->width : 0.5f * cloth->width;
    const f32 y = is_side ? 0.5f * cloth->height : cloth->height;

    // The fabric is a bit elastic, very small cloths can be moved farther than that by a single step
    return 1.1f * sqrtf(x * x + y * y) + CLOTH_BOUNDS_MARGIN;
}

/**
 * Moves two nodes towards their rest distance
 *
 * @param v3_f32*       position    Nodes
 * @param const f32*    mobility    0 = the node is fixed, 1 = it can move
 * @param int32         a           First node
 * @param int32         b           Second node
 * @param f32           rest        Rest distance
 * @param f32           stiffness   Part of the error that is corrected (0.0 - 1.0)
 *
 * @return void
 */
FORCE_INLINE
void cloth_constraint(
    v3_f32* const __restrict position, const f32* const __restrict mobility,
    int32 a, int32 b, f32 rest, f32 stiffness
) NO_EXCEPT
{
    const f32 weight = mobility[a] + mobility[b];
    const f32 x = position[b].x - position[a].x;
    const f32 y = position[b].y - position[a].y;
    const f32 z = position[b].z - position[a].z;
    const f32 length2 = x * x + y * y + z * z;
    if (weight <= 0.0f || length2 < 1.0e-12f) {
        return;
    }

    const f32 correction = stiffness * (1.0f - rest / sqrtf(length2)) / weight;
    const f32 correction_a = correction * mobility[a];
    const f32 correction_b = correction * mobility[b];
    position[a].x += x * correction_a;
    position[a].y += y * correction_a;
    position[a].z += z * correction_a;
    position[b].x -= x * correction_b;
    position[b].y -= y * correction_b;
    position[b].z -= z * correction_b;
}

/**
 * Limits the distance of a node to a fixed node, otherwise a few iterations can't stop a strong wind from stretching the cloth
 *
 * @param v3_f32*   position    Nodes
 * @param int32     fixed       Fixed node
 * @param int32     node        Node
 * @param f32       distance    Max. distance
 *
 * @return void
 */
FORCE_INLINE
void cloth_tether(v3_f32* const position, int32 fixed, int32 node, f32 distance) NO_EXCEPT
{
    const v3_f32 origin = position[fixed];
    const f32 x = position[node].x - origin.x;
    const f32 y = position[node].y - origin.y;
    const f32 z = position[node].z - origin.z;
    const f32 length2 = x * x + y * y + z * z;
    if (length2 > distance * distance) {
        const f32 factor = distance / sqrtf(length2);
        position[node] = { origin.x + x * factor, origin.y + y * factor, origin.z + z * factor };
    }
}

/**
 * Directions of the surface at a node
 *
 * @param const v3_f32* position    Nodes
 * @param int32         columns     Columns of the grid
 * @param int32         rows        Rows of the grid
 * @param int32         column      Column
 * @param int32         row         Row
 * @param v3_f32*       right       Output: along the row, normalized
 * @param v3_f32*       up          Output: perpendicular to the other two, normalized
 * @param v3_f32*       normal      Output: front side, normalized
 *
 * @return void
 */
inline
void cloth_node_axes(
    const v3_f32* const position, int32 columns, int32 rows, int32 column, int32 row,
    v3_f32* const __restrict right, v3_f32* const __restrict up, v3_f32* const __restrict normal
) NO_EXCEPT
{
    const int32 node = row * columns + column;
    const v3_f32 left_node = position[column > 0 ? node - 1 : node];
    const v3_f32 right_node = position[column < columns - 1 ? node + 1 : node];
    const v3_f32 lower_node = position[row > 0 ? node - columns : node];
    const v3_f32 upper_node = position[row < rows - 1 ? node + columns : node];

    const v3_f32 x = { right_node.x - left_node.x, right_node.y - left_node.y, right_node.z - left_node.z };
    const v3_f32 y = { upper_node.x - lower_node.x, upper_node.y - lower_node.y, upper_node.z - lower_node.z };
    const v3_f32 z = vec3_cross(x, y);

    const f32 length_x = sqrtf(vec3_dot(x, x));
    const f32 length_z = sqrtf(vec3_dot(z, z));
    if (length_x < 1.0e-6f || length_z < 1.0e-9f) {
        // Folded to a line, the direction doesn't matter
        *right = { 1.0f, 0.0f, 0.0f };
        *up = { 0.0f, 1.0f, 0.0f };
        *normal = { 0.0f, 0.0f, 1.0f };

        return;
    }

    *right = { x.x / length_x, x.y / length_x, x.z / length_x };
    *normal = { z.x / length_z, z.y / length_z, z.z / length_z };
    *up = vec3_cross(*normal, *right);
}

/**
 * Simulates one step of 1 / CLOTH_STEP_RATE seconds
 *
 * @param ClothSimulation*  simulation  Simulation
 * @param const Cloth*      cloth       Cloth
 * @param const v3_f32*     air         Movement of the air per node [world units/s]
 * @param const f32*        mobility    0 = the node is fixed, 1 = it can move
 *
 * @return void
 */
inline
void cloth_step(
    ClothSimulation* const __restrict simulation,
    const Cloth* const __restrict cloth,
    const v3_f32* const __restrict air,
    const f32* const __restrict mobility
) NO_EXCEPT
{
    CONSTEXPR f32 dt = 1.0f / (f32) CLOTH_STEP_RATE;
    const int32 columns = cloth->columns;
    const int32 rows = cloth->rows;
    const int32 nodes = columns * rows;

    v3_f32* const position = simulation->position;
    v3_f32* const previous = simulation->previous;

    // The mass per area of a heavy fabric reduces the effect of the air, not the one of gravity
    const f32 drag = CLOTH_DRAG * dt / cloth->state.weight;
    const f32 friction = CLOTH_FRICTION * dt / cloth->state.weight;
    CONSTEXPR f32 damping = 1.0f - CLOTH_DAMPING * dt;

    v3_f32 velocity[CLOTH_NODES_MAX];
    for (int32 row = 0; row < rows; ++row)
    for (int32 column = 0; column < columns; ++column) {
        const int32 node = row * columns + column;
        if (mobility[node] <= 0.0f) {
            velocity[node] = {};
            continue;
        }

        v3_f32 v = {
            (position[node].x - previous[node].x) * (damping / dt),
            (position[node].y - previous[node].y) * (damping / dt),
            (position[node].z - previous[node].z) * (damping / dt)
        };

        v3_f32 right;
        v3_f32 up;
        v3_f32 normal;
        cloth_node_axes(position, columns, rows, column, row, &right, &up, &normal);

        // The force grows with the square of the speed. x / (1 + x) = implicit integration, the air can never accelerate
        // the cloth beyond its own speed, no matter how light the cloth or how strong the wind is
        const v3_f32 relative = { air[node].x - v.x, air[node].y - v.y, air[node].z - v.z };
        const f32 across = vec3_dot(relative, normal);
        const f32 push = drag * fabsf(across);
        const f32 pressure = across * push / (1.0f + push);
        const f32 pull = friction * sqrtf(vec3_dot(relative, relative));
        const f32 along = pull / (1.0f + pull);

        v.x += normal.x * pressure + (relative.x - normal.x * across) * along;
        v.y += normal.y * pressure + (relative.y - normal.y * across) * along - CLOTH_GRAVITY * dt;
        v.z += normal.z * pressure + (relative.z - normal.z * across) * along;

        const f32 speed2 = vec3_dot(v, v);
        const f32 limit = speed2 > CLOTH_SPEED_MAX * CLOTH_SPEED_MAX ? CLOTH_SPEED_MAX / sqrtf(speed2) : 1.0f;
        velocity[node] = { v.x * limit, v.y * limit, v.z * limit };
    }

    // Separate loop, the axes of all nodes have to come from the same positions
    for (int32 node = 0; node < nodes; ++node) {
        previous[node] = position[node];
        position[node].x += velocity[node].x * dt;
        position[node].y += velocity[node].y * dt;
        position[node].z += velocity[node].z * dt;
    }

    const f32 rest_x = cloth->width / (f32) (columns - 1);
    const f32 rest_y = cloth->height / (f32) (rows - 1);
    const f32 rest_diagonal = sqrtf(rest_x * rest_x + rest_y * rest_y);
    const f32 bend = cloth->state.stiffness * cloth->state.stiffness;

    for (int32 iteration = 0; iteration < CLOTH_ITERATIONS; ++iteration) {
        // From the top to the bottom, most of the load hangs on the upper nodes
        for (int32 row = rows - 1; row >= 0; --row)
        for (int32 column = 0; column < columns; ++column) {
            const int32 node = row * columns + column;
            if (column + 1 < columns) {
                cloth_constraint(position, mobility, node, node + 1, rest_x, 1.0f);
            }

            if (row > 0) {
                cloth_constraint(position, mobility, node, node - columns, rest_y, 1.0f);

                // Without the diagonals the cloth could collapse sideways
                if (column + 1 < columns) {
                    cloth_constraint(position, mobility, node, node - columns + 1, rest_diagonal, 0.3f);
                    cloth_constraint(position, mobility, node + 1, node - columns, rest_diagonal, 0.3f);
                }
            }

            if (bend > 0.0f && column + 2 < columns) {
                cloth_constraint(position, mobility, node, node + 2, 2.0f * rest_x, bend);
            }

            if (bend > 0.0f && row > 1) {
                cloth_constraint(position, mobility, node, node - 2 * columns, 2.0f * rest_y, bend);
            }
        }
    }

    const int32 attachment = cloth->state.attachment;
    for (int32 row = 0; row < rows; ++row)
    for (int32 column = 0; column < columns; ++column) {
        const int32 node = row * columns + column;
        if (mobility[node] <= 0.0f) {
            continue;
        }

        const f32 down = (f32) (rows - 1 - row) * rest_y;
        const f32 side = (f32) column * rest_x;
        if (attachment == CLOTH_ATTACHMENT_SIDE) {
            cloth_tether(position, row * columns, node, side);
        } else if (attachment == CLOTH_ATTACHMENT_TOP) {
            cloth_tether(position, (rows - 1) * columns + column, node, down);
        } else {
            const f32 other = cloth->width - side;
            cloth_tether(position, (rows - 1) * columns, node, sqrtf(down * down + side * side));
            cloth_tether(position, rows * columns - 1, node, sqrtf(down * down + other * other));
        }
    }
}

/**
 * Simulates the cloth up to the time of the frame
 *
 * @param ClothSimulation*  simulation  Simulation of this or another cloth (starts again)
 * @param const Cloth*      cloth       Cloth
 * @param const f32*        weather     Current wind of the weather (x, z) [world units/s]
 * @param f64               now         Time [s]
 * @param int32*            budget      Warm up steps that are left for all cloths of the frame, the rest of the
 *                                              warm up is done by the next frames, NULL = the whole warm up at once
 *
 * @return void
 */
inline
void cloth_update(
    ClothSimulation* const __restrict simulation,
    const Cloth* const __restrict cloth,
    const f32 weather[2],
    f64 now,
    int32* const __restrict budget = NULL
) NO_EXCEPT
{
    const int32 columns = cloth->columns;
    const int32 rows = cloth->rows;
    const int32 nodes = columns * rows;

    const int64 step = (int64) (now * (f64) CLOTH_STEP_RATE);
    int32 steps = (int32) oms_clamp(step - simulation->step, (int64) 0, (int64) CLOTH_STEPS_MAX);

    if (simulation->id != cloth->id || simulation->columns != columns || simulation->rows != rows) {
        simulation->id = cloth->id;
        simulation->columns = columns;
        simulation->rows = rows;
        simulation->warmup = CLOTH_WARMUP_STEPS;

        // The cloths don't move in sync
        simulation->phase = (f32) (rand_hash((uint32) cloth->id) & 0xFFFF) * (OMS_TWO_PI_F32 / 65536.0f);

        for (int32 node = 0; node < nodes; ++node) {
            simulation->position[node] = cloth_node_rest(cloth, node % columns, node / columns);
            simulation->previous[node] = simulation->position[node];
        }
    }

    if (simulation->warmup) {
        steps = budget ? oms_min(simulation->warmup, *budget) : simulation->warmup;
        simulation->warmup -= steps;
        if (budget) {
            *budget -= steps;
        }
    }

    simulation->time = now;
    simulation->step = step;
    simulation->blend = (f32) (now * (f64) CLOTH_STEP_RATE - (f64) step);

    // The object can be moved, rotated + scaled at any time, the other nodes follow the fixed ones
    f32 mobility[CLOTH_NODES_MAX];
    for (int32 node = 0; node < nodes; ++node) {
        const int32 column = node % columns;
        const int32 row = node / columns;
        const bool is_fixed = cloth_node_is_fixed(cloth, column, row);
        mobility[node] = is_fixed ? 0.0f : 1.0f;
        if (is_fixed) {
            simulation->position[node] = cloth_node_rest(cloth, column, row);
            simulation->previous[node] = simulation->position[node];
        }
    }

    f32 wind[2];
    cloth_wind(cloth, weather, wind);
    const f32 speed = sqrtf(wind[0] * wind[0] + wind[1] * wind[1]);
    const f32 direction[2] = { speed > 0.0f ? wind[0] / speed : 0.0f, speed > 0.0f ? wind[1] / speed : 0.0f };
    CONSTEXPR f32 wave = OMS_TWO_PI_F32 / CLOTH_WAVE_LENGTH;

    // The air changes slowly compared to the steps, one evaluation for all steps of a frame is enough.
    // The warm up has no frames, it is split into parts of the same size
    while (steps > 0) {
        const int32 count = oms_min(steps, CLOTH_STEPS_MAX);
        steps -= count;

        // Accumulated, a phase that is calculated from the time would jump with every change of the wind
        simulation->phase += wave * CLOTH_WAVE_SPEED * speed * (f32) count / (f32) CLOTH_STEP_RATE;
        if (simulation->phase > 64.0f * OMS_TWO_PI_F32) {
            simulation->phase -= 64.0f * OMS_TWO_PI_F32;
        }

        // Waves that travel with the wind: they change its strength + push the cloth to the side and up
        v3_f32 air[CLOTH_NODES_MAX];
        const f32 turbulence = cloth->state.flutter * speed;
        for (int32 node = 0; node < nodes; ++node) {
            const v3_f32 p = simulation->position[node];
            const f32 travel = (p.x * direction[0] + p.z * direction[1]) * wave - simulation->phase;

            // Whole factors of the phase, otherwise the waves jump when it starts again
            const f32 gust = 0.4f * turbulence * sinf(travel + p.y * 1.7f);
            const f32 side = 0.5f * turbulence * sinf(2.0f * travel + p.y * 2.3f + 1.0f);
            const f32 lift = 0.25f * turbulence * sinf(travel + p.y * 3.1f + 2.0f);
            air[node] = {
                wind[0] + direction[0] * gust - direction[1] * side,
                lift,
                wind[1] + direction[1] * gust + direction[0] * side
            };
        }

        for (int32 i = 0; i < count; ++i) {
            cloth_step(simulation, cloth, air, mobility);
        }
    }
}

/**
 * Finds the simulation of a cloth, a new cloth replaces the one that wasn't needed for the longest time
 *
 * @param ClothSimulation*  simulations Simulations
 * @param int32             count       Number of simulations
 * @param uint64            id          Object id
 * @param f64               now         Time of the frame [s]
 *
 * @return ClothSimulation* NULL = all of them are already used by this frame
 */
inline
ClothSimulation* cloth_simulation_find(ClothSimulation* const simulations, int32 count, uint64 id, f64 now) NO_EXCEPT
{
    ClothSimulation* oldest = NULL;
    for (int32 i = 0; i < count; ++i) {
        ClothSimulation* const simulation = &simulations[i];
        if (simulation->id == id) {
            return simulation;
        }

        if ((!simulation->id || simulation->time != now) && (!oldest || simulation->time < oldest->time)) {
            oldest = simulation;
        }
    }

    return oldest;
}

/**
 * Skinning matrices of the nodes: model space without scale + rotation -> position relative to the object
 *
 * @param const ClothSimulation*    simulation  Simulation
 * @param const Cloth*              cloth       Cloth
 * @param f32*                      matrices    Output: one column major 4x4 matrix per node
 *
 * @return void
 */
inline
void cloth_matrices(
    const ClothSimulation* const __restrict simulation,
    const Cloth* const __restrict cloth,
    f32* const __restrict matrices
) NO_EXCEPT
{
    const int32 columns = cloth->columns;
    const int32 rows = cloth->rows;
    const int32 nodes = columns * rows;
    const f32 scale_x = cloth->width / CLOTH_WIDTH;
    const f32 scale_y = cloth->height / CLOTH_HEIGHT;

    v3_f32 position[CLOTH_NODES_MAX];
    for (int32 node = 0; node < nodes; ++node) {
        const v3_f32 from = simulation->previous[node];
        const v3_f32 to = simulation->position[node];
        position[node] = {
            from.x + (to.x - from.x) * simulation->blend,
            from.y + (to.y - from.y) * simulation->blend,
            from.z + (to.z - from.z) * simulation->blend
        };
    }

    for (int32 row = 0; row < rows; ++row)
    for (int32 column = 0; column < columns; ++column) {
        const int32 node = row * columns + column;

        v3_f32 right;
        v3_f32 up;
        v3_f32 normal;
        cloth_node_axes(position, columns, rows, column, row, &right, &up, &normal);

        // Position of the node in the model, it has no depth
        const f32 x = ((f32) column / (f32) (columns - 1) - 0.5f) * CLOTH_WIDTH;
        const f32 y = (f32) row / (f32) (rows - 1) * CLOTH_HEIGHT;

        f32* const m = &matrices[node * 16];
        for (int32 i = 0; i < 3; ++i) {
            m[i] = right.vec[i] * scale_x;
            m[4 + i] = up.vec[i] * scale_y;
            m[8 + i] = normal.vec[i];
            m[12 + i] = position[node].vec[i] - m[i] * x - m[4 + i] * y;
        }
        m[3] = 0.0f;
        m[7] = 0.0f;
        m[11] = 0.0f;
        m[15] = 1.0f;
    }
}

#endif
