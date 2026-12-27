/**
 * Particle of the current frame (input of the shader) + the order in which the particles have to be drawn
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_H
#define COMS_PARTICLE_H

#include "../stdlib/Stdlib.h"
#include "../sort/RadixSort.h"

enum ParticleFlag : uint32 {
    // Only adds light, otherwise the particle covers the background
    PARTICLE_FLAG_ADDITIVE = 1 << 0,

    // params x, z, w = half of the streak (world space) instead of the rotation
    PARTICLE_FLAG_STREAK = 1 << 1,

    // Lit by the suns + the sky
    PARTICLE_FLAG_LIT = 1 << 2,

    // Two wings, params x = direction of the flight (rotation around y), z = angle of the wings
    PARTICLE_FLAG_BUTTERFLY = 1 << 3,

    // Additive particle that also covers a part of the background, light alone isn't visible on a bright ground
    PARTICLE_FLAG_FLAME = 1 << 4,

    // Opaque up to the edge, otherwise the particle gets transparent from its center to its edge
    PARTICLE_FLAG_SOLID = 1 << 5,

    // Flat bank with wisps that fades out above the ground
    // params x = number for the random shape, z = height of its center above the ground, w = height relative to the width
    PARTICLE_FLAG_FOG = 1 << 6,

    // Transparent sphere with a bright rim + reflections
    // params x = number for the random colors, z = strength of the rainbow colors (soap bubble)
    PARTICLE_FLAG_BUBBLE = 1 << 7,

    // Below the surface of a liquid, only for the order of the passes (not used by the shader)
    PARTICLE_FLAG_SUBMERGED = 1 << 8,

    // Flat leaf that isn't turned to the camera, params x = direction (rotation around y), z = pitch, w = roll [rad]
    PARTICLE_FLAG_LEAF = 1 << 9,

    // Shape of the leaf in the next two bits: ParticleLeaf or PARTICLE_LEAF_SHAPE_BLOSSOM
    // Butterfly: ParticleWing instead
    PARTICLE_FLAG_LEAF_SHAPE = 1 << 10,

    // Camera facing shape (ParticleSprite), params x = rotation
    // PARTICLE_SPRITE_CUBE: x, z, w = angles around x, y, z, PARTICLE_SPRITE_BEAM: only with PARTICLE_FLAG_STREAK
    PARTICLE_FLAG_SPRITE = 1 << 12,

    // Shape (ParticleSprite) in a plane, params x = rotation, z + w = x + z of the normal (y >= 0)
    PARTICLE_FLAG_PLANE = 1 << 13,

    // Flame without the shape of a flame: round light that also covers a part of the background
    PARTICLE_FLAG_ROUND = 1 << 19,

    // ParticleSprite in the next five bits
    PARTICLE_FLAG_SPRITE_SHAPE = 1 << 14,

    // Pattern of the areas PARTICLE_SPRITE_WARNING_* in the next four bits (ParticleAffinity or ParticleStyle)
    // Together with PARTICLE_FLAG_SOLID the whole area is filled, it has no border + the progress is only the time of the animation
    // The flags are stored in a f32, it can't store more bits
    PARTICLE_FLAG_STYLE = 1 << 20,
};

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
    PARTICLE_SPRITE_ROPE,
    PARTICLE_SPRITE_CHAIN,
    PARTICLE_SPRITE_SWORD,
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

// Steps of the rotation of the shapes with a progress
#define PARTICLE_PLANE_STEPS 4096.0f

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

// Same layout as Particle in the shader (particle.vs)
struct Particle {
    // xyz = world position, w = size
    f32 position[4];

    // linear rgb + alpha
    f32 color[4];

    // x = rotation, y = ParticleFlag
    f32 params[4];
};

/**
 * Moves the particles on the other side of the liquid surfaces (seen from the camera) to the front of the list
 *
 * The surfaces are transparent + write depth. The particles behind them have to be drawn before them, the particles in
 * front of them afterwards, otherwise the surface or the backdrop of the liquid covers them.
 *
 * @param Particle* particles           Particles, their order changes (particles_sort both parts afterwards)
 * @param int32     count               Number of particles
 * @param bool      is_camera_submerged The camera is inside of a liquid
 *
 * @return int32 Number of particles behind the surfaces
 */
inline
int32 particles_surface_split(Particle* const particles, int32 count, bool is_camera_submerged) NO_EXCEPT
{
    int32 behind = 0;
    for (int32 i = 0; i < count; ++i) {
        const bool is_submerged = ((uint32) particles[i].params[1] & PARTICLE_FLAG_SUBMERGED) != 0;
        if (is_submerged == is_camera_submerged) {
            continue;
        }

        const Particle particle = particles[i];
        particles[i] = particles[behind];
        particles[behind++] = particle;
    }

    return behind;
}

/**
 * Orders the particles of all emitters from the farthest to the nearest one
 *
 * They are transparent -> a particle has to be drawn after everything behind it, also if that belongs to another emitter
 * (otherwise e.g. fog behind a fire covers its flames).
 *
 * @param const Particle*   particles   Particles
 * @param int32             count       Number of particles (max. 65536)
 * @param const f32*        camera      Camera position
 * @param uint32*           order       Scratch memory (2 * count values)
 * @param Particle*         out         Output (count particles)
 *
 * @return void
 */
inline
void particles_sort(
    const Particle* const __restrict particles, int32 count,
    const f32 camera[3],
    uint32* const __restrict order,
    Particle* const __restrict out
) NO_EXCEPT
{
    ASSERT_TRUE(count <= 65536);

    for (int32 i = 0; i < count; ++i) {
        const f32 x = particles[i].position[0] - camera[0];
        const f32 y = particles[i].position[1] - camera[1];
        const f32 z = particles[i].position[2] - camera[2];
        const f32 distance2 = x * x + y * y + z * z;

        // The bits of positive floats have the same order as their values, the upper 16 bits (without the sign) are
        // exact to 0.2 % of the distance. Inverted -> the farthest particle is the first one
        uint32 bits;
        memcpy(&bits, &distance2, sizeof(bits));
        order[i] = ((0xFFFF - (bits >> 15)) << 16) | (uint32) i;
    }

    radixsort_key16(order, order + count, count);

    for (int32 i = 0; i < count; ++i) {
        out[i] = particles[order[i] & 0xFFFF];
    }
}

#endif
