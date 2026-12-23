/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_UTILS_TIME_UTILS_H
#define COMS_UTILS_TIME_UTILS_H

#if _WIN32
    #include "../platform/win32/TimeUtils.h"
#else
    #include "../platform/linux/TimeUtils.h"
#endif

#include "../architecture/Intrinsics.h"

// rdtsc ticks from intrin_timestamp_counter() (unit of the performance profiler) per microsecond
// Set once by time_ticks_per_us_init() (0 = not measured), libraries get it from the app (DebugContainer::ticks_per_us)
static f64 _time_ticks_per_us = 0.0;

/**
 * Measures the rdtsc ticks per microsecond against the system clock (~2 ms), call once in the app setup
 *
 * The rate is constant (invariant TSC)
 *
 * @return void
 */
inline
void time_ticks_per_us_init() NO_EXCEPT
{
    const uint64 us_start = time_mu();
    const uint64 tick_start = intrin_timestamp_counter();

    uint64 us;
    while ((us = time_mu()) - us_start < 2000) {}

    _time_ticks_per_us = (f64) (intrin_timestamp_counter() - tick_start) / (f64) (us - us_start);
}

#endif