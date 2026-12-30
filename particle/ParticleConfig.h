/**
 * Limits + fixed values of the particles: amounts, distances, times, sizes
 *
 * The default settings of the kinds are in ParticleEmitterDefaults.h, the ones of the skills in skill/ParticleSkillLook.h and the ones
 * of the shapes in shape/ParticleShapeLook.h.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_CONFIG_H
#define COMS_PARTICLE_CONFIG_H

// Emitters
///////////////////////////////////////////////////////////
// The emitters fade out over the last part of the distance (0.0 - 1.0), a short distance needs a min. length [world units]
// otherwise the player passes it within a moment. The max. part keeps the emitter fully visible from nearby
#define EMITTER_FADE 0.3f
#define EMITTER_FADE_LENGTH_MIN 6.0f
#define EMITTER_FADE_MAX 0.6f

// Steps of the rotation of the shapes with a progress
#define PARTICLE_PLANE_STEPS 4096.0f

// Longest flight of a PARTICLE_PROJECTILE [s]
#define PARTICLE_PROJECTILE_FLIGHT_MAX 60.0f

// Max. living particles of one emitter, the amount per second is reduced if the settings would need more
#define PARTICLE_EMITTER_PARTICLES_MAX 16384

// Fire + smoke with an amount per area: the particles beyond this distance are replaced by fewer + larger particles
// at least a part of them (0.0 - 1.0) always remains
#define PARTICLE_EMITTER_LOD_DISTANCE 8.0f
#define PARTICLE_EMITTER_LOD_MIN 0.2f

// Their area is split into cells (min. size [world units] + max. amount per axis), hidden cells are skipped.
// The particles of a cell are split into groups, a cell in the distance only needs the first groups
#define PARTICLE_EMITTER_CELL_SIZE 5.0f
#define PARTICLE_EMITTER_CELLS_MAX 16
#define PARTICLE_EMITTER_CELL_GROUPS 4

// Max. factor of the size that compensates missing particles
#define PARTICLE_EMITTER_COVER_SIZE_MAX 3.0f

// Length of the flames of a ground fire relative to their width
#define PARTICLE_EMITTER_FLAME_STRETCH 0.7f

// A limited height makes the flames lower, they would cover less: max. factor of the amount that compensates this,
// the rest is compensated by their width (max. width relative to the limited height)
#define PARTICLE_EMITTER_LOW_AMOUNT_MAX 4.0f
#define PARTICLE_EMITTER_LOW_WIDTH_MAX 1.5f

// Difference between the low + high areas of a ground fire (factor of the speed)
#define PARTICLE_EMITTER_FLAME_WAVE 0.6f

// Light of the particles: min. height above the emitter + max. size of the area per light (max. PARTICLE_EMITTER_FLAME_LIGHTS_MAX)
// [world units]
#define PARTICLE_EMITTER_LIGHT_HEIGHT 0.3f
#define PARTICLE_EMITTER_LIGHT_AREA 5.0f

// Range of the light with the brightness 1, it grows with the square root of the brightness [world units]
#define PARTICLE_EMITTER_LIGHT_RANGE 5.0f

// All kinds besides fire + smoke: about this many particles have a light that moves with them
// The random start of the particles needs some additional room (max. lights of an emitter)
#define PARTICLE_EMITTER_LIGHT_PARTICLES 6
#define PARTICLE_EMITTER_LIGHTS_MAX 8

// Max. lights of a large fire, they are part of the same array
#define PARTICLE_EMITTER_FLAME_LIGHTS_MAX 4
static_assert(PARTICLE_EMITTER_FLAME_LIGHTS_MAX <= PARTICLE_EMITTER_LIGHTS_MAX, "The lights of the fire need the same array");

// Flames get thinner, smoke gets wider: max. sideways movement of a particle towards/away from the emitter [world units]
// Without a limit the particles of a large area would all move to its center
#define PARTICLE_EMITTER_DRIFT 0.5f

// Orbit of the magic particles around their random position in a box [world units]
#define PARTICLE_EMITTER_ORBIT 0.3f

// The start of falling particles + sand is moved against the wind so that they reach their area. If the wind turns
// afterwards, they can get further away than the wind alone would move them (max. factor of the way)
#define PARTICLE_EMITTER_WIND_CHANGE 2.0f

// Hail bounces once off the ground: speed relative to the speed of the fall, max. speed [world units/s], gravity
// [world units/s^2] + max. sideways speed relative to the upwards speed
#define PARTICLE_EMITTER_BOUNCE 0.15f
#define PARTICLE_EMITTER_BOUNCE_MAX 2.5f
#define PARTICLE_EMITTER_BOUNCE_GRAVITY 9.81f
#define PARTICLE_EMITTER_BOUNCE_SIDE 0.35f

// Sandstorm: part of the particles that are dust clouds, the others are sand grains (size relative to a cloud)
#define PARTICLE_EMITTER_CLOUD_AMOUNT 0.2f
#define PARTICLE_EMITTER_CLOUD_OPACITY 0.65f
#define PARTICLE_EMITTER_GRAIN_SIZE 0.02f

// Fog: height of a bank relative to its width
#define PARTICLE_EMITTER_FOG_HEIGHT 0.4f

// Fog fades out above the ground if the up axis of its emitter points up (min. y of the axis), otherwise there is no ground
#define PARTICLE_EMITTER_FOG_UP 0.7f
#define PARTICLE_EMITTER_FOG_NO_GROUND 1000.0f

// Part of the life time at its end in which a bubble pops, the other particles fade out slowly
#define PARTICLE_EMITTER_BUBBLE_POP 0.03f

// Bubbles leave their source in a line, they need this time to reach their full sideways movement [s]
#define PARTICLE_EMITTER_BUBBLE_SPREAD_TIME 1.5f

// Leaves: part of them that roll around their long axis, the others only swing
#define PARTICLE_EMITTER_LEAF_ROLL 0.45f

// Max. angle of a swinging leaf [rad] + time before the landing in which it gets flat [s]
#define PARTICLE_EMITTER_LEAF_TILT 0.9f
#define PARTICLE_EMITTER_LEAF_LANDING 0.4f

// A leaf is lifted at both ends of its swing, height relative to the length of the swing
#define PARTICLE_EMITTER_LEAF_LIFT 0.3f

// Height of the leaves that lie on the ground [world units]
#define PARTICLE_EMITTER_LEAF_GROUND 0.012f

// Cherry blossoms: part of the particles that are whole blossoms + size of a single petal relative to them
#define PARTICLE_EMITTER_BLOSSOM_AMOUNT 0.15f
#define PARTICLE_EMITTER_PETAL_SIZE 0.6f

// Footsteps: min. time between two steps [s], distance of a foot to the center [world units] + part of the speed that kicks
// the particles backwards
#define PARTICLE_EMITTER_STEP_MIN 0.1f
#define PARTICLE_EMITTER_STEP_SIDE 0.12f
#define PARTICLE_EMITTER_STEP_KICK 0.35f

// Footsteps on dry ground + snow: part of the particles that are soft clouds (mud has none), their opacity + the time after
// which the air has stopped them [s]
#define PARTICLE_EMITTER_STEP_CLOUD_AMOUNT 0.4f
#define PARTICLE_EMITTER_STEP_CLOUD_OPACITY 0.3f
#define PARTICLE_EMITTER_STEP_CLOUD_DRAG 0.2f

// Size of the grains + snow clumps relative to the clouds
#define PARTICLE_EMITTER_STEP_GRAIN_SIZE 0.12f
#define PARTICLE_EMITTER_STEP_CLUMP_SIZE 0.25f

// Min. time between two bursts of PARTICLE_BURST_BITS [s]
#define PARTICLE_EMITTER_BURST_MIN 0.1f

// Smallest gravity of the kinds that need the time of the flight [world units/s^2]
#define PARTICLE_EMITTER_GRAVITY_MIN 0.5f

// Splash: number of rings on the surface, time between them [s] + part of the drops that rise in the center
#define PARTICLE_EMITTER_SPLASH_RINGS 3
#define PARTICLE_EMITTER_SPLASH_RING_TIME 0.12f
#define PARTICLE_EMITTER_SPLASH_JET 0.2f

// Height of the rings + runes above the ground [world units]
#define PARTICLE_EMITTER_PLANE_HEIGHT 0.015f

// Particles per drop (drop, ring, droplets) + duration of its splash [s]
#define PARTICLE_EMITTER_DRIP_PARTS 7
#define PARTICLE_EMITTER_DRIP_SPLASH 0.4f

// Particles per lava blob (blob + trail of smoke), speed with which the smoke rises [world units/s]
#define PARTICLE_EMITTER_LAVA_PARTS 10
#define PARTICLE_EMITTER_LAVA_SMOKE_RISE 0.4f

// Mist: part of the particles that are drops + their size relative to the clouds
#define PARTICLE_EMITTER_MIST_DROPS 0.35f
#define PARTICLE_EMITTER_MIST_DROP_SIZE 0.05f

// Pollen: part of the particles that are dandelion seeds, the others are only dots with this relative size
#define PARTICLE_EMITTER_SEED_AMOUNT 0.55f
#define PARTICLE_EMITTER_POLLEN_SIZE 0.25f

// Ash: part of the flakes that still glow + their brightness
#define PARTICLE_EMITTER_EMBER_AMOUNT 0.15f
#define PARTICLE_EMITTER_EMBER_BRIGHTNESS 2.5f

// Particles per bolt: the parts of the bolt + of one branch, how often its shape changes during its life
#define PARTICLE_EMITTER_BOLT_PARTS 16
#define PARTICLE_EMITTER_BRANCH_PARTS 6
#define PARTICLE_EMITTER_BOLT_SHAPES 3

// Healing: part of the particles that are plus signs
#define PARTICLE_EMITTER_PLUS_AMOUNT 0.5f

// Speed of the debris after it hit the ground
#define PARTICLE_EMITTER_DEBRIS_BOUNCE 0.35f

// Explosion: part of the particles that are fire + smoke (the others are sparks + pieces), duration of the flash + of the
// fire relative to the life time, time after which the air has stopped the fire + smoke [s]
#define PARTICLE_EMITTER_BLAST_FIRE 0.35f
#define PARTICLE_EMITTER_BLAST_SMOKE 0.35f
#define PARTICLE_EMITTER_BLAST_FLASH_LIFE 0.05f
#define PARTICLE_EMITTER_BLAST_FIRE_LIFE 0.28f
#define PARTICLE_EMITTER_BLAST_DRAG 0.2f
///////////////////////////////////////////////////////////

// Effects that happen once
///////////////////////////////////////////////////////////
// Effects that can be visible at the same time
#define PARTICLE_EFFECTS_MAX 16

// Particles of a splash + pieces of a voxel
#define PARTICLE_EFFECT_SPLASH_AMOUNT 70.0f
#define PARTICLE_EFFECT_DEBRIS_AMOUNT 24.0f

// The effect is over before the next burst would start [s]
#define PARTICLE_EFFECT_BURST 1000.0f
///////////////////////////////////////////////////////////

// Tracks of moving emitters
///////////////////////////////////////////////////////////
// Time between two samples [s] + their amount
#define PARTICLE_TRACK_INTERVAL 0.05
#define PARTICLE_TRACK_SAMPLES 48

// A longer way since the last update is a teleport, the particles don't fly there [world units]
#define PARTICLE_TRACK_JUMP 3.0f

// Fastest figure with a visible trail, only for the culling [world units/s]
#define PARTICLE_SHAPE_TRAIL_SPEED_MAX 12.0f

// Max. moving emitters around the camera
#define PARTICLE_TRACKS_MAX 64
///////////////////////////////////////////////////////////

// Targets + ways of the projectiles
///////////////////////////////////////////////////////////
// Walls a projectile can bounce off, the other bounces are hops over the ground
#define PARTICLE_LANE_WALLS_MAX 3

// Max. figures that can be hit by one cast, a figure can be hit several times by the multiplied projectiles
#define PARTICLE_TARGETS_MAX 24

// Projectiles of one cast (all directions) that can have their own way, the other ones fly straight ahead
#define PARTICLE_LANES_MAX 48

// Points a projectile can reach, the ones that aren't a figure are stored in ParticleTargets::points (walls + the end of the way)
#define PARTICLE_LANE_STEPS_MAX (PARTICLE_SKILL_PIERCE_MAX + 1 + PARTICLE_LANE_WALLS_MAX)
#define PARTICLE_LANE_POINTS_MAX (PARTICLE_LANE_WALLS_MAX + 1)

// Distance to the way of a projectile in which it hits a figure [world units]
#define PARTICLE_LANE_WIDTH 0.9f

// The projectile can fly back through all points
#define PARTICLE_WAY_LEGS_MAX (2 * PARTICLE_LANE_STEPS_MAX)

// Length of one round of a spiral or of one wave [world units]
#define PARTICLE_WAY_ROUND 3.5f

// Height of the first hop over the ground [world units] + of every following one relative to the previous one
#define PARTICLE_WAY_HOP_HEIGHT 1.1f
#define PARTICLE_WAY_HOP_LOSS 0.8f
///////////////////////////////////////////////////////////

// Hit areas
///////////////////////////////////////////////////////////
// An area also hits figures that stand a bit lower or higher than the skill [world units]
#define PARTICLE_HIT_AREA_HEIGHT 2.5f
#define PARTICLE_HIT_AREA_DEPTH 1.0f

// Duration of a single hit [s]
#define PARTICLE_HIT_AREA_TIME 0.2f

// End of an area that doesn't have one, e.g. an aura [s]
#define PARTICLE_HIT_AREA_ENDLESS 1000000.0f

// Half of the angle of a cone, same value as SPRITE_WARNING_CONE in particle.fs [rad]
#define PARTICLE_HIT_AREA_CONE_ANGLE 0.6f
///////////////////////////////////////////////////////////

// Spells
///////////////////////////////////////////////////////////
// Max. loose particles of one stream or cast
#define PARTICLE_SPELL_PARTS_MAX 1024

// Height of a figure for which the parts of its body are defined [world units]
#define PARTICLE_SPELL_FIGURE_HEIGHT 1.75f

// Height of the shapes on the ground, several ones above each other need different heights [world units]
#define PARTICLE_SPELL_GROUND 0.03f

// Speed after the ground was hit
#define PARTICLE_SPELL_BOUNCE 0.35f

// Longest flight of the sparks [s]
#define PARTICLE_SPELL_SPARK_LIFE_MAX 1.5f

// Light of the scenery: height above the spell + radius of the area it comes from (parts of its reach)
// A light close to the ground would only reach the grass + walls, but not the ground far away
#define PARTICLE_SPELL_SCENERY_HEIGHT 0.22f
#define PARTICLE_SPELL_SCENERY_AREA 0.25f

// Brightness of the scenery next to the spell + max. reach of scaled emitters [world units]
#define PARTICLE_SPELL_SCENERY_BRIGHTNESS 0.8f
#define PARTICLE_SPELL_SCENERY_REACH_MAX 40.0f

// The lights of a large projectile or beam are brighter up to this factor
#define PARTICLE_SPELL_LIGHT_SIZE_MAX 4.0f

// How much the affinity changes the color of the materials of a skill (0.0 - 1.0)
#define PARTICLE_SPELL_AFFINITY_TINT 0.75f

// Part of the life of a ground warning at which its area is full, that is when the attack happens (0.0 - 1.0)
#define PARTICLE_SPELL_WARNING_FULL 0.75f

// Max. parts of a bolt
#define PARTICLE_SPELL_BOLT_PARTS 9

// Changes of a bolt per second
#define PARTICLE_SPELL_BOLT_RATE 18.0
///////////////////////////////////////////////////////////

// Skills
///////////////////////////////////////////////////////////
// Light of the scenery of a skill that doesn't have one without the affinity [world units]
#define PARTICLE_AFFINITY_LIGHT_REACH 10.0f

// Limits of the factors, a shape without projectiles or beams only gets larger pieces
#define PARTICLE_SKILL_SIZE_MIN 0.1f
#define PARTICLE_SKILL_SIZE_MAX 20.0f
#define PARTICLE_SKILL_PIECE_SIZE_MAX 4.0f
#define PARTICLE_SKILL_SPEED_MIN 0.05f
#define PARTICLE_SKILL_SPEED_MAX 30.0f

// Height of the hands of the figure that uses a skill [world units]
#define PARTICLE_SKILL_CHEST 1.2f

// Limits of the modifiers (ParticleSkillSettings)
#define PARTICLE_SKILL_SWING_MAX 3.0f
#define PARTICLE_SKILL_ORBIT_MAX 5.0f
#define PARTICLE_SKILL_PIERCE_MAX 6
#define PARTICLE_SKILL_BOUNCES_MAX 5
#define PARTICLE_SKILL_EXPLOSION_MAX 8.0f
#define PARTICLE_SKILL_GROUND_MAX 12.0f
#define PARTICLE_SKILL_PUSH_MAX 8.0f
#define PARTICLE_SKILL_FUSE_MAX 4.0f
#define PARTICLE_SKILL_REPEATS_MAX 4
#define PARTICLE_SKILL_REPEAT_DELAY_MAX 3.0f
#define PARTICLE_SKILL_REPEAT_POWER_MIN 0.4f
#define PARTICLE_SKILL_REPEAT_POWER_MAX 1.6f

// Factor of the hit area + max. distance it can be moved [world units]
#define PARTICLE_SKILL_HIT_SIZE_MIN 0.1f
#define PARTICLE_SKILL_HIT_SIZE_MAX 5.0f
#define PARTICLE_SKILL_HIT_OFFSET_MAX 10.0f
#define PARTICLE_SKILL_CHARGE_MAX 4.0f
#define PARTICLE_SKILL_CHANNEL_MAX 10.0f

// Directions of a cast (ParticleSkillMirror)
#define PARTICLE_SKILL_DIRECTIONS_MAX 4

// Default time between two repetitions [s]
#define PARTICLE_SKILL_REPEAT_DELAY 0.5f

// Size of a fully charged skill = 1 + time * this factor
#define PARTICLE_SKILL_CHARGE_POWER 0.35f

// Time between two volleys while a skill is channeled [s]
#define PARTICLE_SKILL_CHANNEL_INTERVAL 0.45f

// Figures a homing projectile can reach: distance to the figure that uses the skill relative to the target distance + [world units],
// distance between two figures if it also flies through them [world units]
#define PARTICLE_SKILL_HOMING_REACH 1.3f
#define PARTICLE_SKILL_HOMING_REACH_MIN 2.0f
#define PARTICLE_SKILL_HOMING_JUMP 6.0f

// Duration of the explosion + the swirl [s]
#define PARTICLE_SKILL_EXPLOSION_TIME 1.1f
#define PARTICLE_SKILL_PUSH_TIME 0.9f

// Largest own radius of the orbs that fly at this height, a scaled one must not touch the ground [world units]
#define PARTICLE_SKILL_ORB_RADIUS 0.52f
///////////////////////////////////////////////////////////

// Shapes of the skills
///////////////////////////////////////////////////////////
// Pause after a skill with a shape + time until the effect starts at the target [s]
#define PARTICLE_SHAPE_PAUSE 0.8f
#define PARTICLE_SHAPE_TARGET_DELAY 0.4f

// Speed of the projectiles, of the shapes that run over the ground + of the front of the nova without a factor [world units/s]
#define PARTICLE_SHAPE_SPEED 11.0f
#define PARTICLE_SHAPE_RUN_SPEED 8.0f
#define PARTICLE_SHAPE_NOVA_SPEED 5.0f

// Slowest flight without a factor, also for far away targets + time the line needs to the target [s]
#define PARTICLE_SHAPE_FLIGHT_MAX 1.4f
#define PARTICLE_SHAPE_LINE_TIME 0.9f

// Time the eruptions of a reversed ground beam need from the target to the figure [s]
#define PARTICLE_SHAPE_GROUND_DRAIN_TIME 0.8f

// Radius of the hit of a projectile relative to its own radius, a large one also has a large impact
#define PARTICLE_SHAPE_HIT_SIZE 1.5f

// Time between two projectiles of a volley, from the sky + that leave the orbit [s]
#define PARTICLE_SHAPE_VOLLEY_PAUSE 0.13f
#define PARTICLE_SHAPE_SKY_PAUSE 0.25f
#define PARTICLE_SHAPE_ORBIT_PAUSE 0.12f

// Max. parts of a shape
#define PARTICLE_SHAPE_PARTS_MAX 24

// Max. number of times the projectiles multiply + max. hits of one cast, e.g. 1 + 2 + 4 + 8 + 16 + 32 + 64
// If the multiplier is too large the last generation has fewer projectiles
#define PARTICLE_SHAPE_GENERATIONS_MAX 6
#define PARTICLE_SHAPE_HITS_MAX 127

// Longest jump between two targets [world units] + time between a hit and the next jump [s]
#define PARTICLE_SHAPE_JUMP_MAX 20.0f
#define PARTICLE_SHAPE_JUMP_PAUSE 0.08f

// Angle between the two outer projectiles of a fan [rad]
#define PARTICLE_SHAPE_FAN_ANGLE 1.9f

// Time until the first projectile leaves the hands of the figure [s]
#define PARTICLE_SHAPE_CAST_TIME 0.15f

// Time until the traces of the shapes that run over the ground are gone [s]
#define PARTICLE_SHAPE_RUN_TRACE 1.1f

// Speed of the figure that isn't visible in front of a trail [world units/s]
#define PARTICLE_SHAPE_TRAIL_SPEED 5.0f

// An orb or beam with this factor or more has a surface of moving pieces, only a larger glow would look flat
#define PARTICLE_SHAPE_ORB_SIZE 1.8f
#define PARTICLE_SHAPE_ORB_PIECES 44
#define PARTICLE_SHAPE_ORB_RAYS 12

// A large projectile grows in front of the figure at the start of its flight [s]
#define PARTICLE_SHAPE_ORB_GROW 0.5f

// Time between two places of a trail [s] + min. way of the figure in this time [world units]
#define PARTICLE_SHAPE_TRAIL_INTERVAL 0.18
#define PARTICLE_SHAPE_TRAIL_STEP_MIN 0.05f

// An eruption with this number of pieces or less is simpler, e.g. for the ones along a line
#define PARTICLE_SHAPE_ERUPTION_SMALL 5

// Places of a ground warning where its element breaks out
#define PARTICLE_SHAPE_WARNING_PLACES 14

// Aura: time of one round of the animated ground, life of an eruption + of a copy of the skill [s]
#define PARTICLE_SHAPE_AURA_ROUND 4.0
#define PARTICLE_SHAPE_AURA_ERUPTION_LIFE 1.5f
#define PARTICLE_SHAPE_AURA_SKILL_LIFE 2.0f

// Pieces of the element + copies of the skill at the same time
#define PARTICLE_SHAPE_AURA_PIECES 30
#define PARTICLE_SHAPE_AURA_SKILLS 3

// Pieces of the element around the own effect of a skill with another affinity
#define PARTICLE_SHAPE_AFFINITY_PIECES 22

// Longest duration of a single hit of a skill that jumps + time until its trace between two targets is gone [s]
#define PARTICLE_SHAPE_JUMP_HIT_LIFE 1.5f
#define PARTICLE_SHAPE_JUMP_TRACE 0.45f

// Points of the trace between two targets
#define PARTICLE_SHAPE_JUMP_POINTS 6

// Smallest projectile after several multiplications, relative to the first one
#define PARTICLE_SHAPE_JUMP_SIZE_MIN 0.6f

// A generation with more projectiles has fewer loose particles + small hits
#define PARTICLE_SHAPE_JUMP_PARTS 3

// All projectiles of a generation with more of them than this are only a piece of the element with a short tail
#define PARTICLE_SHAPE_JUMP_DETAILS 9

// The whole shape fades out at its end [s]
#define PARTICLE_SHAPE_FADE 0.35f

// Longest duration of a hit of a projectile with its own way [s]
#define PARTICLE_SHAPE_WAY_HIT_LIFE 2.0f

// Distance of the projectiles to the figure while they circle around it [world units] + rounds per second
#define PARTICLE_SHAPE_ORBIT_RADIUS 1.25f
#define PARTICLE_SHAPE_ORBIT_TURNS 0.7f

// Hits at the same time with all details, more of them have fewer parts
#define PARTICLE_SHAPE_HIT_DETAILS 5

// Second skills that can start with one cast, more hits only start some of them
#define PARTICLE_SHAPE_SECOND_MAX 8

// Radius of the ground that burns, is frozen, ... without an explosion [world units] + time between two eruptions at the same place [s]
#define PARTICLE_SHAPE_GROUND_RADIUS 1.1f
#define PARTICLE_SHAPE_GROUND_PERIOD 1.2f

// Casts at the same time with all details
#define PARTICLE_SHAPE_CAST_DETAILS 3

// Radius of the ground of a trail, factor of the spread
#define PARTICLE_SHAPE_TRAIL_RADIUS 0.825f
///////////////////////////////////////////////////////////

#endif
