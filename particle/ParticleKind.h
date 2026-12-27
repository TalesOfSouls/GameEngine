/**
 * Kinds of the particles + groups of kinds with the same behavior
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_KIND_H
#define COMS_PARTICLE_KIND_H

#include "../stdlib/Stdlib.h"

// Kind of the particles, decides how they move + which settings they have
// The values are stored in files -> only append
enum ParticleKind : byte {
    PARTICLE_FIRE,
    PARTICLE_SMOKE,
    PARTICLE_SPARKS,
    PARTICLE_FOUNTAIN,
    PARTICLE_MAGIC,
    PARTICLE_RAIN,
    PARTICLE_SNOW,
    PARTICLE_FIREFLIES,
    PARTICLE_DUST,
    PARTICLE_BUTTERFLIES,
    PARTICLE_ORBS,
    PARTICLE_GROUND_FIRE,
    PARTICLE_HAIL,
    PARTICLE_SANDSTORM,
    PARTICLE_FOG,

    // Rise in a liquid up to its surface, above a liquid they are soap bubbles
    PARTICLE_BUBBLES,

    // Leaves, blossoms or petals (ParticleLeaf) that swing + roll to the ground and lie there for a while
    PARTICLE_LEAVES,

    // Dust + grains, mud splashes, snow clumps + powder that are kicked up by every step
    PARTICLE_FOOTSTEPS,
    PARTICLE_FOOTSTEPS_MUD,
    PARTICLE_FOOTSTEPS_SNOW,

    // Crown of drops + rings on the surface of a liquid
    PARTICLE_SPLASH,

    // Drops that form below a ceiling, fall + splash on the ground
    PARTICLE_DRIPS,

    // Glowing blobs that fly in an arc + leave a trail of smoke
    PARTICLE_LAVA_POPS,

    // Spray at the foot of a waterfall
    PARTICLE_MIST,

    // Birds or bats (ParticleFlock) that circle together
    PARTICLE_FLOCK,

    // Flies or bees (ParticleSwarm) around one point
    PARTICLE_SWARM,

    // Pollen + dandelion seeds
    PARTICLE_POLLEN,

    // Falling flakes, some of them still glow
    PARTICLE_ASH,

    // Upright disc, the particles spiral into its center
    PARTICLE_PORTAL,

    // Glowing symbols on the ground
    PARTICLE_RUNES,

    // Bolts from the emitter to a point above it
    PARTICLE_LIGHTNING,

    // Rising plus signs
    PARTICLE_HEALING,

    // Cubes of a broken voxel
    PARTICLE_DEBRIS,

    // Flash, fireball, smoke + sparks
    PARTICLE_EXPLOSION,

    // Glowing arc of a weapon
    PARTICLE_SLASH,

    // Flies forwards + hits something (ParticleProjectile)
    PARTICLE_PROJECTILE,

    // Ray between two points (ParticleBeam)
    PARTICLE_BEAM,

    // Sphere around a figure, waves show the hits
    PARTICLE_SHIELD,

    // Area on the ground that fills up before an attack (ParticleWarning)
    PARTICLE_WARNING,

    // Ring of dust + stones that runs along the ground
    PARTICLE_SHOCKWAVE,

    // Crystals, rocks or thorns that shoot out of the ground (ParticleSpikes)
    PARTICLE_SPIKES,

    // Burning rock that falls from the sky
    PARTICLE_METEOR,

    // Arrows or icicles that fall into the area (ParticleRain)
    PARTICLE_ARROW_RAIN,

    // Light around the feet of a figure (ParticleAura)
    PARTICLE_AURA,

    // State of a figure (ParticleStatus)
    PARTICLE_STATUS,

    // Pillar of light above an item (ParticleRarity)
    PARTICLE_LOOT,

    // Pillar of light + rising rings
    PARTICLE_LEVEL_UP,

    // Figure that dissolves + forms again
    PARTICLE_TELEPORT,

    // End of a figure (ParticleDeath)
    PARTICLE_DEATH,

    // Hit of a tool (ParticleGathering)
    PARTICLE_GATHERING,

    // Twinkling stars on things that can be collected
    PARTICLE_GLITTER,

    // Lights that wander around + leave a trail
    PARTICLE_WISPS,

    // Curtains of light in the sky
    PARTICLE_AURORA,

    // Short lines in the sky
    PARTICLE_SHOOTING_STARS,

    // Tendrils + black smoke that creep over the ground
    PARTICLE_CORRUPTION,

    // Rays of light with dust
    PARTICLE_LIGHT_RAYS,

    // Floating stones with glowing runes
    PARTICLE_STONES,

    // Black sphere, everything around it falls into it
    PARTICLE_BLACK_HOLE,

    // Funnel of dust
    PARTICLE_WHIRLWIND,

    // Flash of a critical hit
    PARTICLE_HIT,

    // Fireballs, shards or stars that circle around a figure (ParticleOrbit)
    PARTICLE_ORBIT,

    // Ray from the sky
    PARTICLE_SMITE,

    // Circles of runes above each other
    PARTICLE_SUMMON,

    // Skills of figures (ParticleSkill), the last kind that has a bit in PARTICLE_ALL_BITS
    PARTICLE_SKILL,
    PARTICLE_COUNT,
};

#define PARTICLE_BIT(kind) (1ULL << (kind))

// Kinds whose particles start in the whole height of the area
#define PARTICLE_VOLUME_BITS \
    (PARTICLE_BIT(PARTICLE_FIREFLIES) | PARTICLE_BIT(PARTICLE_DUST) | PARTICLE_BIT(PARTICLE_BUTTERFLIES) | PARTICLE_BIT(PARTICLE_ORBS) \
        | PARTICLE_BIT(PARTICLE_SANDSTORM) | PARTICLE_BIT(PARTICLE_FOG) | PARTICLE_BIT(PARTICLE_MIST) | PARTICLE_BIT(PARTICLE_FLOCK) \
        | PARTICLE_BIT(PARTICLE_SWARM) | PARTICLE_BIT(PARTICLE_POLLEN))

// Kinds that are supposed to look like a closed surface if there are enough particles
#define PARTICLE_COVER_BITS \
    (PARTICLE_BIT(PARTICLE_FIRE) | PARTICLE_BIT(PARTICLE_SMOKE) | PARTICLE_BIT(PARTICLE_GROUND_FIRE))

// Kinds whose light flickers
#define PARTICLE_FLAME_BITS (PARTICLE_BIT(PARTICLE_FIRE) | PARTICLE_BIT(PARTICLE_GROUND_FIRE))

// Kinds that move up to a certain height, the way is shortened if the height of their box is limited
#define PARTICLE_RISING_BITS \
    (PARTICLE_COVER_BITS | PARTICLE_BIT(PARTICLE_MAGIC) | PARTICLE_BIT(PARTICLE_ORBS) | PARTICLE_BIT(PARTICLE_RUNES) | PARTICLE_BIT(PARTICLE_HEALING))

// Kinds that fall from the height to the ground
#define PARTICLE_FALLING_BITS \
    (PARTICLE_BIT(PARTICLE_RAIN) | PARTICLE_BIT(PARTICLE_SNOW) | PARTICLE_BIT(PARTICLE_HAIL) | PARTICLE_BIT(PARTICLE_LEAVES) \
        | PARTICLE_BIT(PARTICLE_ASH))

// Kinds whose particles exist all the time, they don't start + end
#define PARTICLE_ENDLESS_BITS (PARTICLE_BIT(PARTICLE_FLOCK) | PARTICLE_BIT(PARTICLE_SWARM))

// Kinds whose particles of one time always start together
#define PARTICLE_BURST_BITS (PARTICLE_BIT(PARTICLE_SPLASH) | PARTICLE_BIT(PARTICLE_DEBRIS) | PARTICLE_BIT(PARTICLE_EXPLOSION))

// Kinds whose particles have a random color between the two colors, otherwise the color changes during the life time
#define PARTICLE_RANDOM_COLOR_BITS \
    (PARTICLE_BIT(PARTICLE_BUTTERFLIES) | PARTICLE_BIT(PARTICLE_LEAVES) | PARTICLE_BIT(PARTICLE_FLOCK) \
        | PARTICLE_BIT(PARTICLE_SWARM) | PARTICLE_BIT(PARTICLE_POLLEN) | PARTICLE_BIT(PARTICLE_ASH) \
        | PARTICLE_BIT(PARTICLE_DEBRIS))

// Kinds whose particles are kicked up by the steps of a figure
#define PARTICLE_STEP_BITS \
    (PARTICLE_BIT(PARTICLE_FOOTSTEPS) | PARTICLE_BIT(PARTICLE_FOOTSTEPS_MUD) | PARTICLE_BIT(PARTICLE_FOOTSTEPS_SNOW))

// Kinds that can be moved by the wind, everything besides magic, mud + the animals
#define PARTICLE_WIND_BITS \
    (PARTICLE_COVER_BITS | PARTICLE_FALLING_BITS | PARTICLE_BIT(PARTICLE_SPARKS) | PARTICLE_BIT(PARTICLE_FOUNTAIN) \
        | PARTICLE_BIT(PARTICLE_FOOTSTEPS) | PARTICLE_BIT(PARTICLE_FOOTSTEPS_SNOW) \
        | PARTICLE_BIT(PARTICLE_DUST) | PARTICLE_BIT(PARTICLE_ORBS) | PARTICLE_BIT(PARTICLE_SANDSTORM) | PARTICLE_BIT(PARTICLE_FOG) \
        | PARTICLE_BIT(PARTICLE_BUBBLES) | PARTICLE_BIT(PARTICLE_LAVA_POPS) | PARTICLE_BIT(PARTICLE_MIST) | PARTICLE_BIT(PARTICLE_POLLEN) \
        | PARTICLE_BIT(PARTICLE_EXPLOSION))

// Kinds that consist of different things (spell/ParticleSpellCreate.h)
#define PARTICLE_SPELL_BITS (PARTICLE_ALL_BITS & ~((1ULL << PARTICLE_SLASH) - 1ULL))

// Kinds that are cast again + again: life = duration of the whole effect, burst = time between two starts
#define PARTICLE_CAST_BITS \
    (PARTICLE_BIT(PARTICLE_SLASH) | PARTICLE_BIT(PARTICLE_PROJECTILE) | PARTICLE_BIT(PARTICLE_SHIELD) \
        | PARTICLE_BIT(PARTICLE_WARNING) | PARTICLE_BIT(PARTICLE_SHOCKWAVE) | PARTICLE_BIT(PARTICLE_SPIKES) \
        | PARTICLE_BIT(PARTICLE_METEOR) | PARTICLE_BIT(PARTICLE_LEVEL_UP) | PARTICLE_BIT(PARTICLE_TELEPORT) \
        | PARTICLE_BIT(PARTICLE_DEATH) | PARTICLE_BIT(PARTICLE_GATHERING) | PARTICLE_BIT(PARTICLE_HIT) \
        | PARTICLE_BIT(PARTICLE_SMITE) | PARTICLE_BIT(PARTICLE_SUMMON) | PARTICLE_BIT(PARTICLE_SKILL))

// Kinds whose effect happens at a target in front of the figure, all other ones start at the figure
// The skills have their own setting (particle_spell_is_target)
#define PARTICLE_TARGET_BITS \
    (PARTICLE_BIT(PARTICLE_WARNING) | PARTICLE_BIT(PARTICLE_SPIKES) | PARTICLE_BIT(PARTICLE_METEOR) | PARTICLE_BIT(PARTICLE_DEATH) \
        | PARTICLE_BIT(PARTICLE_GATHERING) | PARTICLE_BIT(PARTICLE_HIT) | PARTICLE_BIT(PARTICLE_SMITE) \
        | PARTICLE_BIT(PARTICLE_SUMMON))

// Kinds in the sky, they don't belong to a figure
#define PARTICLE_SKY_BITS (PARTICLE_BIT(PARTICLE_AURORA) | PARTICLE_BIT(PARTICLE_SHOOTING_STARS))
#define PARTICLE_ALL_BITS (~0ULL >> (64 - PARTICLE_COUNT))
static_assert(PARTICLE_COUNT <= 64, "The kinds need a bit in PARTICLE_ALL_BITS");

/**
 * Checks if the particles of a kind fall from the height to the ground, their life time depends on the speed
 *
 * @param int32 kind ParticleKind
 *
 * @return bool
 */
FORCE_INLINE
bool particle_kind_is_falling(int32 kind) NO_EXCEPT
{
    return (PARTICLE_FALLING_BITS >> kind) & 1U;
}

/**
 * Checks if the particles of a kind are kicked up by steps
 *
 * @param int32 kind ParticleKind
 *
 * @return bool
 */
FORCE_INLINE
bool particle_kind_is_step(int32 kind) NO_EXCEPT
{
    return (PARTICLE_STEP_BITS >> kind) & 1U;
}

/**
 * Checks if the particles of a kind exist all the time
 *
 * @param int32 kind ParticleKind
 *
 * @return bool
 */
FORCE_INLINE
bool particle_kind_is_endless(int32 kind) NO_EXCEPT
{
    return (PARTICLE_ENDLESS_BITS >> kind) & 1U;
}

#endif
