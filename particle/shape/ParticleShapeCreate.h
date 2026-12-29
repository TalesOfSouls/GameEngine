/**
 * Shapes of the skills: every PARTICLE_SKILL can also be a projectile, a beam, a wall, ... (ParticleSkillShape)
 *
 * A shape is built with the element of the skill (particle_skill_element) and with small copies of the own effect of the skill,
 * both have the colors of the settings. Like all spells it is a function of the time since the cast, nothing is simulated.
 *
 * The emitter is always the figure that uses the skill: +y = up, +z = direction in which it looks, the target is in front of it at
 * the distance of the settings. spread = radius of the area or of one hit, height = height of the parts or of the fall.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_CREATE_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_CREATE_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../../math/matrix/Quaternion.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleEmitterStateUtils.h"
#include "../ParticleSprite.h"
#include "../skill/ParticleAffinity.h"
#include "../skill/ParticleAffinityLook.h"
#include "../skill/ParticleElement.h"
#include "../skill/ParticleSkill.h"
#include "../skill/ParticleSkillCreate.h"
#include "../skill/ParticleSkillElement.h"
#include "../skill/ParticleSkillFlag.h"
#include "../skill/ParticleSkillLook.h"
#include "../skill/ParticleSkillPlace.h"
#include "../skill/ParticleSkillUtils.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellAttack.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleShapeArea.h"
#include "ParticleShapeAura.h"
#include "ParticleShapeBeam.h"
#include "ParticleShapeCast.h"
#include "ParticleShapeGround.h"
#include "ParticleShapeHitAreas.h"
#include "ParticleShapeHitEffects.h"
#include "ParticleShapeJump.h"
#include "ParticleShapeLane.h"
#include "ParticleShapePart.h"
#include "ParticleShapeProjectile.h"
#include "ParticleShapeSpawn.h"
#include "ParticleShapeTrail.h"
#include "ParticleShapeUtils.h"
#include "ParticleSkillShape.h"

/**
 * Creates one cast of a skill with a shape + everything that happens at its hits
 *
 * @param ParticleSpell*            spell       Spell (PARTICLE_SKILL with ParticleSkillShape), life = duration without the time after the hits
 * @param const ParticleSpellPart*  cast        Current cast
 * @param int32                     direction   Direction of the cast (ParticleSkillMirror), the spell is already rotated
 *
 * @return void
 */
inline
void particle_shape_run(ParticleSpell* const spell, const ParticleSpellPart* const cast, int32 direction) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 distance = particle_shape_distance(state);
    const int32 element = particle_skill_element(state);

    ParticleShapeCast shape_cast;
    shape_cast.direction = direction;
    shape_cast.hit_count = 0;
    shape_cast.is_alternating = (state->skill.flags & PARTICLE_SKILL_FLAG_ALTERNATING) != 0;
    shape_cast.has_second = state->skill.second_affinity && state->skill.second_affinity < PARTICLE_AFFINITY_COUNT;
    if (shape_cast.has_second) {
        ParticleShapePart* const second = &shape_cast.second;
        second->emitter = *spell->emitter;
        second->emitter.state = *state;
        particle_emitter_state_affinity_set(&second->emitter.state, state->skill.second_affinity);
        second->spell = *spell;
        second->spell.emitter = &second->emitter;
        second->spell.state = &second->emitter.state;
        second->spell.shape_cast = &shape_cast;
        particle_spell_colors_set(&second->spell);
    }
    spell->shape_cast = &shape_cast;

    // The shape fades out at its end, the effects at the hits have their own duration
    const f32 fade = spell->fade;
    spell->fade *= 1.0f - particle_spell_ramp(cast->age, state->life - PARTICLE_SHAPE_FADE, state->life);

    // The areas only need the hits of the shape
    const bool has_hits = particle_skill_is_shape(state, PARTICLE_SHAPE_HIT_BITS);
    switch (spell->areas && !has_hits ? (int32) PARTICLE_SHAPE_OWN : (int32) state->skill.shape) {
        case PARTICLE_SHAPE_PROJECTILE:
        case PARTICLE_SHAPE_VOLLEY: particle_shape_projectiles(spell, cast, distance); break;
        case PARTICLE_SHAPE_SKY_PROJECTILE: particle_shape_sky_projectile(spell, cast, distance); break;
        case PARTICLE_SHAPE_BEAM: particle_shape_beam(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_CONE: particle_shape_cone(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_SKY_AREA: particle_shape_sky_area(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_GROUND_AREA: particle_shape_ground_area(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_WALL: particle_shape_wall(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_LINE: particle_shape_line(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_FAN: particle_shape_fan(spell, cast, distance); break;
        case PARTICLE_SHAPE_SHIELD: particle_shape_shield(spell, cast, element); break;
        case PARTICLE_SHAPE_RING_ATTACKS: particle_shape_ring_attacks(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_TARGET: particle_shape_target(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_SCATTER: particle_shape_scatter(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_GROUND_PROJECTILE:
        case PARTICLE_SHAPE_GROUND_VOLLEY: particle_shape_ground_projectiles(spell, cast, distance); break;
        case PARTICLE_SHAPE_GROUND_BEAM: particle_shape_ground_beam(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_GROUND_CONE: particle_shape_ground_cone(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_GROUND_FAN: particle_shape_ground_fan(spell, cast, distance); break;
        case PARTICLE_SHAPE_GROUND_RING: particle_shape_ground_ring(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_TRAIL: particle_shape_trail(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_NOVA: particle_shape_nova(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_CHAIN:
        case PARTICLE_SHAPE_MULTIPLIER: particle_shape_jumps(spell, cast, distance); break;
        default: break;
    }
    spell->fade = fade;

    if (spell->areas) {
        particle_shape_areas(spell, cast);
    } else if (shape_cast.hit_count && (particle_skill_hit_time(state) > 0.0f || shape_cast.has_second)) {
        particle_shape_hits_effects(spell, cast->age);
    }
    spell->shape_cast = NULL;
}

/**
 * The figure gathers its power before the skill starts
 *
 * @param ParticleSpell*    spell   Spell (PARTICLE_SKILL)
 * @param uint32            hash    Seed
 * @param f32               age     Time since the start [s]
 * @param f32               charge  Duration [s]
 *
 * @return void
 */
inline
void particle_shape_gather(ParticleSpell* const spell, uint32 hash, f32 age, f32 charge) NO_EXCEPT
{
    const int32 element = particle_skill_element(spell->state);
    const f32 t = age / charge;

    // The emitter of the own effect can be at the target, there the power comes out of the ground
    const bool is_target = !spell->state->skill.shape
        && PARTICLE_SKILL_LOOKS[spell->state->variant].place == PARTICLE_SKILL_PLACE_TARGET;
    const v3_f32 center = is_target ? v3_f32{ 0.0f, 0.5f, 0.0f } : v3_f32{ 0.0f, PARTICLE_SKILL_CHEST, 0.45f };
    const f32 size = (0.12f + 0.12f * age) * (1.0f + 0.12f * particle_wave(spell->time, 2.0f + 3.0f * t, 0.0f));
    particle_shape_circle(spell, {}, 0.8f + 0.25f * charge, age, 0.4f + 0.4f * t, PARTICLE_SPRITE_RUNES);
    particle_spell_pen(spell, 0.6f, 1.0f + 0.5f * t);
    particle_spell_glow(spell, center, 2.0f * size, 0.4f + 0.5f * t);
    particle_spell_pen(spell, 0.0f, 1.2f + 0.5f * t);
    particle_spell_sprite(spell, center, 1.8f * size, 2.0f * age, 0.6f + 0.4f * t, PARTICLE_SPRITE_STAR);

    // Pieces fly into the hands, more + faster until the end
    const int32 count = 14 + (int32) (22.0f * t);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 900);
        const f64 rounds = (f64) age * (f64) particle_spell_random(h, 1, 1.1f, 1.7f) + (f64) particle_random(h, 2);
        const f32 own = (f32) (rounds - floor(rounds));
        const v3_f32 side = particle_random_direction(h, -0.6f);
        const f32 distance = (0.9f + 0.4f * t) * (1.0f - own * own);
        const v3_f32 position = vec3_fma(center, side, distance);
        particle_shape_piece(
            spell,
            element,
            position,
            { -side.x, -side.y, -side.z },
            0.07f * (0.7f + 0.5f * t),
            h,
            age,
            particle_spell_bell(own, 0.3f, 0.15f)
        );
    }
    particle_spell_light(spell, center, 0.3f + 1.2f * t);
}

/**
 * Creates the particles + lights of a skill: charge, repetitions, channel + directions of its settings
 *
 * @param ParticleSpell* spell Spell (PARTICLE_SKILL) with prepared settings
 *
 * @return void
 */
inline
void particle_spell_skill_cast(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const bool has_shape = state->skill.shape && state->skill.shape < PARTICLE_SHAPE_COUNT;
    if (state->variant >= PARTICLE_SKILL_COUNT) {
        return;
    }

    if (state->skill.shape == PARTICLE_SHAPE_TRAIL && spell->emitter->track && spell->emitter->track->is_valid) {
        particle_shape_trail_track(spell, particle_skill_element(state));

        return;
    }
    if (state->skill.shape == PARTICLE_SHAPE_AURA) {
        particle_shape_aura(spell, particle_skill_element(state));

        return;
    }

    const int32 first = spell->count;
    const int32 directions = particle_skill_directions(state);
    const f32 cast_time = particle_skill_cast_time(state);
    ParticleSpellPart cast;
    if (!spell->areas && !has_shape && cast_time <= 0.0f && directions == 1) {
        particle_spell_skill_own(spell);

        return;
    }
    if (!particle_spell_cast(spell, &cast) && !spell->areas) {
        return;
    }

    const f32 charge = cast_time > 0.0f ? oms_clamp(state->skill.charge, 0.0f, PARTICLE_SKILL_CHARGE_MAX) : 0.0f;
    if (cast.age < charge && !spell->areas) {
        particle_shape_gather(spell, cast.hash, cast.age, charge);

        return;
    }

    const f32 life = particle_skill_life(state);
    const f32 hit_time = particle_skill_hit_time(state);
    const f32 interval = particle_skill_interval(state);
    const f32 delay = particle_skill_repeat_delay(state);
    const int32 waves = particle_skill_waves(state);
    const int32 repeats = cast_time > 0.0f ? oms_min((int32) state->skill.repeats, PARTICLE_SKILL_REPEATS_MAX) : 0;
    const f32 power = state->skill.repeat_power > 0.0f
        ? oms_clamp(state->skill.repeat_power, PARTICLE_SKILL_REPEAT_POWER_MIN, PARTICLE_SKILL_REPEAT_POWER_MAX) : 1.0f;

    // Many casts + their hits at the same time have fewer details, independent of the time
    const f32 overlap = 0.6f * life + (has_shape ? 0.8f * hit_time : 0.0f);
    const int32 active = directions * oms_min(waves, interval > 0.0f ? 1 + (int32) (overlap / interval) : 1)
        * oms_min(repeats + 1, 1 + (int32) (overlap / delay));
    const f32 detail = oms_clamp((f32) PARTICLE_SHAPE_CAST_DETAILS / (f32) active, 0.08f, 1.0f);

    f32 factor = 1.0f;
    for (int32 repeat = 0; repeat <= repeats; ++repeat, factor *= power) {
        for (int32 wave = 0; wave < waves; ++wave) {
            ParticleSpellPart part_cast;
            part_cast.age = cast.age - charge - (f32) repeat * delay - (f32) wave * interval;
            part_cast.t = part_cast.age / life;

            // The areas of the first + the last cast are always known, the pause until the next cast also has areas
            if (part_cast.age < 0.0f && (!spell->areas || repeat || wave)) {
                break;
            }
            if (part_cast.age >= life + (has_shape ? hit_time : 0.0f)
                && (!spell->areas || repeat < repeats || wave < waves - 1)
            ) {
                continue;
            }

            for (int32 direction = 0; direction < directions; ++direction) {
                const int32 number = (repeat * waves + wave) * PARTICLE_SKILL_DIRECTIONS_MAX + direction;
                part_cast.hash = number ? particle_spell_hash(cast.hash, number + 5000) : cast.hash;

                ParticleShapePart part;
                part.emitter = *spell->emitter;
                part.spell = *spell;
                part.spell.emitter = &part.emitter;
                part.spell.state = &part.emitter.state;
                part.spell.detail = spell->detail * detail;
                part.spell.fade = spell->fade;
                part.spell.rotation = quat_mul(
                    spell->rotation, quat_axis_angle({ 0.0f, 1.0f, 0.0f }, particle_skill_direction(state, direction))
                );

                ParticleEmitterState* const own = &part.emitter.state;
                own->life = life;
                own->burst = life;
                own->brightness *= oms_min(factor, 1.2f) * (1.0f + 0.12f * charge);
                own->light_brightness *= oms_min(factor, 1.2f) * (1.0f + 0.12f * charge);
                own->size_start *= factor;
                own->size_end *= factor;
                own->spread *= factor;
                if (factor != 1.0f) {
                    own->skill.size = (state->skill.size > 0.0f ? state->skill.size : 1.0f) * factor;
                    part.spell.size = particle_skill_scale(own);
                }
                if (spell->areas) {
                    // At the end of the cast all hits are known, also the ones that are still in the air
                    spell->areas->age = part_cast.age;
                    ParticleSpellPart whole = part_cast;
                    whole.t = 0.999f;
                    whole.age = whole.t * life;
                    const int32 area = spell->areas->count;
                    if (has_shape) {
                        particle_shape_run(&part.spell, &whole, direction);
                    } else {
                        particle_shape_areas(&part.spell, &whole);
                    }
                    particle_shape_areas_replace(&part.spell, area, part_cast.hash);
                } else if (has_shape) {
                    particle_shape_run(&part.spell, &part_cast, direction);
                } else {
                    // The own effect only knows the time since its start
                    part.emitter.seed = number ? part_cast.hash : spell->emitter->seed;
                    part.emitter.is_once = true;
                    part.emitter.track = NULL;
                    part.spell.time = (f64) part_cast.age;
                    own->rate = oms_max(own->rate * detail, 1.0f);
                    particle_spell_skill_own(&part.spell);
                }
                particle_shape_element_end(spell, &part.spell);
            }
        }
    }
    if (!has_shape) {
        return;
    }

    // The parts don't know the limit box of the settings
    if (state->limit_width <= 0.0f && state->limit_depth <= 0.0f && state->limit_height <= 0.0f) {
        return;
    }

    const quaternion back = { -spell->rotation.x, -spell->rotation.y, -spell->rotation.z, spell->rotation.w };
    const f32* const center = spell->emitter->position;
    int32 kept = first;
    for (int32 i = first; i < spell->count; ++i) {
        const f32* const position = spell->out[i].position;
        const v3_f32 local = quat_rotate_vec3(
            back,
            { position[0] - center[0], position[1] - center[1], position[2] - center[2] }
        );
        const f32 scale = spell->emitter->scale;
        if ((state->limit_width > 0.0f && fabsf(local.x) > 0.5f * state->limit_width * scale)
            || (state->limit_depth > 0.0f && fabsf(local.z) > 0.5f * state->limit_depth * scale)
            || (state->limit_height > 0.0f && local.y > state->limit_height * scale)
        ) {
            continue;
        }
        spell->out[kept++] = spell->out[i];
    }
    spell->count = kept;
}

/**
 * Hit of a ground warning with an element, the element breaks out of the entire area
 *
 * @param ParticleSpell* spell Spell (PARTICLE_WARNING)
 *
 * @return void
 */
inline
void particle_spell_warning_affinity(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (state->affinity >= PARTICLE_AFFINITY_COUNT || !particle_spell_cast(spell, &cast)) {
        return;
    }

    const f32 start = PARTICLE_SPELL_WARNING_FULL * state->life;
    if (cast.age < start) {
        return;
    }

    const int32 element = PARTICLE_AFFINITY_LOOKS[state->affinity].element;
    const f32 size = oms_clamp(0.13f * spell->radius, 0.2f, 0.6f);
    for (int32 i = 0; i < PARTICLE_SHAPE_WARNING_PLACES; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i + 300);
        particle_shape_eruption(
            spell, element, particle_spell_warning_place(spell, h), size, 3.0f * size,
            element == PARTICLE_ELEMENT_BLADES ? 2 : PARTICLE_SHAPE_ERUPTION_SMALL, h,
            cast.age - start - 0.1f * particle_random(h, 7), state->life - start - 0.1f
        );
    }
}

#endif
