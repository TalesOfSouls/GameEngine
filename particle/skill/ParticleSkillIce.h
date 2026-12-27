/**
 * Skills of the ice
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_ICE_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_ICE_H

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

// Water + ice
inline
void particle_skill_frost_nova(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.75f);
    particle_skill_ring(spell, {}, 1.15f * spell->radius, cast->age, 0.55f);
    particle_skill_ring(spell, { 0.0f, 0.3f, 0.0f }, spell->radius, cast->age - 0.06f, 0.5f);
    particle_skill_flash(spell, { 0.0f, 0.8f, 0.0f }, 1.4f, cast->age, 0.25f);

    // Ice stays on the ground
    particle_spell_pen(spell, 0.4f, 0.8f);
    particle_spell_ground(
        spell,
        {},
        1.05f * spell->radius * particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.45f)),
        0.7f,
        1.0f,
        0.9f * fade,
        PARTICLE_SPRITE_CRACKS
    );
    const int32 count = oms_min(particle_spell_amount(spell), 150);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 place = particle_spell_random(h, 1, 0.35f, 1.0f);
        const f32 start = 0.35f * place;
        const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, start, start + 0.15f)) * fade;
        const f32 angle = (f32) i * 2.39996f;
        const f32 length = state->height * particle_spell_random(h, 2, 0.4f, 1.0f) * place * grow;
        particle_spell_pen(spell, 0.3f + 0.5f * particle_random(h, 3), 0.45f);
        spell->pen_flags = 0;
        particle_spell_segment(
            spell,
            vec3_cylindrical(angle, spell->radius * place, -0.03f),
            vec3_cylindrical(angle, spell->radius * place + 0.8f * length, length),
            state->size_start * particle_spell_random(h, 4, 0.7f, 1.2f),
            length > 0.01f ? 1.0f : 0.0f,
            PARTICLE_SPRITE_SPIKE
        );
    }
    particle_spell_dust(
        spell,
        0xE8F6FF,
        cast->hash,
        22,
        1.1f * spell->radius,
        0.5f,
        particle_spell_ramp(cast->age, 0.0f, 1.3f),
        0.5f
    );
    particle_spell_light(
        spell,
        { 0.0f, 0.6f, 0.0f },
        0.4f + 0.8f * (1.0f - particle_spell_ramp(cast->age, 0.0f, 0.5f)) * fade
    );
}

inline
void particle_skill_ice_wall(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 breaks = 0.8f * state->life;
    const int32 count = oms_clamp(particle_spell_amount(spell), 2, 60);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 place = 2.0f * ((f32) i + 0.5f) / (f32) count - 1.0f;
        const f32 start = 0.4f * fabsf(place);
        const f32 rise = particle_spell_ease(particle_spell_ramp(cast->age, start, start + 0.2f));
        const f32 length = state->height * particle_spell_random(h, 1, 0.7f, 1.1f)
            * (1.0f - 0.25f * place * place) * rise;
        const v3_f32 base = { place * spell->radius, -0.05f, i & 1 ? 0.16f : -0.10f };
        const v3_f32 top = {
            base.x + particle_spell_random(h, 2, -0.12f, 0.12f),
            length,
            base.z + particle_spell_random(h, 3, -0.1f, 0.1f)
        };
        if (cast->age < breaks) {
            particle_spell_pen(spell, 0.3f + 0.5f * particle_random(h, 4), 0.42f);
            spell->pen_flags = 0;
            particle_spell_segment(
                spell,
                base,
                top,
                state->size_start * particle_spell_random(h, 5, 0.8f, 1.2f),
                rise > 0.0f ? 1.0f : 0.0f,
                PARTICLE_SPRITE_SPIKE
            );
        } else {
            particle_spell_pieces(
                spell,
                0xC4E6FF,
                { base.x, 0.45f * length, base.z },
                h,
                9,
                2.0f,
                0.07f,
                cast->age - breaks,
                state->life - breaks
            );
        }
        const f32 mist = particle_spell_ramp(cast->age, start, start + 1.2f);
        particle_spell_pen_lit(spell, 0xE8F6FF);
        particle_spell_put(
            spell,
            { base.x, 0.25f + 0.3f * mist, 0.4f * (i & 1 ? 1.0f : -1.0f) },
            0.4f,
            mist > 0.0f ? 0.4f * (1.0f - mist) : 0.0f
        );
    }
    particle_spell_light(
        spell,
        { 0.0f, 0.6f, 0.0f },
        0.5f * (1.0f - particle_spell_ramp(cast->age, breaks, state->life))
    );
}

inline
void particle_skill_blizzard(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.12f, 0.15f);

    particle_spell_pen(spell, 0.5f);
    particle_spell_ground(spell, {}, 1.05f * spell->radius, 0.0f, 0.0f, 0.8f * alpha, PARTICLE_SPRITE_RING);
    particle_spell_pen_lit(spell, 0xE8F4FF);
    particle_spell_ground(
        spell,
        { 0.0f, 0.01f, 0.0f },
        spell->radius,
        0.2f * cast->age,
        0.0f,
        0.5f * alpha,
        PARTICLE_SPRITE_SWIRL
    );

    // Clouds at the top
    particle_spell_pen_lit(spell, 0x8C9CB4);
    for (int32 i = 0; i < 22; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 position = vec3_cylindrical(
            (f32) i * 2.39996f + 0.3f * cast->age,
            spell->radius * sqrtf(((f32) i + 0.5f) / 22.0f),
            state->height + 0.3f * particle_random(h, 1)
        );
        particle_spell_put(spell, position, 0.75f, 0.65f * alpha);
    }

    // The flakes whirl around the center
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 0.9f, i, &part); ++i) {
        const f32 angle = particle_random(part.hash, 4) * OMS_TWO_PI_F32 + 2.2f * part.age;
        const f32 distance = spell->radius * sqrtf(particle_random(part.hash, 3));
        const v3_f32 position = vec3_cylindrical(angle, distance, state->height * (1.0f - part.t));
        const v3_f32 way = vec3_cylindrical(angle + 1.57f, 0.05f, -0.09f);
        particle_spell_pen_lit(spell, 0xF4FAFF, 1.8f);
        particle_spell_line(
            spell,
            position,
            way,
            state->size_start,
            alpha * particle_spell_bell(part.t, 0.1f, 0.1f),
            PARTICLE_FLAG_SOLID
        );
    }
    for (int32 i = 0; particle_spell_stream(spell, 2, 9.0f, 0.9f, i, &part); ++i) {
        const v3_f32 target = particle_spell_in_area(spell, part.hash);
        const f32 level = state->height * (1.0f - part.age / 0.45f);
        if (level > 0.0f) {
            particle_spell_pen(spell, 0.4f, 0.5f);
            spell->pen_flags = 0;
            particle_spell_segment(
                spell,
                { target.x, level + 0.7f, target.z },
                { target.x, level, target.z },
                0.09f,
                alpha,
                PARTICLE_SPRITE_SPIKE
            );
        } else {
            particle_spell_pieces(
                spell,
                0xC8E8FF,
                { target.x, 0.03f, target.z },
                part.hash,
                5,
                2.0f,
                0.035f,
                part.age - 0.45f,
                0.45f
            );
        }
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 1.0f, 0.0f }, 0.6f * alpha);
}

inline
void particle_skill_frozen_orb(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 flight = 0.8f * state->life;
    const f32 size = spell->radius;
    const int32 count = oms_min(particle_spell_amount(spell), 120);

    // Shards fly to all sides while the orb moves on
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = flight * (f32) i / (f32) count;
        const f32 age = cast->age - start;
        if (age < 0.0f || age > 0.55f) {
            continue;
        }

        const v3_f32 from = { 0.0f, particle_skill_chest(spell), state->height * start / flight };
        const v3_f32 way = vec3_cylindrical((f32) i * 2.39996f, 1.0f, particle_spell_random(h, 1, -0.25f, 0.15f));
        particle_spell_pen(spell, 0.35f, 0.6f);
        spell->pen_flags = 0;
        particle_spell_segment(
            spell,
            vec3_fma(from, way, size + 4.0f * age),
            vec3_fma(from, way, size + 0.35f + 4.0f * age),
            state->size_start,
            1.0f - particle_spell_ramp(age, 0.35f, 0.55f),
            PARTICLE_SPRITE_SPIKE
        );
        particle_spell_pen(spell, 0.8f);
        particle_spell_segment(
            spell,
            vec3_fma(from, way, size + 4.0f * age),
            vec3_fma(from, way, size + 2.8f * age),
            0.03f,
            0.5f * (1.0f - age / 0.55f)
        );
    }

    const v3_f32 position = { 0.0f, particle_skill_chest(spell), state->height * oms_min(cast->age / flight, 1.0f) };
    if (cast->age < flight) {
        particle_spell_pen(spell, 1.0f, 0.9f);
        particle_spell_glow(spell, position, 2.1f * size, 0.7f);
        for (int32 i = 0; i < 14; ++i) {
            const v3_f32 way = particle_random_direction(particle_spell_hash(cast->hash, i + 300), -1.0f);
            particle_spell_pen(spell, 0.3f, 0.6f);
            spell->pen_flags = 0;
            particle_spell_segment(
                spell,
                position,
                vec3_fma(position, way, 1.2f * size),
                0.4f * size,
                1.0f,
                PARTICLE_SPRITE_SPIKE
            );
        }
        particle_spell_pen(spell, 0.0f, 1.3f);
        particle_spell_sprite(spell, position, 2.4f * size, 3.0f * cast->age, 0.9f, PARTICLE_SPRITE_STAR);
        particle_spell_light(spell, position, 1.0f);
    }
    particle_skill_flash(spell, position, 2.0f, cast->age - flight, 0.25f);
    particle_spell_pieces(
        spell,
        0xC4E6FF,
        position,
        cast->hash,
        40,
        4.0f,
        0.06f,
        cast->age - flight,
        state->life - flight
    );
}

inline
void particle_skill_frost_bomb(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 end = 0.65f * state->life;
    const f32 age = cast->age - end;
    const v3_f32 center = { 0.0f, 1.0f, 0.0f };
    if (age < 0.0f) {
        const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.4f));
        const f32 beat = cast->age * (1.0f + cast->t);
        const f32 pulse = 1.0f - (beat - floorf(beat));
        const int32 count = oms_clamp(particle_spell_amount(spell), 4, 40);
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const v3_f32 way = particle_random_direction(h, -1.0f);
            const f32 length = state->size_start * particle_spell_random(h, 1, 1.6f, 3.0f) * grow
                * (1.0f + 0.12f * pulse);
            particle_spell_pen(spell, particle_random(h, 2), 0.6f);
            spell->pen_flags = 0;
            particle_spell_segment(
                spell,
                center,
                vec3_fma(center, way, length),
                state->size_start * grow,
                1.0f,
                PARTICLE_SPRITE_SPIKE
            );
        }
        particle_spell_pen(spell, 0.6f, 1.1f);
        particle_spell_glow(spell, center, (0.5f + 0.3f * pulse) * grow, 0.6f * grow);
        particle_skill_ring(spell, {}, spell->radius, 1.0f - pulse, 1.0f);
        particle_spell_light(spell, center, 0.5f + 0.6f * pulse);
    } else {
        particle_skill_flash(spell, center, 1.2f * spell->radius, age, 0.35f);
        particle_skill_ring(spell, {}, 1.4f * spell->radius, age, 0.7f);
        particle_spell_pieces(spell, 0xA8D8FF, center, cast->hash, 40, 5.0f, 0.07f, age, state->life - end);
        particle_spell_sparks(spell, center, cast->hash, 50, 5.0f, age, 1.0f);
        particle_spell_dust(
            spell,
            0xE0F0FF,
            cast->hash,
            22,
            1.2f * spell->radius,
            0.5f,
            age / (state->life - end),
            0.6f
        );
        particle_spell_light(spell, center, 1.8f * (1.0f - particle_spell_ramp(age, 0.0f, 0.8f)));
    }
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 30.0f, 1.0f, i, &part); ++i) {
        const v3_f32 side = vec3_cylindrical(
            particle_random(part.hash, 1) * OMS_TWO_PI_F32,
            0.5f + 0.4f * part.t,
            0.9f - 0.8f * part.t
        );
        particle_spell_pen(spell, 0.3f);
        particle_spell_sprite(
            spell,
            side,
            0.07f,
            part.age,
            particle_spell_bell(part.t, 0.2f, 0.4f) * particle_skill_fade(cast, 0.6f),
            PARTICLE_SPRITE_STAR
        );
    }
    particle_spell_leave(spell, 0.0f);
}

inline
void particle_skill_ice_block(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 end = 0.82f * state->life;
    const f32 age = cast->age - end;
    if (age < 0.0f) {
        const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.3f));
        const f32 edge = 0.62f * state->height;
        particle_spell_pen(spell, 0.7f, 0.7f);
        spell->pen_flags = PARTICLE_FLAG_LIT;
        particle_skill_block(spell, { 0.0f, 0.5f * edge * grow, 0.0f }, edge * grow, 0.55f);
        particle_skill_block(spell, { 0.0f, 1.45f * edge * grow, 0.0f }, 0.9f * edge * grow, 0.55f);

        // Spikes at the corners + the bottom
        const int32 count = oms_clamp(particle_spell_amount(spell), 4, 40);
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const f32 angle = (f32) i / (f32) count * OMS_TWO_PI_F32;
            const f32 level = i & 1 ? 0.0f : 1.9f * edge * particle_random(h, 1);
            const v3_f32 foot = vec3_cylindrical(angle, 0.45f * edge, level * grow);
            const v3_f32 tip = vec3_cylindrical(
                angle,
                spell->radius * particle_spell_random(h, 2, 0.6f, 1.0f),
                (level + particle_spell_random(h, 3, 0.2f, 0.6f)) * grow
            );
            particle_spell_pen(spell, particle_random(h, 4), 0.6f);
            spell->pen_flags = 0;
            particle_spell_segment(spell, foot, tip, state->size_start * grow, 0.9f, PARTICLE_SPRITE_SPIKE);
        }
        ParticleSpellPart part;
        for (int32 i = 0; particle_spell_stream(spell, 1, 16.0f, 1.2f, i, &part); ++i) {
            const v3_f32 position = vec3_cylindrical(
                particle_random(part.hash, 1) * OMS_TWO_PI_F32,
                0.7f,
                2.0f * edge * particle_random(part.hash, 2) - 0.2f * part.t
            );
            particle_spell_pen(spell, 0.0f, 1.2f);
            particle_spell_sprite(
                spell,
                position,
                0.1f,
                0.0f,
                particle_spell_bell(part.t, 0.3f, 0.4f),
                PARTICLE_SPRITE_STAR
            );
        }
        particle_spell_leave(spell, 0.0f);
        particle_spell_pen(spell, 0.3f, 0.9f);
        particle_spell_ground(spell, {}, 1.3f * spell->radius * grow, 0.0f, 1.0f, 0.8f, PARTICLE_SPRITE_CRACKS);
        particle_spell_light(spell, { 0.0f, 0.9f, 0.0f }, 0.6f);
        return;
    }
    const v3_f32 center = { 0.0f, 0.55f * state->height, 0.0f };
    particle_spell_pieces(spell, 0xB8E0FF, center, cast->hash, 46, 3.6f, 0.11f, age, state->life - end);
    particle_skill_flash(spell, center, 1.5f, age, 0.25f);
    particle_spell_dust(spell, 0xE8F4FF, cast->hash, 16, 1.4f * spell->radius, 0.4f, age / (state->life - end), 0.6f);
    particle_spell_light(spell, center, 1.0f - particle_spell_ramp(age, 0.0f, 0.5f));
}

inline
void particle_skill_ring_of_frost(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.86f);
    const int32 count = oms_clamp(particle_spell_amount(spell), 6, 90);
    for (int32 i = 0; i < count; ++i) {
        // The spikes grow one after the other along the ring
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 place = (f32) i / (f32) count;
        const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, 0.8f * place, 0.8f * place + 0.25f));
        const f32 angle = place * OMS_TWO_PI_F32;
        const f32 r = spell->radius * particle_spell_random(h, 1, 0.92f, 1.04f);
        const f32 length = state->height * particle_spell_random(h, 2, 0.45f, 1.0f) * grow;
        particle_spell_pen(spell, particle_random(h, 3), 0.6f);
        spell->pen_flags = 0;
        particle_spell_segment(
            spell,
            vec3_cylindrical(angle, r, 0.0f),
            vec3_cylindrical(
                angle + particle_spell_random(h, 4, -0.08f, 0.08f),
                r * particle_spell_random(h, 5, 0.9f, 1.15f),
                length
            ),
            state->size_start * particle_spell_random(h, 6, 0.7f, 1.2f),
            grow > 0.0f ? fade : 0.0f,
            PARTICLE_SPRITE_SPIKE
        );
    }
    particle_spell_pen(spell, 0.6f);
    particle_spell_ground(
        spell,
        {},
        1.12f * spell->radius,
        0.0f,
        0.0f,
        fade * particle_spell_ramp(cast->age, 0.0f, 0.2f),
        PARTICLE_SPRITE_RING
    );
    particle_spell_pen(spell, 0.2f, 0.9f);
    particle_spell_ground(
        spell,
        { 0.0f, 0.01f, 0.0f },
        0.85f * spell->radius,
        0.2f * cast->age,
        0.0f,
        0.55f * fade * particle_spell_ramp(cast->age, 0.6f, 1.0f),
        PARTICLE_SPRITE_RUNES
    );
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 36.0f, 1.5f, i, &part); ++i) {
        const f32 angle = particle_random(part.hash, 1) * OMS_TWO_PI_F32 + 0.4f * part.t;
        particle_spell_pen(spell, 0.4f, 0.8f);
        particle_spell_glow(
            spell,
            vec3_cylindrical(angle, spell->radius, 0.2f + 0.6f * part.t),
            0.16f + 0.2f * part.t,
            0.4f * fade * particle_spell_bell(part.t, 0.2f, 0.6f)
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 0.9f * fade);
}

#endif
