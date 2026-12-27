/**
 * Shapes of the skills: every PARTICLE_SKILL can also be a projectile, a beam, a wall, ... (ParticleSkillShape)
 *
 * A shape is built with the element of the skill (particle_skill_element) and with small copies of the own effect of the skill,
 * both have the colors of the settings. Like all spells it is a function of the time since the cast, nothing is simulated.
 *
 * The emitter is always the figure that uses the skill: +y = up, +z = direction in which it looks, the target is in front of it at
 * the distance of the settings. spread = radius of the area or of one hit, height = height of the parts or of the fall.
 *
 * Included by ParticleSpell.h, it needs the spells + the skills.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_SHAPE_H
#define COMS_PARTICLE_SKILL_SHAPE_H

#include "../stdlib/Stdlib.h"
#include "../math/matrix/Quaternion.h"
#include "../utils/RandomUtils.h"
#include "Particle.h"
#include "ParticleEmitterState.h"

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

// Max. parts of a shape
#define PARTICLE_SHAPE_PARTS_MAX 24

// The whole shape fades out at its end [s]
#define PARTICLE_SHAPE_FADE 0.35f

// One spell that is a part of a shape
struct ParticleShapePart {
    ParticleEmitter emitter;
    ParticleSpell spell;
};

// Helpers

/**
 * Rotation from +z to a direction
 *
 * @param v3_f32 way Direction, the length doesn't matter
 *
 * @return quaternion
 */
inline
quaternion particle_shape_rotation(v3_f32 way) NO_EXCEPT
{
    const quaternion yaw = quat_axis_angle({ 0.0f, 1.0f, 0.0f }, atan2f(way.x, way.z));
    const quaternion pitch = quat_axis_angle({ 1.0f, 0.0f, 0.0f }, -atan2f(way.y, sqrtf(way.x * way.x + way.z * way.z)));

    return quat_mul(yaw, pitch);
}

FORCE_INLINE
int32 particle_shape_parts(const ParticleEmitterState* const state) NO_EXCEPT
{
    return state->parts >= 1.0f
        ? oms_min((int32) (state->parts + 0.5f), PARTICLE_SHAPE_PARTS_MAX)
        : PARTICLE_SHAPE_LOOKS[state->shape].parts;
}

// The elements that don't glow
FORCE_INLINE
bool particle_element_is_matter(int32 element) NO_EXCEPT
{
    return element >= PARTICLE_ELEMENT_EARTH;
}

// Skills that come out of the sky or the ground as a beam, their height doesn't grow with their thickness
inline
bool particle_skill_is_column(int32 skill) NO_EXCEPT
{
    return skill == PARTICLE_SKILL_GEYSER || skill == PARTICLE_SKILL_FLAME_PILLAR || skill == PARTICLE_SKILL_LIGHTNING_STRIKE
        || skill == PARTICLE_SKILL_THUNDERSTORM || skill == PARTICLE_SKILL_BLIZZARD || skill == PARTICLE_SKILL_MOONFIRE
        || skill == PARTICLE_SKILL_SOLAR_BEAM;
}

/**
 * Can small copies of the own effect of a skill be used at the place of a hit?
 *
 * Effects that belong to the body of the user or that start in the hands can't be used there
 *
 * @param int32 skill ParticleSkill
 *
 * @return bool
 */
inline
bool particle_skill_is_spawnable(int32 skill) NO_EXCEPT
{
    const ParticleSkillLook* const look = &PARTICLE_SKILL_LOOKS[skill];

    return look->place == PARTICLE_SKILL_PLACE_TARGET || (look->place == PARTICLE_SKILL_PLACE_FIGURE && !look->has_figure);
}

// Additional radius of the projectiles or beams because of the size of the settings, the others start directly at the figure
FORCE_INLINE
f32 particle_shape_growth(const ParticleSpell* const spell) NO_EXCEPT
{
    return spell->size > 1.0f ? spell->state->size_start * (1.0f - 1.0f / spell->size) : 0.0f;
}

/**
 * Prepares another spell as a part of a shape, the values of its state can be changed before it is started
 *
 * @param const ParticleSpell*  spell   Spell of the shape
 * @param ParticleShapePart*    part    Output
 * @param int32                 kind    ParticleKind (PARTICLE_SPELL_BITS)
 * @param int32                 variant Type
 * @param uint32                hash    Seed
 *
 * @return ParticleEmitterState* State of the part
 */
inline
ParticleEmitterState* particle_shape_part_init(
    const ParticleSpell* const __restrict spell, ParticleShapePart* const __restrict part, int32 kind, int32 variant, uint32 hash
) NO_EXCEPT
{
    const ParticleEmitterState* const own = spell->state;
    part->emitter = {};
    part->emitter.seed = hash;
    part->emitter.is_once = true;

    ParticleEmitterState* const state = &part->emitter.state;
    *state = PARTICLE_DEFAULTS[kind];
    particle_emitter_state_variant_set(state, variant);
    if (kind == PARTICLE_SKILL) {
        state->affinity = own->affinity;
        state->glow = own->glow;
    }
    state->color_start = own->color_start;
    state->color_end = own->color_end;
    state->light_brightness = own->light_brightness;
    state->is_illuminating = own->is_illuminating;
    state->opacity *= own->opacity / PARTICLE_DEFAULTS[PARTICLE_SKILL].opacity;
    state->brightness *= own->brightness / PARTICLE_DEFAULTS[PARTICLE_SKILL].brightness;

    return state;
}

/**
 * Moves a part to its place, its spell can be used afterwards. particle_shape_part_end has to be called at the end
 *
 * @param const ParticleSpell*  spell       Spell of the shape
 * @param ParticleShapePart*    part        Part with its state
 * @param v3_f32                position    Relative to the figure [world units]
 * @param quaternion            rotation    Relative to the figure
 * @param f32                   scale       Scale of the whole part
 * @param f32                   age         Time since the start of the part [s]
 *
 * @return void
 */
inline
void particle_shape_part_start(
    const ParticleSpell* const __restrict spell, ParticleShapePart* const __restrict part,
    v3_f32 position, quaternion rotation, f32 scale, f32 age
) NO_EXCEPT
{
    ParticleEmitter* const emitter = &part->emitter;
    particle_spell_world(spell, position, emitter->position);
    emitter->scale = spell->emitter->scale * scale;

    // The output, the camera + the colors are the ones of the shape
    part->spell = *spell;
    part->spell.emitter = emitter;
    part->spell.state = &emitter->state;
    part->spell.rotation = quat_mul(spell->rotation, rotation);
    part->spell.radius = oms_max(emitter->state.spread, 0.01f);
    part->spell.size = 1.0f;
    part->spell.time = (f64) age;
    memset(part->spell.lag, 0, sizeof(part->spell.lag));
    emitter->rotation[0] = part->spell.rotation.x;
    emitter->rotation[1] = part->spell.rotation.y;
    emitter->rotation[2] = part->spell.rotation.z;
    emitter->rotation[3] = part->spell.rotation.w;
}

FORCE_INLINE
void particle_shape_part_end(ParticleSpell* const __restrict spell, const ParticleShapePart* const __restrict part) NO_EXCEPT
{
    spell->count = part->spell.count;
    spell->light_count = part->spell.light_count;
}

/**
 * Creates the own effect of a skill with the size of its settings
 *
 * Everything is scaled, only the way to the target + the height of a beam from the sky stay the same
 *
 * @param ParticleSpell*    spell           Spell (PARTICLE_SKILL)
 * @param bool              has_affinity    Adds the parts of another affinity
 *
 * @return void
 */
inline
void particle_spell_skill_own(ParticleSpell* const spell, bool has_affinity = true) NO_EXCEPT;

// Elements

/**
 * Smallest piece of an element: a flame, a leaf, a drop, a stone, ...
 *
 * @param ParticleSpell*    spell       Spell
 * @param int32             element     ParticleElement
 * @param v3_f32            position    Relative to the emitter [world units]
 * @param v3_f32            direction   Direction in which it flies or points, length = 1
 * @param f32               size        Radius [world units]
 * @param uint32            hash        Seed
 * @param f32               turns       Rounds since its start
 * @param f32               alpha       0.0 - 1.0
 *
 * @return void
 */
inline
void particle_shape_piece(
    ParticleSpell* const spell, int32 element, v3_f32 position, v3_f32 direction, f32 size, uint32 hash, f32 turns, f32 alpha
) NO_EXCEPT
{
    const f32 mix = particle_random(hash, 11);
    switch (element) {
        case PARTICLE_ELEMENT_FIRE: {
                particle_spell_pen(spell, mix, 1.1f);
                particle_spell_flame(spell, position, 1.3f * size, alpha);
            } break;
        case PARTICLE_ELEMENT_ICE: {
                particle_spell_pen(spell, 0.7f * mix, 0.6f);
                spell->pen_flags = 0;
                particle_spell_segment(
                    spell, particle_skill_offset(position, direction, -1.6f * size), particle_skill_offset(position, direction, 1.6f * size),
                    0.55f * size, alpha, PARTICLE_SPRITE_SPIKE
                );
            } break;
        case PARTICLE_ELEMENT_LIGHTNING: {
                particle_spell_pen(spell, 1.0f, 1.1f);
                particle_spell_glow(spell, position, size, 0.6f * alpha);
                particle_spell_pen(spell, 0.0f, 1.4f);
                particle_spell_sprite(spell, position, 1.6f * size, 9.0f * turns, alpha, PARTICLE_SPRITE_STAR);
            } break;
        case PARTICLE_ELEMENT_HOLY: {
                particle_spell_pen(spell, 0.6f * mix, 1.3f);
                particle_spell_sprite(spell, position, 1.7f * size, 0.0f, alpha, PARTICLE_SPRITE_STAR);
            } break;
        case PARTICLE_ELEMENT_ARCANE: {
                particle_spell_pen(spell, 1.0f, 1.2f);
                particle_spell_glow(spell, position, size, 0.7f * alpha);
                particle_spell_pen(spell, 0.3f * mix, 1.3f);
                particle_spell_sprite(spell, position, 1.3f * size, 6.0f * turns, alpha, PARTICLE_SPRITE_STAR);
            } break;
        case PARTICLE_ELEMENT_SHADOW: {
                particle_spell_pen(spell, 0.4f + 0.4f * mix, 1.1f);
                particle_spell_glow(spell, position, 1.4f * size, 0.75f * alpha);
                particle_spell_pen_lit(spell, 0x0C0414, 0.5f);
                particle_spell_put(spell, position, 0.7f * size, alpha, PARTICLE_FLAG_SOLID);
            } break;
        case PARTICLE_ELEMENT_NATURE: {
                particle_spell_pen(spell, mix, 0.8f);
                spell->pen_flags = PARTICLE_FLAG_LIT;
                particle_skill_leaf(spell, position, 1.1f * size, 6.0f * mix + 4.0f * turns, 5.0f * turns, 3.0f * mix, alpha, PARTICLE_LEAF_TREE);
            } break;
        case PARTICLE_ELEMENT_WIND: {
                particle_spell_pen(spell, 0.3f + 0.5f * mix);
                particle_spell_segment(
                    spell, particle_skill_offset(position, direction, -4.0f * size), particle_skill_offset(position, direction, 4.0f * size),
                    0.45f * size, 0.7f * alpha, PARTICLE_SPRITE_STRIP
                );
            } break;
        case PARTICLE_ELEMENT_EARTH: {
                particle_spell_pen_lit(spell, mix < 0.6f ? spell->state->color_start : spell->state->color_end);
                particle_spell_cube(spell, position, 0.9f * size, hash, turns, alpha);
            } break;
        case PARTICLE_ELEMENT_BONE: {
                particle_spell_pen_lit(spell, spell->state->color_start);
                particle_spell_segment(
                    spell, particle_skill_offset(position, direction, -1.8f * size), particle_skill_offset(position, direction, 1.8f * size),
                    0.75f * size, alpha, PARTICLE_SPRITE_BONE
                );
            } break;
        case PARTICLE_ELEMENT_ARROWS: {
                particle_spell_pen_lit(spell, 0xD8C8A0);
                particle_spell_segment(
                    spell, particle_skill_offset(position, direction, -2.6f * size), particle_skill_offset(position, direction, 2.6f * size),
                    0.45f * size, alpha, PARTICLE_SPRITE_ARROW
                );
            } break;
        case PARTICLE_ELEMENT_BLADES: {
                particle_spell_pen(spell, 0.3f, 0.55f);
                spell->pen_flags = 0;
                particle_spell_segment(
                    spell, particle_skill_offset(position, direction, -2.8f * size), particle_skill_offset(position, direction, 2.8f * size),
                    size, alpha, PARTICLE_SPRITE_SWORD
                );
            } break;
        default: {
                // Drops of poison, water + blood
                particle_spell_pen(spell, 0.2f + 0.8f * mix, 0.9f);
                particle_spell_put(spell, position, 0.6f * size, alpha, PARTICLE_FLAG_SOLID | PARTICLE_FLAG_FLAME);
            } break;
    }
}

// Projectile of an element, -1 = the element has its own one
inline
int32 particle_shape_projectile(int32 element) NO_EXCEPT
{
    switch (element) {
        case PARTICLE_ELEMENT_FIRE: return PARTICLE_PROJECTILE_FIREBALL;
        case PARTICLE_ELEMENT_ICE: return PARTICLE_PROJECTILE_ICE;
        case PARTICLE_ELEMENT_LIGHTNING: return PARTICLE_PROJECTILE_LIGHTNING;
        case PARTICLE_ELEMENT_HOLY: return PARTICLE_PROJECTILE_HOLY;
        case PARTICLE_ELEMENT_SHADOW: return PARTICLE_PROJECTILE_SHADOW;
        case PARTICLE_ELEMENT_POISON: return PARTICLE_PROJECTILE_POISON;
        case PARTICLE_ELEMENT_WATER: return PARTICLE_PROJECTILE_WATER;
        case PARTICLE_ELEMENT_BLOOD: return PARTICLE_PROJECTILE_BLOOD;
        case PARTICLE_ELEMENT_ARCANE: return PARTICLE_PROJECTILE_ARCANE;
        case PARTICLE_ELEMENT_WIND: return PARTICLE_PROJECTILE_WIND;
        case PARTICLE_ELEMENT_EARTH: return PARTICLE_PROJECTILE_ROCK;
        case PARTICLE_ELEMENT_BONE: return PARTICLE_PROJECTILE_BONE;
        case PARTICLE_ELEMENT_ARROWS: return PARTICLE_PROJECTILE_ARROW;
        default: return -1;
    }
}

// Spikes of an element that come out of the ground, -1 = it has none
inline
int32 particle_shape_spikes(int32 element) NO_EXCEPT
{
    switch (element) {
        case PARTICLE_ELEMENT_ICE: return PARTICLE_SPIKES_ICE;
        case PARTICLE_ELEMENT_NATURE: return PARTICLE_SPIKES_THORNS;
        case PARTICLE_ELEMENT_ARCANE: return PARTICLE_SPIKES_CRYSTAL;
        case PARTICLE_ELEMENT_EARTH: return PARTICLE_SPIKES_ROCK;
        case PARTICLE_ELEMENT_BONE: return PARTICLE_SPIKES_BONES;
        default: return -1;
    }
}

/**
 * Time a projectile needs between two points
 *
 * @param const ParticleSpell*  spell   Spell of the shape
 * @param v3_f32                from    [world units]
 * @param v3_f32                to      [world units]
 *
 * @return f32 [s]
 */
inline
f32 particle_shape_flight_time(const ParticleSpell* const spell, v3_f32 from, v3_f32 to) NO_EXCEPT
{
    const v3_f32 way = { to.x - from.x, to.y - from.y, to.z - from.z };

    return particle_shape_way_time(
        sqrtf(way.x * way.x + way.y * way.y + way.z * way.z), PARTICLE_SHAPE_SPEED, particle_skill_speed(spell->state)
    );
}

// Alpha of the round core of a large orb, 0 = the projectile has its own one or consists of loose pieces
inline
f32 particle_shape_orb_core(int32 element) NO_EXCEPT
{
    switch (element) {
        case PARTICLE_ELEMENT_FIRE:
        case PARTICLE_ELEMENT_HOLY: return 1.0f;
        case PARTICLE_ELEMENT_WATER:
        case PARTICLE_ELEMENT_POISON:
        case PARTICLE_ELEMENT_BLOOD: return 0.85f;
        case PARTICLE_ELEMENT_ICE: return 0.7f;
        case PARTICLE_ELEMENT_ARCANE:
        case PARTICLE_ELEMENT_LIGHTNING: return 0.5f;
        default: return 0.0f;
    }
}

/**
 * Surface of a large orb: pieces of the element boil out of it, the glowing ones also have rays (e.g. a sun)
 *
 * @param ParticleSpell*    spell   Spell
 * @param int32             element ParticleElement
 * @param v3_f32            center  Relative to the figure [world units]
 * @param f32               radius  [world units]
 * @param uint32            hash    Seed
 * @param f32               age     Time since its start [s]
 * @param f32               amount  Factor of the number of pieces
 *
 * @return void
 */
inline
void particle_shape_orb(ParticleSpell* const spell, int32 element, v3_f32 center, f32 radius, uint32 hash, f32 age, f32 amount) NO_EXCEPT
{
    const bool is_solid = particle_element_is_matter(element);
    const int32 count = (int32) ((f32) PARTICLE_SHAPE_ORB_PIECES * oms_min(amount, 1.0f));
    f32 sin_a;
    f32 cos_a;
    SINCOSF(0.7f * age, sin_a, cos_a);

    // Round core, the pieces in front of it are the pattern of its surface
    const f32 core = particle_shape_orb_core(element);
    if (core > 0.0f) {
        particle_spell_pen(spell, element == PARTICLE_ELEMENT_FIRE || element == PARTICLE_ELEMENT_HOLY ? 0.2f : 0.7f, 1.1f);
        particle_spell_put(spell, center, 0.95f * radius, core, PARTICLE_FLAG_SOLID);
    }

    // Corona with soft rays
    if (!is_solid && spell->state->glow) {
        particle_spell_pen(spell, 1.0f, 0.8f);
        particle_spell_glow(spell, center, 1.9f * radius, 0.45f);
        const bool has_rays = element == PARTICLE_ELEMENT_FIRE || element == PARTICLE_ELEMENT_HOLY || element == PARTICLE_ELEMENT_ARCANE;
        const int32 rays = has_rays ? (int32) ((f32) PARTICLE_SHAPE_ORB_RAYS * oms_min(amount, 1.0f)) : 0;
        for (int32 i = 0; i < rays; ++i) {
            const uint32 h = particle_spell_hash(hash, i + 1100);
            const v3_f32 side = particle_random_direction(h, -1.0f);
            const v3_f32 way = { side.x * cos_a + side.z * sin_a, side.y, side.z * cos_a - side.x * sin_a };
            const f32 length = 1.35f + 0.35f * particle_wave(spell->time, 0.5f, particle_random(h, 5));
            particle_spell_pen(spell, 0.6f, 1.1f);
            particle_spell_segment(
                spell, particle_skill_offset(center, way, 0.7f * radius), particle_skill_offset(center, way, 1.2f * length * radius),
                0.16f * radius, 0.35f, PARTICLE_SPRITE_STRIP
            );
        }
    }

    for (int32 i = 0; i < count; ++i) {
        // Evenly distributed, the whole surface turns
        const uint32 h = particle_spell_hash(hash, i + 1000);
        const f32 y = 1.0f - 2.0f * ((f32) i + 0.5f) / (f32) count;
        const v3_f32 side = particle_spell_at_angle((f32) i * 2.39996f, sqrtf(1.0f - y * y), y);
        const v3_f32 way = { side.x * cos_a + side.z * sin_a, side.y, side.z * cos_a - side.x * sin_a };
        if (is_solid) {
            particle_shape_piece(
                spell, element, particle_skill_offset(center, way, 0.72f * radius), way, 0.42f * radius * particle_spell_random(h, 1, 0.8f, 1.2f), h, 0.1f * age, 1.0f
            );
            continue;
        }

        const f64 rounds = (f64) age * (f64) particle_spell_random(h, 2, 0.5f, 0.9f) + (f64) particle_random(h, 3);
        const f32 t = (f32) (rounds - floor(rounds));
        if (i % 3 == 0) {
            // Darker spot on the surface
            particle_spell_pen(spell, 1.0f, 0.7f);
            particle_spell_glow(spell, particle_skill_offset(center, way, 0.96f * radius), 0.42f * radius, 0.55f * particle_spell_bell(t, 0.3f, 0.4f));
            continue;
        }
        particle_shape_piece(
            spell, element, particle_skill_offset(center, way, (0.8f + 0.4f * t) * radius), way,
            0.32f * radius * (1.0f - 0.6f * t) * particle_spell_random(h, 1, 0.7f, 1.2f), h, 0.3f * age, particle_spell_bell(t, 0.2f, 0.5f)
        );
    }
}

/**
 * Projectile of an element between two points + its impact
 *
 * @param ParticleSpell*    spell   Spell
 * @param int32             element ParticleElement
 * @param v3_f32            from    Relative to the figure [world units]
 * @param v3_f32            to      Relative to the figure [world units]
 * @param f32               size    Radius with the factor of the settings [world units]
 * @param uint32            hash    Seed
 * @param f32               age     Time since its start [s]
 * @param f32               left    Duration of the impact [s]
 * @param f32               amount  Factor of the loose particles behind it
 *
 * @return void
 */
inline
void particle_shape_projectile_add(
    ParticleSpell* const spell, int32 element, v3_f32 from, v3_f32 to, f32 size, uint32 hash, f32 age, f32 left, f32 amount
) NO_EXCEPT
{
    const f32 flight = particle_shape_flight_time(spell, from, to);
    if (age < 0.0f || age >= flight + left) {
        return;
    }

    const bool is_large = spell->size >= PARTICLE_SHAPE_ORB_SIZE;
    if (is_large) {
        size *= 0.25f + 0.75f * particle_spell_ease(particle_spell_ramp(age, 0.0f, oms_min(PARTICLE_SHAPE_ORB_GROW, 0.5f * flight)));
        if (age < flight && element != PARTICLE_ELEMENT_ARROWS && element != PARTICLE_ELEMENT_BLADES) {
            particle_shape_orb(spell, element, particle_skill_between(from, to, age / flight), size, hash, age, amount);
        }
    }

    const v3_f32 way = { to.x - from.x, to.y - from.y, to.z - from.z };
    const f32 length = oms_max(sqrtf(way.x * way.x + way.y * way.y + way.z * way.z), 0.1f);
    const v3_f32 direction = { way.x / length, way.y / length, way.z / length };
    const int32 variant = particle_shape_projectile(element);
    if (variant < 0) {
        if (age < flight) {
            const v3_f32 head = particle_skill_between(from, to, age / flight);
            const f32 tail = oms_min(1.8f, length * age / flight);
            particle_spell_pen(spell, 0.6f);
            particle_spell_segment(spell, head, particle_skill_offset(head, direction, -tail), 1.6f * size, 0.6f, PARTICLE_SPRITE_PILLAR);
            particle_shape_piece(spell, element, head, direction, 1.2f * size, hash, 2.0f * age, 1.0f);
            particle_spell_light(spell, head, 0.6f);

            return;
        }

        // It sticks in the target
        const f32 rest = age - flight;
        particle_shape_piece(spell, element, particle_skill_offset(to, direction, -1.6f * size), direction, 1.2f * size, hash, 0.0f, 1.0f - particle_spell_ramp(rest / left, 0.6f, 1.0f));
        particle_spell_sparks(spell, to, hash, 14, 3.0f, rest, 0.5f);
        particle_skill_flash(spell, to, 3.0f * size, rest, 0.18f);
        particle_spell_light(spell, to, 1.0f - particle_spell_ramp(rest, 0.0f, 0.3f));

        return;
    }

    ParticleShapePart part;
    ParticleEmitterState* const state = particle_shape_part_init(spell, &part, PARTICLE_PROJECTILE, variant, hash);

    // The whole projectile + its impact are scaled, a slow one leaves as many particles behind it as a fast one
    const f32 scale = spell->size;
    state->rate *= amount * oms_clamp(particle_skill_delay(spell->state), 1.0f, 5.0f);
    state->size_start = size / scale;
    state->size_end = 0.3f * state->size_start;
    state->life = flight + left;
    state->height = length / scale;
    state->gravity /= oms_max(scale, 1.0f);

    ParticleSpellPart cast;
    cast.age = age;
    cast.t = age / state->life;
    cast.hash = hash;
    if (age < flight) {
        // Its way is above the emitter + the arrow drops a bit
        quaternion rotation = particle_shape_rotation(way);
        const f32 drop = variant == PARTICLE_PROJECTILE_ARROW ? 0.5f * scale : 0.0f;
        const v3_f32 up = quat_rotate_vec3(rotation, { 0.0f, 1.0f, 0.0f });
        rotation = particle_shape_rotation({ way.x + drop * up.x, way.y + drop * up.y, way.z + drop * up.z });
        particle_shape_part_start(spell, &part, particle_skill_offset(from, up, -PARTICLE_SKILL_CHEST * scale), rotation, scale, age);
        part.spell.size = scale;
        particle_spell_projectile_flight(&part.spell, &cast, flight);
    } else {
        // The pieces fall to the ground of the figure
        particle_shape_part_start(spell, &part, { to.x, 0.0f, to.z }, { 0.0f, 0.0f, 0.0f, 1.0f }, scale, age);
        part.spell.size = scale;
        particle_spell_projectile_impact(
            &part.spell, { 0.0f, to.y / scale, 0.0f }, { 0.35f * direction.x, 0.35f * direction.y, 0.35f * direction.z }, hash, age - flight, left
        );
    }
    particle_shape_part_end(spell, &part);
}

/**
 * Column of an element that shoots out of the ground
 *
 * @param ParticleSpell*    spell       Spell
 * @param int32             element     ParticleElement
 * @param v3_f32            position    Ground, relative to the figure [world units]
 * @param f32               radius      [world units]
 * @param f32               height      [world units]
 * @param int32             count       Number of pieces
 * @param uint32            hash        Seed
 * @param f32               age         Time since its start [s]
 * @param f32               life        [s]
 *
 * @return void
 */
inline
void particle_shape_eruption(
    ParticleSpell* const spell, int32 element, v3_f32 position, f32 radius, f32 height, int32 count, uint32 hash, f32 age, f32 life
) NO_EXCEPT
{
    if (age < 0.0f || age >= life) {
        return;
    }

    const f32 t = age / life;
    const int32 spikes = particle_shape_spikes(element);
    if (spikes >= 0 && count <= PARTICLE_SHAPE_ERUPTION_SMALL) {
        // Many small ones are next to each other, they don't need the details
        const f32 up = particle_spell_ease(particle_spell_ramp(age, 0.0f, 0.15f)) * (1.0f - particle_spell_ramp(t, 0.75f, 1.0f));
        const int32 parts = oms_max(count - 2, 1);
        for (int32 i = 0; i < parts; ++i) {
            const uint32 h = particle_spell_hash(hash, i);
            const v3_f32 base = particle_spell_at_angle(OMS_TWO_PI_F32 * ((f32) i + particle_random(h, 1)) / (f32) parts, 0.5f * radius, 0.0f);
            const f32 length = height * particle_spell_random(h, 2, 0.6f, 1.0f) * up;
            const v3_f32 foot = { position.x + base.x, position.y - 0.05f, position.z + base.z };
            const v3_f32 tip = { foot.x + 0.8f * length * base.x, position.y + length, foot.z + 0.8f * length * base.z };
            particle_spell_pen(spell, 0.3f + 0.4f * particle_random(h, 3), element == PARTICLE_ELEMENT_NATURE ? 0.7f : 0.55f);
            spell->pen_flags = element == PARTICLE_ELEMENT_ICE || element == PARTICLE_ELEMENT_ARCANE ? 0U : (uint32) PARTICLE_FLAG_LIT;
            particle_spell_segment(
                spell, foot, tip, oms_clamp(0.16f * height, 0.07f, 0.24f), oms_min(4.0f * up, 1.0f),
                element == PARTICLE_ELEMENT_BONE ? PARTICLE_SPRITE_BONE : PARTICLE_SPRITE_SPIKE
            );
        }
        if (age < 0.6f) {
            for (int32 i = 0; i < 2; ++i) {
                const uint32 h = particle_spell_hash(hash, i + 20);
                const v3_f32 side = particle_spell_at_angle(OMS_TWO_PI_F32 * particle_random(h, 1), radius * (0.4f + 1.6f * age), 0.0f);
                particle_shape_piece(
                    spell, element, { position.x + side.x, position.y + 0.08f + 3.2f * age * (0.6f - age), position.z + side.z },
                    { 0.0f, 1.0f, 0.0f }, 0.07f, h, 2.0f * age, 1.0f - age / 0.6f
                );
            }
        }

        return;
    }

    if (spikes >= 0) {
        ParticleShapePart part;
        ParticleEmitterState* const state = particle_shape_part_init(spell, &part, PARTICLE_SPIKES, spikes, hash);
        state->rate = (f32) count;
        state->spread = radius;
        state->height = height;
        state->life = life;
        state->burst = life;
        state->size_start = oms_clamp(0.12f * height, 0.08f, 0.24f);
        particle_shape_part_start(spell, &part, position, quat_axis_angle({ 0.0f, 1.0f, 0.0f }, 6.0f * particle_random(hash, 1)), 1.0f, age);
        particle_spell_spikes(&part.spell);
        particle_shape_part_end(spell, &part);

        return;
    }

    if (element == PARTICLE_ELEMENT_BLADES || element == PARTICLE_ELEMENT_ARROWS) {
        // They are pushed through the ground from below + sink again
        const f32 up = particle_spell_ease(particle_spell_ramp(age, 0.0f, 0.15f)) * (1.0f - particle_spell_ramp(t, 0.75f, 1.0f));
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(hash, i);
            const f32 place = sqrtf(((f32) i + 0.5f) / (f32) count);
            const v3_f32 base = particle_spell_at_angle((f32) i * 2.39996f + 6.0f * particle_random(hash, 2), radius * place, 0.0f);
            const f32 length = 0.8f * height * particle_spell_random(h, 1, 0.6f, 1.0f);
            const v3_f32 foot = { position.x + base.x, position.y + (up - 1.0f) * length, position.z + base.z };
            const v3_f32 top = { foot.x + 0.35f * length * base.x / radius, foot.y + length, foot.z + 0.35f * length * base.z / radius };
            if (element == PARTICLE_ELEMENT_BLADES) {
                particle_spell_pen(spell, 0.3f, 0.55f);
                spell->pen_flags = 0;
            } else {
                particle_spell_pen_lit(spell, 0xB89868);
            }
            particle_spell_segment(
                spell, foot, top, element == PARTICLE_ELEMENT_BLADES ? 0.17f : 0.09f, oms_min(4.0f * up, 1.0f),
                element == PARTICLE_ELEMENT_BLADES ? PARTICLE_SPRITE_SWORD : PARTICLE_SPRITE_SPIKE
            );
        }
        particle_skill_ring(spell, position, 1.2f * radius, age, 0.45f);
        particle_spell_sparks(spell, { position.x, position.y + 0.1f, position.z }, hash, count, 3.0f, age, 0.5f);

        return;
    }

    // Light that shoots up
    const f32 grow = particle_spell_ease(particle_spell_ramp(t, 0.0f, 0.2f));
    const f32 end = 1.0f - particle_spell_ramp(t, 0.35f, 0.9f);
    const v3_f32 top = { position.x, position.y + height * grow, position.z };
    if (element == PARTICLE_ELEMENT_LIGHTNING && count <= PARTICLE_SHAPE_ERUPTION_SMALL) {
        // Short arc, it changes like a real lightning bolt
        const uint32 frame = rand_hash(hash + (uint32) (int64) floor(spell->time * PARTICLE_SPELL_BOLT_RATE));
        v3_f32 points[4] = { position };
        for (int32 i = 1; i < 4; ++i) {
            const uint32 h = particle_spell_hash(frame, i);
            points[i] = {
                position.x + particle_spell_random(h, 1, -0.7f, 0.7f) * radius, position.y + 0.45f * height * (f32) i,
                position.z + particle_spell_random(h, 2, -0.7f, 0.7f) * radius
            };
        }
        particle_spell_pen(spell, 0.4f, 1.4f);
        particle_spell_rope(spell, points, 4, 0.07f, 0.03f, end, PARTICLE_SPRITE_BEAM);
    } else if (element == PARTICLE_ELEMENT_LIGHTNING) {
        particle_spell_bolt(spell, position, { top.x, position.y + 1.6f * height, top.z }, hash, 0.06f, end);
        particle_spell_bolt(spell, position, { top.x + 0.5f * radius, position.y + height, top.z }, hash + 1U, 0.03f, end);
    } else if (spell->state->glow) {
        particle_spell_pen(spell, 1.0f, 0.9f);
        particle_spell_segment(spell, position, top, 0.9f * radius, 0.55f * end, PARTICLE_SPRITE_PILLAR);
        particle_spell_pen(spell, 0.1f, 1.1f);
        particle_spell_segment(spell, position, top, 0.35f * radius, 0.7f * end, PARTICLE_SPRITE_PILLAR);
    }
    particle_skill_ring(spell, position, 1.3f * radius, age, 0.5f);

    // Pieces that are thrown up + fall back
    const f32 gravity = oms_max(spell->state->gravity, 1.0f);
    const f32 speed = sqrtf(2.0f * gravity * height);
    const f32 size = oms_clamp(0.12f * height, 0.07f, 0.2f);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 40);
        const f32 own = age - 0.3f * life * particle_random(h, 1);
        if (own < 0.0f) {
            continue;
        }

        const v3_f32 side = particle_spell_at_angle(OMS_TWO_PI_F32 * particle_random(h, 2), radius * particle_spell_random(h, 3, 0.2f, 1.0f), 0.0f);
        f32 in_air;
        const v3_f32 way = particle_spell_throw(
            { 0.4f * side.x, 0.05f, 0.4f * side.z }, { side.x, speed * particle_spell_random(h, 4, 0.45f, 1.0f), side.z }, gravity, own, &in_air
        );
        particle_shape_piece(
            spell, element, { position.x + way.x, position.y + way.y + 0.5f * size, position.z + way.z }, { 0.0f, 1.0f, 0.0f },
            size * particle_spell_random(h, 5, 0.6f, 1.2f), h, in_air, 1.0f - particle_spell_ramp(own / life, 0.3f, 0.7f)
        );
    }
    particle_spell_light(spell, { position.x, position.y + 0.5f * height, position.z }, end);
}

/**
 * Small copy of the own effect of the skill or, if it can't be used there, the element comes out of the ground
 *
 * @param ParticleSpell*    spell       Spell
 * @param v3_f32            position    Ground, relative to the figure [world units]
 * @param f32               radius      [world units]
 * @param uint32            hash        Seed
 * @param f32               age         Time since its start [s]
 * @param f32               life        Longest duration [s]
 * @param f32               amount      Factor of the parts of the skill
 *
 * @return void
 */
inline
void particle_shape_spawn(ParticleSpell* const spell, v3_f32 position, f32 radius, uint32 hash, f32 age, f32 life, f32 amount) NO_EXCEPT
{
    if (age < 0.0f || age >= life) {
        return;
    }

    const int32 skill = spell->state->variant;
    if (!particle_skill_is_spawnable(skill)) {
        particle_shape_eruption(
            spell, particle_skill_element(spell->state), position, 0.8f * radius, oms_clamp(1.6f * radius, 0.8f, 2.8f), (int32) (22.0f * oms_min(radius, 1.5f)) + 6,
            hash, age, oms_min(life, 1.8f)
        );

        return;
    }

    ParticleShapePart part;
    ParticleEmitterState* const state = particle_shape_part_init(spell, &part, PARTICLE_SKILL, skill, hash);
    state->life = oms_min(state->life, life);
    state->burst = life;

    // More or fewer parts than usual also change the copies
    state->rate = oms_max(state->rate * amount * spell->state->rate / PARTICLE_SKILL_LOOKS[skill].rate, 1.0f);
    const f32 scale = oms_clamp(radius / state->spread, 0.25f, 2.0f);
    particle_shape_part_start(spell, &part, position, { 0.0f, 0.0f, 0.0f, 1.0f }, scale, age);
    particle_spell_skill(&part.spell);
    particle_shape_part_end(spell, &part);
}

/**
 * Copy of a skill that starts at the figure (PARTICLE_SKILL_PLACE_FORWARD) in another direction
 *
 * @param ParticleSpell*    spell   Spell
 * @param f32               yaw     Direction [rad]
 * @param f32               length  Way of the skill [world units]
 * @param f32               start   Distance to the figure [world units]
 * @param uint32            hash    Seed
 * @param f32               age     Time since its start [s]
 * @param f32               life    Longest duration [s]
 * @param f32               amount  Factor of the parts of the skill
 *
 * @return void
 */
inline
void particle_shape_forward(ParticleSpell* const spell, f32 yaw, f32 length, f32 start, uint32 hash, f32 age, f32 life, f32 amount) NO_EXCEPT
{
    if (age < 0.0f || age >= life) {
        return;
    }

    ParticleShapePart part;
    const int32 skill = spell->state->variant;
    ParticleEmitterState* const state = particle_shape_part_init(spell, &part, PARTICLE_SKILL, skill, hash);
    state->size_factor = spell->state->size_factor;
    state->speed = spell->state->speed;
    state->life = oms_min(state->life + particle_skill_delay(state), life);
    state->burst = life;
    state->rate = oms_max(state->rate * amount * spell->state->rate / PARTICLE_SKILL_LOOKS[skill].rate, 1.0f);
    state->height = length;
    particle_shape_part_start(
        spell, &part, particle_spell_at_angle(yaw, start, 0.0f), quat_axis_angle({ 0.0f, 1.0f, 0.0f }, yaw), 1.0f, age
    );
    particle_spell_skill_own(&part.spell, false);
    particle_shape_part_end(spell, &part);
}

/**
 * Circle on the ground that shows the area
 *
 * @param ParticleSpell*    spell       Spell
 * @param v3_f32            position    Relative to the figure [world units]
 * @param f32               radius      [world units]
 * @param f32               age         Time since the cast [s]
 * @param f32               alpha       0.0 - 1.0
 * @param ParticleSprite    shape       PARTICLE_SPRITE_WARNING_CIRCLE or PARTICLE_SPRITE_RUNES
 *
 * @return void
 */
inline
void particle_shape_circle(ParticleSpell* const spell, v3_f32 position, f32 radius, f32 age, f32 alpha, ParticleSprite shape) NO_EXCEPT
{
    particle_spell_pen(spell, 0.7f, spell->state->glow ? 1.0f : 0.5f);
    position.y += PARTICLE_SPELL_GROUND;
    particle_spell_ground(
        spell, position, radius * (0.6f + 0.4f * particle_spell_ease(particle_spell_ramp(age, 0.0f, 0.3f))),
        shape == PARTICLE_SPRITE_RUNES ? 0.5f * age : 0.0f, 0.0f, alpha, shape
    );
}

// Light in the hands of the figure before something leaves them
inline
void particle_shape_charge(ParticleSpell* const spell, f32 age, f32 end) NO_EXCEPT
{
    if (age >= end + 0.2f) {
        return;
    }

    const f32 power = age < end ? 0.4f + 0.6f * age / end : 1.0f - (age - end) / 0.2f;
    particle_spell_pen(spell, 0.4f, 1.2f);
    particle_spell_glow(spell, { 0.0f, PARTICLE_SKILL_CHEST, 0.3f }, 0.32f * power, 0.8f * power);
    if (!particle_element_is_matter(particle_skill_element(spell->state))) {
        particle_spell_light(spell, { 0.0f, PARTICLE_SKILL_CHEST, 0.4f }, 0.5f * power);
    }
}

// Shapes

inline
void particle_shape_projectiles(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_shape_parts(state);

    // Large ones start in front of the figure, they don't touch each other or the ground
    const f32 growth = particle_shape_growth(spell);
    const f32 above = state->size_start + 0.15f;
    particle_shape_charge(spell, cast->age, PARTICLE_SHAPE_CAST_TIME);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        const f32 side = count > 1 ? (f32) i - 0.5f * (f32) (count - 1) : 0.0f;

        // The middle one is the first
        const f32 start = PARTICLE_SHAPE_CAST_TIME + 0.13f * (f32) ((i * 3 + 1) % count);
        const v3_f32 from = {
            (0.35f + 1.6f * growth) * side, oms_max(PARTICLE_SKILL_CHEST + (count > 1 && (i & 1) ? 0.45f : 0.0f), above), 0.4f + growth
        };
        const v3_f32 to = { (0.55f + 1.6f * growth) * side, oms_max(0.9f, 0.8f * state->size_start), distance + (count > 1 ? particle_spell_random(h, 1, -0.7f, 0.7f) : 0.0f) };
        const f32 hit = start + particle_shape_flight_time(spell, from, to);
        const f32 left = oms_max(state->life - hit, 0.3f);
        particle_shape_projectile_add(spell, element, from, to, state->size_start, h, cast->age - start, left, 1.0f);
        particle_shape_spawn(
            spell, { to.x, 0.0f, to.z }, state->spread, h, cast->age - hit, left, count > 1 ? 0.4f : 0.8f
        );
    }
}

inline
void particle_shape_sky_projectile(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_shape_parts(state);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);

        // Several ones hit one after the other
        const v3_f32 ground = i ? particle_spell_at_angle(OMS_TWO_PI_F32 * particle_random(h, 1), 0.8f * state->spread, 0.0f) : v3_f32{};
        const v3_f32 to = { ground.x, 0.1f + 0.5f * particle_shape_growth(spell), distance + ground.z };
        const v3_f32 from = { to.x + 0.3f * state->height, to.y + state->height, to.z - 0.25f * state->height };
        const f32 start = PARTICLE_SHAPE_CAST_TIME + 0.25f * (f32) i;
        const f32 hit = start + particle_shape_flight_time(spell, from, to);
        const f32 age = cast->age - hit;
        const f32 left = oms_max(state->life - hit, 0.3f);
        if (age < 0.0f) {
            particle_shape_circle(spell, { to.x, 0.0f, to.z }, state->spread, cast->age, 0.8f, PARTICLE_SPRITE_WARNING_CIRCLE);
        }
        particle_shape_projectile_add(spell, element, from, to, state->size_start, h, cast->age - start, left, 1.0f);
        particle_skill_ring(spell, { to.x, 0.04f, to.z }, 1.3f * state->spread, age, 0.6f);
        particle_shape_eruption(spell, element, { to.x, 0.0f, to.z }, 0.5f * state->spread, 1.6f, 18, h, age, oms_min(left, 1.3f));
        if (particle_skill_is_spawnable(state->variant)) {
            particle_shape_spawn(spell, { to.x, 0.0f, to.z }, state->spread, h, age, left, 0.8f);
        }
    }
}

inline
void particle_shape_beam(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 start = 0.35f;
    const f32 age = cast->age - start;
    const f32 duration = oms_max(state->life - start - 0.4f, 0.2f);
    particle_shape_charge(spell, cast->age, start);
    if (age < 0.0f) {
        return;
    }

    // The whole beam is scaled, a thick one starts in front of the figure + doesn't touch the ground
    const f32 scale = spell->size;
    const f32 growth = particle_shape_growth(spell);
    const f32 axis = oms_max(PARTICLE_SKILL_CHEST, 1.3f * state->size_start + 0.1f);
    const f32 length = (distance - growth) * particle_spell_ramp(age, 0.0f, 0.18f);
    int32 variant;
    switch (element) {
        case PARTICLE_ELEMENT_FIRE: variant = PARTICLE_BEAM_FIRE; break;
        case PARTICLE_ELEMENT_ICE: variant = PARTICLE_BEAM_FROST; break;
        case PARTICLE_ELEMENT_LIGHTNING: variant = PARTICLE_BEAM_LIGHTNING; break;
        case PARTICLE_ELEMENT_SHADOW: variant = PARTICLE_BEAM_SHADOW; break;
        case PARTICLE_ELEMENT_BLOOD: variant = PARTICLE_BEAM_DRAIN; break;
        default: variant = PARTICLE_BEAM_MAGIC; break;
    }

    const bool is_matter = particle_element_is_matter(element) || element == PARTICLE_ELEMENT_WIND || element == PARTICLE_ELEMENT_NATURE;
    if (!is_matter && age < duration) {
        ParticleShapePart part;
        ParticleEmitterState* const beam = particle_shape_part_init(spell, &part, PARTICLE_BEAM, variant, cast->hash);
        const f32 end = 1.0f - particle_spell_ramp(age, duration - 0.2f, duration);
        beam->height = oms_max(length, 0.1f) / scale;
        beam->size_start = state->size_start / scale * end;
        beam->rate *= oms_clamp(scale, 1.0f, 4.0f);
        particle_shape_part_start(
            spell, &part, { 0.0f, axis - PARTICLE_SKILL_CHEST * scale, 0.3f + growth }, { 0.0f, 0.0f, 0.0f, 1.0f }, scale, age
        );
        part.spell.size = scale;
        particle_spell_beam(&part.spell);
        particle_shape_part_end(spell, &part);

        // A thick beam has round ends + a soft border
        if (scale >= PARTICLE_SHAPE_ORB_SIZE && variant != PARTICLE_BEAM_LIGHTNING) {
            const v3_f32 first = { 0.0f, axis, 0.3f + growth };
            const v3_f32 last = { 0.0f, axis, 0.3f + growth + length };
            const f32 thick = state->size_start * end;
            particle_spell_pen(spell, 0.7f, 1.1f);
            particle_spell_segment(spell, first, last, 2.6f * thick, 0.8f);
            particle_spell_pen(spell, 0.2f, 1.2f);
            particle_spell_segment(spell, first, last, 1.7f * thick, 1.0f);
            for (int32 i = 0; i < 2; ++i) {
                particle_spell_pen(spell, 1.0f);
                particle_spell_glow(spell, i ? last : first, 2.4f * thick, 0.7f);
                particle_spell_pen(spell, 0.2f, 1.2f);
                particle_spell_put(spell, i ? last : first, (i ? 1.0f : 0.8f) * thick, 1.0f, PARTICLE_FLAG_SOLID);
            }
        }

        // Pieces of the element wind around a thick beam
        for (int32 i = 0; i < PARTICLE_SHAPE_ORB_PIECES && scale >= PARTICLE_SHAPE_ORB_SIZE; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i + 1000);
            const f64 rounds = (f64) age * (f64) particle_spell_random(h, 1, 1.2f, 1.8f) + (f64) particle_random(h, 2);
            const f32 t = (f32) (rounds - floor(rounds));
            const v3_f32 side = particle_spell_at_angle(OMS_TWO_PI_F32 * (particle_random(h, 3) + 0.8f * t), 1.15f * state->size_start, 0.0f);
            particle_shape_piece(
                spell, element, { side.x, axis + side.z, 0.3f + growth + length * t }, { 0.0f, 0.0f, 1.0f },
                0.3f * state->size_start * particle_spell_random(h, 4, 0.6f, 1.2f), h, 2.0f * age, particle_spell_bell(t, 0.1f, 0.3f) * end
            );
        }
    }

    // Matter can't be a ray, it is a dense stream of pieces
    const bool has_drops = element == PARTICLE_ELEMENT_POISON || element == PARTICLE_ELEMENT_WATER;
    if (is_matter || has_drops) {
        // A thick stream has more + larger pieces
        const f32 flight = distance / 16.0f;
        const int32 count = (int32) (duration * (is_matter ? 30.0f : 24.0f) * oms_clamp(scale * sqrtf(scale), 1.0f, 12.0f));
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i);
            const f32 own = age - duration * (f32) i / (f32) count;
            if (own < 0.0f || own >= flight) {
                continue;
            }

            const f32 t = own / flight;
            const v3_f32 side = particle_spell_at_angle(OMS_TWO_PI_F32 * particle_random(h, 1), 0.14f * scale * particle_random(h, 2), 0.0f);
            particle_shape_piece(
                spell, element, { side.x, axis + side.z, 0.4f + growth + (distance - growth) * t }, { 0.0f, 0.0f, 1.0f },
                1.1f * state->size_start / sqrtf(scale), h, 2.0f * own, particle_spell_ramp(t, 0.0f, 0.1f)
            );
        }
    }

    // Stream of hits at the target
    const int32 hits = (int32) (duration * 7.0f);
    for (int32 i = 0; i < hits; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 200);
        const f32 own = age - 0.2f - duration * (f32) i / (f32) hits;
        if (own >= 0.0f && own < 0.7f) {
            particle_spell_sparks(spell, { 0.0f, axis, distance + 0.3f }, h, 5, 3.0f * sqrtf(scale), own, 0.5f);
        }
    }
    if (particle_skill_is_spawnable(state->variant)) {
        particle_shape_spawn(spell, { 0.0f, 0.0f, distance + 0.3f }, state->spread, cast->hash, age - 0.2f, state->life - start - 0.2f, 0.5f);
    }
}

inline
void particle_shape_cone(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const bool is_forward = PARTICLE_SKILL_LOOKS[state->variant].place == PARTICLE_SKILL_PLACE_FORWARD;
    const f32 flight = 0.65f;
    const f32 duration = oms_max(state->life - flight - 0.2f, 0.2f);

    // Tangent of half of the angle of the cone
    const f32 width = 0.5f;
    const bool is_matter = particle_element_is_matter(element);
    const int32 count = is_matter ? 90 : 260;
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i);
        const f32 age = cast->age - PARTICLE_SHAPE_CAST_TIME - duration * ((f32) i + particle_random(h, 1)) / (f32) count;
        if (age < 0.0f || age >= flight) {
            continue;
        }

        const f32 t = age / flight;
        const f32 way = distance * (1.0f - (1.0f - t) * sqrtf(1.0f - t));
        const v3_f32 side = particle_spell_at_angle(OMS_TWO_PI_F32 * particle_random(h, 2), width * sqrtf(particle_random(h, 3)), 0.0f);
        const f32 length = 1.0f / sqrtf(side.x * side.x + 0.16f * side.z * side.z + 1.0f);
        const v3_f32 direction = { side.x * length, 0.4f * side.z * length, length };
        const v3_f32 position = {
            direction.x * way, oms_max(PARTICLE_SKILL_CHEST + direction.y * way, 0.1f), 0.35f + direction.z * way
        };
        const f32 alpha = particle_spell_bell(t, 0.08f, 0.45f);
        if (!is_matter && i % 3 == 0) {
            // Mist between the pieces
            particle_spell_pen(spell, 0.5f + 0.5f * t, 0.8f);
            particle_spell_glow(spell, position, 0.1f + 0.5f * t, 0.5f * alpha);
        } else {
            particle_shape_piece(
                spell, element, position, direction, state->size_start * (is_matter ? 1.0f : 0.5f + 0.9f * t) * particle_spell_random(h, 4, 0.6f, 1.2f),
                h, 1.5f * age, alpha
            );
        }
    }

    const f32 active = particle_spell_ramp(cast->age, PARTICLE_SHAPE_CAST_TIME, 0.4f) * (1.0f - particle_spell_ramp(cast->age, duration, state->life));
    if (element == PARTICLE_ELEMENT_LIGHTNING && active > 0.0f) {
        const uint32 frame = (uint32) (cast->age * 7.0f);
        for (int32 i = 0; i < 6; ++i) {
            const uint32 h = particle_spell_hash(cast->hash + 31U * frame, i);
            const v3_f32 end = particle_spell_at_angle(width * 1.8f * (((f32) i + particle_random(h, 1)) / 6.0f - 0.5f), distance * particle_spell_random(h, 2, 0.6f, 1.0f), 0.0f);
            particle_spell_bolt(
                spell, { 0.0f, PARTICLE_SKILL_CHEST, 0.35f }, { end.x, particle_spell_random(h, 3, 0.1f, 1.8f), end.z }, h, 0.035f, active
            );
        }
    }

    // Outline of the hit area
    if (!is_forward || is_matter) {
        particle_spell_pen(spell, 0.7f, 0.6f);
        particle_spell_ground(spell, { 0.0f, PARTICLE_SPELL_GROUND, 0.0f }, distance, 0.0f, 0.0f, 0.35f * active, PARTICLE_SPRITE_WARNING_CONE);
    }
    if (!is_matter) {
        particle_spell_light(spell, { 0.0f, PARTICLE_SKILL_CHEST, 0.3f * distance }, active);
        particle_spell_light(spell, { 0.0f, PARTICLE_SKILL_CHEST, 0.75f * distance }, active);
    }

    // What the figure hits in the cone
    for (int32 i = 0; i < 3 && particle_skill_is_spawnable(state->variant); ++i) {
        const v3_f32 place = particle_spell_at_angle(0.3f * (f32) (i - 1), distance * (i == 1 ? 0.95f : 0.7f), 0.0f);
        const f32 start = 0.5f + 0.15f * (f32) i;
        particle_shape_spawn(spell, place, state->spread, particle_spell_hash(cast->hash, i + 70), cast->age - start, state->life - start, 0.4f);
    }
}

inline
void particle_shape_sky_area(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_shape_parts(state);
    particle_shape_circle(spell, { 0.0f, 0.0f, distance }, 1.1f * state->spread, cast->age, 0.6f, PARTICLE_SPRITE_WARNING_CIRCLE);

    // All of them have hit the ground before the end
    const f32 duration = oms_max(state->life - particle_skill_delay(state) - 1.9f, 0.3f);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        const f32 place = state->spread * sqrtf(((f32) ((i * 7) % count) + particle_random(h, 1)) / (f32) count);
        const v3_f32 ground = particle_spell_at_angle((f32) i * 2.39996f + particle_random(cast->hash, 5), place, 0.05f);
        const v3_f32 to = { ground.x, ground.y, distance + ground.z };
        const v3_f32 from = { to.x + 0.15f * state->height, to.y + state->height, to.z - 0.2f * state->height };
        const f32 start = duration * (f32) i / (f32) count;
        if (element != PARTICLE_ELEMENT_LIGHTNING) {
            particle_shape_projectile_add(spell, element, from, to, state->size_start, h, cast->age - start, 0.8f, 0.3f);
            continue;
        }

        // Lightning strikes don't need any time
        const f32 age = cast->age - start - 0.4f;
        if (age >= 0.0f && age < 0.3f) {
            particle_spell_bolt(spell, { from.x, from.y, from.z }, to, h, 0.08f, 1.0f - age / 0.3f);
            particle_spell_light(spell, { to.x, 0.6f, to.z }, 1.5f * (1.0f - age / 0.3f));
        }
        particle_skill_flash(spell, { to.x, 0.15f, to.z }, 0.9f, age, 0.25f);
        particle_skill_ring(spell, { to.x, 0.04f, to.z }, 0.9f, age, 0.45f);
        particle_spell_sparks(spell, { to.x, 0.1f, to.z }, h, 12, 3.5f, age, 0.6f);
    }

    if (particle_skill_is_spawnable(state->variant)) {
        particle_shape_spawn(spell, { 0.0f, 0.0f, distance }, 0.8f * state->spread, cast->hash, cast->age - 0.7f, state->life - 0.7f, 0.7f);
    }
}

inline
void particle_shape_ground_area(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const v3_f32 center = { 0.0f, 0.0f, distance };
    const f32 warning = 0.45f;
    const f32 age = cast->age - warning;
    const f32 fade = particle_skill_fade(cast, 0.75f);
    particle_shape_circle(spell, center, 1.1f * state->spread, cast->age, 0.8f * fade, PARTICLE_SPRITE_WARNING_CIRCLE);
    if (age < 0.0f) {
        return;
    }

    particle_spell_pen(spell, 0.6f, state->glow ? 1.0f : 0.4f);
    particle_spell_ground(
        spell, { 0.0f, 2.0f * PARTICLE_SPELL_GROUND, distance }, 1.1f * state->spread * particle_spell_ease(particle_spell_ramp(age, 0.0f, 0.35f)),
        6.0f * particle_random(cast->hash, 1), 1.0f, 0.9f * fade, PARTICLE_SPRITE_CRACKS
    );

    // From the center to the border
    const int32 count = particle_shape_parts(state);
    const f32 radius = 1.1f * state->spread / sqrtf((f32) count);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        const f32 place = sqrtf(((f32) i + 0.3f) / (f32) count);
        const v3_f32 ground = particle_spell_at_angle((f32) i * 2.39996f + particle_random(cast->hash, 5), 0.9f * state->spread * place, 0.0f);
        particle_shape_eruption(
            spell, element, { ground.x, 0.0f, distance + ground.z }, radius, state->height * particle_spell_random(h, 1, 0.7f, 1.0f) * (1.2f - 0.4f * place),
            14, h, age - 0.7f * place, particle_shape_spikes(element) >= 0 || particle_element_is_matter(element) ? 2.2f : 1.4f
        );
    }
    if (particle_skill_is_spawnable(state->variant)) {
        particle_shape_spawn(spell, center, 0.9f * state->spread, cast->hash, age, state->life - warning, 0.7f);
    }
}

inline
void particle_shape_wall(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;

    // Lightning jumps between two posts, a single one would be dark
    const int32 count = oms_max(particle_shape_parts(state), element == PARTICLE_ELEMENT_LIGHTNING ? 2 : 1);
    const f32 half = state->spread;
    const f32 step = 2.0f * half / (f32) count;
    const f32 fade = particle_skill_fade(cast, 0.85f);
    const int32 spikes = particle_shape_spikes(element);
    const bool is_solid = spikes >= 0 || element == PARTICLE_ELEMENT_BLADES || element == PARTICLE_ELEMENT_ARROWS;
    v3_f32 previous = {};
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        const f32 x = -half + ((f32) i + 0.5f) * step;

        // It grows from the middle to both sides
        const f32 up = particle_spell_ease(particle_spell_ramp(cast->age, 0.5f * fabsf(x) / half, 0.5f * fabsf(x) / half + 0.3f));
        const f32 top = state->height * up;
        if (up <= 0.0f) {
            previous = { x, 0.0f, distance };
            continue;
        }

        if (is_solid) {
            // Two rows behind each other without gaps
            for (int32 row = 0; row < 2; ++row) {
                const uint32 hr = particle_spell_hash(h, row);
                const f32 height = top * particle_spell_random(hr, 1, 0.75f, 1.1f) * (row ? 0.8f : 1.0f) * (1.0f - particle_spell_ramp(cast->t, 0.88f, 1.0f));
                const v3_f32 foot = { x + (row ? 0.5f * step : 0.0f) + particle_spell_random(hr, 2, -0.1f, 0.1f), -0.05f, distance + 0.28f * (f32) (1 - 2 * row) };
                const v3_f32 tip = { foot.x + particle_spell_random(hr, 3, -0.2f, 0.2f), height, foot.z + particle_spell_random(hr, 4, -0.15f, 0.15f) };
                f32 width = 0.75f * step;
                ParticleSprite sprite = PARTICLE_SPRITE_SPIKE;
                particle_spell_pen(spell, particle_random(hr, 5), 0.7f);
                spell->pen_flags = PARTICLE_FLAG_LIT;
                if (element == PARTICLE_ELEMENT_ICE || element == PARTICLE_ELEMENT_ARCANE) {
                    particle_spell_pen(spell, 0.3f + 0.4f * particle_random(hr, 5), 0.45f);
                    spell->pen_flags = 0;
                } else if (element == PARTICLE_ELEMENT_NATURE) {
                    width *= 0.45f;
                } else if (element == PARTICLE_ELEMENT_BONE) {
                    width *= 0.6f;
                    sprite = PARTICLE_SPRITE_BONE;
                } else if (element == PARTICLE_ELEMENT_BLADES) {
                    particle_spell_pen(spell, 0.3f, 0.55f);
                    spell->pen_flags = 0;
                    width *= 0.6f;
                    sprite = PARTICLE_SPRITE_SWORD;
                } else if (element == PARTICLE_ELEMENT_ARROWS) {
                    particle_spell_pen_lit(spell, 0xB89868);
                    width *= 0.5f;
                }
                particle_spell_segment(spell, foot, tip, width, fade, sprite);
            }
            if (element == PARTICLE_ELEMENT_NATURE && i) {
                // Tendrils between the thorns
                v3_f32 points[5];
                for (int32 k = 0; k < 5; ++k) {
                    const f32 t = (f32) k / 4.0f;
                    points[k] = { x - step * (1.0f - t), top * (0.45f + 0.3f * particle_wave(0.0, 1.0f, 0.25f * (f32) i + 0.25f * t)), distance + 0.2f * sinf(6.0f * t) };
                }
                particle_spell_pen(spell, 1.0f, 0.7f);
                spell->pen_flags = PARTICLE_FLAG_LIT;
                particle_spell_rope(spell, points, 5, 0.09f, 0.07f, fade);
            }
        } else if (element == PARTICLE_ELEMENT_LIGHTNING) {
            // Posts of light, the lightning jumps between them
            const v3_f32 post = { x, 0.0f, distance };
            particle_spell_pen(spell, 0.5f, 1.1f);
            particle_spell_segment(spell, post, { x, top, distance }, 0.12f, 0.8f * fade, PARTICLE_SPRITE_PILLAR);
            for (int32 k = 0; i && k < 3; ++k) {
                const f32 y = (0.2f + 0.3f * (f32) k) * top;
                particle_spell_bolt(spell, { previous.x, y, distance }, { x, y, distance }, h + (uint32) k, 0.025f, fade);
            }
        } else {
            // Curtain with pieces that rise
            particle_spell_pen(spell, 1.0f, 0.8f);
            particle_spell_segment(spell, { x, 0.0f, distance }, { x, 1.1f * top, distance }, 1.1f * step, 0.45f * fade, PARTICLE_SPRITE_PILLAR);
            particle_spell_pen(spell, 0.2f, 1.1f);
            particle_spell_segment(spell, { x, 0.0f, distance }, { x, 0.55f * top, distance }, 0.5f * step, 0.5f * fade, PARTICLE_SPRITE_PILLAR);
            CONSTEXPR int32 PIECES = 14;
            for (int32 k = 0; k < PIECES; ++k) {
                const uint32 hk = particle_spell_hash(h, k + 9);
                const f64 rounds = (f64) cast->age * (f64) particle_spell_random(hk, 1, 0.6f, 1.1f) + (f64) particle_random(hk, 2);
                const f32 t = (f32) (rounds - floor(rounds));
                const v3_f32 position = {
                    x + step * particle_spell_random(hk, 3, -0.6f, 0.6f), 0.1f + top * t, distance + particle_spell_random(hk, 4, -0.25f, 0.25f)
                };
                particle_shape_piece(
                    spell, element, position, { 0.0f, 1.0f, 0.0f }, state->size_start * (1.3f - 0.8f * t) * particle_spell_random(hk, 5, 0.7f, 1.2f),
                    hk, 0.5f * cast->age, particle_spell_bell(t, 0.12f, 0.4f) * fade
                );
            }
        }
        previous = { x, 0.0f, distance };
    }

    for (int32 i = 0; i < 3 && !particle_element_is_matter(element); ++i) {
        particle_spell_light(spell, { 0.7f * half * (f32) (i - 1), 0.5f * state->height, distance }, fade * particle_spell_ramp(cast->age, 0.0f, 0.4f));
    }

    // The skill happens along the wall
    CONSTEXPR int32 COPIES = 4;
    for (int32 i = 0; i < COPIES && particle_skill_is_spawnable(state->variant); ++i) {
        const f32 place = ((f32) i + 0.5f) / (f32) COPIES * 2.0f - 1.0f;
        const f32 start = 0.4f + 0.2f * fabsf(place);
        particle_shape_spawn(
            spell, { half * place, 0.0f, distance - 0.6f }, half / (f32) COPIES, particle_spell_hash(cast->hash, i + 90),
            cast->age - start, state->life - start, 0.4f
        );
    }
}

inline
void particle_shape_line(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_shape_parts(state);

    // Runs to the target, a thicker line is also higher
    const f32 run = PARTICLE_SHAPE_LINE_TIME / particle_skill_speed(state);
    const f32 wide = spell->size;
    const f32 tall = sqrtf(wide);
    const f32 fade = particle_skill_fade(cast, 0.75f);
    const f32 front = distance * particle_spell_ramp(cast->age, 0.1f, 0.1f + run);
    particle_spell_pen(spell, 0.6f, state->glow ? 1.1f : 0.4f);
    particle_spell_segment(
        spell, { 0.0f, PARTICLE_SPELL_GROUND, 0.4f }, { 0.0f, PARTICLE_SPELL_GROUND, oms_max(front, 0.5f) }, 0.2f * wide, 0.7f * fade, PARTICLE_SPRITE_STRIP
    );
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        const f32 place = ((f32) i + 1.0f) / (f32) (count + 1);
        const f32 start = 0.1f + run * place;
        particle_shape_eruption(
            spell, element, { wide * particle_spell_random(h, 1, -0.2f, 0.2f), 0.0f, distance * place }, 0.42f * wide, state->height * tall * (0.5f + 0.5f * place),
            element == PARTICLE_ELEMENT_BLADES ? 3 : 8, h, cast->age - start, oms_min(state->life - start, 1.8f)
        );
        if (particle_skill_is_spawnable(state->variant) && i % 3 == 1) {
            particle_shape_spawn(spell, { 0.0f, 0.0f, distance * place }, 0.55f * state->spread, h, cast->age - start, state->life - start, 0.4f);
        }
    }

    const f32 end = 0.1f + run;
    if (PARTICLE_SKILL_LOOKS[state->variant].place == PARTICLE_SKILL_PLACE_FORWARD) {
        particle_shape_forward(spell, 0.0f, distance, 0.0f, cast->hash, cast->age, state->life, 0.8f);
    }
    particle_shape_spawn(spell, { 0.0f, 0.0f, distance }, state->spread, cast->hash, cast->age - end, state->life - end, 0.8f);
}

inline
void particle_shape_fan(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_shape_parts(state);

    // Angle between the two outer ones [rad]
    const f32 angle = 1.9f;
    const bool is_forward = PARTICLE_SKILL_LOOKS[state->variant].place == PARTICLE_SKILL_PLACE_FORWARD;
    const f32 growth = particle_shape_growth(spell);
    particle_shape_charge(spell, cast->age, PARTICLE_SHAPE_CAST_TIME);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        const f32 yaw = count > 1 ? angle * ((f32) i / (f32) (count - 1) - 0.5f) : 0.0f;

        // Every second one is the own effect of the skill if it can fly or run away from the figure
        if (is_forward && (i & 1)) {
            particle_shape_forward(spell, yaw, distance, 0.0f, h, cast->age, state->life, 0.5f);
            continue;
        }

        const v3_f32 from = particle_spell_at_angle(yaw, 0.4f + growth, oms_max(PARTICLE_SKILL_CHEST, state->size_start + 0.15f));
        const v3_f32 to = particle_spell_at_angle(yaw, distance, oms_max(0.7f, 0.8f * state->size_start));
        const f32 hit = PARTICLE_SHAPE_CAST_TIME + particle_shape_flight_time(spell, from, to);
        const f32 left = oms_max(state->life - hit, 0.3f);
        particle_shape_projectile_add(spell, element, from, to, state->size_start, h, cast->age - PARTICLE_SHAPE_CAST_TIME, left, 0.7f);
        particle_shape_spawn(spell, { to.x, 0.0f, to.z }, state->spread, h, cast->age - hit, left, 0.35f);
    }
}

inline
void particle_shape_shield(ParticleSpell* const spell, const ParticleSpellPart* const cast, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = particle_spell_ease(particle_spell_ramp(cast->age, 0.0f, 0.45f));
    const f32 fade = particle_skill_fade(cast, 0.88f);
    const f32 radius = state->spread;
    const v3_f32 center = { 0.0f, 0.75f * radius, 0.0f };
    const bool is_matter = particle_element_is_matter(element) || element == PARTICLE_ELEMENT_NATURE || element == PARTICLE_ELEMENT_WIND;
    particle_shape_circle(spell, {}, 1.2f * radius * open, cast->age, 0.8f * fade, PARTICLE_SPRITE_RUNES);
    if (!is_matter && fade > 0.0f) {
        ParticleShapePart part;
        ParticleEmitterState* const sphere = particle_shape_part_init(spell, &part, PARTICLE_SHIELD, 0, cast->hash);
        sphere->spread = radius * oms_max(open, 0.1f);
        sphere->opacity *= fade;
        particle_shape_part_start(spell, &part, {}, { 0.0f, 0.0f, 0.0f, 1.0f }, 1.0f, cast->age);
        particle_spell_shield(&part.spell);
        particle_shape_part_end(spell, &part);
    }

    // Rings of pieces around the body, the middle one turns into the other direction
    const int32 count = particle_shape_parts(state);
    const f32 size = state->size_start * (is_matter ? 1.5f : 1.0f);
    for (int32 ring = 0; ring < 3; ++ring) {
        const f32 height = 0.35f + 0.6f * (f32) ring;
        const f32 y = height - center.y;
        const f32 width = sqrtf(oms_max(radius * radius - y * y, 0.3f * radius * radius)) * open;
        const f32 spin = (ring == 1 ? -1.0f : 1.0f) * 1.7f * cast->age;
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, ring * PARTICLE_SHAPE_PARTS_MAX + i);
            const f32 yaw = spin + OMS_TWO_PI_F32 * ((f32) i + 0.33f * (f32) ring) / (f32) count;
            const v3_f32 position = particle_spell_at_angle(yaw, 1.05f * width, height + 0.06f * particle_wave(spell->time, 0.8f, particle_random(h, 1)));

            // Blades + spikes point to the attackers, the wind blows around the figure
            v3_f32 direction = particle_spell_at_angle(yaw, 0.94f, 0.34f);
            if (element == PARTICLE_ELEMENT_WIND) {
                direction = particle_spell_at_angle(yaw + 0.5f * OMS_PI_F32, 1.0f, 0.0f);
            } else if (element == PARTICLE_ELEMENT_BLADES || element == PARTICLE_ELEMENT_BONE) {
                direction = { 0.0f, 1.0f, 0.0f };
            }
            particle_shape_piece(spell, element, position, direction, size, h, 0.3f * cast->age, fade * open);
        }
    }

    // Aura that rises along the border
    for (int32 i = 0; i < 24; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 500);
        const f64 rounds = (f64) cast->age * 0.9 + (f64) particle_random(h, 1);
        const f32 t = (f32) (rounds - floor(rounds));
        const v3_f32 position = particle_spell_at_angle(OMS_TWO_PI_F32 * particle_random(h, 2), 1.15f * radius * open, 0.1f + 1.6f * t);
        particle_spell_pen(spell, t, 1.2f);
        particle_spell_glow(spell, position, 0.05f, particle_spell_bell(t, 0.1f, 0.5f) * fade);
    }
    if (!is_matter) {
        particle_spell_light(spell, { 0.0f, 1.0f, 0.0f }, 0.7f * open * fade);
    }
}

/**
 * Lights of attacks into all directions
 *
 * There are fewer lights than parts of the attacks, the lights of the parts would only be on one side
 *
 * @param ParticleSpell*    spell   Spell with lights
 * @param int32             element ParticleElement
 * @param f32               from    Start of the attacks, distance to the figure [world units]
 * @param f32               to      End of the attacks, distance to the figure [world units]
 * @param f32               height  [world units]
 * @param f32               age     Time since the start of the attacks [s]
 * @param f32               flight  Time until they hit [s]
 *
 * @return void
 */
inline
void particle_shape_ring_lights(ParticleSpell* const spell, int32 element, f32 from, f32 to, f32 height, f32 age, f32 flight) NO_EXCEPT
{
    if (age < 0.0f || particle_element_is_matter(element)) {
        return;
    }

    const int32 count = oms_min(particle_shape_parts(spell->state), PARTICLE_EMITTER_LIGHTS_MAX);
    const f32 distance = from + (to - from) * particle_spell_ramp(age, 0.0f, flight);
    const f32 strength = 1.2f * (1.0f - particle_spell_ramp(age, flight + 0.1f, flight + 0.9f));
    particle_spell_pen(spell, 0.5f);
    for (int32 i = 0; i < count; ++i) {
        particle_spell_light(spell, particle_spell_at_angle(OMS_TWO_PI_F32 * (f32) i / (f32) count, distance, height), strength);
    }
}

inline
void particle_shape_ring_attacks(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_shape_parts(state);
    const bool is_forward = PARTICLE_SKILL_LOOKS[state->variant].place == PARTICLE_SKILL_PLACE_FORWARD;
    const f32 orbit = 1.3f + 2.0f * particle_shape_growth(spell);
    const f32 chest = oms_max(PARTICLE_SKILL_CHEST, state->size_start + 0.15f);
    const f32 gather = 0.7f;
    particle_shape_circle(spell, {}, orbit, cast->age, 0.7f * (1.0f - particle_spell_ramp(cast->t, 0.5f, 0.7f)), PARTICLE_SPRITE_RUNES);

    // They gather around the figure, then all of them leave the circle at the same time, no direction is hit earlier
    const f32 age = cast->age - gather;
    const f32 end = oms_max(distance, orbit + 0.5f);
    const f32 flight = particle_shape_flight_time(
        spell, { 0.0f, chest, orbit }, { 0.0f, oms_max(0.5f, 0.8f * state->size_start), end }
    );
    if (spell->lights && age >= 0.0f) {
        particle_shape_ring_lights(spell, element, orbit, end, chest, age, flight);

        return;
    }
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        const f32 yaw = OMS_TWO_PI_F32 * (f32) i / (f32) count;
        const v3_f32 from = particle_spell_at_angle(yaw, orbit, chest);
        const v3_f32 to = particle_spell_at_angle(yaw, end, oms_max(0.5f, 0.8f * state->size_start));
        if (age < 0.0f) {
            const f32 grow = particle_spell_ramp(cast->age, 0.0f, 0.4f);
            const f32 turn = 2.5f * oms_max(gather - cast->age, 0.0f);
            const v3_f32 position = particle_spell_at_angle(yaw + turn, orbit, chest + 0.05f * particle_wave(spell->time, 1.0f, particle_random(h, 1)));
            particle_shape_piece(
                spell, element, position, particle_spell_at_angle(yaw + turn, 1.0f, 0.0f), 1.2f * state->size_start * grow, h, 0.5f * cast->age, grow
            );
            continue;
        }

        const f32 hit = gather + flight;
        const f32 left = oms_max(state->life - hit, 0.3f);
        if (is_forward && (i & 1)) {
            particle_shape_forward(spell, yaw, distance, 0.4f, h, age, state->life - gather, 0.4f);
            continue;
        }
        particle_shape_projectile_add(spell, element, from, to, state->size_start, h, age, left, 0.6f);

        // All hits are visible at the same time, therefore they have fewer parts
        particle_shape_spawn(spell, { to.x, 0.0f, to.z }, state->spread, h, cast->age - hit, left, 0.28f);
    }
    if (!particle_element_is_matter(element)) {
        particle_spell_light(spell, { 0.0f, PARTICLE_SKILL_CHEST, 0.0f }, 0.7f * (1.0f - particle_spell_ramp(cast->age, 0.6f, 1.8f)));
    }
}

inline
void particle_shape_target(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 skill = state->variant;
    const f32 fade = particle_skill_fade(cast, 0.85f);
    const f32 radius = oms_clamp(state->spread, 0.8f, 3.6f);
    const v3_f32 center = { 0.0f, 0.0f, distance };
    particle_shape_circle(spell, center, 1.15f * radius, cast->age, 0.8f * fade, PARTICLE_SPRITE_RUNES);

    // The magic gathers at the target
    if (cast->age < PARTICLE_SHAPE_TARGET_DELAY) {
        const f32 t = cast->age / PARTICLE_SHAPE_TARGET_DELAY;
        for (int32 i = 0; i < 16; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i + 600);
            const v3_f32 place = particle_spell_at_angle(OMS_TWO_PI_F32 * particle_random(h, 1), 1.3f * radius * (1.0f - t), 0.2f + 1.2f * particle_random(h, 2));
            particle_spell_pen(spell, t, 1.2f);
            particle_spell_glow(spell, { place.x, place.y, place.z + distance }, 0.07f, 0.4f + 0.6f * t);
        }

        return;
    }

    const f32 age = cast->age - PARTICLE_SHAPE_TARGET_DELAY;
    const f32 left = state->life - PARTICLE_SHAPE_TARGET_DELAY;
    particle_skill_ring(spell, { 0.0f, 0.05f, distance }, 1.4f * radius, age, 0.5f);
    if (particle_skill_is_spawnable(skill)) {
        particle_shape_spawn(spell, center, radius, cast->hash, age, left, 1.0f);

        return;
    }

    // Several eruptions as long as the skill lasts
    const int32 count = oms_max((int32) (left / 0.7f), 1);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        const f32 start = 0.7f * (f32) i;
        const v3_f32 place = i ? particle_spell_at_angle(2.39996f * (f32) i, 0.45f * radius, 0.0f) : v3_f32{};
        particle_shape_eruption(
            spell, element, { place.x, 0.0f, distance + place.z }, (i ? 0.45f : 0.8f) * radius, (i ? 1.0f : 1.5f) * state->height,
            i ? 16 : 36, h, age - start, oms_min(left - start, 1.6f)
        );
    }
}

inline
void particle_shape_scatter(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_shape_parts(state);
    particle_shape_circle(
        spell, { 0.0f, 0.0f, distance }, 1.1f * state->spread, cast->age, 0.45f * particle_skill_fade(cast, 0.8f), PARTICLE_SPRITE_WARNING_CIRCLE
    );

    // Only some places of the area are hit
    const f32 duration = oms_max(state->life - 2.0f, 0.2f);
    const f32 radius = 0.9f * state->spread / sqrtf((f32) oms_max(count, 4));
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);

        // Random but not at the same place, also not in a visible order
        const f32 place = sqrtf((f32) ((i * 5 + 2) % count) + particle_random(h, 1)) / sqrtf((f32) count);
        const v3_f32 ground = particle_spell_at_angle(
            2.39996f * (f32) i + 6.0f * particle_random(cast->hash, 5) + particle_random(h, 2), 0.9f * state->spread * place, 0.0f
        );
        const v3_f32 position = { ground.x, 0.0f, distance + ground.z };
        const f32 start = 0.35f + duration * ((f32) i + 0.6f * particle_random(h, 3)) / (f32) count;
        const f32 age = cast->age - start;
        if (age < 0.0f) {
            // Mark shortly before the hit
            if (age > -0.35f) {
                particle_shape_circle(spell, position, radius, age + 0.35f, 0.9f, PARTICLE_SPRITE_WARNING_CIRCLE);
            }
            continue;
        }

        const f32 left = state->life - start;
        particle_skill_flash(spell, { position.x, 0.3f, position.z }, 1.2f * radius, age, 0.2f);
        if (particle_skill_is_spawnable(state->variant)) {
            particle_shape_eruption(spell, element, position, 0.5f * radius, 0.9f, 8, h, age, oms_min(left, 1.0f));
        }
        particle_shape_spawn(spell, position, radius, h, age, left, 0.45f);
    }
}

// Time an element needs to run over the ground [s]
FORCE_INLINE
f32 particle_shape_run_time(const ParticleSpell* const spell, f32 length) NO_EXCEPT
{
    return particle_shape_way_time(length, PARTICLE_SHAPE_RUN_SPEED, particle_skill_speed(spell->state));
}

/**
 * Element that runs over the ground, it comes out of the ground along its way
 *
 * @param ParticleSpell*    spell   Spell
 * @param int32             element ParticleElement
 * @param v3_f32            from    Ground, relative to the figure [world units]
 * @param v3_f32            to      Ground, relative to the figure [world units]
 * @param f32               height  Height at the end of the way [world units]
 * @param uint32            hash    Seed
 * @param f32               age     Time since its start [s]
 *
 * @return void
 */
inline
void particle_shape_runner(ParticleSpell* const spell, int32 element, v3_f32 from, v3_f32 to, f32 height, uint32 hash, f32 age) NO_EXCEPT
{
    const v3_f32 way = { to.x - from.x, 0.0f, to.z - from.z };
    const f32 length = oms_max(sqrtf(way.x * way.x + way.z * way.z), 0.1f);
    const f32 run = particle_shape_run_time(spell, length);
    const f32 wide = spell->size;
    const f32 tall = sqrtf(wide);
    if (age < 0.0f || age >= run + PARTICLE_SHAPE_RUN_TRACE) {
        return;
    }

    const v3_f32 direction = { way.x / length, 0.0f, way.z / length };
    const v3_f32 head = particle_skill_offset(from, direction, length * particle_spell_ramp(age, 0.0f, run));
    const v3_f32 tail = particle_skill_offset(from, direction, length * particle_spell_ramp(age, 0.4f * run, run + PARTICLE_SHAPE_RUN_TRACE));
    particle_spell_pen(spell, 0.6f, spell->state->glow ? 1.1f : 0.4f);
    particle_spell_segment(
        spell, { tail.x, PARTICLE_SPELL_GROUND, tail.z }, { head.x, PARTICLE_SPELL_GROUND, head.z }, 0.16f * wide, 0.8f, PARTICLE_SPRITE_STRIP
    );

    // The ones in all directions are visible at the same time, therefore they have fewer pieces
    const int32 pieces = element == PARTICLE_ELEMENT_BLADES ? 2 : (spell->state->shape == PARTICLE_SHAPE_GROUND_RING ? 3 : PARTICLE_SHAPE_ERUPTION_SMALL);
    const int32 count = oms_clamp((int32) ceilf(length / 0.8f), 1, PARTICLE_SHAPE_PARTS_MAX);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 300);
        const f32 place = ((f32) i + 1.0f) / (f32) (count + 1);
        const v3_f32 side = particle_spell_at_angle(OMS_TWO_PI_F32 * particle_random(h, 1), 0.14f * wide, 0.0f);
        const v3_f32 position = particle_skill_offset(from, direction, length * place);
        particle_shape_eruption(
            spell, element, { position.x + side.x, 0.0f, position.z + side.z }, 0.34f * wide, height * tall * (0.55f + 0.35f * place),
            pieces, h, age - run * place, PARTICLE_SHAPE_RUN_TRACE
        );
    }
    if (age >= run) {
        return;
    }

    // Wave in front, it throws pieces to both sides
    particle_spell_pen(spell, 0.3f, spell->state->glow ? 1.2f : 0.6f);
    particle_spell_glow(spell, { head.x, 0.2f * wide, head.z }, 0.45f * wide, 0.8f);
    for (int32 i = 0; i < 6; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 400);
        const f64 rounds = (f64) age * 5.0 + (f64) particle_random(h, 1);
        const f32 t = (f32) (rounds - floor(rounds));
        const f32 side = (i & 1 ? -1.0f : 1.0f) * (0.1f + 0.45f * t) * wide;
        const v3_f32 position = {
            head.x + side * direction.z - 0.4f * t * direction.x, 0.1f + 1.6f * tall * t * (1.0f - t), head.z - side * direction.x - 0.4f * t * direction.z
        };
        particle_shape_piece(spell, element, position, { 0.0f, 1.0f, 0.0f }, 0.8f * spell->state->size_start, h, t, 1.0f - t * t);
    }
    if (!particle_element_is_matter(element)) {
        particle_spell_light(spell, { head.x, 0.4f, head.z }, 0.7f);
    }
}

inline
void particle_shape_ground_projectiles(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_shape_parts(state);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        const f32 side = count > 1 ? (f32) i - 0.5f * (f32) (count - 1) : 0.0f;
        const f32 start = PARTICLE_SHAPE_CAST_TIME + 0.13f * (f32) ((i * 3 + 1) % count);
        const f32 growth = particle_shape_growth(spell);
        const v3_f32 from = { (0.3f + growth) * side, 0.0f, 0.5f };
        const v3_f32 to = { (0.9f + 2.0f * growth) * side, 0.0f, distance + (count > 1 ? particle_spell_random(h, 1, -0.7f, 0.7f) : 0.0f) };
        const f32 hit = start + particle_shape_run_time(spell, sqrtf((to.x - from.x) * (to.x - from.x) + (to.z - from.z) * (to.z - from.z)));
        const f32 left = oms_max(state->life - hit, 0.3f);
        particle_shape_runner(spell, element, from, to, state->height, h, cast->age - start);

        // It breaks out of the ground at the target
        particle_shape_eruption(
            spell, element, to, 0.6f * state->spread, 1.3f * state->height, count > 1 ? 8 : 20, h, cast->age - hit, oms_min(left, 1.5f)
        );
        if (particle_skill_is_spawnable(state->variant)) {
            particle_shape_spawn(spell, to, state->spread, h, cast->age - hit, left, count > 1 ? 0.35f : 0.8f);
        }
    }
}

inline
void particle_shape_ground_beam(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 start = 0.3f;
    const f32 age = cast->age - start;
    const f32 duration = oms_max(state->life - start - 0.7f, 0.2f);
    if (age < 0.0f) {
        particle_skill_ring(spell, { 0.0f, 0.04f, 0.4f }, 0.6f, cast->age, start);

        return;
    }

    // The ground glows or is torn open along the whole way
    const f32 wide = spell->size;
    const f32 tall = sqrtf(wide);
    const f32 reach = oms_max(distance * particle_spell_ramp(age, 0.0f, 0.3f), 0.5f);
    const f32 fade = 1.0f - particle_spell_ramp(age, duration, duration + 0.6f);
    particle_spell_pen(spell, 1.0f, state->glow ? 1.0f : 0.25f);
    particle_spell_segment(spell, { 0.0f, PARTICLE_SPELL_GROUND, 0.3f }, { 0.0f, PARTICLE_SPELL_GROUND, reach }, 0.4f * wide, 0.8f * fade, PARTICLE_SPRITE_STRIP);
    if (state->glow) {
        particle_spell_pen(spell, 0.2f, 1.2f);
        particle_spell_segment(
            spell, { 0.0f, 0.1f, 0.4f }, { 0.0f, 0.1f, reach }, 0.14f * wide * (1.0f + 0.15f * particle_wave(spell->time, 6.0f, 0.0f)), fade
        );
    }

    // Every place of the line breaks out again + again as long as the beam is active
    const f32 period = 0.6f;
    const int32 count = oms_clamp((int32) (distance / 0.6f), 3, PARTICLE_SHAPE_PARTS_MAX);
    for (int32 i = 0; i < count; ++i) {
        const f32 place = ((f32) i + 0.7f) / (f32) count;
        const f32 own = age - 0.3f * place - period * particle_random(cast->hash, (uint32) i + 20U) * 0.5f;
        const int32 round = (int32) floorf(own / period);
        if (own < 0.0f || (f32) round * period > duration) {
            continue;
        }

        const uint32 h = particle_spell_hash(cast->hash, i + 60 + 100 * round);
        particle_shape_eruption(
            spell, element, { wide * particle_spell_random(h, 1, -0.2f, 0.2f), 0.0f, distance * place }, 0.32f * wide, state->height * tall * particle_spell_random(h, 2, 0.6f, 1.0f),
            element == PARTICLE_ELEMENT_BLADES ? 2 : 5, h, own - (f32) round * period, period
        );
    }
    if (particle_skill_is_spawnable(state->variant)) {
        particle_shape_spawn(spell, { 0.0f, 0.0f, distance }, state->spread, cast->hash, age - 0.3f, state->life - start - 0.3f, 0.5f);
    }
}

inline
void particle_shape_ground_cone(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 rows = oms_min(particle_shape_parts(state), 8);
    const f32 fade = particle_skill_fade(cast, 0.7f);
    particle_spell_pen(spell, 0.7f, state->glow ? 0.9f : 0.5f);
    particle_spell_ground(
        spell, { 0.0f, PARTICLE_SPELL_GROUND, 0.0f }, distance, 0.0f, 0.0f, 0.6f * fade * particle_spell_ramp(cast->age, 0.0f, 0.2f), PARTICLE_SPRITE_WARNING_CONE
    );

    // One row after the other from the figure to the end, half of the angle is the one of the flying cone
    const f32 half = 0.42f;
    for (int32 row = 0; row < rows; ++row) {
        const f32 place = ((f32) row + 0.8f) / (f32) rows;
        const f32 radius = distance * place;
        const int32 count = oms_max((int32) (2.0f * half * radius / 0.8f + 0.5f), 1);
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, row * 32 + i + 60);
            const f32 angle = half * (((f32) i + 0.5f) / (f32) count * 2.0f - 1.0f) + particle_spell_random(h, 1, -0.05f, 0.05f);
            particle_shape_eruption(
                spell, element, particle_spell_at_angle(angle, radius * particle_spell_random(h, 2, 0.94f, 1.04f), 0.0f), 0.42f,
                state->height * (0.5f + 0.6f * place), element == PARTICLE_ELEMENT_BLADES ? 3 : 5, h,
                cast->age - PARTICLE_SHAPE_CAST_TIME - distance / (PARTICLE_SHAPE_RUN_SPEED * particle_skill_speed(state)) * place - 0.06f * particle_random(h, 3), 1.6f
            );
        }
    }
    for (int32 i = 0; i < 3 && particle_skill_is_spawnable(state->variant); ++i) {
        const f32 start = 0.6f + 0.15f * (f32) i;
        particle_shape_spawn(
            spell, particle_spell_at_angle(0.3f * (f32) (i - 1), distance * (i == 1 ? 0.95f : 0.7f), 0.0f), state->spread,
            particle_spell_hash(cast->hash, i + 400), cast->age - start, state->life - start, 0.4f
        );
    }
}

/**
 * Element that runs over the ground into one direction + its hit
 *
 * @param ParticleSpell*            spell       Spell
 * @param const ParticleSpellPart*  cast        Cast of the shape
 * @param int32                     element     ParticleElement
 * @param int32                     index       Number of the direction
 * @param f32                       yaw         Direction [rad]
 * @param f32                       distance    [world units]
 * @param f32                       start       Time since the cast [s]
 *
 * @return void
 */
inline
void particle_shape_ground_ray(
    ParticleSpell* const __restrict spell, const ParticleSpellPart* const __restrict cast, int32 element, int32 index, f32 yaw, f32 distance, f32 start
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const uint32 h = particle_spell_hash(cast->hash, index + 60);

    // Every second one is the own effect of the skill if it can run away from the figure
    if ((index & 1) && PARTICLE_SKILL_LOOKS[state->variant].place == PARTICLE_SKILL_PLACE_FORWARD) {
        particle_shape_forward(spell, yaw, distance, 0.3f, h, cast->age - start, state->life - start, 0.4f);
    }

    const v3_f32 to = particle_spell_at_angle(yaw, distance, 0.0f);
    const f32 hit = start + particle_shape_run_time(spell, distance - 0.6f);
    particle_shape_runner(spell, element, particle_spell_at_angle(yaw, 0.6f, 0.0f), to, state->height, h, cast->age - start);
    particle_shape_spawn(spell, to, state->spread, h, cast->age - hit, oms_max(state->life - hit, 0.3f), 0.25f);
}

inline
void particle_shape_ground_fan(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const int32 count = particle_shape_parts(spell->state);

    // Angle between the two outer ones [rad]
    const f32 angle = 1.9f;
    for (int32 i = 0; i < count; ++i) {
        const f32 yaw = count > 1 ? angle * ((f32) i / (f32) (count - 1) - 0.5f) : 0.0f;
        particle_shape_ground_ray(spell, cast, element, i, yaw, distance, PARTICLE_SHAPE_CAST_TIME);
    }
}

inline
void particle_shape_ground_ring(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const int32 count = particle_shape_parts(spell->state);
    particle_shape_circle(spell, {}, 0.9f, cast->age, 0.7f * (1.0f - particle_spell_ramp(cast->t, 0.4f, 0.6f)), PARTICLE_SPRITE_RUNES);

    // All directions are hit at the same time
    const f32 start = 0.35f;
    if (spell->lights) {
        particle_shape_ring_lights(spell, element, 0.6f, distance, 0.4f, cast->age - start, particle_shape_run_time(spell, distance - 0.6f));

        return;
    }
    for (int32 i = 0; i < count; ++i) {
        particle_shape_ground_ray(spell, cast, element, i, OMS_TWO_PI_F32 * (f32) i / (f32) count, distance, start);
    }
}

/**
 * Burning, frozen, overgrown, ... place of a trail
 *
 * @param ParticleSpell*    spell       Spell
 * @param int32             element     ParticleElement
 * @param v3_f32            position    Ground, relative to the figure [world units]
 * @param uint32            hash        Seed
 * @param f32               age         Time since the figure was there [s]
 * @param f32               life        [s]
 * @param bool              has_skill   Shows the own effect of the skill
 *
 * @return void
 */
inline
void particle_shape_trail_patch(
    ParticleSpell* const spell, int32 element, v3_f32 position, uint32 hash, f32 age, f32 life, bool has_skill
) NO_EXCEPT
{
    if (age < 0.0f || age >= life) {
        return;
    }

    const ParticleEmitterState* const state = spell->state;
    const f32 t = age / life;
    const f32 fade = particle_spell_ramp(t, 0.0f, 0.08f) * (1.0f - particle_spell_ramp(t, 0.6f, 1.0f));
    const f32 radius = 0.55f * state->spread;
    particle_spell_pen(spell, 0.8f, state->glow ? 0.9f : 0.35f);
    particle_spell_ground(
        spell, { position.x, 1.5f * PARTICLE_SPELL_GROUND, position.z }, 1.5f * radius, OMS_TWO_PI_F32 * particle_random(hash, 1), 1.0f,
        0.8f * fade, PARTICLE_SPRITE_CRACKS
    );
    particle_shape_eruption(
        spell, element, position, radius, state->height * particle_spell_random(hash, 2, 0.7f, 1.1f), element == PARTICLE_ELEMENT_BLADES ? 2 : 4,
        hash, age, particle_shape_spikes(element) >= 0 || particle_element_is_matter(element) ? life : 0.7f
    );

    // It smoulders until the end
    for (int32 i = 0; i < 4 && !particle_element_is_matter(element); ++i) {
        const uint32 h = particle_spell_hash(hash, i + 9);
        const f64 rounds = (f64) age * (f64) particle_spell_random(h, 1, 0.9f, 1.4f) + (f64) particle_random(h, 2);
        const f32 rise = (f32) (rounds - floor(rounds));
        const v3_f32 side = particle_spell_at_angle(OMS_TWO_PI_F32 * particle_random(h, 3), radius * particle_random(h, 4), 0.0f);
        particle_shape_piece(
            spell, element, { position.x + side.x, 0.08f + state->height * rise, position.z + side.z }, { 0.0f, 1.0f, 0.0f },
            state->size_start * (1.2f - 0.6f * rise), h, 0.4f * age, particle_spell_bell(rise, 0.15f, 0.5f) * fade
        );
    }
    if (has_skill && particle_skill_is_spawnable(state->variant)) {
        particle_shape_spawn(spell, position, state->spread, hash, age, life, 0.25f);
    }
}

// The figure of the settings runs to the place of the emitter
inline
void particle_shape_trail(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const f32 run = oms_min(distance / PARTICLE_SHAPE_TRAIL_SPEED, 0.5f * spell->state->life);
    const f32 life = spell->state->life - run;
    const int32 count = oms_clamp((int32) (distance / 0.6f + 0.5f), 1, PARTICLE_SHAPE_PARTS_MAX);
    for (int32 i = 0; i < count; ++i) {
        const f32 place = ((f32) i + 0.5f) / (f32) count;
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        particle_shape_trail_patch(
            spell, element, { particle_spell_random(h, 5, -0.12f, 0.12f), 0.0f, distance * (place - 1.0f) }, h, cast->age - run * place, life, i % 4 == 1
        );
    }
}

/**
 * Trail behind a figure that moves, nothing is left behind while it stands still
 *
 * @param ParticleSpell*    spell   Spell of an emitter with a valid track
 * @param int32             element ParticleElement
 *
 * @return void
 */
inline
void particle_shape_trail_track(ParticleSpell* const spell, int32 element) NO_EXCEPT
{
    const ParticleTrack* const track = spell->emitter->track;
    const f64 now = spell->time + (spell->emitter->is_once ? spell->emitter->start : 0.0);
    const int64 last = (int64) floor(now / PARTICLE_SHAPE_TRAIL_INTERVAL);

    // The track doesn't know more
    const f32 life = (f32) (PARTICLE_TRACK_INTERVAL * (PARTICLE_TRACK_SAMPLES - 2) - PARTICLE_SHAPE_TRAIL_INTERVAL);
    for (int64 k = last; (f32) (now - (f64) k * PARTICLE_SHAPE_TRAIL_INTERVAL) < life; --k) {
        const f64 time = (f64) k * PARTICLE_SHAPE_TRAIL_INTERVAL;
        f32 from[3];
        f32 to[3];
        particle_track_at(track, time - PARTICLE_SHAPE_TRAIL_INTERVAL, from);
        particle_track_at(track, time, to);
        const f32 x = to[0] - from[0];
        const f32 z = to[2] - from[2];
        if (x * x + z * z < PARTICLE_SHAPE_TRAIL_STEP_MIN * PARTICLE_SHAPE_TRAIL_STEP_MIN) {
            continue;
        }

        const f32 age = (f32) (now - time);
        particle_spell_leave(spell, age);
        particle_shape_trail_patch(
            spell, element, {}, particle_spell_hash(spell->emitter->seed, (int32) (k & 0xFFFFFF)), age, life, k % 4 == 0
        );
    }
    particle_spell_leave(spell, 0.0f);
}

inline
void particle_shape_nova(ParticleSpell* const spell, const ParticleSpellPart* const cast, f32 distance, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 rings = oms_min(particle_shape_parts(state), 12);
    const f32 age = cast->age - PARTICLE_SHAPE_CAST_TIME;
    const f32 delay = particle_skill_delay(state);
    const f32 run = oms_clamp(
        distance / (PARTICLE_SHAPE_NOVA_SPEED * particle_skill_speed(state)), oms_min(0.3f, 0.3f / particle_skill_speed(state)), 0.55f * (state->life - delay) + delay
    );
    if (age < 0.0f) {
        particle_shape_circle(spell, {}, 0.8f, cast->age, 0.8f, PARTICLE_SPRITE_RUNES);

        return;
    }

    // Ground behind the front + the front
    const f32 front = distance * particle_spell_ramp(age, 0.0f, run);
    const f32 fade = particle_skill_fade(cast, 0.7f);
    particle_spell_pen(spell, 0.7f, state->glow ? 0.9f : 0.35f);
    particle_spell_ground(
        spell, { 0.0f, 2.0f * PARTICLE_SPELL_GROUND, 0.0f }, oms_max(front, 0.1f), 6.0f * particle_random(cast->hash, 1), 1.0f, 0.8f * fade, PARTICLE_SPRITE_CRACKS
    );
    if (age < run + 0.3f) {
        const f32 end = 1.0f - particle_spell_ramp(age, run, run + 0.3f);
        particle_spell_pen(spell, 0.3f, state->glow ? 1.3f : 0.7f);
        particle_spell_ground(spell, { 0.0f, 3.0f * PARTICLE_SPELL_GROUND, 0.0f }, oms_max(1.05f * front, 0.1f), 0.0f, 0.0f, end, PARTICLE_SPRITE_RING);
        for (int32 i = 0; i < 36; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i + 500);
            const f64 rounds = (f64) age * 3.0 + (f64) particle_random(h, 1);
            const f32 t = (f32) (rounds - floor(rounds));
            particle_shape_piece(
                spell, element, particle_spell_at_angle(OMS_TWO_PI_F32 * ((f32) i + particle_random(h, 2)) / 36.0f, front * (1.0f - 0.08f * t), 0.12f + 1.4f * t * (1.0f - t)),
                { 0.0f, 1.0f, 0.0f }, state->size_start * particle_spell_random(h, 3, 0.6f, 1.1f), h, t, end * (1.0f - t * t)
            );
        }
    }

    // The element comes out of the ground where the front has been
    for (int32 ring = 0; ring < rings; ++ring) {
        const f32 place = ((f32) ring + 1.0f) / (f32) rings;
        const f32 radius = distance * place;
        const int32 count = oms_clamp((int32) (OMS_TWO_PI_F32 * radius / 1.3f), 4, PARTICLE_SHAPE_PARTS_MAX);
        for (int32 i = 0; i < count && age >= run * place; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, ring * 32 + i + 60);
            particle_shape_eruption(
                spell, element,
                particle_spell_at_angle(OMS_TWO_PI_F32 * ((f32) i + 0.5f * (f32) (ring & 1) + particle_spell_random(h, 1, -0.2f, 0.2f)) / (f32) count, radius, 0.0f),
                0.36f, state->height * particle_spell_random(h, 2, 0.6f, 1.0f), element == PARTICLE_ELEMENT_BLADES ? 1 : 4, h, age - run * place, 1.2f
            );
        }
    }
    for (int32 i = 0; i < 5 && particle_skill_is_spawnable(state->variant); ++i) {
        const f32 start = PARTICLE_SHAPE_CAST_TIME + 0.7f * run;
        particle_shape_spawn(
            spell, particle_spell_at_angle(OMS_TWO_PI_F32 * (f32) i / 5.0f, 0.7f * distance, 0.0f), state->spread, particle_spell_hash(cast->hash, i + 700),
            cast->age - start, state->life - start, 0.3f
        );
    }
    if (!particle_element_is_matter(element)) {
        particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 1.0f - particle_spell_ramp(age, 0.5f * run, run + 0.5f));
    }
}

// Pattern of the ground of an aura (PARTICLE_FLAG_STYLE), index = ParticleElement
static CONSTEXPR byte PARTICLE_SHAPE_AURA_STYLES[] = {
    PARTICLE_AFFINITY_FIRE, PARTICLE_STYLE_ICE, PARTICLE_AFFINITY_LIGHTNING, PARTICLE_AFFINITY_HOLY, PARTICLE_AFFINITY_CORRUPT,
    PARTICLE_AFFINITY_PLANT, PARTICLE_AFFINITY_POISON, PARTICLE_AFFINITY_WATER, PARTICLE_AFFINITY_POISON, PARTICLE_AFFINITY_ARCANE,
    PARTICLE_STYLE_WIND, PARTICLE_AFFINITY_EARTH, PARTICLE_AFFINITY_EARTH, PARTICLE_AFFINITY_PHYSICAL, PARTICLE_AFFINITY_PHYSICAL,
};
static_assert(ARRAY_COUNT(PARTICLE_SHAPE_AURA_STYLES) == PARTICLE_ELEMENT_BLADES + 1, "Every element needs a pattern");

/**
 * One of several parts of an aura that start again + again
 *
 * @param const ParticleSpell*  spell   Spell
 * @param int32                 slot    Number of the part
 * @param int32                 count   Number of parts, they start one after the other
 * @param f32                   life    Duration of the part [s]
 * @param uint32                stream  Seed of the group of parts
 * @param ParticleSpellPart*    part    Output
 *
 * @return void
 */
inline
void particle_shape_aura_part(
    const ParticleSpell* const __restrict spell, int32 slot, int32 count, f32 life, uint32 stream, ParticleSpellPart* const __restrict part
) NO_EXCEPT
{
    const f64 rounds = spell->time / (f64) life + (f64) slot / (f64) count;
    const f64 number = floor(rounds);
    part->t = (f32) (rounds - number);
    part->age = part->t * life;
    part->hash = particle_spell_hash(spell->emitter->seed + stream + (uint32) ((int64) number & 0xFFFFFF) * 64U, slot);
}

/**
 * Ground of an aura with the pattern of the element
 *
 * @param ParticleSpell*    spell   Spell
 * @param int32             element ParticleElement
 * @param f32               radius  [world units]
 * @param f32               alpha   0.0 - 1.0
 *
 * @return void
 */
inline
void particle_shape_aura_ground(ParticleSpell* const spell, int32 element, f32 radius, f32 alpha) NO_EXCEPT
{
    const uint32 style = PARTICLE_SHAPE_AURA_STYLES[element];
    const f32 brightness = spell->state->glow ? 0.85f : 1.1f;
    const f64 rounds = spell->time / PARTICLE_SHAPE_AURA_ROUND;
    if (style == PARTICLE_AFFINITY_FIRE || style == PARTICLE_AFFINITY_WATER || style == PARTICLE_AFFINITY_POISON || style == PARTICLE_AFFINITY_CORRUPT) {
        // These patterns flow, two of them replace each other so that the start of a round isn't visible
        for (int32 i = 0; i < 2; ++i) {
            const f64 own = rounds + 0.5 * (f64) i;
            const f32 t = (f32) (own - floor(own));
            particle_spell_pen(spell, 0.5f, brightness);
            spell->pen_flags += PARTICLE_FLAG_STYLE * style + PARTICLE_FLAG_SOLID;
            particle_spell_ground(
                spell, { 0.0f, 0.5f * (f32) i * PARTICLE_SPELL_GROUND, 0.0f }, radius, 0.0f, t,
                alpha * (1.0f - fabsf(2.0f * t - 1.0f)), PARTICLE_SPRITE_WARNING_CIRCLE
            );
        }

        return;
    }

    // Lightning jumps + the wind has a whole number of turns per round, the other patterns don't move on their own
    const bool is_animated = style == PARTICLE_AFFINITY_LIGHTNING || style == PARTICLE_STYLE_WIND;
    const bool is_turning = style == PARTICLE_AFFINITY_HOLY || style == PARTICLE_AFFINITY_ARCANE || style == PARTICLE_AFFINITY_PHYSICAL;
    const f64 turns = spell->time * 0.03;
    particle_spell_pen(spell, 0.5f, brightness);
    spell->pen_flags += PARTICLE_FLAG_STYLE * style + PARTICLE_FLAG_SOLID;
    particle_spell_ground(
        spell, {}, radius, is_turning ? OMS_TWO_PI_F32 * (f32) (turns - floor(turns)) : 0.0f,
        is_animated ? (f32) (rounds - floor(rounds)) : 0.5f, alpha, PARTICLE_SPRITE_WARNING_CIRCLE
    );
}

/**
 * Surrounds the figure on the ground, it has no end except as a ParticleEffect
 *
 * Everything moves with the figure, nothing stays behind it (that is the trail)
 *
 * @param ParticleSpell*    spell   Spell
 * @param int32             element ParticleElement
 *
 * @return void
 */
inline
void particle_shape_aura(ParticleSpell* const spell, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    if (spell->emitter->is_once) {
        const f32 age = (f32) spell->time;
        if (age >= state->life) {
            return;
        }
        spell->fade *= particle_spell_ramp(age, 0.0f, 0.4f) * (1.0f - particle_spell_ramp(age, state->life - 0.6f, state->life));
    }

    // The ground doesn't turn with the figure
    if (spell->emitter->track) {
        spell->rotation = { 0.0f, 0.0f, 0.0f, 1.0f };
    }

    const f32 radius = state->spread;
    const f32 pulse = 0.88f + 0.12f * particle_wave(spell->time, 0.5f, 0.0f);
    particle_shape_aura_ground(spell, element, radius, 0.85f * pulse);
    particle_spell_pen(spell, 0.6f, state->glow ? 1.0f : 0.5f);
    particle_spell_ground(spell, { 0.0f, PARTICLE_SPELL_GROUND, 0.0f }, 1.04f * radius, 0.0f, 0.0f, 0.6f * pulse, PARTICLE_SPRITE_RING);

    ParticleSpellPart part;

    // The element breaks out along the border
    const int32 count = particle_shape_parts(state);
    const bool is_standing = particle_shape_spikes(element) >= 0 || particle_element_is_matter(element);
    for (int32 i = 0; i < count; ++i) {
        particle_shape_aura_part(spell, i, count, PARTICLE_SHAPE_AURA_ERUPTION_LIFE, 1, &part);

        // Two eruptions in a row aren't next to each other, otherwise they would run around the figure
        const f32 yaw = OMS_TWO_PI_F32 * ((f32) i * 0.382f + 0.12f * particle_random(part.hash, 1));
        particle_shape_eruption(
            spell, element, particle_spell_at_angle(yaw, radius * particle_spell_random(part.hash, 2, 0.8f, 0.98f), 0.0f), 0.24f,
            state->height * particle_spell_random(part.hash, 3, 0.7f, 1.2f), element == PARTICLE_ELEMENT_BLADES ? 1 : 3, part.hash, part.age,
            is_standing ? PARTICLE_SHAPE_AURA_ERUPTION_LIFE : 0.8f
        );
    }

    // The pieces move like the skill: around the body, away from it, to it or up
    const int32 skill = state->variant;
    const byte place = PARTICLE_SKILL_LOOKS[skill].place;
    const bool is_pulled = skill == PARTICLE_SKILL_WHIRLPOOL || skill == PARTICLE_SKILL_VOID_RIFT || skill == PARTICLE_SKILL_SOUL_REAP
        || skill == PARTICLE_SKILL_DEATH_GRIP || skill == PARTICLE_SKILL_PORTAL;
    for (int32 i = 0; i < PARTICLE_SHAPE_AURA_PIECES; ++i) {
        particle_shape_aura_part(spell, i, PARTICLE_SHAPE_AURA_PIECES, 1.6f, 2, &part);
        const f32 start = OMS_TWO_PI_F32 * particle_random(part.hash, 1);
        const f32 t = part.t;
        f32 yaw = start;
        v3_f32 position;
        v3_f32 direction;
        if (is_pulled) {
            yaw += 2.5f * t;
            position = particle_spell_at_angle(yaw, radius * (1.0f - 0.85f * t), 0.1f + 0.35f * t);
            direction = particle_spell_at_angle(yaw, -1.0f, 0.0f);
        } else if (place == PARTICLE_SKILL_PLACE_FIGURE) {
            yaw += 2.0f * t;
            position = particle_spell_at_angle(yaw, radius * particle_spell_random(part.hash, 2, 0.55f, 0.95f), 0.12f + 0.3f * particle_random(part.hash, 3));
            direction = particle_spell_at_angle(yaw + 0.5f * OMS_PI_F32, 1.0f, 0.0f);
        } else if (place == PARTICLE_SKILL_PLACE_FORWARD) {
            position = particle_spell_at_angle(yaw, radius * (0.2f + 0.8f * t), 0.1f + 1.2f * t * (1.0f - t));
            direction = particle_spell_at_angle(yaw, 1.0f, 0.0f);
        } else {
            position = particle_spell_at_angle(yaw, radius * sqrtf(particle_random(part.hash, 2)), 0.08f + 1.3f * state->height * t);
            direction = { 0.0f, 1.0f, 0.0f };
        }

        particle_shape_piece(
            spell, element, position, direction, state->size_start * particle_spell_random(part.hash, 5, 0.5f, 1.0f), part.hash, 0.6f * part.age,
            particle_spell_bell(t, 0.15f, 0.5f)
        );
    }

    // Small copies of the skill, the ones that need a direction start at the figure
    for (int32 i = 0; i < PARTICLE_SHAPE_AURA_SKILLS; ++i) {
        particle_shape_aura_part(spell, i, PARTICLE_SHAPE_AURA_SKILLS, PARTICLE_SHAPE_AURA_SKILL_LIFE, 3, &part);
        const f32 yaw = OMS_TWO_PI_F32 * ((f32) i / (f32) PARTICLE_SHAPE_AURA_SKILLS + 0.3f * particle_random(part.hash, 1));
        const f32 fade = spell->fade;
        spell->fade *= 1.0f - particle_spell_ramp(part.t, 0.8f, 1.0f);
        if (place == PARTICLE_SKILL_PLACE_FORWARD) {
            particle_shape_forward(spell, yaw, 0.85f * radius, 0.3f, part.hash, part.age, PARTICLE_SHAPE_AURA_SKILL_LIFE, 0.25f);
        } else if (particle_skill_is_spawnable(skill)) {
            particle_shape_spawn(
                spell, particle_spell_at_angle(yaw, radius * particle_spell_random(part.hash, 2, 0.55f, 0.75f), 0.0f), 0.3f * radius, part.hash,
                part.age, PARTICLE_SHAPE_AURA_SKILL_LIFE, 0.3f
            );
        }
        spell->fade = fade;
    }
    if (!particle_element_is_matter(element)) {
        particle_spell_light(spell, { 0.0f, 0.4f, 0.0f }, 0.6f * pulse);
    }
}

/**
 * Adds the element of the affinity to the own effect of a skill, only new colors would not be enough
 *
 * @param ParticleSpell* spell Spell (PARTICLE_SKILL without a shape)
 *
 * @return void
 */
inline
void particle_spell_skill_affinity(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (state->variant >= PARTICLE_SKILL_COUNT || !particle_spell_cast(spell, &cast)) {
        return;
    }

    const int32 element = particle_skill_element(state);
    if (element == PARTICLE_SKILL_ELEMENTS[state->variant]) {
        return;
    }

    const ParticleSkillLook* const look = &PARTICLE_SKILL_LOOKS[state->variant];
    const bool is_forward = look->place == PARTICLE_SKILL_PLACE_FORWARD;
    const f32 radius = oms_clamp(spell->radius, 0.5f, 5.0f);
    const f32 fade = particle_spell_ramp(cast.t, 0.0f, 0.08f) * particle_skill_fade(&cast, 0.8f);
    const f32 size = oms_clamp(0.05f + 0.03f * radius, 0.07f, 0.14f);
    for (int32 i = 0; i < PARTICLE_SHAPE_AFFINITY_PIECES; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i + 800);
        const f64 rounds = (f64) cast.age * (f64) particle_spell_random(h, 1, 0.5f, 0.9f) + (f64) particle_random(h, 2);
        const f32 t = (f32) (rounds - floor(rounds));
        v3_f32 position;
        v3_f32 direction = { 0.0f, 1.0f, 0.0f };
        if (look->has_figure) {
            // Around the body
            const f32 yaw = OMS_TWO_PI_F32 * (particle_random(h, 3) + 0.4f * cast.age);
            position = particle_spell_at_angle(yaw, 0.65f + 0.2f * particle_random(h, 4), 0.2f + 1.5f * t);
        } else if (is_forward) {
            position = {
                particle_spell_random(h, 3, -0.5f, 0.5f), 0.2f + 1.3f * particle_random(h, 4), state->height * t
            };
            direction = { 0.0f, 0.0f, 1.0f };
        } else {
            position = particle_spell_at_angle(OMS_TWO_PI_F32 * particle_random(h, 3), radius * sqrtf(particle_random(h, 4)), 0.1f + 1.6f * t);
        }
        particle_shape_piece(
            spell, element, position, direction, size * particle_spell_random(h, 5, 0.7f, 1.2f), h, 0.5f * cast.age, particle_spell_bell(t, 0.15f, 0.4f) * fade
        );
    }
    if (look->has_figure) {
        return;
    }

    // The element also breaks out of the ground
    for (int32 i = 0; i < 4; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i + 900);
        const v3_f32 position = is_forward
            ? v3_f32{ particle_spell_random(h, 1, -0.3f, 0.3f), 0.0f, state->height * ((f32) i + 0.8f) / 4.0f }
            : particle_spell_at_angle(OMS_TWO_PI_F32 * ((f32) i + particle_random(h, 1)) / 4.0f, 0.75f * radius, 0.0f);
        particle_shape_eruption(
            spell, element, position, 0.35f, 0.9f, element == PARTICLE_ELEMENT_BLADES ? 2 : 6, h, cast.age - 0.2f - 0.12f * (f32) i, oms_min(state->life - 0.7f, 1.6f)
        );
    }
}

inline
void particle_spell_skill_own(ParticleSpell* const spell, bool has_affinity) NO_EXCEPT
{
    const f32 scale = particle_skill_scale(spell->state);
    has_affinity = has_affinity && spell->state->affinity;
    if (scale == 1.0f || spell->state->variant >= PARTICLE_SKILL_COUNT) {
        spell->size = 1.0f;
        particle_spell_skill(spell);
        if (has_affinity) {
            particle_spell_skill_affinity(spell);
        }

        return;
    }

    ParticleShapePart part;
    part.emitter = *spell->emitter;
    part.emitter.state = *spell->state;
    part.emitter.scale *= scale;
    ParticleEmitterState* const state = &part.emitter.state;
    state->limit_width /= scale;
    state->limit_depth /= scale;
    state->limit_height /= scale;
    if (PARTICLE_SKILL_LOOKS[state->variant].place == PARTICLE_SKILL_PLACE_FORWARD || particle_skill_is_column(state->variant)) {
        state->height /= scale;
    }

    part.spell = *spell;
    part.spell.emitter = &part.emitter;
    part.spell.state = state;
    part.spell.size = scale;
    particle_spell_skill(&part.spell);
    if (has_affinity) {
        particle_spell_skill_affinity(&part.spell);
    }
    particle_shape_part_end(spell, &part);
}

/**
 * Creates the particles + lights of a skill with a shape
 *
 * @param ParticleSpell* spell Spell (PARTICLE_SKILL with ParticleSkillShape)
 *
 * @return void
 */
inline
void particle_spell_skill_shape(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    if (state->variant >= PARTICLE_SKILL_COUNT) {
        return;
    }

    if (state->shape == PARTICLE_SHAPE_TRAIL && spell->emitter->track && spell->emitter->track->is_valid) {
        particle_shape_trail_track(spell, particle_skill_element(state));

        return;
    }

    if (state->shape == PARTICLE_SHAPE_AURA) {
        particle_shape_aura(spell, particle_skill_element(state));

        return;
    }

    ParticleSpellPart part;
    if (!particle_spell_cast(spell, &part)) {
        return;
    }

    const ParticleSpellPart* const cast = &part;
    const f32 distance = particle_shape_distance(state);
    const int32 element = particle_skill_element(state);
    const int32 first = spell->count;
    spell->fade *= 1.0f - particle_spell_ramp(cast->age, state->life - PARTICLE_SHAPE_FADE, state->life);
    switch (state->shape) {
        case PARTICLE_SHAPE_PROJECTILE:
        case PARTICLE_SHAPE_VOLLEY: particle_shape_projectiles(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_SKY_PROJECTILE: particle_shape_sky_projectile(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_BEAM: particle_shape_beam(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_CONE: particle_shape_cone(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_SKY_AREA: particle_shape_sky_area(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_GROUND_AREA: particle_shape_ground_area(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_WALL: particle_shape_wall(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_LINE: particle_shape_line(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_FAN: particle_shape_fan(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_SHIELD: particle_shape_shield(spell, cast, element); break;
        case PARTICLE_SHAPE_RING_ATTACKS: particle_shape_ring_attacks(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_TARGET: particle_shape_target(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_SCATTER: particle_shape_scatter(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_GROUND_PROJECTILE:
        case PARTICLE_SHAPE_GROUND_VOLLEY: particle_shape_ground_projectiles(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_GROUND_BEAM: particle_shape_ground_beam(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_GROUND_CONE: particle_shape_ground_cone(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_GROUND_FAN: particle_shape_ground_fan(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_GROUND_RING: particle_shape_ground_ring(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_TRAIL: particle_shape_trail(spell, cast, distance, element); break;
        case PARTICLE_SHAPE_NOVA: particle_shape_nova(spell, cast, distance, element); break;
        default: break;
    }

    // The parts don't know the limit box of the settings
    if (state->limit_width <= 0.0f && state->limit_depth <= 0.0f && state->limit_height <= 0.0f) {
        return;
    }

    const quaternion back = { -spell->rotation.x, -spell->rotation.y, -spell->rotation.z, spell->rotation.w };
    const f32* const center = spell->emitter->position;
    int32 kept = first;
    for (int32 i = first; i < spell->count; ++i) {
        const f32* const position = spell->out[i].position;
        const v3_f32 local = quat_rotate_vec3(back, { position[0] - center[0], position[1] - center[1], position[2] - center[2] });
        const f32 scale = spell->emitter->scale;
        if ((state->limit_width > 0.0f && fabsf(local.x) > 0.5f * state->limit_width * scale)
            || (state->limit_depth > 0.0f && fabsf(local.z) > 0.5f * state->limit_depth * scale)
            || (state->limit_height > 0.0f && local.y > state->limit_height * scale)
        ) {
            continue;
        }
        spell->out[kept++] = spell->out[i];
    }
    spell->count = kept;
}

/**
 * Hit of a ground warning with an element, the element breaks out of the entire area
 *
 * @param ParticleSpell* spell Spell (PARTICLE_WARNING)
 *
 * @return void
 */
inline
void particle_spell_warning_affinity(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (state->affinity >= PARTICLE_AFFINITY_COUNT || !particle_spell_cast(spell, &cast)) {
        return;
    }

    const f32 start = PARTICLE_SPELL_WARNING_FULL * state->life;
    if (cast.age < start) {
        return;
    }

    const int32 element = PARTICLE_AFFINITY_LOOKS[state->affinity].element;
    const f32 size = oms_clamp(0.13f * spell->radius, 0.2f, 0.6f);
    for (int32 i = 0; i < PARTICLE_SHAPE_WARNING_PLACES; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i + 300);
        particle_shape_eruption(
            spell, element, particle_spell_warning_place(spell, h), size, 3.0f * size,
            element == PARTICLE_ELEMENT_BLADES ? 2 : PARTICLE_SHAPE_ERUPTION_SMALL, h,
            cast.age - start - 0.1f * particle_random(h, 7), state->life - start - 0.1f
        );
    }
}

#endif
