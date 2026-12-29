/**
 * Creates the own effect of a skill
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_CREATE_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_CREATE_H

#include "../../stdlib/Stdlib.h"
#include "../../math/matrix/Matrix.h"
#include "../ParticleConfig.h"
#include "../ParticleEmitterMotion.h"
#include "../ParticleEmitterState.h"
#include "../shape/ParticleShapeCast.h"
#include "../shape/ParticleShapePart.h"
#include "../shape/ParticleShapeProjectile.h"
#include "../spell/ParticleSpell.h"
#include "../spell/ParticleSpellDraw.h"
#include "../spell/ParticleSpellTime.h"
#include "ParticleElement.h"
#include "ParticleSkill.h"
#include "ParticleSkillArcane.h"
#include "ParticleSkillBind.h"
#include "ParticleSkillDraw.h"
#include "ParticleSkillEarth.h"
#include "ParticleSkillElement.h"
#include "ParticleSkillFire.h"
#include "ParticleSkillHoly.h"
#include "ParticleSkillIce.h"
#include "ParticleSkillLightning.h"
#include "ParticleSkillLook.h"
#include "ParticleSkillNature.h"
#include "ParticleSkillPlace.h"
#include "ParticleSkillShadow.h"
#include "ParticleSkillSummon.h"
#include "ParticleSkillUtils.h"
#include "ParticleSkillWater.h"
#include "ParticleSkillWeapon.h"

/**
 * Creates the particles + lights of a skill
 *
 * @param ParticleSpell* spell Spell (PARTICLE_SKILL)
 *
 * @return void
 */
inline
void particle_spell_skill(ParticleSpell* const spell) NO_EXCEPT
{
    ParticleSpellPart part;
    if (!particle_spell_cast(spell, &part)) {
        return;
    }

    const ParticleSpellPart* const cast = &part;
    switch (spell->state->variant) {
        case PARTICLE_SKILL_ENTANGLE: particle_skill_entangle(spell, cast); break;
        case PARTICLE_SKILL_ENSNARE: particle_skill_ensnare(spell, cast); break;
        case PARTICLE_SKILL_WEB: particle_skill_web(spell, cast); break;
        case PARTICLE_SKILL_TENTACLES: particle_skill_tentacles(spell, cast); break;
        case PARTICLE_SKILL_THORN_LASH: particle_skill_lash(spell, cast); break;
        case PARTICLE_SKILL_CHAINS: particle_skill_chains(spell, cast); break;
        case PARTICLE_SKILL_GRAPPLE: particle_skill_grapple(spell, cast); break;
        case PARTICLE_SKILL_HANDS: particle_skill_hands(spell, cast); break;
        case PARTICLE_SKILL_TRAP: particle_skill_trap(spell, cast); break;
        case PARTICLE_SKILL_BONE_PRISON: particle_skill_bone_prison(spell, cast); break;
        case PARTICLE_SKILL_EARTHQUAKE: particle_skill_earthquake(spell, cast); break;
        case PARTICLE_SKILL_FISSURE: particle_skill_fissure(spell, cast); break;
        case PARTICLE_SKILL_GROUND_SLAM: particle_skill_ground_slam(spell, cast); break;
        case PARTICLE_SKILL_BOULDER: particle_skill_boulder(spell, cast); break;
        case PARTICLE_SKILL_STONE_WALL: particle_skill_stone_wall(spell, cast); break;
        case PARTICLE_SKILL_VOLCANO: particle_skill_volcano(spell, cast); break;
        case PARTICLE_SKILL_QUAGMIRE: particle_skill_quagmire(spell, cast); break;
        case PARTICLE_SKILL_FROST_NOVA: particle_skill_frost_nova(spell, cast); break;
        case PARTICLE_SKILL_ICE_WALL: particle_skill_ice_wall(spell, cast); break;
        case PARTICLE_SKILL_BLIZZARD: particle_skill_blizzard(spell, cast); break;
        case PARTICLE_SKILL_FROZEN_ORB: particle_skill_frozen_orb(spell, cast); break;
        case PARTICLE_SKILL_FROST_BREATH: particle_skill_breath(spell, cast, false); break;
        case PARTICLE_SKILL_TIDAL_WAVE: particle_skill_tidal_wave(spell, cast); break;
        case PARTICLE_SKILL_GEYSER: particle_skill_geyser(spell, cast); break;
        case PARTICLE_SKILL_WHIRLPOOL: particle_skill_whirlpool(spell, cast); break;
        case PARTICLE_SKILL_WATER_PRISON: particle_skill_water_prison(spell, cast); break;
        case PARTICLE_SKILL_FLAME_BREATH: particle_skill_breath(spell, cast, true); break;
        case PARTICLE_SKILL_FIRE_WALL: particle_skill_fire_wall(spell, cast); break;
        case PARTICLE_SKILL_FIRE_NOVA: particle_skill_fire_nova(spell, cast); break;
        case PARTICLE_SKILL_FLAME_PILLAR: particle_skill_flame_pillar(spell, cast); break;
        case PARTICLE_SKILL_PHOENIX: particle_skill_phoenix(spell, cast); break;
        case PARTICLE_SKILL_FIRE_TRAP: particle_skill_fire_trap(spell, cast); break;
        case PARTICLE_SKILL_CHAIN_LIGHTNING: particle_skill_chain_lightning(spell, cast); break;
        case PARTICLE_SKILL_THUNDERSTORM: particle_skill_thunderstorm(spell, cast); break;
        case PARTICLE_SKILL_STATIC_FIELD: particle_skill_static_field(spell, cast); break;
        case PARTICLE_SKILL_BALL_LIGHTNING: particle_skill_ball_lightning(spell, cast); break;
        case PARTICLE_SKILL_LIGHTNING_STRIKE: particle_skill_lightning_strike(spell, cast); break;
        case PARTICLE_SKILL_CONSECRATION: particle_skill_consecration(spell, cast); break;
        case PARTICLE_SKILL_HEALING_CIRCLE: particle_skill_healing_circle(spell, cast); break;
        case PARTICLE_SKILL_HAMMER: particle_skill_hammer(spell, cast); break;
        case PARTICLE_SKILL_SWORDS: particle_skill_swords(spell, cast); break;
        case PARTICLE_SKILL_ANGEL_WINGS: particle_skill_angel_wings(spell, cast); break;
        case PARTICLE_SKILL_RESURRECTION: particle_skill_resurrection(spell, cast); break;
        case PARTICLE_SKILL_SANCTUARY: particle_skill_sanctuary(spell, cast); break;
        case PARTICLE_SKILL_SOUL_REAP: particle_skill_soul_reap(spell, cast); break;
        case PARTICLE_SKILL_CORPSE_EXPLOSION: particle_skill_corpse_explosion(spell, cast); break;
        case PARTICLE_SKILL_PLAGUE: particle_skill_plague(spell, cast); break;
        case PARTICLE_SKILL_EVIL_EYE: particle_skill_evil_eye(spell, cast); break;
        case PARTICLE_SKILL_DEATH_MARK: particle_skill_death_mark(spell, cast); break;
        case PARTICLE_SKILL_VOID_RIFT: particle_skill_void_rift(spell, cast); break;
        case PARTICLE_SKILL_SMOKE_BOMB: particle_skill_smoke_bomb(spell, cast); break;
        case PARTICLE_SKILL_TIME_STOP: particle_skill_time_stop(spell, cast); break;
        case PARTICLE_SKILL_MISSILES: particle_skill_missiles(spell, cast); break;
        case PARTICLE_SKILL_LEVITATE: particle_skill_levitate(spell, cast); break;
        case PARTICLE_SKILL_POLYMORPH: particle_skill_polymorph(spell, cast); break;
        case PARTICLE_SKILL_BLADE_STORM: particle_skill_blade_storm(spell, cast); break;
        case PARTICLE_SKILL_CLAWS: particle_skill_claws(spell, cast); break;
        case PARTICLE_SKILL_FLURRY: particle_skill_flurry(spell, cast); break;
        case PARTICLE_SKILL_DASH: particle_skill_dash(spell, cast); break;
        case PARTICLE_SKILL_WAR_CRY: particle_skill_war_cry(spell, cast); break;
        case PARTICLE_SKILL_KNIVES: particle_skill_knives(spell, cast); break;
        case PARTICLE_SKILL_BOOMERANG: particle_skill_boomerang(spell, cast); break;
        case PARTICLE_SKILL_GUST: particle_skill_gust(spell, cast); break;
        case PARTICLE_SKILL_TOTEM: particle_skill_totem(spell, cast); break;
        case PARTICLE_SKILL_INSECTS: particle_skill_insects(spell, cast); break;
        case PARTICLE_SKILL_BLOOM: particle_skill_bloom(spell, cast); break;
        case PARTICLE_SKILL_BRAND: particle_skill_brand(spell, cast); break;
        case PARTICLE_SKILL_STORM_ORB: particle_skill_storm_orb(spell, cast); break;
        case PARTICLE_SKILL_BALLISTA: particle_skill_ballista(spell, cast); break;
        case PARTICLE_SKILL_FLAMEBLAST: particle_skill_flameblast(spell, cast); break;
        case PARTICLE_SKILL_MINES: particle_skill_mines(spell, cast); break;
        case PARTICLE_SKILL_RAISE_DEAD: particle_skill_raise_dead(spell, cast); break;
        case PARTICLE_SKILL_GOLEM: particle_skill_golem(spell, cast); break;
        case PARTICLE_SKILL_ANIMATE_WEAPON: particle_skill_animate_weapon(spell, cast); break;
        case PARTICLE_SKILL_BANNER: particle_skill_banner(spell, cast); break;
        case PARTICLE_SKILL_MOLTEN_SHELL: particle_skill_molten_shell(spell, cast); break;
        case PARTICLE_SKILL_SIGIL: particle_skill_sigil(spell, cast); break;
        case PARTICLE_SKILL_FROST_BOMB: particle_skill_frost_bomb(spell, cast); break;
        case PARTICLE_SKILL_EXPLOSIVE_ARROW: particle_skill_explosive_arrow(spell, cast); break;
        case PARTICLE_SKILL_ROLLING_MAGMA: particle_skill_rolling_magma(spell, cast); break;
        case PARTICLE_SKILL_PORTAL: particle_skill_portal(spell, cast); break;
        case PARTICLE_SKILL_MIRROR_IMAGE: particle_skill_mirror_image(spell, cast); break;
        case PARTICLE_SKILL_TOXIC_PODS: particle_skill_toxic_pods(spell, cast); break;
        case PARTICLE_SKILL_MOONFIRE: particle_skill_moonfire(spell, cast); break;
        case PARTICLE_SKILL_DEATH_GRIP: particle_skill_death_grip(spell, cast); break;
        case PARTICLE_SKILL_EYE_BEAM: particle_skill_eye_beam(spell, cast); break;
        case PARTICLE_SKILL_METAMORPHOSIS: particle_skill_metamorphosis(spell, cast); break;
        case PARTICLE_SKILL_DEEP_BREATH: particle_skill_deep_breath(spell, cast); break;
        case PARTICLE_SKILL_ICE_BLOCK: particle_skill_ice_block(spell, cast); break;
        case PARTICLE_SKILL_KEG_SMASH: particle_skill_keg_smash(spell, cast); break;
        case PARTICLE_SKILL_HOLY_NOVA: particle_skill_holy_nova(spell, cast); break;
        case PARTICLE_SKILL_CHAOS_BOLT: particle_skill_chaos_bolt(spell, cast); break;
        case PARTICLE_SKILL_SEED: particle_skill_seed(spell, cast); break;
        case PARTICLE_SKILL_RING_OF_FROST: particle_skill_ring_of_frost(spell, cast); break;
        case PARTICLE_SKILL_RAVAGER: particle_skill_ravager(spell, cast); break;
        case PARTICLE_SKILL_SOLAR_BEAM: particle_skill_solar_beam(spell, cast); break;
        default: break;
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
            position = vec3_cylindrical(yaw, 0.65f + 0.2f * particle_random(h, 4), 0.2f + 1.5f * t);
        } else if (is_forward) {
            position = {
                particle_spell_random(h, 3, -0.5f, 0.5f), 0.2f + 1.3f * particle_random(h, 4), state->height * t
            };
            direction = { 0.0f, 0.0f, 1.0f };
        } else {
            position = vec3_cylindrical(
                OMS_TWO_PI_F32 * particle_random(h, 3),
                radius * sqrtf(particle_random(h, 4)),
                0.1f + 1.6f * t
            );
        }
        particle_shape_piece(
            spell,
            element,
            position,
            direction,
            size * particle_spell_random(h, 5, 0.7f, 1.2f),
            h,
            0.5f * cast.age,
            particle_spell_bell(t, 0.15f, 0.4f) * fade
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
            : vec3_cylindrical(OMS_TWO_PI_F32 * ((f32) i + particle_random(h, 1)) / 4.0f, 0.75f * radius, 0.0f);
        particle_shape_eruption(
            spell,
            element,
            position,
            0.35f,
            0.9f,
            element == PARTICLE_ELEMENT_BLADES ? 2 : 6,
            h,
            cast.age - 0.2f - 0.12f * (f32) i,
            oms_min(state->life - 0.7f, 1.6f)
        );
    }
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
void particle_spell_skill_own(ParticleSpell* const spell, bool has_affinity = true) NO_EXCEPT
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
    if (PARTICLE_SKILL_LOOKS[state->variant].place == PARTICLE_SKILL_PLACE_FORWARD
        || particle_skill_is_column(state->variant)
    ) {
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
    particle_shape_element_end(spell, &part.spell);
}

#endif
