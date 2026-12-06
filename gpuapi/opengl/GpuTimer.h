/**
 * GPU time per pass with OpenGL timestamp queries (see gpuapi/GpuTimer.h)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_OPENGL_GPU_TIMER_H
#define COMS_GPUAPI_OPENGL_GPU_TIMER_H

#include "../../stdlib/Stdlib.h"
#include "../../log/PerformanceProfiler.h"
#include "../GpuTimer.h"
#include "Opengl.h"

/**
 * Starts the GPU timing of a new frame: reads the results of the frame slot that is reused now
 *
 * Must be called once per frame on the render thread before the first gpu_timer_begin().
 * Afterwards gpu_timer_profile() can write the results into the profiler.
 *
 * @param GpuTimer* timer Timer
 *
 * @return void
 */
inline
void gpu_timer_frame(GpuTimer* const timer) NO_EXCEPT
{
    timer->active = false;
    if (!timer->queries || !_perf_stats || !_perf_stats->is_active.load()) {
        return;
    }

    if (!timer->created) {
        glCreateQueries(GL_TIMESTAMP, timer->frame_count * timer->pass_count * 2, timer->queries);
        timer->created = true;
    }

    timer->frame = (timer->frame + 1) % timer->frame_count;

    // Results of the frame that used this slot frame_count frames ago
    // (not available yet = the GPU is even further behind -> the old value stays)
    const uint32 issued = timer->issued[timer->frame];
    for (int32 p = 0; p < timer->pass_count; ++p) {
        if (!(issued & (1U << p))) {
            continue;
        }

        GLint available = 0;
        glGetQueryObjectiv(*gpu_timer_query(timer, timer->frame, p, 1), GL_QUERY_RESULT_AVAILABLE, &available);
        if (!available) {
            continue;
        }

        GLuint64 begin = 0;
        GLuint64 end = 0;
        glGetQueryObjectui64v(*gpu_timer_query(timer, timer->frame, p, 0), GL_QUERY_RESULT, &begin);
        glGetQueryObjectui64v(*gpu_timer_query(timer, timer->frame, p, 1), GL_QUERY_RESULT, &end);

        timer->ns[p] = end > begin ? (uint64) (end - begin) : 0;
    }

    timer->issued[timer->frame] = 0;
    timer->active = true;
}

/**
 * Timestamp before the commands of a pass
 *
 * @param GpuTimer* timer   Timer
 * @param int32     pass    Pass
 *
 * @return void
 */
FORCE_INLINE
void gpu_timer_begin(GpuTimer* const timer, int32 pass) NO_EXCEPT
{
    if (!timer->active) {
        return;
    }

    glQueryCounter(*gpu_timer_query(timer, timer->frame, pass, 0), GL_TIMESTAMP);
}

/**
 * Timestamp after the commands of a pass
 *
 * @param GpuTimer* timer   Timer
 * @param int32     pass    Pass
 *
 * @return void
 */
FORCE_INLINE
void gpu_timer_end(GpuTimer* const timer, int32 pass) NO_EXCEPT
{
    if (!timer->active) {
        return;
    }

    glQueryCounter(*gpu_timer_query(timer, timer->frame, pass, 1), GL_TIMESTAMP);
    timer->issued[timer->frame] |= 1U << pass;
}

/**
 * Deletes the OpenGL queries (render thread)
 *
 * @param GpuTimer* timer Timer
 *
 * @return void
 */
inline
void gpu_timer_free(GpuTimer* const timer) NO_EXCEPT
{
    if (!timer->created) {
        return;
    }

    glDeleteQueries(timer->frame_count * timer->pass_count * 2, timer->queries);
    timer->created = false;
}

#endif
