/**
 * Skills of the nature: insects, plants, wind
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_NATURE_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_NATURE_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleFlag.h"
#include "../ParticleSprite.h"
#include "../ParticleVariantTypes.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellParts.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleSkillDraw.h"

inline
void particle_skill_insects(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 alpha = particle_spell_bell(cast->t, 0.12f, 0.15f);
    const int32 count = oms_min(particle_spell_amount(spell), 400);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 turns = particle_spell_random(h, 1, 0.5f, 1.3f) * (i & 1 ? 1.0f : -1.0f);
        const f32 angle = (particle_random(h, 2) + turns * cast->age) * OMS_TWO_PI_F32;
        const f32 distance = spell->radius * particle_spell_random(h, 3, 0.15f, 1.0f)
            * (0.8f + 0.2f * sinf(7.0f * cast->age + 9.0f * particle_random(h, 4)));
        const f32 level = state->height * (0.5f + 0.45f * sinf(particle_spell_random(h, 5, 2.0f, 6.0f) * cast->age + 6.0f * particle_random(h, 6)));
        const v3_f32 position = vec3_cylindrical(angle, distance, level + 0.05f);
        const v3_f32 way = vec3_cylindrical(angle + (turns > 0.0f ? 1.57f : -1.57f), 0.03f, 0.0f);
        particle_spell_pen(spell, particle_random(h, 7), 0.8f);
        particle_spell_line(spell, position, way, state->size_start, alpha, PARTICLE_FLAG_SOLID);
    }
    particle_skill_clouds(spell, 0x3C4420, cast->hash, 10, state->height, 0.6f, 0.18f * alpha);
}

inline
void particle_skill_bloom(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    static const uint32 COLORS[4] = { 0xFFC0D8, 0xFFF0A0, 0xE0C0FF, 0xFFFFFF };
    const f32 fade = particle_skill_fade(cast, 0.8f);
    const int32 count = oms_min(particle_spell_amount(spell), 90);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 place = sqrtf(((f32) i + 0.5f) / (f32) count);
        const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, 0.5f * place, 0.5f * place + 0.35f)) * fade;
        const v3_f32 base = vec3_cylindrical((f32) i * 2.39996f, spell->radius * place, 0.0f);
        const f32 level = 0.32f * grow * particle_spell_random(h, 1, 0.5f, 1.0f);
        const v3_f32 top = { base.x + 0.05f * particle_wave(spell->time, 0.4f, particle_random(h, 2)), level, base.z };
        particle_spell_pen_lit(spell, 0x4C8C2C);
        particle_spell_segment(spell, base, top, 0.015f, grow > 0.0f ? 1.0f : 0.0f, PARTICLE_SPRITE_ROPE);
        particle_spell_pen_lit(spell, COLORS[h & 3]);
        particle_skill_leaf(
            spell,
            top,
            0.15f * grow,
            particle_random(h, 3) * OMS_TWO_PI_F32,
            0.25f,
            0.2f,
            1.0f,
            PARTICLE_LEAF_SHAPE_BLOSSOM
        );
    }

    // Petals + healing light rise from the flowers
    ParticleSpellPart part;
    const f32 alpha = particle_spell_ramp(cast->t, 0.08f, 0.2f) * fade;
    for (int32 i = 0; particle_spell_stream(spell, 1, 22.0f, 1.8f, i, &part); ++i) {
        v3_f32 position = particle_spell_in_area(spell, part.hash, 0.3f + state->height * part.t);
        position.x += 0.2f * sinf(3.0f * part.age + 6.0f * particle_random(part.hash, 7));
        const f32 own = alpha * particle_spell_bell(part.t, 0.15f, 0.4f);
        if (part.number % 3 == 0) {
            particle_spell_pen(spell, part.t, 1.1f);
            particle_spell_sprite(spell, position, 0.13f, 0.0f, own, PARTICLE_SPRITE_PLUS);
        } else {
            particle_spell_pen_lit(spell, COLORS[part.hash & 3]);
            particle_skill_leaf(
                spell,
                position,
                0.05f,
                3.0f * part.age,
                0.4f,
                4.0f * part.age,
                own,
                PARTICLE_LEAF_CHERRY_BLOSSOM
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
        0.6f * alpha,
        PARTICLE_SPRITE_RING
    );
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, alpha);
}

inline
void particle_skill_polymorph(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    static const uint32 COLORS[4] = { 0xFFB8E8, 0xB8E0FF, 0xFFF0A8, 0xC8FFC0 };
    const f32 poof = 0.35f;
    const f32 age = cast->age - poof;

    // A spiral closes around the figure before the cloud
    CONSTEXPR int32 POINTS = 24;
    v3_f32 points[POINTS];
    const f32 grow = particle_spell_ramp(cast->age, 0.0f, poof);
    for (int32 k = 0; k < POINTS; ++k) {
        const f32 t = (f32) k / (f32) (POINTS - 1) * grow;
        points[k] = vec3_cylindrical(14.0f * t, spell->radius * (1.0f - 0.35f * t), state->height * t);
    }
    particle_spell_pen(spell, 0.5f, 1.1f);
    particle_spell_rope(spell, points, POINTS, 0.03f, 0.09f, age < 0.0f ? 1.0f : 0.0f, PARTICLE_SPRITE_BEAM);
    if (age < 0.0f) {
        particle_spell_light(spell, { 0.0f, 0.6f * state->height, 0.0f }, grow);

        return;
    }

    const f32 left = state->life - poof;
    const f32 way = 1.0f - expf(-age / 0.18f);
    const f32 t = age / left;
    const int32 count = oms_min(particle_spell_amount(spell), 150);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 direction = particle_random_direction(h, -0.6f);
        const f32 away = spell->radius * way * particle_spell_random(h, 1, 0.4f, 1.2f);
        const v3_f32 position = { direction.x * away, oms_max(
            0.5f * state->height + direction.y * away + 0.3f * age,
            0.1f
        ), direction.z * away };
        if (i & 1) {
            particle_spell_pen_lit(spell, COLORS[h & 3], 1.7f);
            particle_spell_put(
                spell,
                position,
                state->size_start * particle_spell_random(h, 2, 0.7f, 1.2f) * (1.0f + 0.4f * t),
                0.8f * (1.0f - t)
            );
        } else {
            particle_spell_pen(spell, particle_random(h, 3), 1.2f);
            particle_spell_sprite(
                spell,
                vec3_fma(position, direction, 0.6f * way),
                0.16f,
                3.0f * age,
                1.0f - t,
                i % 4 == 0 ? PARTICLE_SPRITE_HEART : PARTICLE_SPRITE_STAR
            );
        }
    }
    particle_skill_flash(spell, { 0.0f, 0.5f * state->height, 0.0f }, 1.8f, age, 0.25f);
    particle_spell_light(spell, { 0.0f, 0.5f * state->height, 0.0f }, 1.2f * (1.0f - t));
}

inline
void particle_skill_gust(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_min(particle_spell_amount(spell), 40);
    CONSTEXPR int32 POINTS = 11;
    v3_f32 points[POINTS];
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 start = 0.4f * particle_random(h, 1);
        const f32 t = (cast->t - start) / 0.6f;
        if (t < 0.0f || t >= 1.0f) {
            continue;
        }

        // Wavy lines, some of them end in a curl
        const f32 x = particle_spell_random(h, 2, -1.0f, 1.0f) * spell->radius;
        const f32 y = particle_spell_random(h, 3, 0.2f, 1.8f);
        for (int32 k = 0; k < POINTS; ++k) {
            const f32 way = oms_max(t * 1.15f - 0.035f * (f32) k, 0.0f);
            const f32 spread = 1.0f + 0.7f * way;
            points[k] = {
                x * spread + 0.12f * sinf(7.0f * way + 6.0f * particle_random(h, 4)),
                y + 0.14f * sinf(9.0f * way + 6.0f * particle_random(h, 5)),
                0.2f + state->height * way
            };
            if (i % 4 == 0 && way > 0.7f) {
                const f32 curl = (way - 0.7f) * 16.0f;
                points[k].y = y + 0.3f * (1.0f - cosf(curl));
                points[k].z = 0.2f + state->height * 0.7f + 0.3f * sinf(curl);
            }
        }
        particle_spell_pen(spell, particle_random(h, 6), 0.9f);
        particle_spell_rope(
            spell,
            points,
            POINTS,
            state->size_start,
            0.2f * state->size_start,
            0.75f * particle_spell_bell(t, 0.15f, 0.35f),
            PARTICLE_SPRITE_BEAM
        );
    }
    for (int32 i = 0; i < 26; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 100);
        const f32 t = (cast->t - 0.4f * particle_random(h, 1)) / 0.6f;
        if (t < 0.0f || t >= 1.0f) {
            continue;
        }
        const v3_f32 position = {
            particle_spell_random(h, 2, -1.0f, 1.0f) * spell->radius * (1.0f + 0.6f * t),
            0.15f + 1.3f * particle_random(h, 3) * t + 0.1f * sinf(9.0f * t),
            state->height * particle_spell_ease(t)
        };
        const f32 alpha = particle_spell_bell(t, 0.1f, 0.4f);
        if (i % 3 == 0) {
            particle_spell_pen_lit(spell, 0xB8A888);
            particle_spell_put(spell, position, 0.2f + 0.4f * t, 0.3f * alpha);
        } else {
            particle_spell_pen_lit(spell, i & 1 ? 0x8CB848 : 0xC8A040);
            particle_skill_leaf(spell, position, 0.08f, 6.0f * t + (f32) i, 0.5f, 14.0f * t, alpha, 0);
        }
    }
}

inline
void particle_skill_toxic_pods(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 16);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 place = vec3_cylindrical(
            2.4f * (f32) i,
            spell->radius * sqrtf(((f32) i + 0.4f) / (f32) count),
            0.0f
        );
        const f32 start = 0.4f * particle_random(h, 1);
        const f32 end = state->life * (0.5f + 0.28f * particle_random(h, 2));
        const f32 age = cast->age - end;
        if (age < 0.0f) {
            // A pod swells until it bursts, its roots lie around it
            const f32 grow = particle_spell_ease(particle_spell_ramp(cast->age, start, end));
            const f32 size = state->size_start * grow * (1.0f + 0.07f * particle_wave(
                spell->time,
                1.0f + 3.0f * grow,
                particle_random(h, 3)
            ));
            particle_spell_pen(spell, 1.0f, 0.7f);
            spell->pen_flags = PARTICLE_FLAG_LIT;
            particle_spell_put(spell, { place.x, 0.8f * size, place.z }, size, 1.0f, PARTICLE_FLAG_SOLID);
            particle_spell_pen(spell, 0.2f, 0.9f);
            particle_spell_glow(spell, { place.x, 1.0f * size, place.z }, 0.75f * size, 0.75f * grow);
            particle_spell_pen_lit(spell, 0x3C4820);
            for (int32 k = 0; k < 4; ++k) {
                const v3_f32 root = vec3_cylindrical(
                    ((f32) k + particle_random(h, 4)) * 0.25f * OMS_TWO_PI_F32,
                    2.2f * size,
                    0.0f
                );
                particle_spell_segment(
                    spell,
                    { place.x, 0.6f * size, place.z },
                    { place.x + root.x, 0.02f, place.z + root.z },
                    0.3f * size,
                    1.0f,
                    PARTICLE_SPRITE_SPIKE
                );
            }
        } else {
            for (int32 k = 0; k < 5; ++k) {
                const uint32 cloud = particle_spell_hash(h, k);
                const f32 t = particle_spell_ramp(age, 0.0f, 1.3f);
                const v3_f32 side = vec3_cylindrical(
                    particle_random(cloud, 1) * OMS_TWO_PI_F32,
                    0.7f * particle_spell_ease(t),
                    0.3f + 0.4f * t
                );
                particle_spell_pen(spell, 0.7f, 0.6f);
                spell->pen_flags = PARTICLE_FLAG_LIT;
                particle_spell_put(
                    spell,
                    { place.x + side.x, side.y, place.z + side.z },
                    0.3f + 0.35f * t,
                    0.6f * (1.0f - t) * particle_skill_fade(cast, 0.9f)
                );
            }
            particle_spell_sparks(spell, { place.x, 0.2f, place.z }, h, 9, 3.2f, age, 0.7f);
            particle_skill_ring(spell, place, 0.8f, age, 0.4f);
        }
    }
    particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, 0.8f * particle_spell_bell(cast->t, 0.3f, 0.15f));
}

inline
void particle_skill_seed(ParticleSpell* const spell, const ParticleSpellPart* const cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 end = 0.6f * state->life;
    const f32 age = cast->age - end;
    const v3_f32 center = { 0.0f, particle_skill_chest(spell), 0.0f };
    if (age < 0.0f) {
        // A dark seed grows in the chest, veins creep over the body
        const f32 grow = cast->age / end;
        particle_spell_pen(spell, 0.9f);
        particle_spell_glow(
            spell,
            center,
            (0.35f + 0.55f * grow) * (1.0f + 0.08f * particle_wave(spell->time, 1.5f + 3.0f * grow, 0.0f)),
            0.8f
        );
        particle_spell_pen_lit(spell, 0x140818, 0.6f);
        particle_spell_put(spell, { 0.0f, center.y, 0.24f }, 0.1f + 0.24f * grow, 1.0f, PARTICLE_FLAG_SOLID);
        particle_spell_put(spell, { 0.0f, center.y, -0.24f }, 0.1f + 0.24f * grow, 1.0f, PARTICLE_FLAG_SOLID);
        for (int32 i = 0; i < 8; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const v3_f32 to = particle_spell_body(h, state->height);
            particle_spell_bolt(spell, center, { 1.3f * to.x, to.y, 1.6f * to.z }, h, 0.012f, 0.7f * grow);
        }
        ParticleSpellPart part;
        for (int32 i = 0; particle_spell_stream(spell, 1, 40.0f, 0.8f, i, &part); ++i) {
            const v3_f32 way = particle_random_direction(part.hash, -1.0f);
            particle_spell_pen(spell, 1.0f - part.t, 1.1f);
            particle_spell_glow(
                spell,
                vec3_fma(center, way, 1.0f * (1.0f - part.t)),
                0.07f,
                particle_spell_bell(part.t, 0.2f, 0.1f)
            );
        }
        particle_spell_leave(spell, 0.0f);
        particle_spell_light(spell, center, 0.4f + 0.7f * grow);
        return;
    }

    // Smaller seeds fly to the neighbors
    const f32 fade = 1.0f - particle_spell_ramp(age, 0.45f, state->life - end);
    const int32 count = oms_clamp(particle_spell_amount(spell), 1, 16);
    const f32 t = particle_spell_ramp(age, 0.0f, 0.5f);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const v3_f32 to = vec3_cylindrical((f32) i / (f32) count * OMS_TWO_PI_F32, spell->radius, 0.2f);
        for (int32 k = 0; k < 7; ++k) {
            const f32 u = t - 0.05f * (f32) k;
            if (u < 0.0f || t >= 1.0f) {
                break;
            }
            v3_f32 position = vec3_lerp(center, to, u);
            position.y += 2.2f * u * (1.0f - u);
            particle_spell_pen(spell, (f32) k / 6.0f, 1.2f);
            particle_spell_glow(spell, position, state->size_start * (1.0f - 0.12f * (f32) k), 1.0f - 0.13f * (f32) k);
        }
        particle_skill_ring(spell, { to.x, 0.0f, to.z }, 0.7f, age - 0.5f, 0.4f);
        particle_spell_sparks(spell, to, h, 7, 2.6f, age - 0.5f, 0.6f);
    }
    particle_spell_blast(spell, center, cast->hash, 30, 0.35f, 0.9f, age, state->life - end);
    particle_skill_flash(spell, center, 1.8f, age, 0.3f);
    particle_spell_light(spell, center, 1.5f * fade);
}

#endif
