
#ifndef COMS_LOG_STATS_H
#define COMS_LOG_STATS_H

#include "../stdlib/Stdlib.h"
#include "../thread/Atomic.h"
#include "../thread/SpinlockStandalone.h"
#include "../utils/SimpleStringUtils.h"
#include "Log.h"

#if _WIN32
    #include "../platform/win32/threading/Atomic.h"
#elif __linux__
    #include "../platform/linux/threading/Atomic.h"
#endif

#ifndef DEBUG_COUNTER
    // Defining the standard counter stat types if not already defined by the user
    #define DEBUG_COUNTER 1
    enum DebugCounter {
        DEBUG_COUNTER_MEM_ALLOC,
        DEBUG_COUNTER_STACK_ALLOC,
        DEBUG_COUNTER_GLOBAL_ALLOC,

        DEBUG_COUNTER_DRIVE_READ,
        DEBUG_COUNTER_DRIVE_WRITE,
        DEBUG_COUNTER_DRIVE_IO,

        DEBUG_COUNTER_THREAD,

        // How many threads are active, not just initialized
        DEBUG_COUNTER_THREAD_ACTIVE,

        // Thread pool: max. queued jobs / max. running jobs during a stats slot (logged by the thread pool)
        DEBUG_COUNTER_THREAD_POOL_QUEUED,
        DEBUG_COUNTER_THREAD_POOL_RUNNING,

        DEBUG_COUNTER_GPU_UPLOAD,
        // Draw calls: counted with STATS_INCREMENT_PERSISTENT_DEBUG at every draw call (render thread),
        // the render loop moves the total of a frame into the history (0 = no frame finished in that slot)
        DEBUG_COUNTER_GPU_DRAW_CALLS,
        DEBUG_COUNTER_GPU_DOWNLOAD,

        // Network byte transfer
        DEBUG_COUNTER_NETWORK_OUT_RAW,
        DEBUG_COUNTER_NETWORK_IN_RAW,
        DEBUG_COUNTER_NETWORK_IO_RAW,

        // Network packet transfer count
        DEBUG_COUNTER_NETWORK_OUT_COUNT,
        DEBUG_COUNTER_NETWORK_IN_COUNT,
        DEBUG_COUNTER_NETWORK_IO_COUNT,
        DEBUG_COUNTER_NETWORK_PING,
        DEBUG_COUNTER_NETWORK_PACKET_LOSS,

        // Asset information
        DEBUG_COUNTER_AUDIO_COUNT,

        // Delay of the audio that is mixed now in microseconds (queued in the sound api but not played yet)
        // Max of all mixers, only written when the mixers run (0 = no value)
        DEBUG_COUNTER_AUDIO_DELAY,

        // Mixes in which a sound caught up with its chunked loading (silence until the data is decoded)
        DEBUG_COUNTER_AUDIO_UNDERRUN,

        // Used to describe the open handles
        DEBUG_COUNTER_FILE_HANDLE_COUNT,
        DEBUG_COUNTER_LIB_HANDLE_COUNT,

        //////////////////////////////////////////
        // Mostly used for persistent logs
        //////////////////////////////////////////

        DEBUG_COUNTER_RAM_BYTES,
        DEBUG_COUNTER_VRAM_BYTES,

        // Used to find the largest individual memory request
        // This can be important to determine the max required size for a ring/buffer memory
        DEBUG_COUNTER_RING_MAX_REQUEST,
        DEBUG_COUNTER_BUFFER_MAX_REQUEST,
        DEBUG_COUNTER_BUFFER_MAX_USAGE,

        DEBUG_COUNTER_FPS,
        DEBUG_COUNTER_APM,

        DEBUG_COUNTER_SIZE
    };
#endif

#define MAX_STATS_COUNTER_HISTORY 95

// Seconds of the per second history (stats_snapshot_second()), 1 more than the longest rate window it is used for
#define MAX_STATS_SECOND_HISTORY 61

struct StatCounterHistory {
    // Only the debug stats (STATS_*_DEBUG) can be switched off (e.g. by a debug window)
    // The other stats are always collected, they are also shown to users (e.g. fps, apm, io activity, gpu upload)
    atomic<int32> is_active;

    standalone_spinlock32 lock;
    char _pad[ASSUMED_CACHE_LINE_SIZE - sizeof(standalone_spinlock32)];

    atomic<int32> pos;

    // This is used to activate/deactivate persistent debugging of a timeframe
    // See explanation in the comment below
    atomic<int32> session_active;

    // This contains all stats usually per frame in a 1D array
    // Why + 1? This is a trick because the last element will be used for debugging over a manual time frame
    // The developer basically can start a "debugging" session to record stats over multiple frames without resetting the data
    // This is useful to analyze information between two points in time (e.g. function call count etc.)
    int64 stats[(MAX_STATS_COUNTER_HISTORY + 1) * DEBUG_COUNTER_SIZE];

    // These are global stats (e.g. how many active file pointers to we have)
    atomic<int64> persistent_stats[DEBUG_COUNTER_SIZE];

    // Copy of persistent_stats once per second (ring buffer, second_pos = next slot)
    // The frame history above only covers MAX_STATS_COUNTER_HISTORY frames (less than a second at high frame rates),
    // rates over seconds (e.g. bytes per second, actions per minute) are calculated from the running totals in here
    atomic<int32> second_pos;
    atomic<int32> second_count;
    uint64 second_times[MAX_STATS_SECOND_HISTORY];
    int64 second_stats[MAX_STATS_SECOND_HISTORY * DEBUG_COUNTER_SIZE];
};
static StatCounterHistory* _stats_counter = NULL;

/**
 * Sessions are for manual time frames
 * e.g. the programmer would like to log stats during a manually chose start and end time, likely across frames
 */
FORCE_INLINE
void stats_session_start() NO_EXCEPT
{
    _stats_counter->session_active.store(0);
    memset(
        &_stats_counter->stats[DEBUG_COUNTER_SIZE * MAX_STATS_COUNTER_HISTORY],
        0,
        DEBUG_COUNTER_SIZE * sizeof(int64)
    );
    _stats_counter->session_active.store(1);
}

FORCE_INLINE
void stats_session_end() NO_EXCEPT
{
    _stats_counter->session_active.store(0);
}

/**
 * Creates a snapshot of the current stats
 *
 * @return void
 */
FORCE_INLINE
void stats_snapshot() NO_EXCEPT
{
    if (!_stats_counter) {
        return;
    }

    atomic_increment_wrap_release(_stats_counter->pos, MAX_STATS_COUNTER_HISTORY);

    memset(
        (void *) &_stats_counter->stats[_stats_counter->pos.load() * DEBUG_COUNTER_SIZE],
        0,
        DEBUG_COUNTER_SIZE * sizeof(int64)
    );
}

/**
 * Stores the running totals (persistent_stats) in the per second history, once per second
 *
 * Only one thread may call it (the thread that calls stats_snapshot())
 *
 * @param uint64 now Current time in microseconds
 *
 * @return void
 */
inline
void stats_snapshot_second(uint64 now) NO_EXCEPT
{
    if (!_stats_counter) {
        return;
    }

    const int32 pos = _stats_counter->second_pos.load(memory_order_relaxed);
    const int32 count = _stats_counter->second_count.load(memory_order_relaxed);

    if (count) {
        const int32 newest = pos ? pos - 1 : MAX_STATS_SECOND_HISTORY - 1;
        if (now - _stats_counter->second_times[newest] < SEC_MICRO) {
            return;
        }
    }

    int64* const slot = &_stats_counter->second_stats[pos * DEBUG_COUNTER_SIZE];
    for (int32 i = 0; i < DEBUG_COUNTER_SIZE; ++i) {
        slot[i] = _stats_counter->persistent_stats[i].load(memory_order_relaxed);
    }

    _stats_counter->second_times[pos] = now;
    _stats_counter->second_count.store(oms_min(count + 1, MAX_STATS_SECOND_HISTORY), memory_order_relaxed);
    _stats_counter->second_pos.store((pos + 1) % MAX_STATS_SECOND_HISTORY, memory_order_release);
}

/**
 * Running total of a stat some seconds before the newest per second sample
 *
 * Only for stats with a running total (user stats, *_PERSISTENT)
 *
 * @param int32     id      DebugCounter
 * @param int32     seconds Seconds before the newest sample (clamped to the available samples)
 * @param uint64*   time    Output: time of the sample in microseconds (0 = no sample yet)
 *
 * @return int64 Running total at that time
 */
inline
int64 stats_second_total(int32 id, int32 seconds, uint64* const time) NO_EXCEPT
{
    *time = 0;
    if (!_stats_counter) {
        return 0;
    }

    const int32 pos = _stats_counter->second_pos.load(memory_order_acquire);
    const int32 count = _stats_counter->second_count.load(memory_order_relaxed);
    if (!count) {
        return 0;
    }

    // The oldest slot (= second_pos) is the next one that is overwritten -> never read
    const int32 back = oms_min(oms_min(seconds, count - 1), MAX_STATS_SECOND_HISTORY - 2);

    int32 index = pos - 1 - back;
    if (index < 0) {
        index += MAX_STATS_SECOND_HISTORY;
    }

    *time = _stats_counter->second_times[index];

    return _stats_counter->second_stats[index * DEBUG_COUNTER_SIZE + id];
}

/**
 * Change of a stat during the last completed second (e.g. bytes per second)
 *
 * Only for stats with a running total (user stats, *_PERSISTENT)
 *
 * @param int32 id DebugCounter
 *
 * @return int64 0 = less than 2 samples
 */
inline
int64 stats_second_delta(int32 id) NO_EXCEPT
{
    uint64 time_newest;
    uint64 time_previous;
    const int64 newest = stats_second_total(id, 0, &time_newest);
    const int64 previous = stats_second_total(id, 1, &time_previous);

    return time_newest != time_previous ? newest - previous : 0;
}

/**
 * Sets a counter variable
 *
 * User stats (debug_only = false) also store the value in persistent_stats (= latest value)
 * The history slot alone isn't enough to show the value to users: the slots advance with the application's
 * snapshot frequency (e.g. every rendered frame), the current slot is incomplete and other code may set the value
 * at a different frequency (e.g. the update thread)
 *
 * @param int32 id      Stats id
 * @param int64 value   New value
 * @param bool  debug_only  Should only log in debug
 *
 * @return void
 */
inline HOT_CODE
void stats_set(int32 id, int64 value = 1, bool debug_only = false) NO_EXCEPT
{
    if (!_stats_counter) {
        return;
    }

    // User stats are always collected, debug stats only while active
    if (!debug_only) {
        _stats_counter->persistent_stats[id].store(value, memory_order_relaxed);
    } else if (!_stats_counter->is_active.load(memory_order_relaxed)) {
        return;
    }

    atomic_set_relaxed(
        &_stats_counter->stats[_stats_counter->pos.load(memory_order_relaxed) * DEBUG_COUNTER_SIZE + id],
        value
    );

    if (_stats_counter->session_active.load(memory_order_relaxed)) {
        atomic_set_relaxed(
            &_stats_counter->stats[MAX_STATS_COUNTER_HISTORY * DEBUG_COUNTER_SIZE + id],
            value
        );
    }
}

/**
 * Increments a counter variable
 *
 * User stats (debug_only = false) also keep a running total in persistent_stats,
 * users are shown rates calculated from it (e.g. bytes per second)
 *
 * @param int32 id      Stats id
 * @param int64 by      Change amount
 * @param bool  debug_only  Should only log in debug
 *
 * @return void
 */
inline HOT_CODE
void stats_increment(int32 id, int64 by = 1, bool debug_only = false) NO_EXCEPT
{
    if (!_stats_counter) {
        return;
    }

    // User stats are always collected, debug stats only while active
    if (!debug_only) {
        _stats_counter->persistent_stats[id].fetch_add(by, memory_order_relaxed);
    } else if (!_stats_counter->is_active.load(memory_order_relaxed)) {
        return;
    }

    atomic_add_relaxed(
        &_stats_counter->stats[_stats_counter->pos.load(memory_order_relaxed) * DEBUG_COUNTER_SIZE + id],
        by
    );

    if (_stats_counter->session_active.load(memory_order_relaxed)) {
        atomic_add_relaxed(
            &_stats_counter->stats[MAX_STATS_COUNTER_HISTORY * DEBUG_COUNTER_SIZE + id],
            by
        );
    }
}

/**
 * Decrements a counter variable
 *
 * User stats (debug_only = false) also keep a running total in persistent_stats
 *
 * @param int32 id      Stats id
 * @param int64 by      Change amount
 * @param bool  debug_only  Should only log in debug
 *
 * @return void
 */
inline HOT_CODE
void stats_decrement(int32 id, int64 by = 1, bool debug_only = false) NO_EXCEPT
{
    if (!_stats_counter) {
        return;
    }

    // User stats are always collected, debug stats only while active
    if (!debug_only) {
        _stats_counter->persistent_stats[id].fetch_sub(by, memory_order_relaxed);
    } else if (!_stats_counter->is_active.load(memory_order_relaxed)) {
        return;
    }

    atomic_sub_relaxed(
        &_stats_counter->stats[_stats_counter->pos.load(memory_order_relaxed) * DEBUG_COUNTER_SIZE + id],
        by
    );

    if (_stats_counter->session_active.load(memory_order_relaxed)) {
        atomic_sub_relaxed(
            &_stats_counter->stats[MAX_STATS_COUNTER_HISTORY * DEBUG_COUNTER_SIZE + id],
            by
        );
    }
}

/**
 * Increments a counter variable
 *
 * @param int32 id  Stats id
 * @param int64 by  Change amount
 * @param bool  debug_only  Should only log in debug
 *
 * @return void
 */
inline HOT_CODE
void stats_increment_persistent(int32 id, int64 by = 1, bool debug_only = false) NO_EXCEPT
{
    if (!_stats_counter || (debug_only && !_stats_counter->is_active.load(memory_order_relaxed))) {
        return;
    }

    _stats_counter->persistent_stats[id].fetch_add(by, memory_order_relaxed);
}

/**
 * Decrements a counter variable
 *
 * @param int32 id  Stats id
 * @param int64 by  Change amount
 * @param bool  debug_only  Should only log in debug
 *
 * @return void
 */
inline HOT_CODE
void stats_decrement_persistent(int32 id, int64 by = 1, bool debug_only = false) NO_EXCEPT
{
    if (!_stats_counter || (debug_only && !_stats_counter->is_active.load(memory_order_relaxed))) {
        return;
    }

    _stats_counter->persistent_stats[id].fetch_sub(by, memory_order_relaxed);
}

/**
 * Logs the maximum value
 *
 * @param int32 id      Stats id
 * @param int64 value   Max value
 * @param bool  debug_only  Should only log in debug
 *
 * @return void
 */
inline HOT_CODE
void stats_max_persistent(int32 id, int64 value, bool debug_only = false) NO_EXCEPT
{
    if (!_stats_counter || (debug_only && !_stats_counter->is_active.load(memory_order_relaxed))) {
        return;
    }

    // Several threads may report the same stat -> only replace the value it was compared with
    // A failed exchange loads the current value into old
    atomic<int64>* const stat = &_stats_counter->persistent_stats[id];
    int64 old = stat->load(memory_order_relaxed);
    while (value > old && !stat->compare_exchange_weak(old, value, memory_order_relaxed)) {}
}

/**
 * Logs the minimum value
 *
 * @param int32 id      Stats id
 * @param int64 value   Min value
 * @param bool  debug_only  Should only log in debug
 *
 * @return void
 */
inline HOT_CODE
void stats_min_persistent(int32 id, int64 value, bool debug_only = false) NO_EXCEPT
{
    if (!_stats_counter || (debug_only && !_stats_counter->is_active.load(memory_order_relaxed))) {
        return;
    }

    atomic<int64>* const stat = &_stats_counter->persistent_stats[id];
    int64 old = stat->load(memory_order_relaxed);
    while (value < old && !stat->compare_exchange_weak(old, value, memory_order_relaxed)) {}
}

/**
 * Sets a counter variable
 *
 * @param int32 id      Stats id
 * @param int64 value   New value
 * @param bool  debug_only  Should only log in debug
 *
 * @return void
 */
inline HOT_CODE
void stats_counter_persistent(int32 id, int64 value, bool debug_only = false) NO_EXCEPT
{
    if (!_stats_counter || (debug_only && !_stats_counter->is_active.load(memory_order_relaxed))) {
        return;
    }

    _stats_counter->persistent_stats[id].store(value, memory_order_relaxed);
}

/**
 * Sets a counter variable
 *
 * @param int32 id      Stats id
 * @param int64 value   New value
 * @param bool  debug_only  Should only log in debug
 *
 * @return void
 */
inline HOT_CODE
void stats_max(int32 id, int64 value, bool debug_only = false) NO_EXCEPT
{
    if (!_stats_counter || (debug_only && !_stats_counter->is_active.load(memory_order_relaxed))) {
        return;
    }

    int64* const stat = &_stats_counter->stats[
        _stats_counter->pos.load(memory_order_relaxed) * DEBUG_COUNTER_SIZE + id
    ];
    int64 old = atomic_get_relaxed(stat);
    while (value > old) {
        const int64 prev = atomic_compare_exchange_strong_relaxed(stat, old, value);
        if (prev == old) {
            break;
        }

        old = prev;
    }
}

/**
 * Sets a counter variable
 *
 * @param int32 id      Stats id
 * @param int64 value   New value
 * @param bool  debug_only  Should only log in debug
 *
 * @return void
 */
inline HOT_CODE
void stats_min(int32 id, int64 value, bool debug_only = false) NO_EXCEPT
{
    if (!_stats_counter || (debug_only && !_stats_counter->is_active.load(memory_order_relaxed))) {
        return;
    }

    int64* const stat = &_stats_counter->stats[
        _stats_counter->pos.load(memory_order_relaxed) * DEBUG_COUNTER_SIZE + id
    ];
    int64 old = atomic_get_relaxed(stat);
    while (value < old) {
        const int64 prev = atomic_compare_exchange_strong_relaxed(stat, old, value);
        if (prev == old) {
            break;
        }

        old = prev;
    }
}

/**
 * Logs the stats to the logger,
 * which may output the data to a file if the buffer is filled
 *
 * @return void
 */
inline
void stats_log_to_file() NO_EXCEPT
{
    // we don't log an empty log pool
    if (!_stats_counter) {
        return;
    }

    MAYBE_UNUSED size_t count = DEBUG_COUNTER_SIZE;
    LOG_1("[BEGIN] Stats log (count %d)", (int32) count);
    PSEUDO_USE(count);

    MAYBE_UNUSED int32 size = sizeof(*_stats_counter);
    PSEUDO_USE(size);

    // Technically this isn't logging to a file, only if the end of the log buffer is reached
    LOG_1(simple_string_init((char *) _stats_counter, size), LogData(DATA_TYPE_BYTE_ARRAY));

    LOG_1("[END] Stats log");
}

#if LOG_LEVEL > 0
    #if (DEBUG || INTERNAL)
        #define STATS_SET_DEBUG(a, b) stats_set((a), (b), true)
        #define STATS_INCREMENT_DEBUG(a) stats_increment((a), 1, true)
        #define STATS_INCREMENT_BY_DEBUG(a, b) stats_increment((a), (b), true)
        #define STATS_DECREMENT_DEBUG(a) stats_decrement((a), 1, true)
        #define STATS_DECREMENT_BY_DEBUG(a, b) stats_decrement((a), (b), true)
        #define STATS_MAX_DEBUG(a, b) stats_max((a), (b), true)
        #define STATS_MIN_DEBUG(a, b) stats_min((a), (b), true)

        // Persistent stats, not per frame or tick
        #define STATS_INCREMENT_PERSISTENT_DEBUG(a) stats_increment_persistent((a), 1, true)
        #define STATS_INCREMENT_BY_PERSISTENT_DEBUG(a, b) stats_increment_persistent((a), (b), true)
        #define STATS_DECREMENT_PERSISTENT_DEBUG(a) stats_decrement_persistent((a), 1, true)
        #define STATS_DECREMENT_BY_PERSISTENT_DEBUG(a, b) stats_decrement_persistent((a), (b), true)

        #define STATS_COUNTER_PERSISTENT_DEBUG(a, b) stats_counter_persistent((a), (b), true)

        #define STATS_MAX_PERSISTENT_DEBUG(a, b) stats_max_persistent((a), (b), true)
        #define STATS_MIN_PERSISTENT_DEBUG(a, b) stats_min_persistent((a), (b), true)
    #else
        #define STATS_SET_DEBUG(a, b) ((void) 0)
        #define STATS_INCREMENT_DEBUG(a) ((void) 0)
        #define STATS_INCREMENT_BY_DEBUG(a, b) ((void) 0)
        #define STATS_DECREMENT_DEBUG(a) ((void) 0)
        #define STATS_DECREMENT_BY_DEBUG(a, b) ((void) 0)
        #define STATS_MAX_DEBUG(a, b) ((void) 0)
        #define STATS_MIN_DEBUG(a, b) ((void) 0)

        #define STATS_INCREMENT_PERSISTENT_DEBUG(a) ((void) 0)
        #define STATS_INCREMENT_BY_PERSISTENT_DEBUG(a, b) ((void) 0)
        #define STATS_DECREMENT_PERSISTENT_DEBUG(a) ((void) 0)
        #define STATS_DECREMENT_BY_PERSISTENT_DEBUG(a, b) ((void) 0)

        #define STATS_COUNTER_PERSISTENT_DEBUG(a, b) ((void) 0)

        #define STATS_MAX_PERSISTENT_DEBUG(a, b) ((void) 0)
        #define STATS_MIN_PERSISTENT_DEBUG(a, b) ((void) 0)
    #endif

    #define STATS_SET(a, b) stats_set((a), (b))
    #define STATS_INCREMENT(a) stats_increment((a), 1)
    #define STATS_INCREMENT_BY(a, b) stats_increment((a), (b))
    #define STATS_DECREMENT(a) stats_decrement((a), 1)
    #define STATS_DECREMENT_BY(a, b) stats_decrement((a), (b))
    #define STATS_MAX(a, b) stats_max((a), (b))
    #define STATS_MIN(a, b) stats_min((a), (b))

    // Persistent stats, not per frame or tick
    #define STATS_INCREMENT_PERSISTENT(a) stats_increment_persistent((a), 1)
    #define STATS_INCREMENT_BY_PERSISTENT(a, b) stats_increment_persistent((a), (b))
    #define STATS_DECREMENT_PERSISTENT(a) stats_decrement_persistent((a), 1)
    #define STATS_DECREMENT_BY_PERSISTENT(a, b) stats_decrement_persistent((a), (b))

    #define STATS_COUNTER_PERSISTENT(a, b) stats_counter_persistent((a), (b))

    #define STATS_MAX_PERSISTENT(a, b) stats_max_persistent((a), (b))
    #define STATS_MIN_PERSISTENT(a, b) stats_min_persistent((a), (b))

    #define STATS_SNAPSHOT() stats_snapshot()
    #define STATS_SNAPSHOT_SECOND(now) stats_snapshot_second(now)
    #define STATS_SESSION_START() stats_session_start()
    #define STATS_SESSION_END() stats_session_end()

    #define STATS_LOG_TO_FILE() stats_log_to_file()
#else
    #define STATS_SET_DEBUG(a, b) ((void) 0)
    #define STATS_INCREMENT_DEBUG(a) ((void) 0)
    #define STATS_INCREMENT_BY_DEBUG(a, b) ((void) 0)
    #define STATS_DECREMENT_DEBUG(a) ((void) 0)
    #define STATS_DECREMENT_BY_DEBUG(a, b) ((void) 0)
    #define STATS_MAX_DEBUG(a, b) ((void) 0)
    #define STATS_MIN_DEBUG(a, b) ((void) 0)

    #define STATS_INCREMENT_PERSISTENT_DEBUG(a) ((void) 0)
    #define STATS_INCREMENT_BY_PERSISTENT_DEBUG(a, b) ((void) 0)
    #define STATS_DECREMENT_PERSISTENT_DEBUG(a) ((void) 0)
    #define STATS_DECREMENT_BY_PERSISTENT_DEBUG(a, b) ((void) 0)

    #define STATS_COUNTER_PERSISTENT_DEBUG(a, b) ((void) 0)

    #define STATS_MAX_PERSISTENT_DEBUG(a, b) ((void) 0)
    #define STATS_MIN_PERSISTENT_DEBUG(a, b) ((void) 0)

    #define STATS_SET(a, b) ((void) 0)
    #define STATS_INCREMENT(a) ((void) 0)
    #define STATS_INCREMENT_BY(a, b) ((void) 0)
    #define STATS_DECREMENT(a) ((void) 0)
    #define STATS_DECREMENT_BY(a, b) ((void) 0)
    #define STATS_MAX(a, b) ((void) 0)
    #define STATS_MIN(a, b) ((void) 0)

    // Persistent stats, not per frame or tick
    #define STATS_INCREMENT_PERSISTENT(a) ((void) 0)
    #define STATS_INCREMENT_BY_PERSISTENT(a, b) ((void) 0)
    #define STATS_DECREMENT_PERSISTENT(a) ((void) 0)
    #define STATS_DECREMENT_BY_PERSISTENT(a, b) ((void) 0)
    #define STATS_COUNTER_PERSISTENT(a, b) ((void) 0)
    #define STATS_MAX_PERSISTENT(a, b) ((void) 0)
    #define STATS_MIN_PERSISTENT(a, b) ((void) 0)

    #define STATS_SNAPSHOT() ((void) 0)
    #define STATS_SNAPSHOT_SECOND(now) ((void) 0)
    #define STATS_SESSION_START() ((void) 0)
    #define STATS_SESSION_END() ((void) 0)
    #define STATS_LOG_TO_FILE() ((void) 0)
#endif

#endif