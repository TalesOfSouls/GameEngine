/**
 * Skills of the light: healing, protection, holy attacks
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_HOLY_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_HOLY_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../Particle.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleFlag.h"
#include "../ParticleSprite.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellParts.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleSkillDraw.h"

// Light
inline
void particle_skill_consecration(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.06f, 0.15f);
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.4f));
    const f32 pulse = 0.85f + 0.15f * particle_wave(spell->time, 1.0f, 0.0f);
    particle_spell_pen(spell, 0.7f, 0.9f * pulse);
    particle_spell_ground(spell, {}, spell->radius * open, 0.0f, 1.0f, alpha, PARTICLE_SPRITE_CRACKS);
    particle_spell_ground(
        spell,
        { 0.0f, 0.01f, 0.0f },
        0.85f * spell->radius * open,
        1.3f,
        1.0f,
        alpha,
        PARTICLE_SPRITE_CRACKS
    );
    particle_spell_pen(spell, 1.0f, pulse);
    particle_spell_ground(
        spell,
        { 0.0f, 0.02f, 0.0f },
        1.08f * spell->radius * open,
        0.0f,
        0.0f,
        alpha,
        PARTICLE_SPRITE_RING
    );

    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.1f, i, &part); ++i) {
        const v3_f32 base = particle_spell_in_area(spell, part.hash);
        const f32 own = alpha * particle_spell_bell(part.t, 0.25f, 0.5f);
        particle_spell_pen(spell, 0.7f);
        if (part.number & 1) {
            particle_spell_segment(
                spell,
                base,
                { base.x, state->height * particle_spell_random(part.hash, 1, 0.5f, 1.0f), base.z },
                0.13f,
                0.75f * own,
                PARTICLE_SPRITE_PILLAR
            );
        } else {
            particle_spell_sprite(
                spell,
                { base.x, state->height * part.t, base.z },
                0.12f,
                0.0f,
                own,
                PARTICLE_SPRITE_STAR
            );
        }
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 1.2f * alpha * pulse);
}

inline
void particle_skill_healing_circle(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.08f, 0.15f);
    particle_spell_pen(spell, 0.7f);
    particle_spell_ground(spell, {}, spell->radius, 0.35f * cast->age, 0.0f, 0.9f * alpha, PARTICLE_SPRITE_RUNES);
    particle_spell_pen(spell, 1.0f);
    particle_spell_ground(
        spell,
        { 0.0f, 0.01f, 0.0f },
        1.1f * spell->radius,
        0.0f,
        0.0f,
        0.8f * alpha,
        PARTICLE_SPRITE_RING
    );
    const f32 beat = cast->age - floorf(cast->age);
    particle_skill_ring(spell, { 0.0f, 0.02f, 0.0f }, spell->radius, beat, 0.95f);

    // Curtain of light at the border
    for (int32 i = 0; i < 24; ++i) {
        const f32 angle = (f32) i / 24.0f * OMS_TWO_PI_F32 + 0.3f * cast->age;
        const v3_f32 base = vec3_cylindrical(angle, spell->radius, 0.0f);
        particle_spell_pen(spell, 1.0f);
        particle_spell_segment(
            spell,
            base,
            { base.x, 0.5f * state->height * (0.7f + 0.3f * particle_wave(
                spell->time,
                0.6f,
                3.0f * (f32) i / 24.0f
            )), base.z },
            0.2f,
            0.45f * alpha,
            PARTICLE_SPRITE_PILLAR
        );
    }
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.6f, i, &part); ++i) {
        const v3_f32 position = particle_spell_in_area(spell, part.hash, 0.1f + state->height * part.t);
        particle_spell_pen(spell, part.t, 1.1f);
        particle_spell_sprite(
            spell,
            position,
            part.number % 3 ? 0.08f : 0.17f,
            0.0f,
            alpha * particle_spell_bell(part.t, 0.15f, 0.4f),
            part.number % 3 ? PARTICLE_SPRITE_STAR : PARTICLE_SPRITE_PLUS
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.7f, 0.0f }, alpha);
}

inline
void particle_skill_hammer(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 hover = 0.3f * state->life;
    const f32 hit = hover + 0.16f;
    const f32 fall = particle_spell_ramp(cast->age, hover, hit);
    const f32 alpha = particle_spell_ramp(cast->age, 0.0f, 0.2f) * (1.0f - particle_spell_ramp(
        cast->age,
        hit + 0.5f,
        hit + 0.9f
    ));

    // It turns around the end of its handle
    const f32 angle = 0.35f + 1.22f * fall * fall;
    const f32 length = 0.75f * state->height;
    const v3_f32 grip = { 0.0f, 0.45f * state->height * (1.0f - fall) + 0.32f * length * 0.5f, -length };
    const v3_f32 head = { 0.0f, grip.y + length * cosf(angle), grip.z + length * sinf(angle) };
    particle_spell_pen(spell, 1.0f, 0.9f);
    particle_spell_segment(spell, grip, head, 0.42f * length, 0.45f * alpha, PARTICLE_SPRITE_STRIP);
    particle_spell_pen(spell, 0.6f, 0.7f);
    spell->pen_flags = 0;
    particle_spell_segment(spell, grip, head, 0.30f * length, alpha, PARTICLE_SPRITE_HAMMER);

    const f32 age = cast->age - hit;
    particle_skill_flash(spell, { 0.0f, 0.3f, 0.0f }, 2.6f, age, 0.3f);
    particle_skill_ring(spell, {}, 1.4f * spell->radius, age, 0.55f);
    particle_spell_pen(spell, 0.6f, 1.2f);
    particle_spell_ground(
        spell,
        {},
        spell->radius,
        0.0f,
        1.0f,
        age < 0.0f ? 0.0f : particle_skill_fade(cast, 0.6f),
        PARTICLE_SPRITE_CRACKS
    );
    particle_spell_sparks(
        spell,
        { 0.0f, 0.1f, 0.0f },
        cast->hash,
        oms_min(particle_spell_amount(spell), 100),
        5.0f,
        age,
        0.9f
    );
    particle_spell_pieces(spell, 0x7A6A56, { 0.0f, 0.05f, 0.0f }, cast->hash, 16, 3.6f, 0.055f, age, 1.2f);
    particle_spell_dust(
        spell,
        0xB0A080,
        cast->hash,
        14,
        1.2f * spell->radius,
        0.4f,
        particle_spell_ramp(age, 0.0f, 1.0f),
        0.5f
    );
    particle_spell_light(
        spell,
        age < 0.0f ? head : v3_f32 { 0.0f, 0.6f, 0.0f },
        age < 0.0f ? 0.8f * alpha : 2.0f * (1.0f - particle_spell_ramp(age, 0.0f, 0.8f))
    );
}

inline
void particle_skill_angel_wings(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.08f, 0.15f);
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->t, 0.05f, 0.25f));
    particle_skill_wings(
        spell,
        { 0.0f, 0.72f * state->height, 0.0f },
        spell->radius,
        open,
        0.10f * particle_wave(spell->time, 0.5f, 0.0f) * open,
        alpha
    );
    particle_spell_pen(spell, 0.6f, 1.1f);
    particle_spell_circle(spell, state->height + 0.2f, 0.24f, 0.0f, 0.0f, alpha * open, PARTICLE_SPRITE_RING);

    // Loose feathers
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.8f, i, &part); ++i) {
        const v3_f32 position = {
            particle_spell_random(part.hash, 1, -1.0f, 1.0f) * spell->radius + 0.15f * sinf(3.0f * part.age),
            (0.4f + particle_random(part.hash, 2)) * state->height * (1.0f - 0.7f * part.t),
            particle_spell_random(part.hash, 3, -0.4f, 0.1f)
        };
        particle_spell_pen(spell, part.t);
        if (part.number & 1) {
            particle_spell_sprite(
                spell,
                position,
                0.1f,
                0.0f,
                alpha * open * particle_spell_bell(part.t, 0.2f, 0.5f),
                PARTICLE_SPRITE_STAR
            );
        } else {
            particle_spell_pen_lit(spell, 0xFFF8E0, 1.7f);
            particle_skill_leaf(
                spell,
                position,
                0.09f,
                2.0f * part.age,
                0.3f,
                1.2f * sinf(3.0f * part.age),
                alpha * open * particle_spell_bell(part.t, 0.2f, 0.5f),
                0
            );
        }
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.7f * state->height, 0.0f }, alpha * open);
}

inline
void particle_skill_resurrection(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.1f, 0.25f);
    particle_spell_pen(spell, 0.7f);
    particle_spell_ground(spell, {}, 1.4f * spell->radius, 0.5f * cast->age, 0.0f, alpha, PARTICLE_SPRITE_RUNES);
    particle_spell_pen(spell, 1.0f);
    particle_spell_segment(
        spell,
        { 0.0f, state->height, 0.0f },
        {},
        spell->radius,
        0.55f * alpha,
        PARTICLE_SPRITE_STRIP
    );
    particle_spell_segment(
        spell,
        {},
        { 0.0f, state->height, 0.0f },
        0.7f * spell->radius,
        0.6f * alpha,
        PARTICLE_SPRITE_PILLAR
    );

    // Two ribbons wind around the light
    CONSTEXPR int32 POINTS = 26;
    v3_f32 points[POINTS];
    const f32 rise = particle_spell_ramp(cast->t, 0.05f, 0.5f);
    for (int32 i = 0; i < 2; ++i) {
        for (int32 k = 0; k < POINTS; ++k) {
            const f32 t = (f32) k / (f32) (POINTS - 1) * rise;
            points[k] = vec3_cylindrical(
                9.0f * t + (f32) i * OMS_PI_F32 - 2.0f * cast->age,
                0.75f * spell->radius * (1.0f - 0.4f * t),
                0.1f + 0.7f * state->height * t
            );
        }
        particle_spell_pen(spell, 0.3f, 1.1f);
        particle_spell_rope(spell, points, POINTS, 0.07f, 0.02f, alpha, PARTICLE_SPRITE_BEAM);
    }

    // The soul comes back
    const f32 back = particle_spell_ramp(cast->t, 0.3f, 0.65f);
    const v3_f32 soul = { 0.0f, 0.75f * state->height + (1.0f - 0.75f * state->height) * back * back, 0.0f };
    particle_spell_pen(spell, 0.1f, 1.3f);
    particle_spell_glow(spell, soul, 0.3f, back < 1.0f ? alpha : 0.0f);
    particle_spell_sprite(spell, soul, 0.75f, cast->age, back < 1.0f ? alpha : 0.0f, PARTICLE_SPRITE_STAR);
    const f32 age = cast->age - 0.65f * state->life;
    particle_skill_flash(spell, { 0.0f, 1.0f, 0.0f }, 2.4f, age, 0.4f);
    particle_skill_ring(spell, {}, 2.0f * spell->radius, age, 0.7f);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.5f, i, &part); ++i) {
        particle_spell_pen(spell, part.t, 1.1f);
        particle_spell_sprite(
            spell,
            particle_spell_in_area(spell, part.hash, 0.6f * state->height * part.t),
            0.10f,
            0.0f,
            alpha * particle_spell_bell(part.t, 0.15f, 0.5f),
            PARTICLE_SPRITE_STAR
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 1.0f, 0.0f }, alpha * (1.0f + back));
}

inline
void particle_skill_sanctuary(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.08f, 0.12f);
    const f32 size = spell->radius * particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.1f));
    const f32 hit = cast->age * 0.9f;
    particle_spell_pen(spell, 0.7f, 0.9f);
    Particle* const dome = particle_spell_put(
        spell,
        { 0.0f, 0.05f, 0.0f },
        size,
        0.9f * alpha,
        particle_sprite_flags(PARTICLE_FLAG_SPRITE, PARTICLE_SPRITE_SHIELD)
    );
    if (dome) {
        const v3_f32 way = particle_random_direction(particle_spell_hash(cast->hash, (int32) hit), 0.2f);
        dome->params[0] = hit - floorf(hit);
        dome->params[2] = way.x;
        dome->params[3] = way.z;
    }
    particle_spell_pen(spell, 1.0f);
    particle_spell_ground(spell, {}, 1.04f * size, 0.0f, 0.0f, alpha, PARTICLE_SPRITE_RING);
    particle_spell_ground(
        spell,
        { 0.0f, 0.01f, 0.0f },
        0.9f * size,
        0.2f * cast->age,
        0.0f,
        0.6f * alpha,
        PARTICLE_SPRITE_RUNES
    );
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.8f, i, &part); ++i) {
        particle_spell_pen(spell, part.t, 1.1f);
        particle_spell_sprite(
            spell,
            particle_spell_in_area(spell, part.hash, 0.6f * state->height * part.t),
            0.09f,
            0.0f,
            alpha * particle_spell_bell(part.t, 0.2f, 0.5f),
            PARTICLE_SPRITE_STAR
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.8f, 0.0f }, alpha);
}

inline
void particle_skill_holy_nova(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 way = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.55f));
    const f32 fade = particle_skill_fade(cast, 0.4f);
    const int32 count = oms_clamp(particle_spell_amount(spell), 8, 80);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 angle = (f32) i / (f32) count * OMS_TWO_PI_F32;
        const f32 r = spell->radius * way;
        particle_spell_pen(spell, 0.3f + 0.5f * particle_random(h, 1), 1.2f);
        particle_spell_segment(
            spell,
            vec3_cylindrical(angle, r, 0.0f),
            vec3_cylindrical(angle, 1.06f * r, state->height * particle_spell_random(h, 2, 0.5f, 1.0f)),
            0.28f,
            0.7f * fade,
            PARTICLE_SPRITE_PILLAR
        );
        if (i % 3 == 0) {
            particle_spell_pen(spell, 0.1f, 1.2f);
            particle_spell_sprite(
                spell,
                vec3_cylindrical(
                    angle + 0.3f,
                    r * particle_spell_random(h, 3, 0.4f, 0.9f),
                    0.4f + 1.2f * cast->t + 0.5f * particle_random(h, 4)
                ),
                0.16f,
                0.0f,
                fade,
                PARTICLE_SPRITE_PLUS
            );
        }
    }
    particle_spell_pen(spell, 0.5f, 1.2f);
    particle_spell_ground(spell, {}, oms_max(spell->radius * way, 0.05f), 0.0f, 0.0f, fade, PARTICLE_SPRITE_RING);
    particle_spell_ground(
        spell,
        { 0.0f, 0.01f, 0.0f },
        oms_max(0.8f * spell->radius * way, 0.05f),
        0.5f * cast->age,
        0.0f,
        0.8f * fade,
        PARTICLE_SPRITE_RUNES
    );
    particle_skill_flash(spell, { 0.0f, particle_skill_chest(spell), 0.0f }, 2.4f, cast->age, 0.4f);
    particle_spell_light(spell, { 0.0f, 1.0f, 0.0f }, 1.8f * fade);
}

inline
void particle_skill_solar_beam(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.15f))
        * (1.0f - particle_spell_ramp(cast->t, 0.85f, 1.0f));
    const v3_f32 sun = { 0.0f, state->height, 0.0f };

    // Rays of the sun, the shafts turn slowly around the middle
    for (int32 i = 0; i < 12; ++i) {
        const f32 angle = (f32) i / 12.0f * OMS_TWO_PI_F32 + 0.25f * cast->age;
        const f32 length = i & 1 ? 0.85f : 1.2f;
        particle_spell_pen(spell, 0.5f, 1.1f);
        particle_spell_segment(
            spell,
            { 0.35f * sinf(angle), sun.y + 0.35f * cosf(angle), 0.0f },
            { length * sinf(angle), sun.y + length * cosf(angle), 0.0f },
            0.16f,
            open,
            PARTICLE_SPRITE_SPIKE
        );
    }
    particle_spell_pen(spell, 0.6f);
    particle_spell_glow(spell, sun, 0.95f * open, 0.8f * open);
    particle_spell_pen(spell, 0.0f, 1.4f);
    particle_spell_glow(spell, sun, 0.55f * open, open);
    const int32 count = oms_clamp(particle_spell_amount(spell), 3, 40);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 angle = (f32) i / (f32) count * OMS_TWO_PI_F32 + 0.35f * cast->age;
        const v3_f32 foot = vec3_cylindrical(angle, spell->radius * (i % 3 == 0 ? 0.35f : 0.9f), 0.0f);
        particle_spell_pen(spell, 0.3f + 0.6f * particle_random(h, 1));
        particle_spell_segment(
            spell,
            foot,
            { 0.12f * foot.x, sun.y, 0.12f * foot.z },
            state->size_start,
            open * (0.3f + 0.15f * particle_wave(spell->time, 0.6f, particle_random(h, 2))),
            PARTICLE_SPRITE_STRIP
        );
    }
    particle_spell_pen(spell, 0.5f, 1.1f);
    particle_spell_ground(spell, {}, spell->radius * oms_max(open, 0.01f), 0.0f, 0.0f, open, PARTICLE_SPRITE_RING);
    particle_spell_ground(
        spell,
        { 0.0f, 0.01f, 0.0f },
        0.9f * spell->radius * oms_max(open, 0.01f),
        0.3f * cast->age,
        0.0f,
        0.7f * open,
        PARTICLE_SPRITE_RUNES
    );
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 34.0f, 1.3f, i, &part); ++i) {
        particle_spell_pen(spell, part.t, 1.2f);
        particle_spell_sprite(
            spell,
            particle_spell_in_area(spell, part.hash, 0.1f + 1.8f * part.t),
            0.1f,
            0.0f,
            open * particle_spell_bell(part.t, 0.2f, 0.4f),
            PARTICLE_SPRITE_STAR
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.7f, 0.0f }, 1.6f * open);
    particle_spell_light(spell, { 0.0f, sun.y - 0.5f, 0.0f }, 0.8f * open);
}

#endif
