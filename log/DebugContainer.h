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

/**
 * Size of the debug memory of an application at compile time
 *
 * Log (always), memory debugger + performance profiler (debug/internal builds), stats counter (LOG_LEVEL > 0).
 * Every part starts at a cache line.
 *
 * @param int32 thread_history_count Threads of the performance profiler history (debug/internal builds)
 *
 * @return size_t Size in bytes (multiple of the cache line size)
 */
static CONSTEXPR
size_t debug_memory_size(MAYBE_UNUSED int32 thread_history_count) NO_EXCEPT
{
    size_t size = sizeof(LogMemory)
        + MAX_LOG_LENGTH * MAX_LOG_MESSAGES
        + ASSUMED_CACHE_LINE_SIZE;

    #if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
        size += sizeof(DebugMemoryContainer)
            + sizeof(PerformanceProfiler*)
            + sizeof(PerformanceStatHistory)
            + thread_history_count * sizeof(PerformanceProfileThread)
            + ASSUMED_CACHE_LINE_SIZE * 5;
    #endif

    #if LOG_LEVEL > 0
        size += sizeof(StatCounterHistory) + ASSUMED_CACHE_LINE_SIZE;
    #endif

    return ALIGN_UP(size, (size_t) ASSUMED_CACHE_LINE_SIZE);
}

#endif