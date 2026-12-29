/**
 * Frame time of a loop (e.g. update loop, render loop)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_UTILS_FRAME_TIMING_H
#define COMS_UTILS_FRAME_TIMING_H

#include "../stdlib/Stdlib.h"

// All times in microseconds
struct FrameTiming {
    // Duration of the last frame
    uint64 dt;

    // Moving average of dt
    int64 dt_avg;

    // Start time of the current frame
    uint64 time_last;
};

#endif
