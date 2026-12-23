/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENCRYPTION_X25519_H
#define COMS_ENCRYPTION_X25519_H

#include "../stdlib/Stdlib.h"
#include "../utils/ConstantTime.h"

/**
 * X25519 Diffie-Hellman (RFC 7748)
 *
 * Used for the key exchange of the network handshake (network/NetConnection.h).
 * Both sides create a key pair, exchange the public keys and compute the same
 * shared secret with x25519_shared().
 *
 * The field arithmetic uses 5 limbs with 51 bits each (like curve25519-donna-c64), the products are 128 bit.
 * The ladder is the TweetNaCl one. Constant time (no secret dependent branches or memory
 * accesses). The field functions are also used by Ed25519.h.
 */

#define X25519_KEY_SIZE 32

// Field element mod p = 2^255 - 19: 5 limbs with 51 bits each (value = sum limb[i] * 2^(51 * i))
// Every function returns "carried" limbs (< 2^51 + 2^13), which keeps all products of x25519_mul() below 2^128
typedef uint64 x25519_fe[5];

#define X25519_LIMB_MASK ((((uint64) 1) << 51) - 1)

/**
 * Propagates the carries of all limbs, the carry of the top limb wraps around with factor 19 (2^255 = 19 mod p)
 */
static inline
void x25519_carry(x25519_fe o) NO_EXCEPT
{
    o[1] += o[0] >> 51;
    o[0] &= X25519_LIMB_MASK;
    o[2] += o[1] >> 51;
    o[1] &= X25519_LIMB_MASK;
    o[3] += o[2] >> 51;
    o[2] &= X25519_LIMB_MASK;
    o[4] += o[3] >> 51;
    o[3] &= X25519_LIMB_MASK;
    o[0] += 19 * (o[4] >> 51);
    o[4] &= X25519_LIMB_MASK;
}

/**
 * Swaps p and q if b == 1 (constant time)
 */
static inline
void x25519_select(x25519_fe p, x25519_fe q, uint64 b) NO_EXCEPT
{
    const uint64 mask = (uint64) 0 - b;
    for (int32 i = 0; i < 5; ++i) {
        const uint64 t = mask & (p[i] ^ q[i]);
        p[i] ^= t;
        q[i] ^= t;
    }
}

/**
 * Canonical little endian representation (0 <= value < p)
 */
static inline
void x25519_pack(byte o[X25519_KEY_SIZE], const x25519_fe n) NO_EXCEPT
{
    x25519_fe t;
    for (int32 i = 0; i < 5; ++i) {
        t[i] = n[i];
    }

    // 0 <= t < 2^255
    x25519_carry(t);
    x25519_carry(t);

    // t + 19 overflows 2^255 exactly if t >= p: add 19 and keep the result without the 2^255 bit,
    // otherwise remove the 19 again (adding 2^255 - 19 and dropping the 2^255 bit), constant time
    t[0] += 19;
    x25519_carry(t);

    t[0] += (((uint64) 1) << 51) - 19;
    t[1] += (((uint64) 1) << 51) - 1;
    t[2] += (((uint64) 1) << 51) - 1;
    t[3] += (((uint64) 1) << 51) - 1;
    t[4] += (((uint64) 1) << 51) - 1;

    t[1] += t[0] >> 51;
    t[0] &= X25519_LIMB_MASK;
    t[2] += t[1] >> 51;
    t[1] &= X25519_LIMB_MASK;
    t[3] += t[2] >> 51;
    t[2] &= X25519_LIMB_MASK;
    t[4] += t[3] >> 51;
    t[3] &= X25519_LIMB_MASK;
    t[4] &= X25519_LIMB_MASK;

    const uint64 words[4] = {
        t[0] | (t[1] << 51),
        (t[1] >> 13) | (t[2] << 38),
        (t[2] >> 26) | (t[3] << 25),
        (t[3] >> 39) | (t[4] << 12),
    };

    for (int32 i = 0; i < 4; ++i) {
        for (int32 j = 0; j < 8; ++j) {
            o[i * 8 + j] = (byte) (words[i] >> (8 * j));
        }
    }
}

static inline
void x25519_unpack(x25519_fe o, const byte n[X25519_KEY_SIZE]) NO_EXCEPT
{
    uint64 words[4];
    for (int32 i = 0; i < 4; ++i) {
        words[i] = 0;
        for (int32 j = 7; j >= 0; --j) {
            words[i] = (words[i] << 8) | n[i * 8 + j];
        }
    }

    // The most significant bit is ignored (RFC 7748 5), the 5th limb only has 51 bits
    o[0] = words[0] & X25519_LIMB_MASK;
    o[1] = ((words[0] >> 51) | (words[1] << 13)) & X25519_LIMB_MASK;
    o[2] = ((words[1] >> 38) | (words[2] << 26)) & X25519_LIMB_MASK;
    o[3] = ((words[2] >> 25) | (words[3] << 39)) & X25519_LIMB_MASK;
    o[4] = (words[3] >> 12) & X25519_LIMB_MASK;
}

static inline
void x25519_add(x25519_fe o, const x25519_fe a, const x25519_fe b) NO_EXCEPT
{
    for (int32 i = 0; i < 5; ++i) {
        o[i] = a[i] + b[i];
    }

    x25519_carry(o);
}

static inline
void x25519_sub(x25519_fe o, const x25519_fe a, const x25519_fe b) NO_EXCEPT
{
    // + 4p keeps every limb positive (b < 2^51 + 2^13 per limb)
    o[0] = a[0] + 0x1FFFFFFFFFFFB4ULL - b[0];
    o[1] = a[1] + 0x1FFFFFFFFFFFFCULL - b[1];
    o[2] = a[2] + 0x1FFFFFFFFFFFFCULL - b[2];
    o[3] = a[3] + 0x1FFFFFFFFFFFFCULL - b[3];
    o[4] = a[4] + 0x1FFFFFFFFFFFFCULL - b[4];

    x25519_carry(o);
}

/**
 * 128 bit accumulator += a * b
 */
static inline
void x25519_mul_add(uint64* const low, uint64* const high, uint64 a, uint64 b) NO_EXCEPT
{
    uint64 product_high;
    const uint64 product_low = compiler_mul_128(a, b, &product_high);

    *low += product_low;
    *high += product_high + (*low < product_low);
}

/**
 * Reduces the 5 products (128 bit each) of x25519_mul()/x25519_square() into carried limbs
 */
static inline
void x25519_reduce(x25519_fe o, uint64 low[5], uint64 high[5]) NO_EXCEPT
{
    for (int32 i = 0; i < 4; ++i) {
        const uint64 carry = (low[i] >> 51) | (high[i] << 13);
        low[i] &= X25519_LIMB_MASK;

        low[i + 1] += carry;
        high[i + 1] += low[i + 1] < carry;
    }

    const uint64 carry = (low[4] >> 51) | (high[4] << 13);
    low[4] &= X25519_LIMB_MASK;

    // carry < 2^58 -> 19 * carry fits
    low[0] += 19 * carry;

    o[1] = low[1] + (low[0] >> 51);
    o[0] = low[0] & X25519_LIMB_MASK;
    o[2] = low[2];
    o[3] = low[3];
    o[4] = low[4];
}

static inline
void x25519_mul(x25519_fe o, const x25519_fe a, const x25519_fe b) NO_EXCEPT
{
    const uint64 b1_19 = 19 * b[1];
    const uint64 b2_19 = 19 * b[2];
    const uint64 b3_19 = 19 * b[3];
    const uint64 b4_19 = 19 * b[4];

    uint64 low[5] = {};
    uint64 high[5] = {};

    x25519_mul_add(&low[0], &high[0], a[0], b[0]);
    x25519_mul_add(&low[0], &high[0], a[1], b4_19);
    x25519_mul_add(&low[0], &high[0], a[2], b3_19);
    x25519_mul_add(&low[0], &high[0], a[3], b2_19);
    x25519_mul_add(&low[0], &high[0], a[4], b1_19);

    x25519_mul_add(&low[1], &high[1], a[0], b[1]);
    x25519_mul_add(&low[1], &high[1], a[1], b[0]);
    x25519_mul_add(&low[1], &high[1], a[2], b4_19);
    x25519_mul_add(&low[1], &high[1], a[3], b3_19);
    x25519_mul_add(&low[1], &high[1], a[4], b2_19);

    x25519_mul_add(&low[2], &high[2], a[0], b[2]);
    x25519_mul_add(&low[2], &high[2], a[1], b[1]);
    x25519_mul_add(&low[2], &high[2], a[2], b[0]);
    x25519_mul_add(&low[2], &high[2], a[3], b4_19);
    x25519_mul_add(&low[2], &high[2], a[4], b3_19);

    x25519_mul_add(&low[3], &high[3], a[0], b[3]);
    x25519_mul_add(&low[3], &high[3], a[1], b[2]);
    x25519_mul_add(&low[3], &high[3], a[2], b[1]);
    x25519_mul_add(&low[3], &high[3], a[3], b[0]);
    x25519_mul_add(&low[3], &high[3], a[4], b4_19);

    x25519_mul_add(&low[4], &high[4], a[0], b[4]);
    x25519_mul_add(&low[4], &high[4], a[1], b[3]);
    x25519_mul_add(&low[4], &high[4], a[2], b[2]);
    x25519_mul_add(&low[4], &high[4], a[3], b[1]);
    x25519_mul_add(&low[4], &high[4], a[4], b[0]);

    x25519_reduce(o, low, high);
}

static inline
void x25519_square(x25519_fe o, const x25519_fe a) NO_EXCEPT
{
    const uint64 a0_2 = 2 * a[0];
    const uint64 a1_2 = 2 * a[1];
    const uint64 a2_38 = 38 * a[2];
    const uint64 a3_19 = 19 * a[3];
    const uint64 a4_19 = 19 * a[4];
    const uint64 a4_38 = 38 * a[4];

    uint64 low[5] = {};
    uint64 high[5] = {};

    x25519_mul_add(&low[0], &high[0], a[0], a[0]);
    x25519_mul_add(&low[0], &high[0], a4_38, a[1]);
    x25519_mul_add(&low[0], &high[0], a2_38, a[3]);

    x25519_mul_add(&low[1], &high[1], a0_2, a[1]);
    x25519_mul_add(&low[1], &high[1], a4_38, a[2]);
    x25519_mul_add(&low[1], &high[1], a3_19, a[3]);

    x25519_mul_add(&low[2], &high[2], a0_2, a[2]);
    x25519_mul_add(&low[2], &high[2], a[1], a[1]);
    x25519_mul_add(&low[2], &high[2], a4_38, a[3]);

    x25519_mul_add(&low[3], &high[3], a0_2, a[3]);
    x25519_mul_add(&low[3], &high[3], a1_2, a[2]);
    x25519_mul_add(&low[3], &high[3], a4_19, a[4]);

    x25519_mul_add(&low[4], &high[4], a0_2, a[4]);
    x25519_mul_add(&low[4], &high[4], a1_2, a[3]);
    x25519_mul_add(&low[4], &high[4], a[2], a[2]);

    x25519_reduce(o, low, high);
}

/**
 * o = i^(p - 2) = 1 / i
 */
static inline
void x25519_invert(x25519_fe o, const x25519_fe i) NO_EXCEPT
{
    x25519_fe c;
    for (int32 a = 0; a < 5; ++a) {
        c[a] = i[a];
    }

    for (int32 a = 253; a >= 0; --a) {
        x25519_square(c, c);
        if (a != 2 && a != 4) {
            x25519_mul(c, c, i);
        }
    }

    for (int32 a = 0; a < 5; ++a) {
        o[a] = c[a];
    }
}

/**
 * Scalar multiplication on Curve25519 (Montgomery ladder)
 *
 * @param byte*       out     Result u coordinate (32 bytes)
 * @param const byte* scalar  Scalar (32 bytes, clamped internally)
 * @param const byte* point   u coordinate (32 bytes)
 */
inline
void x25519(byte out[X25519_KEY_SIZE], const byte scalar[X25519_KEY_SIZE], const byte point[X25519_KEY_SIZE]) NO_EXCEPT
{
    static const x25519_fe a24 = {121665};

    byte z[32];
    for (int32 i = 0; i < 31; ++i) {
        z[i] = scalar[i];
    }

    // Clamping (RFC 7748 5)
    z[31] = (byte) ((scalar[31] & 127) | 64);
    z[0] &= 248;

    x25519_fe x;
    x25519_unpack(x, point);

    x25519_fe a = {};
    x25519_fe b;
    x25519_fe c = {};
    x25519_fe d = {};
    x25519_fe e;
    x25519_fe f;

    for (int32 i = 0; i < 5; ++i) {
        b[i] = x[i];
    }

    a[0] = 1;
    d[0] = 1;

    for (int32 i = 254; i >= 0; --i) {
        const uint64 r = (z[i >> 3] >> (i & 7)) & 1;

        x25519_select(a, b, r);
        x25519_select(c, d, r);

        x25519_add(e, a, c);
        x25519_sub(a, a, c);
        x25519_add(c, b, d);
        x25519_sub(b, b, d);
        x25519_square(d, e);
        x25519_square(f, a);
        x25519_mul(a, c, a);
        x25519_mul(c, b, e);
        x25519_add(e, a, c);
        x25519_sub(a, a, c);
        x25519_square(b, a);
        x25519_sub(c, d, f);
        x25519_mul(a, c, a24);
        x25519_add(a, a, d);
        x25519_mul(c, c, a);
        x25519_mul(a, d, f);
        x25519_mul(d, b, x);
        x25519_square(b, e);

        x25519_select(a, b, r);
        x25519_select(c, d, r);
    }

    x25519_invert(c, c);
    x25519_mul(a, a, c);
    x25519_pack(out, a);

    ct_memzero(z, sizeof(z));
    ct_memzero(a, sizeof(a));
    ct_memzero(b, sizeof(b));
    ct_memzero(c, sizeof(c));
    ct_memzero(d, sizeof(d));
    ct_memzero(e, sizeof(e));
    ct_memzero(f, sizeof(f));
}

/**
 * Computes the public key of a private key
 *
 * @param byte*       public_key  Output public key (32 bytes)
 * @param const byte* private_key Private key (32 random bytes)
 */
inline
void x25519_public_key(byte public_key[X25519_KEY_SIZE], const byte private_key[X25519_KEY_SIZE]) NO_EXCEPT
{
    static const byte base_point[32] = {9};
    x25519(public_key, private_key, base_point);
}

/**
 * Computes the shared secret
 *
 * Rejects low order public keys (the result would be all zero and known to an attacker).
 *
 * @param byte*       shared      Output shared secret (32 bytes)
 * @param const byte* private_key Own private key
 * @param const byte* public_key  Public key of the other side
 *
 * @return bool False if the public key of the other side is invalid
 */
inline
bool x25519_shared(byte shared[X25519_KEY_SIZE], const byte private_key[X25519_KEY_SIZE], const byte public_key[X25519_KEY_SIZE]) NO_EXCEPT
{
    x25519(shared, private_key, public_key);

    byte acc = 0;
    for (int32 i = 0; i < X25519_KEY_SIZE; ++i) {
        acc |= shared[i];
    }

    return acc != 0;
}

#endif
