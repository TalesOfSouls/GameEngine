/**
 * Parts of the shapes: small copies of the own effect of a skill, element of a part, list of the hits
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_PART_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_PART_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../../math/matrix/Quaternion.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitter.h"
#include "../ParticleEmitterDefaults.h"
#include "../ParticleEmitterFlag.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleEmitterStateUtils.h"
#include "../ParticleFlag.h"
#include "../ParticleKind.h"
#include "../ParticleSprite.h"
#include "../ParticleVariantTypes.h"
#include "../hit/ParticleHitArea.h"
#include "../hit/ParticleHitAreaKind.h"
#include "../hit/ParticleHitAreaUtils.h"
#include "../skill/ParticleElement.h"
#include "../skill/ParticleSkill.h"
#include "../skill/ParticleSkillDraw.h"
#include "../skill/ParticleSkillLook.h"
#include "../skill/ParticleSkillPlace.h"
#include "../skill/ParticleSkillSettings.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleShapeCast.h"

/**
 * Adds a hit area, the settings of the skill change its size + move it
 *
 * @param ParticleSpell*    spell       Spell with an output for the areas
 * @param int32             use         ParticleHitAreaUse
 * @param int32             kind        ParticleHitAreaKind
 * @param v3_f32            position    Center, tip or start on the ground, relative to the figure. Wall: its middle [world units]
 * @param f32               yaw         Direction [rad]
 * @param f32               length      Radius or length [world units]
 * @param f32               width       Half of the angle [rad] or width [world units]
 * @param f32               start       Time of the hit since the cast [s]
 * @param f32               end         End since the cast [s]
 * @param uint32            id          Number of the area in this cast
 *
 * @return void
 */
inline
void particle_shape_area_add(
    ParticleSpell* const spell,
    int32 use,
    int32 kind,
    v3_f32 position,
    f32 yaw,
    f32 length,
    f32 width,
    f32 start,
    f32 end,
    uint32 id
) NO_EXCEPT
{
    ParticleHitAreas* const areas = spell->areas;
    const ParticleSkillSettings* const skill = &spell->state->skill;
    if (areas->count >= areas->max || skill->hit_area == PARTICLE_HIT_AREA_NONE) {
        return;
    }

    length *= particle_hit_area_factor(skill->hit_length);
    width *= particle_hit_area_factor(skill->hit_width);
    const v3_f32 offset = vec3_cylindrical(
        yaw, oms_clamp(skill->hit_offset, -PARTICLE_SKILL_HIT_OFFSET_MAX, PARTICLE_SKILL_HIT_OFFSET_MAX), 0.0f
    );
    position.x += offset.x;
    position.z += offset.z;
    if (kind == PARTICLE_HIT_AREA_WALL) {
        kind = PARTICLE_HIT_AREA_LINE;
        yaw += 0.5f * OMS_PI_F32;
        const v3_f32 half = vec3_cylindrical(yaw, 0.5f * length, 0.0f);
        position.x -= half.x;
        position.z -= half.z;
    }

    const f32 scale = spell->emitter->scale;
    ParticleHitArea* const area = &areas->areas[areas->count++];
    particle_spell_world(spell, position, area->position);

    // The area is always horizontal, also if the figure isn't
    const v3_f32 way = quat_rotate_vec3(spell->rotation, vec3_cylindrical(yaw, 1.0f, 0.0f));
    const f32 flat = sqrtf(way.x * way.x + way.z * way.z);
    area->direction[0] = flat > 0.001f ? way.x / flat : 0.0f;
    area->direction[1] = flat > 0.001f ? way.z / flat : 1.0f;
    area->length = length * scale;
    area->width = kind == PARTICLE_HIT_AREA_CONE ? oms_min(width, OMS_PI_F32) : width * scale;
    area->start = start - areas->age;
    area->end = end - areas->age;
    area->id = particle_spell_hash(spell->emitter->seed, (int32) id);
    area->kind = (byte) kind;
    area->use = (byte) use;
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
    return skill == PARTICLE_SKILL_GEYSER
        || skill == PARTICLE_SKILL_FLAME_PILLAR
        || skill == PARTICLE_SKILL_LIGHTNING_STRIKE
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

    return look->place == PARTICLE_SKILL_PLACE_TARGET
        || (look->place == PARTICLE_SKILL_PLACE_FIGURE && !look->has_figure);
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
    const ParticleSpell* const __restrict spell,
    ParticleShapePart* const __restrict part,
    int32 kind,
    int32 variant,
    uint32 hash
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
        state->flags &= ~PARTICLE_EMITTER_FLAG_GLOW;
        state->flags |= own->flags & PARTICLE_EMITTER_FLAG_GLOW;
    }
    state->color_start = own->color_start;
    state->color_end = own->color_end;
    state->light_brightness = own->light_brightness;
    state->flags &= ~PARTICLE_EMITTER_FLAG_ILLUMINATING;
    state->flags |= own->flags & PARTICLE_EMITTER_FLAG_ILLUMINATING;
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
    part->spell.way = NULL;
    part->spell.shape_cast = NULL;
    part->spell.time = (f64) age;
    memset(part->spell.lag, 0, sizeof(part->spell.lag));
    emitter->rotation[0] = part->spell.rotation.x;
    emitter->rotation[1] = part->spell.rotation.y;
    emitter->rotation[2] = part->spell.rotation.z;
    emitter->rotation[3] = part->spell.rotation.w;
}

FORCE_INLINE
void particle_shape_part_end(
    ParticleSpell* const __restrict spell,
    const ParticleShapePart* const __restrict part
) NO_EXCEPT
{
    spell->count = part->spell.count;
    spell->light_count = part->spell.light_count;
}

/**
 * Spell with the element of a projectile or hit. particle_shape_element_end has to be called at the end
 *
 * @param ParticleSpell*    spell       Spell of the shape
 * @param bool              is_second   Second element of the settings
 *
 * @return ParticleSpell* The spell itself if there is no second element
 */
inline
ParticleSpell* particle_shape_element_begin(ParticleSpell* const spell, bool is_second) NO_EXCEPT
{
    if (!is_second || !spell->shape_cast || !spell->shape_cast->has_second) {
        return spell;
    }

    ParticleSpell* const other = &spell->shape_cast->second.spell;
    other->count = spell->count;
    other->light_count = spell->light_count;
    other->lights = spell->lights;
    other->fade = spell->fade;

    return other;
}

FORCE_INLINE
void particle_shape_element_end(ParticleSpell* const spell, const ParticleSpell* const used) NO_EXCEPT
{
    spell->count = used->count;
    spell->light_count = used->light_count;
}

// Every second part of the skill has the second element
FORCE_INLINE
bool particle_shape_is_alternate(const ParticleSpell* const spell, int32 index) NO_EXCEPT
{
    return (index & 1) && spell->shape_cast && spell->shape_cast->has_second && spell->shape_cast->is_alternating;
}

// Element of a hit of a part with this index
FORCE_INLINE
bool particle_shape_is_second_hit(const ParticleSpell* const spell, int32 index) NO_EXCEPT
{
    return spell->shape_cast && spell->shape_cast->has_second && (!spell->shape_cast->is_alternating || (index & 1));
}

/**
 * Remembers a hit, the settings decide what happens there
 *
 * @param ParticleSpell*    spell       Spell of the shape
 * @param int32             index       Number of the hit
 * @param v3_f32            position    Relative to the figure [world units]
 * @param f32               ground      Height of the ground below it [world units]
 * @param v3_f32            direction   Direction of the projectile, length = 1
 * @param f32               time        Time since the cast [s]
 * @param uint32            hash        Seed
 *
 * @return void
 */
inline
void particle_shape_hit_add(
    ParticleSpell* const spell, int32 index, v3_f32 position, f32 ground, v3_f32 direction, f32 time, uint32 hash
) NO_EXCEPT
{
    ParticleShapeCast* const shape_cast = spell->shape_cast;
    if (shape_cast && shape_cast->hit_count < PARTICLE_SHAPE_HITS_MAX) {
        shape_cast->hits[shape_cast->hit_count++] = { position, ground, direction, time, index, hash };
    }
}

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
    ParticleSpell* const spell,
    int32 element,
    v3_f32 position,
    v3_f32 direction,
    f32 size,
    uint32 hash,
    f32 turns,
    f32 alpha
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
                    spell, vec3_fma(position, direction, -1.6f * size), vec3_fma(position, direction, 1.6f * size),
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
                particle_skill_leaf(
                    spell,
                    position,
                    1.1f * size,
                    6.0f * mix + 4.0f * turns,
                    5.0f * turns,
                    3.0f * mix,
                    alpha,
                    PARTICLE_LEAF_TREE
                );
            } break;
        case PARTICLE_ELEMENT_WIND: {
                particle_spell_pen(spell, 0.3f + 0.5f * mix);
                particle_spell_segment(
                    spell, vec3_fma(position, direction, -4.0f * size), vec3_fma(position, direction, 4.0f * size),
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
                    spell, vec3_fma(position, direction, -1.8f * size), vec3_fma(position, direction, 1.8f * size),
                    0.75f * size, alpha, PARTICLE_SPRITE_BONE
                );
            } break;
        case PARTICLE_ELEMENT_ARROWS: {
                particle_spell_pen_lit(spell, 0xD8C8A0);
                particle_spell_segment(
                    spell, vec3_fma(position, direction, -2.6f * size), vec3_fma(position, direction, 2.6f * size),
                    0.45f * size, alpha, PARTICLE_SPRITE_ARROW
                );
            } break;
        case PARTICLE_ELEMENT_BLADES: {
                particle_spell_pen(spell, 0.3f, 0.55f);
                spell->pen_flags = 0;
                particle_spell_segment(
                    spell, vec3_fma(position, direction, -2.8f * size), vec3_fma(position, direction, 2.8f * size),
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

#endif
