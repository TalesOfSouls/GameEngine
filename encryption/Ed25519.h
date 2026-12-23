/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENCRYPTION_ED25519_H
#define COMS_ENCRYPTION_ED25519_H

#include "../stdlib/Stdlib.h"
#include "../utils/ConstantTime.h"
#include "../hash/Sha512.h"
#include "X25519.h"

/**
 * Ed25519 signatures (RFC 8032)
 *
 * Used for the authentication tokens (auth/AuthToken.h): only the AuthServer knows the private key and can create
 * tokens, every other server verifies them with the public key.
 *
 * The field arithmetic is the one of X25519.h (5 limbs with 51 bits), the curve operations are the TweetNaCl ones
 * (extended coordinates, constant time ladder). Signing is constant time, verifying only works with public data.
 *
 * Keys:
 *      seed        32 random bytes (the private key)
 *      public key  ed25519_public_key(seed), 32 bytes
 *      signature   64 bytes (R | S)
 */

#define ED25519_SEED_SIZE 32
#define ED25519_PUBLIC_KEY_SIZE 32
#define ED25519_SIGNATURE_SIZE 64

// A point in extended coordinates (X, Y, Z, T) with x = X / Z, y = Y / Z, x * y = T / Z
typedef x25519_fe ed25519_point[4];

// Curve constant d = -121665 / 121666
static const x25519_fe ED25519_D = {
    0x34DCA135978A3ULL, 0x1A8283B156EBDULL, 0x5E7A26001C029ULL, 0x739C663A03CBBULL, 0x52036CEE2B6FFULL,
};

// 2 * d
static const x25519_fe ED25519_D2 = {
    0x69B9426B2F159ULL, 0x35050762ADD7AULL, 0x3CF44C0038052ULL, 0x6738CC7407977ULL, 0x2406D9DC56DFFULL,
};

// Base point B
static const x25519_fe ED25519_BASE_X = {
    0x62D608F25D51AULL, 0x412A4B4F6592AULL, 0x75B7171A4B31DULL, 0x1FF60527118FEULL, 0x216936D3CD6E5ULL,
};

static const x25519_fe ED25519_BASE_Y = {
    0x6666666666658ULL, 0x4CCCCCCCCCCCCULL, 0x1999999999999ULL, 0x3333333333333ULL, 0x6666666666666ULL,
};

// sqrt(-1)
static const x25519_fe ED25519_SQRT_M1 = {
    0x61B274A0EA0B0ULL, 0x0D5A5FC8F189DULL, 0x7EF5E9CBD0C60ULL, 0x78595A6804C9EULL, 0x2B8324804FC1DULL,
};

// Group order L = 2^252 + 27742317777372353535851937790883648493 (little endian bytes)
static const int64 ED25519_L[32] = {
    0xED, 0xD3, 0xF5, 0x5C, 0x1A, 0x63, 0x12, 0x58, 0xD6, 0x9C, 0xF7, 0xA2, 0xDE, 0xF9, 0xDE, 0x14,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10,
};

static inline
void ed25519_fe_copy(x25519_fe o, const x25519_fe a) NO_EXCEPT
{
    for (int32 i = 0; i < 5; ++i) {
        o[i] = a[i];
    }
}

static inline
void ed25519_fe_set(x25519_fe o, uint64 value) NO_EXCEPT
{
    o[0] = value;
    for (int32 i = 1; i < 5; ++i) {
        o[i] = 0;
    }
}

/**
 * Lowest bit of the canonical value (the "sign" of x)
 */
static inline
byte ed25519_fe_parity(const x25519_fe a) NO_EXCEPT
{
    byte d[32];
    x25519_pack(d, a);

    return d[0] & 1;
}

static inline
bool ed25519_fe_equals(const x25519_fe a, const x25519_fe b) NO_EXCEPT
{
    byte c[32];
    byte d[32];
    x25519_pack(c, a);
    x25519_pack(d, b);

    return ct_memcmp(c, d, 32);
}

/**
 * o = i^((p - 5) / 8), needed for the square root of the point decompression
 */
static inline
void ed25519_fe_pow2523(x25519_fe o, const x25519_fe i) NO_EXCEPT
{
    x25519_fe c;
    ed25519_fe_copy(c, i);

    for (int32 a = 250; a >= 0; --a) {
        x25519_square(c, c);
        if (a != 1) {
            x25519_mul(c, c, i);
        }
    }

    ed25519_fe_copy(o, c);
}

/**
 * p = p + q
 */
static inline
void ed25519_point_add(ed25519_point p, ed25519_point q) NO_EXCEPT
{
    x25519_fe a;
    x25519_fe b;
    x25519_fe c;
    x25519_fe d;
    x25519_fe t;
    x25519_fe e;
    x25519_fe f;
    x25519_fe g;
    x25519_fe h;

    x25519_sub(a, p[1], p[0]);
    x25519_sub(t, q[1], q[0]);
    x25519_mul(a, a, t);
    x25519_add(b, p[0], p[1]);
    x25519_add(t, q[0], q[1]);
    x25519_mul(b, b, t);
    x25519_mul(c, p[3], q[3]);
    x25519_mul(c, c, ED25519_D2);
    x25519_mul(d, p[2], q[2]);
    x25519_add(d, d, d);
    x25519_sub(e, b, a);
    x25519_sub(f, d, c);
    x25519_add(g, d, c);
    x25519_add(h, b, a);

    x25519_mul(p[0], e, f);
    x25519_mul(p[1], h, g);
    x25519_mul(p[2], g, f);
    x25519_mul(p[3], e, h);
}

/**
 * Swaps p and q if b == 1 (constant time)
 */
static inline
void ed25519_point_select(ed25519_point p, ed25519_point q, byte b) NO_EXCEPT
{
    for (int32 i = 0; i < 4; ++i) {
        x25519_select(p[i], q[i], b);
    }
}

/**
 * Compressed form: y with the parity of x in the top bit
 */
static inline
void ed25519_point_pack(byte r[32], ed25519_point p) NO_EXCEPT
{
    x25519_fe tx;
    x25519_fe ty;
    x25519_fe zi;

    x25519_invert(zi, p[2]);
    x25519_mul(tx, p[0], zi);
    x25519_mul(ty, p[1], zi);
    x25519_pack(r, ty);
    r[31] ^= (byte) (ed25519_fe_parity(tx) << 7);
}

/**
 * p = s * q (constant time ladder, q is modified)
 */
static inline
void ed25519_scalar_mult(ed25519_point p, ed25519_point q, const byte s[32]) NO_EXCEPT
{
    ed25519_fe_set(p[0], 0);
    ed25519_fe_set(p[1], 1);
    ed25519_fe_set(p[2], 1);
    ed25519_fe_set(p[3], 0);

    for (int32 i = 255; i >= 0; --i) {
        const byte b = (s[i / 8] >> (i & 7)) & 1;

        ed25519_point_select(p, q, b);
        ed25519_point_add(q, p);
        ed25519_point_add(p, p);
        ed25519_point_select(p, q, b);
    }
}

/**
 * p = s * B
 */
static inline
void ed25519_scalar_base(ed25519_point p, const byte s[32]) NO_EXCEPT
{
    ed25519_point q;
    ed25519_fe_copy(q[0], ED25519_BASE_X);
    ed25519_fe_copy(q[1], ED25519_BASE_Y);
    ed25519_fe_set(q[2], 1);
    x25519_mul(q[3], ED25519_BASE_X, ED25519_BASE_Y);

    ed25519_scalar_mult(p, q, s);
}

/**
 * r = x mod L (x is a 512 bit number in 64 limbs of 8 bits, it's destroyed)
 */
static inline
void ed25519_mod_l(byte r[32], int64 x[64]) NO_EXCEPT
{
    for (int32 i = 63; i >= 32; --i) {
        int64 carry = 0;
        int32 j;

        for (j = i - 32; j < i - 12; ++j) {
            x[j] += carry - 16 * x[i] * ED25519_L[j - (i - 32)];
            carry = (x[j] + 128) >> 8;
            x[j] -= carry * 256;
        }

        x[j] += carry;
        x[i] = 0;
    }

    int64 carry = 0;
    for (int32 j = 0; j < 32; ++j) {
        x[j] += carry - (x[31] >> 4) * ED25519_L[j];
        carry = x[j] >> 8;
        x[j] &= 255;
    }

    for (int32 j = 0; j < 32; ++j) {
        x[j] -= carry * ED25519_L[j];
    }

    for (int32 i = 0; i < 32; ++i) {
        x[i + 1] += x[i] >> 8;
        r[i] = (byte) (x[i] & 255);
    }
}

/**
 * Reduces a 64 byte hash mod L (in place, the result are the first 32 bytes)
 */
static inline
void ed25519_reduce(byte r[64]) NO_EXCEPT
{
    int64 x[64];
    for (int32 i = 0; i < 64; ++i) {
        x[i] = (int64) r[i];
        r[i] = 0;
    }

    ed25519_mod_l(r, x);
}

/**
 * Decompresses a public key into -A (the verification needs the negated point)
 *
 * @return bool False if the bytes are not a point on the curve
 */
static inline
bool ed25519_point_unpack_negative(ed25519_point r, const byte p[32]) NO_EXCEPT
{
    x25519_fe t;
    x25519_fe chk;
    x25519_fe num;
    x25519_fe den;
    x25519_fe den2;
    x25519_fe den4;
    x25519_fe den6;

    ed25519_fe_set(r[2], 1);
    x25519_unpack(r[1], p);

    // x^2 = (y^2 - 1) / (d * y^2 + 1)
    x25519_square(num, r[1]);
    x25519_mul(den, num, ED25519_D);
    x25519_sub(num, num, r[2]);
    x25519_add(den, r[2], den);

    x25519_square(den2, den);
    x25519_square(den4, den2);
    x25519_mul(den6, den4, den2);
    x25519_mul(t, den6, num);
    x25519_mul(t, t, den);

    ed25519_fe_pow2523(t, t);
    x25519_mul(t, t, num);
    x25519_mul(t, t, den);
    x25519_mul(t, t, den);
    x25519_mul(r[0], t, den);

    x25519_square(chk, r[0]);
    x25519_mul(chk, chk, den);
    if (!ed25519_fe_equals(chk, num)) {
        x25519_mul(r[0], r[0], ED25519_SQRT_M1);
    }

    x25519_square(chk, r[0]);
    x25519_mul(chk, chk, den);
    if (!ed25519_fe_equals(chk, num)) {
        return false;
    }

    if (ed25519_fe_parity(r[0]) == (p[31] >> 7)) {
        x25519_fe zero;
        ed25519_fe_set(zero, 0);
        x25519_sub(r[0], zero, r[0]);
    }

    x25519_mul(r[3], r[0], r[1]);

    return true;
}

/**
 * Secret scalar and nonce prefix of a seed
 */
static inline
void ed25519_expand_seed(byte expanded[SHA512_DIGEST_SIZE], const byte seed[ED25519_SEED_SIZE]) NO_EXCEPT
{
    sha512_hash(seed, ED25519_SEED_SIZE, expanded);

    // Clamping (RFC 8032 5.1.5)
    expanded[0] &= 248;
    expanded[31] &= 127;
    expanded[31] |= 64;
}

/**
 * Computes the public key of a seed
 *
 * @param byte*       public_key Output public key (ED25519_PUBLIC_KEY_SIZE bytes)
 * @param const byte* seed       Private key (ED25519_SEED_SIZE random bytes)
 */
inline
void ed25519_public_key(byte public_key[ED25519_PUBLIC_KEY_SIZE], const byte seed[ED25519_SEED_SIZE]) NO_EXCEPT
{
    byte expanded[SHA512_DIGEST_SIZE];
    ed25519_expand_seed(expanded, seed);

    ed25519_point p;
    ed25519_scalar_base(p, expanded);
    ed25519_point_pack(public_key, p);

    ct_memzero(expanded, sizeof(expanded));
}

/**
 * Signs a message
 *
 * @param byte*       signature  Output signature (ED25519_SIGNATURE_SIZE bytes)
 * @param const byte* message    Message
 * @param size_t      length     Message length
 * @param const byte* seed       Private key
 * @param const byte* public_key Public key of the seed from ed25519_public_key() (passed in so it isn't computed again)
 */
inline
void ed25519_sign(
    byte signature[ED25519_SIGNATURE_SIZE],
    const byte* const __restrict message,
    size_t length,
    const byte seed[ED25519_SEED_SIZE],
    const byte public_key[ED25519_PUBLIC_KEY_SIZE]
) NO_EXCEPT
{
    byte expanded[SHA512_DIGEST_SIZE];
    ed25519_expand_seed(expanded, seed);

    // r = H(prefix | message) mod L, deterministic nonce
    byte r[SHA512_DIGEST_SIZE];
    Sha512Context ctx;
    sha512_init(&ctx);
    sha512_update(&ctx, expanded + 32, 32);
    sha512_update(&ctx, message, length);
    sha512_final(&ctx, r);
    ed25519_reduce(r);

    // R = r * B
    ed25519_point p;
    ed25519_scalar_base(p, r);
    ed25519_point_pack(signature, p);

    // h = H(R | A | message) mod L
    byte h[SHA512_DIGEST_SIZE];
    sha512_init(&ctx);
    sha512_update(&ctx, signature, 32);
    sha512_update(&ctx, public_key, ED25519_PUBLIC_KEY_SIZE);
    sha512_update(&ctx, message, length);
    sha512_final(&ctx, h);
    ed25519_reduce(h);

    // S = r + h * a mod L
    int64 x[64];
    for (int32 i = 0; i < 64; ++i) {
        x[i] = 0;
    }

    for (int32 i = 0; i < 32; ++i) {
        x[i] = (int64) r[i];
    }

    for (int32 i = 0; i < 32; ++i) {
        for (int32 j = 0; j < 32; ++j) {
            x[i + j] += (int64) h[i] * (int64) expanded[j];
        }
    }

    ed25519_mod_l(signature + 32, x);

    ct_memzero(expanded, sizeof(expanded));
    ct_memzero(r, sizeof(r));
    ct_memzero(x, sizeof(x));
    ct_memzero(&ctx, sizeof(ctx));
}

/**
 * Verifies a signature
 *
 * @param const byte* signature  Signature (ED25519_SIGNATURE_SIZE bytes)
 * @param const byte* message    Message
 * @param size_t      length     Message length
 * @param const byte* public_key Public key of the signer
 *
 * @return bool True if the signature is valid
 */
inline
bool ed25519_verify(
    const byte signature[ED25519_SIGNATURE_SIZE],
    const byte* const __restrict message,
    size_t length,
    const byte public_key[ED25519_PUBLIC_KEY_SIZE]
) NO_EXCEPT
{
    // S must be canonical (S < L), otherwise S + L would be a second valid signature
    for (int32 i = 31; i >= 0; --i) {
        const int64 s = signature[32 + i];
        if (s < ED25519_L[i]) {
            break;
        }

        if (s > ED25519_L[i] || i == 0) {
            return false;
        }
    }

    ed25519_point q;
    if (!ed25519_point_unpack_negative(q, public_key)) {
        return false;
    }

    // h = H(R | A | message) mod L
    byte h[SHA512_DIGEST_SIZE];
    Sha512Context ctx;
    sha512_init(&ctx);
    sha512_update(&ctx, signature, 32);
    sha512_update(&ctx, public_key, ED25519_PUBLIC_KEY_SIZE);
    sha512_update(&ctx, message, length);
    sha512_final(&ctx, h);
    ed25519_reduce(h);

    // S * B - h * A must be R
    ed25519_point p;
    ed25519_scalar_mult(p, q, h);

    ed25519_point s_b;
    ed25519_scalar_base(s_b, signature + 32);
    ed25519_point_add(p, s_b);

    byte r[32];
    ed25519_point_pack(r, p);

    return ct_memcmp(r, signature, 32);
}

#endif
