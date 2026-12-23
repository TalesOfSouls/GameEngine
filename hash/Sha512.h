/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_HASH_SHA512_H
#define COMS_HASH_SHA512_H

#include "../stdlib/Stdlib.h"
#include "Sha512Constants.h"

/**
 * SHA-512 (FIPS 180-4)
 *
 * Used by Ed25519 (encryption/Ed25519.h).
 * The implementation is portable (no SIMD requirement) so servers and clients
 * on every architecture produce identical results.
 */

#define SHA512_BLOCK_SIZE 128
#define SHA512_DIGEST_SIZE 64

struct Sha512Context {
    uint64 state[8];
    uint64 count; // amount of processed bytes
    byte buffer[SHA512_BLOCK_SIZE];
};

CONSTEXPR FORCE_INLINE
uint64 sha512_rotr(uint64 value, int32 bits) NO_EXCEPT
{
    return (value >> bits) | (value << (64 - bits));
}

CONSTEXPR FORCE_INLINE
uint64 sha512_ch(uint64 x, uint64 y, uint64 z) NO_EXCEPT
{
    return (x & y) ^ (~x & z);
}

CONSTEXPR FORCE_INLINE
uint64 sha512_maj(uint64 x, uint64 y, uint64 z) NO_EXCEPT
{
    return (x & y) ^ (x & z) ^ (y & z);
}

CONSTEXPR FORCE_INLINE
uint64 sha512_big_sigma0(uint64 x) NO_EXCEPT
{
    return sha512_rotr(x, 28) ^ sha512_rotr(x, 34) ^ sha512_rotr(x, 39);
}

CONSTEXPR FORCE_INLINE
uint64 sha512_big_sigma1(uint64 x) NO_EXCEPT
{
    return sha512_rotr(x, 14) ^ sha512_rotr(x, 18) ^ sha512_rotr(x, 41);
}

CONSTEXPR FORCE_INLINE
uint64 sha512_small_sigma0(uint64 x) NO_EXCEPT
{
    return sha512_rotr(x, 1) ^ sha512_rotr(x, 8) ^ (x >> 7);
}

CONSTEXPR FORCE_INLINE
uint64 sha512_small_sigma1(uint64 x) NO_EXCEPT
{
    return sha512_rotr(x, 19) ^ sha512_rotr(x, 61) ^ (x >> 6);
}

/**
 * Process a single 128 byte block
 *
 * @param Sha512Context* ctx  Hash context
 * @param const byte*    data Block to process
 */
static inline
void sha512_transform(Sha512Context* const ctx, const byte data[SHA512_BLOCK_SIZE]) NO_EXCEPT
{
    uint64 w[80];

    for (int32 i = 0; i < 16; ++i) {
        uint64 value = 0;
        for (int32 j = 0; j < 8; ++j) {
            value = (value << 8) | data[i * 8 + j];
        }

        w[i] = value;
    }

    for (int32 i = 16; i < 80; ++i) {
        w[i] = sha512_small_sigma1(w[i - 2])
            + w[i - 7]
            + sha512_small_sigma0(w[i - 15])
            + w[i - 16];
    }

    uint64 a = ctx->state[0];
    uint64 b = ctx->state[1];
    uint64 c = ctx->state[2];
    uint64 d = ctx->state[3];
    uint64 e = ctx->state[4];
    uint64 f = ctx->state[5];
    uint64 g = ctx->state[6];
    uint64 h = ctx->state[7];

    for (int32 i = 0; i < 80; ++i) {
        const uint64 temp1 = h + sha512_big_sigma1(e) + sha512_ch(e, f, g) + SHA512_K[i] + w[i];
        const uint64 temp2 = sha512_big_sigma0(a) + sha512_maj(a, b, c);

        h = g;
        g = f;
        f = e;
        e = d + temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 + temp2;
    }

    ctx->state[0] += a;
    ctx->state[1] += b;
    ctx->state[2] += c;
    ctx->state[3] += d;
    ctx->state[4] += e;
    ctx->state[5] += f;
    ctx->state[6] += g;
    ctx->state[7] += h;
}

/**
 * Initialize a hash context
 *
 * @param Sha512Context* ctx Hash context
 */
static inline
void sha512_init(Sha512Context* const ctx) NO_EXCEPT
{
    for (int32 i = 0; i < 8; ++i) {
        ctx->state[i] = SHA512_H_INIT[i];
    }

    ctx->count = 0;
}

/**
 * Add data to the hash
 *
 * @param Sha512Context* ctx    Hash context
 * @param const byte*    data   Data to add
 * @param size_t         length Amount of bytes to add
 */
static inline
void sha512_update(Sha512Context* const __restrict ctx, const byte* const __restrict data, size_t length) NO_EXCEPT
{
    const size_t index = (size_t) (ctx->count & (SHA512_BLOCK_SIZE - 1));
    ctx->count += length;

    size_t offset = 0;

    if (index) {
        const size_t available = SHA512_BLOCK_SIZE - index;

        if (length < available) {
            memcpy(ctx->buffer + index, data, length);
            return;
        }

        memcpy(ctx->buffer + index, data, available);
        sha512_transform(ctx, ctx->buffer);

        offset = available;
    }

    for (; offset + SHA512_BLOCK_SIZE <= length; offset += SHA512_BLOCK_SIZE) {
        sha512_transform(ctx, data + offset);
    }

    if (offset < length) {
        memcpy(ctx->buffer, data + offset, length - offset);
    }
}

/**
 * Finalize the hash
 *
 * @param Sha512Context* ctx    Hash context
 * @param byte*          digest Output buffer (SHA512_DIGEST_SIZE bytes)
 */
static inline
void sha512_final(Sha512Context* const __restrict ctx, byte digest[SHA512_DIGEST_SIZE]) NO_EXCEPT
{
    // 128 bit length field, the high part only exists for inputs >= 2^61 bytes
    const uint64 bit_count_high = ctx->count >> 61;
    const uint64 bit_count_low = ctx->count << 3;

    const byte first_padding = 0x80;
    sha512_update(ctx, &first_padding, 1);

    size_t index = (size_t) (ctx->count & (SHA512_BLOCK_SIZE - 1));

    const byte zeros[SHA512_BLOCK_SIZE] = {};

    if (index > SHA512_BLOCK_SIZE - 16) {
        sha512_update(ctx, zeros, SHA512_BLOCK_SIZE - index);

        index = 0;
    }

    // Pad up to the length field
    sha512_update(ctx, zeros, SHA512_BLOCK_SIZE - 16 - index);

    byte length_bytes[16];
    for (int32 i = 0; i < 8; ++i) {
        length_bytes[i] = (byte) (bit_count_high >> ((7 - i) * 8));
        length_bytes[8 + i] = (byte) (bit_count_low >> ((7 - i) * 8));
    }

    sha512_update(ctx, length_bytes, sizeof(length_bytes));

    for (int32 i = 0; i < 8; ++i) {
        for (int32 j = 0; j < 8; ++j) {
            digest[i * 8 + j] = (byte) (ctx->state[i] >> ((7 - j) * 8));
        }
    }
}

/**
 * Hash a memory buffer in one call
 *
 * @param const byte* data   Data to hash
 * @param size_t      length Amount of bytes to hash
 * @param byte*       digest Output buffer (SHA512_DIGEST_SIZE bytes)
 */
inline
void sha512_hash(const byte* const __restrict data, size_t length, byte digest[SHA512_DIGEST_SIZE]) NO_EXCEPT
{
    Sha512Context ctx;
    sha512_init(&ctx);
    sha512_update(&ctx, data, length);
    sha512_final(&ctx, digest);
}

#endif
