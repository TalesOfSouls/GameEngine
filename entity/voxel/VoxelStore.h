/**
 * Voxel cache around the camera (the voxel data of the editable area)
 *
 * The voxels of all chunks within VOXEL_CACHE_RADIUS (chebyshev, x/z) and VOXEL_CACHE_RADIUS_Y (y)
 * of the center chunk are kept in memory (a 3D box, the vertical frame is far too high for whole chunk columns).
 * The editable area is VOXEL_EDIT_RADIUS / _Y (= the LOD 0 area of the near LODs), the extra ring contains
 * the neighbors needed to mesh the border chunks of the editable area.
 *
 * Slots are addressed toroidally (x/y/z mod dim): when the center moves only the chunks that left the
 * area are written (if modified) and replaced by the chunks that entered it.
 *
 * Memory: most chunks of the box are uniform (all air above the terrain, all stone below it). A uniform chunk
 * points to a shared read only chunk of its type, only chunks with different voxels get a chunk of the pool
 * (VOXEL_POOL_CHUNKS, the first modification of a uniform chunk allocates one).
 *
 * A chunk that was never stored is generated from the base surface of the map.
 *
 * The rendered faces are derived from this data, never the other way around.
 *
 * Threading: the update thread modifies voxels only while no voxel job runs,
 * jobs only read voxels except for the recenter step (structural phase).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_STORE_H
#define COMS_ENTITY_VOXEL_VOXEL_STORE_H

#include "../../stdlib/Stdlib.h"
#include "../../hash/GeneralHash.h"
#include "VoxelWorldConfig.h"
#include "VoxelTypes.h"
#include "VoxelChunkCodec.h"
#include "VoxelTerrainStorage.h"
#include "VoxelTerrainSurface.h"

// Editable area: same as the LOD 0 area of the near LODs (VOXEL_WORLD_LOD_DISTANCE[0], checked in VoxelMesher.h)
#define VOXEL_EDIT_RADIUS 8
#define VOXEL_EDIT_RADIUS_Y 8

// + 1 ring of neighbors for the meshing of the border chunks
#define VOXEL_CACHE_RADIUS (VOXEL_EDIT_RADIUS + 1)
#define VOXEL_CACHE_RADIUS_Y (VOXEL_EDIT_RADIUS_Y + 1)
#define VOXEL_CACHE_DIM (2 * VOXEL_CACHE_RADIUS + 1)
#define VOXEL_CACHE_DIM_Y (2 * VOXEL_CACHE_RADIUS_Y + 1)

// The slots are addressed toroidally with a power of two per axis (mask instead of a modulo by the cache size,
// every voxel access computes the slot). Larger than the cache -> the chunks of the cache never share a slot.
// The slots only contain the chunk state (~40 B), the voxels are in the pool
#define VOXEL_SLOT_DIM 32
#define VOXEL_SLOT_MASK (VOXEL_SLOT_DIM - 1)
#define VOXEL_CACHE_SLOTS (VOXEL_SLOT_DIM * VOXEL_SLOT_DIM * VOXEL_SLOT_DIM)

static_assert(VOXEL_SLOT_DIM >= VOXEL_CACHE_DIM && VOXEL_SLOT_DIM >= VOXEL_CACHE_DIM_Y, "The slot grid must cover the cache");
static_assert((VOXEL_SLOT_DIM & VOXEL_SLOT_MASK) == 0, "The slot grid must be a power of two");

// Voxel coordinate -> chunk coordinate / local coordinate (arithmetic shift = floor division for negative values)
#define VOXEL_CHUNK_SHIFT 5
#define VOXEL_CHUNK_MASK (CHUNK_SIZE - 1)
static_assert((1 << VOXEL_CHUNK_SHIFT) == CHUNK_SIZE, "VOXEL_CHUNK_SHIFT must match CHUNK_SIZE");

// Chunks with individual voxels (32 KB each), the box has ~1000 - 2500 of them on usual terrain
#define VOXEL_POOL_CHUNKS 3072

enum VoxelSlotState : byte {
    VOXEL_SLOT_EMPTY,
    VOXEL_SLOT_LOADED,
};

struct VoxelSlot {
    v3_int32 coord;

    // @type VoxelSlotState
    byte state;

    // voxels is a chunk of the pool (modifiable), otherwise the shared uniform chunk of a type (read only)
    bool pooled;

    // The chunk may contain editor only voxels (e.g. barriers), they are not part of the surface
    // Conservative: set when such a voxel is placed/loaded, only cleared when the slot is released
    bool editor_only;

    // The chunk may contain baked objects (voxel_is_model), same rules as editor_only
    bool has_models;

    // The chunk may contain liquid voxels, same rules as editor_only
    bool has_liquids;

    // The chunk may contain voxels of the material pass, same rules as editor_only
    bool has_materials;

    // Revision of the chunk in the storage (0 = never saved)
    uint32 revision;

    // Incremented by every modification
    uint32 edit_counter;

    // edit_counter of the last successful save (edit_counter != saved_counter -> dirty)
    uint32 saved_counter;

    // Content stamp: unique per content of the store (new value with every load + modification, never reused,
    // moves with the slot when the window shifts) -> results derived from the chunk can be cached with it
    uint64 stamp;

    uint8* voxels;
};

struct VoxelStore {
    // Map window (chunks outside of it are air)
    VoxelWindowSize window_size;

    // Center chunk
    v3_int32 center;
    bool has_center;

    VoxelSlot slots[VOXEL_CACHE_SLOTS];

    // Pool chunks + free list
    uint8* pool;
    int32 pool_free[VOXEL_POOL_CHUNKS];
    int32 pool_free_count;

    // Shared read only chunks per type (uniform chunks)
    uint8* uniform[VOXEL_TYPE_COUNT];

    // Scratch chunk (loading)
    uint8* scratch;

    // Statistics of the last recenter
    int32 last_loaded;
    int32 last_saved;

    // Chunks that couldn't be loaded because the pool was full (not editable, rendered from the surface)
    int32 pool_exhausted;

    // Number of slots with VoxelSlot::editor_only, 0 -> above the surface everything is air
    int32 editor_only_chunks;

    // Number of slots with VoxelSlot::has_models
    int32 model_chunks;

    // Number of slots with VoxelSlot::has_liquids
    int32 liquid_chunks;

    // Number of slots with VoxelSlot::has_materials
    int32 material_chunks;

    // Incremented by every change of the voxel content (edits, loads, recenter, shift, clear)
    // Results derived from the voxels (e.g. the crosshair raycast) can be reused while it is unchanged
    uint32 version;

    // Last assigned VoxelSlot::stamp (0 = no content)
    uint64 stamp;

    // Runtime SIMD step size of the chunk generation/scans + the meshing of the chunks,
    // >= 16 = AVX512, >= 8 = AVX2, >= 4 = SSE/NEON/SVE path, 1 = scalar (set by the app after the init)
    int32 simd_steps;
};

/**
 * Returns the memory required for the voxels of the store
 *
 * @return size_t
 */
FORCE_INLINE
size_t voxel_store_memory_size() NO_EXCEPT
{
    return ((size_t) VOXEL_POOL_CHUNKS + VOXEL_TYPE_COUNT + 1) * VOXEL_CHUNK_VOXELS;
}

/**
 * Initializes the store
 *
 * The map window (window_size) is set by the owner of the map.
 *
 * @param VoxelStore*   store   Store
 * @param byte*         memory  Voxel memory of voxel_store_memory_size() bytes (64 byte aligned)
 *
 * @return void
 */
inline
void voxel_store_init(VoxelStore* const __restrict store, byte* __restrict memory) NO_EXCEPT
{
    store->center = {0, 0, 0};
    store->has_center = false;
    store->last_loaded = 0;
    store->last_saved = 0;
    store->pool_exhausted = 0;
    store->editor_only_chunks = 0;
    store->model_chunks = 0;
    store->liquid_chunks = 0;
    store->material_chunks = 0;
    ++store->version;

    // The stamp isn't reset, otherwise a chunk of the new map could have the same stamp as one of the previous map
    store->simd_steps = 1;

    store->pool = (uint8 *) memory;
    memory += (size_t) VOXEL_POOL_CHUNKS * VOXEL_CHUNK_VOXELS;

    for (int32 t = 0; t < VOXEL_TYPE_COUNT; ++t) {
        store->uniform[t] = (uint8 *) memory;
        memset(memory, t, VOXEL_CHUNK_VOXELS);
        memory += VOXEL_CHUNK_VOXELS;
    }

    store->scratch = (uint8 *) memory;

    store->pool_free_count = VOXEL_POOL_CHUNKS;
    for (int32 i = 0; i < VOXEL_POOL_CHUNKS; ++i) {
        store->pool_free[i] = VOXEL_POOL_CHUNKS - 1 - i;
    }

    for (int32 i = 0; i < VOXEL_CACHE_SLOTS; ++i) {
        VoxelSlot* const slot = &store->slots[i];
        slot->coord = {0, 0, 0};
        slot->state = VOXEL_SLOT_EMPTY;
        slot->pooled = false;
        slot->editor_only = false;
        slot->has_models = false;
        slot->has_liquids = false;
        slot->has_materials = false;
        slot->revision = 0;
        slot->edit_counter = 0;
        slot->saved_counter = 0;
        slot->stamp = 0;
        slot->voxels = store->uniform[VOXEL_AIR];
    }
}

/**
 * Releases the pool chunk of a slot (the slot becomes uniform air)
 *
 * @param VoxelStore*   store   Store
 * @param VoxelSlot*    slot    Slot
 *
 * @return void
 */
FORCE_INLINE
void voxel_slot_editor_only_set(
    VoxelStore* const __restrict store,
    VoxelSlot* const __restrict slot,
    bool editor_only
) NO_EXCEPT
{
    if (slot->editor_only != editor_only) {
        slot->editor_only = editor_only;
        store->editor_only_chunks += editor_only ? 1 : -1;
    }
}

FORCE_INLINE
void voxel_slot_models_set(
    VoxelStore* const __restrict store,
    VoxelSlot* const __restrict slot,
    bool has_models
) NO_EXCEPT
{
    if (slot->has_models != has_models) {
        slot->has_models = has_models;
        store->model_chunks += has_models ? 1 : -1;
    }
}

FORCE_INLINE
void voxel_slot_liquids_set(
    VoxelStore* const __restrict store,
    VoxelSlot* const __restrict slot,
    bool has_liquids
) NO_EXCEPT
{
    if (slot->has_liquids != has_liquids) {
        slot->has_liquids = has_liquids;
        store->liquid_chunks += has_liquids ? 1 : -1;
    }
}

FORCE_INLINE
void voxel_slot_materials_set(
    VoxelStore* const __restrict store,
    VoxelSlot* const __restrict slot,
    bool has_materials
) NO_EXCEPT
{
    if (slot->has_materials != has_materials) {
        slot->has_materials = has_materials;
        store->material_chunks += has_materials ? 1 : -1;
    }
}

FORCE_INLINE
void voxel_slot_release(VoxelStore* const __restrict store, VoxelSlot* const __restrict slot) NO_EXCEPT
{
    if (slot->pooled) {
        store->pool_free[store->pool_free_count++] = (int32) ((slot->voxels - store->pool) / VOXEL_CHUNK_VOXELS);
        slot->pooled = false;
    }

    voxel_slot_editor_only_set(store, slot, false);
    voxel_slot_models_set(store, slot, false);
    voxel_slot_liquids_set(store, slot, false);
    voxel_slot_materials_set(store, slot, false);
    slot->voxels = store->uniform[VOXEL_AIR];
}

#if defined(__SSE4_2__)
    #include "VoxelStoreSse.h"
#endif

#if defined(__AVX2__)
    #include "VoxelStoreAvx2.h"
#endif

#if defined(__AVX512F__)
    #include "VoxelStoreAvx512.h"
#endif

#if defined(__ARM_NEON)
    #include "VoxelStoreNeon.h"
#endif

#if defined(__ARM_FEATURE_SVE)
    #include "VoxelStoreSve.h"
#endif

/**
 * Checks if a chunk contains voxels with a flag (e.g. barriers)
 *
 * @param const uint8*  voxels  Chunk voxels
 * @param uint32        flag    VoxelTypeFlag
 * @param int32         steps   Runtime SIMD step size (VoxelStore::simd_steps), >= 16 = AVX512, >= 8 = AVX2, >= 4 = SSE/NEON/SVE path
 *
 * @return bool
 */
inline
bool voxel_chunk_has_flag(const uint8* const voxels, uint32 flag, MAYBE_UNUSED int32 steps) NO_EXCEPT
{
    // 0xFF per type with the flag: all byte values (scalar lookup without range check), the SIMD paths only use
    // the first VOXEL_TABLE_SIZE entries
    alignas(32) uint8 table[256] = {};
    for (int32 t = 0; t < VOXEL_TYPE_COUNT; ++t) {
        table[t] = (VOXEL_TYPES[(uint32) t].flags & flag) ? 0xFF : 0x00;
    }

    #if defined(__ARM_FEATURE_SVE)
        if (steps >= 4) {
            return voxel_chunk_has_type_sve(voxels, table);
        }
    #elif defined(__ARM_NEON)
        if (steps >= 4) {
            return voxel_chunk_has_type_neon(voxels, table);
        }
    #endif

    #if defined(__AVX512F__)
        if (steps >= 16) {
            return voxel_chunk_has_type_64(voxels, table);
        }
    #endif

    #if defined(__AVX2__)
        if (steps >= 8) {
            return voxel_chunk_has_type_32(voxels, table);
        }
    #endif

    #if defined(__SSE4_2__)
        if (steps >= 4) {
            return voxel_chunk_has_type_16(voxels, table);
        }
    #endif

    for (int32 i = 0; i < VOXEL_CHUNK_VOXELS; ++i) {
        if (table[voxels[i]]) {
            return true;
        }
    }

    return false;
}

/**
 * Checks if a chunk contains baked objects
 *
 * @param const uint8* voxels Chunk voxels
 *
 * @return bool
 */
inline
bool voxel_chunk_has_models(const uint8* const voxels) NO_EXCEPT
{
    static_assert(VOXEL_MODEL_FIRST == 0x80, "The baked objects are found by their high bit");

    uint64 bits = 0;
    for (int32 i = 0; i < VOXEL_CHUNK_VOXELS; i += (int32) sizeof(uint64)) {
        uint64 word;
        memcpy(&word, voxels + i, sizeof(word));
        bits |= word;
    }

    return (bits & 0x8080808080808080ULL) != 0;
}

/**
 * Gives a slot its own pool chunk (copy of the current voxels)
 *
 * @param VoxelStore*   store   Store
 * @param VoxelSlot*    slot    Slot
 *
 * @return bool false if the pool is full
 */
inline
bool voxel_slot_own(VoxelStore* const __restrict store, VoxelSlot* const __restrict slot) NO_EXCEPT
{
    if (slot->pooled) {
        return true;
    }

    if (!store->pool_free_count) {
        return false;
    }

    uint8* const voxels = store->pool + (size_t) store->pool_free[--store->pool_free_count] * VOXEL_CHUNK_VOXELS;
    memcpy(voxels, slot->voxels, VOXEL_CHUNK_VOXELS);
    slot->voxels = voxels;
    slot->pooled = true;

    return true;
}

/**
 * Sets the voxels of a slot (uniform data uses the shared chunk, otherwise a pool chunk)
 *
 * @param VoxelStore*   store   Store
 * @param VoxelSlot*    slot    Slot (released)
 * @param const uint8*  voxels  Voxels (e.g. the scratch chunk)
 *
 * @return bool false if the pool is full
 */
inline
bool voxel_slot_assign(
    VoxelStore* const __restrict store,
    VoxelSlot* const __restrict slot,
    const uint8* const __restrict voxels
) NO_EXCEPT
{
    uint8 uniform;
    if (voxel_chunk_uniform(voxels, &uniform) && uniform < VOXEL_TYPE_COUNT) {
        slot->voxels = store->uniform[uniform];

        return true;
    }

    slot->voxels = (uint8 *) voxels;
    const bool owned = voxel_slot_own(store, slot);
    if (!owned) {
        slot->voxels = store->uniform[VOXEL_AIR];
    }

    return owned;
}

/**
 * Checks if a chunk is part of the map window (x/z) + the vertical frame
 *
 * @param const VoxelWindowSize*    size    Map window
 * @param v3_int32                  chunk   Chunk coordinate
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_world_chunk_is_in_map(const VoxelWindowSize* const size, v3_int32 chunk) NO_EXCEPT
{
    return (uint32) (chunk.x - size->origin_x) < (uint32) size->chunks_x
        && (uint32) (chunk.y - VOXEL_WORLD_ORIGIN_Y) < VOXEL_WORLD_CHUNKS_Y
        && (uint32) (chunk.z - size->origin_z) < (uint32) size->chunks_z;
}

/**
 * Returns the slot of a chunk coordinate (the slot may hold a different chunk)
 *
 * @param VoxelStore*   store   Store
 * @param v3_int32      chunk   Chunk coordinate
 *
 * @return VoxelSlot* NULL outside of the vertical frame
 */
FORCE_INLINE
VoxelSlot* voxel_store_slot(VoxelStore* const store, v3_int32 chunk) NO_EXCEPT
{
    if ((uint32) (chunk.y - VOXEL_WORLD_ORIGIN_Y) >= VOXEL_WORLD_CHUNKS_Y) {
        return NULL;
    }

    // Two's complement: & = positive modulo also for negative coordinates
    const int32 x = chunk.x & VOXEL_SLOT_MASK;
    const int32 y = chunk.y & VOXEL_SLOT_MASK;
    const int32 z = chunk.z & VOXEL_SLOT_MASK;

    return &store->slots[(y * VOXEL_SLOT_DIM + z) * VOXEL_SLOT_DIM + x];
}

/**
 * Returns the loaded slot of a chunk
 *
 * @param const VoxelStore* store   Store
 * @param v3_int32          chunk   Chunk coordinate
 *
 * @return VoxelSlot* NULL if the chunk is not in memory
 */
FORCE_INLINE
VoxelSlot* voxel_store_chunk(VoxelStore* const store, v3_int32 chunk) NO_EXCEPT
{
    VoxelSlot* const slot = voxel_store_slot(store, chunk);

    return slot
        && slot->state == VOXEL_SLOT_LOADED
        && slot->coord.x == chunk.x && slot->coord.y == chunk.y && slot->coord.z == chunk.z
        ? slot
        : NULL;
}

/**
 * Content key of a chunk + its 26 neighbors, for results that are derived from these voxels
 *
 * A neighbor that is not in memory is decided by its coordinate alone (stone below the frame, air above/outside
 * of the map, unknown otherwise) -> stamp 0. The stamps are never reused -> the key changes with every
 * load + modification of these chunks.
 *
 * @param VoxelStore*   store   Store
 * @param v3_int32      chunk   Chunk coordinate
 *
 * @return uint64 0 if the chunk is not in memory
 */
inline
uint64 voxel_store_area_key(VoxelStore* const store, v3_int32 chunk) NO_EXCEPT
{
    if (!voxel_store_chunk(store, chunk)) {
        return 0;
    }

    uint64 stamps[27];
    int32 i = 0;
    for (int32 dy = -1; dy <= 1; ++dy)
    for (int32 dz = -1; dz <= 1; ++dz)
    for (int32 dx = -1; dx <= 1; ++dx) {
        const VoxelSlot* const slot = voxel_store_chunk(store, {chunk.x + dx, chunk.y + dy, chunk.z + dz});
        stamps[i++] = slot ? slot->stamp : 0;
    }

    const uint64 key = hash_murmur3_64(stamps, sizeof(stamps));

    return key ? key : 1;
}

/**
 * Converts a world voxel coordinate into a chunk coordinate
 *
 * @param int32 x World voxel x
 * @param int32 y World voxel y
 * @param int32 z World voxel z
 *
 * @return v3_int32
 */
FORCE_INLINE
v3_int32 voxel_chunk_of(int32 x, int32 y, int32 z) NO_EXCEPT
{
    return {
        x >> VOXEL_CHUNK_SHIFT,
        y >> VOXEL_CHUNK_SHIFT,
        z >> VOXEL_CHUNK_SHIFT
    };
}

enum VoxelQuery : int32 {
    // The voxel is not in memory (outside of the cache)
    VOXEL_UNKNOWN = -1,
};

/**
 * Returns a voxel
 *
 * Below the vertical frame = stone (the ground has no bottom faces), above the frame / outside of the window = air.
 *
 * @param VoxelStore*   store   Store
 * @param int32         x       World voxel x
 * @param int32         y       World voxel y
 * @param int32         z       World voxel z
 *
 * @return int32 Voxel type or VOXEL_UNKNOWN
 */
inline
int32 voxel_store_get(VoxelStore* const store, int32 x, int32 y, int32 z) NO_EXCEPT
{
    if (y < VOXEL_WORLD_ORIGIN_Y * CHUNK_SIZE) {
        return VOXEL_STONE;
    }

    if (y >= (VOXEL_WORLD_ORIGIN_Y + VOXEL_WORLD_CHUNKS_Y) * CHUNK_SIZE) {
        return VOXEL_AIR;
    }

    const v3_int32 chunk = voxel_chunk_of(x, y, z);
    if (!voxel_world_chunk_is_in_map(&store->window_size, chunk)) {
        return VOXEL_AIR;
    }

    const VoxelSlot* const slot = voxel_store_chunk(store, chunk);
    if (!slot) {
        return VOXEL_UNKNOWN;
    }

    return slot->voxels[voxel_index(x & VOXEL_CHUNK_MASK, y & VOXEL_CHUNK_MASK, z & VOXEL_CHUNK_MASK)];
}

/**
 * Voxels of a chunk for repeated lookups within the same chunk (same result as voxel_store_get per voxel)
 *
 * @param VoxelStore*   store   Store
 * @param v3_int32      chunk   Chunk coordinate
 * @param int32*        type    Type of every voxel of the chunk if NULL is returned (VOXEL_UNKNOWN = not in memory)
 *
 * @return const uint8* Voxels (index with voxel_index()), NULL if the whole chunk has the type *type
 */
inline
const uint8* voxel_store_chunk_voxels(
    VoxelStore* const __restrict store,
    v3_int32 chunk,
    int32* const __restrict type
) NO_EXCEPT
{
    // Same as the y checks of voxel_store_get() (>> is a floor division)
    if (chunk.y < VOXEL_WORLD_ORIGIN_Y) {
        *type = VOXEL_STONE;

        return NULL;
    }

    if (chunk.y >= VOXEL_WORLD_ORIGIN_Y + VOXEL_WORLD_CHUNKS_Y
        || !voxel_world_chunk_is_in_map(&store->window_size, chunk)
    ) {
        *type = VOXEL_AIR;

        return NULL;
    }

    const VoxelSlot* const slot = voxel_store_chunk(store, chunk);
    if (!slot) {
        *type = VOXEL_UNKNOWN;

        return NULL;
    }

    return slot->voxels;
}

enum VoxelColumnResult : int32 {
    // A solid voxel was found
    VOXEL_COLUMN_FOUND,

    // No solid voxel in the range
    VOXEL_COLUMN_NONE,

    // A chunk of the range is not in memory
    VOXEL_COLUMN_UNKNOWN,
};

/**
 * Highest solid voxel of a column in [lo, hi] (same result as voxel_store_get per voxel from hi down to lo)
 *
 * Walks chunk by chunk: one slot lookup per chunk, uniform chunks are decided at once (air = 32 voxels skipped),
 * the voxels of a mixed chunk are read with a pointer (no address computation per voxel).
 *
 * @param VoxelStore*   store   Store
 * @param int32         x       World voxel x
 * @param int32         z       World voxel z
 * @param int32         hi      Highest voxel y
 * @param int32         lo      Lowest voxel y (>= the bottom of the vertical frame)
 * @param int32*        y       FOUND: y of the voxel, NONE: lo - 1, UNKNOWN: y of the first voxel that is not in memory (output)
 *
 * @return VoxelColumnResult
 */
inline
VoxelColumnResult voxel_store_column_solid(
    VoxelStore* const __restrict store,
    int32 x, int32 z,
    int32 hi, int32 lo,
    int32* const __restrict y
) NO_EXCEPT
{
    ASSERT_TRUE(lo >= VOXEL_WORLD_ORIGIN_Y * CHUNK_SIZE);

    const int32 cx = x >> VOXEL_CHUNK_SHIFT;
    const int32 cz = z >> VOXEL_CHUNK_SHIFT;

    // Outside of the window everything is air
    if ((uint32) (cx - store->window_size.origin_x) >= (uint32) store->window_size.chunks_x
        || (uint32) (cz - store->window_size.origin_z) >= (uint32) store->window_size.chunks_z
    ) {
        *y = lo - 1;

        return VOXEL_COLUMN_NONE;
    }

    const int32 lx = x & VOXEL_CHUNK_MASK;
    const int32 lz = z & VOXEL_CHUNK_MASK;

    // Above the vertical frame everything is air
    int32 vy = oms_min(hi, (VOXEL_WORLD_ORIGIN_Y + VOXEL_WORLD_CHUNKS_Y) * CHUNK_SIZE - 1);

    while (vy >= lo) {
        const int32 cy = vy >> VOXEL_CHUNK_SHIFT;
        const VoxelSlot* const slot = voxel_store_chunk(store, {cx, cy, cz});
        if (!slot) {
            *y = vy;

            return VOXEL_COLUMN_UNKNOWN;
        }

        const int32 chunk_lo = oms_max(cy << VOXEL_CHUNK_SHIFT, lo);

        // Uniform chunk (shared voxels of one type)
        if (!slot->pooled) {
            if (voxel_type_is_solid(slot->voxels[0])) {
                *y = vy;

                return VOXEL_COLUMN_FOUND;
            }

            vy = chunk_lo - 1;
            continue;
        }

        // y is the outermost axis of the chunk layout
        const uint8* voxel = slot->voxels + voxel_index(lx, vy & VOXEL_CHUNK_MASK, lz);
        for (; vy >= chunk_lo; --vy, voxel -= CHUNK_SIZE * CHUNK_SIZE) {
            if (voxel_type_is_solid(*voxel)) {
                *y = vy;

                return VOXEL_COLUMN_FOUND;
            }
        }
    }

    *y = lo - 1;

    return VOXEL_COLUMN_NONE;
}

/**
 * Checks if a chunk is dirty (modified since the last save)
 *
 * @param const VoxelSlot* slot Slot
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_slot_is_dirty(const VoxelSlot* const slot) NO_EXCEPT
{
    return (slot->state == VOXEL_SLOT_LOADED) & (slot->edit_counter != slot->saved_counter);
}

/**
 * Type of the base terrain at a voxel below the base surface (same layers as the heightmap LODs)
 *
 * @param int32 top         Base height of the column
 * @param uint8 top_type    Type of the top voxel
 * @param int32 y           Voxel y (<= top)
 *
 * @return uint8
 */
FORCE_INLINE
uint8 voxel_base_type(int32 top, uint8 top_type, int32 y) NO_EXCEPT
{
    return (uint8) voxel_world_surface_material(top_type ? (int32) top_type : (int32) VOXEL_STONE, top - y);
}

/**
 * Updates the surface column of a modified voxel
 *
 * The surface is the highest solid voxel (editor only voxels like barriers don't count). Removing the top voxel
 * searches the next solid voxel below it in the cache, below the cache the column is assumed to be solid
 * (the base terrain is solid below its surface, caves below the cache are not part of the surface anyway).
 *
 * @param VoxelStore*           store   Store
 * @param VoxelTerrainSurface*  surface Surface
 * @param int32                 x       Voxel x
 * @param int32                 y       Voxel y
 * @param int32                 z       Voxel z
 * @param uint8                 type    New type
 *
 * @return void
 */
inline
void voxel_surface_update(
    VoxelStore* const __restrict store,
    VoxelTerrainSurface* const __restrict surface,
    int32 x, int32 y, int32 z,
    uint8 type
) NO_EXCEPT
{
    const int32 index = voxel_terrain_surface_index(surface, x, z);
    if (index < 0) {
        return;
    }

    const int32 top = surface->heights[index];
    const bool solid = voxel_type_is_solid(type)
        && !(voxel_flags(type) & VOXEL_FLAG_EDITOR_ONLY);

    if (solid) {
        if (y >= top) {
            voxel_terrain_surface_set(surface, x, z, y, type);
        }

        return;
    }

    if (y != top) {
        return;
    }

    // The top voxel was removed -> next solid voxel below
    for (int32 yy = y - 1; yy >= 0; --yy) {
        const int32 t = voxel_store_get(store, x, yy, z);
        if (t == VOXEL_UNKNOWN) {
            const int32 base = surface->base_heights[index];
            const uint8 base_type = yy <= base
                ? voxel_base_type(base, surface->base_types[index], yy)
                : (uint8) VOXEL_STONE;

            voxel_terrain_surface_set(surface, x, z, yy, base_type);

            return;
        }

        if (voxel_type_is_solid((uint32) t)
            && !(VOXEL_TYPES[(uint32) t].flags & VOXEL_FLAG_EDITOR_ONLY)
        ) {
            voxel_terrain_surface_set(surface, x, z, yy, (uint8) t);

            return;
        }
    }

    voxel_terrain_surface_set(surface, x, z, -1, VOXEL_AIR);
}

/**
 * Updates the placed liquid of the surface column of a modified voxel (after voxel_surface_update)
 *
 * @param VoxelStore*           store   Store
 * @param VoxelTerrainSurface*  surface Surface
 * @param int32                 index   Column (voxel_terrain_surface_index)
 * @param v3_int32              v       Modified voxel
 * @param int32                 level   Liquid of the column before the modification (y of its top face, 0 = none)
 * @param int32                 kind    VoxelLiquidKind before the modification
 *
 * @return void
 */
inline
void voxel_liquid_update(
    VoxelStore* const __restrict store,
    VoxelTerrainSurface* const __restrict surface,
    int32 index, v3_int32 v,
    int32 level, int32 kind
) NO_EXCEPT
{
    // Highest liquid between the previous one or the modified voxel and the terrain
    int32 new_kind = VOXEL_LIQUID_NONE;
    int32 y = oms_max(v.y, level - 1);
    for (; y > surface->heights[index] && new_kind == VOXEL_LIQUID_NONE; --y) {
        const int32 type = voxel_store_get(store, v.x, y, v.z);
        if (type == VOXEL_UNKNOWN) {
            // Not in memory -> not modified
            new_kind = y == level - 1 ? kind : (int32) VOXEL_LIQUID_NONE;
        } else {
            new_kind = voxel_liquid_kind_of_voxel((uint32) type);
        }
    }

    // The loop is already one voxel below the liquid
    voxel_terrain_surface_placed_liquid_set(surface, index, new_kind, y + 2);
}

/**
 * Updates the gaps of the surface in all modified chunk columns (after every edit)
 *
 * Only call this while no voxel job runs.
 *
 * @param VoxelStore*           store   Store
 * @param VoxelTerrainSurface*  surface Surface
 *
 * @return void
 */
inline
void voxel_surface_gaps_update(
    VoxelStore* const __restrict store,
    VoxelTerrainSurface* const __restrict surface
) NO_EXCEPT
{
    static_assert(
        (int32) VOXEL_SURFACE_GAP_VOXEL_UNKNOWN == (int32) VOXEL_UNKNOWN,
        "The types of the chunks are used directly"
    );

    VoxelSurfaceGaps* const gaps = &surface->gaps;
    for (int32 c = 0; gaps->dirty_count && c < gaps->chunks_x * gaps->chunks_z; ++c) {
        if (!gaps->dirty[c]) {
            continue;
        }

        gaps->dirty[c] = false;
        --gaps->dirty_count;

        const int32 cx = c % gaps->chunks_x;
        const int32 cz = c / gaps->chunks_x;
        const size_t offset = (size_t) cz * CHUNK_SIZE * surface->width + (size_t) cx * CHUNK_SIZE;
        const int32 top = voxel_surface_gaps_chunk_top(
            surface->heights + offset, surface->types + offset, surface->base_heights + offset, surface->width
        );

        bool is_changed;
        if (top < 0) {
            is_changed = voxel_surface_gap_page_set(gaps, cx, cz, NULL);
        } else {
            VoxelSurfaceGapVoxels voxels;
            voxels.first = top / CHUNK_SIZE;
            for (int32 i = 0; i < VOXEL_SURFACE_GAP_CHUNKS; ++i) {
                voxels.voxels[i] = voxel_store_chunk_voxels(
                    store,
                    { store->window_size.origin_x + cx, voxels.first - i, store->window_size.origin_z + cz },
                    &voxels.types[i]
                );
            }

            is_changed = voxel_surface_gaps_chunk_update(
                gaps,
                cx,
                cz,
                &voxels,
                surface->heights + offset,
                surface->types + offset,
                surface->base_heights + offset,
                surface->base_types + offset,
                surface->width
            );
        }

        // The static LODs + the surface tile contain the gaps
        if (is_changed) {
            surface->tile_dirty.fetch_or(
                1ULL << (cz / VOXEL_REGION_SIZE * (surface->width / VOXEL_REGION_COLUMNS) + cx / VOXEL_REGION_SIZE)
            );
            surface->version.fetch_add(1);
        }
    }
}

/**
 * Sets a voxel and updates the surface
 *
 * The gaps of the surface have to be updated afterwards by voxel_surface_gaps_update()
 *
 * Only call this while no voxel job runs.
 *
 * @param VoxelStore*           store   Store
 * @param VoxelTerrainSurface*  surface Surface (optional)
 * @param int32                 x       World voxel x
 * @param int32                 y       World voxel y
 * @param int32                 z       World voxel z
 * @param uint8                 type    New type
 *
 * @return int32 Previous type, VOXEL_UNKNOWN if the voxel is not in memory (nothing changed)
 */
inline
int32 voxel_store_set(
    VoxelStore* const __restrict store,
    VoxelTerrainSurface* const __restrict surface,
    int32 x, int32 y, int32 z,
    uint8 type
) NO_EXCEPT
{
    const v3_int32 chunk = voxel_chunk_of(x, y, z);
    VoxelSlot* const slot = voxel_world_chunk_is_in_map(&store->window_size, chunk)
        ? voxel_store_chunk(store, chunk)
        : NULL;
    if (!slot) {
        return VOXEL_UNKNOWN;
    }

    const int32 index = voxel_index(x & VOXEL_CHUNK_MASK, y & VOXEL_CHUNK_MASK, z & VOXEL_CHUNK_MASK);
    const int32 previous = slot->voxels[index];
    if (previous == type) {
        return previous;
    }

    // The first modification of a uniform chunk needs its own voxels
    if (!voxel_slot_own(store, slot)) {
        ++store->pool_exhausted;

        return VOXEL_UNKNOWN;
    }

    slot->voxels[index] = type;
    ++slot->edit_counter;
    ++store->version;
    slot->stamp = ++store->stamp;

    if (voxel_flags(type) & VOXEL_FLAG_EDITOR_ONLY) {
        voxel_slot_editor_only_set(store, slot, true);
    } else if (voxel_is_model(type)) {
        voxel_slot_models_set(store, slot, true);
    } else if (voxel_is_liquid(type)) {
        voxel_slot_liquids_set(store, slot, true);
    } else if (voxel_flags(type) & VOXEL_FLAG_MATERIAL) {
        voxel_slot_materials_set(store, slot, true);
    }

    const int32 column = surface ? voxel_terrain_surface_index(surface, x, z) : -1;
    if (column >= 0) {
        const int32 height = surface->heights[column];
        int32 kind;
        const int32 level = voxel_terrain_surface_placed_liquid(surface, column, &kind);

        voxel_surface_update(store, surface, x, y, z, type);

        if (level || voxel_is_liquid(type) || surface->heights[column] < height) {
            voxel_liquid_update(store, surface, column, { x, y, z }, level, kind);
        }

        const int32 chunk_column = (z - surface->min_z) / CHUNK_SIZE * surface->gaps.chunks_x
            + (x - surface->min_x) / CHUNK_SIZE;
        if (!surface->gaps.dirty[chunk_column]) {
            surface->gaps.dirty[chunk_column] = true;
            ++surface->gaps.dirty_count;
        }
    }

    return previous;
}

/**
 * Checks if a chunk is inside of the editable area of a center
 *
 * @param const VoxelWindowSize*    size    Map window
 * @param v3_int32                  chunk   Chunk coordinate
 * @param v3_int32                  center  Center chunk
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_chunk_is_editable(const VoxelWindowSize* const size, v3_int32 chunk, v3_int32 center) NO_EXCEPT
{
    const int32 dx = chunk.x - center.x;
    const int32 dy = chunk.y - center.y;
    const int32 dz = chunk.z - center.z;

    return dx >= -VOXEL_EDIT_RADIUS && dx <= VOXEL_EDIT_RADIUS
        && dy >= -VOXEL_EDIT_RADIUS_Y && dy <= VOXEL_EDIT_RADIUS_Y
        && dz >= -VOXEL_EDIT_RADIUS && dz <= VOXEL_EDIT_RADIUS
        && voxel_world_chunk_is_in_map(size, chunk);
}

/**
 * Writes a slot to the storage
 *
 * @param VoxelSlot*            slot            Slot
 * @param VoxelTerrainStorage*  storage         Storage
 * @param uint32                edit_counter    Edit counter of the data that is written (the slot is clean if it didn't change since)
 *
 * @return bool
 */
inline
bool voxel_slot_save(
    VoxelSlot* const __restrict slot,
    VoxelTerrainStorage* const __restrict storage,
    uint32 edit_counter
) NO_EXCEPT
{
    const uint32 revision = voxel_terrain_chunk_write(storage, slot->coord, slot->voxels);
    if (!revision) {
        return false;
    }

    slot->revision = revision;
    slot->saved_counter = edit_counter;

    return true;
}

/**
 * Voxels of a row of a chunk generated from the surface
 *
 * Per column: depth = rel - y below the top: < 0 air, 0 top type, 1 - 3 sub type, >= 4 stone,
 * must match voxel_base_type(). rel is clamped to [-1, CHUNK_SIZE + 4], which keeps every depth class.
 *
 * @param uint8*        out         Row (CHUNK_SIZE voxels)
 * @param const int8*   rel         Column tops relative to the chunk bottom (clamped)
 * @param const uint8*  top_types   Type of the top voxel per column
 * @param const uint8*  sub_types   Type of the 3 voxels below the top per column
 * @param int32         y           Local y of the row
 * @param int32         steps       Runtime SIMD step size, >= 8 = AVX2, >= 4 = SSE/NEON path
 *
 * @return void
 */
FORCE_INLINE
void voxel_surface_row(
    uint8* const __restrict out,
    const int8* const __restrict rel,
    const uint8* const __restrict top_types,
    const uint8* const __restrict sub_types,
    int32 y,
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    #if defined(__ARM_NEON)
        if (steps >= 4) {
            voxel_surface_row_neon(out, rel, top_types, sub_types, y);

            return;
        }
    #endif

    #if defined(__AVX2__)
        if (steps >= 8) {
            voxel_surface_row_32(out, rel, top_types, sub_types, y);

            return;
        }
    #endif

    #if defined(__SSE4_2__)
        if (steps >= 4) {
            voxel_surface_row_16(out, rel, top_types, sub_types, y);

            return;
        }
    #endif

    // Select chain without branches (deepest class first)
    for (int32 x = 0; x < CHUNK_SIZE; ++x) {
        const int32 depth = rel[x] - y;

        uint8 v = (uint8) VOXEL_STONE;
        v = depth <= 3 ? sub_types[x] : v;
        v = depth == 0 ? top_types[x] : v;
        v = depth < 0 ? (uint8) VOXEL_AIR : v;

        out[x] = v;
    }
}

/**
 * Generates a chunk from surface heights (everything up to the column height is solid)
 *
 * The columns are gathered once, the voxels are written in memory order (layer -> row -> x).
 *
 * @param uint8*                        voxels  Output
 * @param v3_int32                      chunk   Chunk coordinate
 * @param const VoxelTerrainSurface*    surface Surface
 * @param bool                          base    Use the base surface (unmodified terrain) instead of the current surface
 * @param uint8*                        uniform Type of a uniform chunk (output, the voxels are not written then)
 * @param int32                         steps   Runtime SIMD step size (VoxelStore::simd_steps), >= 16 = AVX512, >= 8 = AVX2, >= 4 = SSE/NEON/SVE path
 *
 * @return bool true if the chunk is uniform
 */
inline
bool voxel_chunk_from_surface(
    uint8* const __restrict voxels,
    v3_int32 chunk,
    const VoxelTerrainSurface* const __restrict surface,
    bool base,
    uint8* const __restrict uniform,
    int32 steps
) NO_EXCEPT
{
    static_assert(CHUNK_SIZE + 4 <= INT8_MAX, "The relative column tops are stored as int8");

    const int16* const heights = base ? surface->base_heights : surface->heights;
    const uint8* const types = base ? surface->base_types : surface->types;

    const int32 y0 = chunk.y * CHUNK_SIZE;
    const int32 y1 = y0 + CHUNK_SIZE - 1;

    // Surface rows of the chunk (lz/lx < 0 or beyond the window = outside of the window = no terrain)
    const int32 lx0 = chunk.x * CHUNK_SIZE - surface->min_x;
    const int32 lz0 = chunk.z * CHUNK_SIZE - surface->min_z;

    // Min./max. height of the columns (outside of the window = no terrain)
    int32 min_h = 0x7FFFFFFF;
    int32 max_h = -1;

    for (int32 z = 0; z < CHUNK_SIZE; ++z) {
        const int32 lz = lz0 + z;
        const bool row_inside = (uint32) lz < (uint32) surface->depth;
        const int16* const row = heights + (row_inside ? (size_t) lz * surface->width : 0);

        for (int32 x = 0; x < CHUNK_SIZE; ++x) {
            const int32 lx = lx0 + x;
            const int32 top = row_inside && (uint32) lx < (uint32) surface->width ? row[lx] : -1;
            min_h = oms_min(min_h, top);
            max_h = oms_max(max_h, top);
        }
    }

    if (max_h < y0) {
        *uniform = VOXEL_AIR;

        return true;
    }

    // The layers below the top are stone from a depth of 4
    if (y1 <= min_h - 4) {
        *uniform = VOXEL_STONE;

        return true;
    }

    // Columns: top relative to the chunk bottom (clamped) + the types of the top voxel and of the 3 voxels below it
    alignas(32) int8 rel[CHUNK_SIZE * CHUNK_SIZE];
    alignas(32) uint8 top_types[CHUNK_SIZE * CHUNK_SIZE];
    alignas(32) uint8 sub_types[CHUNK_SIZE * CHUNK_SIZE];

    for (int32 z = 0; z < CHUNK_SIZE; ++z) {
        const int32 lz = lz0 + z;
        const bool row_inside = (uint32) lz < (uint32) surface->depth;
        const size_t row = row_inside ? (size_t) lz * surface->width : 0;

        for (int32 x = 0; x < CHUNK_SIZE; ++x) {
            const int32 lx = lx0 + x;
            const bool inside = row_inside && (uint32) lx < (uint32) surface->width;

            const int32 top = inside ? heights[row + lx] : -1;
            const uint8 top_type = inside ? types[row + lx] : (uint8) VOXEL_AIR;

            const int32 c = z * CHUNK_SIZE + x;
            rel[c] = (int8) oms_clamp(top - y0, -1, CHUNK_SIZE + 4);
            top_types[c] = voxel_base_type(top, top_type, top);
            sub_types[c] = voxel_base_type(top, top_type, top - 1);
        }
    }

    const int32 layer_size = CHUNK_SIZE * CHUNK_SIZE;
    for (int32 y = 0; y < CHUNK_SIZE; ++y) {
        uint8* const layer = voxels + (size_t) y * layer_size;
        const int32 wy = y0 + y;

        // Above all columns: the rest of the chunk is air
        if (wy > max_h) {
            memset(layer, VOXEL_AIR, (size_t) (CHUNK_SIZE - y) * layer_size);

            break;
        }

        // At least 4 below all columns: stone
        if (wy <= min_h - 4) {
            memset(layer, VOXEL_STONE, layer_size);

            continue;
        }

        int32 z = 0;

        #if defined(__ARM_FEATURE_SVE)
            // The columns are contiguous -> all rows of the layer in one loop
            if (steps >= 4) {
                voxel_surface_rows_sve(layer, rel, top_types, sub_types, layer_size, y);
                z = CHUNK_SIZE;
            }
        #endif

        #if defined(__AVX512F__)
            // The columns are contiguous -> two rows at once
            if (steps >= 16) {
                static_assert(CHUNK_SIZE == 32, "Two rows must be 64 voxels");

                for (; z + 2 <= CHUNK_SIZE; z += 2) {
                    const int32 c = z * CHUNK_SIZE;
                    voxel_surface_row_64(layer + c, rel + c, top_types + c, sub_types + c, y);
                }
            }
        #endif

        for (; z < CHUNK_SIZE; ++z) {
            const int32 c = z * CHUNK_SIZE;
            voxel_surface_row(layer + c, rel + c, top_types + c, sub_types + c, y, steps);
        }
    }

    return false;
}

/**
 * Loads a chunk into its slot
 *
 * Stored chunk -> its voxels, never stored -> generated from the base surface,
 * corrupted -> reconstructed from the current surface (the next save overwrites the corrupted data).
 *
 * @param VoxelStore*                   store   Store
 * @param VoxelSlot*                    slot    Slot (must not be dirty)
 * @param v3_int32                      chunk   Chunk coordinate
 * @param VoxelTerrainStorage*          storage Storage
 * @param const VoxelTerrainSurface*    surface Surface
 *
 * @return bool false if the chunk couldn't be loaded (pool full, the slot stays empty)
 */
inline
bool voxel_slot_load(
    VoxelStore* const __restrict store,
    VoxelSlot* const __restrict slot,
    v3_int32 chunk,
    VoxelTerrainStorage* const __restrict storage,
    const VoxelTerrainSurface* const __restrict surface
) NO_EXCEPT
{
    voxel_slot_release(store, slot);
    ++store->version;

    slot->coord = chunk;
    slot->revision = 0;
    slot->edit_counter = 0;
    slot->saved_counter = 0;
    slot->stamp = ++store->stamp;
    slot->state = VOXEL_SLOT_EMPTY;

    uint8* const scratch = store->scratch;
    uint8 uniform = VOXEL_AIR;
    bool is_uniform = false;
    bool corrupted = false;

    // Only stored chunks can contain editor only voxels, liquids + baked objects (the generated terrain has none)
    bool stored = false;

    if (!voxel_world_chunk_is_in_map(&store->window_size, chunk)) {
        is_uniform = true;
    } else {
        const VoxelChunkReadResult result = voxel_terrain_chunk_read(storage, chunk, scratch, &slot->revision);
        if (result == VOXEL_CHUNK_READ_EMPTY) {
            is_uniform = voxel_chunk_from_surface(scratch, chunk, surface, true, &uniform, store->simd_steps);
        } else if (result == VOXEL_CHUNK_READ_ERROR) {
            is_uniform = voxel_chunk_from_surface(scratch, chunk, surface, false, &uniform, store->simd_steps);
            corrupted = true;
        } else {
            stored = true;
        }
    }

    if (stored && voxel_chunk_has_flag(scratch, VOXEL_FLAG_EDITOR_ONLY, store->simd_steps)) {
        voxel_slot_editor_only_set(store, slot, true);
    }

    if (stored && voxel_chunk_has_flag(scratch, VOXEL_FLAG_LIQUID, store->simd_steps)) {
        voxel_slot_liquids_set(store, slot, true);
    }

    if (stored && voxel_chunk_has_flag(scratch, VOXEL_FLAG_MATERIAL, store->simd_steps)) {
        voxel_slot_materials_set(store, slot, true);
    }

    if (stored && voxel_chunk_has_models(scratch)) {
        voxel_slot_models_set(store, slot, true);
    }

    if (is_uniform) {
        slot->voxels = store->uniform[uniform < VOXEL_TYPE_COUNT ? (int32) uniform : (int32) VOXEL_AIR];
    } else if (!voxel_slot_assign(store, slot, scratch)) {
        ++store->pool_exhausted;
        voxel_slot_editor_only_set(store, slot, false);
        voxel_slot_models_set(store, slot, false);
        voxel_slot_liquids_set(store, slot, false);
        voxel_slot_materials_set(store, slot, false);

        return false;
    }

    if (corrupted) {
        // A uniform chunk needs its own voxels to be saved again (dirty slots are always pooled)
        if (voxel_slot_own(store, slot)) {
            slot->edit_counter = 1;
        }
    }

    slot->state = VOXEL_SLOT_LOADED;

    return true;
}

/**
 * Moves the cached area to a new center: dirty chunks that leave the area are saved, new chunks are loaded
 *
 * Structural change, only call this while nobody else accesses the store.
 *
 * @param VoxelStore*                   store   Store
 * @param v3_int32                      center  New center chunk
 * @param VoxelTerrainStorage*          storage Storage
 * @param const VoxelTerrainSurface*    surface Surface
 *
 * @return int32 Number of loaded chunks
 */
inline
int32 voxel_store_recenter(
    VoxelStore* const __restrict store,
    v3_int32 center,
    VoxelTerrainStorage* const __restrict storage,
    const VoxelTerrainSurface* const __restrict surface
) NO_EXCEPT
{
    int32 loaded = 0;
    int32 saved = 0;

    // Release the chunks that leave the area first (saved if modified), the chunks that enter it need their pool chunks
    for (int32 i = 0; i < VOXEL_CACHE_SLOTS; ++i) {
        VoxelSlot* const slot = &store->slots[i];
        if (slot->state != VOXEL_SLOT_LOADED) {
            continue;
        }

        const int32 dx = slot->coord.x - center.x;
        const int32 dy = slot->coord.y - center.y;
        const int32 dz = slot->coord.z - center.z;
        if (dx >= -VOXEL_CACHE_RADIUS && dx <= VOXEL_CACHE_RADIUS
            && dy >= -VOXEL_CACHE_RADIUS_Y && dy <= VOXEL_CACHE_RADIUS_Y
            && dz >= -VOXEL_CACHE_RADIUS && dz <= VOXEL_CACHE_RADIUS
        ) {
            continue;
        }

        if (voxel_slot_is_dirty(slot)) {
            if (voxel_slot_save(slot, storage, slot->edit_counter)) {
                ++saved;
            } else {
                // @todo retry later, the chunk is unloaded anyway (data loss is logged)
                LOG_1(
                    "[ERROR] Voxel store: failed to save chunk %d %d %d",
                    slot->coord.x, slot->coord.y, slot->coord.z
                );
            }
        }

        voxel_slot_release(store, slot);
        slot->state = VOXEL_SLOT_EMPTY;
    }

    // Now load the chunks that entered the area
    store->pool_exhausted = 0;
    for (int32 dy = -VOXEL_CACHE_RADIUS_Y; dy <= VOXEL_CACHE_RADIUS_Y; ++dy) {
        for (int32 dz = -VOXEL_CACHE_RADIUS; dz <= VOXEL_CACHE_RADIUS; ++dz) {
            for (int32 dx = -VOXEL_CACHE_RADIUS; dx <= VOXEL_CACHE_RADIUS; ++dx) {
                const v3_int32 chunk = {center.x + dx, center.y + dy, center.z + dz};
                VoxelSlot* const slot = voxel_store_slot(store, chunk);
                if (!slot
                    || (slot->state == VOXEL_SLOT_LOADED
                        && slot->coord.x == chunk.x && slot->coord.y == chunk.y && slot->coord.z == chunk.z)
                ) {
                    continue;
                }

                voxel_slot_load(store, slot, chunk, storage, surface);
                ++loaded;
            }
        }
    }

    if (saved) {
        voxel_terrain_storage_flush(storage);
    }

    if (store->pool_exhausted) {
        LOG_1("[WARN] Voxel store: pool full, %d chunks not loaded", store->pool_exhausted);
    }

    store->center = center;
    store->has_center = true;
    ++store->version;
    store->last_loaded = loaded;
    store->last_saved = saved;

    return loaded;
}

/**
 * Saves all dirty chunks of the store
 *
 * @param VoxelStore*           store   Store
 * @param VoxelTerrainStorage*  storage Storage
 *
 * @return int32 Number of saved chunks, -1 if at least one save failed
 */
inline
int32 voxel_store_save_all(VoxelStore* const __restrict store, VoxelTerrainStorage* const __restrict storage) NO_EXCEPT
{
    int32 saved = 0;
    bool failed = false;

    for (int32 i = 0; i < VOXEL_CACHE_SLOTS; ++i) {
        VoxelSlot* const slot = &store->slots[i];
        if (!voxel_slot_is_dirty(slot)) {
            continue;
        }

        if (voxel_slot_save(slot, storage, slot->edit_counter)) {
            ++saved;
        } else {
            failed = true;
        }
    }

    voxel_terrain_storage_flush(storage);

    return failed ? -1 : saved;
}

/**
 * Marks all slots as empty (e.g. before another map is opened)
 *
 * @param VoxelStore* store Store
 *
 * @return void
 */
inline
void voxel_store_clear(VoxelStore* const store) NO_EXCEPT
{
    for (int32 i = 0; i < VOXEL_CACHE_SLOTS; ++i) {
        voxel_slot_release(store, &store->slots[i]);
        store->slots[i].state = VOXEL_SLOT_EMPTY;
        store->slots[i].edit_counter = 0;
        store->slots[i].saved_counter = 0;
    }

    store->has_center = false;
    ++store->version;
}

/**
 * Moves the cached chunks with the map window (local coordinates change by -delta, no data is lost)
 *
 * The slots are addressed by their coordinate -> the slot contents are permuted.
 *
 * @param VoxelStore*   store   Store
 * @param int32         dx      Window movement in chunks (x)
 * @param int32         dz      Window movement in chunks (z)
 * @param VoxelSlot*    temp    Scratch (VOXEL_CACHE_SLOTS slots)
 *
 * @return void
 */
inline
void voxel_store_shift(
    VoxelStore* const __restrict store,
    int32 dx,
    int32 dz,
    VoxelSlot* const __restrict temp
) NO_EXCEPT
{
    memcpy(temp, store->slots, sizeof(VoxelSlot) * VOXEL_CACHE_SLOTS);

    // The slots are only permuted -> VoxelStore::editor_only_chunks, model_chunks, ... stay the same
    for (int32 i = 0; i < VOXEL_CACHE_SLOTS; ++i) {
        store->slots[i].state = VOXEL_SLOT_EMPTY;
        store->slots[i].pooled = false;
        store->slots[i].editor_only = false;
        store->slots[i].has_models = false;
        store->slots[i].has_liquids = false;
        store->slots[i].has_materials = false;
        store->slots[i].voxels = store->uniform[VOXEL_AIR];
        store->slots[i].edit_counter = 0;
        store->slots[i].saved_counter = 0;
    }

    for (int32 i = 0; i < VOXEL_CACHE_SLOTS; ++i) {
        VoxelSlot slot = temp[i];
        if (slot.state != VOXEL_SLOT_LOADED) {
            // Pool chunks of empty slots don't exist (released when the slot was emptied)
            continue;
        }

        slot.coord.x -= dx;
        slot.coord.z -= dz;
        *voxel_store_slot(store, slot.coord) = slot;
    }

    store->center.x -= dx;
    store->center.z -= dz;
    ++store->version;
}

#endif
