/**
 * Element of every skill
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_ELEMENT_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_ELEMENT_H

#include "../../stdlib/Stdlib.h"
#include "../ParticleEmitterState.h"
#include "ParticleAffinity.h"
#include "ParticleAffinityLook.h"
#include "ParticleElement.h"
#include "ParticleSkill.h"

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

// What the parts of a skill consist of (ParticleElement)
FORCE_INLINE
int32 particle_skill_element(const ParticleEmitterState* const state) NO_EXCEPT
{
    return state->affinity && state->affinity < PARTICLE_AFFINITY_COUNT
        ? PARTICLE_AFFINITY_LOOKS[state->affinity].element
        : PARTICLE_SKILL_ELEMENTS[state->variant];
}

#endif
