/**
 * Attacks: slash, ground warning, shockwave, spikes, meteor, arrow rain, hit, smite
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SPELL_PARTICLE_SPELL_ATTACK_H
#define COMS_PARTICLE_SPELL_PARTICLE_SPELL_ATTACK_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleFlag.h"
#include "../ParticleSprite.h"
#include "../ParticleVariantTypes.h"
#include "../skill/ParticleAffinity.h"
#include "ParticleSpell.h"
#include "ParticleSpellDraw.h"
#include "ParticleSpellParts.h"
#include "ParticleSpellTime.h"

// Kinds
inline
void particle_spell_slash(ParticleSpell* const spell) NO_EXCEPT
{
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    // The swings alternate: horizontal, from the left, from the right
    static const v3_f32 NORMALS[3] = { {0.0f, 0.956f, -0.292f}, {0.64f, 0.768f, 0.0f}, {-0.64f, 0.768f, 0.0f} };
    static const v3_f32 FORWARDS[3] = { {0.0f, 0.292f, 0.956f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f} };
    const int32 swing = (int32) (cast.hash % 3);
    const v3_f32 n = NORMALS[swing];
    const v3_f32 f = FORWARDS[swing];
    const v3_f32 side = { f.y * n.z - f.z * n.y, f.z * n.x - f.x * n.z, f.x * n.y - f.y * n.x };
    const v3_f32 center = { 0.0f, spell->state->height, 0.0f };

    const f32 alpha = 1.0f - particle_spell_ramp(cast.t, 0.6f, 1.0f);
    particle_spell_pen(spell, 0.7f);
    particle_spell_plane(spell, center, n, f, spell->radius, cast.t, alpha, PARTICLE_SPRITE_SLASH);
    particle_spell_pen(spell, 0.0f, 1.3f);
    particle_spell_plane(
        spell,
        { center.x, center.y + 0.01f, center.z },
        n,
        f,
        0.96f * spell->radius,
        cast.t,
        0.7f * alpha,
        PARTICLE_SPRITE_SLASH
    );

    // Sparks start when the tip passes, same angles as in the shader (sprite_pattern)
    const int32 count = particle_spell_amount(spell);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i);
        const f32 place = particle_random(h, 6);
        const f32 age = cast.age - place * spell->state->life / 1.6f;
        const f32 life = 0.5f * spell->state->life * particle_spell_random(h, 2, 0.5f, 1.0f);
        if (age < 0.0f || age >= life) {
            continue;
        }

        f32 sin_a;
        f32 cos_a;
        SINCOSF(-2.0f + 4.0f * place, sin_a, cos_a);
        const f32 r = spell->radius * particle_spell_random(h, 1, 0.8f, 1.0f);

        // Along the movement of the tip
        const f32 way = 2.5f * age;
        const f32 along = cos_a * way;
        const f32 back = -sin_a * way;
        particle_spell_pen(spell, age / life);
        particle_spell_line(
            spell,
            {
                center.x + f.x * (cos_a * r + back) + side.x * (sin_a * r + along),
                center.y + f.y * (cos_a * r + back) + side.y * (sin_a * r + along) - 2.0f * age * age,
                center.z + f.z * (cos_a * r + back) + side.z * (sin_a * r + along)
            },
            {
                (side.x * cos_a - f.x * sin_a) * 0.05f,
                (side.y * cos_a - f.y * sin_a) * 0.05f,
                (side.z * cos_a - f.z * sin_a) * 0.05f
            },
            spell->state->size_start, 1.0f - age / life, PARTICLE_FLAG_FLAME
        );
    }

    particle_spell_light(spell, { f.x * spell->radius * 0.6f, center.y, f.z * spell->radius * 0.6f }, alpha);
}

/**
 * Random place in the area of a ground warning
 *
 * @param const ParticleSpell*  spell   Spell (PARTICLE_WARNING)
 * @param uint32                hash    Seed
 *
 * @return v3_f32 Relative to the emitter [world units]
 */
inline
v3_f32 particle_spell_warning_place(const ParticleSpell* const spell, uint32 hash) NO_EXCEPT
{
    const int32 variant = spell->state->variant;
    if (variant == PARTICLE_WARNING_LINE) {
        return {
            particle_spell_random(hash, 4, -0.2f, 0.2f) * spell->radius,
            0.0f,
            2.0f * spell->radius * particle_random(hash, 3)
        };
    }

    return vec3_cylindrical(
        variant == PARTICLE_WARNING_CONE
            ? particle_spell_random(hash, 4, -0.6f, 0.6f)
            : particle_random(hash, 4) * OMS_TWO_PI_F32,
        spell->radius * sqrtf(particle_random(hash, 3)), 0.0f
    );
}

inline
void particle_spell_warning(ParticleSpell* const spell) NO_EXCEPT
{
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    const int32 affinity = spell->state->affinity < PARTICLE_AFFINITY_COUNT
        ? spell->state->affinity
        : (int32) PARTICLE_AFFINITY_OWN;
    const int32 variant = spell->state->variant;
    const f32 radius = spell->radius;
    const f32 progress = particle_spell_ramp(cast.t, 0.0f, PARTICLE_SPELL_WARNING_FULL);
    const f32 hit = (cast.t - PARTICLE_SPELL_WARNING_FULL) / (1.0f - PARTICLE_SPELL_WARNING_FULL);
    const ParticleSprite shape = variant == PARTICLE_WARNING_CONE
        ? PARTICLE_SPRITE_WARNING_CONE
        : (variant == PARTICLE_WARNING_LINE ? PARTICLE_SPRITE_WARNING_LINE : PARTICLE_SPRITE_WARNING_CIRCLE);

    // The line starts at the emitter
    const v3_f32 center = { 0.0f, PARTICLE_SPELL_GROUND, variant == PARTICLE_WARNING_LINE ? radius : 0.0f };
    const f32 pulse = 0.85f + 0.15f * sinf(cast.age * (6.0f + 14.0f * progress));
    particle_spell_pen(spell, 1.0f - progress, hit > 0.0f ? 2.0f : 1.0f);
    spell->pen_flags += PARTICLE_FLAG_STYLE * (uint32) affinity;
    particle_spell_plane(
        spell, center, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, radius, progress,
        particle_spell_ramp(cast.t, 0.0f, 0.06f) * (hit > 0.0f ? 1.0f - hit : pulse), shape
    );

    // The hit of an element is in particle_spell_warning_affinity
    if (hit > 0.0f && !affinity) {
        const int32 count = particle_spell_amount(spell, 1.5f);
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast.hash, i);
            const v3_f32 place = particle_spell_warning_place(spell, h);
            const f32 way = spell->state->speed * particle_spell_random(h, 1, 0.3f, 1.0f) * hit
                * (1.0f - 0.5f * hit) * 0.5f;
            particle_spell_pen(spell, hit, 1.2f);
            particle_spell_flame(
                spell,
                { place.x, 0.1f + way, place.z },
                spell->state->size_start * (1.3f - hit),
                1.0f - hit
            );
        }
    }
    particle_spell_light(
        spell,
        { center.x, 0.5f, center.z },
        hit > 0.0f ? 2.0f * (1.0f - hit) : 0.3f + 0.4f * progress
    );
}

inline
void particle_spell_shockwave(ParticleSpell* const spell) NO_EXCEPT
{
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    const f32 wave = particle_spell_ramp(cast.t, 0.0f, 0.5f);
    const f32 distance = spell->radius * particle_spell_ease(wave);
    particle_spell_pen(spell, 0.0f);
    particle_spell_circle(spell, PARTICLE_SPELL_GROUND, distance + 0.1f, 0.0f, 0.0f, 1.0f - wave, PARTICLE_SPRITE_RING);
    particle_spell_pen(spell, 0.0f, 1.4f);
    particle_spell_circle(
        spell,
        2.0f * PARTICLE_SPELL_GROUND,
        0.7f * distance + 0.1f,
        0.0f,
        0.0f,
        0.5f * (1.0f - wave),
        PARTICLE_SPRITE_RING
    );
    particle_spell_circle(
        spell, 0.5f * PARTICLE_SPELL_GROUND, 0.5f * spell->radius, particle_random(cast.hash, 1), 1.0f,
        1.0f - cast.t, PARTICLE_SPRITE_CRACKS
    );

    particle_spell_dust(
        spell,
        spell->state->color_end,
        cast.hash,
        particle_spell_amount(spell),
        spell->radius,
        spell->state->size_end,
        cast.t,
        0.55f
    );

    // The stones jump when the wave reaches them
    particle_spell_pen_lit(spell, 0x8A7C6C);
    const int32 count = particle_spell_amount(spell);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i);
        const f32 place = particle_spell_random(h, 3, 0.2f, 0.95f);

        // Inverse of the ease function
        const f32 age = cast.age - 0.5f * spell->state->life * (1.0f - sqrtf(1.0f - place));
        if (age < 0.0f) {
            continue;
        }

        const v3_f32 from = vec3_cylindrical(particle_random(h, 4) * OMS_TWO_PI_F32, place * spell->radius, 0.0f);
        const f32 up = spell->state->speed * particle_spell_random(h, 1, 0.5f, 1.0f);
        f32 flight;
        v3_f32 position = particle_spell_throw(
            from,
            { 0.6f * from.x / place / spell->radius, up, 0.6f * from.z / place / spell->radius },
            spell->state->gravity,
            age,
            &flight
        );
        const f32 size = spell->state->size_start * particle_spell_random(h, 2, 0.25f, 0.6f);
        position.y += size;
        particle_spell_cube(spell, position, size, h, 1.5f * flight, 1.0f - particle_spell_ramp(cast.t, 0.75f, 1.0f));
    }
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 1.5f * (1.0f - wave));
}

inline
void particle_spell_spikes(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    const int32 variant = state->variant;
    const bool is_crystal = variant == PARTICLE_SPIKES_ICE || variant == PARTICLE_SPIKES_CRYSTAL;
    const bool is_glowing = is_crystal || variant == PARTICLE_SPIKES_LAVA;
    const f32 breaks = 0.72f;
    const int32 count = particle_spell_amount(spell);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i);

        // From the center to the border, evenly distributed
        const f32 place = sqrtf(((f32) i + 0.5f) / (f32) count);
        const v3_f32 base = vec3_cylindrical((f32) i * 2.39996f + particle_random(h, 4), place * spell->radius, 0.0f);
        const f32 grow = particle_spell_ramp(cast.age, 0.35f * place, 0.35f * place + 0.12f);
        if (grow <= 0.0f) {
            continue;
        }

        const f32 length = state->height * particle_spell_random(h, 1, 0.55f, 1.0f) * (1.15f - 0.5f * place) * grow;
        const f32 lean = 0.55f * place;
        const v3_f32 tip = {
            base.x + (base.x / spell->radius * lean + particle_spell_random(h, 5, -0.15f, 0.15f)) * length,
            length,
            base.z + (base.z / spell->radius * lean + particle_spell_random(h, 6, -0.15f, 0.15f)) * length
        };
        const f32 age = cast.age - breaks * state->life;
        if (age < 0.0f || !is_crystal) {
            // Rocks + thorns go back into the ground
            const f32 sink = is_crystal ? 0.0f : particle_spell_ramp(cast.t, breaks, 0.95f);
            if (is_crystal) {
                // The ice also shines a bit in the shadow
                particle_spell_pen(spell, 0.35f + 0.4f * particle_random(h, 7), 0.45f);
                spell->pen_flags = 0;
            } else {
                particle_spell_pen(spell, particle_random(h, 7), 0.9f);
                spell->pen_flags = is_glowing ? 0 : (uint32) PARTICLE_FLAG_LIT;
            }
            const v3_f32 down = { (base.x - tip.x) * sink, -length * sink, (base.z - tip.z) * sink };
            particle_spell_segment(
                spell,
                { base.x + down.x, down.y - 0.05f, base.z + down.z },
                tip + down,
                state->size_start * particle_spell_random(h, 2, 0.7f, 1.1f)
                    * (variant == PARTICLE_SPIKES_THORNS ? 0.6f : 1.0f),
                1.0f - particle_spell_ramp(sink, 0.8f, 1.0f),
                variant == PARTICLE_SPIKES_BONES ? PARTICLE_SPRITE_BONE : PARTICLE_SPRITE_SPIKE
            );
        } else {
            particle_spell_pieces(
                spell,
                variant == PARTICLE_SPIKES_ICE ? 0xBFE0FF : state->color_start,
                { 0.5f * (base.x + tip.x), 0.5f * length, 0.5f * (base.z + tip.z) },
                h,
                5,
                state->speed,
                state->size_end,
                age,
                (1.0f - breaks) * state->life
            );
        }
    }

    particle_spell_pen(spell, 0.6f);
    particle_spell_circle(
        spell,
        PARTICLE_SPELL_GROUND,
        1.05f * spell->radius * particle_spell_ease(particle_spell_ramp(cast.age, 0.0f, 0.4f)),
        particle_random(cast.hash, 1),
        1.0f,
        (is_glowing ? 0.8f : 0.0f) * (1.0f - particle_spell_ramp(cast.t, 0.8f, 1.0f)),
        PARTICLE_SPRITE_CRACKS
    );
    particle_spell_dust(
        spell, variant == PARTICLE_SPIKES_ICE ? 0xE8F6FF : 0x9A8468, cast.hash, 16, spell->radius, 0.45f,
        particle_spell_ramp(cast.age, 0.0f, 1.1f), 0.5f
    );
    particle_spell_light(
        spell, { 0.0f, 0.8f, 0.0f },
        is_glowing ? particle_spell_ramp(cast.age, 0.0f, 0.2f) * (1.0f - particle_spell_ramp(cast.t, 0.6f, 0.9f)) : 0.0f
    );
}

inline
void particle_spell_meteor(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    const f32 fall = 0.35f * state->life;
    const f32 size = state->size_start;

    // It comes from the side
    const v3_f32 start = vec3_cylindrical(
        particle_random(cast.hash, 6) * OMS_TWO_PI_F32,
        0.45f * state->height,
        state->height
    );
    if (cast.age < fall) {
        // Gets faster
        const f32 way = powf(cast.age / fall, 1.5f);
        const v3_f32 rock = { start.x * (1.0f - way), start.y * (1.0f - way) + 0.6f * size, start.z * (1.0f - way) };
        particle_spell_pen_lit(spell, 0x4A3830, 1.3f);
        particle_spell_cube(spell, rock, 0.75f * size, cast.hash, 1.2f * cast.age, 1.0f);
        particle_spell_cube(
            spell,
            { rock.x + 0.2f * size, rock.y + 0.25f * size, rock.z },
            0.5f * size,
            cast.hash + 1,
            1.2f * cast.age,
            1.0f
        );

        const int32 count = particle_spell_amount(spell);
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast.hash, i);
            const f32 back = (f32) i / (f32) count;
            const f32 behind = oms_max(way - 0.3f * back * back, 0.0f);
            const v3_f32 direction = particle_random_direction(h, -1.0f);
            const f32 offset = size * (0.45f + 0.3f * back);
            particle_spell_pen(spell, back, 1.1f);
            particle_spell_flame(
                spell,
                {
                    start.x * (1.0f - behind) + direction.x * offset,
                    start.y * (1.0f - behind) + 0.6f * size + direction.y * offset + 0.4f * back,
                    start.z * (1.0f - behind) + direction.z * offset
                },
                size * (0.7f - 0.45f * back), 0.9f * (1.0f - back) * oms_min(8.0f * cast.age, 1.0f)
            );
        }

        particle_spell_pen(spell, 1.0f);
        particle_spell_circle(
            spell,
            PARTICLE_SPELL_GROUND,
            spell->radius,
            0.0f,
            cast.age / fall,
            0.8f,
            PARTICLE_SPRITE_WARNING_CIRCLE
        );
        particle_spell_light(spell, rock, 1.0f);

        return;
    }

    const f32 age = cast.age - fall;
    const f32 left = state->life - fall;
    const f32 wave = particle_spell_ramp(age, 0.0f, 0.5f);
    particle_spell_blast(
        spell,
        { 0.0f, 0.2f, 0.0f },
        cast.hash,
        particle_spell_amount(spell),
        state->size_end,
        spell->radius,
        age,
        left
    );
    particle_spell_sparks(spell, { 0.0f, 0.3f, 0.0f }, cast.hash, 36, 1.3f * state->speed, age, 1.1f);
    particle_spell_pieces(spell, 0x504038, { 0.0f, 0.2f, 0.0f }, cast.hash, 24, state->speed, 0.09f, age, left);
    particle_spell_pen(spell, 0.3f);
    particle_spell_circle(
        spell,
        2.0f * PARTICLE_SPELL_GROUND,
        0.1f + 1.8f * spell->radius * particle_spell_ease(wave),
        0.0f,
        0.0f,
        1.0f - wave,
        PARTICLE_SPRITE_RING
    );

    // The ground glows for a while
    particle_spell_pen(spell, 0.7f);
    particle_spell_circle(
        spell,
        PARTICLE_SPELL_GROUND,
        spell->radius,
        particle_random(cast.hash, 1),
        1.0f,
        1.0f - age / left,
        PARTICLE_SPRITE_CRACKS
    );
    particle_spell_light(
        spell,
        { 0.0f, 0.8f, 0.0f },
        2.0f * (1.0f - particle_spell_ramp(age, 0.0f, 0.8f)) + 0.3f * (1.0f - age / left)
    );
}

inline
void particle_spell_arrow_rain(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const bool is_ice = state->variant == PARTICLE_RAIN_ICICLES;
    const f32 speed = oms_max(state->speed, 0.5f);
    const f32 fall = state->height / speed;

    // All of them come from the same side
    static const v3_f32 DIRECTION = { 0.0f, -0.949f, 0.316f };
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, fall + state->life, i, &part); ++i) {
        particle_spell_leave(spell, 0.0f);
        const v3_f32 target = particle_spell_in_area(spell, part.hash);
        const f32 missing = oms_max(fall - part.age, 0.0f) * speed;
        const v3_f32 tip = { target.x, target.y - DIRECTION.y * missing - 0.08f, target.z - DIRECTION.z * missing };
        const v3_f32 end = { tip.x, tip.y - DIRECTION.y * 0.8f, tip.z - DIRECTION.z * 0.8f };
        const f32 rest = (part.age - fall) / state->life;
        const f32 alpha = (1.0f - particle_spell_ramp(rest, 0.6f, 1.0f)) * particle_spell_ramp(part.age, 0.0f, 0.1f);

        if (state->variant == PARTICLE_RAIN_FIRE || state->variant == PARTICLE_RAIN_STARS) {
            const bool is_fire = state->variant == PARTICLE_RAIN_FIRE;
            if (rest < 0.0f) {
                particle_spell_pen(spell, 0.7f);
                particle_spell_segment(
                    spell,
                    tip,
                    { tip.x, tip.y - DIRECTION.y * 1.6f, tip.z - DIRECTION.z * 1.6f },
                    0.13f,
                    alpha,
                    PARTICLE_SPRITE_PILLAR
                );
                particle_spell_pen(spell, 0.1f, 1.3f);
                if (is_fire) {
                    particle_spell_glow(spell, tip, 0.22f, alpha);
                } else {
                    particle_spell_sprite(spell, tip, 0.4f, 6.0f * part.age, alpha, PARTICLE_SPRITE_STAR);
                }
            } else {
                const f32 burn = particle_spell_ramp(part.age - fall, 0.0f, 0.6f);
                particle_spell_pen(spell, burn, 1.2f);
                particle_spell_ground(
                    spell,
                    target,
                    0.2f + 0.7f * particle_spell_ease(burn),
                    0.0f,
                    0.0f,
                    1.0f - burn,
                    PARTICLE_SPRITE_RING
                );
                for (int32 k = 0; is_fire && k < 4; ++k) {
                    const uint32 h = particle_spell_hash(part.hash, k);
                    particle_spell_pen(spell, burn);
                    particle_spell_flame(
                        spell,
                        {
                            target.x + particle_spell_random(h, 1, -0.25f, 0.25f),
                            0.12f + 0.4f * burn,
                            target.z + particle_spell_random(h, 2, -0.25f, 0.25f)
                        },
                        0.22f * (1.2f - burn),
                        1.0f - burn
                    );
                }
                particle_spell_sparks(
                    spell,
                    { target.x, 0.05f, target.z },
                    part.hash,
                    is_fire ? 3 : 6,
                    2.4f,
                    part.age - fall,
                    0.5f
                );
            }
            continue;
        }

        if (is_ice) {
            particle_spell_pen(spell, 0.4f, 0.55f);
            spell->pen_flags = 0;
        } else {
            particle_spell_pen_lit(spell, 0xD8C8A0);
        }
        if (state->variant == PARTICLE_RAIN_SWORDS) {
            particle_spell_pen(spell, 0.3f, 0.5f);
            spell->pen_flags = 0;
            particle_spell_segment(
                spell,
                { end.x, end.y + 0.5f, end.z - 0.15f },
                tip,
                0.17f,
                alpha,
                PARTICLE_SPRITE_SWORD
            );
        } else {
            particle_spell_segment(
                spell,
                end,
                tip,
                is_ice ? 0.08f : 0.07f,
                alpha,
                is_ice ? PARTICLE_SPRITE_SPIKE : PARTICLE_SPRITE_ARROW
            );
        }

        if (rest < 0.0f) {
            particle_spell_pen(spell, 1.0f, 0.8f);
            particle_spell_segment(spell, end, { end.x, end.y + 1.2f, end.z - 0.4f }, 0.02f, 0.4f * alpha);
        } else {
            particle_spell_pieces(
                spell,
                is_ice ? 0xC8E8FF : 0x9A8468,
                { target.x, 0.02f, target.z },
                part.hash,
                is_ice ? 5 : 3,
                1.8f,
                0.025f,
                part.age - fall,
                0.7f
            );
        }
    }
    particle_spell_leave(spell, 0.0f);

    particle_spell_pen(spell, 1.0f);
    particle_spell_circle(
        spell,
        PARTICLE_SPELL_GROUND,
        1.1f * spell->radius,
        0.0f,
        0.0f,
        0.5f,
        PARTICLE_SPRITE_WARNING_CIRCLE
    );
}

inline
void particle_spell_hit(ParticleSpell* const spell) NO_EXCEPT
{
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    const v3_f32 point = { 0.0f, spell->state->height, 0.0f };
    const f32 flash = particle_spell_ramp(cast.t, 0.0f, 0.35f);
    const f32 ring = particle_spell_ramp(cast.t, 0.0f, 0.7f);
    const f32 turn = particle_random(cast.hash, 6) * OMS_PI_F32;
    particle_spell_pen(spell, 0.0f, 1.5f);
    particle_spell_sprite(spell, point, 0.9f * (0.6f + 0.4f * flash), turn, 1.0f - flash, PARTICLE_SPRITE_STAR);
    particle_spell_sprite(spell, point, 0.5f, turn + 0.785f, 1.0f - flash, PARTICLE_SPRITE_STAR);
    particle_spell_pen(spell, 1.0f, 1.3f);
    particle_spell_glow(spell, point, 0.35f, 1.0f - flash);

    // Two rings, one of them is always visible
    const f32 size = 0.15f + 0.75f * particle_spell_ease(ring);
    particle_spell_plane(
        spell,
        point,
        { 0.0f, 0.0f, 1.0f },
        { 0.0f, 1.0f, 0.0f },
        size,
        0.0f,
        0.8f * (1.0f - ring),
        PARTICLE_SPRITE_RING
    );
    particle_spell_plane(
        spell,
        point,
        { 1.0f, 0.0f, 0.0f },
        { 0.0f, 1.0f, 0.0f },
        size,
        0.0f,
        0.8f * (1.0f - ring),
        PARTICLE_SPRITE_RING
    );
    particle_spell_sparks(
        spell,
        point,
        cast.hash,
        particle_spell_amount(spell),
        spell->state->speed,
        cast.age,
        spell->state->life
    );
    particle_spell_light(spell, point, 1.0f - ring);
}

inline
void particle_spell_smite(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    // Circle of light, then the ray
    CONSTEXPR f32 START = 0.3f;
    const f32 warning = particle_spell_ramp(cast.t, 0.0f, START);
    const f32 ray = (cast.t - START) / (1.0f - START);
    if (ray < 0.0f) {
        particle_spell_pen(spell, 1.0f);
        particle_spell_circle(
            spell,
            PARTICLE_SPELL_GROUND,
            spell->radius,
            0.2f * warning,
            0.0f,
            warning,
            PARTICLE_SPRITE_RUNES
        );
        particle_spell_segment(spell, { 0.0f, state->height, 0.0f }, {}, 0.1f, 0.6f * warning, PARTICLE_SPRITE_PILLAR);
        particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, 0.3f * warning);

        return;
    }

    const f32 age = ray * (1.0f - START) * state->life;
    const f32 strength = 1.0f - particle_spell_ramp(ray, 0.2f, 0.7f);
    const f32 width = 0.55f * spell->radius * (0.3f + 0.7f * strength) * particle_spell_ramp(age, 0.0f, 0.05f);
    particle_spell_pen(spell, 1.0f, 1.1f);
    particle_spell_segment(spell, { 0.0f, -0.1f, 0.0f }, { 0.0f, state->height, 0.0f }, width, strength);
    particle_spell_pen(spell, 0.0f, 1.1f);
    particle_spell_segment(spell, { 0.0f, -0.1f, 0.0f }, { 0.0f, state->height, 0.0f }, 0.4f * width, strength);

    for (int32 i = 0; i < 2; ++i) {
        const f32 wave = particle_spell_ramp(age, 0.12f * (f32) i, 0.12f * (f32) i + 0.5f);
        if (wave > 0.0f) {
            particle_spell_pen(spell, 0.5f);
            particle_spell_circle(
                spell,
                (2.0f + (f32) i) * PARTICLE_SPELL_GROUND,
                0.1f + 1.6f * spell->radius * particle_spell_ease(wave),
                0.0f,
                0.0f,
                1.0f - wave,
                PARTICLE_SPRITE_RING
            );
        }
    }
    particle_spell_pen(spell, 0.7f);
    particle_spell_circle(
        spell,
        PARTICLE_SPELL_GROUND,
        spell->radius,
        particle_random(cast.hash, 1),
        1.0f,
        1.0f - ray,
        PARTICLE_SPRITE_CRACKS
    );
    particle_spell_sparks(
        spell,
        { 0.0f, 0.2f, 0.0f },
        cast.hash,
        particle_spell_amount(spell),
        state->speed,
        age,
        0.8f
    );

    // Stars that rise afterwards
    for (int32 i = 0; i < particle_spell_amount(spell); ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i);
        const v3_f32 position = particle_spell_in_area(
            spell,
            h,
            0.05f + 1.6f * ray * particle_spell_random(h, 5, 0.3f, 1.0f)
        );
        particle_spell_pen(spell, ray, 1.2f);
        particle_spell_sprite(
            spell,
            position,
            2.0f * state->size_start,
            0.0f,
            particle_spell_bell(ray, 0.1f, 0.5f),
            PARTICLE_SPRITE_STAR
        );
    }
    particle_spell_light(spell, { 0.0f, 1.0f, 0.0f }, 0.2f * (1.0f - ray) + 1.3f * strength);
}

#endif
