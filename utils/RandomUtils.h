/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_UTILS_RANDOM_H
#define COMS_UTILS_RANDOM_H

#include <math.h>
#include "../stdlib/Stdlib.h"
#include "../utils/TimeUtils.h"

// inline: RandomUtils.h is included from several translation units,
// a non-inline definition here is a duplicate symbol in every multi-TU build
inline thread_local uint32 _rng_state_32;
inline thread_local uint64 _rng_state_64;

FORCE_INLINE
void rand_setup() NO_EXCEPT
{
    _rng_state_32 = (int32) time_index();
    _rng_state_64 = time_index();
}

// PERFORMANCE: Approx. 4x faster than rand()
inline
uint32 rand_fast(uint32* state) NO_EXCEPT
{
    static const uint32 z = 0x9E3779B9;
    uint32 x = *state;

    x ^= ((x << 13) | (x >> 19)) ^ ((x << 5) | (x >> 27));
    x *= z;
    x ^= x >> 16;
    x *= z;
    x ^= x >> 15;

    *state = x;

    return x;
}

inline
uint32 rand_fast_32() NO_EXCEPT
{
    static const uint32 z = 0x9E3779B9;
    uint32 x = _rng_state_32;

    x ^= ((x << 13) | (x >> 19)) ^ ((x << 5) | (x >> 27));
    x *= z;
    x ^= x >> 16;
    x *= z;
    x ^= x >> 15;

    _rng_state_32 = x;

    return x;
}

FORCE_INLINE
f32 rand_fast_percent() NO_EXCEPT
{
    return (f32) rand_fast_32() * DIV_RECIPROCAL_F32((f32) MAX_UINT32);
}

inline
uint64 rand_fast(uint64* state) NO_EXCEPT
{
    static const uint64 z = 0x9FB21C651E98DF25;
    uint64 x = *state;

    x ^= ((x << 49) | (x >> 15)) ^ ((x << 24) | (x >> 40));
    x *= z;
    x ^= x >> 35;
    x *= z;
    x ^= x >> 28;

    *state = x;

    return x;
}

inline
uint64 rand_fast_64() NO_EXCEPT
{
    static const uint64 z = 0x9FB21C651E98DF25;
    uint64 x = _rng_state_64;

    x ^= ((x << 49) | (x >> 15)) ^ ((x << 24) | (x >> 40));
    x *= z;
    x ^= x >> 35;
    x *= z;
    x ^= x >> 28;

    _rng_state_64 = x;

    return x;
}

FORCE_INLINE
uint32 rand_fast(uint32* state, int32 max) NO_EXCEPT
{
    return (uint32) (((uint64) rand_fast(state) * max) >> 32);
}

FORCE_INLINE
uint32 rand_fast(int32 max) NO_EXCEPT
{
    return (uint32) (((uint64) rand_fast_32() * max) >> 32);
}

FORCE_INLINE
uint32 rand_fast(int32 min, int32 max) NO_EXCEPT
{
    uint32 span = (uint32)(max - min);
    uint32 r = (uint32) (((uint64) rand_fast_32() * span) >> 32);
    return (uint32) (min + r);
}

FORCE_INLINE
f64 rand_uniform01() NO_EXCEPT
{
    /**
    * produce f64 in [0,1)
    * use upper 53 bits of randomness for IEEE f64
    */
    return (f64)(rand_fast_64() >> 11) / (f64)(1ULL << 53);
}

/**
 * Integer hash with good bit mixing (lowbias32)
 *
 * @param uint32 x Seed
 *
 * @return uint32
 */
CONSTEXPR FORCE_INLINE
uint32 rand_hash(uint32 x) NO_EXCEPT
{
    x ^= x >> 16;
    x *= 0x7FEB352DU;
    x ^= x >> 15;
    x *= 0x846CA68BU;
    x ^= x >> 16;

    return x;
}

/**
 * Random number [0, 1) of a hash (upper 24 bits = f32 mantissa precision)
 *
 * @param uint32 hash Hash, e.g. from rand_hash()
 *
 * @return f32
 */
CONSTEXPR FORCE_INLINE
f32 rand_hash_percent(uint32 hash) NO_EXCEPT
{
    return (f32) (hash >> 8) * (1.0f / 16777216.0f);
}

// Random value [min, max)
FORCE_INLINE
f32 rand_fast(uint32* state, f32 min, f32 max) NO_EXCEPT
{
    return min + (max - min) * rand_hash_percent(rand_fast(state));
}

/**
 * Random direction on the unit sphere (uniformly distributed)
 *
 * @param uint32    seed    Seed
 * @param f32*      result  Direction (3 values)
 *
 * @return void
 */
inline
void rand_hash_direction(uint32 seed, f32 result[3]) NO_EXCEPT
{
    const f32 z = rand_hash_percent(rand_hash(seed ^ 0x51ED270BU)) * 2.0f - 1.0f;
    const f32 phi = rand_hash_percent(rand_hash(seed ^ 0x2C1B3C6DU)) * OMS_TWO_PI_F32;
    const f32 r = sqrtf(oms_max(1.0f - z * z, 0.0f));

    f32 sin_phi;
    f32 cos_phi;
    SINCOSF(phi, sin_phi, cos_phi);

    result[0] = r * cos_phi;
    result[1] = z;
    result[2] = r * sin_phi;
}

/**
 * Picks n random elements from end and stores them in begin.
 */
inline
void random_unique(int32* array, int32 count) NO_EXCEPT
{
    for (int32 i = count - 1; i > 0; --i) {
        const int32 j = rand() % (i + 1);

        const int32 temp = array[i];
        array[i] = array[j];
        array[j] = temp;
    }
}

/**
 * Gets random index based value probability
 *
 * Every index i is returned with the probability arr[i] / sum(arr).
 */
int32 random_weighted_index(const int32* arr, int32 array_count) NO_EXCEPT
{
    ASSERT_TRUE(arr && array_count > 0);

    uint32 prob_sum = 0;
    for (int32 i = 0; i < array_count; ++i) {
        prob_sum += arr[i];
    }

    if (!prob_sum) {
        return 0;
    }

    const uint32 random_prob = (uint32) (rand() % prob_sum);
    uint32 current_rarity = 0;
    for (int32 i = 0; i < array_count; ++i) {
        current_rarity += arr[i];

        if (random_prob < current_rarity) {
            return i;
        }
    }

    return array_count - 1;
}

// WARNING: The allowed_chars string length needs to be of power 2 for performance reasons
//          Supporting any allowed_chars length is trivial but usually we prefer the performance improvement
void random_string(
    const char* __restrict allowed_chars, uint32 allowed_length,
    char* __restrict out, int32 out_length
) NO_EXCEPT
{
    ASSERT_TRUE(allowed_length);
    ASSERT_TRUE((allowed_length & (allowed_length - 1)) == 0);

    const uint32 mask = allowed_length - 1;

    size_t i = 0;
    while (i < (size_t) out_length) {
        const uint64 rand_val = rand_fast_64();

        for (int32 j = 0; j < 8 && i < (size_t) out_length; ++j, ++i) {
            out[i] = allowed_chars[((rand_val >> (8 * j)) & 0xFF) & mask];
        }
    }

    out[out_length] = '\0';
}

template <typename C>
inline
void str_random(
    C* __restrict dest, int32 dest_length,
    const C* __restrict src, int32 src_length
) NO_EXCEPT
{
    for (int32 i = 0; i < dest_length; ++i) {
        *dest++ = *(src + rand_fast(src_length));
    }
}

#endif
