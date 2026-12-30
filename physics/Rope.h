/**
 * Placeable ropes + chains: one end with a weight or both ends are attached, the simulation is in Chain.h
 *
 * Every segment is one skinning matrix (rope_matrices), the last matrix is the weight. The models have to use the same
 * segments: ROPE_LENGTH long, the weight of ROPE_BODY_SIZE hangs below, bottom center = origin, 1 unit = 1 world unit.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PHYSICS_ROPE_H
#define COMS_PHYSICS_ROPE_H

#include "../stdlib/Stdlib.h"
#include "../math/matrix/Quaternion.h"
#include "Chain.h"

// The values are stored in the map files, new ones are only appended
enum RopeAttachment : byte {
    // The upper end, it can swing into all directions
    ROPE_ATTACHMENT_END,

    // The upper end with a hinge, it only swings to the front + back
    ROPE_ATTACHMENT_HINGE,

    // Both ends at the same height, without a weight
    ROPE_ATTACHMENT_BOTH,

    ROPE_ATTACHMENT_COUNT,
};

enum RopeStyle : byte {
    ROPE_STYLE_ROPE,
    ROPE_STYLE_CHAIN,
    ROPE_STYLE_COUNT,
};

struct RopeState {
    // @type RopeAttachment
    byte attachment;

    // @type RopeStyle
    byte style;

    // 1 = the wind of the weather moves the rope, 0 = the own wind of the rope replaces it
    byte weather_wind;
    byte reserved[1];

    // Coefficients (Chain::weight + drag): the wind moves a heavy rope less, one with more drag stronger
    f32 weight;
    f32 drag;

    // Part of the wind speed that reaches the rope, 0 = no wind
    f32 wind_influence;

    // Both ends attached: part of the length that is longer than the distance between the ends
    f32 slack;

    // Own wind, only used without weather_wind [world units/s] + direction [degrees]
    f32 wind;
    f32 wind_direction;
};
static_assert(sizeof(RopeState) == 28, "The state is stored in the map files, new fields are only appended");

// Size of the model [world units]
#define ROPE_LENGTH 1.5f
#define ROPE_BODY_SIZE 0.3f
#define ROPE_HEIGHT (ROPE_LENGTH + ROPE_BODY_SIZE)

#define ROPE_SEGMENTS 12

// Matrices: segments + weight
#define ROPE_BONES (ROPE_SEGMENTS + 1)

// Max. angle to the vertical with one attached end [radians]
#define ROPE_ANGLE_MAX 1.4f

static_assert(ROPE_SEGMENTS <= CHAIN_LINKS_MAX, "A rope needs one link per segment");

struct Rope {
    uint64 id;
    f32 position[3];
    f32 rotation[4];

    // Thickness + length
    f32 scale[2];
    RopeState state;
};

/**
 * Distance between both ends of an attached rope with the scale 1
 */
FORCE_INLINE
f32 rope_span(f32 slack) NO_EXCEPT
{
    return ROPE_LENGTH * (1.0f - oms_clamp(slack, 0.01f, 0.9f));
}

/**
 * Chain of a rope for the simulation
 *
 * @param const Rope*   rope    Rope
 * @param Chain*        chain   Output
 *
 * @return void
 */
inline
void rope_chain(const Rope* const __restrict rope, Chain* const __restrict chain) NO_EXCEPT
{
    const quaternion rotation = { rope->rotation[0], rope->rotation[1], rope->rotation[2], rope->rotation[3] };
    const bool has_end = rope->state.attachment == ROPE_ATTACHMENT_BOTH;
    const f32 half = has_end ? 0.5f * rope_span(rope->state.slack) * rope->scale[1] : 0.0f;
    const v3_f32 start = quat_rotate_vec3(rotation, { -half, ROPE_HEIGHT * rope->scale[1], 0.0f });
    const v3_f32 end = quat_rotate_vec3(rotation, { half, ROPE_HEIGHT * rope->scale[1], 0.0f });

    *chain = {};
    chain->id = rope->id;
    chain->pivot = { rope->position[0] + start.x, rope->position[1] + start.y, rope->position[2] + start.z };
    chain->end = { end.x - start.x, end.y - start.y, end.z - start.z };
    chain->has_end = has_end;
    chain->down = { 0.0f, -1.0f, 0.0f };
    if (rope->state.attachment == ROPE_ATTACHMENT_HINGE) {
        chain->axis = quat_rotate_vec3(rotation, { 1.0f, 0.0f, 0.0f });
    }

    // Without a weight the last segment of the chain is a part of the rope
    chain->links = ROPE_SEGMENTS - (has_end ? 1 : 0);
    chain->link_length = ROPE_LENGTH / (f32) ROPE_SEGMENTS * rope->scale[1];
    chain->body_length = has_end ? chain->link_length : 0.5f * ROPE_BODY_SIZE * rope->scale[1];
    chain->weight = oms_max(rope->state.weight, 0.01f);
    chain->drag = rope->state.drag;
    chain->wind = rope->state.wind_influence;
    chain->angle = ROPE_ANGLE_MAX;
}

/**
 * Wind that moves the rope
 *
 * @param const RopeState*  state   Settings
 * @param const f32*        weather Current wind of the weather (x, z) [world units/s]
 * @param f32*              wind    Output (x, z), without the wind influence [world units/s]
 *
 * @return void
 */
inline
void rope_wind(const RopeState* const __restrict state, const f32 weather[2], f32 wind[2]) NO_EXCEPT
{
    if (state->weather_wind) {
        wind[0] = weather[0];
        wind[1] = weather[1];

        return;
    }

    // Same direction as the own wind of a cloth
    SINCOSF(state->wind_direction * (OMS_PI_F32 / 180.0f), wind[0], wind[1]);
    wind[0] *= state->wind;
    wind[1] *= state->wind;
}

/**
 * Sphere around every place the wind can move the rope to
 *
 * @param const Rope*   rope    Rope
 * @param f32*          center  Output: relative to the position of the rope
 *
 * @return f32 Radius
 */
inline
f32 rope_bounds(const Rope* const __restrict rope, f32 center[3]) NO_EXCEPT
{
    const quaternion rotation = { rope->rotation[0], rope->rotation[1], rope->rotation[2], rope->rotation[3] };
    const v3_f32 top = quat_rotate_vec3(rotation, { 0.0f, ROPE_HEIGHT * rope->scale[1], 0.0f });
    memcpy(center, top.vec, sizeof(top.vec));

    // The largest weight is bigger than the one of the model
    return (ROPE_LENGTH + 2.0f * ROPE_BODY_SIZE) * oms_max(rope->scale[0], rope->scale[1]);
}

/**
 * Size of the weight, a heavy one is also larger
 */
FORCE_INLINE
f32 rope_body_scale(f32 weight) NO_EXCEPT
{
    return oms_clamp(cbrtf(weight), 0.5f, 1.8f);
}

/**
 * Skinning matrices of the segments + the weight: model space -> position relative to the rope
 *
 * @param const Rope*   rope        Rope
 * @param const v3_f32* nodes       Positions of the nodes relative to the pivot (Chain::links + 2)
 * @param f32*          matrices    Output: ROPE_BONES column major 4x4 matrices, already contain the rotation + scale
 *
 * @return void
 */
inline
void rope_matrices(
    const Rope* const __restrict rope, const v3_f32* const __restrict nodes, f32* const __restrict matrices
) NO_EXCEPT
{
    const quaternion rotation = { rope->rotation[0], rope->rotation[1], rope->rotation[2], rope->rotation[3] };
    const v3_f32 axes[3] = {
        quat_rotate_vec3(rotation, { 1.0f, 0.0f, 0.0f }),
        quat_rotate_vec3(rotation, { 0.0f, 1.0f, 0.0f }),
        quat_rotate_vec3(rotation, { 0.0f, 0.0f, 1.0f })
    };
    // Position of the pivot, see rope_chain()
    const bool has_body = rope->state.attachment != ROPE_ATTACHMENT_BOTH;
    const f32 half = has_body ? 0.0f : 0.5f * rope_span(rope->state.slack) * rope->scale[1];
    const v3_f32 start = quat_rotate_vec3(rotation, { -half, ROPE_HEIGHT * rope->scale[1], 0.0f });

    const v3_f32 down = { -axes[1].x, -axes[1].y, -axes[1].z };
    CONSTEXPR f32 SEGMENT = ROPE_LENGTH / (f32) ROPE_SEGMENTS;

    memset(matrices, 0, sizeof(f32) * 16 * ROPE_BONES);
    for (int32 i = 0; i < ROPE_BONES; ++i) {
        f32* const m = &matrices[i * 16];
        m[15] = 1.0f;

        const bool is_body = i == ROPE_SEGMENTS;
        const v3_f32 from = nodes[i];
        for (int32 j = 0; j < 3; ++j) {
            m[12 + j] = start.vec[j] + from.vec[j];
        }

        // All vertices of a hidden weight are at the end of the rope
        if (is_body && !has_body) {
            break;
        }

        v3_f32 d = { nodes[i + 1].x - from.x, nodes[i + 1].y - from.y, nodes[i + 1].z - from.z };
        const f32 length = sqrtf(vec3_dot(d, d));
        d = length > 1.0e-6f ? v3_f32{ d.x / length, d.y / length, d.z / length } : down;

        const f32 body = rope_body_scale(rope->state.weight);
        const f32 scale[3] = {
            rope->scale[0] * (is_body ? body : 1.0f),
            is_body ? rope->scale[1] * body : length / SEGMENT,
            rope->scale[0] * (is_body ? body : 1.0f)
        };

        // Shortest rotation: rest direction -> direction of the segment
        const v3_f32 w = {
            down.y * d.z - down.z * d.y, down.z * d.x - down.x * d.z, down.x * d.y - down.y * d.x
        };
        const f32 factor = 1.0f / oms_max(1.0f + vec3_dot(down, d), 0.001f);
        const f32 top = is_body ? ROPE_BODY_SIZE : ROPE_HEIGHT - (f32) i * SEGMENT;
        for (int32 j = 0; j < 3; ++j) {
            const v3_f32 v = axes[j];
            const v3_f32 a = { w.y * v.z - w.z * v.y, w.z * v.x - w.x * v.z, w.x * v.y - w.y * v.x };
            const v3_f32 b = { w.y * a.z - w.z * a.y, w.z * a.x - w.x * a.z, w.x * a.y - w.y * a.x };
            for (int32 k = 0; k < 3; ++k) {
                m[j * 4 + k] = (v.vec[k] + a.vec[k] + b.vec[k] * factor) * scale[j];
            }
        }
        for (int32 k = 0; k < 3; ++k) {
            m[12 + k] -= m[4 + k] * top;
        }
    }
}

#endif
