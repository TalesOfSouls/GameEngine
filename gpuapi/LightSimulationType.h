/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_LIGHT_SIMULATION_TYPE_H
#define COMS_GPUAPI_LIGHT_SIMULATION_TYPE_H

enum LightSimulationType : byte {
    // Every pixel calculates the lights that reach it
    LIGHT_SIMULATION_TYPE_PIXEL,

    // The light is calculated at the points of a grid, the pixels interpolate between them
    LIGHT_SIMULATION_TYPE_PROBES,
};

#endif
