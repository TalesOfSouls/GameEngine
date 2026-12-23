/**
 * ChaCha20 key stream with NEON: 4 blocks (256 bytes) in parallel
 *
 * Every vector holds the same state word of 4 consecutive blocks.
 * Included by ChaCha20Poly1305.h, use chacha20_xor().
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENCRYPTION_CHACHA20_SIMD_ARM_H
#define COMS_ENCRYPTION_CHACHA20_SIMD_ARM_H

#include "../stdlib/Stdlib.h"
#include "../utils/ConstantTime.h"

#ifdef __ARM_NEON

#include <arm_neon.h>

FORCE_INLINE
void chacha20_quarter_round_neon(uint32x4_t x[16], int32 a, int32 b, int32 c, int32 d) NO_EXCEPT
{
    x[a] = vaddq_u32(x[a], x[b]);
    x[d] = veorq_u32(x[d], x[a]);
    x[d] = vreinterpretq_u32_u16(vrev32q_u16(vreinterpretq_u16_u32(x[d])));

    // Rotation = shift left + insert of the bits shifted to the right
    x[c] = vaddq_u32(x[c], x[d]);
    uint32x4_t v = veorq_u32(x[b], x[c]);
    x[b] = vsriq_n_u32(vshlq_n_u32(v, 12), v, 20);

    x[a] = vaddq_u32(x[a], x[b]);
    v = veorq_u32(x[d], x[a]);
    x[d] = vsriq_n_u32(vshlq_n_u32(v, 8), v, 24);

    x[c] = vaddq_u32(x[c], x[d]);
    v = veorq_u32(x[b], x[c]);
    x[b] = vsriq_n_u32(vshlq_n_u32(v, 7), v, 25);
}

/**
 * Encrypts/decrypts with the ChaCha20 key stream, same result as the scalar version of chacha20_xor()
 *
 * in and out may be identical (in place), no alignment required.
 *
 * @param const byte*   key     Key (32 bytes)
 * @param uint32        counter Initial block counter
 * @param const byte*   nonce   Nonce (12 bytes)
 * @param const byte*   in      Input
 * @param byte*         out     Output
 * @param size_t        length  Amount of bytes
 */
inline
void chacha20_xor_neon(
    const byte key[CHACHA20_KEY_SIZE],
    uint32 counter,
    const byte nonce[CHACHA20_NONCE_SIZE],
    const byte* const in,
    byte* const out,
    size_t length
) NO_EXCEPT
{
    static const uint32 lanes[4] = { 0, 1, 2, 3 };

    uint32x4_t state[16];
    state[0] = vdupq_n_u32(0x61707865);
    state[1] = vdupq_n_u32(0x3320646e);
    state[2] = vdupq_n_u32(0x79622d32);
    state[3] = vdupq_n_u32(0x6b206574);

    for (int32 i = 0; i < 8; ++i) {
        state[4 + i] = vdupq_n_u32(chacha_load32_le(key + i * 4));
    }

    state[12] = vaddq_u32(vdupq_n_u32(counter), vld1q_u32(lanes));

    for (int32 i = 0; i < 3; ++i) {
        state[13 + i] = vdupq_n_u32(chacha_load32_le(nonce + i * 4));
    }

    uint32x4_t x[16];
    byte stream[4 * 64];

    size_t pos = 0;
    while (pos < length) {
        memcpy(x, state, sizeof(x));

        for (int32 i = 0; i < 10; ++i) {
            // Column rounds
            chacha20_quarter_round_neon(x, 0, 4, 8, 12);
            chacha20_quarter_round_neon(x, 1, 5, 9, 13);
            chacha20_quarter_round_neon(x, 2, 6, 10, 14);
            chacha20_quarter_round_neon(x, 3, 7, 11, 15);

            // Diagonal rounds
            chacha20_quarter_round_neon(x, 0, 5, 10, 15);
            chacha20_quarter_round_neon(x, 1, 6, 11, 12);
            chacha20_quarter_round_neon(x, 2, 7, 8, 13);
            chacha20_quarter_round_neon(x, 3, 4, 9, 14);
        }

        // Transpose: 4 words of 4 blocks -> 16 consecutive bytes per block
        for (int32 i = 0; i < 16; i += 4) {
            const uint32x4_t a = vaddq_u32(x[i], state[i]);
            const uint32x4_t b = vaddq_u32(x[i + 1], state[i + 1]);
            const uint32x4_t c = vaddq_u32(x[i + 2], state[i + 2]);
            const uint32x4_t d = vaddq_u32(x[i + 3], state[i + 3]);

            const uint64x2_t ab_lo = vreinterpretq_u64_u32(vzip1q_u32(a, b));
            const uint64x2_t ab_hi = vreinterpretq_u64_u32(vzip2q_u32(a, b));
            const uint64x2_t cd_lo = vreinterpretq_u64_u32(vzip1q_u32(c, d));
            const uint64x2_t cd_hi = vreinterpretq_u64_u32(vzip2q_u32(c, d));

            vst1q_u8(stream + i * 4, vreinterpretq_u8_u64(vzip1q_u64(ab_lo, cd_lo)));
            vst1q_u8(stream + 64 + i * 4, vreinterpretq_u8_u64(vzip2q_u64(ab_lo, cd_lo)));
            vst1q_u8(stream + 128 + i * 4, vreinterpretq_u8_u64(vzip1q_u64(ab_hi, cd_hi)));
            vst1q_u8(stream + 192 + i * 4, vreinterpretq_u8_u64(vzip2q_u64(ab_hi, cd_hi)));
        }

        const size_t chunk = length - pos < sizeof(stream) ? length - pos : sizeof(stream);

        size_t i = 0;
        for (; i + 16 <= chunk; i += 16) {
            vst1q_u8(out + pos + i, veorq_u8(vld1q_u8(in + pos + i), vld1q_u8(stream + i)));
        }

        for (; i < chunk; ++i) {
            out[pos + i] = (byte) (in[pos + i] ^ stream[i]);
        }

        pos += chunk;
        state[12] = vaddq_u32(state[12], vdupq_n_u32(4));
    }

    ct_memzero(x, sizeof(x));
    ct_memzero(state, sizeof(state));
    ct_memzero(stream, sizeof(stream));
}

#endif

#endif
