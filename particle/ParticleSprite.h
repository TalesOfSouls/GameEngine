/**
 * Shapes of a particle for the shader
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SPRITE_H
#define COMS_PARTICLE_SPRITE_H

#include "../stdlib/Stdlib.h"
#include "ParticleConfig.h"
#include "ParticleFlag.h"
#include "ParticleVariantTypes.h"

// Patterns of PARTICLE_FLAG_STYLE that aren't a ParticleAffinity
enum ParticleStyle : uint32 {
    PARTICLE_STYLE_ICE = 14,
    PARTICLE_STYLE_WIND = 15,
};

// Shape of the wings of PARTICLE_FLAG_BUTTERFLY
enum ParticleWing : uint32 {
    PARTICLE_WING_BUTTERFLY,
    PARTICLE_WING_BIRD,
    PARTICLE_WING_BAT,
    PARTICLE_WING_BEE,
};

// WARNING: Same values in particle.vs + particle.fs
enum ParticleSprite : uint32 {
    // In a plane
    PARTICLE_SPRITE_RING,
    PARTICLE_SPRITE_RUNES,
    PARTICLE_SPRITE_SWIRL,

    // Turned to the camera
    PARTICLE_SPRITE_SEED,
    PARTICLE_SPRITE_FLAKE,
    PARTICLE_SPRITE_PLUS,
    PARTICLE_SPRITE_CUBE,
    PARTICLE_SPRITE_BEAM,

    // In a plane, params x = particle_plane_pack: rotation + progress
    PARTICLE_SPRITE_SLASH,
    PARTICLE_SPRITE_WARNING_CIRCLE,
    PARTICLE_SPRITE_WARNING_CONE,
    PARTICLE_SPRITE_WARNING_LINE,
    PARTICLE_SPRITE_CRACKS,

    // Sphere, params x = progress of the wave, z + w = x + z of the direction of the hit
    PARTICLE_SPRITE_SHIELD,

    // Along a line, only with PARTICLE_FLAG_STREAK
    PARTICLE_SPRITE_SPIKE,
    PARTICLE_SPRITE_ARROW,

    // Light from the bottom to the top + soft at both ends
    PARTICLE_SPRITE_PILLAR,
    PARTICLE_SPRITE_STRIP,

    // Turned to the camera
    PARTICLE_SPRITE_STAR,
    PARTICLE_SPRITE_HEART,
    PARTICLE_SPRITE_SKULL,
    PARTICLE_SPRITE_LETTER,

    // Along a line like the spike: round rope or root, two links of a chain, things with their top at the end of the line
    // Arc = crescent of a cut without a weapon (particle_spell_arc)
    PARTICLE_SPRITE_ROPE,
    PARTICLE_SPRITE_CHAIN,
    PARTICLE_SPRITE_ARC,
    PARTICLE_SPRITE_HAMMER,
    PARTICLE_SPRITE_BONE,
    PARTICLE_SPRITE_HAND,

    // Turned to the camera
    PARTICLE_SPRITE_EYE,
    PARTICLE_SPRITE_CLAW,

    // In a plane, progress = visible part of the web, time of the clock
    PARTICLE_SPRITE_WEB,
    PARTICLE_SPRITE_CLOCK,
    PARTICLE_SPRITE_COUNT,
};
static_assert(PARTICLE_SPRITE_COUNT <= 32, "The shape has only five bits");

/**
 * Rotation + progress of a shape in a plane as one number
 *
 * @param f32 rotation  [rad]
 * @param f32 progress  0.0 - 1.0
 *
 * @return f32
 */
FORCE_INLINE
f32 particle_plane_pack(f32 rotation, f32 progress) NO_EXCEPT
{
    const f32 rounds = rotation / 6.28318531f;

    return floorf((rounds - floorf(rounds)) * (PARTICLE_PLANE_STEPS - 1.0f)) + 0.999f * oms_clamp(progress, 0.0f, 1.0f);
}

/**
 * Flags of a particle with a shape
 *
 * @param ParticleFlag      kind    PARTICLE_FLAG_SPRITE or PARTICLE_FLAG_PLANE
 * @param ParticleSprite    shape   Shape
 *
 * @return uint32
 */
FORCE_INLINE
uint32 particle_sprite_flags(ParticleFlag kind, ParticleSprite shape) NO_EXCEPT
{
    return (uint32) kind | (uint32) PARTICLE_FLAG_SPRITE_SHAPE * (uint32) shape;
}

// Whole cherry blossom
#define PARTICLE_LEAF_SHAPE_BLOSSOM 3
static_assert(PARTICLE_LEAF_COUNT <= PARTICLE_LEAF_SHAPE_BLOSSOM, "The shape of a leaf has only two bits");

#endif
