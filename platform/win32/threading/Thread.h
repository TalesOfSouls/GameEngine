/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_WIN32_THREADING_THREAD_H
#define COMS_PLATFORM_WIN32_THREADING_THREAD_H

#include "../../../stdlib/Stdlib.h"
#include "../TimeUtils.h"
#include "ThreadDefines.h"
#include <windows.h>
#include "../../../log/PerformanceProfiler.h"
#include "../../../memory/BufferMemory.cpp"

inline
void coms_thread_affinity_set(coms_pthread_t* const thread, int64 mask) NO_EXCEPT
{
    SetThreadAffinityMask(thread->h, (DWORD_PTR) mask);
}

/**
 * Lowers the priority of the calling thread (background work, e.g. the thread pool workers)
 *
 * When all cores are busy (e.g. a map generation on all workers) the interactive threads (update, render) are
 * scheduled first, otherwise they lose whole time slices (20-40 ms) to the workers -> visible stutters.
 * The background threads still get all the cpu time the interactive threads don't use.
 *
 * @return void
 */
inline
void coms_thread_priority_background() NO_EXCEPT
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
}

/**
 * Raises the priority of the calling thread (audio mixing)
 *
 * The audio is mixed only a few milliseconds ahead, the thread must run in time even if all cores are busy.
 * Only for threads that sleep most of the time and never wait for slow work, it is scheduled before everything else.
 *
 * @return void
 */
inline
void coms_thread_priority_audio() NO_EXCEPT
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
}

inline
int32 coms_pthread_create(
    coms_pthread_t* const __restrict thread,
    void*,
    ThreadJobFunc start_routine,
    void* const __restrict arg
) NO_EXCEPT
{
    ASSERT_TRUE(thread);
    ASSERT_TRUE(start_routine);

    thread->h = CreateThread(NULL, 0, start_routine, arg, 0, NULL);
    if (thread->h == NULL) {
        LOG_1("Thread creation failed");
        return -1;
    }

    thread->id = (int32) GetThreadId(thread->h);
    THREAD_LOG_CREATE(thread->id);

    return thread->id;
}

FORCE_INLINE
int32 coms_pthread_join(coms_pthread_t& thread, void**) NO_EXCEPT
{
    WaitForSingleObject(thread.h, INFINITE);
    CloseHandle(thread.h);
    THREAD_LOG_DELETE(thread.id);

    return 0;
}

FORCE_INLINE
bool coms_pthreads_are_running(const coms_pthread_t* threads, int count, BufferMemory* mem) NO_EXCEPT
{
    HANDLE* h_temp;
    BUFFER_STACK_MEMORY(mem, (byte **) &h_temp, count * sizeof(HANDLE), alignof(HANDLE));

    for (int i = 0; i < count; ++i) {
        h_temp[i] = threads[i].h;
    }

    DWORD result = WaitForMultipleObjects(count, h_temp, false, 0);

    return result == WAIT_TIMEOUT;
}

FORCE_INLINE
bool coms_pthread_is_running(const coms_pthread_t& thread) NO_EXCEPT
{
    DWORD result = WaitForSingleObject(thread.h, 0);
    return result == WAIT_TIMEOUT;
}

FORCE_INLINE
int32 coms_pthread_detach(coms_pthread_t& thread) NO_EXCEPT
{
    CloseHandle(thread.h);

    return 0;
}

// WARNING: We don't support windows events since they are much slower than conditional variables/mutexes
FORCE_INLINE
int32 coms_pthread_cond_init(mutex_cond* const __restrict cond, coms_pthread_condattr_t*) NO_EXCEPT
{
    ASSERT_TRUE(cond);
    InitializeConditionVariable(cond);

    return 0;
}

FORCE_INLINE
int32 coms_pthread_cond_destroy(mutex_cond*) NO_EXCEPT
{
    /* Windows does not have a destroy for conditionals */
    return 0;
}

// @question Can't we turn timespec in a typedef of uint64? I would like to avoid the time.h class
FORCE_INLINE
int32 mutex_condimedwait(
    mutex_cond* __restrict cond,
    mutex* __restrict mutex,
    const timespec* __restrict abstime
) NO_EXCEPT
{
    ASSERT_TRUE(cond);
    ASSERT_TRUE(mutex);

    if (!SleepConditionVariableCS(cond, mutex, timespec_to_ms(abstime))) {
        return 1;
    }

    return 0;
}

FORCE_INLINE
int32 coms_pthread_cond_wait(mutex_cond* __restrict cond, mutex* __restrict mutex) NO_EXCEPT
{
    ASSERT_TRUE(cond);
    ASSERT_TRUE(mutex);

    return mutex_condimedwait(cond, mutex, NULL);
}

FORCE_INLINE
int32 coms_pthread_cond_signal(mutex_cond* cond) NO_EXCEPT
{
    ASSERT_TRUE(cond);
    WakeConditionVariable(cond);

    return 0;
}

FORCE_INLINE
int32 coms_pthread_cond_broadcast(mutex_cond* cond) NO_EXCEPT
{
    ASSERT_TRUE(cond);
    WakeAllConditionVariable(cond);

    return 0;
}

FORCE_INLINE
int32 coms_pthread_rwlock_init(coms_pthread_rwlock_t* __restrict rwlock, const coms_pthread_rwlockattr_t* __restrict) NO_EXCEPT
{
    ASSERT_TRUE(rwlock);

    InitializeSRWLock(&rwlock->lock);
    rwlock->exclusive = false;

    return 0;
}

FORCE_INLINE
int32 coms_pthread_rwlock_destroy(coms_pthread_rwlock_t*) NO_EXCEPT
{
    return 0;
}

FORCE_INLINE
int32 coms_pthread_rwlock_rdlock(coms_pthread_rwlock_t* rwlock) NO_EXCEPT
{
    ASSERT_TRUE(rwlock);
    AcquireSRWLockShared(&rwlock->lock);

    return 0;
}

FORCE_INLINE
int32 coms_pthread_rwlock_tryrdlock(coms_pthread_rwlock_t* rwlock) NO_EXCEPT
{
    ASSERT_TRUE(rwlock);
    return !TryAcquireSRWLockShared(&rwlock->lock);
}

FORCE_INLINE
int32 coms_pthread_rwlock_wrlock(coms_pthread_rwlock_t* rwlock) NO_EXCEPT
{
    ASSERT_TRUE(rwlock);

    AcquireSRWLockExclusive(&rwlock->lock);
    rwlock->exclusive = true;

    return 0;
}

FORCE_INLINE
int32 coms_pthread_rwlock_trywrlock(coms_pthread_rwlock_t* rwlock) NO_EXCEPT
{
    ASSERT_TRUE(rwlock);

    BOOLEAN ret = TryAcquireSRWLockExclusive(&rwlock->lock);
    if (ret) {
        rwlock->exclusive = true;
    }

    return ret;
}

FORCE_INLINE
int32 coms_pthread_rwlock_unlock(coms_pthread_rwlock_t* rwlock) NO_EXCEPT
{
    ASSERT_TRUE(rwlock);

    if (rwlock->exclusive) {
        rwlock->exclusive = false;
        ReleaseSRWLockExclusive(&rwlock->lock);
    } else {
        ReleaseSRWLockShared(&rwlock->lock);
    }

    return 0;
}

FORCE_INLINE
uint32 pcthread_get_num_procs() NO_EXCEPT
{
    SYSTEM_INFO sysinfo;
    GetSystemInfo(&sysinfo);

    return sysinfo.dwNumberOfProcessors;
}

#define coms_pthread_exit(a) { return (a); }

FORCE_INLINE
int32 thread_current_id()
{
    return (int32) GetCurrentThreadId();
}

FORCE_INLINE
int32 thread_cpu_id()
{
    return (int32) GetCurrentProcessorNumber();
}

#endif