/**
 * Shapes in front of the figure: beam, cone, wall, line, fan
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_BEAM_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_BEAM_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterFlag.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleFlag.h"
#include "../ParticleKind.h"
#include "../ParticleSprite.h"
#include "../ParticleVariantTypes.h"
#include "../skill/ParticleElement.h"
#include "../skill/ParticleSkillDraw.h"
#include "../skill/ParticleSkillLook.h"
#include "../skill/ParticleSkillPlace.h"
#include "../skill/ParticleSkillUtils.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellParts.h"
#include "../spell/ParticleSpellProjectile.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleShapeCast.h"
#include "ParticleShapeLane.h"
#include "ParticleShapePart.h"
#include "ParticleShapeProjectile.h"
#include "ParticleShapeSpawn.h"
#include "ParticleShapeUtils.h"

inline
void particle_shape_beam(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    f32 distance,
    int32 element
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 start = 0.35f;
    const f32 age = cast->age - start;
    const f32 duration = oms_max(state->life - start - 0.4f, 0.2f);
    particle_shape_charge(spell, cast->age, start);
    if (age < 0.0f) {
        return;
    }

    // The whole beam is scaled, a thick one starts in front of the figure + doesn't touch the ground
    const f32 scale = spell->size;
    const f32 growth = particle_shape_growth(spell);
    const f32 axis = oms_max(PARTICLE_SKILL_CHEST, 1.3f * state->size_start + 0.1f);
    const f32 length = (distance - growth) * particle_spell_ramp(age, 0.0f, 0.18f);

    // End of the beam at the figure, a reversed one grows out of the target
    const bool is_reversed = particle_skill_is_reversed(state);
    const f32 near_end = 0.3f + growth + (is_reversed ? distance - growth - length : 0.0f);
    int32 variant;
    switch (element) {
        case PARTICLE_ELEMENT_FIRE: variant = PARTICLE_BEAM_FIRE; break;
        case PARTICLE_ELEMENT_ICE: variant = PARTICLE_BEAM_FROST; break;
        case PARTICLE_ELEMENT_LIGHTNING: variant = PARTICLE_BEAM_LIGHTNING; break;
        case PARTICLE_ELEMENT_SHADOW: variant = PARTICLE_BEAM_SHADOW; break;
        case PARTICLE_ELEMENT_BLOOD: variant = PARTICLE_BEAM_DRAIN; break;
        default: variant = PARTICLE_BEAM_MAGIC; break;
    }

    const bool is_matter = particle_element_is_matter(element)
        || element == PARTICLE_ELEMENT_WIND
        || element == PARTICLE_ELEMENT_NATURE;
    if (!is_matter && age < duration) {
        ParticleShapePart part;
        ParticleEmitterState* const beam = particle_shape_part_init(spell, &part, PARTICLE_BEAM, variant, cast->hash);
        const f32 end = 1.0f - particle_spell_ramp(age, duration - 0.2f, duration);
        beam->height = oms_max(length, 0.1f) / scale;
        beam->size_start = state->size_start / scale * end;
        beam->rate *= oms_clamp(scale, 1.0f, 4.0f);

        // The particles of the drain already flow back to its emitter
        const bool is_turned = is_reversed && variant != PARTICLE_BEAM_DRAIN;
        particle_shape_part_start(
            spell,
            &part,
            { 0.0f, axis - PARTICLE_SKILL_CHEST * scale, near_end + (is_turned ? length : 0.0f) },
            quat_axis_angle({ 0.0f, 1.0f, 0.0f }, is_turned ? OMS_PI_F32 : 0.0f),
            scale,
            age
        );
        part.spell.size = scale;
        particle_spell_beam(&part.spell);
        particle_shape_element_end(spell, &part.spell);

        // A thick beam has round ends + a soft border
        if (scale >= PARTICLE_SHAPE_ORB_SIZE && variant != PARTICLE_BEAM_LIGHTNING) {
            const v3_f32 first = { 0.0f, axis, near_end };
            const v3_f32 last = { 0.0f, axis, near_end + length };
            const f32 thick = state->size_start * end;
            particle_spell_pen(spell, 0.7f, 1.1f);
            particle_spell_segment(spell, first, last, 2.6f * thick, 0.8f);
            particle_spell_pen(spell, 0.2f, 1.2f);
            particle_spell_segment(spell, first, last, 1.7f * thick, 1.0f);
            for (int32 i = 0; i < 2; ++i) {
                particle_spell_pen(spell, 1.0f);
                particle_spell_glow(spell, i ? last : first, 2.4f * thick, 0.7f);
                particle_spell_pen(spell, 0.2f, 1.2f);
                particle_spell_put(spell, i ? last : first, (i ? 1.0f : 0.8f) * thick, 1.0f, PARTICLE_FLAG_SOLID);
            }
        }

        // Pieces of the element wind around a thick beam, they also show the direction of a thin reversed one
        const int32 pieces = scale >= PARTICLE_SHAPE_ORB_SIZE || is_reversed ? PARTICLE_SHAPE_ORB_PIECES : 0;
        const f32 piece_size = oms_max(0.3f * state->size_start, is_reversed ? 0.07f : 0.0f);
        for (int32 i = 0; i < pieces; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i + 1000);
            const f64 rounds = (f64) age * (f64) particle_spell_random(h, 1, 1.2f, 1.8f) + (f64) particle_random(h, 2);
            const f32 t = (f32) (rounds - floor(rounds));
            const v3_f32 side = vec3_cylindrical(
                OMS_TWO_PI_F32 * (particle_random(h, 3) + 0.8f * t),
                1.15f * state->size_start,
                0.0f
            );
            particle_shape_piece(
                spell,
                element,
                { side.x, axis + side.z, near_end + length * (is_reversed ? 1.0f - t : t) },
                { 0.0f, 0.0f, is_reversed ? -1.0f : 1.0f },
                piece_size * particle_spell_random(h, 4, 0.6f, 1.2f),
                h,
                2.0f * age,
                particle_spell_bell(t, 0.1f, 0.3f) * end
            );
        }
    }

    // Matter can't be a ray, it is a dense stream of pieces
    const bool has_drops = element == PARTICLE_ELEMENT_POISON || element == PARTICLE_ELEMENT_WATER;
    if (is_matter || has_drops) {
        // A thick stream has more + larger pieces
        const f32 flight = distance / 16.0f;
        const int32 count = (int32) (duration * (is_matter ? 30.0f : 24.0f) * oms_clamp(
            scale * sqrtf(scale),
            1.0f,
            12.0f
        ));
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const f32 own = age - duration * (f32) i / (f32) count;
            if (own < 0.0f || own >= flight) {
                continue;
            }

            const f32 t = own / flight;
            const v3_f32 side = vec3_cylindrical(
                OMS_TWO_PI_F32 * particle_random(h, 1),
                0.14f * scale * particle_random(h, 2),
                0.0f
            );
            particle_shape_piece(
                spell,
                element,
                { side.x, axis + side.z, 0.4f + growth + (distance - growth) * (is_reversed ? 1.0f - t : t) },
                { 0.0f, 0.0f, is_reversed ? -1.0f : 1.0f },
                1.1f * state->size_start / sqrtf(scale),
                h,
                2.0f * own,
                particle_spell_ramp(t, 0.0f, 0.1f)
            );
        }
    }

    // Stream of hits at the target, only the first one has the effects of the settings
    if (age >= 0.2f) {
        particle_shape_hit_add(
            spell,
            0,
            { 0.0f, axis, distance },
            0.0f,
            { 0.0f, 0.0f, is_reversed ? -1.0f : 1.0f },
            start + 0.2f,
            cast->hash
        );
    }
    const int32 hits = (int32) (duration * 7.0f);
    for (int32 i = 0; i < hits; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 200);
        const f32 own = age - 0.2f - duration * (f32) i / (f32) hits;
        if (own >= 0.0f && own < 0.7f) {
            particle_spell_sparks(spell, { 0.0f, axis, distance + 0.3f }, h, 5, 3.0f * sqrtf(scale), own, 0.5f);
        }
    }
    if (particle_skill_is_spawnable(state->variant)) {
        particle_shape_spawn(
            spell,
            { 0.0f, 0.0f, distance + 0.3f },
            state->spread,
            cast->hash,
            age - 0.2f,
            state->life - start - 0.2f,
            0.5f
        );
    }
}

inline
void particle_shape_cone(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    f32 distance,
    int32 element
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const bool is_forward = PARTICLE_SKILL_LOOKS[state->variant].place == PARTICLE_SKILL_PLACE_FORWARD;
    const f32 flight = 0.65f;
    const f32 duration = oms_max(state->life - flight - 0.2f, 0.2f);

    // Tangent of half of the angle of the cone
    const f32 width = 0.5f;
    const bool is_reversed = particle_skill_is_reversed(state);
    const bool is_matter = particle_element_is_matter(element);
    const int32 count = is_matter ? 90 : 260;
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 age = cast->age - PARTICLE_SHAPE_CAST_TIME
            - duration * ((f32) i + particle_random(h, 1)) / (f32) count;
        if (age < 0.0f || age >= flight) {
            continue;
        }

        const f32 t = age / flight;
        // The reversed ones are pulled into the hands of the figure
        const f32 place = is_reversed ? 1.0f - t : t;
        const f32 way = distance * (1.0f - (1.0f - place) * sqrtf(1.0f - place));
        const v3_f32 side = vec3_cylindrical(
            OMS_TWO_PI_F32 * particle_random(h, 2),
            width * sqrtf(particle_random(h, 3)),
            0.0f
        );
        const f32 length = 1.0f / sqrtf(side.x * side.x + 0.16f * side.z * side.z + 1.0f);
        const v3_f32 direction = { side.x * length, 0.4f * side.z * length, length };
        const v3_f32 position = {
            direction.x * way, oms_max(PARTICLE_SKILL_CHEST + direction.y * way, 0.1f), 0.35f + direction.z * way
        };
        const f32 alpha = particle_spell_bell(t, 0.08f, 0.45f);
        if (!is_matter && i % 3 == 0) {
            // Mist between the pieces
            particle_spell_pen(spell, 0.5f + 0.5f * place, 0.8f);
            particle_spell_glow(spell, position, 0.1f + 0.5f * place, 0.5f * alpha);
        } else {
            particle_shape_piece(
                spell,
                element,
                position,
                is_reversed ? v3_f32{ -direction.x, -direction.y, -direction.z } : direction,
                state->size_start * (is_matter ? 1.0f : 0.5f + 0.9f * place) * particle_spell_random(h, 4, 0.6f, 1.2f),
                h,
                1.5f * age,
                alpha
            );
        }
    }

    const f32 active = particle_spell_ramp(cast->age, PARTICLE_SHAPE_CAST_TIME, 0.4f)
        * (1.0f - particle_spell_ramp(cast->age, duration, state->life));
    if (element == PARTICLE_ELEMENT_LIGHTNING && active > 0.0f) {
        const uint32 frame = (uint32) (cast->age * 7.0f);
        for (int32 i = 0; i < 6; ++i) {
            const uint32 h = particle_spell_hash(cast->hash + 31U * frame, i);
            const v3_f32 end = vec3_cylindrical(
                width * 1.8f * (((f32) i + particle_random(h, 1)) / 6.0f - 0.5f),
                distance * particle_spell_random(h, 2, 0.6f, 1.0f),
                0.0f
            );
            particle_spell_bolt(
                spell,
                { 0.0f, PARTICLE_SKILL_CHEST, 0.35f },
                { end.x, particle_spell_random(h, 3, 0.1f, 1.8f), end.z },
                h,
                0.035f,
                active
            );
        }
    }

    // Outline of the hit area
    if (!is_forward || is_matter) {
        particle_spell_pen(spell, 0.7f, 0.6f);
        particle_spell_ground(
            spell,
            { 0.0f, PARTICLE_SPELL_GROUND, 0.0f },
            distance,
            0.0f,
            0.0f,
            0.35f * active,
            PARTICLE_SPRITE_WARNING_CONE
        );
    }
    if (!is_matter) {
        particle_spell_light(spell, { 0.0f, PARTICLE_SKILL_CHEST, 0.3f * distance }, active);
        particle_spell_light(spell, { 0.0f, PARTICLE_SKILL_CHEST, 0.75f * distance }, active);
    }

    // What the figure hits in the cone
    for (int32 i = 0; i < 3 && particle_skill_is_spawnable(state->variant); ++i) {
        const v3_f32 place = vec3_cylindrical(0.3f * (f32) (i - 1), distance * (i == 1 ? 0.95f : 0.7f), 0.0f);
        const f32 start = 0.5f + 0.15f * (f32) i;
        particle_shape_spawn(
            spell,
            place,
            state->spread,
            particle_spell_hash(cast->hash, i + 70),
            cast->age - start,
            state->life - start,
            0.4f
        );
    }
}

inline
void particle_shape_wall(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    f32 distance,
    int32 element
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;

    // Lightning jumps between two posts, a single one would be dark
    const int32 count = oms_max(particle_shape_parts(state), element == PARTICLE_ELEMENT_LIGHTNING ? 2 : 1);
    const f32 half = state->spread;
    const f32 step = 2.0f * half / (f32) count;
    const f32 fade = particle_skill_fade(cast, 0.85f);
    const int32 spikes = particle_shape_spikes(element);
    const bool is_solid = spikes >= 0 || element == PARTICLE_ELEMENT_BLADES || element == PARTICLE_ELEMENT_ARROWS;
    v3_f32 previous = {};
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        const f32 x = -half + ((f32) i + 0.5f) * step;

        // It grows from the middle to both sides
        const f32 up = anim_ease_out_quad(particle_spell_ramp(
            cast->age,
            0.5f * fabsf(x) / half,
            0.5f * fabsf(x) / half + 0.3f
        ));
        const f32 top = state->height * up;
        if (up <= 0.0f) {
            previous = { x, 0.0f, distance };
            continue;
        }

        if (is_solid) {
            // Two rows behind each other without gaps
            for (int32 row = 0; row < 2; ++row) {
                const uint32 hr = particle_spell_hash(h, row);
                const f32 height = top * particle_spell_random(hr, 1, 0.75f, 1.1f) * (row ? 0.8f : 1.0f)
                    * (1.0f - particle_spell_ramp(cast->t, 0.88f, 1.0f));
                const v3_f32 foot = {
                    x + (row ? 0.5f * step : 0.0f) + particle_spell_random(hr, 2, -0.1f, 0.1f),
                    -0.05f,
                    distance + 0.28f * (f32) (1 - 2 * row)
                };
                const v3_f32 tip = {
                    foot.x + particle_spell_random(hr, 3, -0.2f, 0.2f),
                    height,
                    foot.z + particle_spell_random(hr, 4, -0.15f, 0.15f)
                };
                f32 width = 0.75f * step;
                ParticleSprite sprite = PARTICLE_SPRITE_SPIKE;
                particle_spell_pen(spell, particle_random(hr, 5), 0.7f);
                spell->pen_flags = PARTICLE_FLAG_LIT;
                if (element == PARTICLE_ELEMENT_ICE || element == PARTICLE_ELEMENT_ARCANE) {
                    particle_spell_pen(spell, 0.3f + 0.4f * particle_random(hr, 5), 0.45f);
                    spell->pen_flags = 0;
                } else if (element == PARTICLE_ELEMENT_NATURE) {
                    width *= 0.45f;
                } else if (element == PARTICLE_ELEMENT_BONE) {
                    width *= 0.6f;
                    sprite = PARTICLE_SPRITE_BONE;
                } else if (element == PARTICLE_ELEMENT_BLADES) {
                    particle_spell_pen(spell, 0.3f, 0.5f);
                    particle_spell_arc(spell, tip, vec3_direction(foot, tip), 0.3f * height, fade);

                    continue;
                } else if (element == PARTICLE_ELEMENT_ARROWS) {
                    particle_spell_pen_lit(spell, 0xB89868);
                    width *= 0.5f;
                }
                particle_spell_segment(spell, foot, tip, width, fade, sprite);
            }
            if (element == PARTICLE_ELEMENT_NATURE && i) {
                // Tendrils between the thorns
                v3_f32 points[5];
                for (int32 k = 0; k < 5; ++k) {
                    const f32 t = (f32) k / 4.0f;
                    points[k] = { x - step * (1.0f - t), top * (0.45f + 0.3f * particle_wave(
                        0.0,
                        1.0f,
                        0.25f * (f32) i + 0.25f * t
                    )), distance + 0.2f * sinf(6.0f * t) };
                }
                particle_spell_pen(spell, 1.0f, 0.7f);
                spell->pen_flags = PARTICLE_FLAG_LIT;
                particle_spell_rope(spell, points, 5, 0.09f, 0.07f, fade);
            }
        } else if (element == PARTICLE_ELEMENT_LIGHTNING) {
            // Posts of light, the lightning jumps between them
            const v3_f32 post = { x, 0.0f, distance };
            particle_spell_pen(spell, 0.5f, 1.1f);
            particle_spell_segment(spell, post, { x, top, distance }, 0.12f, 0.8f * fade, PARTICLE_SPRITE_PILLAR);
            for (int32 k = 0; i && k < 3; ++k) {
                const f32 y = (0.2f + 0.3f * (f32) k) * top;
                particle_spell_bolt(
                    spell,
                    { previous.x, y, distance },
                    { x, y, distance },
                    h + (uint32) k,
                    0.025f,
                    fade
                );
            }
        } else {
            // Curtain with pieces that rise
            particle_spell_pen(spell, 1.0f, 0.8f);
            particle_spell_segment(
                spell,
                { x, 0.0f, distance },
                { x, 1.1f * top, distance },
                1.1f * step,
                0.45f * fade,
                PARTICLE_SPRITE_PILLAR
            );
            particle_spell_pen(spell, 0.2f, 1.1f);
            particle_spell_segment(
                spell,
                { x, 0.0f, distance },
                { x, 0.55f * top, distance },
                0.5f * step,
                0.5f * fade,
                PARTICLE_SPRITE_PILLAR
            );
            CONSTEXPR int32 PIECES = 14;
            for (int32 k = 0; k < PIECES; ++k) {
                const uint32 hk = particle_spell_hash(h, k + 9);
                const f64 rounds = (f64) cast->age * (f64) particle_spell_random(hk, 1, 0.6f, 1.1f)
                    + (f64) particle_random(hk, 2);
                const f32 t = (f32) (rounds - floor(rounds));
                const v3_f32 position = {
                    x + step * particle_spell_random(hk, 3, -0.6f, 0.6f),
                    0.1f + top * t,
                    distance + particle_spell_random(hk, 4, -0.25f, 0.25f)
                };
                particle_shape_piece(
                    spell,
                    element,
                    position,
                    { 0.0f, 1.0f, 0.0f },
                    state->size_start * (1.3f - 0.8f * t) * particle_spell_random(hk, 5, 0.7f, 1.2f),
                    hk,
                    0.5f * cast->age,
                    particle_spell_bell(t, 0.12f, 0.4f) * fade
                );
            }
        }
        previous = { x, 0.0f, distance };
    }

    for (int32 i = 0; i < 3 && !particle_element_is_matter(element); ++i) {
        particle_spell_light(
            spell,
            { 0.7f * half * (f32) (i - 1), 0.5f * state->height, distance },
            fade * particle_spell_ramp(cast->age, 0.0f, 0.4f)
        );
    }

    // The skill happens along the wall
    CONSTEXPR int32 COPIES = 4;
    for (int32 i = 0; i < COPIES && particle_skill_is_spawnable(state->variant); ++i) {
        const f32 place = ((f32) i + 0.5f) / (f32) COPIES * 2.0f - 1.0f;
        const f32 start = 0.4f + 0.2f * fabsf(place);
        particle_shape_spawn(
            spell,
            { half * place, 0.0f, distance - 0.6f },
            half / (f32) COPIES,
            particle_spell_hash(cast->hash, i + 90),
            cast->age - start,
            state->life - start,
            0.4f
        );
    }
}

inline
void particle_shape_line(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    f32 distance,
    int32 element
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_shape_parts(state);

    // Runs to the target or from the target to the figure, a thicker line is also higher
    const bool is_reversed = particle_skill_is_reversed(state);
    const f32 run = PARTICLE_SHAPE_LINE_TIME / particle_skill_speed(state);
    const f32 wide = spell->size;
    const f32 tall = sqrtf(wide);
    const f32 fade = particle_skill_fade(cast, 0.75f);
    const f32 front = distance * particle_spell_ramp(cast->age, 0.1f, 0.1f + run);
    particle_spell_pen(spell, 0.6f, (state->flags & PARTICLE_EMITTER_FLAG_GLOW) ? 1.1f : 0.4f);
    particle_spell_segment(
        spell,
        { 0.0f, PARTICLE_SPELL_GROUND, is_reversed ? oms_max(distance - front, 0.4f) : 0.4f },
        { 0.0f, PARTICLE_SPELL_GROUND, is_reversed ? distance + 0.1f : oms_max(front, 0.5f) },
        0.2f * wide,
        0.7f * fade,
        PARTICLE_SPRITE_STRIP
    );
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        const f32 place = ((f32) i + 1.0f) / (f32) (count + 1);
        const f32 start = 0.1f + run * (is_reversed ? 1.0f - place : place);
        particle_shape_eruption(
            spell,
            element,
            { wide * particle_spell_random(h, 1, -0.2f, 0.2f), 0.0f, distance * place },
            0.42f * wide,
            state->height * tall * (0.5f + 0.5f * place),
            element == PARTICLE_ELEMENT_BLADES ? 3 : 8,
            h,
            cast->age - start,
            oms_min(state->life - start, 1.8f)
        );
        if (particle_skill_is_spawnable(state->variant) && i % 3 == 1) {
            particle_shape_spawn(
                spell,
                { 0.0f, 0.0f, distance * place },
                0.55f * state->spread,
                h,
                cast->age - start,
                state->life - start,
                0.4f
            );
        }
    }

    const f32 end = 0.1f + (is_reversed ? 0.0f : run);
    if (cast->age >= end) {
        particle_shape_hit_add(
            spell,
            0,
            { 0.0f, 0.3f, distance },
            0.0f,
            { 0.0f, 0.0f, is_reversed ? -1.0f : 1.0f },
            end,
            cast->hash
        );
    }
    if (PARTICLE_SKILL_LOOKS[state->variant].place == PARTICLE_SKILL_PLACE_FORWARD) {
        particle_shape_forward(spell, 0.0f, distance, 0.0f, cast->hash, cast->age, state->life, 0.8f);
    }
    particle_shape_spawn(
        spell,
        { 0.0f, 0.0f, distance },
        state->spread,
        cast->hash,
        cast->age - end,
        state->life - end,
        0.8f
    );
}

inline
void particle_shape_fan(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_shape_parts(state);

    // Every second one is the own effect of the skill if it can fly or run away from the figure, it only knows straight ways
    const bool is_forward = PARTICLE_SKILL_LOOKS[state->variant].place == PARTICLE_SKILL_PLACE_FORWARD
        && !particle_skill_has_way(state);
    const f32 growth = particle_shape_growth(spell);
    particle_shape_charge(spell, cast->age, PARTICLE_SHAPE_CAST_TIME);
    for (int32 i = 0; i < count; ++i) {
        ParticleShapeLane lane = {};
        lane.index = i;
        lane.count = count;
        lane.hash = particle_spell_hash(cast->hash, i + 60);
        lane.start = PARTICLE_SHAPE_CAST_TIME;
        lane.loose = 0.7f;
        lane.copy = 0.35f;
        const f32 yaw = count > 1 ? PARTICLE_SHAPE_FAN_ANGLE * ((f32) i / (f32) (count - 1) - 0.5f) : 0.0f;
        lane.from = vec3_cylindrical(yaw, 0.4f + growth, oms_max(PARTICLE_SKILL_CHEST, state->size_start + 0.15f));
        lane.to = vec3_cylindrical(yaw, distance, oms_max(0.7f, 0.8f * state->size_start));
        if (is_forward && (i & 1)) {
            particle_shape_forward_lane(spell, cast, &lane, yaw, 0.0f, 0.5f);
            continue;
        }

        particle_shape_lane_add(spell, cast, &lane);
    }
}

#endif
