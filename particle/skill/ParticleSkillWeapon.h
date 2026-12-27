/**
 * Skills with weapons + things that are thrown
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_WEAPON_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_WEAPON_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleFlag.h"
#include "../ParticleSprite.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellParts.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleSkillDraw.h"
#include "ParticleSkillUtils.h"

inline
void particle_skill_swords(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 24);
    const f32 fade = particle_skill_fade(cast, 0.85f);
    particle_spell_pen(spell, 0.7f);
    particle_spell_ground(
        spell,
        {},
        1.15f * spell->radius,
        0.3f * cast->age,
        0.0f,
        0.9f * particle_spell_ramp(cast->t, 0.0f, 0.12f) * fade,
        PARTICLE_SPRITE_RUNES
    );
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = state->life * (0.3f + 0.3f * (f32) i / (f32) count);
        const f32 age = cast->age - start - 0.12f;
        const f32 fall = particle_spell_ramp(cast->age, start, start + 0.12f);
        const v3_f32 base = vec3_cylindrical((f32) i / (f32) count * OMS_TWO_PI_F32, spell->radius, 0.0f);
        const f32 level = (state->height + 0.08f * particle_wave(
            spell->time,
            0.8f,
            (f32) i * 0.2f
        )) * (1.0f - fall * fall) - 0.15f * fall;
        const f32 alpha = particle_spell_ramp(cast->age, 0.04f * (f32) i, 0.04f * (f32) i + 0.25f) * fade;
        const v3_f32 tip = { base.x, level, base.z };
        const v3_f32 top = { base.x, level + 1.3f, base.z };
        particle_spell_pen(spell, 1.0f, 0.8f);
        particle_spell_segment(spell, top, tip, 0.3f, 0.5f * alpha, PARTICLE_SPRITE_STRIP);
        particle_spell_pen(spell, 0.2f, 0.6f);
        spell->pen_flags = 0;
        particle_spell_segment(spell, top, tip, state->size_start, alpha, PARTICLE_SPRITE_SWORD);
        particle_skill_ring(spell, base, 0.8f, age, 0.4f);
        particle_spell_sparks(spell, { base.x, 0.05f, base.z }, h, 6, 2.6f, age, 0.5f);
    }
    particle_spell_light(spell, { 0.0f, 0.8f, 0.0f }, fade);
}

inline
void particle_skill_smoke_bomb(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 way = 1.0f - expf(-cast->age / 0.25f);
    const f32 fade = particle_skill_fade(cast, 0.4f);
    const int32 count = oms_min(particle_spell_amount(spell), 200);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 direction = particle_random_direction(h, 0.0f);
        const f32 away = spell->radius * way * particle_spell_random(h, 1, 0.2f, 1.0f);
        particle_spell_pen(spell, particle_random(h, 2), 0.9f);
        particle_spell_put(
            spell,
            {
                direction.x * away,
                0.3f + direction.y * away * state->height * 0.7f + 0.25f * cast->age,
                direction.z * away
            },
            state->size_start * particle_spell_random(h, 3, 0.7f, 1.2f) * (0.6f + 0.6f * way),
            0.75f * fade
        );
    }
    particle_spell_pieces(spell, 0x302C34, { 0.0f, 0.1f, 0.0f }, cast->hash, 10, 2.5f, 0.03f, cast->age, 0.9f);
}

// Weapons + movement
inline
void particle_skill_blade_storm(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.08f, 0.12f);
    const f32 turn = 2.4f * cast->age * OMS_TWO_PI_F32;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 12);
    CONSTEXPR int32 POINTS = 9;
    for (int32 i = 0; i < count; ++i) {
        const f32 angle = turn + (f32) i / (f32) count * OMS_TWO_PI_F32;
        const f32 level = state->height * (0.55f + 0.18f * sinf(0.5f * turn + 2.1f * (f32) i));

        // The swords point outwards, the air glows behind them
        particle_spell_pen(spell, 0.2f, 0.6f);
        spell->pen_flags = 0;
        particle_spell_segment(
            spell,
            vec3_cylindrical(angle, 0.3f * spell->radius, level),
            vec3_cylindrical(angle, spell->radius, level),
            0.10f * spell->radius,
            alpha,
            PARTICLE_SPRITE_SWORD
        );
        v3_f32 points[POINTS];
        for (int32 k = 0; k < POINTS; ++k) {
            points[k] = vec3_cylindrical(angle - 0.11f * (f32) k, 0.93f * spell->radius, level);
        }
        particle_spell_pen(spell, 0.6f);
        particle_spell_rope(spell, points, POINTS, 0.12f, 0.02f, 0.6f * alpha, PARTICLE_SPRITE_BEAM);
        for (int32 k = 0; k < POINTS; ++k) {
            points[k] = vec3_cylindrical(angle - 0.14f * (f32) k, 0.6f * spell->radius, level);
        }
        particle_spell_rope(spell, points, POINTS, 0.08f, 0.02f, 0.3f * alpha, PARTICLE_SPRITE_BEAM);
    }
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 26.0f, 0.8f, i, &part); ++i) {
        const f32 angle = particle_random(part.hash, 1) * OMS_TWO_PI_F32 + 4.0f * part.age;
        particle_spell_pen_lit(spell, 0xA89878);
        particle_spell_put(
            spell,
            vec3_cylindrical(angle, spell->radius * (0.6f + 0.7f * part.t), 0.12f + 0.5f * part.t),
            0.14f + 0.25f * part.t,
            0.35f * alpha * particle_spell_bell(part.t, 0.2f, 0.5f)
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.6f * state->height, 0.0f }, 0.6f * alpha);
}

inline
void particle_skill_claws(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    for (int32 i = 0; i < 2; ++i) {
        const f32 age = cast->age - 0.28f * (f32) i;
        const f32 t = particle_spell_ramp(age, 0.0f, 0.5f);
        if (age < 0.0f || t >= 1.0f) {
            continue;
        }

        // The second paw comes from the other side
        const v3_f32 center = { i ? 0.12f : -0.12f, state->height, spell->radius };
        const f32 turn = i ? 1.5f : -0.1f;
        particle_spell_pen(spell, 1.0f, 1.0f);
        particle_spell_sprite(
            spell,
            center,
            1.15f * spell->radius * (0.7f + 0.4f * particle_spell_ease(t)),
            turn,
            0.6f * (1.0f - t),
            PARTICLE_SPRITE_CLAW
        );
        particle_spell_pen(spell, 0.0f, 1.4f);
        particle_spell_sprite(
            spell,
            center,
            spell->radius * (0.7f + 0.4f * particle_spell_ease(t)),
            turn,
            1.0f - t * t,
            PARTICLE_SPRITE_CLAW
        );
        particle_spell_sparks(
            spell,
            center,
            cast->hash + (uint32) i,
            oms_min(particle_spell_amount(spell), 60),
            3.5f,
            age,
            0.6f
        );
        particle_spell_light(spell, center, 1.0f - t);
    }
}

inline
void particle_skill_flurry(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 24);
    const f32 each = 0.35f;
    const f32 step = oms_max(state->life - each, 0.05f) / (f32) count;
    const v3_f32 center = { 0.0f, state->height, 0.35f * spell->radius };
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 age = cast->age - step * (f32) i;
        if (age < 0.0f || age >= each) {
            continue;
        }

        // Every cut has another direction
        const f32 roll = particle_spell_random(h, 1, -1.2f, 1.2f);
        const v3_f32 normal = { sinf(roll), cosf(roll), 0.0f };
        const f32 t = age / each;
        particle_spell_pen(spell, 0.8f);
        particle_spell_plane(
            spell,
            center,
            normal,
            { 0.0f, 0.0f, 1.0f },
            spell->radius,
            t,
            1.0f - particle_spell_ramp(t, 0.5f, 1.0f),
            PARTICLE_SPRITE_SLASH
        );
        particle_spell_pen(spell, 0.0f, 1.3f);
        particle_spell_plane(
            spell,
            center,
            normal,
            { 0.0f, 0.0f, 1.0f },
            0.93f * spell->radius,
            t,
            0.8f * (1.0f - t),
            PARTICLE_SPRITE_SLASH
        );
        const v3_f32 hit = {
            particle_spell_random(h, 2, -0.4f, 0.4f),
            state->height + particle_spell_random(h, 3, -0.4f, 0.4f),
            spell->radius
        };
        particle_skill_flash(spell, hit, 0.5f, age - 0.1f, 0.2f);
        particle_spell_sparks(spell, hit, h, 7, 3.0f, age - 0.1f, 0.3f);
        particle_spell_light(spell, hit, 0.7f * (1.0f - t));
    }
}

inline
void particle_skill_dash(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 way = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.35f));
    const f32 fade = particle_skill_fade(cast, 0.35f);

    // Copies of the figure along the way
    CONSTEXPR int32 COPIES = 5;
    const int32 points = oms_min(particle_spell_amount(spell), 80);
    for (int32 i = 0; i < COPIES; ++i) {
        const f32 place = ((f32) i + 1.0f) / (f32) COPIES;
        if (way < place - 0.05f) {
            break;
        }
        const f32 own = fade * (0.25f + 0.75f * place);
        for (int32 k = 0; k < points; ++k) {
            v3_f32 body = particle_spell_body(
                particle_spell_hash(spell->emitter->seed, k),
                PARTICLE_SPELL_FIGURE_HEIGHT
            );
            body.z += state->height * place;
            particle_spell_pen(spell, 1.0f - place);
            particle_spell_glow(spell, body, state->size_start, 0.45f * own);
        }
    }
    for (int32 i = 0; i < 16; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 x = particle_spell_random(h, 1, -1.0f, 1.0f) * spell->radius;
        const f32 y = particle_spell_random(h, 2, 0.15f, 1.7f);
        const f32 from = state->height * oms_max(way - particle_spell_random(h, 3, 0.3f, 0.8f), 0.0f);
        particle_spell_pen(spell, particle_random(h, 4), 1.1f);
        particle_spell_segment(
            spell,
            { x, y, from },
            { x, y, state->height * way },
            0.03f,
            0.8f * fade,
            PARTICLE_SPRITE_STRIP
        );
    }
    for (int32 i = 0; i < 12; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 40);
        const f32 place = (f32) i / 11.0f;
        const f32 age = cast->age - 0.35f * state->life * place * place;
        if (age >= 0.0f && age < 0.8f) {
            particle_spell_pen_lit(spell, 0xB0A080);
            particle_spell_put(
                spell,
                { particle_spell_random(h, 1, -0.25f, 0.25f), 0.12f + 0.3f * age, state->height * place },
                0.15f + 0.35f * age,
                0.45f * (1.0f - age / 0.8f)
            );
        }
    }
    particle_spell_light(spell, { 0.0f, 1.0f, state->height * way }, fade);
}

inline
void particle_skill_war_cry(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 12);
    for (int32 i = 0; i < count; ++i) {
        const f32 t = (cast->age - 0.14f * (f32) i) / (0.6f * state->life);
        if (t < 0.0f || t >= 1.0f) {
            continue;
        }

        // Sound waves out of the mouth + along the ground
        const f32 way = particle_spell_ease(t);
        particle_spell_pen(spell, t, 1.2f);
        particle_spell_plane(
            spell,
            { 0.0f, state->height, 0.25f + 1.6f * way },
            { 0.0f, 0.0f, 1.0f },
            { 0.0f, 1.0f, 0.0f },
            0.15f + 0.8f * way,
            0.0f,
            0.8f * (1.0f - t),
            PARTICLE_SPRITE_RING
        );
        particle_spell_ground(
            spell,
            { 0.0f, 0.01f * (f32) i, 0.0f },
            0.2f + spell->radius * way,
            0.0f,
            0.0f,
            0.9f * (1.0f - t),
            PARTICLE_SPRITE_RING
        );
    }
    ParticleSpellPart part;
    const f32 alpha = particle_spell_bell(cast->t, 0.1f, 0.4f);
    for (int32 i = 0; particle_spell_stream(spell, 1, 40.0f, 0.5f, i, &part); ++i) {
        const v3_f32 base = vec3_cylindrical(particle_random(part.hash, 1) * OMS_TWO_PI_F32, 0.45f, 1.3f * part.t);
        particle_spell_pen(spell, part.t);
        particle_spell_segment(
            spell,
            base,
            { base.x, base.y + 0.45f, base.z },
            0.08f,
            0.8f * alpha * particle_spell_bell(part.t, 0.2f, 0.5f),
            PARTICLE_SPRITE_STRIP
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_dust(
        spell,
        0xA89470,
        cast->hash,
        20,
        1.1f * spell->radius,
        0.35f,
        particle_spell_ramp(cast->t, 0.0f, 0.9f),
        0.4f
    );
    particle_spell_light(spell, { 0.0f, state->height, 0.3f }, alpha);
}

inline
void particle_skill_knives(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 flight = 0.35f;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 60);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 angle = (f32) i / (f32) count * OMS_TWO_PI_F32;
        const f32 end = spell->radius * particle_spell_random(h, 1, 0.8f, 1.0f);
        const f32 t = particle_spell_ramp(cast->age, 0.0f, flight);

        // They fall to the ground + stick there
        const f32 away = 0.3f + (end - 0.3f) * t;
        const f32 level = state->height * (1.0f - t * t);
        const f32 before = oms_max(t - 0.12f, 0.0f);
        const v3_f32 tip = vec3_cylindrical(angle, away, level + 0.02f);
        const v3_f32 grip = t < 1.0f
            ? vec3_cylindrical(angle, away - 0.42f, level + 0.02f + 0.3f * t)
            : vec3_cylindrical(angle, away - 0.26f, 0.32f);
        particle_spell_pen(spell, 0.1f, 0.6f);
        spell->pen_flags = 0;
        particle_spell_segment(
            spell,
            grip,
            tip,
            state->size_start,
            particle_skill_fade(cast, 0.75f),
            PARTICLE_SPRITE_SWORD
        );
        if (t < 1.0f) {
            particle_spell_pen(spell, 0.8f);
            particle_spell_segment(
                spell,
                vec3_cylindrical(angle, 0.3f + (end - 0.3f) * before, state->height * (1.0f - before * before)),
                grip,
                0.04f,
                0.6f,
                PARTICLE_SPRITE_STRIP
            );
        }
        particle_spell_sparks(spell, { tip.x, 0.04f, tip.z }, h, 3, 1.8f, cast->age - flight, 0.4f);
    }
    particle_skill_ring(spell, { 0.0f, state->height, 0.0f }, 0.8f * spell->radius, cast->age, 0.3f);
    particle_spell_light(spell, { 0.0f, state->height, 0.0f }, 1.0f - particle_spell_ramp(cast->age, 0.0f, 0.5f));
}

inline
void particle_skill_boomerang(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_spell_bell(cast->t, 0.04f, 0.04f);
    CONSTEXPR int32 POINTS = 16;
    v3_f32 points[POINTS];
    for (int32 k = 0; k < POINTS; ++k) {
        // Ellipse: out on the right side, back on the left side
        const f32 angle = oms_max(cast->t - 0.012f * (f32) k, 0.0f) * OMS_TWO_PI_F32;
        points[k] = {
            spell->radius * sinf(angle),
            particle_skill_chest(spell),
            0.5f * state->height * (1.0f - cosf(angle))
        };
    }
    particle_spell_pen(spell, 0.8f);
    particle_spell_rope(spell, points, POINTS, 0.13f, 0.01f, 0.6f * fade, PARTICLE_SPRITE_BEAM);

    // Three blades around the center
    const f32 spin = 26.0f * cast->age;
    for (int32 i = 0; i < 3; ++i) {
        const v3_f32 arm = vec3_cylindrical(spin + (f32) i / 3.0f * OMS_TWO_PI_F32, state->size_start, 0.0f);
        particle_spell_pen(spell, 0.1f, 0.6f);
        spell->pen_flags = 0;
        particle_spell_segment(
            spell,
            points[0],
            vec3_fma(points[0], arm, 1.0f),
            0.3f * state->size_start,
            fade,
            PARTICLE_SPRITE_SPIKE
        );
    }
    particle_spell_pen(spell, 0.5f);
    particle_spell_plane(
        spell,
        points[0],
        { 0.0f, 1.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f },
        1.05f * state->size_start,
        0.0f,
        0.8f * fade,
        PARTICLE_SPRITE_RING
    );
    particle_skill_flash(
        spell,
        { 0.0f, particle_skill_chest(spell), state->height },
        0.8f,
        cast->age - 0.5f * state->life,
        0.2f
    );
    particle_spell_sparks(
        spell,
        { 0.0f, particle_skill_chest(spell), state->height },
        cast->hash,
        14,
        3.5f,
        cast->age - 0.5f * state->life,
        0.5f
    );
    particle_spell_light(spell, points[0], 0.6f * fade);
}

inline
void particle_skill_ballista(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 rise = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.08f));
    const f32 fade = particle_skill_fade(cast, 0.92f);
    const f32 beat = oms_max(cast->age - 0.6f, 0.0f) * 1.25f;
    const f32 t = beat - floorf(beat);
    const f32 level = 0.95f * rise;

    // Three legs, the stock + the bow
    particle_spell_pen_lit(spell, 0x7A5430);
    for (int32 i = 0; i < 3; ++i) {
        const v3_f32 foot = vec3_cylindrical((f32) i / 3.0f * OMS_TWO_PI_F32, 0.5f, 0.0f);
        particle_spell_segment(spell, foot, { 0.0f, level, 0.0f }, state->size_start, fade, PARTICLE_SPRITE_ROPE);
    }
    particle_spell_segment(
        spell,
        { 0.0f, level, -0.6f },
        { 0.0f, level + 0.06f, 0.7f },
        1.3f * state->size_start,
        fade,
        PARTICLE_SPRITE_ROPE
    );
    const f32 pull = particle_spell_ramp(t, 0.25f, 0.85f);
    const v3_f32 nock = { 0.0f, level + 0.1f, 0.45f - 0.75f * pull };
    for (int32 side = -1; side <= 1; side += 2) {
        const v3_f32 middle = { 0.0f, level + 0.08f, 0.65f };
        const v3_f32 bend = { (f32) side * 0.5f, level + 0.1f, 0.6f };
        const v3_f32 end = { (f32) side * (0.85f - 0.1f * pull), level + 0.1f, 0.4f - 0.15f * pull };
        particle_spell_pen_lit(spell, 0x5C3C20);
        particle_spell_segment(spell, middle, bend, 1.1f * state->size_start, fade, PARTICLE_SPRITE_ROPE);
        particle_spell_segment(spell, bend, end, 0.8f * state->size_start, fade, PARTICLE_SPRITE_ROPE);
        particle_spell_pen_lit(spell, 0xD8D0B8);
        particle_spell_segment(spell, end, nock, 0.015f, fade, PARTICLE_SPRITE_ROPE);
    }

    // The bolt lies on the stock until it is shot
    if (pull > 0.0f) {
        particle_spell_pen_lit(spell, 0xB8A888);
        particle_spell_segment(
            spell,
            nock,
            { 0.0f, nock.y + 0.02f, nock.z + 0.9f },
            0.12f,
            fade * pull,
            PARTICLE_SPRITE_ARROW
        );
    }
    const f32 flight = 0.32f;
    const v3_f32 target = { 0.0f, 0.5f, state->height };
    if (cast->age > 0.6f && beat >= 1.0f && t < flight) {
        const v3_f32 head = vec3_lerp(v3_f32{ 0.0f, level + 0.1f, 0.9f }, target, t / flight);
        particle_spell_pen_lit(spell, 0xB8A888);
        particle_spell_segment(
            spell,
            { head.x, head.y + 0.05f, head.z - 0.9f },
            head,
            0.12f,
            1.0f,
            PARTICLE_SPRITE_ARROW
        );
        particle_spell_pen(spell, 0.6f);
        particle_spell_segment(
            spell,
            { head.x, head.y + 0.1f, head.z - 1.8f },
            head,
            0.06f,
            0.5f,
            PARTICLE_SPRITE_STRIP
        );
    }
    if (beat >= 1.0f) {
        const uint32 h = particle_spell_hash(cast->hash, (int32) beat);
        particle_spell_sparks(
            spell,
            target,
            h,
            oms_min(particle_spell_amount(spell), 60),
            3.0f,
            (t - flight) / 1.25f,
            0.5f
        );
        particle_spell_pieces(spell, 0x7A5430, target, h, 6, 2.2f, 0.03f, (t - flight) / 1.25f, 0.5f);
    }
    particle_spell_dust(spell, 0xA09880, cast->hash, 12, 0.8f, 0.3f, particle_spell_ramp(cast->age, 0.0f, 0.8f), 0.5f);
}

inline
void particle_skill_mines(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 16);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 place = vec3_cylindrical(
            2.4f * (f32) i,
            spell->radius * sqrtf(((f32) i + 0.5f) / (f32) count),
            0.0f
        );
        const f32 start = 0.08f * (f32) i;
        const f32 land = start + 0.35f;
        const f32 t = particle_spell_ramp(cast->age, start, land);

        // They explode one after the other
        const f32 end = 0.5f * state->life + 0.3f * state->life * (f32) i / (f32) count;
        const f32 age = cast->age - end;
        if (cast->age >= start && age < 0.0f) {
            const v3_f32 position = { place.x * t, 1.1f * (1.0f - t) + 1.2f * t * (1.0f - t) + 0.08f, place.z * t };
            particle_spell_pen_lit(spell, 0x505860);
            particle_skill_block(spell, position, 2.0f * state->size_start, 1.0f);
            particle_spell_pen_lit(spell, 0x8C7040);
            particle_skill_block(
                spell,
                { position.x, position.y + 1.1f * state->size_start, position.z },
                1.1f * state->size_start,
                1.0f
            );
            const f32 blink = particle_wave(
                spell->time,
                1.5f + 5.0f * particle_spell_ramp(cast->age, land, end),
                particle_random(h, 1)
            );
            particle_spell_pen(spell, 0.7f, 1.3f);
            particle_spell_glow(
                spell,
                { position.x, position.y + 1.9f * state->size_start, position.z },
                0.12f,
                blink > 0.0f ? 1.0f : 0.15f
            );
        }
        particle_spell_blast(spell, { place.x, 0.1f, place.z }, h, 14, 0.3f, 0.75f, age, 0.9f);
        particle_spell_sparks(spell, { place.x, 0.1f, place.z }, h, 8, 3.6f, age, 0.7f);
        particle_skill_ring(spell, place, 1.0f, age, 0.4f);
        if (age >= 0.0f) {
            particle_spell_light(
                spell,
                { place.x, 0.5f, place.z },
                1.2f * (1.0f - particle_spell_ramp(age, 0.0f, 0.4f))
            );
        }
    }
}

inline
void particle_skill_keg_smash(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 flight = 0.75f / particle_skill_speed(state);
    const f32 t = cast->age / flight;
    const v3_f32 target = { 0.0f, 0.1f, state->height };
    if (t < 1.0f) {
        // The barrel turns around itself: staves, two hoops
        v3_f32 center = vec3_lerp(
            v3_f32{ 0.0f, 1.25f * particle_skill_chest(spell), 0.3f },
            { 0.0f, 0.35f, target.z },
            t
        );
        center.y += 4.0f * 1.3f * t * (1.0f - t);
        const f32 angle = 9.0f * cast->age;
        const v3_f32 axis = { 0.0f, cosf(angle), sinf(angle) };
        const f32 size = state->size_start;
        for (int32 i = 0; i < 9; ++i) {
            const f32 place = (f32) i / 9.0f * OMS_TWO_PI_F32;
            const f32 wide = 0.62f * size;
            const v3_f32 side = {
                sinf(place) * wide,
                -sinf(angle) * cosf(place) * wide,
                cosf(angle) * cosf(place) * wide
            };
            const v3_f32 middle = center + side;
            particle_spell_pen_lit(spell, i & 1 ? 0x8C5C30 : 0x74481F);
            particle_spell_segment(
                spell,
                vec3_fma(middle, axis, -0.8f * size),
                vec3_fma(middle, axis, 0.8f * size),
                0.5f * size,
                1.0f,
                PARTICLE_SPRITE_ROPE
            );
        }
        particle_spell_pen(spell, 0.4f, 0.8f);
        spell->pen_flags = 0;
        for (int32 i = 0; i < 6; ++i) {
            const f32 before = oms_max(t - 0.04f * (f32) (i + 1), 0.0f);
            v3_f32 drop = vec3_lerp(
                v3_f32{ 0.0f, 1.25f * particle_skill_chest(spell), 0.3f },
                { 0.0f, 0.35f, target.z },
                before
            );
            drop.y += 4.0f * 1.3f * before * (1.0f - before);
            particle_spell_put(spell, drop, 0.07f, 0.8f, PARTICLE_FLAG_SOLID);
        }
        return;
    }
    const f32 age = cast->age - flight;
    const f32 fade = particle_skill_fade(cast, 0.8f);
    particle_spell_pieces(spell, 0x8C5C30, target, cast->hash, 22, 4.0f, 0.09f, age, 1.4f);
    const int32 count = oms_min(particle_spell_amount(spell), 160);
    for (int32 i = 0; i < count; ++i) {
        // Brew that splashes + lies on the ground
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 way = particle_random_direction(h, 0.3f);
        const f32 v = particle_spell_random(h, 1, 1.5f, 4.2f);
        f32 path;
        const v3_f32 drop = particle_spell_throw(
            target,
            { way.x * v, way.y * v, way.z * v },
            state->gravity,
            age,
            &path
        );
        particle_spell_pen(spell, particle_random(h, 2), 0.8f);
        spell->pen_flags = 0;
        particle_spell_put(
            spell,
            { drop.x, drop.y + 0.03f, drop.z },
            0.06f * particle_spell_random(h, 3, 0.6f, 1.3f),
            fade * (1.0f - particle_spell_ramp(age, 0.7f, 1.1f)),
            PARTICLE_FLAG_SOLID
        );
    }
    particle_spell_pen(spell, 0.8f, 0.7f);
    particle_spell_ground(
        spell,
        { 0.0f, 0.0f, target.z },
        spell->radius * particle_spell_ease(particle_spell_ramp(age, 0.0f, 0.4f)) + 0.01f,
        0.3f,
        0.0f,
        0.9f * fade,
        PARTICLE_SPRITE_SWIRL
    );
    particle_skill_ring(spell, { 0.0f, 0.0f, target.z }, 1.3f * spell->radius, age, 0.5f);

    // The brew burns for a while
    for (int32 i = 0; i < 40; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 400);
        const f32 phase = 1.5f * age + particle_random(h, 1);
        const f32 u = phase - floorf(phase);
        const v3_f32 place = particle_spell_in_area(spell, h, 0.12f + 0.5f * u);
        particle_spell_pen(spell, u);
        particle_spell_flame(
            spell,
            { place.x, place.y, place.z + target.z },
            0.24f * (1.1f - 0.7f * u),
            particle_spell_ramp(age, 0.2f, 0.6f) * fade * particle_spell_bell(u, 0.15f, 0.5f)
        );
    }
    particle_spell_light(spell, { 0.0f, 0.5f, target.z }, fade);
}

#endif
