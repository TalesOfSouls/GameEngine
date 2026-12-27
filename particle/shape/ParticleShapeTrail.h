/**
 * Shapes that spread over the ground: trail behind the figure, nova
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_TRAIL_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_TRAIL_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterFlag.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleSprite.h"
#include "../ParticleTrack.h"
#include "../ParticleTrackUtils.h"
#include "../hit/ParticleHitAreaKind.h"
#include "../hit/ParticleHitAreaUse.h"
#include "../skill/ParticleElement.h"
#include "../skill/ParticleSkillDraw.h"
#include "../skill/ParticleSkillUtils.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleShapePart.h"
#include "ParticleShapeProjectile.h"
#include "ParticleShapeSpawn.h"
#include "ParticleShapeUtils.h"

/**
 * Burning, frozen, overgrown, ... place of a trail
 *
 * @param ParticleSpell*    spell       Spell
 * @param int32             element     ParticleElement
 * @param v3_f32            position    Ground, relative to the figure [world units]
 * @param uint32            hash        Seed
 * @param f32               age         Time since the figure was there [s]
 * @param f32               life        [s]
 * @param bool              has_skill   Shows the own effect of the skill
 *
 * @return void
 */
inline
void particle_shape_trail_patch(
    ParticleSpell* const spell, int32 element, v3_f32 position, uint32 hash, f32 age, f32 life, bool has_skill
) NO_EXCEPT
{
    if (age < 0.0f || age >= life) {
        return;
    }

    const ParticleEmitterState* const state = spell->state;
    const f32 t = age / life;
    const f32 fade = particle_spell_ramp(t, 0.0f, 0.08f) * (1.0f - particle_spell_ramp(t, 0.6f, 1.0f));
    const f32 radius = 0.55f * state->spread;
    particle_spell_pen(spell, 0.8f, (state->flags & PARTICLE_EMITTER_FLAG_GLOW) ? 0.9f : 0.35f);
    particle_spell_ground(
        spell,
        { position.x, 1.5f * PARTICLE_SPELL_GROUND, position.z },
        PARTICLE_SHAPE_TRAIL_RADIUS * state->spread,
        OMS_TWO_PI_F32 * particle_random(hash, 1),
        1.0f,
        0.8f * fade,
        PARTICLE_SPRITE_CRACKS
    );
    particle_shape_eruption(
        spell,
        element,
        position,
        radius,
        state->height * particle_spell_random(hash, 2, 0.7f, 1.1f),
        element == PARTICLE_ELEMENT_BLADES ? 2 : 4,
        hash,
        age,
        particle_shape_spikes(element) >= 0 || particle_element_is_matter(element) ? life : 0.7f
    );

    // It smoulders until the end
    for (int32 i = 0; i < 4 && !particle_element_is_matter(element); ++i) {
        const uint32 h = particle_spell_hash(hash, i + 9);
        const f64 rounds = (f64) age * (f64) particle_spell_random(h, 1, 0.9f, 1.4f) + (f64) particle_random(h, 2);
        const f32 rise = (f32) (rounds - floor(rounds));
        const v3_f32 side = vec3_cylindrical(
            OMS_TWO_PI_F32 * particle_random(h, 3),
            radius * particle_random(h, 4),
            0.0f
        );
        particle_shape_piece(
            spell,
            element,
            { position.x + side.x, 0.08f + state->height * rise, position.z + side.z },
            { 0.0f, 1.0f, 0.0f },
            state->size_start * (1.2f - 0.6f * rise),
            h,
            0.4f * age,
            particle_spell_bell(rise, 0.15f, 0.5f) * fade
        );
    }
    if (has_skill && particle_skill_is_spawnable(state->variant)) {
        particle_shape_spawn(spell, position, state->spread, hash, age, life, 0.25f);
    }
}

// The figure of the settings runs to the place of the emitter
inline
void particle_shape_trail(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    f32 distance,
    int32 element
) NO_EXCEPT
{
    const f32 run = oms_min(distance / PARTICLE_SHAPE_TRAIL_SPEED, 0.5f * spell->state->life);
    const f32 life = spell->state->life - run;
    const int32 count = oms_clamp((int32) (distance / 0.6f + 0.5f), 1, PARTICLE_SHAPE_PARTS_MAX);
    for (int32 i = 0; i < count; ++i) {
        const f32 place = ((f32) i + 0.5f) / (f32) count;
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        particle_shape_trail_patch(
            spell,
            element,
            { particle_spell_random(h, 5, -0.12f, 0.12f), 0.0f, distance * (place - 1.0f) },
            h,
            cast->age - run * place,
            life,
            i % 4 == 1
        );
    }
}

/**
 * Trail behind a figure that moves, nothing is left behind while it stands still
 *
 * @param ParticleSpell*    spell   Spell of an emitter with a valid track
 * @param int32             element ParticleElement
 *
 * @return void
 */
inline
void particle_shape_trail_track(ParticleSpell* const spell, int32 element) NO_EXCEPT
{
    const ParticleTrack* const track = spell->emitter->track;
    const f64 now = spell->time + (spell->emitter->is_once ? spell->emitter->start : 0.0);
    const int64 last = (int64) floor(now / PARTICLE_SHAPE_TRAIL_INTERVAL);

    // The track doesn't know more
    const f32 life = (f32) (PARTICLE_TRACK_INTERVAL * (PARTICLE_TRACK_SAMPLES - 2) - PARTICLE_SHAPE_TRAIL_INTERVAL);
    for (int64 k = last; (f32) (now - (f64) k * PARTICLE_SHAPE_TRAIL_INTERVAL) < life; --k) {
        const f64 time = (f64) k * PARTICLE_SHAPE_TRAIL_INTERVAL;
        f32 from[3];
        f32 to[3];
        particle_track_at(track, time - PARTICLE_SHAPE_TRAIL_INTERVAL, from);
        particle_track_at(track, time, to);
        const f32 x = to[0] - from[0];
        const f32 z = to[2] - from[2];
        if (x * x + z * z < PARTICLE_SHAPE_TRAIL_STEP_MIN * PARTICLE_SHAPE_TRAIL_STEP_MIN) {
            continue;
        }

        const f32 age = (f32) (now - time);
        particle_spell_leave(spell, age);
        if (spell->areas) {
            particle_shape_area_add(
                spell,
                PARTICLE_HIT_USE_SKILL,
                PARTICLE_HIT_AREA_CIRCLE,
                {},
                0.0f,
                PARTICLE_SHAPE_TRAIL_RADIUS * spell->state->spread,
                0.0f,
                -age,
                life - age,
                (uint32) (k & 0xFFFFFF)
            );
            continue;
        }
        particle_shape_trail_patch(
            spell, element, {}, particle_spell_hash(spell->emitter->seed, (int32) (k & 0xFFFFFF)), age, life, k % 4 == 0
        );
    }
    particle_spell_leave(spell, 0.0f);
}

// Time the front of the nova needs until its end [s]
inline
f32 particle_shape_nova_run_time(const ParticleEmitterState* const state, f32 distance) NO_EXCEPT
{
    const f32 delay = particle_skill_delay(state);
    const f32 speed = particle_skill_speed(state);

    return oms_clamp(
        distance / (PARTICLE_SHAPE_NOVA_SPEED * speed),
        oms_min(0.3f, 0.3f / speed),
        0.55f * (state->life - delay) + delay
    );
}

inline
void particle_shape_nova(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    f32 distance,
    int32 element
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 rings = oms_min(particle_shape_parts(state), 12);
    const f32 age = cast->age - PARTICLE_SHAPE_CAST_TIME;
    const f32 run = particle_shape_nova_run_time(state, distance);
    if (age < 0.0f) {
        particle_shape_circle(spell, {}, 0.8f, cast->age, 0.8f, PARTICLE_SPRITE_RUNES);

        return;
    }

    // Ground behind the front + the front
    const f32 front = distance * particle_spell_ramp(age, 0.0f, run);
    const f32 fade = particle_skill_fade(cast, 0.7f);
    particle_spell_pen(spell, 0.7f, (state->flags & PARTICLE_EMITTER_FLAG_GLOW) ? 0.9f : 0.35f);
    particle_spell_ground(
        spell,
        { 0.0f, 2.0f * PARTICLE_SPELL_GROUND, 0.0f },
        oms_max(front, 0.1f),
        6.0f * particle_random(cast->hash, 1),
        1.0f,
        0.8f * fade,
        PARTICLE_SPRITE_CRACKS
    );
    if (age < run + 0.3f) {
        const f32 end = 1.0f - particle_spell_ramp(age, run, run + 0.3f);
        particle_spell_pen(spell, 0.3f, (state->flags & PARTICLE_EMITTER_FLAG_GLOW) ? 1.3f : 0.7f);
        particle_spell_ground(
            spell,
            { 0.0f, 3.0f * PARTICLE_SPELL_GROUND, 0.0f },
            oms_max(1.05f * front, 0.1f),
            0.0f,
            0.0f,
            end,
            PARTICLE_SPRITE_RING
        );
        for (int32 i = 0; i < 36; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i + 500);
            const f64 rounds = (f64) age * 3.0 + (f64) particle_random(h, 1);
            const f32 t = (f32) (rounds - floor(rounds));
            particle_shape_piece(
                spell,
                element,
                vec3_cylindrical(
                    OMS_TWO_PI_F32 * ((f32) i + particle_random(h, 2)) / 36.0f,
                    front * (1.0f - 0.08f * t),
                    0.12f + 1.4f * t * (1.0f - t)
                ),
                { 0.0f, 1.0f, 0.0f },
                state->size_start * particle_spell_random(h, 3, 0.6f, 1.1f),
                h,
                t,
                end * (1.0f - t * t)
            );
        }
    }

    // The element comes out of the ground where the front has been
    for (int32 ring = 0; ring < rings; ++ring) {
        const f32 place = ((f32) ring + 1.0f) / (f32) rings;
        const f32 radius = distance * place;
        const int32 count = oms_clamp((int32) (OMS_TWO_PI_F32 * radius / 1.3f), 4, PARTICLE_SHAPE_PARTS_MAX);
        for (int32 i = 0; i < count && age >= run * place; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, ring * 32 + i + 60);
            particle_shape_eruption(
                spell,
                element,
                vec3_cylindrical(
                    OMS_TWO_PI_F32 * ((f32) i + 0.5f * (f32) (ring & 1) + particle_spell_random(h, 1, -0.2f, 0.2f)) / (f32) count,
                    radius,
                    0.0f
                ),
                0.36f,
                state->height * particle_spell_random(h, 2, 0.6f, 1.0f),
                element == PARTICLE_ELEMENT_BLADES ? 1 : 4,
                h,
                age - run * place,
                1.2f
            );
        }
    }
    for (int32 i = 0; i < 5 && particle_skill_is_spawnable(state->variant); ++i) {
        const f32 start = PARTICLE_SHAPE_CAST_TIME + 0.7f * run;
        particle_shape_spawn(
            spell,
            vec3_cylindrical(OMS_TWO_PI_F32 * (f32) i / 5.0f, 0.7f * distance, 0.0f),
            state->spread,
            particle_spell_hash(cast->hash, i + 700),
            cast->age - start,
            state->life - start,
            0.3f
        );
    }
    if (!particle_element_is_matter(element)) {
        particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 1.0f - particle_spell_ramp(age, 0.5f * run, run + 0.5f));
    }
}

#endif
