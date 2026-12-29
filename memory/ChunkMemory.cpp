/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_MEMORY_CHUNK_MEMORY_C
#define COMS_MEMORY_CHUNK_MEMORY_C

#include "ChunkMemory.h"
#include "../utils/BitUtils.h"
#include "../log/Log.h"
#include "../log/Stats.h"
#include "../log/PerformanceProfiler.h"
#include "../log/DebugMemory.h"
#include "BufferMemory.cpp"
#include "../system/Allocator.h"
#include "../thread/ThreadHelper.cpp"
#include "../thread/Atomic.h"

// The chunk size is aligned up, otherwise a chunk could start at an unaligned address
// (e.g. element_size = 10, alignment = 8 => chunk_size = 16)
CONSTEXPR FORCE_INLINE
size_t chunk_size_element(int32 element_size, int32 alignment = sizeof(size_t)) NO_EXCEPT
{
    return ALIGN_UP((size_t) element_size, (size_t) alignment);
}

CONSTEXPR FORCE_INLINE
size_t chunk_size_total(int32 capacity, int32 element_size, int32 alignment = sizeof(size_t)) NO_EXCEPT
{
    element_size = (int32) chunk_size_element(element_size, alignment);

    return capacity * element_size
        + sizeof(size_t) * ceil_div_pow2<(sizeof(size_t) * 8)>(capacity) // free
        + alignof(size_t) * 2; // overhead for alignment
}

// INFO: A chunk count of 2^n is recommended for maximum performance
inline
void chunk_alloc(
    ChunkMemory* const buf,
    int32 capacity,
    int32 max_capacity,
    int32 element_size,
    int32 alignment = sizeof(size_t),
    int32 start_alignment = ASSUMED_CACHE_LINE_SIZE
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_CHUNK_ALLOC, (char *) NULL, PROFILE_FLAG_SHOULD_LOG);
    ASSERT_TRUE(element_size);
    ASSERT_TRUE(capacity);
    ASSERT_TRUE(max_capacity >= capacity);
    ASSERT_TRUE(MODULO_2(alignment, sizeof(int)) == 0);

    LOG_1("[INFO] Allocating ChunkMemory");

    element_size = (int32) chunk_size_element(element_size, alignment);
    const size_t size = chunk_size_total(capacity, element_size, alignment);
    const size_t max_size = chunk_size_total(max_capacity, element_size, alignment);

    buf->memory = (byte *) platform_alloc_aligned(size, max_size, start_alignment);

    buf->capacity = capacity;
    buf->size = size;
    buf->chunk_size = element_size;
    buf->last_pos = -1;
    buf->alignment = alignment;
    buf->free = (size_t *) ALIGN_UP(
        (size_t) ((uintptr_t) (buf->memory + capacity * element_size)),
        (size_t) alignof(size_t)
    );
    //memset((void *) buf->free, 0, sizeof(size_t) * ceil_div_pow2<(int32) (sizeof(size_t) * 8)>(capacity));
    ASSERT_MEM_ZERO(buf->memory, buf->size);

    LOG_1("[INFO] Allocated ChunkMemory: %n B", buf->size);
}

inline
void chunk_alloc(
    ChunkMemory* const buf,
    MemoryArena* mem,
    int32 capacity,
    int32 max_capacity,
    int32 element_size,
    int32 alignment = sizeof(size_t),
    int32 start_alignment = ASSUMED_CACHE_LINE_SIZE
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_CHUNK_ALLOC, (char *) NULL, PROFILE_FLAG_SHOULD_LOG);
    ASSERT_TRUE(element_size);
    ASSERT_TRUE(capacity);
    ASSERT_TRUE(max_capacity >= capacity);
    ASSERT_TRUE(MODULO_2(alignment, sizeof(int)) == 0);

    LOG_1("[INFO] Allocating ChunkMemory");

    element_size = (int32) chunk_size_element(element_size, alignment);
    const size_t size = chunk_size_total(capacity, element_size, alignment);
    const size_t max_size = chunk_size_total(max_capacity, element_size, alignment);

    MemoryArena* arena = mem_arena_add(mem, size, max_size, start_alignment);
    buf->memory = (byte *) arena->memory;

    buf->capacity = capacity;
    buf->size = size;
    buf->chunk_size = element_size;
    buf->last_pos = -1;
    buf->alignment = alignment;
    buf->free = (size_t *) ALIGN_UP(
        (size_t) ((uintptr_t) (buf->memory + capacity * element_size)),
        (size_t) alignof(size_t)
    );
    //memset((void *) buf->free, 0, sizeof(size_t) * ceil_div_pow2<(int32) (sizeof(size_t) * 8)>(capacity));
    ASSERT_MEM_ZERO(buf->memory, buf->size);

    LOG_1("[INFO] Allocated ChunkMemory: %n B", buf->size);
}

inline
void chunk_init(
    ChunkMemory* const buf,
    BufferMemory* const data,
    int32 capacity,
    int32 element_size,
    int32 alignment = sizeof(size_t),
    int32 start_alignment = ASSUMED_CACHE_LINE_SIZE
) NO_EXCEPT
{
    ASSERT_TRUE(element_size);
    ASSERT_TRUE(capacity);
    ASSERT_TRUE(MODULO_2(alignment, sizeof(int)) == 0);

    element_size = (int32) chunk_size_element(element_size, alignment);

    const size_t size = chunk_size_total(capacity, element_size, alignment);

    buf->memory = memory_get(data, size, start_alignment);

    buf->capacity = capacity;
    buf->size = size;
    buf->chunk_size = element_size;
    buf->last_pos = -1;
    buf->alignment = alignment;
    buf->free = (size_t *) ALIGN_UP((uintptr_t) (buf->memory + capacity * element_size), alignof(size_t));
    //memset((void *) buf->free, 0, sizeof(size_t) * ceil_div_pow2<(int32) (sizeof(size_t) * 8)>(capacity));

    ASSERT_MEM_ZERO(buf->memory, buf->size);
}

inline
void chunk_init(
    ChunkMemory* const buf,
    byte* const data,
    int32 capacity,
    int32 element_size,
    int32 alignment = sizeof(size_t),
    int32 start_alignment = ASSUMED_CACHE_LINE_SIZE
) NO_EXCEPT
{
    ASSERT_TRUE(element_size);
    ASSERT_TRUE(capacity);
    ASSERT_TRUE(MODULO_2(alignment, sizeof(int)) == 0);

    element_size = (int32) chunk_size_element(element_size, alignment);

    const size_t size = chunk_size_total(capacity, element_size, alignment);

    buf->memory = (byte *) ALIGN_UP((uintptr_t) data, start_alignment);

    buf->capacity = capacity;
    buf->size = size;
    buf->chunk_size = element_size;
    buf->last_pos = -1;
    buf->alignment = alignment;
    buf->free = (size_t *) ALIGN_UP(
        (uintptr_t) (buf->memory + capacity * element_size),
        (size_t) alignof(size_t)
    );
    //memset((void *) buf->free, 0, sizeof(size_t) * ceil_div_pow2<(int32) (sizeof(size_t) * 8)>(capacity));

    ASSERT_MEM_ZERO(buf->memory, buf->size);
}

inline
void chunk_free(ChunkMemory* const buf) NO_EXCEPT
{
    DEBUG_MEMORY_DELETE((uintptr_t) buf->memory, buf->size);

    platform_aligned_free((void **) &buf->memory);

    buf->size = 0;
    buf->memory = NULL;
}

inline
void chunk_free(ChunkMemory* const buf, MemoryArena* mem) NO_EXCEPT
{
    DEBUG_MEMORY_DELETE((uintptr_t) buf->memory, buf->size);

    mem_arena_remove(mem, buf->memory);

    buf->size = 0;
    buf->memory = NULL;
}

FORCE_INLINE
size_t* chunk_find_free_array(const ChunkMemory* const buf) NO_EXCEPT
{
    return (size_t *) ALIGN_UP(
        (uintptr_t) (buf->memory + buf->capacity * buf->chunk_size),
        (size_t) alignof(size_t)
    );
}

CONSTEXPR FORCE_INLINE
uint32 chunk_id_from_memory(uintptr_t memory, uintptr_t pos, size_t chunk_size) NO_EXCEPT
{
    return (uint32) ((pos - memory) / chunk_size);
}

FORCE_INLINE
uint32 chunk_id_from_memory(void* memory, void* pos, size_t chunk_size) NO_EXCEPT
{
    return (uint32) (((uintptr_t)pos - (uintptr_t)memory) / chunk_size);
}

/**
 * Used to calculate how many chunks we need to reserve size
 */
FORCE_INLINE
int32 chunk_element_count(const ChunkMemory* const buf, size_t size) {
    return (int32) ((size + buf->chunk_size - 1) / buf->chunk_size);
}

FORCE_INLINE FORCE_FLATTEN
byte* chunk_element_get(const ChunkMemory* const buf, int32 element) NO_EXCEPT
{
    // The unsigned compare also covers -1 (= failed reservation)
    if ((uint32) element >= (uint32) buf->capacity) {
        return NULL;
    }

    byte* const offset = buf->memory + element * buf->chunk_size;
    ASSERT_TRUE(offset);

    DEBUG_MEMORY_READ((uintptr_t) offset, buf->chunk_size);

    return offset;
}

CONSTEXPR FORCE_INLINE
bool chunk_is_free_internal(const size_t* const state, int32 element) NO_EXCEPT
{
    const uint32 free_index = element >> div_pow2(sizeof(size_t) * 8);
    const uint32 bit_index = MODULO_2(element, (sizeof(size_t) * 8));

    return !IS_BIT_SET_R2L(state[free_index], bit_index);
}

FORCE_INLINE
bool chunk_is_free(const ChunkMemory* const buf, int32 element) NO_EXCEPT
{
    return chunk_is_free_internal(buf->free, element);
}

// This is effectively the same as reserve with elements = 1 which allows for some performance improvements
// state_count = number of maximum elements in the state array.
HOT_CODE FORCE_FLATTEN
int32 chunk_reserve_one(size_t* state, uint32 state_count, int32 start_index = 0) NO_EXCEPT
{
    const uint32 bits_per_word = sizeof(size_t) * 8;

    if ((uint32) start_index >= state_count) UNLIKELY {
        start_index = 0;
    }

    const uint32 start_free_index = (uint32) start_index >> div_pow2(sizeof(size_t) * 8);
    const uint32 start_bit_index = MODULO_2(start_index, bits_per_word);

    uint32 free_index = start_free_index;
    uint32 bit_index = start_bit_index;

    // Check standard simple solution
    if (!IS_BIT_SET_R2L(state[free_index], bit_index)) {
        state[free_index] |= (OMS_UINT_ONE << bit_index);

        return start_index;
    }

    const size_t low_mask = (start_bit_index + 1 >= bits_per_word)
        ? OMS_UINT_MAX
        : ((OMS_UINT_ONE << (start_bit_index + 1)) - 1);

    size_t masked_word = state[free_index] | low_mask;
    if (masked_word != OMS_UINT_MAX) {
        bit_index = compiler_find_first_bit_r2l(~masked_word);

        const uint32 id = free_index * bits_per_word + bit_index;
        if (id < state_count) {
            state[free_index] |= (OMS_UINT_ONE << bit_index);

            return id;
        }
    }

    ++free_index;
    if (free_index * bits_per_word >= state_count) {
        free_index = 0;
    }

    for (uint32 i = bits_per_word; i < state_count; i += bits_per_word) {
        if (free_index == start_free_index) {
            break;
        }

        if (state[free_index] != OMS_UINT_MAX) {
            bit_index = compiler_find_first_bit_r2l(~state[free_index]);

            const uint32 id = free_index * bits_per_word + bit_index;
            if (id >= state_count) UNLIKELY {
                free_index = 0;

                continue;
            }

            state[free_index] |= (OMS_UINT_ONE << bit_index);

            return id;
        }

        ++free_index;
        if (free_index * bits_per_word >= state_count) {
            free_index = 0;
        }
    }

    masked_word = state[start_free_index] | ~low_mask;
    if (masked_word != OMS_UINT_MAX) {
        bit_index = compiler_find_first_bit_r2l(~masked_word);

        const uint32 id = start_free_index * bits_per_word + bit_index;
        state[start_free_index] |= (OMS_UINT_ONE << bit_index);

        return id;
    }

    return -1;
}

FORCE_INLINE
int32 chunk_reserve_one(ChunkMemory* const buf) NO_EXCEPT
{
    const int32 element = chunk_reserve_one(buf->free, buf->capacity, buf->last_pos + 1);
    if (element >= 0) {
        buf->last_pos = element;
    }

    return element;
}

// Mask with bit_count bits set, starting at bit_offset (bit_count >= 1 and both must fit into one word)
// Shifting OMS_UINT_ONE by bit_count instead would be undefined for a completely used word
CONSTEXPR FORCE_INLINE
size_t chunk_range_mask(int32 bit_offset, int32 bit_count) NO_EXCEPT
{
    return (OMS_UINT_MAX >> ((int32) (sizeof(size_t) * 8) - bit_count)) << bit_offset;
}

FORCE_INLINE
size_t chunk_state_load(const size_t* const state) NO_EXCEPT
{
    return *state;
}

FORCE_INLINE
size_t chunk_state_load(const atomic<size_t>* const state) NO_EXCEPT
{
    return state->load(memory_order_relaxed);
}

/**
 * Finds the first range of consecutive free elements in [begin, end)
 *
 * The bits are skipped in groups (all used or all free bits up to the next change) instead of one by one
 *
 * @param const W*  state       Free array (size_t or atomic<size_t>)
 * @param int32     begin       First element that may be part of the range
 * @param int32     end         End of the search area (exclusive)
 * @param int32     elements    Number of consecutive elements
 *
 * @return int32 First element of the range or -1
 */
template <typename W>
inline HOT_CODE
int32 chunk_find_free_range(const W* const state, int32 begin, int32 end, int32 elements) NO_EXCEPT
{
    CONSTEXPR int32 bits_per_word = (int32) (sizeof(size_t) * 8);

    // All elements in [range_start, pos) are free
    int32 range_start = begin;
    int32 pos = begin;

    while (range_start + elements <= end) {
        const int32 bit_index = MODULO_2(pos, bits_per_word);
        const size_t used = chunk_state_load(&state[pos >> div_pow2(sizeof(size_t) * 8)]) >> bit_index;

        if (!used) {
            pos += bits_per_word - bit_index;
            if (pos - range_start >= elements) {
                return range_start;
            }

            continue;
        }

        const int32 free_bits = (int32) compiler_find_first_bit_r2l(used);
        pos += free_bits;
        if (pos - range_start >= elements) {
            return range_start;
        }

        // Skip the used elements, the bits shifted in from the left end the group at the next word
        const size_t unused = ~(used >> free_bits);
        pos += unused ? (int32) compiler_find_first_bit_r2l(unused) : bits_per_word;
        range_start = pos;
    }

    return -1;
}

// Prefers a range at or after start and only then wraps around to the beginning
template <typename W>
inline HOT_CODE
int32 chunk_find_free_range_wrapped(const W* const state, int32 capacity, int32 start, int32 elements) NO_EXCEPT
{
    const int32 element = chunk_find_free_range(state, start, capacity, elements);
    if (element >= 0 || start == 0) {
        return element;
    }

    return chunk_find_free_range(state, 0, oms_min(capacity, start + elements - 1), elements);
}

HOT_CODE FORCE_FLATTEN
int32 chunk_reserve_internal(size_t* const state, int32 capacity, int32 last_pos, int32 elements = 1) NO_EXCEPT
{
    ASSERT_TRUE(elements > 0);

    // There is some fundamental problem if this happens
    ASSERT_TRUE(elements <= capacity);

    const int32 start = last_pos + 1 >= capacity ? 0 : last_pos + 1;
    const int32 free_element = chunk_find_free_range_wrapped(state, capacity, start, elements);

    if (free_element < 0) UNLIKELY {
        LOG_3("No free chunk memory index found");

        // This shouldn't happen in an ideal world and we should adjust our code
        ASSERT_TRUE(false);

        return -1;
    }

    // Mark as used
    int32 free_index = free_element >> div_pow2(sizeof(size_t) * 8);
    int32 bit_index = MODULO_2(free_element, (int32) (sizeof(size_t) * 8));
    int32 remaining = elements;

    while (remaining > 0) {
        const int32 bits_in_current_block = oms_min((int32) (sizeof(size_t) * 8) - bit_index, remaining);
        state[free_index] |= chunk_range_mask(bit_index, bits_in_current_block);

        remaining -= bits_in_current_block;
        ++free_index;
        bit_index = 0;
    }

    return free_element;
}

// use chunk_reserve_one if possible
HOT_CODE FORCE_FLATTEN
int32 chunk_reserve(ChunkMemory* const buf, int32 elements = 1) NO_EXCEPT
{
    const int32 found = chunk_reserve_internal(buf->free, buf->capacity, buf->last_pos, elements);
    if (found < 0) UNLIKELY {
        return -1;
    }

    buf->last_pos = found + (elements - 1);

    DEBUG_MEMORY_WRITE((uintptr_t) (buf->memory + found * buf->chunk_size), elements * buf->chunk_size);

    return found;
}

// The searches start behind last_pos. By moving it in front of a released element
// the released memory is used again before we continue with untouched memory
FORCE_INLINE
void chunk_last_pos_release(int32* const last_pos, int32 element) NO_EXCEPT
{
    if (element <= *last_pos) {
        *last_pos = element - 1;
    }
}

FORCE_INLINE
void chunk_free_element(size_t* const state, size_t free_index, int32 bit_index) NO_EXCEPT
{
    state[free_index] &= ~(OMS_UINT_ONE << bit_index);
}

FORCE_INLINE
void chunk_free_element(ChunkMemory* const buf, size_t free_index, int32 bit_index) NO_EXCEPT
{
    buf->free[free_index] &= ~(OMS_UINT_ONE << bit_index);
    chunk_last_pos_release(&buf->last_pos, (int32) (free_index * (sizeof(size_t) * 8)) + bit_index);

    DEBUG_MEMORY_DELETE(
        (uintptr_t) (buf->memory + (free_index * (sizeof(size_t) * 8) + bit_index) * buf->chunk_size),
        buf->chunk_size
    );
}

FORCE_INLINE
void chunk_free_element(ChunkMemory* const buf, int32 element) NO_EXCEPT
{
    const size_t free_index = element >> div_pow2(sizeof(size_t) * 8);
    const uint32 bit_index = MODULO_2(element, (sizeof(size_t) * 8));
    buf->free[free_index] &= ~(OMS_UINT_ONE << bit_index);
    chunk_last_pos_release(&buf->last_pos, element);

    DEBUG_MEMORY_DELETE(
        (uintptr_t) (buf->memory + (free_index * (sizeof(size_t) * 8) + bit_index) * buf->chunk_size),
        buf->chunk_size
    );
}

HOT_CODE
void chunk_clear_bit_range_internal(size_t* const state, int32 element, int32 element_count = 1) NO_EXCEPT
{
    size_t free_index = element >> div_pow2(sizeof(size_t) * 8);
    int32 bit_index = MODULO_2(element, (int32) (sizeof(size_t) * 8));

    if (element_count == 1) {
        chunk_free_element(state, free_index, bit_index);
        return;
    }

    while (element_count > 0) {
        // Calculate the number of bits we can clear in the current 64-bit block
        const int32 bits_in_current_block = oms_min((int32) (sizeof(size_t) * 8) - bit_index, element_count);
        state[free_index] &= ~chunk_range_mask(bit_index, bits_in_current_block);

        // Update the counters and indices
        element_count -= bits_in_current_block;
        ++free_index;
        bit_index = 0;
    }
}

HOT_CODE
void chunk_free_elements(ChunkMemory* const buf, int32 element, int32 element_count = 1) NO_EXCEPT
{
    chunk_clear_bit_range_internal(buf->free, element, element_count);
    chunk_last_pos_release(&buf->last_pos, element);
    DEBUG_MEMORY_DELETE((uintptr_t) (buf->memory + element * buf->chunk_size), buf->chunk_size * element_count);
}

HOT_CODE
void chunk_free_elements(ChunkMemory* const buf, byte* data, int32 element_count = 1) NO_EXCEPT
{
    const int32 element = chunk_id_from_memory(buf->memory, data, buf->chunk_size);
    chunk_clear_bit_range_internal(buf->free, element, element_count);
    chunk_last_pos_release(&buf->last_pos, element);
    DEBUG_MEMORY_DELETE((uintptr_t) (buf->memory + element * buf->chunk_size), buf->chunk_size * element_count);
}

inline
int64 chunk_dump(const ChunkMemory* const buf, byte* data) NO_EXCEPT
{
    LOG_1("[INFO] Dump ChunkMemory");
    const byte* const start = data;

    data = write_le(data, buf->capacity);
    data = write_le(data, buf->size);
    data = write_le(data, buf->chunk_size);
    data = write_le(data, buf->last_pos);
    data = write_le(data, buf->alignment);

    const uint32 free_offset = (uint32) ((uintptr_t) buf->free - (uintptr_t) buf->memory);
    data = write_le(data, free_offset);

    // All memory is handled in the buffer -> simply copy the buffer
    // This also includes the free array
    memcpy(data, buf->memory, buf->size);

    #if !OMS_LITTLE_ENDIAN
        size_t* free_data = (size_t *) (data + free_offset);
        for (uint32 i = 0; i < ceil_div_pow2<(int32) (sizeof(size_t) * 8)>(buf->capacity); ++i) {
            *free_data = SWAP_ENDIAN_LITTLE(*free_data);
            ++free_data;
        }
    #endif

    data += buf->size;

    LOG_1("[INFO] Dumped ChunkMemory: %n B", buf->size);

    return data - start;
}

inline HOT_CODE
byte* chunk_memory_get(ChunkMemory* const buf, int32 elements) NO_EXCEPT
{
    const int32 element = chunk_reserve(buf, elements);
    return chunk_element_get(buf, element);
}

inline HOT_CODE
byte* memory_get(ChunkMemory* const buf, size_t size) NO_EXCEPT
{
    return chunk_memory_get(buf, (uint32) ((size + buf->chunk_size - 1) / buf->chunk_size));
}

inline HOT_CODE
byte* memory_get_temp(ChunkMemory* const buf, size_t size) NO_EXCEPT
{
    const uint32 element_count = (uint32) ((size + buf->chunk_size - 1) / buf->chunk_size);
    byte* data = chunk_memory_get(buf, element_count);
    if (!data) {
        return NULL;
    }

    chunk_free_elements(buf, data, element_count);

    STATS_MAX_PERSISTENT_DEBUG(DEBUG_COUNTER_BUFFER_MAX_REQUEST, element_count * buf->chunk_size);

    return data;
}

/**
 * This allows us to use the chunk memory similar to a stack which automatically cleans itself up after leaving scope
 */
struct ChunkStackMemory {
    ChunkMemory* buffer;
    int32 element;
    uint32 count;

    HOT_CODE inline
    explicit ChunkStackMemory(
        ChunkMemory* buf,
        byte** mem,
        size_t size
    ) NO_EXCEPT
    {
        this->count = (uint32) ((size + buf->chunk_size - 1) / buf->chunk_size);
        this->element = chunk_reserve(buf, this->count);
        this->buffer = buf;

        *mem = chunk_element_get(buf, this->element);
    }

    HOT_CODE inline
    ~ChunkStackMemory() NO_EXCEPT
    {
        if (this->element < 0) {
            return;
        }

        if (this->count == 1) {
            chunk_free_element(this->buffer, this->element);
        } else {
            chunk_free_elements(this->buffer, this->element, this->count);
        }
    }
};
#define CHUNK_STACK_MEMORY(buf, mem, size) ChunkStackMemory __chunk_stack_##__func__##_##__LINE__((buf), (mem), (size))

inline HOT_CODE
byte* chunk_memory_get_one(ChunkMemory* const buf) NO_EXCEPT
{
    const int32 element = chunk_reserve_one(buf);
    return chunk_element_get(buf, element);
}

inline
int64 chunk_load(ChunkMemory* const buf, const byte* data, size_t data_size = 0) NO_EXCEPT
{
    LOG_1("[INFO] Loading ChunkMemory");

    const byte* const start = data;

    MAYBE_UNUSED const size_t initial_size = buf->size;
    // Asset if we even have enough space
    ASSERT_TRUE(data_size ? initial_size >= data_size : true);
    PSEUDO_USE(data_size);
    PSEUDO_USE(initial_size);

    data = read_le(data, &buf->capacity);
    data = read_le(data, &buf->size);
    data = read_le(data, &buf->chunk_size);
    data = read_le(data, &buf->last_pos);
    data = read_le(data, &buf->alignment);

    uint32 free_offset;
    data = read_le(data, &free_offset);

    memcpy(buf->memory, data, buf->size);
    data += buf->size;

    buf->free = (size_t *) (buf->memory + free_offset);

    #if !OMS_LITTLE_ENDIAN
        size_t* free_data = buf->free;
        for (uint32 i = 0; i < ceil_div_pow2<(int32) (sizeof(size_t) * 8)>(buf->capacity); ++i) {
            *free_data = SWAP_ENDIAN_LITTLE(*free_data);
            ++free_data;
        }
    #endif

    LOG_1("[INFO] Loaded ChunkMemory: %n B", buf->size);

    return data - start;
}

#define chunk_iterate_start(buf, chunk_id) bit_iterate_start((buf)->free, (buf)->capacity, chunk_id)

// Skip this element (uses continue, like you would use in a normal loop)
#define chunk_iterate_continue bit_iterate_continue

// This is the fix to the skip from chunk_iterate_small_skip.
// Use only when actually needed.
// If the skip is guaranteed by the algorithm to be <=elements use chunk_iterate_small_skip
#define chunk_iterate_continue_n(n) bit_iterate_continue_n(n)

// Ends the for loop from chunk_iterate_start
#define chunk_iterate_end bit_iterate_end

#endif