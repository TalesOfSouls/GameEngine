/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_LOG_PERFORMANCE_PROFILER_H
#define COMS_LOG_PERFORMANCE_PROFILER_H

#include "../stdlib/Stdlib.h"
#include "../thread/ThreadDefines.h"
#include "../utils/StringUtils.h"
#include "Log.h"

#ifndef PERFORMANCE_PROFILE_STATS
    // Defining the standard timing stat types if not already defined by the user
    #define PERFORMANCE_PROFILE_STATS 1
    enum ProfileStats : uint16 {
        PROFILE_TEMP,

        PROFILE_SLEEP, // Used to time sleep (careful, also used in spinlocks)
        PROFILE_MEMORY_ALLOC,
        PROFILE_FILE_UTILS,
        PROFILE_SYS_CALL, // Used to profile a wide arrange of sys calls
        PROFILE_ARENA_ALLOC,
        PROFILE_BUFFER_ALLOC,
        PROFILE_CHUNK_ALLOC,
        PROFILE_QUEUE_ALLOC,
        PROFILE_FRAGMENT_ALLOC,
        PROFILE_RING_ALLOC,
        PROFILE_DB_POOL_ALLOC,
        PROFILE_THREAD_POOL_ALLOC,
        PROFILE_MUTEX_LOCK,
        PROFILE_MUTEX_ACQUIRE,
        PROFILE_CMD_ITERATE,
        PROFILE_CMD_FONT_LOAD_SYNC,
        PROFILE_CMD_SHADER_LOAD_SYNC,
        PROFILE_CMD_LAYOUT_LOAD_SYNC,
        PROFILE_CMD_THEME_LOAD_SYNC,
        PROFILE_CMD_UI_LOAD_SYNC,
        PROFILE_CMD_ASSET_LOAD_SYNC,
        PROFILE_LAYOUT_FROM_DATA,
        PROFILE_LAYOUT_FROM_THEME,
        PROFILE_THEME_FROM_THEME,
        PROFILE_AUDIO_INIT,
        PROFILE_AUDIO_BUFFER_FILLABLE,
        PROFILE_AUDIO_PLAY_BUFFER,
        PROFILE_AUDIO_MIXER_MIX,
        PROFILE_ASSET_ARCHIVE_LOAD,
        PROFILE_ASSET_ARCHIVE_ASSET_LOAD,
        PROFILE_AMS_UPDATE,
        PROFILE_VERTEX_RECT_CREATE,
        PROFILE_VERTEX_TEXT_CREATE,
        PROFILE_PIPELINE_MAKE,
        PROFILE_THREADPOOL_WORK,

        PROFILE_INPUT_POLL,
        PROFILE_INPUT_UPDATE,
        PROFILE_INPUT_HANDLE,

        PROFILE_UI_UPDATE,
        PROFILE_UI_CACHE,
        PROFILE_UI_CACHE_CUSTOM,
        PROFILE_UI_CACHE_WINDOW,
        PROFILE_UI_CACHE_CHROMA_CODES,
        PROFILE_UI_CACHE_ELEMENT_HASH,
        PROFILE_UI_CACHE_ELEMENT_COPY,
        PROFILE_UI_CACHE_ELEMENT_GENERATE,
        PROFILE_UI_CACHE_TOTAL_COPY,
        PROFILE_UI_CACHE_CLIP,
        PROFILE_UI_CACHE_SCROLLBAR,
        PROFILE_UI_CACHE_POPUP_LAYOUT,
        PROFILE_UI_CACHE_BUTTON,
        PROFILE_UI_CACHE_LABEL,
        PROFILE_UI_CACHE_IMAGE,
        PROFILE_UI_CACHE_PANEL,
        PROFILE_UI_CACHE_CURSOR,
        PROFILE_UI_CACHE_CHECKBOX,
        PROFILE_UI_CACHE_SLIDER,
        PROFILE_UI_CACHE_INPUT,
        PROFILE_UI_CACHE_SELECT,
        PROFILE_UI_CACHE_OPTION_LIST,
        PROFILE_UI_CACHE_TAB,
        PROFILE_UI_CACHE_TABLE,
        PROFILE_UI_CACHE_COLOR_PICKER,
        PROFILE_UI_CACHE_COLOR_PANEL,

        // UI input handling
        PROFILE_UI_INPUT_POINTER,
        PROFILE_UI_INPUT_CODE,
        PROFILE_UI_INPUT_TEXT,
        PROFILE_UI_INPUT_NAVIGATE,

        // UI text files
        PROFILE_UI_LAYOUT_FROM_TXT,
        PROFILE_UI_THEME_FROM_TXT,

        PROFILE_MAIN, // Used to profile the main loop
        PROFILE_RENDER, // Used to profile the render loop
        PROFILE_GPU, // Used to profile the total gpu time

        PROFILE_SIZE
    };
#endif

enum PerformanceProfileFlag : uint32 {
    PROFILE_FLAG_NONE = 0,

    // Stateless allows to ONLY output to log instead of storing the performance data in an array
    PROFILE_FLAG_STATELESS = 1 << 0,

    // Should be logged as well instead of just storing it in memory
    PROFILE_FLAG_SHOULD_LOG = 1 << 1,

    // Should be added to history, sometimes we don't want any historic data for a performance metric
    PROFILE_FLAG_ADD_HISTORY = 1 << 2,
};

// The name is the same for every slot of an id -> stored once in PerformanceStatHistory::names (24 instead of 32 bytes)
// counter > 0 = the profile ran in this slot (the slots are cleared by profile_performance_snapshot())
struct alignas(sizeof(size_t)) PerformanceProfileResult {
    // WARNING: rdtsc doesn't really return cycle count but we will just call it that
    int64 total_cycle;
    int64 self_cycle;

    uint32 counter;

    // Profile id of the parent scope (0 = none)
    uint16 parent;
};
static_assert(PROFILE_SIZE <= 0xFFFF, "PerformanceProfileResult::parent is a uint16");

// If we call PROFILE_SNAPSHOT after every frame this number is the same as the amount frames can store
#define MAX_PERFORMANCE_STATS_HISTORY 95
struct PerformanceStatHistory {
    atomic<int32> is_active;
    atomic<int32> pos;

    // This is used to activate/deactivate persistent debugging of a timeframe
    // See explanation in the comment below
    atomic<int32> session_active;

    // Name per profile id, set when the profile runs
    // Only read for entries with counter > 0: the pointers of a reloaded dll are only valid once the profile ran again
    const char* names[PROFILE_SIZE];

    // This contains all stats usually per frame in a 1D array
    // Why + 1? This is a trick because the last element will be used for debugging over a manual time frame
    // The developer basically can start a "debugging" session to record stats over multiple frames without resetting the data
    // This is useful to analyze information between two points in time (e.g. function call count etc.)
    alignas(sizeof(size_t)) PerformanceProfileResult perfs[(MAX_PERFORMANCE_STATS_HISTORY + 1) * PROFILE_SIZE];
};
static PerformanceStatHistory* _perf_stats = NULL;

FORCE_INLINE
void profile_performance_session_start() NO_EXCEPT
{
    _perf_stats->session_active.store(0);
    memset(
        &_perf_stats->perfs[PROFILE_SIZE * MAX_PERFORMANCE_STATS_HISTORY],
        0,
        PROFILE_SIZE * sizeof(PerformanceProfileResult)
    );
    _perf_stats->session_active.store(1);
}

FORCE_INLINE
void profile_performance_session_end() NO_EXCEPT
{
    _perf_stats->session_active.store(0);
}

/**
 * Creates a snapshot of the current performance logs
 *
 * @return void
 */
FORCE_INLINE
void profile_performance_snapshot() NO_EXCEPT
{
    if (!_perf_stats || !_perf_stats->is_active.load()) {
        return;
    }

    int32 pos = _perf_stats->pos.load(memory_order_acquire);
    OMS_WRAPPED_INCREMENT(pos, (int32) MAX_PERFORMANCE_STATS_HISTORY);

    memset(
        &_perf_stats->perfs[pos * PROFILE_SIZE],
        0,
        PROFILE_SIZE * sizeof(PerformanceProfileResult)
    );
    _perf_stats->pos.store(pos, memory_order_release);
}

struct PerformanceThreadHistory {
    int32 id;
    uint64 start;
    uint64 end;
    const char* name;
};

// Used to show historic values per thread unlike PerformanceStatHistory,
// which doesn't differentiate between threads
struct alignas(ASSUMED_CACHE_LINE_SIZE) PerformanceProfileThread {
    atomic<int32> thread_id;
    atomic<uint32> pos;

    // WARNING: This only shows the last tick but when rendering the rendering thread may be way slower
    // As a result you will only output every n-th tick
    atomic<uint64> tick;

    int32 cpu_id;

    const char* name;

    PerformanceThreadHistory history[MAX_PERFORMANCE_STATS_HISTORY + 1];
};
// How many threads do we support?
static int32 _perf_thread_history_count = 0;
static PerformanceProfileThread* _perf_thread_history;

/**
 * Used to create a new thread history
 * Every thread needs one if you want to store historic values
 *
 * @param int32         thread_id   Id of the thread
 * @param const char*   name        Name of the thread
 *
 * @return void
 */
inline
void thread_profile_history_create(int32 thread_id, const char* name = NULL) NO_EXCEPT
{
    for (int32 i = 1; i < _perf_thread_history_count; ++i) {
        int32 expected = 0;
        if (_perf_thread_history[i].thread_id.compare_exchange_strong(
                expected, thread_id
            )
        ) {
            _perf_thread_history[i].cpu_id = 0;
            _perf_thread_history[i].pos.store(0);
            _perf_thread_history[i].name = name;
            _perf_thread_history[i].tick.store(0);
            return;
        }
    }
}

/**
 * Sets the user defined name of a thread by id
 *
 * @param int32         thread_id   Id of the thread
 * @param const char*   name        Name of the thread
 *
 * @return void
 */
inline
void thread_profile_name(int32 thread_id, const char* name = NULL) NO_EXCEPT
{
    for (int32 i = 1; i < _perf_thread_history_count; ++i) {
        if (_perf_thread_history[i].thread_id.load() == thread_id) {
            _perf_thread_history[i].name = name;
            return;
        }
    }
}

/**
 * Marks a thread as no longer available for logging
 *
 * @param int32 thread_id Id of the thread
 *
 * @return void
 */
inline
void thread_profile_history_delete(int32 thread_id) NO_EXCEPT
{
    for (int32 i = 1; i < _perf_thread_history_count; ++i) {
        if (_perf_thread_history[i].thread_id.load() == thread_id) {
            _perf_thread_history[i].thread_id.store(0);
            return;
        }
    }
}

struct PerformanceThreadProfiler {
    bool is_active;
    int32 _id;
    uint64 start_cycle;

    HOT_CODE inline
    explicit PerformanceThreadProfiler(
        int32 id
    ) NO_EXCEPT
    {
        if (!_perf_stats || !_perf_stats->is_active.load() || !_perf_thread_history_count) {
            this->is_active = false;

            return;
        }

        this->is_active = true;
        this->_id = id;
        this->start_cycle = intrin_timestamp_counter();
    }

    HOT_CODE inline
    ~PerformanceThreadProfiler() NO_EXCEPT
    {
        if (!this->is_active) {
            return;
        }

        const uint64 end_cycle = intrin_timestamp_counter();

        for (int32 i = 0; i < _perf_thread_history_count; ++i) {
            if (_perf_thread_history[i].thread_id.load() == this->_id) {
                // Unsigned: a max with 0 wouldn't catch end < start (the difference wraps around)
                _perf_thread_history[i].tick.store(
                    end_cycle > this->start_cycle
                        ? end_cycle - this->start_cycle
                        : 0
                );

                return;
            }
        }
    }
};

/**
 * Logs the performance stats to the logger,
 * which may output the data to a file if the buffer is filled
 *
 * @return void
 */
inline
void performance_log_to_file() NO_EXCEPT
{
    // we don't log an empty log pool
    if (!_perf_stats) {
        return;
    }

    MAYBE_UNUSED const int32 count = PROFILE_SIZE;
    LOG_1("[BEGIN] Performance log (count %d)", count);
    PSEUDO_USE(count);

    MAYBE_UNUSED const int32 size = sizeof(*_perf_stats);
    LOG_1(simple_string_init((char *) _perf_stats, size), LogData(DATA_TYPE_BYTE_ARRAY));
    PSEUDO_USE(size);

    LOG_1("[END] Performance log");
}

/**
 * Logs the performance stats to the logger,
 * which may output the data to a file if the buffer is filled
 * The output format is CSV compatible
 *
 * @return void
 */
inline
void performance_log_to_file_formatted() NO_EXCEPT
{
    // we don't log an empty log pool
    if (!_perf_stats) {
        return;
    }

    MAYBE_UNUSED const int32 count = PROFILE_SIZE;
    LOG_1("[BEGIN] Formatted performance log (count %d)", count);
    PSEUDO_USE(count);

    const int32 pos = _perf_stats->session_active.load()
        ? MAX_PERFORMANCE_STATS_HISTORY * PROFILE_SIZE
        : _perf_stats->pos.load() * PROFILE_SIZE;

    char line[512];
    for (int32 i = 0; i < PROFILE_SIZE; ++i) {
        const PerformanceProfileResult* const perf = &_perf_stats->perfs[pos + i];
        if (perf->counter && _perf_stats->names[i]) {
            MAYBE_UNUSED const int32 length = sprintf_fast(
                line, sizeof(line) - 1, "%s;%l\n",
                _perf_stats->names[i],
                perf->total_cycle
            );

            LOG_1(simple_string_init((char *) line, length), LogData(DATA_TYPE_BYTE_ARRAY));
            PSEUDO_USE(length);
        }
    }

    LOG_1("[END] Performance log");
}

struct PerformanceProfiler;
// Used when sharing profiler across dlls and threads (threads unlikely)
static thread_local PerformanceProfiler** _perf_current_scope = NULL;
// Used when in dll or thread and no shared pointer found
static thread_local PerformanceProfiler* _perf_current_scope_internal;
struct PerformanceProfiler {
    bool is_active;
    bool is_wchar;

    const char* name;
    const char* info_msg;
    int32 _id;
    uint32 _flags;

    int64 start_cycle;
    int64 total_cycle;
    int64 self_cycle;

    PerformanceProfiler* parent;

    template<typename C = char>
    explicit PerformanceProfiler(
        int32 id,
        const char* __restrict scope_name,
        const C* __restrict info = (char *) NULL,
        uint32 flags = 0
    ) NO_EXCEPT
    {
        if (!_perf_stats || !_perf_stats->is_active.load()) {
            this->is_active = false;

            return;
        }

        this->is_active = true;
        this->is_wchar = is_same<C, wchar_t>::value;
        this->_id = id;

        this->name = scope_name;
        this->info_msg = (char *) info;
        this->_flags = flags;

        this->total_cycle = 0;
        this->self_cycle = 0;

        if (this->_flags & PROFILE_FLAG_STATELESS) {
            this->parent = NULL;
        } else if (_perf_current_scope) {
            this->parent = *_perf_current_scope;
            *_perf_current_scope = this;
        } else {
            this->parent = _perf_current_scope_internal;
            _perf_current_scope_internal = this;
        }

        this->start_cycle = intrin_timestamp_counter();
    }

    HOT_CODE
    ~PerformanceProfiler() NO_EXCEPT
    {
        if (!this->is_active) {
            return;
        }

        const uint64 end_cycle = intrin_timestamp_counter();
        // Unsigned: a max with 0 wouldn't catch end < start (the difference wraps around)
        this->total_cycle = end_cycle > (uint64) this->start_cycle
            ? (int64) (end_cycle - (uint64) this->start_cycle)
            : 0;

        this->self_cycle += total_cycle;

        const int32 pos = _perf_stats->pos.load() * PROFILE_SIZE;

        ++_perf_stats->perfs[pos + this->_id].counter;

        // Only written if it changed: a store would invalidate the cache line in the other threads every time
        if (_perf_stats->names[this->_id] != this->name) {
            _perf_stats->names[this->_id] = this->name;
        }

        // Store result in global history (not thread history)
        PerformanceProfileResult temp_perf = {};
        PerformanceProfileResult* const perf = (this->_flags & PROFILE_FLAG_STATELESS)
            ? &temp_perf
            : &_perf_stats->perfs[pos + this->_id];

        perf->total_cycle = this->total_cycle;
        perf->self_cycle = this->self_cycle;

        // Yes I know that the code in the if body is not thread safe...
        // session_active could've changed or in the worst case it could be a new debug session
        // In this case its fine we don't care
        if (_perf_stats->session_active.load()) {
            PerformanceProfileResult* const session_perf = &_perf_stats->perfs[MAX_PERFORMANCE_STATS_HISTORY * PROFILE_SIZE + this->_id];
            ++session_perf->counter;
            session_perf->total_cycle += this->total_cycle;
            session_perf->self_cycle += this->self_cycle;
        }

        // Add performance log to thread history
        if (this->_flags & PROFILE_FLAG_ADD_HISTORY && _perf_thread_history_count) {
            for (int32 i = 0; i < _perf_thread_history_count; ++i) {
                if (_perf_thread_history[i].thread_id.load() == _thread_local_id) {
                    const uint32 hist_pos = atomic_increment_wrap_acquire_release(
                        _perf_thread_history[i].pos,
                        (uint32) MAX_PERFORMANCE_STATS_HISTORY
                    );

                    _perf_thread_history[i].cpu_id = _thread_cpu_id;
                    _perf_thread_history[i].history[hist_pos].id = this->_id;
                    _perf_thread_history[i].history[hist_pos].start = this->start_cycle;
                    _perf_thread_history[i].history[hist_pos].end = end_cycle;
                    _perf_thread_history[i].history[hist_pos].name = this->name;

                    break;
                }
            }
        }

        if (!(this->_flags & PROFILE_FLAG_STATELESS)) {
            if (this->parent) {
                this->parent->self_cycle -= this->total_cycle;
                perf->parent = (uint16) this->parent->_id;
            }

            if (_perf_current_scope) {
                *_perf_current_scope = this->parent;
            } else {
                _perf_current_scope_internal = this->parent;
            }
        }

        if ((this->_flags & PROFILE_FLAG_STATELESS)
            || (this->_flags & PROFILE_FLAG_SHOULD_LOG)
        ) {
            if (this->info_msg && this->info_msg[0]) {
                if (this->is_wchar) {
                    LOG_2(
                        "[PERF] %s (%w): %n cycles",
                        this->name,
                        (const wchar_t *) this->info_msg,
                        perf->total_cycle,
                    );
                } else {
                    LOG_2(
                        "[PERF] %s (%s): %n cycles",
                        this->name,
                        this->info_msg,
                        perf->total_cycle,
                    );
                }
            } else {
                LOG_2(
                    "[PERF] %s: %n cycles",
                    this->name,
                    perf->total_cycle,
                );
            }
        }
    }
};

/**
 * Manually start a profiling section that doesn't end when leaving scope
 *
 * @param int32         id      Profiling id
 * @param const char*   name    Profiling name
 *
 * return void
 */
inline HOT_CODE
void performance_profiler_start(int32 id, const char* name = NULL) NO_EXCEPT
{
    if (!_perf_stats || !_perf_stats->is_active.load()) {
        return;
    }

    const int32 pos = _perf_stats->pos.load() * PROFILE_SIZE;

    if (_perf_stats->names[id] != name) {
        _perf_stats->names[id] = name;
    }

    PerformanceProfileResult* const perf = &_perf_stats->perfs[pos + id];
    perf->self_cycle -= (int64) intrin_timestamp_counter();
}

/**
 * Manually end a profiling section that previously got manually started
 *
 * @param int32 id Profiling id
 *
 * return void
 */
inline HOT_CODE
void performance_profiler_end(int32 id) NO_EXCEPT
{
    if (!_perf_stats || !_perf_stats->is_active.load()) {
        return;
    }

    const int32 pos = _perf_stats->pos.load() * PROFILE_SIZE;

    PerformanceProfileResult* const perf = &_perf_stats->perfs[pos + id];
    perf->self_cycle += intrin_timestamp_counter();
    perf->total_cycle = perf->self_cycle;

    // counter > 0 marks the entry as used in this slot (see PerformanceProfileResult)
    ++perf->counter;

    // Yes I know that the code in the if body is not thread safe...
    // session_active could've changed or in the worst case it could be a new debug session
    // In this case its fine we don't care
    if (_perf_stats->session_active.load()) {
            PerformanceProfileResult* const session_perf = &_perf_stats->perfs[MAX_PERFORMANCE_STATS_HISTORY * PROFILE_SIZE + id];
            ++session_perf->counter;
            session_perf->total_cycle += perf->total_cycle;
            session_perf->self_cycle += perf->self_cycle;
        }
}

// Unique variable name per line for the profiler scopes (2 levels are needed so that __LINE__ gets expanded)
#define PROFILE_CONCAT_INTERNAL(a, b) a##b
#define PROFILE_CONCAT(a, b) PROFILE_CONCAT_INTERNAL(a, b)

#if defined(LOG_LEVEL) && LOG_LEVEL > 0
    // Only these function can properly handle self-time calculation
    // Use these whenever you want to profile an entire function
    #if ((defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL))
        #define PROFILE_DEBUG(id, ...) PerformanceProfiler PROFILE_CONCAT(__profile_scope_, __LINE__)((id), __func__, ##__VA_ARGS__)
        #define PROFILE_START_DEBUG(id, ...) performance_profiler_start((id), ##__VA_ARGS__)
        #define PROFILE_END_DEBUG(id) performance_profiler_end((id))
        #define PROFILE_SCOPE_DEBUG(id, name) PerformanceProfiler PROFILE_CONCAT(__profile_scope_, __LINE__)((id), (name))
    #else
        #define PROFILE_DEBUG(id, ...) ((void) 0)
        #define PROFILE_START_DEBUG(id, ...) ((void) 0)
        #define PROFILE_END_DEBUG(id) ((void) 0)
        #define PROFILE_SCOPE_DEBUG(id, name) ((void) 0)
    #endif

    #define PROFILE(id, ...) PerformanceProfiler PROFILE_CONCAT(__profile_scope_, __LINE__)((id), __func__, ##__VA_ARGS__)
    #define PROFILE_START(id, ...) performance_profiler_start((id), ##__VA_ARGS__)
    #define PROFILE_END(id) performance_profiler_end((id))
    #define PROFILE_SCOPE(id, name) PerformanceProfiler PROFILE_CONCAT(__profile_scope_, __LINE__)((id), (name))

    // Moves the index of _perf_stats usually called after a completed frame
    #define PROFILE_SNAPSHOT() profile_performance_snapshot()

    #define PROFILE_LOG_TO_FILE() performance_log_to_file()
    #define PROFILE_LOG_FORMATTED() performance_log_to_file_formatted()

    // Used for profiling over an arbitrary time frame
    // Different from normal profiling which gets reset every frame
    #define PROFILE_SESSION_START() profile_performance_session_start()
    #define PROFILE_SESSION_END() profile_performance_session_end()

    #define THREAD_LOG_CREATE(id, ...) thread_profile_history_create((id), ##__VA_ARGS__)

    // Sets the name of a thread by thread id
    #define THREAD_LOG_NAME(id, name) thread_profile_name((id), (name))
    #define THREAD_LOG_DELETE(id) thread_profile_history_delete((id))

    // Starts a new thread tick which is used to measure how long a frame/thread cycle is
    #define THREAD_TICK(id) PerformanceThreadProfiler PROFILE_CONCAT(__profile_thread_, __LINE__)((id))
#else
    #define PROFILE_DEBUG(id, ...) ((void) 0)
    #define PROFILE_START_DEBUG(id, ...) ((void) 0)
    #define PROFILE_END_DEBUG(id) ((void) 0)
    #define PROFILE_SCOPE_DEBUG(id, name) ((void) 0)

    #define PROFILE(id, ...) ((void) 0)
    #define PROFILE_START(id, ...) ((void) 0)
    #define PROFILE_END(id) ((void) 0)
    #define PROFILE_SCOPE(id, name) ((void) 0)

    #define PROFILE_SNAPSHOT() ((void) 0)
    #define PROFILE_LOG_TO_FILE() ((void) 0)
    #define PROFILE_LOG_FORMATTED() ((void) 0)

    #define PROFILE_SESSION_START() ((void) 0)
    #define PROFILE_SESSION_END() ((void) 0)

    #define THREAD_LOG_CREATE(id, ...) ((void) 0)
    #define THREAD_LOG_NAME(id, name) ((void) 0)
    #define THREAD_LOG_DELETE(id) ((void) 0)
#endif

#endif