/**
 * GPU time per pass (timestamp queries) for the performance profiler
 *
 * The CPU profiler only measures how long the command submission takes, the GPU executes the commands later.
 * Every pass writes a timestamp before + after its commands, the results are read frame_count frames later
 * (the GPU is usually 1-3 frames behind -> no stall).
 *
 * This file contains the backend independent part (memory, profiler output and the conversion of GPU ns
 * to ticks with _time_ticks_per_us of utils/TimeUtils.h),
 * the queries themselves are implemented per backend (e.g. gpuapi/opengl/GpuTimer.h):
 *      gpu_timer_frame()   once per frame before the first gpu_timer_begin(), reads the results of an older frame
 *      gpu_timer_begin()   timestamp before the commands of a pass
 *      gpu_timer_end()     timestamp after the commands of a pass
 *
 * The passes are defined by the application (pass index 0 ... pass_count - 1).
 * The memory is provided by the caller, gpu_timer_memory_size() returns the required size.
 * Only active while the performance profiler is active.
 * Call the functions through the GPU_TIMER_* macros (end of this file): they are empty in release builds,
 * so the arguments aren't evaluated either.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_GPU_TIMER_H
#define COMS_GPUAPI_GPU_TIMER_H

#include "../stdlib/Stdlib.h"
#include "../memory/BufferMemory.cpp"
#include "../architecture/Intrinsics.h"
#include "../utils/TimeUtils.h"
#include "../log/PerformanceProfiler.h"

struct GpuTimer {
    // Backend query handles [frame slot][pass][begin, end]
    uint32* queries;

    // Bit per pass: both timestamps were issued in that frame slot [frame slot]
    uint32* issued;

    // Latest measured time per pass [ns]
    uint64* ns;

    int32 pass_count;
    int32 frame_count;
    int32 frame;

    // The backend queries are created on first use (needs the gpu api context of the render thread)
    bool created;

    // The timestamps of this frame are written (profiler active)
    bool active;
};

/**
 * Memory needed by gpu_timer_init()
 *
 * @param int32 pass_count  Number of passes (max. 32)
 * @param int32 frame_count Frames until a result is read back
 *
 * @return size_t
 */
CONSTEXPR inline
size_t gpu_timer_memory_size(int32 pass_count, int32 frame_count) NO_EXCEPT
{
    return sizeof(uint32) * frame_count * pass_count * 2 + ASSUMED_CACHE_LINE_SIZE
        + sizeof(uint32) * frame_count + ASSUMED_CACHE_LINE_SIZE
        + sizeof(uint64) * pass_count + ASSUMED_CACHE_LINE_SIZE;
}

/**
 * Initializes the timer with caller provided memory of gpu_timer_memory_size() bytes
 *
 * @param GpuTimer*     timer       Timer
 * @param BufferMemory* buf         Memory
 * @param int32         pass_count  Number of passes (max. 32)
 * @param int32         frame_count Frames until a result is read back
 *
 * @return void
 */
inline
void gpu_timer_init(GpuTimer* const timer, BufferMemory* const buf, int32 pass_count, int32 frame_count) NO_EXCEPT
{
    ASSERT_TRUE(pass_count > 0 && pass_count <= 32);
    ASSERT_TRUE(frame_count > 0);

    memset(timer, 0, sizeof(*timer));
    timer->pass_count = pass_count;
    timer->frame_count = frame_count;

    timer->queries = (uint32 *) memory_get(buf, sizeof(uint32) * frame_count * pass_count * 2, ASSUMED_CACHE_LINE_SIZE);
    timer->issued = (uint32 *) memory_get(buf, sizeof(uint32) * frame_count, ASSUMED_CACHE_LINE_SIZE);
    timer->ns = (uint64 *) memory_get(buf, sizeof(uint64) * pass_count, ASSUMED_CACHE_LINE_SIZE);

    memset(timer->queries, 0, sizeof(uint32) * frame_count * pass_count * 2);
    memset(timer->issued, 0, sizeof(uint32) * frame_count);
    memset(timer->ns, 0, sizeof(uint64) * pass_count);
}

/**
 * Forgets the backend queries (the gpu api was replaced, the queries of the old api don't exist anymore)
 *
 * The memory stays, the queries are created again by the next gpu_timer_frame() of the new backend.
 *
 * @param GpuTimer* timer Timer
 *
 * @return void
 */
inline
void gpu_timer_reset(GpuTimer* const timer) NO_EXCEPT
{
    timer->created = false;
    timer->active = false;

    if (timer->queries) {
        memset(timer->queries, 0, sizeof(uint32) * timer->frame_count * timer->pass_count * 2);
        memset(timer->issued, 0, sizeof(uint32) * timer->frame_count);
    }
}

/**
 * Query handle of a pass in a frame slot
 *
 * @param GpuTimer* timer   Timer
 * @param int32     frame   Frame slot
 * @param int32     pass    Pass
 * @param int32     end     0 = begin, 1 = end
 *
 * @return uint32*
 */
FORCE_INLINE
uint32* gpu_timer_query(const GpuTimer* const timer, int32 frame, int32 pass, int32 end) NO_EXCEPT
{
    return &timer->queries[(frame * timer->pass_count + pass) * 2 + end];
}

/**
 * Latest measured GPU time of a pass
 *
 * @param GpuTimer* timer   Timer
 * @param int32     pass    Pass
 *
 * @return uint64 [ns]
 */
FORCE_INLINE
uint64 gpu_timer_ns(const GpuTimer* const timer, int32 pass) NO_EXCEPT
{
    return timer->ns[pass];
}

/**
 * Writes the latest GPU times into the profiler slot of the current frame
 *
 * The total column is the GPU time of the pass in profiler units (rdtsc ticks, comparable to the CPU rows),
 * the self time excludes the time of the child passes.
 *
 * @param GpuTimer*     timer       Timer
 * @param int32         pass_count  Number of passes in the tables (<= timer->pass_count)
 * @param const int32*  profile_ids Profiler entry per pass
 * @param const char**  names       Name in the profiler table per pass
 * @param const int32*  parents     Parent pass per pass (-1 = none)
 *
 * @return void
 */
inline
void gpu_timer_profile(
    const GpuTimer* const timer, int32 pass_count,
    const int32* const profile_ids, const char* const* const names, const int32* const parents
) NO_EXCEPT
{
    ASSERT_TRUE(pass_count <= timer->pass_count);
    if (!timer->active) {
        return;
    }

    // GPU ns -> profiler units (rdtsc ticks)
    const f64 ticks_per_ns = _time_ticks_per_us / 1000.0;

    const int32 pos = _perf_stats->pos.load() * PROFILE_SIZE;
    const bool session = _perf_stats->session_active.load() != 0;

    int64 ticks[32];
    int64 self[32];
    for (int32 p = 0; p < pass_count; ++p) {
        ticks[p] = (int64) ((f64) timer->ns[p] * ticks_per_ns);
        self[p] = ticks[p];
    }

    // Self time = the time that is not part of a child pass
    for (int32 p = 0; p < pass_count; ++p) {
        if (parents[p] >= 0) {
            self[parents[p]] -= ticks[p];
        }
    }

    for (int32 p = 0; p < pass_count; ++p) {
        if (!timer->ns[p]) {
            continue;
        }

        const int32 id = profile_ids[p];
        const int32 parent = parents[p];

        PerformanceProfileResult* const perf = &_perf_stats->perfs[pos + id];
        if (_perf_stats->names[id] != names[p]) {
            _perf_stats->names[id] = names[p];
        }

        perf->total_cycle = ticks[p];
        perf->self_cycle = oms_max(self[p], (int64) 0);
        perf->counter = 1;
        perf->parent = parent >= 0 ? (uint16) profile_ids[parent] : 0;

        if (session) {
            PerformanceProfileResult* const session_perf = &_perf_stats->perfs[MAX_PERFORMANCE_STATS_HISTORY * PROFILE_SIZE + id];
            ++session_perf->counter;
            session_perf->total_cycle += perf->total_cycle;
            session_perf->self_cycle += perf->self_cycle;
            session_perf->parent = perf->parent;
        }
    }
}

// Calls of the timer, only debug/internal builds time the GPU passes, like the PROFILE_* macros on the cpu
// The backend functions (gpu_timer_frame/begin/end) come from the backend file, e.g. gpuapi/opengl/GpuTimer.h
#if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
    #define GPU_TIMER_INIT(timer, buf, pass_count, frame_count) gpu_timer_init((timer), (buf), (pass_count), (frame_count))
    #define GPU_TIMER_FRAME(timer) gpu_timer_frame((timer))
    #define GPU_TIMER_PROFILE(timer, pass_count, profile_ids, names, parents) gpu_timer_profile((timer), (pass_count), (profile_ids), (names), (parents))
    #define GPU_TIMER_BEGIN(timer, pass) gpu_timer_begin((timer), (pass))
    #define GPU_TIMER_END(timer, pass) gpu_timer_end((timer), (pass))
#else
    #define GPU_TIMER_INIT(timer, buf, pass_count, frame_count) ((void) 0)
    #define GPU_TIMER_FRAME(timer) ((void) 0)
    #define GPU_TIMER_PROFILE(timer, pass_count, profile_ids, names, parents) ((void) 0)
    #define GPU_TIMER_BEGIN(timer, pass) ((void) 0)
    #define GPU_TIMER_END(timer, pass) ((void) 0)
#endif

#endif
