/**
 * Hit areas of the shapes
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_HIT_AREAS_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_HIT_AREAS_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterDefaults.h"
#include "../ParticleEmitterState.h"
#include "../ParticleEmitterStateUtils.h"
#include "../ParticleKind.h"
#include "../ParticleVariantTypes.h"
#include "../hit/ParticleHitArea.h"
#include "../hit/ParticleHitAreaKind.h"
#include "../hit/ParticleHitAreaUse.h"
#include "../hit/ParticleSkillHitLook.h"
#include "../skill/ParticleSkillLook.h"
#include "../skill/ParticleSkillPlace.h"
#include "../skill/ParticleSkillUtils.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleShapeArea.h"
#include "ParticleShapeCast.h"
#include "ParticleShapeHitEffects.h"
#include "ParticleShapePart.h"
#include "ParticleShapeTrail.h"
#include "ParticleShapeUtils.h"
#include "ParticleSkillShape.h"

/**
 * Hit area of the own effect of a skill
 *
 * @param ParticleSpell*                spell       Spell with an output for the areas
 * @param int32                         use         ParticleHitAreaUse
 * @param const ParticleEmitterState*   state       Settings of the skill
 * @param v3_f32                        position    Ground, relative to the figure [world units]
 * @param f32                           yaw         Direction [rad]
 * @param f32                           start       Time since the cast [s]
 * @param f32                           end         Time since the cast [s]
 * @param uint32                        id          Number of the area
 *
 * @return void
 */
inline
void particle_shape_area_own(
    ParticleSpell* const spell,
    int32 use,
    const ParticleEmitterState* const state,
    v3_f32 position,
    f32 yaw,
    f32 start,
    f32 end,
    uint32 id
) NO_EXCEPT
{
    // The way to the target doesn't depend on the size (particle_spell_skill_own)
    const f32 spread = state->spread * particle_skill_scale(state);
    const ParticleSkillHitLook* const look = particle_skill_hit_look(state->variant);
    if (!look) {
        particle_shape_area_add(spell, use, PARTICLE_HIT_AREA_CIRCLE, position, yaw, spread, 0.0f, start, end, id);

        return;
    }

    const f32 length = look->length > 0.0f ? look->length * spread : state->height;
    if (look->kind == PARTICLE_HIT_AREA_CIRCLE) {
        const v3_f32 way = vec3_cylindrical(yaw, length, 0.0f);
        particle_shape_area_add(
            spell,
            use,
            look->kind,
            { position.x + way.x, position.y, position.z + way.z },
            yaw,
            spread,
            0.0f,
            start,
            end,
            id
        );

        return;
    }
    particle_shape_area_add(
        spell,
        use,
        look->kind,
        position,
        yaw,
        length,
        look->kind == PARTICLE_HIT_AREA_CONE ? look->width : look->width * spread,
        start,
        end,
        id
    );
}

/**
 * Hit areas at the hits of a shape + of everything the settings add to them
 *
 * @param ParticleSpell*    spell   Spell with its hits (ParticleShapeCast)
 * @param f32               radius  Radius of the hits [world units]
 * @param uint32            id      Number of the first area
 *
 * @return void
 */
inline
void particle_shape_areas_hits(ParticleSpell* const spell, f32 radius, uint32 id) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const ParticleShapeCast* const shape_cast = spell->shape_cast;
    const f32 fuse = particle_skill_fuse(state);
    const f32 explosion = particle_skill_explosion(state);
    const f32 ground = oms_clamp(state->skill.ground_time, 0.0f, PARTICLE_SKILL_GROUND_MAX);
    const int32 second = particle_skill_second(state);
    const int32 stride = particle_shape_second_stride(spell);
    const bool is_way = particle_skill_is_shape(state, PARTICLE_SHAPE_WAY_BITS);

    // These ones hit as long as they last
    const bool is_lasting = particle_skill_is_shape(
        state,
        PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_BEAM) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_GROUND_BEAM)
    );
    for (int32 i = 0; i < shape_cast->hit_count; ++i) {
        const ParticleShapeHit* const hit = &shape_cast->hits[i];
        const v3_f32 center = { hit->position.x, hit->ground, hit->position.z };
        const f32 yaw = atan2f(hit->direction.x, hit->direction.z);
        const f32 after = hit->time + fuse;
        const uint32 own = id + (uint32) (hit->index * PARTICLE_HIT_USE_COUNT);
        if (radius > 0.0f) {
            particle_shape_area_add(
                spell, PARTICLE_HIT_USE_SKILL, PARTICLE_HIT_AREA_CIRCLE, center, yaw, radius, 0.0f,
                hit->time, is_lasting ? oms_max(state->life - 0.4f, hit->time) : hit->time + PARTICLE_HIT_AREA_TIME, own
            );
        }
        if (explosion > 0.0f) {
            particle_shape_area_add(
                spell, PARTICLE_HIT_USE_EXPLOSION, PARTICLE_HIT_AREA_CIRCLE, center, yaw, explosion, 0.0f,
                after, after + PARTICLE_HIT_AREA_TIME, own + PARTICLE_HIT_USE_EXPLOSION
            );
        }
        if (ground > 0.0f) {
            particle_shape_area_add(
                spell,
                PARTICLE_HIT_USE_GROUND,
                PARTICLE_HIT_AREA_CIRCLE,
                center,
                yaw,
                particle_shape_ground_radius(state),
                0.0f,
                after,
                after + ground,
                own + PARTICLE_HIT_USE_GROUND
            );
        }
        if (state->skill.push != 0.0f) {
            particle_shape_area_add(
                spell, PARTICLE_HIT_USE_PUSH, PARTICLE_HIT_AREA_CIRCLE, center, yaw, fabsf(state->skill.push), 0.0f,
                after, after + PARTICLE_SKILL_PUSH_TIME, own + PARTICLE_HIT_USE_PUSH
            );
        }
        if (second >= 0 && (is_way ? hit->index / PARTICLE_WAY_LEGS_MAX : hit->index) % stride == 0) {
            ParticleEmitterState other = PARTICLE_DEFAULTS[PARTICLE_SKILL];
            particle_emitter_state_variant_set(&other, second);
            particle_shape_area_own(
                spell,
                PARTICLE_HIT_USE_SECOND,
                &other,
                center,
                yaw,
                after,
                after + other.life,
                own + PARTICLE_HIT_USE_SECOND
            );
        }
    }
}

// Width of the hit area of the shape PARTICLE_SHAPE_LINE, it contains the own effect of a skill that flies or runs along the line [world units]
inline
f32 particle_shape_line_width(const ParticleEmitterState* const state) NO_EXCEPT
{
    const f32 size = particle_skill_scale(state);
    const f32 width = 1.2f * oms_max(size, state->spread);
    const ParticleSkillHitLook* const look = particle_skill_hit_look(state->variant);
    if (!look || PARTICLE_SKILL_LOOKS[state->variant].place != PARTICLE_SKILL_PLACE_FORWARD) {
        return width;
    }

    // Average width of a cone
    const f32 own = look->kind == PARTICLE_HIT_AREA_CONE
        ? particle_shape_distance(state) * tanf(look->width) : look->width
        * PARTICLE_SKILL_LOOKS[state->variant].spread * size;

    return oms_max(width, own);
}

/**
 * Hit areas of one cast into one direction
 *
 * @param ParticleSpell*            spell   Spell with an output for the areas, ParticleShapeCast of a shape after all hits
 * @param const ParticleSpellPart*  cast    Cast
 *
 * @return void
 */
inline
void particle_shape_areas(
    ParticleSpell* const __restrict spell,
    const ParticleSpellPart* const __restrict cast
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 distance = particle_shape_distance(state);
    const f32 life = state->life;
    const f32 spread = state->spread;
    const v3_f32 target = { 0.0f, 0.0f, distance };
    CONSTEXPR int32 SKILL = PARTICLE_HIT_USE_SKILL;
    CONSTEXPR int32 CIRCLE = PARTICLE_HIT_AREA_CIRCLE;

    // The numbers after the ones of the hits belong to the areas of the shapes
    const uint32 id = cast->hash;
    const uint32 own = id + PARTICLE_SHAPE_PARTS_MAX * PARTICLE_WAY_LEGS_MAX * PARTICLE_HIT_USE_COUNT;

    // Radius of the single hits, 0 = the area of the shape already contains them
    f32 hits = 0.0f;
    switch (state->skill.shape) {
        case PARTICLE_SHAPE_OWN: particle_shape_area_own(spell, SKILL, state, {}, 0.0f, 0.0f, life, own); break;
        case PARTICLE_SHAPE_BEAM: {
                // Edge of the light around the beam
                particle_shape_area_add(
                    spell,
                    SKILL,
                    PARTICLE_HIT_AREA_LINE,
                    { 0.0f, 0.0f, 0.3f },
                    0.0f,
                    distance - 0.3f,
                    2.6f * state->size_start,
                    0.35f,
                    life - 0.4f,
                    own
                );
                hits = spread;
            } break;
        case PARTICLE_SHAPE_CONE:
        case PARTICLE_SHAPE_GROUND_CONE: {
                particle_shape_area_add(
                    spell,
                    SKILL,
                    PARTICLE_HIT_AREA_CONE,
                    {},
                    0.0f,
                    distance,
                    PARTICLE_HIT_AREA_CONE_ANGLE,
                    PARTICLE_SHAPE_CAST_TIME,
                    life,
                    own
                );
            } break;
        case PARTICLE_SHAPE_SKY_AREA:
        case PARTICLE_SHAPE_GROUND_AREA: {
                const f32 start = spell->shape_cast->hit_count ? spell->shape_cast->hits[0].time : 0.0f;
                particle_shape_area_add(spell, SKILL, CIRCLE, target, 0.0f, 1.1f * spread, 0.0f, start, life, own);
            } break;
        case PARTICLE_SHAPE_WALL: {
                // The copies of the skill are in front of the wall
                const bool has_copies = particle_skill_is_spawnable(state->variant);
                particle_shape_area_add(
                    spell,
                    SKILL,
                    PARTICLE_HIT_AREA_WALL,
                    { 0.0f, 0.0f, distance - (has_copies ? 0.4f : 0.0f) },
                    0.0f,
                    2.0f * spread,
                    has_copies ? 1.8f : 1.0f,
                    0.3f,
                    life,
                    own
                );
            } break;
        case PARTICLE_SHAPE_LINE: {
                particle_shape_area_add(
                    spell,
                    SKILL,
                    PARTICLE_HIT_AREA_LINE,
                    {},
                    0.0f,
                    distance,
                    particle_shape_line_width(state),
                    0.1f,
                    life,
                    own
                );
                hits = spread;
            } break;
        case PARTICLE_SHAPE_GROUND_BEAM: {
                particle_shape_area_add(
                    spell,
                    SKILL,
                    PARTICLE_HIT_AREA_LINE,
                    {},
                    0.0f,
                    distance,
                    spell->size,
                    0.3f,
                    life - 0.4f,
                    own
                );
                hits = spread;
            } break;
        case PARTICLE_SHAPE_SHIELD:
            particle_shape_area_add(spell, SKILL, CIRCLE, {}, 0.0f, 1.2f * spread, 0.0f, 0.0f, life, own);
            break;
        case PARTICLE_SHAPE_TARGET: {
                particle_shape_area_add(
                    spell,
                    SKILL,
                    CIRCLE,
                    target,
                    0.0f,
                    1.15f * particle_shape_target_radius(state),
                    0.0f,
                    PARTICLE_SHAPE_TARGET_DELAY,
                    life,
                    own
                );
            } break;
        case PARTICLE_SHAPE_SCATTER: hits = particle_shape_scatter_radius(state); break;
        case PARTICLE_SHAPE_TRAIL: {
                // The figure runs to the emitter
                particle_shape_area_add(
                    spell,
                    SKILL,
                    PARTICLE_HIT_AREA_LINE,
                    { 0.0f, 0.0f, -distance },
                    0.0f,
                    distance,
                    2.0f * PARTICLE_SHAPE_TRAIL_RADIUS * spread,
                    0.0f,
                    life,
                    own
                );
            } break;
        case PARTICLE_SHAPE_NOVA: {
                particle_shape_area_add(
                    spell, SKILL, CIRCLE, {}, 0.0f, distance, 0.0f, PARTICLE_SHAPE_CAST_TIME,
                    PARTICLE_SHAPE_CAST_TIME + particle_shape_nova_run_time(state, distance), own
                );
            } break;
        default: hits = spread; break;
    }
    if (spell->shape_cast) {
        particle_shape_areas_hits(spell, hits, id);
    }
}

/**
 * Replaces the areas of the visual effect by the one of the settings (ParticleSkillSettings::hit_area)
 *
 * @param ParticleSpell*    spell   Spell with the areas of one cast into one direction
 * @param int32             first   First area of the cast
 * @param uint32            id      Number of the area
 *
 * @return void
 */
inline
void particle_shape_areas_replace(ParticleSpell* const spell, int32 first, uint32 id) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleHitAreas* const areas = spell->areas;
    const int32 kind = state->skill.hit_area;
    if (kind < PARTICLE_HIT_AREA_CIRCLE || kind >= PARTICLE_HIT_AREA_COUNT) {
        return;
    }

    // It has the same time as all areas of the effect together
    f32 start = PARTICLE_HIT_AREA_ENDLESS;
    f32 end = -PARTICLE_HIT_AREA_ENDLESS;
    int32 kept = first;
    for (int32 i = first; i < areas->count; ++i) {
        if (areas->areas[i].use != PARTICLE_HIT_USE_SKILL) {
            areas->areas[kept++] = areas->areas[i];
            continue;
        }
        start = oms_min(start, areas->areas[i].start);
        end = oms_max(end, areas->areas[i].end);
    }
    if (kept == areas->count) {
        return;
    }
    areas->count = kept;

    // Way to the target, everything around the figure or at the position of the emitter doesn't have one
    f32 distance = 0.0f;
    f32 radius = state->spread;
    if (state->skill.shape) {
        distance = particle_skill_is_shape(state, PARTICLE_SHAPE_ROUND_BITS) ? 0.0f : particle_shape_distance(state);
        radius = particle_skill_is_shape(
            state, PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_NOVA) | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_RING_ATTACKS)
                | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_GROUND_RING)
        )
            ? particle_shape_distance(state) : radius;
    } else {
        distance = PARTICLE_SKILL_LOOKS[state->variant].place == PARTICLE_SKILL_PLACE_FORWARD ? state->height : 0.0f;
        radius *= particle_skill_scale(state);
    }

    const f32 length = distance > 0.0f ? distance : radius;
    const f32 width = kind == PARTICLE_HIT_AREA_CONE ? PARTICLE_HIT_AREA_CONE_ANGLE : radius;
    start += areas->age;
    end += areas->age;
    if (kind == PARTICLE_HIT_AREA_CIRCLE) {
        particle_shape_area_add(
            spell,
            PARTICLE_HIT_USE_SKILL,
            kind,
            { 0.0f, 0.0f, distance },
            0.0f,
            radius,
            0.0f,
            start,
            end,
            id
        );
    } else {
        particle_shape_area_add(spell, PARTICLE_HIT_USE_SKILL, kind, {}, 0.0f, length, width, start, end, id);
    }
}

// Area of a ground warning, it hits when it is full (particle_spell_warning)
inline
void particle_shape_areas_warning(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    particle_spell_cast(spell, &cast);
    spell->areas->age = cast.age;

    // The width of the line is the one of SPRITE_WARNING_LINE (particle.fs)
    const bool is_line = state->variant == PARTICLE_WARNING_LINE;
    const bool is_cone = state->variant == PARTICLE_WARNING_CONE;
    const f32 start = PARTICLE_SPELL_WARNING_FULL * state->life;
    particle_shape_area_add(
        spell,
        PARTICLE_HIT_USE_SKILL,
        is_line ? PARTICLE_HIT_AREA_LINE : (is_cone ? PARTICLE_HIT_AREA_CONE : PARTICLE_HIT_AREA_CIRCLE),
        {},
        0.0f,
        (is_line ? 2.0f : 1.0f) * spell->radius,
        is_cone ? PARTICLE_HIT_AREA_CONE_ANGLE : 0.4f * spell->radius,
        start,
        start + PARTICLE_HIT_AREA_TIME,
        cast.hash
    );
}

#endif
