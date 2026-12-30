/**
 * Projectiles that have their own way: they fly through figures, turn to them or bounce off walls
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_LANE_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_LANE_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../../math/matrix/Quaternion.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../hit/ParticleHitAreaKind.h"
#include "../hit/ParticleHitAreaUse.h"
#include "../skill/ParticleElement.h"
#include "../skill/ParticleSkillDraw.h"
#include "../skill/ParticleSkillElement.h"
#include "../skill/ParticleSkillFlag.h"
#include "../skill/ParticleSkillSettings.h"
#include "../skill/ParticleSkillUtils.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellParts.h"
#include "../spell/ParticleSpellTime.h"
#include "../target/ParticleTarget.h"
#include "../target/ParticleTargets.h"
#include "ParticleShapePart.h"
#include "ParticleShapeProjectile.h"
#include "ParticleShapeSpawn.h"
#include "ParticleShapeUtils.h"
#include "ParticleShapeWay.h"
#include "ParticleShapeWayUtils.h"

// One projectile of a shape: straight way + start, the modifiers of the settings change both (particle_shape_lane_add)
struct ParticleShapeLane {
    // Number of the projectile + number of projectiles of this direction
    int32 index;
    int32 count;

    // Relative to the figure [world units]
    v3_f32 from;
    v3_f32 to;

    // Time since the cast [s]
    f32 start;
    uint32 hash;

    // Factor of the loose particles + of the copy of the skill at the hit, pieces of the eruption at the hit (0 = none)
    f32 loose;
    f32 copy;
    int32 eruption;

    // The element runs over the ground
    bool is_ground;
};

/**
 * Position of a figure
 *
 * @param const ParticleSpell*  spell   Spell
 * @param const f32*            world   Position, relative to the emitter if is_relative [world units]
 * @param bool                  is_relative
 *
 * @return v3_f32 Relative to the figure that uses the skill, without its rotation + scale [world units]
 */
inline
v3_f32 particle_shape_local(const ParticleSpell* const spell, const f32 world[3], bool is_relative) NO_EXCEPT
{
    const f32* const center = spell->emitter->position;
    const f32 scale = spell->emitter->scale;
    const quaternion back = { -spell->rotation.x, -spell->rotation.y, -spell->rotation.z, spell->rotation.w };
    const v3_f32 way = quat_rotate_vec3(back, {
        world[0] - (is_relative ? 0.0f : center[0]),
        world[1] - (is_relative ? 0.0f : center[1]),
        world[2] - (is_relative ? 0.0f : center[2])
    });

    return { way.x / scale, way.y / scale - spell->state->area_height, way.z / scale };
}

/**
 * Way of a projectile with all modifiers of the settings
 *
 * @param const ParticleSpell*      spell   Spell of the shape
 * @param const ParticleShapeLane*  lane    Projectile
 * @param ParticleShapeWay*         way     Output
 *
 * @return void
 */
inline
void particle_shape_lane_way(
    const ParticleSpell* const __restrict spell,
    const ParticleShapeLane* const __restrict lane,
    ParticleShapeWay* const __restrict way
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const ParticleSkillSettings* const skill = &state->skill;
    const f32 factor = particle_skill_speed(state);
    const f32 speed = lane->is_ground ? PARTICLE_SHAPE_RUN_SPEED : PARTICLE_SHAPE_SPEED;
    particle_way_init(way, lane->from, 0.0f, lane->is_ground ? 0.0f : state->size_start);
    if (!particle_skill_has_way(state)) {
        particle_way_add(
            way,
            lane->to,
            0.0f,
            particle_shape_way_time(vec3_distance(lane->from, lane->to), speed, factor),
            PARTICLE_WAY_HIT
        );

        return;
    }

    const ParticleTargets* const targets = spell->emitter->targets;
    const int32 row = (spell->shape_cast ? spell->shape_cast->direction : 0) * lane->count + lane->index;
    const byte* const steps = targets && row < PARTICLE_LANES_MAX && targets->lanes[row][0] != PARTICLE_TARGET_NONE
        ? targets->lanes[row]
        : NULL;
    const int32 pierce = oms_min((int32) skill->pierce, PARTICLE_SKILL_PIERCE_MAX);
    if (steps) {
        for (int32 i = 0; i < PARTICLE_LANE_STEPS_MAX && steps[i] != PARTICLE_TARGET_NONE; ++i) {
            const bool is_last = i == PARTICLE_LANE_STEPS_MAX - 1 || steps[i + 1] == PARTICLE_TARGET_NONE;
            v3_f32 point;
            f32 ground;
            int32 kind = is_last ? PARTICLE_WAY_HIT : PARTICLE_WAY_PASS;
            if (steps[i] >= PARTICLE_LANE_POINT) {
                // The walls don't move
                point = particle_shape_local(spell, targets->points[row][steps[i] - PARTICLE_LANE_POINT], true);
                ground = way->grounds[way->legs];
                point.y = is_last ? lane->to.y + ground : lane->from.y + ground;
                kind = is_last ? PARTICLE_WAY_HIT : PARTICLE_WAY_WALL;
            } else if (steps[i] < targets->count) {
                const ParticleTarget* const figure = &targets->targets[steps[i]];
                point = particle_shape_local(spell, figure->position, false);
                ground = point.y;
                point.y += lane->is_ground
                    ? 0.0f
                    : oms_max(figure->center / spell->emitter->scale, 0.8f * state->size_start);
            } else {
                break;
            }
            particle_way_add(
                way,
                point,
                ground,
                particle_shape_way_time(vec3_distance(way->points[way->legs], point), speed, factor),
                kind
            );
        }
    }
    if (!way->legs) {
        // Without any figures it flies through imaginary ones
        const int32 passes = targets && targets->count ? 0 : pierce;
        for (int32 i = 1; i <= passes + 1; ++i) {
            const v3_f32 point = vec3_lerp(lane->from, lane->to, (f32) i / (f32) (passes + 1));
            particle_way_add(
                way, point, 0.0f, particle_shape_way_time(vec3_distance(way->points[way->legs], point), speed, factor),
                i <= passes ? PARTICLE_WAY_PASS : PARTICLE_WAY_HIT
            );
        }
    }

    const int32 out = way->legs;
    const f32 side = lane->count > 1
        ? 2.0f * (f32) lane->index / (f32) (lane->count - 1) - 1.0f
        : (lane->hash & 1U ? 1.0f : -1.0f);
    if (skill->homing > 0.0f) {
        // It starts to the side + turns to its target, a sharp turn happens early
        const f32 turn = oms_clamp(skill->homing, 0.0f, 1.0f);
        const f32 yaw = 0.9f * side;
        const v3_f32 ahead = vec3_direction(lane->from, lane->to);
        f32 sin_a;
        f32 cos_a;
        SINCOSF(yaw, sin_a, cos_a);
        v3_f32 direction = {
            ahead.x * cos_a + ahead.z * sin_a,
            lane->is_ground ? 0.0f : 0.25f,
            ahead.z * cos_a - ahead.x * sin_a
        };
        for (int32 i = 0; i < out; ++i) {
            const f32 length = vec3_distance(way->points[i], way->points[i + 1]) * (0.75f - 0.5f * turn);
            way->controls[i] = vec3_fma(way->points[i], direction, length);
            way->controls[i].y = oms_max(way->controls[i].y, way->grounds[i]);
            direction = vec3_direction(way->controls[i], way->points[i + 1]);
        }
        way->is_curved = true;
    }

    if (particle_skill_is_returning(state)) {
        // Back through the same points, a bit beside the way like a boomerang
        for (int32 i = out - 1; i >= 0; --i) {
            const v3_f32 from = way->points[way->legs];
            const v3_f32 to = i ? way->points[i] : lane->from;
            const int32 kind = i ? way->kinds[i] : (int32) PARTICLE_WAY_CAUGHT;
            const int32 leg = particle_way_add(
                way, to, way->grounds[i], particle_shape_way_time(vec3_distance(from, to), speed, factor), kind
            );
            if (leg < 0) {
                break;
            }
            const f32 bend = 0.3f * (side >= 0.0f ? 1.0f : -1.0f);
            way->controls[leg].x += bend * (from.z - to.z);
            way->controls[leg].z -= bend * (from.x - to.x);
        }
        way->is_curved = true;
    }

    if (lane->is_ground) {
        return;
    }

    // The walls need a part of the bounces, the other ones are hops that are distributed to all legs of the way to the target
    int32 hops = oms_min((int32) skill->bounces, PARTICLE_SKILL_BOUNCES_MAX);
    for (int32 i = 1; i <= out; ++i) {
        hops -= way->kinds[i] == PARTICLE_WAY_WALL;
    }
    for (int32 i = 0; i < out && hops > 0; ++i) {
        way->hops[i] = (byte) (hops / out + (i < hops % out));
        way->is_curved = true;
        if (particle_skill_is_returning(state) && out + out - 1 - i < way->legs) {
            way->hops[out + out - 1 - i] = way->hops[i];
        }
    }

    if (skill->path && skill->swing > 0.0f) {
        way->path = skill->path;
        way->swing = oms_min(skill->swing, PARTICLE_SKILL_SWING_MAX);
        way->phase = OMS_TWO_PI_F32 * (f32) lane->index / (f32) lane->count
            + (lane->count > 1 ? 0.0f : 0.5f * OMS_PI_F32);
        way->is_curved = true;
    }
}

/**
 * Place where a projectile touches the ground or a wall
 *
 * @param ParticleSpell*    spell       Spell
 * @param int32             element     ParticleElement
 * @param v3_f32            position    Relative to the figure [world units]
 * @param bool              is_ground   false = wall
 * @param uint32            hash        Seed
 * @param f32               age         Time since the contact [s]
 *
 * @return void
 */
inline
void particle_shape_bounce(
    ParticleSpell* const spell,
    int32 element,
    v3_f32 position,
    bool is_ground,
    uint32 hash,
    f32 age
) NO_EXCEPT
{
    if (age < 0.0f || age >= 0.6f) {
        return;
    }

    const f32 size = oms_max(spell->state->size_start, 0.12f);
    particle_skill_flash(spell, position, 2.5f * size, age, 0.15f);
    particle_spell_sparks(spell, position, hash, 10, 2.8f, age, 0.5f);
    if (is_ground) {
        particle_skill_ring(
            spell,
            { position.x, position.y - spell->state->size_start + 0.04f, position.z },
            4.0f * size,
            age,
            0.4f
        );
    }
    for (int32 i = 0; i < 4; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 70);
        const v3_f32 way = particle_random_direction(h, is_ground ? 0.2f : -1.0f);
        particle_shape_piece(
            spell,
            element,
            vec3_fma(position, way, 1.8f * anim_ease_out_quad(age / 0.6f) * size * 2.0f),
            way,
            0.4f * size,
            h,
            age,
            1.0f - age / 0.6f
        );
    }
}

/**
 * One projectile of a shape: circles around the figure, flies its way + hits everything on it
 *
 * @param ParticleSpell*            spell   Spell of the shape
 * @param const ParticleSpellPart*  cast    Current cast
 * @param const ParticleShapeLane*  lane    Projectile
 *
 * @return void
 */
inline
void particle_shape_lane_add(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    const ParticleShapeLane* const lane_
) NO_EXCEPT
{
    ParticleShapeLane lane = *lane_;
    const ParticleEmitterState* const state = spell->state;
    const f32 size = state->size_start;
    const bool has_way = particle_skill_has_way(state);
    const f32 orbit = lane.is_ground ? 0.0f : particle_skill_orbit(state);
    ParticleSpell* const own = particle_shape_element_begin(spell, particle_shape_is_alternate(spell, lane.index));
    const int32 own_element = particle_skill_element(own->state);
    if (orbit > 0.0f) {
        // The angle at the launch decides where it leaves the circle
        lane.start = PARTICLE_SHAPE_CAST_TIME + orbit + PARTICLE_SHAPE_ORBIT_PAUSE * (f32) lane.index;
        const f32 radius = PARTICLE_SHAPE_ORBIT_RADIUS + 2.0f * particle_shape_growth(spell);
        const f32 angle = OMS_TWO_PI_F32 * ((f32) lane.index / (f32) lane.count + PARTICLE_SHAPE_ORBIT_TURNS * oms_min(cast->age, lane.start));
        const f32 height = lane.from.y + 0.12f * particle_wave(
            0.0,
            1.0f,
            0.8f * oms_min(cast->age, lane.start) + particle_random(lane.hash, 1)
        );
        lane.from = vec3_cylindrical(angle, radius, height);
        if (cast->age < lane.start) {
            const f32 grow = anim_ease_out_quad(particle_spell_ramp(cast->age, 0.0f, 0.35f));
            const v3_f32 direction = vec3_cylindrical(angle + 0.5f * OMS_PI_F32, 1.0f, 0.0f);
            if (spell->size >= PARTICLE_SHAPE_ORB_SIZE
                && own_element != PARTICLE_ELEMENT_ARROWS
                && own_element != PARTICLE_ELEMENT_BLADES
            ) {
                particle_shape_orb(own, own_element, lane.from, size * grow, lane.hash, cast->age, 1.0f);
            } else {
                particle_shape_piece(
                    own,
                    own_element,
                    lane.from,
                    direction,
                    1.3f * size * grow,
                    lane.hash,
                    0.8f * cast->age,
                    1.0f
                );
            }

            // Short tail along the circle
            v3_f32 previous = lane.from;
            for (int32 i = 1; i <= 6; ++i) {
                const v3_f32 point = vec3_cylindrical(angle - 0.09f * (f32) i, radius, height);
                particle_spell_pen(own, 0.2f + 0.1f * (f32) i);
                particle_spell_segment(
                    own,
                    previous,
                    point,
                    0.8f * size * (1.0f - 0.13f * (f32) i),
                    0.7f * grow * (1.0f - 0.14f * (f32) i)
                );
                previous = point;
            }
            if (!particle_element_is_matter(own_element)) {
                particle_spell_light(own, lane.from, 0.5f * grow);
            }
            particle_shape_element_end(spell, own);

            return;
        }
    }

    ParticleShapeWay way;
    particle_shape_lane_way(spell, &lane, &way);
    const bool is_reversed = particle_skill_is_reversed(state);
    if (is_reversed) {
        particle_way_reverse(&way);
    }
    const f32 age = cast->age - lane.start;
    if (age < 0.0f) {
        particle_shape_element_end(spell, own);

        return;
    }

    if (spell->areas && lane.is_ground) {
        // The element comes out of the ground along the whole way (particle_shape_runner)
        for (int32 i = 0; i < way.legs; ++i) {
            const v3_f32 from = way.points[i];
            const v3_f32 to = way.points[i + 1];
            particle_shape_area_add(
                spell,
                PARTICLE_HIT_USE_SKILL,
                PARTICLE_HIT_AREA_LINE,
                { from.x, way.grounds[i], from.z },
                atan2f(to.x - from.x, to.z - from.z),
                sqrtf((to.x - from.x) * (to.x - from.x) + (to.z - from.z) * (to.z - from.z)),
                0.9f * spell->size,
                lane.start + way.times[i],
                lane.start + way.times[i + 1] + PARTICLE_SHAPE_RUN_TRACE,
                lane.hash + (uint32) i
            );
        }
    } else if (lane.is_ground) {
        for (int32 i = 0; i < way.legs; ++i) {
            particle_shape_runner(
                own,
                own_element,
                way.points[i],
                way.points[i + 1],
                state->height,
                particle_spell_hash(lane.hash, 31 * i),
                age - way.times[i]
            );
        }
    } else {
        particle_shape_projectile_fly(own, own_element, &way, size, lane.hash, age, lane.loose);
        for (int32 i = 0; i < way.legs; ++i) {
            const f32 leg = way.times[i + 1] - way.times[i];
            for (int32 k = 1; k <= way.hops[i]; ++k) {
                const f32 contact = way.times[i] + leg * (f32) k / (f32) (way.hops[i] + 1);
                particle_shape_bounce(
                    own,
                    own_element,
                    particle_way_at(&way, contact),
                    true,
                    particle_spell_hash(lane.hash, 100 * i + k),
                    age - contact
                );
            }
        }
    }
    particle_shape_element_end(spell, own);

    // Hits, the ones the projectile flies through are smaller, a reversed one hits the target at its start
    ParticleSpell* const other = particle_shape_element_begin(spell, particle_shape_is_second_hit(spell, lane.index));
    const int32 element = particle_skill_element(other->state);
    int32 hit = lane.index * PARTICLE_WAY_LEGS_MAX;
    const int32 first = is_reversed ? 0 : 1;
    for (int32 i = first; i <= way.legs; ++i, ++hit) {
        const f32 time = lane.start + way.times[i];
        const f32 rest = cast->age - time;
        const v3_f32 to = way.points[i];
        if (rest < 0.0f) {
            break;
        }

        const uint32 h = i == first ? lane.hash : particle_spell_hash(lane.hash, i + 40);
        v3_f32 direction;
        if (way.is_curved && !lane.is_ground) {
            direction = i
                ? vec3_direction(particle_way_at(&way, way.times[i] - 0.03f), to)
                : vec3_direction(to, particle_way_at(&way, 0.03f));
        } else {
            direction = i ? vec3_direction(way.points[i - 1], to) : vec3_direction(to, way.points[1]);
        }
        if (way.kinds[i] == PARTICLE_WAY_WALL) {
            particle_shape_bounce(other, element, to, false, h, rest);
            continue;
        }
        if (way.kinds[i] == PARTICLE_WAY_CAUGHT) {
            particle_skill_flash(other, to, 3.0f * oms_max(size, 0.12f), rest, 0.25f);
            continue;
        }

        const f32 ground = way.grounds[i];
        const bool is_last = way.kinds[i] == PARTICLE_WAY_HIT;
        const f32 left = has_way
            ? oms_clamp(
                state->life - time,
                0.3f,
                is_last ? PARTICLE_SHAPE_WAY_HIT_LIFE : 0.7f * PARTICLE_SHAPE_WAY_HIT_LIFE
            )
            : oms_max(state->life - time, 0.3f);
        particle_shape_hit_add(spell, hit, to, ground, direction, time, h);
        if (!lane.is_ground) {
            particle_shape_projectile_hit(other, element, to, direction, size, h, rest, left, ground);
        } else if (lane.eruption || !is_last) {
            particle_shape_eruption(
                other,
                element,
                to,
                (is_last ? 0.6f : 0.4f) * state->spread,
                1.3f * state->height,
                is_last ? lane.eruption : 6,
                h,
                rest,
                oms_min(left, 1.5f)
            );
        }
        if (is_last && (!lane.is_ground || !lane.eruption || particle_skill_is_spawnable(state->variant))) {
            particle_shape_spawn(other, { to.x, ground, to.z }, state->spread, h, rest, left, lane.copy);
        }
    }
    particle_shape_element_end(spell, other);
}

/**
 * The own effect of a skill that flies or runs away from the figure as one of several projectiles
 *
 * @param ParticleSpell*            spell   Spell of the shape
 * @param const ParticleSpellPart*  cast    Current cast
 * @param const ParticleShapeLane*  lane    Projectile
 * @param f32                       yaw     Direction [rad]
 * @param f32                       start   Distance to the figure [world units]
 * @param f32                       amount  Factor of the parts of the skill
 *
 * @return void
 */
inline
void particle_shape_forward_lane(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    const ParticleShapeLane* const lane,
    f32 yaw,
    f32 start,
    f32 amount
) NO_EXCEPT
{
    ParticleSpell* const own = particle_shape_element_begin(spell, particle_shape_is_alternate(spell, lane->index));
    const f32 begin = lane->is_ground || start > 0.0f ? lane->start : 0.0f;
    particle_shape_forward(
        own,
        yaw,
        particle_shape_distance(spell->state),
        start,
        lane->hash,
        cast->age - begin,
        spell->state->life - begin,
        amount
    );
    particle_shape_element_end(spell, own);

    const bool is_reversed = particle_skill_is_reversed(spell->state);
    const f32 hit = lane->start + (is_reversed ? 0.0f : particle_shape_flight_time(spell, lane->from, lane->to));
    if (cast->age >= hit) {
        particle_shape_hit_add(
            spell,
            lane->index * PARTICLE_WAY_LEGS_MAX,
            lane->to,
            0.0f,
            is_reversed ? vec3_direction(lane->to, lane->from) : vec3_direction(lane->from, lane->to),
            hit,
            lane->hash
        );
    }
}

inline
void particle_shape_projectiles(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_shape_parts(state);

    // Large ones start in front of the figure, they don't touch each other or the ground
    const f32 growth = particle_shape_growth(spell);
    const f32 above = state->size_start + 0.15f;
    particle_shape_charge(spell, cast->age, PARTICLE_SHAPE_CAST_TIME);
    for (int32 i = 0; i < count; ++i) {
        ParticleShapeLane lane = {};
        lane.index = i;
        lane.count = count;
        lane.hash = particle_spell_hash(cast->hash, i + 60);
        lane.loose = 1.0f;
        lane.copy = count > 1 ? 0.4f : 0.8f;

        // The middle one is the first
        const f32 side = count > 1 ? (f32) i - 0.5f * (f32) (count - 1) : 0.0f;
        lane.start = PARTICLE_SHAPE_CAST_TIME + PARTICLE_SHAPE_VOLLEY_PAUSE * (f32) ((i * 3 + 1) % count);
        lane.from = {
            (0.35f + 1.6f * growth) * side,
            oms_max(PARTICLE_SKILL_CHEST + (count > 1 && (i & 1) ? 0.45f : 0.0f), above),
            0.4f + growth
        };
        lane.to = {
            (0.55f + 1.6f * growth) * side, oms_max(0.9f, 0.8f * state->size_start),
            distance + (count > 1 ? particle_spell_random(lane.hash, 1, -0.7f, 0.7f) : 0.0f)
        };
        particle_shape_lane_add(spell, cast, &lane);
    }
}

#endif
