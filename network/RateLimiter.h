/**
 * Token bucket rate limit (GCRA = generic cell rate algorithm)
 *
 * limit units per window: one unit refills every window / limit, at most limit units can be used at once (burst).
 * Unlike a fixed window there is no window boundary, a client can never use more than limit units within any window.
 *
 * The state is a single value per key, full_refill_time: the time at which the bucket is completely full again
 * (called "theoretical arrival time" in the GCRA). full_refill_time <= now = full bucket (also the initial value 0).
 *
 * The time is monotonic in microseconds (time_mu()): a wall clock jump can't reset or extend a limit.
 * The state is only valid within one process (time_mu() isn't comparable across processes or machines).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_NETWORK_RATE_LIMITER_H
#define COMS_NETWORK_RATE_LIMITER_H

#include "../stdlib/Stdlib.h"
#include "../hash/GeneralHash.h"
#include "../thread/Spinlock.h"

/**
 * Consumes one unit
 *
 * @param uint64* full_refill_time       State of the key (0 = full bucket)
 * @param uint64  now       Current time in microseconds (time_mu())
 * @param uint32  limit     Units per window (0 = nothing is allowed)
 * @param uint64  window    Window size in microseconds
 *
 * @return bool True if the unit was available
 */
inline
bool rate_limit_consume(uint64* const full_refill_time, uint64 now, uint32 limit, uint64 window) NO_EXCEPT
{
    if (!limit || !window) {
        return false;
    }

    // Time to refill one unit, the burst tolerance allows limit units at once
    const uint64 interval = oms_max(window / limit, (uint64) 1);
    const uint64 tolerance = window - interval;

    const uint64 start = *full_refill_time > now ? *full_refill_time : now;
    if (start - now > tolerance) {
        return false;
    }

    *full_refill_time = start + interval;

    return true;
}

/**
 * Amount of available units
 *
 * @param uint64  full_refill_time       State of the key
 * @param uint64  now       Current time in microseconds (time_mu())
 * @param uint32  limit     Units per window
 * @param uint64  window    Window size in microseconds
 *
 * @return uint32 Available units
 */
inline
uint32 rate_limit_remaining(uint64 full_refill_time, uint64 now, uint32 limit, uint64 window) NO_EXCEPT
{
    if (!limit || !window) {
        return 0;
    }

    const uint64 used = full_refill_time > now ? full_refill_time - now : 0;
    if (used >= window) {
        return 0;
    }

    const uint64 interval = oms_max(window / limit, (uint64) 1);

    return (uint32) oms_min((window - used) / interval, (uint64) limit);
}

// Buckets that are searched for a key (rate_limiter_bucket())
#define RATE_LIMITER_PROBES 16

/**
 * Rate limiter for many keys (e.g. client ips) with one or more independent limits per key
 *
 * Protects endpoints against brute force and flooding.
 * The limiter uses caller provided memory (no allocations) and is therefore safe to use in real-time server threads.
 *
 * The key is usually a hash of the client IP, the account id or a combination of both. Every key has slot_count
 * independent limits ("slots", e.g. all requests / login challenges / login proofs of an ip): one lookup per request,
 * the key is stored once, and the slots of a key are kept or replaced together (a flood of one kind of request can't
 * push out the state of another kind of the same key). The window size and the limit are passed on every call.
 *
 * A key is only searched within RATE_LIMITER_PROBES buckets, the cost of a request doesn't depend on the table size.
 * A full bucket (every slot refilled, full_refill_time <= now) has no state anymore and is reused by another key. If
 * all buckets of the window are in use, the one closest to being full is replaced: the table never blocks everyone
 * (fail closed), and an attacker with many addresses can only push out keys that were barely limited. Size the table
 * for the amount of keys that are active within one window.
 *
 * rate_limiter_*() aren't thread safe, thrd_rate_limiter_*() lock the limiter (same as memory_get() / thrd_memory_get())
 *
 * @example
 *      enum { LIMIT_REQUEST, LIMIT_LOGIN, LIMIT_COUNT };
 *
 *      RateLimiter limiter;
 *      rate_limiter_init(&limiter, buckets, slot_refill_times, capacity, LIMIT_COUNT, seed);
 *      if (!thrd_rate_limiter_consume(&limiter, ip_hash, LIMIT_LOGIN, 10, time_mu())) { ... rate limited ... }
 */
struct RateLimitBucket {
    uint64 key;

    // Latest full_refill_time of the slots of the key: <= now = every slot is full (the bucket has no state anymore)
    uint64 full_refill_time;

    bool occupied;
};

struct RateLimiter {
    RateLimitBucket* buckets;

    // rate_limit_consume() state of every slot: slot_refill_times[bucket index * slot_count + slot]
    uint64* slot_refill_times;

    // Always a power of two
    uint32 capacity;
    uint32 mask;

    // Independent limits per key (>= 1)
    uint32 slot_count;

    // Randomizes the bucket distribution between server instances
    uint32 seed;

    // Only used by the thrd_rate_limiter_*() functions
    spinlock32 lock;
};

/**
 * Memory of a limiter (buckets + slot states) incl. alignment
 *
 * @param uint32 capacity   Amount of buckets
 * @param uint32 slot_count Independent limits per key
 */
CONSTEXPR FORCE_INLINE
size_t rate_limiter_memory_size(uint32 capacity, uint32 slot_count) NO_EXCEPT
{
    return sizeof(RateLimitBucket) * capacity + alignof(RateLimitBucket)
        + sizeof(uint64) * capacity * slot_count + alignof(uint64);
}

/**
 * Initialize a rate limiter
 *
 * @param RateLimiter*     limiter           Limiter
 * @param RateLimitBucket* buckets           Bucket memory (capacity entries)
 * @param uint64*          slot_refill_times Slot memory (capacity * slot_count entries)
 * @param uint32           capacity          Amount of buckets (rounded down to a power of two)
 * @param uint32           slot_count        Independent limits per key (>= 1)
 * @param uint32           seed              Hash seed
 */
inline
void rate_limiter_init(
    RateLimiter* const __restrict limiter,
    RateLimitBucket* const __restrict buckets,
    uint64* const __restrict slot_refill_times,
    uint32 capacity,
    uint32 slot_count = 1,
    uint32 seed = 0
) NO_EXCEPT
{
    ASSERT_TRUE(limiter);
    ASSERT_TRUE(buckets);
    ASSERT_TRUE(slot_refill_times);
    ASSERT_TRUE(capacity >= 2);
    ASSERT_TRUE(slot_count >= 1);

    uint32 power_of_two = 1;
    while ((power_of_two << 1) <= capacity) {
        power_of_two <<= 1;
    }

    limiter->buckets = buckets;
    limiter->slot_refill_times = slot_refill_times;
    limiter->capacity = power_of_two;
    limiter->mask = power_of_two - 1;
    limiter->slot_count = slot_count;
    limiter->seed = seed;
    spinlock_init(&limiter->lock);

    memset(buckets, 0, sizeof(RateLimitBucket) * power_of_two);
    memset(slot_refill_times, 0, sizeof(uint64) * power_of_two * slot_count);
}

/**
 * State of one slot of a bucket
 */
FORCE_INLINE
uint64* rate_limiter_slot(
    const RateLimiter* const __restrict limiter,
    const RateLimitBucket* const __restrict bucket,
    uint32 slot
) NO_EXCEPT
{
    ASSERT_TRUE(slot < limiter->slot_count);

    return &limiter->slot_refill_times[(size_t) (bucket - limiter->buckets) * limiter->slot_count + slot];
}

/**
 * Find the bucket of a key
 *
 * @param RateLimiter* limiter Limiter
 * @param uint64       key     Key
 *
 * @return RateLimitBucket* Bucket or NULL if the key has none
 */
inline
RateLimitBucket* rate_limiter_find(RateLimiter* const __restrict limiter, uint64 key) NO_EXCEPT
{
    const uint32 start = hash_downscale_64(key ^ limiter->seed) & limiter->mask;
    const uint32 probes = oms_min(limiter->capacity, (uint32) RATE_LIMITER_PROBES);

    for (uint32 probe = 0; probe < probes; ++probe) {
        RateLimitBucket* const bucket = &limiter->buckets[(start + probe) & limiter->mask];

        // Buckets are never emptied again, nothing was inserted behind an unused bucket
        if (!bucket->occupied) {
            return NULL;
        }

        if (bucket->key == key) {
            return bucket;
        }
    }

    return NULL;
}

/**
 * Find or create the bucket of a key
 *
 * @param RateLimiter* limiter Limiter
 * @param uint64       key     Key
 * @param uint64       now     Current time in microseconds (time_mu())
 *
 * @return RateLimitBucket* Bucket of the key (never NULL)
 */
inline
RateLimitBucket* rate_limiter_bucket(
    RateLimiter* const __restrict limiter,
    uint64 key,
    uint64 now
) NO_EXCEPT
{
    const uint32 start = hash_downscale_64(key ^ limiter->seed) & limiter->mask;
    const uint32 probes = oms_min(limiter->capacity, (uint32) RATE_LIMITER_PROBES);

    // Reused for a new key: the first full bucket, otherwise the bucket that is closest to being full
    RateLimitBucket* replace = NULL;
    bool replace_full = false;

    for (uint32 probe = 0; probe < probes; ++probe) {
        RateLimitBucket* const bucket = &limiter->buckets[(start + probe) & limiter->mask];

        if (!bucket->occupied) {
            if (!replace_full) {
                replace = bucket;
            }

            break;
        }

        if (bucket->key == key) {
            return bucket;
        }

        if (replace_full) {
            continue;
        }

        if (bucket->full_refill_time <= now) {
            replace = bucket;
            replace_full = true;
        } else if (!replace || bucket->full_refill_time < replace->full_refill_time) {
            replace = bucket;
        }
    }

    // A new key starts with full slots
    replace->occupied = true;
    replace->key = key;
    replace->full_refill_time = 0;
    memset(rate_limiter_slot(limiter, replace, 0), 0, sizeof(uint64) * limiter->slot_count);

    return replace;
}

/**
 * Consume one unit of a slot of a key
 *
 * @param RateLimiter* limiter Limiter
 * @param uint64       key     Key
 * @param uint32       slot    Limit of the key (< slot_count)
 * @param uint32       limit   Units per window
 * @param uint64       now     Current time in microseconds (time_mu())
 * @param uint64       window  Window size in microseconds
 *
 * @return bool True if the request is allowed
 */
inline
bool rate_limiter_consume(
    RateLimiter* const __restrict limiter,
    uint64 key,
    uint32 slot,
    uint32 limit,
    uint64 now,
    uint64 window = 60 * SEC_MICRO
) NO_EXCEPT
{
    RateLimitBucket* const bucket = rate_limiter_bucket(limiter, key, now);
    uint64* const full_refill_time = rate_limiter_slot(limiter, bucket, slot);

    const bool allowed = rate_limit_consume(full_refill_time, now, limit, window);

    // The bucket stays in use until every slot is refilled
    if (*full_refill_time > bucket->full_refill_time) {
        bucket->full_refill_time = *full_refill_time;
    }

    return allowed;
}

/**
 * Thread safe rate_limiter_consume() (e.g. one limiter shared by several network workers)
 *
 * @param RateLimiter* limiter Limiter
 * @param uint64       key     Key
 * @param uint32       slot    Limit of the key (< slot_count)
 * @param uint32       limit   Units per window
 * @param uint64       now     Current time in microseconds (time_mu())
 * @param uint64       window  Window size in microseconds
 *
 * @return bool True if the request is allowed
 */
FORCE_INLINE
bool thrd_rate_limiter_consume(
    RateLimiter* const __restrict limiter,
    uint64 key,
    uint32 slot,
    uint32 limit,
    uint64 now,
    uint64 window = 60 * SEC_MICRO
) NO_EXCEPT
{
    SpinlockGuard _guard(&limiter->lock, 0);

    return rate_limiter_consume(limiter, key, slot, limit, now, window);
}

/**
 * Amount of remaining units of a slot of a key
 *
 * @param RateLimiter* limiter Limiter
 * @param uint64       key     Key
 * @param uint32       slot    Limit of the key (< slot_count)
 * @param uint32       limit   Units per window
 * @param uint64       now     Current time in microseconds (time_mu())
 * @param uint64       window  Window size in microseconds
 *
 * @return uint32 Remaining units
 */
inline
uint32 rate_limiter_remaining(
    RateLimiter* const __restrict limiter,
    uint64 key,
    uint32 slot,
    uint32 limit,
    uint64 now,
    uint64 window = 60 * SEC_MICRO
) NO_EXCEPT
{
    const RateLimitBucket* const bucket = rate_limiter_find(limiter, key);
    if (!bucket) {
        return limit;
    }

    return rate_limit_remaining(*rate_limiter_slot(limiter, bucket, slot), now, limit, window);
}

/**
 * Reset one limit of a key (e.g. after a successful login)
 *
 * @param RateLimiter* limiter Limiter
 * @param uint64       key     Key
 * @param uint32       slot    Limit of the key (< slot_count)
 */
inline
void rate_limiter_reset(RateLimiter* const __restrict limiter, uint64 key, uint32 slot) NO_EXCEPT
{
    RateLimitBucket* const bucket = rate_limiter_find(limiter, key);
    if (!bucket) {
        return;
    }

    *rate_limiter_slot(limiter, bucket, slot) = 0;

    // Latest refill time of the remaining slots
    const uint64* const slots = rate_limiter_slot(limiter, bucket, 0);
    uint64 latest = 0;
    for (uint32 i = 0; i < limiter->slot_count; ++i) {
        latest = oms_max(latest, slots[i]);
    }

    bucket->full_refill_time = latest;
}

#endif
