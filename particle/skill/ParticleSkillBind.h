/**
 * Skills that hold a figure: roots, webs, chains, traps
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_BIND_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_BIND_H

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

// Nature + things that hold a figure
inline
void particle_skill_entangle(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    CONSTEXPR int32 POINTS = 15;
    const int32 count = oms_clamp(particle_spell_amount(spell), 3, 24);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.35f * particle_random(h, 1);
        const f32 grow = particle_spell_ramp(cast->age, start, start + 0.55f)
            * (1.0f - particle_spell_ramp(cast->t, 0.85f, 1.0f));
        if (grow <= 0.0f) {
            continue;
        }

        // They creep to the center + wind around the figure
        const f32 angle = ((f32) i + 0.6f * particle_random(h, 2)) / (f32) count * OMS_TWO_PI_F32;
        const f32 turn = (i & 1 ? 1.0f : -1.0f) * particle_spell_random(h, 3, 3.5f, 6.0f);
        const f32 top = state->height * particle_spell_random(h, 4, 0.45f, 1.0f);
        v3_f32 points[POINTS];
        for (int32 k = 0; k < POINTS; ++k) {
            const f32 t = grow * (f32) k / (f32) (POINTS - 1);
            const f32 creep = particle_spell_ramp(t, 0.0f, 0.4f);
            const f32 climb = particle_spell_ramp(t, 0.35f, 1.0f);
            points[k] = vec3_cylindrical(
                angle + turn * climb + 0.4f * sinf(5.0f * creep + (f32) i),
                spell->radius + (0.34f - spell->radius) * particle_spell_ease(creep),
                0.03f + 0.10f * sinf(creep * OMS_PI_F32) + top * climb
            );
        }

        const f32 size = state->size_start * particle_spell_random(h, 5, 0.7f, 1.2f);
        particle_spell_pen(spell, particle_random(h, 6));
        particle_spell_rope(spell, points, POINTS, size, 0.3f * size, 1.0f);

        for (int32 k = 3; k < POINTS; k += 3) {
            const uint32 leaf = particle_spell_hash(h, k);
            particle_spell_pen_lit(spell, k & 1 ? 0x6CA838 : 0x4C8428);
            particle_skill_leaf(
                spell, points[k], 0.10f * oms_min(2.0f * grow, 1.0f) * particle_spell_random(leaf, 1, 0.7f, 1.2f),
                particle_random(leaf, 2) * OMS_TWO_PI_F32, 0.6f, particle_spell_random(leaf, 3, -0.5f, 0.5f), 1.0f, 0
            );
        }
        particle_spell_pieces(
            spell, 0x6A4C30, { points[0].x, 0.02f, points[0].z }, h, 3, 1.6f, 0.035f, cast->age - start, 1.0f
        );
    }
    particle_spell_dust(
        spell,
        0x8A7050,
        cast->hash,
        10,
        spell->radius,
        0.3f,
        particle_spell_ramp(cast->age, 0.0f, 0.9f),
        0.35f
    );
}

inline
void particle_skill_ensnare(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.88f);

    // The net falls down, afterwards ropes pull it tight
    const f32 fall = particle_spell_ramp(cast->age, 0.0f, 0.35f);
    if (fall < 1.0f) {
        particle_spell_pen(spell, 0.0f, 1.0f);
        const f32 level = state->height + 1.8f * (1.0f - fall * fall);
        particle_spell_plane(
            spell,
            { 0.0f, level, 0.0f },
            { 0.0f, 1.0f, 0.0f },
            { 0.0f, 0.0f, 1.0f },
            spell->radius * (0.4f + 0.6f * fall),
            1.0f,
            1.0f,
            PARTICLE_SPRITE_WEB
        );

        return;
    }

    const f32 pull = particle_spell_ease(particle_spell_ramp(cast->age, 0.35f, 0.6f));
    const f32 struggle = 0.02f * particle_wave(spell->time, 4.0f, 0.0f) * particle_spell_ramp(cast->age, 0.6f, 0.8f);

    // Loops around the body
    CONSTEXPR int32 POINTS = 13;
    v3_f32 points[POINTS];
    for (int32 i = 0; i < 4; ++i) {
        for (int32 k = 0; k < POINTS; ++k) {
            const f32 angle = (f32) k / (f32) (POINTS - 1) * OMS_TWO_PI_F32;
            points[k] = vec3_cylindrical(
                angle,
                0.95f + (0.36f - 0.95f) * pull + struggle,
                state->height * (0.25f + 0.17f * (f32) i) + 0.09f * sinf(angle + 1.7f * (f32) i)
            );
        }
        particle_spell_pen(spell, 0.3f * (f32) (i & 1));
        particle_spell_rope(spell, points, POINTS, state->size_start, state->size_start, fade);
    }

    // Ropes to the pegs in the ground
    const int32 ropes = oms_clamp(particle_spell_amount(spell), 3, 12);
    for (int32 i = 0; i < ropes; ++i) {
        const f32 angle = (f32) i / (f32) ropes * OMS_TWO_PI_F32;
        const v3_f32 peg = vec3_cylindrical(angle, spell->radius, 0.12f);
        const v3_f32 body = vec3_cylindrical(angle, 0.36f + struggle, state->height * (i & 1 ? 0.76f : 0.42f));
        for (int32 k = 0; k < 6; ++k) {
            const f32 t = (f32) k / 5.0f;
            points[k] = vec3_lerp(body, peg, t);
            points[k].y -= 0.35f * (1.0f - pull) * 4.0f * t * (1.0f - t);
        }
        particle_spell_pen(spell, 0.6f);
        particle_spell_rope(spell, points, 6, 0.8f * state->size_start, 0.8f * state->size_start, fade);
        particle_spell_pen_lit(spell, 0x7A5A38);
        particle_spell_segment(
            spell,
            vec3_cylindrical(angle, spell->radius + 0.08f, 0.2f),
            vec3_cylindrical(angle, spell->radius - 0.08f, -0.1f),
            0.05f,
            fade,
            PARTICLE_SPRITE_SPIKE
        );
    }
    particle_spell_dust(
        spell,
        0x9A8468,
        cast->hash,
        12,
        spell->radius,
        0.3f,
        particle_spell_ramp(cast->age, 0.35f, 1.0f),
        0.4f
    );
}

inline
void particle_skill_web(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.85f);
    const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.35f));
    particle_spell_pen(spell, 0.0f);
    particle_spell_ground(spell, {}, spell->radius, 0.3f, 1.08f * grow, fade, PARTICLE_SPRITE_WEB);
    particle_spell_pen(spell, 1.0f);
    particle_spell_ground(
        spell,
        { 0.0f, 0.02f, 0.0f },
        0.8f * spell->radius,
        1.1f,
        1.08f * grow,
        0.7f * fade,
        PARTICLE_SPRITE_WEB
    );

    // Threads from the ground to the body
    const int32 count = oms_clamp(particle_spell_amount(spell), 4, 64);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 angle = particle_random(h, 1) * OMS_TWO_PI_F32;
        const v3_f32 body = vec3_cylindrical(
            angle + 0.4f,
            0.3f,
            state->height * particle_spell_random(h, 2, 0.2f, 0.9f)
        );
        const v3_f32 ground = vec3_cylindrical(angle, spell->radius * particle_spell_random(h, 3, 0.4f, 0.95f), 0.02f);
        const f32 stick = particle_spell_ramp(
            cast->age,
            0.25f * particle_random(h, 4),
            0.25f * particle_random(h, 4) + 0.2f
        );
        particle_spell_pen(spell, 0.4f);
        particle_spell_segment(
            spell,
            ground,
            vec3_lerp(ground, body, stick),
            0.016f,
            stick > 0.0f ? 0.8f * fade : 0.0f,
            PARTICLE_SPRITE_ROPE
        );
    }

    // Threads around the body
    v3_f32 points[11];
    for (int32 i = 0; i < 4; ++i) {
        for (int32 k = 0; k < 11; ++k) {
            const f32 angle = (f32) k * 0.1f * OMS_TWO_PI_F32;
            points[k] = vec3_cylindrical(
                angle,
                0.33f,
                state->height * (0.2f + 0.2f * (f32) i) + 0.12f * sinf(angle + 2.0f * (f32) i)
            );
        }
        particle_spell_pen(spell, 0.0f);
        particle_spell_rope(spell, points, 11, 0.022f, 0.022f, fade * grow);
    }
}

inline
void particle_skill_tentacles(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->t, 0.0f, 0.12f)) * particle_skill_fade(cast, 0.9f);
    particle_spell_pen_lit(spell, 0x120A1C, 0.7f);
    particle_spell_ground(spell, {}, 1.15f * spell->radius * open, 0.8f * cast->age, 0.0f, 1.0f, PARTICLE_SPRITE_SWIRL);
    particle_spell_pen(spell, 1.0f);
    particle_spell_ground(
        spell,
        { 0.0f, 0.01f, 0.0f },
        1.2f * spell->radius * open,
        0.0f,
        0.0f,
        0.8f,
        PARTICLE_SPRITE_RING
    );

    CONSTEXPR int32 POINTS = 13;
    const int32 count = oms_clamp(particle_spell_amount(spell), 2, 20);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.08f + 0.1f * particle_random(h, 1);
        const f32 grow = particle_spell_ease(particle_spell_ramp(cast->t, start, start + 0.15f))
            * (1.0f - particle_spell_ramp(cast->t, 0.82f, 0.95f));
        if (grow <= 0.0f) {
            continue;
        }

        const f32 angle = (f32) i * 2.39996f;
        const f32 length = state->height * particle_spell_random(h, 2, 0.7f, 1.0f);
        const f32 phase = particle_random(h, 3);
        v3_f32 points[POINTS];
        points[0] = vec3_cylindrical(angle, spell->radius * 0.75f * sqrtf(((f32) i + 0.5f) / (f32) count), 0.0f);
        const f32 step = grow * length / (f32) (POINTS - 1);
        for (int32 k = 1; k < POINTS; ++k) {
            // Every part bends a bit more than the one below it
            const f32 t = (f32) k / (f32) (POINTS - 1);
            const f32 bend = 1.7f * t * particle_wave(spell->time, 0.45f, phase - 0.35f * t);
            const f32 side = 1.1f * t * particle_wave(spell->time, 0.31f, phase + 0.4f - 0.3f * t);
            const v3_f32 out = vec3_cylindrical(angle, 1.0f, 0.0f);
            points[k] = {
                points[k - 1].x + step * (out.x * sinf(bend) + out.z * sinf(side) * 0.6f),
                points[k - 1].y + step * cosf(bend) * cosf(side),
                points[k - 1].z + step * (out.z * sinf(bend) - out.x * sinf(side) * 0.6f)
            };
            points[k].y = oms_max(points[k].y, 0.05f);
        }
        particle_spell_pen_lit(spell, i & 1 ? 0x4A2860 : 0x38204C);
        particle_spell_rope(spell, points, POINTS, state->size_start, 0.2f * state->size_start, 1.0f);

        // Glowing suckers
        for (int32 k = 2; k < POINTS; k += 2) {
            particle_spell_pen(spell, 0.3f, 1.1f);
            particle_spell_glow(spell, points[k], 0.35f * state->size_start * (1.2f - (f32) k / (f32) POINTS), 0.8f);
        }
    }
    particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, open);
}

/**
 * Whip that is cracked once: a loop runs from the hand to the tip, the part behind the loop is already stretched
 *
 * @param ParticleSpell*            spell   Spell
 * @param const ParticleSpellPart*  cast    Cast
 *
 * @return void
 */
inline
void particle_skill_lash(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_ramp(cast->t, 0.0f, 0.06f) * (1.0f - particle_spell_ramp(cast->t, 0.62f, 0.85f));

    // The loop gets faster + smaller on its way, the whip cracks when it reaches the tip
    CONSTEXPR f32 CRACK = 0.5f;
    const f32 stroke = particle_spell_ramp(cast->t, 0.0f, CRACK);
    const f32 loop = 0.12f + 0.88f * stroke * stroke;
    const f32 width = 0.42f - 0.32f * stroke;
    const f32 slack = particle_spell_ramp(cast->t, CRACK, 1.0f);
    const f32 curl = 1.0f - particle_spell_ramp(cast->t, CRACK, CRACK + 0.04f);

    // The arm swings from one side to the other, it points at the target when the whip cracks
    // The loop runs above the head, its plane is only a bit tilted to the side of the hand
    const f32 swing = 0.1f - 0.9f * (1.0f - stroke) + 0.8f * particle_spell_ease(slack);
    const v3_f32 forward = vec3_cylindrical(swing, 0.98f, -0.17f);
    const v3_f32 back = vec3_cylindrical(swing - 0.5f * OMS_PI_F32, 0.35f, 0.94f);

    CONSTEXPR int32 POINTS = 40;
    CONSTEXPR f32 GRIP = 0.4f;

    // Raised right hand next to the head, the grip tilts forward during the stroke
    const v3_f32 hand = { -0.45f, particle_skill_chest(spell) + 0.4f, 0.1f };
    const f32 step = (state->height - GRIP) / (f32) (POINTS - 1);
    v3_f32 points[POINTS];
    points[0] = {
        hand.x + 0.8f * GRIP * stroke * forward.x,
        hand.y + GRIP * (1.0f - 0.4f * stroke),
        hand.z + 0.8f * GRIP * stroke * forward.z
    };
    v3_f32 stretched = points[0];
    for (int32 k = 1; k < POINTS; ++k) {
        const f32 t = (f32) k / (f32) (POINTS - 1);

        // 0 = to the target, a half round = back to the caster
        const f32 turn = 0.9f * OMS_PI_F32 * curl * particle_spell_ramp(t, loop, loop + width);
        stretched = vec3_fma(vec3_fma(stretched, forward, step * cosf(turn)), back, step * sinf(turn));

        // After the crack a wave runs back through the lash
        const f32 wave = 0.9f * t * sinf(11.0f * t + 16.0f * slack) * slack * (1.0f - slack);
        points[k] = vec3_fma(stretched, back, wave);
        points[k].y = oms_max(points[k].y, 0.04f);
    }

    // Stiff grip with a knob, the lash gets thinner to its tip
    const f32 size = 0.5f * state->size_start;
    particle_spell_pen_lit(spell, 0x4A3220);
    particle_spell_segment(spell, hand, points[0], 1.3f * size, alpha, PARTICLE_SPRITE_ROPE);
    particle_spell_put(spell, hand, 1.8f * size, alpha, PARTICLE_FLAG_SOLID);

    // The parts overlap, a lash that only adds light would have a bright ring at every overlap
    particle_spell_pen(spell, 0.0f);
    spell->pen_flags &= ~(uint32) PARTICLE_FLAG_ADDITIVE;
    particle_spell_rope(spell, points, POINTS, size, 0.3f * size, alpha);

    // Air that is cut by the tip
    const f32 age = cast->age - CRACK * state->life;
    const v3_f32 tip = points[POINTS - 1];
    particle_skill_flash(spell, tip, 0.7f, age, 0.2f);
    particle_skill_ring(spell, { tip.x, 0.0f, tip.z }, 0.8f, age, 0.35f);
    particle_spell_pieces(spell, state->color_start, tip, cast->hash, 10, 2.0f, 0.03f, age, 0.6f);
}

inline
void particle_skill_chains(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.88f);
    CONSTEXPR int32 LINKS = 9;
    const int32 count = oms_clamp(particle_spell_amount(spell), 2, 12);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.25f * particle_random(h, 1);
        const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, start, start + 0.25f));
        const f32 angle = ((f32) i + 0.3f * particle_random(h, 2)) / (f32) count * OMS_TWO_PI_F32;
        const v3_f32 from = vec3_cylindrical(angle, spell->radius, 0.0f);
        const v3_f32 to = vec3_cylindrical(angle, 0.28f, state->height * particle_spell_random(h, 3, 0.35f, 0.8f));

        v3_f32 points[LINKS + 1];
        for (int32 k = 0; k <= LINKS; ++k) {
            const f32 t = (f32) k / (f32) LINKS;
            points[k] = vec3_lerp(from, to, t * grow);
            points[k].y += 0.03f * particle_wave(spell->time, 7.0f, t + particle_random(h, 4)) * 4.0f * t * (1.0f - t);
        }
        particle_spell_pen_lit(spell, 0x9098A8);
        particle_spell_rope(
            spell,
            points,
            LINKS + 1,
            state->size_start,
            state->size_start,
            grow > 0.0f ? fade : 0.0f,
            PARTICLE_SPRITE_CHAIN
        );
        particle_spell_pen(spell, 0.5f, 1.1f);
        particle_spell_ground(spell, from, 0.42f, 0.5f * cast->age, 0.0f, fade * grow, PARTICLE_SPRITE_RUNES);
        particle_spell_glow(spell, from, 0.14f, 0.8f * fade * grow);
    }

    // Loops around the body
    v3_f32 points[11];
    const f32 tight = particle_spell_ramp(cast->age, 0.45f, 0.65f);
    for (int32 i = 0; i < 2; ++i) {
        for (int32 k = 0; k < 11; ++k) {
            const f32 angle = (f32) k * 0.1f * OMS_TWO_PI_F32;
            points[k] = vec3_cylindrical(
                angle,
                0.6f - 0.25f * tight,
                state->height * (0.42f + 0.2f * (f32) i) + 0.08f * sinf(angle + 3.0f * (f32) i)
            );
        }
        particle_spell_pen_lit(spell, 0xA0A8B8);
        particle_spell_rope(
            spell,
            points,
            11,
            state->size_start,
            state->size_start,
            tight * fade,
            PARTICLE_SPRITE_CHAIN
        );
    }
    particle_spell_light(spell, { 0.0f, 0.4f, 0.0f }, fade);
}

inline
void particle_skill_grapple(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;

    // Flies to the target, holds it for a moment + pulls it back
    const f32 out = particle_spell_ramp(cast->t, 0.0f, 0.25f);
    const f32 back = particle_spell_ramp(cast->t, 0.4f, 0.85f);
    const f32 length = state->height * out * (1.0f - 0.85f * back * back);
    const f32 fade = particle_skill_fade(cast, 0.85f);
    const f32 slack = 0.10f * (1.0f - particle_spell_ramp(cast->t, 0.2f, 0.4f));

    CONSTEXPR int32 LINKS_MAX = 40;
    const int32 links = oms_clamp((int32) (length / 0.24f) + 1, 1, LINKS_MAX);
    v3_f32 points[LINKS_MAX + 1];
    for (int32 k = 0; k <= links; ++k) {
        const f32 t = (f32) k / (f32) links;
        points[k] = {
            slack * sinf(9.0f * t + 20.0f * cast->t) * t * (1.0f - t) * 4.0f,
            particle_skill_chest(spell),
            length * t
        };
    }
    particle_spell_pen_lit(spell, 0x98A0B0);
    particle_spell_rope(spell, points, links + 1, state->size_start, state->size_start, fade, PARTICLE_SPRITE_CHAIN);

    // Hook with three arms
    const v3_f32 head = points[links];
    for (int32 i = 0; i < 3; ++i) {
        const v3_f32 arm = vec3_cylindrical((f32) i / 3.0f * OMS_TWO_PI_F32, 0.24f, 0.0f);
        const v3_f32 end = { head.x + arm.x, head.y + arm.z, head.z + 0.16f };
        particle_spell_segment(spell, { head.x, head.y, head.z - 0.05f }, end, 0.05f, fade, PARTICLE_SPRITE_ROPE);
        particle_spell_segment(
            spell,
            end,
            { head.x + 0.75f * arm.x, head.y + 0.75f * arm.z, head.z - 0.14f },
            0.05f,
            fade,
            PARTICLE_SPRITE_SPIKE
        );
    }
    const f32 hit = cast->age - 0.25f * state->life;
    const v3_f32 target = { 0.0f, particle_skill_chest(spell), state->height };
    particle_skill_flash(spell, target, 0.8f, hit, 0.2f);
    particle_spell_sparks(spell, target, cast->hash, 16, 3.0f, hit, 0.5f);
    particle_spell_pen(spell, 1.0f);
    particle_spell_segment(
        spell,
        { 0.0f, particle_skill_chest(spell), 0.0f },
        head,
        0.18f,
        0.35f * fade,
        PARTICLE_SPRITE_STRIP
    );
    particle_spell_light(spell, head, 0.6f * fade);
}

inline
void particle_skill_hands(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ramp(cast->t, 0.0f, 0.1f) * particle_skill_fade(cast, 0.88f);
    particle_spell_pen_lit(spell, 0x181410, 0.8f);
    particle_spell_ground(spell, {}, 1.2f * spell->radius, 0.3f * cast->age, 0.0f, 0.9f * open, PARTICLE_SPRITE_SWIRL);

    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 60);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.25f * particle_random(h, 1);
        const f32 rise = particle_spell_ease(particle_spell_ramp(cast->t, start, start + 0.12f))
            * (1.0f - particle_spell_ramp(cast->t, 0.8f, 0.95f));
        if (rise <= 0.0f) {
            continue;
        }

        const v3_f32 base = vec3_cylindrical(
            (f32) i * 2.39996f,
            spell->radius * sqrtf(((f32) i + 0.5f) / (f32) count),
            0.0f
        );
        const f32 length = state->height * particle_spell_random(h, 2, 0.65f, 1.0f);
        const f32 sway = 0.22f * particle_wave(spell->time, 0.7f, particle_random(h, 3));

        // They reach for the center
        const v3_f32 top = {
            base.x * (1.0f - 0.25f / spell->radius) + sway * length,
            length * rise,
            base.z * (1.0f - 0.25f / spell->radius) + 0.6f * sway * length
        };
        particle_spell_pen(spell, particle_random(h, 4), 0.55f);
        spell->pen_flags = 0;
        particle_spell_segment(
            spell,
            { base.x, length * (rise - 1.0f), base.z },
            top,
            0.24f * length,
            1.0f,
            PARTICLE_SPRITE_HAND
        );
        particle_spell_pieces(
            spell,
            0x4A3828,
            { base.x, 0.02f, base.z },
            h,
            2,
            1.4f,
            0.03f,
            cast->age - start * state->life,
            0.9f
        );
    }
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 14.0f, 1.4f, i, &part); ++i) {
        particle_spell_pen(spell, part.t);
        particle_spell_glow(
            spell,
            particle_spell_in_area(spell, part.hash, 1.1f * part.t),
            0.05f,
            open * particle_spell_bell(part.t, 0.2f, 0.5f)
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.4f, 0.0f }, 0.8f * open);
}

inline
void particle_skill_trap(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 fade = particle_skill_fade(cast, 0.9f);
    const f32 snap = 0.3f * state->life;

    // Angle of the jaws: flat on the ground -> closed
    const f32 close = particle_spell_ramp(cast->age, snap, snap + 0.07f);
    f32 sin_a;
    f32 cos_a;
    SINCOSF(0.12f + 1.25f * close, sin_a, cos_a);

    CONSTEXPR int32 TEETH = 9;
    v3_f32 points[TEETH];
    for (int32 side = -1; side <= 1; side += 2) {
        for (int32 k = 0; k < TEETH; ++k) {
            const f32 angle = (f32) k / (f32) (TEETH - 1) * OMS_PI_F32;
            const f32 away = spell->radius * sinf(angle);
            points[k] = { spell->radius * cosf(angle), 0.06f + away * sin_a, (f32) side * away * cos_a };
        }
        particle_spell_pen(spell, 0.7f);
        particle_spell_rope(spell, points, TEETH, state->size_start, state->size_start, fade);
        for (int32 k = 1; k < TEETH - 1; ++k) {
            // The teeth point at the other jaw
            const v3_f32 tip = {
                points[k].x * 0.95f,
                points[k].y + 0.16f * cos_a,
                points[k].z - (f32) side * 0.16f * sin_a
            };
            particle_spell_pen(spell, 0.0f, 1.2f);
            particle_spell_segment(spell, points[k], tip, 0.045f, fade, PARTICLE_SPRITE_SPIKE);
        }
    }
    particle_spell_pen(spell, 0.8f);
    particle_skill_block(spell, { 0.0f, 0.05f, 0.0f }, 0.18f, fade);
    points[0] = { spell->radius, 0.05f, 0.0f };
    for (int32 k = 1; k < 7; ++k) {
        points[k] = { spell->radius + 0.11f * (f32) k, 0.04f, 0.08f * sinf((f32) k * 1.4f) };
    }
    particle_spell_rope(spell, points, 7, 0.04f, 0.04f, fade, PARTICLE_SPRITE_CHAIN);

    particle_spell_pieces(spell, 0x8A7050, { 0.0f, 0.05f, 0.0f }, cast->hash, 12, 2.2f, 0.03f, cast->age - snap, 0.9f);
    particle_spell_dust(
        spell,
        0x9A8468,
        cast->hash,
        8,
        1.6f * spell->radius,
        0.2f,
        particle_spell_ramp(cast->age, snap, snap + 0.7f),
        0.5f
    );
}

inline
void particle_skill_bone_prison(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 3, 40);
    const f32 sink = particle_spell_ramp(cast->t, 0.88f, 1.0f);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.4f * (f32) i / (f32) count;
        const f32 rise = particle_spell_ease(particle_spell_ramp(cast->age, start, start + 0.18f));
        if (rise <= 0.0f) {
            continue;
        }

        // Ribs: two bones that lean towards the center
        const f32 angle = (f32) i / (f32) count * OMS_TWO_PI_F32;
        const f32 down = state->height * ((1.0f - rise) + sink);
        const f32 level = state->height * particle_spell_random(h, 1, 0.92f, 1.08f);
        const v3_f32 base = vec3_cylindrical(angle, spell->radius, -0.1f - down);
        const v3_f32 middle = vec3_cylindrical(angle, 1.08f * spell->radius, 0.55f * level - down);
        const v3_f32 top = vec3_cylindrical(angle, 0.45f * spell->radius, level - down);
        particle_spell_pen(spell, particle_random(h, 2));
        particle_spell_segment(spell, base, middle, state->size_start, 1.0f - sink, PARTICLE_SPRITE_BONE);
        particle_spell_segment(spell, middle, top, 0.8f * state->size_start, 1.0f - sink, PARTICLE_SPRITE_BONE);
        particle_spell_pieces(spell, 0x6A5840, { base.x, 0.02f, base.z }, h, 3, 1.6f, 0.03f, cast->age - start, 0.8f);
    }
    const f32 cap = particle_spell_ramp(cast->age, 0.5f, 0.7f) * (1.0f - sink);
    particle_spell_pen(spell, 0.0f, 1.1f);
    particle_spell_sprite(spell, { 0.0f, state->height + 0.15f, 0.0f }, 0.26f, 0.0f, cap, PARTICLE_SPRITE_SKULL);
}

inline
void particle_skill_death_grip(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;

    // A large hand flies to the target, closes + comes back
    const f32 out = particle_spell_ease(particle_spell_ramp(cast->t, 0.05f, 0.35f));
    const f32 back = particle_spell_ramp(cast->t, 0.48f, 0.8f);
    const f32 way = state->height * out * (1.0f - 0.85f * back * back);
    const f32 fade = particle_spell_bell(cast->t, 0.05f, 0.12f);
    const v3_f32 from = { 0.0f, particle_skill_chest(spell), 0.2f };
    const v3_f32 wrist = {
        0.0f,
        particle_skill_chest(spell) + 0.15f * particle_wave(spell->time, 0.9f, 0.0f),
        0.3f + way
    };
    const f32 grip = particle_spell_ramp(cast->t, 0.36f, 0.45f);
    CONSTEXPR int32 POINTS = 14;
    v3_f32 points[POINTS];
    for (int32 strand = 0; strand < 3; ++strand) {
        for (int32 i = 0; i < POINTS; ++i) {
            const f32 t = (f32) i / (f32) (POINTS - 1);
            const f32 angle = 9.0f * t - 7.0f * cast->age + (f32) strand / 3.0f * OMS_TWO_PI_F32;
            points[i] = vec3_lerp(from, wrist, t);
            points[i].x += 0.16f * sinf(angle) * (1.0f - 0.5f * t);
            points[i].y += 0.16f * cosf(angle) * (1.0f - 0.5f * t);
        }
        particle_spell_pen(spell, 0.5f + 0.25f * (f32) strand);
        particle_spell_rope(spell, points, POINTS, 0.05f, 0.12f, 0.8f * fade, PARTICLE_SPRITE_BEAM);
    }
    const f32 size = state->size_start * (1.0f - 0.25f * grip);
    const v3_f32 tip = { wrist.x, wrist.y + 0.35f * size, wrist.z + size * (1.3f - 0.4f * grip) };
    particle_spell_pen(spell, 1.0f);
    particle_spell_glow(spell, vec3_lerp(wrist, tip, 0.5f), 0.9f * size, 0.55f * fade);
    particle_spell_pen(spell, 0.3f, 1.2f);
    particle_spell_segment(spell, wrist, tip, 0.8f * size, fade, PARTICLE_SPRITE_HAND);
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, 0.7f, i, &part); ++i) {
        const f32 place = particle_random(part.hash, 1);
        const v3_f32 position = vec3_lerp(from, wrist, place);
        particle_spell_pen(spell, part.t);
        particle_spell_glow(
            spell,
            {
                position.x + particle_spell_random(part.hash, 2, -0.3f, 0.3f),
                position.y + particle_spell_random(part.hash, 3, -0.5f, 0.1f) * part.t,
                position.z
            },
            0.1f,
            0.7f * fade * particle_spell_bell(part.t, 0.2f, 0.5f)
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, wrist, 1.2f * fade);
}

#endif
