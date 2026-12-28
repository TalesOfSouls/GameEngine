/**
 * Settings of a particle emitter: kind of the particles, amount, area, look + movement
 *
 * The settings are plain data without pointers, they can be stored in files. The kind decides which of them are used.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_EMITTER_STATE_H
#define COMS_PARTICLE_EMITTER_STATE_H

#include "../stdlib/Stdlib.h"
#include "skill/ParticleSkillSettings.h"

struct ParticleEmitterState {
    // @type ParticleKind
    byte kind;

    // @type ParticleArea
    byte area;

    // @type ParticleEmitterFlag
    byte flags;

    // Particles per second, all kinds of PARTICLE_ENDLESS_BITS: number of particles
    f32 rate;

    // [s], rain, snow + hail live until they reach the ground (hail bounces once), leaves: max. time on the ground
    f32 life;

    // Radius of a circle area [world units]
    f32 spread;

    // The particles are visible up to this distance from the area [world units]
    // 0 = no limit, the owner replaces it by the distance of the graphics settings
    f32 range;

    // Radius at the start + end of the life, sandstorm: of the dust clouds, the sand grains are much smaller [world units]
    f32 size_start;
    f32 size_end;

    // sRGB 0xRRGGBB
    uint32 color_start;
    uint32 color_end;

    f32 opacity;
    f32 brightness;

    // Random difference of the size, speed + life time (0.0 - 1.0)
    f32 variation;

    // The following values are only used by some of the kinds (see the *_BITS below)

    // [world units/s]
    f32 speed;

    // Max. angle between the start direction and the up axis of the emitter [degrees]
    f32 angle;

    // [world units/s^2]
    f32 gravity;

    // Rain, snow, hail, leaves: height of the fall, magic: height of the rise, all kinds of PARTICLE_VOLUME_BITS: height of the area
    // [world units]
    f32 height;

    // Own wind of the emitter, only used without weather_wind [world units/s] + its direction [degrees]
    f32 wind;
    f32 wind_direction;

    // Distance of the random movement around the path [world units]
    f32 turbulence;

    // All particles of this time start together [s], 0 = continuous, footsteps: time between two steps
    f32 burst;

    // Rounds per second around the emitter
    f32 turns;

    // Blinks, wing beats or rolls of the leaves per second
    f32 blink;

    // Length of the streaks = movement during this time [s], 0 = round particles
    f32 streak;

    // Sides of a box area [world units]
    f32 width;
    f32 depth;

    // Height of the area above the emitter for the kinds that don't use the height above [world units]
    f32 area_height;

    // Box in which the particles live, independent of the area in which they start [world units], 0 = no limit
    // It is centered on the emitter like the area, the height is measured from the emitter
    f32 limit_width;
    f32 limit_depth;
    f32 limit_height;

    // How much the particles follow the wind of the weather (0.0 - 1.0)
    f32 wind_influence;

    // Intensity of the light, a lamp post has 4
    f32 light_brightness;

    // Type of the kind
    union {
        // Only for the falling leaves
        // @type ParticleLeaf
        byte leaf;

        // Only for the flock
        // @type ParticleFlock
        byte flock;

        // Only for the swarm
        // @type ParticleSwarm
        byte swarm;

        // Type of the kinds with PARTICLE_VARIANT_LOOKS, e.g. ParticleStatus, or ParticleSkill
        byte variant;
    };

    // Only for PARTICLE_AFFINITY_BITS
    // @type ParticleAffinity
    byte affinity;

    // Only for PARTICLE_SKILL
    ParticleSkillSettings skill;
};

#endif
