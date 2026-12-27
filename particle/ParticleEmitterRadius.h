/**
 * Radius around an emitter in which its particles can be, used for culling
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_EMITTER_RADIUS_H
#define COMS_PARTICLE_EMITTER_RADIUS_H

#include "../stdlib/Stdlib.h"
#include "../physics/WindHistory.h"
#include "shape/ParticleShapeLook.h"
#include "shape/ParticleShapeUtils.h"
#include "skill/ParticleSkillLook.h"
#include "skill/ParticleSkillPlace.h"
#include "skill/ParticleSkillSettings.h"
#include "skill/ParticleSkillUtils.h"
#include "ParticleConfig.h"
#include "ParticleEmitter.h"
#include "ParticleEmitterState.h"
#include "ParticleEmitterStateUtils.h"
#include "ParticleEmitterUtils.h"
#include "ParticleKind.h"

/**
 * Radius around the emitter that contains all particles of a spell (culling)
 *
 * @param const ParticleEmitter* emitter Emitter (PARTICLE_SPELL_BITS)
 *
 * @return f32 [world units]
 */
inline
f32 particle_spell_radius(const ParticleEmitter* const emitter) NO_EXCEPT
{
    ParticleEmitterState prepared = emitter->state;
    particle_emitter_state_prepare(&prepared);
    const ParticleEmitterState* const state = &prepared;
    if (state->kind == PARTICLE_SKILL && state->skill.shape) {
        // The own effect of the skill at the target is scaled to the size of the hit, it can be much higher than wide
        const ParticleShapeLook* const shape = &PARTICLE_SHAPE_LOOKS[state->skill.shape];
        const f32 distance = particle_shape_distance(state);

        // The fan + the attacks around the figure also have scaled copies of a skill that flies away from it
        const f32 copies = PARTICLE_SKILL_LOOKS[state->variant].place == PARTICLE_SKILL_PLACE_FORWARD
            ? 6.0f * oms_max(particle_skill_scale(state) - 1.0f, 0.0f) : 0.0f;
        const f32 jumps = particle_shape_is_jumping(state)
            ? (f32) (particle_shape_generations(state) + 1) * particle_shape_jump(state) : 0.0f;

        // Way to figures farther away than the target, everything around the hits
        const ParticleSkillSettings* const skill = &state->skill;
        const f32 way = particle_skill_has_way(state)
            ? (f32) skill->pierce * PARTICLE_SKILL_HOMING_JUMP + PARTICLE_SKILL_HOMING_REACH_MIN
            : 0.0f;
        const int32 second = particle_skill_second(state);
        const f32 hits = skill->swing + 2.6f * particle_skill_explosion(state) + fabsf(skill->push)
            + (second >= 0 ? 3.0f * PARTICLE_SKILL_LOOKS[second].spread + 2.0f * PARTICLE_SKILL_LOOKS[second].height + 4.0f : 0.0f);

        // The last repetition can be the largest one
        const f32 growth = skill->repeats && skill->repeat_power > 1.0f
            ? powf(
                oms_min(skill->repeat_power, PARTICLE_SKILL_REPEAT_POWER_MAX),
                (f32) oms_min((int32) skill->repeats, PARTICLE_SKILL_REPEATS_MAX)
            ) : 1.0f;

        return (way + hits + copies + jumps + 2.0f * distance + growth * (6.0f * oms_max(state->spread, 0.1f) + 4.0f * state->size_start)
                + 2.0f * state->height + shape->height + 12.0f)
            * emitter->scale + (emitter->track ? PARTICLE_TRACK_SAMPLES * (f32) PARTICLE_TRACK_INTERVAL * PARTICLE_SHAPE_TRAIL_SPEED_MAX : 0.0f);
    }

    // The thrown pieces get slower because of the gravity, nothing flies longer than one second at full speed
    const f32 sky = (PARTICLE_SKY_BITS >> state->kind) & 1U ? state->speed * state->life : 0.0f;
    const bool is_falling = (PARTICLE_BIT(PARTICLE_ARROW_RAIN) | PARTICLE_BIT(PARTICLE_METEOR) | PARTICLE_BIT(PARTICLE_PROJECTILE))
        >> state->kind & 1U;
    const f32 radius = 2.0f * particle_area_radius(state) + 1.5f * state->height + state->area_height
        + 2.0f * state->turbulence
        + (is_falling ? 3.0f : 1.6f * state->speed) + 4.0f * oms_max(state->size_start, state->size_end) + 1.5f + sky;

    // The own effect of a skill grows with its projectile or beam
    const f32 scale = emitter->scale * (state->kind == PARTICLE_SKILL ? oms_max(
        particle_skill_scale(state),
        1.0f
    ) : 1.0f);

    // Particles that were left behind
    return radius * scale + (emitter->track ? PARTICLE_TRACK_JUMP + 2.0f : 0.0f);
}

/**
 * Radius around the emitter that contains all of its particles (culling)
 *
 * @param const ParticleEmitter*    emitter Emitter
 * @param const WindHistory*        weather Wind of the weather, NULL = calm
 *
 * @return f32 [world units]
 */
inline
f32 particle_emitter_radius(const ParticleEmitter* const emitter, const WindHistory* const weather = NULL) NO_EXCEPT
{
    const ParticleEmitterState* const state = &emitter->state;
    if ((PARTICLE_SPELL_BITS >> state->kind) & 1U) {
        return particle_spell_radius(emitter);
    }
    f32 life = particle_life_max(state);

    // The wind doesn't move the leaves on the ground
    if (state->kind == PARTICLE_LEAVES) {
        life -= state->life;
    }

    f32 radius = particle_area_radius(state) + PARTICLE_EMITTER_DRIFT
        + state->height + state->area_height
        + particle_wind_max(emitter, weather) * life * PARTICLE_EMITTER_WIND_CHANGE
        + state->turbulence * 2.0f
        + oms_max(state->size_start, state->size_end) * 1.5f
        * (particle_is_cover(state) ? PARTICLE_EMITTER_COVER_SIZE_MAX : 1.0f);

    // Butterflies stay within the flight radius
    if (!particle_kind_is_falling(state->kind) && state->kind != PARTICLE_BUTTERFLIES) {
        const f32 wave = state->kind == PARTICLE_GROUND_FIRE ? 1.0f + PARTICLE_EMITTER_FLAME_WAVE : 1.0f;
        const f32 kick = particle_kind_is_step(state->kind) ? 1.0f + PARTICLE_EMITTER_STEP_KICK : 1.0f;
        radius += state->speed * wave * kick * (1.0f + 0.5f * state->variation) * life
            + 0.5f * state->gravity * life * life;
    }

    // They fly around the area, a portal stands above its emitter
    if ((PARTICLE_ENDLESS_BITS | PARTICLE_BIT(PARTICLE_PORTAL)) >> state->kind & 1U) {
        radius += 2.0f * particle_area_radius(state);
    }

    return radius * emitter->scale;
}

#endif
