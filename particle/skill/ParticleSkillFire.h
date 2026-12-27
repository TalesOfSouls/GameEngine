/**
 * Skills of the fire
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_FIRE_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_FIRE_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleSprite.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellParts.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleSkillDraw.h"
#include "ParticleSkillUtils.h"

/**
 * Cone out of the mouth of a dragon
 *
 * @param ParticleSpell*            spell   Spell
 * @param const ParticleSpellPart*  cast    Cast
 * @param bool                      is_fire false = frost
 *
 * @return void
 */
inline
void particle_skill_breath(ParticleSpell* const spell, const ParticleSpellPart* const cast, bool is_fire) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_min(particle_spell_amount(spell), 420);
    const f32 flight = 0.75f;
    const f32 duration = state->life - flight;
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 age = cast->age - duration * ((f32) i + particle_random(h, 1)) / (f32) count;
        if (age < 0.0f || age >= flight) {
            continue;
        }

        const f32 t = age / flight;
        const f32 way = state->height * (1.0f - (1.0f - t) * sqrtf(1.0f - t));
        const v3_f32 direction = {
            particle_spell_random(h, 2, -0.42f, 0.42f),
            particle_spell_random(h, 3, -0.22f, 0.16f),
            1.0f
        };
        const v3_f32 position = {
            direction.x * way,
            oms_max(particle_skill_chest(spell) + 0.25f + direction.y * way - (is_fire ? 0.0f : 0.2f * t), 0.1f),
            0.25f + way
        };
        const f32 alpha = particle_spell_bell(t, 0.08f, 0.6f);
        if (is_fire) {
            if (i % 5 == 0) {
                particle_spell_pen_lit(spell, 0x403834);
                particle_spell_put(
                    spell,
                    { position.x, position.y + 0.4f * t, position.z },
                    0.15f + 0.5f * t,
                    0.35f * alpha * t
                );
            } else {
                particle_spell_pen(spell, t, 1.1f);
                particle_spell_glow(spell, position, 0.10f + 0.5f * t * particle_spell_random(h, 4, 0.6f, 1.1f), alpha);
            }
        } else if (i % 4 == 0) {
            particle_spell_pen(spell, 0.3f, 0.6f);
            spell->pen_flags = 0;
            particle_spell_segment(
                spell,
                position,
                { position.x + 0.22f * direction.x, position.y + 0.22f * direction.y, position.z + 0.22f },
                state->size_start,
                alpha,
                PARTICLE_SPRITE_SPIKE
            );
        } else {
            particle_spell_pen(spell, t, 0.7f);
            particle_spell_glow(
                spell,
                position,
                0.08f + 0.42f * t * particle_spell_random(h, 4, 0.6f, 1.1f),
                0.55f * alpha
            );
        }
    }
    const f32 active = 1.0f - particle_spell_ramp(cast->age, duration, state->life);
    particle_spell_light(spell, { 0.0f, particle_skill_chest(spell), 0.3f * state->height }, active);
    particle_spell_light(
        spell,
        { 0.0f, particle_skill_chest(spell), 0.7f * state->height },
        active * particle_spell_ramp(cast->age, 0.2f, 0.6f)
    );
}

// Fire
inline
void particle_skill_fire_wall(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 width = 2.0f * spell->radius * particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.12f));
    const f32 fade = particle_skill_fade(cast, 0.82f);
    particle_skill_flames(spell, 1, state->rate, width, state->height, state->size_start, fade);

    particle_spell_pen(spell, 0.6f, 1.2f);
    particle_spell_segment(spell, { -0.5f * width, 0.05f, 0.0f }, { 0.5f * width, 0.05f, 0.0f }, 0.22f, fade);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 2, 24.0f, 1.3f, i, &part); ++i) {
        const f32 x = particle_spell_random(part.hash, 1, -0.5f, 0.5f) * width;
        particle_spell_pen(spell, part.t, 1.3f);
        particle_spell_glow(
            spell,
            {
                x + 0.12f * sinf(6.0f * part.age + 9.0f * particle_random(part.hash, 2)),
                0.3f + (state->height + 0.6f) * part.t,
                0.0f
            },
            0.03f,
            fade * particle_spell_bell(part.t, 0.1f, 0.4f)
        );
    }
    particle_spell_leave(spell, 0.0f);
    for (int32 i = -1; i <= 1; ++i) {
        particle_spell_light(
            spell,
            { 0.35f * (f32) i * width, 0.6f, 0.0f },
            fade * (0.9f + 0.1f * particle_wave(spell->time, 6.0f, 0.3f * (f32) i))
        );
    }
}

inline
void particle_skill_fire_nova(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 way = particle_spell_ease(cast->t);
    const int32 count = oms_min(particle_spell_amount(spell), 200);

    // Two waves of flames
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 angle = ((f32) i + particle_random(h, 1)) / (f32) count * OMS_TWO_PI_F32;
        const f32 late = 0.25f * particle_random(h, 2);
        const f32 t = particle_spell_ramp(cast->t, late * 0.5f, 1.0f);
        if (t <= 0.0f) {
            continue;
        }
        const v3_f32 position = vec3_cylindrical(
            angle,
            spell->radius * particle_spell_ease(t) * (1.0f - late),
            0.12f + state->height * t * particle_random(h, 3)
        );
        particle_spell_pen(spell, t);
        particle_spell_flame(
            spell,
            position,
            state->size_start * particle_spell_random(h, 4, 0.7f, 1.3f) * (1.0f - 0.4f * t),
            1.0f - t
        );
    }
    particle_skill_ring(spell, {}, 1.1f * spell->radius, cast->age, 0.7f * state->life);
    particle_skill_flash(spell, { 0.0f, 0.8f, 0.0f }, 2.0f, cast->age, 0.25f);
    particle_spell_sparks(spell, { 0.0f, 0.4f, 0.0f }, cast->hash, 40, 5.0f, cast->age, 0.9f);
    particle_spell_pen_lit(spell, 0x181210, 0.6f);
    particle_spell_ground(spell, {}, spell->radius * way, 0.0f, 1.0f, 0.7f * (1.0f - cast->t), PARTICLE_SPRITE_CRACKS);
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 1.6f * (1.0f - cast->t));
}

inline
void particle_skill_flame_pillar(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 warn = 0.25f * state->life;
    const f32 active = particle_spell_ramp(cast->age, warn, warn + 0.1f)
        * (1.0f - particle_spell_ramp(cast->t, 0.75f, 0.95f));

    particle_spell_pen(spell, 0.7f, 1.1f);
    particle_spell_ground(
        spell,
        {},
        1.25f * spell->radius,
        cast->age,
        0.0f,
        particle_spell_bell(cast->t, 0.15f, 0.2f),
        PARTICLE_SPRITE_RUNES
    );
    particle_spell_pen(spell, 0.8f);
    particle_spell_segment(
        spell,
        {},
        { 0.0f, state->height, 0.0f },
        0.85f * spell->radius,
        0.7f * active,
        PARTICLE_SPRITE_PILLAR
    );
    particle_spell_pen(spell, 0.1f, 1.3f);
    particle_spell_segment(
        spell,
        {},
        { 0.0f, 0.9f * state->height, 0.0f },
        0.4f * spell->radius,
        0.9f * active,
        PARTICLE_SPRITE_PILLAR
    );

    // Flames wind upwards
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 0.9f, i, &part); ++i) {
        const v3_f32 position = vec3_cylindrical(
            particle_random(part.hash, 1) * OMS_TWO_PI_F32 + 5.0f * part.age,
            spell->radius * particle_spell_random(part.hash, 2, 0.4f, 0.9f) * (1.0f - 0.4f * part.t),
            0.2f + state->height * 0.9f * part.t
        );
        particle_spell_pen(spell, part.t);
        particle_spell_flame(
            spell,
            position,
            state->size_start * particle_spell_random(part.hash, 3, 0.6f, 1.2f),
            active * particle_spell_bell(part.t, 0.1f, 0.5f)
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_skill_ring(spell, {}, 2.0f * spell->radius, cast->age - warn, 0.5f);
    particle_spell_sparks(spell, { 0.0f, 0.2f, 0.0f }, cast->hash, 30, 5.0f, cast->age - warn, 0.9f);
    particle_spell_light(spell, { 0.0f, 1.0f, 0.0f }, 0.2f + 1.4f * active);
    particle_spell_light(spell, { 0.0f, 0.7f * state->height, 0.0f }, active);
}

inline
void particle_skill_phoenix(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 flight = 0.75f * state->life;
    const f32 t = particle_spell_ramp(cast->age, 0.0f, flight);
    const f32 fade = 1.0f - particle_spell_ramp(cast->age, flight, flight + 0.15f);
    const v3_f32 center = { 0.0f, 1.0f + 0.9f * sinf(t * OMS_PI_F32), state->height * t };
    const f32 flap = 0.55f * particle_wave(spell->time, 2.2f, 0.0f);

    particle_skill_wings(spell, center, spell->radius, 0.75f + 0.25f * particle_spell_ramp(t, 0.0f, 0.2f), flap, fade);

    // Body, head with a beak + a long tail
    for (int32 i = 0; i < 9 && fade > 0.0f; ++i) {
        const f32 k = (f32) i / 8.0f;
        particle_spell_pen(spell, k, 1.2f);
        particle_spell_glow(
            spell,
            {
                0.05f * sinf(6.0f * k + 9.0f * cast->age),
                center.y + 0.22f - 0.4f * k,
                center.z + 0.45f * spell->radius * (1.0f - 2.6f * k)
            },
            0.22f * spell->radius * (1.1f - 0.7f * k),
            fade
        );
    }
    particle_spell_pen(spell, 0.0f, 1.5f);
    particle_spell_segment(
        spell,
        { 0.0f, center.y + 0.24f, center.z + 0.5f * spell->radius },
        { 0.0f, center.y + 0.14f, center.z + 0.78f * spell->radius },
        0.07f,
        fade,
        PARTICLE_SPRITE_SPIKE
    );

    // Flames that stay behind
    const int32 count = oms_min(particle_spell_amount(spell), 200);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = flight * (f32) i / (f32) count;
        const f32 age = cast->age - start;
        if (age < 0.0f || age > 0.7f) {
            continue;
        }
        const f32 then = start / flight;
        particle_spell_pen(spell, age / 0.7f);
        particle_spell_flame(
            spell,
            {
                particle_spell_random(h, 1, -0.9f, 0.9f) * spell->radius,
                1.0f + 0.9f * sinf(then * OMS_PI_F32) + particle_spell_random(h, 2, -0.2f, 0.3f),
                state->height * then - 0.3f
            },
            state->size_start * particle_spell_random(h, 3, 0.5f, 1.1f),
            0.8f * (1.0f - age / 0.7f)
        );
    }
    const v3_f32 end = { 0.0f, 1.0f, state->height };
    particle_spell_blast(spell, end, cast->hash, 26, 0.3f, 1.1f, cast->age - flight, state->life - flight);
    particle_spell_sparks(spell, end, cast->hash, 26, 5.0f, cast->age - flight, 0.8f);
    particle_spell_light(spell, center, 1.0f + 0.5f * (1.0f - fade));
}

inline
void particle_skill_fire_trap(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 trigger = 0.5f * state->life;

    // It blinks faster until it explodes
    const f32 wait = particle_spell_ramp(cast->age, 0.0f, trigger);
    const f32 blink = 0.55f + 0.45f * sinf(wait * wait * 45.0f);
    const f32 visible = 1.0f - particle_spell_ramp(cast->age, trigger, trigger + 0.1f);
    particle_spell_pen(spell, 0.8f, 0.6f + 0.8f * blink);
    particle_spell_ground(spell, {}, 0.55f * spell->radius, 0.7f * cast->age, 0.0f, visible, PARTICLE_SPRITE_RUNES);
    particle_spell_pen(spell, 0.3f, 0.5f + blink);
    particle_spell_glow(spell, { 0.0f, 0.12f, 0.0f }, 0.14f + 0.05f * blink, visible);
    for (int32 i = 0; i < 3; ++i) {
        const f32 angle = (f32) i / 3.0f * OMS_TWO_PI_F32;
        particle_spell_pen_lit(spell, 0x6C6058);
        particle_spell_segment(
            spell,
            vec3_cylindrical(angle, 0.26f, 0.0f),
            vec3_cylindrical(angle, 0.12f, 0.2f),
            0.06f,
            visible,
            PARTICLE_SPRITE_SPIKE
        );
    }

    const f32 age = cast->age - trigger;
    particle_spell_blast(
        spell,
        { 0.0f, 0.3f, 0.0f },
        cast->hash,
        oms_min(particle_spell_amount(spell), 120),
        state->size_start,
        0.9f * spell->radius,
        age,
        state->life - trigger
    );
    particle_spell_sparks(spell, { 0.0f, 0.2f, 0.0f }, cast->hash, 40, 6.0f, age, 0.9f);
    particle_spell_pieces(
        spell,
        0x4A4038,
        { 0.0f, 0.1f, 0.0f },
        cast->hash,
        16,
        4.0f,
        0.05f,
        age,
        state->life - trigger
    );
    particle_skill_ring(spell, {}, 1.3f * spell->radius, age, 0.45f);
    particle_spell_light(
        spell,
        { 0.0f, 0.5f, 0.0f },
        age < 0.0f ? 0.4f * blink : 2.0f * (1.0f - particle_spell_ramp(age, 0.0f, 0.7f))
    );
}

inline
void particle_skill_flameblast(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 charge = 0.62f * state->life;
    const f32 age = cast->age - charge;
    if (age < 0.0f) {
        // The area grows with every stage
        const f32 grow = cast->age / charge;
        const f32 stage = oms_min(
            floorf(grow * 5.0f) + particle_spell_ease(particle_spell_ramp(
                grow * 5.0f - floorf(grow * 5.0f),
                0.0f,
                0.4f
            )),
            5.0f
        ) / 5.0f;
        const f32 size = spell->radius * oms_max(stage, 0.12f);
        particle_spell_pen(spell, 0.8f - 0.6f * grow, 1.0f + 0.5f * grow);
        particle_spell_ground(spell, {}, size, 0.8f * cast->age, 0.0f, 0.9f, PARTICLE_SPRITE_RUNES);
        particle_spell_ground(spell, { 0.0f, 0.01f, 0.0f }, size, 0.0f, 0.0f, 0.9f, PARTICLE_SPRITE_RING);
        particle_spell_glow(spell, { 0.0f, 0.25f, 0.0f }, 0.3f + 0.6f * grow, 0.8f);
        ParticleSpellPart part;
        for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 0.6f, i, &part); ++i) {
            const v3_f32 position = vec3_cylindrical(
                particle_random(part.hash, 1) * OMS_TWO_PI_F32 + 2.0f * part.t,
                size * (1.0f - part.t),
                0.2f + 0.5f * part.t
            );
            particle_spell_pen(spell, 1.0f - part.t, 1.2f);
            particle_spell_glow(spell, position, 0.1f, particle_spell_bell(part.t, 0.2f, 0.2f));
        }
        particle_spell_leave(spell, 0.0f);
        particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 0.4f + 0.8f * grow);
        return;
    }

    const f32 life = state->life - charge;
    particle_spell_blast(spell, { 0.0f, 0.3f, 0.0f }, cast->hash, 90, state->size_start, spell->radius, age, life);
    particle_skill_flash(spell, { 0.0f, 0.8f, 0.0f }, 1.4f * spell->radius, age, 0.35f);
    particle_skill_ring(spell, {}, 1.4f * spell->radius, age, 0.6f);
    particle_spell_sparks(spell, { 0.0f, 0.4f, 0.0f }, cast->hash, 60, 6.0f, age, 1.2f);
    particle_spell_pen(spell, 0.7f, 1.2f);
    particle_spell_ground(spell, {}, spell->radius, 0.0f, 1.0f, 1.0f - age / life, PARTICLE_SPRITE_CRACKS);
    particle_spell_light(spell, { 0.0f, 1.0f, 0.0f }, 2.4f * (1.0f - particle_spell_ramp(age, 0.0f, 0.9f)));
}

inline
void particle_skill_molten_shell(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 end = 0.8f * state->life;
    const f32 age = cast->age - end;
    const v3_f32 center = { 0.0f, 0.55f * state->height, 0.0f };
    const int32 count = oms_clamp(particle_spell_amount(spell), 6, 80);
    if (age < 0.0f) {
        const f32 heat = particle_spell_ramp(cast->t, 0.55f, 0.8f);
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const f32 grow = particle_spell_ease(particle_spell_ramp(
                cast->age,
                0.5f * particle_random(h, 1),
                0.5f * particle_random(h, 1) + 0.4f
            ));

            // Plates are evenly spread on a sphere
            const f32 y = 1.0f - 2.0f * ((f32) i + 0.5f) / (f32) count;
            const v3_f32 way = vec3_cylindrical(2.399963f * (f32) i + 0.25f * cast->age, sqrtf(1.0f - y * y), y);
            const f32 distance = spell->radius * (1.0f + 0.8f * (1.0f - grow) + 0.05f * heat * particle_wave(
                spell->time,
                6.0f,
                particle_random(h, 2)
            ));
            const v3_f32 position = { way.x * distance, oms_max(
                center.y + way.y * 1.15f * distance,
                0.05f
            ), way.z * distance };
            particle_spell_pen_lit(spell, i % 2 ? 0x3C302C : 0x54443C);
            particle_spell_cube(spell, position, state->size_start * grow, h, 0.0f, grow);
            particle_spell_pen(spell, 0.6f, 0.8f + heat);
            particle_spell_glow(
                spell,
                vec3_lerp(center, position, 0.88f),
                1.2f * state->size_start,
                grow * (0.45f + 0.5f * heat)
            );
        }
        particle_spell_light(spell, center, 0.5f + 0.9f * heat);
        return;
    }
    particle_spell_blast(spell, center, cast->hash, 50, 0.45f, 1.7f * spell->radius, age, state->life - end);
    particle_skill_flash(spell, center, 2.4f * spell->radius, age, 0.3f);
    particle_skill_ring(spell, {}, 2.4f * spell->radius, age, 0.5f);
    particle_spell_pieces(
        spell,
        0x4C3C34,
        center,
        cast->hash,
        count,
        4.5f,
        0.6f * state->size_start,
        age,
        state->life - end
    );
    particle_spell_sparks(spell, center, cast->hash, 40, 5.0f, age, 0.9f);
    particle_spell_light(spell, center, 2.0f * (1.0f - particle_spell_ramp(age, 0.0f, 0.7f)));
}

inline
void particle_skill_explosive_arrow(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 flight = 0.35f / particle_skill_speed(state);
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 8);
    const f32 end = 0.62f * state->life;
    const f32 age = cast->age - end;
    const v3_f32 target = { 0.0f, 0.1f, state->height };
    for (int32 i = 0; i < count && age < 0.0f; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.22f * (f32) i;
        const f32 t = particle_spell_ramp(cast->age, start, start + flight);
        if (cast->age < start) {
            break;
        }

        // The arrows stick in the ground, their fuses burn faster + faster
        const v3_f32 hit = {
            particle_spell_random(h, 1, -0.4f, 0.4f),
            target.y,
            target.z + particle_spell_random(h, 2, -0.4f, 0.4f)
        };
        v3_f32 head = vec3_lerp(v3_f32{ 0.0f, 1.08f * particle_skill_chest(spell), 0.3f }, hit, t);
        head.y += 1.4f * t * (1.0f - t);
        const v3_f32 tail = {
            head.x * 0.9f,
            head.y + 0.75f * (t < 1.0f ? 0.25f : 0.85f),
            head.z - 0.75f * (t < 1.0f ? 0.95f : 0.5f)
        };
        particle_spell_pen_lit(spell, 0xB09870);
        particle_spell_segment(spell, tail, head, 0.12f, 1.0f, PARTICLE_SPRITE_ARROW);
        particle_spell_pen(spell, 0.5f, 1.3f);
        const f32 blink = 0.6f + 0.4f * particle_wave(spell->time, 2.0f + 8.0f * cast->t, particle_random(h, 3));
        particle_spell_glow(spell, vec3_lerp(head, tail, 0.25f), state->size_start * (0.7f + 0.5f * blink), blink);
        particle_spell_pen(spell, 0.0f, 1.4f);
        particle_spell_sprite(
            spell,
            vec3_lerp(head, tail, 0.25f),
            0.22f * blink,
            5.0f * cast->age,
            1.0f,
            PARTICLE_SPRITE_STAR
        );
    }
    particle_spell_blast(spell, target, cast->hash, 70, 0.55f, spell->radius, age, state->life - end);
    particle_skill_flash(spell, { 0.0f, 0.5f, target.z }, 1.3f * spell->radius, age, 0.3f);
    particle_skill_ring(spell, { 0.0f, 0.0f, target.z }, 1.3f * spell->radius, age, 0.5f);
    particle_spell_sparks(spell, target, cast->hash, 50, 5.0f, age, 1.0f);
    particle_spell_pieces(spell, 0x6A5848, target, cast->hash, 16, 4.0f, 0.06f, age, state->life - end);
    particle_spell_light(
        spell,
        { 0.0f, 0.6f, target.z },
        age < 0.0f
            ? 0.6f * particle_spell_ramp(cast->age, 0.0f, 1.0f)
            : 2.0f * (1.0f - particle_spell_ramp(age, 0.0f, 0.7f))
    );
}

inline
void particle_skill_deep_breath(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 t = particle_spell_ramp(cast->t, 0.0f, 0.62f);
    const f32 fade = particle_spell_bell(oms_min(cast->t / 0.68f, 1.0f), 0.08f, 0.1f);
    const f32 z = state->height * t;
    const v3_f32 body = { 0.0f, 2.3f + 0.12f * particle_wave(spell->time, 1.1f, 0.25f), z };

    // Dragon: neck, body + tail are one rope, the wings beat
    if (fade > 0.0f && cast->t < 0.68f) {
        CONSTEXPR int32 POINTS = 12;
        v3_f32 points[POINTS];
        for (int32 i = 0; i < POINTS; ++i) {
            const f32 u = (f32) i / (f32) (POINTS - 1);
            points[i] = {
                0.12f * u * u * particle_wave(spell->time, 1.0f, -u),
                body.y + 0.25f * (1.0f - u) * (1.0f - u),
                body.z + 1.0f - 2.6f * u
            };
        }
        particle_spell_pen_lit(spell, 0x7C2C20);
        particle_spell_rope(spell, points, POINTS, 0.42f, 0.06f, fade);
        particle_spell_segment(
            spell,
            { 0.0f, points[0].y + 0.05f, points[0].z - 0.1f },
            { 0.0f, points[0].y - 0.1f, points[0].z + 0.55f },
            0.4f,
            fade,
            PARTICLE_SPRITE_SPIKE
        );
        const f32 flap = particle_wave(spell->time, 1.1f, 0.0f);
        for (int32 side = -1; side <= 1; side += 2) {
            const f32 s = (f32) side;
            particle_spell_pen_lit(spell, 0xD8C8A0);
            particle_spell_segment(
                spell,
                { 0.09f * s, points[0].y + 0.1f, points[0].z },
                { 0.2f * s, points[0].y + 0.35f, points[0].z - 0.4f },
                0.09f,
                fade,
                PARTICLE_SPRITE_SPIKE
            );
            const v3_f32 joint = { 0.95f * s, body.y + 0.35f + 0.45f * flap, body.z + 0.35f };
            particle_spell_pen_lit(spell, 0x7C2C20);
            particle_spell_segment(
                spell,
                { 0.12f * s, body.y + 0.1f, body.z + 0.2f },
                joint,
                0.16f,
                fade,
                PARTICLE_SPRITE_ROPE
            );
            for (int32 i = 0; i < 9; ++i) {
                const f32 u = (f32) i / 8.0f;
                particle_spell_pen_lit(spell, i % 4 == 0 ? 0x7C2C20 : 0xB85038);
                particle_spell_segment(
                    spell,
                    joint,
                    { (2.1f - 1.7f * u) * s, body.y + (0.3f + 0.75f * flap) * (1.0f - u), body.z + 0.1f - 1.0f * u },
                    i % 4 == 0 ? 0.1f : 0.34f,
                    fade,
                    PARTICLE_SPRITE_SPIKE
                );
            }
        }
        for (int32 i = 0; i < 26; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const f32 phase = 2.6f * cast->age + particle_random(h, 1);
            const f32 u = phase - floorf(phase);
            const v3_f32 mouth = { 0.0f, points[0].y - 0.05f, points[0].z + 0.45f };
            const v3_f32 hit = { particle_spell_random(h, 2, -0.6f, 0.6f), 0.1f, mouth.z + 0.7f };
            particle_spell_pen(spell, u, 1.1f);
            particle_spell_glow(spell, vec3_lerp(mouth, hit, u), 0.1f + 0.35f * u, fade * (1.0f - 0.7f * u));
        }
        particle_spell_light(spell, { 0.0f, 1.0f, z + 1.3f }, 1.3f * fade);
    }

    // The burning ground stays behind it
    const int32 count = oms_min(particle_spell_amount(spell), 200);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 200);
        const f32 place = particle_random(h, 1);
        const f32 age = cast->t - 0.62f * place - 0.05f;
        if (age < 0.0f) {
            continue;
        }
        const f32 phase = 1.4f * cast->age + particle_random(h, 2);
        const f32 u = phase - floorf(phase);
        particle_spell_pen(spell, u);
        particle_spell_flame(
            spell,
            {
                particle_spell_random(h, 3, -1.0f, 1.0f) * spell->radius,
                0.15f + 0.6f * u,
                1.3f + (state->height - 0.3f) * place
            },
            state->size_start * (1.1f - 0.7f * u),
            particle_spell_bell(u, 0.15f, 0.5f) * particle_skill_fade(cast, 0.8f)
        );
    }
    particle_spell_light(
        spell,
        { 0.0f, 0.5f, 0.35f * state->height },
        0.9f * particle_spell_ramp(cast->t, 0.25f, 0.35f) * particle_skill_fade(cast, 0.8f)
    );
}

#endif
