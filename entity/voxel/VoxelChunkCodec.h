/**
 * Binary encoding of one voxel chunk (CHUNK_SIZE^3 voxels)
 *
 * In memory a chunk is a dense array of type ids, index = x + z * CHUNK_SIZE + y * CHUNK_SIZE^2
 *. On disk:
 *
 *      Uniform chunks (all voxels have the same type, e.g. air above or stone below the surface) are not
 *      encoded at all, the region table stores the type.
 *
 *      Other chunks = column run length encoding (the terrain is mostly vertical columns), then LZ4:
 *          byte    encoding        VOXEL_CODEC_RLE_LZ4 or VOXEL_CODEC_RLE
 *          byte    palette_count   1..255
 *          uint16  palette[]       type ids (little endian, 16 bit -> the format supports more types than the renderer)
 *          uint32  rle_size        size of the run length stream
 *          byte    data[]          LZ4 block of the run length stream (or the stream itself)
 *
 *      Run length stream: one entry per column (z major, x minor), the voxels of a column from y = 0 upwards
 *          0x00                                   = same voxels as the previous column
 *          n (1..CHUNK_SIZE) + n * [palette index, length]
 *
 * A typical surface chunk is ~0.5 - 2 KB instead of 32 KB.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_CHUNK_CODEC_H
#define COMS_ENTITY_VOXEL_VOXEL_CHUNK_CODEC_H

#include "../../stdlib/Stdlib.h"
#include "../../compression/LZ4.h"
#include "SparseChunk.h"
#include "VoxelTypes.h"

#define VOXEL_CHUNK_VOXELS (CHUNK_SIZE * CHUNK_SIZE * CHUNK_SIZE)
#define VOXEL_CHUNK_COLUMNS (CHUNK_SIZE * CHUNK_SIZE)

enum VoxelCodecEncoding : byte {
    VOXEL_CODEC_NONE,
    VOXEL_CODEC_RLE_LZ4,
    VOXEL_CODEC_RLE,
};

// Max. size of the run length stream: every column has CHUNK_SIZE runs
#define VOXEL_CODEC_RLE_MAX (VOXEL_CHUNK_COLUMNS * (1 + 2 * CHUNK_SIZE))

// Max. size of an encoded chunk (header + palette + incompressible run length stream)
#define VOXEL_CODEC_MAX_SIZE (8 + 2 * 256 + VOXEL_CODEC_RLE_MAX + VOXEL_CODEC_RLE_MAX / 255 + 16)

// Scratch memory of the encoder/decoder
struct VoxelCodecScratch {
    byte rle[VOXEL_CODEC_RLE_MAX];
    uint32 lz_table[LZ4_FAST_HASH_SIZE];
};

/**
 * Returns the index of a voxel inside of a chunk
 *
 * @param int32 x Local x (0..CHUNK_SIZE-1)
 * @param int32 y Local y
 * @param int32 z Local z
 *
 * @return int32
 */
FORCE_INLINE
int32 voxel_index(int32 x, int32 y, int32 z) NO_EXCEPT
{
    return x + z * CHUNK_SIZE + y * CHUNK_SIZE * CHUNK_SIZE;
}

/**
 * Checks if all voxels of a chunk have the same type
 *
 * @param const uint8*  voxels  Chunk voxels
 * @param uint8*        type    Type of the voxels (only set if uniform)
 *
 * @return bool
 */
inline
bool voxel_chunk_uniform(const uint8* const __restrict voxels, uint8* const __restrict type) NO_EXCEPT
{
    const uint8 first = voxels[0];

    // 8 voxels at a time
    uint64 pattern = first;
    pattern |= pattern << 8;
    pattern |= pattern << 16;
    pattern |= pattern << 32;

    for (int32 i = 0; i < VOXEL_CHUNK_VOXELS; i += 8) {
        uint64 v;
        memcpy(&v, voxels + i, sizeof(v));
        if (v != pattern) {
            return false;
        }
    }

    *type = first;

    return true;
}

// Vectors have less than CHUNK_SIZE voxels per row otherwise
static_assert(CHUNK_SIZE == 32, "The SIMD paths expect 32 voxels per row");

/**
 * Differences of the columns of a slice (all voxels with the same z)
 *
 * AVX2 = one row (32 voxels) per vector, a wider vector would mix two slices.
 *
 * @param const uint8*  slice   First voxel of the slice (x = 0, y = 0)
 * @param uint32*       changes Per y: columns (bit x) whose voxel is different from the voxel below (y = 0: none)
 * @param int32         steps   Runtime SIMD step size, >= 8 = AVX2, >= 4 = SSE/NEON path
 *
 * @return uint32 Columns (bit x) that are different from the previous column (x - 1), bit 0 is always set
 */
inline
uint32 voxel_slice_changes(
    const uint8* const __restrict slice,
    uint32* const __restrict changes,
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    changes[0] = 0;

    #if defined(__ARM_NEON)
        if (steps >= 4) {
            static const uint8 bits[16] = { 1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128 };
            const uint8x16_t bit = vld1q_u8(bits);

            uint8x16_t below_lo = vld1q_u8(slice);
            uint8x16_t below_hi = vld1q_u8(slice + 16);
            uint8x16_t different_lo = vdupq_n_u8(0);
            uint8x16_t different_hi = vdupq_n_u8(0);

            for (int32 y = 0; y < CHUNK_SIZE; ++y) {
                const uint8x16_t lo = vld1q_u8(slice + y * CHUNK_SIZE * CHUNK_SIZE);
                const uint8x16_t hi = vld1q_u8(slice + y * CHUNK_SIZE * CHUNK_SIZE + 16);

                different_lo = vorrq_u8(different_lo, veorq_u8(lo, vextq_u8(lo, lo, 15)));
                different_hi = vorrq_u8(different_hi, veorq_u8(hi, vextq_u8(lo, hi, 15)));

                const uint8x16_t change_lo = vandq_u8(vtstq_u8(veorq_u8(lo, below_lo), vdupq_n_u8(0xFF)), bit);
                const uint8x16_t change_hi = vandq_u8(vtstq_u8(veorq_u8(hi, below_hi), vdupq_n_u8(0xFF)), bit);
                changes[y] = (uint32) vaddv_u8(vget_low_u8(change_lo))
                    | ((uint32) vaddv_u8(vget_high_u8(change_lo)) << 8)
                    | ((uint32) vaddv_u8(vget_low_u8(change_hi)) << 16)
                    | ((uint32) vaddv_u8(vget_high_u8(change_hi)) << 24);

                below_lo = lo;
                below_hi = hi;
            }

            different_lo = vandq_u8(vtstq_u8(different_lo, vdupq_n_u8(0xFF)), bit);
            different_hi = vandq_u8(vtstq_u8(different_hi, vdupq_n_u8(0xFF)), bit);

            return (uint32) vaddv_u8(vget_low_u8(different_lo))
                | ((uint32) vaddv_u8(vget_high_u8(different_lo)) << 8)
                | ((uint32) vaddv_u8(vget_low_u8(different_hi)) << 16)
                | ((uint32) vaddv_u8(vget_high_u8(different_hi)) << 24)
                | 1;
        }
    #else
        #if defined(__AVX2__)
            if (steps >= 8) {
                __m256i below = _mm256_loadu_si256((const __m256i *) slice);
                __m256i different = _mm256_setzero_si256();

                for (int32 y = 0; y < CHUNK_SIZE; ++y) {
                    const __m256i row = _mm256_loadu_si256((const __m256i *) (slice + y * CHUNK_SIZE * CHUNK_SIZE));

                    // Row moved by one voxel
                    const __m256i left = _mm256_alignr_epi8(row, _mm256_permute2x128_si256(row, row, 0x08), 15);
                    different = _mm256_or_si256(different, _mm256_xor_si256(row, left));

                    changes[y] = ~(uint32) _mm256_movemask_epi8(_mm256_cmpeq_epi8(row, below));
                    below = row;
                }

                return ~(uint32) _mm256_movemask_epi8(_mm256_cmpeq_epi8(different, _mm256_setzero_si256())) | 1;
            }
        #endif

        #if defined(__SSE4_2__)
            if (steps >= 4) {
                __m128i below_lo = _mm_loadu_si128((const __m128i *) slice);
                __m128i below_hi = _mm_loadu_si128((const __m128i *) (slice + 16));
                __m128i different_lo = _mm_setzero_si128();
                __m128i different_hi = _mm_setzero_si128();

                for (int32 y = 0; y < CHUNK_SIZE; ++y) {
                    const uint8* const row = slice + y * CHUNK_SIZE * CHUNK_SIZE;
                    const __m128i lo = _mm_loadu_si128((const __m128i *) row);
                    const __m128i hi = _mm_loadu_si128((const __m128i *) (row + 16));

                    // Row moved by one voxel
                    different_lo = _mm_or_si128(different_lo, _mm_xor_si128(lo, _mm_slli_si128(lo, 1)));
                    different_hi = _mm_or_si128(different_hi, _mm_xor_si128(hi, _mm_alignr_epi8(hi, lo, 15)));

                    changes[y] = ~((uint32) _mm_movemask_epi8(_mm_cmpeq_epi8(lo, below_lo))
                        | ((uint32) _mm_movemask_epi8(_mm_cmpeq_epi8(hi, below_hi)) << 16));
                    below_lo = lo;
                    below_hi = hi;
                }

                const __m128i zero = _mm_setzero_si128();

                return ~((uint32) _mm_movemask_epi8(_mm_cmpeq_epi8(different_lo, zero))
                    | ((uint32) _mm_movemask_epi8(_mm_cmpeq_epi8(different_hi, zero)) << 16)) | 1;
            }
        #endif
    #endif

    uint32 different = 1;
    for (int32 y = 0; y < CHUNK_SIZE; ++y) {
        const uint8* const row = slice + y * CHUNK_SIZE * CHUNK_SIZE;

        for (int32 x = 1; x < CHUNK_SIZE; ++x) {
            different |= (uint32) (row[x] != row[x - 1]) << x;
        }

        if (y > 0) {
            uint32 change = 0;
            for (int32 x = 0; x < CHUNK_SIZE; ++x) {
                change |= (uint32) (row[x] != row[x - CHUNK_SIZE * CHUNK_SIZE]) << x;
            }

            changes[y] = change;
        }
    }

    return different;
}

/**
 * Writes the columns of a slice (all voxels with the same z) into the chunk
 *
 * @param const uint8*  columns CHUNK_SIZE columns with CHUNK_SIZE voxels each (y = 0 upwards)
 * @param uint8*        slice   First voxel of the slice (x = 0, y = 0)
 * @param int32         steps   Runtime SIMD step size, >= 8 = AVX2, >= 4 = SSE/NEON path
 *
 * @return void
 */
inline
void voxel_slice_store(
    const uint8* const __restrict columns,
    uint8* const __restrict slice,
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    // 16 x 16 transpose: interleaving the first with the second half of the vectors 4 times
    #if defined(__ARM_NEON)
        if (steps >= 4) {
            for (int32 part = 0; part < 4; ++part) {
                const int32 x = (part & 1) * 16;
                const int32 y = (part >> 1) * 16;

                uint8x16_t v[2][16];
                for (int32 i = 0; i < 16; ++i) {
                    v[0][i] = vld1q_u8(columns + (x + i) * CHUNK_SIZE + y);
                }

                for (int32 stage = 0; stage < 4; ++stage) {
                    const uint8x16_t* const from = v[stage & 1];
                    uint8x16_t* const to = v[(stage & 1) ^ 1];
                    for (int32 i = 0; i < 8; ++i) {
                        to[i * 2] = vzip1q_u8(from[i], from[i + 8]);
                        to[i * 2 + 1] = vzip2q_u8(from[i], from[i + 8]);
                    }
                }

                for (int32 i = 0; i < 16; ++i) {
                    vst1q_u8(slice + (y + i) * CHUNK_SIZE * CHUNK_SIZE + x, v[0][i]);
                }
            }

            return;
        }
    #else
        #if defined(__AVX2__)
            if (steps >= 8) {
                // The lower lanes contain y = 0 .. 15, the upper ones y = 16 .. 31
                for (int32 x = 0; x < CHUNK_SIZE; x += 16) {
                    __m256i v[2][16];
                    for (int32 i = 0; i < 16; ++i) {
                        v[0][i] = _mm256_loadu_si256((const __m256i *) (columns + (x + i) * CHUNK_SIZE));
                    }

                    for (int32 stage = 0; stage < 4; ++stage) {
                        const __m256i* const from = v[stage & 1];
                        __m256i* const to = v[(stage & 1) ^ 1];
                        for (int32 i = 0; i < 8; ++i) {
                            to[i * 2] = _mm256_unpacklo_epi8(from[i], from[i + 8]);
                            to[i * 2 + 1] = _mm256_unpackhi_epi8(from[i], from[i + 8]);
                        }
                    }

                    for (int32 i = 0; i < 16; ++i) {
                        uint8* const row = slice + i * CHUNK_SIZE * CHUNK_SIZE + x;
                        _mm_storeu_si128((__m128i *) row, _mm256_castsi256_si128(v[0][i]));
                        _mm_storeu_si128(
                            (__m128i *) (row + 16 * CHUNK_SIZE * CHUNK_SIZE),
                            _mm256_extracti128_si256(v[0][i], 1)
                        );
                    }
                }

                return;
            }
        #endif

        #if defined(__SSE4_2__)
            if (steps >= 4) {
                for (int32 part = 0; part < 4; ++part) {
                    const int32 x = (part & 1) * 16;
                    const int32 y = (part >> 1) * 16;

                    __m128i v[2][16];
                    for (int32 i = 0; i < 16; ++i) {
                        v[0][i] = _mm_loadu_si128((const __m128i *) (columns + (x + i) * CHUNK_SIZE + y));
                    }

                    for (int32 stage = 0; stage < 4; ++stage) {
                        const __m128i* const from = v[stage & 1];
                        __m128i* const to = v[(stage & 1) ^ 1];
                        for (int32 i = 0; i < 8; ++i) {
                            to[i * 2] = _mm_unpacklo_epi8(from[i], from[i + 8]);
                            to[i * 2 + 1] = _mm_unpackhi_epi8(from[i], from[i + 8]);
                        }
                    }

                    for (int32 i = 0; i < 16; ++i) {
                        _mm_storeu_si128((__m128i *) (slice + (y + i) * CHUNK_SIZE * CHUNK_SIZE + x), v[0][i]);
                    }
                }

                return;
            }
        #endif
    #endif

    for (int32 y = 0; y < CHUNK_SIZE; ++y) {
        for (int32 x = 0; x < CHUNK_SIZE; ++x) {
            slice[y * CHUNK_SIZE * CHUNK_SIZE + x] = columns[x * CHUNK_SIZE + y];
        }
    }
}

/**
 * Encodes a chunk
 *
 * @param const uint8*          voxels  Chunk voxels
 * @param byte*                 out     Output (VOXEL_CODEC_MAX_SIZE bytes)
 * @param VoxelCodecScratch*    scratch Scratch memory
 * @param int32                 steps   Runtime SIMD step size (VoxelTerrainStorage::simd_steps)
 *
 * @return uint32 Encoded size
 */
inline
uint32 voxel_chunk_encode(
    const uint8* const __restrict voxels,
    byte* const __restrict out,
    VoxelCodecScratch* const __restrict scratch,
    int32 steps
) NO_EXCEPT
{
    // Palette: type id -> palette index
    int16 palette_index[256];
    memset(palette_index, -1, sizeof(palette_index));

    uint16 palette[256];
    int32 palette_count = 0;

    // Most blocks of 8 voxels only have the type of the previous voxel
    uint64 pattern = ~(uint64) voxels[0];
    for (int32 i = 0; i < VOXEL_CHUNK_VOXELS; i += 8) {
        uint64 block;
        memcpy(&block, voxels + i, sizeof(block));
        if (block == pattern) {
            continue;
        }

        for (int32 k = 0; k < 8; ++k) {
            const uint8 v = voxels[i + k];
            if (palette_index[v] < 0) {
                palette_index[v] = (int16) palette_count;
                palette[palette_count++] = v;
            }
        }

        pattern = voxels[i + 7] * 0x0101010101010101ULL;
    }

    // Run length stream
    uint32 rle_size = 0;
    byte* const rle = scratch->rle;

    for (int32 z = 0; z < CHUNK_SIZE; ++z) {
        const uint8* const slice = voxels + voxel_index(0, 0, z);

        uint32 changes[CHUNK_SIZE];
        uint32 different = voxel_slice_changes(slice, changes, steps);

        // The first column follows the last one of the previous slice
        if (z > 0) {
            const uint8* const last = slice - 1;
            int32 y = 0;
            while (y < CHUNK_SIZE
                && slice[y * CHUNK_SIZE * CHUNK_SIZE] == last[y * CHUNK_SIZE * CHUNK_SIZE]
            ) {
                ++y;
            }

            different &= ~(uint32) (y == CHUNK_SIZE);
        }

        // Only the heights at which one of the columns changes its type can start a run
        int32 change_y[CHUNK_SIZE];
        int32 change_count = 0;
        for (int32 y = 1; y < CHUNK_SIZE; ++y) {
            if (changes[y] & different) {
                change_y[change_count++] = y;
            }
        }

        for (int32 x = 0; x < CHUNK_SIZE; ++x) {
            if (!((different >> x) & 1)) {
                // Same as the previous column
                rle[rle_size++] = 0;
                continue;
            }

            byte* const column = rle + rle_size;
            uint32 size = 1;
            int32 start = 0;
            for (int32 i = 0; i < change_count; ++i) {
                const int32 y = change_y[i];
                if ((changes[y] >> x) & 1) {
                    column[size++] = (byte) palette_index[slice[start * CHUNK_SIZE * CHUNK_SIZE + x]];
                    column[size++] = (byte) (y - start);
                    start = y;
                }
            }

            column[size++] = (byte) palette_index[slice[start * CHUNK_SIZE * CHUNK_SIZE + x]];
            column[size++] = (byte) (CHUNK_SIZE - start);

            // Number of runs
            column[0] = (byte) (size >> div_pow2(2));
            rle_size += size;
        }
    }

    // Header
    uint32 pos = 0;
    out[pos++] = VOXEL_CODEC_RLE_LZ4;
    out[pos++] = (byte) palette_count;

    for (int32 i = 0; i < palette_count; ++i) {
        out[pos++] = (byte) (palette[i] & 0xFF);
        out[pos++] = (byte) (palette[i] >> 8);
    }

    out[pos++] = (byte) (rle_size & 0xFF);
    out[pos++] = (byte) ((rle_size >> 8) & 0xFF);
    out[pos++] = (byte) ((rle_size >> 16) & 0xFF);
    out[pos++] = (byte) ((rle_size >> 24) & 0xFF);

    // LZ4 only if it is smaller
    const uint32 compressed = lz4_encode_fast(
        rle, rle_size,
        out + pos, rle_size,
        scratch->lz_table
    );

    if (compressed && compressed < rle_size) {
        return pos + compressed;
    }

    out[0] = VOXEL_CODEC_RLE;
    memcpy(out + pos, rle, rle_size);

    return pos + rle_size;
}

/**
 * Decodes a chunk
 *
 * @param const byte*           in      Encoded chunk
 * @param uint32                size    Encoded size
 * @param uint8*                voxels  Output voxels
 * @param VoxelCodecScratch*    scratch Scratch memory
 * @param int32                 steps   Runtime SIMD step size (VoxelTerrainStorage::simd_steps)
 *
 * @return bool false if the data is corrupted (voxels are undefined)
 */
inline
bool voxel_chunk_decode(
    const byte* const __restrict in, uint32 size,
    uint8* const __restrict voxels,
    VoxelCodecScratch* const __restrict scratch,
    int32 steps
) NO_EXCEPT
{
    if (size < 6) {
        return false;
    }

    uint32 pos = 0;
    const byte encoding = in[pos++];
    const int32 palette_count = in[pos++];

    if ((encoding != VOXEL_CODEC_RLE_LZ4 && encoding != VOXEL_CODEC_RLE)
        || palette_count == 0
        || pos + palette_count * 2 + 4 > size
    ) {
        return false;
    }

    uint8 palette[256];
    for (int32 i = 0; i < palette_count; ++i) {
        const uint32 type = (uint32) in[pos] | ((uint32) in[pos + 1] << 8);
        pos += 2;

        // Unknown types (e.g. of a newer version) become air
        palette[i] = voxel_type_is_valid(type) ? (uint8) type : (uint8) VOXEL_AIR;
    }

    const uint32 rle_size = (uint32) in[pos]
        | ((uint32) in[pos + 1] << 8)
        | ((uint32) in[pos + 2] << 16)
        | ((uint32) in[pos + 3] << 24);
    pos += 4;

    if (rle_size > VOXEL_CODEC_RLE_MAX) {
        return false;
    }

    const byte* rle;
    if (encoding == VOXEL_CODEC_RLE_LZ4) {
        const int32 decoded = lz4_decode_safe(in + pos, size - pos, scratch->rle, VOXEL_CODEC_RLE_MAX);
        if (decoded != (int32) rle_size) {
            return false;
        }

        rle = scratch->rle;
    } else {
        if (pos + rle_size > size) {
            return false;
        }

        rle = in + pos;
    }

    // Columns of a slice, a run is written as a whole column (the next run overwrites the rest) -> space for one more
    alignas(32) uint8 columns[(CHUNK_SIZE + 1) * CHUNK_SIZE];
    const uint8* previous = NULL;
    uint32 r = 0;

    for (int32 z = 0; z < CHUNK_SIZE; ++z) {
        for (int32 x = 0; x < CHUNK_SIZE; ++x) {
            if (r >= rle_size) {
                return false;
            }

            uint8* const column = columns + x * CHUNK_SIZE;
            const int32 runs = rle[r++];

            if (runs == 0) {
                // Same as the previous column (x = 0: the last one of the previous slice)
                if (!previous) {
                    return false;
                }

                memcpy(column, previous, CHUNK_SIZE);
                previous = column;

                continue;
            }

            if (runs > CHUNK_SIZE || r + runs * 2 > rle_size) {
                return false;
            }

            int32 y = 0;
            for (int32 i = 0; i < runs; ++i) {
                const int32 index = rle[r++];
                const int32 length = rle[r++];

                if (index >= palette_count || length == 0 || y + length > CHUNK_SIZE) {
                    return false;
                }

                memset(column + y, palette[index], CHUNK_SIZE);
                y += length;
            }

            if (y != CHUNK_SIZE) {
                return false;
            }

            previous = column;
        }

        voxel_slice_store(columns, voxels + voxel_index(0, 0, z), steps);
    }

    return r == rle_size;
}

#endif
