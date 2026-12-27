/**
 * Light of skills + other magic effects
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_SKILL_LIGHTING_H
#define COMS_GPUAPI_SKILL_LIGHTING_H

enum SkillLighting : byte {
    // The skills are visible but don't light up anything
    SKILL_LIGHTING_OFF,

    // Only the close surroundings of the glowing parts
    SKILL_LIGHTING_NEARBY,

    // Large skills also light up the scenery around them
    SKILL_LIGHTING_SCENERY,
};

#endif
