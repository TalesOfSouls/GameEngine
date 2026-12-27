/**
 * Skills that summon something: totems, skeletons, golems, banners
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_SUMMON_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_SUMMON_H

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

inline
void particle_skill_totem(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 rise = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.06f))
        * (1.0f - particle_spell_ramp(cast->t, 0.95f, 1.0f));
    static const uint32 COLORS[4] = { 0x8C6034, 0xB84830, 0xD8A840, 0x5C8C48 };
    const f32 edge = 0.25f * state->height;
    const f32 down = state->height * (1.0f - rise);
    for (int32 i = 0; i < 4 && rise > 0.0f; ++i) {
        const f32 level = ((f32) i + 0.5f) * edge - down;
        particle_spell_pen_lit(spell, COLORS[i]);
        particle_skill_block(spell, { 0.0f, level, 0.0f }, edge * (i & 1 ? 1.12f : 0.95f), 1.0f);

        // Eyes at the front + the back, wings at the upper part
        particle_spell_pen(spell, 0.0f, 1.2f);
        for (int32 side = 0; side < 4 && (i & 1); ++side) {
            particle_spell_glow(
                spell,
                { (side & 1 ? 0.25f : -0.25f) * edge, level + 0.1f * edge, (side & 2 ? 0.62f : -0.62f) * edge },
                0.13f * edge,
                1.0f
            );
        }
        if (i == 3) {
            particle_spell_pen_lit(spell, 0xB84830);
            particle_spell_segment(
                spell,
                { 0.3f * edge, level, 0.0f },
                { 1.7f * edge, level + 0.55f * edge, 0.0f },
                0.3f * edge,
                1.0f,
                PARTICLE_SPRITE_SPIKE
            );
            particle_spell_segment(
                spell,
                { -0.3f * edge, level, 0.0f },
                { -1.7f * edge, level + 0.55f * edge, 0.0f },
                0.3f * edge,
                1.0f,
                PARTICLE_SPRITE_SPIKE
            );
        }
    }

    // Waves of power, the light on top of it is bright at the start of a wave
    const f32 beat = cast->age * 0.8f;
    const f32 t = beat - floorf(beat);
    const v3_f32 top = { 0.0f, state->height * rise + 0.3f + 0.04f * particle_wave(spell->time, 0.6f, 0.0f), 0.0f };
    particle_skill_ring(spell, {}, spell->radius, t, 1.0f);
    particle_spell_pen(spell, 0.8f, 1.0f + 0.8f * (1.0f - t));
    particle_spell_glow(spell, top, 0.18f, rise);
    particle_spell_pen(spell, 0.0f, 1.3f);
    particle_spell_sprite(spell, top, 0.35f + 0.25f * (1.0f - t), cast->age, rise, PARTICLE_SPRITE_STAR);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.2f, i, &part); ++i) {
        const v3_f32 position = vec3_cylindrical(
            particle_random(part.hash, 1) * OMS_TWO_PI_F32 + 2.0f * part.age,
            0.8f * edge,
            0.1f + state->height * part.t
        );
        particle_spell_pen(spell, part.t, 1.1f);
        particle_spell_sprite(
            spell,
            position,
            0.09f,
            0.0f,
            rise * particle_spell_bell(part.t, 0.2f, 0.4f),
            PARTICLE_SPRITE_STAR
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_pieces(spell, 0x6A5848, { 0.0f, 0.05f, 0.0f }, cast->hash, 12, 2.2f, 0.04f, cast->age, 0.9f);
    particle_spell_light(spell, top, rise * (0.6f + 0.6f * (1.0f - t)));
}

// Skills of Path of Exile + World of Warcraft
inline
void particle_skill_brand(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.08f, 0.12f);
    const f32 beat = cast->age * 1.6f;
    const f32 t = beat - floorf(beat);
    const v3_f32 center = { 0.0f, state->height, 0.0f };

    // The mark floats above the target + burns brighter with every strike
    particle_spell_pen(spell, 0.5f, 1.0f + 0.8f * (1.0f - t));
    particle_spell_circle(spell, center.y, 0.45f * spell->radius, 0.2f * cast->age, 0.0f, alpha, PARTICLE_SPRITE_RUNES);
    particle_spell_pen(spell, 1.0f);
    particle_spell_ground(spell, {}, spell->radius, -0.4f * cast->age, 0.0f, 0.7f * alpha, PARTICLE_SPRITE_RUNES);
    particle_spell_glow(spell, center, 0.16f + 0.1f * (1.0f - t), alpha);
    const uint32 h = particle_spell_hash(cast->hash, (int32) beat);
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 8);
    for (int32 i = 0; i < count; ++i) {
        const f32 angle = ((f32) i + 0.7f * particle_random(h, i)) / (f32) count * OMS_TWO_PI_F32;
        const v3_f32 target = vec3_cylindrical(angle, 0.85f * spell->radius, 0.05f);
        particle_spell_bolt(
            spell,
            center,
            target,
            particle_spell_hash(h, i),
            state->size_start,
            alpha * (1.0f - particle_spell_ramp(t, 0.1f, 0.5f))
        );
        particle_spell_sparks(spell, target, particle_spell_hash(h, i), 5, 2.2f, t / 1.6f, 0.5f);
    }
    particle_spell_light(spell, center, alpha * (0.5f + 0.9f * (1.0f - t)));
}

// Skeleton made of bones: y = feet
inline
void particle_skill_skeleton(ParticleSpell* const spell, v3_f32 feet, f32 height, f32 swing, f32 alpha) NO_EXCEPT
{
    const f32 s = height / PARTICLE_SPELL_FIGURE_HEIGHT;
    particle_spell_pen_lit(spell, 0xE8E0C8);
    const v3_f32 hip = { feet.x, feet.y + 0.75f * s, feet.z };
    const v3_f32 neck = { feet.x, feet.y + 1.32f * s, feet.z };
    particle_spell_segment(spell, hip, neck, 0.13f * s, alpha, PARTICLE_SPRITE_BONE);
    for (int32 i = 0; i < 3; ++i) {
        const f32 level = feet.y + (0.95f + 0.13f * (f32) i) * s;
        particle_spell_segment(
            spell,
            { feet.x - 0.2f * s, level, feet.z },
            { feet.x + 0.2f * s, level, feet.z },
            0.03f * s,
            alpha,
            PARTICLE_SPRITE_ROPE
        );
    }
    for (int32 side = -1; side <= 1; side += 2) {
        const f32 x = (f32) side * s;
        particle_spell_segment(
            spell,
            { feet.x + 0.1f * x, hip.y, feet.z },
            { feet.x + 0.14f * x, feet.y, feet.z + 0.12f * swing * (f32) side * s },
            0.11f * s,
            alpha,
            PARTICLE_SPRITE_BONE
        );
        particle_spell_segment(
            spell,
            { feet.x + 0.24f * x, neck.y - 0.05f * s, feet.z },
            { feet.x + 0.34f * x, neck.y - (0.45f - 0.2f * swing * (f32) side) * s, feet.z + 0.35f * s },
            0.09f * s,
            alpha,
            PARTICLE_SPRITE_BONE
        );
    }
    particle_spell_sprite(spell, { feet.x, feet.y + 1.52f * s, feet.z }, 0.22f * s, 0.0f, alpha, PARTICLE_SPRITE_SKULL);
}

inline
void particle_skill_raise_dead(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.88f);
    particle_spell_pen(spell, 0.7f);
    particle_spell_ground(
        spell,
        {},
        1.2f * spell->radius,
        0.2f * cast->age,
        0.0f,
        0.8f * particle_spell_ramp(cast->t, 0.0f, 0.08f) * fade,
        PARTICLE_SPRITE_RUNES
    );
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 12);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 place = vec3_cylindrical(
            (f32) i / (f32) count * OMS_TWO_PI_F32 + 0.4f,
            0.8f * spell->radius,
            0.0f
        );
        const f32 start = 0.3f + 0.15f * (f32) i;
        const f32 age = cast->age - start;
        const f32 rise = particle_spell_ease(particle_spell_ramp(age, 0.0f, 1.4f));

        // The grave opens before the skeleton is out of it
        particle_spell_pen_lit(spell, 0x2C2018, 0.8f);
        particle_spell_ground(
            spell,
            place,
            0.55f,
            0.0f,
            0.0f,
            particle_spell_ramp(cast->age, start - 0.2f, start) * fade,
            PARTICLE_SPRITE_SWIRL
        );
        if (age >= 0.0f) {
            const f32 swing = particle_wave(spell->time, 0.8f, particle_random(h, 1)) * rise;
            particle_skill_skeleton(
                spell,
                { place.x, -state->height * (1.0f - rise), place.z },
                state->height,
                swing,
                fade
            );
            particle_spell_pen(spell, 0.2f, 1.3f);
            particle_spell_glow(
                spell,
                { place.x, state->height * (rise - 0.13f), place.z + 0.1f },
                0.13f,
                0.8f * rise * fade
            );
            particle_spell_pieces(spell, 0x5C4430, { place.x, 0.05f, place.z }, h, 9, 2.4f, 0.05f, age, 1.0f);
        }
    }
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 24.0f, 1.4f, i, &part); ++i) {
        const v3_f32 position = particle_spell_in_area(spell, part.hash, 0.1f + 1.3f * part.t);
        particle_spell_pen(spell, part.t);
        particle_spell_glow(spell, position, 0.08f, fade * particle_spell_bell(part.t, 0.2f, 0.5f));
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, fade);
}

inline
void particle_skill_golem(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;

    // x, y, z + edge of the blocks relative to the height: legs, hip, chest, arms, fists, head
    static const f32 BLOCKS[15][4] = {
        {-0.13f, 0.08f, 0.0f, 0.17f}, {0.13f, 0.08f, 0.0f, 0.17f}, {-0.12f, 0.24f, 0.0f, 0.16f}, {0.12f, 0.24f, 0.0f, 0.16f},
        {0.0f, 0.38f, 0.0f, 0.22f}, {-0.13f, 0.60f, 0.0f, 0.28f}, {0.13f, 0.60f, 0.0f, 0.28f}, {0.0f, 0.60f, -0.06f, 0.30f},
        {-0.36f, 0.62f, 0.0f, 0.18f}, {0.36f, 0.62f, 0.0f, 0.18f}, {-0.40f, 0.44f, 0.04f, 0.15f}, {0.40f, 0.44f, 0.04f, 0.15f},
        {-0.42f, 0.27f, 0.08f, 0.20f}, {0.42f, 0.27f, 0.08f, 0.20f}, {0.0f, 0.84f, 0.05f, 0.20f},
    };
    const f32 fall = particle_spell_ramp(cast->t, 0.84f, 0.95f);
    const f32 fade = particle_skill_fade(cast, 0.94f);
    const f32 breath = 0.012f * particle_wave(spell->time, 0.5f, 0.0f);
    for (int32 i = 0; i < 15; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.09f * (f32) i;
        const f32 way = particle_spell_ease(particle_spell_ramp(cast->age, start, start + 0.55f));
        const f32* const block = BLOCKS[i];
        const v3_f32 to = {
            block[0] * state->height,
            (block[1] + (block[1] > 0.3f ? breath : 0.0f)) * state->height,
            block[2] * state->height
        };
        const f32 edge = block[3] * state->height;

        // Out of the ground to its place, at the end it falls apart
        const v3_f32 from = vec3_cylindrical(particle_random(h, 1) * OMS_TWO_PI_F32, spell->radius, 0.0f);
        v3_f32 position = vec3_lerp(from, to, way);
        position.y += 1.2f * way * (1.0f - way);
        position.y = position.y * (1.0f - fall * fall) + 0.5f * edge * fall * fall;
        position.x *= 1.0f + 0.4f * fall;
        particle_spell_pen_lit(spell, i % 3 == 0 ? 0x8C8478 : (i % 3 == 1 ? 0x7A7268 : 0x9C9488), 2.2f);
        if (cast->age >= start) {
            if (way < 1.0f) {
                particle_spell_cube(spell, position, 0.5f * edge, h, way, 1.0f);
            } else {
                // More than 1, the opacity of the settings shouldn't make stones transparent
                particle_skill_block(spell, position, edge, 1.5f * fade);
            }
        }
    }
    const f32 alive = particle_spell_ramp(cast->age, 1.9f, 2.3f) * (1.0f - fall);
    particle_spell_pen(spell, 0.5f, 1.4f);
    for (int32 side = -1; side <= 1; side += 2) {
        particle_spell_glow(
            spell,
            { 0.05f * (f32) side * state->height, 0.86f * state->height, 0.17f * state->height },
            0.05f * state->height,
            alive
        );
    }
    particle_spell_glow(
        spell,
        { 0.0f, 0.6f * state->height, 0.22f * state->height },
        0.1f * state->height,
        alive * (0.8f + 0.2f * particle_wave(spell->time, 0.8f, 0.0f))
    );
    particle_spell_pen(spell, 0.8f);
    particle_spell_ground(
        spell,
        {},
        spell->radius,
        0.3f * cast->age,
        0.0f,
        0.8f * particle_spell_bell(cast->t, 0.05f, 0.2f),
        PARTICLE_SPRITE_RUNES
    );
    particle_spell_dust(
        spell,
        0x9C9080,
        cast->hash,
        16,
        spell->radius,
        0.35f,
        particle_spell_ramp(cast->t, 0.84f, 1.0f),
        0.6f
    );
    particle_spell_dust(
        spell,
        0x9C9080,
        cast->hash,
        12,
        spell->radius,
        0.3f,
        particle_spell_ramp(cast->age, 0.0f, 1.2f),
        0.5f
    );
    particle_spell_light(spell, { 0.0f, 0.6f * state->height, 0.4f * state->height }, 0.6f * alive);
}

inline
void particle_skill_animate_weapon(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 10);
    const f32 fade = particle_skill_fade(cast, 0.9f);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.15f * (f32) i;
        const f32 rise = particle_spell_ease(particle_spell_ramp(cast->age, start, start + 0.9f));
        const f32 angle = (f32) i / (f32) count * OMS_TWO_PI_F32 + 0.5f * cast->age;
        const v3_f32 place = vec3_cylindrical(angle, 0.75f * spell->radius, 0.0f);

        // They lie on the ground, get up + strike again + again
        const f32 beat = 0.9f * cast->age + particle_random(h, 1);
        const f32 swing = particle_spell_ramp(beat - floorf(beat), 0.6f, 0.75f)
            * (1.0f - particle_spell_ramp(beat - floorf(beat), 0.8f, 1.0f))
            * particle_spell_ramp(cast->age, start + 0.9f, start + 1.0f);
        const f32 tilt = 1.5f * (1.0f - rise) + 1.7f * swing;
        const v3_f32 out = vec3_cylindrical(angle, 1.0f, 0.0f);
        const f32 level = 0.06f + rise * (0.7f + 0.08f * particle_wave(spell->time, 0.7f, particle_random(h, 2)));
        const v3_f32 grip = { place.x, level, place.z };
        const v3_f32 tip = { grip.x + out.x * sinf(tilt) * 1.05f, oms_max(
            grip.y + cosf(tilt) * 1.05f,
            0.05f
        ), grip.z + out.z * sinf(tilt) * 1.05f };
        particle_spell_pen(spell, 0.7f);
        particle_spell_segment(spell, grip, tip, 0.34f, 0.5f * rise * fade, PARTICLE_SPRITE_STRIP);
        particle_spell_pen_lit(spell, 0xC0C8D4);
        particle_spell_segment(spell, grip, tip, state->size_start, fade, PARTICLE_SPRITE_SWORD);
        particle_spell_pen(spell, 0.4f, 1.2f);
        particle_spell_glow(spell, grip, 0.12f, 0.9f * rise * fade);
        particle_spell_ground(
            spell,
            place,
            0.45f,
            cast->age,
            0.0f,
            0.7f * particle_spell_bell(particle_spell_ramp(cast->age, start, start + 1.4f), 0.2f, 0.4f),
            PARTICLE_SPRITE_RUNES
        );
    }
    particle_spell_light(spell, { 0.0f, 0.9f, 0.0f }, 0.7f * fade);
}

inline
void particle_skill_banner(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fall = particle_spell_ramp(cast->age, 0.0f, 0.25f);
    const f32 fade = particle_skill_fade(cast, 0.94f);
    const f32 bottom = 2.0f * (1.0f - fall * fall);
    const f32 top = bottom + state->height;
    particle_spell_pen_lit(spell, 0x6A4828);
    particle_spell_segment(spell, { 0.0f, bottom, 0.0f }, { 0.0f, top, 0.0f }, 0.09f, fade, PARTICLE_SPRITE_ROPE);
    particle_spell_segment(
        spell,
        { -0.12f, top - 0.18f, 0.0f },
        { 1.05f, top - 0.18f, 0.0f },
        0.07f,
        fade,
        PARTICLE_SPRITE_ROPE
    );
    particle_spell_pen_lit(spell, 0xE0C060);
    particle_spell_segment(
        spell,
        { 0.0f, top - 0.05f, 0.0f },
        { 0.0f, top + 0.35f, 0.0f },
        0.14f,
        fade,
        PARTICLE_SPRITE_SPIKE
    );

    // The cloth consists of rows of cubes that move like a wave, it gets shorter at one side
    CONSTEXPR int32 COLUMNS = 7;
    CONSTEXPR int32 ROWS = 10;
    const f32 edge = 0.14f;
    for (int32 y = 0; y < ROWS; ++y) {
        for (int32 x = 0; x < COLUMNS; ++x) {
            if (y >= ROWS - 1 - (x % 2) && (x & 1)) {
                continue;
            }
            const f32 wave = 0.14f * ((f32) y / (f32) ROWS)
                * particle_wave(spell->time, 0.8f, 0.07f * (f32) y + 0.05f * (f32) x);
            const bool is_border = x == 0 || x == COLUMNS - 1 || y == 0;
            const bool is_mark = (x == 3 && y > 1 && y < 8) || (y == 4 && x > 1 && x < 5);
            particle_spell_pen(spell, is_border || is_mark ? 0.0f : 1.0f, is_border || is_mark ? 0.8f : 0.6f);
            spell->pen_flags = PARTICLE_FLAG_LIT;
            particle_skill_block(
                spell,
                { 0.08f + edge * ((f32) x + 0.5f), top - 0.24f - edge * ((f32) y + 0.5f), wave },
                1.08f * edge,
                1.5f * fade
            );
        }
    }
    const f32 beat = cast->age * 0.6f;
    particle_skill_ring(spell, {}, spell->radius, (beat - floorf(beat)) / 0.6f, 1.4f);
    particle_spell_pen(spell, 0.6f);
    particle_spell_ground(spell, {}, spell->radius, 0.1f * cast->age, 0.0f, 0.6f * fade * fall, PARTICLE_SPRITE_RING);
    particle_spell_pieces(
        spell,
        0x6A5848,
        { 0.0f, 0.05f, 0.0f },
        cast->hash,
        14,
        2.6f,
        0.045f,
        cast->age - 0.25f,
        1.0f
    );
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 1.3f, i, &part); ++i) {
        particle_spell_pen(spell, part.t, 1.1f);
        particle_spell_glow(
            spell,
            particle_spell_in_area(spell, part.hash, 0.1f + 1.4f * part.t),
            0.07f,
            fade * particle_spell_bell(part.t, 0.2f, 0.5f)
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 1.2f, 0.5f }, 0.7f * fade * fall);
}

#endif
