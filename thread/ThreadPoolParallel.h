/**
 * Parallel loop on the thread pool
 *
 * The calling thread works on the items as well and only waits for the items the helper jobs already claimed
 *      -> no deadlock if the pool is busy or if the caller is a pool job itself (late helpers find no items left)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_THREADS_THREAD_POOL_PARALLEL_H
#define COMS_THREADS_THREAD_POOL_PARALLEL_H

#include "../stdlib/Stdlib.h"
#include "Atomic.h"
#include "ThreadPool.cpp"

typedef void (*ThreadPoolParallelFunc)(void* arg, int32 index);

// State of a parallel loop (zeroed before the first use, one loop at a time)
// Persistent (not on the stack): helper jobs that start after the loop ended still read it
struct ThreadPoolParallel {
    ThreadPoolParallelFunc work;
    void* arg;
    int32 count;

    // Next unclaimed item + finished items
    atomic<int32> next;
    atomic<int32> done;

    // Helper jobs that were queued and haven't finished yet (the block is only reused once they are gone)
    atomic<int32> helpers;
};

/**
 * Helper job of a parallel loop: claims + processes items until none are left
 *
 * @param void* arg ThreadPoolJob (arg = ThreadPoolParallel*)
 *
 * @return void
 */
static
void thread_pool_parallel_helper(void* arg) NO_EXCEPT
{
    ThreadPoolParallel* const parallel = (ThreadPoolParallel *) ((ThreadPoolJob *) arg)->arg;

    while (true) {
        const int32 i = parallel->next.fetch_add(1);
        if (i >= parallel->count) {
            break;
        }

        parallel->work(parallel->arg, i);
        parallel->done.fetch_add(1, memory_order_release);
    }

    parallel->helpers.fetch_sub(1, memory_order_release);
}

/**
 * Runs work(arg, 0 .. count - 1) on the calling thread + the thread pool, returns once all items are done
 *
 * @param ThreadPool*               pool        Thread pool (NULL = serial)
 * @param ThreadPoolParallel*       parallel    State of the loop
 * @param ThreadPoolParallelFunc    work        Work function
 * @param void*                     arg         Work data
 * @param int32                     count       Number of items
 *
 * @return void
 */
static inline
void thread_pool_parallel_run(
    ThreadPool* const pool, ThreadPoolParallel* const parallel,
    ThreadPoolParallelFunc work, void* arg, int32 count
) NO_EXCEPT
{
    // Helpers of the previous loop are still queued -> serial (they must not see new items)
    if (!pool || parallel->helpers.load(memory_order_acquire) != 0 || count < 2) {
        for (int32 i = 0; i < count; ++i) {
            work(arg, i);
        }

        return;
    }

    parallel->work = work;
    parallel->arg = arg;
    parallel->count = count;
    parallel->next.store(0);
    parallel->done.store(0);

    const int32 helpers = oms_min(pool->size - 1, count - 1);
    for (int32 h = 0; h < helpers; ++h) {
        ThreadPoolJob* const job = thread_pool_add_work_start(pool);
        if (!job) {
            break;
        }

        parallel->helpers.fetch_add(1);
        job->func = thread_pool_parallel_helper;
        job->arg = parallel;
        job->mem_size = 0;
        thread_pool_add_work_end(pool, job);
    }

    while (true) {
        const int32 i = parallel->next.fetch_add(1);
        if (i >= count) {
            break;
        }

        work(arg, i);
        parallel->done.fetch_add(1, memory_order_release);
    }

    while (parallel->done.load(memory_order_acquire) < count) {
        thread_usleep(100);
    }

    // Late helpers must not run the work of the next loop (count stays reached)
    parallel->next.store(0x40000000);
}

#endif
