/**
 * Skills of the arcane magic: time, portals, missiles
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_ARCANE_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_ARCANE_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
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

// Magic
inline
void particle_skill_time_stop(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.08f, 0.12f);
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.35f));

    // The hands get slower + stop
    const f32 hands = 0.35f * particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.5f));
    particle_spell_pen(spell, 0.6f, 1.1f);
    particle_spell_ground(spell, {}, spell->radius * open, 0.0f, hands, alpha, PARTICLE_SPRITE_CLOCK);
    particle_spell_pen(spell, 0.3f, 0.9f);
    particle_spell_plane(
        spell,
        { 0.0f, state->height, 0.0f },
        { 0.0f, 0.0f, 1.0f },
        { 0.0f, 1.0f, 0.0f },
        0.45f * spell->radius * open,
        hands,
        0.8f * alpha,
        PARTICLE_SPRITE_CLOCK
    );
    particle_skill_ring(spell, { 0.0f, 0.02f, 0.0f }, 1.3f * spell->radius, cast->age, 0.6f);

    // Everything hangs in the air
    const int32 count = oms_min(particle_spell_amount(spell), 200);
    const f32 way = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.3f));
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 position = particle_spell_in_area(
            spell,
            h,
            state->height * 1.1f * particle_random(h, 1) * way + 0.05f
        );
        if (i % 4 == 0) {
            particle_spell_pen_lit(spell, 0x908878);
            particle_spell_cube(spell, position, 0.035f, h, 0.3f * way, alpha);
        } else {
            particle_spell_pen(spell, particle_random(h, 2), 1.1f);
            particle_spell_sprite(
                spell,
                position,
                0.09f,
                0.0f,
                alpha * (0.7f + 0.3f * particle_wave(spell->time, 0.5f, particle_random(h, 3))),
                PARTICLE_SPRITE_STAR
            );
        }
    }
    particle_spell_light(spell, { 0.0f, 0.8f, 0.0f }, alpha);
}

inline
void particle_skill_missiles(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 16);
    const f32 flight = 0.55f / particle_skill_speed(state);
    const v3_f32 target = { 0.0f, particle_skill_chest(spell), state->height };
    CONSTEXPR int32 POINTS = 11;
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 age = cast->age - 0.12f * (f32) i;
        if (age < 0.0f) {
            break;
        }

        // Every missile has its own curve
        const v3_f32 side = vec3_cylindrical(((f32) i + 0.5f) / (f32) count * OMS_TWO_PI_F32, spell->radius, 0.0f);
        const f32 t = age / flight;
        v3_f32 points[POINTS];
        int32 used = 0;
        for (int32 k = 0; k < POINTS; ++k) {
            const f32 past = oms_clamp(t - 0.03f * (f32) k, 0.0f, 1.0f);
            const f32 curve = 4.0f * past * (1.0f - past) * (1.0f - 0.35f * past);
            points[used++] = {
                side.x * curve,
                particle_skill_chest(spell) + fabsf(side.z) * curve,
                state->height * past
            };
        }
        if (t < 1.3f) {
            particle_spell_pen(spell, 0.7f);
            particle_spell_rope(spell, points, used, 0.09f, 0.01f, 0.8f, PARTICLE_SPRITE_BEAM);
        }
        if (t < 1.0f) {
            particle_spell_pen(spell, 0.7f, 1.2f);
            particle_spell_glow(spell, points[0], 1.4f * state->size_start, 0.9f);
            particle_spell_pen(spell, 0.0f, 1.4f);
            particle_spell_sprite(spell, points[0], 2.6f * state->size_start, 7.0f * age, 1.0f, PARTICLE_SPRITE_STAR);
            particle_spell_light(spell, points[0], 0.6f);
        }
        particle_skill_flash(spell, target, 1.0f, age - flight, 0.25f);
        particle_spell_sparks(spell, target, h, 9, 3.0f, age - flight, 0.5f);
    }
}

inline
void particle_skill_levitate(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fall = particle_spell_ramp(cast->t, 0.82f, 0.92f);
    const f32 alpha = particle_spell_bell(cast->t, 0.08f, 0.12f);
    particle_spell_pen(spell, 0.7f);
    particle_spell_ground(spell, {}, spell->radius, 0.5f * cast->age, 0.0f, alpha, PARTICLE_SPRITE_RUNES);

    const int32 count = oms_min(particle_spell_amount(spell), 120);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.25f * particle_random(h, 1);
        const f32 rise = particle_spell_ease(particle_spell_ramp(cast->t, start, start + 0.3f)) * (1.0f - fall * fall);
        const f32 size = state->size_start * particle_spell_random(h, 2, 0.4f, 1.4f);
        v3_f32 position = particle_spell_in_area(
            spell,
            h,
            state->height * particle_spell_random(h, 3, 0.3f, 1.0f) * rise
        );
        position.y += size + 0.05f * rise * particle_wave(spell->time, 0.5f, particle_random(h, 5));
        particle_spell_pen_lit(spell, i % 3 ? 0x8A8078 : 0x6C5E4C);
        particle_spell_cube(spell, position, size, h, 0.15f * cast->age * rise, oms_min(alpha * 3.0f, 1.0f));
    }

    // Light runs upwards
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 18.0f, 1.1f, i, &part); ++i) {
        const v3_f32 base = particle_spell_in_area(spell, part.hash, state->height * part.t);
        particle_spell_pen(spell, part.t);
        particle_spell_segment(
            spell,
            base,
            { base.x, base.y + 0.6f, base.z },
            0.035f,
            (1.0f - fall) * alpha * particle_spell_bell(part.t, 0.2f, 0.4f),
            PARTICLE_SPRITE_STRIP
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_dust(
        spell,
        0x9A8468,
        cast->hash,
        14,
        1.2f * spell->radius,
        0.35f,
        particle_spell_ramp(cast->t, 0.92f, 1.0f),
        0.5f
    );
    particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, alpha);
}

inline
void particle_skill_sigil(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 charge = 0.4f * state->life;
    const f32 grow = particle_spell_ramp(cast->age, 0.0f, charge);
    const f32 age = cast->age - charge;
    const f32 fade = particle_skill_fade(cast, 0.75f);
    particle_spell_pen(spell, 1.0f - 0.8f * grow, 0.8f + 0.7f * grow);
    particle_spell_ground(
        spell,
        {},
        spell->radius,
        0.6f * cast->age,
        0.0f,
        particle_spell_ramp(cast->age, 0.0f, 0.2f) * fade,
        PARTICLE_SPRITE_RUNES
    );
    particle_spell_ground(
        spell,
        { 0.0f, 0.01f, 0.0f },
        0.55f * spell->radius,
        -1.0f * cast->age,
        0.0f,
        grow * fade,
        PARTICLE_SPRITE_RUNES
    );
    particle_spell_ground(
        spell,
        { 0.0f, 0.02f, 0.0f },
        oms_max(spell->radius * (1.0f - grow), 0.05f),
        0.0f,
        0.0f,
        age < 0.0f ? 0.9f : 0.0f,
        PARTICLE_SPRITE_RING
    );
    if (age >= 0.0f) {
        const int32 count = oms_clamp(particle_spell_amount(spell), 1, 60);
        const f32 open = particle_spell_ease(particle_spell_ramp(age, 0.0f, 0.2f));
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const v3_f32 foot = i & 1
                ? vec3_cylindrical((f32) i / (f32) count * OMS_TWO_PI_F32, spell->radius, 0.0f)
                : particle_spell_in_area(spell, h);
            const f32 length = state->height * particle_spell_random(h, 1, 0.5f, 1.0f) * open;
            particle_spell_pen(spell, particle_random(h, 2), 1.2f);
            particle_spell_segment(
                spell,
                foot,
                { foot.x, length, foot.z },
                state->size_start * particle_spell_random(h, 5, 0.6f, 1.6f),
                fade,
                PARTICLE_SPRITE_PILLAR
            );
        }
        particle_skill_flash(spell, { 0.0f, 0.5f, 0.0f }, spell->radius, age, 0.3f);
        particle_spell_sparks(spell, { 0.0f, 0.2f, 0.0f }, cast->hash, 40, 5.0f, age, 0.9f);
    }
    particle_spell_light(spell, { 0.0f, 0.7f, 0.0f }, fade * (age < 0.0f ? 0.6f * grow : 1.7f));
}

inline
void particle_skill_portal(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.12f))
        * (1.0f - particle_spell_ramp(cast->t, 0.92f, 1.0f));
    const v3_f32 center = { 0.0f, 0.55f * state->height, 0.0f };
    const v3_f32 front = { 0.0f, 0.0f, 1.0f };
    const v3_f32 up = { sinf(1.3f * cast->age), cosf(1.3f * cast->age), 0.0f };
    const f32 size = spell->radius * oms_max(open, 0.01f);
    particle_spell_pen(spell, 1.0f, 0.5f);
    particle_spell_plane(spell, center, front, up, 0.95f * size, 0.0f, open, PARTICLE_SPRITE_SWIRL);
    particle_spell_pen(spell, 0.4f, 1.0f);
    particle_spell_plane(
        spell,
        { 0.0f, center.y, 0.02f },
        front,
        { -up.x, up.y, 0.0f },
        0.8f * size,
        0.0f,
        0.7f * open,
        PARTICLE_SPRITE_SWIRL
    );
    particle_spell_plane(
        spell,
        { 0.0f, center.y, 0.03f },
        front,
        { 0.0f, 1.0f, 0.0f },
        1.08f * size,
        0.0f,
        open,
        PARTICLE_SPRITE_RING
    );

    // Flames of light run around the edge
    const int32 count = oms_clamp(particle_spell_amount(spell), 8, 120);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 phase = 1.3f * cast->age + particle_random(h, 1);
        const f32 t = phase - floorf(phase);
        const f32 angle = particle_random(h, 2) * OMS_TWO_PI_F32 + 1.2f * t;
        const f32 r = size * (1.0f + 0.22f * t);
        particle_spell_pen(spell, t, 1.2f);
        particle_spell_glow(
            spell,
            { sinf(angle) * r, center.y + cosf(angle) * r, particle_spell_random(h, 3, -0.06f, 0.06f) },
            state->size_start * (1.2f - t),
            0.8f * open * (1.0f - t)
        );
    }
    particle_spell_pen(spell, 0.8f);
    particle_spell_ground(spell, {}, 0.9f * spell->radius, 0.3f * cast->age, 0.0f, 0.7f * open, PARTICLE_SPRITE_RUNES);
    particle_spell_light(spell, { 0.0f, center.y, 0.5f }, open);
    particle_spell_light(spell, { 0.0f, center.y, -0.5f }, open);
}

inline
void particle_skill_mirror_image(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_spell_bell(cast->t, 0.05f, 0.12f);
    const f32 way = particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.5f));
    CONSTEXPR int32 IMAGES = 4;
    const int32 points = oms_clamp(particle_spell_amount(spell), 20, 160);
    for (int32 i = 0; i < IMAGES; ++i) {
        const v3_f32 place = vec3_cylindrical(
            ((f32) i + 0.5f) / (f32) IMAGES * OMS_TWO_PI_F32,
            spell->radius * way,
            0.0f
        );
        const f32 flicker = 0.75f + 0.25f * particle_wave(spell->time, 1.7f, 0.25f * (f32) i);
        for (int32 k = 0; k < points; ++k) {
            const uint32 h = particle_spell_hash(spell->emitter->seed, k);
            const v3_f32 body = particle_spell_body(h, state->height);
            particle_spell_pen(spell, body.y / state->height);
            particle_spell_glow(
                spell,
                { place.x + body.x, body.y, place.z + body.z },
                state->size_start,
                0.55f * fade * flicker
            );
        }
        particle_spell_pen(spell, 0.5f, 1.1f);
        particle_spell_ground(spell, place, 0.5f, 0.6f * cast->age, 0.0f, 0.8f * fade, PARTICLE_SPRITE_RUNES);
        particle_spell_light(spell, { place.x, 1.0f, place.z }, 0.4f * fade);
    }
    particle_skill_flash(spell, { 0.0f, particle_skill_chest(spell), 0.0f }, 1.6f, cast->age, 0.35f);
    particle_skill_ring(spell, {}, 1.2f * spell->radius, cast->age, 0.6f);
}

inline
void particle_skill_moonfire(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.12f, 0.2f);
    const f32 beam = particle_spell_ramp(cast->t, 0.18f, 0.24f) * (1.0f - particle_spell_ramp(cast->t, 0.75f, 0.95f));
    const v3_f32 moon = { 0.0f, state->height, 0.0f };

    // Crescent: a dark disc in front of the bright one, the discs are always turned to the camera
    particle_spell_pen(spell, 0.7f);
    particle_spell_glow(spell, moon, 1.25f, 0.45f * alpha);
    CONSTEXPR int32 PARTS = 17;
    for (int32 i = 0; i < PARTS; ++i) {
        const f32 t = 2.0f * (f32) i / (f32) (PARTS - 1) - 1.0f;
        const f32 angle = 2.1f * t;
        particle_spell_pen(spell, 0.0f, 1.2f);
        spell->pen_flags = 0;
        particle_spell_put(
            spell,
            { -0.62f * cosf(angle), moon.y + 0.62f * sinf(angle), 0.0f },
            0.04f + 0.2f * (1.0f - t * t),
            alpha,
            PARTICLE_FLAG_SOLID
        );
    }
    particle_spell_pen(spell, 0.8f);
    particle_spell_segment(
        spell,
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, moon.y - 0.3f, 0.0f },
        spell->radius,
        0.6f * beam,
        PARTICLE_SPRITE_STRIP
    );
    particle_spell_pen(spell, 0.1f, 1.2f);
    particle_spell_segment(
        spell,
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, moon.y - 0.3f, 0.0f },
        0.4f * spell->radius,
        0.8f * beam,
        PARTICLE_SPRITE_STRIP
    );
    particle_spell_pen(spell, 0.6f);
    particle_spell_ground(spell, {}, 1.2f * spell->radius, 0.4f * cast->age, 0.0f, beam, PARTICLE_SPRITE_RUNES);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.0f, i, &part); ++i) {
        const v3_f32 position = particle_spell_in_area(spell, part.hash, 0.6f * state->height * (1.0f - part.t));
        particle_spell_pen(spell, part.t, 1.2f);
        particle_spell_sprite(
            spell,
            position,
            0.1f,
            0.0f,
            beam * particle_spell_bell(part.t, 0.2f, 0.3f),
            PARTICLE_SPRITE_STAR
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 1.3f * beam);
    particle_spell_light(spell, moon, 0.6f * alpha);
}

#endif
