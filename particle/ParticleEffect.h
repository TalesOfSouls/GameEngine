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
#ifndef COMS_PARTICLE_EFFECT_H
#define COMS_PARTICLE_EFFECT_H

#include "../stdlib/Stdlib.h"
#include "ParticleEmitter.h"

// Effects that can be visible at the same time
#define PARTICLE_EFFECTS_MAX 16

// Particles of a splash + pieces of a voxel
#define PARTICLE_EFFECT_SPLASH_AMOUNT 70.0f
#define PARTICLE_EFFECT_DEBRIS_AMOUNT 24.0f

// Distance up to which the effects are visible [world units]
#define PARTICLE_EFFECT_RANGE 60.0f

// The effect is over before the next burst would start [s]
#define PARTICLE_EFFECT_BURST 1000.0f

struct ParticleEffect {
    // [s], same clock as the renderer, 0 = no effect
    f64 start;

    // [world units]
    f32 position[3];

    // Speed + size relative to the default settings
    f32 strength;

    // Debris: height of the voxel above the ground [world units]
    f32 height;

    // sRGB 0xRRGGBB
    uint32 color;

    // @type ParticleKind (PARTICLE_BURST_BITS or PARTICLE_CAST_BITS)
    byte kind;
    byte glow;

    // Only for PARTICLE_CAST_BITS: type of the kind (particle_emitter_state_variant_set) + direction [rad], 0 = +z
    // They have the colors of their type
    byte variant;
    f32 yaw;

    // Only for PARTICLE_SKILL: ParticleSkillShape, way to the target [world units] + number of parts, 0 = default of the shape
    byte shape;
    byte parts;

    // Only for PARTICLE_AFFINITY_BITS: ParticleAffinity, 0 = the one of the skill or the red ground warning
    byte affinity;
    f32 distance;

    // Only for PARTICLE_SKILL: factor of the diameter of the projectiles + the thickness of the beams, factor of their speed, 0 = 1
    // e.g. a fire projectile with size = 7 + speed = 0.2 is a slow sun
    f32 size;
    f32 speed;
};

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
void particle_effect_add(ParticleEffects* const __restrict effects, const ParticleEffect* const __restrict effect) NO_EXCEPT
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
 * @param const ParticleEffect* effect  Effect
 * @param f64                   time    Time [s]
 * @param ParticleEmitter*      emitter Output
 *
 * @return bool false = the effect is over
 */
inline
bool particle_effect_emitter(const ParticleEffect* const __restrict effect, f64 time, ParticleEmitter* const __restrict emitter) NO_EXCEPT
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
        if (effect->kind == PARTICLE_SKILL && effect->shape) {
            particle_emitter_state_shape_set(state, effect->shape);
            state->distance = effect->distance;
            state->parts = (f32) effect->parts;
        }
        if (effect->kind == PARTICLE_SKILL) {
            state->size_factor = effect->size;
            state->speed = effect->speed;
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
    state->glow = effect->glow;
    state->is_illuminating = effect->glow;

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
