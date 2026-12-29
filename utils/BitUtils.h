/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_UTILS_BIT_H
#define COMS_UTILS_BIT_H

#include <math.h>
#include "../stdlib/Stdlib.h"

struct BitWalk {
    byte* pos;
    uint32 bit_pos;
};

inline
void bits_walk(BitWalk* stream, uint32 bits_to_walk) NO_EXCEPT
{
    stream->bit_pos += bits_to_walk;
    stream->pos += stream->bit_pos >> div_pow2(8);
    stream->bit_pos = MODULO_2(stream->bit_pos, 8);
}

inline
void bits_flush(BitWalk* stream) NO_EXCEPT
{
    if (stream->bit_pos > 0) {
        stream->bit_pos = 0;
        ++stream->pos;
    }
}

inline
uint8 bits_consume_8(BitWalk* stream, uint32 bits_to_consume)
{
    uint8 result;

    uint32 remaining = 8 - stream->bit_pos;
    uint32 range_1 = bits_to_consume >= remaining
        ? remaining
        : bits_to_consume;

    result = (*stream->pos >> (remaining - range_1)) & ((1 << range_1) - 1);
    stream->bit_pos += range_1;

    if (bits_to_consume < remaining) {
        return result;
    }

    ++stream->pos;
    stream->bit_pos = 0;
    bits_to_consume -= range_1;

    /*
    uint32 full_bytes = bits_to_consume >> div_pow2(8);
    if (full_bytes > 0) {
        for (int i = 0; i < full_bytes; ++i) {
            result = (result << 8) | *stream->pos;

            ++stream->pos;
        }
    }
    */

    if (bits_to_consume == 0) {
        return result;
    }

    stream->bit_pos += bits_to_consume;

    return (result << bits_to_consume) | ((*stream->pos >> (8 - bits_to_consume)) & ((1 << bits_to_consume) - 1));
}

inline
uint16 bits_consume_16(BitWalk* stream, uint32 bits_to_consume)
{
    uint16 result;

    uint32 remaining = 8 - stream->bit_pos;
    uint32 range_1 = bits_to_consume >= remaining
        ? remaining
        : bits_to_consume;

    result = (*stream->pos >> (remaining - range_1)) & ((1 << range_1) - 1);
    stream->bit_pos += range_1;

    if (bits_to_consume < remaining) {
        return result;
    }

    ++stream->pos;
    stream->bit_pos = 0;
    bits_to_consume -= range_1;

    uint32 full_bytes = bits_to_consume >> div_pow2(8);
    if (full_bytes > 0) {
        for (uint32 i = 0; i < full_bytes; ++i) {
            result = (result << 8) | *stream->pos;

            ++stream->pos;
        }
    }

    uint32 range_2 = bits_to_consume - full_bytes * 8;
    if (range_2 == 0) {
        return result;
    }

    stream->bit_pos += range_2;

    return (result << range_2) | ((*stream->pos >> (8 - range_2)) & ((1 << range_2) - 1));
}

inline
uint32 bits_consume_32(BitWalk* stream, uint32 bits_to_consume)
{
    uint32 result;

    uint32 remaining = 8 - stream->bit_pos;
    uint32 range_1 = bits_to_consume >= remaining
        ? remaining
        : bits_to_consume;

    result = (*stream->pos >> (remaining - range_1)) & ((1 << range_1) - 1);
    stream->bit_pos += range_1;

    if (bits_to_consume < remaining) {
        return result;
    }

    ++stream->pos;
    stream->bit_pos = 0;
    bits_to_consume -= range_1;

    uint32 full_bytes = bits_to_consume >> div_pow2(8);
    if (full_bytes > 0) {
        for (uint32 i = 0; i < full_bytes; ++i) {
            result = (result << 8) | *stream->pos;

            ++stream->pos;
        }
    }

    uint32 range_2 = bits_to_consume - full_bytes * 8;
    if (range_2 == 0) {
        return result;
    }

    stream->bit_pos += range_2;

    return (result << range_2) | ((*stream->pos >> (8 - range_2)) & ((1 << range_2) - 1));
}

inline
uint64 bits_consume_64(BitWalk* stream, uint32 bits_to_consume)
{
    uint64 result;

    uint32 remaining = 8 - stream->bit_pos;
    uint32 range_1 = bits_to_consume >= remaining
        ? remaining
        : bits_to_consume;

    result = (*stream->pos >> (remaining - range_1)) & ((1 << range_1) - 1);
    stream->bit_pos += range_1;

    if (bits_to_consume < remaining) {
        return result;
    }

    ++stream->pos;
    stream->bit_pos = 0;
    bits_to_consume -= range_1;

    uint32 full_bytes = bits_to_consume >> div_pow2(8);
    if (full_bytes > 0) {
        for (uint32 i = 0; i < full_bytes; ++i) {
            result = (result << 8) | *stream->pos;

            ++stream->pos;
        }
    }

    uint32 range_2 = bits_to_consume - full_bytes * 8;
    if (range_2 == 0) {
        return result;
    }

    stream->bit_pos += range_2;

    return (result << range_2) | ((*stream->pos >> (8 - range_2)) & ((1 << range_2) - 1));
}

uint8 bits_peek_8(BitWalk* stream, uint32 bits_to_consume) {
    byte* pos = stream->pos;
    uint32 bit_pos = stream->bit_pos;

    uint8 bits = bits_consume_8(stream, bits_to_consume);

    stream->pos = pos;
    stream->bit_pos = bit_pos;

    return bits;
}

uint16 bits_peek_16(BitWalk* stream, uint32 bits_to_consume) {
    byte* pos = stream->pos;
    uint32 bit_pos = stream->bit_pos;

    uint16 bits = bits_consume_16(stream, bits_to_consume);

    stream->pos = pos;
    stream->bit_pos = bit_pos;

    return bits;
}

uint32 bits_peek_32(BitWalk* stream, uint32 bits_to_consume) {
    byte* pos = stream->pos;
    uint32 bit_pos = stream->bit_pos;

    uint32 bits = bits_consume_32(stream, bits_to_consume);

    stream->pos = pos;
    stream->bit_pos = bit_pos;

    return bits;
}

uint64 bits_peek_64(BitWalk* stream, uint32 bits_to_consume) {
    byte* pos = stream->pos;
    uint32 bit_pos = stream->bit_pos;

    uint64 bits = bits_consume_64(stream, bits_to_consume);

    stream->pos = pos;
    stream->bit_pos = bit_pos;

    return bits;
}

CONSTEXPR inline
int32 first_set_bit_r2l(int32 value) NO_EXCEPT
{
    if (value == 0) {
        return 0;
    }

    int32 index = 1;
    while (value) {
        if (value & 1) {
            return index;
        }

        value >>= 1;
        ++index;
    }

    return 0;
}

CONSTEXPR inline
int32 first_set_bit_r2l(int64 value) NO_EXCEPT
{
    if (value == 0) {
        return 0;
    }

    int32 index = 1;
    while (value) {
        if (value & 1ULL) return index;
        value >>= 1;
        ++index;
    }

    return 0;
}

CONSTEXPR inline
int32 first_set_bit_l2r(int32 value) NO_EXCEPT
{
    if (value == 0) {
        return 0;
    }

    // This still maintains the correct bits
    uint32 u = (uint32) value;

    int32 index = 1;
    for (uint32 mask = 0x80000000u; mask != 0; mask >>= 1) {
        if (u & mask) {
            return index;
        }

        ++index;
    }

    return 0;
}

CONSTEXPR inline
int32 first_set_bit_l2r(int64 value) NO_EXCEPT
{
    if (value == 0) {
        return 0;
    }

    uint64 u = (uint64)value;
    int32 index = 1;

    uint64 mask = 0x8000000000000000ULL;

    while (mask != 0) {
        if (u & mask) {
            return index;
        }

        ++index;
        mask >>= 1;
    }

    return 0;
}

CONSTEXPR inline
uint32 bits_reverse(uint32 data, int32 count) NO_EXCEPT
{
    uint32 reversed = 0;
    for (int32 i = 0; i <= (count / 2); ++i) {
        uint32 inv = count - i - 1;
        reversed |= ((data >> i) & 0x1) << inv;
        reversed |= ((data >> inv) & 0x1) << i;
    }

    return reversed;
}

CONSTEXPR inline
uint64 bits_reverse(uint64 data, int32 count) NO_EXCEPT
{
    uint64 reversed = 0;
    for (int32 i = 0; i <= (count / 2); ++i) {
        int32 inv = count - i - 1;
        reversed |= ((data >> i) & 0x1ULL) << inv;
        reversed |= ((data >> inv) & 0x1ULL) << i;
    }

    return reversed;
}

static const byte BIT_COUNT_LOOKUP_TABLE[256] = {
    0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4,
    1, 2, 2, 3, 2, 3, 3, 4, 2, 3, 3, 4, 3, 4, 4, 5,
    1, 2, 2, 3, 2, 3, 3, 4, 2, 3, 3, 4, 3, 4, 4, 5,
    2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
    1, 2, 2, 3, 2, 3, 3, 4, 2, 3, 3, 4, 3, 4, 4, 5,
    2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
    2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
    3, 4, 4, 5, 4, 5, 5, 6, 4, 5, 5, 6, 5, 6, 6, 7,
    1, 2, 2, 3, 2, 3, 3, 4, 2, 3, 3, 4, 3, 4, 4, 5,
    2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
    2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
    3, 4, 4, 5, 4, 5, 5, 6, 4, 5, 5, 6, 5, 6, 6, 7,
    2, 3, 3, 4, 3, 4, 4, 5, 3, 4, 4, 5, 4, 5, 5, 6,
    3, 4, 4, 5, 4, 5, 5, 6, 4, 5, 5, 6, 5, 6, 6, 7,
    3, 4, 4, 5, 4, 5, 5, 6, 4, 5, 5, 6, 5, 6, 6, 7,
    4, 5, 5, 6, 5, 6, 6, 7, 5, 6, 6, 7, 6, 7, 7, 8
};

FORCE_INLINE
byte bits_count(uint64 data, bool use_abm = false) NO_EXCEPT
{
    if (use_abm) {
        return (byte) intrin_bits_count_64(data);
    } else { LIKELY
        return BIT_COUNT_LOOKUP_TABLE[data & 0xFF]
            + BIT_COUNT_LOOKUP_TABLE[(data >> 8) & 0xFF]
            + BIT_COUNT_LOOKUP_TABLE[(data >> 16) & 0xFF]
            + BIT_COUNT_LOOKUP_TABLE[(data >> 24) & 0xFF]
            + BIT_COUNT_LOOKUP_TABLE[(data >> 32) & 0xFF]
            + BIT_COUNT_LOOKUP_TABLE[(data >> 40) & 0xFF]
            + BIT_COUNT_LOOKUP_TABLE[(data >> 48) & 0xFF]
            + BIT_COUNT_LOOKUP_TABLE[(data >> 56) & 0xFF];
    }
}

FORCE_INLINE
byte bits_count(uint32 data, bool use_abm = false) NO_EXCEPT
{
    if (use_abm) UNLIKELY {
        return (byte) intrin_bits_count_32(data);
    } else { LIKELY
        return BIT_COUNT_LOOKUP_TABLE[data & 0xFF]
            + BIT_COUNT_LOOKUP_TABLE[(data >> 8) & 0xFF]
            + BIT_COUNT_LOOKUP_TABLE[(data >> 16) & 0xFF]
            + BIT_COUNT_LOOKUP_TABLE[(data >> 24) & 0xFF];
    }
}

CONSTEXPR FORCE_INLINE
byte bits_count(uint16 data) NO_EXCEPT
{
    return BIT_COUNT_LOOKUP_TABLE[data & 0xFF]
        + BIT_COUNT_LOOKUP_TABLE[(data >> 8) & 0xFF];
}

CONSTEXPR FORCE_INLINE
byte bits_count(uint8 data) NO_EXCEPT
{
    return BIT_COUNT_LOOKUP_TABLE[data];
}

/**
 * Writes the lowest bits of a value (MSB first, the counterpart of bits_consume_*)
 *
 * The written bits are cleared first, the rest of the current byte is not touched.
 *
 * @param BitWalk*  stream  Stream
 * @param uint32    value   Value
 * @param uint32    bits    Amount of bits (0 - 32)
 */
inline
void bits_write_32(BitWalk* stream, uint32 value, uint32 bits) NO_EXCEPT
{
    while (bits) {
        const uint32 remaining = 8 - stream->bit_pos;
        const uint32 take = bits < remaining ? bits : remaining;
        const uint32 shift = remaining - take;
        const byte mask = (byte) (((1U << take) - 1) << shift);
        const byte chunk = (byte) (((value >> (bits - take)) << shift) & mask);

        *stream->pos = (byte) ((*stream->pos & ~mask) | chunk);

        bits -= take;
        bits_walk(stream, take);
    }
}

inline
void bits_write_64(BitWalk* stream, uint64 value, uint32 bits) NO_EXCEPT
{
    if (bits > 32) {
        bits_write_32(stream, (uint32) (value >> 32), bits - 32);
        bits = 32;
    }

    bits_write_32(stream, (uint32) value, bits);
}

/**
 * Amount of bits to store any value in [0, range]
 */
CONSTEXPR FORCE_INLINE
uint32 bits_required(uint32 range) NO_EXCEPT
{
    return range ? 33 - (uint32) first_set_bit_l2r((int32) range) : 0;
}

FORCE_INLINE
uint32 bits_mask(uint32 bits) NO_EXCEPT
{
    return bits >= 32 ? 0xFFFFFFFF : ((1U << bits) - 1);
}

/**
 * Transposes a 32x32 bit matrix in place: bit j of rows[i] <-> bit i of rows[j]
 *
 * Swaps blocks of 16, 8, 4, 2, 1 bits (5 rounds of 16 swaps, Hacker's Delight 7-3 with bit 0 = column 0)
 *
 * @param uint32* rows Matrix (32 rows)
 *
 * @return void
 */
inline
void bits_transpose_32(uint32* const rows) NO_EXCEPT
{
    uint32 m = 0x0000FFFF;
    for (int32 j = 16; j != 0; j >>= 1, m ^= m << j) {
        // Rows k with bit j cleared, paired with row k + j
        for (int32 k = 0; k < 32; k = (k + j + 1) & ~j) {
            const uint32 t = ((rows[k] >> j) ^ rows[k + j]) & m;
            rows[k] ^= t << j;
            rows[k + j] ^= t;
        }
    }
}

/**
 * Bounded bit streams for untrusted data (e.g. network packets)
 *
 * BitWalk has no bounds, BitWriter/BitReader check every access against the
 * buffer size. A corrupted or malicious input only sets overflow, it never reads
 * or writes out of bounds.
 *
 * Bit order: MSB first like bits_consume_* (independent of the endianness).
 *
 * A message has an explicit write and read function, both list the fields in the
 * same order:
 *
 *      bool net_packet_write(BitWriter* const __restrict writer, const MyMessage* const __restrict msg) {
 *          bit_write_uint(writer, msg->level, 7);
 *          bit_write_f32_range(writer, msg->x, 0.0f, 32.0f, 12);
 *
 *          return !writer->overflow;
 *      }
 *
 *      bool net_packet_read(BitReader* const __restrict reader, MyMessage* const __restrict msg) {
 *          msg->level = (uint8) bit_read(reader, 7);
 *          msg->x = bit_read_f32_range(reader, 0.0f, 32.0f, 12);
 *
 *          return !reader->overflow;
 *      }
 *
 * overflow is sticky: after the first error every following call does nothing (reads
 * return 0), so the result only has to be checked once at the end. Every function
 * also returns false (not overflowed) for early outs.
 *
 * The writer fails for values that don't fit (a value is never silently truncated),
 * the reader validates ranges: invalid data sets overflow instead of producing values
 * outside of the declared range.
 */

struct BitWriter {
    BitWalk walk;

    byte* start;
    uint32 capacity;

    bool overflow;
};

struct BitReader {
    // Only read, BitWalk has no const variant
    BitWalk walk;

    const byte* start;
    uint32 size;

    // Read past the end or invalid data
    bool overflow;
};

// Writer
////////////////////////////////////////

inline
void bit_writer_init(BitWriter* const __restrict writer, byte* const __restrict data, uint32 capacity) NO_EXCEPT
{
    writer->walk.pos = data;
    writer->walk.bit_pos = 0;
    writer->start = data;
    writer->capacity = capacity;
    writer->overflow = false;
}

FORCE_INLINE
uint32 bit_writer_bits(const BitWriter* const writer) NO_EXCEPT
{
    return (uint32) (writer->walk.pos - writer->start) * 8 + writer->walk.bit_pos;
}

/**
 * @param uint32 value  Value (only the lowest bits are written)
 * @param uint32 bits   Amount of bits (0 - 32)
 */
inline
bool bit_write(BitWriter* const writer, uint32 value, uint32 bits) NO_EXCEPT
{
    ASSERT_TRUE(bits <= 32);

    if (writer->overflow || !bits) {
        return !writer->overflow;
    }

    if (bit_writer_bits(writer) + bits > writer->capacity * 8) {
        writer->overflow = true;

        return false;
    }

    bits_write_32(&writer->walk, value, bits);

    return true;
}

/**
 * Pads with 0 bits to the next byte boundary
 */
inline
bool bit_write_align(BitWriter* const writer) NO_EXCEPT
{
    if (writer->walk.bit_pos) {
        bit_write(writer, 0, 8 - writer->walk.bit_pos);
    }

    return !writer->overflow;
}

/**
 * Fixed amount of raw bytes (byte aligned)
 */
inline
bool bit_write_bytes(BitWriter* const __restrict writer, const byte* const __restrict data, uint32 size) NO_EXCEPT
{
    bit_write_align(writer);

    if (writer->overflow || !size) {
        return !writer->overflow;
    }

    if ((bit_writer_bits(writer) >> div_pow2(8)) + size > writer->capacity) {
        writer->overflow = true;

        return false;
    }

    memcpy(writer->walk.pos, data, size);
    writer->walk.pos += size;

    return true;
}

/**
 * Pads the last partial byte
 *
 * @return uint32 Size in bytes, 0 on overflow
 */
inline
uint32 bit_writer_flush(BitWriter* const writer) NO_EXCEPT
{
    bit_write_align(writer);

    return writer->overflow ? 0 : (uint32) (writer->walk.pos - writer->start);
}

// Reader
////////////////////////////////////////

inline
void bit_reader_init(BitReader* const __restrict reader, const byte* const __restrict data, uint32 size) NO_EXCEPT
{
    reader->walk.pos = (byte *) data;
    reader->walk.bit_pos = 0;
    reader->start = data;
    reader->size = size;
    reader->overflow = false;
}

FORCE_INLINE
uint32 bit_reader_bits(const BitReader* const reader) NO_EXCEPT
{
    return (uint32) (reader->walk.pos - reader->start) * 8 + reader->walk.bit_pos;
}

FORCE_INLINE
uint32 bit_reader_remaining(const BitReader* const reader) NO_EXCEPT
{
    return reader->size * 8 - bit_reader_bits(reader);
}

/**
 * @param uint32 bits Amount of bits (0 - 32)
 *
 * @return uint32 Value, 0 if the end was reached (overflow is set)
 */
inline
uint32 bit_read(BitReader* const reader, uint32 bits) NO_EXCEPT
{
    ASSERT_TRUE(bits <= 32);

    if (reader->overflow || !bits) {
        return 0;
    }

    if (bits > bit_reader_remaining(reader)) {
        reader->overflow = true;

        return 0;
    }

    return bits_consume_32(&reader->walk, bits);
}

/**
 * Skips the padding to the next byte boundary (the padding must be 0)
 */
inline
bool bit_read_align(BitReader* const reader) NO_EXCEPT
{
    if (reader->walk.bit_pos
        && bit_read(reader, 8 - reader->walk.bit_pos) != 0
    ) {
        reader->overflow = true;
    }

    return !reader->overflow;
}

/**
 * Fixed amount of raw bytes (byte aligned)
 */
inline
bool bit_read_bytes(BitReader* const __restrict reader, byte* const __restrict data, uint32 size) NO_EXCEPT
{
    bit_read_align(reader);

    if (reader->overflow || !size) {
        return !reader->overflow;
    }

    if (size * 8 > bit_reader_remaining(reader)) {
        reader->overflow = true;

        return false;
    }

    memcpy(data, reader->walk.pos, size);
    reader->walk.pos += size;

    return true;
}

// Quantization
////////////////////////////////////////
// @question Should this be moved to Helper.h

/**
 * Maps a float in [min, max] to an integer with the given amount of bits (values outside are clamped)
 */
inline
uint32 quantize_float(f32 value, f32 min, f32 max, uint32 bits) NO_EXCEPT
{
    const f64 steps = (f64) bits_mask(bits);

    f64 t = ((f64) value - min) / ((f64) max - min);
    t = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);

    return (uint32) (t * steps + 0.5);
}

inline
f32 dequantize_float(uint32 value, f32 min, f32 max, uint32 bits) NO_EXCEPT
{
    const f64 steps = (f64) bits_mask(bits);

    return (f32) ((f64) min + ((f64) value / steps) * ((f64) max - min));
}

/**
 * Max. error of a quantized value (half a step)
 */
FORCE_INLINE
f32 quantize_precision(f32 min, f32 max, uint32 bits) NO_EXCEPT
{
    return (f32) (((f64) max - min) / (f64) bits_mask(bits) * 0.5);
}

/**
 * Unsigned integer with a fixed amount of bits
 *
 * Fails if the value doesn't fit (a value is never silently truncated).
 * Reading is bit_read() (the value always fits into the bits).
 */
inline
bool bit_write_uint(BitWriter* const writer, uint32 value, uint32 bits) NO_EXCEPT
{
    if (bits < 32 && value > bits_mask(bits)) {
        writer->overflow = true;

        return false;
    }

    return bit_write(writer, value, bits);
}

/**
 * Integer in [min, max], only the bits for the range are used
 */
inline
bool bit_write_int_range(BitWriter* const writer, int64 value, int32 min, int32 max) NO_EXCEPT
{
    ASSERT_TRUE(min <= max);

    if (value < min || value > max) {
        writer->overflow = true;

        return false;
    }

    return bit_write(writer, (uint32) (value - min), bits_required((uint32) ((int64) max - min)));
}

/**
 * @return int32 Value, min if the data is invalid (overflow is set)
 */
inline
int32 bit_read_int_range(BitReader* const reader, int32 min, int32 max) NO_EXCEPT
{
    ASSERT_TRUE(min <= max);

    const uint32 range = (uint32) ((int64) max - min);
    const uint32 v = bit_read(reader, bits_required(range));

    // A corrupted value may use all bits of the field
    if (v > range) {
        reader->overflow = true;

        return min;
    }

    return (int32) ((int64) min + v);
}

inline
bool bit_write_u64(BitWriter* const writer, uint64 value) NO_EXCEPT
{
    bit_write(writer, (uint32) value, 32);

    return bit_write(writer, (uint32) (value >> 32), 32);
}

inline
uint64 bit_read_u64(BitReader* const reader) NO_EXCEPT
{
    const uint32 low = bit_read(reader, 32);
    const uint32 high = bit_read(reader, 32);

    return ((uint64) high << 32) | low;
}

/**
 * Float without precision loss (32 bits)
 */
inline
bool bit_write_f32(BitWriter* const writer, f32 value) NO_EXCEPT
{
    uint32 v;
    memcpy(&v, &value, sizeof(v));

    return bit_write(writer, v, 32);
}

inline
f32 bit_read_f32(BitReader* const reader) NO_EXCEPT
{
    const uint32 v = bit_read(reader, 32);

    f32 value;
    memcpy(&value, &v, sizeof(value));

    return value;
}

/**
 * Float in [min, max] quantized to the given amount of bits (values outside are clamped)
 *
 * Precision = (max - min) / (2^bits - 1), e.g. [0, 32] with 12 bits = 0.0078
 */
FORCE_INLINE
bool bit_write_f32_range(BitWriter* const writer, f32 value, f32 min, f32 max, uint32 bits) NO_EXCEPT
{
    return bit_write(writer, quantize_float(value, min, max, bits), bits);
}

FORCE_INLINE
f32 bit_read_f32_range(BitReader* const reader, f32 min, f32 max, uint32 bits) NO_EXCEPT
{
    return dequantize_float(bit_read(reader, bits), min, max, bits);
}

inline
bool bit_write_v3_range(BitWriter* const __restrict writer, const v3_f32* const __restrict value, f32 min, f32 max, uint32 bits) NO_EXCEPT
{
    bit_write_f32_range(writer, value->x, min, max, bits);
    bit_write_f32_range(writer, value->y, min, max, bits);

    return bit_write_f32_range(writer, value->z, min, max, bits);
}

inline
bool bit_read_v3_range(BitReader* const __restrict reader, v3_f32* const __restrict value, f32 min, f32 max, uint32 bits) NO_EXCEPT
{
    value->x = bit_read_f32_range(reader, min, max, bits);
    value->y = bit_read_f32_range(reader, min, max, bits);
    value->z = bit_read_f32_range(reader, min, max, bits);

    return !reader->overflow;
}

/**
 * Rotation ("smallest three"): the largest component is left out and reconstructed
 * (|q| = 1), the other three are in [-1/sqrt(2), 1/sqrt(2)].
 *
 * Size = 2 + 3 * bits, e.g. 9 bits -> 29 bits instead of 128
 */
#define BIT_QUATERNION_LIMIT 0.70710678f

inline
bool bit_write_quaternion(BitWriter* const __restrict writer, const quaternion* const __restrict value, uint32 bits) NO_EXCEPT
{
    f32 q[4] = {value->x, value->y, value->z, value->w};

    const f32 length = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (length > 0.0f) {
        for (int32 i = 0; i < 4; ++i) {
            q[i] /= length;
        }
    } else {
        q[3] = 1.0f;
    }

    uint32 largest = 0;
    for (uint32 i = 1; i < 4; ++i) {
        if (fabsf(q[i]) > fabsf(q[largest])) {
            largest = i;
        }
    }

    // q and -q are the same rotation -> the left out component is always positive
    const f32 sign = q[largest] < 0.0f ? -1.0f : 1.0f;

    bit_write(writer, largest, 2);

    for (uint32 i = 0; i < 4; ++i) {
        if (i != largest) {
            bit_write_f32_range(writer, q[i] * sign, -BIT_QUATERNION_LIMIT, BIT_QUATERNION_LIMIT, bits);
        }
    }

    return !writer->overflow;
}

inline
bool bit_read_quaternion(BitReader* const __restrict reader, quaternion* const __restrict value, uint32 bits) NO_EXCEPT
{
    const uint32 largest = bit_read(reader, 2);

    f32 others[3];
    for (int32 i = 0; i < 3; ++i) {
        others[i] = bit_read_f32_range(reader, -BIT_QUATERNION_LIMIT, BIT_QUATERNION_LIMIT, bits);
    }

    if (reader->overflow) {
        return false;
    }

    const f32 sum = others[0] * others[0] + others[1] * others[1] + others[2] * others[2];
    const f32 missing = sum < 1.0f ? sqrtf(1.0f - sum) : 0.0f;

    f32 q[4];
    int32 n = 0;
    for (uint32 i = 0; i < 4; ++i) {
        q[i] = i == largest ? missing : others[n++];
    }

    value->x = q[0];
    value->y = q[1];
    value->z = q[2];
    value->w = q[3];

    return true;
}

/**
 * Null terminated string in a fixed size field, only the used length is sent
 *
 * @param uint32 capacity Size of the field incl. the null terminator
 */
inline
bool bit_write_string(BitWriter* const __restrict writer, const char* const __restrict value, uint32 capacity) NO_EXCEPT
{
    ASSERT_TRUE(capacity > 0);

    uint32 length = 0;
    while (length < capacity && value[length]) {
        ++length;
    }

    // No null terminator
    if (length >= capacity) {
        writer->overflow = true;

        return false;
    }

    bit_write_int_range(writer, length, 0, (int32) capacity - 1);

    return bit_write_bytes(writer, (const byte *) value, length);
}

/**
 * The rest of the field is zero filled (also on invalid data)
 */
inline
bool bit_read_string(BitReader* const __restrict reader, char* const __restrict value, uint32 capacity) NO_EXCEPT
{
    ASSERT_TRUE(capacity > 0);

    const uint32 length = (uint32) bit_read_int_range(reader, 0, (int32) capacity - 1);
    if (!bit_read_bytes(reader, (byte *) value, length)) {
        memset(value, 0, capacity);

        return false;
    }

    memset(value + length, 0, capacity - length);

    return true;
}

/**
 * String in a fixed size field that doesn't need a null terminator (e.g. zero padded names), only the used length is sent
 *
 * @param uint32 capacity Characters of the field
 */
inline
bool bit_write_string_fixed(BitWriter* const __restrict writer, const char* const __restrict value, uint32 capacity) NO_EXCEPT
{
    uint32 length = 0;
    while (length < capacity && value[length]) {
        ++length;
    }

    bit_write_int_range(writer, length, 0, (int32) capacity);

    return bit_write_bytes(writer, (const byte *) value, length);
}

/**
 * The rest of the field is zero filled (also on invalid data)
 */
inline
bool bit_read_string_fixed(BitReader* const __restrict reader, char* const __restrict value, uint32 capacity) NO_EXCEPT
{
    const uint32 length = (uint32) bit_read_int_range(reader, 0, (int32) capacity);
    if (!bit_read_bytes(reader, (byte *) value, length)) {
        memset(value, 0, capacity);

        return false;
    }

    memset(value + length, 0, capacity - length);

    return true;
}

/**
 * String with an explicit length field (e.g. name + name_length), the length is sent once
 *
 * @param uint32 length   Length of the string (fails if > capacity)
 * @param uint32 capacity Characters of the string field
 */
inline
bool bit_write_string_length(BitWriter* const __restrict writer, const char* const __restrict value, uint32 length, uint32 capacity) NO_EXCEPT
{
    if (!bit_write_int_range(writer, length, 0, (int32) capacity)) {
        return false;
    }

    return bit_write_bytes(writer, (const byte *) value, length);
}

/**
 * The rest of the field is zero filled (also on invalid data)
 *
 * @return uint32 Length of the string, 0 on invalid data (overflow is set)
 */
inline
uint32 bit_read_string_length(BitReader* const __restrict reader, char* const __restrict value, uint32 capacity) NO_EXCEPT
{
    const uint32 length = (uint32) bit_read_int_range(reader, 0, (int32) capacity);
    if (!bit_read_bytes(reader, (byte *) value, length)) {
        memset(value, 0, capacity);

        return 0;
    }

    memset(value + length, 0, capacity - length);

    return length;
}

#if OMS_LITTLE_ENDIAN
    #define SWAP_ENDIAN_LITTLE_SIMD(val, result, count, steps) ((void)0)
    #define SWAP_ENDIAN_BIG_SIMD(val, result, count, steps) endian_swap((val), (result), (count), (steps))
#else
    #define SWAP_ENDIAN_LITTLE_SIMD(val, result, count, steps) endian_swap((val), (result), (count), (steps))
    #define SWAP_ENDIAN_BIG_SIMD(val, result, count, steps) ((void)0)
#endif

#endif