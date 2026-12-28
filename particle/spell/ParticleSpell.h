/**
 * State while the parts of a spell are created
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SPELL_PARTICLE_SPELL_H
#define COMS_PARTICLE_SPELL_PARTICLE_SPELL_H

#include "../../stdlib/Stdlib.h"
#include "../../light/EmitterLight.h"
#include "../Particle.h"
#include "../ParticleEmitter.h"
#include "../ParticleEmitterState.h"
#include "../hit/ParticleHitArea.h"
#include "../shape/ParticleShapeWay.h"

// The cast contains spells -> include cycle
struct ParticleShapeCast;

struct ParticleSpell {
    const ParticleEmitter* emitter;
    const ParticleEmitterState* state;
    quaternion rotation;
    f32 fade;
    const f32* camera;

    // [world units]
    f32 radius;

    // Factor of the projectiles or the beam of a skill (particle_skill_scale), otherwise 1
    f32 size;

    // Factor of the number of loose particles + small parts, a skill that starts several times at once has fewer of them
    f32 detail;

    // Way of a projectile that doesn't fly straight ahead, NULL = along the z axis of the emitter
    const ParticleShapeWay* way;

    // Hits + second element of a skill with a shape, NULL = there are none
    ParticleShapeCast* shape_cast;

    // [s]
    f64 time;

    // Linear colors of the settings
    f32 colors[2][3];

    // Color + flags of the next particles
    f32 pen[3];
    uint32 pen_flags;

    // World offset of a loose particle: way of the emitter since its start
    f32 lag[3];

    Particle* out;
    int32 count;
    int32 max;

    // NULL = the particles + lights are needed, otherwise only the hit areas are created
    ParticleHitAreas* areas;

    // NULL = only the particles are needed
    EmitterLight* lights;
    int32 light_count;
};

// One loose particle or one cast
struct ParticleSpellPart {
    // [s]
    f32 age;

    // Part of the life 0.0 - 1.0
    f32 t;
    uint32 hash;

    // Only set by particle_spell_stream(): number since the start of the stream, stays the same for the whole life
    // The index of the stream loop changes whenever a new particle starts, it can't decide about the look
    uint32 number;
};

#endif
