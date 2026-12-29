/**
 * Huffman coding for 0-terminated texts
 *
 * Only the code lengths are stored, the codes are canonical: they are assigned in the order
 * of the code length + character. Therefore, the lengths are sufficient to create the same codes again.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_COMPRESSION_HUFFMAN_H
#define COMS_COMPRESSION_HUFFMAN_H

#include "../stdlib/Stdlib.h"

// Size of the dumped table (1 code length per character)
#define HUFFMAN_TABLE_SIZE 256

// Longest supported code. The depth of the tree is limited by the text size (fibonacci frequencies are the worst case):
// int32 frequencies can't create codes with more than 45 bits
#define HUFFMAN_CODE_LENGTH_MAX 56

struct Huffman {
    // Codes, the first bit of the code is the highest of the code_length bits
    uint64 code[256];

    // 0 = character is not part of the table
    byte code_length[256];

    // Decoding tree, root = 0, child[bit]: > 0 = inner node, < 0 = character (~child), 0 = invalid code
    int16 tree[256][2];
};

/**
 * Creates the codes + the decoding tree based on the code lengths
 *
 * @param Huffman* hf Huffman table with code lengths
 */
static inline
void huffman_codes_build(Huffman* const hf) NO_EXCEPT
{
    memset(hf->code, 0, sizeof(hf->code));
    memset(hf->tree, 0, sizeof(hf->tree));

    uint64 code = 0;
    int16 node_count = 1;

    for (int32 length = 1; length <= HUFFMAN_CODE_LENGTH_MAX; ++length) {
        code <<= 1;

        for (int32 i = 0; i < 256; ++i) {
            if (hf->code_length[i] != length) {
                continue;
            }

            hf->code[i] = code;

            int32 node = 0;
            for (int32 bit = length - 1; bit > 0; --bit) {
                int16* const child = &hf->tree[node][(code >> bit) & 1];
                if (!*child) {
                    *child = node_count++;
                }

                node = *child;
            }

            hf->tree[node][code & 1] = (int16) ~i;
            ++code;
        }
    }
}

// Min heap of node indices, the root has the index 1
static inline
void huffman_heap_insert(int16* const heap, int32* const heap_size, const int32* const frequency, int16 node) NO_EXCEPT
{
    int32 id = ++(*heap_size);
    while (id > 1 && frequency[heap[id / 2]] > frequency[node]) {
        heap[id] = heap[id / 2];
        id /= 2;
    }

    heap[id] = node;
}

static inline
int16 huffman_heap_remove(int16* const heap, int32* const heap_size, const int32* const frequency) NO_EXCEPT
{
    const int16 result = heap[1];
    const int16 last = heap[(*heap_size)--];

    int32 id = 1;
    int32 child;
    while ((child = id * 2) <= *heap_size) {
        // Branchless increment
        child += (int32) (child < *heap_size && frequency[heap[child + 1]] < frequency[heap[child]]);

        if (frequency[last] <= frequency[heap[child]]) {
            break;
        }

        heap[id] = heap[child];
        id = child;
    }

    heap[id] = last;

    return result;
}

/**
 * Creates the table for a text
 *
 * @param Huffman*      hf  Huffman table
 * @param const byte*   in  0-terminated text
 */
inline
void huffman_init(Huffman* const __restrict hf, const byte* __restrict in) NO_EXCEPT
{
    // 0 - 255 = characters, followed by the inner nodes
    int32 frequency[511] = {};
    int16 parent[511] = {};
    int16 heap[257];
    int32 heap_size = 0;

    memset(hf->code_length, 0, sizeof(hf->code_length));

    while (*in) {
        ++frequency[*in++];
    }

    for (int16 i = 0; i < 256; ++i) {
        if (frequency[i]) {
            huffman_heap_insert(heap, &heap_size, frequency, i);
        }
    }

    if (heap_size == 1) {
        // A single character has no inner node but still needs a code
        hf->code_length[heap[1]] = 1;
    } else if (heap_size > 1) {
        // Combine the two rarest nodes until only the root is left
        int16 node_count = 256;
        while (heap_size > 1) {
            const int16 left = huffman_heap_remove(heap, &heap_size, frequency);
            const int16 right = huffman_heap_remove(heap, &heap_size, frequency);

            frequency[node_count] = frequency[left] + frequency[right];
            parent[left] = node_count;
            parent[right] = node_count;

            huffman_heap_insert(heap, &heap_size, frequency, node_count++);
        }

        // Parents are always created after their children -> their depth is already known
        byte depth[511] = {};
        for (int32 i = node_count - 2; i >= 0; --i) {
            if (frequency[i]) {
                depth[i] = (byte) (depth[parent[i]] + 1);
            }
        }

        memcpy(hf->code_length, depth, sizeof(hf->code_length));
    }

    huffman_codes_build(hf);
}

/**
 * Stores the table
 *
 * @param const Huffman*    hf  Huffman table
 * @param byte*             out Output (HUFFMAN_TABLE_SIZE bytes)
 */
inline
void huffman_dump(const Huffman* const __restrict hf, byte out[HUFFMAN_TABLE_SIZE]) NO_EXCEPT
{
    memcpy(out, hf->code_length, HUFFMAN_TABLE_SIZE);
}

/**
 * Loads a table created by huffman_dump()
 *
 * @param Huffman*      hf  Huffman table
 * @param const byte*   in  Stored table (HUFFMAN_TABLE_SIZE bytes)
 *
 * @return bool False if the data is no valid table
 */
inline
bool huffman_load(Huffman* const __restrict hf, const byte in[HUFFMAN_TABLE_SIZE]) NO_EXCEPT
{
    // Every code uses 1 / 2^length of the available codes (Kraft inequality)
    uint64 used = 0;
    for (int32 i = 0; i < HUFFMAN_TABLE_SIZE; ++i) {
        if (in[i] > HUFFMAN_CODE_LENGTH_MAX) {
            return false;
        }

        used += in[i] ? 1ULL << (HUFFMAN_CODE_LENGTH_MAX - in[i]) : 0;
    }

    // A table with unused codes is only created for a single character (1 bit)
    // Everything else could require more than the 255 inner nodes of the tree
    const uint64 available = 1ULL << HUFFMAN_CODE_LENGTH_MAX;
    if (used && used != available && used != available / 2) {
        return false;
    }

    if (used == available / 2) {
        int32 characters = 0;
        for (int32 i = 0; i < HUFFMAN_TABLE_SIZE; ++i) {
            characters += in[i] != 0;
        }

        if (characters != 1) {
            return false;
        }
    }

    memcpy(hf->code_length, in, HUFFMAN_TABLE_SIZE);
    huffman_codes_build(hf);

    return true;
}

/**
 * Encodes a text
 *
 * @param const Huffman*    hf  Huffman table
 * @param const byte*       in  0-terminated text
 * @param byte*             out Output, the last byte is filled with 0 bits
 *
 * @return int64 Size in bits, -1 if the text has a character that is not part of the table
 */
inline
int64 huffman_encode(const Huffman* const __restrict hf, const byte* __restrict in, byte* __restrict out) NO_EXCEPT
{
    int64 bit_length = 0;

    // The lowest "pending" bits are not written yet: max. 7 + HUFFMAN_CODE_LENGTH_MAX bits
    uint64 bits = 0;
    int32 pending = 0;

    while (*in) {
        const byte character = *in++;
        const int32 length = hf->code_length[character];
        if (!length) {
            return -1;
        }

        bits = (bits << length) | hf->code[character];
        pending += length;
        bit_length += length;

        while (pending >= 8) {
            pending -= 8;
            *out++ = (byte) (bits >> pending);
        }
    }

    if (pending) {
        *out = (byte) (bits << (8 - pending));
    }

    return bit_length;
}

/**
 * Decodes a text
 *
 * @param const Huffman*    hf          Huffman table
 * @param const byte*       in          Encoded text
 * @param byte*             out         Output incl. 0-terminator (max. bit_length + 1 bytes)
 * @param uint64            bit_length  Size of the encoded text in bits
 *
 * @return int64 Text length without the 0-terminator, -1 if the data is invalid
 */
inline
int64 huffman_decode(const Huffman* const __restrict hf, const byte* const __restrict in, byte* __restrict out, uint64 bit_length) NO_EXCEPT
{
    const byte* const start = out;
    int32 node = 0;

    for (uint64 pos = 0; pos < bit_length; ++pos) {
        const int32 bit = (in[pos >> div_pow2(8)] >> (7 - (pos & 7))) & 1;
        node = hf->tree[node][bit];

        if (node < 0) {
            *out++ = (byte) ~node;
            node = 0;
        } else if (!node) {
            *out = '\0';
            return -1;
        }
    }

    *out = '\0';

    // The data must end with a full code
    return node ? -1 : out - start;
}

#endif
