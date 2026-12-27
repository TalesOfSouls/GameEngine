/**
 * Changes the settings of a particle emitter: kind, type, element + shape set the settings that belong to them
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_EMITTER_STATE_UTILS_H
#define COMS_PARTICLE_EMITTER_STATE_UTILS_H

#include "../stdlib/Stdlib.h"
#include "shape/ParticleShapeLook.h"
#include "shape/ParticleSkillShape.h"
#include "skill/ParticleAffinity.h"
#include "skill/ParticleAffinityLook.h"
#include "skill/ParticleSkill.h"
#include "skill/ParticleSkillLook.h"
#include "skill/ParticleSkillPlace.h"
#include "skill/ParticleSkillUtils.h"
#include "ParticleConfig.h"
#include "ParticleEmitterDefaults.h"
#include "ParticleEmitterFlag.h"
#include "ParticleEmitterState.h"
#include "ParticleKind.h"
#include "ParticleVariantLook.h"
#include "ParticleVariantTypes.h"

/**
 * Changes the kind of the particles, the look + movement start with the default settings of the new kind
 *
 * @param ParticleEmitterState* state   Settings
 * @param int32                 kind    ParticleKind
 *
 * @return void
 */
inline
void particle_emitter_state_kind_set(ParticleEmitterState* const state, int32 kind) NO_EXCEPT
{
    if (kind < 0 || kind >= PARTICLE_COUNT) {
        return;
    }

    const byte on = state->flags & PARTICLE_EMITTER_FLAG_ON;
    *state = PARTICLE_DEFAULTS[kind];
    state->flags &= ~PARTICLE_EMITTER_FLAG_ON;
    state->flags |= on;
}

/**
 * Does a spell happen at a target in front of the figure that uses it?
 *
 * @param int32 kind    ParticleKind
 * @param int32 variant Type
 *
 * @return bool
 */
inline
bool particle_spell_is_target(int32 kind, int32 variant) NO_EXCEPT
{
    if (kind == PARTICLE_SKILL) {
        return variant >= 0
            && variant < PARTICLE_SKILL_COUNT
            && PARTICLE_SKILL_LOOKS[variant].place == PARTICLE_SKILL_PLACE_TARGET;
    }

    return (PARTICLE_TARGET_BITS >> kind) & 1U;
}

/**
 * Radius of the scenery a spell lights up
 *
 * @param int32 kind        ParticleKind
 * @param int32 variant     Type
 * @param int32 affinity    ParticleAffinity, only for PARTICLE_SKILL
 *
 * @return f32 0 = it only has the lights of its parts [world units]
 */
inline
f32 particle_spell_light_reach(int32 kind, int32 variant, int32 affinity = PARTICLE_AFFINITY_OWN) NO_EXCEPT
{
    switch (kind) {
        case PARTICLE_SKILL: {
                const f32 reach = variant >= 0 && variant < PARTICLE_SKILL_COUNT
                    ? PARTICLE_SKILL_LOOKS[variant].light_reach
                    : 0.0f;
                if (!affinity || affinity >= PARTICLE_AFFINITY_COUNT) {
                    return reach;
                }

                return PARTICLE_AFFINITY_LOOKS[affinity].glow ? oms_max(reach, PARTICLE_AFFINITY_LIGHT_REACH) : 0.0f;
            }
        case PARTICLE_METEOR: return 26.0f;
        case PARTICLE_SMITE: return 24.0f;
        case PARTICLE_LEVEL_UP: return 16.0f;
        case PARTICLE_SUMMON: return 14.0f;
        case PARTICLE_BLACK_HOLE: return 14.0f;
        case PARTICLE_PROJECTILE: return 12.0f;
        case PARTICLE_SHOCKWAVE: return 12.0f;
        case PARTICLE_TELEPORT: return 10.0f;
        case PARTICLE_BEAM: return 10.0f;
        default: return 0.0f;
    }
}

/**
 * Changes the damage or magic of a skill or a ground warning, its colors start with the ones of the affinity
 *
 * @param ParticleEmitterState* state       Settings (PARTICLE_AFFINITY_BITS)
 * @param int32                 affinity    ParticleAffinity
 *
 * @return void
 */
inline
void particle_emitter_state_affinity_set(ParticleEmitterState* const state, int32 affinity) NO_EXCEPT
{
    if (affinity < 0 || affinity >= PARTICLE_AFFINITY_COUNT || state->variant >= PARTICLE_SKILL_COUNT) {
        return;
    }

    const ParticleAffinityLook* const look = &PARTICLE_AFFINITY_LOOKS[affinity];
    if (state->kind == PARTICLE_WARNING) {
        // It always glows, a player must also see it at night
        state->affinity = (byte) affinity;
        state->color_start = affinity ? look->color_start : PARTICLE_DEFAULTS[PARTICLE_WARNING].color_start;
        state->color_end = affinity ? look->color_end : PARTICLE_DEFAULTS[PARTICLE_WARNING].color_end;

        return;
    }

    const ParticleSkillLook* const skill = &PARTICLE_SKILL_LOOKS[state->variant];
    state->affinity = (byte) affinity;
    if (affinity ? look->glow : skill->glow) {
        state->flags |= PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING;
    } else {
        state->flags &= ~(PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING);
    }
    state->color_start = affinity ? look->color_start : skill->color_start;
    state->color_end = affinity ? look->color_end : skill->color_end;
}

/**
 * Changes the skill, all settings that are different start with the ones of the new skill
 *
 * @param ParticleEmitterState* state   Settings (PARTICLE_SKILL)
 * @param int32                 skill   ParticleSkill
 *
 * @return void
 */
inline
void particle_emitter_state_skill_set(ParticleEmitterState* const state, int32 skill) NO_EXCEPT
{
    if (skill < 0 || skill >= PARTICLE_SKILL_COUNT) {
        return;
    }

    const ParticleSkillLook* const look = &PARTICLE_SKILL_LOOKS[skill];
    state->variant = (byte) skill;
    particle_emitter_state_affinity_set(
        state,
        state->affinity < PARTICLE_AFFINITY_COUNT ? state->affinity : (int32) PARTICLE_AFFINITY_OWN
    );
    state->life = look->life;
    state->burst = look->burst;
    state->spread = look->spread;
    state->width = 2.0f * look->spread;
    state->depth = 2.0f * look->spread;
    state->height = look->height;
    state->rate = look->rate;
    state->size_start = look->size;
    state->size_end = look->size;
    if (!state->skill.shape || state->skill.shape >= PARTICLE_SHAPE_COUNT) {
        return;
    }

    const ParticleShapeLook* const shape = &PARTICLE_SHAPE_LOOKS[state->skill.shape];
    state->life = shape->life > 0.0f ? shape->life : look->life + PARTICLE_SHAPE_TARGET_DELAY;
    state->burst = state->life + PARTICLE_SHAPE_PAUSE;
    state->spread = shape->spread > 0.0f ? shape->spread : look->spread;
    state->width = 2.0f * state->spread;
    state->depth = 2.0f * state->spread;
    state->height = shape->height;
    state->size_start = shape->size;
    state->size_end = shape->size;
}

/**
 * Changes how a skill is delivered, the duration, sizes + parts start with the ones of the new shape, the modifiers remain
 *
 * @param ParticleEmitterState* state   Settings (PARTICLE_SKILL)
 * @param int32                 shape   ParticleSkillShape
 *
 * @return void
 */
inline
void particle_emitter_state_shape_set(ParticleEmitterState* const state, int32 shape) NO_EXCEPT
{
    if (shape < 0 || shape >= PARTICLE_SHAPE_COUNT) {
        return;
    }

    // The colors belong to the skill
    const uint32 color_start = state->color_start;
    const uint32 color_end = state->color_end;
    state->skill.shape = (byte) shape;
    state->skill.distance = 0.0f;
    state->skill.jump = 0.0f;
    state->skill.parts = 0;
    state->skill.generations = 0;
    particle_emitter_state_skill_set(state, state->variant);
    state->color_start = color_start;
    state->color_end = color_end;
}

/**
 * Prepares the settings of a spell: the duration is long enough for slow projectiles, the parts of the shapes have the size of the factor
 *
 * The own effects of the skills are scaled when they are drawn (particle_spell_skill)
 *
 * @param ParticleEmitterState* state Copy of the settings, it must not be prepared twice
 *
 * @return void
 */
inline
void particle_emitter_state_prepare(ParticleEmitterState* const state) NO_EXCEPT
{
    if (state->kind == PARTICLE_PROJECTILE) {
        const f32 flight = oms_min(state->height / oms_max(state->speed, 0.1f), PARTICLE_PROJECTILE_FLIGHT_MAX);
        const f32 longer = oms_max(flight - 0.7f * state->life, 0.0f);
        state->life += longer;
        state->burst += longer;

        return;
    }
    if (state->kind != PARTICLE_SKILL || state->skill.shape >= PARTICLE_SHAPE_COUNT) {
        return;
    }

    // A single cast (particle_skill_life) + everything that happens before + after it
    const f32 delay = particle_skill_delay(state)
        + (state->skill.shape ? particle_skill_way_delay(state) : 0.0f)
        + (particle_skill_is_shape(state, PARTICLE_SHAPE_LASTING_BITS) ? oms_clamp(
            state->skill.channel,
            0.0f,
            PARTICLE_SKILL_CHANNEL_MAX
        ) : 0.0f)
        + particle_skill_cast_time(state) + particle_skill_hit_time(state);
    state->life += delay;
    state->burst += delay;
    if (!state->skill.shape) {
        return;
    }

    const f32 size = particle_skill_scale(state);
    state->size_start *= size;
    state->size_end *= size;
    if (((PARTICLE_SHAPE_FLYING_BITS | PARTICLE_SHAPE_RUNNING_BITS | PARTICLE_SHAPE_BIT(PARTICLE_SHAPE_SKY_PROJECTILE)) >> state->skill.shape) & 1U) {
        state->spread = oms_max(state->spread, PARTICLE_SHAPE_HIT_SIZE * state->size_start);
    }
}

/**
 * Number of the current cast of repeated settings (PARTICLE_CAST_BITS)
 *
 * @param const ParticleEmitterState*   state   Prepared settings (particle_emitter_state_prepare)
 * @param f64                           time    Time [s]
 *
 * @return f64 Whole number
 */
FORCE_INLINE
f64 particle_cast_number(const ParticleEmitterState* const state, f64 time) NO_EXCEPT
{
    return floor(time / (f64) oms_max(state->burst, state->life));
}

/**
 * Changes the type of a kind with PARTICLE_VARIANT_LOOKS or the skill, the colors start with the ones of the new type
 *
 * @param ParticleEmitterState* state   Settings
 * @param int32                 variant Type, e.g. ParticleStatus
 *
 * @return void
 */
inline
void particle_emitter_state_variant_set(ParticleEmitterState* const state, int32 variant) NO_EXCEPT
{
    if (state->kind == PARTICLE_SKILL) {
        particle_emitter_state_skill_set(state, variant);

        return;
    }

    for (int32 i = 0; i < (int32) ARRAY_COUNT(PARTICLE_VARIANT_LOOKS); ++i) {
        const ParticleVariantLook* const look = &PARTICLE_VARIANT_LOOKS[i];
        if (look->kind == state->kind && look->variant == variant) {
            state->variant = (byte) variant;
            state->color_start = look->color_start;
            state->color_end = look->color_end;
            if (state->kind == PARTICLE_WARNING && state->affinity) {
                particle_emitter_state_affinity_set(state, state->affinity);
            }

            return;
        }
    }
}

/**
 * Changes the type of the falling leaves, their amount, look + movement start with the default settings of the new type
 *
 * @param ParticleEmitterState* state   Settings (PARTICLE_LEAVES)
 * @param int32                 leaf    ParticleLeaf
 *
 * @return void
 */
inline
void particle_emitter_state_leaf_set(ParticleEmitterState* const state, int32 leaf) NO_EXCEPT
{
    if (leaf < 0 || leaf >= PARTICLE_LEAF_COUNT) {
        return;
    }

    const ParticleLeafLook* const look = &PARTICLE_LEAF_LOOKS[leaf];
    state->leaf = (byte) leaf;
    state->rate = look->rate;
    state->size_start = look->size;
    state->size_end = look->size;
    state->color_start = look->color_start;
    state->color_end = look->color_end;
    state->speed = look->speed;
    state->turbulence = look->turbulence;
    state->blink = look->blink;
}

/**
 * Changes the animals of a flock, bats are smaller + beat their wings faster
 *
 * @param ParticleEmitterState* state   Settings (PARTICLE_FLOCK)
 * @param int32                 flock   ParticleFlock
 *
 * @return void
 */
inline
void particle_emitter_state_flock_set(ParticleEmitterState* const state, int32 flock) NO_EXCEPT
{
    if (flock < 0 || flock >= PARTICLE_FLOCK_COUNT) {
        return;
    }

    const bool is_bats = flock == PARTICLE_FLOCK_BATS;
    const ParticleEmitterState* const birds = &PARTICLE_DEFAULTS[PARTICLE_FLOCK];
    state->flock = (byte) flock;
    state->size_start = is_bats ? 0.2f : birds->size_start;
    state->size_end = state->size_start;
    state->color_start = is_bats ? 0x201A1C : birds->color_start;
    state->color_end = is_bats ? 0x3A2C2A : birds->color_end;
    state->blink = is_bats ? 6.0f : birds->blink;
}

/**
 * Changes the insects of a swarm, there are fewer but larger bees
 *
 * @param ParticleEmitterState* state   Settings (PARTICLE_SWARM)
 * @param int32                 swarm   ParticleSwarm
 *
 * @return void
 */
inline
void particle_emitter_state_swarm_set(ParticleEmitterState* const state, int32 swarm) NO_EXCEPT
{
    if (swarm < 0 || swarm >= PARTICLE_SWARM_COUNT) {
        return;
    }

    const bool is_bees = swarm == PARTICLE_SWARM_BEES;
    const ParticleEmitterState* const flies = &PARTICLE_DEFAULTS[PARTICLE_SWARM];
    state->swarm = (byte) swarm;
    state->rate = is_bees ? 14.0f : flies->rate;
    state->size_start = is_bees ? 0.045f : flies->size_start;
    state->size_end = state->size_start;
    state->color_start = is_bees ? 0xF0B020 : flies->color_start;
    state->color_end = is_bees ? 0xFFD050 : flies->color_end;
}

#endif
