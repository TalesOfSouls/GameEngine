/**
 * Sparse chunk storage
 *
 * A chunk stores up to CHUNK_SIZE^3 blocks sparsely. The bitfield marks which 8x8x8
 * sub chunks exist and `blocks` only stores the blocks of the existing sub chunks.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_SPARSE_CHUNK_H
#define COMS_ENTITY_VOXEL_SPARSE_CHUNK_H

#include "../../stdlib/Stdlib.h"
#include "../../utils/BitUtils.h"

#ifndef RENDER_CHUNK_RADIUS
    #define RENDER_CHUNK_RADIUS 10
#endif

#ifndef CACHE_CHUNK_RADIUS
    #define CACHE_CHUNK_RADIUS 16
#endif

#ifndef CHUNK_SIZE
    // IMPORTANT: Needs to be power-2 for hilbert curve
    #define CHUNK_SIZE 32
#endif

/*
Things to consider:

1. detecting empty regions (entirely empty chunks but maybe even empty regions in chunks)
2. handling JPS+
3. other (octree, hilbert path, representation in bits)
4. allow climbing, jumping and small steps
5. allow dropping down but not always climbing up
6. allow swimming
7. allow flying
8. allow live map modification
9. ram efficiency vs gpu memory vs bandwidth (gpu/gpu) vs calculation efficiency
10.
*/

/*
1. Have a map only for pathfinding (server only?)
2. Have a renderable map
3.
*/

/*
Option 1:
GPU
1. Create a 64 bit field specifying where data is
    1 - 64 = individual sub-chunk (8 x 8 x 8)

2. 3D matrix with type ids MAX SIZE = 30 * 30 * 30 * 2 byte = 54000 bytes
    Size gets smaller based on bit field above, probably more like 9216 - 12288 bytes

3. 3 3D matrices containing face info 32 * 32 * 4 bytes = 4096 * 3 = 12288 bytes
    Size gets smaller based on bit field above, probably more like 1500 - 2100 bytes

CPU
4. 2D map for pathfinding

Option 2:
1. 3D grid with type ids for cpu handling

2. Create greedy mesh (maybe only per chunk?) on CPU and send vertices to GPU

3. 2D map for pathfinding
*/

struct SparseChunk {
    // The bitfield sub divides the chunk in sub chunks of 8x8x8
    // This also effects the size of the block array.
    // Every set bit increases the blocks by 8x8x8
    // This means a chunk consists of up to 8*8*8*64=32768 blocks
    uint64 bitfield;
    uint16* blocks;
};

/*
// 1. level
1 = 1-8 x 1-8 x 1-8
2 = 9-16 x 1-8 x 1-8
3 = 17-24 x 1-8 x 1-8
4 = 25-32 x 1-8 x 1-8

5 = 1-8 x 1-8 x 9-16
6 = 9-16 x 1-8 x 9-16
7 = 17-24 x 1-8 x 9-16
8 = 25-32 x 1-8 x 9-16

9 = 1-8 x 1-8 x 17-24
10 = 9-16 x 1-8 x 17-24
11 = 17-24 x 1-8 x 17-24
12 = 25-32 x 1-8 x 17-24

13 = 1-8 x 1-8 x 25-32
14 = 9-16 x 1-8 x 25-32
15 = 17-24 x 1-8 x 25-32
16 = 25-32 x 1-8 x 25-32

// 2. level
17 = 1-8 x 9-16 x 1-8
18 = 9-16 x 9-16 x 1-8
19 = 17-24 x 9-16 x 1-8
20 = 25-32 x 9-16 x 1-8

21 = 1-8 x 9-16 x 9-16
22 = 9-16 x 9-16 x 9-16
23 = 17-24 x 9-16 x 9-16
24 = 25-32 x 9-16 x 9-16

25 = 1-8 x 9-16 x 17-24
26 = 9-16 x 9-16 x 17-24
27 = 17-24 x 9-16 x 17-24
28 = 25-32 x 9-16 x 17-24

29 = 1-8 x 9-16 x 25-32
30 = 9-16 x 9-16 x 25-32
31 = 17-24 x 9-16 x 25-32
32 = 25-32 x 9-16 x 25-32
*/
/**
 * Returns the sub chunk index of a block position
 *
 * The index is encoded as y * 16 + z * 4 + x, with x/y/z divided by 8.
 *
 * @param byte x Block x coordinate
 * @param byte y Block y coordinate
 * @param byte z Block z coordinate
 *
 * @return int32 Sub chunk index
 */
FORCE_INLINE
int32 sparse_chunk_find_sub_index(byte x, byte y, byte z)
{
    x = x / 8;
    y = y / 8;
    z = z / 8;

    return y * 16 + z * 4 + x;
}

/**
 * Returns the offset of a sub chunk in the block array
 *
 * Only existing sub chunks are stored -> the offset depends on the amount of existing sub chunks before it.
 * Sub chunk i is bit i of the bitfield (lowest bit = first sub chunk).
 *
 * @param uint64    bitfield    Existing sub chunks
 * @param int32     index       Sub chunk index
 * @param bool      use_abm     Use the ABM popcount path
 *
 * @return int32 Offset in blocks
 */
FORCE_INLINE
int32 sparse_chunk_sub_chunk_offset(uint64 bitfield, int32 index, bool use_abm = false)
{
    return 512 * bits_count((uint64) (bitfield & ((1ULL << index) - 1)), use_abm);
}

/**
 * Returns the block array of a sub chunk
 *
 * @param SparseChunk*  chunk   Chunk
 * @param byte          x       Block x coordinate
 * @param byte          y       Block y coordinate
 * @param byte          z       Block z coordinate
 *
 * @return uint16* 512 blocks of the sub chunk
 */
inline
uint16* sparse_chunk_get_sub_chunk(SparseChunk* chunk, byte x, byte y, byte z)
{
    return chunk->blocks + sparse_chunk_sub_chunk_offset(chunk->bitfield, sparse_chunk_find_sub_index(x, y, z));
}

/**
 * Returns the block at a position
 *
 * @param SparseChunk*  chunk   Chunk
 * @param byte          x       Block x coordinate
 * @param byte          y       Block y coordinate
 * @param byte          z       Block z coordinate
 * @param bool          use_abm Use the ABM popcount path
 *
 * @return uint16*
 */
inline
uint16* sparse_chunk_get_block(SparseChunk* chunk, byte x, byte y, byte z, bool use_abm = false)
{
    // Find the sub chunk index
    int32 offset_x = x / 8;
    int32 offset_y = y / 8;
    int32 offset_z = z / 8;

    int32 sub_chunk_index = offset_y * 16
        + offset_z * 4
        + offset_x;

    // Find the sub chunk position
    // Since we only store sparse data we can't just jump to an offset but must check empty elements
    uint16* const pos = chunk->blocks + sparse_chunk_sub_chunk_offset(chunk->bitfield, sub_chunk_index, use_abm);

    // Find the element position in the sub chunk
    int32 element_index = (y - offset_y * 8) * 64
        + (z - offset_z * 8) * 8
        + (x - offset_x * 8);

    return &pos[element_index];
}

/**
 * Sets the block at a position, creating the sub chunk if necessary
 *
 * @param SparseChunk*  chunk   Chunk
 * @param byte          x       Block x coordinate
 * @param byte          y       Block y coordinate
 * @param byte          z       Block z coordinate
 * @param int16         type    Block type
 * @param byte*         data    Memory for all existing sub chunks + the new one (only if the sub chunk doesn't exist yet)
 * @param bool          use_abm Use the ABM popcount path
 *
 * @return void
 */
void sparse_chunk_set_block(SparseChunk* chunk, byte x, byte y, byte z, int16 type, byte* data, bool use_abm = false)
{
    int32 index = sparse_chunk_find_sub_index(x, y, z);

    // data only exists (is not null) if the sub chunk for the new value doesn't exist
    // if data is set it is only 8*8*8 blocks larger than the original blocks array since we only need to add one
    if (data) {
        const int32 total = 512 * bits_count(chunk->bitfield, use_abm);
        const int32 offset = sparse_chunk_sub_chunk_offset(chunk->bitfield, index, use_abm);
        uint16* const blocks = (uint16 *) data;

        // Old start
        if (offset) {
            memcpy(blocks, chunk->blocks, offset * sizeof(uint16));
        }

        // New sub chunk
        memset(blocks + offset, 0, 512 * sizeof(uint16));

        // Old end (behind the new sub chunk)
        if (offset < total) {
            memcpy(blocks + offset + 512, chunk->blocks + offset, (total - offset) * sizeof(uint16));
        }

        chunk->blocks = blocks;
    }

    chunk->bitfield |= 1ULL << index;

    uint16* block = sparse_chunk_get_block(chunk, x, y, z, use_abm);
    *block = type;
}

/**
 * Serializes a chunk into a buffer
 *
 * The reason for passing `use_abm` is that we probably call multiple functions
 * and the callee can then check it once.
 *
 * @param const SparseChunk*    chunk   Chunk
 * @param byte*                 data    Destination buffer
 * @param bool                  use_abm Use the ABM popcount path
 *
 * @return void
 */
inline
void sparse_chunk_dump(const SparseChunk* __restrict chunk, byte* __restrict data, bool use_abm = false)
{
    uint64 temp = SWAP_ENDIAN_LITTLE(chunk->bitfield);
    memcpy(data, &temp, sizeof(temp));
    data += sizeof(chunk->bitfield);

    const int32 bit_count = bits_count(chunk->bitfield, use_abm);
    memcpy(data, chunk->blocks, bit_count * 512 * sizeof(uint16));
}

/**
 * Deserializes a chunk from a buffer
 *
 * @param SparseChunk*  chunk   Chunk
 * @param byte*         data    Source buffer
 * @param bool          use_abm Use the ABM popcount path
 *
 * @return int32 Number of block bytes read (the bitfield is not included)
 */
inline
int32 sparse_chunk_load(SparseChunk* __restrict chunk, byte* __restrict data, bool use_abm = false)
{
    memcpy(&chunk->bitfield, data, sizeof(chunk->bitfield));
    SWAP_ENDIAN_LITTLE_SELF(chunk->bitfield);
    data += sizeof(chunk->bitfield);

    const int32 bit_count = bits_count(chunk->bitfield, use_abm);
    memcpy(chunk->blocks, data, bit_count * 512 * sizeof(uint16));

    return bit_count * 512 * sizeof(uint16);
}

/*
void hilbert_rot(int n, int *x, int *y, int *z, int rx, int ry, int rz)
{
    if (rz != 0) {
        return;
    }

    if (ry == 0) {
        // Swap x and y
        int t = *x;
        *x = *y;
        *y = t;
    }

    if (rx == 1) {
        *x = n-1 - *x;
        *y = n-1 - *y;
        *z = n-1 - *z;
    }
}

int hilbert_index(int power, int x, int y, int z)
{
    int index = 0;

    for (int s = power / 2; s > 0; s /= 2) {
        int rx = (x & s) > 0;
        int ry = (y & s) > 0;
        int rz = (z & s) > 0;

        index += s * s * s * ((3 * rx) ^ (2 * ry) ^ rz);

        hilbert_rot(s, &x, &y, &z, rx, ry, rz);
    }

    return index;
}

void hilbert_coords(int power, int index, int *x, int *y, int *z)
{
    *x = *y = *z = 0;

    for (int s = 1; s < power; s *= 2) {
        int rx = 1 & (index / 2);
        int ry = 1 & (index ^ rx);
        int rz = 1 & (index / 4);

        hilbert_rot(s, x, y, z, rx, ry, rz);

        *x += s * rx;
        *y += s * ry;
        *z += s * rz;

        index /= 8;
    }
}

byte hilbert_neighbor(SparseChunk* chunk, int power, int x, int y, int z, int dx, int dy, int dz)
{
    int nx = x + dx;
    int ny = y + dy;
    int nz = z + dz;

    if (nx < 0 || nx >= power
        || ny < 0 || ny >= power
        || nz < 0 || nz >= power
    ) {
        return 0;
    }

    return chunk->blocks[hilbert_index(power, x, y, z)];
}
*/

#endif