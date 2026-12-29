/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENCODING_HEX_H
#define COMS_ENCODING_HEX_H

#include "../stdlib/Stdlib.h"

/**
 * Lowercase hexadecimal alphabet.
 *
 * Used for hex strings inside text protocols, configuration files and logs.
 * Binary protocols should prefer the raw bytes to avoid the 2x memory overhead.
 */
CONSTEXPR const char HEX_CHARS_LOWER[16] = {
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'a', 'b', 'c', 'd', 'e', 'f',
};

CONSTEXPR const char HEX_CHARS_UPPER[16] = {
    '0', '1', '2', '3', '4', '5', '6', '7',
    '8', '9', 'A', 'B', 'C', 'D', 'E', 'F',
};

/**
 * Convert a single hex character to its numeric value
 *
 * @param char c Character to convert
 *
 * @return int32 0-15 for a valid hex character, -1 otherwise
 */
CONSTEXPR FORCE_INLINE
int32 hex_char_to_int(char c) NO_EXCEPT
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    } else if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    } else if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }

    return -1;
}

/**
 * Check if a string only contains hex characters
 *
 * @param const char* src    String to check
 * @param size_t      length Amount of characters to check
 *
 * @return bool True if all characters are hex characters
 */
CONSTEXPR inline
bool hex_is_valid(const char* const __restrict src, size_t length) NO_EXCEPT
{
    if (!src || (length & 1)) {
        return false;
    }

    for (size_t i = 0; i < length; ++i) {
        if (hex_char_to_int(src[i]) < 0) {
            return false;
        }
    }

    return true;
}

/**
 * Encode one byte as 2 lowercase hex characters (no null terminator, e.g. for streaming output)
 *
 * @param byte value Byte
 * @param C*   dst   Destination (char or wchar_t), 2 characters
 */
template <typename C>
CONSTEXPR FORCE_INLINE
void hex_encode_byte(byte value, C* const dst) NO_EXCEPT
{
    dst[0] = (C) HEX_CHARS_LOWER[(value >> 4) & 0x0F];
    dst[1] = (C) HEX_CHARS_LOWER[value & 0x0F];
}

/**
 * Encode one byte as 2 uppercase hex characters (no null terminator, e.g. for streaming output)
 *
 * @param byte value Byte
 * @param C*   dst   Destination (char or wchar_t), 2 characters
 */
template <typename C>
CONSTEXPR FORCE_INLINE
void hex_encode_byte_upper(byte value, C* const dst) NO_EXCEPT
{
    dst[0] = (C) HEX_CHARS_UPPER[(value >> 4) & 0x0F];
    dst[1] = (C) HEX_CHARS_UPPER[value & 0x0F];
}

/**
 * Encode binary data as lowercase hex string
 *
 * The destination buffer must be at least 2 * length + 1 characters large
 * (the last character is the null terminator).
 *
 * @param const byte* src    Binary data
 * @param size_t      length Amount of bytes to encode
 * @param C*          dst    Destination buffer (char or wchar_t)
 *
 * @return int32 Amount of characters written (excluding the null terminator)
 */
template <typename C>
CONSTEXPR inline
int32 hex_encode(
    const byte* const __restrict src,
    size_t length,
    C* const __restrict dst
) NO_EXCEPT
{
    ASSERT_TRUE(src);
    ASSERT_TRUE(dst);

    for (size_t i = 0; i < length; ++i) {
        hex_encode_byte(src[i], dst + i * 2);
    }

    dst[length * 2] = (C) 0;

    return (int32) (length * 2);
}

/**
 * Encode binary data as uppercase hex string
 *
 * The destination buffer must be at least 2 * length + 1 characters large
 * (the last character is the null terminator).
 *
 * @param const byte* src    Binary data
 * @param size_t      length Amount of bytes to encode
 * @param C*          dst    Destination buffer (char or wchar_t)
 *
 * @return int32 Amount of characters written (excluding the null terminator)
 */
template <typename C>
CONSTEXPR inline
int32 hex_encode_upper(
    const byte* const __restrict src,
    size_t length,
    C* const __restrict dst
) NO_EXCEPT
{
    ASSERT_TRUE(src);
    ASSERT_TRUE(dst);

    for (size_t i = 0; i < length; ++i) {
        hex_encode_byte_upper(src[i], dst + i * 2);
    }

    dst[length * 2] = (C) 0;

    return (int32) (length * 2);
}

/**
 * Decode a hex string to binary data
 *
 * The destination buffer must be at least length / 2 bytes large.
 * The function does not write a null terminator since the result is binary.
 *
 * @param const char* src    Hex string
 * @param size_t      length Amount of characters to decode (must be even)
 * @param byte*       dst    Destination buffer
 *
 * @return int32 Amount of bytes written or -1 on invalid input
 */
CONSTEXPR inline
int32 hex_decode(
    const char* const __restrict src,
    size_t length,
    byte* const __restrict dst
) NO_EXCEPT
{
    ASSERT_TRUE(src);
    ASSERT_TRUE(dst);

    if (length & 1) {
        return -1;
    }

    for (size_t i = 0; i < length; i += 2) {
        const int32 high = hex_char_to_int(src[i]);
        const int32 low = hex_char_to_int(src[i + 1]);

        if (high < 0 || low < 0) {
            return -1;
        }

        dst[i >> div_pow2(2)] = (byte) ((high << 4) | low);
    }

    return (int32) (length >> div_pow2(2));
}

/**
 * Decode a null terminated hex string that must have an exact size (e.g. keys and secrets of a settings file)
 *
 * @param const char* src  Hex string
 * @param byte*       dst  Destination buffer (size bytes), the content is undefined if the function fails
 * @param size_t      size Amount of bytes the string must have
 *
 * @return bool False if the string has another size or invalid characters
 */
CONSTEXPR inline
bool hex_decode_exact(
    const char* const __restrict src,
    byte* const __restrict dst,
    size_t size
) NO_EXCEPT
{
    // A shorter string fails at its null terminator
    return hex_decode(src, size * 2, dst) == (int32) size && src[size * 2] == '\0';
}

/**
 * Integer as uppercase hex string without leading zeros (e.g. 0x0F -> "F")
 *
 * @param T     number  Integer
 * @param char* str     Output, 9 or 17 chars depending on the integer size
 *
 * @return int32 Length of the string
 */
template <typename T>
inline CONSTEXPR
int32 int_to_hex(T number, char* str) NO_EXCEPT
{
    int32 i = -1;
    uint64 n = (uint64) number;

    do {
        str[++i] = HEX_CHARS_UPPER[n & 0xF];
        n >>= 4;
    } while (n > 0);

    str[++i] = '\0';

    for (int32 j = 0, k = i - 1; j < k; ++j, --k) {
        const char temp = str[j];
        str[j] = str[k];
        str[k] = temp;
    }

    return i;
}

/**
 * Compile time version of int_to_hex()
 *
 * @param T number Integer
 *
 * @return constexpr_str<N> Hex string
 */
template <unsigned N, typename T>
CONSTEVAL constexpr_str<N> int_to_hex(T number)
{
    constexpr_str<N> result{};
    uint64 n = (uint64) number;

    int32 i = -1;

    do {
        result.data[++i] = HEX_CHARS_UPPER[n & 0xF];
        n >>= 4;
    } while (n > 0);

    result.data[++i] = '\0';

    for (int32 j = 0, k = i - 1; j < k; ++j, --k) {
        const char temp = result.data[j];
        result.data[j] = result.data[k];
        result.data[k] = temp;
    }

    return result;
}

#define CONSTINIT_INT_TO_HEX(name, value, length)                       \
    static CONSTEXPR auto name##_obj = int_to_hex<(length)>((value));   \
    CONSTEXPR const char* name = name##_obj.data;

/**
 * Parses a hex number, stops at the first character that isn't a hex character
 *
 * @param const char* hex Hex string (upper or lower case)
 *
 * @return int64 Value, 0 if the string doesn't start with a hex character
 */
inline CONSTEXPR
int64 hex_to_int(const char* hex) NO_EXCEPT
{
    int64 result = 0;

    for (int32 value = hex_char_to_int(*hex); value >= 0; value = hex_char_to_int(*++hex)) {
        result = (result << 4) | value;
    }

    return result;
}

/**
 * Checks if a string is a hex color ("#" followed by hex characters, e.g. "#FF8000FF")
 *
 * @param const char* str String
 *
 * @return bool True if it is a hex color
 */
inline CONSTEXPR
bool hex_is_color(const char* str) NO_EXCEPT
{
    if (str[0] != '#') {
        return false;
    }

    for (++str; *str; ++str) {
        if (hex_char_to_int(*str) < 0) {
            return false;
        }
    }

    return true;
}

/**
 * Parses a hex color (RRGGBBAA, the "#" is optional)
 *
 * @param v4_f32*     rgba Output color (0.0 - 1.0)
 * @param const char* hex  Hex color
 */
inline
void hex_to_rgba(v4_f32* const __restrict rgba, const char* __restrict hex) NO_EXCEPT
{
    if (*hex == '#') {
        ++hex;
    }

    const uint32 value = (uint32) hex_to_int(hex);
    rgba->r = (f32) ((value >> 24) & 0xFF) / 255.0f;
    rgba->g = (f32) ((value >> 16) & 0xFF) / 255.0f;
    rgba->b = (f32) ((value >> 8) & 0xFF) / 255.0f;
    rgba->a = (f32) (value & 0xFF) / 255.0f;
}

#endif
