/**
 * Empty space below the highest voxels of a surface column
 *
 * The surface only knows the highest solid voxel of a column. That is enough for the terrain, but everything that
 * hangs in the air (tree crowns, bridges, roofs) would reach down to the ground in the distant LODs.
 * For these columns one uint32 describes what is below the highest voxel, from top to bottom:
 *
 *      crown   solid voxels at the top (tree crown, bridge, roof)
 *      gap     empty, or the trunk of a tree if the column has one
 *      ground  highest solid voxel below the gap
 *
 * Only few columns need it -> pages of one chunk column (CHUNK_SIZE x CHUNK_SIZE) that exist where they are needed.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_SURFACE_GAP_H
#define COMS_ENTITY_VOXEL_VOXEL_SURFACE_GAP_H

#include "../../stdlib/Stdlib.h"
#include "../../log/Log.h"
#include "SparseChunk.h"
#include "VoxelWorldConfig.h"
#include "VoxelTypes.h"

// Columns of a page
#define VOXEL_SURFACE_GAP_COLUMNS (CHUNK_SIZE * CHUNK_SIZE)

// The pages are enough for 1 / VOXEL_SURFACE_GAP_SHARE of the window. Without a free page the crowns of a chunk column
// reach down to the ground
#define VOXEL_SURFACE_GAP_SHARE 2

// Largest crown + gap of a column [voxels], larger ones are handled like solid columns
#define VOXEL_SURFACE_CROWN_MAX 0xFF
#define VOXEL_SURFACE_GAP_MAX 0x1FF

// Voxel types a column can describe (6 bit), all larger ones have to be liquids because they are never part of the surface
#define VOXEL_SURFACE_GAP_TYPES 64

CONSTEVAL
bool voxel_surface_gap_types_are_valid() NO_EXCEPT
{
    for (int32 t = VOXEL_SURFACE_GAP_TYPES; t < VOXEL_TYPE_COUNT; ++t) {
        if (!(VOXEL_TYPES[t].flags & VOXEL_FLAG_LIQUID)) {
            return false;
        }
    }

    return true;
}
static_assert(voxel_surface_gap_types_are_valid(), "The solid voxel types of a gap have 6 bit");

// Chunks of a column that are needed to describe it
#define VOXEL_SURFACE_GAP_CHUNKS ((VOXEL_SURFACE_CROWN_MAX + VOXEL_SURFACE_GAP_MAX) / CHUNK_SIZE + 3)

struct VoxelSurfaceGaps {
    // Chunk columns of the window
    int32 chunks_x;
    int32 chunks_z;

    // Page per chunk column (row major), -1 = no column of the chunk has a gap
    int16* pages;

    // page_count pages of VOXEL_SURFACE_GAP_COLUMNS columns (voxel_surface_gap_pack(), 0 = solid down to the ground)
    int32 page_count;
    uint32* columns;

    // Stack of the unused pages
    int32 free_count;
    int16* free_pages;

    // Modified chunk columns, their gaps have to be updated
    int32 dirty_count;
    bool* dirty;
};

// Voxels of a chunk column from the chunk y first downwards
struct VoxelSurfaceGapVoxels {
    int32 first;

    // NULL = the whole chunk has the type types[i]
    const uint8* voxels[VOXEL_SURFACE_GAP_CHUNKS];

    // VoxelType, VOXEL_SURFACE_GAP_VOXEL_UNKNOWN or VOXEL_SURFACE_GAP_VOXEL_BASE
    int32 types[VOXEL_SURFACE_GAP_CHUNKS];
};

// The chunk is not in memory
#define VOXEL_SURFACE_GAP_VOXEL_UNKNOWN -1

// The chunk was never modified: base terrain, empty above it
#define VOXEL_SURFACE_GAP_VOXEL_BASE -2

// Kinds of trunks incl. no trunk, the trunk of a tree is always one of the wood types
#define VOXEL_SURFACE_GAP_TRUNKS (VOXEL_DEAD_WOOD - VOXEL_OAK_WOOD + 2)

/**
 * Packs the trunk + the 6th bit of the other types into 5 bit
 *
 * Without the 6th bits the code is the type of the trunk, the maps that are older than the 6th bit stay valid.
 *
 * @param uint32 trunk  Type of the trunk, 0 = none
 * @param uint32 high   6th bit of the ground (1) + of the highest voxel (2)
 *
 * @return uint32
 */
FORCE_INLINE
uint32 voxel_surface_gap_trunk_encode(uint32 trunk, uint32 high) NO_EXCEPT
{
    ASSERT_TRUE(!trunk || (trunk >= VOXEL_OAK_WOOD && trunk <= VOXEL_DEAD_WOOD));
    if (!high) {
        return trunk;
    }

    // The codes 1..31 without the types of the trunks
    const uint32 index = (high - 1) * VOXEL_SURFACE_GAP_TRUNKS + (trunk ? trunk - VOXEL_OAK_WOOD + 1 : 0) + 1;

    return index < VOXEL_OAK_WOOD ? index : index + VOXEL_SURFACE_GAP_TRUNKS - 1;
}

/**
 * Inverse of voxel_surface_gap_trunk_encode()
 *
 * @param uint32    code    Code
 * @param uint32*   high    Output: 6th bit of the ground (1) + of the highest voxel (2)
 *
 * @return uint32 Type of the trunk, 0 = none
 */
FORCE_INLINE
uint32 voxel_surface_gap_trunk_decode(uint32 code, uint32* const high) NO_EXCEPT
{
    if (!code || (code >= VOXEL_OAK_WOOD && code <= VOXEL_DEAD_WOOD)) {
        *high = 0;

        return code;
    }

    const uint32 index = (code < VOXEL_OAK_WOOD ? code : code - VOXEL_SURFACE_GAP_TRUNKS + 1) - 1;
    const uint32 trunk = index % VOXEL_SURFACE_GAP_TRUNKS;
    *high = index / VOXEL_SURFACE_GAP_TRUNKS + 1;

    return trunk ? trunk + VOXEL_OAK_WOOD - 1 : 0;
}

/**
 * Packs the description of a column
 *
 * @param int32 crown   Solid voxels at the top, 0 = the trunk is also the highest voxel
 * @param int32 gap     Voxels between the crown and the ground
 * @param int32 ground  Type of the ground
 * @param int32 trunk   Type of the trunk, 0 = the gap is empty
 * @param int32 top     Type of the highest voxel
 *
 * @return uint32
 */
FORCE_INLINE
uint32 voxel_surface_gap_pack(int32 crown, int32 gap, int32 ground, int32 trunk, int32 top) NO_EXCEPT
{
    const uint32 code = voxel_surface_gap_trunk_encode(
        (uint32) trunk,
        ((uint32) ground >> 5) | (((uint32) top >> 5) << 1)
    );

    return (uint32) crown | ((uint32) gap << 8) | (((uint32) ground & 0x1F) << 17) | (code << 22) | (((uint32) top & 0x1F) << 27);
}

FORCE_INLINE
int32 voxel_surface_gap_crown(uint32 column) NO_EXCEPT
{
    return (int32) (column & 0xFF);
}

// Voxels between the ground and the highest voxel (incl. the highest one)
FORCE_INLINE
int32 voxel_surface_gap_height(uint32 column) NO_EXCEPT
{
    return (int32) ((column & 0xFF) + ((column >> 8) & 0x1FF));
}

FORCE_INLINE
uint8 voxel_surface_gap_ground_type(uint32 column) NO_EXCEPT
{
    uint32 high;
    voxel_surface_gap_trunk_decode((column >> 22) & 0x1F, &high);

    return (uint8) (((column >> 17) & 0x1F) | ((high & 1) << 5));
}

FORCE_INLINE
uint8 voxel_surface_gap_trunk_type(uint32 column) NO_EXCEPT
{
    uint32 high;

    return (uint8) voxel_surface_gap_trunk_decode((column >> 22) & 0x1F, &high);
}

FORCE_INLINE
uint8 voxel_surface_gap_top_type(uint32 column) NO_EXCEPT
{
    uint32 high;
    voxel_surface_gap_trunk_decode((column >> 22) & 0x1F, &high);

    return (uint8) ((column >> 27) | ((high >> 1) << 5));
}

/**
 * Pages for a window
 *
 * @param const VoxelWindowSize* size Map window
 *
 * @return int32
 */
FORCE_INLINE
int32 voxel_surface_gap_page_count(const VoxelWindowSize* const size) NO_EXCEPT
{
    return size->chunks_x * size->chunks_z / VOXEL_SURFACE_GAP_SHARE;
}

/**
 * Returns the memory required for the gaps of a window
 *
 * @param const VoxelWindowSize* size Map window
 *
 * @return size_t
 */
inline
size_t voxel_surface_gaps_memory_size(const VoxelWindowSize* const size) NO_EXCEPT
{
    const size_t chunks = (size_t) size->chunks_x * size->chunks_z;
    const size_t pages = (size_t) voxel_surface_gap_page_count(size);

    return ALIGN_UP(sizeof(int16) * chunks, 64)
        + ALIGN_UP(sizeof(uint32) * VOXEL_SURFACE_GAP_COLUMNS * pages, 64)
        + ALIGN_UP(sizeof(int16) * pages, 64)
        + ALIGN_UP(sizeof(bool) * chunks, 64);
}

/**
 * Removes all gaps
 *
 * @param VoxelSurfaceGaps* gaps Gaps
 *
 * @return void
 */
inline
void voxel_surface_gaps_reset(VoxelSurfaceGaps* const gaps) NO_EXCEPT
{
    const size_t chunks = (size_t) gaps->chunks_x * gaps->chunks_z;
    memset(gaps->pages, 0xFF, sizeof(int16) * chunks);
    memset(gaps->dirty, 0, sizeof(bool) * chunks);
    gaps->dirty_count = 0;

    gaps->free_count = gaps->page_count;
    for (int32 i = 0; i < gaps->page_count; ++i) {
        gaps->free_pages[i] = (int16) (gaps->page_count - 1 - i);
    }
}

/**
 * Initializes the gaps inside of a memory block of voxel_surface_gaps_memory_size() bytes
 *
 * @param VoxelSurfaceGaps*         gaps    Gaps
 * @param byte*                     memory  Memory (64 byte aligned)
 * @param const VoxelWindowSize*    size    Map window
 *
 * @return void
 */
inline
void voxel_surface_gaps_init(
    VoxelSurfaceGaps* const __restrict gaps, byte* __restrict memory, const VoxelWindowSize* const __restrict size
) NO_EXCEPT
{
    static_assert(
        VOXEL_WORLD_CHUNKS_MAX * VOXEL_WORLD_CHUNKS_MAX / VOXEL_SURFACE_GAP_SHARE <= INT16_MAX,
        "The pages are int16"
    );

    const size_t chunks = (size_t) size->chunks_x * size->chunks_z;
    gaps->chunks_x = size->chunks_x;
    gaps->chunks_z = size->chunks_z;
    gaps->page_count = voxel_surface_gap_page_count(size);

    gaps->pages = (int16 *) memory;
    memory += ALIGN_UP(sizeof(int16) * chunks, 64);
    gaps->columns = (uint32 *) memory;
    memory += ALIGN_UP(sizeof(uint32) * VOXEL_SURFACE_GAP_COLUMNS * gaps->page_count, 64);
    gaps->free_pages = (int16 *) memory;
    memory += ALIGN_UP(sizeof(int16) * gaps->page_count, 64);
    gaps->dirty = (bool *) memory;

    voxel_surface_gaps_reset(gaps);
}

/**
 * Gaps of a chunk column
 *
 * @param const VoxelSurfaceGaps*   gaps    Gaps
 * @param int32                     cx      Chunk column of the window
 * @param int32                     cz      Chunk column of the window
 *
 * @return uint32* VOXEL_SURFACE_GAP_COLUMNS columns, NULL = no gaps (or outside of the window)
 */
FORCE_INLINE
uint32* voxel_surface_gap_page(const VoxelSurfaceGaps* const gaps, int32 cx, int32 cz) NO_EXCEPT
{
    if ((uint32) cx >= (uint32) gaps->chunks_x || (uint32) cz >= (uint32) gaps->chunks_z) {
        return NULL;
    }

    const int32 page = gaps->pages[cz * gaps->chunks_x + cx];

    return page < 0 ? NULL : gaps->columns + (size_t) page * VOXEL_SURFACE_GAP_COLUMNS;
}

/**
 * Sets the gaps of a chunk column
 *
 * @param VoxelSurfaceGaps* gaps    Gaps
 * @param int32             cx      Chunk column of the window
 * @param int32             cz      Chunk column of the window
 * @param const uint32*     columns VOXEL_SURFACE_GAP_COLUMNS columns, NULL = no gaps
 *
 * @return bool The gaps changed
 */
inline
bool voxel_surface_gap_page_set(
    VoxelSurfaceGaps* const __restrict gaps,
    int32 cx,
    int32 cz,
    const uint32* const __restrict columns
) NO_EXCEPT
{
    bool has_gaps = false;
    for (int32 i = 0; columns && i < VOXEL_SURFACE_GAP_COLUMNS && !has_gaps; ++i) {
        has_gaps = columns[i] != 0;
    }

    int16* const page = &gaps->pages[cz * gaps->chunks_x + cx];
    if (!has_gaps) {
        if (*page < 0) {
            return false;
        }

        gaps->free_pages[gaps->free_count++] = *page;
        *page = -1;

        return true;
    }

    int16 index = *page;
    if (index < 0) {
        if (!gaps->free_count) {
            return false;
        }

        index = gaps->free_pages[--gaps->free_count];
        if (!gaps->free_count) {
            LOG_1("[WARN] Surface: no pages left for the empty space below trees, bridges, ...");
        }
    } else if (memcmp(
        gaps->columns + (size_t) index * VOXEL_SURFACE_GAP_COLUMNS,
        columns,
        sizeof(uint32) * VOXEL_SURFACE_GAP_COLUMNS
    ) == 0) {
        return false;
    }

    memcpy(
        gaps->columns + (size_t) index * VOXEL_SURFACE_GAP_COLUMNS,
        columns,
        sizeof(uint32) * VOXEL_SURFACE_GAP_COLUMNS
    );
    *page = index;

    return true;
}

/**
 * Copies the gaps of a window of the same size
 *
 * The copy is only read, it has no free pages and no modified chunk columns.
 *
 * @param VoxelSurfaceGaps*         dst Copy
 * @param const VoxelSurfaceGaps*   src Gaps
 *
 * @return void
 */
inline
void voxel_surface_gaps_copy(
    VoxelSurfaceGaps* const __restrict dst,
    const VoxelSurfaceGaps* const __restrict src
) NO_EXCEPT
{
    ASSERT_TRUE(dst->chunks_x == src->chunks_x && dst->chunks_z == src->chunks_z);

    const int32 chunks = src->chunks_x * src->chunks_z;
    memcpy(dst->pages, src->pages, sizeof(int16) * chunks);
    dst->free_count = 0;

    for (int32 i = 0; i < chunks; ++i) {
        const int32 page = dst->pages[i];
        if (page >= 0) {
            const size_t offset = (size_t) page * VOXEL_SURFACE_GAP_COLUMNS;
            memcpy(dst->columns + offset, src->columns + offset, sizeof(uint32) * VOXEL_SURFACE_GAP_COLUMNS);
        }
    }
}

/**
 * Moves the gaps with the map window, the chunk columns that enter the window have no gaps
 *
 * @param VoxelSurfaceGaps* gaps    Gaps
 * @param int32             dx      Window movement in chunks
 * @param int32             dz      Window movement in chunks
 *
 * @return void
 */
inline
void voxel_surface_gaps_shift(VoxelSurfaceGaps* const gaps, int32 dx, int32 dz) NO_EXCEPT
{
    // The pages of the chunk columns that leave the window are unused
    for (int32 z = 0; z < gaps->chunks_z; ++z)
    for (int32 x = 0; x < gaps->chunks_x; ++x) {
        if ((uint32) (x - dx) >= (uint32) gaps->chunks_x || (uint32) (z - dz) >= (uint32) gaps->chunks_z) {
            voxel_surface_gap_page_set(gaps, x, z, NULL);
        }
    }

    // In the direction that doesn't overwrite unread chunk columns
    for (int32 i = 0; i < gaps->chunks_z; ++i) {
        const int32 z = dz >= 0 ? i : gaps->chunks_z - 1 - i;
        for (int32 j = 0; j < gaps->chunks_x; ++j) {
            const int32 x = dx >= 0 ? j : gaps->chunks_x - 1 - j;
            const bool is_inside = (uint32) (x + dx) < (uint32) gaps->chunks_x
                && (uint32) (z + dz) < (uint32) gaps->chunks_z;

            gaps->pages[z * gaps->chunks_x + x] = is_inside
                ? gaps->pages[(z + dz) * gaps->chunks_x + x + dx]
                : (int16) -1;
        }
    }
}

/**
 * Replaces the crowns of a chunk column by the ground below them
 *
 * @param const uint32* columns Gaps of the chunk column
 * @param int16*        heights Highest voxels -> ground (first column of the chunk)
 * @param uint8*        types   Types of the highest voxels -> types of the ground
 * @param int32         stride  Row stride of heights/types
 *
 * @return void
 */
inline
void voxel_surface_gap_ground(
    const uint32* const __restrict columns,
    int16* const __restrict heights,
    uint8* const __restrict types,
    int32 stride
) NO_EXCEPT
{
    for (int32 z = 0; z < CHUNK_SIZE; ++z)
    for (int32 x = 0; x < CHUNK_SIZE; ++x) {
        const uint32 column = columns[z * CHUNK_SIZE + x];
        if (!column) {
            continue;
        }

        const size_t i = (size_t) z * stride + x;
        heights[i] = (int16) oms_max(heights[i] - voxel_surface_gap_height(column), -1);
        types[i] = voxel_surface_gap_ground_type(column);
    }
}

/**
 * Voxel of a column
 *
 * @param const VoxelSurfaceGapVoxels*  voxels      Voxels
 * @param int32                         column      Column of the chunk (z * CHUNK_SIZE + x)
 * @param int32                         y           Voxel y
 * @param int32                         base        Height of the base terrain
 * @param int32                         base_type   Type of the base terrain
 *
 * @return int32 VoxelType or VOXEL_SURFACE_GAP_VOXEL_UNKNOWN (only above the base terrain)
 */
FORCE_INLINE
int32 voxel_surface_gap_voxel(
    const VoxelSurfaceGapVoxels* const voxels,
    int32 column,
    int32 y,
    int32 base,
    int32 base_type
) NO_EXCEPT
{
    const int32 i = voxels->first - y / CHUNK_SIZE;
    if (i < VOXEL_SURFACE_GAP_CHUNKS) {
        if (voxels->voxels[i]) {
            return voxels->voxels[i][(y % CHUNK_SIZE) * CHUNK_SIZE * CHUNK_SIZE + column];
        } else if (voxels->types[i] >= 0) {
            return voxels->types[i];
        }
    }

    // The base terrain is solid below its surface
    if (y <= base) {
        return voxel_world_surface_material(base_type ? base_type : (int32) VOXEL_STONE, base - y);
    }

    return i < VOXEL_SURFACE_GAP_CHUNKS && voxels->types[i] == VOXEL_SURFACE_GAP_VOXEL_BASE
        ? (int32) VOXEL_AIR
        : VOXEL_SURFACE_GAP_VOXEL_UNKNOWN;
}

/**
 * Does the voxel belong to the surface (solid + visible in the game)?
 *
 * @param uint32 type Voxel type
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_surface_voxel_is_solid(uint32 type) NO_EXCEPT
{
    return (voxel_flags(type) & (VOXEL_FLAG_SOLID | VOXEL_FLAG_EDITOR_ONLY)) == VOXEL_FLAG_SOLID;
}

/**
 * Can a column have a gap? Caves below the terrain are not part of the surface
 *
 * @param int32 top         Highest solid voxel
 * @param uint8 top_type    Type of the highest solid voxel
 * @param int32 base        Height of the base terrain
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_surface_has_gap(int32 top, uint8 top_type, int32 base) NO_EXCEPT
{
    return top > base || (voxel_flags(top_type) & VOXEL_FLAG_TREE);
}

/**
 * Describes what is below the highest voxel of a column
 *
 * Trees: the crown reaches down to the lowest leaf, the space between the leaves is not empty. The wood that stands on
 * the ground is the trunk, the wood of the branches below the leaves is ignored.
 * Everything else: the crown ends at the first empty voxel.
 *
 * @param const VoxelSurfaceGapVoxels*  voxels      Voxels
 * @param int32                         column      Column of the chunk (z * CHUNK_SIZE + x)
 * @param int32                         top         Highest solid voxel
 * @param uint8                         top_type    Type of the highest solid voxel
 * @param int32                         base        Height of the base terrain
 * @param uint8                         base_type   Type of the base terrain
 *
 * @return uint32 voxel_surface_gap_pack(), 0 = solid down to the ground
 */
inline
uint32 voxel_surface_gap_find(
    const VoxelSurfaceGapVoxels* const voxels,
    int32 column,
    int32 top,
    uint8 top_type,
    int32 base,
    uint8 base_type
) NO_EXCEPT
{
    if (!voxel_surface_has_gap(top, top_type, base)) {
        return 0;
    }

    int32 y = top;
    int32 type = VOXEL_AIR;
    int32 crown_bottom = top;
    int32 trunk = VOXEL_AIR;

    if (voxel_flags(top_type) & VOXEL_FLAG_TREE) {
        int32 lowest_leaf = -1;
        bool is_connected = true;

        for (; y >= 0; --y) {
            type = voxel_surface_gap_voxel(voxels, column, y, base, base_type);
            if (type == VOXEL_SURFACE_GAP_VOXEL_UNKNOWN) {
                // Nothing is known about it -> empty down to the base terrain
                trunk = VOXEL_AIR;
                y = base + 1;
                continue;
            }

            if (!voxel_surface_voxel_is_solid((uint32) type)) {
                trunk = VOXEL_AIR;
                is_connected = false;
                continue;
            }

            const uint32 flags = voxel_flags((uint32) type);
            if (!(flags & VOXEL_FLAG_TREE)) {
                break;
            }

            trunk = type;
            if (flags & VOXEL_FLAG_LEAVES) {
                trunk = VOXEL_AIR;
                lowest_leaf = y;
            }

            if (is_connected) {
                crown_bottom = y;
            }
        }

        if (lowest_leaf >= 0) {
            crown_bottom = lowest_leaf;
        } else if (crown_bottom == y + 1) {
            // Only the trunk
            crown_bottom = top + 1;
        }
    } else {
        for (; y >= 0; --y) {
            type = voxel_surface_gap_voxel(voxels, column, y, base, base_type);
            if (type == VOXEL_SURFACE_GAP_VOXEL_UNKNOWN || (y <= base && voxel_surface_voxel_is_solid((uint32) type))) {
                return 0;
            } else if (!voxel_surface_voxel_is_solid((uint32) type)) {
                break;
            }
            crown_bottom = y;
        }

        for (; y >= 0; --y) {
            type = voxel_surface_gap_voxel(voxels, column, y, base, base_type);
            if (type == VOXEL_SURFACE_GAP_VOXEL_UNKNOWN) {
                y = base + 1;
            } else if (voxel_surface_voxel_is_solid((uint32) type)) {
                break;
            }
        }
    }

    const int32 crown = top - crown_bottom + 1;
    const int32 gap = crown_bottom - 1 - y;
    if (crown > VOXEL_SURFACE_CROWN_MAX || gap > VOXEL_SURFACE_GAP_MAX || crown + gap <= 0) {
        return 0;
    }

    return voxel_surface_gap_pack(crown, gap, y < 0 ? (int32) VOXEL_AIR : type, trunk, top_type);
}

/**
 * Updates the gaps of a chunk column
 *
 * @param VoxelSurfaceGaps*            gaps        Gaps
 * @param int32                         cx          Chunk column of the window
 * @param int32                         cz          Chunk column of the window
 * @param const VoxelSurfaceGapVoxels* voxels      Voxels of the chunk column
 * @param const int16*                  heights     Highest voxels (first column of the chunk)
 * @param const uint8*                  types       Types of the highest voxels
 * @param const int16*                  base_heights Base terrain
 * @param const uint8*                  base_types  Types of the base terrain
 * @param int32                         stride      Row stride of the surface
 *
 * @return bool The gaps changed
 */
inline
bool voxel_surface_gaps_chunk_update(
    VoxelSurfaceGaps* const __restrict gaps, int32 cx, int32 cz,
    const VoxelSurfaceGapVoxels* const __restrict voxels,
    const int16* const __restrict heights, const uint8* const __restrict types,
    const int16* const __restrict base_heights, const uint8* const __restrict base_types,
    int32 stride
) NO_EXCEPT
{
    uint32 columns[VOXEL_SURFACE_GAP_COLUMNS];
    for (int32 z = 0; z < CHUNK_SIZE; ++z)
    for (int32 x = 0; x < CHUNK_SIZE; ++x) {
        const size_t i = (size_t) z * stride + x;
        columns[z * CHUNK_SIZE + x] = voxel_surface_gap_find(
            voxels, z * CHUNK_SIZE + x, heights[i], types[i], base_heights[i], base_types[i]
        );
    }

    return voxel_surface_gap_page_set(gaps, cx, cz, columns);
}

/**
 * Highest voxel of the columns that can have a gap
 *
 * @param const int16*  heights         Highest voxels (first column of the chunk)
 * @param const uint8*  types           Types of the highest voxels
 * @param const int16*  base_heights    Base terrain
 * @param int32         stride          Row stride of the surface
 *
 * @return int32 -1 = no column of the chunk can have a gap
 */
inline
int32 voxel_surface_gaps_chunk_top(
    const int16* const __restrict heights,
    const uint8* const __restrict types,
    const int16* const __restrict base_heights,
    int32 stride
) NO_EXCEPT
{
    int32 top = -1;
    for (int32 z = 0; z < CHUNK_SIZE; ++z)
    for (int32 x = 0; x < CHUNK_SIZE; ++x) {
        const size_t i = (size_t) z * stride + x;
        if (heights[i] > top && voxel_surface_has_gap(heights[i], types[i], base_heights[i])) {
            top = heights[i];
        }
    }

    return top;
}

#endif
