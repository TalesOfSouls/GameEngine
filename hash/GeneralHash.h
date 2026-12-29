/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_HASH_GENERAL_H
#define COMS_HASH_GENERAL_H

#include "../stdlib/Stdlib.h"

CONSTEXPR FORCE_INLINE
uint32 hash_downscale_64(uint64 key) NO_EXCEPT
{
    key ^= key >> 33;
    key *= 0xff51afd7ed558ccdULL;
    key ^= key >> 33;
    key *= 0xc4ceb9fe1a85ec53ULL;
    key ^= key >> 33;

    return (uint32) key;
}

CONSTEXPR inline
uint64 hash_int64(const void* value) NO_EXCEPT
{
    return (uint64) value;
}

CONSTEXPR inline
uint64 hash_djb2(const char* key) NO_EXCEPT
{
    uint64 hash = 5381;
    int32 c;

    while (((c = *key++))) {
        hash = ((hash << 5) + hash) + c;
    }

    return hash;
}

inline
uint64 hash_djb2(const void* value) NO_EXCEPT
{
    const char* key = (const char*) value;
    uint64 hash = 5381;
    int32 c;

    while (((c = *key++))) {
        hash = ((hash << 5) + hash) + c;
    }

    return hash;
}

CONSTEXPR inline
uint64 hash_sdbm(const byte* key) NO_EXCEPT
{
    uint64 hash = 0;
    int32 c;

    while ((c = *key++)) {
        hash = c + (hash << 6) + (hash << 16) - hash;
    }

    return hash;
}

CONSTEXPR inline
uint64 hash_lose_lose(const byte* key) NO_EXCEPT
{
	uint64 hash = 0;
	int32 c;

	while ((c = *key++)) {
	    hash += c;
    }

	return hash;
}

CONSTEXPR inline
uint64 hash_polynomial_rolling(const char* str) NO_EXCEPT
{
    const int32 p = 31;
    const int32 m = 1000000009;
    uint64 hash = 0;
    uint64 p_pow = 1;

    while (*str) {
        hash = (hash + (*str - 'a' + 1) * p_pow) % m;
        p_pow = (p_pow * p) % m;
        ++str;
    }

    return hash;
}

CONSTEXPR inline
uint64 hash_fnv1a(const char* str) NO_EXCEPT
{
    const uint64 FNV_OFFSET_BASIS = 14695981039346656037UL;
    const uint64 FNV_PRIME = 1099511628211UL;
    uint64 hash = FNV_OFFSET_BASIS;

    while (*str) {
        hash ^= (byte) *str;
        hash *= FNV_PRIME;
        ++str;
    }

    return hash;
}

#define HASH_FNV1A_32_OFFSET_BASIS 2166136261U
#define HASH_FNV1A_32_PRIME 16777619U

// FNV-1a 32 bit (e.g. name ids in files, the values must stay stable)
CONSTEXPR inline
uint32 hash_fnv1a_32(const char* str, int32 length) NO_EXCEPT
{
    uint32 hash = HASH_FNV1A_32_OFFSET_BASIS;
    for (int32 i = 0; i < length; ++i) {
        hash ^= (byte) str[i];
        hash *= HASH_FNV1A_32_PRIME;
    }

    return hash;
}

// Same as above for \0 terminated strings
CONSTEXPR inline
uint32 hash_fnv1a_32(const char* str) NO_EXCEPT
{
    uint32 hash = HASH_FNV1A_32_OFFSET_BASIS;
    while (*str) {
        hash ^= (byte) *str++;
        hash *= HASH_FNV1A_32_PRIME;
    }

    return hash;
}

// Same as above but never 0, for ids where 0 is reserved (no name, empty slot). The hash 0 is mapped to 1
CONSTEXPR inline
uint32 hash_fnv1a_32_nonzero(const char* str, int32 length) NO_EXCEPT
{
    const uint32 hash = hash_fnv1a_32(str, length);

    return hash ? hash : 1;
}

CONSTEXPR inline
uint32 hash_fnv1a_32_nonzero(const char* str) NO_EXCEPT
{
    const uint32 hash = hash_fnv1a_32(str);

    return hash ? hash : 1;
}

// Same as above for binary data
CONSTEXPR inline
uint32 hash_fnv1a_32(const byte* data, size_t length) NO_EXCEPT
{
    uint32 hash = HASH_FNV1A_32_OFFSET_BASIS;
    for (size_t i = 0; i < length; ++i) {
        hash ^= data[i];
        hash *= HASH_FNV1A_32_PRIME;
    }

    return hash;
}

CONSTEXPR inline
uint32 hash_oat(const char* str) NO_EXCEPT
{
    uint32 hash = 0;

    while(*str) {
        hash += *str++;
        hash += (hash << 10);
        hash ^= (hash >> 6);
    }

    hash += (hash << 3);
    hash ^= (hash >> 11);
    hash += (hash << 15);

    return hash;
}

CONSTEXPR inline
uint32 hash_ejb(const char* str) NO_EXCEPT
{
	const uint32 PRIME1 = 37;
	const uint32 PRIME2 = 1048583;
	uint32 hash = 0;

	while (*str) {
		hash = hash * PRIME1 ^ (*str++ - ' ');
	}

	return hash % PRIME2;
}

#define ROTL32(x, r) ((x) << (r)) | ((x) >> (32 - (r)))
inline
uint32 hash_murmur3_32(const byte* key, size_t len, uint32 seed = 0) NO_EXCEPT
{
    uint32 h = seed;
    uint32 k;

    // Process 32-bit blocks (4 bytes at a time)
    for (size_t i = 0; i < (len >> div_pow2(4)); ++i) {
        // Get 4 bytes from the key
        k = *(uint32 *) (key + i * 4);

        // Mix the 4 bytes into the hash
        k *= 0xcc9e2d51;
        k = ROTL32(k, 15);
        k *= 0x1b873593;

        h ^= k;
        h = ROTL32(h, 13);
        h = h * 5 + 0xe6546b64;
    }

    // Handle the remaining bytes (less than 4 bytes)
    k = 0;
    switch (len & 3) {
        case 3:
            k ^= key[(len >> div_pow2(4)) * 4 + 2] << 16;
            FALLTHROUGH;
        case 2:
            k ^= key[(len >> div_pow2(4)) * 4 + 1] << 8;
            FALLTHROUGH;
        case 1:
            k ^= key[(len >> div_pow2(4)) * 4];
            k *= 0xcc9e2d51;
            k = ROTL32(k, 15);
            k *= 0x1b873593;
            h ^= k;
    }

    // Finalize the hash
    h ^= len;
    h ^= h >> 16;
    h *= 0x85ebca6b;
    h ^= h >> 13;
    h *= 0xc2b2ae35;
    h ^= h >> 16;

    return h;
}

#define ROTL64(x, r) ((x) << (r)) | ((x) >> (64 - (r)))
uint64 hash_murmur3_64(const void* key, size_t len, uint64 seed = 0) NO_EXCEPT
{
    const uint64 c1 = 0x87c37b91114253d5ULL;
    const uint64 c2 = 0x4cf5ad432745937fULL;

    const byte* data = (const byte*) key;
    const size_t nblocks = len >> div_pow2(16);

    uint64 h1 = seed;
    uint64 h2 = seed;

    // Process 128-bit blocks (16 bytes at a time)
    for (size_t i = 0; i < nblocks; ++i) {
        uint64 k1 = *(uint64 *) (data + i * 16);
        uint64 k2 = *(uint64 *) (data + i * 16 + 8);

        k1 *= c1;
        k1 = ROTL64(k1, 31);
        k1 *= c2;
        h1 ^= k1;

        h1 = ROTL64(h1, 27);
        h1 += h2;
        h1 = h1 * 5 + 0x52dce729;

        k2 *= c2;
        k2 = ROTL64(k2, 33);
        k2 *= c1;
        h2 ^= k2;

        h2 = ROTL64(h2, 31);
        h2 += h1;
        h2 = h2 * 5 + 0x38495ab5;
    }

    // Handle the remaining bytes (less than 16 bytes)
    const byte* tail = data + nblocks * 16;
    uint64 k1 = 0;
    uint64 k2 = 0;

    switch (len & 15) {
        case 15:
            k2 ^= ((uint64) tail[14]) << 48;
            FALLTHROUGH;
        case 14:
            k2 ^= ((uint64) tail[13]) << 40;
            FALLTHROUGH;
        case 13:
            k2 ^= ((uint64) tail[12]) << 32;
            FALLTHROUGH;
        case 12:
            k2 ^= ((uint64) tail[11]) << 24;
            FALLTHROUGH;
        case 11:
            k2 ^= ((uint64) tail[10]) << 16;
            FALLTHROUGH;
        case 10:
            k2 ^= ((uint64) tail[9]) << 8;
            FALLTHROUGH;
        case  9:
            k2 ^= ((uint64) tail[8]) << 0;
            k2 *= c2;
            k2 = ROTL64(k2, 33);
            k2 *= c1;
            h2 ^= k2;
            FALLTHROUGH;
        case  8:
            k1 ^= ((uint64) tail[7]) << 56;
            FALLTHROUGH;
        case  7:
            k1 ^= ((uint64) tail[6]) << 48;
            FALLTHROUGH;
        case  6:
            k1 ^= ((uint64) tail[5]) << 40;
            FALLTHROUGH;
        case  5:
            k1 ^= ((uint64) tail[4]) << 32;
            FALLTHROUGH;
        case  4:
            k1 ^= ((uint64) tail[3]) << 24;
            FALLTHROUGH;
        case  3:
            k1 ^= ((uint64) tail[2]) << 16;
            FALLTHROUGH;
        case  2:
            k1 ^= ((uint64) tail[1]) << 8;
            FALLTHROUGH;
        case  1:
            k1 ^= ((uint64) tail[0]) << 0;
            k1 *= c1;
            k1 = ROTL64(k1, 31);
            k1 *= c2;
            h1 ^= k1;
    }

    // Finalize the hash
    h1 ^= len;
    h2 ^= len;

    h1 += h2;
    h2 += h1;

    h1 ^= h1 >> 33;
    h1 *= 0xff51afd7ed558ccdULL;
    h1 ^= h1 >> 33;
    h1 *= 0xc4ceb9fe1a85ec53ULL;
    h1 ^= h1 >> 33;

    h2 ^= h2 >> 33;
    h2 *= 0xff51afd7ed558ccdULL;
    h2 ^= h2 >> 33;
    h2 *= 0xc4ceb9fe1a85ec53ULL;
    h2 ^= h2 >> 33;

    h1 += h2;
    // h2 += h1;

    return h1;
}

////////////////////////////////////
// Seeded hash functions
////////////////////////////////////

// seed + (seed << 6) + (seed >> 2) without the signed overflow (undefined behavior for large seeds)
// The unsigned arithmetic wraps -> the same bits as before, the result is an int32 again (the hash values don't change)
#define HASH_SEED_MIX(seed) ((int32) ((uint32) (seed) + ((uint32) (seed) << 6) + (uint32) ((seed) >> 2)))

CONSTEXPR inline
uint64 hash_djb2_seeded(const char* key, int32 seed) NO_EXCEPT
{
    uint64 hash = 5381;
    int32 c;

    while (((c = *key++))) {
        hash = ((hash << 5) + hash) + c;
    }

    return hash ^ HASH_SEED_MIX(seed);
}

CONSTEXPR inline
uint64 hash_sdbm_seeded(const char* key, int32 seed) NO_EXCEPT
{
    uint64 hash = 0;
    int32 c;

    while ((c = *key++)) {
        hash = c + (hash << 6) + (hash << 16) - hash;
    }

    return hash ^ HASH_SEED_MIX(seed);
}

CONSTEXPR inline
uint64 hash_lose_lose_seeded(const char* key, int32 seed) NO_EXCEPT
{
	uint64 hash = 0;
	int32 c;

	while ((c = *key++)) {
	    hash += c;
    }

	return hash ^ HASH_SEED_MIX(seed);
}

CONSTEXPR inline
uint64 hash_polynomial_rolling_seeded(const char* str, int32 seed) NO_EXCEPT
{
    const int32 p = 31;
    const int32 m = 1000000009;
    uint64 hash = 0;
    uint64 p_pow = 1;

    while (*str) {
        hash = (hash + (*str - 'a' + 1) * p_pow) % m;
        p_pow = (p_pow * p) % m;
        ++str;
    }

    return hash ^ HASH_SEED_MIX(seed);
}

CONSTEXPR inline
uint64 hash_fnv1a_seeded(const char* str, int32 seed) NO_EXCEPT
{
    const uint64 FNV_OFFSET_BASIS = 14695981039346656037UL;
    const uint64 FNV_PRIME = 1099511628211UL;
    uint64 hash = FNV_OFFSET_BASIS;

    while (*str) {
        hash ^= (byte) *str;
        hash *= FNV_PRIME;
        ++str;
    }

    return hash ^ HASH_SEED_MIX(seed);
}

CONSTEXPR inline
uint64 hash_oat_seeded(const char* str, int32 seed) NO_EXCEPT
{
    uint64 hash = 0;

    while(*str) {
        hash += *str++;
        hash += (hash << 10);
        hash ^= (hash >> 6);
    }

    hash += (hash << 3);
    hash ^= (hash >> 11);
    hash += (hash << 15);

    return hash ^ HASH_SEED_MIX(seed);;
}

CONSTEXPR inline
uint64 hash_ejb_seeded(const char* str, int32 seed) NO_EXCEPT
{
	const uint64 PRIME1 = 37;
	const uint64 PRIME2 = 1048583;
	uint64 hash = 0;

	while (*str) {
		hash = hash * PRIME1 ^ (*str++ - ' ');
	}

	return (hash % PRIME2) ^ HASH_SEED_MIX(seed);;
}

// 2 AES decryption rounds, the same result on x86 (AES-NI) + ARM (crypto extension)
// Only available with the AES instructions (x86: aesni/-maes, ARM: msvc or gcc -march=...+aes)
#if defined(__aarch64__)
    #if defined(_MSC_VER) || defined(__ARM_FEATURE_AES)
        inline
        uint32 intrin_hash(uint64 a, uint64 b = 0) NO_EXCEPT
        {
            alignas(16) static const uint8 seed[16] = {
                0xaa, 0x9b, 0xbd, 0xb8, 0xa1, 0x98, 0xac, 0x3f, 0x1f, 0x94, 0x07, 0xb3, 0x8c, 0x27, 0x93, 0x69,
            };

            // Same lane order as _mm_set_epi64x(a, b): b = low 64 bits, a = high 64 bits
            const uint64 lanes[2] = { b, a };
            uint8x16_t hash = vreinterpretq_u8_u64(vld1q_u64(lanes));
            const uint8x16_t key = vld1q_u8(seed);
            const uint8x16_t zero = vdupq_n_u8(0);

            // x86 aesdec = InvMixColumns(InvSubBytes(InvShiftRows(state))) ^ key
            // ARM aesd   = InvSubBytes(InvShiftRows(state ^ key)), aesimc = InvMixColumns
            hash = veorq_u8(vaesimcq_u8(vaesdq_u8(hash, zero)), key);
            hash = veorq_u8(vaesimcq_u8(vaesdq_u8(hash, zero)), key);

            return vgetq_lane_u32(vreinterpretq_u32_u8(hash), 0);
        }
    #endif
#else
    inline
    uint32 intrin_hash(uint64 a, uint64 b = 0) NO_EXCEPT
    {
        // _mm_load_si128 requires 16 byte alignment
        alignas(16) static const uint8 seed[16] = {
            0xaa, 0x9b, 0xbd, 0xb8, 0xa1, 0x98, 0xac, 0x3f, 0x1f, 0x94, 0x07, 0xb3, 0x8c, 0x27, 0x93, 0x69,
        };

        __m128i hash = _mm_set_epi64x(a, b);
        hash = _mm_aesdec_si128(hash, _mm_load_si128((const __m128i *) seed));
        hash = _mm_aesdec_si128(hash, _mm_load_si128((const __m128i *) seed));

        return _mm_extract_epi32(hash, 0);
    }
#endif

#endif