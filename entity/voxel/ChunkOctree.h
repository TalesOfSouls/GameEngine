/**
 * Sparse chunk octree
 *
 * Stores chunk ids by chunk coordinate. Only paths to existing chunks are allocated,
 * so empty space costs nothing.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_CHUNK_OCTREE_H
#define COMS_ENTITY_VOXEL_CHUNK_OCTREE_H

#include "../../stdlib/Stdlib.h"

#define CHUNK_OCTREE_NONE (-1)

// Sparse octree over chunk coordinates (1 unit = 1 chunk)
// Only paths to existing chunks are allocated, empty space costs nothing
// The leaves are always at level 0 and store a user defined chunk id (e.g. index into a chunk array)
// Children are ordered by (x | y << 1 | z << 2), therefore a traversal returns the leaves in morton order
struct ChunkOctreeNode {
    int32 child[8];
    int32 data;
};

// Leaves of a node: leaves[first, first + count) of the tree, created by chunk_octree_ranges_build
struct ChunkOctreeRange {
    int32 first;
    int32 count;
};

struct ChunkOctree {
    // Minimum chunk coordinate that is covered by the root
    v3_int32 origin;

    // The root covers (1 << depth) chunks per axis
    int32 depth;

    int32 node_count;
    int32 node_capacity;
    ChunkOctreeNode* nodes;

    // Optional (NULL = not built), only valid as long as the tree isn't changed, chunk_octree_ranges_build creates them
    // A query outputs nodes that are completely inside of the query (box + filter) as one range of the leaves
    // instead of visiting all of their children
    ChunkOctreeRange* ranges;   // per node
    int32* leaves;              // data of all leaves in traversal (morton) order
};

/**
 * Returns the memory required for a node capacity
 *
 * @param int32 node_capacity Node capacity
 *
 * @return size_t
 */
FORCE_INLINE
size_t chunk_octree_memory_size(int32 node_capacity) NO_EXCEPT
{
    return sizeof(ChunkOctreeNode) * node_capacity;
}

// Smallest depth that covers dim chunks per axis
/**
 * Returns the smallest depth that covers dim chunks per axis
 *
 * @param int32 dim Chunks per axis
 *
 * @return int32
 */
inline
int32 chunk_octree_depth(int32 dim) NO_EXCEPT
{
    int32 depth = 0;
    while ((1 << depth) < dim) {
        ++depth;
    }

    return depth;
}

/**
 * Allocates one node
 *
 * @param ChunkOctree* tree Octree
 *
 * @return int32 Node id or CHUNK_OCTREE_NONE if the tree is full
 */
static inline
int32 chunk_octree_node_create(ChunkOctree* const tree) NO_EXCEPT
{
    if (tree->node_count >= tree->node_capacity) {
        return CHUNK_OCTREE_NONE;
    }

    const int32 id = tree->node_count++;
    ChunkOctreeNode* const node = &tree->nodes[id];

    for (int32 i = 0; i < 8; ++i) {
        node->child[i] = CHUNK_OCTREE_NONE;
    }

    node->data = CHUNK_OCTREE_NONE;

    return id;
}

/**
 * Initializes an octree over a caller provided node array
 *
 * @param ChunkOctree*     tree          Octree
 * @param ChunkOctreeNode* nodes         Node array
 * @param int32            node_capacity Node array size
 * @param v3_int32         origin        Minimum chunk coordinate
 * @param int32            depth         Depth (the root covers 1 << depth chunks per axis)
 *
 * @return void
 */
inline
void chunk_octree_init(
    ChunkOctree* const __restrict tree,
    ChunkOctreeNode* const __restrict nodes,
    int32 node_capacity,
    v3_int32 origin,
    int32 depth
) NO_EXCEPT
{
    ASSERT_TRUE(depth >= 0 && depth < 31);
    ASSERT_TRUE(node_capacity > 0);

    tree->origin = origin;
    tree->depth = depth;
    tree->node_count = 0;
    tree->node_capacity = node_capacity;
    tree->nodes = nodes;
    tree->ranges = NULL;
    tree->leaves = NULL;

    // Root
    chunk_octree_node_create(tree);
}

/**
 * Fills the leaf ranges of a node and its children (depth first, children in the order of the queries)
 *
 * @param ChunkOctree*  tree    Octree
 * @param int32         node    Node
 * @param int32         level   Level of the node
 * @param int32*        count   Number of leaves so far (in/out)
 *
 * @return void
 */
static
void chunk_octree_ranges_fill(ChunkOctree* const tree, int32 node, int32 level, int32* const count) NO_EXCEPT
{
    const int32 first = *count;
    const ChunkOctreeNode* const n = &tree->nodes[node];

    if (level == 0) {
        if (n->data != CHUNK_OCTREE_NONE) {
            tree->leaves[(*count)++] = n->data;
        }
    } else {
        for (int32 c = 0; c < 8; ++c) {
            if (n->child[c] != CHUNK_OCTREE_NONE) {
                chunk_octree_ranges_fill(tree, n->child[c], level - 1, count);
            }
        }
    }

    tree->ranges[node] = { first, *count - first };
}

/**
 * Builds the leaf ranges of all nodes, queries can then output whole nodes at once
 *
 * Must be built again after the tree changed (insert/remove), the result of a query doesn't change.
 *
 * @param ChunkOctree*      tree        Octree
 * @param ChunkOctreeRange* ranges      Memory for node_count ranges
 * @param int32*            leaves      Memory for all leaves with data (e.g. the chunk count)
 *
 * @return int32 Number of leaves
 */
inline
int32 chunk_octree_ranges_build(
    ChunkOctree* const __restrict tree,
    ChunkOctreeRange* const __restrict ranges,
    int32* const __restrict leaves
) NO_EXCEPT
{
    tree->ranges = ranges;
    tree->leaves = leaves;

    int32 count = 0;
    if (tree->node_count > 0) {
        chunk_octree_ranges_fill(tree, 0, tree->depth, &count);
    }

    return count;
}

/**
 * Checks if a chunk coordinate is inside the octree
 *
 * @param const ChunkOctree*    tree    Octree
 * @param int32                 x       Chunk x coordinate
 * @param int32                 y       Chunk y coordinate
 * @param int32                 z       Chunk z coordinate
 *
 * @return bool
 */
FORCE_INLINE
bool chunk_octree_contains(const ChunkOctree* const tree, int32 x, int32 y, int32 z) NO_EXCEPT
{
    const uint32 dim = 1U << tree->depth;

    return (uint32) (x - tree->origin.x) < dim
        && (uint32) (y - tree->origin.y) < dim
        && (uint32) (z - tree->origin.z) < dim;
}

/**
 * Returns the child index for a position at a level
 *
 * @param uint32    x       Chunk x coordinate relative to the origin
 * @param uint32    y       Chunk y coordinate relative to the origin
 * @param uint32    z       Chunk z coordinate relative to the origin
 * @param int32     level   Level
 *
 * @return int32 Child index 0-7
 */
FORCE_INLINE
int32 chunk_octree_child_index(uint32 x, uint32 y, uint32 z, int32 level) NO_EXCEPT
{
    return ((x >> level) & 1)
        | (((y >> level) & 1) << 1)
        | (((z >> level) & 1) << 2);
}

/**
 * Returns the leaf node of a chunk, optionally creating the path
 *
 * @param ChunkOctree*  tree    Octree
 * @param int32         x       Chunk x coordinate
 * @param int32         y       Chunk y coordinate
 * @param int32         z       Chunk z coordinate
 * @param bool          create  Create missing nodes on the path
 *
 * @return int32 Leaf node id or CHUNK_OCTREE_NONE
 */
static inline
int32 chunk_octree_leaf_get(ChunkOctree* const tree, int32 x, int32 y, int32 z, bool create) NO_EXCEPT
{
    if (!chunk_octree_contains(tree, x, y, z)) {
        return CHUNK_OCTREE_NONE;
    }

    const uint32 lx = (uint32) (x - tree->origin.x);
    const uint32 ly = (uint32) (y - tree->origin.y);
    const uint32 lz = (uint32) (z - tree->origin.z);

    int32 node = 0;
    for (int32 level = tree->depth - 1; level >= 0; --level) {
        const int32 c = chunk_octree_child_index(lx, ly, lz, level);
        int32 next = tree->nodes[node].child[c];

        if (next == CHUNK_OCTREE_NONE) {
            if (!create) {
                return CHUNK_OCTREE_NONE;
            }

            next = chunk_octree_node_create(tree);
            if (next == CHUNK_OCTREE_NONE) {
                return CHUNK_OCTREE_NONE;
            }

            tree->nodes[node].child[c] = next;
        }

        node = next;
    }

    return node;
}

/**
 * Inserts or updates the data of a chunk
 *
 * @param ChunkOctree*  tree    Octree
 * @param int32         x       Chunk x coordinate
 * @param int32         y       Chunk y coordinate
 * @param int32         z       Chunk z coordinate
 * @param int32         data    Chunk id
 *
 * @return bool
 */
inline
bool chunk_octree_insert(ChunkOctree* const tree, int32 x, int32 y, int32 z, int32 data) NO_EXCEPT
{
    const int32 leaf = chunk_octree_leaf_get(tree, x, y, z, true);
    if (leaf == CHUNK_OCTREE_NONE) {
        return false;
    }

    tree->nodes[leaf].data = data;

    return true;
}

/**
 * Returns the data of a chunk
 *
 * @param const ChunkOctree*    tree    Octree
 * @param int32                 x       Chunk x coordinate
 * @param int32                 y       Chunk y coordinate
 * @param int32                 z       Chunk z coordinate
 *
 * @return int32 Chunk id or CHUNK_OCTREE_NONE
 */
inline
int32 chunk_octree_find(const ChunkOctree* const tree, int32 x, int32 y, int32 z) NO_EXCEPT
{
    const int32 leaf = chunk_octree_leaf_get((ChunkOctree *) tree, x, y, z, false);

    return leaf == CHUNK_OCTREE_NONE
        ? CHUNK_OCTREE_NONE
        : tree->nodes[leaf].data;
}

/**
 * Removes the data of a chunk
 *
 * The nodes stay allocated, only the leaf data is reset.
 *
 * @param ChunkOctree*  tree    Octree
 * @param int32         x       Chunk x coordinate
 * @param int32         y       Chunk y coordinate
 * @param int32         z       Chunk z coordinate
 *
 * @return void
 */
inline
void chunk_octree_remove(ChunkOctree* const tree, int32 x, int32 y, int32 z) NO_EXCEPT
{
    const int32 leaf = chunk_octree_leaf_get(tree, x, y, z, false);
    if (leaf != CHUNK_OCTREE_NONE) {
        tree->nodes[leaf].data = CHUNK_OCTREE_NONE;
    }
}

// Optional node filter for queries (e.g. view culling)
// pos = min. chunk coordinate of the node, dim = size of the node in chunks
// Returning false skips the node including all of its children
typedef bool (*ChunkOctreeNodeFilter)(const void* ctx, v3_int32 pos, int32 dim);

// Optional batch version of the filter for the 8 children of a node (SIMD friendly, structure of arrays)
// x/y/z[c] = min. chunk coordinate of child c (all 8 entries are valid numbers), dim = size of the children in chunks
// Returns mask with the bits of the children that are kept (only bits of mask may be set)
// inside (out): bits of the kept children whose chunks ALL pass the filter (e.g. completely inside of a view cone),
// these children don't have to be tested any further (0 = always test the children)
typedef uint32 (*ChunkOctreeNodeFilterMask)(
    const void* ctx, const int32* x, const int32* y, const int32* z, int32 dim, uint32 mask, uint32* inside
);

/**
 * Tests the 8 children of a node: existing + overlapping [min, max]
 *
 * @param const ChunkOctreeNode*    node    Node
 * @param v3_int32                  pos     Min. chunk coordinate of the node
 * @param int32                     half    Size of the children in chunks
 * @param v3_int32                  min     Minimum chunk coordinate (inclusive)
 * @param v3_int32                  max     Maximum chunk coordinate (inclusive)
 * @param int32*                    x       Min. x coordinate per child (out, 8 entries)
 * @param int32*                    y       Min. y coordinate per child (out, 8 entries)
 * @param int32*                    z       Min. z coordinate per child (out, 8 entries)
 * @param int32                     steps   SIMD step size
 *
 * @return uint32 Bit c = child c passed
 */
inline
uint32 chunk_octree_children_test(
    const ChunkOctreeNode* const __restrict node,
    v3_int32 pos, int32 half,
    v3_int32 min, v3_int32 max,
    int32* const __restrict x, int32* const __restrict y, int32* const __restrict z,
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    // Children are ordered by (x | y << 1 | z << 2)
    #if defined(__ARM_NEON)
        if (steps >= 4) {
            const int32x4_t none = vdupq_n_s32(CHUNK_OCTREE_NONE);
            const int32x4_t max_x = vdupq_n_s32(max.x), max_y = vdupq_n_s32(max.y), max_z = vdupq_n_s32(max.z);

            // Children span [p, p + half - 1] -> overlap if p <= max && p + half - 1 >= min
            const int32x4_t min_x = vdupq_n_s32(min.x - half + 1);
            const int32x4_t min_y = vdupq_n_s32(min.y - half + 1);
            const int32x4_t min_z = vdupq_n_s32(min.z - half + 1);

            // Bit value per lane for the mask (NEON has no movemask)
            const int32 bits_init[4] = { 1, 2, 4, 8 };
            const uint32x4_t bits = vreinterpretq_u32_s32(vld1q_s32(bits_init));

            uint32 mask = 0;
            for (int32 i = 0; i < 2; ++i) {
                // Lanes c = 4 * i + 0..3: x = c & 1, y = (c >> 1) & 1, z = i
                const int32 ofs_x_init[4] = { 0, half, 0, half };
                const int32 ofs_y_init[4] = { 0, 0, half, half };

                const int32x4_t px = vaddq_s32(vdupq_n_s32(pos.x), vld1q_s32(ofs_x_init));
                const int32x4_t py = vaddq_s32(vdupq_n_s32(pos.y), vld1q_s32(ofs_y_init));
                const int32x4_t pz = vdupq_n_s32(pos.z + i * half);

                vst1q_s32(x + i * 4, px);
                vst1q_s32(y + i * 4, py);
                vst1q_s32(z + i * 4, pz);

                uint32x4_t ok = vmvnq_u32(vceqq_s32(vld1q_s32(&node->child[i * 4]), none));
                ok = vandq_u32(ok, vandq_u32(vcleq_s32(px, max_x), vcgeq_s32(px, min_x)));
                ok = vandq_u32(ok, vandq_u32(vcleq_s32(py, max_y), vcgeq_s32(py, min_y)));
                ok = vandq_u32(ok, vandq_u32(vcleq_s32(pz, max_z), vcgeq_s32(pz, min_z)));

                mask |= vaddvq_u32(vandq_u32(ok, bits)) << (i * 4);
            }

            return mask;
        }
    #else
        #if defined(__AVX2__)
            // All 8 children in one register
            if (steps >= 8) {
                const __m256i px = _mm256_add_epi32(
                    _mm256_set1_epi32(pos.x),
                    _mm256_setr_epi32(0, half, 0, half, 0, half, 0, half)
                );
                const __m256i py = _mm256_add_epi32(
                    _mm256_set1_epi32(pos.y),
                    _mm256_setr_epi32(0, 0, half, half, 0, 0, half, half)
                );
                const __m256i pz = _mm256_add_epi32(
                    _mm256_set1_epi32(pos.z),
                    _mm256_setr_epi32(0, 0, 0, 0, half, half, half, half)
                );

                _mm256_storeu_si256((__m256i *) x, px);
                _mm256_storeu_si256((__m256i *) y, py);
                _mm256_storeu_si256((__m256i *) z, pz);

                // Rejected if: no child || p > max || p + half - 1 < min
                __m256i fail = _mm256_cmpeq_epi32(
                    _mm256_loadu_si256((const __m256i *) node->child),
                    _mm256_set1_epi32(CHUNK_OCTREE_NONE)
                );
                fail = _mm256_or_si256(fail, _mm256_cmpgt_epi32(px, _mm256_set1_epi32(max.x)));
                fail = _mm256_or_si256(fail, _mm256_cmpgt_epi32(py, _mm256_set1_epi32(max.y)));
                fail = _mm256_or_si256(fail, _mm256_cmpgt_epi32(pz, _mm256_set1_epi32(max.z)));
                fail = _mm256_or_si256(fail, _mm256_cmpgt_epi32(_mm256_set1_epi32(min.x - half + 1), px));
                fail = _mm256_or_si256(fail, _mm256_cmpgt_epi32(_mm256_set1_epi32(min.y - half + 1), py));
                fail = _mm256_or_si256(fail, _mm256_cmpgt_epi32(_mm256_set1_epi32(min.z - half + 1), pz));

                return ~((uint32) _mm256_movemask_ps(_mm256_castsi256_ps(fail))) & 0xFF;
            }
        #endif

        #if defined(__SSE4_2__)
            if (steps >= 4) {
                const __m128i none = _mm_set1_epi32(CHUNK_OCTREE_NONE);
                const __m128i max_x = _mm_set1_epi32(max.x), max_y = _mm_set1_epi32(max.y), max_z = _mm_set1_epi32(max.z);
                const __m128i min_x = _mm_set1_epi32(min.x - half + 1);
                const __m128i min_y = _mm_set1_epi32(min.y - half + 1);
                const __m128i min_z = _mm_set1_epi32(min.z - half + 1);

                uint32 mask = 0;
                for (int32 i = 0; i < 2; ++i) {
                    // Lanes c = 4 * i + 0..3: x = c & 1, y = (c >> 1) & 1, z = i
                    const __m128i px = _mm_add_epi32(_mm_set1_epi32(pos.x), _mm_setr_epi32(0, half, 0, half));
                    const __m128i py = _mm_add_epi32(_mm_set1_epi32(pos.y), _mm_setr_epi32(0, 0, half, half));
                    const __m128i pz = _mm_set1_epi32(pos.z + i * half);

                    _mm_storeu_si128((__m128i *) (x + i * 4), px);
                    _mm_storeu_si128((__m128i *) (y + i * 4), py);
                    _mm_storeu_si128((__m128i *) (z + i * 4), pz);

                    __m128i fail = _mm_cmpeq_epi32(_mm_loadu_si128((const __m128i *) &node->child[i * 4]), none);
                    fail = _mm_or_si128(fail, _mm_cmpgt_epi32(px, max_x));
                    fail = _mm_or_si128(fail, _mm_cmpgt_epi32(py, max_y));
                    fail = _mm_or_si128(fail, _mm_cmpgt_epi32(pz, max_z));
                    fail = _mm_or_si128(fail, _mm_cmpgt_epi32(min_x, px));
                    fail = _mm_or_si128(fail, _mm_cmpgt_epi32(min_y, py));
                    fail = _mm_or_si128(fail, _mm_cmpgt_epi32(min_z, pz));

                    mask |= (~((uint32) _mm_movemask_ps(_mm_castsi128_ps(fail))) & 0xF) << (i * 4);
                }

                return mask;
            }
        #endif
    #endif

    uint32 mask = 0;
    for (int32 c = 0; c < 8; ++c) {
        x[c] = pos.x + (c & 1) * half;
        y[c] = pos.y + ((c >> 1) & 1) * half;
        z[c] = pos.z + ((c >> 2) & 1) * half;

        if (node->child[c] != CHUNK_OCTREE_NONE
            && x[c] <= max.x && x[c] + half - 1 >= min.x
            && y[c] <= max.y && y[c] + half - 1 >= min.y
            && z[c] <= max.z && z[c] + half - 1 >= min.z
        ) {
            mask |= 1U << c;
        }
    }

    return mask;
}

// Stack entry of chunk_octree_query()
struct ChunkOctreeQueryEntry {
    int32 node;

    // < 0: the node is completely inside of the query -> all of its leaves (tree->ranges), no more tests
    int32 level;

    v3_int32 pos;
};

/**
 * Writes the data of all chunks inside of [min, max] to out
 *
 * The result is in morton order. The optional filter can skip whole nodes.
 * The 8 children of a node are tested together (SIMD), filter_mask is used for that if available (otherwise filter)
 * With the leaf ranges from chunk_octree_ranges_build() nodes that are completely inside of the box + filter are output
 * at once (same result, the children are not visited)
 *
 * @param const ChunkOctree*        tree         Octree
 * @param v3_int32                  min          Minimum chunk coordinate (inclusive)
 * @param v3_int32                  max          Maximum chunk coordinate (inclusive)
 * @param int32*                    out          Output array
 * @param int32                     out_capacity Output capacity
 * @param ChunkOctreeNodeFilter     filter       Optional node filter
 * @param const void*               filter_ctx   Filter context
 * @param ChunkOctreeNodeFilterMask filter_mask  Optional batch version of filter (same result)
 * @param int32                     steps        SIMD step size
 *
 * @return int32 Number of written chunk ids
 */
inline
int32 chunk_octree_query(
    const ChunkOctree* const __restrict tree,
    v3_int32 min,
    v3_int32 max,
    int32* const __restrict out,
    int32 out_capacity,
    ChunkOctreeNodeFilter filter = NULL,
    const void* filter_ctx = NULL,
    ChunkOctreeNodeFilterMask filter_mask = NULL,
    int32 steps = 1
) NO_EXCEPT
{
    // Root: tested here, the children of a node are tested before they are pushed
    {
        const int32 dim = 1 << tree->depth;
        const v3_int32 pos = tree->origin;

        if (pos.x > max.x || pos.x + dim - 1 < min.x
            || pos.y > max.y || pos.y + dim - 1 < min.y
            || pos.z > max.z || pos.z + dim - 1 < min.z
            || (filter && !filter(filter_ctx, pos, dim))
        ) {
            return 0;
        }
    }

    // Every level adds at most 7 entries to the stack
    ChunkOctreeQueryEntry stack[7 * 31 + 1];
    int32 top = 0;
    int32 count = 0;

    stack[top++] = { 0, tree->depth, tree->origin };

    alignas(32) int32 child_x[8];
    alignas(32) int32 child_y[8];
    alignas(32) int32 child_z[8];

    while (top > 0) {
        const ChunkOctreeQueryEntry entry = stack[--top];

        if (entry.level < 0) {
            // Completely inside: the leaves of the node in the same order as visiting its children
            const ChunkOctreeRange range = tree->ranges[entry.node];
            const int32 n = oms_min(range.count, out_capacity - count);
            memcpy(out + count, tree->leaves + range.first, sizeof(int32) * n);
            count += n;

            if (n < range.count) {
                return count;
            }

            continue;
        }

        const ChunkOctreeNode* const node = &tree->nodes[entry.node];

        if (entry.level == 0) {
            if (node->data != CHUNK_OCTREE_NONE) {
                if (count >= out_capacity) {
                    return count;
                }

                out[count++] = node->data;
            }

            continue;
        }

        const int32 half = 1 << (entry.level - 1);
        uint32 mask = chunk_octree_children_test(node, entry.pos, half, min, max, child_x, child_y, child_z, steps);

        // Children whose chunks all pass the filter (without a filter: all children)
        uint32 inside = 0;
        if (mask && filter_mask) {
            mask = filter_mask(filter_ctx, child_x, child_y, child_z, half, mask, &inside);
        } else if (mask && filter) {
            for (int32 c = 0; c < 8; ++c) {
                if ((mask & (1U << c)) && !filter(filter_ctx, { child_x[c], child_y[c], child_z[c] }, half)) {
                    mask &= ~(1U << c);
                }
            }
        } else {
            inside = mask;
        }

        // ... and that are completely inside of the box (only usable with the leaf ranges)
        if (!tree->ranges) {
            inside = 0;
        } else if (inside) {
            for (int32 c = 0; c < 8; ++c) {
                if ((inside & (1U << c))
                    && !(child_x[c] >= min.x && child_x[c] + half - 1 <= max.x
                        && child_y[c] >= min.y && child_y[c] + half - 1 <= max.y
                        && child_z[c] >= min.z && child_z[c] + half - 1 <= max.z)
                ) {
                    inside &= ~(1U << c);
                }
            }
        }

        // Pushed in reverse order so child 0 is processed first
        for (int32 c = 7; c >= 0; --c) {
            if (!(mask & (1U << c))) {
                continue;
            }

            stack[top++] = {
                node->child[c],
                (inside & (1U << c)) ? -1 : entry.level - 1,
                { child_x[c], child_y[c], child_z[c] }
            };
        }
    }

    return count;
}

#endif
