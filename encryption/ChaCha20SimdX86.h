/**
 * ChaCha20 key stream with AVX512/AVX2/SSE: 16/8/4 blocks (1024/512/256 bytes) in parallel
 *
 * Every vector holds the same state word of 16/8/4 consecutive blocks.
 * Included by ChaCha20Poly1305.h, use chacha20_xor().
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENCRYPTION_CHACHA20_SIMD_X86_H
#define COMS_ENCRYPTION_CHACHA20_SIMD_X86_H

#include <immintrin.h>
#include "../stdlib/Stdlib.h"
#include "../utils/ConstantTime.h"

#ifdef __AVX2__

FORCE_INLINE
void chacha20_quarter_round_avx2(__m256i x[16], int32 a, int32 b, int32 c, int32 d) NO_EXCEPT
{
    // Rotations by full bytes are a single shuffle
    const __m256i rotl_16 = _mm256_setr_epi8(
        2, 3, 0, 1, 6, 7, 4, 5, 10, 11, 8, 9, 14, 15, 12, 13,
        2, 3, 0, 1, 6, 7, 4, 5, 10, 11, 8, 9, 14, 15, 12, 13
    );
    const __m256i rotl_8 = _mm256_setr_epi8(
        3, 0, 1, 2, 7, 4, 5, 6, 11, 8, 9, 10, 15, 12, 13, 14,
        3, 0, 1, 2, 7, 4, 5, 6, 11, 8, 9, 10, 15, 12, 13, 14
    );

    x[a] = _mm256_add_epi32(x[a], x[b]);
    x[d] = _mm256_shuffle_epi8(_mm256_xor_si256(x[d], x[a]), rotl_16);

    x[c] = _mm256_add_epi32(x[c], x[d]);
    x[b] = _mm256_xor_si256(x[b], x[c]);
    x[b] = _mm256_or_si256(_mm256_slli_epi32(x[b], 12), _mm256_srli_epi32(x[b], 20));

    x[a] = _mm256_add_epi32(x[a], x[b]);
    x[d] = _mm256_shuffle_epi8(_mm256_xor_si256(x[d], x[a]), rotl_8);

    x[c] = _mm256_add_epi32(x[c], x[d]);
    x[b] = _mm256_xor_si256(x[b], x[c]);
    x[b] = _mm256_or_si256(_mm256_slli_epi32(x[b], 7), _mm256_srli_epi32(x[b], 25));
}

/**
 * Transposes 8 state words of 8 blocks: row i = 8 consecutive words of block i
 */
FORCE_INLINE
void chacha20_transpose_avx2(__m256i x[8]) NO_EXCEPT
{
    __m256i t[8];
    for (int32 i = 0; i < 8; i += 2) {
        t[i] = _mm256_unpacklo_epi32(x[i], x[i + 1]);
        t[i + 1] = _mm256_unpackhi_epi32(x[i], x[i + 1]);
    }

    __m256i u[8];
    for (int32 i = 0; i < 8; i += 4) {
        u[i] = _mm256_unpacklo_epi64(t[i], t[i + 2]);
        u[i + 1] = _mm256_unpackhi_epi64(t[i], t[i + 2]);
        u[i + 2] = _mm256_unpacklo_epi64(t[i + 1], t[i + 3]);
        u[i + 3] = _mm256_unpackhi_epi64(t[i + 1], t[i + 3]);
    }

    for (int32 i = 0; i < 4; ++i) {
        x[i] = _mm256_permute2x128_si256(u[i], u[i + 4], 0x20);
        x[i + 4] = _mm256_permute2x128_si256(u[i], u[i + 4], 0x31);
    }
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
void chacha20_xor_avx2(
    const byte key[CHACHA20_KEY_SIZE],
    uint32 counter,
    const byte nonce[CHACHA20_NONCE_SIZE],
    const byte* const in,
    byte* const out,
    size_t length
) NO_EXCEPT
{
    __m256i state[16];
    state[0] = _mm256_set1_epi32(0x61707865);
    state[1] = _mm256_set1_epi32(0x3320646e);
    state[2] = _mm256_set1_epi32(0x79622d32);
    state[3] = _mm256_set1_epi32(0x6b206574);

    // x86 is little endian, the words can be loaded directly
    int32 word;
    for (int32 i = 0; i < 8; ++i) {
        memcpy(&word, key + i * 4, sizeof(word));
        state[4 + i] = _mm256_set1_epi32(word);
    }

    state[12] = _mm256_add_epi32(_mm256_set1_epi32((int32) counter), _mm256_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7));

    for (int32 i = 0; i < 3; ++i) {
        memcpy(&word, nonce + i * 4, sizeof(word));
        state[13 + i] = _mm256_set1_epi32(word);
    }

    __m256i x[16];
    alignas(32) byte stream[8 * 64];

    size_t pos = 0;
    while (pos < length) {
        memcpy(x, state, sizeof(x));

        for (int32 i = 0; i < 10; ++i) {
            // Column rounds
            chacha20_quarter_round_avx2(x, 0, 4, 8, 12);
            chacha20_quarter_round_avx2(x, 1, 5, 9, 13);
            chacha20_quarter_round_avx2(x, 2, 6, 10, 14);
            chacha20_quarter_round_avx2(x, 3, 7, 11, 15);

            // Diagonal rounds
            chacha20_quarter_round_avx2(x, 0, 5, 10, 15);
            chacha20_quarter_round_avx2(x, 1, 6, 11, 12);
            chacha20_quarter_round_avx2(x, 2, 7, 8, 13);
            chacha20_quarter_round_avx2(x, 3, 4, 9, 14);
        }

        for (int32 i = 0; i < 16; ++i) {
            x[i] = _mm256_add_epi32(x[i], state[i]);
        }

        // First + second half of every block
        chacha20_transpose_avx2(x);
        chacha20_transpose_avx2(x + 8);

        for (int32 i = 0; i < 8; ++i) {
            _mm256_store_si256((__m256i *) (stream + i * 64), x[i]);
            _mm256_store_si256((__m256i *) (stream + i * 64 + 32), x[i + 8]);
        }

        const size_t chunk = length - pos < sizeof(stream) ? length - pos : sizeof(stream);

        size_t i = 0;
        for (; i + 32 <= chunk; i += 32) {
            _mm256_storeu_si256(
                (__m256i *) (out + pos + i),
                _mm256_xor_si256(
                    _mm256_loadu_si256((const __m256i *) (in + pos + i)),
                    _mm256_load_si256((const __m256i *) (stream + i))
                )
            );
        }

        for (; i < chunk; ++i) {
            out[pos + i] = (byte) (in[pos + i] ^ stream[i]);
        }

        pos += chunk;
        state[12] = _mm256_add_epi32(state[12], _mm256_set1_epi32(8));
    }

    ct_memzero(x, sizeof(x));
    ct_memzero(state, sizeof(state));
    ct_memzero(stream, sizeof(stream));
}

#endif

#ifdef __SSE4_2__

FORCE_INLINE
void chacha20_quarter_round_sse(__m128i x[16], int32 a, int32 b, int32 c, int32 d) NO_EXCEPT
{
    // Rotations by full bytes are a single shuffle
    const __m128i rotl_16 = _mm_setr_epi8(2, 3, 0, 1, 6, 7, 4, 5, 10, 11, 8, 9, 14, 15, 12, 13);
    const __m128i rotl_8 = _mm_setr_epi8(3, 0, 1, 2, 7, 4, 5, 6, 11, 8, 9, 10, 15, 12, 13, 14);

    x[a] = _mm_add_epi32(x[a], x[b]);
    x[d] = _mm_shuffle_epi8(_mm_xor_si128(x[d], x[a]), rotl_16);

    x[c] = _mm_add_epi32(x[c], x[d]);
    x[b] = _mm_xor_si128(x[b], x[c]);
    x[b] = _mm_or_si128(_mm_slli_epi32(x[b], 12), _mm_srli_epi32(x[b], 20));

    x[a] = _mm_add_epi32(x[a], x[b]);
    x[d] = _mm_shuffle_epi8(_mm_xor_si128(x[d], x[a]), rotl_8);

    x[c] = _mm_add_epi32(x[c], x[d]);
    x[b] = _mm_xor_si128(x[b], x[c]);
    x[b] = _mm_or_si128(_mm_slli_epi32(x[b], 7), _mm_srli_epi32(x[b], 25));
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
void chacha20_xor_sse(
    const byte key[CHACHA20_KEY_SIZE],
    uint32 counter,
    const byte nonce[CHACHA20_NONCE_SIZE],
    const byte* const in,
    byte* const out,
    size_t length
) NO_EXCEPT
{
    __m128i state[16];
    state[0] = _mm_set1_epi32(0x61707865);
    state[1] = _mm_set1_epi32(0x3320646e);
    state[2] = _mm_set1_epi32(0x79622d32);
    state[3] = _mm_set1_epi32(0x6b206574);

    // x86 is little endian, the words can be loaded directly
    int32 word;
    for (int32 i = 0; i < 8; ++i) {
        memcpy(&word, key + i * 4, sizeof(word));
        state[4 + i] = _mm_set1_epi32(word);
    }

    state[12] = _mm_add_epi32(_mm_set1_epi32((int32) counter), _mm_setr_epi32(0, 1, 2, 3));

    for (int32 i = 0; i < 3; ++i) {
        memcpy(&word, nonce + i * 4, sizeof(word));
        state[13 + i] = _mm_set1_epi32(word);
    }

    __m128i x[16];
    alignas(16) byte stream[4 * 64];

    size_t pos = 0;
    while (pos < length) {
        memcpy(x, state, sizeof(x));

        for (int32 i = 0; i < 10; ++i) {
            // Column rounds
            chacha20_quarter_round_sse(x, 0, 4, 8, 12);
            chacha20_quarter_round_sse(x, 1, 5, 9, 13);
            chacha20_quarter_round_sse(x, 2, 6, 10, 14);
            chacha20_quarter_round_sse(x, 3, 7, 11, 15);

            // Diagonal rounds
            chacha20_quarter_round_sse(x, 0, 5, 10, 15);
            chacha20_quarter_round_sse(x, 1, 6, 11, 12);
            chacha20_quarter_round_sse(x, 2, 7, 8, 13);
            chacha20_quarter_round_sse(x, 3, 4, 9, 14);
        }

        // Transpose: 4 words of 4 blocks -> 16 consecutive bytes per block
        for (int32 i = 0; i < 16; i += 4) {
            const __m128i a = _mm_add_epi32(x[i], state[i]);
            const __m128i b = _mm_add_epi32(x[i + 1], state[i + 1]);
            const __m128i c = _mm_add_epi32(x[i + 2], state[i + 2]);
            const __m128i d = _mm_add_epi32(x[i + 3], state[i + 3]);

            const __m128i ab_lo = _mm_unpacklo_epi32(a, b);
            const __m128i ab_hi = _mm_unpackhi_epi32(a, b);
            const __m128i cd_lo = _mm_unpacklo_epi32(c, d);
            const __m128i cd_hi = _mm_unpackhi_epi32(c, d);

            _mm_store_si128((__m128i *) (stream + i * 4), _mm_unpacklo_epi64(ab_lo, cd_lo));
            _mm_store_si128((__m128i *) (stream + 64 + i * 4), _mm_unpackhi_epi64(ab_lo, cd_lo));
            _mm_store_si128((__m128i *) (stream + 128 + i * 4), _mm_unpacklo_epi64(ab_hi, cd_hi));
            _mm_store_si128((__m128i *) (stream + 192 + i * 4), _mm_unpackhi_epi64(ab_hi, cd_hi));
        }

        const size_t chunk = length - pos < sizeof(stream) ? length - pos : sizeof(stream);

        size_t i = 0;
        for (; i + 16 <= chunk; i += 16) {
            _mm_storeu_si128(
                (__m128i *) (out + pos + i),
                _mm_xor_si128(
                    _mm_loadu_si128((const __m128i *) (in + pos + i)),
                    _mm_load_si128((const __m128i *) (stream + i))
                )
            );
        }

        for (; i < chunk; ++i) {
            out[pos + i] = (byte) (in[pos + i] ^ stream[i]);
        }

        pos += chunk;
        state[12] = _mm_add_epi32(state[12], _mm_set1_epi32(4));
    }

    ct_memzero(x, sizeof(x));
    ct_memzero(state, sizeof(state));
    ct_memzero(stream, sizeof(stream));
}

#endif

#ifdef __AVX512F__

FORCE_INLINE
void chacha20_quarter_round_avx512(__m512i x[16], int32 a, int32 b, int32 c, int32 d) NO_EXCEPT
{
    x[a] = _mm512_add_epi32(x[a], x[b]);
    x[d] = _mm512_rol_epi32(_mm512_xor_si512(x[d], x[a]), 16);

    x[c] = _mm512_add_epi32(x[c], x[d]);
    x[b] = _mm512_rol_epi32(_mm512_xor_si512(x[b], x[c]), 12);

    x[a] = _mm512_add_epi32(x[a], x[b]);
    x[d] = _mm512_rol_epi32(_mm512_xor_si512(x[d], x[a]), 8);

    x[c] = _mm512_add_epi32(x[c], x[d]);
    x[b] = _mm512_rol_epi32(_mm512_xor_si512(x[b], x[c]), 7);
}

/**
 * Encrypts/decrypts whole groups of 16 blocks with the ChaCha20 key stream
 *
 * in and out may be identical (in place), no alignment required.
 *
 * @param const byte*   key     Key (32 bytes)
 * @param uint32        counter Initial block counter
 * @param const byte*   nonce   Nonce (12 bytes)
 * @param const byte*   in      Input
 * @param byte*         out     Output
 * @param size_t        length  Amount of bytes, multiple of 1024
 */
inline
void chacha20_xor_avx512(
    const byte key[CHACHA20_KEY_SIZE],
    uint32 counter,
    const byte nonce[CHACHA20_NONCE_SIZE],
    const byte* const in,
    byte* const out,
    size_t length
) NO_EXCEPT
{
    ASSERT_STRICT(length % 1024 == 0);

    __m512i state[16];
    state[0] = _mm512_set1_epi32(0x61707865);
    state[1] = _mm512_set1_epi32(0x3320646e);
    state[2] = _mm512_set1_epi32(0x79622d32);
    state[3] = _mm512_set1_epi32(0x6b206574);

    // x86 is little endian, the words can be loaded directly
    int32 word;
    for (int32 i = 0; i < 8; ++i) {
        memcpy(&word, key + i * 4, sizeof(word));
        state[4 + i] = _mm512_set1_epi32(word);
    }

    state[12] = _mm512_add_epi32(
        _mm512_set1_epi32((int32) counter),
        _mm512_setr_epi32(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)
    );

    for (int32 i = 0; i < 3; ++i) {
        memcpy(&word, nonce + i * 4, sizeof(word));
        state[13 + i] = _mm512_set1_epi32(word);
    }

    __m512i x[16];
    __m512i t[16];

    for (size_t pos = 0; pos < length; pos += 1024) {
        memcpy(x, state, sizeof(x));

        for (int32 i = 0; i < 10; ++i) {
            // Column rounds
            chacha20_quarter_round_avx512(x, 0, 4, 8, 12);
            chacha20_quarter_round_avx512(x, 1, 5, 9, 13);
            chacha20_quarter_round_avx512(x, 2, 6, 10, 14);
            chacha20_quarter_round_avx512(x, 3, 7, 11, 15);

            // Diagonal rounds
            chacha20_quarter_round_avx512(x, 0, 5, 10, 15);
            chacha20_quarter_round_avx512(x, 1, 6, 11, 12);
            chacha20_quarter_round_avx512(x, 2, 7, 8, 13);
            chacha20_quarter_round_avx512(x, 3, 4, 9, 14);
        }

        // Transpose 1: t[i + k] = words i .. i + 3 of the blocks k, k + 4, k + 8, k + 12 (one block per 128 bit)
        for (int32 i = 0; i < 16; i += 4) {
            const __m512i a = _mm512_add_epi32(x[i], state[i]);
            const __m512i b = _mm512_add_epi32(x[i + 1], state[i + 1]);
            const __m512i c = _mm512_add_epi32(x[i + 2], state[i + 2]);
            const __m512i d = _mm512_add_epi32(x[i + 3], state[i + 3]);

            const __m512i ab_lo = _mm512_unpacklo_epi32(a, b);
            const __m512i ab_hi = _mm512_unpackhi_epi32(a, b);
            const __m512i cd_lo = _mm512_unpacklo_epi32(c, d);
            const __m512i cd_hi = _mm512_unpackhi_epi32(c, d);

            t[i] = _mm512_unpacklo_epi64(ab_lo, cd_lo);
            t[i + 1] = _mm512_unpackhi_epi64(ab_lo, cd_lo);
            t[i + 2] = _mm512_unpacklo_epi64(ab_hi, cd_hi);
            t[i + 3] = _mm512_unpackhi_epi64(ab_hi, cd_hi);
        }

        // Transpose 2: the 4 parts of every block (4 x 4 transpose of the 128 bit lanes)
        for (int32 k = 0; k < 4; ++k) {
            const __m512i ab_lo = _mm512_shuffle_i32x4(t[k], t[k + 4], 0x88);
            const __m512i ab_hi = _mm512_shuffle_i32x4(t[k], t[k + 4], 0xDD);
            const __m512i cd_lo = _mm512_shuffle_i32x4(t[k + 8], t[k + 12], 0x88);
            const __m512i cd_hi = _mm512_shuffle_i32x4(t[k + 8], t[k + 12], 0xDD);

            const __m512i blocks[4] = {
                _mm512_shuffle_i32x4(ab_lo, cd_lo, 0x88),
                _mm512_shuffle_i32x4(ab_hi, cd_hi, 0x88),
                _mm512_shuffle_i32x4(ab_lo, cd_lo, 0xDD),
                _mm512_shuffle_i32x4(ab_hi, cd_hi, 0xDD)
            };

            for (int32 b = 0; b < 4; ++b) {
                const size_t offset = pos + (size_t) (k + b * 4) * 64;
                _mm512_storeu_si512(
                    (void *) (out + offset),
                    _mm512_xor_si512(_mm512_loadu_si512((const void *) (in + offset)), blocks[b])
                );
            }
        }

        state[12] = _mm512_add_epi32(state[12], _mm512_set1_epi32(16));
    }

    ct_memzero(x, sizeof(x));
    ct_memzero(t, sizeof(t));
    ct_memzero(state, sizeof(state));
}

#endif

#endif
