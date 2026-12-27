/**
 * Spells, states of figures + magical places: kinds of the particle emitters that consist of different things
 *
 * Every kind is a function of the time that puts lights, flames, lines, spikes, cubes, ... together, nothing is simulated.
 * The kinds of PARTICLE_CAST_BITS happen again + again (ParticleEmitterState::burst), life is the duration of the whole
 * effect. All other ones exist all the time, life is the life time of their loose particles.
 *
 * Everything is relative to the emitter: +y = up, +z = direction in which it looks. An emitter that moves
 * (ParticleEmitter::track) takes its parts along, loose particles stay where they started.
 *
 * Included by ParticleEmitter.h, it needs the emitter + its helpers.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SPELL_H
#define COMS_PARTICLE_SPELL_H

#include "../stdlib/Stdlib.h"
#include "../light/EmitterLight.h"
#include "../math/matrix/Quaternion.h"
#include "../utils/RandomUtils.h"
#include "Particle.h"
#include "ParticleEmitterState.h"
#include "ParticleTrack.h"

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

struct ParticleSpell {
    const ParticleEmitter* emitter;
    const ParticleEmitterState* state;
    quaternion rotation;
    f32 fade;
    const f32* camera;

    // [world units]
    f32 radius;

    // Factor of the projectiles or the beam of a skill (particle_skill_scale), otherwise 1
    f32 size;

    // [s]
    f64 time;

    // Linear colors of the settings
    f32 colors[2][3];

    // Color + flags of the next particles
    f32 pen[3];
    uint32 pen_flags;

    // World offset of a loose particle: way of the emitter since its start
    f32 lag[3];

    Particle* out;
    int32 count;
    int32 max;

    // NULL = only the particles are needed, otherwise only the lights
    EmitterLight* lights;
    int32 light_count;
};

// One loose particle or one cast
struct ParticleSpellPart {
    // [s]
    f32 age;

    // Part of the life 0.0 - 1.0
    f32 t;
    uint32 hash;
};

// Blocks

FORCE_INLINE
f32 particle_spell_random(uint32 hash, uint32 index, f32 min, f32 max) NO_EXCEPT
{
    return min + (max - min) * particle_random(hash, index);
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
    spell->pen_flags = spell->state->glow ? (uint32) PARTICLE_FLAG_ADDITIVE : (uint32) PARTICLE_FLAG_LIT;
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
void particle_spell_affinity_tint(const ParticleSpell* const __restrict spell, uint32 color, f32* const __restrict linear) NO_EXCEPT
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
Particle* particle_spell_put(ParticleSpell* const spell, v3_f32 position, f32 size, f32 alpha, uint32 flags = 0) NO_EXCEPT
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
    Particle* const particle = particle_spell_put(spell, position, size, alpha, PARTICLE_FLAG_STREAK | PARTICLE_FLAG_FLAME);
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
    Particle* const particle = particle_spell_put(spell, position, size, alpha, particle_sprite_flags(PARTICLE_FLAG_SPRITE, shape));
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
void particle_spell_cube(ParticleSpell* const spell, v3_f32 position, f32 size, uint32 hash, f32 turns, f32 alpha) NO_EXCEPT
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
    Particle* const particle = particle_spell_put(spell, position, size, alpha, particle_sprite_flags(PARTICLE_FLAG_PLANE, shape));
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
    const f32 length = sqrtf(side.x * side.x + side.y * side.y + side.z * side.z);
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
    particle_spell_plane(spell, { 0.0f, height, 0.0f }, { 0.0f, 1.0f, 0.0f }, { sin_a, 0.0f, cos_a }, size, progress, alpha, shape);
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
    const f32 intensity = spell->state->light_brightness * strength * spell->fade * oms_clamp(spell->size, 0.5f, PARTICLE_SPELL_LIGHT_SIZE_MAX);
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

/**
 * Next loose particle of an endless stream, it stays where it started
 *
 * @param ParticleSpell*        spell   Spell
 * @param uint32                stream  Number of the stream, every one has other random numbers
 * @param f32                   rate    Particles per second
 * @param f32                   life    Life time [s]
 * @param int32                 index   0 = newest particle
 * @param ParticleSpellPart*    part    Output
 *
 * @return bool false = no more living particles
 */
inline
bool particle_spell_stream(
    ParticleSpell* const __restrict spell, uint32 stream, f32 rate, f32 life, int32 index, ParticleSpellPart* const __restrict part
) NO_EXCEPT
{
    // Too many particles: fewer per second, otherwise the old ones would be missing
    rate = oms_min(rate, (f32) (PARTICLE_SPELL_PARTS_MAX - 1) / life);

    const int64 number = (int64) floor(spell->time * (f64) rate) - index;
    if (index >= PARTICLE_SPELL_PARTS_MAX || (spell->emitter->is_once && number < 0)) {
        return false;
    }

    part->age = (f32) (spell->time - (f64) number / (f64) rate);
    if (part->age >= life) {
        return false;
    }

    part->t = part->age / life;
    part->hash = rand_hash(spell->emitter->seed ^ rand_hash((uint32) number + stream * 0x68E31DA4U));
    particle_spell_leave(spell, part->age);

    return true;
}

/**
 * Current cast of PARTICLE_CAST_BITS
 *
 * @param const ParticleSpell*  spell   Spell
 * @param ParticleSpellPart*    cast    Output, the hash is different for every cast
 *
 * @return bool false = pause until the next one
 */
inline
bool particle_spell_cast(const ParticleSpell* const __restrict spell, ParticleSpellPart* const __restrict cast) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f64 interval = (f64) oms_max(state->burst, state->life);
    const f64 number = spell->emitter->is_once ? 0.0 : floor(spell->time / interval);

    cast->age = (f32) (spell->time - number * interval);
    cast->t = cast->age / state->life;
    cast->hash = rand_hash(spell->emitter->seed ^ rand_hash((uint32) (int64) number + 0x3C6EF372U));

    return cast->t >= 0.0f && cast->t < 1.0f;
}

FORCE_INLINE
int32 particle_spell_amount(const ParticleSpell* const spell, f32 factor = 1.0f) NO_EXCEPT
{
    return oms_clamp((int32) (spell->state->rate * factor + 0.5f), 1, PARTICLE_SPELL_PARTS_MAX);
}

FORCE_INLINE
uint32 particle_spell_hash(uint32 hash, int32 index) NO_EXCEPT
{
    return rand_hash(hash + (uint32) index * 0x9E3779B9U);
}

// 0 -> 1 between two times
FORCE_INLINE
f32 particle_spell_ramp(f32 t, f32 from, f32 to) NO_EXCEPT
{
    return oms_clamp((t - from) / (to - from), 0.0f, 1.0f);
}

// Slows down until it reaches 1
FORCE_INLINE
f32 particle_spell_ease(f32 t) NO_EXCEPT
{
    return 1.0f - (1.0f - t) * (1.0f - t);
}

// Visible in the middle, fades in + out
FORCE_INLINE
f32 particle_spell_bell(f32 t, f32 fade_in, f32 fade_out) NO_EXCEPT
{
    return particle_spell_ramp(t, 0.0f, fade_in) * (1.0f - particle_spell_ramp(t, 1.0f - fade_out, 1.0f));
}

FORCE_INLINE
v3_f32 particle_spell_at_angle(f32 angle, f32 radius, f32 height) NO_EXCEPT
{
    f32 sin_a;
    f32 cos_a;
    SINCOSF(angle, sin_a, cos_a);

    return { sin_a * radius, height, cos_a * radius };
}

// Random position in the circle of the area
inline
v3_f32 particle_spell_in_area(const ParticleSpell* const spell, uint32 hash, f32 height = 0.0f) NO_EXCEPT
{
    return particle_spell_at_angle(particle_random(hash, 4) * OMS_TWO_PI_F32, spell->radius * sqrtf(particle_random(hash, 3)), height);
}

/**
 * Position of something that is thrown, it bounces once + then lies on the ground
 *
 * @param v3_f32    from        Start [world units]
 * @param v3_f32    velocity    [world units/s]
 * @param f32       gravity     [world units/s^2]
 * @param f32       age         [s]
 * @param f32*      flight      Output: time in the air until now [s]
 *
 * @return v3_f32
 */
inline
v3_f32 particle_spell_throw(v3_f32 from, v3_f32 velocity, f32 gravity, f32 age, f32* const flight) NO_EXCEPT
{
    gravity = oms_max(gravity, PARTICLE_EMITTER_GRAVITY_MIN);
    const f32 landing = particle_flight_time(velocity.y, oms_max(from.y, 0.0f), gravity);
    const f32 first = oms_min(age, landing);
    v3_f32 position = {
        from.x + velocity.x * first,
        oms_max(from.y + velocity.y * first - 0.5f * gravity * first * first, 0.0f),
        from.z + velocity.z * first
    };
    *flight = first;
    if (age <= landing) {
        return position;
    }

    const f32 up = PARTICLE_SPELL_BOUNCE * oms_max(gravity * landing - velocity.y, 0.0f);
    const f32 second = oms_min(age - landing, 2.0f * up / gravity);
    position.x += PARTICLE_SPELL_BOUNCE * velocity.x * second;
    position.y = oms_max(up * second - 0.5f * gravity * second * second, 0.0f);
    position.z += PARTICLE_SPELL_BOUNCE * velocity.z * second;
    *flight += second;

    return position;
}

/**
 * Adds a curved rope, root, trail, ...
 *
 * @param ParticleSpell*    spell   Spell
 * @param const v3_f32*     points  Relative to the emitter [world units]
 * @param int32             count   Number of points
 * @param f32               from    Width at the first point [world units]
 * @param f32               to      Width at the last point [world units]
 * @param f32               alpha   0.0 - 1.0
 * @param ParticleSprite    shape   PARTICLE_SPRITE_ROPE, _CHAIN or _BEAM
 *
 * @return void
 */
inline
void particle_spell_rope(
    ParticleSpell* const __restrict spell, const v3_f32* const __restrict points, int32 count, f32 from, f32 to, f32 alpha,
    ParticleSprite shape = PARTICLE_SPRITE_ROPE
) NO_EXCEPT
{
    for (int32 i = 1; i < count; ++i) {
        const f32 t = (f32) i / (f32) (count - 1);

        // The parts overlap a bit, otherwise there are gaps in the curves
        const v3_f32 a = points[i - 1];
        const v3_f32 b = points[i];
        const f32 more = shape == PARTICLE_SPRITE_CHAIN ? 0.0f : (shape == PARTICLE_SPRITE_BEAM ? 0.2f : 0.12f);
        particle_spell_segment(
            spell, { a.x - more * (b.x - a.x), a.y - more * (b.y - a.y), a.z - more * (b.z - a.z) },
            { b.x + more * (b.x - a.x), b.y + more * (b.y - a.y), b.z + more * (b.z - a.z) },
            from + (to - from) * t, alpha, shape
        );
    }
}

// Max. parts of a bolt
#define PARTICLE_SPELL_BOLT_PARTS 9

// Changes of a bolt per second
#define PARTICLE_SPELL_BOLT_RATE 18.0

/**
 * Adds a bolt of lightning, it changes several times per second
 *
 * @param ParticleSpell*    spell   Spell, uses the colors of the settings
 * @param v3_f32            from    Relative to the emitter [world units]
 * @param v3_f32            to      Relative to the emitter [world units]
 * @param uint32            hash    Seed
 * @param f32               size    Width [world units]
 * @param f32               alpha   0.0 - 1.0
 *
 * @return void
 */
inline
void particle_spell_bolt(ParticleSpell* const spell, v3_f32 from, v3_f32 to, uint32 hash, f32 size, f32 alpha) NO_EXCEPT
{
    if (alpha <= 0.0f) {
        return;
    }

    const v3_f32 way = { to.x - from.x, to.y - from.y, to.z - from.z };
    const f32 offset = 0.13f * sqrtf(way.x * way.x + way.y * way.y + way.z * way.z);
    const uint32 frame = rand_hash(hash + (uint32) (int64) floor(spell->time * PARTICLE_SPELL_BOLT_RATE));
    v3_f32 points[PARTICLE_SPELL_BOLT_PARTS + 1];
    for (int32 i = 0; i <= PARTICLE_SPELL_BOLT_PARTS; ++i) {
        const f32 t = (f32) i / (f32) PARTICLE_SPELL_BOLT_PARTS;
        const uint32 h = particle_spell_hash(frame, i);

        // Both ends are fixed
        const f32 side = i == 0 || i == PARTICLE_SPELL_BOLT_PARTS ? 0.0f : offset;
        points[i] = {
            from.x + way.x * t + particle_spell_random(h, 1, -side, side),
            oms_max(from.y + way.y * t + particle_spell_random(h, 2, -side, side), 0.0f),
            from.z + way.z * t + particle_spell_random(h, 3, -side, side)
        };
    }

    particle_spell_pen(spell, 1.0f);
    particle_spell_rope(spell, points, PARTICLE_SPELL_BOLT_PARTS + 1, 2.6f * size, 1.6f * size, 0.45f * alpha, PARTICLE_SPRITE_BEAM);
    particle_spell_pen(spell, 0.0f, 1.4f);
    particle_spell_rope(spell, points, PARTICLE_SPELL_BOLT_PARTS + 1, size, 0.5f * size, alpha, PARTICLE_SPRITE_BEAM);
}

/**
 * Random point in the body of a figure
 *
 * @param uint32    hash    Seed of the point
 * @param f32       height  Height of the figure [world units]
 *
 * @return v3_f32
 */
inline
v3_f32 particle_spell_body(uint32 hash, f32 height) NO_EXCEPT
{
    // Head, body, legs: part of the points, bottom, height, half width, half depth
    static const f32 PARTS[3][5] = {
        {0.18f, 1.35f, 0.40f, 0.19f, 0.19f},
        {0.62f, 0.72f, 0.63f, 0.36f, 0.14f},
        {1.00f, 0.00f, 0.72f, 0.20f, 0.12f},
    };
    const f32 pick = particle_random(hash, 20);
    const f32* const part = PARTS[pick < PARTS[0][0] ? 0 : (pick < PARTS[1][0] ? 1 : 2)];
    const f32 scale = height / PARTICLE_SPELL_FIGURE_HEIGHT;

    return {
        particle_spell_random(hash, 21, -part[3], part[3]) * scale,
        (part[1] + part[2] * particle_random(hash, 22)) * scale,
        particle_spell_random(hash, 23, -part[4], part[4]) * scale
    };
}

/**
 * Sparks that fly away from a point
 *
 * @param ParticleSpell*    spell   Spell, uses the colors of the settings
 * @param v3_f32            from    Start [world units]
 * @param uint32            hash    Seed
 * @param int32             count   Number of sparks
 * @param f32               speed   [world units/s]
 * @param f32               age     Time since their start [s]
 * @param f32               life    [s]
 *
 * @return void
 */
inline
void particle_spell_sparks(ParticleSpell* const spell, v3_f32 from, uint32 hash, int32 count, f32 speed, f32 age, f32 life) NO_EXCEPT
{
    life = oms_min(life, PARTICLE_SPELL_SPARK_LIFE_MAX);
    if (age < 0.0f || age >= life) {
        return;
    }

    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 100);
        const f32 own = life * particle_spell_random(h, 2, 0.5f, 1.0f);
        if (age >= own) {
            continue;
        }

        const v3_f32 direction = particle_random_direction(h, -0.3f);
        const f32 v = speed * particle_spell_random(h, 1, 0.4f, 1.0f);
        const f32 fall = 0.5f * spell->state->gravity * age;
        const v3_f32 velocity = { direction.x * v, direction.y * v - 2.0f * fall, direction.z * v };
        const f32 half = 0.5f * spell->state->streak;
        particle_spell_pen(spell, age / own, 1.4f);
        particle_spell_line(
            spell,
            { from.x + direction.x * v * age, oms_max(from.y + (direction.y * v - fall) * age, 0.02f), from.z + direction.z * v * age },
            { velocity.x * half, velocity.y * half, velocity.z * half },
            0.025f, 1.0f - age / own, PARTICLE_FLAG_FLAME
        );
    }
}

/**
 * Clouds that spread over the ground
 *
 * @param ParticleSpell*    spell   Spell
 * @param uint32            color   sRGB 0xRRGGBB
 * @param uint32            hash    Seed
 * @param int32             count   Number of clouds
 * @param f32               radius  Distance at the end [world units]
 * @param f32               size    Radius of a cloud [world units]
 * @param f32               t       Part of the duration 0.0 - 1.0
 * @param f32               alpha   0.0 - 1.0
 *
 * @return void
 */
inline
void particle_spell_dust(
    ParticleSpell* const spell, uint32 color, uint32 hash, int32 count, f32 radius, f32 size, f32 t, f32 alpha
) NO_EXCEPT
{
    if (t <= 0.0f || t >= 1.0f) {
        return;
    }

    particle_spell_pen_lit(spell, color);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 300);
        const f32 angle = ((f32) i + particle_random(h, 6)) / (f32) count * OMS_TWO_PI_F32;
        const f32 own = size * particle_spell_random(h, 1, 0.6f, 1.2f) * (0.5f + 0.8f * t);
        particle_spell_put(
            spell, particle_spell_at_angle(angle, radius * particle_spell_ease(t) * particle_spell_random(h, 2, 0.75f, 1.0f), 0.7f * own + 0.3f * t),
            own, alpha * (1.0f - t) * oms_min(t * 12.0f, 1.0f)
        );
    }
}

/**
 * Pieces that are thrown away + lie on the ground
 *
 * @param ParticleSpell*    spell   Spell
 * @param uint32            color   sRGB 0xRRGGBB
 * @param v3_f32            from    Start [world units]
 * @param uint32            hash    Seed
 * @param int32             count   Number of pieces
 * @param f32               speed   [world units/s]
 * @param f32               size    [world units]
 * @param f32               age     Time since their start [s]
 * @param f32               life    [s]
 *
 * @return void
 */
inline
void particle_spell_pieces(
    ParticleSpell* const spell, uint32 color, v3_f32 from, uint32 hash, int32 count, f32 speed, f32 size, f32 age, f32 life
) NO_EXCEPT
{
    if (age < 0.0f || age >= life) {
        return;
    }

    particle_spell_pen_lit(spell, color);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 500);
        const v3_f32 direction = particle_random_direction(h, 0.35f);
        const f32 v = speed * particle_spell_random(h, 1, 0.4f, 1.0f);
        const f32 own = size * particle_spell_random(h, 2, 0.5f, 1.2f);
        f32 flight;
        v3_f32 position = particle_spell_throw(
            from, { direction.x * v, direction.y * v, direction.z * v }, spell->state->gravity, age, &flight
        );
        position.y += own;
        particle_spell_cube(
            spell, position, own, h, flight * particle_spell_random(h, 5, 0.5f, 2.0f),
            1.0f - particle_spell_ramp(age / life, 0.75f, 1.0f)
        );
    }
}

/**
 * Fire + smoke of an impact
 *
 * @param ParticleSpell*    spell   Spell
 * @param v3_f32            from    Center [world units]
 * @param uint32            hash    Seed
 * @param int32             count   Number of flames
 * @param f32               size    Radius of a flame [world units]
 * @param f32               radius  Radius of the fire [world units]
 * @param f32               age     Time since the impact [s]
 * @param f32               life    Duration of the smoke [s]
 *
 * @return void
 */
inline
void particle_spell_blast(
    ParticleSpell* const spell, v3_f32 from, uint32 hash, int32 count, f32 size, f32 radius, f32 age, f32 life
) NO_EXCEPT
{
    if (age < 0.0f || age >= life) {
        return;
    }

    const f32 fire = 0.4f * life;
    const f32 way = 1.0f - expf(-age / 0.12f);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(hash, i + 700);
        const v3_f32 direction = particle_random_direction(h, 0.0f);
        const f32 distance = radius * way * particle_spell_random(h, 1, 0.3f, 1.0f);
        const v3_f32 position = {
            from.x + direction.x * distance,
            from.y + direction.y * distance + size * 0.5f + 0.7f * age * particle_random(h, 5),
            from.z + direction.z * distance
        };
        const f32 own = size * particle_spell_random(h, 2, 0.6f, 1.2f) * (0.6f + 0.7f * way);
        const bool is_smoke = (i & 1) != 0;
        if (is_smoke) {
            const f32 t = age / life;
            particle_spell_pen_lit(spell, 0x4A4440, 1.2f);
            particle_spell_put(spell, position, own * (1.0f + t), 0.55f * particle_spell_bell(t, 0.25f, 0.7f));
        } else if (age < fire) {
            particle_spell_pen(spell, age / fire);
            particle_spell_flame(spell, position, own, 1.0f - age / fire);
        }
    }

    if (age < 0.12f) {
        particle_spell_pen(spell, 0.0f, 2.0f);
        particle_spell_flame(spell, from, radius * 1.3f, 1.0f - age / 0.12f);
    }
}

// Kinds

inline
void particle_spell_slash(ParticleSpell* const spell) NO_EXCEPT
{
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    // The swings alternate: horizontal, from the left, from the right
    static const v3_f32 NORMALS[3] = { {0.0f, 0.956f, -0.292f}, {0.64f, 0.768f, 0.0f}, {-0.64f, 0.768f, 0.0f} };
    static const v3_f32 FORWARDS[3] = { {0.0f, 0.292f, 0.956f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f} };
    const int32 swing = (int32) (cast.hash % 3);
    const v3_f32 n = NORMALS[swing];
    const v3_f32 f = FORWARDS[swing];
    const v3_f32 side = { f.y * n.z - f.z * n.y, f.z * n.x - f.x * n.z, f.x * n.y - f.y * n.x };
    const v3_f32 center = { 0.0f, spell->state->height, 0.0f };

    const f32 alpha = 1.0f - particle_spell_ramp(cast.t, 0.6f, 1.0f);
    particle_spell_pen(spell, 0.7f);
    particle_spell_plane(spell, center, n, f, spell->radius, cast.t, alpha, PARTICLE_SPRITE_SLASH);
    particle_spell_pen(spell, 0.0f, 1.3f);
    particle_spell_plane(spell, { center.x, center.y + 0.01f, center.z }, n, f, 0.96f * spell->radius, cast.t, 0.7f * alpha, PARTICLE_SPRITE_SLASH);

    // Sparks start when the tip passes, same angles as in the shader (sprite_pattern)
    const int32 count = particle_spell_amount(spell);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i);
        const f32 place = particle_random(h, 6);
        const f32 age = cast.age - place * spell->state->life / 1.6f;
        const f32 life = 0.5f * spell->state->life * particle_spell_random(h, 2, 0.5f, 1.0f);
        if (age < 0.0f || age >= life) {
            continue;
        }

        f32 sin_a;
        f32 cos_a;
        SINCOSF(-2.0f + 4.0f * place, sin_a, cos_a);
        const f32 r = spell->radius * particle_spell_random(h, 1, 0.8f, 1.0f);

        // Along the movement of the tip
        const f32 way = 2.5f * age;
        const f32 along = cos_a * way;
        const f32 back = -sin_a * way;
        particle_spell_pen(spell, age / life);
        particle_spell_line(
            spell,
            {
                center.x + f.x * (cos_a * r + back) + side.x * (sin_a * r + along),
                center.y + f.y * (cos_a * r + back) + side.y * (sin_a * r + along) - 2.0f * age * age,
                center.z + f.z * (cos_a * r + back) + side.z * (sin_a * r + along)
            },
            { (side.x * cos_a - f.x * sin_a) * 0.05f, (side.y * cos_a - f.y * sin_a) * 0.05f, (side.z * cos_a - f.z * sin_a) * 0.05f },
            spell->state->size_start, 1.0f - age / life, PARTICLE_FLAG_FLAME
        );
    }

    particle_spell_light(spell, { f.x * spell->radius * 0.6f, center.y, f.z * spell->radius * 0.6f }, alpha);
}

// Flight of a projectile
inline
v3_f32 particle_spell_projectile_at(const ParticleSpell* const spell, f32 way) NO_EXCEPT
{
    // An arrow flies in a flat arc
    const f32 t = way / oms_max(spell->state->height, 0.1f);
    const f32 arc = spell->state->variant == PARTICLE_PROJECTILE_ARROW ? 0.25f * spell->state->height * t * (1.0f - t) - 0.5f * t : 0.0f;

    return { 0.0f, 1.2f + arc, way };
}

// These projectiles don't glow
FORCE_INLINE
bool particle_spell_projectile_is_matter(int32 variant) NO_EXCEPT
{
    return variant == PARTICLE_PROJECTILE_ARROW || variant == PARTICLE_PROJECTILE_ROCK || variant == PARTICLE_PROJECTILE_BONE
        || variant == PARTICLE_PROJECTILE_WIND;
}

/**
 * Projectile in the air + what it leaves behind
 *
 * @param ParticleSpell*            spell   Spell (PARTICLE_PROJECTILE)
 * @param const ParticleSpellPart*  cast_   Current cast
 * @param f32                       flight  Time until it reaches the target [s]
 *
 * @return void
 */
inline
void particle_spell_projectile_flight(ParticleSpell* const spell, const ParticleSpellPart* const cast_, f32 flight) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const ParticleSpellPart cast = *cast_;
    const int32 variant = state->variant;
    const bool is_matter = particle_spell_projectile_is_matter(variant);
    const f32 size = state->size_start;

    if (cast.age < flight) {
        const f32 way = state->height * cast.age / flight;
        const v3_f32 head = particle_spell_projectile_at(spell, way);
        const v3_f32 before = particle_spell_projectile_at(spell, way - 0.35f);
        const v3_f32 tip = { head.x + 0.4f * (head.x - before.x), head.y + 0.4f * (head.y - before.y), head.z + 0.4f * (head.z - before.z) };
        switch (variant) {
            case PARTICLE_PROJECTILE_FIREBALL: {
                    particle_spell_pen(spell, 0.6f);
                    particle_spell_flame(spell, head, 1.5f * size, 0.8f);
                    particle_spell_pen(spell, 0.0f, 1.5f);
                    particle_spell_flame(spell, head, size, 1.0f);
                } break;
            case PARTICLE_PROJECTILE_ICE: {
                    particle_spell_pen(spell, 0.3f, 0.6f);
                    particle_spell_segment(spell, before, tip, 0.8f * size, 1.0f, PARTICLE_SPRITE_SPIKE);
                    particle_spell_pen(spell, 1.0f);
                    particle_spell_put(spell, head, 2.2f * size, 0.5f);
                } break;
            case PARTICLE_PROJECTILE_ARCANE: {
                    particle_spell_pen(spell, 1.0f, 1.3f);
                    particle_spell_glow(spell, head, 1.1f * size, 0.9f);
                    particle_spell_pen(spell, 0.0f, 1.5f);
                    particle_spell_sprite(spell, head, 1.9f * size, 6.0f * cast.age, 1.0f, PARTICLE_SPRITE_STAR);
                } break;
            case PARTICLE_PROJECTILE_ARROW: {
                    particle_spell_pen_lit(spell, 0xD8C8A0);
                    particle_spell_segment(spell, before, tip, 0.07f, 1.0f, PARTICLE_SPRITE_ARROW);
                } break;
            case PARTICLE_PROJECTILE_LIGHTNING: {
                    particle_spell_pen(spell, 1.0f, 1.2f);
                    particle_spell_glow(spell, head, 1.5f * size, 0.8f);
                    for (int32 i = 0; i < 4; ++i) {
                        const v3_f32 side = particle_random_direction(
                            particle_spell_hash(cast.hash, (int32) (cast.age * 18.0f) * 4 + i), -1.0f
                        );
                        particle_spell_bolt(
                            spell, head, { head.x + 0.5f * side.x, head.y + 0.5f * side.y, head.z + 0.5f * side.z }, cast.hash + (uint32) i, 0.018f, 1.0f
                        );
                    }
                } break;
            case PARTICLE_PROJECTILE_HOLY: {
                    particle_spell_pen(spell, 0.7f, 1.3f);
                    particle_spell_glow(spell, head, 1.3f * size, 0.8f);
                    particle_spell_sprite(spell, head, 3.0f * size, 0.0f, 1.0f, PARTICLE_SPRITE_STAR);
                    particle_spell_plane(
                        spell, head, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f }, 1.7f * size, 0.0f, 0.8f, PARTICLE_SPRITE_RING
                    );
                } break;
            case PARTICLE_PROJECTILE_SHADOW: {
                    particle_spell_pen(spell, 0.5f, 1.2f);
                    particle_spell_glow(spell, head, 1.9f * size, 0.8f);
                    particle_spell_pen_lit(spell, 0x0C0414, 0.5f);
                    particle_spell_put(spell, head, 0.9f * size, 1.0f, PARTICLE_FLAG_SOLID);
                } break;
            case PARTICLE_PROJECTILE_ROCK: {
                    particle_spell_pen_lit(spell, state->color_start);
                    particle_spell_cube(spell, head, 1.6f * size, cast.hash, 1.5f * cast.age, 1.0f);
                } break;
            case PARTICLE_PROJECTILE_BONE: {
                    particle_spell_pen_lit(spell, state->color_start);
                    particle_spell_segment(spell, { before.x, before.y, before.z - 0.5f }, tip, 0.13f, 1.0f, PARTICLE_SPRITE_BONE);
                } break;
            case PARTICLE_PROJECTILE_WIND: {
                    // Upright crescent
                    particle_spell_pen(spell, 0.4f);
                    particle_spell_plane(spell, { head.x, head.y, head.z - 0.6f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, 0.8f, 0.55f, 1.0f, PARTICLE_SPRITE_SLASH);
                    particle_spell_plane(spell, { head.x, head.y, head.z - 0.8f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, 0.6f, 0.55f, 0.5f, PARTICLE_SPRITE_SLASH);
                } break;
            default: {
                    particle_spell_pen(spell, 1.0f, 0.8f);
                    particle_spell_put(spell, head, size, 1.0f, PARTICLE_FLAG_SOLID | PARTICLE_FLAG_FLAME);
                    particle_spell_pen(spell, 0.0f, 1.2f);
                    particle_spell_glow(spell, head, 0.7f * size, 1.0f);
                } break;
        }
        particle_spell_light(spell, head, is_matter ? 0.0f : 1.0f);
    }

    // Two ribbons around the way of an arcane bolt, all others leave a straight line
    const bool is_arcane = variant == PARTICLE_PROJECTILE_ARCANE;
    const f32 trail = is_arcane ? 0.35f : 0.22f;
    CONSTEXPR int32 PARTS = 32;
    for (int32 ribbon = 0; ribbon < (is_arcane ? 2 : 1); ++ribbon) {
        v3_f32 previous = {};
        for (int32 i = 0; i <= PARTS; ++i) {
            const f32 age = trail * (f32) i / (f32) PARTS;
            const f32 start = cast.age - age;
            if (start < 0.0f) {
                break;
            }

            v3_f32 point = particle_spell_projectile_at(spell, state->height * oms_min(start / flight, 1.0f));
            if (is_arcane) {
                f32 sin_a;
                f32 cos_a;
                SINCOSF(start * 22.0f + (f32) ribbon * OMS_PI_F32, sin_a, cos_a);
                point.x += 0.16f * cos_a;
                point.y += 0.16f * sin_a;
            }
            if (i > 0 && start < flight) {
                const f32 t = (f32) i / (f32) PARTS;
                particle_spell_pen(spell, t);
                particle_spell_segment(
                    spell, previous, point,
                    (is_matter ? 0.025f : 0.5f * size) * (1.0f - 0.8f * t),
                    (is_matter ? 0.35f : 0.7f) * (1.0f - t)
                );
            }
            previous = point;
        }
    }

    // Loose particles along the way
    const int32 count = is_matter ? 0 : particle_spell_amount(spell);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i);
        const f32 start = flight * ((f32) i + particle_random(h, 14)) / (f32) count;
        const f32 age = cast.age - start;
        const f32 life = 0.55f * particle_spell_random(h, 2, 0.5f, 1.0f);
        if (age < 0.0f || age >= life) {
            continue;
        }

        const f32 t = age / life;
        const v3_f32 direction = particle_random_direction(h, -1.0f);
        const v3_f32 from = particle_spell_projectile_at(spell, state->height * start / flight);
        const bool is_liquid = variant == PARTICLE_PROJECTILE_POISON || variant == PARTICLE_PROJECTILE_WATER || variant == PARTICLE_PROJECTILE_BLOOD;
        const f32 fall = is_liquid ? -3.0f * age * age : 0.5f * age * (variant == PARTICLE_PROJECTILE_FIREBALL ? 1.0f : 0.0f);
        const v3_f32 position = {
            from.x + direction.x * (0.3f * size + 0.35f * age),
            from.y + direction.y * (0.3f * size + 0.35f * age) + fall,
            from.z + direction.z * 0.3f * size
        };
        const f32 own = size + (state->size_end - size) * t;
        particle_spell_pen(spell, t);
        if (variant == PARTICLE_PROJECTILE_FIREBALL) {
            particle_spell_flame(spell, position, own * 0.8f, 0.8f * (1.0f - t));
        } else if (is_liquid) {
            particle_spell_put(spell, position, 0.35f * own, 1.0f - t, PARTICLE_FLAG_SOLID | PARTICLE_FLAG_FLAME);
        } else {
            particle_spell_sprite(spell, position, 0.45f * own, 3.0f * age, 1.0f - t, PARTICLE_SPRITE_STAR);
        }
    }

}

/**
 * Impact of a projectile
 *
 * @param ParticleSpell*    spell   Spell (PARTICLE_PROJECTILE)
 * @param v3_f32            target  Relative to the emitter [world units]
 * @param v3_f32            way     Last part of the flight, an arrow sticks in the target in this direction [world units]
 * @param uint32            hash    Seed
 * @param f32               age     Time since the impact [s]
 * @param f32               left    Duration [s]
 *
 * @return void
 */
inline
void particle_spell_projectile_impact(ParticleSpell* const spell, v3_f32 target, v3_f32 way, uint32 hash, f32 age, f32 left) NO_EXCEPT
{
    if (age < 0.0f || age >= left) {
        return;
    }

    const ParticleEmitterState* const state = spell->state;
    const int32 variant = state->variant;
    const bool is_matter = particle_spell_projectile_is_matter(variant);
    const f32 size = state->size_start;
    const f32 flash = 1.0f - particle_spell_ramp(age, 0.0f, 0.18f);
    switch (variant) {
        case PARTICLE_PROJECTILE_FIREBALL: {
                particle_spell_blast(spell, target, hash, 26, 2.0f * size, 4.0f * size, age, left);
                particle_spell_sparks(spell, target, hash, 18, 4.5f, age, 0.7f);
            } break;
        case PARTICLE_PROJECTILE_ICE: {
                particle_spell_pieces(spell, 0xBFE4FF, target, hash, 16, 3.0f, 0.045f, age, left);
                particle_spell_pen_lit(spell, 0xE4F4FF);
                for (int32 i = 0; i < 8 && age < 0.7f; ++i) {
                    const v3_f32 direction = particle_random_direction(particle_spell_hash(hash, i), -1.0f);
                    const f32 distance = 0.6f * particle_spell_ease(age / 0.7f);
                    particle_spell_put(
                        spell, { target.x + direction.x * distance, target.y + direction.y * distance, target.z + direction.z * distance },
                        0.3f, 0.35f * (1.0f - age / 0.7f)
                    );
                }
                particle_spell_pen(spell, 0.0f, 1.5f);
                particle_spell_sprite(spell, target, 0.8f, 0.4f, flash, PARTICLE_SPRITE_STAR);
            } break;
        case PARTICLE_PROJECTILE_LIGHTNING:
        case PARTICLE_PROJECTILE_HOLY:
        case PARTICLE_PROJECTILE_SHADOW:
        case PARTICLE_PROJECTILE_WIND:
        case PARTICLE_PROJECTILE_ARCANE: {
                const f32 ring = particle_spell_ramp(age, 0.0f, 0.45f);
                particle_spell_pen(spell, 1.0f, 1.3f);
                particle_spell_plane(
                    spell, target, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f },
                    0.1f + 0.9f * particle_spell_ease(ring), 0.0f, 1.0f - ring, PARTICLE_SPRITE_RING
                );
                particle_spell_pen(spell, 0.0f, 1.5f);
                particle_spell_sprite(spell, target, 1.1f, 0.0f, flash, PARTICLE_SPRITE_STAR);
                particle_spell_sparks(spell, target, hash, 24, 3.5f, age, 0.6f);
            } break;
        case PARTICLE_PROJECTILE_ARROW: {
                // Sticks in the target
                particle_spell_pen_lit(spell, 0xD8C8A0);
                particle_spell_segment(
                    spell, { target.x - way.x, target.y - way.y, target.z - way.z },
                    { target.x + 0.4f * way.x, target.y + 0.4f * way.y, target.z + 0.4f * way.z }, 0.07f,
                    1.0f - particle_spell_ramp(age / left, 0.6f, 1.0f), PARTICLE_SPRITE_ARROW
                );
                particle_spell_pieces(spell, 0xA08058, target, hash, 6, 1.6f, 0.02f, age, 0.8f);
            } break;
        case PARTICLE_PROJECTILE_ROCK:
        case PARTICLE_PROJECTILE_BONE: {
                particle_spell_pieces(spell, state->color_start, target, hash, 18, 3.0f, variant == PARTICLE_PROJECTILE_ROCK ? 0.08f : 0.04f, age, left);
                particle_spell_pen_lit(spell, state->color_end);
                for (int32 i = 0; i < 8 && age < 0.8f; ++i) {
                    const v3_f32 direction = particle_random_direction(particle_spell_hash(hash, i), -0.5f);
                    const f32 distance = 0.7f * particle_spell_ease(age / 0.8f);
                    particle_spell_put(
                        spell, { target.x + direction.x * distance, target.y + direction.y * distance, target.z + direction.z * distance },
                        0.3f, 0.4f * (1.0f - age / 0.8f)
                    );
                }
            } break;
        default: {
                particle_spell_pen_lit(spell, variant == PARTICLE_PROJECTILE_POISON ? 0x6CB830 : state->color_end);
                for (int32 i = 0; i < 12; ++i) {
                    const uint32 h = particle_spell_hash(hash, i);
                    const v3_f32 direction = particle_random_direction(h, -1.0f);
                    const f32 distance = 0.8f * (1.0f - expf(-age / 0.3f)) * particle_spell_random(h, 1, 0.5f, 1.0f);
                    particle_spell_put(
                        spell, { target.x + direction.x * distance, target.y + direction.y * distance + 0.15f * age, target.z + direction.z * distance },
                        0.28f + 0.2f * age, 0.45f * (1.0f - age / left)
                    );
                }
                particle_spell_pen(spell, 1.0f);
                for (int32 i = 0; i < 14; ++i) {
                    const uint32 h = particle_spell_hash(hash, i + 40);
                    const v3_f32 direction = particle_random_direction(h, 0.0f);
                    f32 in_air;
                    const v3_f32 position = particle_spell_throw(
                        target, { direction.x * 2.0f, direction.y * 2.0f, direction.z * 2.0f }, state->gravity, age, &in_air
                    );
                    particle_spell_put(spell, position, 0.03f, 1.0f - age / left, PARTICLE_FLAG_SOLID | PARTICLE_FLAG_FLAME);
                }
            } break;
    }
    particle_spell_light(spell, target, is_matter ? 0.0f : 1.5f * (1.0f - particle_spell_ramp(age, 0.0f, 0.5f)));
}

inline
void particle_spell_projectile(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    const f32 flight = oms_min(state->height / oms_max(state->speed, 0.1f), PARTICLE_PROJECTILE_FLIGHT_MAX);
    const v3_f32 target = particle_spell_projectile_at(spell, state->height);
    const v3_f32 before = particle_spell_projectile_at(spell, state->height - 0.35f);
    particle_spell_projectile_flight(spell, &cast, flight);
    particle_spell_projectile_impact(
        spell, target, { target.x - before.x, target.y - before.y, target.z - before.z }, cast.hash, cast.age - flight, state->life - flight
    );
}

inline
void particle_spell_beam(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 length = state->height;
    const f32 size = state->size_start;
    const int32 variant = state->variant;
    CONSTEXPR int32 PARTS = 20;

    if (variant == PARTICLE_BEAM_LIGHTNING) {
        const v3_f32 from = { 0.0f, 1.2f, 0.0f };
        const v3_f32 to = { 0.0f, 1.2f, length };

        // The way of a bolt is as wide as a part of its length -> a long beam consists of several short ones
        const int32 parts = oms_clamp((int32) ceilf(length / 1.8f), 1, 12);
        const uint32 frame = (uint32) (int64) floor(spell->time * PARTICLE_SPELL_BOLT_RATE);

        // A thick beam of a skill consists of more bolts, single thick ones would look like planks
        const f32 thin = size / oms_max(spell->size, 1.0f);
        const int32 bolts = 3 + (int32) oms_clamp(2.0f * (spell->size - 1.0f), 0.0f, 9.0f);
        const f32 wide = bolts > 3 ? 0.3f : 0.18f;
        for (int32 i = 0; i < bolts; ++i) {
            v3_f32 start = from;
            for (int32 k = 1; k <= parts; ++k) {
                const uint32 h = particle_spell_hash(spell->emitter->seed + frame, i * 16 + k);
                const f32 side = k < parts ? wide : 0.0f;
                const v3_f32 end = {
                    particle_spell_random(h, 1, -side, side), from.y + particle_spell_random(h, 2, -side, side), length * (f32) k / (f32) parts
                };
                particle_spell_bolt(spell, start, end, h, (i ? 0.25f : 0.5f) * (i ? thin : size / sqrtf(oms_max(spell->size, 1.0f))), i ? 0.6f : 1.0f);
                start = end;
            }
        }
        for (int32 i = 0; i < 2; ++i) {
            particle_spell_pen(spell, 0.0f, 1.3f);
            particle_spell_sprite(spell, i ? to : from, 5.0f * size / sqrtf(oms_max(spell->size, 1.0f)), 5.0f * (f32) (spell->time - floor(spell->time)), 1.0f, PARTICLE_SPRITE_STAR);
            particle_spell_light(spell, i ? to : from, 0.8f + 0.2f * particle_wave(spell->time, 9.0f, 0.0f));
        }
        particle_spell_light(spell, { 0.0f, 1.2f, 0.5f * length }, 0.7f);

        return;
    }

    // Core + two ribbons around it, the drain is only one wavy ribbon
    const int32 ribbons = variant == PARTICLE_BEAM_DRAIN ? 2 : 3;
    for (int32 ribbon = 0; ribbon < ribbons; ++ribbon) {
        v3_f32 previous = {};
        for (int32 i = 0; i <= PARTS; ++i) {
            const f32 t = (f32) i / (f32) PARTS;

            // Both ends are fixed
            const f32 middle = oms_min(8.0f * t * (1.0f - t), 1.0f);
            const f32 offset = (f32) ribbon * 0.5f;
            const f32 wave = ribbon ? state->spread * 0.6f : state->turbulence * (variant == PARTICLE_BEAM_DRAIN ? 1.5f : 0.3f);
            const f32 turns = variant == PARTICLE_BEAM_DRAIN ? state->turns : -state->turns;
            const v3_f32 point = {
                wave * middle * particle_wave(spell->time, turns, 1.6f * t + offset),
                1.2f + wave * middle * particle_wave(spell->time, turns, 1.6f * t + offset + 0.25f),
                length * t
            };
            if (i > 0 && (ribbon || variant == PARTICLE_BEAM_DRAIN)) {
                const f32 pulse = 0.8f + 0.2f * particle_wave(spell->time, 3.0f * turns, 3.0f * t);
                particle_spell_pen(spell, ribbon ? 1.0f : 0.2f, ribbon ? 1.0f : 1.3f);
                particle_spell_segment(spell, previous, point, ribbon ? 0.35f * size : size * pulse, ribbon ? 0.7f : 0.95f);
            }
            previous = point;
        }
    }

    // A straight core is one line, overlapping parts would be visible
    if (variant != PARTICLE_BEAM_DRAIN) {
        particle_spell_pen(spell, 0.2f, 1.3f);
        particle_spell_segment(
            spell, { 0.0f, 1.2f, 0.0f }, { 0.0f, 1.2f, length }, size * (0.9f + 0.1f * particle_wave(spell->time, 3.0f * state->turns, 0.0f)), 0.95f
        );
    }

    // The drain flows back to the emitter
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, state->life, i, &part); ++i) {
        const f32 place = variant == PARTICLE_BEAM_DRAIN ? 1.0f - part.t : part.t;
        const v3_f32 position = particle_spell_at_angle(
            (particle_random(part.hash, 6) + part.t) * OMS_TWO_PI_F32, state->spread * particle_spell_random(part.hash, 7, 0.3f, 1.0f), 0.0f
        );
        const v3_f32 point = { position.x, 1.2f + position.z, length * place };
        particle_spell_leave(spell, 0.0f);
        particle_spell_pen(spell, part.t, 1.2f);
        if (variant == PARTICLE_BEAM_HEALING) {
            particle_spell_sprite(spell, point, 0.09f, 0.0f, particle_spell_bell(part.t, 0.1f, 0.2f), PARTICLE_SPRITE_PLUS);
        } else {
            particle_spell_glow(spell, point, state->size_end * (variant == PARTICLE_BEAM_DRAIN ? 2.0f : 1.0f), particle_spell_bell(part.t, 0.1f, 0.2f));
        }
    }

    // Both ends
    const f32 flicker = 0.85f + 0.15f * particle_wave(spell->time, 7.0f, 0.0f);
    particle_spell_pen(spell, 0.6f);
    particle_spell_glow(spell, { 0.0f, 1.2f, 0.0f }, 2.0f * size * flicker, 0.8f);
    particle_spell_glow(spell, { 0.0f, 1.2f, length }, 3.0f * size * flicker, 0.9f);
    if (variant == PARTICLE_BEAM_MAGIC) {
        const uint32 seed = spell->emitter->seed;
        for (int32 i = 0; particle_spell_stream(spell, 2, 24.0f, 0.4f, i, &part); ++i) {
            particle_spell_leave(spell, 0.0f);
            particle_spell_sparks(spell, { 0.0f, 1.2f, length }, part.hash ^ seed, 1, 3.0f, part.age, 0.4f);
        }
    }

    for (int32 i = 0; i < 3; ++i) {
        particle_spell_light(spell, { 0.0f, 1.2f, 0.5f * length * (f32) i }, i == 2 ? 1.0f : 0.5f);
    }
}

inline
void particle_spell_shield(ParticleSpell* const spell) NO_EXCEPT
{
    const v3_f32 center = { 0.0f, 0.75f * spell->radius, 0.0f };

    // Every hit comes from another direction, there is no hit until the first one
    ParticleSpellPart cast;
    const bool is_hit = particle_spell_cast(spell, &cast);
    const v3_f32 hit = particle_spell_at_angle(particle_random(cast.hash, 6) * OMS_TWO_PI_F32, 0.94f, 0.34f);

    particle_spell_pen(spell, 0.7f);
    Particle* const sphere = particle_spell_put(
        spell, center, spell->radius, 1.0f, particle_sprite_flags(PARTICLE_FLAG_SPRITE, PARTICLE_SPRITE_SHIELD)
    );
    if (sphere) {
        const v3_f32 direction = quat_rotate_vec3(spell->rotation, hit);
        sphere->params[0] = is_hit ? 0.999f * cast.t : 0.999f;
        sphere->params[2] = direction.x;
        sphere->params[3] = direction.z;
    }

    if (is_hit) {
        const v3_f32 point = {
            center.x + hit.x * spell->radius, center.y + hit.y * spell->radius, center.z + hit.z * spell->radius
        };
        particle_spell_pen(spell, 0.0f, 1.5f);
        particle_spell_sprite(spell, point, 0.45f, cast.t, 1.0f - particle_spell_ramp(cast.age, 0.0f, 0.2f), PARTICLE_SPRITE_STAR);
        particle_spell_sparks(spell, point, cast.hash, particle_spell_amount(spell), 2.5f, cast.age, 0.5f);
        particle_spell_light(spell, point, 1.0f - particle_spell_ramp(cast.age, 0.0f, 0.3f));
    }
    particle_spell_light(spell, center, 0.4f);
}

/**
 * Random place in the area of a ground warning
 *
 * @param const ParticleSpell*  spell   Spell (PARTICLE_WARNING)
 * @param uint32                hash    Seed
 *
 * @return v3_f32 Relative to the emitter [world units]
 */
inline
v3_f32 particle_spell_warning_place(const ParticleSpell* const spell, uint32 hash) NO_EXCEPT
{
    const int32 variant = spell->state->variant;
    if (variant == PARTICLE_WARNING_LINE) {
        return { particle_spell_random(hash, 4, -0.2f, 0.2f) * spell->radius, 0.0f, 2.0f * spell->radius * particle_random(hash, 3) };
    }

    return particle_spell_at_angle(
        variant == PARTICLE_WARNING_CONE ? particle_spell_random(hash, 4, -0.6f, 0.6f) : particle_random(hash, 4) * OMS_TWO_PI_F32,
        spell->radius * sqrtf(particle_random(hash, 3)), 0.0f
    );
}

inline
void particle_spell_warning(ParticleSpell* const spell) NO_EXCEPT
{
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    const int32 affinity = spell->state->affinity < PARTICLE_AFFINITY_COUNT ? spell->state->affinity : (int32) PARTICLE_AFFINITY_OWN;
    const int32 variant = spell->state->variant;
    const f32 radius = spell->radius;
    const f32 progress = particle_spell_ramp(cast.t, 0.0f, PARTICLE_SPELL_WARNING_FULL);
    const f32 hit = (cast.t - PARTICLE_SPELL_WARNING_FULL) / (1.0f - PARTICLE_SPELL_WARNING_FULL);
    const ParticleSprite shape = variant == PARTICLE_WARNING_CONE
        ? PARTICLE_SPRITE_WARNING_CONE
        : (variant == PARTICLE_WARNING_LINE ? PARTICLE_SPRITE_WARNING_LINE : PARTICLE_SPRITE_WARNING_CIRCLE);

    // The line starts at the emitter
    const v3_f32 center = { 0.0f, PARTICLE_SPELL_GROUND, variant == PARTICLE_WARNING_LINE ? radius : 0.0f };
    const f32 pulse = 0.85f + 0.15f * sinf(cast.age * (6.0f + 14.0f * progress));
    particle_spell_pen(spell, 1.0f - progress, hit > 0.0f ? 2.0f : 1.0f);
    spell->pen_flags += PARTICLE_FLAG_STYLE * (uint32) affinity;
    particle_spell_plane(
        spell, center, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, radius, progress,
        particle_spell_ramp(cast.t, 0.0f, 0.06f) * (hit > 0.0f ? 1.0f - hit : pulse), shape
    );

    // The hit of an element is in particle_spell_warning_affinity
    if (hit > 0.0f && !affinity) {
        const int32 count = particle_spell_amount(spell, 1.5f);
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast.hash, i);
            const v3_f32 place = particle_spell_warning_place(spell, h);
            const f32 way = spell->state->speed * particle_spell_random(h, 1, 0.3f, 1.0f) * hit * (1.0f - 0.5f * hit) * 0.5f;
            particle_spell_pen(spell, hit, 1.2f);
            particle_spell_flame(spell, { place.x, 0.1f + way, place.z }, spell->state->size_start * (1.3f - hit), 1.0f - hit);
        }
    }
    particle_spell_light(spell, { center.x, 0.5f, center.z }, hit > 0.0f ? 2.0f * (1.0f - hit) : 0.3f + 0.4f * progress);
}

inline
void particle_spell_shockwave(ParticleSpell* const spell) NO_EXCEPT
{
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    const f32 wave = particle_spell_ramp(cast.t, 0.0f, 0.5f);
    const f32 distance = spell->radius * particle_spell_ease(wave);
    particle_spell_pen(spell, 0.0f);
    particle_spell_circle(spell, PARTICLE_SPELL_GROUND, distance + 0.1f, 0.0f, 0.0f, 1.0f - wave, PARTICLE_SPRITE_RING);
    particle_spell_pen(spell, 0.0f, 1.4f);
    particle_spell_circle(spell, 2.0f * PARTICLE_SPELL_GROUND, 0.7f * distance + 0.1f, 0.0f, 0.0f, 0.5f * (1.0f - wave), PARTICLE_SPRITE_RING);
    particle_spell_circle(
        spell, 0.5f * PARTICLE_SPELL_GROUND, 0.5f * spell->radius, particle_random(cast.hash, 1), 1.0f,
        1.0f - cast.t, PARTICLE_SPRITE_CRACKS
    );

    particle_spell_dust(
        spell, spell->state->color_end, cast.hash, particle_spell_amount(spell), spell->radius, spell->state->size_end, cast.t, 0.55f
    );

    // The stones jump when the wave reaches them
    particle_spell_pen_lit(spell, 0x8A7C6C);
    const int32 count = particle_spell_amount(spell);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i);
        const f32 place = particle_spell_random(h, 3, 0.2f, 0.95f);

        // Inverse of the ease function
        const f32 age = cast.age - 0.5f * spell->state->life * (1.0f - sqrtf(1.0f - place));
        if (age < 0.0f) {
            continue;
        }

        const v3_f32 from = particle_spell_at_angle(particle_random(h, 4) * OMS_TWO_PI_F32, place * spell->radius, 0.0f);
        const f32 up = spell->state->speed * particle_spell_random(h, 1, 0.5f, 1.0f);
        f32 flight;
        v3_f32 position = particle_spell_throw(
            from, { 0.6f * from.x / place / spell->radius, up, 0.6f * from.z / place / spell->radius }, spell->state->gravity, age, &flight
        );
        const f32 size = spell->state->size_start * particle_spell_random(h, 2, 0.25f, 0.6f);
        position.y += size;
        particle_spell_cube(spell, position, size, h, 1.5f * flight, 1.0f - particle_spell_ramp(cast.t, 0.75f, 1.0f));
    }
    particle_spell_light(spell, { 0.0f, 0.6f, 0.0f }, 1.5f * (1.0f - wave));
}

inline
void particle_spell_spikes(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    const int32 variant = state->variant;
    const bool is_crystal = variant == PARTICLE_SPIKES_ICE || variant == PARTICLE_SPIKES_CRYSTAL;
    const bool is_glowing = is_crystal || variant == PARTICLE_SPIKES_LAVA;
    const f32 breaks = 0.72f;
    const int32 count = particle_spell_amount(spell);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i);

        // From the center to the border, evenly distributed
        const f32 place = sqrtf(((f32) i + 0.5f) / (f32) count);
        const v3_f32 base = particle_spell_at_angle((f32) i * 2.39996f + particle_random(h, 4), place * spell->radius, 0.0f);
        const f32 grow = particle_spell_ramp(cast.age, 0.35f * place, 0.35f * place + 0.12f);
        if (grow <= 0.0f) {
            continue;
        }

        const f32 length = state->height * particle_spell_random(h, 1, 0.55f, 1.0f) * (1.15f - 0.5f * place) * grow;
        const f32 lean = 0.55f * place;
        const v3_f32 tip = {
            base.x + (base.x / spell->radius * lean + particle_spell_random(h, 5, -0.15f, 0.15f)) * length,
            length,
            base.z + (base.z / spell->radius * lean + particle_spell_random(h, 6, -0.15f, 0.15f)) * length
        };
        const f32 age = cast.age - breaks * state->life;
        if (age < 0.0f || !is_crystal) {
            // Rocks + thorns go back into the ground
            const f32 sink = is_crystal ? 0.0f : particle_spell_ramp(cast.t, breaks, 0.95f);
            if (is_crystal) {
                // The ice also shines a bit in the shadow
                particle_spell_pen(spell, 0.35f + 0.4f * particle_random(h, 7), 0.45f);
                spell->pen_flags = 0;
            } else {
                particle_spell_pen(spell, particle_random(h, 7), 0.9f);
                spell->pen_flags = is_glowing ? 0 : (uint32) PARTICLE_FLAG_LIT;
            }
            const v3_f32 down = { (base.x - tip.x) * sink, -length * sink, (base.z - tip.z) * sink };
            particle_spell_segment(
                spell, { base.x + down.x, down.y - 0.05f, base.z + down.z }, { tip.x + down.x, tip.y + down.y, tip.z + down.z },
                state->size_start * particle_spell_random(h, 2, 0.7f, 1.1f) * (variant == PARTICLE_SPIKES_THORNS ? 0.6f : 1.0f),
                1.0f - particle_spell_ramp(sink, 0.8f, 1.0f), variant == PARTICLE_SPIKES_BONES ? PARTICLE_SPRITE_BONE : PARTICLE_SPRITE_SPIKE
            );
        } else {
            particle_spell_pieces(
                spell, variant == PARTICLE_SPIKES_ICE ? 0xBFE0FF : state->color_start, { 0.5f * (base.x + tip.x), 0.5f * length, 0.5f * (base.z + tip.z) }, h, 5,
                state->speed, state->size_end, age, (1.0f - breaks) * state->life
            );
        }
    }

    particle_spell_pen(spell, 0.6f);
    particle_spell_circle(
        spell, PARTICLE_SPELL_GROUND, 1.05f * spell->radius * particle_spell_ease(particle_spell_ramp(cast.age, 0.0f, 0.4f)),
        particle_random(cast.hash, 1), 1.0f,
        (is_glowing ? 0.8f : 0.0f) * (1.0f - particle_spell_ramp(cast.t, 0.8f, 1.0f)), PARTICLE_SPRITE_CRACKS
    );
    particle_spell_dust(
        spell, variant == PARTICLE_SPIKES_ICE ? 0xE8F6FF : 0x9A8468, cast.hash, 16, spell->radius, 0.45f,
        particle_spell_ramp(cast.age, 0.0f, 1.1f), 0.5f
    );
    particle_spell_light(
        spell, { 0.0f, 0.8f, 0.0f },
        is_glowing ? particle_spell_ramp(cast.age, 0.0f, 0.2f) * (1.0f - particle_spell_ramp(cast.t, 0.6f, 0.9f)) : 0.0f
    );
}

inline
void particle_spell_meteor(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    const f32 fall = 0.35f * state->life;
    const f32 size = state->size_start;

    // It comes from the side
    const v3_f32 start = particle_spell_at_angle(particle_random(cast.hash, 6) * OMS_TWO_PI_F32, 0.45f * state->height, state->height);
    if (cast.age < fall) {
        // Gets faster
        const f32 way = powf(cast.age / fall, 1.5f);
        const v3_f32 rock = { start.x * (1.0f - way), start.y * (1.0f - way) + 0.6f * size, start.z * (1.0f - way) };
        particle_spell_pen_lit(spell, 0x4A3830, 1.3f);
        particle_spell_cube(spell, rock, 0.75f * size, cast.hash, 1.2f * cast.age, 1.0f);
        particle_spell_cube(spell, { rock.x + 0.2f * size, rock.y + 0.25f * size, rock.z }, 0.5f * size, cast.hash + 1, 1.2f * cast.age, 1.0f);

        const int32 count = particle_spell_amount(spell);
        for (int32 i = 0; i < count; ++i) {
            const uint32 h = particle_spell_hash(cast.hash, i);
            const f32 back = (f32) i / (f32) count;
            const f32 behind = oms_max(way - 0.3f * back * back, 0.0f);
            const v3_f32 direction = particle_random_direction(h, -1.0f);
            const f32 offset = size * (0.45f + 0.3f * back);
            particle_spell_pen(spell, back, 1.1f);
            particle_spell_flame(
                spell,
                {
                    start.x * (1.0f - behind) + direction.x * offset,
                    start.y * (1.0f - behind) + 0.6f * size + direction.y * offset + 0.4f * back,
                    start.z * (1.0f - behind) + direction.z * offset
                },
                size * (0.7f - 0.45f * back), 0.9f * (1.0f - back) * oms_min(8.0f * cast.age, 1.0f)
            );
        }

        particle_spell_pen(spell, 1.0f);
        particle_spell_circle(spell, PARTICLE_SPELL_GROUND, spell->radius, 0.0f, cast.age / fall, 0.8f, PARTICLE_SPRITE_WARNING_CIRCLE);
        particle_spell_light(spell, rock, 1.0f);

        return;
    }

    const f32 age = cast.age - fall;
    const f32 left = state->life - fall;
    const f32 wave = particle_spell_ramp(age, 0.0f, 0.5f);
    particle_spell_blast(spell, { 0.0f, 0.2f, 0.0f }, cast.hash, particle_spell_amount(spell), state->size_end, spell->radius, age, left);
    particle_spell_sparks(spell, { 0.0f, 0.3f, 0.0f }, cast.hash, 36, 1.3f * state->speed, age, 1.1f);
    particle_spell_pieces(spell, 0x504038, { 0.0f, 0.2f, 0.0f }, cast.hash, 24, state->speed, 0.09f, age, left);
    particle_spell_pen(spell, 0.3f);
    particle_spell_circle(
        spell, 2.0f * PARTICLE_SPELL_GROUND, 0.1f + 1.8f * spell->radius * particle_spell_ease(wave), 0.0f, 0.0f, 1.0f - wave, PARTICLE_SPRITE_RING
    );

    // The ground glows for a while
    particle_spell_pen(spell, 0.7f);
    particle_spell_circle(
        spell, PARTICLE_SPELL_GROUND, spell->radius, particle_random(cast.hash, 1), 1.0f, 1.0f - age / left, PARTICLE_SPRITE_CRACKS
    );
    particle_spell_light(spell, { 0.0f, 0.8f, 0.0f }, 2.0f * (1.0f - particle_spell_ramp(age, 0.0f, 0.8f)) + 0.3f * (1.0f - age / left));
}

inline
void particle_spell_arrow_rain(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const bool is_ice = state->variant == PARTICLE_RAIN_ICICLES;
    const f32 speed = oms_max(state->speed, 0.5f);
    const f32 fall = state->height / speed;

    // All of them come from the same side
    static const v3_f32 DIRECTION = { 0.0f, -0.949f, 0.316f };
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, fall + state->life, i, &part); ++i) {
        particle_spell_leave(spell, 0.0f);
        const v3_f32 target = particle_spell_in_area(spell, part.hash);
        const f32 missing = oms_max(fall - part.age, 0.0f) * speed;
        const v3_f32 tip = { target.x, target.y - DIRECTION.y * missing - 0.08f, target.z - DIRECTION.z * missing };
        const v3_f32 end = { tip.x, tip.y - DIRECTION.y * 0.8f, tip.z - DIRECTION.z * 0.8f };
        const f32 rest = (part.age - fall) / state->life;
        const f32 alpha = (1.0f - particle_spell_ramp(rest, 0.6f, 1.0f)) * particle_spell_ramp(part.age, 0.0f, 0.1f);

        if (state->variant == PARTICLE_RAIN_FIRE || state->variant == PARTICLE_RAIN_STARS) {
            const bool is_fire = state->variant == PARTICLE_RAIN_FIRE;
            if (rest < 0.0f) {
                particle_spell_pen(spell, 0.7f);
                particle_spell_segment(spell, tip, { tip.x, tip.y - DIRECTION.y * 1.6f, tip.z - DIRECTION.z * 1.6f }, 0.13f, alpha, PARTICLE_SPRITE_PILLAR);
                particle_spell_pen(spell, 0.1f, 1.3f);
                if (is_fire) {
                    particle_spell_glow(spell, tip, 0.22f, alpha);
                } else {
                    particle_spell_sprite(spell, tip, 0.4f, 6.0f * part.age, alpha, PARTICLE_SPRITE_STAR);
                }
            } else {
                const f32 burn = particle_spell_ramp(part.age - fall, 0.0f, 0.6f);
                particle_spell_pen(spell, burn, 1.2f);
                particle_spell_ground(spell, target, 0.2f + 0.7f * particle_spell_ease(burn), 0.0f, 0.0f, 1.0f - burn, PARTICLE_SPRITE_RING);
                for (int32 k = 0; is_fire && k < 4; ++k) {
                    const uint32 h = particle_spell_hash(part.hash, k);
                    particle_spell_pen(spell, burn);
                    particle_spell_flame(
                        spell, { target.x + particle_spell_random(h, 1, -0.25f, 0.25f), 0.12f + 0.4f * burn, target.z + particle_spell_random(h, 2, -0.25f, 0.25f) },
                        0.22f * (1.2f - burn), 1.0f - burn
                    );
                }
                particle_spell_sparks(spell, { target.x, 0.05f, target.z }, part.hash, is_fire ? 3 : 6, 2.4f, part.age - fall, 0.5f);
            }
            continue;
        }

        if (is_ice) {
            particle_spell_pen(spell, 0.4f, 0.55f);
            spell->pen_flags = 0;
        } else {
            particle_spell_pen_lit(spell, 0xD8C8A0);
        }
        if (state->variant == PARTICLE_RAIN_SWORDS) {
            particle_spell_pen(spell, 0.3f, 0.5f);
            spell->pen_flags = 0;
            particle_spell_segment(spell, { end.x, end.y + 0.5f, end.z - 0.15f }, tip, 0.17f, alpha, PARTICLE_SPRITE_SWORD);
        } else {
            particle_spell_segment(spell, end, tip, is_ice ? 0.08f : 0.07f, alpha, is_ice ? PARTICLE_SPRITE_SPIKE : PARTICLE_SPRITE_ARROW);
        }

        if (rest < 0.0f) {
            particle_spell_pen(spell, 1.0f, 0.8f);
            particle_spell_segment(spell, end, { end.x, end.y + 1.2f, end.z - 0.4f }, 0.02f, 0.4f * alpha);
        } else {
            particle_spell_pieces(
                spell, is_ice ? 0xC8E8FF : 0x9A8468, { target.x, 0.02f, target.z }, part.hash, is_ice ? 5 : 3, 1.8f, 0.025f, part.age - fall, 0.7f
            );
        }
    }
    particle_spell_leave(spell, 0.0f);

    particle_spell_pen(spell, 1.0f);
    particle_spell_circle(spell, PARTICLE_SPELL_GROUND, 1.1f * spell->radius, 0.0f, 0.0f, 0.5f, PARTICLE_SPRITE_WARNING_CIRCLE);
}

inline
void particle_spell_aura(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 variant = state->variant;
    const f32 pulse = 0.85f + 0.15f * particle_wave(spell->time, state->blink, 0.0f);
    const f64 rounds = spell->time * (f64) state->turns;
    const f32 turn = (f32) (rounds - floor(rounds));

    particle_spell_pen(spell, 0.6f, pulse);
    particle_spell_circle(spell, PARTICLE_SPELL_GROUND, spell->radius, turn, 0.0f, 0.9f, PARTICLE_SPRITE_RUNES);
    particle_spell_pen(spell, 1.0f, pulse);
    particle_spell_circle(spell, 2.0f * PARTICLE_SPELL_GROUND, 1.12f * spell->radius, 0.0f, 0.0f, 0.7f, PARTICLE_SPRITE_RING);

    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, state->life, i, &part); ++i) {
        const f32 angle = (particle_random(part.hash, 6) + 0.25f * part.t) * OMS_TWO_PI_F32;
        const f32 rise = state->height * part.t * particle_spell_random(part.hash, 1, 0.5f, 1.0f);
        const v3_f32 position = particle_spell_at_angle(angle, spell->radius * (1.0f - 0.25f * part.t), 0.05f + rise);
        const f32 alpha = particle_spell_bell(part.t, 0.15f, 0.5f);
        const f32 size = state->size_start + (state->size_end - state->size_start) * part.t;
        if (variant == PARTICLE_AURA_FIRE) {
            particle_spell_pen(spell, part.t);
            particle_spell_flame(spell, position, 1.6f * size, alpha);
        } else if (variant == PARTICLE_AURA_SHADOW) {
            particle_spell_pen_lit(spell, 0x181020, 0.8f);
            particle_spell_put(spell, position, 3.0f * size + 0.1f * part.t, 0.6f * alpha);
            if (i % 3 == 0) {
                particle_spell_pen(spell, part.t, 1.3f);
                particle_spell_glow(spell, position, 0.35f * size, alpha);
            }
        } else if (variant == PARTICLE_AURA_NATURE) {
            particle_spell_pen_lit(spell, i % 5 ? 0x7CB838 : 0xFFB0D0);
            Particle* const leaf = particle_spell_put(
                spell, position, 0.09f * particle_spell_random(part.hash, 2, 0.7f, 1.3f), alpha,
                PARTICLE_FLAG_LEAF | (i % 5 ? 0U : (uint32) PARTICLE_FLAG_LEAF_SHAPE * PARTICLE_LEAF_SHAPE_BLOSSOM)
            );
            if (leaf) {
                leaf->params[0] = angle + 1.5f;
                leaf->params[2] = 0.5f * sinf(5.0f * part.age + angle);
                leaf->params[3] = 3.0f * part.age;
            }
        } else if (variant == PARTICLE_AURA_BLOOD) {
            particle_spell_pen(spell, part.t, 0.8f);
            particle_spell_put(spell, position, 0.8f * size, alpha, PARTICLE_FLAG_SOLID | PARTICLE_FLAG_FLAME | PARTICLE_FLAG_ROUND);
        } else {
            particle_spell_pen(spell, part.t);
            if (i % 3 == 0) {
                particle_spell_segment(
                    spell, { position.x, 0.6f * position.y, position.z }, { position.x, 0.6f * position.y + 0.6f, position.z },
                    0.07f, 0.4f * alpha, PARTICLE_SPRITE_STRIP
                );
            } else {
                particle_spell_sprite(spell, position, size, 0.0f, alpha, PARTICLE_SPRITE_STAR);
            }
        }
    }
    particle_spell_leave(spell, 0.0f);
    if (variant == PARTICLE_AURA_LIGHTNING) {
        for (int32 i = 0; i < 5; ++i) {
            const uint32 h = particle_spell_hash(spell->emitter->seed + (uint32) (int64) floor(spell->time * 6.0), i);
            const f32 angle = particle_random(h, 1) * OMS_TWO_PI_F32;
            particle_spell_bolt(
                spell, particle_spell_at_angle(angle, spell->radius, 0.05f),
                particle_spell_at_angle(angle + 1.1f, 0.8f * spell->radius, 0.2f + 0.8f * particle_random(h, 2)), h, 0.02f, 0.9f
            );
        }
    }
    particle_spell_light(spell, { 0.0f, 0.35f, 0.0f }, pulse);
}

inline
void particle_spell_status(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 height = state->height;
    const f32 radius = spell->radius;
    const f64 rounds = spell->time * (f64) state->turns;
    const f32 turn = (f32) (rounds - floor(rounds));
    ParticleSpellPart part;

    switch (state->variant) {
        case PARTICLE_STATUS_BURNING: {
                for (int32 i = 0; particle_spell_stream(spell, 1, 4.0f * state->rate, oms_min(0.7f * state->life, 1.4f), i, &part); ++i) {
                    v3_f32 position = particle_spell_body(part.hash, height);
                    const f32 outside = 1.25f - 0.6f * part.t;
                    position = { position.x * outside, position.y + 0.7f * part.age, position.z * 1.5f * outside };
                    particle_spell_pen(spell, part.t);
                    particle_spell_flame(
                        spell, position, 1.7f * (state->size_start + (state->size_end - state->size_start) * part.t),
                        particle_spell_bell(part.t, 0.15f, 0.5f)
                    );
                }
                for (int32 i = 0; particle_spell_stream(spell, 2, 6.0f, 1.3f, i, &part); ++i) {
                    const v3_f32 position = particle_spell_at_angle(particle_random(part.hash, 6) * OMS_TWO_PI_F32, 0.5f * radius, height + 0.7f * part.age);
                    particle_spell_pen_lit(spell, 0x504844);
                    particle_spell_put(spell, position, 0.12f + 0.2f * part.t, 0.4f * particle_spell_bell(part.t, 0.2f, 0.6f));
                }
                particle_spell_leave(spell, 0.0f);
                particle_spell_light(
                    spell, { 0.0f, 0.6f * height, 0.0f },
                    1.0f + 0.15f * particle_wave(spell->time, 3.1f, 0.0f) + 0.1f * particle_wave(spell->time, 7.3f, 0.3f)
                );
            } break;
        case PARTICLE_STATUS_FROZEN: {
                // Crystals around the feet + on the body
                CONSTEXPR int32 CRYSTALS = 16;
                for (int32 i = 0; i < CRYSTALS; ++i) {
                    const uint32 h = particle_spell_hash(spell->emitter->seed, i);
                    const f32 angle = (f32) i * 2.39996f;
                    const f32 level = i < 9 ? 0.0f : particle_random(h, 5) * 0.75f * height;
                    const f32 length = (i < 9 ? 0.75f : 0.36f) * particle_spell_random(h, 1, 0.6f, 1.2f);
                    const v3_f32 base = particle_spell_at_angle(angle, 0.75f * radius, level);
                    const v3_f32 tip = particle_spell_at_angle(angle, 0.75f * radius + 0.55f * length, level + length);
                    particle_spell_pen(spell, 0.3f + 0.4f * particle_random(h, 7), 0.45f);
                    spell->pen_flags = 0;
                    particle_spell_segment(spell, base, tip, i < 9 ? 0.15f : 0.10f, 0.95f, PARTICLE_SPRITE_SPIKE);
                }
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.35f * state->rate, 1.8f, i, &part); ++i) {
                    const v3_f32 position = particle_spell_at_angle(
                        particle_random(part.hash, 6) * OMS_TWO_PI_F32, 1.3f * radius, height * particle_random(part.hash, 5) * (1.0f - 0.4f * part.t)
                    );
                    if (i & 1) {
                        particle_spell_pen(spell, 0.0f, 1.3f);
                        particle_spell_sprite(spell, position, 0.09f, 0.0f, particle_spell_bell(part.t, 0.3f, 0.4f), PARTICLE_SPRITE_STAR);
                    } else {
                        particle_spell_pen_lit(spell, 0xE8F6FF);
                        particle_spell_put(spell, position, 0.22f, 0.25f * particle_spell_bell(part.t, 0.3f, 0.5f));
                    }
                }
                particle_spell_leave(spell, 0.0f);
                particle_spell_light(spell, { 0.0f, 0.4f * height, 0.0f }, 0.5f);
            } break;
        case PARTICLE_STATUS_POISONED: {
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.5f * state->rate, oms_min(1.4f * state->life, 3.0f), i, &part); ++i) {
                    const v3_f32 position = particle_spell_at_angle(
                        particle_random(part.hash, 6) * OMS_TWO_PI_F32,
                        radius * particle_spell_random(part.hash, 7, 0.6f, 1.2f), height * (0.35f + 0.5f * particle_random(part.hash, 5)) + 0.5f * part.age
                    );
                    if (i % 3 == 0) {
                        particle_spell_pen_lit(spell, 0x5CA030);
                        particle_spell_put(spell, position, 0.16f + 0.14f * part.t, 0.4f * particle_spell_bell(part.t, 0.2f, 0.6f));
                    } else {
                        particle_spell_pen(spell, 1.0f, 1.2f);
                        spell->pen_flags = 0;
                        Particle* const bubble = particle_spell_put(
                            spell, position, 0.09f * particle_spell_random(part.hash, 1, 0.5f, 1.2f),
                            particle_spell_bell(part.t, 0.1f, 0.05f), PARTICLE_FLAG_BUBBLE
                        );
                        if (bubble) {
                            bubble->params[0] = particle_random(part.hash, 13);
                        }
                    }
                }
                particle_spell_leave(spell, 0.0f);
                particle_spell_light(spell, { 0.0f, 0.6f * height, 0.0f }, 0.35f);
            } break;
        case PARTICLE_STATUS_STUNNED: {
                CONSTEXPR int32 STARS = 5;
                const f32 level = height + 0.15f;
                for (int32 i = 0; i < STARS; ++i) {
                    const f32 place = turn + (f32) i / (f32) STARS;
                    const v3_f32 position = particle_spell_at_angle(
                        place * OMS_TWO_PI_F32, 0.9f * radius, level + 0.04f * sinf(place * 2.0f * OMS_TWO_PI_F32)
                    );
                    particle_spell_pen(spell, 0.3f, 1.2f);
                    particle_spell_sprite(spell, position, 0.20f, 2.0f * turn * OMS_TWO_PI_F32, 1.0f, PARTICLE_SPRITE_STAR);

                    // Trail along the circle
                    v3_f32 previous = position;
                    for (int32 k = 1; k <= 4; ++k) {
                        const f32 behind = place - 0.03f * (f32) k;
                        const v3_f32 point = particle_spell_at_angle(
                            behind * OMS_TWO_PI_F32, 0.9f * radius, level + 0.04f * sinf(behind * 2.0f * OMS_TWO_PI_F32)
                        );
                        particle_spell_pen(spell, 1.0f);
                        particle_spell_segment(spell, previous, point, 0.035f, 0.6f * (1.0f - 0.22f * (f32) k));
                        previous = point;
                    }
                }
                particle_spell_light(spell, { 0.0f, level, 0.0f }, 0.3f);
            } break;
        case PARTICLE_STATUS_BLESSED: {
                const f32 level = height + 0.18f + 0.03f * particle_wave(spell->time, 0.4f, 0.0f);
                particle_spell_pen(spell, 0.5f, 1.2f);
                particle_spell_circle(spell, level, 0.65f * radius, 0.0f, 0.0f, 1.0f, PARTICLE_SPRITE_RING);
                particle_spell_pen(spell, 1.0f);
                particle_spell_segment(spell, { 0.0f, 0.0f, 0.0f }, { 0.0f, height + 0.9f, 0.0f }, 1.3f * radius, 0.3f, PARTICLE_SPRITE_STRIP);
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.6f * state->rate, 1.5f, i, &part); ++i) {
                    const v3_f32 position = particle_spell_at_angle(
                        (particle_random(part.hash, 6) + 0.15f * part.t) * OMS_TWO_PI_F32, 1.2f * radius, (height + 0.2f) * (1.0f - 0.7f * part.t)
                    );
                    particle_spell_pen(spell, part.t, 1.2f);
                    particle_spell_sprite(spell, position, 0.10f, 0.0f, particle_spell_bell(part.t, 0.2f, 0.5f), PARTICLE_SPRITE_STAR);
                }
                particle_spell_leave(spell, 0.0f);
                particle_spell_light(spell, { 0.0f, level, 0.0f }, 0.8f);
            } break;
        case PARTICLE_STATUS_CURSED: {
                const f32 level = height + 0.45f + 0.05f * particle_wave(spell->time, 0.35f, 0.0f);
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.8f * state->rate, 1.5f, i, &part); ++i) {
                    v3_f32 position = particle_spell_body(part.hash, height);
                    position = { 1.4f * position.x, 0.5f * position.y + 0.8f * part.age, 1.8f * position.z };
                    if (i % 4 == 0) {
                        particle_spell_pen(spell, part.t, 1.2f);
                        particle_spell_glow(spell, position, 0.06f, particle_spell_bell(part.t, 0.2f, 0.5f));
                    } else {
                        particle_spell_pen_lit(spell, 0x1A1024, 0.8f);
                        particle_spell_put(spell, position, 0.1f + 0.12f * part.t, 0.45f * particle_spell_bell(part.t, 0.2f, 0.6f));
                    }
                }
                particle_spell_leave(spell, 0.0f);
                particle_spell_pen(spell, 0.3f, 0.9f + 0.2f * particle_wave(spell->time, 0.7f, 0.0f));
                particle_spell_sprite(spell, { 0.0f, level, 0.0f }, 0.32f, 0.0f, 1.0f, PARTICLE_SPRITE_SKULL);
                particle_spell_light(spell, { 0.0f, level, 0.0f }, 0.4f);
            } break;
        case PARTICLE_STATUS_SLEEPING: {
                for (int32 i = 0; particle_spell_stream(spell, 1, 1.1f, 2.6f, i, &part); ++i) {
                    const v3_f32 position = {
                        0.15f + 0.3f * part.t + 0.08f * sinf(5.0f * part.t), height + 0.1f + 0.75f * part.t, 0.0f
                    };
                    particle_spell_pen(spell, part.t);
                    particle_spell_sprite(
                        spell, position, 0.12f + 0.14f * part.t, 0.25f * sinf(4.0f * part.t),
                        particle_spell_bell(part.t, 0.15f, 0.4f), PARTICLE_SPRITE_LETTER
                    );
                }
                particle_spell_leave(spell, 0.0f);
            } break;
        case PARTICLE_STATUS_BLEEDING: {
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.8f * state->rate, 0.8f, i, &part); ++i) {
                    v3_f32 position = particle_spell_body(part.hash, 0.8f * height);
                    position = { 1.2f * position.x, position.y + 0.1f * height - 3.0f * part.age * part.age, 1.6f * position.z };
                    if (position.y < 0.0f) {
                        // Stain on the ground
                        particle_spell_pen_lit(spell, 0x700810, 1.0f);
                        particle_spell_ground(spell, { position.x, 0.0f, position.z }, 0.12f, 0.0f, 0.0f, 1.0f - part.t, PARTICLE_SPRITE_SWIRL);
                    } else {
                        particle_spell_pen_lit(spell, state->color_start);
                        particle_spell_line(spell, position, { 0.0f, 0.015f + 0.05f * part.age, 0.0f }, 0.035f, 1.0f, PARTICLE_FLAG_SOLID);
                    }
                }
                particle_spell_leave(spell, 0.0f);
            } break;
        case PARTICLE_STATUS_SHOCKED: {
                for (int32 i = 0; i < 5; ++i) {
                    const uint32 h = particle_spell_hash(spell->emitter->seed + (uint32) (int64) floor(spell->time * 7.0), i);
                    v3_f32 from = particle_spell_body(h, height);
                    v3_f32 to = particle_spell_body(particle_spell_hash(h, 7), height);
                    from = { 1.7f * from.x, from.y, 2.2f * from.z };
                    to = { 1.7f * to.x, to.y, 2.2f * to.z };
                    particle_spell_bolt(spell, from, to, h, 0.022f, 1.0f);
                    particle_spell_pen(spell, 0.0f, 1.2f);
                    particle_spell_sprite(spell, to, 0.16f, particle_random(h, 3), 0.9f, PARTICLE_SPRITE_STAR);
                }
                particle_spell_light(spell, { 0.0f, 0.6f * height, 0.0f }, 0.6f + 0.4f * particle_wave(spell->time, 6.0f, 0.0f));
            } break;
        case PARTICLE_STATUS_ROOTED: {
                CONSTEXPR int32 POINTS = 10;
                for (int32 i = 0; i < 6; ++i) {
                    const uint32 h = particle_spell_hash(spell->emitter->seed, i);
                    const f32 angle = ((f32) i + 0.5f * particle_random(h, 1)) / 6.0f * OMS_TWO_PI_F32;
                    v3_f32 points[POINTS];
                    for (int32 k = 0; k < POINTS; ++k) {
                        const f32 t = (f32) k / (f32) (POINTS - 1);
                        const f32 away = 1.0f - particle_spell_ease(particle_spell_ramp(t, 0.0f, 0.5f));
                        points[k] = particle_spell_at_angle(
                            angle + (i & 1 ? 3.6f : -3.6f) * t, radius * (0.55f + 1.1f * away),
                            0.04f + 0.10f * sinf(6.0f * t) * away + 0.55f * height * particle_spell_ramp(t, 0.35f, 1.0f) * particle_spell_random(h, 2, 0.6f, 1.0f)
                        );
                    }
                    particle_spell_pen_lit(spell, i % 3 ? state->color_start : state->color_end);
                    particle_spell_rope(spell, points, POINTS, 0.06f, 0.02f, 1.0f);
                }
            } break;
        case PARTICLE_STATUS_SILENCED: {
                // Crossed out speech above the head
                const f32 level = height + 0.4f;
                particle_spell_pen(spell, 0.4f, 1.1f);
                for (int32 i = -1; i <= 1; ++i) {
                    particle_spell_glow(spell, { 0.12f * (f32) i, level, 0.0f }, 0.06f, 1.0f);
                }
                particle_spell_pen(spell, 1.0f, 1.2f + 0.2f * particle_wave(spell->time, 0.8f, 0.0f));
                for (int32 i = 0; i < 2; ++i) {
                    const f32 side = i ? 0.24f : -0.24f;
                    particle_spell_segment(spell, { -side, level - 0.2f, 0.0f }, { side, level + 0.2f, 0.0f }, 0.05f, 1.0f);
                    particle_spell_segment(spell, { 0.0f, level - 0.2f, -side }, { 0.0f, level + 0.2f, side }, 0.05f, 0.35f);
                }
                particle_spell_light(spell, { 0.0f, level, 0.0f }, 0.3f);
            } break;
        case PARTICLE_STATUS_SLOWED: {
                // Slow rings sink to the ground, heavy chains around the feet
                for (int32 i = 0; i < 3; ++i) {
                    const f64 phase = spell->time * 0.45 + (f64) i / 3.0;
                    const f32 t = (f32) (phase - floor(phase));
                    particle_spell_pen(spell, t);
                    particle_spell_circle(
                        spell, 0.05f + 0.75f * height * (1.0f - t), radius * (0.9f + 0.4f * t), 0.0f, 0.0f, particle_spell_bell(t, 0.3f, 0.4f), PARTICLE_SPRITE_RING
                    );
                }
                v3_f32 points[13];
                for (int32 k = 0; k < 13; ++k) {
                    points[k] = particle_spell_at_angle((f32) k / 12.0f * OMS_TWO_PI_F32, 0.8f * radius, 0.10f);
                }
                particle_spell_pen_lit(spell, 0x8090A0);
                particle_spell_rope(spell, points, 13, 0.06f, 0.06f, 1.0f, PARTICLE_SPRITE_CHAIN);
                particle_spell_light(spell, { 0.0f, 0.4f, 0.0f }, 0.3f);
            } break;
        case PARTICLE_STATUS_HASTED: {
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.6f * state->rate, 0.5f, i, &part); ++i) {
                    const f32 level = height * particle_random(part.hash, 5);
                    const f32 angle = (particle_random(part.hash, 6) + 0.5f * part.t) * OMS_TWO_PI_F32;
                    const v3_f32 position = particle_spell_at_angle(angle, 1.1f * radius, level);
                    const v3_f32 next = particle_spell_at_angle(angle + 0.7f, 1.1f * radius, level + 0.12f);
                    particle_spell_pen(spell, part.t, 1.2f);
                    particle_spell_segment(spell, position, next, 0.035f, particle_spell_bell(part.t, 0.3f, 0.5f), PARTICLE_SPRITE_STRIP);
                }
                particle_spell_leave(spell, 0.0f);
                particle_spell_pen(spell, 0.6f);
                particle_spell_circle(spell, PARTICLE_SPELL_GROUND, 1.5f * radius, 3.0f * turn, 0.5f, 0.8f, PARTICLE_SPRITE_SLASH);
                particle_spell_circle(spell, 2.0f * PARTICLE_SPELL_GROUND, 1.5f * radius, 3.0f * turn + 0.5f, 0.5f, 0.8f, PARTICLE_SPRITE_SLASH);
                particle_spell_light(spell, { 0.0f, 0.3f * height, 0.0f }, 0.5f);
            } break;
        case PARTICLE_STATUS_ENRAGED: {
                const f32 beat = 0.75f + 0.25f * particle_wave(spell->time, 1.8f, 0.0f);
                for (int32 i = 0; particle_spell_stream(spell, 1, 1.6f * state->rate, 0.6f, i, &part); ++i) {
                    v3_f32 position = particle_spell_body(part.hash, height);
                    position = { 1.4f * position.x, position.y + 0.9f * part.age, 1.9f * position.z };
                    particle_spell_pen(spell, part.t);
                    particle_spell_segment(
                        spell, position, { position.x, position.y + 0.25f, position.z }, 0.07f, 0.8f * particle_spell_bell(part.t, 0.2f, 0.5f), PARTICLE_SPRITE_STRIP
                    );
                }
                particle_spell_leave(spell, 0.0f);

                // Angry eyes
                particle_spell_pen(spell, 0.3f, 1.5f * beat);
                for (int32 i = 0; i < 2; ++i) {
                    const f32 side = i ? 0.09f : -0.09f;
                    particle_spell_segment(spell, { 0.4f * side, 0.885f * height, 0.2f }, { 1.5f * side, 0.92f * height, 0.2f }, 0.035f, 1.0f);
                }
                particle_spell_pen(spell, 1.0f, beat);
                particle_spell_circle(spell, PARTICLE_SPELL_GROUND, 1.6f * radius * beat, 0.0f, 0.0f, 0.8f, PARTICLE_SPRITE_RING);
                particle_spell_light(spell, { 0.0f, 0.6f * height, 0.0f }, beat);
            } break;
        case PARTICLE_STATUS_PETRIFIED: {
                // Shell of stones, some dust trickles down
                for (int32 i = 0; i < 46; ++i) {
                    const uint32 h = particle_spell_hash(spell->emitter->seed, i);
                    v3_f32 position = particle_spell_body(h, height);
                    position = { 1.15f * position.x, position.y, position.z + (i & 1 ? 0.13f : -0.13f) };
                    particle_spell_pen_lit(spell, i % 3 ? state->color_start : state->color_end, particle_spell_random(h, 9, 1.0f, 1.5f));
                    particle_spell_cube(spell, position, 0.10f * particle_spell_random(h, 1, 0.7f, 1.3f), h, 0.0f, 1.0f);
                }
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.3f * state->rate, 0.9f, i, &part); ++i) {
                    v3_f32 position = particle_spell_body(part.hash, height);
                    position.y = oms_max(position.y - 2.5f * part.age * part.age, 0.02f);
                    particle_spell_pen_lit(spell, state->color_start);
                    particle_spell_put(spell, { 1.3f * position.x, position.y, 1.6f * position.z }, 0.02f, 1.0f - part.t, PARTICLE_FLAG_SOLID);
                }
                particle_spell_leave(spell, 0.0f);
            } break;
        case PARTICLE_STATUS_REGENERATING: {
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.35f * state->rate, 1.5f, i, &part); ++i) {
                    const v3_f32 position = particle_spell_at_angle(
                        (particle_random(part.hash, 6) + 0.3f * part.t) * OMS_TWO_PI_F32, 1.1f * radius, 0.1f + height * part.t
                    );
                    particle_spell_pen(spell, part.t, 1.1f);
                    particle_spell_sprite(
                        spell, position, i % 3 ? 0.07f : 0.14f, 0.0f, particle_spell_bell(part.t, 0.2f, 0.4f), i % 3 ? PARTICLE_SPRITE_STAR : PARTICLE_SPRITE_PLUS
                    );
                }
                particle_spell_leave(spell, 0.0f);
                particle_spell_pen(spell, 1.0f, 0.9f + 0.1f * particle_wave(spell->time, 0.8f, 0.0f));
                particle_spell_circle(spell, PARTICLE_SPELL_GROUND, 1.4f * radius, 0.0f, 0.0f, 0.8f, PARTICLE_SPRITE_RING);
                particle_spell_light(spell, { 0.0f, 0.5f * height, 0.0f }, 0.5f);
            } break;
        case PARTICLE_STATUS_MARKED: {
                // Target circle above the head, an arrow points at the figure
                const f32 level = height + 0.45f + 0.06f * particle_wave(spell->time, 1.2f, 0.0f);
                particle_spell_pen(spell, 0.4f, 1.2f);
                particle_spell_segment(spell, { 0.0f, level + 0.45f, 0.0f }, { 0.0f, level - 0.2f, 0.0f }, 0.13f, 1.0f, PARTICLE_SPRITE_SPIKE);
                particle_spell_pen(spell, 1.0f, 1.2f);
                particle_spell_circle(spell, PARTICLE_SPELL_GROUND, 1.5f * radius, turn, 0.0f, 1.0f, PARTICLE_SPRITE_RING);
                for (int32 i = 0; i < 4; ++i) {
                    const f32 angle = (turn + 0.25f * (f32) i) * OMS_TWO_PI_F32;
                    particle_spell_segment(
                        spell, particle_spell_at_angle(angle, 2.0f * radius, 0.05f), particle_spell_at_angle(angle, 1.2f * radius, 0.05f), 0.07f, 1.0f, PARTICLE_SPRITE_SPIKE
                    );
                }
                particle_spell_light(spell, { 0.0f, level, 0.0f }, 0.5f);
            } break;
        case PARTICLE_STATUS_CONFUSED: {
                const f32 level = height + 0.22f;
                particle_spell_pen(spell, 0.3f, 1.1f);
                particle_spell_circle(spell, level, 1.1f * radius, 2.0f * turn, 0.0f, 0.8f, PARTICLE_SPRITE_SWIRL);
                for (int32 i = 0; i < 4; ++i) {
                    const f32 place = (2.0f * turn + 0.25f * (f32) i) * OMS_TWO_PI_F32;
                    particle_spell_pen(spell, (f32) (i & 1), 1.2f);
                    particle_spell_glow(spell, particle_spell_at_angle(place, radius, level + 0.12f + 0.08f * sinf(2.0f * place)), 0.08f, 1.0f);
                }
                particle_spell_light(spell, { 0.0f, level, 0.0f }, 0.3f);
            } break;
        case PARTICLE_STATUS_BLINDED: {
                // Dark cloud around the head
                for (int32 i = 0; i < 26; ++i) {
                    const uint32 h = particle_spell_hash(spell->emitter->seed, i);
                    const f32 place = (particle_random(h, 1) + (i & 1 ? 0.35f : -0.25f) * (f32) (spell->time - floor(spell->time / 20.0) * 20.0)) * OMS_TWO_PI_F32;
                    const v3_f32 position = particle_spell_at_angle(
                        place, 0.28f * particle_spell_random(h, 2, 0.6f, 1.2f), height * particle_spell_random(h, 3, 0.80f, 1.02f)
                    );
                    particle_spell_pen_lit(spell, i % 3 ? 0x141018 : state->color_start, 0.8f);
                    particle_spell_put(spell, position, 0.17f, 0.7f);
                }
            } break;
        default: {
                for (int32 i = 0; particle_spell_stream(spell, 1, 0.2f * state->rate, 1.7f, i, &part); ++i) {
                    const v3_f32 position = particle_spell_at_angle(
                        (particle_random(part.hash, 6) + 0.2f * part.t) * OMS_TWO_PI_F32, 1.2f * radius,
                        height * (0.45f + 0.35f * particle_random(part.hash, 5)) + 0.6f * part.age
                    );
                    particle_spell_pen(spell, 1.0f - part.t);
                    particle_spell_sprite(
                        spell, position, 0.16f * particle_spell_random(part.hash, 1, 0.6f, 1.2f), 0.2f * sinf(5.0f * part.age),
                        particle_spell_bell(part.t, 0.15f, 0.4f), PARTICLE_SPRITE_HEART
                    );
                }
                particle_spell_leave(spell, 0.0f);
                particle_spell_light(spell, { 0.0f, 0.8f * height, 0.0f }, 0.35f);
            } break;
    }
}

inline
void particle_spell_loot(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f32 pulse = 0.85f + 0.15f * particle_wave(spell->time, state->blink, 0.0f);

    // Better items have a higher pillar with more sparks
    const f32 rank = (f32) state->variant / (f32) (PARTICLE_RARITY_COUNT - 1);
    const f32 height = state->height * (0.4f + 0.6f * rank);
    const f64 rounds = spell->time * (f64) state->turns;

    particle_spell_pen(spell, 1.0f);
    particle_spell_segment(spell, {}, { 0.0f, height, 0.0f }, 0.6f * spell->radius, 0.75f * pulse, PARTICLE_SPRITE_PILLAR);
    particle_spell_pen(spell, 0.0f, 1.3f);
    particle_spell_segment(spell, {}, { 0.0f, 0.8f * height, 0.0f }, 0.18f * spell->radius, 0.9f, PARTICLE_SPRITE_PILLAR);
    particle_spell_pen(spell, 0.8f, pulse);
    particle_spell_circle(spell, PARTICLE_SPELL_GROUND, 1.2f * spell->radius, 0.0f, 0.0f, 0.9f, PARTICLE_SPRITE_RING);
    if (state->variant >= PARTICLE_RARITY_EPIC) {
        particle_spell_circle(
            spell, 2.0f * PARTICLE_SPELL_GROUND, 2.2f * spell->radius, (f32) (rounds - floor(rounds)), 0.0f, 0.8f, PARTICLE_SPRITE_RUNES
        );
    }

    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate * (0.4f + rank), state->life, i, &part); ++i) {
        const v3_f32 position = particle_spell_at_angle(
            (particle_random(part.hash, 6) + 0.4f * part.t) * OMS_TWO_PI_F32,
            spell->radius * particle_spell_random(part.hash, 7, 0.4f, 1.3f), 0.55f * height * part.t
        );
        particle_spell_pen(spell, part.t, 1.2f);
        particle_spell_sprite(
            spell, position, 2.0f * (state->size_start + (state->size_end - state->size_start) * part.t), 0.0f,
            particle_spell_bell(part.t, 0.1f, 0.5f), PARTICLE_SPRITE_STAR
        );
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, pulse * (0.5f + 0.5f * rank));
}

inline
void particle_spell_level_up(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    // The pillar shoots up + gets thinner
    const f32 pillar = 1.0f - particle_spell_ramp(cast.t, 0.25f, 0.75f);
    const f32 height = state->height * particle_spell_ease(particle_spell_ramp(cast.t, 0.0f, 0.1f));
    particle_spell_pen(spell, 1.0f);
    particle_spell_segment(spell, {}, { 0.0f, height, 0.0f }, spell->radius * (0.4f + 0.6f * pillar), pillar, PARTICLE_SPRITE_PILLAR);
    particle_spell_pen(spell, 0.0f, 1.2f);
    particle_spell_segment(spell, {}, { 0.0f, 0.8f * height, 0.0f }, 0.35f * spell->radius * pillar, pillar, PARTICLE_SPRITE_PILLAR);

    for (int32 i = 0; i < 3; ++i) {
        const f32 rise = particle_spell_ramp(cast.t, 0.08f + 0.13f * (f32) i, 0.5f + 0.13f * (f32) i);
        if (rise > 0.0f && rise < 1.0f) {
            particle_spell_pen(spell, rise, 1.2f);
            particle_spell_circle(
                spell, 0.1f + 0.5f * state->height * rise, spell->radius * (1.15f - 0.4f * rise), 0.0f, 0.0f,
                particle_spell_bell(rise, 0.1f, 0.5f), PARTICLE_SPRITE_RING
            );
        }
    }

    const f32 flash = particle_spell_ramp(cast.t, 0.0f, 0.12f);
    particle_spell_pen(spell, 0.0f, 1.6f);
    particle_spell_sprite(spell, { 0.0f, 1.0f, 0.0f }, 2.2f * flash, 0.0f, 1.0f - flash, PARTICLE_SPRITE_STAR);

    // Stars that are thrown up + sink slowly
    const int32 count = particle_spell_amount(spell);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i);
        const f32 age = cast.age - 0.2f * particle_random(h, 14);
        const f32 life = state->life * particle_spell_random(h, 2, 0.5f, 0.9f);
        if (age < 0.0f || age >= life) {
            continue;
        }

        const f32 way = 1.0f - expf(-3.0f * age);
        const v3_f32 position = particle_spell_at_angle(
            (particle_random(h, 6) + 0.1f * age) * OMS_TWO_PI_F32, spell->radius * (0.3f + 1.2f * way * particle_random(h, 7)),
            oms_max(0.8f + state->height * 0.6f * way * particle_random(h, 5) - 0.35f * age, 0.03f)
        );
        const f32 twinkle = 0.6f + 0.4f * sinf(12.0f * age + 6.0f * particle_random(h, 9));
        particle_spell_pen(spell, age / life, 1.2f * twinkle);
        particle_spell_sprite(spell, position, 2.0f * state->size_start, 0.0f, 1.0f - age / life, PARTICLE_SPRITE_STAR);
    }
    particle_spell_light(spell, { 0.0f, 1.2f, 0.0f }, 0.3f * (1.0f - cast.t) + pillar);
}

inline
void particle_spell_teleport(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    // An effect that happens once is the arrival, otherwise the figure disappears first
    const f32 t = spell->emitter->is_once ? 0.55f + 0.45f * cast.t : cast.t;
    const int32 count = particle_spell_amount(spell);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(spell->emitter->seed, i);
        const v3_f32 body = particle_spell_body(h, state->height);

        // It dissolves from the head to the feet + forms again from the feet to the head
        const f32 level = body.y / oms_max(state->height, 0.1f);
        const f32 leave = particle_spell_ramp(t, 0.12f + 0.15f * (1.0f - level), 0.32f + 0.15f * (1.0f - level) + 0.05f * particle_random(h, 1));
        const f32 arrive = particle_spell_ramp(t, 0.55f + 0.12f * level, 0.75f + 0.12f * level + 0.05f * particle_random(h, 2));
        const f32 away = t < 0.5f ? leave : 1.0f - particle_spell_ease(arrive);
        const f32 alpha = (1.0f - away) * particle_spell_ramp(t, 0.0f, 0.05f) * (1.0f - particle_spell_ramp(t, 0.92f, 1.0f));
        if (alpha <= 0.0f) {
            continue;
        }

        f32 sin_a;
        f32 cos_a;
        SINCOSF(away * 3.5f, sin_a, cos_a);
        const f32 wide = 1.0f + 1.8f * away;
        const v3_f32 position = {
            (body.x * cos_a + body.z * sin_a) * wide,
            body.y + away * away * 1.6f,
            (body.z * cos_a - body.x * sin_a) * wide
        };
        particle_spell_pen(spell, 0.7f * particle_random(h, 7) + 0.3f * away);
        particle_spell_put(spell, position, state->size_start * (1.0f - 0.6f * away), alpha, PARTICLE_FLAG_SOLID | PARTICLE_FLAG_FLAME);
    }

    // Pillar + rings in the moments it disappears + arrives
    const f32 moments[2] = { (t - 0.3f) / 0.22f, (t - 0.52f) / 0.22f };
    for (int32 i = 0; i < 2; ++i) {
        const f32 m = moments[i];
        if (m <= 0.0f || m >= 1.0f) {
            continue;
        }

        const f32 alpha = particle_spell_bell(m, 0.3f, 0.6f);
        particle_spell_pen(spell, 1.0f, 1.2f);
        particle_spell_segment(spell, {}, { 0.0f, 2.2f * state->height, 0.0f }, 0.5f * spell->radius * (1.2f - m), alpha, PARTICLE_SPRITE_PILLAR);
        particle_spell_pen(spell, 0.3f, 1.3f);
        particle_spell_circle(spell, PARTICLE_SPELL_GROUND, spell->radius * (0.3f + 1.1f * m), 0.0f, 0.0f, 1.0f - m, PARTICLE_SPRITE_RING);
        particle_spell_light(spell, { 0.0f, 0.5f * state->height, 0.0f }, 1.5f * alpha);
    }
    particle_spell_pen(spell, 1.0f);
    particle_spell_circle(
        spell, 0.5f * PARTICLE_SPELL_GROUND, spell->radius, 0.3f * t, 0.0f, particle_spell_bell(t, 0.1f, 0.15f), PARTICLE_SPRITE_RUNES
    );
}

inline
void particle_spell_death(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    const int32 variant = state->variant;

    // The soul leaves a body behind that only fades away
    const int32 count = particle_spell_amount(spell, variant == PARTICLE_DEATH_CUBES ? 0.6f : 1.0f);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(spell->emitter->seed, i);
        const v3_f32 body = particle_spell_body(h, state->height);
        const f32 level = body.y / oms_max(state->height, 0.1f);
        const f32 appear = particle_spell_ramp(cast.t, 0.0f, 0.04f);

        if (variant == PARTICLE_DEATH_CUBES) {
            // Falls apart, every cube is thrown away a bit
            const f32 age = oms_max(cast.age - 0.25f - 0.1f * particle_random(h, 14), 0.0f);
            const v3_f32 direction = particle_random_direction(h, 0.2f);
            f32 flight;
            v3_f32 position = particle_spell_throw(
                body, { 1.6f * direction.x, 1.5f * direction.y * particle_random(h, 1), 1.6f * direction.z }, state->gravity, age, &flight
            );
            position.y += state->size_start;
            particle_spell_pen(spell, particle_random(h, 7), 0.9f);
            spell->pen_flags = PARTICLE_FLAG_LIT;
            particle_spell_cube(
                spell, position, 1.3f * state->size_start, h, age > 0.0f ? 1.2f * flight : 0.0f,
                appear * (1.0f - particle_spell_ramp(cast.t, 0.8f, 1.0f))
            );
            continue;
        }

        if (variant == PARTICLE_DEATH_SOUL) {
            particle_spell_pen(spell, particle_random(h, 7), 0.6f);
            particle_spell_put(
                spell, body, state->size_start, 0.5f * appear * (1.0f - particle_spell_ramp(cast.t, 0.1f + 0.3f * level, 0.25f + 0.3f * level))
            );
            continue;
        }

        // Ash: glowing border that moves from the head to the feet, afterwards the flakes fly away with the wind
        const f32 start = 0.1f + 0.35f * (1.0f - level) + 0.05f * particle_random(h, 14);
        const f32 away = oms_max(cast.t - start, 0.0f) * state->life;
        const f32 life = 1.2f * particle_spell_random(h, 2, 0.6f, 1.0f);
        if (away >= life) {
            continue;
        }

        const v3_f32 position = {
            body.x + 0.5f * away * away + 0.1f * sinf(5.0f * away + 6.0f * particle_random(h, 8)),
            oms_max(body.y + 0.35f * away - 0.25f * away * away * particle_random(h, 9), 0.02f),
            body.z + 0.12f * sinf(4.0f * away + 6.0f * particle_random(h, 10))
        };
        const bool is_ember = away > 0.0f && away < 0.35f * life && particle_random(h, 11) < 0.5f;
        if (is_ember) {
            particle_spell_pen(spell, 1.0f, 1.3f);
            particle_spell_glow(spell, position, 0.7f * state->size_start, 1.0f);
        } else {
            particle_spell_pen_lit(spell, state->color_start, 0.7f + 0.6f * particle_random(h, 7));
            Particle* const flake = particle_spell_put(
                spell, position, 1.3f * state->size_start * (1.0f - 0.4f * away / life), appear * (1.0f - away / life),
                particle_sprite_flags(PARTICLE_FLAG_SPRITE, PARTICLE_SPRITE_FLAKE)
            );
            if (flake) {
                // It tumbles after it came off
                flake->params[0] = particle_random(h, 40) * OMS_TWO_PI_F32 + 2.0f * away;
                flake->params[2] = 0.45f + 0.5f * fabsf(cosf(5.0f * away + 6.0f * particle_random(h, 41)));
                flake->params[3] = 100.0f * particle_random(h, 42);
            }
        }
    }

    if (variant == PARTICLE_DEATH_SOUL) {
        // Head of the soul + a ribbon behind it
        const f32 rise = particle_spell_ramp(cast.t, 0.15f, 1.0f);
        if (rise > 0.0f) {
            const f32 alpha = particle_spell_bell(rise, 0.1f, 0.35f);
            v3_f32 previous = {};
            for (int32 i = 0; i <= 14; ++i) {
                const f32 behind = oms_max(rise - 0.022f * (f32) i, 0.0f);
                const v3_f32 point = {
                    0.18f * sinf(9.0f * behind), 0.6f * state->height + 2.6f * behind, 0.12f * cosf(7.0f * behind) - 0.12f
                };
                if (!i) {
                    particle_spell_pen(spell, 0.6f);
                    particle_spell_glow(spell, point, 0.3f, 0.8f * alpha);
                    particle_spell_pen(spell, 0.0f, 1.4f);
                    particle_spell_glow(spell, point, 0.15f, alpha);
                    particle_spell_light(spell, point, 0.8f * alpha);
                } else {
                    particle_spell_pen(spell, (f32) i / 14.0f);
                    particle_spell_segment(spell, previous, point, 0.12f * (1.0f - (f32) i / 16.0f), alpha * (1.0f - (f32) i / 15.0f));
                }
                previous = point;
            }
        }
    } else if (variant == PARTICLE_DEATH_ASH) {
        particle_spell_light(spell, { 0.0f, state->height * (1.0f - 2.0f * cast.t), 0.0f }, cast.t < 0.5f ? 0.6f : 0.0f);
    }
}

inline
void particle_spell_gathering(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    const v3_f32 point = { 0.0f, state->height, 0.0f };
    const int32 count = particle_spell_amount(spell);
    if (state->variant == PARTICLE_GATHERING_ORE) {
        particle_spell_pieces(spell, 0x88847E, point, cast.hash, count / 2, 0.8f * state->speed, state->size_start, cast.age, state->life);
        particle_spell_sparks(spell, point, cast.hash, count, 1.6f * state->speed, cast.age, 0.45f);
        const f32 flash = particle_spell_ramp(cast.age, 0.0f, 0.12f);
        particle_spell_pen(spell, 0.0f, 1.6f);
        particle_spell_sprite(spell, point, 0.45f, particle_random(cast.hash, 6), 1.0f - flash, PARTICLE_SPRITE_STAR);
        particle_spell_light(spell, point, 1.0f - particle_spell_ramp(cast.age, 0.0f, 0.2f));

        return;
    }

    const bool is_wood = state->variant == PARTICLE_GATHERING_WOOD;
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i);
        const v3_f32 direction = particle_random_direction(h, 0.1f);
        const f32 v = state->speed * particle_spell_random(h, 1, 0.4f, 1.0f);
        f32 flight;
        v3_f32 position = particle_spell_throw(
            point, { direction.x * v, direction.y * v, direction.z * v }, is_wood ? state->gravity : 0.35f * state->gravity, cast.age, &flight
        );
        position.y += 0.02f;
        particle_spell_pen(spell, particle_random(h, 7), 0.8f);
        spell->pen_flags = PARTICLE_FLAG_LIT;
        const f32 alpha = 1.0f - particle_spell_ramp(cast.t, 0.75f, 1.0f);
        if (is_wood) {
            // Long chips
            const f32 angle = (particle_random(h, 40) + 2.0f * flight) * OMS_TWO_PI_F32;
            const v3_f32 half = particle_spell_at_angle(angle, 1.6f * state->size_start, 0.9f * state->size_start * cosf(1.7f * angle));
            particle_spell_line(spell, position, half, 0.35f * state->size_start, alpha, PARTICLE_FLAG_SOLID);
        } else {
            Particle* const leaf = particle_spell_put(spell, position, 1.6f * state->size_start, alpha, PARTICLE_FLAG_LEAF);
            if (leaf) {
                leaf->params[0] = particle_random(h, 40) * OMS_TWO_PI_F32 + 3.0f * flight;
                leaf->params[2] = position.y > 0.03f ? sinf(6.0f * flight + 3.0f * particle_random(h, 41)) : 0.0f;
                leaf->params[3] = position.y > 0.03f ? 4.0f * flight : 0.0f;
            }
        }
    }

    // Saw dust or pollen
    particle_spell_pen_lit(spell, is_wood ? 0xD0B080 : 0xC0D080);
    for (int32 i = 0; i < 6 && cast.t < 0.7f; ++i) {
        const v3_f32 direction = particle_random_direction(particle_spell_hash(cast.hash, i + 60), -1.0f);
        const f32 way = 0.25f * particle_spell_ease(cast.t / 0.7f);
        particle_spell_put(
            spell, { point.x + direction.x * way, point.y + direction.y * way, point.z + direction.z * way },
            0.1f + 0.1f * cast.t, 0.35f * (1.0f - cast.t / 0.7f)
        );
    }
}

inline
void particle_spell_glitter(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, state->life, i, &part); ++i) {
        const v3_f32 position = particle_spell_in_area(spell, part.hash, state->height * particle_random(part.hash, 5));

        // Large for a short moment
        const f32 shine = powf(sinf(part.t * OMS_PI_F32), 3.0f);
        const f32 size = state->size_end + (state->size_start - state->size_end) * shine * particle_spell_random(part.hash, 1, 0.5f, 1.0f);
        particle_spell_pen(spell, particle_random(part.hash, 7), 1.0f + shine);
        particle_spell_sprite(spell, position, size, 0.6f * part.t, shine, PARTICLE_SPRITE_STAR);
        if (i < 2) {
            particle_spell_light(spell, position, shine);
        }
    }
    particle_spell_leave(spell, 0.0f);
}

// Way of a wisp
inline
v3_f32 particle_spell_wisp_at(const ParticleSpell* const spell, uint32 hash, f64 time) NO_EXCEPT
{
    const f32 radius = oms_max(spell->radius, 0.1f);
    const f32 frequency = spell->state->speed / (radius * OMS_TWO_PI_F32) * particle_spell_random(hash, 1, 0.7f, 1.2f);

    return {
        radius * (0.65f * particle_wave(time, frequency, particle_random(hash, 6)) + 0.3f * particle_wave(time, 2.1f * frequency, particle_random(hash, 7))),
        spell->state->height * (0.6f + 0.25f * particle_wave(time, 1.3f * frequency, particle_random(hash, 8))),
        radius * (0.65f * particle_wave(time, 0.8f * frequency, particle_random(hash, 9)) + 0.3f * particle_wave(time, 1.9f * frequency, particle_random(hash, 10)))
    };
}

inline
void particle_spell_wisps(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_min(particle_spell_amount(spell), 64);
    CONSTEXPR int32 PARTS = 14;
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(spell->emitter->seed, i);
        const f32 pulse = 0.8f + 0.2f * particle_wave(spell->time, 0.7f, particle_random(h, 11));
        v3_f32 previous = particle_spell_wisp_at(spell, h, spell->time);
        particle_spell_pen(spell, 0.7f);
        particle_spell_glow(spell, previous, 2.4f * state->size_start * pulse, 0.55f);
        particle_spell_pen(spell, 0.0f, 1.3f);
        particle_spell_glow(spell, previous, state->size_start, 1.0f);
        particle_spell_light(spell, previous, pulse);

        for (int32 k = 1; k <= PARTS; ++k) {
            const f32 t = (f32) k / (f32) PARTS;
            const f32 age = state->life * t;
            const v3_f32 point = particle_spell_wisp_at(spell, h, spell->time - (f64) age);
            particle_spell_pen(spell, t);
            particle_spell_segment(spell, previous, point, state->size_start * (0.7f - 0.6f * t), 0.7f * (1.0f - t));
            previous = point;
        }
    }
}

inline
void particle_spell_aurora(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = particle_spell_amount(spell);
    const f32 width = spell->radius / (f32) count * 2.6f;
    for (int32 curtain = 0; curtain < 2; ++curtain) {
        for (int32 i = 0; i < count; ++i) {
            const f32 s = 2.0f * ((f32) i + 0.5f) / (f32) count - 1.0f;
            const f32 offset = 0.37f * (f32) curtain;

            // Folds that move slowly along the curtain
            const f32 x = spell->radius * s + 0.4f * state->turbulence * particle_wave(spell->time, 0.3f * state->blink, 1.9f * s + offset);
            const f32 z = (f32) curtain * 0.35f * spell->radius
                + state->turbulence * (particle_wave(spell->time, 0.45f * state->blink, 0.9f * s + offset) + 0.4f * particle_wave(spell->time, -0.7f * state->blink, 2.7f * s));
            const f32 light = 0.45f + 0.35f * particle_wave(spell->time, state->blink, 1.3f * s + offset)
                + 0.2f * particle_wave(spell->time, -1.7f * state->blink, 4.1f * s + offset);
            const f32 length = 0.42f * state->height * (0.7f + 0.3f * particle_wave(spell->time, 0.6f * state->blink, 2.2f * s + offset));
            const f32 bottom = state->height + 0.5f * particle_wave(spell->time, 0.5f * state->blink, s);
            particle_spell_pen(spell, oms_clamp(0.5f + 0.5f * particle_wave(spell->time, 0.4f * state->blink, 0.8f * s + offset), 0.0f, 1.0f));
            particle_spell_segment(
                spell, { x, bottom, z }, { x + 0.1f * length, bottom + length, z }, width * oms_max(state->size_start, 0.1f),
                oms_max(light, 0.0f) * (1.0f - s * s) * (curtain ? 0.6f : 1.0f), PARTICLE_SPRITE_PILLAR
            );
        }
    }
}

inline
void particle_spell_shooting_stars(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, state->life, i, &part); ++i) {
        particle_spell_leave(spell, 0.0f);

        // They all come from about the same direction
        const v3_f32 direction = particle_spell_at_angle(particle_spell_random(part.hash, 6, -0.3f, 0.3f), 0.94f, -0.34f);
        const v3_f32 middle = particle_spell_in_area(spell, part.hash, state->height * particle_spell_random(part.hash, 5, 0.85f, 1.15f));
        const f32 way = state->speed * (part.age - 0.5f * state->life);
        const f32 tail = oms_min(0.2f * state->speed, state->speed * part.age);
        const v3_f32 head = { middle.x + direction.x * way, middle.y + direction.y * way, middle.z + direction.z * way };
        const f32 alpha = particle_spell_bell(part.t, 0.15f, 0.4f);

        v3_f32 previous = head;
        for (int32 k = 1; k <= 8; ++k) {
            const f32 t = (f32) k / 8.0f;
            const v3_f32 point = { head.x - direction.x * tail * t, head.y - direction.y * tail * t, head.z - direction.z * tail * t };
            particle_spell_pen(spell, t);
            particle_spell_segment(spell, previous, point, state->size_start * (1.2f - t), alpha * (1.0f - 0.95f * t));
            previous = point;
        }
        particle_spell_pen(spell, 0.0f, 1.4f);
        particle_spell_sprite(spell, head, 5.0f * state->size_start, 0.0f, alpha, PARTICLE_SPRITE_STAR);
    }
    particle_spell_leave(spell, 0.0f);
}

inline
void particle_spell_corruption(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    CONSTEXPR int32 TENDRILS = 9;
    CONSTEXPR int32 PARTS = 16;
    for (int32 i = 0; i < TENDRILS; ++i) {
        const uint32 h = particle_spell_hash(spell->emitter->seed, i);
        const f32 angle = ((f32) i + 0.6f * particle_random(h, 6)) / (f32) TENDRILS * OMS_TWO_PI_F32;

        // They creep forwards + back
        const f32 reach = spell->radius * particle_spell_random(h, 1, 0.7f, 1.0f)
            * (0.8f + 0.2f * particle_wave(spell->time, state->blink, particle_random(h, 8)));
        v3_f32 previous = {};
        for (int32 k = 0; k <= PARTS; ++k) {
            const f32 t = (f32) k / (f32) PARTS;
            const f32 bend = state->turbulence * t * (
                particle_wave(spell->time, 0.7f * state->blink, 1.1f * t + particle_random(h, 9))
                    + 0.5f * particle_wave(spell->time, -1.3f * state->blink, 2.3f * t + particle_random(h, 10))
            );
            f32 sin_a;
            f32 cos_a;
            SINCOSF(angle, sin_a, cos_a);
            const f32 size = state->size_start * (1.1f - t);
            const v3_f32 point = {
                sin_a * reach * t + cos_a * bend,
                0.4f * size + 0.12f * fabsf(sinf(7.0f * t + 6.0f * particle_random(h, 11))) * (1.0f - t),
                cos_a * reach * t - sin_a * bend
            };
            if (k > 0) {
                particle_spell_pen_lit(spell, 0x120A18, 0.7f);
                particle_spell_segment(spell, previous, point, 1.5f * size, 0.95f);

                // Glow that runs along the tendril
                const f32 glow = powf(0.5f + 0.5f * particle_wave(spell->time, -0.35f, 0.8f * t + particle_random(h, 12)), 4.0f);
                particle_spell_pen(spell, 0.0f, 1.5f);
                particle_spell_segment(spell, { previous.x, previous.y + 0.4f * size, previous.z }, { point.x, point.y + 0.4f * size, point.z }, 0.35f * size, glow);
            }
            previous = point;
        }
    }

    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, state->life, i, &part); ++i) {
        v3_f32 position = particle_spell_in_area(spell, part.hash, 0.1f + state->height * part.t);
        const f32 size = 0.3f + (state->size_end - 0.3f) * part.t;
        const f32 alpha = particle_spell_bell(part.t, 0.25f, 0.6f);
        if (i % 3 == 0) {
            particle_spell_pen(spell, 0.0f, 1.4f);
            particle_spell_glow(spell, { position.x, position.y + 0.8f * part.t, position.z }, 0.03f, alpha);
        } else {
            particle_spell_pen_lit(spell, state->color_end, 0.7f);
            particle_spell_put(spell, position, size, 0.55f * alpha);
        }
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, 0.7f);
}

inline
void particle_spell_light_rays(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_min(particle_spell_amount(spell), 64);

    // Same direction as the light of a high sun
    CONSTEXPR f32 SLANT = 0.35f;
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(spell->emitter->seed, i);
        const v3_f32 ground = particle_spell_in_area(spell, h);
        const f32 light = 0.65f + 0.35f * particle_wave(spell->time, state->blink * particle_spell_random(h, 1, 0.6f, 1.4f), particle_random(h, 6));
        particle_spell_pen(spell, particle_random(h, 7));
        particle_spell_segment(
            spell, { ground.x, -0.2f, ground.z }, { ground.x + SLANT * state->height, state->height, ground.z },
            state->size_start * particle_spell_random(h, 2, 0.4f, 1.0f), light, PARTICLE_SPRITE_STRIP
        );
        if (i < 2) {
            particle_spell_light(spell, { ground.x, 0.7f, ground.z }, light);
        }
    }

    // Dust in the light, brighter than the rays
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 12.0f, state->life, i, &part); ++i) {
        const f32 height = 0.7f * state->height * particle_random(part.hash, 5);
        v3_f32 position = particle_spell_in_area(spell, part.hash, height - 0.05f * part.age);
        position.x += SLANT * height + 0.2f * sinf(0.7f * part.age + 6.0f * particle_random(part.hash, 8));
        position.y = oms_max(position.y, 0.02f);
        position.z += 0.2f * sinf(0.5f * part.age + 6.0f * particle_random(part.hash, 9));
        particle_spell_pen(spell, 0.0f, 1.8f);
        particle_spell_glow(spell, position, state->size_end, 2.0f * particle_spell_bell(part.t, 0.25f, 0.3f));
    }
    particle_spell_leave(spell, 0.0f);
}

inline
void particle_spell_stones(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_min(particle_spell_amount(spell), 64);
    const f64 rounds = spell->time * (f64) state->turns;
    const f32 turn = (f32) (rounds - floor(rounds));
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(spell->emitter->seed, i);
        const f32 bob = particle_wave(spell->time, 0.22f, particle_random(h, 8));
        const v3_f32 position = particle_spell_at_angle(
            (turn + (f32) i / (f32) count) * OMS_TWO_PI_F32, spell->radius, state->height * particle_spell_random(h, 5, 0.6f, 1.1f) + 0.12f * bob
        );
        const f32 size = state->size_start * particle_spell_random(h, 1, 0.7f, 1.4f);
        const f32 light = 0.7f + 0.3f * particle_wave(spell->time, state->blink, particle_random(h, 9));

        // A flat stone + a smaller one below it
        const f32 spin = 0.02f * (f32) fmod(spell->time, 5000.0) * particle_spell_random(h, 2, 0.4f, 1.0f);
        particle_spell_pen_lit(spell, 0x7C7A80, 1.4f);
        particle_spell_cube(spell, position, size, h, spin, 1.0f);
        particle_spell_cube(spell, { position.x + 0.5f * size, position.y - 1.1f * size, position.z }, 0.45f * size, h + 1, -spin, 1.0f);

        // The rune looks to the outside
        const v3_f32 outside = particle_spell_at_angle((turn + (f32) i / (f32) count) * OMS_TWO_PI_F32, 1.0f, 0.0f);
        particle_spell_pen(spell, 0.3f, light);
        particle_spell_plane(
            spell, { position.x + 1.05f * size * outside.x, position.y, position.z + 1.05f * size * outside.z },
            outside, { 0.0f, 1.0f, 0.0f }, 1.1f * size, 0.0f, light, PARTICLE_SPRITE_RUNES
        );
        particle_spell_pen(spell, 1.0f, light);
        particle_spell_segment(spell, { position.x, 0.02f, position.z }, { position.x, position.y - size, position.z }, 0.6f * size, 0.35f * light, PARTICLE_SPRITE_PILLAR);
        particle_spell_light(spell, position, 0.4f * light);
    }

    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, 14.0f, state->life, i, &part); ++i) {
        const v3_f32 position = particle_spell_at_angle(
            particle_random(part.hash, 6) * OMS_TWO_PI_F32, spell->radius * particle_spell_random(part.hash, 7, 0.7f, 1.2f), state->height * part.t
        );
        particle_spell_pen(spell, part.t, 1.2f);
        particle_spell_glow(spell, position, state->size_end, particle_spell_bell(part.t, 0.2f, 0.5f));
    }
    particle_spell_leave(spell, 0.0f);
    particle_spell_pen(spell, 1.0f, 0.8f);
    particle_spell_circle(spell, PARTICLE_SPELL_GROUND, 1.2f * spell->radius, -turn, 0.0f, 0.7f, PARTICLE_SPRITE_RUNES);
}

inline
void particle_spell_black_hole(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const v3_f32 center = { 0.0f, state->height, 0.0f };
    const f32 core = state->size_start;
    const f64 rounds = spell->time * (f64) state->turns;
    const f32 turn = (f32) (rounds - floor(rounds));

    // Tilted disc
    static const v3_f32 NORMAL = { 0.0f, 0.866f, 0.5f };
    static const v3_f32 FORWARD = { 0.0f, -0.5f, 0.866f };
    static const v3_f32 SIDE = { 1.0f, 0.0f, 0.0f };
    f32 sin_a;
    f32 cos_a;
    SINCOSF(turn * OMS_TWO_PI_F32, sin_a, cos_a);
    const v3_f32 forward = {
        FORWARD.x * cos_a + SIDE.x * sin_a, FORWARD.y * cos_a + SIDE.y * sin_a, FORWARD.z * cos_a + SIDE.z * sin_a
    };
    particle_spell_pen(spell, 0.6f);
    particle_spell_plane(spell, center, NORMAL, forward, spell->radius, 0.0f, 0.8f, PARTICLE_SPRITE_SWIRL);
    particle_spell_pen(spell, 0.0f, 1.3f);
    particle_spell_plane(spell, center, NORMAL, forward, 1.7f * core, 0.0f, 0.9f, PARTICLE_SPRITE_RING);

    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, state->life, i, &part); ++i) {
        // Faster near the center
        const f32 distance = core + (1.5f * spell->radius - core) * powf(1.0f - part.t, 0.8f);
        const f32 angle = (particle_random(part.hash, 6) + 0.9f * part.t * part.t + 0.3f * part.t) * OMS_TWO_PI_F32;
        const f32 height = 0.25f * particle_spell_random(part.hash, 7, -1.0f, 1.0f) * (1.0f - part.t);
        SINCOSF(angle, sin_a, cos_a);
        const v3_f32 position = {
            center.x + (SIDE.x * sin_a + FORWARD.x * cos_a) * distance + NORMAL.x * height,
            center.y + (SIDE.y * sin_a + FORWARD.y * cos_a) * distance + NORMAL.y * height,
            center.z + (SIDE.z * sin_a + FORWARD.z * cos_a) * distance + NORMAL.z * height
        };
        const f32 stretch = 0.03f + 0.1f * part.t;
        particle_spell_leave(spell, 0.0f);
        particle_spell_pen(spell, 1.0f - part.t, 1.2f);
        particle_spell_line(
            spell, position,
            { (SIDE.x * cos_a - FORWARD.x * sin_a) * stretch, (SIDE.y * cos_a - FORWARD.y * sin_a) * stretch, (SIDE.z * cos_a - FORWARD.z * sin_a) * stretch },
            state->size_end, particle_spell_ramp(part.t, 0.0f, 0.2f), PARTICLE_FLAG_FLAME
        );
    }

    // The bright border is behind the black sphere
    particle_spell_pen(spell, 0.0f, 0.9f);
    particle_spell_put(spell, center, 1.9f * core, 0.9f);
    for (int32 i = 0; i < 3; ++i) {
        spell->pen[i] = 0.0f;
    }
    spell->pen_flags = 0;
    Particle* const sphere = particle_spell_put(spell, center, core, 2.0f, PARTICLE_FLAG_SOLID);
    if (sphere) {
        // The particles are sorted by their distance
        for (int32 i = 0; i < 3; ++i) {
            sphere->position[i] += 0.02f * (spell->camera[i] - sphere->position[i]);
        }
    }
    particle_spell_light(spell, { 0.0f, 0.4f * state->height, 0.0f }, 0.8f);
}

inline
void particle_spell_whirlwind(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart part;
    for (int32 i = 0; particle_spell_stream(spell, 1, state->rate, state->life, i, &part); ++i) {
        const f32 level = part.t;
        const f32 radius = spell->radius * (0.12f + 0.88f * powf(level, 1.4f)) * particle_spell_random(part.hash, 7, 0.8f, 1.05f);

        // The foot turns faster, the whole funnel sways
        const f32 angle = (particle_random(part.hash, 6) + state->turns * part.age * (1.8f - level)) * OMS_TWO_PI_F32;
        const f32 sway = 0.18f * spell->radius * level;
        const v3_f32 position = particle_spell_at_angle(angle, radius, 0.05f + state->height * level);
        const v3_f32 moved = {
            position.x + sway * particle_wave(spell->time, 0.31f, 0.6f * level), position.y,
            position.z + sway * particle_wave(spell->time, 0.23f, 0.6f * level + 0.3f)
        };
        if (i % 9 == 0) {
            particle_spell_pen_lit(spell, 0x7C6A50);
            particle_spell_cube(spell, moved, 0.035f * particle_spell_random(part.hash, 1, 0.6f, 1.5f), part.hash, 2.0f * part.age, 1.0f);
        } else {
            particle_spell_pen(spell, particle_random(part.hash, 8));
            particle_spell_put(
                spell, moved, state->size_start + (state->size_end - state->size_start) * level, particle_spell_bell(level, 0.08f, 0.35f)
            );
        }
    }
    particle_spell_leave(spell, 0.0f);

    // Ribbons of wind around the funnel
    for (int32 ribbon = 0; ribbon < 3; ++ribbon) {
        v3_f32 previous = {};
        const f64 rounds = spell->time * (f64) state->turns;
        const f32 turn = (f32) (rounds - floor(rounds)) + (f32) ribbon / 3.0f;
        for (int32 k = 0; k <= 26; ++k) {
            const f32 level = (f32) k / 26.0f;
            const f32 sway = 0.18f * spell->radius * level;
            v3_f32 point = particle_spell_at_angle(
                (turn - 1.3f * level) * OMS_TWO_PI_F32, 1.08f * spell->radius * (0.12f + 0.88f * powf(level, 1.4f)), 0.05f + state->height * level
            );
            point.x += sway * particle_wave(spell->time, 0.31f, 0.6f * level);
            point.z += sway * particle_wave(spell->time, 0.23f, 0.6f * level + 0.3f);
            if (k > 0) {
                particle_spell_pen(spell, 0.0f, 1.3f);
                particle_spell_segment(spell, previous, point, 0.06f, 0.6f * particle_spell_bell(level, 0.1f, 0.4f));
            }
            previous = point;
        }
    }

    // Dust at the foot
    for (int32 i = 0; particle_spell_stream(spell, 2, 14.0f, 0.9f, i, &part); ++i) {
        const f32 size = 0.18f + 0.2f * part.t;
        particle_spell_pen(spell, 1.0f);
        particle_spell_put(
            spell, particle_spell_at_angle((particle_random(part.hash, 6) + 0.4f * part.t) * OMS_TWO_PI_F32, 0.3f + 0.6f * spell->radius * part.t, 0.8f * size),
            size, 0.7f * particle_spell_bell(part.t, 0.15f, 0.6f)
        );
    }
    particle_spell_leave(spell, 0.0f);
}

inline
void particle_spell_hit(ParticleSpell* const spell) NO_EXCEPT
{
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    const v3_f32 point = { 0.0f, spell->state->height, 0.0f };
    const f32 flash = particle_spell_ramp(cast.t, 0.0f, 0.35f);
    const f32 ring = particle_spell_ramp(cast.t, 0.0f, 0.7f);
    const f32 turn = particle_random(cast.hash, 6) * OMS_PI_F32;
    particle_spell_pen(spell, 0.0f, 1.5f);
    particle_spell_sprite(spell, point, 0.9f * (0.6f + 0.4f * flash), turn, 1.0f - flash, PARTICLE_SPRITE_STAR);
    particle_spell_sprite(spell, point, 0.5f, turn + 0.785f, 1.0f - flash, PARTICLE_SPRITE_STAR);
    particle_spell_pen(spell, 1.0f, 1.3f);
    particle_spell_glow(spell, point, 0.35f, 1.0f - flash);

    // Two rings, one of them is always visible
    const f32 size = 0.15f + 0.75f * particle_spell_ease(ring);
    particle_spell_plane(spell, point, { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f }, size, 0.0f, 0.8f * (1.0f - ring), PARTICLE_SPRITE_RING);
    particle_spell_plane(spell, point, { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, size, 0.0f, 0.8f * (1.0f - ring), PARTICLE_SPRITE_RING);
    particle_spell_sparks(spell, point, cast.hash, particle_spell_amount(spell), spell->state->speed, cast.age, spell->state->life);
    particle_spell_light(spell, point, 1.0f - ring);
}

inline
void particle_spell_orbit(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const int32 count = oms_min(particle_spell_amount(spell), 32);
    const f64 rounds = spell->time * (f64) state->turns;
    const f32 turn = (f32) (rounds - floor(rounds));
    const f32 size = state->size_start;
    CONSTEXPR int32 PARTS = 12;
    for (int32 i = 0; i < count; ++i) {
        const f32 place = turn + (f32) i / (f32) count;
        v3_f32 previous = {};
        for (int32 k = 0; k <= PARTS; ++k) {
            const f32 t = (f32) k / (f32) PARTS;
            const f32 behind = place - state->turns * state->life * t;
            const v3_f32 point = particle_spell_at_angle(
                behind * OMS_TWO_PI_F32, spell->radius, state->height + 0.15f * sinf(2.0f * behind * OMS_TWO_PI_F32)
            );
            if (k > 0) {
                particle_spell_pen(spell, t);
                const bool has_trail = state->variant != PARTICLE_ORBIT_BONES && state->variant != PARTICLE_ORBIT_LEAVES;
                particle_spell_segment(spell, previous, point, 0.55f * size * (1.0f - 0.8f * t), has_trail ? 0.75f * (1.0f - t) : 0.0f);
                if (k == 2 && state->variant == PARTICLE_ORBIT_SHARDS) {
                    // The shard points forwards
                    const v3_f32 tip = particle_spell_at_angle(
                        (place + 0.05f) * OMS_TWO_PI_F32, spell->radius, state->height + 0.15f * sinf(2.0f * (place + 0.05f) * OMS_TWO_PI_F32)
                    );
                    particle_spell_pen(spell, 0.3f, 0.6f);
                    particle_spell_segment(spell, point, tip, 0.7f * size, 1.0f, PARTICLE_SPRITE_SPIKE);
                }
            } else if (state->variant >= PARTICLE_ORBIT_SKULLS) {
                const v3_f32 ahead = particle_spell_at_angle((place + 0.02f) * OMS_TWO_PI_F32, spell->radius, point.y);
                const v3_f32 way = { ahead.x - point.x, 0.0f, ahead.z - point.z };
                const f32 length = 1.0f / sqrtf(way.x * way.x + way.z * way.z);
                switch (state->variant) {
                    case PARTICLE_ORBIT_SKULLS: {
                            particle_spell_pen(spell, 0.6f);
                            particle_spell_glow(spell, point, 2.0f * size, 0.5f);
                            particle_spell_pen(spell, 0.1f);
                            particle_spell_sprite(spell, point, 1.6f * size, 0.0f, 1.0f, PARTICLE_SPRITE_SKULL);
                        } break;
                    case PARTICLE_ORBIT_SWORDS: {
                            // They point downwards
                            particle_spell_pen(spell, 0.2f, 0.6f);
                            spell->pen_flags = 0;
                            particle_spell_segment(
                                spell, { point.x, point.y + 0.45f, point.z }, { point.x, point.y - 0.45f, point.z }, 0.13f, 1.0f, PARTICLE_SPRITE_SWORD
                            );
                        } break;
                    case PARTICLE_ORBIT_BONES: {
                            f32 sin_a;
                            f32 cos_a;
                            SINCOSF(9.0f * place, sin_a, cos_a);
                            const f32 half = 0.28f * length * cos_a;
                            particle_spell_pen_lit(spell, state->color_start);
                            particle_spell_segment(
                                spell, { point.x - way.x * half, point.y - 0.28f * sin_a, point.z - way.z * half },
                                { point.x + way.x * half, point.y + 0.28f * sin_a, point.z + way.z * half }, 0.09f, 1.0f, PARTICLE_SPRITE_BONE
                            );
                        } break;
                    case PARTICLE_ORBIT_LEAVES: {
                            for (int32 n = 0; n < 6; ++n) {
                                const uint32 h = particle_spell_hash(spell->emitter->seed, i * 8 + n);
                                const f32 spin = 3.0f * (f32) (rounds - floor(rounds)) * OMS_TWO_PI_F32 + (f32) n;
                                particle_spell_pen_lit(spell, n & 1 ? state->color_start : state->color_end);
                                Particle* const leaf = particle_spell_put(
                                    spell, particle_spell_at_angle(
                                        (place - 0.035f * (f32) n) * OMS_TWO_PI_F32, spell->radius * particle_spell_random(h, 1, 0.85f, 1.15f),
                                        point.y + particle_spell_random(h, 2, -0.25f, 0.25f)
                                    ), 0.11f, 1.0f, PARTICLE_FLAG_LEAF
                                );
                                if (leaf) {
                                    leaf->params[0] = place * OMS_TWO_PI_F32 + 1.57f;
                                    leaf->params[2] = 0.4f * sinf(spin);
                                    leaf->params[3] = spin;
                                }
                            }
                        } break;
                    default: {
                            particle_spell_pen(spell, 0.8f, 1.2f);
                            particle_spell_glow(spell, point, 1.5f * size, 0.9f);
                            particle_spell_bolt(
                                spell, point, particle_spell_at_angle((place + 1.0f / (f32) count) * OMS_TWO_PI_F32, spell->radius, point.y),
                                particle_spell_hash(spell->emitter->seed, i), 0.02f, 0.9f
                            );
                        } break;
                }
            } else if (state->variant == PARTICLE_ORBIT_FIREBALLS) {
                particle_spell_pen(spell, 0.7f);
                particle_spell_flame(spell, point, 1.5f * size, 0.8f);
                particle_spell_pen(spell, 0.0f, 1.4f);
                particle_spell_flame(spell, point, 0.9f * size, 1.0f);
            } else if (state->variant == PARTICLE_ORBIT_STARS) {
                particle_spell_pen(spell, 0.2f, 1.3f);
                particle_spell_sprite(spell, point, 1.7f * size, 4.0f * turn * OMS_TWO_PI_F32, 1.0f, PARTICLE_SPRITE_STAR);
            }
            previous = point;
        }
        if (i < 6 && state->variant != PARTICLE_ORBIT_BONES && state->variant != PARTICLE_ORBIT_LEAVES) {
            particle_spell_light(spell, particle_spell_at_angle(place * OMS_TWO_PI_F32, spell->radius, state->height), 0.7f);
        }
    }

    // Sparks fall off the fireballs
    ParticleSpellPart part;
    for (int32 i = 0; state->variant == PARTICLE_ORBIT_FIREBALLS && particle_spell_stream(spell, 1, 30.0f, 0.6f, i, &part); ++i) {
        const f64 past = rounds - (f64) (state->turns * part.age);
        const f32 place = (f32) (past - floor(past)) + (f32) (i % count) / (f32) count;
        v3_f32 position = particle_spell_at_angle(place * OMS_TWO_PI_F32, spell->radius, state->height - 1.2f * part.age * part.age);
        position.x += 0.1f * particle_spell_random(part.hash, 7, -1.0f, 1.0f);
        position.z += 0.1f * particle_spell_random(part.hash, 8, -1.0f, 1.0f);
        particle_spell_pen(spell, part.t);
        particle_spell_flame(spell, position, state->size_end, 1.0f - part.t);
    }
    particle_spell_leave(spell, 0.0f);
}

inline
void particle_spell_smite(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    // Circle of light, then the ray
    CONSTEXPR f32 START = 0.3f;
    const f32 warning = particle_spell_ramp(cast.t, 0.0f, START);
    const f32 ray = (cast.t - START) / (1.0f - START);
    if (ray < 0.0f) {
        particle_spell_pen(spell, 1.0f);
        particle_spell_circle(spell, PARTICLE_SPELL_GROUND, spell->radius, 0.2f * warning, 0.0f, warning, PARTICLE_SPRITE_RUNES);
        particle_spell_segment(spell, { 0.0f, state->height, 0.0f }, {}, 0.1f, 0.6f * warning, PARTICLE_SPRITE_PILLAR);
        particle_spell_light(spell, { 0.0f, 0.5f, 0.0f }, 0.3f * warning);

        return;
    }

    const f32 age = ray * (1.0f - START) * state->life;
    const f32 strength = 1.0f - particle_spell_ramp(ray, 0.2f, 0.7f);
    const f32 width = 0.55f * spell->radius * (0.3f + 0.7f * strength) * particle_spell_ramp(age, 0.0f, 0.05f);
    particle_spell_pen(spell, 1.0f, 1.1f);
    particle_spell_segment(spell, { 0.0f, -0.1f, 0.0f }, { 0.0f, state->height, 0.0f }, width, strength);
    particle_spell_pen(spell, 0.0f, 1.1f);
    particle_spell_segment(spell, { 0.0f, -0.1f, 0.0f }, { 0.0f, state->height, 0.0f }, 0.4f * width, strength);

    for (int32 i = 0; i < 2; ++i) {
        const f32 wave = particle_spell_ramp(age, 0.12f * (f32) i, 0.12f * (f32) i + 0.5f);
        if (wave > 0.0f) {
            particle_spell_pen(spell, 0.5f);
            particle_spell_circle(
                spell, (2.0f + (f32) i) * PARTICLE_SPELL_GROUND, 0.1f + 1.6f * spell->radius * particle_spell_ease(wave), 0.0f, 0.0f,
                1.0f - wave, PARTICLE_SPRITE_RING
            );
        }
    }
    particle_spell_pen(spell, 0.7f);
    particle_spell_circle(spell, PARTICLE_SPELL_GROUND, spell->radius, particle_random(cast.hash, 1), 1.0f, 1.0f - ray, PARTICLE_SPRITE_CRACKS);
    particle_spell_sparks(spell, { 0.0f, 0.2f, 0.0f }, cast.hash, particle_spell_amount(spell), state->speed, age, 0.8f);

    // Stars that rise afterwards
    for (int32 i = 0; i < particle_spell_amount(spell); ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i);
        const v3_f32 position = particle_spell_in_area(spell, h, 0.05f + 1.6f * ray * particle_spell_random(h, 5, 0.3f, 1.0f));
        particle_spell_pen(spell, ray, 1.2f);
        particle_spell_sprite(spell, position, 2.0f * state->size_start, 0.0f, particle_spell_bell(ray, 0.1f, 0.5f), PARTICLE_SPRITE_STAR);
    }
    particle_spell_light(spell, { 0.0f, 1.0f, 0.0f }, 0.2f * (1.0f - ray) + 1.3f * strength);
}

inline
void particle_spell_summon(ParticleSpell* const spell) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    ParticleSpellPart cast;
    if (!particle_spell_cast(spell, &cast)) {
        return;
    }

    // The circles rise one after another out of the first one, then everything flashes up
    CONSTEXPR f32 FLASH = 0.78f;
    const f32 end = 1.0f - particle_spell_ramp(cast.t, FLASH, 1.0f);
    CONSTEXPR int32 CIRCLES = 4;
    for (int32 i = 0; i < CIRCLES; ++i) {
        const f32 appear = particle_spell_ease(particle_spell_ramp(cast.t, 0.13f * (f32) i, 0.13f * (f32) i + 0.18f));
        if (appear <= 0.0f) {
            continue;
        }

        const f32 level = (f32) i / (f32) (CIRCLES - 1);
        particle_spell_pen(spell, level, cast.t > FLASH ? 1.6f : 1.0f);
        particle_spell_circle(
            spell, PARTICLE_SPELL_GROUND + state->height * level * appear,
            spell->radius * (1.0f - 0.55f * level) * (0.6f + 0.4f * appear),
            (i & 1 ? -1.0f : 1.0f) * state->turns * cast.age * (1.0f + (f32) i), 0.0f, appear * end, PARTICLE_SPRITE_RUNES
        );
    }

    // Everything flows into the center
    const int32 count = particle_spell_amount(spell, 2.0f);
    for (int32 i = 0; i < count; ++i) {
        const uint32 h = particle_spell_hash(cast.hash, i);
        const f32 start = 0.7f * state->life * (f32) i / (f32) count;
        const f32 t = (cast.age - start) / 0.9f;
        if (t < 0.0f || t >= 1.0f) {
            continue;
        }

        const f32 level = 0.45f * state->height;
        const v3_f32 position = particle_spell_at_angle(
            (particle_random(h, 6) + 0.35f * t) * OMS_TWO_PI_F32, 1.1f * spell->radius * (1.0f - t), 0.05f + level * t * t
        );
        particle_spell_pen(spell, t, 1.2f);
        particle_spell_glow(spell, position, state->size_start, particle_spell_ramp(t, 0.0f, 0.2f));
    }

    const f32 grow = particle_spell_ramp(cast.t, 0.2f, FLASH);
    const v3_f32 center = { 0.0f, 0.45f * state->height, 0.0f };
    particle_spell_pen(spell, 1.0f);
    particle_spell_glow(spell, center, 0.5f * grow, 0.8f * end);
    particle_spell_pen(spell, 0.0f, 1.4f);
    particle_spell_glow(spell, center, 0.25f * grow, end);
    if (cast.t > FLASH) {
        const f32 flash = particle_spell_ramp(cast.t, FLASH, 0.9f);
        particle_spell_sprite(spell, center, 2.0f, 0.4f * flash, 1.0f - flash, PARTICLE_SPRITE_STAR);
        particle_spell_pen(spell, 0.8f, 1.2f);
        particle_spell_segment(spell, {}, { 0.0f, 2.0f * state->height, 0.0f }, 0.5f * spell->radius * end, end, PARTICLE_SPRITE_PILLAR);
        particle_spell_sparks(spell, center, cast.hash, 40, 4.5f, cast.age - FLASH * state->life, 0.8f);
    }
    particle_spell_light(spell, center, 0.3f + 0.5f * grow * end + (cast.t > FLASH ? end : 0.0f));
}

#include "ParticleSkill.h"
#include "ParticleSkillShape.h"

/**
 * Creates everything of a spell
 *
 * @param ParticleSpell*            spell   Spell with its output
 * @param const ParticleEmitter*    emitter Emitter (PARTICLE_SPELL_BITS) with prepared settings (particle_emitter_state_prepare)
 * @param const f32*                camera  Camera position
 * @param f64                       time    Time [s]
 *
 * @return void
 */
inline
void particle_spell_create(
    ParticleSpell* const __restrict spell, const ParticleEmitter* const __restrict emitter, const f32 camera[3], f64 time
) NO_EXCEPT
{
    const ParticleEmitterState* const state = &emitter->state;
    spell->fade = particle_emitter_fade(emitter, camera);
    if (spell->fade <= 0.0f || state->rate <= 0.0f || state->life <= 0.0f || (emitter->is_once && time < emitter->start)) {
        return;
    }

    spell->emitter = emitter;
    spell->camera = camera;
    spell->state = state;
    spell->rotation = { emitter->rotation[0], emitter->rotation[1], emitter->rotation[2], emitter->rotation[3] };
    spell->radius = oms_max(state->area == PARTICLE_AREA_BOX ? 0.5f * oms_min(state->width, state->depth) : state->spread, 0.01f);
    spell->size = state->kind == PARTICLE_SKILL ? particle_skill_scale(state) : 1.0f;
    spell->time = emitter->is_once ? time - emitter->start : time;

    f32 color[4];
    srgb_color_to_linear(state->color_start, color);
    memcpy(spell->colors[0], color, sizeof(spell->colors[0]));
    srgb_color_to_linear(state->color_end, color);
    memcpy(spell->colors[1], color, sizeof(spell->colors[1]));

    switch (state->kind) {
        case PARTICLE_SLASH: particle_spell_slash(spell); break;
        case PARTICLE_PROJECTILE: particle_spell_projectile(spell); break;
        case PARTICLE_BEAM: particle_spell_beam(spell); break;
        case PARTICLE_SHIELD: particle_spell_shield(spell); break;
        case PARTICLE_WARNING: {
                particle_spell_warning(spell);
                if (state->affinity) {
                    particle_spell_warning_affinity(spell);
                }
            } break;
        case PARTICLE_SHOCKWAVE: particle_spell_shockwave(spell); break;
        case PARTICLE_SPIKES: particle_spell_spikes(spell); break;
        case PARTICLE_METEOR: particle_spell_meteor(spell); break;
        case PARTICLE_ARROW_RAIN: particle_spell_arrow_rain(spell); break;
        case PARTICLE_AURA: particle_spell_aura(spell); break;
        case PARTICLE_STATUS: particle_spell_status(spell); break;
        case PARTICLE_LOOT: particle_spell_loot(spell); break;
        case PARTICLE_LEVEL_UP: particle_spell_level_up(spell); break;
        case PARTICLE_TELEPORT: particle_spell_teleport(spell); break;
        case PARTICLE_DEATH: particle_spell_death(spell); break;
        case PARTICLE_GATHERING: particle_spell_gathering(spell); break;
        case PARTICLE_GLITTER: particle_spell_glitter(spell); break;
        case PARTICLE_WISPS: particle_spell_wisps(spell); break;
        case PARTICLE_AURORA: particle_spell_aurora(spell); break;
        case PARTICLE_SHOOTING_STARS: particle_spell_shooting_stars(spell); break;
        case PARTICLE_CORRUPTION: particle_spell_corruption(spell); break;
        case PARTICLE_LIGHT_RAYS: particle_spell_light_rays(spell); break;
        case PARTICLE_STONES: particle_spell_stones(spell); break;
        case PARTICLE_BLACK_HOLE: particle_spell_black_hole(spell); break;
        case PARTICLE_WHIRLWIND: particle_spell_whirlwind(spell); break;
        case PARTICLE_HIT: particle_spell_hit(spell); break;
        case PARTICLE_ORBIT: particle_spell_orbit(spell); break;
        case PARTICLE_SMITE: particle_spell_smite(spell); break;
        case PARTICLE_SUMMON: particle_spell_summon(spell); break;
        case PARTICLE_SKILL: {
                if (state->shape && state->shape < PARTICLE_SHAPE_COUNT) {
                    particle_spell_skill_shape(spell);
                } else {
                    particle_spell_skill_own(spell);
                }
            } break;
        default: break;
    }
}

/**
 * Calculates the particles of a spell
 *
 * @param const ParticleEmitter*    emitter Emitter (PARTICLE_SPELL_BITS)
 * @param const f32*                camera  Camera position
 * @param f64                       time    Time [s]
 * @param Particle*                 out     Output
 * @param int32                     max     Max. particles
 *
 * @return int32 Number of particles
 */
inline
int32 particle_spell_particles(
    const ParticleEmitter* const __restrict emitter, const f32 camera[3], f64 time, Particle* const __restrict out, int32 max
) NO_EXCEPT
{
    ParticleSpell spell = {};
    spell.out = out;
    spell.max = max;
    ParticleEmitter prepared = *emitter;
    particle_emitter_state_prepare(&prepared.state);
    particle_spell_create(&spell, &prepared, camera, time);

    return spell.count;
}

/**
 * Lights of a spell
 *
 * @param const ParticleEmitter*    emitter Emitter (PARTICLE_SPELL_BITS)
 * @param const f32*                camera  Camera position
 * @param f64                       time    Time [s]
 * @param EmitterLight*             lights  Output
 *
 * @return int32 Number of lights
 */
inline
int32 particle_spell_lights(
    const ParticleEmitter* const __restrict emitter, const f32 camera[3], f64 time, EmitterLight lights[PARTICLE_EMITTER_LIGHTS_MAX]
) NO_EXCEPT
{
    ParticleSpell spell = {};
    spell.lights = lights;
    ParticleEmitter prepared = *emitter;
    particle_emitter_state_prepare(&prepared.state);
    particle_spell_create(&spell, &prepared, camera, time);

    return spell.light_count;
}

/**
 * Light of a large spell that reaches the scenery around it
 *
 * It follows the lights of the parts: it is as bright as the brightest one -> it flashes with the impact of the spell
 *
 * @param const ParticleEmitter*    emitter Emitter
 * @param const EmitterLight*       lights  Lights of the parts (particle_spell_lights)
 * @param int32                     count   Number of lights
 * @param EmitterLight*             light   Output
 *
 * @return bool false = the spell is dark or only lights up its close surroundings
 */
inline
bool particle_spell_scenery_light(
    const ParticleEmitter* const __restrict emitter,
    const EmitterLight* const __restrict lights, int32 count,
    EmitterLight* const __restrict light
) NO_EXCEPT
{
    const f32 reach = oms_min(
        particle_spell_light_reach(emitter->state.kind, emitter->state.variant, emitter->state.kind == PARTICLE_SKILL ? emitter->state.affinity : 0)
            * emitter->scale * (emitter->state.kind == PARTICLE_SKILL ? oms_clamp(sqrtf(particle_skill_scale(&emitter->state)), 0.5f, 2.0f) : 1.0f),
        PARTICLE_SPELL_SCENERY_REACH_MAX
    );
    if (reach <= 0.0f) {
        return false;
    }

    // The average position doesn't jump if another part becomes the brightest one
    f32 position[3] = {};
    f32 sum = 0.0f;
    f32 brightest = 0.0f;
    int32 index = 0;
    for (int32 i = 0; i < count; ++i) {
        const f32 brightness = lights[i].color[0] + lights[i].color[1] + lights[i].color[2];
        for (int32 j = 0; j < 3; ++j) {
            position[j] += lights[i].position[j] * brightness;
        }
        sum += brightness;

        if (brightness > brightest) {
            brightest = brightness;
            index = i;
        }
    }

    if (sum <= 0.0f) {
        return false;
    }

    light->softness = PARTICLE_SPELL_SCENERY_AREA * PARTICLE_SPELL_SCENERY_AREA * reach * reach;
    light->range = reach;
    for (int32 j = 0; j < 3; ++j) {
        light->position[j] = position[j] / sum;

        // The shaders divide by 1 + softness
        light->color[j] = lights[index].color[j] * PARTICLE_SPELL_SCENERY_BRIGHTNESS * (1.0f + light->softness);
    }
    light->position[1] += PARTICLE_SPELL_SCENERY_HEIGHT * reach;

    return true;
}

#endif
