/**
 * Events of a figure: loot, level up, teleport, death, gathering, summon
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SPELL_PARTICLE_SPELL_FIGURE_H
#define COMS_PARTICLE_SPELL_PARTICLE_SPELL_FIGURE_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../Particle.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleFlag.h"
#include "../ParticleSprite.h"
#include "../ParticleVariantTypes.h"
#include "ParticleSpell.h"
#include "ParticleSpellDraw.h"
#include "ParticleSpellParts.h"
#include "ParticleSpellTime.h"

inline
void particle_spell_loot(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 pulse = 0.85f + 0.15f * particle_wave(spell->time, state->blink, 0.0f);

    // Better items have a higher pillar with more sparks
    const f32 rank = (f32) state->variant / (f32) (PARTICLE_RARITY_COUNT - 1);
    const f32 height = state->height * (0.4f + 0.6f * rank);
    const f64 rounds = spell->time * (f64) state->turns;

    particle_spell_pen(spell, 1.0f);
    particle_spell_segment(
        spell,
        {},
        { 0.0f, height, 0.0f },
        0.6f * spell->radius,
        0.75f * pulse,
        PARTICLE_SPRITE_PILLAR
    );
    particle_spell_pen(spell, 0.0f, 1.3f);
    particle_spell_segment(
        spell,
        {},
        { 0.0f, 0.8f * height, 0.0f },
        0.18f * spell->radius,
        0.9f,
        PARTICLE_SPRITE_PILLAR
    );
    particle_spell_pen(spell, 0.8f, pulse);
    particle_spell_circle(spell, PARTICLE_SPELL_GROUND, 1.2f * spell->radius, 0.0f, 0.0f, 0.9f, PARTICLE_SPRITE_RING);
    if (state->variant >= PARTICLE_RARITY_EPIC) {
        particle_spell_circle(
            spell,
            2.0f * PARTICLE_SPELL_GROUND,
            2.2f * spell->radius,
            (f32) (rounds - floor(rounds)),
            0.0f,
            0.8f,
            PARTICLE_SPRITE_RUNES
        );
    }

    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate * (0.4f + rank), state->life, i, &part); ++i) {
        const v3_f32 position = vec3_cylindrical(
            (particle_random(part.hash, 6) + 0.4f * part.t) * OMS_TWO_PI_F32,
            spell->radius * particle_spell_random(part.hash, 7, 0.4f, 1.3f), 0.55f * height * part.t
        );
        particle_spell_pen(spell, part.t, 1.2f);
        particle_spell_sprite(
            spell, position, 2.0f * (state->size_start + (state->size_end - state->size_start) * part.t), 0.0f,
            particle_spell_bell(part.t, 0.1f, 0.5f), PARTICLE_SPRITE_STAR
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, pulse * (0.5f + 0.5f * rank));
}

inline
void particle_spell_level_up(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    // The pillar shoots up + gets thinner
    const f32 pillar = 1.0f - particle_spell_ramp(cast.t, 0.25f, 0.75f);
    const f32 height = state->height * particle_spell_ease(particle_spell_ramp(cast.t, 0.0f, 0.1f));
    particle_spell_pen(spell, 1.0f);
    particle_spell_segment(
        spell,
        {},
        { 0.0f, height, 0.0f },
        spell->radius * (0.4f + 0.6f * pillar),
        pillar,
        PARTICLE_SPRITE_PILLAR
    );
    particle_spell_pen(spell, 0.0f, 1.2f);
    particle_spell_segment(
        spell,
        {},
        { 0.0f, 0.8f * height, 0.0f },
        0.35f * spell->radius * pillar,
        pillar,
        PARTICLE_SPRITE_PILLAR
    );

    for (int32 i = 0; i < 3; ++i) {
        const f32 rise = particle_spell_ramp(cast.t, 0.08f + 0.13f * (f32) i, 0.5f + 0.13f * (f32) i);
        if (rise > 0.0f && rise < 1.0f) {
            particle_spell_pen(spell, rise, 1.2f);
            particle_spell_circle(
                spell, 0.1f + 0.5f * state->height * rise, spell->radius * (1.15f - 0.4f * rise), 0.0f, 0.0f,
                particle_spell_bell(rise, 0.1f, 0.5f), PARTICLE_SPRITE_RING
            );
        }
    }

    const f32 flash = particle_spell_ramp(cast.t, 0.0f, 0.12f);
    particle_spell_pen(spell, 0.0f, 1.6f);
    particle_spell_sprite(spell, { 0.0f, 1.0f, 0.0f }, 2.2f * flash, 0.0f, 1.0f - flash, PARTICLE_SPRITE_STAR);

    // Stars that are thrown up + sink slowly
    const int32 count = particle_spell_amount(spell);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i);
        const f32 age = cast.age - 0.2f * particle_random(h, 14);
        const f32 life = state->life * particle_spell_random(h, 2, 0.5f, 0.9f);
        if (age < 0.0f || age >= life) {
            continue;
        }

        const f32 way = 1.0f - expf(-3.0f * age);
        const v3_f32 position = vec3_cylindrical(
            (particle_random(h, 6) + 0.1f * age) * OMS_TWO_PI_F32,
            spell->radius * (0.3f + 1.2f * way * particle_random(h, 7)),
            oms_max(0.8f + state->height * 0.6f * way * particle_random(h, 5) - 0.35f * age, 0.03f)
        );
        const f32 twinkle = 0.6f + 0.4f * sinf(12.0f * age + 6.0f * particle_random(h, 9));
        particle_spell_pen(spell, age / life, 1.2f * twinkle);
        particle_spell_sprite(spell, position, 2.0f * state->size_start, 0.0f, 1.0f - age / life, PARTICLE_SPRITE_STAR);
    }
    particle_spell_light(spell, { 0.0f, 1.2f, 0.0f }, 0.3f * (1.0f - cast.t) + pillar);
}

inline
void particle_spell_teleport(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    // An effect that happens once is the arrival, otherwise the figure disappears first
    const f32 t = spell->emitter->is_once ? 0.55f + 0.45f * cast.t : cast.t;
    const int32 count = particle_spell_amount(spell);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(spell->emitter->seed, i);
        const v3_f32 body = particle_spell_body(h, state->height);

        // It dissolves from the head to the feet + forms again from the feet to the head
        const f32 level = body.y / oms_max(state->height, 0.1f);
        const f32 leave = particle_spell_ramp(
            t,
            0.12f + 0.15f * (1.0f - level),
            0.32f + 0.15f * (1.0f - level) + 0.05f * particle_random(h, 1)
        );
        const f32 arrive = particle_spell_ramp(
            t,
            0.55f + 0.12f * level,
            0.75f + 0.12f * level + 0.05f * particle_random(h, 2)
        );
        const f32 away = t < 0.5f ? leave : 1.0f - particle_spell_ease(arrive);
        const f32 alpha = (1.0f - away) * particle_spell_ramp(t, 0.0f, 0.05f)
            * (1.0f - particle_spell_ramp(t, 0.92f, 1.0f));
        if (alpha <= 0.0f) {
            continue;
        }

        f32 sin_a;
        f32 cos_a;
        SINCOSF(away * 3.5f, sin_a, cos_a);
        const f32 wide = 1.0f + 1.8f * away;
        const v3_f32 position = {
            (body.x * cos_a + body.z * sin_a) * wide,
            body.y + away * away * 1.6f,
            (body.z * cos_a - body.x * sin_a) * wide
        };
        particle_spell_pen(spell, 0.7f * particle_random(h, 7) + 0.3f * away);
        particle_spell_put(
            spell,
            position,
            state->size_start * (1.0f - 0.6f * away),
            alpha,
            PARTICLE_FLAG_SOLID | PARTICLE_FLAG_FLAME
        );
    }

    // Pillar + rings in the moments it disappears + arrives
    const f32 moments[2] = { (t - 0.3f) / 0.22f, (t - 0.52f) / 0.22f };
    for (int32 i = 0; i < 2; ++i) {
        const f32 m = moments[i];
        if (m <= 0.0f || m >= 1.0f) {
            continue;
        }

        const f32 alpha = particle_spell_bell(m, 0.3f, 0.6f);
        particle_spell_pen(spell, 1.0f, 1.2f);
        particle_spell_segment(
            spell,
            {},
            { 0.0f, 2.2f * state->height, 0.0f },
            0.5f * spell->radius * (1.2f - m),
            alpha,
            PARTICLE_SPRITE_PILLAR
        );
        particle_spell_pen(spell, 0.3f, 1.3f);
        particle_spell_circle(
            spell,
            PARTICLE_SPELL_GROUND,
            spell->radius * (0.3f + 1.1f * m),
            0.0f,
            0.0f,
            1.0f - m,
            PARTICLE_SPRITE_RING
        );
        particle_spell_light(spell, { 0.0f, 0.5f * state->height, 0.0f }, 1.5f * alpha);
    }
    particle_spell_pen(spell, 1.0f);
    particle_spell_circle(
        spell,
        0.5f * PARTICLE_SPELL_GROUND,
        spell->radius,
        0.3f * t,
        0.0f,
        particle_spell_bell(t, 0.1f, 0.15f),
        PARTICLE_SPRITE_RUNES
    );
}

inline
void particle_spell_death(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    const int32 variant = state->variant;

    // The soul leaves a body behind that only fades away
    const int32 count = particle_spell_amount(spell, variant == PARTICLE_DEATH_CUBES ? 0.6f : 1.0f);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(spell->emitter->seed, i);
        const v3_f32 body = particle_spell_body(h, state->height);
        const f32 level = body.y / oms_max(state->height, 0.1f);
        const f32 appear = particle_spell_ramp(cast.t, 0.0f, 0.04f);

        if (variant == PARTICLE_DEATH_CUBES) {
            // Falls apart, every cube is thrown away a bit
            const f32 age = oms_max(cast.age - 0.25f - 0.1f * particle_random(h, 14), 0.0f);
            const v3_f32 direction = particle_random_direction(h, 0.2f);
            f32 flight;
            v3_f32 position = particle_spell_throw(
                body,
                { 1.6f * direction.x, 1.5f * direction.y * particle_random(h, 1), 1.6f * direction.z },
                state->gravity,
                age,
                &flight
            );
            position.y += state->size_start;
            particle_spell_pen(spell, particle_random(h, 7), 0.9f);
            spell->pen_flags = PARTICLE_FLAG_LIT;
            particle_spell_cube(
                spell, position, 1.3f * state->size_start, h, age > 0.0f ? 1.2f * flight : 0.0f,
                appear * (1.0f - particle_spell_ramp(cast.t, 0.8f, 1.0f))
            );
            continue;
        }

        if (variant == PARTICLE_DEATH_SOUL) {
            particle_spell_pen(spell, particle_random(h, 7), 0.6f);
            particle_spell_put(
                spell,
                body,
                state->size_start,
                0.5f * appear * (1.0f - particle_spell_ramp(cast.t, 0.1f + 0.3f * level, 0.25f + 0.3f * level))
            );
            continue;
        }

        // Ash: glowing border that moves from the head to the feet, afterwards the flakes fly away with the wind
        const f32 start = 0.1f + 0.35f * (1.0f - level) + 0.05f * particle_random(h, 14);
        const f32 away = oms_max(cast.t - start, 0.0f) * state->life;
        const f32 life = 1.2f * particle_spell_random(h, 2, 0.6f, 1.0f);
        if (away >= life) {
            continue;
        }

        const v3_f32 position = {
            body.x + 0.5f * away * away + 0.1f * sinf(5.0f * away + 6.0f * particle_random(h, 8)),
            oms_max(body.y + 0.35f * away - 0.25f * away * away * particle_random(h, 9), 0.02f),
            body.z + 0.12f * sinf(4.0f * away + 6.0f * particle_random(h, 10))
        };
        const bool is_ember = away > 0.0f && away < 0.35f * life && particle_random(h, 11) < 0.5f;
        if (is_ember) {
            particle_spell_pen(spell, 1.0f, 1.3f);
            particle_spell_glow(spell, position, 0.7f * state->size_start, 1.0f);
        } else {
            particle_spell_pen_lit(spell, state->color_start, 0.7f + 0.6f * particle_random(h, 7));
            Particle* const flake = particle_spell_put(
                spell, position, 1.3f * state->size_start * (1.0f - 0.4f * away / life), appear * (1.0f - away / life),
                particle_sprite_flags(PARTICLE_FLAG_SPRITE, PARTICLE_SPRITE_FLAKE)
            );
            if (flake) {
                // It tumbles after it came off
                flake->params[0] = particle_random(h, 40) * OMS_TWO_PI_F32 + 2.0f * away;
                flake->params[2] = 0.45f + 0.5f * fabsf(cosf(5.0f * away + 6.0f * particle_random(h, 41)));
                flake->params[3] = 100.0f * particle_random(h, 42);
            }
        }
    }

    if (variant == PARTICLE_DEATH_SOUL) {
        // Head of the soul + a ribbon behind it
        const f32 rise = particle_spell_ramp(cast.t, 0.15f, 1.0f);
        if (rise > 0.0f) {
            const f32 alpha = particle_spell_bell(rise, 0.1f, 0.35f);
            v3_f32 previous = {};
            for (int32 i = 0; i <= 14; ++i) {
                const f32 behind = oms_max(rise - 0.022f * (f32) i, 0.0f);
                const v3_f32 point = {
                    0.18f * sinf(9.0f * behind),
                    0.6f * state->height + 2.6f * behind,
                    0.12f * cosf(7.0f * behind) - 0.12f
                };
                if (!i) {
                    particle_spell_pen(spell, 0.6f);
                    particle_spell_glow(spell, point, 0.3f, 0.8f * alpha);
                    particle_spell_pen(spell, 0.0f, 1.4f);
                    particle_spell_glow(spell, point, 0.15f, alpha);
                    particle_spell_light(spell, point, 0.8f * alpha);
                } else {
                    particle_spell_pen(spell, (f32) i / 14.0f);
                    particle_spell_segment(
                        spell,
                        previous,
                        point,
                        0.12f * (1.0f - (f32) i / 16.0f),
                        alpha * (1.0f - (f32) i / 15.0f)
                    );
                }
                previous = point;
            }
        }
    } else if (variant == PARTICLE_DEATH_ASH) {
        particle_spell_light(
            spell,
            { 0.0f, state->height * (1.0f - 2.0f * cast.t), 0.0f },
            cast.t < 0.5f ? 0.6f : 0.0f
        );
    }
}

inline
void particle_spell_gathering(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    const v3_f32 point = { 0.0f, state->height, 0.0f };
    const int32 count = particle_spell_amount(spell);
    if (state->variant == PARTICLE_GATHERING_ORE) {
        particle_spell_pieces(
            spell,
            0x88847E,
            point,
            cast.hash,
            count / 2,
            0.8f * state->speed,
            state->size_start,
            cast.age,
            state->life
        );
        particle_spell_sparks(spell, point, cast.hash, count, 1.6f * state->speed, cast.age, 0.45f);
        const f32 flash = particle_spell_ramp(cast.age, 0.0f, 0.12f);
        particle_spell_pen(spell, 0.0f, 1.6f);
        particle_spell_sprite(spell, point, 0.45f, particle_random(cast.hash, 6), 1.0f - flash, PARTICLE_SPRITE_STAR);
        particle_spell_light(spell, point, 1.0f - particle_spell_ramp(cast.age, 0.0f, 0.2f));

        return;
    }

    const bool is_wood = state->variant == PARTICLE_GATHERING_WOOD;
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i);
        const v3_f32 direction = particle_random_direction(h, 0.1f);
        const f32 v = state->speed * particle_spell_random(h, 1, 0.4f, 1.0f);
        f32 flight;
        v3_f32 position = particle_spell_throw(
            point,
            { direction.x * v, direction.y * v, direction.z * v },
            is_wood ? state->gravity : 0.35f * state->gravity,
            cast.age,
            &flight
        );
        position.y += 0.02f;
        particle_spell_pen(spell, particle_random(h, 7), 0.8f);
        spell->pen_flags = PARTICLE_FLAG_LIT;
        const f32 alpha = 1.0f - particle_spell_ramp(cast.t, 0.75f, 1.0f);
        if (is_wood) {
            // Long chips
            const f32 angle = (particle_random(h, 40) + 2.0f * flight) * OMS_TWO_PI_F32;
            const v3_f32 half = vec3_cylindrical(
                angle,
                1.6f * state->size_start,
                0.9f * state->size_start * cosf(1.7f * angle)
            );
            particle_spell_line(spell, position, half, 0.35f * state->size_start, alpha, PARTICLE_FLAG_SOLID);
        } else {
            Particle* const leaf = particle_spell_put(
                spell,
                position,
                1.6f * state->size_start,
                alpha,
                PARTICLE_FLAG_LEAF
            );
            if (leaf) {
                leaf->params[0] = particle_random(h, 40) * OMS_TWO_PI_F32 + 3.0f * flight;
                leaf->params[2] = position.y > 0.03f ? sinf(6.0f * flight + 3.0f * particle_random(h, 41)) : 0.0f;
                leaf->params[3] = position.y > 0.03f ? 4.0f * flight : 0.0f;
            }
        }
    }

    // Saw dust or pollen
    particle_spell_pen_lit(spell, is_wood ? 0xD0B080 : 0xC0D080);
    for (int32 i = 0; i < 6 && cast.t < 0.7f; ++i) {
        const v3_f32 direction = particle_random_direction(particle_spell_hash(cast.hash, i + 60), -1.0f);
        const f32 way = 0.25f * particle_spell_ease(cast.t / 0.7f);
        particle_spell_put(
            spell, vec3_fma(point, direction, way),
            0.1f + 0.1f * cast.t, 0.35f * (1.0f - cast.t / 0.7f)
        );
    }
}

inline
void particle_spell_summon(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    // The circles rise one after another out of the first one, then everything flashes up
    CONSTEXPR f32 FLASH = 0.78f;
    const f32 end = 1.0f - particle_spell_ramp(cast.t, FLASH, 1.0f);
    CONSTEXPR int32 CIRCLES = 4;
    for (int32 i = 0; i < CIRCLES; ++i) {
        const f32 appear = particle_spell_ease(particle_spell_ramp(cast.t, 0.13f * (f32) i, 0.13f * (f32) i + 0.18f));
        if (appear <= 0.0f) {
            continue;
        }

        const f32 level = (f32) i / (f32) (CIRCLES - 1);
        particle_spell_pen(spell, level, cast.t > FLASH ? 1.6f : 1.0f);
        particle_spell_circle(
            spell,
            PARTICLE_SPELL_GROUND + state->height * level * appear,
            spell->radius * (1.0f - 0.55f * level) * (0.6f + 0.4f * appear),
            (i & 1 ? -1.0f : 1.0f) * state->turns * cast.age * (1.0f + (f32) i),
            0.0f,
            appear * end,
            PARTICLE_SPRITE_RUNES
        );
    }

    // Everything flows into the center
    const int32 count = particle_spell_amount(spell, 2.0f);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i);
        const f32 start = 0.7f * state->life * (f32) i / (f32) count;
        const f32 t = (cast.age - start) / 0.9f;
        if (t < 0.0f || t >= 1.0f) {
            continue;
        }

        const f32 level = 0.45f * state->height;
        const v3_f32 position = vec3_cylindrical(
            (particle_random(h, 6) + 0.35f * t) * OMS_TWO_PI_F32,
            1.1f * spell->radius * (1.0f - t),
            0.05f + level * t * t
        );
        particle_spell_pen(spell, t, 1.2f);
        particle_spell_glow(spell, position, state->size_start, particle_spell_ramp(t, 0.0f, 0.2f));
    }

    const f32 grow = particle_spell_ramp(cast.t, 0.2f, FLASH);
    const v3_f32 center = { 0.0f, 0.45f * state->height, 0.0f };
    particle_spell_pen(spell, 1.0f);
    particle_spell_glow(spell, center, 0.5f * grow, 0.8f * end);
    particle_spell_pen(spell, 0.0f, 1.4f);
    particle_spell_glow(spell, center, 0.25f * grow, end);
    if (cast.t > FLASH) {
        const f32 flash = particle_spell_ramp(cast.t, FLASH, 0.9f);
        particle_spell_sprite(spell, center, 2.0f, 0.4f * flash, 1.0f - flash, PARTICLE_SPRITE_STAR);
        particle_spell_pen(spell, 0.8f, 1.2f);
        particle_spell_segment(
            spell,
            {},
            { 0.0f, 2.0f * state->height, 0.0f },
            0.5f * spell->radius * end,
            end,
            PARTICLE_SPRITE_PILLAR
        );
        particle_spell_sparks(spell, center, cast.hash, 40, 4.5f, cast.age - FLASH * state->life, 0.8f);
    }
    particle_spell_light(spell, center, 0.3f + 0.5f * grow * end + (cast.t > FLASH ? end : 0.0f));
}

#endif
