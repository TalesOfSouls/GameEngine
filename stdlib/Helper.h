/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_STDLIB_HELPER_H
#define COMS_STDLIB_HELPER_H

#include "Defines.h"
#include "Types.h"
#include "math_internal.h"
#include "../compiler/CompilerUtils.h"

// Counts the elements in an array IFF its size is defined at compile time
#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

// Gets the size of a struct member
#define MEMBER_SIZEOF(type, member) (sizeof(((type *)0)->member))
#define MEMBER_ARRAY_COUNT(type, member) ARRAY_COUNT(((type *)0)->member)

// Older c++ version don't allow member variable assignment using ".name = value" style
// Why use it at all? Well because it helps spotting bugs if the order changes in a struct
#if CPP_VERSION >= 17
    #define SMN(name) .name =
#else
    #define SMN(name)
#endif

#if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
    // MAYBE_UNUSED: the variables are mostly only read by ASSERT_TRUE() which only exists in DEBUG
    #define DEBUG_VAR_DEF(type, name) MAYBE_UNUSED type name
    #define DEBUG_VAR_ASSIGN(name) name =
    #define DEBUG_VAR_DEF_ASSIGN(type, name) MAYBE_UNUSED type name =
    #define DEBUG_VAR_INIT(type, name, value) MAYBE_UNUSED type name = (value)
#else
    #define DEBUG_VAR_DEF(type, name)
    #define DEBUG_VAR_ASSIGN(name)
    #define DEBUG_VAR_DEF_ASSIGN(type, name)
    #define DEBUG_VAR_INIT(type, name, value)
#endif

#define MEMORY_OFFSET(high, low) (size_t) ((uintptr_t) (high) - (uintptr_t) (low))

// (void *): raw zeroing also for types gcc considers non-trivial (e.g. atomics), -Wclass-memaccess
#define ZERO_PTR(ptr) memset((void *) (ptr), 0, sizeof(*(ptr)))
#define ZERO_STRUCT(str) memset((void *) &(str), 0, sizeof(str))

template <typename T, size_t N>
CONSTEXPR int32_t array_count_helper(const T (&)[N]) {
    return static_cast<int32_t>(N);
}

#define ARRAY_COUNT_MEMBER(type, member) array_count_helper(((type*)0)->member)

#define OMS_ABS_I8(x) (((int8_t)(x) ^ ((int8_t)(x) >> 7)) - ((int8_t)(x) >> 7))
#define OMS_ABS_I16(x) (((int16_t)(x) ^ ((int16_t)(x) >> 15)) - ((int16_t)(x) >> 15))
#define OMS_ABS_I32(x) (((int32_t)(x) ^ ((int32_t)(x) >> 31)) - ((int32_t)(x) >> 31))
#define OMS_ABS_I64(x) (((int64_t)(x) ^ ((int64_t)(x) >> 63)) - ((int64_t)(x) >> 63))

// Math operations
// Only useful if n is a variable BUT you as programmer know the form of the value
#define OMS_POW2_I64(n) (1ULL << (n))
#define OMS_POW2_I32(n) (1U << (n))
#define OMS_DIV2_I64(n) ((n) >> 1ULL)
#define OMS_DIV2_I32(n) ((n) >> 1U)
#define OMS_MUL2_I64(n) ((n) << 1ULL)
#define OMS_MUL2_I32(n) ((n) << 1U)
#define OMS_IS_POW2(n) ((n & (n - 1)) == 0)

// Zero and comparison
#define OMS_IS_ZERO_F32(x) (__internal_abs((f32) (x)) < OMS_EPSILON_F32)
#define OMS_IS_ZERO_F64(x) (__internal_abs((f64) (x)) < OMS_EPSILON_F64)
#define OMS_FEQUAL_F32(a, b) (__internal_abs((f32) ((a) - (b))) < OMS_EPSILON_F32)
#define OMS_FEQUAL_F64(a, b) (__internal_abs((f64) ((a) - (b))) < OMS_EPSILON_F64)

// Bitwise utilities
#define OMS_SIGN_32(x) (1 | ((x) >> 31 << 1))
#define OMS_SIGN_64(x) (1LL | ((x) >> 63 << 1))

// The mask is calculated in the common type of x and align ((x) - (x) + ...).
// Otherwise ALIGN_UP((uintptr_t) ptr, (uint32) alignment) creates a 32 bit mask that clears the upper 32 bits of the pointer
#define ALIGN_UP(x, align) (((x) + ((align) - 1)) & ~(((x) - (x)) + ((align) - 1)))
#define ALIGN_DOWN(x, align) ((x) & ~(((x) - (x)) + ((align) - 1)))

#define OMS_IS_ALIGNED(x, align) (((x) & ((align) - 1)) == 0)

// Uses value for bit instead of position
#define OMS_FLAG_SET(flags, bit) ((flags) | (bit))
#define OMS_FLAG_CLEAR(flags, bit) ((flags) & ~(bit))
#define OMS_FLAG_REMOVE(flags, bit) OMS_FLAG_CLEAR(flags, bit)
#define OMS_FLAG_DELETE(flags, bit) OMS_FLAG_CLEAR(flags, bit)
#define OMS_FLAG_TOGGLE(flags, bit) ((flags) ^ (bit))
#define OMS_FLAG_FLIP(flags, bit) OMS_FLAG_TOGGLE(flags, bit)
#define OMS_FLAG_CHECK(flags, bit) ((flags) & (bit))
#define OMS_FLAG_IS_SET(flags, bit) OMS_FLAG_CHECK(flags, bit)

#define OMS_BIT_WORD_INDEX(pos) ((pos) / (8 * sizeof(size_t)))
#define OMS_BIT_INDEX(pos) ((pos) & ((8 * sizeof(size_t)) - 1))

// Uses index/position to set
#define OMS_BIT_SET(flag, pos) ((flag) | (1 << (pos)))
#define OMS_BIT_IS_SET(flag, pos) ((flag) & (1 << (pos)))

// Works on arrays of where the element size is sizeof(size_t) = usually 8 bytes
// These mutate the array word, they do not return the new value
#define OMS_BITARRAY_SET(flags, pos) ((flags)[OMS_BIT_WORD_INDEX(pos)] |= ((size_t)1 << OMS_BIT_INDEX(pos)))
#define OMS_BITARRAY_CLEAR(flags, pos) ((flags)[OMS_BIT_WORD_INDEX(pos)] &= ~((size_t)1 << OMS_BIT_INDEX(pos)))
#define OMS_BITARRAY_REMOVE(flags, pos) OMS_BITARRAY_CLEAR(flags, pos)
#define OMS_BITARRAY_DELETE(flags, pos) OMS_BITARRAY_CLEAR(flags, pos)
#define OMS_BITARRAY_TOGGLE(flags, pos) ((flags)[OMS_BIT_WORD_INDEX(pos)] ^= ((size_t)1 << OMS_BIT_INDEX(pos)))
#define OMS_BITARRAY_FLIP(flags, pos) OMS_BITARRAY_TOGGLE(flags, pos)
#define OMS_BITARRAY_CHECK(flags, pos) (((flags)[OMS_BIT_WORD_INDEX(pos)] >> OMS_BIT_INDEX(pos)) & (size_t)1)
#define OMS_BITARRAY_SET_TO(flags, pos, value) {                                                              \
        if (value)                                                    \
            (flags)[OMS_BIT_WORD_INDEX(pos)] |=                        \
                ((size_t)1 << OMS_BIT_INDEX(pos));                     \
        else                                                          \
            (flags)[OMS_BIT_WORD_INDEX(pos)] &=                        \
                ~((size_t)1 << OMS_BIT_INDEX(pos));                    \
    }

// Usually these specific implementation R2L or L2R are only used if you are handling a specific format
// e.g. file format or algorithm (e.g. Huffman encoding)
// If you are only doing bit manipulation of your own format or data that only exists during runtime
// feel free to use the OMS_BIT and OMS_FLAG versions defined in Types.h

// Left to right (big endian)
// "bits" refers to the bits of the data type (e.g. 8, 16, 32, 64)
#define IS_BIT_SET_L2R(num, pos, bits) ((bool) ((num) & (OMS_UINT_ONE << ((bits - 1) - (pos)))))
#define BIT_SET_L2R(num, pos, bits) ((num) | (OMS_UINT_ONE << ((bits - 1) - (pos))))

#define IS_BIT_SET_64_L2R(num, pos, bits) ((bool) ((num) & (1ULL << ((bits - 1) - (pos)))))
#define BIT_SET_64_L2R(num, pos, bits) ((num) | (1ULL << ((bits - 1) - (pos))))
#define BIT_UNSET_64_L2R(num, pos, bits) ((num) & ~(1ULL << ((bits - 1) - (pos))))
#define BIT_FLIP_64_L2R(num, pos, bits) ((num) ^ (1ULL << ((bits - 1) - (pos))))
#define BIT_SET_TO_64_L2R(num, pos, x, bits) (((num) & ~(1ULL << ((bits) - 1 - (pos)))) | (((uint64_t)(x) & 1ULL) << ((bits) - 1 - (pos))))

#define IS_BIT_SET_32_L2R(num, pos, bits) ((bool) ((num) & (1 << ((bits - 1) - (pos)))))
#define BIT_SET_32_L2R(num, pos, bits) ((num) | (1U << ((bits - 1) - (pos))))
#define BIT_UNSET_L2R(num, pos, bits) ((num) & ~(1U << ((bits - 1) - (pos))))
#define BIT_FLIP_L2R(num, pos, bits) ((num) ^ (1U << ((bits - 1) - (pos))))
#define BIT_SET_TO_L2R(num, pos, x, bits) (((num) & ~(1U << ((bits) - 1 - (pos)))) | (((uint32_t)(x) & 1U) << ((bits) - 1 - (pos))))

#define BITS_GET_8_L2R(num, pos, to_read) (((num) >> (8 - (pos) - (to_read))) & ((1U << (to_read)) - 1))
#define BITS_GET_16_L2R(num, pos, to_read) (((num) >> (16 - (pos) - (to_read))) & ((1U << (to_read)) - 1))
#define BITS_GET_32_L2R(num, pos, to_read) (((num) >> (32 - (pos) - (to_read))) & ((1U << (to_read)) - 1))
#define BITS_GET_64_L2R(num, pos, to_read) (((num) >> (64ULL - (pos) - (to_read))) & ((1ULL << (to_read)) - 1))

// Merges an array of bytes as an int value (16bit, 32bit, 64bit)
// The implementation is endian aware
#if OMS_LITTLE_ENDIAN
    #define BYTES_MERGE_2_L2R(arr) (((arr)[0] << 8) | (arr)[1])
    #define BYTES_MERGE_4_L2R(arr) (((arr)[0] << 24) | ((arr)[1] << 16) | ((arr)[2] << 8) | (arr)[3])
    #define BYTES_MERGE_8_L2R(arr) (((uint64_t)(arr)[0] << 56) | ((uint64_t)(arr)[1] << 48) | ((uint64_t)(arr)[2] << 40) | ((uint64_t)(arr)[3] << 32) | ((uint64_t)(arr)[4] << 24) | ((uint64_t)(arr)[5] << 16) | ((uint64_t)(arr)[6] << 8)  | ((uint64_t)(arr)[7]))
#else
    #define BYTES_MERGE_2_L2R(arr) compiler_load_unaligned<uint16_t>(arr)
    #define BYTES_MERGE_4_L2R(arr) compiler_load_unaligned<uint32_t>(arr)
    #define BYTES_MERGE_8_L2R(arr) compiler_load_unaligned<uint64_t>(arr)
#endif

// The R2L version is basically the same as: OMS_FLAG_ and OMS_BIT_ defined in Types
// Right to left (little endian)
#define IS_BIT_SET_R2L(num, pos) ((bool) ((num) & (OMS_UINT_ONE << (pos))))
#define BIT_SET_R2L(num, pos) ((num) | (OMS_UINT_ONE << (pos)))

#define IS_BIT_SET_64_R2L(num, pos) ((bool) ((num) & (1ULL << (pos))))
#define BIT_SET_64_R2L(num, pos) ((num) | (1ULL << (pos)))
#define BIT_UNSET_64_R2L(num, pos) ((num) & ~(1ULL << (pos)))
#define BIT_FLIP_64_R2L(num, pos) ((num) ^ (1ULL << (pos)))
#define BIT_SET_TO_64_R2L(num, pos, x) (((num) & ~(1ULL << (pos))) | ((uint64_t)(x) << (pos)))

#define IS_BIT_SET_32_R2L(num, pos) ((bool) ((num) & (1 << (pos))))
#define BIT_SET_32_R2L(num, pos) ((num) | (1U << (pos)))
#define BIT_UNSET_R2L(num, pos) ((num) & ~(1U << (pos)))
#define BIT_FLIP_R2L(num, pos) ((num) ^ (1U << (pos)))
#define BIT_SET_TO_R2L(num, pos, x) (((num) & ~(1U << (pos))) | ((uint32_t)(x) << (pos)))

#define BITS_GET_8_R2L(num, pos, to_read) (((num) >> (pos)) & ((1U << (to_read)) - 1))
#define BITS_GET_16_R2L(num, pos, to_read) (((num) >> (pos)) & ((1U << (to_read)) - 1))
#define BITS_GET_32_R2L(num, pos, to_read) (((num) >> (pos)) & ((1U << (to_read)) - 1))
#define BITS_GET_64_R2L(num, pos, to_read) (((num) >> (pos)) & ((1ULL << (to_read)) - 1))

// Merges an array of bytes as an int value (16bit, 32bit, 64bit)
// The implementation is endian aware
#if OMS_LITTLE_ENDIAN
    #define BYTES_MERGE_2_R2L(arr) compiler_load_unaligned<uint16_t>(arr)
    #define BYTES_MERGE_4_R2L(arr) compiler_load_unaligned<uint32_t>(arr)
    #define BYTES_MERGE_8_R2L(arr) compiler_load_unaligned<uint64_t>(arr)
#else
    #define BYTES_MERGE_2_R2L(arr) (((arr)[1] << 8) | (arr)[0])
    #define BYTES_MERGE_4_R2L(arr) (((arr)[3] << 24) | ((arr)[2] << 16) | ((arr)[1] << 8) | (arr)[0])
    #define BYTES_MERGE_8_R2L(arr) (((uint64_t)(arr)[7] << 56) | ((uint64_t)(arr)[6] << 48) | ((uint64_t)(arr)[5] << 40) | ((uint64_t)(arr)[4] << 32) | ((uint64_t)(arr)[3] << 24) | ((uint64_t)(arr)[2] << 16) | ((uint64_t)(arr)[1] << 8)  | ((uint64_t)(arr)[0]))
#endif

#define OMS_HAS_ALPHA(color) (color & 0xFF)

// This is the same as using % but for sufficiently large wrapping this is faster
// WARNING: if wrap is a power of 2 don't use this but use the & operator
//          I recommend to use this macro if wrap >= 1,000
#define OMS_WRAPPED_INCREMENT(value, end) ++value; if (value >= (end)) UNLIKELY value = 0
#define OMS_WRAPPED_DECREMENT(value, end) --value; if (value < 0) UNLIKELY value = (end) - 1

#define OMS_WRAPPED_INC_SE(value, start, end) ++value; if (value >= (end)) UNLIKELY value = (start)
#define OMS_WRAPPED_DEC_SE(value, start, end) --value; if (value < (start)) UNLIKELY value = (end) - 1

#define OMS_SWAP(type, a, b) type _oms_tmp = (a); (a) = (b); (b) = _oms_tmp

#define MEMSET_ZERO_32(ptr) (*(uint32 *)(ptr) = 0U)
#define MEMSET_ZERO_64(ptr) (*(uint64 *)(ptr) = 0ULL)
#define MEMSET_ZERO(ptr) (*(size_t *)(ptr) = 0)

// In theory we can use this in places where a string literal is available
// and a function requires a string and it's length
// This is only a performance improvement in debug builds (MSVC) over simple_string_literal
#define C_STR_LEN(str) str, (int32) sizeof(str) - 1

// Rounds to next pow2 value
inline CONSTEXPR
int32 round_to_pow2(int32 v) {
    --v;
    v |= v >> 1;
    v |= v >> 2;
    v |= v >> 4;
    v |= v >> 8;
    v |= v >> 16;

    return v + 1;
}

// Casting between e.g. f32 and int32 without changing bits
template<typename To, typename From>
static inline To bitcast(From src)
{
    IF_CONSTEXPR(sizeof(To) == sizeof(From)) {
        union {
            From src;
            To dst;
        } u;

        u.src = src;
        return u.dst;
    } else {
        To dst = {};
        memcpy(&dst, &src, sizeof(From) > sizeof(To) ? sizeof(To) : sizeof(From));

        return dst;
    }
}
#define BITCAST(x, new_type) bitcast<new_type>(x)

// Modulo function when b is a power of 2
#define MODULO_2(a, b) ((a) & ((b) - 1))

// Simple iterator implementation
#define iterator_start(start, end, obj) {   \
    int _i = start;                      \
    while (_i++ < end) {

#define iterator_end \
        ++obj;       \
    }}

// _bf_index points to the word in front of the next word to load and _bf_mask removes the bits
// of that word that we don't want to visit (anymore).
// INTERNAL: Not intended for use by any programmer
#define bit_iterate_position_internal(_bit_start)                                                       \
    _bf_index = (uint32) (_bit_start) / (uint32) (sizeof(size_t) * 8) - 1;                              \
    _bf_mask = OMS_UINT_MAX << ((uint32) (_bit_start) & (uint32) (sizeof(size_t) * 8 - 1));             \
    _bf_word = 0

/**
 * Iterates all set bits, _bit_id is the index of the current bit
 *
 * WARNING: Every word is only loaded once. Bits that are set/cleared in the current word during the iteration
 *          are not noticed (the current bit itself can be changed). Use thrd_bit_iterate_start if other
 *          threads change the bits.
 */
#define bit_iterate_start(_bit_field, _capacity, _bit_id) {                                             \
    uint32 _bf_index;                                                                                   \
    size_t _bf_mask;                                                                                    \
    size_t _bf_word;                                                                                    \
    bit_iterate_position_internal(_bit_id);                                                             \
                                                                                                        \
    for (;;) {                                                                                          \
        while (!_bf_word && ++_bf_index * (uint32) (sizeof(size_t) * 8) < (uint32) (_capacity)) {       \
            _bf_word = _bit_field[_bf_index] & _bf_mask;                                                \
            _bf_mask = OMS_UINT_MAX;                                                                    \
        }                                                                                               \
                                                                                                        \
        if (!_bf_word) {                                                                                \
            break;                                                                                      \
        }                                                                                               \
                                                                                                        \
        const uint32 _bf_id = _bf_index * (uint32) (sizeof(size_t) * 8)                                 \
            + (uint32) compiler_find_first_bit_r2l(_bf_word);                                           \
        if (_bf_id >= (uint32) (_capacity)) {                                                           \
            break;                                                                                      \
        }                                                                                               \
                                                                                                        \
        _bit_id = _bf_id;                                                                               \
                                                                                                        \
        /* Remove the current bit */                                                                    \
        _bf_word &= _bf_word - 1;

// The completeness field specifies if the element is even completely written (important for lockless threaded content)
// Other threads can change the bits at any time -> the word is loaded again for every element
#define thrd_bit_iterate_start(_bit_field, _completeness_field, _capacity, _bit_id) {                   \
    uint32 _bf_index;                                                                                   \
    size_t _bf_mask;                                                                                    \
    size_t _bf_word;                                                                                    \
    bit_iterate_position_internal(_bit_id);                                                             \
                                                                                                        \
    for (;;) {                                                                                          \
        while (!_bf_word && ++_bf_index * (uint32) (sizeof(size_t) * 8) < (uint32) (_capacity)) {       \
            _bf_word = _bit_field[_bf_index].load(memory_order_relaxed)                                 \
                & _completeness_field[_bf_index].load(memory_order_acquire)                             \
                & _bf_mask;                                                                             \
            _bf_mask = OMS_UINT_MAX;                                                                    \
        }                                                                                               \
                                                                                                        \
        if (!_bf_word) {                                                                                \
            break;                                                                                      \
        }                                                                                               \
                                                                                                        \
        const uint32 _bf_id = _bf_index * (uint32) (sizeof(size_t) * 8)                                 \
            + (uint32) compiler_find_first_bit_r2l(_bf_word);                                           \
        if (_bf_id >= (uint32) (_capacity)) {                                                           \
            break;                                                                                      \
        }                                                                                               \
                                                                                                        \
        _bit_id = _bf_id;                                                                               \
        bit_iterate_position_internal(_bf_id + 1);

// Skip this element (a normal continue does the same)
#define bit_iterate_continue continue

// Continues with the first set bit at or after the current bit + n (n >= 1)
#define bit_iterate_continue_n(n) {                                                                     \
        bit_iterate_position_internal(_bf_id + (uint32) (n));                                           \
    } continue

// Ends the for loop from bit_iterate_start
#define bit_iterate_end }}

/*
#define SWAP_ENDIAN_16(val) ((((val) << 8) | ((val) >> 8)))
#define SWAP_ENDIAN_32(val) (((val) << 24) | (((val) & 0xFF00) << 8) | (((val) >> 8) & 0xFF00) | ((val) >> 24))
#define SWAP_ENDIAN_64(val) (((val) << 56) | (((val) & 0x000000000000FF00ULL) << 40) | (((val) & 0x0000000000FF0000ULL) << 24) | (((val) & 0x00000000FF000000ULL) << 8) | (((val) & 0x000000FF00000000ULL) >> 8) | (((val) & 0x0000FF0000000000ULL) >> 24) | (((val) & 0x00FF000000000000ULL) >> 40) | ((val) >> 56))
*/

// Automatically perform endian swap if necessary
// If we are on little endian (e.g. Win32) we swap big endian data but not little endian
#if OMS_LITTLE_ENDIAN
    #define SWAP_ENDIAN_LITTLE(val) (val)
    #define SWAP_ENDIAN_BIG(val) endian_swap(val)

    #define SWAP_ENDIAN_LITTLE_SELF(val) ((void) 0)
    #define SWAP_ENDIAN_BIG_SELF(val) val = endian_swap(val)
#else
    #define SWAP_ENDIAN_LITTLE(val) endian_swap(val)
    #define SWAP_ENDIAN_BIG(val) (val)

    #define SWAP_ENDIAN_LITTLE_SELF(val) val = endian_swap(val)
    #define SWAP_ENDIAN_BIG_SELF(val) ((void) 0)
#endif

FORCE_INLINE CONSTEXPR
bool is_little_endian() NO_EXCEPT
{
    uint32 num = 1;
    return ((int32) (*(char *) & num)) == 1;
}

// A single byte has no byte order (lets write_le()/read_le() handle every integer width)
FORCE_INLINE CONSTEXPR
uint8 endian_swap(uint8 val) NO_EXCEPT
{
    return val;
}

FORCE_INLINE CONSTEXPR
int8 endian_swap(int8 val) NO_EXCEPT
{
    return val;
}

FORCE_INLINE CONSTEXPR_DOGSHIT
uint16 endian_swap(uint16 val) NO_EXCEPT
{
    //return ((val << 8) | (val >> 8));
    return SWAP_ENDIAN_16(val);
}

FORCE_INLINE CONSTEXPR_DOGSHIT
int16 endian_swap(int16 val) NO_EXCEPT
{
    //return (int16) ((val << 8) | (val >> 8));
    return SWAP_ENDIAN_16(val);
}

FORCE_INLINE CONSTEXPR_DOGSHIT
uint32 endian_swap(uint32 val) NO_EXCEPT
{
    /*
    return ((val << 24)
        | ((val & 0xFF00) << 8)
        | ((val >> 8) & 0xFF00)
        | (val >> 24));
    */
   return SWAP_ENDIAN_32(val);
}

FORCE_INLINE CONSTEXPR_DOGSHIT
int32 endian_swap(int32 val) NO_EXCEPT
{
    /*
    return (int32) ((val << 24)
        | ((val & 0xFF00) << 8)
        | ((val >> 8) & 0xFF00)
        | (val >> 24));
    */
    return SWAP_ENDIAN_32(val);
}

FORCE_INLINE CONSTEXPR_DOGSHIT
uint64 endian_swap(uint64 val) NO_EXCEPT
{
    /*
    return ((val << 56)
        | ((val & 0x000000000000FF00ULL) << 40)
        | ((val & 0x0000000000FF0000ULL) << 24)
        | ((val & 0x00000000FF000000ULL) << 8)
        | ((val & 0x000000FF00000000ULL) >> 8)
        | ((val & 0x0000FF0000000000ULL) >> 24)
        | ((val & 0x00FF000000000000ULL) >> 40)
        | (val >> 56));
    */
    return SWAP_ENDIAN_64(val);
}

FORCE_INLINE CONSTEXPR_DOGSHIT
int64 endian_swap(int64 val) NO_EXCEPT
{
    /*
    return (int64) ((val << 56)
        | ((val & 0x000000000000FF00ULL) << 40)
        | ((val & 0x0000000000FF0000ULL) << 24)
        | ((val & 0x00000000FF000000ULL) << 8)
        | ((val & 0x000000FF00000000ULL) >> 8)
        | ((val & 0x0000FF0000000000ULL) >> 24)
        | ((val & 0x00FF000000000000ULL) >> 40)
        | (val >> 56));
    */
    return SWAP_ENDIAN_64(val);
}

FORCE_INLINE CONSTEXPR_DOGSHIT
f32 endian_swap(f32 val) NO_EXCEPT
{
    return (f32) BITCAST(endian_swap(BITCAST(val, uint32)), f32);
}

FORCE_INLINE CONSTEXPR_DOGSHIT
f64 endian_swap(f64 val) NO_EXCEPT
{
    return (f64) BITCAST(endian_swap(BITCAST(val, uint64)), f64);
}

/**
 * The following read and write functions are often used for writing data directly to/from a byte buffer.
 * Such a byte buffer is often directly stored in files that use binary formats
 * You might think that you could just do reads/writes like this *((int32 *) buffer) = int_value
 * However, that is undefined if the buffer at that position isn't correctly aligned and only memcpy handles that correctly
 * If we are sure that the buffer is aligned we could of course use the above mentioned method which should be faster
 */
template <typename T> struct le_repr { typedef T type; };
template <> struct le_repr<int16> { typedef uint16 type; };
template <> struct le_repr<int32> { typedef uint32 type; };
template <> struct le_repr<int64> { typedef uint64 type; };
template <> struct le_repr<f32> { typedef uint32 type; };
template <> struct le_repr<f64> { typedef uint64 type; };

template <typename T>
FORCE_INLINE
byte* write_le(byte* p, T v) NO_EXCEPT
{
    typename le_repr<T>::type bits;
    memcpy(&bits, &v, sizeof(bits));
    SWAP_ENDIAN_LITTLE_SELF(bits);
    memcpy(p, &bits, sizeof(bits));

    return p + sizeof(bits);
}

template <typename T>
FORCE_INLINE
const byte* read_le(const byte* __restrict p, T* __restrict out) NO_EXCEPT
{
    typename le_repr<T>::type v;
    memcpy(&v, p, sizeof(v));
    v = SWAP_ENDIAN_LITTLE(v);
    memcpy(out, &v, sizeof(v));

    return p + sizeof(v);
}

// Same as write_le/read_le but in native byte order (e.g. in memory hashing/comparison, data never leaves the machine)
template <typename T>
FORCE_INLINE
byte* write_data(byte* __restrict p, T v) NO_EXCEPT
{
    memcpy(p, &v, sizeof(v));

    return p + sizeof(v);
}

template <typename T>
FORCE_INLINE
const byte* read_data(const byte* __restrict p, T* __restrict out) NO_EXCEPT
{
    memcpy(out, p, sizeof(*out));

    return p + sizeof(*out);
}

// Used to hash strings used in macros (e.g. __FILE__)
CONSTEXPR
int macro_fnv1a_32(const char* str)
{
    uint32_t hash = 2166136261u;

    while (*str) {
        hash ^= (uint8_t) (*str++);
        hash *= 16777619u;
    }

    return (int) hash;
}

template <bool B, typename T = void>
struct enable_if { };

template <typename T>
struct enable_if<true, T> { using type = T; };

template <bool B, typename T = void>
using enable_if_t = typename enable_if<B, T>::type;

template <typename From, typename To>
struct is_convertible {
private:
    static char test(To);
    static int  test(...);
    static From make();
public:
    static constexpr bool value = sizeof(test(make())) == sizeof(char);
};

template <typename From, typename To>
constexpr bool is_convertible_v = is_convertible<From, To>::value;

// Used to check if two types are the same
template<typename T, typename U>
struct is_same
{
    enum { value = 0 };
};

template<typename T>
struct is_same<T, T>
{
    enum { value = 1 };
};

enum CharType : uint8 {
    CHAR_TYPE_CHAR,
    CHAR_TYPE_WCHAR,
    CHAR_TYPE_UTF32,
};

template <typename C> struct CharTypeOf;
template <> struct CharTypeOf<char> { static constexpr uint8 value = CHAR_TYPE_CHAR;  };
template <> struct CharTypeOf<char32_t> { static constexpr uint8 value = CHAR_TYPE_UTF32; };
template <> struct CharTypeOf<wchar_t> { static constexpr uint8 value = CHAR_TYPE_WCHAR; };

template <typename C>
inline constexpr CharType CharTypeOf_v = (CharType) CharTypeOf<C>::value;

// Size of one character in bytes
FORCE_INLINE CONSTEXPR
int32 char_type_size(CharType char_type) NO_EXCEPT
{
    switch (char_type) {
        case CHAR_TYPE_CHAR:
            return (int32) sizeof(char);
        case CHAR_TYPE_WCHAR:
            return (int32) sizeof(wchar_t);
        default:
            return (int32) sizeof(char32_t);
    }
}

/**
 * This is a micro optimization for debug builds.
 * MSVC doesn't optimize this with /Od while other compilers optimize it even with O0.
 */
CONSTEVAL
inline uint32 div_pow2(size_t value) NO_EXCEPT
{
    // First elements ordered by likelihood
    if (value == 8) return 3;
    if (value == 4) return 2;

    if (value == 2) return 1;
    if (value == 16) return 4;
    if (value == 32) return 5;
    if (value == 64) return 6;
    if (value == 128) return 7;
    if (value == 256) return 8;
    if (value == 512) return 9;
    if (value == 1024) return 10;
    if (value == 2048) return 11;
    if (value == 4096) return 12;
    if (value == 8192) return 13;
    if (value == 16384) return 14;
    if (value == 32768) return 15;
    if (value == 65536) return 16;
    if (value == 131072) return 17;
    if (value == 262144) return 18;
    if (value == 524288) return 19;
    if (value == 1048576) return 20;
    if (value == 2097152) return 21;
    if (value == 4194304) return 22;
    if (value == 8388608) return 23;
    if (value == 16777216) return 24;
    if (value == 33554432) return 25;
    if (value == 67108864) return 26;
    if (value == 134217728) return 27;
    if (value == 268435456) return 28;
    if (value == 536870912) return 29;
    if (value == 1073741824) return 30;

    ASSERT_TRUE(false);

    return 0;
}

// Even if value is a compile time known value C++ doesn't automatically use the reciprocal
// This only happens with fast math or reciprocal math enabled
// This function allows us to always use it if we want to use it even without these compiler arguments
#define DIV_RECIPROCAL_F32(value) (1.0f / (value))
#define DIV_RECIPROCAL_F64(value) (1.0 / (value))

#endif