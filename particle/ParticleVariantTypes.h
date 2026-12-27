/**
 * Types of the kinds (ParticleEmitterState::variant): leaves, projectiles, auras, states of figures, ...
 *
 * The values are stored in files -> only append
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_VARIANT_TYPES_H
#define COMS_PARTICLE_VARIANT_TYPES_H

#include "../stdlib/Stdlib.h"

// Type of the falling leaves
// The values are stored in files -> only append
enum ParticleLeaf : byte {
    PARTICLE_LEAF_TREE,

    // Single petals + some whole blossoms
    PARTICLE_LEAF_CHERRY_BLOSSOM,
    PARTICLE_LEAF_FLOWER_PETAL,
    PARTICLE_LEAF_COUNT,
};

// Animals of a flock
// The values are stored in files -> only append
enum ParticleFlock : byte {
    PARTICLE_FLOCK_BIRDS,
    PARTICLE_FLOCK_BATS,
    PARTICLE_FLOCK_COUNT,
};

// Insects of a swarm
// The values are stored in files -> only append
enum ParticleSwarm : byte {
    PARTICLE_SWARM_FLIES,
    PARTICLE_SWARM_BEES,
    PARTICLE_SWARM_COUNT,
};

// Projectile
// The values are stored in files -> only append
enum ParticleProjectile : byte {
    PARTICLE_PROJECTILE_FIREBALL,
    PARTICLE_PROJECTILE_ICE,
    PARTICLE_PROJECTILE_ARCANE,
    PARTICLE_PROJECTILE_ARROW,
    PARTICLE_PROJECTILE_POISON,
    PARTICLE_PROJECTILE_LIGHTNING,
    PARTICLE_PROJECTILE_HOLY,
    PARTICLE_PROJECTILE_SHADOW,
    PARTICLE_PROJECTILE_BLOOD,
    PARTICLE_PROJECTILE_WATER,
    PARTICLE_PROJECTILE_ROCK,
    PARTICLE_PROJECTILE_BONE,
    PARTICLE_PROJECTILE_WIND,
    PARTICLE_PROJECTILE_COUNT,
};

// Ray
// The values are stored in files -> only append
enum ParticleBeam : byte {
    PARTICLE_BEAM_MAGIC,
    PARTICLE_BEAM_DRAIN,
    PARTICLE_BEAM_HEALING,
    PARTICLE_BEAM_FIRE,
    PARTICLE_BEAM_FROST,
    PARTICLE_BEAM_LIGHTNING,
    PARTICLE_BEAM_SHADOW,
    PARTICLE_BEAM_COUNT,
};

// Shape of a warning
// The values are stored in files -> only append
enum ParticleWarning : byte {
    PARTICLE_WARNING_CIRCLE,
    PARTICLE_WARNING_CONE,
    PARTICLE_WARNING_LINE,
    PARTICLE_WARNING_COUNT,
};

// Material of the spikes
// The values are stored in files -> only append
enum ParticleSpikes : byte {
    PARTICLE_SPIKES_ICE,
    PARTICLE_SPIKES_ROCK,
    PARTICLE_SPIKES_THORNS,
    PARTICLE_SPIKES_BONES,
    PARTICLE_SPIKES_LAVA,
    PARTICLE_SPIKES_CRYSTAL,
    PARTICLE_SPIKES_COUNT,
};

// Falling weapons
// The values are stored in files -> only append
enum ParticleRain : byte {
    PARTICLE_RAIN_ARROWS,
    PARTICLE_RAIN_ICICLES,
    PARTICLE_RAIN_FIRE,
    PARTICLE_RAIN_SWORDS,
    PARTICLE_RAIN_STARS,
    PARTICLE_RAIN_COUNT,
};

// Aura
// The values are stored in files -> only append
enum ParticleAura : byte {
    PARTICLE_AURA_HOLY,
    PARTICLE_AURA_FIRE,
    PARTICLE_AURA_SHADOW,
    PARTICLE_AURA_FROST,
    PARTICLE_AURA_NATURE,
    PARTICLE_AURA_LIGHTNING,
    PARTICLE_AURA_BLOOD,
    PARTICLE_AURA_COUNT,
};

// State of a figure
// The values are stored in files -> only append
enum ParticleStatus : byte {
    PARTICLE_STATUS_BURNING,
    PARTICLE_STATUS_FROZEN,
    PARTICLE_STATUS_POISONED,
    PARTICLE_STATUS_STUNNED,
    PARTICLE_STATUS_BLESSED,
    PARTICLE_STATUS_CURSED,
    PARTICLE_STATUS_SLEEPING,
    PARTICLE_STATUS_CHARMED,
    PARTICLE_STATUS_BLEEDING,
    PARTICLE_STATUS_SHOCKED,
    PARTICLE_STATUS_ROOTED,
    PARTICLE_STATUS_SILENCED,
    PARTICLE_STATUS_SLOWED,
    PARTICLE_STATUS_HASTED,
    PARTICLE_STATUS_ENRAGED,
    PARTICLE_STATUS_PETRIFIED,
    PARTICLE_STATUS_REGENERATING,
    PARTICLE_STATUS_MARKED,
    PARTICLE_STATUS_CONFUSED,
    PARTICLE_STATUS_BLINDED,
    PARTICLE_STATUS_COUNT,
};

// Rarity of an item
// The values are stored in files -> only append
enum ParticleRarity : byte {
    PARTICLE_RARITY_COMMON,
    PARTICLE_RARITY_UNCOMMON,
    PARTICLE_RARITY_RARE,
    PARTICLE_RARITY_EPIC,
    PARTICLE_RARITY_LEGENDARY,
    PARTICLE_RARITY_COUNT,
};

// End of a figure
// The values are stored in files -> only append
enum ParticleDeath : byte {
    PARTICLE_DEATH_ASH,
    PARTICLE_DEATH_SOUL,
    PARTICLE_DEATH_CUBES,
    PARTICLE_DEATH_COUNT,
};

// Material that is hit
// The values are stored in files -> only append
enum ParticleGathering : byte {
    PARTICLE_GATHERING_WOOD,
    PARTICLE_GATHERING_ORE,
    PARTICLE_GATHERING_HERBS,
    PARTICLE_GATHERING_COUNT,
};

// Things that circle around a figure
// The values are stored in files -> only append
enum ParticleOrbit : byte {
    PARTICLE_ORBIT_FIREBALLS,
    PARTICLE_ORBIT_SHARDS,
    PARTICLE_ORBIT_STARS,
    PARTICLE_ORBIT_SKULLS,
    PARTICLE_ORBIT_SWORDS,
    PARTICLE_ORBIT_BONES,
    PARTICLE_ORBIT_LEAVES,
    PARTICLE_ORBIT_LIGHTNING,
    PARTICLE_ORBIT_COUNT,
};

#endif
