/**
 * Basic parts of the spells: flames, lights, lines, sprites, cubes, planes
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SPELL_PARTICLE_SPELL_DRAW_H
#define COMS_PARTICLE_SPELL_PARTICLE_SPELL_DRAW_H

#include "../../stdlib/Stdlib.h"
#include "../../color/ColorSpace.h"
#include "../../light/EmitterLight.h"
#include "../../math/matrix/Matrix.h"
#include "../../math/matrix/Quaternion.h"
#include "../Particle.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitter.h"
#include "../ParticleEmitterFlag.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleFlag.h"
#include "../ParticleKind.h"
#include "../ParticleSprite.h"
#include "../ParticleTrack.h"
#include "../ParticleTrackUtils.h"
#include "ParticleSpell.h"

// Blocks
FORCE_INLINE
f32 particle_spell_random(uint32 hash, uint32 index, f32 min, f32 max) NO_EXCEPT
{
    return min + (max - min) * particle_random(hash, index);
}

// Colors of the settings
inline
void particle_spell_colors_set(ParticleSpell* const spell) NO_EXCEPT
{
    f32 color[4];
    srgb_color_to_linear(spell->state->color_start, color);
    memcpy(spell->colors[0], color, sizeof(spell->colors[0]));
    srgb_color_to_linear(spell->state->color_end, color);
    memcpy(spell->colors[1], color, sizeof(spell->colors[1]));
}

/**
 * Color of the settings for the next particles
 *
 * @param ParticleSpell*    spell       Spell
 * @param f32               mix         0.0 = first, 1.0 = second color
 * @param f32               brightness  Factor
 *
 * @return void
 */
inline
void particle_spell_pen(ParticleSpell* const spell, f32 mix, f32 brightness = 1.0f) NO_EXCEPT
{
    for (int32 i = 0; i < 3; ++i) {
        spell->pen[i] = (spell->colors[0][i] + (spell->colors[1][i] - spell->colors[0][i]) * mix)
            * spell->state->brightness * brightness;
    }
    spell->pen_flags = (spell->state->flags & PARTICLE_EMITTER_FLAG_GLOW)
        ? (uint32) PARTICLE_FLAG_ADDITIVE
        : (uint32) PARTICLE_FLAG_LIT;
}

/**
 * Changes the color of a material (wood, stone, bones, ...) if the affinity of the skill was replaced
 *
 * Dark parts stay dark, otherwise the skill would lose its details
 *
 * @param const ParticleSpell*  spell   Spell (PARTICLE_SKILL)
 * @param uint32                color   sRGB 0xRRGGBB
 * @param f32*                  linear  Linear color (input + output)
 *
 * @return void
 */
inline
void particle_spell_affinity_tint(
    const ParticleSpell* const __restrict spell,
    uint32 color,
    f32* const __restrict linear
) NO_EXCEPT
{
    // The colors of the settings already belong to the affinity
    if (color == spell->state->color_start || color == spell->state->color_end) {
        return;
    }

    const f32 brightness = oms_max(linear[0], oms_max(linear[1], linear[2]));
    const f32 mix = sqrtf(brightness);
    f32 tint[3];
    for (int32 i = 0; i < 3; ++i) {
        tint[i] = spell->colors[1][i] + (spell->colors[0][i] - spell->colors[1][i]) * mix;
    }
    const f32 scale = brightness / oms_max(oms_max(tint[0], oms_max(tint[1], tint[2])), 0.01f);
    for (int32 i = 0; i < 3; ++i) {
        linear[i] += (tint[i] * scale - linear[i]) * PARTICLE_SPELL_AFFINITY_TINT;
    }
}

/**
 * Own color for the next particles, they are lit by the suns (smoke, stones, wood, ...)
 *
 * @param ParticleSpell*    spell       Spell
 * @param uint32            color       sRGB 0xRRGGBB
 * @param f32               brightness  Factor
 *
 * @return void
 */
inline
void particle_spell_pen_lit(ParticleSpell* const spell, uint32 color, f32 brightness = 1.5f) NO_EXCEPT
{
    f32 linear[4];
    srgb_color_to_linear(color, linear);
    if (spell->state->kind == PARTICLE_SKILL && spell->state->affinity) {
        particle_spell_affinity_tint(spell, color, linear);
    }
    for (int32 i = 0; i < 3; ++i) {
        spell->pen[i] = linear[i] * brightness;
    }
    spell->pen_flags = PARTICLE_FLAG_LIT;
}

/**
 * The next particles stay where the emitter was
 *
 * @param ParticleSpell*    spell   Spell
 * @param f32               age     Time since their start [s], 0 = they move with the emitter
 *
 * @return void
 */
inline
void particle_spell_leave(ParticleSpell* const spell, f32 age) NO_EXCEPT
{
    spell->lag[0] = 0.0f;
    spell->lag[1] = 0.0f;
    spell->lag[2] = 0.0f;

    // An aura always moves with its figure as a whole, only a trail stays behind it (PARTICLE_SHAPE_TRAIL)
    const ParticleTrack* const track = spell->emitter->track;
    if (age <= 0.0f || !track || !track->is_valid || spell->state->kind == PARTICLE_AURA) {
        return;
    }

    f32 from[3];
    f32 to[3];
    const f64 now = spell->time + (spell->emitter->is_once ? spell->emitter->start : 0.0);
    particle_track_at(track, now - (f64) age, from);
    particle_track_at(track, now, to);
    for (int32 i = 0; i < 3; ++i) {
        spell->lag[i] = from[i] - to[i];
    }
}

/**
 * Position in the world
 *
 * @param const ParticleSpell*  spell       Spell
 * @param v3_f32                position    Relative to the emitter [world units]
 * @param f32*                  out         Output [world units]
 *
 * @return void
 */
inline
void particle_spell_world(const ParticleSpell* const __restrict spell, v3_f32 position, f32 out[3]) NO_EXCEPT
{
    const ParticleEmitter* const emitter = spell->emitter;
    position.y += spell->state->area_height;
    const v3_f32 rotated = quat_rotate_vec3(spell->rotation, position);
    out[0] = emitter->position[0] + rotated.x * emitter->scale + spell->lag[0];
    out[1] = emitter->position[1] + rotated.y * emitter->scale + spell->lag[1];
    out[2] = emitter->position[2] + rotated.z * emitter->scale + spell->lag[2];
}

/**
 * Adds a particle
 *
 * @param ParticleSpell*    spell       Spell
 * @param v3_f32            position    Relative to the emitter [world units]
 * @param f32               size        [world units]
 * @param f32               alpha       0.0 - 1.0
 * @param uint32            flags       Additional ParticleFlag
 *
 * @return Particle* NULL = invisible or no room
 */
inline
Particle* particle_spell_put(
    ParticleSpell* const spell,
    v3_f32 position,
    f32 size,
    f32 alpha,
    uint32 flags = 0
) NO_EXCEPT
{
    alpha *= spell->state->opacity * spell->fade;
    if (alpha <= 0.002f || size <= 0.0f || spell->count >= spell->max) {
        return NULL;
    }

    // Everything outside of the limit box is cut off
    const ParticleEmitterState* const state = spell->state;
    if ((state->limit_width > 0.0f && fabsf(position.x) > 0.5f * state->limit_width)
        || (state->limit_depth > 0.0f && fabsf(position.z) > 0.5f * state->limit_depth)
        || (state->limit_height > 0.0f && position.y + state->area_height > state->limit_height)
    ) {
        return NULL;
    }

    Particle* const particle = &spell->out[spell->count++];
    particle_spell_world(spell, position, particle->position);
    particle->position[3] = size * spell->emitter->scale;
    memcpy(particle->color, spell->pen, sizeof(spell->pen));
    particle->color[3] = oms_min(alpha, 1.0f);
    particle->params[0] = 0.0f;
    particle->params[1] = (f32) (spell->pen_flags | flags);
    particle->params[2] = 0.0f;
    particle->params[3] = 0.0f;

    return particle;
}

/**
 * Adds a flame, it also covers a part of the background
 *
 * @param ParticleSpell*    spell       Spell
 * @param v3_f32            position    Relative to the emitter [world units]
 * @param f32               size        [world units]
 * @param f32               alpha       0.0 - 1.0
 *
 * @return void
 */
inline
void particle_spell_flame(ParticleSpell* const spell, v3_f32 position, f32 size, f32 alpha) NO_EXCEPT
{
    Particle* const particle = particle_spell_put(
        spell,
        position,
        size,
        alpha,
        PARTICLE_FLAG_STREAK | PARTICLE_FLAG_FLAME
    );
    if (particle) {
        particle->params[2] = particle->position[3];
    }
}

/**
 * Adds a round light, it also covers a part of the background
 *
 * @param ParticleSpell*    spell       Spell
 * @param v3_f32            position    Relative to the emitter [world units]
 * @param f32               size        [world units]
 * @param f32               alpha       0.0 - 1.0
 *
 * @return void
 */
inline
void particle_spell_glow(ParticleSpell* const spell, v3_f32 position, f32 size, f32 alpha) NO_EXCEPT
{
    particle_spell_put(spell, position, size, alpha, PARTICLE_FLAG_FLAME | PARTICLE_FLAG_ROUND);
}

/**
 * Adds a particle that is stretched along a line
 *
 * @param ParticleSpell*    spell       Spell
 * @param v3_f32            position    Center relative to the emitter [world units]
 * @param v3_f32            half        Half of the line [world units]
 * @param f32               size        Width [world units]
 * @param f32               alpha       0.0 - 1.0
 * @param uint32            flags       Additional ParticleFlag, e.g. a ParticleSprite
 *
 * @return void
 */
inline
void particle_spell_line(
    ParticleSpell* const spell, v3_f32 position, v3_f32 half, f32 size, f32 alpha, uint32 flags = 0
) NO_EXCEPT
{
    Particle* const particle = particle_spell_put(spell, position, size, alpha, flags | PARTICLE_FLAG_STREAK);
    if (particle) {
        const v3_f32 rotated = quat_rotate_vec3(spell->rotation, half);
        particle->params[0] = rotated.x * spell->emitter->scale;
        particle->params[2] = rotated.y * spell->emitter->scale;
        particle->params[3] = rotated.z * spell->emitter->scale;
    }
}

/**
 * Adds a line with a shape between two points: part of a ribbon, spike, arrow, pillar, ...
 *
 * @param ParticleSpell*    spell   Spell
 * @param v3_f32            from    Relative to the emitter [world units]
 * @param v3_f32            to      Relative to the emitter [world units]
 * @param f32               size    Width [world units]
 * @param f32               alpha   0.0 - 1.0
 * @param ParticleSprite    shape   PARTICLE_SPRITE_BEAM or one of the shapes along a line
 *
 * @return void
 */
inline
void particle_spell_segment(
    ParticleSpell* const spell, v3_f32 from, v3_f32 to, f32 size, f32 alpha, ParticleSprite shape = PARTICLE_SPRITE_BEAM
) NO_EXCEPT
{
    particle_spell_line(
        spell,
        { 0.5f * (from.x + to.x), 0.5f * (from.y + to.y), 0.5f * (from.z + to.z) },
        { 0.5f * (to.x - from.x), 0.5f * (to.y - from.y), 0.5f * (to.z - from.z) },
        size, alpha, particle_sprite_flags(PARTICLE_FLAG_SPRITE, shape)
    );
}

// Length of the visible part of an arc relative to its radius
// WARNING: Same value as in particle.fs
#define PARTICLE_ARC_LENGTH 1.18f

/**
 * Adds the arc of a cut, it always consists of light
 *
 * @param ParticleSpell*    spell       Spell
 * @param v3_f32            front       Front of the arc relative to the emitter [world units]
 * @param v3_f32            direction   Direction of the cut, normalized
 * @param f32               radius      [world units]
 * @param f32               alpha       0.0 - 1.0
 *
 * @return void
 */
inline
void particle_spell_arc(ParticleSpell* const spell, v3_f32 front, v3_f32 direction, f32 radius, f32 alpha) NO_EXCEPT
{
    spell->pen_flags = PARTICLE_FLAG_ADDITIVE;
    particle_spell_segment(
        spell, vec3_fma(front, direction, -PARTICLE_ARC_LENGTH * radius), front, radius, alpha, PARTICLE_SPRITE_ARC
    );
}

/**
 * Adds a shape that is turned to the camera
 *
 * @param ParticleSpell*    spell       Spell
 * @param v3_f32            position    Relative to the emitter [world units]
 * @param f32               size        [world units]
 * @param f32               rotation    [rad]
 * @param f32               alpha       0.0 - 1.0
 * @param ParticleSprite    shape       Shape
 *
 * @return void
 */
inline
void particle_spell_sprite(
    ParticleSpell* const spell, v3_f32 position, f32 size, f32 rotation, f32 alpha, ParticleSprite shape
) NO_EXCEPT
{
    Particle* const particle = particle_spell_put(
        spell,
        position,
        size,
        alpha,
        particle_sprite_flags(PARTICLE_FLAG_SPRITE, shape)
    );
    if (particle) {
        particle->params[0] = rotation;
    }
}

/**
 * Adds a tumbling cube
 *
 * @param ParticleSpell*    spell       Spell, the color has to be lit
 * @param v3_f32            position    Relative to the emitter [world units]
 * @param f32               size        [world units]
 * @param uint32            hash        Seed of the rotation
 * @param f32               turns       Rounds since its start
 * @param f32               alpha       0.0 - 1.0
 *
 * @return void
 */
inline
void particle_spell_cube(
    ParticleSpell* const spell,
    v3_f32 position,
    f32 size,
    uint32 hash,
    f32 turns,
    f32 alpha
) NO_EXCEPT
{
    Particle* const particle = particle_spell_put(
        spell, position, size, alpha, particle_sprite_flags(PARTICLE_FLAG_SPRITE, PARTICLE_SPRITE_CUBE)
    );
    if (particle) {
        particle->params[0] = (particle_random(hash, 40) + turns) * OMS_TWO_PI_F32;
        particle->params[2] = (particle_random(hash, 41) + 0.7f * turns) * OMS_TWO_PI_F32;
        particle->params[3] = (particle_random(hash, 42) + 0.5f * turns) * OMS_TWO_PI_F32;
    }
}

/**
 * Adds a shape in a plane
 *
 * @param ParticleSpell*    spell       Spell
 * @param v3_f32            position    Center relative to the emitter [world units]
 * @param v3_f32            normal      Normalized
 * @param v3_f32            forward     Direction of the +y axis of the shape, normalized + perpendicular to the normal
 * @param f32               size        Radius [world units]
 * @param f32               progress    0.0 - 1.0, only for the shapes from PARTICLE_SPRITE_SLASH on
 * @param f32               alpha       0.0 - 1.0
 * @param ParticleSprite    shape       Shape
 *
 * @return void
 */
inline
void particle_spell_plane(
    ParticleSpell* const spell, v3_f32 position, v3_f32 normal, v3_f32 forward,
    f32 size, f32 progress, f32 alpha, ParticleSprite shape
) NO_EXCEPT
{
    Particle* const particle = particle_spell_put(
        spell,
        position,
        size,
        alpha,
        particle_sprite_flags(PARTICLE_FLAG_PLANE, shape)
    );
    if (!particle) {
        return;
    }

    const v3_f32 n = quat_rotate_vec3(spell->rotation, normal);
    const v3_f32 f = quat_rotate_vec3(spell->rotation, forward);
    particle_plane_set(particle, n, 0.0f);

    // Same axes as in the shader (particle.vs), the plane is stored without the sign of y
    const f32 x = particle->params[2];
    const f32 z = particle->params[3];
    const f32 y = sqrtf(oms_max(1.0f - x * x - z * z, 0.0f));
    v3_f32 side = y > 0.9f ? v3_f32 { -y, x, 0.0f } : v3_f32 { z, 0.0f, -x };
    const f32 length = vec3_length(side);
    side = { side.x / length, side.y / length, side.z / length };
    const v3_f32 up = { y * side.z - z * side.y, z * side.x - x * side.z, x * side.y - y * side.x };

    const f32 rotation = atan2f(
        -(f.x * side.x + f.y * side.y + f.z * side.z),
        f.x * up.x + f.y * up.y + f.z * up.z
    );
    particle->params[0] = shape >= PARTICLE_SPRITE_SLASH ? particle_plane_pack(rotation, progress) : rotation;
}

/**
 * Adds a circle on the ground
 *
 * @param ParticleSpell*    spell       Spell
 * @param f32               height      [world units]
 * @param f32               size        Radius [world units]
 * @param f32               turn        Rounds
 * @param f32               progress    0.0 - 1.0
 * @param f32               alpha       0.0 - 1.0
 * @param ParticleSprite    shape       Shape
 *
 * @return void
 */
inline
void particle_spell_circle(
    ParticleSpell* const spell, f32 height, f32 size, f32 turn, f32 progress, f32 alpha, ParticleSprite shape
) NO_EXCEPT
{
    f32 sin_a;
    f32 cos_a;
    SINCOSF((turn - floorf(turn)) * OMS_TWO_PI_F32, sin_a, cos_a);
    particle_spell_plane(
        spell,
        { 0.0f, height, 0.0f },
        { 0.0f, 1.0f, 0.0f },
        { sin_a, 0.0f, cos_a },
        size,
        progress,
        alpha,
        shape
    );
}

/**
 * Adds a shape anywhere on the ground
 *
 * @param ParticleSpell*    spell       Spell
 * @param v3_f32            position    Relative to the emitter [world units], PARTICLE_SPELL_GROUND is added
 * @param f32               size        Radius [world units]
 * @param f32               angle       [rad]
 * @param f32               progress    0.0 - 1.0
 * @param f32               alpha       0.0 - 1.0
 * @param ParticleSprite    shape       Shape
 *
 * @return void
 */
inline
void particle_spell_ground(
    ParticleSpell* const spell, v3_f32 position, f32 size, f32 angle, f32 progress, f32 alpha, ParticleSprite shape
) NO_EXCEPT
{
    f32 sin_a;
    f32 cos_a;
    SINCOSF(angle, sin_a, cos_a);
    position.y += PARTICLE_SPELL_GROUND;
    particle_spell_plane(spell, position, { 0.0f, 1.0f, 0.0f }, { sin_a, 0.0f, cos_a }, size, progress, alpha, shape);
}

/**
 * Adds a light
 *
 * @param ParticleSpell*    spell       Spell
 * @param v3_f32            position    Relative to the emitter [world units]
 * @param f32               strength    Factor of the brightness
 *
 * @return void
 */
inline
void particle_spell_light(ParticleSpell* const spell, v3_f32 position, f32 strength) NO_EXCEPT
{
    const f32 intensity = spell->state->light_brightness * strength * spell->fade
        * oms_clamp(spell->size, 0.5f, PARTICLE_SPELL_LIGHT_SIZE_MAX);
    if (!spell->lights || spell->light_count >= PARTICLE_EMITTER_LIGHTS_MAX || intensity <= 0.01f) {
        return;
    }

    EmitterLight* const light = &spell->lights[spell->light_count++];
    particle_spell_world(spell, position, light->position);
    for (int32 i = 0; i < 3; ++i) {
        light->color[i] = 0.5f * (spell->colors[0][i] + spell->colors[1][i]) * intensity;
    }
    light->range = PARTICLE_EMITTER_LIGHT_RANGE * sqrtf(intensity);
    light->softness = 0.0f;
}

#endif
