/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_LOG_DEBUG_CONTAINER_H
#define COMS_LOG_DEBUG_CONTAINER_H

#include "Log.h"
#include "DebugMemory.h"
#include "PerformanceProfiler.h"
#include "Stats.h"

struct DebugContainer {
    DebugMemoryContainer* dmc;
    LogMemory* log_memory;
    StatCounterHistory* stats_counter;
    PerformanceStatHistory* perf_stats;
    PerformanceProfiler** perf_current_scope;
    int32 perf_profile_history_count;
    PerformanceProfileThread* perf_profile_history;

    // _time_ticks_per_us of the app (utils/TimeUtils.h)
    f64 ticks_per_us;
};

#endif