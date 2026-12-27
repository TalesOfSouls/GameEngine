/**
 * Effects that happen once: splash of a figure in a liquid, pieces of a broken voxel, ...
 *
 * An effect is only the time, place + look of an emitter with one burst (ParticleEmitter::is_once). The list is copied to
 * the renderer with every frame, old effects are overwritten.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_EFFECTS_H
#define COMS_PARTICLE_EFFECTS_H

#include "../stdlib/Stdlib.h"
#include "../utils/RandomUtils.h"
#include "skill/ParticleAffinity.h"
#include "ParticleConfig.h"
#include "ParticleEffect.h"
#include "ParticleEmitter.h"
#include "ParticleEmitterDefaults.h"
#include "ParticleEmitterFlag.h"
#include "ParticleEmitterState.h"
#include "ParticleEmitterStateUtils.h"
#include "ParticleEmitterUtils.h"
#include "ParticleKind.h"

struct ParticleEffects {
    ParticleEffect effects[PARTICLE_EFFECTS_MAX];
    int32 next;
};

/**
 * Starts an effect, replaces the oldest one if there are too many
 *
 * @param ParticleEffects*      effects Effects
 * @param const ParticleEffect* effect  New effect
 *
 * @return void
 */
inline
void particle_effect_add(
    ParticleEffects* const __restrict effects,
    const ParticleEffect* const __restrict effect
) NO_EXCEPT
{
    effects->effects[effects->next] = *effect;
    effects->next = (effects->next + 1) % PARTICLE_EFFECTS_MAX;
}

/**
 * Moves the effects, e.g. if the origin of the map changes
 *
 * @param ParticleEffects*  effects Effects
 * @param f32               dx      New origin relative to the old one [world units]
 * @param f32               dz      New origin relative to the old one [world units]
 *
 * @return void
 */
inline
void particle_effects_shift(ParticleEffects* const effects, f32 dx, f32 dz) NO_EXCEPT
{
    for (int32 i = 0; i < PARTICLE_EFFECTS_MAX; ++i) {
        effects->effects[i].position[0] -= dx;
        effects->effects[i].position[2] -= dz;
    }
}

/**
 * Emitter of an effect
 *
 * The figures a skill hits (ParticleEmitter::targets) belong to the owner of the figures, it has to set them afterwards
 *
 * @param const ParticleEffect* effect  Effect
 * @param f64                   time    Time [s]
 * @param ParticleEmitter*      emitter Output
 *
 * @return bool false = the effect is over
 */
inline
bool particle_effect_emitter(
    const ParticleEffect* const __restrict effect,
    f64 time,
    ParticleEmitter* const __restrict emitter
) NO_EXCEPT
{
    if (effect->start <= 0.0 || time < effect->start) {
        return false;
    }

    *emitter = {};
    ParticleEmitterState* const state = &emitter->state;
    *state = PARTICLE_DEFAULTS[effect->kind];
    state->range = PARTICLE_EFFECT_RANGE;
    emitter->rotation[3] = 1.0f;

    if ((PARTICLE_SPELL_BITS >> effect->kind) & 1U) {
        if ((PARTICLE_AFFINITY_BITS >> effect->kind) & 1U) {
            state->affinity = effect->affinity;
        }
        particle_emitter_state_variant_set(state, effect->variant);
        if (effect->kind == PARTICLE_SKILL) {
            particle_emitter_state_shape_set(state, effect->skill.shape);
            state->skill = effect->skill;
        }
        SINCOSF(effect->yaw * 0.5f, emitter->rotation[1], emitter->rotation[3]);
        state->burst = PARTICLE_EFFECT_BURST;

        // Slow projectiles need more time
        ParticleEmitterState prepared = *state;
        particle_emitter_state_prepare(&prepared);
        if (time - effect->start > (f64) prepared.life) {
            return false;
        }

        memcpy(emitter->position, effect->position, sizeof(emitter->position));
        emitter->scale = oms_max(effect->strength, 0.1f);
        emitter->seed = rand_hash((uint32) (int64) (effect->start * 1000.0));
        emitter->is_once = true;
        emitter->start = effect->start;

        return true;
    }

    state->color_start = effect->color;
    state->color_end = effect->color;
    state->speed *= effect->strength;
    if (effect->glow) {
        state->flags |= PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING;
    } else {
        state->flags &= ~(PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING);
    }

    if (effect->kind == PARTICLE_SPLASH) {
        state->spread *= effect->strength;
        state->rate = PARTICLE_EFFECT_SPLASH_AMOUNT * effect->strength / PARTICLE_EFFECT_BURST;
    } else if (effect->kind == PARTICLE_DEBRIS) {
        state->height = effect->height;
        state->life += sqrtf(2.0f * effect->height / state->gravity);
        state->rate = PARTICLE_EFFECT_DEBRIS_AMOUNT / PARTICLE_EFFECT_BURST;
    } else {
        state->rate *= state->burst / PARTICLE_EFFECT_BURST;
    }
    state->burst = PARTICLE_EFFECT_BURST;

    if (time - effect->start > (f64) particle_life_max(state)) {
        return false;
    }

    memcpy(emitter->position, effect->position, sizeof(emitter->position));
    emitter->scale = 1.0f;
    emitter->seed = rand_hash((uint32) (int64) (effect->start * 1000.0));
    emitter->is_once = true;
    emitter->start = effect->start;

    return true;
}

#endif
