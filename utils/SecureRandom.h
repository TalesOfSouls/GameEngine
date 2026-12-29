/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_UTILS_SECURE_RANDOM_H
#define COMS_UTILS_SECURE_RANDOM_H

#include "../stdlib/Stdlib.h"
#include "../encoding/Hex.h"

/**
 * Cryptographically secure random numbers
 *
 * The fast PRNG in RandomUtils is perfectly fine for particles or loot but it
 * MUST NOT be used for session ids, nonces or secrets. Those values have to be
 * unpredictable, otherwise an attacker could guess a session id and steal a
 * session.
 *
 * The platform files implement secure_random_bytes()
 */
#if _WIN32
    #include "../platform/win32/SecureRandom.h"
#elif __linux__
    #include "../platform/linux/SecureRandom.h"
#endif

/**
 * Creates a random secret and its hex string (e.g. to store it in a settings file)
 *
 * @param byte*  secret Output: secret (size bytes)
 * @param char*  hex    Output: hex string (2 * size + 1 characters)
 * @param size_t size   Size of the secret in bytes
 *
 * @return bool False if no random numbers are available
 */
inline
bool secure_random_hex(byte* const __restrict secret, char* const __restrict hex, size_t size) NO_EXCEPT
{
    if (!secure_random_bytes(secret, size)) {
        return false;
    }

    hex_encode(secret, size, hex);

    return true;
}

#endif
