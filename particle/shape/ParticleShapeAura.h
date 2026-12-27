/**
 * Aura around the figure
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_AURA_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_AURA_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterFlag.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleFlag.h"
#include "../ParticleSprite.h"
#include "../hit/ParticleHitAreaKind.h"
#include "../hit/ParticleHitAreaUse.h"
#include "../skill/ParticleAffinity.h"
#include "../skill/ParticleElement.h"
#include "../skill/ParticleSkill.h"
#include "../skill/ParticleSkillLook.h"
#include "../skill/ParticleSkillPlace.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleShapePart.h"
#include "ParticleShapeProjectile.h"
#include "ParticleShapeSpawn.h"
#include "ParticleShapeUtils.h"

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
    const ParticleSpell* const __restrict spell,
    int32 slot,
    int32 count,
    f32 life,
    uint32 stream,
    ParticleSpellPart* const __restrict part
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
    const f32 brightness = (spell->state->flags & PARTICLE_EMITTER_FLAG_GLOW) ? 0.85f : 1.1f;
    const f64 rounds = spell->time / PARTICLE_SHAPE_AURA_ROUND;
    if (style == PARTICLE_AFFINITY_FIRE
        || style == PARTICLE_AFFINITY_WATER
        || style == PARTICLE_AFFINITY_POISON
        || style == PARTICLE_AFFINITY_CORRUPT
    ) {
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
    const bool is_turning = style == PARTICLE_AFFINITY_HOLY
        || style == PARTICLE_AFFINITY_ARCANE
        || style == PARTICLE_AFFINITY_PHYSICAL;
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
        spell->fade *= particle_spell_ramp(age, 0.0f, 0.4f) * (1.0f - particle_spell_ramp(
            age,
            state->life - 0.6f,
            state->life
        ));
    }

    // The ground doesn't turn with the figure
    if (spell->emitter->track) {
        spell->rotation = { 0.0f, 0.0f, 0.0f, 1.0f };
    }

    const f32 radius = state->spread;
    if (spell->areas) {
        const f32 age = (f32) spell->time;
        particle_shape_area_add(
            spell,
            PARTICLE_HIT_USE_SKILL,
            PARTICLE_HIT_AREA_CIRCLE,
            {},
            0.0f,
            radius,
            0.0f,
            spell->emitter->is_once ? -age : 0.0f,
            spell->emitter->is_once ? state->life - age : PARTICLE_HIT_AREA_ENDLESS,
            0
        );

        return;
    }
    const f32 pulse = 0.88f + 0.12f * particle_wave(spell->time, 0.5f, 0.0f);
    particle_shape_aura_ground(spell, element, radius, 0.85f * pulse);
    particle_spell_pen(spell, 0.6f, (state->flags & PARTICLE_EMITTER_FLAG_GLOW) ? 1.0f : 0.5f);
    particle_spell_ground(
        spell,
        { 0.0f, PARTICLE_SPELL_GROUND, 0.0f },
        1.04f * radius,
        0.0f,
        0.0f,
        0.6f * pulse,
        PARTICLE_SPRITE_RING
    );

    ParticleSpellPart part;

    // The element breaks out along the border
    const int32 count = particle_shape_parts(state);
    const bool is_standing = particle_shape_spikes(element) >= 0 || particle_element_is_matter(element);
    for (int32 i = 0; i < count; ++i) {
        particle_shape_aura_part(spell, i, count, PARTICLE_SHAPE_AURA_ERUPTION_LIFE, 1, &part);

        // Two eruptions in a row aren't next to each other, otherwise they would run around the figure
        const f32 yaw = OMS_TWO_PI_F32 * ((f32) i * 0.382f + 0.12f * particle_random(part.hash, 1));
        particle_shape_eruption(
            spell,
            element,
            vec3_cylindrical(yaw, radius * particle_spell_random(part.hash, 2, 0.8f, 0.98f), 0.0f),
            0.24f,
            state->height * particle_spell_random(part.hash, 3, 0.7f, 1.2f),
            element == PARTICLE_ELEMENT_BLADES ? 1 : 3,
            part.hash,
            part.age,
            is_standing ? PARTICLE_SHAPE_AURA_ERUPTION_LIFE : 0.8f
        );
    }

    // The pieces move like the skill: around the body, away from it, to it or up
    const int32 skill = state->variant;
    const byte place = PARTICLE_SKILL_LOOKS[skill].place;
    const bool is_pulled = skill == PARTICLE_SKILL_WHIRLPOOL
        || skill == PARTICLE_SKILL_VOID_RIFT
        || skill == PARTICLE_SKILL_SOUL_REAP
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
            position = vec3_cylindrical(yaw, radius * (1.0f - 0.85f * t), 0.1f + 0.35f * t);
            direction = vec3_cylindrical(yaw, -1.0f, 0.0f);
        } else if (place == PARTICLE_SKILL_PLACE_FIGURE) {
            yaw += 2.0f * t;
            position = vec3_cylindrical(
                yaw,
                radius * particle_spell_random(part.hash, 2, 0.55f, 0.95f),
                0.12f + 0.3f * particle_random(part.hash, 3)
            );
            direction = vec3_cylindrical(yaw + 0.5f * OMS_PI_F32, 1.0f, 0.0f);
        } else if (place == PARTICLE_SKILL_PLACE_FORWARD) {
            position = vec3_cylindrical(yaw, radius * (0.2f + 0.8f * t), 0.1f + 1.2f * t * (1.0f - t));
            direction = vec3_cylindrical(yaw, 1.0f, 0.0f);
        } else {
            position = vec3_cylindrical(
                yaw,
                radius * sqrtf(particle_random(part.hash, 2)),
                0.08f + 1.3f * state->height * t
            );
            direction = { 0.0f, 1.0f, 0.0f };
        }

        particle_shape_piece(
            spell,
            element,
            position,
            direction,
            state->size_start * particle_spell_random(part.hash, 5, 0.5f, 1.0f),
            part.hash,
            0.6f * part.age,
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
            particle_shape_forward(
                spell,
                yaw,
                0.85f * radius,
                0.3f,
                part.hash,
                part.age,
                PARTICLE_SHAPE_AURA_SKILL_LIFE,
                0.25f
            );
        } else if (particle_skill_is_spawnable(skill)) {
            particle_shape_spawn(
                spell,
                vec3_cylindrical(yaw, radius * particle_spell_random(part.hash, 2, 0.55f, 0.75f), 0.0f),
                0.3f * radius,
                part.hash,
                part.age,
                PARTICLE_SHAPE_AURA_SKILL_LIFE,
                0.3f
            );
        }
        spell->fade = fade;
    }
    if (!particle_element_is_matter(element)) {
        particle_spell_light(spell, { 0.0f, 0.4f, 0.0f }, 0.6f * pulse);
    }
}

#endif
