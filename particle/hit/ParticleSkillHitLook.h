/**
 * Hit areas of the skills without a shape
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_HIT_PARTICLE_SKILL_HIT_LOOK_H
#define COMS_PARTICLE_HIT_PARTICLE_SKILL_HIT_LOOK_H

#include "../../stdlib/Stdlib.h"
#include "../skill/ParticleSkill.h"
#include "ParticleHitAreaKind.h"

// Area of the own effect of a skill, all skills that aren't in the list hit a circle with the radius of their spread
struct ParticleSkillHitLook {
    // @type ParticleSkill
    byte skill;

    // Circle = at the end of the way of the skill
    // @type ParticleHitAreaKind
    byte kind;

    // Factor of the spread, 0 = the height of the settings is the length of the skill
    f32 length;

    // Cone: half of its angle [rad], line + wall: factor of the spread
    f32 width;
};

static CONSTEXPR ParticleSkillHitLook PARTICLE_SKILL_HIT_LOOKS[] = {
    {PARTICLE_SKILL_THORN_LASH, PARTICLE_HIT_AREA_CONE, 0.0f, 1.2f},
    {PARTICLE_SKILL_GRAPPLE, PARTICLE_HIT_AREA_LINE, 0.0f, 1.2f},
    {PARTICLE_SKILL_FISSURE, PARTICLE_HIT_AREA_LINE, 0.0f, 2.1f},
    {PARTICLE_SKILL_GROUND_SLAM, PARTICLE_HIT_AREA_CONE, 0.0f, 0.5f},
    {PARTICLE_SKILL_BOULDER, PARTICLE_HIT_AREA_LINE, 0.0f, 2.0f},
    {PARTICLE_SKILL_STONE_WALL, PARTICLE_HIT_AREA_WALL, 2.0f, 0.4f},
    {PARTICLE_SKILL_ICE_WALL, PARTICLE_HIT_AREA_WALL, 2.0f, 0.5f},
    {PARTICLE_SKILL_FROZEN_ORB, PARTICLE_HIT_AREA_LINE, 0.0f, 9.7f},
    {PARTICLE_SKILL_FROST_BREATH, PARTICLE_HIT_AREA_CONE, 0.0f, 0.4f},
    {PARTICLE_SKILL_TIDAL_WAVE, PARTICLE_HIT_AREA_LINE, 0.0f, 2.0f},
    {PARTICLE_SKILL_FLAME_BREATH, PARTICLE_HIT_AREA_CONE, 0.0f, 0.4f},
    {PARTICLE_SKILL_FIRE_WALL, PARTICLE_HIT_AREA_WALL, 2.0f, 0.4f},
    {PARTICLE_SKILL_PHOENIX, PARTICLE_HIT_AREA_LINE, 0.0f, 1.8f},
    {PARTICLE_SKILL_CHAIN_LIGHTNING, PARTICLE_HIT_AREA_LINE, 0.0f, 2.0f},
    {PARTICLE_SKILL_BALL_LIGHTNING, PARTICLE_HIT_AREA_LINE, 0.0f, 5.0f},
    {PARTICLE_SKILL_MISSILES, PARTICLE_HIT_AREA_LINE, 0.0f, 1.7f},
    {PARTICLE_SKILL_CLAWS, PARTICLE_HIT_AREA_CONE, 1.9f, 0.45f},
    {PARTICLE_SKILL_FLURRY, PARTICLE_HIT_AREA_CONE, 1.2f, 0.45f},
    {PARTICLE_SKILL_DASH, PARTICLE_HIT_AREA_LINE, 0.0f, 2.0f},
    {PARTICLE_SKILL_BOOMERANG, PARTICLE_HIT_AREA_LINE, 0.0f, 2.0f},
    {PARTICLE_SKILL_GUST, PARTICLE_HIT_AREA_LINE, 0.0f, 2.8f},
    {PARTICLE_SKILL_BALLISTA, PARTICLE_HIT_AREA_LINE, 0.0f, 1.3f},
    {PARTICLE_SKILL_EXPLOSIVE_ARROW, PARTICLE_HIT_AREA_CIRCLE, 0.0f, 0.0f},
    {PARTICLE_SKILL_ROLLING_MAGMA, PARTICLE_HIT_AREA_LINE, 0.0f, 1.4f},
    {PARTICLE_SKILL_DEATH_GRIP, PARTICLE_HIT_AREA_LINE, 0.0f, 1.0f},
    {PARTICLE_SKILL_EYE_BEAM, PARTICLE_HIT_AREA_CONE, 0.0f, 0.6f},
    {PARTICLE_SKILL_DEEP_BREATH, PARTICLE_HIT_AREA_LINE, 0.0f, 2.0f},
    {PARTICLE_SKILL_KEG_SMASH, PARTICLE_HIT_AREA_CIRCLE, 0.0f, 0.0f},
    {PARTICLE_SKILL_CHAOS_BOLT, PARTICLE_HIT_AREA_CIRCLE, 0.0f, 0.0f},
};

/**
 * Area of the own effect of a skill
 *
 * @param int32 skill ParticleSkill
 *
 * @return const ParticleSkillHitLook* NULL = circle around the position of the skill
 */
inline
const ParticleSkillHitLook* particle_skill_hit_look(int32 skill) NO_EXCEPT
{
    for (int32 i = 0; i < (int32) ARRAY_COUNT(PARTICLE_SKILL_HIT_LOOKS); ++i) {
        if (PARTICLE_SKILL_HIT_LOOKS[i].skill == skill) {
            return &PARTICLE_SKILL_HIT_LOOKS[i];
        }
    }

    return NULL;
}

#endif
