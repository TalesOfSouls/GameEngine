/**
 * Settings of a skill, part of the settings of the emitter (ParticleEmitterState::skill)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_SETTINGS_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_SETTINGS_H

#include "../../stdlib/Stdlib.h"

/**
 * Settings of a PARTICLE_SKILL: how it is cast, how its projectiles fly + what happens at every hit
 *
 * 0 = default of the shape or turned off, all of them can be combined with each other. Which shapes support them: PARTICLE_SHAPE_*_BITS
 */
struct ParticleSkillSettings {
    // Factor of the diameter of the projectiles + the thickness of the beams (particle_skill_scale), factor of their speed
    f32 size;
    f32 speed;

    // Way from the figure to the target [world units]
    f32 distance;

    // PARTICLE_SHAPE_JUMPING_BITS: max. distance between two targets [world units]
    f32 jump;

    // Flight
    // How sharply a projectile turns to the nearest figure (0.0 - 1.0), a low value is a wide curve
    f32 homing;

    // Distance of the projectiles to their straight way (path) [world units]
    f32 swing;

    // The projectiles circle around the figure before they fly away one after the other [s]
    f32 orbit;

    // Hit
    // Radius of an explosion [world units]
    f32 explosion;

    // The ground around the hit burns, is frozen, ... [s]
    f32 ground_time;

    // Radius of a swirl that pushes (> 0) or pulls (< 0) everybody, the figures have to be moved by the game [world units]
    f32 push;

    // The projectile sticks to the target + explodes afterwards [s]
    f32 fuse;

    // Cast
    // Time between two repetitions [s] + factor of the size + brightness of every repetition compared to the previous one
    f32 repeat_delay;
    f32 repeat_power;

    // A longer charge results in a larger + brighter skill [s]
    f32 charge;

    // The skill continues, shapes with single attacks start them again + again [s]
    f32 channel;

    // Hit area
    // Factor of the length (circle: radius) + the width (cone: angle) of the hit areas compared to the visual effect
    f32 hit_length;
    f32 hit_width;

    // Moves the hit areas in the direction of the skill [world units]
    f32 hit_offset;

    // @type ParticleSkillShape
    byte shape;

    // Number of projectiles, attacks, targets of a chain, ...
    // PARTICLE_SHAPE_MULTIPLIER: number of projectiles that come out of every hit + how often they multiply
    byte parts;
    byte generations;

    // Number of figures a projectile flies through before it stops at the next one
    byte pierce;

    // @type ParticleSkillFlag
    byte flags;

    // @type ParticleSkillPath
    byte path;

    // Number of times a projectile hops over the ground or bounces off a wall
    byte bounces;

    // Additional casts
    byte repeats;

    // @type ParticleSkillMirror
    byte mirror;

    // Another element of the skill
    // @type ParticleAffinity
    byte second_affinity;

    // Skill that starts at every hit, 0 = none
    // @type ParticleSkill (+ 1)
    byte second_skill;

    // @type ParticleHitAreaKind
    byte hit_area;
};

#endif
