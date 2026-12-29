/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_MEMORY_BUFFER_MEMORY_C
#define COMS_MEMORY_BUFFER_MEMORY_C

#include "../stdlib/Stdlib.h"
#include "../log/Log.h"
#include "../log/Stats.h"
#include "../log/PerformanceProfiler.h"
#include "../log/DebugMemory.h"
#include "../system/Allocator.h"
#include "../thread/ThreadHelper.cpp"
#include "MemoryArena.h"
#include "BufferMemory.h"

inline
void buffer_init(
    BufferMemory* const buf,
    byte* const data,
    size_t size,
    int32 alignment = sizeof(size_t),
    int32 start_alignment = ASSUMED_CACHE_LINE_SIZE
) NO_EXCEPT
{
    ASSERT_TRUE(size);
    ASSERT_TRUE(MODULO_2(alignment, sizeof(int)) == 0);

    buf->memory = (byte *) ALIGN_UP((uintptr_t) data, start_alignment);

    buf->end = buf->memory + size;
    buf->head = buf->memory;
    buf->size = size;
    buf->alignment = alignment;

    ASSERT_MEM_ZERO(buf->memory, buf->size);
}

inline
void buffer_alloc(
    BufferMemory* const buf,
    size_t size,
    size_t max_size,
    int32 alignment = sizeof(size_t),
    int32 start_alignment = ASSUMED_CACHE_LINE_SIZE
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_BUFFER_ALLOC, (char *) NULL, PROFILE_FLAG_SHOULD_LOG);
    ASSERT_TRUE(size);
    ASSERT_TRUE(max_size >= size);
    ASSERT_TRUE(MODULO_2(alignment, sizeof(int)) == 0);

    size = ALIGN_UP(size, ASSUMED_CACHE_LINE_SIZE);
    max_size = ALIGN_UP(max_size, ASSUMED_CACHE_LINE_SIZE);
    LOG_1("[INFO] Allocating BufferMemory: %n B", size);

    byte* buffer = (byte *) platform_alloc_aligned(size, max_size, start_alignment);
    buffer_init(buf, buffer, size, alignment, start_alignment);

    STATS_INCREMENT_BY_DEBUG(DEBUG_COUNTER_MEM_ALLOC, buf->size);
}

FORCE_INLINE
void thrd_buffer_alloc(
    BufferMemory* const buf,
    size_t size,
    size_t max_size,
    int32 alignment = sizeof(size_t),
    int32 start_alignment = ASSUMED_CACHE_LINE_SIZE
) NO_EXCEPT
{
    buffer_alloc(buf, size, max_size, alignment, start_alignment);
    spinlock_init(&buf->lock);
}

inline
void buffer_alloc(
    BufferMemory* const buf,
    MemoryArena* const mem,
    size_t size,
    size_t max_size,
    int32 alignment = sizeof(size_t),
    int32 start_alignment = ASSUMED_CACHE_LINE_SIZE
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_BUFFER_ALLOC, (char *) NULL, PROFILE_FLAG_SHOULD_LOG);
    ASSERT_TRUE(size);
    ASSERT_TRUE(max_size >= size);
    ASSERT_TRUE(MODULO_2(alignment, sizeof(int)) == 0);

    size = ALIGN_UP(size, ASSUMED_CACHE_LINE_SIZE);
    max_size = ALIGN_UP(max_size, ASSUMED_CACHE_LINE_SIZE);
    LOG_1("[INFO] Allocating BufferMemory: %n B", size);

    MemoryArena* arena = mem_arena_add(
        mem,
        size,
        max_size,
        start_alignment
    );
    buffer_init(buf, arena->memory, size, alignment, start_alignment);
    STATS_INCREMENT_BY_DEBUG(DEBUG_COUNTER_MEM_ALLOC, buf->size);
}

FORCE_INLINE
void thrd_buffer_alloc(
    BufferMemory* const buf,
    MemoryArena* const mem,
    size_t size,
    size_t max_size,
    int32 alignment = sizeof(size_t),
    int32 start_alignment = ASSUMED_CACHE_LINE_SIZE
) NO_EXCEPT
{
    buffer_alloc(buf, mem, size, max_size, alignment, start_alignment);
    spinlock_init(&buf->lock);
}

inline
void buffer_free(BufferMemory* const buf) NO_EXCEPT
{
    platform_aligned_free((void **) &buf->memory);

    buf->size = 0;
    buf->memory = NULL;
}

FORCE_INLINE
void thrd_buffer_free(BufferMemory* const buf) NO_EXCEPT
{
    buffer_free(buf);
}

/**
 * Changes the committed size of a buffer (buffer_alloc() with max_size > size, the address stays the same)
 *
 * The content up to the smaller size is kept, the head is reset (the caller lays out the memory again).
 * Newly committed pages are zero, the memory that stays committed keeps its content.
 *
 * @param BufferMemory* buf     Buffer
 * @param size_t        size    New size (<= max_size of buffer_alloc())
 *
 * @return bool false if the memory can't be committed (the buffer is unchanged)
 */
inline
bool buffer_resize(BufferMemory* const buf, size_t size) NO_EXCEPT
{
    ASSERT_TRUE(size);
    size = ALIGN_UP(size, ASSUMED_CACHE_LINE_SIZE);

    if (!platform_alloc_aligned_resize(buf->memory, size)) {
        return false;
    }

    // The head is reset (same as buffer_reset), the debug region follows the committed size
    DEBUG_MEMORY_DELETE((uintptr_t) buf->memory, buf->head - buf->memory);
    DEBUG_MEMORY_RESIZE((uintptr_t) buf->memory, size);

    buf->size = size;
    buf->end = buf->memory + size;
    buf->head = buf->memory;

    return true;
}

inline
void buffer_free(BufferMemory* const buf, MemoryArena* const mem) NO_EXCEPT
{
    mem_arena_remove(mem, buf->memory);
    buf->size = 0;
    buf->memory = NULL;
}

FORCE_INLINE
void thrd_buffer_free(BufferMemory* const buf, MemoryArena* const mem) NO_EXCEPT
{
    buffer_free(buf, mem);
}

FORCE_INLINE
void thrd_buffer_init(
    BufferMemory* const buf,
    byte* data,
    size_t size,
    int32 alignment = sizeof(size_t),
    int32 start_alignment = ASSUMED_CACHE_LINE_SIZE
) NO_EXCEPT
{
    buffer_init(buf, data, size, alignment, start_alignment);
    spinlock_init(&buf->lock);
}

FORCE_INLINE
void buffer_reset(BufferMemory* const buf) NO_EXCEPT
{
    DEBUG_MEMORY_DELETE((uintptr_t) buf->memory, buf->end - buf->memory);
    buf->head = buf->memory;
}

FORCE_INLINE
void thrd_buffer_reset(BufferMemory* const buf) NO_EXCEPT
{
    SpinlockGuard _guard(&buf->lock, 0);
    buffer_reset(buf);
}

/**
 * Does a request fit into the remaining memory (e.g. sizes that come from a driver/runtime)?
 *
 * @param const BufferMemory*   buf         Buffer
 * @param size_t                size        Size of the request
 * @param int32                 alignment   Alignment of the request
 *
 * @return bool
 */
FORCE_INLINE
bool buffer_has_space(const BufferMemory* const buf, size_t size, int32 alignment = sizeof(size_t)) NO_EXCEPT
{
    const uintptr_t head = ALIGN_UP((uintptr_t) buf->head, (uintptr_t) alignment);

    return head + ALIGN_UP(size, (size_t) alignment) <= (uintptr_t) buf->end;
}

inline HOT_CODE
byte* memory_get(BufferMemory* const buf, size_t size, int32 alignment = sizeof(size_t)) NO_EXCEPT
{
    ASSERT_TRUE(size <= buf->size);

    buf->head = (byte *) ALIGN_UP((uintptr_t) buf->head, alignment);
    size = ALIGN_UP(size, alignment);

    ASSERT_TRUE(buf->head + size <= buf->end);

    DEBUG_MEMORY_WRITE((uintptr_t) buf->head, size);

    byte* const offset = buf->head;
    buf->head += size;

    ASSERT_TRUE(offset);
    ASSERT_STRICT((uintptr_t) offset + size < (uintptr_t) buf->end);
    STATS_MAX_PERSISTENT_DEBUG(DEBUG_COUNTER_BUFFER_MAX_REQUEST, size);
    STATS_MAX_PERSISTENT_DEBUG(DEBUG_COUNTER_BUFFER_MAX_USAGE, buf->head - buf->memory);

    return offset;
}

/**
 * Doesn't remove the internal memory pointer meaning a subsequent memory request will immediately overwrite this memory
 */
inline HOT_CODE
byte* memory_get_temp(BufferMemory* const buf, size_t size, int32 alignment = sizeof(size_t)) NO_EXCEPT
{
    ASSERT_TRUE(size <= buf->size);

    byte* head_temp = (byte *) ALIGN_UP((uintptr_t) buf->head, alignment);
    size = ALIGN_UP(size, alignment);

    ASSERT_TRUE(head_temp + size <= buf->end);

    DEBUG_MEMORY_WRITE((uintptr_t) buf->head, size);

    byte* const offset = head_temp;
    head_temp += size;

    ASSERT_TRUE(offset);
    ASSERT_STRICT((uintptr_t) offset + size < (uintptr_t) buf->end);
    STATS_MAX_PERSISTENT_DEBUG(DEBUG_COUNTER_BUFFER_MAX_REQUEST, size);
    STATS_MAX_PERSISTENT_DEBUG(DEBUG_COUNTER_BUFFER_MAX_USAGE, head_temp - buf->memory);

    DEBUG_MEMORY_DELETE((uintptr_t) head_temp, (size_t) ((uintptr_t) head_temp - (uintptr_t) buf->head));

    return offset;
}

FORCE_INLINE HOT_CODE
void memory_rewind(BufferMemory* const buf, void* old_head) NO_EXCEPT
{
    DEBUG_MEMORY_DELETE((uintptr_t) old_head, (size_t) ((uintptr_t) buf->head - (uintptr_t) old_head));
    buf->head = (byte *) old_head;
}

// Rewinds the BufferMemory after it leaves scope
// This is usually helpful if all you need is a larger stack memory
// Why would you use this instead of a specific stack memory implementation using the heap?
// Because you maybe don't want to have too many different memory arenas
// This way you can "abuse" the BufferMemory also as a automatic stack
struct BufferStackMemory {
    BufferMemory* buffer;
    byte* head_old;

    HOT_CODE inline
    explicit BufferStackMemory(
        BufferMemory* buf,
        byte** mem,
        size_t size,
        int32 alignment = sizeof(size_t)
    ) NO_EXCEPT
    {
        this->head_old = buf->head;
        *mem = memory_get(buf, size, alignment);
        this->buffer = buf;
    }

    /**
     * This is a pseudo stack memory request
     * We basically just want to store the current buffer head
     * This is useful when we perform a bunch of subsequent buffer interactions and want to reset the position later
     */
    HOT_CODE inline
    explicit BufferStackMemory(
        BufferMemory* buf
    ) NO_EXCEPT
    {
        this->head_old = buf->head;
        this->buffer = buf;
    }

    HOT_CODE inline
    ~BufferStackMemory() NO_EXCEPT
    {
        memory_rewind(this->buffer, this->head_old);
    }
};
#define BUFFER_STACK_MEMORY(buf, mem, size, alignment) BufferStackMemory __buffer_stack_##__func__##_##__LINE__((buf), (mem), (size), (alignment))
#define BUFFER_STACK_MEMORY_START(buf) BufferStackMemory __buffer_stack_##__func__##_##__LINE__((buf))

FORCE_INLINE
byte* thrd_memory_get(BufferMemory* const buf, size_t size, int32 alignment = sizeof(size_t)) NO_EXCEPT
{
    SpinlockGuard _guard(&buf->lock, 0);
    return memory_get(buf, size, alignment);
}

inline
void buffer_init(
    BufferMemory* const buf,
    BufferMemory* const data,
    size_t size,
    int32 alignment = sizeof(size_t),
    int32 start_alignment = ASSUMED_CACHE_LINE_SIZE
) NO_EXCEPT
{
    ASSERT_TRUE(size);
    ASSERT_TRUE(MODULO_2(alignment, sizeof(int)) == 0);

    buf->memory = memory_get(data, size, start_alignment);

    buf->end = buf->memory + size;
    buf->head = buf->memory;
    buf->size = size;
    buf->alignment = alignment;

    ASSERT_MEM_ZERO(buf->memory, buf->size);
}

inline
int64 buffer_dump(const BufferMemory* const buf, byte* data) NO_EXCEPT
{
    const byte* const start = data;

    data = write_le(data, buf->size);
    data = write_le(data, (uint64) (buf->head - buf->memory));
    data = write_le(data, buf->alignment);
    data = write_le(data, (uint64) (buf->end - buf->memory));

    // All memory is handled in the buffer -> simply copy the buffer
    memcpy(data, buf->memory, buf->size);
    data += buf->size;

    return data - start;
}

FORCE_INLINE
int64 thrd_buffer_dump(BufferMemory* const buf, byte* data) NO_EXCEPT
{
    SpinlockGuard _guard(&buf->lock, 0);
    return buffer_dump(buf, data);
}

inline
int64 buffer_load(BufferMemory* const buf, const byte* data) NO_EXCEPT
{
    const byte* const start = data;

    data = read_le(data, &buf->size);

    uint64 head;
    data = read_le(data, &head);
    buf->head = buf->memory + head;

    data = read_le(data, &buf->alignment);

    uint64 end;
    data = read_le(data, &end);
    buf->end = buf->memory + end;

    memcpy(buf->memory, data, buf->size);
    data += buf->size;

    return data - start;
}

FORCE_INLINE
int64 thrd_buffer_load(BufferMemory* const buf, const byte* data) NO_EXCEPT
{
    SpinlockGuard _guard(&buf->lock, 0);
    return buffer_load(buf, data);
}

#define BUFFER_ELEMENT_GET(buf, struct_val) memory_get(buf, sizeof(struct_val), alignof(struct_val))

#endif