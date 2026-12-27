/**
 * Settings of a particle emitter: kind of the particles, amount, area, look + movement, default settings of every kind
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

// Shape of the area in which the particles start at random positions
enum ParticleArea : byte {
    // Radius = spread
    PARTICLE_AREA_CIRCLE,

    // width x depth around the emitter, rotated with the emitter
    PARTICLE_AREA_BOX,
    PARTICLE_AREA_COUNT,
};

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

// Skills that are too different for the other kinds (ParticleSkill.h)
// The values are stored in files -> only append
enum ParticleSkill : byte {
    // Roots creep to a figure + wind around it
    PARTICLE_SKILL_ENTANGLE,
    // A net falls on a figure, ropes pull it tight
    PARTICLE_SKILL_ENSNARE,
    PARTICLE_SKILL_WEB,
    PARTICLE_SKILL_TENTACLES,
    PARTICLE_SKILL_THORN_LASH,
    PARTICLE_SKILL_CHAINS,
    PARTICLE_SKILL_GRAPPLE,
    // Hands of the dead reach out of the ground
    PARTICLE_SKILL_HANDS,
    PARTICLE_SKILL_TRAP,
    PARTICLE_SKILL_BONE_PRISON,
    // Cracks, slabs, stones that jump with every shock
    PARTICLE_SKILL_EARTHQUAKE,
    // A crack full of lava runs away from the caster
    PARTICLE_SKILL_FISSURE,
    PARTICLE_SKILL_GROUND_SLAM,
    PARTICLE_SKILL_BOULDER,
    PARTICLE_SKILL_STONE_WALL,
    PARTICLE_SKILL_VOLCANO,
    PARTICLE_SKILL_QUAGMIRE,
    PARTICLE_SKILL_FROST_NOVA,
    PARTICLE_SKILL_ICE_WALL,
    PARTICLE_SKILL_BLIZZARD,
    PARTICLE_SKILL_FROZEN_ORB,
    PARTICLE_SKILL_FROST_BREATH,
    PARTICLE_SKILL_TIDAL_WAVE,
    PARTICLE_SKILL_GEYSER,
    PARTICLE_SKILL_WHIRLPOOL,
    // A bubble of water encloses a figure
    PARTICLE_SKILL_WATER_PRISON,
    PARTICLE_SKILL_FLAME_BREATH,
    PARTICLE_SKILL_FIRE_WALL,
    PARTICLE_SKILL_FIRE_NOVA,
    PARTICLE_SKILL_FLAME_PILLAR,
    PARTICLE_SKILL_PHOENIX,
    PARTICLE_SKILL_FIRE_TRAP,
    // Jumps from target to target
    PARTICLE_SKILL_CHAIN_LIGHTNING,
    PARTICLE_SKILL_THUNDERSTORM,
    PARTICLE_SKILL_STATIC_FIELD,
    PARTICLE_SKILL_BALL_LIGHTNING,
    PARTICLE_SKILL_LIGHTNING_STRIKE,
    PARTICLE_SKILL_CONSECRATION,
    PARTICLE_SKILL_HEALING_CIRCLE,
    PARTICLE_SKILL_HAMMER,
    PARTICLE_SKILL_SWORDS,
    PARTICLE_SKILL_ANGEL_WINGS,
    PARTICLE_SKILL_RESURRECTION,
    PARTICLE_SKILL_SANCTUARY,
    // Souls fly out of the ground into the caster
    PARTICLE_SKILL_SOUL_REAP,
    PARTICLE_SKILL_CORPSE_EXPLOSION,
    PARTICLE_SKILL_PLAGUE,
    PARTICLE_SKILL_EVIL_EYE,
    // A skull counts down until two blades hit
    PARTICLE_SKILL_DEATH_MARK,
    PARTICLE_SKILL_VOID_RIFT,
    PARTICLE_SKILL_SMOKE_BOMB,
    PARTICLE_SKILL_TIME_STOP,
    PARTICLE_SKILL_MISSILES,
    PARTICLE_SKILL_LEVITATE,
    PARTICLE_SKILL_POLYMORPH,
    PARTICLE_SKILL_BLADE_STORM,
    PARTICLE_SKILL_CLAWS,
    // Many fast cuts
    PARTICLE_SKILL_FLURRY,
    PARTICLE_SKILL_DASH,
    PARTICLE_SKILL_WAR_CRY,
    PARTICLE_SKILL_KNIVES,
    PARTICLE_SKILL_BOOMERANG,
    PARTICLE_SKILL_GUST,
    PARTICLE_SKILL_TOTEM,
    PARTICLE_SKILL_INSECTS,
    // Healing flowers
    PARTICLE_SKILL_BLOOM,
    // A rune floats above the target + strikes again + again
    PARTICLE_SKILL_BRAND,
    PARTICLE_SKILL_STORM_ORB,
    PARTICLE_SKILL_BALLISTA,
    // Charges in stages, then the whole area explodes
    PARTICLE_SKILL_FLAMEBLAST,
    PARTICLE_SKILL_MINES,
    PARTICLE_SKILL_RAISE_DEAD,
    PARTICLE_SKILL_GOLEM,
    PARTICLE_SKILL_ANIMATE_WEAPON,
    PARTICLE_SKILL_BANNER,
    // Plates of rock around the body, they explode at the end
    PARTICLE_SKILL_MOLTEN_SHELL,
    PARTICLE_SKILL_SIGIL,
    PARTICLE_SKILL_FROST_BOMB,
    PARTICLE_SKILL_EXPLOSIVE_ARROW,
    PARTICLE_SKILL_ROLLING_MAGMA,
    PARTICLE_SKILL_PORTAL,
    PARTICLE_SKILL_MIRROR_IMAGE,
    // Pods swell on the ground until they burst
    PARTICLE_SKILL_TOXIC_PODS,
    PARTICLE_SKILL_MOONFIRE,
    PARTICLE_SKILL_DEATH_GRIP,
    PARTICLE_SKILL_EYE_BEAM,
    PARTICLE_SKILL_METAMORPHOSIS,
    // A dragon flies over the ground + burns it
    PARTICLE_SKILL_DEEP_BREATH,
    PARTICLE_SKILL_ICE_BLOCK,
    PARTICLE_SKILL_KEG_SMASH,
    PARTICLE_SKILL_HOLY_NOVA,
    PARTICLE_SKILL_CHAOS_BOLT,
    // Grows in a figure, smaller seeds fly to the neighbors
    PARTICLE_SKILL_SEED,
    PARTICLE_SKILL_RING_OF_FROST,
    PARTICLE_SKILL_RAVAGER,
    PARTICLE_SKILL_SOLAR_BEAM,
    PARTICLE_SKILL_COUNT,
};

struct ParticleEmitterState {
    byte on;

    // ParticleKind
    byte kind;

    // 1 = the particles only add light, 0 = they cover the background + are lit by the suns
    byte glow;

    // ParticleArea
    byte area;

    // Particles per second, all kinds of PARTICLE_ENDLESS_BITS: number of particles
    f32 rate;

    // [s], rain, snow + hail live until they reach the ground (hail bounces once), leaves: max. time on the ground
    f32 life;

    // Radius of a circle area [world units]
    f32 spread;

    // The particles are visible up to this distance from the area, 0 = has to be resolved by the owner [world units]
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

    union {
        // Max. angle between the start direction and the up axis of the emitter [degrees]
        f32 angle;

        // PARTICLE_SKILL: factor of the diameter of the projectiles + the thickness of the beams, 0 = 1 (particle_skill_scale)
        // The factor of their speed is the speed above
        f32 size_factor;
    };

    // [world units/s^2]
    f32 gravity;

    // Rain, snow, hail, leaves: height of the fall, magic: height of the rise, all kinds of PARTICLE_VOLUME_BITS: height of the area
    // [world units]
    f32 height;

    union {
        // Own wind of the emitter, only used without weather_wind [world units/s]
        f32 wind;

        // PARTICLE_SKILL with a shape: way from the figure to the target, 0 = default of the shape [world units]
        f32 distance;
    };

    union {
        // Direction of the own wind [degrees]
        f32 wind_direction;

        // ParticleAffinity, only for PARTICLE_AFFINITY_BITS
        byte affinity;
    };

    // Distance of the random movement around the path [world units]
    f32 turbulence;

    // All particles of this time start together [s], 0 = continuous, footsteps: time between two steps
    f32 burst;

    // Rounds per second around the emitter
    f32 turns;

    union {
        // Blinks, wing beats or rolls of the leaves per second
        f32 blink;

        // PARTICLE_SKILL with a shape: number of projectiles, attacks, ..., 0 = default of the shape
        f32 parts;
    };

    // Length of the streaks = movement during this time [s], 0 = round particles
    f32 streak;

    // Sides of a box area [world units]
    f32 width;
    f32 depth;

    // Height of the area above the emitter for the kinds that don't use the height above [world units]
    f32 area_height;

    union {
        // The rate is the amount per square meter of the area, the density doesn't depend on the size of the area
        byte per_area;

        // ParticleSkillShape, only for PARTICLE_SKILL
        byte shape;
    };

    // 1 = the wind of the weather moves the particles, 0 = the own wind of the emitter replaces it
    // The kinds of PARTICLE_SPELL_BITS have no wind, 1 = they follow the figure at the position of the emitter
    union {
        byte weather_wind;
        byte is_attached;
    };

    // 1 = the particles light up their surroundings (particle_emitter_lights)
    byte is_illuminating;

    // The state has no free bytes, no kind needs both values
    union {
        // 1 = bubbles in a liquid pop at its surface, 0 = they leave it and rise further
        byte is_surface_limited;

        // ParticleLeaf, only for the falling leaves
        byte leaf;

        // ParticleFlock, only for the flock
        byte flock;

        // ParticleSwarm, only for the swarm
        byte swarm;

        // Type of the kinds with PARTICLE_VARIANT_LOOKS, e.g. ParticleStatus, or ParticleSkill
        byte variant;
    };

    // Box in which the particles live, independent of the area in which they start [world units], 0 = no limit
    // It is centered on the emitter like the area, the height is measured from the emitter
    f32 limit_width;
    f32 limit_depth;
    f32 limit_height;

    // How much the particles follow the wind of the weather (0.0 - 1.0)
    f32 wind_influence;

    // Intensity of the light, a lamp post has 4
    f32 light_brightness;
};

#define PARTICLE_BIT(kind) (1ULL << PARTICLE_##kind)

// Kinds whose particles start in the whole height of the area
#define PARTICLE_VOLUME_BITS \
    (PARTICLE_BIT(FIREFLIES) | PARTICLE_BIT(DUST) | PARTICLE_BIT(BUTTERFLIES) | PARTICLE_BIT(ORBS) \
        | PARTICLE_BIT(SANDSTORM) | PARTICLE_BIT(FOG) | PARTICLE_BIT(MIST) | PARTICLE_BIT(FLOCK) \
        | PARTICLE_BIT(SWARM) | PARTICLE_BIT(POLLEN))

// Kinds that are supposed to look like a closed surface if there are enough particles
#define PARTICLE_COVER_BITS \
    (PARTICLE_BIT(FIRE) | PARTICLE_BIT(SMOKE) | PARTICLE_BIT(GROUND_FIRE))

// Kinds whose light flickers
#define PARTICLE_FLAME_BITS (PARTICLE_BIT(FIRE) | PARTICLE_BIT(GROUND_FIRE))

// Kinds that move up to a certain height, the way is shortened if the height of their box is limited
#define PARTICLE_RISING_BITS \
    (PARTICLE_COVER_BITS | PARTICLE_BIT(MAGIC) | PARTICLE_BIT(ORBS) | PARTICLE_BIT(RUNES) | PARTICLE_BIT(HEALING))

// Kinds that fall from the height to the ground
#define PARTICLE_FALLING_BITS \
    (PARTICLE_BIT(RAIN) | PARTICLE_BIT(SNOW) | PARTICLE_BIT(HAIL) | PARTICLE_BIT(LEAVES) | PARTICLE_BIT(ASH))

// Kinds whose particles exist all the time, they don't start + end
#define PARTICLE_ENDLESS_BITS (PARTICLE_BIT(FLOCK) | PARTICLE_BIT(SWARM))

// Kinds whose particles of one time always start together
#define PARTICLE_BURST_BITS (PARTICLE_BIT(SPLASH) | PARTICLE_BIT(DEBRIS) | PARTICLE_BIT(EXPLOSION))

// Kinds whose particles have a random color between the two colors, otherwise the color changes during the life time
#define PARTICLE_RANDOM_COLOR_BITS \
    (PARTICLE_BIT(BUTTERFLIES) | PARTICLE_BIT(LEAVES) | PARTICLE_BIT(FLOCK) | PARTICLE_BIT(SWARM) | PARTICLE_BIT(POLLEN) \
        | PARTICLE_BIT(ASH) | PARTICLE_BIT(DEBRIS))

// Kinds whose particles are kicked up by the steps of a figure
#define PARTICLE_STEP_BITS \
    (PARTICLE_BIT(FOOTSTEPS) | PARTICLE_BIT(FOOTSTEPS_MUD) | PARTICLE_BIT(FOOTSTEPS_SNOW))

// Kinds that can be moved by the wind, everything besides magic, mud + the animals
#define PARTICLE_WIND_BITS \
    (PARTICLE_COVER_BITS | PARTICLE_FALLING_BITS | PARTICLE_BIT(SPARKS) | PARTICLE_BIT(FOUNTAIN) \
        | PARTICLE_BIT(FOOTSTEPS) | PARTICLE_BIT(FOOTSTEPS_SNOW) \
        | PARTICLE_BIT(DUST) | PARTICLE_BIT(ORBS) | PARTICLE_BIT(SANDSTORM) | PARTICLE_BIT(FOG) \
        | PARTICLE_BIT(BUBBLES) | PARTICLE_BIT(LAVA_POPS) | PARTICLE_BIT(MIST) | PARTICLE_BIT(POLLEN) \
        | PARTICLE_BIT(EXPLOSION))

// Kinds that consist of different things (ParticleSpell.h)
#define PARTICLE_SPELL_BITS (PARTICLE_ALL_BITS & ~((1ULL << PARTICLE_SLASH) - 1ULL))

// Kinds that are cast again + again: life = duration of the whole effect, burst = time between two starts
#define PARTICLE_CAST_BITS \
    (PARTICLE_BIT(SLASH) | PARTICLE_BIT(PROJECTILE) | PARTICLE_BIT(SHIELD) | PARTICLE_BIT(WARNING) | PARTICLE_BIT(SHOCKWAVE) \
        | PARTICLE_BIT(SPIKES) | PARTICLE_BIT(METEOR) | PARTICLE_BIT(LEVEL_UP) | PARTICLE_BIT(TELEPORT) | PARTICLE_BIT(DEATH) \
        | PARTICLE_BIT(GATHERING) | PARTICLE_BIT(HIT) | PARTICLE_BIT(SMITE) | PARTICLE_BIT(SUMMON) | PARTICLE_BIT(SKILL))

// Kinds whose effect happens at a target in front of the figure, all other ones start at the figure
// The skills have their own setting (particle_spell_is_target)
#define PARTICLE_TARGET_BITS \
    (PARTICLE_BIT(WARNING) | PARTICLE_BIT(SPIKES) | PARTICLE_BIT(METEOR) | PARTICLE_BIT(DEATH) | PARTICLE_BIT(GATHERING) \
        | PARTICLE_BIT(HIT) | PARTICLE_BIT(SMITE) | PARTICLE_BIT(SUMMON))

// Kinds in the sky, they don't belong to a figure
#define PARTICLE_SKY_BITS (PARTICLE_BIT(AURORA) | PARTICLE_BIT(SHOOTING_STARS))

#define PARTICLE_ALL_BITS (~0ULL >> (64 - PARTICLE_COUNT))

// Default settings of every kind, index = ParticleKind
// on, kind, glow, area, rate, life, spread, range, size start + end, color start + end, opacity, brightness, variation,
// speed, angle, gravity, height, wind, wind_direction, turbulence, burst, turns, blink, streak,
// width, depth, area_height, per_area, weather_wind, is_illuminating, is_surface_limited,
// limit_width, limit_depth, limit_height, wind_influence, light_brightness
static const ParticleEmitterState PARTICLE_DEFAULTS[PARTICLE_COUNT] = {
    {
        1, PARTICLE_FIRE, 1, 0, 70.0f, 0.9f, 0.15f, 60.0f, 0.16f, 0.03f, 0xFFD070, 0xE03A10, 0.7f, 1.5f, 0.4f,
        0.9f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.06f, 0.0f, 0.0f, 0.0f, 0.0f, 4.0f, 4.0f, 0.0f, 0, 1, 1, 0, 0.0f, 0.0f, 0.0f, 0.25f, 4.0f
    },
    {
        1, PARTICLE_SMOKE, 0, 0, 14.0f, 4.0f, 0.15f, 80.0f, 0.2f, 0.9f, 0xA0A0A0, 0xD8D8D8, 0.35f, 1.5f, 0.4f,
        0.7f, 0.0f, 0.0f, 1.0f, 0.25f, 0.0f, 0.15f, 0.0f, 0.0f, 0.0f, 0.0f, 4.0f, 4.0f, 0.0f, 0, 1, 0, 0, 0.0f, 0.0f, 0.0f, 1.0f, 2.0f
    },
    {
        1, PARTICLE_SPARKS, 1, 0, 40.0f, 0.9f, 0.05f, 50.0f, 0.03f, 0.01f, 0xFFE6A0, 0xFF6A1E, 1.0f, 3.0f, 0.5f,
        3.5f, 70.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.03f, 4.0f, 4.0f, 0.0f, 0, 1, 1, 0, 0.0f, 0.0f, 0.0f, 0.5f, 2.0f
    },
    {
        1, PARTICLE_FOUNTAIN, 0, 0, 300.0f, 1.2f, 0.05f, 80.0f, 0.04f, 0.08f, 0xB4DCF8, 0xE4F4FF, 0.6f, 2.0f, 0.2f,
        5.5f, 12.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.02f, 4.0f, 4.0f, 0.0f, 0, 1, 0, 0, 0.0f, 0.0f, 0.0f, 0.2f, 2.0f
    },
    {
        1, PARTICLE_MAGIC, 1, 0, 40.0f, 2.5f, 0.8f, 60.0f, 0.07f, 0.02f, 0xA070FF, 0x40D0FF, 0.8f, 1.2f, 0.3f,
        1.0f, 0.0f, 0.0f, 1.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.4f, 0.0f, 0.0f, 4.0f, 4.0f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f
    },
    {
        1, PARTICLE_RAIN, 0, 0, 1500.0f, 1.0f, 12.0f, 60.0f, 0.018f, 0.018f, 0xC8DCF0, 0xC8DCF0, 0.7f, 2.0f, 0.2f,
        12.0f, 0.0f, 0.0f, 12.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.05f, 24.0f, 24.0f, 0.0f, 0, 1, 0, 0, 0.0f, 0.0f, 0.0f, 0.3f, 2.0f
    },
    {
        1, PARTICLE_SNOW, 0, 0, 150.0f, 1.0f, 12.0f, 60.0f, 0.04f, 0.04f, 0xFFFFFF, 0xFFFFFF, 0.9f, 1.5f, 0.4f,
        1.2f, 0.0f, 0.0f, 8.0f, 0.3f, 0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 24.0f, 24.0f, 0.0f, 0, 1, 0, 0, 0.0f, 0.0f, 0.0f, 0.9f, 2.0f
    },
    {
        1, PARTICLE_FIREFLIES, 1, 0, 8.0f, 6.0f, 5.0f, 60.0f, 0.05f, 0.05f, 0xD8FF70, 0x90E040, 1.0f, 2.5f, 0.3f,
        1.0f, 0.0f, 0.0f, 2.0f, 0.0f, 0.0f, 0.8f, 0.0f, 0.0f, 0.6f, 0.0f, 10.0f, 10.0f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.6f
    },
    {
        1, PARTICLE_DUST, 0, 0, 20.0f, 8.0f, 4.0f, 40.0f, 0.02f, 0.02f, 0xD8C8A8, 0xD8C8A8, 0.5f, 1.5f, 0.4f,
        1.0f, 0.0f, 0.0f, 3.0f, 0.1f, 0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 8.0f, 8.0f, 0.0f, 0, 1, 0, 0, 0.0f, 0.0f, 0.0f, 1.0f, 2.0f
    },
    {
        1, PARTICLE_BUTTERFLIES, 0, PARTICLE_AREA_BOX, 2.5f, 14.0f, 5.0f, 50.0f, 0.09f, 0.09f, 0xFF9A2E, 0x5AB4FF, 1.0f, 1.6f, 0.4f,
        1.2f, 0.0f, 0.0f, 1.5f, 0.0f, 0.0f, 1.2f, 0.0f, 0.0f, 5.0f, 0.0f, 10.0f, 10.0f, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_ORBS, 1, PARTICLE_AREA_BOX, 4.0f, 5.0f, 5.0f, 60.0f, 0.16f, 0.1f, 0xFFE08A, 0xFF9AE0, 0.9f, 1.5f, 0.5f,
        0.15f, 0.0f, 0.0f, 1.5f, 0.0f, 0.0f, 0.25f, 0.0f, 0.0f, 0.3f, 0.0f, 10.0f, 10.0f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.3f, 1.5f
    },
    {
        1, PARTICLE_GROUND_FIRE, 1, PARTICLE_AREA_BOX, 10.0f, 1.2f, 5.0f, 80.0f, 0.5f, 0.15f, 0xFFB840, 0xD82808, 0.8f, 1.6f, 0.6f,
        1.6f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.2f, 0.0f, 0.0f, 0.0f, 0.0f, 10.0f, 10.0f, 0.0f, 1, 1, 1, 0, 0.0f, 0.0f, 0.0f, 0.25f, 5.0f
    },
    {
        1, PARTICLE_HAIL, 0, 0, 800.0f, 1.0f, 12.0f, 60.0f, 0.035f, 0.035f, 0xE8F2FA, 0xE8F2FA, 1.0f, 2.0f, 0.6f,
        15.0f, 0.0f, 0.0f, 12.0f, 1.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.004f, 24.0f, 24.0f, 0.0f, 0, 1, 0, 0, 0.0f, 0.0f, 0.0f, 0.3f, 2.0f
    },
    {
        1, PARTICLE_SANDSTORM, 0, 0, 2000.0f, 1.8f, 12.0f, 80.0f, 0.9f, 1.8f, 0xE8C48A, 0xD8AC70, 0.9f, 1.8f, 0.5f,
        11.0f, 0.0f, 0.0f, 5.0f, 0.0f, 90.0f, 0.4f, 0.0f, 0.0f, 0.0f, 0.03f, 24.0f, 24.0f, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 1.0f, 2.0f
    },
    {
        1, PARTICLE_FOG, 0, PARTICLE_AREA_BOX, 6.0f, 14.0f, 8.0f, 80.0f, 2.0f, 3.0f, 0xECE6DA, 0xECE6DA, 0.35f, 1.5f, 0.5f,
        0.05f, 0.0f, 0.0f, 1.0f, 0.2f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 16.0f, 16.0f, 0.0f, 0, 1, 0, 0, 0.0f, 0.0f, 0.0f, 0.15f, 2.0f
    },
    {
        1, PARTICLE_BUBBLES, 0, 0, 12.0f, 8.0f, 0.3f, 50.0f, 0.03f, 0.05f, 0xD8F0FF, 0xF4FCFF, 0.8f, 1.8f, 0.8f,
        0.45f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.12f, 0.0f, 0.0f, 0.0f, 0.0f, 4.0f, 4.0f, 0.0f, 0, 1, 0, 1, 0.0f, 0.0f, 0.0f, 0.5f, 2.0f
    },
    {
        1, PARTICLE_LEAVES, 0, 0, 6.0f, 6.0f, 4.0f, 60.0f, 0.08f, 0.08f, 0x8FA83A, 0xC8641E, 1.0f, 1.5f, 0.5f,
        0.9f, 0.0f, 0.0f, 5.0f, 0.3f, 0.0f, 0.45f, 0.0f, 0.0f, 0.6f, 0.0f, 8.0f, 8.0f, 0.0f, 0, 1, 0, 0, 0.0f, 0.0f, 0.0f, 0.6f, 2.0f
    },
    {
        1, PARTICLE_FOOTSTEPS, 0, 0, 80.0f, 0.9f, 0.08f, 40.0f, 0.08f, 0.26f, 0xA88E6A, 0xC4B08C, 0.9f, 1.5f, 0.5f,
        1.5f, 75.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 4.0f, 4.0f, 0.0f, 0, 1, 0, 0, 0.0f, 0.0f, 0.0f, 0.3f, 2.0f
    },
    {
        1, PARTICLE_FOOTSTEPS_MUD, 0, 0, 60.0f, 0.8f, 0.09f, 40.0f, 0.022f, 0.018f, 0x4A3420, 0x6A4E32, 1.0f, 1.2f, 0.9f,
        2.1f, 65.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 0.6f, 0.0f, 0.0f, 0.02f, 4.0f, 4.0f, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_FOOTSTEPS_SNOW, 0, 0, 90.0f, 0.9f, 0.09f, 40.0f, 0.09f, 0.2f, 0xF2F5FA, 0xFFFFFF, 0.95f, 1.5f, 0.7f,
        1.7f, 65.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 0.6f, 0.0f, 0.0f, 0.0f, 4.0f, 4.0f, 0.0f, 0, 1, 0, 0, 0.0f, 0.0f, 0.0f, 0.4f, 2.0f
    },
    {
        1, PARTICLE_SPLASH, 0, 0, 60.0f, 1.1f, 0.15f, 50.0f, 0.03f, 0.02f, 0xBFE0F0, 0xE8F6FF, 0.85f, 1.6f, 0.3f,
        2.8f, 40.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 1.2f, 0.0f, 0.0f, 0.025f, 4.0f, 4.0f, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_DRIPS, 0, 0, 1.5f, 1.2f, 1.0f, 40.0f, 0.03f, 0.03f, 0xBFE0F0, 0xE8F6FF, 0.9f, 1.6f, 0.5f,
        1.2f, 60.0f, 9.81f, 3.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.03f, 4.0f, 4.0f, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_LAVA_POPS, 1, 0, 1.5f, 1.4f, 1.0f, 70.0f, 0.07f, 0.05f, 0xFFC040, 0xFF5010, 1.0f, 3.0f, 0.5f,
        4.0f, 30.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.03f, 4.0f, 4.0f, 0.0f, 0, 1, 1, 0, 0.0f, 0.0f, 0.0f, 0.5f, 2.5f
    },
    {
        1, PARTICLE_MIST, 0, PARTICLE_AREA_BOX, 40.0f, 2.6f, 1.0f, 60.0f, 0.35f, 0.9f, 0xE4F0F8, 0xF4FAFF, 0.22f, 1.5f, 0.5f,
        0.5f, 60.0f, 9.81f, 0.4f, 0.0f, 0.0f, 0.2f, 0.0f, 0.0f, 0.0f, 0.03f, 2.0f, 1.0f, 0.0f, 0, 1, 0, 0, 0.0f, 0.0f, 0.0f, 0.4f, 2.0f
    },
    {
        1, PARTICLE_FLOCK, 0, 0, 14.0f, 1.0f, 6.0f, 110.0f, 0.3f, 0.3f, 0x2C2C34, 0x4A4644, 1.0f, 1.2f, 0.4f,
        5.0f, 0.0f, 0.0f, 7.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.6f, 0.0f, 12.0f, 12.0f, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_SWARM, 0, 0, 40.0f, 1.0f, 0.6f, 40.0f, 0.014f, 0.014f, 0x1C1A18, 0x2E2A24, 1.0f, 1.0f, 0.5f,
        1.6f, 0.0f, 0.0f, 1.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 9.0f, 0.0f, 1.2f, 1.2f, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_POLLEN, 0, PARTICLE_AREA_BOX, 10.0f, 9.0f, 5.0f, 45.0f, 0.045f, 0.045f, 0xFFFFFF, 0xFFF6D0, 0.9f, 1.5f, 0.5f,
        0.2f, 0.0f, 0.0f, 3.0f, 0.3f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 10.0f, 10.0f, 0.0f, 0, 1, 0, 0, 0.0f, 0.0f, 0.0f, 0.8f, 2.0f
    },
    {
        1, PARTICLE_ASH, 0, 0, 70.0f, 1.0f, 8.0f, 60.0f, 0.035f, 0.035f, 0x6A6664, 0xFF7A20, 0.95f, 1.3f, 0.6f,
        0.7f, 0.0f, 0.0f, 6.0f, 0.3f, 0.0f, 0.5f, 0.0f, 0.0f, 1.5f, 0.0f, 16.0f, 16.0f, 0.0f, 0, 1, 0, 0, 0.0f, 0.0f, 0.0f, 0.8f, 2.0f
    },
    {
        1, PARTICLE_PORTAL, 1, 0, 120.0f, 2.2f, 1.2f, 70.0f, 0.05f, 0.015f, 0x9A50FF, 0x50C8FF, 0.9f, 1.6f, 0.4f,
        1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 2.4f, 2.4f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f
    },
    {
        1, PARTICLE_RUNES, 1, 0, 18.0f, 2.4f, 1.5f, 60.0f, 0.035f, 0.015f, 0xFFC860, 0xFF8A30, 0.9f, 1.5f, 0.4f,
        1.0f, 0.0f, 0.0f, 1.2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.05f, 0.4f, 0.0f, 3.0f, 3.0f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f
    },
    {
        1, PARTICLE_LIGHTNING, 1, 0, 1.6f, 0.28f, 0.6f, 90.0f, 0.035f, 0.03f, 0xE8F0FF, 0x80A8FF, 1.0f, 3.0f, 0.4f,
        1.0f, 0.0f, 0.0f, 3.0f, 0.0f, 0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 1.2f, 1.2f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 5.0f
    },
    {
        1, PARTICLE_HEALING, 1, 0, 16.0f, 1.8f, 0.5f, 50.0f, 0.075f, 0.05f, 0x70FF90, 0xC8FFB0, 0.95f, 1.4f, 0.4f,
        1.0f, 0.0f, 0.0f, 1.7f, 0.0f, 0.0f, 0.06f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f
    },
    {
        1, PARTICLE_DEBRIS, 0, 0, 25.0f, 2.0f, 0.12f, 50.0f, 0.05f, 0.05f, 0x7A7470, 0x9A948C, 1.0f, 1.5f, 0.8f,
        2.4f, 75.0f, 9.81f, 0.3f, 0.0f, 0.0f, 0.0f, 2.1f, 0.0f, 0.0f, 0.0f, 4.0f, 4.0f, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_EXPLOSION, 1, 0, 55.0f, 3.2f, 0.1f, 110.0f, 0.45f, 1.1f, 0xFFE090, 0xE8480C, 0.95f, 2.4f, 0.5f,
        7.0f, 90.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 3.7f, 0.0f, 0.0f, 0.03f, 4.0f, 4.0f, 0.0f, 0, 1, 1, 0, 0.0f, 0.0f, 0.0f, 0.7f, 6.0f
    },
    {
        1, PARTICLE_SLASH, 1, 0, 24.0f, 0.5f, 1.7f, 70.0f, 0.03f, 0.01f, 0xFFFFFF, 0x70B8FF, 0.95f, 2.4f, 0.4f, 1.0f, 0.0f, 9.81f, 1.1f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.03f,
        3.4f, 3.4f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_PROJECTILE, 1, 0, 60.0f, 1.8f, 0.2f, 70.0f, 0.16f, 0.05f, 0xFFD070, 0xFF5010, 0.95f, 2.2f, 0.4f, 8.0f, 0.0f, 9.81f, 6.0f, 0.0f, 0.0f, 0.0f, 2.0f, 0.0f, 0.0f, 0.03f,
        0.4f, 0.4f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 4.0f
    },
    {
        1, PARTICLE_BEAM, 1, 0, 30.0f, 0.8f, 0.25f, 70.0f, 0.09f, 0.03f, 0xA0E0FF, 0x4070FF, 0.95f, 2.2f, 0.4f, 1.0f, 0.0f, 9.81f, 6.0f, 0.0f, 0.0f, 0.1f, 0.0f, 0.8f, 0.0f, 0.03f,
        0.5f, 0.5f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 4.0f
    },
    {
        1, PARTICLE_SHIELD, 1, 0, 16.0f, 1.2f, 1.25f, 70.0f, 0.03f, 0.01f, 0xA0D8FF, 0x3888FF, 0.85f, 1.6f, 0.4f, 1.0f, 0.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 1.6f, 0.0f, 0.0f, 0.03f,
        2.5f, 2.5f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f
    },
    {
        1, PARTICLE_WARNING, 1, 0, 30.0f, 2.4f, 2.5f, 70.0f, 0.12f, 0.05f, 0xFF6030, 0xFF2010, 0.95f, 1.8f, 0.4f, 3.0f, 0.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 2.8f, 0.0f, 0.0f, 0.03f,
        5.0f, 5.0f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_SHOCKWAVE, 1, 0, 28.0f, 1.3f, 3.0f, 70.0f, 0.16f, 0.5f, 0xFFE8B0, 0xC8A880, 0.95f, 1.8f, 0.4f, 2.5f, 0.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 2.0f, 0.0f, 0.0f, 0.03f,
        6.0f, 6.0f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_SPIKES, 1, 0, 22.0f, 2.8f, 2.0f, 70.0f, 0.16f, 0.04f, 0xE8F8FF, 0x68B0F0, 0.95f, 1.6f, 0.4f, 3.0f, 0.0f, 9.81f, 1.3f, 0.0f, 0.0f, 0.0f, 3.4f, 0.0f, 0.0f, 0.03f,
        4.0f, 4.0f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f
    },
    {
        1, PARTICLE_METEOR, 1, 0, 40.0f, 3.4f, 1.8f, 110.0f, 0.45f, 0.9f, 0xFFE090, 0xE8480C, 0.95f, 2.4f, 0.4f, 6.0f, 0.0f, 9.81f, 10.0f, 0.0f, 0.0f, 0.0f, 4.0f, 0.0f, 0.0f, 0.03f,
        3.6f, 3.6f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 6.0f
    },
    {
        1, PARTICLE_ARROW_RAIN, 1, 0, 16.0f, 1.2f, 2.4f, 70.0f, 0.05f, 0.05f, 0xE8DCC0, 0xFFB060, 0.95f, 1.4f, 0.3f, 15.0f, 0.0f, 9.81f, 9.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.03f,
        4.8f, 4.8f, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_AURA, 1, 0, 22.0f, 1.4f, 0.9f, 70.0f, 0.07f, 0.03f, 0xFFF0B0, 0xFFC040, 0.95f, 1.8f, 0.4f, 1.0f, 0.0f, 9.81f, 1.4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.12f, 0.6f, 0.03f,
        1.8f, 1.8f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_STATUS, 1, 0, 26.0f, 1.0f, 0.38f, 70.0f, 0.12f, 0.04f, 0xFFD070, 0xF04810, 0.95f, 1.8f, 0.4f, 1.0f, 0.0f, 9.81f, 1.75f, 0.0f, 0.0f, 0.0f, 0.0f, 0.45f, 0.0f, 0.03f,
        0.76f, 0.76f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_LOOT, 1, 0, 14.0f, 1.6f, 0.35f, 70.0f, 0.035f, 0.01f, 0xFFFFFF, 0xD0D8E0, 0.95f, 1.9f, 0.4f, 1.0f, 0.0f, 9.81f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.1f, 0.5f, 0.03f,
        0.7f, 0.7f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.5f
    },
    {
        1, PARTICLE_LEVEL_UP, 1, 0, 50.0f, 2.6f, 0.9f, 70.0f, 0.05f, 0.02f, 0xFFF6C0, 0xFFC030, 0.95f, 2.4f, 0.4f, 1.0f, 0.0f, 9.81f, 4.0f, 0.0f, 0.0f, 0.0f, 3.4f, 0.0f, 0.0f, 0.03f,
        1.8f, 1.8f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 6.0f
    },
    {
        1, PARTICLE_TELEPORT, 1, 0, 180.0f, 3.6f, 0.8f, 70.0f, 0.045f, 0.02f, 0xC0F0FF, 0x6060FF, 0.95f, 2.0f, 0.4f, 1.0f, 0.0f, 9.81f, 1.75f, 0.0f, 0.0f, 0.0f, 4.2f, 0.0f, 0.0f, 0.03f,
        1.6f, 1.6f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 4.0f
    },
    {
        1, PARTICLE_DEATH, 1, 0, 160.0f, 3.2f, 0.4f, 70.0f, 0.05f, 0.03f, 0x8C8480, 0xFF7020, 0.95f, 1.6f, 0.4f, 1.0f, 0.0f, 9.81f, 1.75f, 0.0f, 0.0f, 0.0f, 3.8f, 0.0f, 0.0f, 0.03f,
        0.8f, 0.8f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_GATHERING, 1, 0, 18.0f, 0.9f, 0.1f, 70.0f, 0.035f, 0.03f, 0xD8AC70, 0x8C6034, 0.95f, 2.0f, 0.4f, 3.0f, 0.0f, 9.81f, 0.9f, 0.0f, 0.0f, 0.0f, 1.1f, 0.0f, 0.0f, 0.03f,
        0.2f, 0.2f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f
    },
    {
        1, PARTICLE_GLITTER, 1, 0, 9.0f, 1.1f, 0.8f, 70.0f, 0.13f, 0.05f, 0xFFFFFF, 0xFFE890, 0.95f, 2.4f, 0.4f, 1.0f, 0.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.03f,
        1.6f, 1.6f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.6f
    },
    {
        1, PARTICLE_WISPS, 1, 0, 5.0f, 1.3f, 2.6f, 70.0f, 0.09f, 0.02f, 0xD8FFE8, 0x50C8FF, 0.95f, 2.4f, 0.4f, 0.9f, 0.0f, 9.81f, 1.6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.03f,
        5.2f, 5.2f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f
    },
    {
        1, PARTICLE_AURORA, 1, 0, 64.0f, 1.0f, 20.0f, 120.0f, 0.9f, 0.9f, 0x50FFA0, 0x8060FF, 0.7f, 1.8f, 0.4f, 1.0f, 0.0f, 9.81f, 20.0f, 0.0f, 0.0f, 4.0f, 0.0f, 0.0f, 0.12f, 0.03f,
        40.0f, 40.0f, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_SHOOTING_STARS, 1, 0, 1.0f, 0.8f, 12.0f, 120.0f, 0.05f, 0.02f, 0xFFFFFF, 0xA0C8FF, 0.95f, 3.0f, 0.4f, 22.0f, 0.0f, 9.81f, 18.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.03f,
        24.0f, 24.0f, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_CORRUPTION, 1, 0, 14.0f, 3.2f, 2.4f, 70.0f, 0.11f, 0.55f, 0x8030C0, 0x180820, 0.95f, 1.4f, 0.4f, 1.0f, 0.0f, 9.81f, 0.6f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.15f, 0.03f,
        4.8f, 4.8f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f
    },
    {
        1, PARTICLE_LIGHT_RAYS, 1, 0, 7.0f, 6.0f, 2.2f, 70.0f, 0.55f, 0.02f, 0xFFF4D0, 0xFFE0A0, 0.3f, 1.5f, 0.4f, 1.0f, 0.0f, 9.81f, 5.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.07f, 0.03f,
        4.4f, 4.4f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 1.2f
    },
    {
        1, PARTICLE_STONES, 1, 0, 6.0f, 2.0f, 1.5f, 70.0f, 0.16f, 0.02f, 0x80E8FF, 0x4080FF, 0.95f, 2.0f, 0.4f, 1.0f, 0.0f, 9.81f, 1.3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.05f, 0.35f, 0.03f,
        3.0f, 3.0f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f
    },
    {
        1, PARTICLE_BLACK_HOLE, 1, 0, 70.0f, 1.6f, 1.7f, 70.0f, 0.4f, 0.02f, 0xFFC070, 0x8040FF, 0.95f, 2.2f, 0.4f, 1.0f, 0.0f, 9.81f, 1.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.25f, 0.0f, 0.03f,
        3.4f, 3.4f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f
    },
    {
        1, PARTICLE_WHIRLWIND, 0, 0, 150.0f, 1.6f, 1.1f, 70.0f, 0.12f, 0.3f, 0xD8C8A8, 0xB09C78, 0.55f, 1.4f, 0.4f, 1.0f, 0.0f, 9.81f, 4.2f, 0.0f, 0.0f, 0.0f, 0.0f, 1.1f, 0.0f, 0.03f,
        2.2f, 2.2f, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        1, PARTICLE_HIT, 1, 0, 16.0f, 0.45f, 0.1f, 70.0f, 0.03f, 0.01f, 0xFFFFFF, 0xFFC040, 0.95f, 3.0f, 0.4f, 4.5f, 0.0f, 9.81f, 1.1f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.03f,
        0.2f, 0.2f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f
    },
    {
        1, PARTICLE_ORBIT, 1, 0, 3.0f, 0.5f, 1.0f, 70.0f, 0.12f, 0.03f, 0xFFD070, 0xFF5010, 0.95f, 2.2f, 0.4f, 1.0f, 0.0f, 9.81f, 1.1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 0.0f, 0.03f,
        2.0f, 2.0f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f
    },
    {
        1, PARTICLE_SMITE, 1, 0, 36.0f, 2.0f, 1.4f, 110.0f, 0.05f, 0.02f, 0xFFFFE0, 0xFFD050, 0.95f, 2.6f, 0.4f, 4.0f, 0.0f, 9.81f, 12.0f, 0.0f, 0.0f, 0.0f, 2.8f, 0.0f, 0.0f, 0.03f,
        2.8f, 2.8f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 7.0f
    },
    {
        1, PARTICLE_SUMMON, 1, 0, 24.0f, 4.2f, 1.8f, 70.0f, 0.04f, 0.02f, 0xFF70A0, 0xA020FF, 0.95f, 2.0f, 0.4f, 1.0f, 0.0f, 9.81f, 2.6f, 0.0f, 0.0f, 0.0f, 4.6f, 0.12f, 0.0f, 0.03f,
        3.6f, 3.6f, 0.0f, 0, 0, 1, 0, 0.0f, 0.0f, 0.0f, 0.0f, 4.0f
    },
    {
        1, PARTICLE_SKILL, 0, 0, 9.0f, 5.0f, 1.8f, 70.0f, 0.1f, 0.1f, 0x6C4E2C, 0x4C6428, 0.95f, 1.9f, 0.4f, 1.0f, 1.0f, 9.81f, 1.4f, 0.0f, 0.0f, 0.0f, 5.6f, 0.0f, 0.0f, 0.03f,
        3.6f, 3.6f, 0.0f, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f
    },
};
static_assert(PARTICLE_COUNT <= 64, "The kinds need a bit in PARTICLE_ALL_BITS");

// Settings that depend on the type of the leaves, the area + wind stay the same
struct ParticleLeafLook {
    f32 rate;
    f32 size;
    uint32 color_start;
    uint32 color_end;
    f32 speed;
    f32 turbulence;
    f32 blink;
};

// Index = ParticleLeaf, the first one has the values of PARTICLE_DEFAULTS
static const ParticleLeafLook PARTICLE_LEAF_LOOKS[PARTICLE_LEAF_COUNT] = {
    {6.0f, 0.08f, 0x8FA83A, 0xC8641E, 0.9f, 0.45f, 0.6f},
    {18.0f, 0.05f, 0xFFB4CE, 0xFFE4EC, 0.6f, 0.35f, 0.9f},
    {10.0f, 0.055f, 0xB8142E, 0xF06A8C, 0.65f, 0.35f, 0.7f},
};

/**
 * Changes the kind of the particles, the look + movement start with the default settings of the new kind
 *
 * @param ParticleEmitterState* state   Settings
 * @param int32                 kind    ParticleKind
 *
 * @return void
 */
inline
void particle_emitter_state_kind_set(ParticleEmitterState* const state, int32 kind) NO_EXCEPT
{
    if (kind < 0 || kind >= PARTICLE_COUNT) {
        return;
    }

    const byte on = state->on;
    *state = PARTICLE_DEFAULTS[kind];
    state->on = on;
}

// Colors of a type
struct ParticleVariantLook {
    // ParticleKind
    byte kind;
    byte variant;
    uint32 color_start;
    uint32 color_end;
};

// The first type of a kind has the values of PARTICLE_DEFAULTS
static const ParticleVariantLook PARTICLE_VARIANT_LOOKS[] = {
    {PARTICLE_PROJECTILE, PARTICLE_PROJECTILE_FIREBALL, 0xFFD070, 0xFF5010},
    {PARTICLE_PROJECTILE, PARTICLE_PROJECTILE_ICE, 0xE8F8FF, 0x70B8FF},
    {PARTICLE_PROJECTILE, PARTICLE_PROJECTILE_ARCANE, 0xE0A0FF, 0x8040FF},
    {PARTICLE_PROJECTILE, PARTICLE_PROJECTILE_ARROW, 0xE8DCC0, 0xC8B890},
    {PARTICLE_PROJECTILE, PARTICLE_PROJECTILE_POISON, 0xC8FF60, 0x40B820},
    {PARTICLE_PROJECTILE, PARTICLE_PROJECTILE_LIGHTNING, 0xF0F8FF, 0x60A0FF},
    {PARTICLE_PROJECTILE, PARTICLE_PROJECTILE_HOLY, 0xFFFFE0, 0xFFC848},
    {PARTICLE_PROJECTILE, PARTICLE_PROJECTILE_SHADOW, 0xC070FF, 0x401080},
    {PARTICLE_PROJECTILE, PARTICLE_PROJECTILE_BLOOD, 0xFF5050, 0x900818},
    {PARTICLE_PROJECTILE, PARTICLE_PROJECTILE_WATER, 0xC8F0FF, 0x3090F0},
    {PARTICLE_PROJECTILE, PARTICLE_PROJECTILE_ROCK, 0xB0A08C, 0x685848},
    {PARTICLE_PROJECTILE, PARTICLE_PROJECTILE_BONE, 0xF0E8D0, 0xB0A888},
    {PARTICLE_PROJECTILE, PARTICLE_PROJECTILE_WIND, 0xF0FFF8, 0xA0E0D0},
    {PARTICLE_BEAM, PARTICLE_BEAM_MAGIC, 0xA0E0FF, 0x4070FF},
    {PARTICLE_BEAM, PARTICLE_BEAM_DRAIN, 0xFF5060, 0xA00830},
    {PARTICLE_BEAM, PARTICLE_BEAM_HEALING, 0xD0FFB0, 0x40E070},
    {PARTICLE_BEAM, PARTICLE_BEAM_FIRE, 0xFFD070, 0xFF4810},
    {PARTICLE_BEAM, PARTICLE_BEAM_FROST, 0xF0FAFF, 0x70B8FF},
    {PARTICLE_BEAM, PARTICLE_BEAM_LIGHTNING, 0xF4F8FF, 0x70A0FF},
    {PARTICLE_BEAM, PARTICLE_BEAM_SHADOW, 0xC070FF, 0x4010A0},
    {PARTICLE_WARNING, PARTICLE_WARNING_CIRCLE, 0xFF6030, 0xFF2010},
    {PARTICLE_WARNING, PARTICLE_WARNING_CONE, 0xFF6030, 0xFF2010},
    {PARTICLE_WARNING, PARTICLE_WARNING_LINE, 0xFF6030, 0xFF2010},
    {PARTICLE_SPIKES, PARTICLE_SPIKES_ICE, 0xE8F8FF, 0x68B0F0},
    {PARTICLE_SPIKES, PARTICLE_SPIKES_ROCK, 0xA89880, 0x685848},
    {PARTICLE_SPIKES, PARTICLE_SPIKES_THORNS, 0x7CA048, 0x3C4A20},
    {PARTICLE_SPIKES, PARTICLE_SPIKES_BONES, 0xF0E8D0, 0xB8AC90},
    {PARTICLE_SPIKES, PARTICLE_SPIKES_LAVA, 0xFFB040, 0xE03808},
    {PARTICLE_SPIKES, PARTICLE_SPIKES_CRYSTAL, 0xE8C0FF, 0x9040FF},
    {PARTICLE_ARROW_RAIN, PARTICLE_RAIN_ARROWS, 0xE8DCC0, 0xFFB060},
    {PARTICLE_ARROW_RAIN, PARTICLE_RAIN_ICICLES, 0xE8F8FF, 0x80C0FF},
    {PARTICLE_ARROW_RAIN, PARTICLE_RAIN_FIRE, 0xFFD070, 0xFF5010},
    {PARTICLE_ARROW_RAIN, PARTICLE_RAIN_SWORDS, 0xFFF8D8, 0xFFC850},
    {PARTICLE_ARROW_RAIN, PARTICLE_RAIN_STARS, 0xF0F0FF, 0x80A0FF},
    {PARTICLE_AURA, PARTICLE_AURA_HOLY, 0xFFF0B0, 0xFFC040},
    {PARTICLE_AURA, PARTICLE_AURA_FIRE, 0xFFC050, 0xFF4010},
    {PARTICLE_AURA, PARTICLE_AURA_SHADOW, 0xB060FF, 0x5010A0},
    {PARTICLE_AURA, PARTICLE_AURA_FROST, 0xE8F8FF, 0x70B8FF},
    {PARTICLE_AURA, PARTICLE_AURA_NATURE, 0xD0FF90, 0x50C040},
    {PARTICLE_AURA, PARTICLE_AURA_LIGHTNING, 0xF0F8FF, 0x60A0FF},
    {PARTICLE_AURA, PARTICLE_AURA_BLOOD, 0xFF6060, 0xB01020},
    {PARTICLE_STATUS, PARTICLE_STATUS_BURNING, 0xFFD070, 0xF04810},
    {PARTICLE_STATUS, PARTICLE_STATUS_FROZEN, 0xF0FAFF, 0x80C0FF},
    {PARTICLE_STATUS, PARTICLE_STATUS_POISONED, 0xB8FF50, 0x38A818},
    {PARTICLE_STATUS, PARTICLE_STATUS_STUNNED, 0xFFF080, 0xFFC020},
    {PARTICLE_STATUS, PARTICLE_STATUS_BLESSED, 0xFFF4C0, 0xFFD060},
    {PARTICLE_STATUS, PARTICLE_STATUS_CURSED, 0xC070FF, 0x501080},
    {PARTICLE_STATUS, PARTICLE_STATUS_SLEEPING, 0xD0E4FF, 0x80A8FF},
    {PARTICLE_STATUS, PARTICLE_STATUS_CHARMED, 0xFF90C0, 0xFF3078},
    {PARTICLE_STATUS, PARTICLE_STATUS_BLEEDING, 0xE02028, 0x800810},
    {PARTICLE_STATUS, PARTICLE_STATUS_SHOCKED, 0xF0F8FF, 0x60A0FF},
    {PARTICLE_STATUS, PARTICLE_STATUS_ROOTED, 0x8C6C40, 0x5C7830},
    {PARTICLE_STATUS, PARTICLE_STATUS_SILENCED, 0xE0C0FF, 0x9060E0},
    {PARTICLE_STATUS, PARTICLE_STATUS_SLOWED, 0xA0D0FF, 0x4070C0},
    {PARTICLE_STATUS, PARTICLE_STATUS_HASTED, 0xFFF8B0, 0xFFC030},
    {PARTICLE_STATUS, PARTICLE_STATUS_ENRAGED, 0xFF7040, 0xE01008},
    {PARTICLE_STATUS, PARTICLE_STATUS_PETRIFIED, 0xA8A49C, 0x706C64},
    {PARTICLE_STATUS, PARTICLE_STATUS_REGENERATING, 0xD0FFB0, 0x40E070},
    {PARTICLE_STATUS, PARTICLE_STATUS_MARKED, 0xFF6040, 0xE01818},
    {PARTICLE_STATUS, PARTICLE_STATUS_CONFUSED, 0xFFB0F0, 0x90D0FF},
    {PARTICLE_STATUS, PARTICLE_STATUS_BLINDED, 0x605870, 0x181420},
    {PARTICLE_LOOT, PARTICLE_RARITY_COMMON, 0xFFFFFF, 0xD0D8E0},
    {PARTICLE_LOOT, PARTICLE_RARITY_UNCOMMON, 0xA0FF90, 0x30D040},
    {PARTICLE_LOOT, PARTICLE_RARITY_RARE, 0x90C8FF, 0x2878FF},
    {PARTICLE_LOOT, PARTICLE_RARITY_EPIC, 0xE0A0FF, 0xA030FF},
    {PARTICLE_LOOT, PARTICLE_RARITY_LEGENDARY, 0xFFE090, 0xFF8010},
    {PARTICLE_DEATH, PARTICLE_DEATH_ASH, 0x8C8480, 0xFF7020},
    {PARTICLE_DEATH, PARTICLE_DEATH_SOUL, 0xE0FFF8, 0x60D0FF},
    {PARTICLE_DEATH, PARTICLE_DEATH_CUBES, 0x8898A8, 0x5C6470},
    {PARTICLE_GATHERING, PARTICLE_GATHERING_WOOD, 0xD8AC70, 0x8C6034},
    {PARTICLE_GATHERING, PARTICLE_GATHERING_ORE, 0xFFE8A0, 0xFF8020},
    {PARTICLE_GATHERING, PARTICLE_GATHERING_HERBS, 0xA8D850, 0x508828},
    {PARTICLE_ORBIT, PARTICLE_ORBIT_FIREBALLS, 0xFFD070, 0xFF5010},
    {PARTICLE_ORBIT, PARTICLE_ORBIT_SHARDS, 0xE8F8FF, 0x70B8FF},
    {PARTICLE_ORBIT, PARTICLE_ORBIT_STARS, 0xFFF4B0, 0xFFB830},
    {PARTICLE_ORBIT, PARTICLE_ORBIT_SKULLS, 0xC8FFD8, 0x40C080},
    {PARTICLE_ORBIT, PARTICLE_ORBIT_SWORDS, 0xF0F4FF, 0x90B0E0},
    {PARTICLE_ORBIT, PARTICLE_ORBIT_BONES, 0xF0E8D0, 0xB8AC90},
    {PARTICLE_ORBIT, PARTICLE_ORBIT_LEAVES, 0x9CCC50, 0x50862C},
    {PARTICLE_ORBIT, PARTICLE_ORBIT_LIGHTNING, 0xF4F8FF, 0x70A0FF},
};

// Place of a skill: around the figure that uses it, at a target in front of it or from the figure forwards
enum ParticleSkillPlace : byte {
    PARTICLE_SKILL_PLACE_FIGURE,
    PARTICLE_SKILL_PLACE_TARGET,
    PARTICLE_SKILL_PLACE_FORWARD,
};

// How a skill is delivered, the same skill can have different ones (e.g. because of a modification of the player)
// The emitter is always the figure that uses the skill, stored in the maps -> new ones have to be added at the end
enum ParticleSkillShape : byte {
    // The own effect of the skill
    PARTICLE_SHAPE_OWN,
    PARTICLE_SHAPE_PROJECTILE,

    // Several ones next to each other to the same target
    PARTICLE_SHAPE_VOLLEY,
    PARTICLE_SHAPE_SKY_PROJECTILE,
    PARTICLE_SHAPE_BEAM,
    PARTICLE_SHAPE_CONE,

    // Whole circle around the target
    PARTICLE_SHAPE_SKY_AREA,
    PARTICLE_SHAPE_GROUND_AREA,

    // Across the direction of the figure
    PARTICLE_SHAPE_WALL,

    // Runs over the ground from the figure to the target
    PARTICLE_SHAPE_LINE,
    PARTICLE_SHAPE_FAN,
    PARTICLE_SHAPE_SHIELD,

    // Single attacks into all directions around the figure at the same time
    PARTICLE_SHAPE_RING_ATTACKS,
    PARTICLE_SHAPE_TARGET,

    // Single hits at random places around the target
    PARTICLE_SHAPE_SCATTER,

    // The same as the shapes above but nothing flies, the element runs over the ground
    PARTICLE_SHAPE_GROUND_PROJECTILE,
    PARTICLE_SHAPE_GROUND_VOLLEY,
    PARTICLE_SHAPE_GROUND_BEAM,
    PARTICLE_SHAPE_GROUND_CONE,
    PARTICLE_SHAPE_GROUND_FAN,
    PARTICLE_SHAPE_GROUND_RING,

    // Stays on the ground behind the figure
    PARTICLE_SHAPE_TRAIL,

    // Circle on the ground that spreads out from the figure
    PARTICLE_SHAPE_NOVA,

    // Surrounds the figure on the ground until it is turned off, nothing stays behind the figure
    PARTICLE_SHAPE_AURA,
    PARTICLE_SHAPE_COUNT,
};

// Settings of a shape, they replace the ones of the skill
struct ParticleShapeLook {
    // Duration, 0 = the one of the skill [s]
    f32 life;

    // Radius of the area or of one hit, 0 = the one of the skill [world units]
    f32 spread;

    // Fall or height of the parts [world units]
    f32 height;

    // Radius of a projectile [world units]
    f32 size;

    // Values for distance + parts = 0
    f32 distance;
    int32 parts;
};

// Index = ParticleSkillShape
static const ParticleShapeLook PARTICLE_SHAPE_LOOKS[PARTICLE_SHAPE_COUNT] = {
    {},
    {2.8f, 1.2f, 1.5f, 0.2f, 7.0f, 1},
    {3.4f, 0.8f, 1.5f, 0.15f, 7.0f, 5},
    {2.8f, 1.9f, 8.0f, 0.34f, 7.0f, 1},
    {3.0f, 0.8f, 1.5f, 0.12f, 7.0f, 1},
    {2.8f, 0.8f, 1.5f, 0.16f, 5.0f, 1},
    {4.2f, 2.8f, 8.0f, 0.18f, 7.0f, 16},
    {3.6f, 2.8f, 1.9f, 0.18f, 7.0f, 9},
    {5.0f, 3.2f, 2.2f, 0.18f, 4.0f, 13},
    {3.4f, 1.3f, 1.3f, 0.16f, 7.0f, 9},
    {2.8f, 0.7f, 1.5f, 0.15f, 6.0f, 7},
    {5.0f, 1.25f, 1.75f, 0.14f, 1.0f, 12},
    {4.0f, 0.9f, 1.5f, 0.15f, 3.5f, 8},
    {0.0f, 0.0f, 1.8f, 0.18f, 6.0f, 1},
    {4.8f, 3.2f, 6.0f, 0.18f, 7.0f, 7},
    {2.8f, 1.2f, 1.5f, 0.2f, 7.0f, 1},
    {3.4f, 0.8f, 1.3f, 0.16f, 7.0f, 5},
    {3.2f, 0.9f, 1.1f, 0.16f, 7.0f, 1},
    {3.2f, 0.8f, 1.5f, 0.16f, 5.0f, 5},
    {3.0f, 0.7f, 1.3f, 0.15f, 6.0f, 7},
    {3.6f, 0.9f, 1.3f, 0.15f, 4.5f, 8},
    {5.0f, 0.8f, 0.7f, 0.16f, 6.0f, 1},
    {3.4f, 0.8f, 1.3f, 0.16f, 4.5f, 5},
    {6.0f, 2.4f, 0.65f, 0.12f, 1.0f, 10},
};

// What a skill consists of, the shapes are built with it
enum ParticleElement : byte {
    PARTICLE_ELEMENT_FIRE,
    PARTICLE_ELEMENT_ICE,
    PARTICLE_ELEMENT_LIGHTNING,
    PARTICLE_ELEMENT_HOLY,
    PARTICLE_ELEMENT_SHADOW,
    PARTICLE_ELEMENT_NATURE,
    PARTICLE_ELEMENT_POISON,
    PARTICLE_ELEMENT_WATER,
    PARTICLE_ELEMENT_BLOOD,
    PARTICLE_ELEMENT_ARCANE,
    PARTICLE_ELEMENT_WIND,

    // Matter, these ones don't glow
    PARTICLE_ELEMENT_EARTH,
    PARTICLE_ELEMENT_BONE,
    PARTICLE_ELEMENT_ARROWS,
    PARTICLE_ELEMENT_BLADES,
};

// Index = ParticleSkill
static const byte PARTICLE_SKILL_ELEMENTS[PARTICLE_SKILL_COUNT] = {
    PARTICLE_ELEMENT_NATURE, // Entangle
    PARTICLE_ELEMENT_NATURE, // Ensnare
    PARTICLE_ELEMENT_WATER, // Web
    PARTICLE_ELEMENT_SHADOW, // Tentacles
    PARTICLE_ELEMENT_NATURE, // Thorn lash
    PARTICLE_ELEMENT_ARCANE, // Chains
    PARTICLE_ELEMENT_BLADES, // Grapple
    PARTICLE_ELEMENT_SHADOW, // Hands
    PARTICLE_ELEMENT_BLADES, // Trap
    PARTICLE_ELEMENT_BONE, // Bone prison
    PARTICLE_ELEMENT_EARTH, // Earthquake
    PARTICLE_ELEMENT_FIRE, // Fissure
    PARTICLE_ELEMENT_EARTH, // Ground slam
    PARTICLE_ELEMENT_EARTH, // Boulder
    PARTICLE_ELEMENT_EARTH, // Stone wall
    PARTICLE_ELEMENT_FIRE, // Volcano
    PARTICLE_ELEMENT_EARTH, // Quagmire
    PARTICLE_ELEMENT_ICE, // Frost nova
    PARTICLE_ELEMENT_ICE, // Ice wall
    PARTICLE_ELEMENT_ICE, // Blizzard
    PARTICLE_ELEMENT_ICE, // Frozen orb
    PARTICLE_ELEMENT_ICE, // Frost breath
    PARTICLE_ELEMENT_WATER, // Tidal wave
    PARTICLE_ELEMENT_WATER, // Geyser
    PARTICLE_ELEMENT_WATER, // Whirlpool
    PARTICLE_ELEMENT_WATER, // Water prison
    PARTICLE_ELEMENT_FIRE, // Flame breath
    PARTICLE_ELEMENT_FIRE, // Fire wall
    PARTICLE_ELEMENT_FIRE, // Fire nova
    PARTICLE_ELEMENT_FIRE, // Flame pillar
    PARTICLE_ELEMENT_FIRE, // Phoenix
    PARTICLE_ELEMENT_FIRE, // Fire trap
    PARTICLE_ELEMENT_LIGHTNING, // Chain lightning
    PARTICLE_ELEMENT_LIGHTNING, // Thunderstorm
    PARTICLE_ELEMENT_LIGHTNING, // Static field
    PARTICLE_ELEMENT_LIGHTNING, // Ball lightning
    PARTICLE_ELEMENT_LIGHTNING, // Lightning strike
    PARTICLE_ELEMENT_HOLY, // Consecration
    PARTICLE_ELEMENT_HOLY, // Healing circle
    PARTICLE_ELEMENT_HOLY, // Hammer
    PARTICLE_ELEMENT_BLADES, // Swords
    PARTICLE_ELEMENT_HOLY, // Angel wings
    PARTICLE_ELEMENT_HOLY, // Resurrection
    PARTICLE_ELEMENT_HOLY, // Sanctuary
    PARTICLE_ELEMENT_SHADOW, // Soul reap
    PARTICLE_ELEMENT_BLOOD, // Corpse explosion
    PARTICLE_ELEMENT_POISON, // Plague
    PARTICLE_ELEMENT_SHADOW, // Evil eye
    PARTICLE_ELEMENT_SHADOW, // Death mark
    PARTICLE_ELEMENT_SHADOW, // Void rift
    PARTICLE_ELEMENT_SHADOW, // Smoke bomb
    PARTICLE_ELEMENT_ARCANE, // Time stop
    PARTICLE_ELEMENT_ARCANE, // Missiles
    PARTICLE_ELEMENT_ARCANE, // Levitate
    PARTICLE_ELEMENT_ARCANE, // Polymorph
    PARTICLE_ELEMENT_BLADES, // Blade storm
    PARTICLE_ELEMENT_BLOOD, // Claws
    PARTICLE_ELEMENT_BLADES, // Flurry
    PARTICLE_ELEMENT_WIND, // Dash
    PARTICLE_ELEMENT_WIND, // War cry
    PARTICLE_ELEMENT_BLADES, // Knives
    PARTICLE_ELEMENT_BLADES, // Boomerang
    PARTICLE_ELEMENT_WIND, // Gust
    PARTICLE_ELEMENT_FIRE, // Totem
    PARTICLE_ELEMENT_POISON, // Insects
    PARTICLE_ELEMENT_NATURE, // Bloom
    PARTICLE_ELEMENT_ARCANE, // Brand
    PARTICLE_ELEMENT_LIGHTNING, // Storm orb
    PARTICLE_ELEMENT_ARROWS, // Ballista
    PARTICLE_ELEMENT_FIRE, // Flameblast
    PARTICLE_ELEMENT_FIRE, // Mines
    PARTICLE_ELEMENT_BONE, // Raise dead
    PARTICLE_ELEMENT_EARTH, // Golem
    PARTICLE_ELEMENT_BLADES, // Animate weapon
    PARTICLE_ELEMENT_BLADES, // Banner
    PARTICLE_ELEMENT_FIRE, // Molten shell
    PARTICLE_ELEMENT_ARCANE, // Sigil
    PARTICLE_ELEMENT_ICE, // Frost bomb
    PARTICLE_ELEMENT_ARROWS, // Explosive arrow
    PARTICLE_ELEMENT_FIRE, // Rolling magma
    PARTICLE_ELEMENT_ARCANE, // Portal
    PARTICLE_ELEMENT_ARCANE, // Mirror image
    PARTICLE_ELEMENT_POISON, // Toxic pods
    PARTICLE_ELEMENT_ARCANE, // Moonfire
    PARTICLE_ELEMENT_SHADOW, // Death grip
    PARTICLE_ELEMENT_FIRE, // Eye beam
    PARTICLE_ELEMENT_FIRE, // Metamorphosis
    PARTICLE_ELEMENT_FIRE, // Deep breath
    PARTICLE_ELEMENT_ICE, // Ice block
    PARTICLE_ELEMENT_WATER, // Keg smash
    PARTICLE_ELEMENT_HOLY, // Holy nova
    PARTICLE_ELEMENT_FIRE, // Chaos bolt
    PARTICLE_ELEMENT_SHADOW, // Seed
    PARTICLE_ELEMENT_ICE, // Ring of frost
    PARTICLE_ELEMENT_BLADES, // Ravager
    PARTICLE_ELEMENT_HOLY, // Solar beam
};

// Damage or magic of a skill, it replaces the original one (e.g. because of a modification of the player)
// Stored in the maps -> new ones have to be added at the end
enum ParticleAffinity : byte {
    // The original one of the skill
    PARTICLE_AFFINITY_OWN,
    PARTICLE_AFFINITY_FIRE,
    PARTICLE_AFFINITY_WATER,
    PARTICLE_AFFINITY_EARTH,
    PARTICLE_AFFINITY_LIGHTNING,
    PARTICLE_AFFINITY_POISON,
    PARTICLE_AFFINITY_HOLY,
    PARTICLE_AFFINITY_PHYSICAL,
    PARTICLE_AFFINITY_ARCANE,
    PARTICLE_AFFINITY_PLANT,
    PARTICLE_AFFINITY_CORRUPT,
    PARTICLE_AFFINITY_COUNT,
};

struct ParticleAffinityLook {
    // ParticleElement of which the parts consist
    byte element;

    // 1 = it consists of light, it lights up its surroundings
    byte glow;
    uint32 color_start;
    uint32 color_end;
};

// Index = ParticleAffinity
static const ParticleAffinityLook PARTICLE_AFFINITY_LOOKS[PARTICLE_AFFINITY_COUNT] = {
    {},
    {PARTICLE_ELEMENT_FIRE, 1, 0xFFD868, 0xFF4808},
    {PARTICLE_ELEMENT_WATER, 1, 0xD8F6FF, 0x1C78D8},
    {PARTICLE_ELEMENT_EARTH, 0, 0xA08A68, 0x5E4A34},
    {PARTICLE_ELEMENT_LIGHTNING, 1, 0xF4F8FF, 0x6090FF},
    {PARTICLE_ELEMENT_POISON, 1, 0xC8F040, 0x4C9410},
    {PARTICLE_ELEMENT_HOLY, 1, 0xFFFFE8, 0xFFD060},
    {PARTICLE_ELEMENT_BLADES, 0, 0xE8ECF4, 0x8C94A4},
    {PARTICLE_ELEMENT_ARCANE, 1, 0xECC0FF, 0x7030FF},
    {PARTICLE_ELEMENT_NATURE, 0, 0x8CC848, 0x3E6A24},
    {PARTICLE_ELEMENT_SHADOW, 1, 0xE04090, 0x5A0A4C},
};

// Light of the scenery of a skill that doesn't have one without the affinity [world units]
#define PARTICLE_AFFINITY_LIGHT_REACH 10.0f

// Settings of a skill, all other ones are the ones of PARTICLE_DEFAULTS
struct ParticleSkillLook {
    // 1 = the skill consists of light, it lights up its surroundings
    byte glow;

    // ParticleSkillPlace
    byte place;

    // 1 = it belongs to the body of a figure
    byte has_figure;
    uint32 color_start;
    uint32 color_end;

    // Duration + time between two casts [s]
    f32 life;
    f32 burst;

    // Radius of the area, height or length (PARTICLE_SKILL_PLACE_FORWARD) [world units]
    f32 spread;
    f32 height;

    // Number of the main parts, e.g. roots
    f32 rate;

    // [world units]
    f32 size;

    // Radius of the scenery the skill lights up, 0 = only the lights of its parts (particle_spell_scenery_light) [world units]
    f32 light_reach;
};

// Index = ParticleSkill, the first one has the values of PARTICLE_DEFAULTS
static const ParticleSkillLook PARTICLE_SKILL_LOOKS[PARTICLE_SKILL_COUNT] = {
    {0, PARTICLE_SKILL_PLACE_TARGET, 1, 0x6C4E2C, 0x4C6428, 5.0f, 5.6f, 1.8f, 1.4f, 9.0f, 0.1f, 0.0f},
    {0, PARTICLE_SKILL_PLACE_TARGET, 1, 0xC8A870, 0x8C6C40, 5.0f, 5.6f, 1.5f, 1.75f, 6.0f, 0.045f, 0.0f},
    {0, PARTICLE_SKILL_PLACE_TARGET, 1, 0xF4F4F8, 0xC8CCD8, 5.0f, 5.6f, 2.0f, 1.75f, 22.0f, 0.02f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xD080FF, 0x6020A0, 6.0f, 6.6f, 1.9f, 2.0f, 8.0f, 0.2f, 0.0f},
    {0, PARTICLE_SKILL_PLACE_FORWARD, 0, 0x7CA048, 0x3C4A20, 1.4f, 2.2f, 0.5f, 4.0f, 8.0f, 0.11f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 1, 0xD0A0FF, 0x7030E0, 5.0f, 5.6f, 1.8f, 1.75f, 6.0f, 0.09f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFE0A0, 0xFF9030, 2.0f, 2.8f, 0.5f, 6.0f, 8.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 1, 0x80FFB0, 0x208050, 5.0f, 5.6f, 1.7f, 0.9f, 14.0f, 0.2f, 0.0f},
    {0, PARTICLE_SKILL_PLACE_TARGET, 1, 0xA8B0BC, 0x60666E, 4.0f, 4.6f, 0.6f, 1.0f, 8.0f, 0.07f, 0.0f},
    {0, PARTICLE_SKILL_PLACE_TARGET, 1, 0xF0E8D0, 0xB8AC90, 5.0f, 5.6f, 1.2f, 2.3f, 12.0f, 0.17f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFC070, 0xFF6020, 5.0f, 5.6f, 3.2f, 1.0f, 70.0f, 0.3f, 12.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFE080, 0xFF4808, 3.0f, 3.8f, 0.8f, 7.0f, 14.0f, 0.12f, 14.0f},
    {0, PARTICLE_SKILL_PLACE_FORWARD, 0, 0x9C8C74, 0x5C4E40, 2.2f, 3.0f, 1.0f, 5.0f, 30.0f, 0.28f, 0.0f},
    {0, PARTICLE_SKILL_PLACE_FORWARD, 0, 0x9C9080, 0x60564A, 3.2f, 4.0f, 0.9f, 8.0f, 46.0f, 0.3f, 0.0f},
    {0, PARTICLE_SKILL_PLACE_TARGET, 0, 0x9A9084, 0x6C645C, 6.0f, 7.0f, 2.4f, 2.0f, 30.0f, 0.4f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFD060, 0xFF3808, 7.0f, 7.6f, 1.6f, 2.4f, 50.0f, 0.12f, 20.0f},
    {0, PARTICLE_SKILL_PLACE_TARGET, 0, 0x8C7448, 0x3C2E1C, 6.0f, 6.8f, 2.6f, 0.5f, 22.0f, 0.16f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 0, 0xF0FAFF, 0x70B8FF, 2.6f, 3.4f, 3.0f, 0.9f, 60.0f, 0.16f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF0FAFF, 0x70B8FF, 5.0f, 5.8f, 2.6f, 2.2f, 14.0f, 0.42f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF0F8FF, 0x80B8FF, 6.0f, 6.6f, 3.0f, 4.5f, 150.0f, 0.018f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF0FAFF, 0x70B8FF, 3.0f, 3.8f, 0.35f, 7.0f, 70.0f, 0.07f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF0FAFF, 0x70B8FF, 2.4f, 3.2f, 0.5f, 4.5f, 170.0f, 0.05f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xC8F4FF, 0x2080D0, 3.2f, 4.0f, 2.6f, 8.0f, 20.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xE0F8FF, 0x3890E0, 3.6f, 4.4f, 1.0f, 5.0f, 180.0f, 0.035f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF0FCFF, 0x2070C0, 6.0f, 6.6f, 2.4f, 1.0f, 60.0f, 0.04f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 1, 0xD0F4FF, 0x3088E0, 5.0f, 5.8f, 1.15f, 1.9f, 20.0f, 0.05f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFE080, 0xFF4008, 2.4f, 3.2f, 0.5f, 4.5f, 190.0f, 0.1f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFD060, 0xF03808, 5.0f, 5.6f, 2.6f, 1.7f, 150.0f, 0.26f, 16.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 0, 0xFFD060, 0xFF4008, 1.4f, 2.2f, 3.4f, 0.9f, 100.0f, 0.34f, 20.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFD868, 0xFF4808, 3.0f, 3.8f, 0.9f, 5.0f, 80.0f, 0.3f, 24.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFE890, 0xFF4808, 3.0f, 3.8f, 1.5f, 8.0f, 80.0f, 0.22f, 20.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFD060, 0xFF4808, 4.0f, 4.8f, 2.2f, 1.0f, 40.0f, 0.34f, 16.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF4F8FF, 0x70A0FF, 1.4f, 2.2f, 1.6f, 8.0f, 5.0f, 0.05f, 16.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF4F8FF, 0x70A0FF, 6.0f, 6.6f, 3.0f, 5.0f, 70.0f, 0.07f, 28.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF4F0FF, 0x8080FF, 5.0f, 5.6f, 2.2f, 1.2f, 7.0f, 0.03f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF4F8FF, 0x70A0FF, 3.4f, 4.0f, 0.32f, 7.0f, 6.0f, 0.03f, 12.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF4F8FF, 0x70A0FF, 1.6f, 2.4f, 1.6f, 8.0f, 40.0f, 0.1f, 28.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 0, 0xFFFFD8, 0xFFC040, 6.0f, 6.6f, 2.8f, 1.2f, 40.0f, 0.1f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xE0FFC8, 0x40E070, 6.0f, 6.6f, 2.4f, 1.6f, 36.0f, 0.1f, 12.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFFFE0, 0xFFC848, 2.4f, 3.2f, 1.6f, 4.0f, 40.0f, 0.1f, 20.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFFFE8, 0xFFD060, 3.6f, 4.4f, 1.6f, 3.0f, 8.0f, 0.16f, 12.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xFFFFF0, 0xFFD870, 5.0f, 5.6f, 1.5f, 1.75f, 14.0f, 0.1f, 12.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xFFFFE8, 0xFFD060, 4.5f, 5.2f, 0.9f, 6.0f, 40.0f, 0.1f, 24.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xFFF8D8, 0xFFC850, 6.0f, 6.6f, 2.3f, 2.4f, 24.0f, 0.1f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xE0FFF0, 0x40D890, 4.0f, 4.8f, 3.0f, 1.0f, 9.0f, 0.3f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFF6040, 0xB01018, 2.6f, 3.4f, 2.0f, 1.0f, 80.0f, 0.07f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xD0F060, 0x5C8C18, 6.0f, 6.6f, 2.4f, 1.8f, 40.0f, 0.06f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFC060, 0xC01030, 4.5f, 5.2f, 1.1f, 2.9f, 10.0f, 0.1f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 1, 0xFF5048, 0xB00820, 3.4f, 4.2f, 1.1f, 1.75f, 30.0f, 0.1f, 12.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xE090FF, 0x6018E0, 5.0f, 5.8f, 1.3f, 3.0f, 60.0f, 0.03f, 14.0f},
    {0, PARTICLE_SKILL_PLACE_FIGURE, 1, 0x8C8894, 0x4C4856, 4.0f, 4.8f, 2.0f, 1.4f, 60.0f, 0.7f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 0, 0xFFF0C0, 0xD0A040, 5.0f, 5.8f, 2.6f, 2.4f, 80.0f, 0.1f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF0C0FF, 0x9040FF, 1.8f, 2.6f, 1.2f, 7.0f, 6.0f, 0.09f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF0D0FF, 0xA060FF, 5.0f, 5.6f, 1.8f, 1.8f, 34.0f, 0.11f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 1, 0xFFC0F0, 0xB060FF, 2.2f, 3.0f, 0.9f, 1.5f, 50.0f, 0.3f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xF8FAFF, 0x90B0E0, 4.0f, 4.6f, 1.8f, 1.7f, 4.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 0, 0xFFC0A0, 0xE02010, 0.9f, 1.7f, 1.0f, 1.2f, 22.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xF8FCFF, 0x70A8F0, 1.6f, 2.4f, 1.4f, 1.15f, 8.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xE0F4FF, 0x4090FF, 1.2f, 2.0f, 0.35f, 6.0f, 40.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xFFD080, 0xE03010, 1.8f, 2.6f, 3.0f, 1.5f, 4.0f, 0.1f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xF0F4FF, 0x90A8D0, 1.8f, 2.6f, 3.0f, 1.2f, 16.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF0FFE8, 0x60C890, 2.2f, 2.8f, 1.6f, 7.0f, 8.0f, 0.3f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF0FFFC, 0xA0D8D0, 1.6f, 2.4f, 1.0f, 6.0f, 22.0f, 0.07f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFE0A0, 0xFF8030, 8.0f, 8.4f, 2.6f, 1.6f, 14.0f, 0.1f, 0.0f},
    {0, PARTICLE_SKILL_PLACE_TARGET, 1, 0x3C3420, 0x6C7428, 5.0f, 5.6f, 1.4f, 1.9f, 260.0f, 0.012f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 0, 0xF0FFD0, 0x60E070, 6.0f, 6.6f, 2.4f, 1.4f, 60.0f, 0.1f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF0F4FF, 0x8070FF, 6.0f, 6.6f, 2.0f, 2.2f, 3.0f, 0.035f, 12.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF4F8FF, 0x70A0FF, 6.0f, 6.6f, 2.4f, 3.0f, 4.0f, 0.045f, 16.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFE8B0, 0xD09040, 7.0f, 7.6f, 0.9f, 7.0f, 20.0f, 0.09f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFE080, 0xFF4008, 4.2f, 5.0f, 2.6f, 1.5f, 60.0f, 0.6f, 26.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFD868, 0xFF5010, 4.5f, 5.2f, 2.4f, 1.0f, 9.0f, 0.11f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xA0FFC0, 0x309060, 7.0f, 7.6f, 2.2f, 1.6f, 5.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFE0A0, 0xFF9030, 7.0f, 7.8f, 1.8f, 2.8f, 15.0f, 0.1f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF0D8FF, 0x9060FF, 6.0f, 6.6f, 2.1f, 1.8f, 5.0f, 0.22f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFE090, 0xC02818, 7.0f, 7.6f, 2.8f, 2.8f, 18.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xFFD868, 0xFF4808, 4.5f, 5.2f, 1.05f, 1.75f, 46.0f, 0.15f, 16.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xD8FF90, 0x50C020, 3.6f, 4.4f, 2.4f, 2.6f, 36.0f, 0.2f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF0FAFF, 0x70B8FF, 4.0f, 4.8f, 2.4f, 1.2f, 20.0f, 0.26f, 16.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFE080, 0xFF5010, 3.0f, 3.8f, 1.7f, 6.0f, 4.0f, 0.16f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFD860, 0xFF4008, 3.4f, 4.2f, 0.9f, 8.0f, 60.0f, 0.3f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xC0F0FF, 0x3070FF, 6.0f, 6.8f, 1.3f, 2.8f, 90.0f, 0.13f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xE8E0FF, 0x8078FF, 6.0f, 6.6f, 1.8f, 1.75f, 90.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xD8FF70, 0x609818, 4.6f, 5.4f, 2.3f, 1.0f, 9.0f, 0.26f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF4F8FF, 0x7088FF, 3.6f, 4.4f, 1.1f, 4.6f, 50.0f, 0.1f, 22.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xE0C0FF, 0x6828D8, 2.2f, 3.0f, 0.6f, 6.0f, 50.0f, 0.85f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF0FFA0, 0x58D818, 3.2f, 4.0f, 0.8f, 5.5f, 110.0f, 0.05f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xE8FF90, 0x50C818, 6.0f, 6.8f, 1.7f, 1.75f, 50.0f, 0.1f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFE080, 0xFF4808, 4.6f, 5.4f, 1.0f, 9.0f, 130.0f, 0.34f, 24.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xF0FAFF, 0x70B8FF, 5.0f, 5.8f, 1.0f, 1.75f, 18.0f, 0.2f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFE088, 0xF08020, 4.0f, 4.8f, 1.7f, 5.5f, 90.0f, 0.42f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 0, 0xFFFFE8, 0xFFC848, 1.6f, 2.4f, 3.4f, 1.4f, 48.0f, 0.1f, 24.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF0FFA0, 0x40C818, 1.8f, 2.6f, 1.3f, 7.5f, 60.0f, 0.3f, 16.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 1, 0xE8A0FF, 0x7020D0, 4.0f, 4.8f, 2.8f, 1.75f, 9.0f, 0.17f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF0FAFF, 0x70B8FF, 6.0f, 6.8f, 2.6f, 0.9f, 60.0f, 0.17f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF8FAFF, 0x90A8E0, 5.0f, 5.6f, 1.5f, 1.2f, 4.0f, 0.26f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFFFD0, 0xFFB028, 5.0f, 5.8f, 1.8f, 5.4f, 18.0f, 0.45f, 28.0f},
};

/**
 * Does a spell happen at a target in front of the figure that uses it?
 *
 * @param int32 kind    ParticleKind
 * @param int32 variant Type
 *
 * @return bool
 */
inline
bool particle_spell_is_target(int32 kind, int32 variant) NO_EXCEPT
{
    if (kind == PARTICLE_SKILL) {
        return variant >= 0 && variant < PARTICLE_SKILL_COUNT && PARTICLE_SKILL_LOOKS[variant].place == PARTICLE_SKILL_PLACE_TARGET;
    }

    return (PARTICLE_TARGET_BITS >> kind) & 1U;
}

/**
 * Radius of the scenery a spell lights up
 *
 * @param int32 kind        ParticleKind
 * @param int32 variant     Type
 * @param int32 affinity    ParticleAffinity, only for PARTICLE_SKILL
 *
 * @return f32 0 = it only has the lights of its parts [world units]
 */
inline
f32 particle_spell_light_reach(int32 kind, int32 variant, int32 affinity = PARTICLE_AFFINITY_OWN) NO_EXCEPT
{
    switch (kind) {
        case PARTICLE_SKILL: {
                const f32 reach = variant >= 0 && variant < PARTICLE_SKILL_COUNT ? PARTICLE_SKILL_LOOKS[variant].light_reach : 0.0f;
                if (!affinity || affinity >= PARTICLE_AFFINITY_COUNT) {
                    return reach;
                }

                return PARTICLE_AFFINITY_LOOKS[affinity].glow ? oms_max(reach, PARTICLE_AFFINITY_LIGHT_REACH) : 0.0f;
            }
        case PARTICLE_METEOR: return 26.0f;
        case PARTICLE_SMITE: return 24.0f;
        case PARTICLE_LEVEL_UP: return 16.0f;
        case PARTICLE_SUMMON: return 14.0f;
        case PARTICLE_BLACK_HOLE: return 14.0f;
        case PARTICLE_PROJECTILE: return 12.0f;
        case PARTICLE_SHOCKWAVE: return 12.0f;
        case PARTICLE_TELEPORT: return 10.0f;
        case PARTICLE_BEAM: return 10.0f;
        default: return 0.0f;
    }
}

// What the parts of a skill consist of (ParticleElement)
FORCE_INLINE
int32 particle_skill_element(const ParticleEmitterState* const state) NO_EXCEPT
{
    return state->affinity && state->affinity < PARTICLE_AFFINITY_COUNT
        ? PARTICLE_AFFINITY_LOOKS[state->affinity].element
        : PARTICLE_SKILL_ELEMENTS[state->variant];
}

// Pause after a skill with a shape + time until the effect starts at the target [s]
#define PARTICLE_SHAPE_PAUSE 0.8f
#define PARTICLE_SHAPE_TARGET_DELAY 0.4f

// Kinds with a replaceable element, the skills + the areas on the ground that warn of them
#define PARTICLE_AFFINITY_BITS (PARTICLE_BIT(SKILL) | PARTICLE_BIT(WARNING))

/**
 * Changes the damage or magic of a skill or a ground warning, its colors start with the ones of the affinity
 *
 * @param ParticleEmitterState* state       Settings (PARTICLE_AFFINITY_BITS)
 * @param int32                 affinity    ParticleAffinity
 *
 * @return void
 */
inline
void particle_emitter_state_affinity_set(ParticleEmitterState* const state, int32 affinity) NO_EXCEPT
{
    if (affinity < 0 || affinity >= PARTICLE_AFFINITY_COUNT || state->variant >= PARTICLE_SKILL_COUNT) {
        return;
    }

    const ParticleAffinityLook* const look = &PARTICLE_AFFINITY_LOOKS[affinity];
    if (state->kind == PARTICLE_WARNING) {
        // It always glows, a player must also see it at night
        state->affinity = (byte) affinity;
        state->color_start = affinity ? look->color_start : PARTICLE_DEFAULTS[PARTICLE_WARNING].color_start;
        state->color_end = affinity ? look->color_end : PARTICLE_DEFAULTS[PARTICLE_WARNING].color_end;

        return;
    }

    const ParticleSkillLook* const skill = &PARTICLE_SKILL_LOOKS[state->variant];
    state->affinity = (byte) affinity;
    state->glow = affinity ? look->glow : skill->glow;
    state->is_illuminating = state->glow;
    state->color_start = affinity ? look->color_start : skill->color_start;
    state->color_end = affinity ? look->color_end : skill->color_end;
}

/**
 * Changes the skill, all settings that are different start with the ones of the new skill
 *
 * @param ParticleEmitterState* state   Settings (PARTICLE_SKILL)
 * @param int32                 skill   ParticleSkill
 *
 * @return void
 */
inline
void particle_emitter_state_skill_set(ParticleEmitterState* const state, int32 skill) NO_EXCEPT
{
    if (skill < 0 || skill >= PARTICLE_SKILL_COUNT) {
        return;
    }

    const ParticleSkillLook* const look = &PARTICLE_SKILL_LOOKS[skill];
    state->variant = (byte) skill;
    particle_emitter_state_affinity_set(state, state->affinity < PARTICLE_AFFINITY_COUNT ? state->affinity : (int32) PARTICLE_AFFINITY_OWN);
    state->life = look->life;
    state->burst = look->burst;
    state->spread = look->spread;
    state->width = 2.0f * look->spread;
    state->depth = 2.0f * look->spread;
    state->height = look->height;
    state->rate = look->rate;
    state->size_start = look->size;
    state->size_end = look->size;
    if (!state->shape || state->shape >= PARTICLE_SHAPE_COUNT) {
        return;
    }

    const ParticleShapeLook* const shape = &PARTICLE_SHAPE_LOOKS[state->shape];
    state->life = shape->life > 0.0f ? shape->life : look->life + PARTICLE_SHAPE_TARGET_DELAY;
    state->burst = state->life + PARTICLE_SHAPE_PAUSE;
    state->spread = shape->spread > 0.0f ? shape->spread : look->spread;
    state->width = 2.0f * state->spread;
    state->depth = 2.0f * state->spread;
    state->height = shape->height;
    state->size_start = shape->size;
    state->size_end = shape->size;
}

/**
 * Changes how a skill is delivered, the duration + sizes start with the ones of the new shape
 *
 * @param ParticleEmitterState* state   Settings (PARTICLE_SKILL)
 * @param int32                 shape   ParticleSkillShape
 *
 * @return void
 */
inline
void particle_emitter_state_shape_set(ParticleEmitterState* const state, int32 shape) NO_EXCEPT
{
    if (shape < 0 || shape >= PARTICLE_SHAPE_COUNT) {
        return;
    }

    // The colors belong to the skill
    const uint32 color_start = state->color_start;
    const uint32 color_end = state->color_end;
    state->shape = (byte) shape;
    state->distance = 0.0f;
    state->parts = 0.0f;
    particle_emitter_state_skill_set(state, state->variant);
    state->color_start = color_start;
    state->color_end = color_end;
}

// Way from the figure to the target of a skill with a shape [world units]
FORCE_INLINE
f32 particle_shape_distance(const ParticleEmitterState* const state) NO_EXCEPT
{
    return state->distance > 0.0f ? state->distance : PARTICLE_SHAPE_LOOKS[state->shape].distance;
}

// Speed of the projectiles, of the shapes that run over the ground + of the front of the nova without a factor [world units/s]
#define PARTICLE_SHAPE_SPEED 11.0f
#define PARTICLE_SHAPE_RUN_SPEED 8.0f
#define PARTICLE_SHAPE_NOVA_SPEED 5.0f

// Slowest flight without a factor, also for far away targets + time the line needs to the target [s]
#define PARTICLE_SHAPE_FLIGHT_MAX 1.4f
#define PARTICLE_SHAPE_LINE_TIME 0.9f

// Longest flight of a PARTICLE_PROJECTILE [s]
#define PARTICLE_PROJECTILE_FLIGHT_MAX 60.0f

// Limits of the factors, a shape without projectiles or beams only gets larger pieces
#define PARTICLE_SKILL_SIZE_MIN 0.1f
#define PARTICLE_SKILL_SIZE_MAX 20.0f
#define PARTICLE_SKILL_PIECE_SIZE_MAX 4.0f
#define PARTICLE_SKILL_SPEED_MIN 0.05f
#define PARTICLE_SKILL_SPEED_MAX 30.0f

// Radius of the hit of a projectile relative to its own radius, a large one also has a large impact
#define PARTICLE_SHAPE_HIT_SIZE 1.5f

// Shapes with something that flies or runs from one place to another
#define PARTICLE_SHAPE_BIT(shape) (1U << PARTICLE_SHAPE_##shape)
#define PARTICLE_SHAPE_FLYING_BITS \
    (PARTICLE_SHAPE_BIT(PROJECTILE) | PARTICLE_SHAPE_BIT(VOLLEY) | PARTICLE_SHAPE_BIT(FAN) | PARTICLE_SHAPE_BIT(RING_ATTACKS))
#define PARTICLE_SHAPE_SKY_BITS (PARTICLE_SHAPE_BIT(SKY_PROJECTILE) | PARTICLE_SHAPE_BIT(SKY_AREA))
#define PARTICLE_SHAPE_RUNNING_BITS \
    (PARTICLE_SHAPE_BIT(GROUND_PROJECTILE) | PARTICLE_SHAPE_BIT(GROUND_VOLLEY) | PARTICLE_SHAPE_BIT(GROUND_FAN) | PARTICLE_SHAPE_BIT(GROUND_RING))
#define PARTICLE_SHAPE_BEAM_BITS (PARTICLE_SHAPE_BIT(BEAM) | PARTICLE_SHAPE_BIT(GROUND_BEAM) | PARTICLE_SHAPE_BIT(LINE))

/**
 * Factor of the diameter of the projectiles + of the thickness of the beams of a skill
 *
 * The effects around the body of a figure, the trail + the aura can't be changed
 *
 * @param const ParticleEmitterState* state Settings (PARTICLE_SKILL)
 *
 * @return f32
 */
inline
f32 particle_skill_scale(const ParticleEmitterState* const state) NO_EXCEPT
{
    if (state->size_factor <= 0.0f || state->variant >= PARTICLE_SKILL_COUNT) {
        return 1.0f;
    }

    const f32 size = oms_clamp(state->size_factor, PARTICLE_SKILL_SIZE_MIN, PARTICLE_SKILL_SIZE_MAX);
    if (!state->shape || state->shape >= PARTICLE_SHAPE_COUNT) {
        return PARTICLE_SKILL_LOOKS[state->variant].has_figure ? 1.0f : size;
    }
    if (state->shape == PARTICLE_SHAPE_TRAIL || state->shape == PARTICLE_SHAPE_AURA) {
        return 1.0f;
    }

    return ((PARTICLE_SHAPE_FLYING_BITS | PARTICLE_SHAPE_SKY_BITS | PARTICLE_SHAPE_RUNNING_BITS | PARTICLE_SHAPE_BEAM_BITS) >> state->shape) & 1U
        ? size : oms_min(size, PARTICLE_SKILL_PIECE_SIZE_MAX);
}

// Factor of the speed of everything that flies or runs to the target of a skill
FORCE_INLINE
f32 particle_skill_speed(const ParticleEmitterState* const state) NO_EXCEPT
{
    return state->speed > 0.0f ? oms_clamp(state->speed, PARTICLE_SKILL_SPEED_MIN, PARTICLE_SKILL_SPEED_MAX) : 1.0f;
}

/**
 * Time a part of a shape needs for its way
 *
 * @param f32 length    Way [world units]
 * @param f32 speed     Speed without the factor [world units/s]
 * @param f32 factor    Factor of the speed (particle_skill_speed)
 *
 * @return f32 [s]
 */
FORCE_INLINE
f32 particle_shape_way_time(f32 length, f32 speed, f32 factor) NO_EXCEPT
{
    return oms_clamp(length / (speed * factor), 0.05f, PARTICLE_SHAPE_FLIGHT_MAX / oms_min(factor, 1.0f));
}

/**
 * Additional time a skill needs because its parts are slower than usual, the hit at the target has the same duration as before
 *
 * @param const ParticleEmitterState* state Settings (PARTICLE_SKILL)
 *
 * @return f32 [s]
 */
inline
f32 particle_skill_delay(const ParticleEmitterState* const state) NO_EXCEPT
{
    const f32 factor = particle_skill_speed(state);
    if (factor >= 1.0f || state->variant >= PARTICLE_SKILL_COUNT || state->shape >= PARTICLE_SHAPE_COUNT) {
        return 0.0f;
    }

    // The way of the own effect is a part of its duration
    const f32 slower = 1.0f / factor - 1.0f;
    if (!state->shape) {
        return PARTICLE_SKILL_LOOKS[state->variant].place == PARTICLE_SKILL_PLACE_FORWARD ? state->life * slower : 0.0f;
    }

    // Several ones don't hit exactly the same place, the ones from the sky fly diagonally
    const uint32 shape = 1U << state->shape;
    const f32 distance = particle_shape_distance(state);
    f32 length = distance + 0.7f;
    f32 speed = PARTICLE_SHAPE_SPEED;
    if (shape & PARTICLE_SHAPE_SKY_BITS) {
        length = 1.1f * state->height;
    } else if ((shape & PARTICLE_SHAPE_RUNNING_BITS) || state->shape == PARTICLE_SHAPE_GROUND_CONE) {
        speed = PARTICLE_SHAPE_RUN_SPEED;
    } else if (state->shape == PARTICLE_SHAPE_LINE) {
        return PARTICLE_SHAPE_LINE_TIME * slower;
    } else if (state->shape == PARTICLE_SHAPE_NOVA) {
        return distance / PARTICLE_SHAPE_NOVA_SPEED * slower;
    } else if (!(shape & PARTICLE_SHAPE_FLYING_BITS)) {
        return 0.0f;
    }

    return particle_shape_way_time(length, speed, factor) - particle_shape_way_time(length, speed, 1.0f);
}

/**
 * Prepares the settings of a spell: the duration is long enough for slow projectiles, the parts of the shapes have the size of the factor
 *
 * The own effects of the skills are scaled when they are drawn (particle_spell_skill)
 *
 * @param ParticleEmitterState* state Copy of the settings, it must not be prepared twice
 *
 * @return void
 */
inline
void particle_emitter_state_prepare(ParticleEmitterState* const state) NO_EXCEPT
{
    if (state->kind == PARTICLE_PROJECTILE) {
        const f32 flight = oms_min(state->height / oms_max(state->speed, 0.1f), PARTICLE_PROJECTILE_FLIGHT_MAX);
        const f32 longer = oms_max(flight - 0.7f * state->life, 0.0f);
        state->life += longer;
        state->burst += longer;

        return;
    }
    if (state->kind != PARTICLE_SKILL || state->shape >= PARTICLE_SHAPE_COUNT) {
        return;
    }

    const f32 delay = particle_skill_delay(state);
    state->life += delay;
    state->burst += delay;
    if (!state->shape) {
        return;
    }

    const f32 size = particle_skill_scale(state);
    state->size_start *= size;
    state->size_end *= size;
    if (((PARTICLE_SHAPE_FLYING_BITS | PARTICLE_SHAPE_RUNNING_BITS | PARTICLE_SHAPE_BIT(SKY_PROJECTILE)) >> state->shape) & 1U) {
        state->spread = oms_max(state->spread, PARTICLE_SHAPE_HIT_SIZE * state->size_start);
    }
}

/**
 * Changes the type of a kind with PARTICLE_VARIANT_LOOKS or the skill, the colors start with the ones of the new type
 *
 * @param ParticleEmitterState* state   Settings
 * @param int32                 variant Type, e.g. ParticleStatus
 *
 * @return void
 */
inline
void particle_emitter_state_variant_set(ParticleEmitterState* const state, int32 variant) NO_EXCEPT
{
    if (state->kind == PARTICLE_SKILL) {
        particle_emitter_state_skill_set(state, variant);

        return;
    }

    for (int32 i = 0; i < (int32) ARRAY_COUNT(PARTICLE_VARIANT_LOOKS); ++i) {
        const ParticleVariantLook* const look = &PARTICLE_VARIANT_LOOKS[i];
        if (look->kind == state->kind && look->variant == variant) {
            state->variant = (byte) variant;
            state->color_start = look->color_start;
            state->color_end = look->color_end;
            if (state->kind == PARTICLE_WARNING && state->affinity) {
                particle_emitter_state_affinity_set(state, state->affinity);
            }

            return;
        }
    }
}

/**
 * Changes the type of the falling leaves, their amount, look + movement start with the default settings of the new type
 *
 * @param ParticleEmitterState* state   Settings (PARTICLE_LEAVES)
 * @param int32                 leaf    ParticleLeaf
 *
 * @return void
 */
inline
void particle_emitter_state_leaf_set(ParticleEmitterState* const state, int32 leaf) NO_EXCEPT
{
    if (leaf < 0 || leaf >= PARTICLE_LEAF_COUNT) {
        return;
    }

    const ParticleLeafLook* const look = &PARTICLE_LEAF_LOOKS[leaf];
    state->leaf = (byte) leaf;
    state->rate = look->rate;
    state->size_start = look->size;
    state->size_end = look->size;
    state->color_start = look->color_start;
    state->color_end = look->color_end;
    state->speed = look->speed;
    state->turbulence = look->turbulence;
    state->blink = look->blink;
}

/**
 * Changes the animals of a flock, bats are smaller + beat their wings faster
 *
 * @param ParticleEmitterState* state   Settings (PARTICLE_FLOCK)
 * @param int32                 flock   ParticleFlock
 *
 * @return void
 */
inline
void particle_emitter_state_flock_set(ParticleEmitterState* const state, int32 flock) NO_EXCEPT
{
    if (flock < 0 || flock >= PARTICLE_FLOCK_COUNT) {
        return;
    }

    const bool is_bats = flock == PARTICLE_FLOCK_BATS;
    const ParticleEmitterState* const birds = &PARTICLE_DEFAULTS[PARTICLE_FLOCK];
    state->flock = (byte) flock;
    state->size_start = is_bats ? 0.2f : birds->size_start;
    state->size_end = state->size_start;
    state->color_start = is_bats ? 0x201A1C : birds->color_start;
    state->color_end = is_bats ? 0x3A2C2A : birds->color_end;
    state->blink = is_bats ? 6.0f : birds->blink;
}

/**
 * Changes the insects of a swarm, there are fewer but larger bees
 *
 * @param ParticleEmitterState* state   Settings (PARTICLE_SWARM)
 * @param int32                 swarm   ParticleSwarm
 *
 * @return void
 */
inline
void particle_emitter_state_swarm_set(ParticleEmitterState* const state, int32 swarm) NO_EXCEPT
{
    if (swarm < 0 || swarm >= PARTICLE_SWARM_COUNT) {
        return;
    }

    const bool is_bees = swarm == PARTICLE_SWARM_BEES;
    const ParticleEmitterState* const flies = &PARTICLE_DEFAULTS[PARTICLE_SWARM];
    state->swarm = (byte) swarm;
    state->rate = is_bees ? 14.0f : flies->rate;
    state->size_start = is_bees ? 0.045f : flies->size_start;
    state->size_end = state->size_start;
    state->color_start = is_bees ? 0xF0B020 : flies->color_start;
    state->color_end = is_bees ? 0xFFD050 : flies->color_end;
}

#endif
