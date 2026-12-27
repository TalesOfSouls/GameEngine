/**
 * Default settings of every skill: colors, duration, size, place
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PARTICLE_SKILL_PARTICLE_SKILL_LOOK_H
#define COMS_PARTICLE_SKILL_PARTICLE_SKILL_LOOK_H

#include "../../stdlib/Stdlib.h"
#include "ParticleSkill.h"
#include "ParticleSkillPlace.h"

// Settings of a skill, all other ones are the ones of PARTICLE_DEFAULTS
struct ParticleSkillLook {
    // 1 = the skill consists of light, it lights up its surroundings
    byte glow;

    // @type ParticleSkillPlace
    byte place;

    // 1 = it belongs to the body of a figure
    byte has_figure;
    uint32 color_start;
    uint32 color_end;

    // Duration + time between two casts [s]
    f32 life;
    f32 burst;

    // Radius of the area, height or length (PARTICLE_SKILL_PLACE_FORWARD) [world units]
    f32 spread;
    f32 height;

    // Number of the main parts, e.g. roots
    f32 rate;

    // [world units]
    f32 size;

    // Radius of the scenery the skill lights up, 0 = only the lights of its parts (particle_spell_scenery_light) [world units]
    f32 light_reach;
};

// Index = ParticleSkill, the first one has the values of PARTICLE_DEFAULTS
static const ParticleSkillLook PARTICLE_SKILL_LOOKS[PARTICLE_SKILL_COUNT] = {
    {0, PARTICLE_SKILL_PLACE_TARGET, 1, 0x6C4E2C, 0x4C6428, 5.0f, 5.6f, 1.8f, 1.4f, 9.0f, 0.1f, 0.0f},
    {0, PARTICLE_SKILL_PLACE_TARGET, 1, 0xC8A870, 0x8C6C40, 5.0f, 5.6f, 1.5f, 1.75f, 6.0f, 0.045f, 0.0f},
    {0, PARTICLE_SKILL_PLACE_TARGET, 1, 0xF4F4F8, 0xC8CCD8, 5.0f, 5.6f, 2.0f, 1.75f, 22.0f, 0.02f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xD080FF, 0x6020A0, 6.0f, 6.6f, 1.9f, 2.0f, 8.0f, 0.2f, 0.0f},
    {0, PARTICLE_SKILL_PLACE_FORWARD, 0, 0x7CA048, 0x3C4A20, 1.4f, 2.2f, 0.5f, 4.0f, 8.0f, 0.11f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 1, 0xD0A0FF, 0x7030E0, 5.0f, 5.6f, 1.8f, 1.75f, 6.0f, 0.09f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFE0A0, 0xFF9030, 2.0f, 2.8f, 0.5f, 6.0f, 8.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 1, 0x80FFB0, 0x208050, 5.0f, 5.6f, 1.7f, 0.9f, 14.0f, 0.2f, 0.0f},
    {0, PARTICLE_SKILL_PLACE_TARGET, 1, 0xA8B0BC, 0x60666E, 4.0f, 4.6f, 0.6f, 1.0f, 8.0f, 0.07f, 0.0f},
    {0, PARTICLE_SKILL_PLACE_TARGET, 1, 0xF0E8D0, 0xB8AC90, 5.0f, 5.6f, 1.2f, 2.3f, 12.0f, 0.17f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFC070, 0xFF6020, 5.0f, 5.6f, 3.2f, 1.0f, 70.0f, 0.3f, 12.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFE080, 0xFF4808, 3.0f, 3.8f, 0.8f, 7.0f, 14.0f, 0.12f, 14.0f},
    {0, PARTICLE_SKILL_PLACE_FORWARD, 0, 0x9C8C74, 0x5C4E40, 2.2f, 3.0f, 1.0f, 5.0f, 30.0f, 0.28f, 0.0f},
    {0, PARTICLE_SKILL_PLACE_FORWARD, 0, 0x9C9080, 0x60564A, 3.2f, 4.0f, 0.9f, 8.0f, 46.0f, 0.3f, 0.0f},
    {0, PARTICLE_SKILL_PLACE_TARGET, 0, 0x9A9084, 0x6C645C, 6.0f, 7.0f, 2.4f, 2.0f, 30.0f, 0.4f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFD060, 0xFF3808, 7.0f, 7.6f, 1.6f, 2.4f, 50.0f, 0.12f, 20.0f},
    {0, PARTICLE_SKILL_PLACE_TARGET, 0, 0x8C7448, 0x3C2E1C, 6.0f, 6.8f, 2.6f, 0.5f, 22.0f, 0.16f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 0, 0xF0FAFF, 0x70B8FF, 2.6f, 3.4f, 3.0f, 0.9f, 60.0f, 0.16f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF0FAFF, 0x70B8FF, 5.0f, 5.8f, 2.6f, 2.2f, 14.0f, 0.42f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF0F8FF, 0x80B8FF, 6.0f, 6.6f, 3.0f, 4.5f, 150.0f, 0.018f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF0FAFF, 0x70B8FF, 3.0f, 3.8f, 0.35f, 7.0f, 70.0f, 0.07f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF0FAFF, 0x70B8FF, 2.4f, 3.2f, 0.5f, 4.5f, 170.0f, 0.05f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xC8F4FF, 0x2080D0, 3.2f, 4.0f, 2.6f, 8.0f, 20.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xE0F8FF, 0x3890E0, 3.6f, 4.4f, 1.0f, 5.0f, 180.0f, 0.035f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF0FCFF, 0x2070C0, 6.0f, 6.6f, 2.4f, 1.0f, 60.0f, 0.04f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 1, 0xD0F4FF, 0x3088E0, 5.0f, 5.8f, 1.15f, 1.9f, 20.0f, 0.05f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFE080, 0xFF4008, 2.4f, 3.2f, 0.5f, 4.5f, 190.0f, 0.1f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFD060, 0xF03808, 5.0f, 5.6f, 2.6f, 1.7f, 150.0f, 0.26f, 16.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 0, 0xFFD060, 0xFF4008, 1.4f, 2.2f, 3.4f, 0.9f, 100.0f, 0.34f, 20.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFD868, 0xFF4808, 3.0f, 3.8f, 0.9f, 5.0f, 80.0f, 0.3f, 24.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFE890, 0xFF4808, 3.0f, 3.8f, 1.5f, 8.0f, 80.0f, 0.22f, 20.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFD060, 0xFF4808, 4.0f, 4.8f, 2.2f, 1.0f, 40.0f, 0.34f, 16.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF4F8FF, 0x70A0FF, 1.4f, 2.2f, 1.6f, 8.0f, 5.0f, 0.05f, 16.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF4F8FF, 0x70A0FF, 6.0f, 6.6f, 3.0f, 5.0f, 70.0f, 0.07f, 28.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF4F0FF, 0x8080FF, 5.0f, 5.6f, 2.2f, 1.2f, 7.0f, 0.03f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF4F8FF, 0x70A0FF, 3.4f, 4.0f, 0.32f, 7.0f, 6.0f, 0.03f, 12.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF4F8FF, 0x70A0FF, 1.6f, 2.4f, 1.6f, 8.0f, 40.0f, 0.1f, 28.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 0, 0xFFFFD8, 0xFFC040, 6.0f, 6.6f, 2.8f, 1.2f, 40.0f, 0.1f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xE0FFC8, 0x40E070, 6.0f, 6.6f, 2.4f, 1.6f, 36.0f, 0.1f, 12.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFFFE0, 0xFFC848, 2.4f, 3.2f, 1.6f, 4.0f, 40.0f, 0.1f, 20.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFFFE8, 0xFFD060, 3.6f, 4.4f, 1.6f, 3.0f, 8.0f, 0.16f, 12.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xFFFFF0, 0xFFD870, 5.0f, 5.6f, 1.5f, 1.75f, 14.0f, 0.1f, 12.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xFFFFE8, 0xFFD060, 4.5f, 5.2f, 0.9f, 6.0f, 40.0f, 0.1f, 24.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xFFF8D8, 0xFFC850, 6.0f, 6.6f, 2.3f, 2.4f, 24.0f, 0.1f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xE0FFF0, 0x40D890, 4.0f, 4.8f, 3.0f, 1.0f, 9.0f, 0.3f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFF6040, 0xB01018, 2.6f, 3.4f, 2.0f, 1.0f, 80.0f, 0.07f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xD0F060, 0x5C8C18, 6.0f, 6.6f, 2.4f, 1.8f, 40.0f, 0.06f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFC060, 0xC01030, 4.5f, 5.2f, 1.1f, 2.9f, 10.0f, 0.1f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 1, 0xFF5048, 0xB00820, 3.4f, 4.2f, 1.1f, 1.75f, 30.0f, 0.1f, 12.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xE090FF, 0x6018E0, 5.0f, 5.8f, 1.3f, 3.0f, 60.0f, 0.03f, 14.0f},
    {0, PARTICLE_SKILL_PLACE_FIGURE, 1, 0x8C8894, 0x4C4856, 4.0f, 4.8f, 2.0f, 1.4f, 60.0f, 0.7f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 0, 0xFFF0C0, 0xD0A040, 5.0f, 5.8f, 2.6f, 2.4f, 80.0f, 0.1f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF0C0FF, 0x9040FF, 1.8f, 2.6f, 1.2f, 7.0f, 6.0f, 0.09f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF0D0FF, 0xA060FF, 5.0f, 5.6f, 1.8f, 1.8f, 34.0f, 0.11f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 1, 0xFFC0F0, 0xB060FF, 2.2f, 3.0f, 0.9f, 1.5f, 50.0f, 0.3f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xF8FAFF, 0x90B0E0, 4.0f, 4.6f, 1.8f, 1.7f, 4.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 0, 0xFFC0A0, 0xE02010, 0.9f, 1.7f, 1.0f, 1.2f, 22.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xF8FCFF, 0x70A8F0, 1.6f, 2.4f, 1.4f, 1.15f, 8.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xE0F4FF, 0x4090FF, 1.2f, 2.0f, 0.35f, 6.0f, 40.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xFFD080, 0xE03010, 1.8f, 2.6f, 3.0f, 1.5f, 4.0f, 0.1f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xF0F4FF, 0x90A8D0, 1.8f, 2.6f, 3.0f, 1.2f, 16.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF0FFE8, 0x60C890, 2.2f, 2.8f, 1.6f, 7.0f, 8.0f, 0.3f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF0FFFC, 0xA0D8D0, 1.6f, 2.4f, 1.0f, 6.0f, 22.0f, 0.07f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFE0A0, 0xFF8030, 8.0f, 8.4f, 2.6f, 1.6f, 14.0f, 0.1f, 0.0f},
    {0, PARTICLE_SKILL_PLACE_TARGET, 1, 0x3C3420, 0x6C7428, 5.0f, 5.6f, 1.4f, 1.9f, 260.0f, 0.012f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 0, 0xF0FFD0, 0x60E070, 6.0f, 6.6f, 2.4f, 1.4f, 60.0f, 0.1f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF0F4FF, 0x8070FF, 6.0f, 6.6f, 2.0f, 2.2f, 3.0f, 0.035f, 12.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF4F8FF, 0x70A0FF, 6.0f, 6.6f, 2.4f, 3.0f, 4.0f, 0.045f, 16.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFE8B0, 0xD09040, 7.0f, 7.6f, 0.9f, 7.0f, 20.0f, 0.09f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFE080, 0xFF4008, 4.2f, 5.0f, 2.6f, 1.5f, 60.0f, 0.6f, 26.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFD868, 0xFF5010, 4.5f, 5.2f, 2.4f, 1.0f, 9.0f, 0.11f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xA0FFC0, 0x309060, 7.0f, 7.6f, 2.2f, 1.6f, 5.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFE0A0, 0xFF9030, 7.0f, 7.8f, 1.8f, 2.8f, 15.0f, 0.1f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF0D8FF, 0x9060FF, 6.0f, 6.6f, 2.1f, 1.8f, 5.0f, 0.22f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFE090, 0xC02818, 7.0f, 7.6f, 2.8f, 2.8f, 18.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xFFD868, 0xFF4808, 4.5f, 5.2f, 1.05f, 1.75f, 46.0f, 0.15f, 16.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xD8FF90, 0x50C020, 3.6f, 4.4f, 2.4f, 2.6f, 36.0f, 0.2f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF0FAFF, 0x70B8FF, 4.0f, 4.8f, 2.4f, 1.2f, 20.0f, 0.26f, 16.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFE080, 0xFF5010, 3.0f, 3.8f, 1.7f, 6.0f, 4.0f, 0.16f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFD860, 0xFF4008, 3.4f, 4.2f, 0.9f, 8.0f, 60.0f, 0.3f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xC0F0FF, 0x3070FF, 6.0f, 6.8f, 1.3f, 2.8f, 90.0f, 0.13f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xE8E0FF, 0x8078FF, 6.0f, 6.6f, 1.8f, 1.75f, 90.0f, 0.1f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xD8FF70, 0x609818, 4.6f, 5.4f, 2.3f, 1.0f, 9.0f, 0.26f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF4F8FF, 0x7088FF, 3.6f, 4.4f, 1.1f, 4.6f, 50.0f, 0.1f, 22.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xE0C0FF, 0x6828D8, 2.2f, 3.0f, 0.6f, 6.0f, 50.0f, 0.85f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF0FFA0, 0x58D818, 3.2f, 4.0f, 0.8f, 5.5f, 110.0f, 0.05f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xE8FF90, 0x50C818, 6.0f, 6.8f, 1.7f, 1.75f, 50.0f, 0.1f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFE080, 0xFF4808, 4.6f, 5.4f, 1.0f, 9.0f, 130.0f, 0.34f, 24.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 1, 0xF0FAFF, 0x70B8FF, 5.0f, 5.8f, 1.0f, 1.75f, 18.0f, 0.2f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xFFE088, 0xF08020, 4.0f, 4.8f, 1.7f, 5.5f, 90.0f, 0.42f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_FIGURE, 0, 0xFFFFE8, 0xFFC848, 1.6f, 2.4f, 3.4f, 1.4f, 48.0f, 0.1f, 24.0f},
    {1, PARTICLE_SKILL_PLACE_FORWARD, 0, 0xF0FFA0, 0x40C818, 1.8f, 2.6f, 1.3f, 7.5f, 60.0f, 0.3f, 16.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 1, 0xE8A0FF, 0x7020D0, 4.0f, 4.8f, 2.8f, 1.75f, 9.0f, 0.17f, 14.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF0FAFF, 0x70B8FF, 6.0f, 6.8f, 2.6f, 0.9f, 60.0f, 0.17f, 10.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xF8FAFF, 0x90A8E0, 5.0f, 5.6f, 1.5f, 1.2f, 4.0f, 0.26f, 0.0f},
    {1, PARTICLE_SKILL_PLACE_TARGET, 0, 0xFFFFD0, 0xFFB028, 5.0f, 5.8f, 1.8f, 5.4f, 18.0f, 0.45f, 28.0f},
};

#endif
