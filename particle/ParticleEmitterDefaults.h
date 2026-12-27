/**
 * Default settings of every kind of particles
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_EMITTER_DEFAULTS_H
#define COMS_PARTICLE_EMITTER_DEFAULTS_H

#include "../stdlib/Stdlib.h"
#include "ParticleArea.h"
#include "ParticleEmitterFlag.h"
#include "ParticleEmitterState.h"
#include "ParticleKind.h"

// Default settings of every kind, index = ParticleKind
// on, kind, glow, area, rate, life, spread, range, size start + end, color start + end, opacity, brightness, variation,
// speed, angle, gravity, height, wind, wind_direction, turbulence, burst, turns, blink, streak,
// width, depth, area_height, per_area, weather_wind, is_illuminating, is_surface_limited,
// limit_width, limit_depth, limit_height, wind_influence, light_brightness, type, affinity, is_attached, skill
static const ParticleEmitterState PARTICLE_DEFAULTS[PARTICLE_COUNT] = {
    {
        PARTICLE_FIRE, 0,
        PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_WEATHER_WIND
            | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        70.0f, 0.9f, 0.15f, 60.0f, 0.16f, 0.03f, 0xFFD070, 0xE03A10, 0.7f, 1.5f, 0.4f, 0.9f,
        0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.06f, 0.0f, 0.0f, 0.0f, 0.0f, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.25f, 4.0f
    },
    {
        PARTICLE_SMOKE, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_WEATHER_WIND,
        14.0f, 4.0f, 0.15f, 80.0f, 0.2f, 0.9f, 0xA0A0A0, 0xD8D8D8, 0.35f, 1.5f, 0.4f, 0.7f,
        0.0f, 0.0f, 1.0f, 0.25f, 0.0f, 0.15f, 0.0f, 0.0f, 0.0f, 0.0f, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 2.0f
    },
    {
        PARTICLE_SPARKS, 0,
        PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_WEATHER_WIND
            | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        40.0f, 0.9f, 0.05f, 50.0f, 0.03f, 0.01f, 0xFFE6A0, 0xFF6A1E, 1.0f, 3.0f, 0.5f, 3.5f,
        70.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.03f, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 2.0f
    },
    {
        PARTICLE_FOUNTAIN, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_WEATHER_WIND,
        300.0f, 1.2f, 0.05f, 80.0f, 0.04f, 0.08f, 0xB4DCF8, 0xE4F4FF, 0.6f, 2.0f, 0.2f, 5.5f,
        12.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.02f, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.2f, 2.0f
    },
    {
        PARTICLE_MAGIC, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        40.0f, 2.5f, 0.8f, 60.0f, 0.07f, 0.02f, 0xA070FF, 0x40D0FF, 0.8f, 1.2f, 0.3f, 1.0f,
        0.0f, 0.0f, 1.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.4f, 0.0f, 0.0f, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f
    },
    {
        PARTICLE_RAIN, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_WEATHER_WIND,
        1500.0f, 1.0f, 12.0f, 60.0f, 0.018f, 0.018f, 0xC8DCF0, 0xC8DCF0, 0.7f, 2.0f, 0.2f, 12.0f,
        0.0f, 0.0f, 12.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.05f, 24.0f, 24.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.3f, 2.0f
    },
    {
        PARTICLE_SNOW, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_WEATHER_WIND,
        150.0f, 1.0f, 12.0f, 60.0f, 0.04f, 0.04f, 0xFFFFFF, 0xFFFFFF, 0.9f, 1.5f, 0.4f, 1.2f,
        0.0f, 0.0f, 8.0f, 0.3f, 0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 24.0f, 24.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.9f, 2.0f
    },
    {
        PARTICLE_FIREFLIES, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        8.0f, 6.0f, 5.0f, 60.0f, 0.05f, 0.05f, 0xD8FF70, 0x90E040, 1.0f, 2.5f, 0.3f, 1.0f,
        0.0f, 0.0f, 2.0f, 0.0f, 0.0f, 0.8f, 0.0f, 0.0f, 0.6f, 0.0f, 10.0f, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.6f
    },
    {
        PARTICLE_DUST, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_WEATHER_WIND,
        20.0f, 8.0f, 4.0f, 40.0f, 0.02f, 0.02f, 0xD8C8A8, 0xD8C8A8, 0.5f, 1.5f, 0.4f, 1.0f,
        0.0f, 0.0f, 3.0f, 0.1f, 0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 8.0f, 8.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 2.0f
    },
    {
        PARTICLE_BUTTERFLIES, PARTICLE_AREA_BOX, PARTICLE_EMITTER_FLAG_ON,
        2.5f, 14.0f, 5.0f, 50.0f, 0.09f, 0.09f, 0xFF9A2E, 0x5AB4FF, 1.0f, 1.6f, 0.4f, 1.2f,
        0.0f, 0.0f, 1.5f, 0.0f, 0.0f, 1.2f, 0.0f, 0.0f, 5.0f, 0.0f, 10.0f, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_ORBS, PARTICLE_AREA_BOX, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        4.0f, 5.0f, 5.0f, 60.0f, 0.16f, 0.1f, 0xFFE08A, 0xFF9AE0, 0.9f, 1.5f, 0.5f, 0.15f,
        0.0f, 0.0f, 1.5f, 0.0f, 0.0f, 0.25f, 0.0f, 0.0f, 0.3f, 0.0f, 10.0f, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.3f, 1.5f
    },
    {
        PARTICLE_GROUND_FIRE, PARTICLE_AREA_BOX,
        PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_PER_AREA
            | PARTICLE_EMITTER_FLAG_WEATHER_WIND | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        10.0f, 1.2f, 5.0f, 80.0f, 0.5f, 0.15f, 0xFFB840, 0xD82808, 0.8f, 1.6f, 0.6f, 1.6f,
        0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.2f, 0.0f, 0.0f, 0.0f, 0.0f, 10.0f, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.25f, 5.0f
    },
    {
        PARTICLE_HAIL, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_WEATHER_WIND,
        800.0f, 1.0f, 12.0f, 60.0f, 0.035f, 0.035f, 0xE8F2FA, 0xE8F2FA, 1.0f, 2.0f, 0.6f, 15.0f,
        0.0f, 0.0f, 12.0f, 1.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.004f, 24.0f, 24.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.3f, 2.0f
    },
    {
        PARTICLE_SANDSTORM, 0, PARTICLE_EMITTER_FLAG_ON,
        2000.0f, 1.8f, 12.0f, 80.0f, 0.9f, 1.8f, 0xE8C48A, 0xD8AC70, 0.9f, 1.8f, 0.5f, 11.0f,
        0.0f, 0.0f, 5.0f, 0.0f, 90.0f, 0.4f, 0.0f, 0.0f, 0.0f, 0.03f, 24.0f, 24.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 2.0f
    },
    {
        PARTICLE_FOG, PARTICLE_AREA_BOX, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_WEATHER_WIND,
        6.0f, 14.0f, 8.0f, 80.0f, 2.0f, 3.0f, 0xECE6DA, 0xECE6DA, 0.35f, 1.5f, 0.5f, 0.05f,
        0.0f, 0.0f, 1.0f, 0.2f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 16.0f, 16.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.15f, 2.0f
    },
    {
        PARTICLE_BUBBLES, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_WEATHER_WIND | PARTICLE_EMITTER_FLAG_SURFACE_LIMITED,
        12.0f, 8.0f, 0.3f, 50.0f, 0.03f, 0.05f, 0xD8F0FF, 0xF4FCFF, 0.8f, 1.8f, 0.8f, 0.45f,
        0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.12f, 0.0f, 0.0f, 0.0f, 0.0f, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 2.0f
    },
    {
        PARTICLE_LEAVES, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_WEATHER_WIND,
        6.0f, 6.0f, 4.0f, 60.0f, 0.08f, 0.08f, 0x8FA83A, 0xC8641E, 1.0f, 1.5f, 0.5f, 0.9f,
        0.0f, 0.0f, 5.0f, 0.3f, 0.0f, 0.45f, 0.0f, 0.0f, 0.6f, 0.0f, 8.0f, 8.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.6f, 2.0f
    },
    {
        PARTICLE_FOOTSTEPS, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_WEATHER_WIND,
        80.0f, 0.9f, 0.08f, 40.0f, 0.08f, 0.26f, 0xA88E6A, 0xC4B08C, 0.9f, 1.5f, 0.5f, 1.5f,
        75.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.3f, 2.0f
    },
    {
        PARTICLE_FOOTSTEPS_MUD, 0, PARTICLE_EMITTER_FLAG_ON,
        60.0f, 0.8f, 0.09f, 40.0f, 0.022f, 0.018f, 0x4A3420, 0x6A4E32, 1.0f, 1.2f, 0.9f, 2.1f,
        65.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 0.6f, 0.0f, 0.0f, 0.02f, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_FOOTSTEPS_SNOW, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_WEATHER_WIND,
        90.0f, 0.9f, 0.09f, 40.0f, 0.09f, 0.2f, 0xF2F5FA, 0xFFFFFF, 0.95f, 1.5f, 0.7f, 1.7f,
        65.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 0.6f, 0.0f, 0.0f, 0.0f, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.4f, 2.0f
    },
    {
        PARTICLE_SPLASH, 0, PARTICLE_EMITTER_FLAG_ON,
        60.0f, 1.1f, 0.15f, 50.0f, 0.03f, 0.02f, 0xBFE0F0, 0xE8F6FF, 0.85f, 1.6f, 0.3f, 2.8f,
        40.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 1.2f, 0.0f, 0.0f, 0.025f, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_DRIPS, 0, PARTICLE_EMITTER_FLAG_ON,
        1.5f, 1.2f, 1.0f, 40.0f, 0.03f, 0.03f, 0xBFE0F0, 0xE8F6FF, 0.9f, 1.6f, 0.5f, 1.2f,
        60.0f, 9.81f, 3.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.03f, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_LAVA_POPS, 0,
        PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_WEATHER_WIND
            | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        1.5f, 1.4f, 1.0f, 70.0f, 0.07f, 0.05f, 0xFFC040, 0xFF5010, 1.0f, 3.0f, 0.5f, 4.0f,
        30.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.03f, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 2.5f
    },
    {
        PARTICLE_MIST, PARTICLE_AREA_BOX, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_WEATHER_WIND,
        40.0f, 2.6f, 1.0f, 60.0f, 0.35f, 0.9f, 0xE4F0F8, 0xF4FAFF, 0.22f, 1.5f, 0.5f, 0.5f,
        60.0f, 9.81f, 0.4f, 0.0f, 0.0f, 0.2f, 0.0f, 0.0f, 0.0f, 0.03f, 2.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.4f, 2.0f
    },
    {
        PARTICLE_FLOCK, 0, PARTICLE_EMITTER_FLAG_ON,
        14.0f, 1.0f, 6.0f, 110.0f, 0.3f, 0.3f, 0x2C2C34, 0x4A4644, 1.0f, 1.2f, 0.4f, 5.0f,
        0.0f, 0.0f, 7.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.6f, 0.0f, 12.0f, 12.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_SWARM, 0, PARTICLE_EMITTER_FLAG_ON,
        40.0f, 1.0f, 0.6f, 40.0f, 0.014f, 0.014f, 0x1C1A18, 0x2E2A24, 1.0f, 1.0f, 0.5f, 1.6f,
        0.0f, 0.0f, 1.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 9.0f, 0.0f, 1.2f, 1.2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_POLLEN, PARTICLE_AREA_BOX, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_WEATHER_WIND,
        10.0f, 9.0f, 5.0f, 45.0f, 0.045f, 0.045f, 0xFFFFFF, 0xFFF6D0, 0.9f, 1.5f, 0.5f, 0.2f,
        0.0f, 0.0f, 3.0f, 0.3f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 10.0f, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.8f, 2.0f
    },
    {
        PARTICLE_ASH, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_WEATHER_WIND,
        70.0f, 1.0f, 8.0f, 60.0f, 0.035f, 0.035f, 0x6A6664, 0xFF7A20, 0.95f, 1.3f, 0.6f, 0.7f,
        0.0f, 0.0f, 6.0f, 0.3f, 0.0f, 0.5f, 0.0f, 0.0f, 1.5f, 0.0f, 16.0f, 16.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.8f, 2.0f
    },
    {
        PARTICLE_PORTAL, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        120.0f, 2.2f, 1.2f, 70.0f, 0.05f, 0.015f, 0x9A50FF, 0x50C8FF, 0.9f, 1.6f, 0.4f, 1.0f,
        0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 2.4f, 2.4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f
    },
    {
        PARTICLE_RUNES, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        18.0f, 2.4f, 1.5f, 60.0f, 0.035f, 0.015f, 0xFFC860, 0xFF8A30, 0.9f, 1.5f, 0.4f, 1.0f,
        0.0f, 0.0f, 1.2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.05f, 0.4f, 0.0f, 3.0f, 3.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f
    },
    {
        PARTICLE_LIGHTNING, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        1.6f, 0.28f, 0.6f, 90.0f, 0.035f, 0.03f, 0xE8F0FF, 0x80A8FF, 1.0f, 3.0f, 0.4f, 1.0f,
        0.0f, 0.0f, 3.0f, 0.0f, 0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 1.2f, 1.2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 5.0f
    },
    {
        PARTICLE_HEALING, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        16.0f, 1.8f, 0.5f, 50.0f, 0.075f, 0.05f, 0x70FF90, 0xC8FFB0, 0.95f, 1.4f, 0.4f, 1.0f,
        0.0f, 0.0f, 1.7f, 0.0f, 0.0f, 0.06f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f
    },
    {
        PARTICLE_DEBRIS, 0, PARTICLE_EMITTER_FLAG_ON,
        25.0f, 2.0f, 0.12f, 50.0f, 0.05f, 0.05f, 0x7A7470, 0x9A948C, 1.0f, 1.5f, 0.8f, 2.4f,
        75.0f, 9.81f, 0.3f, 0.0f, 0.0f, 0.0f, 2.1f, 0.0f, 0.0f, 0.0f, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_EXPLOSION, 0,
        PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_WEATHER_WIND
            | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        55.0f, 3.2f, 0.1f, 110.0f, 0.45f, 1.1f, 0xFFE090, 0xE8480C, 0.95f, 2.4f, 0.5f, 7.0f,
        90.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 3.7f, 0.0f, 0.0f, 0.03f, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.7f, 6.0f
    },
    {
        PARTICLE_SLASH, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        24.0f, 0.5f, 1.7f, 70.0f, 0.03f, 0.01f, 0xFFFFFF, 0x70B8FF, 0.95f, 2.4f, 0.4f, 1.0f,
        0.0f, 9.81f, 1.1f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.03f, 3.4f, 3.4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_PROJECTILE, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        60.0f, 1.8f, 0.2f, 70.0f, 0.16f, 0.05f, 0xFFD070, 0xFF5010, 0.95f, 2.2f, 0.4f, 8.0f,
        0.0f, 9.81f, 6.0f, 0.0f, 0.0f, 0.0f, 2.0f, 0.0f, 0.0f, 0.03f, 0.4f, 0.4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 4.0f
    },
    {
        PARTICLE_BEAM, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        30.0f, 0.8f, 0.25f, 70.0f, 0.09f, 0.03f, 0xA0E0FF, 0x4070FF, 0.95f, 2.2f, 0.4f, 1.0f,
        0.0f, 9.81f, 6.0f, 0.0f, 0.0f, 0.1f, 0.0f, 0.8f, 0.0f, 0.03f, 0.5f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 4.0f
    },
    {
        PARTICLE_SHIELD, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        16.0f, 1.2f, 1.25f, 70.0f, 0.03f, 0.01f, 0xA0D8FF, 0x3888FF, 0.85f, 1.6f, 0.4f, 1.0f,
        0.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 1.6f, 0.0f, 0.0f, 0.03f, 2.5f, 2.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f
    },
    {
        PARTICLE_WARNING, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        30.0f, 2.4f, 2.5f, 70.0f, 0.12f, 0.05f, 0xFF6030, 0xFF2010, 0.95f, 1.8f, 0.4f, 3.0f,
        0.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 2.8f, 0.0f, 0.0f, 0.03f, 5.0f, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_SHOCKWAVE, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        28.0f, 1.3f, 3.0f, 70.0f, 0.16f, 0.5f, 0xFFE8B0, 0xC8A880, 0.95f, 1.8f, 0.4f, 2.5f,
        0.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 2.0f, 0.0f, 0.0f, 0.03f, 6.0f, 6.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_SPIKES, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        22.0f, 2.8f, 2.0f, 70.0f, 0.16f, 0.04f, 0xE8F8FF, 0x68B0F0, 0.95f, 1.6f, 0.4f, 3.0f,
        0.0f, 9.81f, 1.3f, 0.0f, 0.0f, 0.0f, 3.4f, 0.0f, 0.0f, 0.03f, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f
    },
    {
        PARTICLE_METEOR, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        40.0f, 3.4f, 1.8f, 110.0f, 0.45f, 0.9f, 0xFFE090, 0xE8480C, 0.95f, 2.4f, 0.4f, 6.0f,
        0.0f, 9.81f, 10.0f, 0.0f, 0.0f, 0.0f, 4.0f, 0.0f, 0.0f, 0.03f, 3.6f, 3.6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 6.0f
    },
    {
        PARTICLE_ARROW_RAIN, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW,
        16.0f, 1.2f, 2.4f, 70.0f, 0.05f, 0.05f, 0xE8DCC0, 0xFFB060, 0.95f, 1.4f, 0.3f, 15.0f,
        0.0f, 9.81f, 9.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.03f, 4.8f, 4.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_AURA, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        22.0f, 1.4f, 0.9f, 70.0f, 0.07f, 0.03f, 0xFFF0B0, 0xFFC040, 0.95f, 1.8f, 0.4f, 1.0f,
        0.0f, 9.81f, 1.4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.12f, 0.6f, 0.03f, 1.8f, 1.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_STATUS, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        26.0f, 1.0f, 0.38f, 70.0f, 0.12f, 0.04f, 0xFFD070, 0xF04810, 0.95f, 1.8f, 0.4f, 1.0f,
        0.0f, 9.81f, 1.75f, 0.0f, 0.0f, 0.0f, 0.0f, 0.45f, 0.0f, 0.03f, 0.76f, 0.76f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_LOOT, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        14.0f, 1.6f, 0.35f, 70.0f, 0.035f, 0.01f, 0xFFFFFF, 0xD0D8E0, 0.95f, 1.9f, 0.4f, 1.0f,
        0.0f, 9.81f, 4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.1f, 0.5f, 0.03f, 0.7f, 0.7f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.5f
    },
    {
        PARTICLE_LEVEL_UP, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        50.0f, 2.6f, 0.9f, 70.0f, 0.05f, 0.02f, 0xFFF6C0, 0xFFC030, 0.95f, 2.4f, 0.4f, 1.0f,
        0.0f, 9.81f, 4.0f, 0.0f, 0.0f, 0.0f, 3.4f, 0.0f, 0.0f, 0.03f, 1.8f, 1.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 6.0f
    },
    {
        PARTICLE_TELEPORT, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        180.0f, 3.6f, 0.8f, 70.0f, 0.045f, 0.02f, 0xC0F0FF, 0x6060FF, 0.95f, 2.0f, 0.4f, 1.0f,
        0.0f, 9.81f, 1.75f, 0.0f, 0.0f, 0.0f, 4.2f, 0.0f, 0.0f, 0.03f, 1.6f, 1.6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 4.0f
    },
    {
        PARTICLE_DEATH, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        160.0f, 3.2f, 0.4f, 70.0f, 0.05f, 0.03f, 0x8C8480, 0xFF7020, 0.95f, 1.6f, 0.4f, 1.0f,
        0.0f, 9.81f, 1.75f, 0.0f, 0.0f, 0.0f, 3.8f, 0.0f, 0.0f, 0.03f, 0.8f, 0.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_GATHERING, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        18.0f, 0.9f, 0.1f, 70.0f, 0.035f, 0.03f, 0xD8AC70, 0x8C6034, 0.95f, 2.0f, 0.4f, 3.0f,
        0.0f, 9.81f, 0.9f, 0.0f, 0.0f, 0.0f, 1.1f, 0.0f, 0.0f, 0.03f, 0.2f, 0.2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f
    },
    {
        PARTICLE_GLITTER, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        9.0f, 1.1f, 0.8f, 70.0f, 0.13f, 0.05f, 0xFFFFFF, 0xFFE890, 0.95f, 2.4f, 0.4f, 1.0f,
        0.0f, 9.81f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.03f, 1.6f, 1.6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.6f
    },
    {
        PARTICLE_WISPS, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        5.0f, 1.3f, 2.6f, 70.0f, 0.09f, 0.02f, 0xD8FFE8, 0x50C8FF, 0.95f, 2.4f, 0.4f, 0.9f,
        0.0f, 9.81f, 1.6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.03f, 5.2f, 5.2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f
    },
    {
        PARTICLE_AURORA, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW,
        64.0f, 1.0f, 20.0f, 120.0f, 0.9f, 0.9f, 0x50FFA0, 0x8060FF, 0.7f, 1.8f, 0.4f, 1.0f,
        0.0f, 9.81f, 20.0f, 0.0f, 0.0f, 4.0f, 0.0f, 0.0f, 0.12f, 0.03f, 40.0f, 40.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_SHOOTING_STARS, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW,
        1.0f, 0.8f, 12.0f, 120.0f, 0.05f, 0.02f, 0xFFFFFF, 0xA0C8FF, 0.95f, 3.0f, 0.4f, 22.0f,
        0.0f, 9.81f, 18.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.03f, 24.0f, 24.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_CORRUPTION, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        14.0f, 3.2f, 2.4f, 70.0f, 0.11f, 0.55f, 0x8030C0, 0x180820, 0.95f, 1.4f, 0.4f, 1.0f,
        0.0f, 9.81f, 0.6f, 0.0f, 0.0f, 0.35f, 0.0f, 0.0f, 0.15f, 0.03f, 4.8f, 4.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f
    },
    {
        PARTICLE_LIGHT_RAYS, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        7.0f, 6.0f, 2.2f, 70.0f, 0.55f, 0.02f, 0xFFF4D0, 0xFFE0A0, 0.3f, 1.5f, 0.4f, 1.0f,
        0.0f, 9.81f, 5.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.07f, 0.03f, 4.4f, 4.4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.2f
    },
    {
        PARTICLE_STONES, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        6.0f, 2.0f, 1.5f, 70.0f, 0.16f, 0.02f, 0x80E8FF, 0x4080FF, 0.95f, 2.0f, 0.4f, 1.0f,
        0.0f, 9.81f, 1.3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.05f, 0.35f, 0.03f, 3.0f, 3.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.5f
    },
    {
        PARTICLE_BLACK_HOLE, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        70.0f, 1.6f, 1.7f, 70.0f, 0.4f, 0.02f, 0xFFC070, 0x8040FF, 0.95f, 2.2f, 0.4f, 1.0f,
        0.0f, 9.81f, 1.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.25f, 0.0f, 0.03f, 3.4f, 3.4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f
    },
    {
        PARTICLE_WHIRLWIND, 0, PARTICLE_EMITTER_FLAG_ON,
        150.0f, 1.6f, 1.1f, 70.0f, 0.12f, 0.3f, 0xD8C8A8, 0xB09C78, 0.55f, 1.4f, 0.4f, 1.0f,
        0.0f, 9.81f, 4.2f, 0.0f, 0.0f, 0.0f, 0.0f, 1.1f, 0.0f, 0.03f, 2.2f, 2.2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 2.0f
    },
    {
        PARTICLE_HIT, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        16.0f, 0.45f, 0.1f, 70.0f, 0.03f, 0.01f, 0xFFFFFF, 0xFFC040, 0.95f, 3.0f, 0.4f, 4.5f,
        0.0f, 9.81f, 1.1f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.03f, 0.2f, 0.2f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f
    },
    {
        PARTICLE_ORBIT, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        3.0f, 0.5f, 1.0f, 70.0f, 0.12f, 0.03f, 0xFFD070, 0xFF5010, 0.95f, 2.2f, 0.4f, 1.0f,
        0.0f, 9.81f, 1.1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 0.0f, 0.03f, 2.0f, 2.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f
    },
    {
        PARTICLE_SMITE, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        36.0f, 2.0f, 1.4f, 110.0f, 0.05f, 0.02f, 0xFFFFE0, 0xFFD050, 0.95f, 2.6f, 0.4f, 4.0f,
        0.0f, 9.81f, 12.0f, 0.0f, 0.0f, 0.0f, 2.8f, 0.0f, 0.0f, 0.03f, 2.8f, 2.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 7.0f
    },
    {
        PARTICLE_SUMMON, 0, PARTICLE_EMITTER_FLAG_ON | PARTICLE_EMITTER_FLAG_GLOW | PARTICLE_EMITTER_FLAG_ILLUMINATING,
        24.0f, 4.2f, 1.8f, 70.0f, 0.04f, 0.02f, 0xFF70A0, 0xA020FF, 0.95f, 2.0f, 0.4f, 1.0f,
        0.0f, 9.81f, 2.6f, 0.0f, 0.0f, 0.0f, 4.6f, 0.12f, 0.0f, 0.03f, 3.6f, 3.6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 4.0f
    },
    {
        PARTICLE_SKILL, 0, PARTICLE_EMITTER_FLAG_ON,
        9.0f, 5.0f, 1.8f, 70.0f, 0.1f, 0.1f, 0x6C4E2C, 0x4C6428, 0.95f, 1.9f, 0.4f, 1.0f,
        0.0f, 9.81f, 1.4f, 0.0f, 0.0f, 0.0f, 5.6f, 0.0f, 0.0f, 0.03f, 3.6f, 3.6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 3.0f,
        {}, 0, {1.0f, 1.0f}
    },
};

#endif
