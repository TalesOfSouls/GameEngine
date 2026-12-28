/**
 * Particle emitters: emit particles around their position, the kind (ParticleKind) decides how the particles move
 *
 * The particles are not simulated. Particle k starts at k / rate and its path is a function of its age, the living
 * particles of a frame are calculated from the time. This way an emitter needs no memory, it can be culled at any time
 * and it doesn't have to be warmed up when it becomes visible.
 *
 * The start positions are random inside of the area of the emitter (circle or box, with a height).
 * Start position + direction follow the rotation of the emitter, gravity, wind + falling follow the world.
 *
 * The wind is the one of the weather or the own wind of the emitter (PARTICLE_EMITTER_FLAG_WEATHER_WIND).
 * The weather changes all the time, the way of a particle is the way of the wind since its start (WindHistory.h).
 *
 * Some kinds consist of groups (e.g. a drop + its splash), all particles of a group have the same start + random numbers.
 *
 * An emitter can also exist only once (ParticleEmitter::is_once), e.g. the splash of a figure (ParticleEffects.h).
 *
 * Emitters in a liquid know its surface (ParticleEmitter::liquid_surface): bubbles pop there and the renderer has to
 * draw the particles behind the surface before it, the others afterwards (particles_surface_split).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_EMITTER_H
#define COMS_PARTICLE_EMITTER_H

#include "../stdlib/Stdlib.h"
#include "target/ParticleTargets.h"
#include "ParticleEmitterState.h"
#include "ParticleTrack.h"

// Emitter in the world
struct ParticleEmitter {
    f32 position[3];

    // Quaternion (x, y, z, w)
    f32 rotation[4];
    f32 scale;

    // Different particles for every emitter
    uint32 seed;

    // The emitter is inside of a liquid + y of its surface [world units], set by the owner of the world
    bool is_in_liquid;
    f32 liquid_surface;

    // Only the first burst that starts at this time [s], for all kinds with bursts
    bool is_once;
    f64 start;

    // Way of a moving emitter, NULL = it doesn't move (PARTICLE_SPELL_BITS)
    const ParticleTrack* track;

    // Figures + walls the projectiles of a skill hit (particle_skill_has_targets), NULL = they hit places around their target
    const ParticleTargets* targets;

    // Position the range is measured from (x, y, z), e.g. the player of a third person camera, NULL = the camera
    const f32* focus;

    // The values have to be valid (e.g. rate, life + speed > 0), range = resolved distance
    ParticleEmitterState state;
};

#endif
