/**
 * Visible faces of the liquid voxels around the camera
 *
 * The terrain meshes don't contain them (transparent, drawn after the terrain by the water pass). Neighbor faces with the
 * same look are merged into rows. The liquid layer of the terrain (sea, lakes of the generator) has no faces here.
 *
 * Voxels of the same liquid have no faces between them. Two different liquids share one face, it belongs to the less
 * transparent one (voxel_liquid_face_priority).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_LIQUID_FACES_H
#define COMS_ENTITY_VOXEL_VOXEL_LIQUID_FACES_H

#include "../../stdlib/Stdlib.h"
#include "VoxelWorld.h"
#include "VoxelTypes.h"
#include "VoxelStore.h"
#include "VoxelTerrainSurface.h"
#include "VoxelLiquid.h"

/**
 * Checks if a voxel is a liquid (also outside of the voxel cache)
 *
 * @param VoxelStore*   voxels  Voxel cache
 * @param int32         x       World voxel x
 * @param int32         y       World voxel y
 * @param int32         z       World voxel z
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_liquid_face_is_liquid(VoxelStore* const voxels, int32 x, int32 y, int32 z) NO_EXCEPT
{
    const int32 type = voxel_store_get(voxels, x, y, z);

    return type != VOXEL_UNKNOWN && voxel_is_liquid((uint32) type);
}

/**
 * Order of the liquids for the faces between them, the higher one has the face
 *
 * @param int32 type Voxel type of a liquid
 *
 * @return int32
 */
FORCE_INLINE
int32 voxel_liquid_face_priority(int32 type) NO_EXCEPT
{
    return VOXEL_LIQUIDS[voxel_liquid_kind_of_voxel((uint32) type)].opacity;
}

/**
 * Look of a face (VoxelLiquidFace::data without the length)
 *
 * @param VoxelStore*                   voxels  Voxel cache
 * @param const VoxelTerrainSurface*    surface Surface
 * @param v3_int32                      v       Liquid voxel
 * @param int32                         face    VoxelFaceDirection direction (0 = +x, 1 = -x, 2 = +y, 3 = -y, 4 = +z, 5 = -z)
 *
 * @return int32 -1 = not visible
 */
inline
int32 voxel_liquid_face_data(
    VoxelStore* const __restrict voxels,
    const VoxelTerrainSurface* const __restrict surface,
    v3_int32 v, int32 face
) NO_EXCEPT
{
    const v3_int32 n = {
        v.x + (face == 0) - (face == 1),
        v.y + (face == 2) - (face == 3),
        v.z + (face == 4) - (face == 5)
    };

    const int32 type = voxel_store_get(voxels, v.x, v.y, v.z);
    const int32 neighbor = voxel_store_get(voxels, n.x, n.y, n.z);
    if (neighbor == VOXEL_UNKNOWN
        || (voxel_flags((uint32) neighbor) & VOXEL_FLAG_OCCLUDES)
        || (voxel_is_liquid((uint32) neighbor)
            && voxel_liquid_face_priority(neighbor) >= voxel_liquid_face_priority(type)
        )
    ) {
        return -1;
    }

    // Water that flows into the sea
    const int32 kind = voxel_liquid_kind_of_voxel((uint32) type);
    int32 layer_kind;
    if (n.y < voxel_terrain_surface_liquid(surface, n.x, n.z, &layer_kind)
        && layer_kind == kind
        && n.y > voxel_terrain_surface_height(surface, n.x, n.z)
    ) {
        return -1;
    }

    int32 data = face | (kind << VOXEL_LIQUID_FACE_KIND_SHIFT);
    if (face == 2) {
        int32 depth = 1;
        while (depth < VOXEL_LIQUID_FACE_DEPTH_MAX && voxel_store_get(voxels, v.x, v.y - depth, v.z) == type) {
            ++depth;
        }
        data |= depth << VOXEL_LIQUID_FACE_DEPTH_SHIFT;

        // Nothing is between two liquids on top of each other
        if (!voxel_is_liquid((uint32) neighbor)) {
            data |= VOXEL_LIQUID_FACE_LOWERED;
        }

        // Foam where water falls down next to the voxel
        for (int32 z = -1; z <= 1; ++z)
        for (int32 x = -1; x <= 1; ++x) {
            if (voxel_store_get(voxels, v.x + x, v.y + 1, v.z + z) == type
                && voxel_store_get(voxels, v.x + x, v.y, v.z + z) == type
            ) {
                data |= VOXEL_LIQUID_FACE_FOAM;
            }
        }
    } else if (face != 3) {
        const int32 above = voxel_store_get(voxels, v.x, v.y + 1, v.z);
        if (above == VOXEL_AIR) {
            data |= VOXEL_LIQUID_FACE_LOWERED;
        }

        // The surface of the liquid next to it is lower than its voxel
        if (!voxel_is_liquid((uint32) neighbor) && voxel_liquid_face_is_liquid(voxels, n.x, n.y - 1, n.z)) {
            data |= VOXEL_LIQUID_FACE_EXTENDED;
        }
    }

    return data;
}

// Faces of a chunk in VoxelLiquidFaceCache::faces
struct VoxelLiquidFaceChunk {
    // voxel_liquid_chunk_key, 0 = none
    uint64 key;

    // The faces are only valid if the chunk was part of the last search
    uint32 search;

    int32 first;
    int32 count;
};

/**
 * Faces of the last search
 *
 * The voxel cache moves with the camera, but most of its chunks stay the same. Only the chunks that changed or have a
 * changed neighbor are searched again, otherwise every movement into another chunk would be a visible hitch.
 */
struct VoxelLiquidFaceCache {
    // Number of searches
    uint32 search;

    // Same index as VoxelStore::slots
    VoxelLiquidFaceChunk chunks[VOXEL_CACHE_SLOTS];
    VoxelLiquidFace faces[VOXEL_LIQUID_FACE_RENDER_MAX];
};

/**
 * Key of everything the faces of a chunk depend on: position, voxels of the chunk + its neighbors, liquid layer
 *
 * @param VoxelStore*                   voxels  Voxel cache
 * @param const VoxelTerrainSurface*    surface Surface
 * @param v3_int32                      chunk   Chunk
 *
 * @return uint64 0 if the chunk is not in memory
 */
inline
uint64 voxel_liquid_chunk_key(
    VoxelStore* const __restrict voxels,
    const VoxelTerrainSurface* const __restrict surface,
    v3_int32 chunk
) NO_EXCEPT
{
    const uint64 area = voxel_store_area_key(voxels, chunk);
    if (!area) {
        return 0;
    }

    // Columns of the chunk + the ones next to it
    const int32 x0 = oms_max(chunk.x * CHUNK_SIZE - 1 - surface->min_x, 0);
    const int32 z0 = oms_max(chunk.z * CHUNK_SIZE - 1 - surface->min_z, 0);
    const int32 x1 = oms_min((chunk.x + 1) * CHUNK_SIZE + 1 - surface->min_x, surface->width);
    const int32 z1 = oms_min((chunk.z + 1) * CHUNK_SIZE + 1 - surface->min_z, surface->depth);

    // The heights only matter where the liquid layer is
    uint64 layer = 0;
    for (int32 z = z0; z < z1 && x0 < x1; ++z) {
        const int32 row = z * surface->width;
        uint32 has_liquid = 0;
        for (int32 x = x0; x < x1; ++x) {
            has_liquid |= surface->base_liquids[row + x];
        }

        if (has_liquid) {
            const size_t columns = (size_t) (x1 - x0);
            layer = hash_murmur3_64(&surface->base_liquids[row + x0], sizeof(uint16) * columns, layer + (uint64) z + 1);
            layer = hash_murmur3_64(&surface->base_heights[row + x0], sizeof(int16) * columns, layer);
            layer = hash_murmur3_64(&surface->heights[row + x0], sizeof(int16) * columns, layer);
        }
    }

    const uint64 parts[4] = {
        area, layer, ((uint64) (uint32) chunk.x << 32) | (uint32) chunk.y, (uint64) (uint32) chunk.z
    };
    const uint64 key = hash_murmur3_64(parts, sizeof(parts));

    return key ? key : 1;
}

/**
 * Collects the visible faces of a chunk
 *
 * @param VoxelStore*                   voxels  Voxel cache
 * @param const VoxelTerrainSurface*    surface Surface
 * @param const VoxelSlot*              slot    Chunk
 * @param VoxelLiquidFace*              faces   Output
 * @param int32                         max     Size of the output
 *
 * @return int32 Number of faces, -1 = the output is too small (max faces are written)
 */
inline
int32 voxel_liquid_chunk_faces_find(
    VoxelStore* const __restrict voxels,
    const VoxelTerrainSurface* const __restrict surface,
    const VoxelSlot* const __restrict slot,
    VoxelLiquidFace* const __restrict faces, int32 max
) NO_EXCEPT
{
    // Index offset of the neighbor voxel per direction
    static const int32 NEIGHBORS[6] = {
        1, -1, CHUNK_SIZE * CHUNK_SIZE, -CHUNK_SIZE * CHUNK_SIZE, CHUNK_SIZE, -CHUNK_SIZE
    };

    const v3_int32 chunk = slot->coord;
    int32 count = 0;

    for (int32 y = 0; y < CHUNK_SIZE; ++y) {
        // Rows with liquids (bit = coordinate of the row), most of them are empty
        uint32 rows_x = 0;
        uint32 rows_z = 0;
        const uint8* const layer = &slot->voxels[voxel_index(0, y, 0)];
        for (int32 z = 0; z < CHUNK_SIZE; ++z)
        for (int32 x = 0; x < CHUNK_SIZE; ++x) {
            const uint32 type = layer[z * CHUNK_SIZE + x];
            if (type != VOXEL_AIR && voxel_is_liquid(type)) {
                rows_x |= 1U << z;
                rows_z |= 1U << x;
            }
        }

        if (!rows_x) {
            continue;
        }

        for (int32 face = 0; face < 6; ++face)
        for (int32 b = 0; b < CHUNK_SIZE; ++b) {
            // The rows of the faces towards x go along z, all others along x
            const bool is_x = face < 2;
            if (!((is_x ? rows_z : rows_x) & (1U << b))) {
                continue;
            }

            int32 last = -1;
            for (int32 a = 0; a < CHUNK_SIZE; ++a) {
                const int32 x = is_x ? b : a;
                const int32 z = is_x ? a : b;
                const int32 index = voxel_index(x, y, z);
                const uint32 type = slot->voxels[index];
                if (type == VOXEL_AIR || !voxel_is_liquid(type)) {
                    last = -1;
                    continue;
                }

                // Most voxels of a liquid are surrounded by it, there are no faces between them
                const int32 side = face < 2 ? x : (face < 4 ? y : z);
                const bool is_inside = face & 1 ? side > 0 : side < CHUNK_SIZE - 1;
                if (is_inside && slot->voxels[index + NEIGHBORS[face]] == type) {
                    last = -1;
                    continue;
                }

                const v3_int32 voxel = { chunk.x * CHUNK_SIZE + x, chunk.y * CHUNK_SIZE + y, chunk.z * CHUNK_SIZE + z };
                const int32 data = voxel_liquid_face_data(voxels, surface, voxel, face);
                if (data >= 0 && data == last) {
                    faces[count - 1].data += 1U << VOXEL_LIQUID_FACE_LENGTH_SHIFT;
                    continue;
                }

                last = data;
                if (data < 0) {
                    continue;
                }

                if (count >= max) {
                    return -1;
                }
                faces[count++] = { voxel, (uint32) data };
            }
        }
    }

    return count;
}

/**
 * Collects the visible faces, the chunks are visited from the center outwards
 * -> the farthest ones are missing if there are too many
 *
 * @param VoxelStore*                   voxels  Voxel cache (must not change during the call)
 * @param const VoxelTerrainSurface*    surface Surface
 * @param VoxelLiquidFace*              faces   Output
 * @param int32                         max     Size of the output
 * @param int32*                        radius  Optional output: all chunks up to this distance have their faces, -1 = none
 * @param VoxelLiquidFaceCache*         cache   Optional, reuses the faces of the last search. Always the same cache for a
 *                                              voxel cache, max can't be larger than VOXEL_LIQUID_FACE_RENDER_MAX
 *
 * @return int32 Number of faces
 */
inline
int32 voxel_liquid_faces_find(
    VoxelStore* const __restrict voxels,
    const VoxelTerrainSurface* const __restrict surface,
    VoxelLiquidFace* const __restrict faces, int32 max,
    int32* const __restrict radius = NULL,
    VoxelLiquidFaceCache* const __restrict cache = NULL
) NO_EXCEPT
{
    ASSERT_TRUE(!cache || max <= VOXEL_LIQUID_FACE_RENDER_MAX);

    int32 count = 0;
    bool is_full = false;
    if (radius) {
        *radius = voxels->has_center ? VOXEL_CACHE_RADIUS : -1;
    }

    const uint32 last_search = cache ? cache->search++ : 0;

    for (int32 ring = 0; ring <= VOXEL_CACHE_RADIUS && voxels->liquid_chunks && !is_full; ++ring)
    for (int32 dz = -ring; dz <= ring && !is_full; ++dz)
    for (int32 dx = -ring; dx <= ring && !is_full; ++dx) {
        if (oms_max(OMS_ABS_I32(dx), OMS_ABS_I32(dz)) != ring) {
            continue;
        }

        for (int32 dy = -VOXEL_CACHE_RADIUS_Y; dy <= VOXEL_CACHE_RADIUS_Y; ++dy) {
            const v3_int32 chunk = { voxels->center.x + dx, voxels->center.y + dy, voxels->center.z + dz };
            const VoxelSlot* const slot = voxel_store_chunk(voxels, chunk);
            if (!slot || !slot->has_liquids) {
                continue;
            }

            VoxelLiquidFaceChunk* const cached = cache ? &cache->chunks[slot - voxels->slots] : NULL;
            const uint64 key = cached ? voxel_liquid_chunk_key(voxels, surface, chunk) : 0;

            int32 found;
            if (cached && cached->key == key && cached->search == last_search && count + cached->count <= max) {
                found = cached->count;
                memcpy(faces + count, cache->faces + cached->first, sizeof(VoxelLiquidFace) * found);
            } else {
                found = voxel_liquid_chunk_faces_find(voxels, surface, slot, faces + count, max - count);
            }

            if (found < 0) {
                count = max;
                is_full = true;
                if (radius) {
                    *radius = ring - 1;
                }

                break;
            }

            if (cached) {
                *cached = { key, cache->search, count, found };
            }
            count += found;
        }
    }

    if (cache) {
        memcpy(cache->faces, faces, sizeof(VoxelLiquidFace) * count);
    }

    return count;
}

#endif
