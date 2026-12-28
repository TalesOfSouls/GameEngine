/**
 * Skills of the shadow: death, curses, demons
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_SHADOW_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_SHADOW_H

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

// Shadow + death
inline
void particle_skill_soul_reap(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.85f);
    const v3_f32 center = { 0.0f, particle_skill_chest(spell), 0.0f };
    const int32 count = oms_min(particle_spell_amount(spell), 40);
    CONSTEXPR int32 POINTS = 9;
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.55f * state->life * (f32) i / (f32) count;
        const f32 t = (cast->age - start) / (0.35f * state->life);
        if (t < 0.0f || t > 1.0f) {
            continue;
        }

        // From the ground in a curve to the caster
        v3_f32 points[POINTS];
        for (int32 k = 0; k < POINTS; ++k) {
            const f32 past = oms_max(t - 0.035f * (f32) k, 0.0f);
            const f32 way = past * past;
            points[k] = vec3_cylindrical(
                particle_random(h, 1) * OMS_TWO_PI_F32 + 1.6f * way,
                spell->radius * (1.0f - way) * particle_spell_random(h, 2, 0.7f, 1.0f),
                center.y * way + (0.2f + state->height * particle_random(h, 3)) * 4.0f * past * (1.0f - past)
            );
        }
        particle_spell_pen(spell, 0.7f);
        particle_spell_rope(spell, points, POINTS, 0.11f, 0.02f, 0.7f, PARTICLE_SPRITE_BEAM);
        particle_spell_pen(spell, 0.6f);
        particle_spell_glow(spell, points[0], 0.24f, 0.6f);
        particle_spell_pen(spell, 0.0f);
        particle_spell_sprite(
            spell,
            points[0],
            state->size_start,
            0.0f,
            particle_spell_bell(t, 0.1f, 0.1f),
            PARTICLE_SPRITE_SKULL
        );
    }
    const f32 full = particle_spell_ramp(cast->t, 0.3f, 0.85f);
    particle_spell_pen(spell, 0.8f, 1.1f);
    particle_spell_glow(spell, center, 0.2f + 0.45f * full, fade * particle_spell_ramp(cast->t, 0.2f, 0.4f));
    particle_skill_flash(spell, center, 1.6f, cast->age - 0.88f * state->life, 0.12f * state->life);
    particle_spell_light(spell, center, fade * (0.3f + 0.9f * full));
}

inline
void particle_skill_corpse_explosion(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 swell = 0.45f;
    const f32 age = cast->age - swell;
    const f32 grow = particle_spell_ramp(cast->age, 0.0f, swell);
    particle_spell_pen(spell, 0.7f, 0.8f + grow);
    particle_spell_glow(
        spell,
        { 0.0f, 0.3f, 0.0f },
        0.2f + 0.45f * grow + 0.04f * sinf(50.0f * grow),
        age < 0.0f ? 0.9f : 0.0f
    );

    const f32 left = state->life - swell;
    if (age < 0.0f) {
        return;
    }
    const f32 fade = 1.0f - particle_spell_ramp(age / left, 0.7f, 1.0f);
    const int32 count = oms_min(particle_spell_amount(spell), 200);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 way = particle_random_direction(h, 0.3f);
        const f32 speed = 5.0f * particle_spell_random(h, 1, 0.4f, 1.0f);
        f32 flight;
        const v3_f32 position = particle_spell_throw(
            { 0.0f, 0.3f, 0.0f },
            { way.x * speed, way.y * speed, way.z * speed },
            state->gravity,
            age,
            &flight
        );
        if (i % 4 == 0) {
            // Bones turn while they fly
            f32 sin_a;
            f32 cos_a;
            SINCOSF(8.0f * flight + (f32) i, sin_a, cos_a);
            const f32 half = 0.14f * particle_spell_random(h, 2, 0.6f, 1.2f);
            const v3_f32 end = { half * way.z, position.y < 0.05f ? 0.0f : half * sin_a, half * cos_a };
            particle_spell_pen_lit(spell, 0xE8DCC0);
            particle_spell_segment(
                spell,
                { position.x - end.x, position.y + 0.05f - end.y, position.z - end.z },
                { position.x + end.x, position.y + 0.05f + end.y, position.z + end.z },
                0.05f,
                fade,
                PARTICLE_SPRITE_BONE
            );
        } else {
            particle_spell_pen_lit(spell, i & 1 ? 0xA01018 : 0x6C0810);
            particle_spell_put(
                spell,
                { position.x, position.y + 0.02f, position.z },
                state->size_start * particle_spell_random(h, 3, 0.5f, 1.3f),
                fade,
                PARTICLE_FLAG_SOLID
            );
        }
    }
    particle_skill_flash(spell, { 0.0f, 0.5f, 0.0f }, 2.0f, age, 0.2f);
    particle_skill_ring(spell, {}, 1.3f * spell->radius, age, 0.5f);
    particle_spell_dust(
        spell,
        0x701018,
        cast->hash,
        16,
        spell->radius,
        0.5f,
        particle_spell_ramp(age, 0.0f, 1.0f),
        0.6f
    );
    particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, 1.4f * (1.0f - particle_spell_ramp(age, 0.0f, 0.6f)));
}

inline
void particle_skill_plague(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.15f, 0.2f);
    particle_skill_clouds(spell, 0x6C8C2C, cast->hash, 26, 0.8f * state->height, 0.75f, 0.38f * alpha);
    particle_skill_clouds(spell, 0x405818, cast->hash + 3U, 14, 0.4f * state->height, 0.65f, 0.4f * alpha);
    particle_spell_pen(spell, 1.0f, 0.7f);
    particle_spell_ground(spell, {}, spell->radius, 0.25f * cast->age, 0.0f, 0.5f * alpha, PARTICLE_SPRITE_SWIRL);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 2.0f, i, &part); ++i) {
        const v3_f32 position = particle_spell_in_area(spell, part.hash, 0.2f + state->height * part.t);
        const f32 own = alpha * particle_spell_bell(part.t, 0.2f, 0.4f);
        if (part.number % 6 == 0) {
            particle_spell_pen(spell, 0.2f, 0.8f);
            particle_spell_sprite(
                spell,
                position,
                0.3f + 0.15f * part.t,
                0.15f * sinf(3.0f * part.age),
                0.8f * own,
                PARTICLE_SPRITE_SKULL
            );
        } else {
            particle_spell_pen(spell, part.t);
            particle_spell_glow(
                spell,
                position,
                state->size_start * particle_spell_random(part.hash, 1, 0.5f, 1.2f),
                own
            );
        }
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.7f, 0.0f }, 0.6f * alpha);
}

inline
void particle_skill_evil_eye(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.12f, 0.12f);
    const v3_f32 center = { 0.0f, state->height + 0.08f * particle_wave(spell->time, 0.4f, 0.0f), 0.0f };
    for (int32 i = 0; i < 18; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 angle = (particle_random(h, 1) + 0.12f * cast->age) * OMS_TWO_PI_F32;
        particle_spell_pen_lit(spell, 0x140C1C, 0.7f);
        particle_spell_put(
            spell,
            { 0.9f * spell->radius * sinf(angle), center.y + 0.45f * spell->radius * cosf(angle), -0.1f },
            0.45f * spell->radius,
            0.6f * alpha
        );
    }

    // It looks around + blinks once
    const f32 blink = 1.0f - particle_spell_ramp(cast->t, 0.45f, 0.48f) + particle_spell_ramp(cast->t, 0.49f, 0.52f);
    particle_spell_pen(spell, 0.5f, 1.1f + 0.2f * particle_wave(spell->time, 0.9f, 0.0f));
    particle_spell_sprite(
        spell,
        center,
        spell->radius * (0.9f + 0.1f * alpha),
        0.06f * particle_wave(spell->time, 0.3f, 0.0f),
        alpha * blink,
        PARTICLE_SPRITE_EYE
    );

    // Waves of fear
    for (int32 i = 0; i < 3; ++i) {
        const f32 phase = 0.7f * cast->age + (f32) i / 3.0f;
        const f32 t = phase - floorf(phase);
        particle_spell_pen(spell, 1.0f);
        particle_spell_circle(
            spell,
            center.y * (1.0f - t) + 0.05f,
            spell->radius * (0.3f + 1.2f * t),
            0.0f,
            0.0f,
            0.6f * alpha * particle_spell_bell(t, 0.2f, 0.4f),
            PARTICLE_SPRITE_RING
        );
    }
    particle_spell_segment(
        spell,
        {},
        { 0.0f, center.y - 0.4f * spell->radius, 0.0f },
        0.9f * spell->radius,
        0.35f * alpha,
        PARTICLE_SPRITE_STRIP
    );
    particle_spell_light(spell, { 0.0f, center.y, 0.4f }, alpha);
}

inline
void particle_skill_death_mark(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 strike = 0.7f * state->life;
    const f32 age = cast->age - strike;
    const f32 beat = cast->age * (1.0f + 1.6f * cast->t);
    const f32 pulse = 1.0f + 0.18f * (1.0f - (beat - floorf(beat)));
    const f32 before = particle_spell_ramp(cast->age, 0.0f, 0.3f) * (1.0f - particle_spell_ramp(age, 0.0f, 0.15f));
    particle_spell_pen(spell, 0.8f);
    particle_spell_ground(spell, {}, spell->radius, -0.8f * cast->age, 0.0f, before, PARTICLE_SPRITE_RUNES);
    particle_spell_pen(spell, 0.4f, 1.1f);
    particle_spell_sprite(
        spell,
        { 0.0f, state->height + 0.55f, 0.0f },
        0.42f * pulse,
        0.0f,
        before,
        PARTICLE_SPRITE_SKULL
    );
    for (int32 i = 0; i < 12; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 phase = 0.8f * cast->age + particle_random(h, 1);
        const f32 t = phase - floorf(phase);
        particle_spell_pen_lit(spell, 0x181018, 0.8f);
        particle_spell_put(
            spell,
            vec3_cylindrical(
                particle_random(h, 2) * OMS_TWO_PI_F32,
                0.8f * spell->radius * (1.0f - 0.5f * t),
                1.3f * t
            ),
            0.16f + 0.15f * t,
            0.5f * before * particle_spell_bell(t, 0.2f, 0.5f)
        );
    }

    // Two crossed blades end it
    if (age >= 0.0f) {
        const f32 t = particle_spell_ramp(age, 0.0f, 0.45f);
        const v3_f32 center = { 0.0f, 0.55f * state->height, 0.25f };
        for (int32 i = 0; i < 2; ++i) {
            const f32 side = i ? 0.75f : -0.75f;
            const f32 grow = particle_spell_ramp(age, 0.08f * (f32) i, 0.08f * (f32) i + 0.1f);
            const v3_f32 from = { -side, center.y + 0.85f, center.z };
            particle_spell_pen(spell, 0.0f, 1.4f);
            particle_spell_segment(
                spell,
                from,
                vec3_lerp(from, { side, center.y - 0.85f, center.z }, grow),
                0.13f * (1.0f - t),
                1.0f - t
            );
        }
        particle_skill_flash(spell, center, 1.8f, age - 0.08f, 0.3f);
        particle_spell_sparks(spell, center, cast->hash, oms_min(particle_spell_amount(spell), 100), 4.5f, age, 0.8f);
        particle_spell_dust(
            spell,
            0x201424,
            cast->hash,
            14,
            1.3f * spell->radius,
            0.4f,
            particle_spell_ramp(age, 0.0f, 0.8f),
            0.7f
        );
    }
    particle_spell_light(
        spell,
        { 0.0f, 0.8f * state->height, 0.0f },
        0.6f * before + (age < 0.0f ? 0.0f : 1.6f * (1.0f - particle_spell_ramp(age, 0.0f, 0.5f)))
    );
}

inline
void particle_skill_void_rift(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.15f))
        * (1.0f - particle_spell_ramp(cast->t, 0.88f, 1.0f));
    const f32 middle = 0.62f * state->height;

    // Tear with a bright border, black inside. Two shapes that are tilted a bit look uneven
    // The particles are sorted by their distance -> the black part exists on both sides
    for (int32 i = 0; i < 8; ++i) {
        const int32 layer = i / 2;
        const f32 tilt = (i & 1 ? 0.13f : -0.10f) + 0.03f * particle_wave(spell->time, 0.8f, 0.5f * (f32) (i & 1));
        const f32 length = 0.5f * state->height * open * (i & 1 ? 0.86f : 1.0f)
            * (1.0f - 0.04f * (f32) oms_min(layer, 2));
        const v3_f32 middle_part = { i & 1 ? 0.07f : -0.05f, middle, layer < 2 ? 0.0f : (layer == 2 ? 0.08f : -0.08f) };
        const f32 width = 0.30f * spell->radius * open * (1.0f + 0.05f * particle_wave(
            spell->time,
            1.7f,
            0.3f * (f32) i
        ));
        if (layer == 0) {
            particle_spell_pen(spell, 0.9f);
            particle_spell_line(
                spell,
                middle_part,
                { tilt * length, length, 0.0f },
                1.9f * width,
                0.8f,
                PARTICLE_FLAG_FLAME | PARTICLE_FLAG_ROUND
            );
        } else if (layer == 1) {
            particle_spell_pen(spell, 0.1f, 1.1f);
            particle_spell_line(
                spell,
                middle_part,
                { tilt * length, length, 0.0f },
                1.12f * width,
                1.0f,
                PARTICLE_FLAG_SOLID
            );
        } else {
            particle_spell_pen_lit(spell, 0x04020A, 0.3f);
            particle_spell_line(
                spell,
                middle_part,
                { tilt * length, length, 0.0f },
                0.88f * width,
                1.0f,
                PARTICLE_FLAG_SOLID
            );
        }
    }

    // Everything around it is pulled in
    ParticleSpellPart part;
    const v3_f32 center = { 0.0f, middle, 0.05f };
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.1f, i, &part); ++i) {
        const v3_f32 way = particle_random_direction(part.hash, -0.9f);
        const f32 away = 1.6f * spell->radius * (1.0f - part.t * part.t);
        v3_f32 position = vec3_fma(center, way, away);
        v3_f32 next = vec3_fma(center, way, away + 0.22f);
        position.y = oms_max(position.y, 0.03f);
        next.y = oms_max(next.y, 0.03f);
        particle_spell_pen(spell, part.t);
        particle_spell_segment(
            spell,
            position,
            next,
            state->size_start,
            open * particle_spell_bell(part.t, 0.3f, 0.15f)
        );
    }
    particle_spell_leave(spell, 0.0f);
    for (int32 i = 0; i < 2; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + (int32) (cast->age * 5.0f) * 2);
        const v3_f32 way = particle_random_direction(h, -0.8f);
        v3_f32 end = vec3_fma(center, way, 1.2f * spell->radius);
        end.y = oms_max(end.y, 0.03f);
        particle_spell_bolt(
            spell,
            { 0.0f, middle + (i ? 0.25f : -0.25f) * state->height, 0.05f },
            end,
            h,
            0.02f,
            0.8f * open
        );
    }
    particle_spell_light(spell, { 0.0f, middle, 0.3f }, open);
}

inline
void particle_skill_eye_beam(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 power = particle_spell_ramp(cast->t, 0.12f, 0.18f) * (1.0f - particle_spell_ramp(cast->t, 0.88f, 1.0f));

    // Both beams sweep over the ground from one side to the other
    const f32 turn = 0.6f * sinf((cast->t - 0.5f) * 5.0f);
    const v3_f32 target = { sinf(turn) * state->height, 0.05f, cosf(turn) * state->height };
    for (int32 side = -1; side <= 1; side += 2) {
        const v3_f32 eye = { 0.08f * (f32) side, 1.6f / spell->size, 0.2f / spell->size };
        const v3_f32 end = { target.x + 0.12f * (f32) side, target.y, target.z };
        particle_spell_pen(spell, 1.0f);
        particle_spell_segment(spell, eye, end, 3.4f * state->size_start, 0.5f * power);
        particle_spell_pen(spell, 0.0f, 1.3f);
        particle_spell_segment(spell, eye, end, state->size_start, power);
        particle_spell_glow(
            spell,
            eye,
            0.12f,
            particle_spell_ramp(cast->t, 0.0f, 0.12f) * (1.0f - particle_spell_ramp(cast->t, 0.88f, 1.0f))
        );
    }
    particle_spell_pen(spell, 0.6f, 1.2f);
    particle_spell_glow(spell, target, 0.55f + 0.1f * particle_wave(spell->time, 9.0f, 0.0f), 0.9f * power);

    // Burning trail on the ground
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 0.9f, i, &part); ++i) {
        const f32 t = (cast->age - part.age) / state->life;
        if (t < 0.15f || t > 0.9f) {
            continue;
        }
        const f32 before = 0.6f * sinf((t - 0.5f) * 5.0f);
        const v3_f32 place = {
            sinf(before) * state->height + particle_spell_random(part.hash, 1, -0.2f, 0.2f), 0.15f + 0.6f * part.t,
            cosf(before) * state->height + particle_spell_random(part.hash, 2, -0.2f, 0.2f)
        };
        particle_spell_pen(spell, part.t);
        particle_spell_flame(
            spell,
            place,
            0.24f * (1.1f - 0.7f * part.t),
            0.9f * particle_spell_bell(part.t, 0.1f, 0.5f)
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { target.x, 0.5f, target.z }, 1.3f * power);
    particle_spell_light(spell, { 0.0f, 1.6f / spell->size, 0.5f }, 0.6f * power);
}

inline
void particle_skill_metamorphosis(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 change = 0.18f * state->life;
    const f32 age = cast->age - change;
    const f32 fade = particle_skill_fade(cast, 0.9f);
    if (age < 0.0f) {
        // Flames run up around the body before the change
        const f32 grow = cast->age / change;
        for (int32 i = 0; i < 40; ++i) {
            const f32 t = (f32) i / 40.0f;
            if (t > grow) {
                break;
            }
            particle_spell_pen(spell, t);
            particle_spell_flame(
                spell,
                vec3_cylindrical(
                    12.0f * t + 5.0f * cast->age,
                    0.75f * (1.0f - 0.4f * t),
                    1.3f * state->height * t + 0.1f
                ),
                0.26f,
                0.9f
            );
        }
        particle_spell_light(spell, { 0.0f, 1.0f, 0.0f }, 0.5f + grow);
        return;
    }

    // Leathery wings: bones + a membrane between them
    const f32 open = particle_spell_ease(particle_spell_ramp(age, 0.0f, 0.45f));
    const f32 flap = 0.12f * particle_wave(spell->time, 0.45f, 0.0f);
    const v3_f32 back = { 0.0f, 0.74f * state->height, -0.18f };
    for (int32 side = -1; side <= 1; side += 2) {
        const f32 s = (f32) side * spell->radius * open;
        const v3_f32 joint = { 0.45f * s, back.y + (0.55f + flap) * spell->radius, back.z - 0.15f };
        particle_spell_pen_lit(spell, 0x281C30);
        particle_spell_segment(spell, back, joint, 0.13f, fade, PARTICLE_SPRITE_ROPE);
        v3_f32 last = {};
        for (int32 i = 0; i < 4; ++i) {
            const f32 t = (f32) i / 3.0f;
            const v3_f32 end = {
                (1.0f - 0.72f * t) * s,
                back.y + (0.45f - 0.85f * t + flap) * spell->radius,
                back.z - 0.25f
            };
            particle_spell_pen_lit(spell, 0x281C30);
            particle_spell_segment(spell, joint, end, 0.08f, fade, PARTICLE_SPRITE_SPIKE);
            for (int32 k = 1; i > 0 && k <= 5; ++k) {
                const v3_f32 middle = vec3_lerp(last, end, (f32) k / 6.0f);
                particle_spell_pen_lit(spell, 0x4C2C5C);
                particle_spell_segment(
                    spell,
                    joint,
                    vec3_lerp(joint, middle, 0.92f),
                    0.2f * spell->radius,
                    0.85f * fade,
                    PARTICLE_SPRITE_SPIKE
                );
            }
            last = end;
        }

        // Horns + burning eyes
        particle_spell_pen_lit(spell, 0x181420);
        particle_spell_segment(
            spell,
            { 0.12f * (f32) side, state->height, 0.05f },
            { 0.36f * (f32) side, state->height + 0.42f, 0.12f },
            0.13f,
            fade,
            PARTICLE_SPRITE_SPIKE
        );
        particle_spell_pen(spell, 0.0f, 1.3f);
        particle_spell_glow(spell, { 0.08f * (f32) side, 0.91f * state->height, 0.24f }, 0.08f, fade);
    }
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 0.7f, i, &part); ++i) {
        const v3_f32 body = particle_spell_body(part.hash, state->height);
        particle_spell_pen(spell, part.t);
        particle_spell_flame(
            spell,
            { 1.25f * body.x, body.y + 0.5f * part.t, 1.4f * body.z },
            0.17f * (1.1f - 0.6f * part.t),
            0.6f * fade * particle_spell_bell(part.t, 0.2f, 0.5f)
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_skill_flash(spell, { 0.0f, 1.0f, 0.0f }, 2.0f, age, 0.3f);
    particle_skill_ring(spell, {}, 1.6f * spell->radius, age, 0.6f);
    particle_spell_sparks(spell, { 0.0f, 0.8f, 0.0f }, cast->hash, 40, 5.0f, age, 0.9f);
    particle_spell_light(spell, { 0.0f, 1.0f, 0.4f }, 0.9f * fade);
}

inline
void particle_skill_chaos_bolt(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 flight = 0.55f * state->life;
    const f32 way = oms_min(cast->age / flight, 1.0f);

    // A snake of fel fire winds itself to the target
    if (cast->age < flight + 0.35f) {
        CONSTEXPR int32 PARTS = 22;
        for (int32 i = PARTS - 1; i >= 0; --i) {
            const f32 place = cast->age / flight - 0.022f * (f32) i;
            if (place < 0.0f || place > 1.0f) {
                continue;
            }
            const f32 t = 1.0f - (f32) i / (f32) PARTS;
            const f32 z = 0.4f + (state->height - 0.4f) * place;
            const f32 wind = oms_min(4.0f * place * (1.0f - place), 1.0f);
            const v3_f32 position = {
                0.38f * wind * sinf(2.6f * z),
                particle_skill_chest(spell) + 0.25f * wind * cosf(3.4f * z),
                z
            };
            particle_spell_pen(spell, 1.0f - 0.7f * t);
            particle_spell_glow(spell, position, state->size_start * (0.4f + 1.1f * t), 0.8f * t);
            particle_spell_pen(spell, 0.0f, 1.3f);
            particle_spell_glow(spell, position, 0.55f * state->size_start * t, t);
        }
    }
    if (way < 1.0f) {
        const f32 z = 0.4f + (state->height - 0.4f) * way;
        particle_spell_pen(spell, 0.2f, 1.3f);
        particle_spell_sprite(
            spell,
            { 0.38f * oms_min(
                4.0f * way * (1.0f - way),
                1.0f
            ) * sinf(2.6f * z), particle_skill_chest(spell) + 0.1f, z },
            0.34f,
            0.0f,
            1.0f,
            PARTICLE_SPRITE_SKULL
        );
        particle_spell_light(spell, { 0.0f, particle_skill_chest(spell), z }, 1.2f);
    }
    const f32 age = cast->age - flight;
    const v3_f32 target = { 0.0f, particle_skill_chest(spell), state->height };
    particle_spell_blast(spell, target, cast->hash, 40, 0.4f, spell->radius, age, state->life - flight);
    particle_skill_flash(spell, target, 1.6f, age, 0.3f);
    particle_spell_sparks(spell, target, cast->hash, oms_min(particle_spell_amount(spell), 100), 4.5f, age, 0.9f);
    particle_skill_ring(spell, { 0.0f, 0.0f, target.z }, 1.3f * spell->radius, age, 0.5f);
    if (age >= 0.0f) {
        particle_spell_light(spell, target, 1.8f * (1.0f - particle_spell_ramp(age, 0.0f, 0.6f)));
    }
}

#endif
