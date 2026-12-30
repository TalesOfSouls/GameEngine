/**
 * Shapes around a place: from the sky, on the ground, around the figure, at the target
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_AREA_H
#define COMS_PARTICLE_SHAPE_PARTICLE_SHAPE_AREA_H

#include "../../stdlib/Stdlib.h"
#include "../../light/EmitterLight.h"
#include "../../math/matrix/Matrix.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterFlag.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleKind.h"
#include "../ParticleSprite.h"
#include "../skill/ParticleElement.h"
#include "../skill/ParticleSkillDraw.h"
#include "../skill/ParticleSkillElement.h"
#include "../skill/ParticleSkillLook.h"
#include "../skill/ParticleSkillPlace.h"
#include "../skill/ParticleSkillUtils.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellAura.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellParts.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleShapeCast.h"
#include "ParticleShapeLane.h"
#include "ParticleShapePart.h"
#include "ParticleShapeProjectile.h"
#include "ParticleShapeSpawn.h"
#include "ParticleShapeUtils.h"

inline
void particle_shape_sky_projectile(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    f32 distance
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_shape_parts(state);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);

        // Several ones hit one after the other
        const v3_f32 ground = i
            ? vec3_cylindrical(OMS_TWO_PI_F32 * particle_random(h, 1), 0.8f * state->spread, 0.0f)
            : v3_f32{};
        const v3_f32 to = { ground.x, 0.1f + 0.5f * particle_shape_growth(spell), distance + ground.z };
        const v3_f32 from = { to.x + 0.3f * state->height, to.y + state->height, to.z - 0.25f * state->height };
        const f32 start = PARTICLE_SHAPE_CAST_TIME + PARTICLE_SHAPE_SKY_PAUSE * (f32) i;
        const f32 hit = start + particle_shape_flight_time(spell, from, to);
        const f32 age = cast->age - hit;
        const f32 left = oms_max(state->life - hit, 0.3f);
        if (age < 0.0f) {
            particle_shape_circle(
                spell,
                { to.x, 0.0f, to.z },
                state->spread,
                cast->age,
                0.8f,
                PARTICLE_SPRITE_WARNING_CIRCLE
            );
        }
        ParticleSpell* const own = particle_shape_element_begin(spell, particle_shape_is_alternate(spell, i));
        if (age < 0.0f) {
            particle_shape_projectile_add(
                own,
                particle_skill_element(own->state),
                from,
                to,
                state->size_start,
                h,
                cast->age - start,
                left,
                1.0f
            );
        }
        particle_shape_element_end(spell, own);
        if (age < 0.0f) {
            continue;
        }

        const v3_f32 direction = vec3_direction(from, to);
        particle_shape_hit_add(spell, i, to, 0.0f, direction, hit, h);
        ParticleSpell* const other = particle_shape_element_begin(spell, particle_shape_is_second_hit(spell, i));
        const int32 element = particle_skill_element(other->state);
        particle_shape_projectile_hit(other, element, to, direction, state->size_start, h, age, left, 0.0f);
        particle_skill_ring(other, { to.x, 0.04f, to.z }, 1.3f * state->spread, age, 0.6f);
        particle_shape_eruption(
            other,
            element,
            { to.x, 0.0f, to.z },
            0.5f * state->spread,
            1.6f,
            18,
            h,
            age,
            oms_min(left, 1.3f)
        );
        if (particle_skill_is_spawnable(state->variant)) {
            particle_shape_spawn(other, { to.x, 0.0f, to.z }, state->spread, h, age, left, 0.8f);
        }
        particle_shape_element_end(spell, other);
    }
}

inline
void particle_shape_sky_area(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    f32 distance,
    int32 element
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_shape_parts(state);
    particle_shape_circle(
        spell,
        { 0.0f, 0.0f, distance },
        1.1f * state->spread,
        cast->age,
        0.6f,
        PARTICLE_SPRITE_WARNING_CIRCLE
    );

    // All of them have hit the ground before the end
    const f32 duration = oms_max(state->life - particle_skill_delay(state) - 1.9f, 0.3f);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        const f32 place = state->spread * sqrtf(((f32) ((i * 7) % count) + particle_random(h, 1)) / (f32) count);
        const v3_f32 ground = vec3_cylindrical((f32) i * 2.39996f + particle_random(cast->hash, 5), place, 0.05f);
        const v3_f32 to = { ground.x, ground.y, distance + ground.z };
        const v3_f32 from = { to.x + 0.15f * state->height, to.y + state->height, to.z - 0.2f * state->height };
        const f32 start = duration * (f32) i / (f32) count;
        const f32 hit = element == PARTICLE_ELEMENT_LIGHTNING ? 0.4f : particle_shape_flight_time(spell, from, to);
        if (cast->age >= start + hit) {
            particle_shape_hit_add(spell, i, to, 0.0f, vec3_direction(from, to), start + hit, h);
        }
        if (element != PARTICLE_ELEMENT_LIGHTNING) {
            particle_shape_projectile_add(
                spell,
                element,
                from,
                to,
                state->size_start,
                h,
                cast->age - start,
                0.8f,
                0.3f
            );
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
        particle_shape_spawn(
            spell,
            { 0.0f, 0.0f, distance },
            0.8f * state->spread,
            cast->hash,
            cast->age - 0.7f,
            state->life - 0.7f,
            0.7f
        );
    }
}

inline
void particle_shape_ground_area(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    f32 distance,
    int32 element
) NO_EXCEPT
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

    particle_shape_hit_add(spell, 0, center, 0.0f, { 0.0f, 0.0f, 1.0f }, warning, cast->hash);
    particle_spell_pen(spell, 0.6f, (state->flags & PARTICLE_EMITTER_FLAG_GLOW) ? 1.0f : 0.4f);
    particle_spell_ground(
        spell,
        { 0.0f, 2.0f * PARTICLE_SPELL_GROUND, distance },
        1.1f * state->spread * anim_ease_out_quad(particle_spell_ramp(age, 0.0f, 0.35f)),
        6.0f * particle_random(cast->hash, 1),
        1.0f,
        0.9f * fade,
        PARTICLE_SPRITE_CRACKS
    );

    // From the center to the border
    const int32 count = particle_shape_parts(state);
    const f32 radius = 1.1f * state->spread / sqrtf((f32) count);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);
        const f32 place = sqrtf(((f32) i + 0.3f) / (f32) count);
        const v3_f32 ground = vec3_cylindrical(
            (f32) i * 2.39996f + particle_random(cast->hash, 5),
            0.9f * state->spread * place,
            0.0f
        );
        particle_shape_eruption(
            spell,
            element,
            { ground.x, 0.0f, distance + ground.z },
            radius,
            state->height * particle_spell_random(h, 1, 0.7f, 1.0f) * (1.2f - 0.4f * place),
            14,
            h,
            age - 0.7f * place,
            particle_shape_spikes(element) >= 0 || particle_element_is_matter(element) ? 2.2f : 1.4f
        );
    }
    if (particle_skill_is_spawnable(state->variant)) {
        particle_shape_spawn(spell, center, 0.9f * state->spread, cast->hash, age, state->life - warning, 0.7f);
    }
}

inline
void particle_shape_shield(ParticleSpell* const spell, const ParticleSpellPart* const cast, int32 element) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 open = anim_ease_out_quad(particle_spell_ramp(cast->age, 0.0f, 0.45f));
    const f32 fade = particle_skill_fade(cast, 0.88f);
    const f32 radius = state->spread;
    const v3_f32 center = { 0.0f, 0.75f * radius, 0.0f };
    const bool is_matter = particle_element_is_matter(element)
        || element == PARTICLE_ELEMENT_NATURE
        || element == PARTICLE_ELEMENT_WIND;
    particle_shape_circle(spell, {}, 1.2f * radius * open, cast->age, 0.8f * fade, PARTICLE_SPRITE_RUNES);
    if (!is_matter && fade > 0.0f) {
        ParticleShapePart part;
        ParticleEmitterState* const sphere = particle_shape_part_init(spell, &part, PARTICLE_SHIELD, 0, cast->hash);
        sphere->spread = radius * oms_max(open, 0.1f);
        sphere->opacity *= fade;
        particle_shape_part_start(spell, &part, {}, { 0.0f, 0.0f, 0.0f, 1.0f }, 1.0f, cast->age);
        particle_spell_shield(&part.spell);
        particle_shape_element_end(spell, &part.spell);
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
            const v3_f32 position = vec3_cylindrical(
                yaw,
                1.05f * width,
                height + 0.06f * particle_wave(spell->time, 0.8f, particle_random(h, 1))
            );

            // Spikes point to the attackers, the wind + the cuts move around the figure
            v3_f32 direction = vec3_cylindrical(yaw, 0.94f, 0.34f);
            if (element == PARTICLE_ELEMENT_WIND || element == PARTICLE_ELEMENT_BLADES) {
                direction = vec3_cylindrical(yaw + 0.5f * OMS_PI_F32, 1.0f, 0.0f);
            } else if (element == PARTICLE_ELEMENT_BONE) {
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
        const v3_f32 position = vec3_cylindrical(
            OMS_TWO_PI_F32 * particle_random(h, 2),
            1.15f * radius * open,
            0.1f + 1.6f * t
        );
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
void particle_shape_ring_lights(
    ParticleSpell* const spell,
    int32 element,
    f32 from,
    f32 to,
    f32 height,
    f32 age,
    f32 flight
) NO_EXCEPT
{
    if (age < 0.0f || particle_element_is_matter(element)) {
        return;
    }

    const int32 count = oms_min(particle_shape_parts(spell->state), PARTICLE_EMITTER_LIGHTS_MAX);
    const f32 way = particle_spell_ramp(age, 0.0f, flight);
    const f32 distance = from + (to - from) * (particle_skill_is_reversed(spell->state) ? 1.0f - way : way);
    const f32 strength = 1.2f * (1.0f - particle_spell_ramp(age, flight + 0.1f, flight + 0.9f));
    particle_spell_pen(spell, 0.5f);
    for (int32 i = 0; i < count; ++i) {
        particle_spell_light(
            spell,
            vec3_cylindrical(OMS_TWO_PI_F32 * (f32) i / (f32) count, distance, height),
            strength
        );
    }
}

inline
void particle_shape_ring_attacks(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    f32 distance,
    int32 element
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_shape_parts(state);
    const bool has_way = particle_skill_has_way(state);
    const bool is_forward = PARTICLE_SKILL_LOOKS[state->variant].place == PARTICLE_SKILL_PLACE_FORWARD && !has_way;
    const f32 orbit = 1.3f + 2.0f * particle_shape_growth(spell);
    const f32 chest = oms_max(PARTICLE_SKILL_CHEST, state->size_start + 0.15f);

    // The reversed ones come from the end of all directions, there is nothing to gather
    const bool is_reversed = particle_skill_is_reversed(state);
    const f32 gather = is_reversed ? PARTICLE_SHAPE_CAST_TIME : 0.7f;
    const f32 begin = is_reversed ? 0.4f : orbit;
    particle_shape_circle(
        spell,
        {},
        orbit,
        cast->age,
        0.7f * (1.0f - particle_spell_ramp(cast->t, 0.5f, 0.7f)),
        PARTICLE_SPRITE_RUNES
    );

    // They gather around the figure, then all of them leave the circle at the same time, no direction is hit earlier
    const f32 age = cast->age - gather;
    const f32 end = oms_max(distance, orbit + 0.5f);
    const f32 flight = particle_shape_flight_time(
        spell, { 0.0f, chest, begin }, { 0.0f, oms_max(0.5f, 0.8f * state->size_start), end }
    );

    // The lights of the ring replace the ones of its parts
    EmitterLight* const lights = spell->lights;
    if (lights && age >= 0.0f && !has_way) {
        particle_shape_ring_lights(spell, element, begin, end, chest, age, flight);
        spell->lights = NULL;
    }
    for (int32 i = 0; i < count; ++i) {
        ParticleShapeLane lane = {};
        lane.index = i;
        lane.count = count;
        lane.hash = particle_spell_hash(cast->hash, i + 60);
        lane.start = gather;
        lane.loose = 0.6f;

        // All hits are visible at the same time, therefore they have fewer parts
        lane.copy = 0.28f;
        const f32 yaw = OMS_TWO_PI_F32 * (f32) i / (f32) count;
        lane.from = vec3_cylindrical(yaw, begin, chest);
        lane.to = vec3_cylindrical(yaw, end, oms_max(0.5f, 0.8f * state->size_start));
        if (age < 0.0f && !is_reversed && state->skill.orbit <= 0.0f) {
            const f32 grow = particle_spell_ramp(cast->age, 0.0f, 0.4f);
            const f32 turn = 2.5f * oms_max(gather - cast->age, 0.0f);
            const v3_f32 position = vec3_cylindrical(
                yaw + turn,
                orbit,
                chest + 0.05f * particle_wave(spell->time, 1.0f, particle_random(lane.hash, 1))
            );
            ParticleSpell* const own = particle_shape_element_begin(spell, particle_shape_is_alternate(spell, i));
            particle_shape_piece(
                own,
                particle_skill_element(own->state),
                position,
                vec3_cylindrical(yaw + turn, 1.0f, 0.0f),
                1.2f * state->size_start * grow,
                lane.hash,
                0.5f * cast->age,
                grow
            );
            particle_shape_element_end(spell, own);
            continue;
        }

        if (is_forward && (i & 1)) {
            particle_shape_forward_lane(spell, cast, &lane, yaw, 0.4f, 0.4f);
            continue;
        }
        particle_shape_lane_add(spell, cast, &lane);
    }
    if (!particle_element_is_matter(element)) {
        particle_spell_light(
            spell,
            { 0.0f, PARTICLE_SKILL_CHEST, 0.0f },
            0.7f * (1.0f - particle_spell_ramp(cast->age, 0.6f, 1.8f))
        );
    }
    spell->lights = lights;
}

// Radius of the shape PARTICLE_SHAPE_TARGET [world units]
FORCE_INLINE
f32 particle_shape_target_radius(const ParticleEmitterState* const state) NO_EXCEPT
{
    return oms_clamp(state->spread, 0.8f, 3.6f);
}

inline
void particle_shape_target(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    f32 distance,
    int32 element
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 skill = state->variant;
    const f32 fade = particle_skill_fade(cast, 0.85f);
    const f32 radius = particle_shape_target_radius(state);
    const v3_f32 center = { 0.0f, 0.0f, distance };
    particle_shape_circle(spell, center, 1.15f * radius, cast->age, 0.8f * fade, PARTICLE_SPRITE_RUNES);

    // The magic gathers at the target
    if (cast->age < PARTICLE_SHAPE_TARGET_DELAY) {
        const f32 t = cast->age / PARTICLE_SHAPE_TARGET_DELAY;
        for (int32 i = 0; i < 16; ++i) {
            const uint32 h = particle_spell_hash(cast->hash, i + 600);
            const v3_f32 place = vec3_cylindrical(
                OMS_TWO_PI_F32 * particle_random(h, 1),
                1.3f * radius * (1.0f - t),
                0.2f + 1.2f * particle_random(h, 2)
            );
            particle_spell_pen(spell, t, 1.2f);
            particle_spell_glow(spell, { place.x, place.y, place.z + distance }, 0.07f, 0.4f + 0.6f * t);
        }

        return;
    }

    const f32 age = cast->age - PARTICLE_SHAPE_TARGET_DELAY;
    const f32 left = state->life - PARTICLE_SHAPE_TARGET_DELAY;
    particle_shape_hit_add(spell, 0, center, 0.0f, { 0.0f, 0.0f, 1.0f }, PARTICLE_SHAPE_TARGET_DELAY, cast->hash);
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
        const v3_f32 place = i ? vec3_cylindrical(2.39996f * (f32) i, 0.45f * radius, 0.0f) : v3_f32{};
        particle_shape_eruption(
            spell,
            element,
            { place.x, 0.0f, distance + place.z },
            (i ? 0.45f : 0.8f) * radius,
            (i ? 1.0f : 1.5f) * state->height,
            i ? 16 : 36,
            h,
            age - start,
            oms_min(left - start, 1.6f)
        );
    }
}

// Radius of the places that are hit [world units]
FORCE_INLINE
f32 particle_shape_scatter_radius(const ParticleEmitterState* const state) NO_EXCEPT
{
    return 0.9f * state->spread / sqrtf((f32) oms_max(particle_shape_parts(state), 4));
}

inline
void particle_shape_scatter(
    ParticleSpell* const spell,
    const ParticleSpellPart* const cast,
    f32 distance,
    int32 element
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_shape_parts(state);
    particle_shape_circle(
        spell,
        { 0.0f, 0.0f, distance },
        1.1f * state->spread,
        cast->age,
        0.45f * particle_skill_fade(cast, 0.8f),
        PARTICLE_SPRITE_WARNING_CIRCLE
    );

    // Only some places of the area are hit
    const f32 duration = oms_max(state->life - 2.0f, 0.2f);
    const f32 radius = particle_shape_scatter_radius(state);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast->hash, i + 60);

        // Random but not at the same place, also not in a visible order
        const f32 place = sqrtf((f32) ((i * 5 + 2) % count) + particle_random(h, 1)) / sqrtf((f32) count);
        const v3_f32 ground = vec3_cylindrical(
            2.39996f * (f32) i + 6.0f * particle_random(cast->hash, 5) + particle_random(h, 2),
            0.9f * state->spread * place,
            0.0f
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
        particle_shape_hit_add(spell, i, position, 0.0f, { 0.0f, -1.0f, 0.0f }, start, h);
        particle_skill_flash(spell, { position.x, 0.3f, position.z }, 1.2f * radius, age, 0.2f);
        if (particle_skill_is_spawnable(state->variant)) {
            particle_shape_eruption(spell, element, position, 0.5f * radius, 0.9f, 8, h, age, oms_min(left, 1.0f));
        }
        particle_shape_spawn(spell, position, radius, h, age, left, 0.45f);
    }
}

#endif
