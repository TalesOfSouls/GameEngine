/**
 * Spells, states of figures + magical places: kinds of the particle emitters that consist of different things
 *
 * Every kind is a function of the time that puts lights, flames, lines, spikes, cubes, ... together, nothing is simulated.
 * The kinds of PARTICLE_CAST_BITS happen again + again (ParticleEmitterState::burst), life is the duration of the whole
 * effect. All other ones exist all the time, life is the life time of their loose particles.
 *
 * Everything is relative to the emitter: +y = up, +z = direction in which it looks. An emitter that moves
 * (ParticleEmitter::track) takes its parts along, loose particles stay where they started.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SPELL_PARTICLE_SPELL_CREATE_H
#define COMS_PARTICLE_SPELL_PARTICLE_SPELL_CREATE_H

#include "../../stdlib/Stdlib.h"
#include "../../light/EmitterLight.h"
#include "../Particle.h"
#include "../ParticleArea.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitter.h"
#include "../ParticleEmitterState.h"
#include "../ParticleEmitterStateUtils.h"
#include "../ParticleEmitterUtils.h"
#include "../ParticleKind.h"
#include "../hit/ParticleHitArea.h"
#include "../shape/ParticleShapeCreate.h"
#include "../shape/ParticleShapeHitAreas.h"
#include "../skill/ParticleSkillUtils.h"
#include "ParticleSpell.h"
#include "ParticleSpellAttack.h"
#include "ParticleSpellAura.h"
#include "ParticleSpellDraw.h"
#include "ParticleSpellFigure.h"
#include "ParticleSpellPlace.h"
#include "ParticleSpellProjectile.h"
#include "ParticleSpellStatus.h"

// Values of a spell that don't change while its parts are created, the parameters are the ones of particle_spell_create
inline
void particle_spell_start(
    ParticleSpell* const __restrict spell,
    const ParticleEmitter* const __restrict emitter,
    const f32 camera[3],
    f64 time
) NO_EXCEPT
{
    const ParticleEmitterState* const state = &emitter->state;
    spell->emitter = emitter;
    spell->camera = camera;
    spell->state = state;
    spell->rotation = { emitter->rotation[0], emitter->rotation[1], emitter->rotation[2], emitter->rotation[3] };
    spell->radius = oms_max(
        state->area == PARTICLE_AREA_BOX ? 0.5f * oms_min(state->width, state->depth) : state->spread,
        0.01f
    );
    spell->size = state->kind == PARTICLE_SKILL ? particle_skill_scale(state) : 1.0f;
    spell->time = emitter->is_once ? time - emitter->start : time;
    spell->detail = 1.0f;
    particle_spell_colors_set(spell);
}

/**
 * Creates everything of a spell
 *
 * @param ParticleSpell*            spell   Spell with its output
 * @param const ParticleEmitter*    emitter Emitter (PARTICLE_SPELL_BITS) with prepared settings (particle_emitter_state_prepare)
 * @param const f32*                camera  Camera position
 * @param f64                       time    Time [s]
 *
 * @return void
 */
inline
void particle_spell_create(
    ParticleSpell* const __restrict spell,
    const ParticleEmitter* const __restrict emitter,
    const f32 camera[3],
    f64 time
) NO_EXCEPT
{
    const ParticleEmitterState* const state = &emitter->state;
    spell->fade = particle_emitter_fade(emitter, camera);
    if (spell->fade <= 0.0f
        || state->rate <= 0.0f
        || state->life <= 0.0f
        || (emitter->is_once && time < emitter->start)
    ) {
        return;
    }

    particle_spell_start(spell, emitter, camera, time);
    switch (state->kind) {
        case PARTICLE_SLASH: particle_spell_slash(spell); break;
        case PARTICLE_PROJECTILE: particle_spell_projectile(spell); break;
        case PARTICLE_BEAM: particle_spell_beam(spell); break;
        case PARTICLE_SHIELD: particle_spell_shield(spell); break;
        case PARTICLE_WARNING: {
                particle_spell_warning(spell);
                if (state->affinity) {
                    particle_spell_warning_affinity(spell);
                }
            } break;
        case PARTICLE_SHOCKWAVE: particle_spell_shockwave(spell); break;
        case PARTICLE_SPIKES: particle_spell_spikes(spell); break;
        case PARTICLE_METEOR: particle_spell_meteor(spell); break;
        case PARTICLE_ARROW_RAIN: particle_spell_arrow_rain(spell); break;
        case PARTICLE_AURA: particle_spell_aura(spell); break;
        case PARTICLE_STATUS: particle_spell_status(spell); break;
        case PARTICLE_LOOT: particle_spell_loot(spell); break;
        case PARTICLE_LEVEL_UP: particle_spell_level_up(spell); break;
        case PARTICLE_TELEPORT: particle_spell_teleport(spell); break;
        case PARTICLE_DEATH: particle_spell_death(spell); break;
        case PARTICLE_GATHERING: particle_spell_gathering(spell); break;
        case PARTICLE_GLITTER: particle_spell_glitter(spell); break;
        case PARTICLE_WISPS: particle_spell_wisps(spell); break;
        case PARTICLE_AURORA: particle_spell_aurora(spell); break;
        case PARTICLE_SHOOTING_STARS: particle_spell_shooting_stars(spell); break;
        case PARTICLE_CORRUPTION: particle_spell_corruption(spell); break;
        case PARTICLE_LIGHT_RAYS: particle_spell_light_rays(spell); break;
        case PARTICLE_STONES: particle_spell_stones(spell); break;
        case PARTICLE_BLACK_HOLE: particle_spell_black_hole(spell); break;
        case PARTICLE_WHIRLWIND: particle_spell_whirlwind(spell); break;
        case PARTICLE_HIT: particle_spell_hit(spell); break;
        case PARTICLE_ORBIT: particle_spell_orbit(spell); break;
        case PARTICLE_SMITE: particle_spell_smite(spell); break;
        case PARTICLE_SUMMON: particle_spell_summon(spell); break;
        case PARTICLE_SKILL: {
                particle_spell_skill_cast(spell);
            } break;
        default: break;
    }
}

/**
 * Calculates the particles + the lights of a spell, both come from the same parts -> one call is twice as fast as two
 *
 * @param const ParticleEmitter*    emitter     Emitter (PARTICLE_SPELL_BITS)
 * @param const f32*                camera      Camera position
 * @param f64                       time        Time [s]
 * @param Particle*                 out         Output
 * @param int32                     max         Max. particles, 0 = only the lights
 * @param EmitterLight*             lights      Output (PARTICLE_EMITTER_LIGHTS_MAX)
 * @param int32*                    light_count Output: number of lights
 *
 * @return int32 Number of particles
 */
inline
int32 particle_spell_particles_lights(
    const ParticleEmitter* const __restrict emitter, const f32 camera[3], f64 time,
    Particle* const __restrict out, int32 max,
    EmitterLight lights[PARTICLE_EMITTER_LIGHTS_MAX], int32* const __restrict light_count
) NO_EXCEPT
{
    ParticleSpell spell = {};
    spell.out = out;
    spell.max = max;
    spell.lights = lights;
    ParticleEmitter prepared = *emitter;
    particle_emitter_state_prepare(&prepared.state);
    particle_spell_create(&spell, &prepared, camera, time);
    *light_count = spell.light_count;

    return spell.count;
}

/**
 * Calculates the particles of a spell
 *
 * @param const ParticleEmitter*    emitter Emitter (PARTICLE_SPELL_BITS)
 * @param const f32*                camera  Camera position
 * @param f64                       time    Time [s]
 * @param Particle*                 out     Output
 * @param int32                     max     Max. particles
 *
 * @return int32 Number of particles
 */
inline
int32 particle_spell_particles(
    const ParticleEmitter* const __restrict emitter,
    const f32 camera[3],
    f64 time,
    Particle* const __restrict out,
    int32 max
) NO_EXCEPT
{
    ParticleSpell spell = {};
    spell.out = out;
    spell.max = max;
    ParticleEmitter prepared = *emitter;
    particle_emitter_state_prepare(&prepared.state);
    particle_spell_create(&spell, &prepared, camera, time);

    return spell.count;
}

/**
 * Lights of a spell
 *
 * @param const ParticleEmitter*    emitter Emitter (PARTICLE_SPELL_BITS)
 * @param const f32*                camera  Camera position
 * @param f64                       time    Time [s]
 * @param EmitterLight*             lights  Output
 *
 * @return int32 Number of lights
 */
inline
int32 particle_spell_lights(
    const ParticleEmitter* const __restrict emitter,
    const f32 camera[3],
    f64 time,
    EmitterLight lights[PARTICLE_EMITTER_LIGHTS_MAX]
) NO_EXCEPT
{
    ParticleSpell spell = {};
    spell.lights = lights;
    ParticleEmitter prepared = *emitter;
    particle_emitter_state_prepare(&prepared.state);
    particle_spell_create(&spell, &prepared, camera, time);

    return spell.light_count;
}

/**
 * Areas in which a skill or a ground warning hits
 *
 * They are already known during the charge or the flight (ParticleHitArea::start), they stay in the list until the next cast starts
 *
 * @param const ParticleEmitter*    emitter Emitter, all kinds without PARTICLE_SKILL + PARTICLE_WARNING don't have any areas
 * @param f64                       time    Time [s]
 * @param ParticleHitArea*          out     Output
 * @param int32                     max     Max. areas
 *
 * @return int32 Number of areas
 */
inline
int32 particle_spell_areas(
    const ParticleEmitter* const __restrict emitter, f64 time, ParticleHitArea* const __restrict out, int32 max
) NO_EXCEPT
{
    if ((emitter->state.kind != PARTICLE_SKILL && emitter->state.kind != PARTICLE_WARNING)
        || emitter->state.life <= 0.0f || (emitter->is_once && time < emitter->start)
    ) {
        return 0;
    }

    ParticleHitAreas areas = {};
    areas.areas = out;
    areas.max = max;
    ParticleSpell spell = {};
    spell.areas = &areas;
    ParticleEmitter prepared = *emitter;
    particle_emitter_state_prepare(&prepared.state);
    particle_spell_start(&spell, &prepared, emitter->position, time);
    if (emitter->state.kind == PARTICLE_SKILL) {
        particle_spell_skill_cast(&spell);
    } else {
        particle_shape_areas_warning(&spell);
    }

    return areas.count;
}

/**
 * Light of a large spell that reaches the scenery around it
 *
 * It follows the lights of the parts: it is as bright as the brightest one -> it flashes with the impact of the spell
 *
 * @param const ParticleEmitter*    emitter Emitter
 * @param const EmitterLight*       lights  Lights of the parts (particle_spell_lights)
 * @param int32                     count   Number of lights
 * @param EmitterLight*             light   Output
 *
 * @return bool false = the spell is dark or only lights up its close surroundings
 */
inline
bool particle_spell_scenery_light(
    const ParticleEmitter* const __restrict emitter,
    const EmitterLight* const __restrict lights, int32 count,
    EmitterLight* const __restrict light
) NO_EXCEPT
{
    const f32 reach = oms_min(
        particle_spell_light_reach(
            emitter->state.kind,
            emitter->state.variant,
            emitter->state.kind == PARTICLE_SKILL ? emitter->state.affinity : 0
        )
            * emitter->scale * (emitter->state.kind == PARTICLE_SKILL ? oms_clamp(
                sqrtf(particle_skill_scale(&emitter->state)),
                0.5f,
                2.0f
            ) : 1.0f),
        PARTICLE_SPELL_SCENERY_REACH_MAX
    );
    if (reach <= 0.0f) {
        return false;
    }

    // The average position doesn't jump if another part becomes the brightest one
    f32 position[3] = {};
    f32 sum = 0.0f;
    f32 brightest = 0.0f;
    int32 index = 0;
    for (int32 i = 0; i < count; ++i) {
        const f32 brightness = lights[i].color[0] + lights[i].color[1] + lights[i].color[2];
        for (int32 j = 0; j < 3; ++j) {
            position[j] += lights[i].position[j] * brightness;
        }
        sum += brightness;

        if (brightness > brightest) {
            brightest = brightness;
            index = i;
        }
    }

    if (sum <= 0.0f) {
        return false;
    }

    light->softness = PARTICLE_SPELL_SCENERY_AREA * PARTICLE_SPELL_SCENERY_AREA * reach * reach;
    light->range = reach;
    for (int32 j = 0; j < 3; ++j) {
        light->position[j] = position[j] / sum;

        // The shaders divide by 1 + softness
        light->color[j] = lights[index].color[j] * PARTICLE_SPELL_SCENERY_BRIGHTNESS * (1.0f + light->softness);
    }
    light->position[1] += PARTICLE_SPELL_SCENERY_HEIGHT * reach;

    return true;
}

#endif
