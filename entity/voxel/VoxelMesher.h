/**
 * Greedy meshing of the voxel data (LOD 0)
 *
 * Creates the face rectangles of one chunk from the voxel cache. Unlike the heightmap
 * meshing of the coarse LODs this supports any voxel layout (overhangs, caves,
 * floating voxels, -y faces). The output format is the same packed face list,
 * grouped by direction in VOXEL_FACE_ORDER.
 *
 * The shape normal of a face (slope lighting) uses the surface heights around
 * the face, found by vertical scans in the voxels near the face (not a heightmap -> overhangs, caves and
 * floating islands get the slope of their own surface).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_MESHER_H
#define COMS_ENTITY_VOXEL_VOXEL_MESHER_H

#include "../../stdlib/Stdlib.h"
#include "../../utils/BitUtils.h"
#include "VoxelWorld.h"
#include "VoxelStore.h"

// The setting can't change LOD 0, voxel_world_lod_distance_validate() resets it
static_assert(
    VOXEL_EDIT_RADIUS == VOXEL_WORLD_LOD_DISTANCE[0],
    "The editable area must be the LOD 0 area (VOXEL_WORLD_LOD_DISTANCE[0])"
);
static_assert(
    VOXEL_WORLD_LOD_DISTANCE[VOXEL_WORLD_STATIC_LOD_MIN - 1] == VOXEL_WORLD_NEAR_RADIUS
        && VOXEL_WORLD_LOD_DISTANCE[VOXEL_WORLD_LOD_COUNT - 2] <= VOXEL_WORLD_LOD_DISTANCE_MAX,
    "The near LODs (0/1) must fit into the near area, the last LOD distance into the map window"
);

// The chunk + its 6 neighbors
struct VoxelMeshInput {
    const uint8* center;

    // Index = VoxelFaceDirection, NULL = the neighbor is not in memory / outside of the map
    const uint8* neighbors[VOXEL_FACE_COUNT];

    // Type of a missing neighbor (e.g. stone below the map, air above/outside)
    uint8 missing[VOXEL_FACE_COUNT];

    // Voxels further away (shape normals near the chunk edges)
    VoxelStore* store;
    v3_int32 chunk;

    // Runtime SIMD step size (VoxelStore::simd_steps), >= 16 = AVX512, >= 8 = AVX2/SVE, >= 4 = SSE/NEON path, 1 = scalar
    int32 steps;
};

/**
 * Collects the voxels of a chunk + its neighbors
 *
 * @param VoxelStore*       store   Store
 * @param v3_int32          chunk   Chunk coordinate
 * @param VoxelMeshInput*   input   Output
 *
 * @return bool false if the chunk itself is not in memory
 */
inline
bool voxel_mesh_input(
    VoxelStore* const __restrict store,
    v3_int32 chunk,
    VoxelMeshInput* const __restrict input
) NO_EXCEPT
{
    const VoxelSlot* const slot = voxel_store_chunk(store, chunk);
    if (!slot) {
        return false;
    }

    input->center = slot->voxels;
    input->store = store;
    input->chunk = chunk;
    input->steps = store->simd_steps;

    static const int32 OFFSETS[VOXEL_FACE_COUNT][3] = {
        { 1, 0, 0 }, { -1, 0, 0 },
        { 0, 1, 0 }, { 0, -1, 0 },
        { 0, 0, 1 }, { 0, 0, -1 },
    };

    for (int32 f = 0; f < VOXEL_FACE_COUNT; ++f) {
        const v3_int32 n = { chunk.x + OFFSETS[f][0], chunk.y + OFFSETS[f][1], chunk.z + OFFSETS[f][2] };
        const VoxelSlot* const ns = voxel_store_chunk(store, n);

        input->neighbors[f] = ns ? ns->voxels : NULL;
        input->missing[f] = n.y < VOXEL_WORLD_ORIGIN_Y
            ? (uint8) VOXEL_STONE
            : (uint8) VOXEL_AIR;
    }

    return true;
}

// Type tables of the row functions (0xFF = flag set), index = type
// The SIMD paths look them up with voxel_table_lookup_*(), larger ids (baked objects) have no flags

struct VoxelMeshTables {
    // Has faces (VOXEL_FLAG_VISIBLE)
    alignas(32) uint8 visible[VOXEL_TABLE_SIZE];

    // Hides the faces of the neighbors (VOXEL_FLAG_OCCLUDES)
    alignas(32) uint8 occludes[VOXEL_TABLE_SIZE];

    // Solid for the surface: not air + not editor only (editor only voxels are invisible in the game,
    // like in the surface heightmap)
    alignas(32) uint8 surface[VOXEL_TABLE_SIZE];
};

/**
 * Index of a voxel type in the type tables (scalar paths), baked objects have the flags of air
 *
 * @param uint8 type Voxel type
 *
 * @return uint32
 */
FORCE_INLINE
uint32 voxel_mesh_table_index(uint8 type) NO_EXCEPT
{
    return type < VOXEL_TABLE_SIZE ? (uint32) type : (uint32) VOXEL_AIR;
}

/**
 * Fills the type tables from VOXEL_TYPES
 *
 * @param VoxelMeshTables* tables Output
 *
 * @return void
 */
inline
void voxel_mesh_tables_init(VoxelMeshTables* const tables) NO_EXCEPT
{
    memset(tables, 0, sizeof(VoxelMeshTables));

    for (int32 t = 0; t < VOXEL_TYPE_COUNT; ++t) {
        const uint32 flags = VOXEL_TYPES[t].flags;

        tables->visible[t] = (flags & VOXEL_FLAG_VISIBLE) ? 0xFF : 0x00;
        tables->occludes[t] = (flags & VOXEL_FLAG_OCCLUDES) ? 0xFF : 0x00;
        tables->surface[t] = (t != VOXEL_AIR && !(flags & (VOXEL_FLAG_EDITOR_ONLY | VOXEL_FLAG_LIQUID))) ? 0xFF : 0x00;
    }
}

#if defined(__SSE4_2__)
    #include "VoxelMesherSse.h"
#endif

#if defined(__AVX2__)
    #include "VoxelMesherAvx2.h"
#endif

#if defined(__AVX512F__)
    #include "VoxelMesherAvx512.h"
#endif

#if defined(__ARM_NEON)
    #include "VoxelMesherNeon.h"
#endif

#if defined(__ARM_FEATURE_SVE)
    #include "VoxelMesherSve.h"
#endif

/**
 * Voxels of a row that have a visible face towards their neighbors
 *
 * @param const VoxelMeshTables*    tables      Type tables
 * @param const uint8*              voxels      Row (CHUNK_SIZE voxels)
 * @param const uint8*              neighbors   Neighbor of every voxel of the row (CHUNK_SIZE voxels)
 * @param int32                     steps       Runtime SIMD step size, >= 8 = AVX2/SVE, >= 4 = SSE/NEON path
 *
 * @return uint32 Bit a = voxels[a] has a face
 */
FORCE_INLINE
uint32 voxel_mesh_row_faces(
    const VoxelMeshTables* const __restrict tables,
    const uint8* const __restrict voxels,
    const uint8* const __restrict neighbors,
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    #if defined(__ARM_FEATURE_SVE)
        // Only vectors larger than NEON
        if (steps >= 8) {
            return voxel_mesh_row_faces_sve(tables, voxels, neighbors);
        }
    #endif

    #if defined(__ARM_NEON)
        if (steps >= 4) {
            return voxel_mesh_row_faces_neon(tables, voxels, neighbors);
        }
    #endif

    #if defined(__AVX2__)
        if (steps >= 8) {
            return voxel_mesh_row_faces_32(tables, voxels, neighbors);
        }
    #endif

    #if defined(__SSE4_2__)
        if (steps >= 4) {
            return voxel_mesh_row_faces_16(tables, voxels, neighbors);
        }
    #endif

    uint32 faces = 0;
    for (int32 a = 0; a < CHUNK_SIZE; ++a) {
        const uint32 v = voxel_mesh_table_index(voxels[a]);
        const uint32 n = voxel_mesh_table_index(neighbors[a]);
        const uint32 visible = tables->visible[v] & ~tables->occludes[n] & (voxels[a] != neighbors[a] ? 0xFF : 0x00);

        faces |= (visible & 1U) << a;
    }

    return faces;
}

/**
 * Voxels of a row that are solid for the surface
 *
 * @param const VoxelMeshTables*    tables  Type tables
 * @param const uint8*              voxels  Row (CHUNK_SIZE voxels)
 * @param int32                     steps   Runtime SIMD step size, >= 8 = AVX2/SVE, >= 4 = SSE/NEON path
 *
 * @return uint32 Bit a = voxels[a] is solid
 */
FORCE_INLINE
uint32 voxel_mesh_row_surface(
    const VoxelMeshTables* const __restrict tables,
    const uint8* const __restrict voxels,
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    #if defined(__ARM_FEATURE_SVE)
        // Only vectors larger than NEON
        if (steps >= 8) {
            return voxel_mesh_row_surface_sve(tables, voxels);
        }
    #endif

    #if defined(__ARM_NEON)
        if (steps >= 4) {
            return voxel_mesh_row_surface_neon(tables, voxels);
        }
    #endif

    #if defined(__AVX2__)
        if (steps >= 8) {
            return voxel_mesh_row_surface_32(tables, voxels);
        }
    #endif

    #if defined(__SSE4_2__)
        if (steps >= 4) {
            return voxel_mesh_row_surface_16(tables, voxels);
        }
    #endif

    uint32 solid = 0;
    for (int32 a = 0; a < CHUNK_SIZE; ++a) {
        solid |= (tables->surface[voxel_mesh_table_index(voxels[a])] & 1U) << a;
    }

    return solid;
}

/**
 * voxel_mesh_row_faces() for multiple rows (AVX512: two rows at once)
 *
 * @param const VoxelMeshTables*    tables          Type tables
 * @param const uint8*              voxels          First row (CHUNK_SIZE voxels)
 * @param int32                     stride          Distance between the rows
 * @param const uint8*              neighbors       Neighbors of the first row (CHUNK_SIZE voxels)
 * @param int32                     neighbor_stride Distance between the neighbor rows (0 = same neighbors for all rows)
 * @param int32                     count           Number of rows
 * @param uint32*                   faces           Output, faces of every row (bit a = voxel a of the row has a face)
 * @param int32                     steps           Runtime SIMD step size, >= 16 = AVX512, >= 8 = AVX2/SVE, >= 4 = SSE/NEON path
 *
 * @return void
 */
FORCE_INLINE
void voxel_mesh_rows_faces(
    const VoxelMeshTables* const __restrict tables,
    const uint8* const __restrict voxels, int32 stride,
    const uint8* const __restrict neighbors, int32 neighbor_stride,
    int32 count,
    uint32* const __restrict faces,
    int32 steps
) NO_EXCEPT
{
    int32 i = 0;

    #if defined(__AVX512F__)
        if (steps >= 16) {
            for (; i + 2 <= count; i += 2) {
                const uint8* const row = voxels + i * stride;
                const uint8* const n_row = neighbors + i * neighbor_stride;

                const uint64 bits = voxel_mesh_row_faces_64(
                    tables,
                    voxel_mesh_rows_load(row, row + stride),
                    voxel_mesh_rows_load(n_row, n_row + neighbor_stride)
                );

                faces[i] = (uint32) bits;
                faces[i + 1] = (uint32) (bits >> 32);
            }
        }
    #endif

    for (; i < count; ++i) {
        faces[i] = voxel_mesh_row_faces(tables, voxels + i * stride, neighbors + i * neighbor_stride, steps);
    }
}

/**
 * voxel_mesh_row_surface() for multiple rows (AVX512: two rows at once)
 *
 * @param const VoxelMeshTables*    tables  Type tables
 * @param const uint8*              voxels  First row (CHUNK_SIZE voxels)
 * @param int32                     stride  Distance between the rows
 * @param int32                     count   Number of rows
 * @param uint32*                   solid   Output, solid voxels of every row (bit a = voxel a of the row is solid)
 * @param int32                     steps   Runtime SIMD step size, >= 16 = AVX512, >= 8 = AVX2/SVE, >= 4 = SSE/NEON path
 *
 * @return void
 */
FORCE_INLINE
void voxel_mesh_rows_surface(
    const VoxelMeshTables* const __restrict tables,
    const uint8* const __restrict voxels, int32 stride,
    int32 count,
    uint32* const __restrict solid,
    int32 steps
) NO_EXCEPT
{
    int32 i = 0;

    #if defined(__AVX512F__)
        if (steps >= 16) {
            for (; i + 2 <= count; i += 2) {
                const uint8* const row = voxels + i * stride;
                const uint64 bits = voxel_mesh_row_surface_64(tables, voxel_mesh_rows_load(row, row + stride));

                solid[i] = (uint32) bits;
                solid[i + 1] = (uint32) (bits >> 32);
            }
        }
    #endif

    for (; i < count; ++i) {
        solid[i] = voxel_mesh_row_surface(tables, voxels + i * stride, steps);
    }
}

// Surface columns of the shape normals
////////////////////////////////////////
// The slope scans of voxel_mesh_surface() walk vertically through the columns around a face.
// Instead of reading voxel by voxel (neighbor chunks, voxel store lookups) every column of the chunk + the
// VOXEL_WORLD_SLOPE_RADIUS columns around it is converted once into bit masks over y -> a scan is a bit search.
//
// Column bit b = local y (b - VOXEL_MESH_COLUMN_Y0), 3 chunk layers: y = -CHUNK_SIZE .. 2 * CHUNK_SIZE - 1
// The voxels are the same as the former per voxel sampling:
//      inside of the chunk                         -> the chunk
//      one axis outside (neighbor chunk)           -> VoxelMeshInput::neighbors or ::missing (never unknown)
//      two axes outside (e.g. x + y, diagonal)     -> voxel store (stone below, air above/outside, unknown if not loaded)
// The corner columns (x and z outside) are never scanned: the scans only move along one horizontal axis.

#define VOXEL_MESH_APRON VOXEL_WORLD_SLOPE_RADIUS
#define VOXEL_MESH_COLUMNS_DIM (CHUNK_SIZE + 2 * VOXEL_MESH_APRON)
#define VOXEL_MESH_COLUMN_Y0 CHUNK_SIZE

// The own column is scanned from y = 0 .. CHUNK_SIZE - 1, the neighbors from the found top (+- SLOPE_SCAN)
// -> the scans read y = -2 * SLOPE_SCAN .. CHUNK_SIZE - 1 + 2 * SLOPE_SCAN, the scan window starts at bit 1..63
static_assert(VOXEL_WORLD_SLOPE_SCAN < CHUNK_SIZE / 2, "The slope scans must stay within the column masks");
static_assert(
    VOXEL_MESH_APRON >= 1 && VOXEL_MESH_APRON <= CHUNK_SIZE,
    "The scans read the direct neighbor columns, the apron columns are part of the neighbor chunks"
);

struct VoxelMeshColumn {
    // Solid for the surface (VoxelMeshTables::surface), unknown voxels are not solid
    uint64 solid[2];

    // In memory (the scans stop at unknown voxels)
    uint64 known[2];
};

struct VoxelMeshColumns {
    // Index = (z + APRON) * COLUMNS_DIM + x + APRON
    VoxelMeshColumn columns[VOXEL_MESH_COLUMNS_DIM * VOXEL_MESH_COLUMNS_DIM];
};

/**
 * Voxels of a chunk next to the mesh chunk (same voxels as the former per voxel sampling, see above)
 *
 * @param const VoxelMeshInput* input   Mesh input
 * @param int32                 dx      Chunk offset x (-1, 0, 1)
 * @param int32                 dy      Chunk offset y (-1, 0, 1)
 * @param int32                 dz      Chunk offset z (-1, 0, 1)
 * @param int32*                type    Type of every voxel if NULL is returned (VOXEL_UNKNOWN = not in memory)
 *
 * @return const uint8* Voxels or NULL
 */
static inline
const uint8* voxel_mesh_source(
    const VoxelMeshInput* const __restrict input,
    int32 dx,
    int32 dy,
    int32 dz,
    int32* const __restrict type
) NO_EXCEPT
{
    const int32 outside = (dx != 0) + (dy != 0) + (dz != 0);
    if (outside == 0) {
        return input->center;
    }

    if (outside == 1) {
        const int32 face = dx > 0 ? VOXEL_FACE_POS_X
            : dx < 0 ? VOXEL_FACE_NEG_X
            : dy > 0 ? VOXEL_FACE_POS_Y
            : dy < 0 ? VOXEL_FACE_NEG_Y
            : dz > 0 ? VOXEL_FACE_POS_Z
            : VOXEL_FACE_NEG_Z;

        *type = input->missing[face];

        return input->neighbors[face];
    }

    return voxel_store_chunk_voxels(
        input->store,
        { input->chunk.x + dx, input->chunk.y + dy, input->chunk.z + dz },
        type
    );
}

/**
 * Writes the masks of one chunk layer of a column
 *
 * @param VoxelMeshColumn*  column  Column
 * @param int32             layer   Chunk layer (-1, 0, 1)
 * @param uint32            solid   Solid bits of the layer (bit = local y in the layer)
 * @param uint32            known   Known bits of the layer
 *
 * @return void
 */
FORCE_INLINE
void voxel_mesh_column_layer(VoxelMeshColumn* const column, int32 layer, uint32 solid, uint32 known) NO_EXCEPT
{
    // Layer -1 = bits 0..31, layer 0 = bits 32..63 of word 0, layer 1 = bits 0..31 of word 1 (the rest is never read)
    if (layer < 0) {
        column->solid[0] = solid;
        column->known[0] = known;
    } else if (layer == 0) {
        column->solid[0] |= (uint64) solid << 32;
        column->known[0] |= (uint64) known << 32;
    } else {
        column->solid[1] = solid;
        column->known[1] = known;
    }
}

/**
 * Creates the column masks of a chunk (once per chunk, before the shape normals)
 *
 * @param const VoxelMeshInput*     input   Mesh input
 * @param const VoxelMeshTables*    tables  Type tables
 * @param VoxelMeshColumns*         columns Output
 *
 * @return void
 */
static inline
void voxel_mesh_columns_build(
    const VoxelMeshInput* const __restrict input,
    const VoxelMeshTables* const __restrict tables,
    VoxelMeshColumns* const __restrict columns
) NO_EXCEPT
{
    const int32 dim = VOXEL_MESH_COLUMNS_DIM;
    const int32 apron = VOXEL_MESH_APRON;
    const int32 layer_size = CHUNK_SIZE * CHUNK_SIZE;

    // The corner columns are never scanned, unknown in case they ever are
    for (int32 z = 0; z < dim; ++z) {
        if (z >= apron && z < apron + CHUNK_SIZE) {
            continue;
        }

        for (int32 x = 0; x < dim; ++x) {
            if (x < apron || x >= apron + CHUNK_SIZE) {
                columns->columns[z * dim + x] = {};
            }
        }
    }

    // The layers in the order -1, 0, 1 (voxel_mesh_column_layer() combines them in this order)
    // Rows along x, this includes the columns of the chunk + the apron columns in z (rows of the z neighbors)
    // The solid bits of the 32 rows (y) of a z row are transposed -> the 32 columns (x) of the z row
    for (int32 z = -apron; z < CHUNK_SIZE + apron; ++z) {
        const int32 dz = z < 0 ? -1 : (z >= CHUNK_SIZE ? 1 : 0);
        const int32 local_z = z - dz * CHUNK_SIZE;
        VoxelMeshColumn* const row = &columns->columns[(z + apron) * dim + apron];

        for (int32 layer = -1; layer <= 1; ++layer) {
            int32 type;
            const uint8* const voxels = voxel_mesh_source(input, 0, layer, dz, &type);

            if (!voxels) {
                const uint32 known = type == VOXEL_UNKNOWN ? 0 : 0xFFFFFFFF;
                const uint32 solid = known && tables->surface[voxel_mesh_table_index((uint8) type)] ? 0xFFFFFFFF : 0;

                for (int32 x = 0; x < CHUNK_SIZE; ++x) {
                    voxel_mesh_column_layer(&row[x], layer, solid, known);
                }

                continue;
            }

            uint32 bits[CHUNK_SIZE];
            voxel_mesh_rows_surface(tables, voxels + local_z * CHUNK_SIZE, layer_size, CHUNK_SIZE, bits, input->steps);

            // bits[x] = solid bits over y of the column x
            bits_transpose_32(bits);

            for (int32 x = 0; x < CHUNK_SIZE; ++x) {
                voxel_mesh_column_layer(&row[x], layer, bits[x], 0xFFFFFFFF);
            }
        }
    }

    // The apron columns in x (last/first columns of the x neighbors) have to be read column by column
    for (int32 side = 0; side < 2; ++side) {
        const int32 dx = side ? 1 : -1;

        for (int32 layer = -1; layer <= 1; ++layer) {
            int32 type;
            const uint8* const voxels = voxel_mesh_source(input, dx, layer, 0, &type);

            const uint32 known = voxels || type != VOXEL_UNKNOWN ? 0xFFFFFFFF : 0;
            const uint32 uniform = !voxels && known && tables->surface[voxel_mesh_table_index((uint8) type)]
                ? 0xFFFFFFFF
                : 0;

            for (int32 i = 0; i < apron; ++i) {
                // Column x of the mesh chunk: -apron .. -1 or CHUNK_SIZE .. CHUNK_SIZE + apron - 1
                const int32 x = side ? CHUNK_SIZE + i : -apron + i;
                const int32 local_x = x - dx * CHUNK_SIZE;

                for (int32 z = 0; z < CHUNK_SIZE; ++z) {
                    uint32 solid = uniform;
                    if (voxels) {
                        const uint8* voxel = voxels + voxel_index(local_x, 0, z);
                        for (int32 y = 0; y < CHUNK_SIZE; ++y, voxel += layer_size) {
                            solid |= (tables->surface[voxel_mesh_table_index(*voxel)] & 1U) << y;
                        }
                    }

                    voxel_mesh_column_layer(&columns->columns[(z + apron) * dim + x + apron], layer, solid, known);
                }
            }
        }
    }
}

// Unknown surface height (voxels not in memory)
#define VOXEL_MESH_SURFACE_UNKNOWN (-0x7FFFFFFF)

/**
 * Top voxel of the surface of a column near a height (relative to the chunk)
 *
 * Solid at y -> scans up to the last solid voxel, air at y -> scans down to the first solid voxel
 * (at most VOXEL_WORLD_SLOPE_SCAN voxels, a larger distance returns y +- VOXEL_WORLD_SLOPE_SCAN)
 * An unknown voxel before the end of the scan -> unknown
 *
 * @param const VoxelMeshColumns*   columns Column masks from voxel_mesh_columns_build()
 * @param int32                     x       Local x
 * @param int32                     z       Local z
 * @param int32                     y       Local start y
 *
 * @return int32 Local y of the top voxel or VOXEL_MESH_SURFACE_UNKNOWN
 */
FORCE_INLINE
int32 voxel_mesh_surface(const VoxelMeshColumns* const columns, int32 x, int32 z, int32 y) NO_EXCEPT
{
    const int32 scan = VOXEL_WORLD_SLOPE_SCAN;

    ASSERT_TRUE(
        x >= -VOXEL_MESH_APRON && x < CHUNK_SIZE + VOXEL_MESH_APRON
        && z >= -VOXEL_MESH_APRON && z < CHUNK_SIZE + VOXEL_MESH_APRON
    );

    const VoxelMeshColumn* const column = &columns->columns[
        (z + VOXEL_MESH_APRON) * VOXEL_MESH_COLUMNS_DIM + x + VOXEL_MESH_APRON
    ];

    // Window of the scan (2 * scan + 1 bits), bit scan = y
    const int32 offset = y - scan + VOXEL_MESH_COLUMN_Y0;
    ASSERT_TRUE(offset > 0 && offset < 64);

    const uint64 solid = (column->solid[0] >> offset) | (column->solid[1] << (64 - offset));
    const uint64 known = (column->known[0] >> offset) | (column->known[1] << (64 - offset));

    const uint64 start = 1ULL << scan;
    if (!(known & start)) {
        return VOXEL_MESH_SURFACE_UNKNOWN;
    }

    const uint64 scan_mask = start - 1;

    if (solid & start) {
        // Up: the first voxel above y that is not solid (air or unknown), bit k = y + 1 + k
        const uint64 stop = (~solid >> (scan + 1)) & scan_mask;
        if (!stop) {
            return y + scan;
        }

        const int32 k = compiler_find_first_bit_r2l(stop);

        return (known >> (scan + 1 + k)) & 1
            ? y + k
            : VOXEL_MESH_SURFACE_UNKNOWN;
    }

    // Down: the first voxel below y that is solid or unknown, bit b = y - scan + b
    const uint64 stop = (solid | ~known) & scan_mask;
    if (!stop) {
        return y - scan;
    }

    const int32 b = compiler_find_first_bit_l2r(stop);

    return (known >> b) & 1
        ? y - scan + b
        : VOXEL_MESH_SURFACE_UNKNOWN;
}

/**
 * Shape normal of a face cell (slope lighting) from the voxels around it
 *
 * @param const VoxelMeshColumns*   columns Column masks from voxel_mesh_columns_build()
 * @param int32                     face    Face direction (VoxelFaceDirection)
 * @param int32                     x       Local x of the voxel of the face
 * @param int32                     y       Local y
 * @param int32                     z       Local z
 *
 * @return uint32 Encoded normal from voxel_world_normal_encode()
 */
static inline
uint32 voxel_mesh_normal(const VoxelMeshColumns* const columns, int32 face, int32 x, int32 y, int32 z) NO_EXCEPT
{
    if (face == VOXEL_FACE_NEG_Y) {
        return voxel_world_face_normal_code(face);
    }

    // Top of the own column (top faces: the voxel itself, side faces: the top of the wall above the face)
    const int32 own = voxel_mesh_surface(columns, x, z, y);
    if (own == VOXEL_MESH_SURFACE_UNKNOWN) {
        return voxel_world_face_normal_code(face);
    }

    // The neighbors are scanned from the own top -> the surface this face belongs to
    const int32 r = VOXEL_WORLD_SLOPE_RADIUS;
    const int32 hl = voxel_mesh_surface(columns, x - r, z, own);
    const int32 hr = voxel_mesh_surface(columns, x + r, z, own);
    const int32 hd = voxel_mesh_surface(columns, x, z - r, own);
    const int32 hu = voxel_mesh_surface(columns, x, z + r, own);
    const bool known = hl != VOXEL_MESH_SURFACE_UNKNOWN && hr != VOXEL_MESH_SURFACE_UNKNOWN
        && hd != VOXEL_MESH_SURFACE_UNKNOWN && hu != VOXEL_MESH_SURFACE_UNKNOWN;

    f32 jump;
    if (face == VOXEL_FACE_POS_Y) {
        // The largest step to a direct neighbor
        static const int32 DIR[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

        jump = 0.0f;
        for (int32 i = 0; i < 4; ++i) {
            const int32 n = voxel_mesh_surface(columns, x + DIR[i][0], z + DIR[i][1], own);
            jump = n == VOXEL_MESH_SURFACE_UNKNOWN
                ? 1.0e6f
                : oms_max(jump, (f32) OMS_ABS_I32(own - n));
        }
    } else {
        // The step of the face itself: own top - the ground in front of the face
        const int32 n = voxel_mesh_surface(
            columns,
            x + VOXEL_FACE_NORMAL[face][0], z + VOXEL_FACE_NORMAL[face][2],
            y
        );
        jump = n == VOXEL_MESH_SURFACE_UNKNOWN ? 1.0e6f : (f32) (own - n);
    }

    return voxel_world_shape_normal(face, known, (f32) hl, (f32) hr, (f32) hd, (f32) hu, (f32) r, jump);
}

/**
 * Checks if a layer (y) of a chunk only contains air
 *
 * @param const uint8*  voxels  Chunk voxels
 * @param int32         y       Layer
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_layer_is_empty(const uint8* const voxels, int32 y) NO_EXCEPT
{
    const uint8* const layer = voxels + y * CHUNK_SIZE * CHUNK_SIZE;
    for (int32 i = 0; i < CHUNK_SIZE * CHUNK_SIZE; i += 8) {
        uint64 v;
        memcpy(&v, layer + i, sizeof(v));
        if (v) {
            return false;
        }
    }

    return true;
}

/**
 * Checks if all voxels of a chunk border plane hide the faces of the given type
 *
 * @param const VoxelMeshInput* input   Mesh input
 * @param int32                 face    Neighbor direction (VoxelFaceDirection)
 * @param uint8                 type    Type of the (uniform) chunk
 *
 * @return bool
 */
static inline
bool voxel_border_hides(const VoxelMeshInput* const input, int32 face, uint8 type) NO_EXCEPT
{
    const uint8* const n = input->neighbors[face];
    if (!n) {
        return !voxel_face_is_visible(type, input->missing[face]);
    }

    for (int32 a = 0; a < CHUNK_SIZE; ++a) {
        for (int32 b = 0; b < CHUNK_SIZE; ++b) {
            int32 index;
            switch (face) {
                case VOXEL_FACE_POS_X: index = voxel_index(0, a, b); break;
                case VOXEL_FACE_NEG_X: index = voxel_index(CHUNK_SIZE - 1, a, b); break;
                case VOXEL_FACE_POS_Y: index = voxel_index(a, 0, b); break;
                case VOXEL_FACE_NEG_Y: index = voxel_index(a, CHUNK_SIZE - 1, b); break;
                case VOXEL_FACE_POS_Z: index = voxel_index(a, b, 0); break;
                default: index = voxel_index(a, b, CHUNK_SIZE - 1); break;
            }

            if (voxel_face_is_visible(type, n[index])) {
                return false;
            }
        }
    }

    return true;
}

/**
 * Greedy meshing of a slice with occupancy bits per row (same result as voxel_world_greedy() with dim_a = CHUNK_SIZE)
 *
 * Only the occupied cells are visited (bit search), a rectangle clears its bits instead of its cells
 * -> the cells of unoccupied bits are never read (they don't need to be cleared).
 *
 * @param const uint32*                 mask    Face cells (CHUNK_SIZE per row), only valid where the row bit is set
 * @param uint32*                       rows    Occupancy per row (bit a = cell a), consumed
 * @param int32                         dim_b   Rows
 * @param const VoxelWorldGreedyEmit*   emit    Output
 *
 * @return void
 */
static inline
void voxel_mesh_greedy(
    const uint32* const __restrict mask,
    uint32* const __restrict rows,
    int32 dim_b,
    const VoxelWorldGreedyEmit* const __restrict emit
) NO_EXCEPT
{
    const int32 axis_a = VOXEL_FACE_AXIS_A[emit->face];
    const int32 axis_b = VOXEL_FACE_AXIS_B[emit->face];

    for (int32 b = 0; b < dim_b; ++b) {
        const uint32* const row = mask + b * CHUNK_SIZE;

        // Rectangles clear the bits of this row behind them -> the next set bit is the next rectangle start
        while (rows[b]) {
            const int32 a = compiler_find_first_bit_r2l(rows[b]);
            const uint32 type = row[a];

            int32 width = 1;
            while (a + width < CHUNK_SIZE && ((rows[b] >> (a + width)) & 1) && row[a + width] == type) {
                ++width;
            }

            const uint32 span = bits_mask((uint32) width) << a;

            int32 height = 1;
            while (b + height < dim_b && (rows[b + height] & span) == span) {
                const uint32* const next = mask + (b + height) * CHUNK_SIZE + a;

                int32 k = 0;
                while (k < width && next[k] == type) {
                    ++k;
                }

                if (k < width) {
                    break;
                }

                ++height;
            }

            for (int32 h = 0; h < height; ++h) {
                rows[b + h] &= ~span;
            }

            if (emit->out && *emit->count < emit->capacity) {
                int32 block[3] = { emit->slice.x, emit->slice.y, emit->slice.z };
                block[axis_a] += a;
                block[axis_b] += b;

                voxel_world_face_pack(
                    emit->out + (*emit->count) * VOXEL_INSTANCE_UINT32,
                    emit->base_x + block[0] * emit->scale,
                    block[1],
                    emit->base_z + block[2] * emit->scale,
                    (uint16) VOXEL_WORLD_FACE_CELL_TYPE(type), emit->face,
                    width, height,
                    VOXEL_WORLD_FACE_CELL_NORMAL(type)
                );
            }

            ++(*emit->count);
        }
    }
}

/**
 * Creates the faces of a chunk (LOD 0, greedy meshing)
 *
 * If out is NULL the faces are only counted.
 *
 * @param const VoxelMeshInput* input       Chunk + neighbors
 * @param v3_int32              chunk       Chunk coordinate
 * @param uint32*               out         Output faces (VOXEL_INSTANCE_UINT32 per face, NULL = count only)
 * @param uint32                capacity    Max. faces in out (ignored if out is NULL)
 * @param uint16*               face_counts Faces per direction (VOXEL_FACE_COUNT entries, optional)
 *
 * @return uint32 Number of faces, 0xFFFFFFFF if out is too small
 */
inline
uint32 voxel_mesh_chunk(
    const VoxelMeshInput* const __restrict input,
    v3_int32 chunk,
    uint32* __restrict out,
    uint32 capacity,
    uint16* __restrict face_counts = NULL
) NO_EXCEPT
{
    if (face_counts) {
        memset(face_counts, 0, sizeof(uint16) * VOXEL_FACE_COUNT);
    }

    const uint8* const voxels = input->center;

    // Uniform chunks: empty = no faces, solid = only faces where a neighbor doesn't hide the border
    uint8 uniform;
    if (voxel_chunk_uniform(voxels, &uniform)) {
        if (uniform == VOXEL_AIR) {
            return 0;
        }

        bool hidden = true;
        for (int32 f = 0; f < VOXEL_FACE_COUNT && hidden; ++f) {
            hidden = voxel_border_hides(input, f, uniform);
        }

        if (hidden) {
            return 0;
        }
    }

    // The faces are written up to the capacity and counted beyond it (one pass)
    // A too small output is reported after the meshing
    // Layers with voxels (faces can only be on these layers)
    int32 y_lo = CHUNK_SIZE;
    int32 y_hi = -1;
    for (int32 y = 0; y < CHUNK_SIZE; ++y) {
        if (!voxel_layer_is_empty(voxels, y)) {
            y_lo = oms_min(y_lo, y);
            y_hi = y;
        }
    }

    if (y_hi < 0) {
        return 0;
    }

    uint32 count = 0;

    // Face cells: type + shape normal, packed by VOXEL_WORLD_FACE_CELL, only valid where the bit of rows is set
    uint32 mask[CHUNK_SIZE * CHUNK_SIZE];

    // Occupancy of the cells per row of the slice (bit a = cell a has a face)
    uint32 rows[CHUNK_SIZE];

    VoxelMeshTables tables;
    voxel_mesh_tables_init(&tables);

    // Column masks of the shape normals, created before the first face that needs them
    // (chunks without faces, e.g. hidden underground chunks, don't need them)
    VoxelMeshColumns columns;
    bool columns_ready = false;

    // Neighbor row of a missing neighbor chunk (type of VoxelMeshInput::missing)
    alignas(32) uint8 missing_row[CHUNK_SIZE];

    VoxelWorldGreedyEmit emit;
    emit.out = out;
    emit.count = &count;
    emit.capacity = out ? capacity : 0;
    emit.scale = 1;
    emit.base_x = chunk.x * CHUNK_SIZE;
    emit.base_z = chunk.z * CHUNK_SIZE;

    const int32 base_y = chunk.y * CHUNK_SIZE;
    const int32 layer = CHUNK_SIZE * CHUNK_SIZE;

    for (int32 o = 0; o < ARRAY_COUNT(VOXEL_FACE_ORDER); ++o) {
        const int32 face = VOXEL_FACE_ORDER[o];
        emit.face = face;
        const uint32 face_start = count;

        memset(missing_row, input->missing[face], sizeof(missing_row));

        // The -y faces have no shape normal
        const bool needs_columns = face != VOXEL_FACE_NEG_Y;

        // Every row of the slices: one visibility bit per voxel (32 at once),
        // only the voxels with a face get a cell with a shape normal
        switch (face) {
            case VOXEL_FACE_POS_Y:
            case VOXEL_FACE_NEG_Y: {
                // Slice = one layer, a = x, b = z
                const int32 dy = face == VOXEL_FACE_POS_Y ? 1 : -1;

                for (int32 s = y_lo; s <= y_hi; ++s) {
                    const uint8* const src = voxels + s * layer;
                    const int32 ny = s + dy;

                    // Neighbor layer (inside of the chunk or the neighbor chunk), NULL = missing neighbor
                    const uint8* neighbor = NULL;

                    // Unsigned range check: ny >= 0 && ny < CHUNK_SIZE
                    if ((uint32) ny < (uint32) CHUNK_SIZE) {
                        neighbor = voxels + ny * layer;
                    } else if (input->neighbors[face]) {
                        neighbor = input->neighbors[face] + (ny < 0 ? CHUNK_SIZE - 1 : 0) * layer;
                    }

                    voxel_mesh_rows_faces(
                        &tables,
                        src, CHUNK_SIZE,
                        neighbor ? neighbor : missing_row, neighbor ? CHUNK_SIZE : 0,
                        CHUNK_SIZE, rows, input->steps
                    );

                    bool any = false;
                    for (int32 z = 0; z < CHUNK_SIZE; ++z) {
                        const uint8* const row = src + z * CHUNK_SIZE;
                        uint32 faces = rows[z];
                        if (!faces) {
                            continue;
                        }

                        any = true;
                        if (needs_columns && !columns_ready) {
                            voxel_mesh_columns_build(input, &tables, &columns);
                            columns_ready = true;
                        }

                        uint32* const cells = mask + z * CHUNK_SIZE;
                        for (; faces; faces &= faces - 1) {
                            const int32 x = compiler_find_first_bit_r2l(faces);
                            cells[x] = VOXEL_WORLD_FACE_CELL(row[x], voxel_mesh_normal(&columns, face, x, s, z));
                        }
                    }

                    if (any) {
                        emit.slice = { 0, base_y + s, 0 };
                        voxel_mesh_greedy(mask, rows, CHUNK_SIZE, &emit);
                    }
                }
            } break;
            case VOXEL_FACE_POS_X:
            case VOXEL_FACE_NEG_X: {
                // Slice = one x column, a = z, b = y (only the layers y_lo..y_hi can contain faces)
                // The voxels of a slice aren't contiguous -> the visibility is computed for the rows along x
                // (neighbor = the next/previous voxel of the row) and transposed per layer: bits[y][x] = bit z
                const bool pos = face == VOXEL_FACE_POS_X;
                const uint8* const n_chunk = input->neighbors[face];

                // x of the neighbor voxel of the last/first voxel of a row in the neighbor chunk
                const int32 n_x = pos ? 0 : CHUNK_SIZE - 1;

                uint32 bits[CHUNK_SIZE][CHUNK_SIZE];
                for (int32 y = y_lo; y <= y_hi; ++y) {
                    // The rows with the outer neighbor at the end they face: shifted[z][1 + x] = row[x]
                    // -> +x neighbors = shifted[z] + 2, -x neighbors = shifted[z] + 0
                    alignas(64) uint8 shifted[CHUNK_SIZE][CHUNK_SIZE + 2];
                    for (int32 z = 0; z < CHUNK_SIZE; ++z) {
                        memcpy(shifted[z] + 1, voxels + voxel_index(0, y, z), CHUNK_SIZE);
                        shifted[z][pos ? CHUNK_SIZE + 1 : 0] = n_chunk
                            ? n_chunk[voxel_index(n_x, y, z)]
                            : input->missing[face];
                    }

                    voxel_mesh_rows_faces(
                        &tables,
                        voxels + voxel_index(0, y, 0), CHUNK_SIZE,
                        shifted[0] + (pos ? 2 : 0), CHUNK_SIZE + 2,
                        CHUNK_SIZE, bits[y], input->steps
                    );

                    bits_transpose_32(bits[y]);
                }

                for (int32 s = 0; s < CHUNK_SIZE; ++s) {
                    bool any = false;
                    for (int32 y = y_lo; y <= y_hi; ++y) {
                        uint32 faces = bits[y][s];
                        rows[y - y_lo] = faces;

                        if (!faces) {
                            continue;
                        }

                        any = true;
                        if (!columns_ready) {
                            voxel_mesh_columns_build(input, &tables, &columns);
                            columns_ready = true;
                        }

                        uint32* const cells = mask + (y - y_lo) * CHUNK_SIZE;
                        for (; faces; faces &= faces - 1) {
                            const int32 z = compiler_find_first_bit_r2l(faces);
                            cells[z] = VOXEL_WORLD_FACE_CELL(
                                voxels[voxel_index(s, y, z)],
                                voxel_mesh_normal(&columns, face, s, y, z)
                            );
                        }
                    }

                    if (any) {
                        emit.slice = { s, base_y + y_lo, 0 };
                        voxel_mesh_greedy(mask, rows, y_hi - y_lo + 1, &emit);
                    }
                }
            } break;
            case VOXEL_FACE_POS_Z:
            case VOXEL_FACE_NEG_Z: {
                // Slice = one z row, a = x, b = y
                const int32 dz = face == VOXEL_FACE_POS_Z ? 1 : -1;

                for (int32 s = 0; s < CHUNK_SIZE; ++s) {
                    const int32 nz = s + dz;
                    const bool inside = nz >= 0 && nz < CHUNK_SIZE;
                    const uint8* const n_chunk = inside ? voxels : input->neighbors[face];
                    const int32 n_z = inside ? nz : (nz < 0 ? CHUNK_SIZE - 1 : 0);

                    voxel_mesh_rows_faces(
                        &tables,
                        voxels + voxel_index(0, y_lo, s), layer,
                        n_chunk ? n_chunk + voxel_index(0, y_lo, n_z) : missing_row, n_chunk ? layer : 0,
                        y_hi - y_lo + 1, rows, input->steps
                    );

                    bool any = false;
                    for (int32 y = y_lo; y <= y_hi; ++y) {
                        const uint8* const row = voxels + voxel_index(0, y, s);
                        uint32 faces = rows[y - y_lo];
                        if (!faces) {
                            continue;
                        }

                        any = true;
                        if (!columns_ready) {
                            voxel_mesh_columns_build(input, &tables, &columns);
                            columns_ready = true;
                        }

                        uint32* const cells = mask + (y - y_lo) * CHUNK_SIZE;
                        for (; faces; faces &= faces - 1) {
                            const int32 x = compiler_find_first_bit_r2l(faces);
                            cells[x] = VOXEL_WORLD_FACE_CELL(row[x], voxel_mesh_normal(&columns, face, x, y, s));
                        }
                    }

                    if (any) {
                        emit.slice = { 0, base_y + y_lo, s };
                        voxel_mesh_greedy(mask, rows, y_hi - y_lo + 1, &emit);
                    }
                }
            } break;
            default:
                UNREACHABLE();
        }

        if (face_counts) {
            face_counts[face] = (uint16) (count - face_start);
        }
    }

    // Too small output: nothing usable was written (same result as the former count pass)
    if (out && count > capacity) {
        return 0xFFFFFFFF;
    }

    return count;
}

#endif
