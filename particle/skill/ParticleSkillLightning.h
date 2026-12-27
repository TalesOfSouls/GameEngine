/**
 * Skills of the lightning
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_LIGHTNING_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_LIGHTNING_H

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

// Lightning
inline
void particle_skill_chain_lightning(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 12);
    v3_f32 from = { 0.0f, particle_skill_chest(spell), 0.0f };
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 to = {
            (i & 1 ? 1.0f : -1.0f) * spell->radius * particle_spell_random(h, 1, 0.5f, 1.0f),
            particle_spell_random(h, 2, 0.7f, 1.3f),
            state->height * ((f32) i + 1.0f) / (f32) count
        };
        const f32 age = cast->age - 0.12f * state->life * (f32) i;
        if (age < 0.0f) {
            break;
        }

        const f32 alpha = 1.0f - particle_spell_ramp(age, 0.3f, 0.6f);
        particle_spell_bolt(spell, from, to, h, state->size_start, alpha);
        particle_spell_bolt(spell, from, to, h + 9U, 0.4f * state->size_start, 0.6f * alpha);
        particle_skill_flash(spell, to, 0.9f, age, 0.35f);
        particle_spell_sparks(spell, to, h, 9, 3.0f, age, 0.6f);
        particle_spell_light(spell, to, alpha);
        from = to;
    }
}

inline
void particle_skill_thunderstorm(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.12f, 0.12f);

    // A new bolt after every interval
    const f32 interval = 0.36f;
    const f32 number = floorf(cast->age / interval);
    const f32 age = cast->age - number * interval;
    const uint32 h = particle_spell_hash(cast->hash, (int32) number);
    const v3_f32 target = particle_spell_in_area(spell, h);
    const f32 flash = cast->t > 0.12f ? alpha * (1.0f - particle_spell_ramp(age, 0.08f, 0.26f)) : 0.0f;

    for (int32 i = 0; i < 34; ++i) {
        const uint32 cloud = particle_spell_hash(cast->hash, i + 100);
        const v3_f32 position = vec3_cylindrical(
            (f32) i * 2.39996f + 0.15f * cast->age,
            1.1f * spell->radius * sqrtf(((f32) i + 0.5f) / 34.0f),
            state->height + 0.45f * particle_random(cloud, 1)
        );
        particle_spell_pen_lit(spell, i & 1 ? 0x3A4050 : 0x505868, 1.0f + 2.0f * flash);
        particle_spell_put(spell, position, 0.75f, 0.8f * alpha);
    }
    particle_spell_bolt(
        spell,
        { 0.6f * target.x, state->height, 0.6f * target.z },
        target,
        h,
        state->size_start,
        flash
    );
    particle_spell_bolt(
        spell,
        { 0.6f * target.x, state->height, 0.6f * target.z },
        { 1.3f * target.x, 0.4f * state->height, 1.2f * target.z },
        h + 5U,
        0.5f * state->size_start,
        0.8f * flash
    );
    if (flash > 0.0f) {
        particle_skill_flash(spell, { target.x, 0.1f, target.z }, 1.1f, age, 0.3f);
        particle_spell_pen(spell, 0.5f, 1.2f);
        particle_spell_ground(spell, target, 0.8f, particle_random(h, 5), 1.0f, flash, PARTICLE_SPRITE_CRACKS);
        particle_spell_sparks(spell, { target.x, 0.05f, target.z }, h, 14, 3.5f, age, 0.5f);
    }
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 0.45f, i, &part); ++i) {
        const v3_f32 position = particle_spell_in_area(spell, part.hash, state->height * (1.0f - part.t));
        particle_spell_pen_lit(spell, 0xA8C0E0);
        particle_spell_line(spell, position, { 0.0f, 0.14f, 0.0f }, 0.010f, 0.6f * alpha, PARTICLE_FLAG_SOLID);
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { target.x, 0.6f, target.z }, 1.6f * flash);
    particle_spell_light(spell, { 0.0f, state->height - 0.4f, 0.0f }, flash);
}

inline
void particle_skill_static_field(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.08f, 0.12f);
    particle_spell_pen(spell, 0.8f, 1.1f);
    particle_spell_ground(spell, {}, 1.05f * spell->radius, 0.0f, 0.0f, alpha, PARTICLE_SPRITE_RING);
    particle_spell_pen(spell, 0.7f, 0.7f);
    particle_spell_ground(
        spell,
        { 0.0f, 0.01f, 0.0f },
        0.9f * spell->radius,
        0.6f * cast->age,
        0.0f,
        0.7f * alpha,
        PARTICLE_SPRITE_RUNES
    );

    const int32 count = oms_clamp(particle_spell_amount(spell), 3, 16);
    for (int32 i = 0; i < count; ++i) {
        const f32 angle = (f32) i / (f32) count * OMS_TWO_PI_F32;
        const f32 next = ((f32) i + 1.0f) / (f32) count * OMS_TWO_PI_F32;
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 post = vec3_cylindrical(angle, spell->radius, state->height);
        particle_spell_bolt(
            spell,
            post,
            vec3_cylindrical(next, spell->radius, state->height * particle_spell_random(h, 1, 0.3f, 1.0f)),
            h,
            state->size_start,
            alpha
        );
        particle_spell_pen(spell, 1.0f);
        particle_spell_segment(spell, { post.x, 0.0f, post.z }, post, 0.07f, 0.8f * alpha, PARTICLE_SPRITE_PILLAR);
        particle_spell_pen(spell, 0.0f, 1.3f);
        particle_spell_sprite(spell, post, 0.25f, 3.0f * cast->age, alpha, PARTICLE_SPRITE_STAR);
    }

    // Arcs through the field
    const uint32 frame = particle_spell_hash(cast->hash, 50 + (int32) (cast->age * 5.0f));
    for (int32 i = 0; i < 3; ++i) {
        const f32 angle = particle_random(frame, (uint32) i + 1U) * OMS_TWO_PI_F32;
        particle_spell_bolt(
            spell,
            vec3_cylindrical(angle, spell->radius, 0.1f),
            vec3_cylindrical(angle + 2.6f, spell->radius, 0.1f),
            frame + (uint32) i,
            0.7f * state->size_start,
            0.8f * alpha
        );
    }
    particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, alpha * (0.8f + 0.2f * particle_wave(spell->time, 8.0f, 0.0f)));
}

inline
void particle_skill_ball_lightning(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_spell_bell(cast->t, 0.06f, 0.08f);
    const f32 size = spell->radius;
    const v3_f32 position = {
        0.25f * particle_wave(spell->time, 0.6f, 0.0f),
        particle_skill_chest(spell) + 0.12f * particle_wave(spell->time, 0.9f, 0.2f),
        state->height * cast->t
    };
    particle_spell_pen(spell, 1.0f, 0.9f);
    particle_spell_glow(spell, position, 2.4f * size, 0.6f * fade);
    particle_spell_pen(spell, 0.3f, 1.2f);
    particle_spell_glow(spell, position, 1.1f * size, fade);

    const uint32 frame = particle_spell_hash(cast->hash, (int32) (cast->age * 9.0f));
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 20);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(frame, i);
        const v3_f32 way = particle_random_direction(h, -0.8f);
        const f32 length = i % 3 == 0 ? 1.4f : 1.5f * size;

        // Every third one hits the ground
        v3_f32 end = vec3_fma(position, way, length);
        end.y = i % 3 == 0 ? 0.03f : end.y;
        particle_spell_bolt(spell, position, end, h, state->size_start, fade);
        particle_spell_pen(spell, 0.0f, 1.2f);
        particle_spell_sprite(spell, end, i % 3 == 0 ? 0.3f : 0.12f, particle_random(h, 5), fade, PARTICLE_SPRITE_STAR);
    }
    particle_spell_light(spell, position, 1.2f * fade);
}

inline
void particle_skill_lightning_strike(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;

    // Two bolts, the second one is weaker
    const f32 age = cast->age - 0.12f;
    const f32 first = age < 0.0f ? 0.0f : 1.0f - particle_spell_ramp(age, 0.10f, 0.28f);
    const f32 second = age < 0.32f ? 0.0f : 0.8f * (1.0f - particle_spell_ramp(age, 0.40f, 0.62f));
    const f32 flash = oms_max(first, second);
    const v3_f32 top = {
        particle_spell_random(cast->hash, 1, -0.8f, 0.8f),
        state->height,
        particle_spell_random(cast->hash, 2, -0.8f, 0.8f)
    };
    particle_spell_bolt(spell, top, {}, cast->hash, state->size_start, flash);
    for (int32 i = 0; i < 4; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 branch = vec3_lerp(top, {}, 0.2f + 0.17f * (f32) i);
        const v3_f32 side = vec3_cylindrical(particle_random(h, 1) * OMS_TWO_PI_F32, 1.2f, 0.0f);
        particle_spell_bolt(
            spell,
            branch,
            { branch.x + side.x, oms_max(branch.y - 1.3f, 0.1f), branch.z + side.z },
            h,
            0.35f * state->size_start,
            0.7f * flash
        );
    }
    particle_skill_flash(spell, { 0.0f, 0.2f, 0.0f }, 2.4f, age, 0.3f);
    particle_skill_ring(spell, {}, 1.4f * spell->radius, age, 0.5f);
    particle_spell_pen(spell, 0.6f, 1.2f);
    particle_spell_ground(
        spell,
        {},
        spell->radius,
        0.0f,
        1.0f,
        age < 0.0f ? 0.0f : particle_skill_fade(cast, 0.4f),
        PARTICLE_SPRITE_CRACKS
    );
    particle_spell_sparks(
        spell,
        { 0.0f, 0.1f, 0.0f },
        cast->hash,
        oms_min(particle_spell_amount(spell), 100),
        5.5f,
        age,
        0.9f
    );
    particle_spell_pieces(spell, 0x5A4C40, { 0.0f, 0.05f, 0.0f }, cast->hash, 12, 3.4f, 0.045f, age, 1.2f);
    particle_spell_dust(
        spell,
        0x6C6460,
        cast->hash,
        10,
        1.1f * spell->radius,
        0.35f,
        particle_spell_ramp(age, 0.0f, 1.1f),
        0.4f
    );
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 2.0f * flash);
}

inline
void particle_skill_storm_orb(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.1f))
        * (1.0f - particle_spell_ramp(cast->t, 0.92f, 1.0f));
    const v3_f32 center = { 0.0f, state->height + 0.1f * particle_wave(spell->time, 0.4f, 0.0f), 0.0f };
    for (int32 i = 0; i < 14; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 side = vec3_cylindrical(
            (f32) i / 14.0f * OMS_TWO_PI_F32 + 1.4f * cast->age,
            0.55f,
            particle_spell_random(h, 1, -0.2f, 0.2f)
        );
        particle_spell_pen_lit(spell, 0x3C4054);
        particle_spell_put(spell, { side.x, center.y + side.y, side.z }, 0.42f * open, 0.55f * open);
    }
    particle_spell_pen(spell, 0.9f);
    particle_spell_glow(spell, center, 0.5f * open, 0.9f * open);
    particle_spell_pen(spell, 0.0f, 1.4f);
    particle_spell_glow(spell, center, 0.24f * open, open);

    // Every strike hits another place
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 12);
    for (int32 i = 0; i < count; ++i) {
        const f32 beat = cast->age * 1.1f + (f32) i / (f32) count;
        const f32 t = beat - floorf(beat);
        const uint32 h = particle_spell_hash(cast->hash, i + 31 * (int32) beat);
        const v3_f32 target = particle_spell_in_area(spell, h, 0.03f);
        particle_spell_bolt(
            spell,
            center,
            target,
            h,
            state->size_start,
            open * (1.0f - particle_spell_ramp(t, 0.08f, 0.3f))
        );
        particle_skill_ring(spell, target, 0.6f, t, 0.4f);
        particle_spell_sparks(spell, target, h, 5, 2.4f, t, 0.5f);
    }
    particle_spell_light(spell, center, open * (0.8f + 0.4f * particle_wave(spell->time, 7.0f, 0.0f)));
}

#endif
