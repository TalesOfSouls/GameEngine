/**
 * Time of the spells: casts, loose particles, progress of a part
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SPELL_PARTICLE_SPELL_TIME_H
#define COMS_PARTICLE_SPELL_PARTICLE_SPELL_TIME_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../../utils/RandomUtils.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../ParticleEmitterStateUtils.h"
#include "../ParticleEmitterUtils.h"
#include "ParticleSpell.h"
#include "ParticleSpellDraw.h"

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
    ParticleSpell* const __restrict spell,
    uint32 stream,
    f32 rate,
    f32 life,
    int32 index,
    ParticleSpellPart* const __restrict part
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
    part->number = (uint32) number;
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
bool particle_spell_cast(
    const ParticleSpell* const __restrict spell,
    ParticleSpellPart* const __restrict cast
) NO_EXCEPT
{
    const ParticleEmitterState* const state = spell->state;
    const f64 interval = (f64) oms_max(state->burst, state->life);
    const f64 number = spell->emitter->is_once ? 0.0 : particle_cast_number(state, spell->time);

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

// Random position in the circle of the area
inline
v3_f32 particle_spell_in_area(const ParticleSpell* const spell, uint32 hash, f32 height = 0.0f) NO_EXCEPT
{
    return vec3_cylindrical(
        particle_random(hash, 4) * OMS_TWO_PI_F32,
        spell->radius * sqrtf(particle_random(hash, 3)),
        height
    );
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

#endif
