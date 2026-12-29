/**
 * Voxel world
 *
 * The world is a generated voxel test map. Visible terrain faces are stored as packed
 * uint32 instances grouped by LOD and chunk. The area around the camera has its own
 * double-buffered LOD buffers.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_WORLD_H
#define COMS_ENTITY_VOXEL_VOXEL_WORLD_H

#include "../../stdlib/Stdlib.h"
#include "../../animation/Animation.h"
#include "../../log/Log.h"
#include "SparseChunk.h"
#include "VoxelWorldConfig.h"
#include "VoxelSpace.h"
#include "VoxelTypes.h"
#include "VoxelSurfaceGap.h"
#include "VoxelLiquid.h"
#include "ChunkOctree.h"
#include "../../thread/Atomic.h"
#include "../../hash/GeneralHash.h"
#include "../../physics/collision/Hitbox.h"

// Parallel loop (the scene runs it on the thread pool, NULL = serial): work(arg, index) for every index 0..count-1
// Same signature as VoxelMapWorkFunc/VoxelMapParallelFunc
typedef void (*VoxelWorldWorkFunc)(void* arg, int32 index);
typedef void (*VoxelWorldParallelFunc)(void* user, VoxelWorldWorkFunc work, void* arg, int32 count);

// Parallel meshing of the near area: scratch blocks (one per running work item) + chunks that didn't fit
#define VOXEL_WORLD_NEAR_MESH_BLOCKS 32
#define VOXEL_WORLD_NEAR_MESH_BLOCK_FACES (32 * 1024)
#define VOXEL_WORLD_NEAR_RETRY_MAX 256

/**
 * Runs a parallel loop (serial without a parallel function)
 *
 * @return void
 */
inline
void voxel_world_parallel(
    VoxelWorldParallelFunc parallel,
    void* user,
    VoxelWorldWorkFunc work,
    void* arg,
    int32 count
) NO_EXCEPT
{
    if (parallel) {
        parallel(user, work, arg, count);

        return;
    }

    for (int32 i = 0; i < count; ++i) {
        work(arg, i);
    }
}

// Level of detail
// LOD n renders blocks of (1 << n) voxels in x/z, every LOD has its own face list per chunk
// The heights of the coarse LODs are quantized
// Tall walls are still cheap since the greedy meshing merges them vertically
// CHUNK_SIZE must be divisible by (1 << (VOXEL_WORLD_LOD_COUNT - 1))
#define VOXEL_WORLD_LOD_COUNT 6

// Default max. chunk distance (horizontal, chebyshev) from the camera chunk per LOD
// Everything further away uses the last LOD
// The distances are a setting (gpu_terrain_lod_distance, e.g. phones: 8 8 12 18 24), every near build validates
// them with voxel_world_lod_distance_validate() and keeps its own copy (VoxelWorldNearBuffer::lod_distance)
// All LODs must fit into the map window from any camera position: the window reaches at least
// window / 2 - 1/8 window (shift margin) = 3/8 window from the camera -> the window size follows the last distance
// (max. window 128 chunks = 48 chunks)
// -> LOD 4 ends at the last distance, LOD 5 (blocks of 32 voxels = 16 m) fills the rest of the window and matches the
//    first far terrain level (16 m samples)
// LOD 0 = the editable area (fixed, edits only patch LOD 0 chunks, VoxelMesher.h)
// LOD 1 can't reach beyond VOXEL_WORLD_NEAR_RADIUS (only the near area has LOD 0/1 faces),
// a LOD with the same distance as the previous one is skipped
static CONSTEXPR const byte VOXEL_WORLD_LOD_DISTANCE[VOXEL_WORLD_LOD_COUNT - 1] = { 8, 16, 24, 36, 48 };

// Max. LOD distance of the setting (reach of the max. window, see above)
#define VOXEL_WORLD_LOD_DISTANCE_MAX (VOXEL_WORLD_CHUNKS_MAX * 3 / 8)

// Vertical step of the land heights per LOD in voxels
// Why: With a vertical resolution of 1 voxel a distant slope becomes a staircase of very wide, very low steps
//      (a LOD 5 block is 32 voxels wide, its walls are mostly 1-2 voxels high = a few pixels or less)
//      -> the distant terrain looks like a smooth height field instead of voxels.
// What: The land heights of a LOD are rounded down to multiples of its step (half the block width from LOD 2 on)
//      -> distant blocks are half cubes, their walls are as visible on screen as the steps of the near terrain.
//      The steps are nested (every step is a multiple of the finer ones, same base = the sea surface), so a coarse
//      block is never higher than the finer version of the same terrain -> walking closer only adds detail.
//      The sea floor is not quantized (shallow water would be raised to the water surface).
// The far terrain continues with the same rule
// Every value must be a multiple of the previous one, VOXEL_WORLD_HEIGHT_STEP_MAX = the largest value
// WARNING: Same values in water.vs (LOD_HEIGHT_STEP) and shadow.fs (HEIGHT_STEP_MAX)
//
// Currently off (all 1): rounding to a grid turns a tiny height difference that crosses a grid line into a full step
// (a 1 voxel bump on a plain became an 8 m wall at LOD 5, flat terrain looked extruded in the distance).
// The dark lines of the 1 voxel walls are handled by the lighting instead (slope lighting + side smoothing in voxel.fs).
// Old values: { 1, 1, 2, 4, 8, 16 }
static const int32 VOXEL_WORLD_LOD_HEIGHT_STEP[VOXEL_WORLD_LOD_COUNT] = { 1, 1, 1, 1, 1, 1 };
#define VOXEL_WORLD_HEIGHT_STEP_MAX 1

/**
 * Quantizes a land height (highest solid voxel) to the vertical step of a LOD
 *
 * Land (>= VOXEL_WORLD_SEA_Y, the water surface) is rounded down to a multiple of the step above the sea surface,
 * it stays land. The sea floor and "no terrain" (-1) are unchanged.
 * Nested: for steps a | b: quantize(h, b) <= quantize(h, a) <= h
 *
 * @param int32 h       Highest solid voxel
 * @param int32 step    Vertical step
 *
 * @return int32
 */
FORCE_INLINE
int32 voxel_world_height_quantize(int32 h, int32 step) NO_EXCEPT
{
    if (step <= 1 || h < VOXEL_WORLD_SEA_Y) {
        return h;
    }

    return VOXEL_WORLD_SEA_Y + ((h - VOXEL_WORLD_SEA_Y) / step) * step;
}

/**
 * Vertical step of a heightmap scale
 *
 * @param int32 scale Voxels per block (1 << lod)
 *
 * @return int32
 */
FORCE_INLINE
int32 voxel_world_height_step(int32 scale) NO_EXCEPT
{
    int32 lod = 0;
    while (lod < VOXEL_WORLD_LOD_COUNT - 1 && (1 << lod) < scale) {
        ++lod;
    }

    return VOXEL_WORLD_LOD_HEIGHT_STEP[lod];
}

// The LODs below VOXEL_WORLD_STATIC_LOD_MIN are only generated around the camera
// All other LODs are generated once for the whole map
#define VOXEL_WORLD_STATIC_LOD_MIN 2

// Chunk radius of the area around the camera with dynamically generated LODs
// Must be VOXEL_WORLD_LOD_DISTANCE[VOXEL_WORLD_STATIC_LOD_MIN - 1]
// (smaller distances of the setting leave the outer columns of the near area to the static LODs)
#define VOXEL_WORLD_NEAR_RADIUS 16
#define VOXEL_WORLD_NEAR_DIM (2 * VOXEL_WORLD_NEAR_RADIUS + 1)
#define VOXEL_WORLD_NEAR_COLUMNS (VOXEL_WORLD_NEAR_DIM * VOXEL_WORLD_NEAR_DIM)

// Max. chunks of a near buffer (sparse in y: only the chunks of a column that can have faces exist)
#define VOXEL_WORLD_NEAR_CHUNK_MAX (128 * 1024)

// Max. faces per near buffer, chunks that don't fit fall back to the static LODs
#define VOXEL_WORLD_NEAR_CAPACITY (512 * 1024)

#define VOXEL_WORLD_NEAR_NONE 0xFFFFFFFF

// Render distance of the voxel terrain in chunks (x/z): the whole map window is drawn from any camera position
// inside of the window (behind the window the far terrain continues)
#define VOXEL_WORLD_RENDER_RADIUS 128

// Terrain shadows
// The whole map is stored as surface heightmap with the resolution of this LOD (far shadows)
// The near area has its own LOD 0 surface heightmap (near shadows)
#define VOXEL_WORLD_SHADOW_LOD VOXEL_WORLD_STATIC_LOD_MIN

// Shadow cells per axis of the max. window (size of the gpu textures, a smaller window uses a part of them)
#define VOXEL_WORLD_SHADOW_DIM_MAX (VOXEL_WORLD_VOXELS_MAX >> VOXEL_WORLD_SHADOW_LOD)

/**
 * Shadow cells of a window per axis (VoxelWorldMesh::surface/liquid)
 *
 * @param const VoxelWindowSize* size Window
 *
 * @return int32
 */
FORCE_INLINE
int32 voxel_world_shadow_width(const VoxelWindowSize* const size) NO_EXCEPT
{
    return size->voxels_x >> VOXEL_WORLD_SHADOW_LOD;
}

FORCE_INLINE
int32 voxel_world_shadow_depth(const VoxelWindowSize* const size) NO_EXCEPT
{
    return size->voxels_z >> VOXEL_WORLD_SHADOW_LOD;
}

// Max. size (in voxels) of the near surface heightmap, includes the neighbors of the near area
#define VOXEL_WORLD_NEAR_SURFACE_DIM ((VOXEL_WORLD_NEAR_DIM + 2) * CHUNK_SIZE)

// Distance fog end in world units = view distance (the far terrain reaches up to here, the camera far plane is 10 km)
#define VOXEL_WORLD_FOG_DISTANCE 8000.0f

// 3 * uint32 per rendered face, packed by voxel_world_face_pack
#define VOXEL_INSTANCE_UINT32 3
#define VOXEL_INSTANCE_SIZE (VOXEL_INSTANCE_UINT32 * sizeof(uint32))


// Axes of the face rectangle (0 = x, 1 = y, 2 = z), same as in the voxel shader
// width is along axis A, height along axis B
static const int32 VOXEL_FACE_AXIS_A[6] = { 2, 2, 0, 0, 0, 0 };
static const int32 VOXEL_FACE_AXIS_B[6] = { 1, 1, 2, 2, 1, 1 };

// Same order as in the voxel shader
enum VoxelFaceDirection : byte {
    VOXEL_FACE_POS_X,
    VOXEL_FACE_NEG_X,
    VOXEL_FACE_POS_Y,
    VOXEL_FACE_NEG_Y,
    VOXEL_FACE_POS_Z,
    VOXEL_FACE_NEG_Z,
    VOXEL_FACE_COUNT,
};

// Order of the face directions inside of the face range of a chunk
// This allows the renderer to skip the directions that face away from the camera
// The heightmap of the coarse LODs has no -y faces, only the voxel meshed LOD 0 (overhangs, floating voxels)
// and the crowns of the coarse LODs (VoxelWorldCanopy)
static const int32 VOXEL_FACE_ORDER[] = {
    VOXEL_FACE_POS_Y,
    VOXEL_FACE_POS_X,
    VOXEL_FACE_NEG_X,
    VOXEL_FACE_POS_Z,
    VOXEL_FACE_NEG_Z,
    VOXEL_FACE_NEG_Y,
};

// Face normals (index = VoxelFaceDirection)
static const int32 VOXEL_FACE_NORMAL[VOXEL_FACE_COUNT][3] = {
    { 1, 0, 0 }, { -1, 0, 0 },
    { 0, 1, 0 }, { 0, -1, 0 },
    { 0, 0, 1 }, { 0, 0, -1 },
};

// Shape normal of the faces (slope lighting)
//////////////////////////////////////////////
// Why: A slope is a staircase of top faces + walls that all have one of 5 normals -> a whole mountain side is lit
//      with one value per direction, up close it looks like one flat color without any shape.
// What: The lighting normal of a face is blended towards the normal of the terrain surface around its column
//      (gradient of the surface heights), the face normal still separates the tops from the walls.
//      The normal is calculated once per face cell when the faces are generated and stored in the face
//      (formerly per pixel in voxel.fs from the surface heightmaps: up to 9 texture lookups per pixel).
//      Faces with different normals are not merged (greedy meshing).
// The heights come from the voxels (LOD 0: vertical scans around the face -> works with overhangs and floating
// islands) or from the heightmap of the LOD (coarse LODs).

// Blend towards the surface normal for top faces and walls
#define VOXEL_WORLD_SLOPE_LIGHT_TOP 0.5f
#define VOXEL_WORLD_SLOPE_LIGHT_SIDE 0.7f

// Half width of the gradient [voxels] (coarse LODs: at least one block)
#define VOXEL_WORLD_SLOPE_RADIUS 2

// Steps between neighboring columns [voxels]: up to MIN = slope (full slope lighting), from MAX on = wall/cliff (none)
#define VOXEL_WORLD_SLOPE_STEP_MIN 2.0f
#define VOXEL_WORLD_SLOPE_STEP_MAX 4.0f

// Max. distance of the vertical surface scans of the voxel mesher [voxels]
// Larger height differences are cut (the slope lighting is 0 from a gradient of 3 voxels per voxel anyway)
#define VOXEL_WORLD_SLOPE_SCAN 12

// Voxels around a face that its shape normal depends on (an edit re-meshes the chunks in this range)
//      x/z: the gradient radius + the column in front of a side face
//      y:   the scan of the own column + the scans of the neighbors from its top
#define VOXEL_WORLD_SLOPE_REACH_XZ (VOXEL_WORLD_SLOPE_RADIUS + 1)
#define VOXEL_WORLD_SLOPE_REACH_Y (2 * VOXEL_WORLD_SLOPE_SCAN)

/**
 * Encodes a unit normal as 2 x 8 bit octahedral coordinates (same decoding in voxel.vs)
 * The axis normals are encoded exactly (127 = 0)
 *
 * @param v3_f32 n Unit normal
 *
 * @return uint32 x (8 bit) | z (8 bit) << 8
 */
FORCE_INLINE
uint32 voxel_world_normal_encode(v3_f32 n) NO_EXCEPT
{
    const f32 l1 = fabsf(n.x) + fabsf(n.y) + fabsf(n.z);
    f32 u = n.x / l1;
    f32 v = n.z / l1;

    // Lower hemisphere: folded over the diagonals
    if (n.y < 0.0f) {
        const f32 fu = (1.0f - fabsf(v)) * (u >= 0.0f ? 1.0f : -1.0f);
        const f32 fv = (1.0f - fabsf(u)) * (v >= 0.0f ? 1.0f : -1.0f);
        u = fu;
        v = fv;
    }

    const uint32 eu = (uint32) (int32) floorf((u * 0.5f + 0.5f) * 254.0f + 0.5f);
    const uint32 ev = (uint32) (int32) floorf((v * 0.5f + 0.5f) * 254.0f + 0.5f);

    return (eu & 0xFF) | ((ev & 0xFF) << 8);
}

// Encoded normal of a face direction (no slope lighting)
FORCE_INLINE
uint32 voxel_world_face_normal_code(int32 face) NO_EXCEPT
{
    return voxel_world_normal_encode({
        (f32) VOXEL_FACE_NORMAL[face][0],
        (f32) VOXEL_FACE_NORMAL[face][1],
        (f32) VOXEL_FACE_NORMAL[face][2]
    });
}

/**
 * Shape normal of a face (slope lighting), same rules as the former per pixel version of voxel.fs
 *
 * All heights are the y of the top voxel of a column [voxels], only the differences matter.
 *
 * @param int32 face    Face direction (VoxelFaceDirection)
 * @param bool  known   All heights are known (otherwise the face normal is used)
 * @param f32   hl      Height at column - (r, 0)
 * @param f32   hr      Height at column + (r, 0)
 * @param f32   hd      Height at column - (0, r)
 * @param f32   hu      Height at column + (0, r)
 * @param f32   r       Gradient radius [voxels]
 * @param f32   jump    Top faces: the largest step to a direct neighbor column, side faces: the step of the face itself
 *
 * @return uint32 Encoded normal from voxel_world_normal_encode()
 */
static inline
uint32 voxel_world_shape_normal(int32 face, bool known, f32 hl, f32 hr, f32 hd, f32 hu, f32 r, f32 jump) NO_EXCEPT
{
    const f32 nx = (f32) VOXEL_FACE_NORMAL[face][0];
    const f32 ny = (f32) VOXEL_FACE_NORMAL[face][1];
    const f32 nz = (f32) VOXEL_FACE_NORMAL[face][2];

    // Not for the bottom faces of overhangs
    if (!known || ny < -0.5f) {
        return voxel_world_face_normal_code(face);
    }

    // Surface normal (central differences)
    v3_f32 slope = { hl - hr, 2.0f * r, hd - hu };
    const f32 slope_len = intrin_sqrt_f32(slope.x * slope.x + slope.y * slope.y + slope.z * slope.z);
    slope.x /= slope_len;
    slope.y /= slope_len;
    slope.z /= slope_len;

    const f32 slope_xz = intrin_sqrt_f32(slope.x * slope.x + slope.z * slope.z);

    // Only real terrain slopes: walls + cliffs (e.g. the edge of a building, tan > ~2) keep the face normal
    f32 weight = oms_lerp_fast(VOXEL_WORLD_SLOPE_LIGHT_SIDE, VOXEL_WORLD_SLOPE_LIGHT_TOP, ny)
        * (1.0f - smoothstep(1.5f, 3.0f, slope_xz / oms_max(slope.y, 0.001f)));

    // A slope is a staircase of small steps (1 - 2 voxels per column), a wall/cliff is one large jump
    weight *= 1.0f - smoothstep(VOXEL_WORLD_SLOPE_STEP_MIN, VOXEL_WORLD_SLOPE_STEP_MAX, jump);

    // Side faces: only steps of a slope that falls towards the face. A wall on flat ground has no slope
    // (the gradient around it is ~0 -> the normal points up), it would be lit like a top face.
    if (ny < 0.5f) {
        weight *= slope_xz > 0.0001f
            ? smoothstep(0.05f, 0.25f, slope_xz) * oms_max((slope.x * nx + slope.z * nz) / slope_xz, 0.0f)
            : 0.0f;
    }

    if (weight <= 0.0f) {
        return voxel_world_face_normal_code(face);
    }

    v3_f32 shape = {
        oms_lerp_fast(nx, slope.x, weight),
        oms_lerp_fast(ny, slope.y, weight),
        oms_lerp_fast(nz, slope.z, weight)
    };
    const f32 shape_len = intrin_sqrt_f32(shape.x * shape.x + shape.y * shape.y + shape.z * shape.z);
    shape.x /= shape_len;
    shape.y /= shape_len;
    shape.z /= shape_len;

    return voxel_world_normal_encode(shape);
}

struct VoxelWorldChunk {
    // Chunk coordinate
    v3_int32 coord;

    // Range per LOD in VoxelWorldMesh.instances (in faces, not bytes)
    uint32 instance_offset[VOXEL_WORLD_LOD_COUNT];
    uint32 instance_count[VOXEL_WORLD_LOD_COUNT];

    // Faces per LOD and direction (index = VoxelFaceDirection), stored in VOXEL_FACE_ORDER
    uint16 face_count[VOXEL_WORLD_LOD_COUNT][VOXEL_FACE_COUNT];
};

// Only chunks with at least one visible face exist in the octree
// The faces are stored in one contiguous array, grouped by LOD and in octree (morton) order inside of a LOD
// This allows the renderer to merge neighboring chunks with the same LOD into a single draw call
// Only faces that are exposed to air are stored (the terrain has no overhangs, so there are no -y faces)
// Faces next to each other with the same type are merged into rectangles (greedy meshing) inside of a chunk
// The positions of all LODs are in voxel units (LOD 0), a LOD n face position is the min. corner of its block
struct VoxelWorldMesh {
    ChunkOctree octree;

    // Memory of the leaf ranges of the octree (filled by chunk_octree_ranges_build() once the nodes are final,
    // then also referenced by octree.ranges/octree.leaves)
    ChunkOctreeRange* octree_ranges;
    int32* octree_leaves;

    int32 chunk_count;
    VoxelWorldChunk* chunks;

    uint32 instance_count;
    uint32* instances;

    // Scratch memory for octree queries, only used by the render thread
    int32* query;

    // Surface height (in voxels) at the world center
    int32 spawn_height;

    // Window the world was built for (the surface/liquid cells: voxel_world_shadow_width/depth())
    VoxelWindowSize window_size;

    // Surface heightmap of the whole map for the terrain shadows and the water depth
    // surface = highest terrain voxel + 1 (= y of the top face, the water is not included), max. of the covered columns
    // voxel_world_shadow_width() x voxel_world_shadow_depth() entries, 1 entry = (1 << VOXEL_WORLD_SHADOW_LOD) voxels
    uint16* surface;

    // Voxel coordinate of surface[0]
    int32 surface_min_x;
    int32 surface_min_z;

    // Highest surface of the map
    int32 surface_max;

    // Liquids of the whole map, same cells as surface: pairs (liquid surface y, VoxelLiquidKind), 0 = none
    // The highest liquid of a cell
    uint16* liquid;

    // At least one cell of liquid is a fluid (voxel_liquid_is_fluid) or ice
    bool has_fluid;
    bool has_ice;

    // Map window the world was built for (absolute chunk = local chunk + window), the renderer doesn't draw
    // a world of another window
    int32 window_x;
    int32 window_z;

    // Incremental surface/liquid uploads of the renderers, filled by voxel_world_surface_diff
    // serial: build number of the world (VoxelWorldStaticCache::serial, 0 = unknown -> always uploaded completely)
    // surface_base_serial: world the surface was compared with (0 = none)
    // surface_dirty: cells that differ from that world, x0, z0, x1, z1 (exclusive, empty = x0 >= x1)
    uint32 serial;
    uint32 surface_base_serial;
    int32 surface_dirty[4];
};

/**
 * Packs a greedy mesh face into three uint32 values
 *
 * Layout:
 *      [0] = x (13 bit, signed) | z (13 bit, signed) << 13 | y >> 11 (6 bit) << 26
 *      [1] = y & 0x7FF (11 bit) | type (8 bit) << 11 | face (3 bit) << 19 | (width - 1) (5 bit) << 22 | (height - 1) (5 bit) << 27
 *      [2] = shape normal (16 bit, encoded by voxel_world_normal_encode()) | block size (3 bit) << 16, 13 bit unused
 *            block size: 0 = the blocks of the LOD, otherwise log2(voxels per block) + 1 (smaller than the blocks of the LOD)
 * x/z are local to the map window (+-4096 voxels), y is 17 bit (0 .. 131071)
 * width/height are in blocks
 *
 * @param uint32*   out     Packed face (VOXEL_INSTANCE_UINT32)
 * @param int32     x       Face x position (voxels)
 * @param int32     y       Face y position (voxels)
 * @param int32     z       Face z position (voxels)
 * @param uint16    type    Voxel type
 * @param int32     face    Face direction (VoxelFaceDirection)
 * @param int32     width   Face width in blocks
 * @param int32     height  Face height in blocks
 * @param uint32    normal  Shape normal from voxel_world_normal_encode()
 * @param uint32    block   Block size, 0 = the blocks of the LOD
 *
 * @return void
 */
FORCE_INLINE
void voxel_world_face_pack(
    uint32* const out,
    int32 x, int32 y, int32 z,
    uint16 type, int32 face,
    int32 width, int32 height,
    uint32 normal,
    uint32 block = 0
) NO_EXCEPT
{
    out[0] = ((uint32) x & 0x1FFF)
        | (((uint32) z & 0x1FFF) << 13)
        | ((((uint32) y >> 11) & 0x3F) << 26);
    out[1] = ((uint32) y & 0x7FF)
        | (((uint32) type & 0xFF) << 11)
        | (((uint32) face & 0x7) << 19)
        | (((uint32) (width - 1) & 0x1F) << 22)
        | (((uint32) (height - 1) & 0x1F) << 27);
    out[2] = (normal & 0xFFFF) | (block << 16);
}

/**
 * Returns the position of a packed face
 *
 * @param const uint32* instance Packed face
 *
 * @return v3_int32 Position in voxels
 */
FORCE_INLINE
v3_int32 voxel_world_instance_position(const uint32* const instance) NO_EXCEPT
{
    return {
        ((int32) (instance[0] << 19)) >> 19,
        (int32) ((instance[1] & 0x7FF) | ((instance[0] >> 26) << 11)),
        ((int32) (instance[0] << 6)) >> 19
    };
}

/**
 * Returns the face direction of a packed face
 *
 * @param const uint32* instance Packed face
 *
 * @return int32 VoxelFaceDirection
 */
FORCE_INLINE
int32 voxel_world_instance_face(const uint32* const instance) NO_EXCEPT
{
    return (int32) ((instance[1] >> 19) & 0x7);
}

/**
 * Returns the LOD of a chunk based on its distance to the camera chunk
 *
 * The distance is the horizontal chebyshev distance.
 *
 * @param v3_int32  chunk           Chunk coordinate
 * @param v3_int32  camera_chunk    Camera chunk coordinate
 * @param const byte* distance      Max. chunk distance per LOD (VoxelWorldNearBuffer::lod_distance)
 *
 * @return int32 LOD 0..VOXEL_WORLD_LOD_COUNT-1
 */
FORCE_INLINE
int32 voxel_world_lod_get(v3_int32 chunk, v3_int32 camera_chunk, const byte* const distance) NO_EXCEPT
{
    const int32 dx = chunk.x - camera_chunk.x;
    const int32 dz = chunk.z - camera_chunk.z;
    const int32 d = oms_max(dx < 0 ? -dx : dx, dz < 0 ? -dz : dz);

    for (int32 lod = 0; lod < VOXEL_WORLD_LOD_COUNT - 1; ++lod) {
        if (d <= distance[lod]) {
            return lod;
        }
    }

    return VOXEL_WORLD_LOD_COUNT - 1;
}

/**
 * Valid LOD distances of the setting gpu_terrain_lod_distance
 *
 * LOD 0 = the editable area (fixed), LOD 1 max. VOXEL_WORLD_NEAR_RADIUS, the distances can't decrease,
 * max. VOXEL_WORLD_LOD_DISTANCE_MAX. A missing setting (last value 0) = the default distances.
 *
 * @param const byte*   in  Distances of the setting (VOXEL_WORLD_LOD_COUNT - 1)
 * @param byte*         out Valid distances (VOXEL_WORLD_LOD_COUNT - 1)
 *
 * @return void
 */
inline
void voxel_world_lod_distance_validate(const byte* const __restrict in, byte* const __restrict out) NO_EXCEPT
{
    if (!in[VOXEL_WORLD_LOD_COUNT - 2]) {
        memcpy(out, VOXEL_WORLD_LOD_DISTANCE, sizeof(VOXEL_WORLD_LOD_DISTANCE));

        return;
    }

    out[0] = VOXEL_WORLD_LOD_DISTANCE[0];
    out[1] = (byte) oms_clamp((int32) in[1], (int32) out[0], (int32) VOXEL_WORLD_NEAR_RADIUS);

    for (int32 lod = 2; lod < VOXEL_WORLD_LOD_COUNT - 1; ++lod) {
        out[lod] = (byte) oms_clamp((int32) in[lod], (int32) out[lod - 1], (int32) VOXEL_WORLD_LOD_DISTANCE_MAX);
    }
}

/**
 * Size of the map window for the LOD distances (render distance)
 *
 * The last LOD ring must stay inside of the window until the window moves (camera 1/8 window from the center):
 * window / 2 - window / 8 >= last distance -> window >= 8/3 last distance, rounded up to whole pairs of regions
 * (the window stays centered on a region border). e.g. 24 -> 64, 36 -> 96, 48 -> 128 chunks
 *
 * @param const byte* lod_distance LOD distances validated by voxel_world_lod_distance_validate()
 *
 * @return int32 Chunks per axis (VOXEL_WORLD_CHUNKS_MIN..VOXEL_WORLD_CHUNKS_MAX)
 */
inline
int32 voxel_world_window_chunks(const byte* const lod_distance) NO_EXCEPT
{
    const int32 reach = lod_distance[VOXEL_WORLD_LOD_COUNT - 2];
    const int32 chunks = ALIGN_UP((reach * 8 + 2) / 3, 2 * VOXEL_REGION_SIZE);

    return oms_clamp(chunks, (int32) VOXEL_WORLD_CHUNKS_MIN, (int32) VOXEL_WORLD_CHUNKS_MAX);
}

/**
 * Converts a world space position to a chunk coordinate
 *
 * @param f32 v World space position
 *
 * @return int32
 */
FORCE_INLINE
int32 voxel_world_chunk_coord(f32 v) NO_EXCEPT
{
    return floor_to_int32(v / (CHUNK_SIZE * VOXEL_WORLD_SIZE));
}

/**
 * Returns an upper bound for the octree nodes of a chunk count
 *
 * @param int32 chunk_count Number of chunks
 * @param int32 depth       Octree depth
 *
 * @return int32
 */
inline
int32 voxel_world_node_capacity(int32 chunk_count, int32 depth) NO_EXCEPT
{
    int32 capacity = 0;
    int32 level_nodes = 1;

    for (int32 level = 0; level <= depth; ++level) {
        capacity += oms_min(level_nodes, chunk_count);
        level_nodes = level_nodes >= chunk_count ? chunk_count : level_nodes * 8;
    }

    return capacity;
}

/**
 * Returns the memory required for an VoxelWorldMesh
 *
 * @param const VoxelWindowSize*    size            Map window
 * @param int32                     chunk_count     Number of chunks
 * @param uint32                    instance_count  Number of faces
 * @param int32                     node_capacity   Octree node capacity
 *
 * @return size_t
 */
inline
size_t voxel_world_memory_size(
    const VoxelWindowSize* const size, int32 chunk_count, uint32 instance_count, int32 node_capacity
) NO_EXCEPT
{
    const size_t cells = (size_t) voxel_world_shadow_width(size) * voxel_world_shadow_depth(size);

    return ALIGN_UP(sizeof(VoxelWorldMesh), 64)
        + ALIGN_UP(chunk_octree_memory_size(node_capacity), 64)
        + ALIGN_UP(sizeof(ChunkOctreeRange) * node_capacity, 64)
        + ALIGN_UP(sizeof(int32) * chunk_count, 64)
        + ALIGN_UP(sizeof(VoxelWorldChunk) * chunk_count, 64)
        + ALIGN_UP(sizeof(int32) * chunk_count, 64)
        + ALIGN_UP(sizeof(uint16) * cells, 64)
        + ALIGN_UP(2 * sizeof(uint16) * cells, 64)
        + (size_t) instance_count * VOXEL_INSTANCE_SIZE;
}

/**
 * Initializes a world inside of a caller provided memory block
 *
 * The memory needs to be aligned to 64 bytes and of size voxel_world_memory_size().
 *
 * @param byte*     memory          Memory block
 * @param const VoxelWindowSize* size Map window
 * @param int32     chunk_count     Number of chunks
 * @param uint32    instance_count  Number of faces
 * @param v3_int32  origin          World origin in chunks
 * @param int32     depth           Octree depth
 * @param int32     node_capacity   Octree node capacity
 *
 * @return VoxelWorldMesh*
 */
inline
VoxelWorldMesh* voxel_world_init(
    byte* memory,
    const VoxelWindowSize* const size,
    int32 chunk_count,
    uint32 instance_count,
    v3_int32 origin,
    int32 depth,
    int32 node_capacity
) NO_EXCEPT
{
    VoxelWorldMesh* const world = (VoxelWorldMesh *) memory;
    memory += ALIGN_UP(sizeof(VoxelWorldMesh), 64);

    world->window_size = *size;
    const size_t cells = (size_t) voxel_world_shadow_width(size) * voxel_world_shadow_depth(size);

    chunk_octree_init(&world->octree, (ChunkOctreeNode *) memory, node_capacity, origin, depth);
    memory += ALIGN_UP(chunk_octree_memory_size(node_capacity), 64);

    world->octree_ranges = (ChunkOctreeRange *) memory;
    memory += ALIGN_UP(sizeof(ChunkOctreeRange) * node_capacity, 64);

    world->octree_leaves = (int32 *) memory;
    memory += ALIGN_UP(sizeof(int32) * chunk_count, 64);

    world->chunk_count = 0;
    world->chunks = (VoxelWorldChunk *) memory;
    memory += ALIGN_UP(sizeof(VoxelWorldChunk) * chunk_count, 64);

    world->query = (int32 *) memory;
    memory += ALIGN_UP(sizeof(int32) * chunk_count, 64);

    world->surface = (uint16 *) memory;
    world->surface_min_x = origin.x * CHUNK_SIZE;
    world->surface_min_z = origin.z * CHUNK_SIZE;
    world->surface_max = 0;
    memory += ALIGN_UP(sizeof(uint16) * cells, 64);

    world->liquid = (uint16 *) memory;
    memset(world->liquid, 0, 2 * sizeof(uint16) * cells);
    world->has_fluid = false;
    world->has_ice = false;
    memory += ALIGN_UP(2 * sizeof(uint16) * cells, 64);

    world->instance_count = instance_count;
    world->instances = (uint32 *) memory;

    world->spawn_height = 0;
    world->window_x = 0;
    world->window_z = 0;

    world->serial = 0;
    world->surface_base_serial = 0;
    memset(world->surface_dirty, 0, sizeof(world->surface_dirty));

    return world;
}

/**
 * Bounding rectangle of the surface/liquid cells that differ between two worlds (same cell index = same cell
 * of the textures of the renderers, also if the map window moved)
 * Both worlds must have the same window size (a new size = new textures, everything is uploaded)
 *
 * @param const VoxelWorldMesh* world       World
 * @param const VoxelWorldMesh* previous    Compared world
 * @param int32*                rect        x0, z0, x1, z1 (exclusive), empty = x0 >= x1
 *
 * @return void
 */
static inline
void voxel_world_surface_diff(
    const VoxelWorldMesh* const __restrict world,
    const VoxelWorldMesh* const __restrict previous,
    int32* const __restrict rect
) NO_EXCEPT
{
    ASSERT_TRUE(world->window_size.chunks_x == previous->window_size.chunks_x);

    const int32 width = voxel_world_shadow_width(&world->window_size);
    const int32 depth = voxel_world_shadow_depth(&world->window_size);

    int32 x0 = width;
    int32 z0 = depth;
    int32 x1 = 0;
    int32 z1 = 0;

    for (int32 z = 0; z < depth; ++z) {
        const size_t row = (size_t) z * width;
        const uint16* const s0 = world->surface + row;
        const uint16* const s1 = previous->surface + row;
        const uint32* const l0 = (const uint32 *) (world->liquid + row * 2);
        const uint32* const l1 = (const uint32 *) (previous->liquid + row * 2);

        // Most rows are equal (one memcmp per row)
        if (memcmp(s0, s1, sizeof(uint16) * width) == 0
            && memcmp(l0, l1, sizeof(uint32) * width) == 0
        ) {
            continue;
        }

        int32 first = 0;
        while (s0[first] == s1[first] && l0[first] == l1[first]) {
            ++first;
        }

        int32 last = width - 1;
        while (s0[last] == s1[last] && l0[last] == l1[last]) {
            --last;
        }

        x0 = oms_min(x0, first);
        x1 = oms_max(x1, last + 1);
        z0 = oms_min(z0, z);
        z1 = z + 1;
    }

    rect[0] = x0;
    rect[1] = z0;
    rect[2] = x1;
    rect[3] = z1;
}

// Test data generation
////////////////////////////////////////

/**
 * Returns a hash for a 2D grid position
 *
 * @param int32     x       Grid x coordinate
 * @param int32     z       Grid z coordinate
 * @param uint32    seed    Hash seed
 *
 * @return uint32
 */
static inline
uint32 voxel_world_hash(int32 x, int32 z, uint32 seed) NO_EXCEPT
{
    uint32 h = (uint32) x * 374761393U + (uint32) z * 668265263U + seed * 2246822519U;
    h = (h ^ (h >> 13)) * 1274126177U;

    return h ^ (h >> 16);
}

/**
 * Returns smooth 2D value noise in [0, 1]
 *
 * @param f32       x       World x coordinate
 * @param f32       z       World z coordinate
 * @param uint32    seed    Noise seed
 *
 * @return f32
 */
static inline
f32 voxel_world_value_noise(f32 x, f32 z, uint32 seed) NO_EXCEPT
{
    const int32 x0 = floor_to_int32(x);
    const int32 z0 = floor_to_int32(z);

    const f32 tx = x - (f32) x0;
    const f32 tz = z - (f32) z0;
    const f32 sx = smoothstep(tx);
    const f32 sz = smoothstep(tz);

    const f32 v00 = (f32) (voxel_world_hash(x0, z0, seed) & 0xFFFF) / 65535.0f;
    const f32 v10 = (f32) (voxel_world_hash(x0 + 1, z0, seed) & 0xFFFF) / 65535.0f;
    const f32 v01 = (f32) (voxel_world_hash(x0, z0 + 1, seed) & 0xFFFF) / 65535.0f;
    const f32 v11 = (f32) (voxel_world_hash(x0 + 1, z0 + 1, seed) & 0xFFFF) / 65535.0f;

    const f32 a = v00 + (v10 - v00) * sx;
    const f32 b = v01 + (v11 - v01) * sx;

    return a + (b - a) * sz;
}

/**
 * Returns fractal value noise in [0, 1]
 *
 * @param f32       x       World x coordinate
 * @param f32       z       World z coordinate
 * @param int32     octaves Number of octaves
 * @param uint32    seed    Noise seed
 *
 * @return f32
 */
static inline
f32 voxel_world_fractal_noise(f32 x, f32 z, int32 octaves, uint32 seed) NO_EXCEPT
{
    f32 sum = 0.0f;
    f32 amplitude = 1.0f;
    f32 frequency = 1.0f;
    f32 norm = 0.0f;

    for (int32 i = 0; i < octaves; ++i) {
        sum += amplitude * voxel_world_value_noise(x * frequency, z * frequency, seed + i * 101);
        norm += amplitude;
        amplitude *= 0.5f;
        frequency *= 2.0f;
    }

    return sum / norm;
}

// The terrain noise is only evaluated on a grid with this spacing (in voxels) and bilinearly interpolated in between
// This makes the generation a lot faster (especially in debug builds)
// Must be a power of 2 <= CHUNK_SIZE
#define VOXEL_WORLD_HEIGHT_GRID 8

/**
 * Returns the terrain height of a grid sample
 *
 * gx/gz are grid coordinates (world voxel coordinate / VOXEL_WORLD_HEIGHT_GRID).
 * Mostly flat plains slightly above the water level with a few mountain ranges.
 *
 * @param int32 gx Grid x coordinate
 * @param int32 gz Grid z coordinate
 *
 * @return f32 Height in voxels
 */
static inline
f32 voxel_world_height_sample(int32 gx, int32 gz) NO_EXCEPT
{
    const f32 wx = (f32) (gx * VOXEL_WORLD_HEIGHT_GRID);
    const f32 wz = (f32) (gz * VOXEL_WORLD_HEIGHT_GRID);

    // Very low frequency mask that defines where mountains are (0 = plains)
    const f32 mountain_mask = voxel_world_fractal_noise(wx / 512.0f, wz / 512.0f, 3, VOXEL_WORLD_SEED + 13);
    const f32 mountain = smoothstep(0.52f, 0.72f, mountain_mask);

    // Gentle plains
    const f32 plains = voxel_world_fractal_noise(wx / 160.0f, wz / 160.0f, 3, VOXEL_WORLD_SEED);
    const f32 hills = voxel_world_fractal_noise(wx / 48.0f, wz / 48.0f, 2, VOXEL_WORLD_SEED + 7);

    // Mountain shape
    const f32 ridge = voxel_world_fractal_noise(wx / 80.0f, wz / 80.0f, 4, VOXEL_WORLD_SEED + 29);

    return (f32) VOXEL_WORLD_GENERATOR_Y + 43.0f
        + (plains - 0.5f) * 12.0f
        + (hills - 0.5f) * 3.0f
        + mountain * (8.0f + ridge * 60.0f);
}

/**
 * Interpolates the four heights of a grid cell
 *
 * lx/lz are the position inside of the grid cell.
 *
 * @param f32   h00         Height at the min. corner
 * @param f32   h10         Height at the x neighbor
 * @param f32   h01         Height at the z neighbor
 * @param f32   h11         Height at the diagonal neighbor
 * @param int32 lx          Position inside of the cell (x)
 * @param int32 lz          Position inside of the cell (z)
 * @param int32 max_height  Maximum height
 *
 * @return int32
 */
FORCE_INLINE
int32 voxel_world_height_interpolate(
    f32 h00, f32 h10, f32 h01, f32 h11,
    int32 lx, int32 lz,
    int32 max_height
) NO_EXCEPT
{
    const f32 tx = (f32) lx / (f32) VOXEL_WORLD_HEIGHT_GRID;
    const f32 tz = (f32) lz / (f32) VOXEL_WORLD_HEIGHT_GRID;

    const f32 a = h00 + (h10 - h00) * tx;
    const f32 b = h01 + (h11 - h01) * tx;
    const int32 h = (int32) (a + (b - a) * tz);

    return oms_clamp(h, VOXEL_WORLD_GENERATOR_Y + 1, max_height - 2);
}

/**
 * Returns the terrain height of a world voxel column
 *
 * wx/wz are world voxel coordinates. Prefer voxel_world_heightmap_generate() for
 * many columns, this evaluates 4 grid samples per call.
 *
 * @param int32 wx          World x coordinate (voxels)
 * @param int32 wz          World z coordinate (voxels)
 * @param int32 max_height  Maximum height
 *
 * @return int32
 */
static inline
int32 voxel_world_height(int32 wx, int32 wz, int32 max_height) NO_EXCEPT
{
    const int32 gx = floor_to_int32((f32) wx / (f32) VOXEL_WORLD_HEIGHT_GRID);
    const int32 gz = floor_to_int32((f32) wz / (f32) VOXEL_WORLD_HEIGHT_GRID);

    return voxel_world_height_interpolate(
        voxel_world_height_sample(gx, gz),
        voxel_world_height_sample(gx + 1, gz),
        voxel_world_height_sample(gx, gz + 1),
        voxel_world_height_sample(gx + 1, gz + 1),
        wx - gx * VOXEL_WORLD_HEIGHT_GRID,
        wz - gz * VOXEL_WORLD_HEIGHT_GRID,
        max_height
    );
}

// Terrain queries of the gameplay code (player collision, weather effects)
// Passed as a parameter, the caller creates them every tick from the loaded map
// (voxels in the editable area, the surface elsewhere). Without a map the functions are NULL -> generator heights.
// Function pointers so the player/weather code (also included by the render libraries) doesn't need the whole map.
//      column  = highest solid voxel of a column with y <= max_y (-1 = none)
//      solid   = is any voxel of a box solid (one call for e.g. the whole body of the player)
//      liquid  = liquid surface of a column (y of its top face, 0 = none) + its kind, only the liquid layer
//      liquid_at = liquid surface above a voxel (0 = the voxel isn't inside of a liquid) + its kind, incl. water voxels
//      type    = type of a voxel (VoxelType), air if it isn't known
typedef int32 (*VoxelWorldColumnFunc)(void* user, int32 vx, int32 vz, int32 max_y);
typedef bool (*VoxelWorldSolidFunc)(void* user, v3_int32 lo, v3_int32 hi);
typedef int32 (*VoxelWorldLiquidFunc)(void* user, int32 vx, int32 vz, int32* kind);
typedef int32 (*VoxelWorldLiquidAtFunc)(void* user, v3_int32 voxel, int32* kind);
typedef uint8 (*VoxelWorldTypeFunc)(void* user, v3_int32 voxel);

// Changes whenever the results of the queries above can change (equal stamp = equal results)
typedef uint64 (*VoxelWorldStampFunc)(void* user);

struct VoxelWorldQuery {
    VoxelWorldColumnFunc column;
    VoxelWorldSolidFunc solid;
    VoxelWorldLiquidFunc liquid;
    VoxelWorldLiquidAtFunc liquid_at;
    VoxelWorldTypeFunc type;
    VoxelWorldStampFunc stamp;
    void* user;

    // Map bounds in local world units (min x, min z, max x, max z), all 0 = no bounds
    f32 bounds[4];

    // Hitboxes of the objects + NPCs around the player, NULL = none
    // They aren't part of the stamp because the NPCs move all the time
    // The player moves the ones it pushes
    Hitbox* hitboxes;
    int32 hitbox_count;
};

/**
 * Returns the stamp of the terrain queries (cached query results are valid while it is unchanged)
 *
 * @param const VoxelWorldQuery* world Terrain queries
 *
 * @return uint64 Never 0 for a map, 0 = generator heights (never change)
 */
FORCE_INLINE
uint64 voxel_world_query_stamp(const VoxelWorldQuery* const world) NO_EXCEPT
{
    return world->stamp ? world->stamp(world->user) : 0;
}

/**
 * Returns the highest solid voxel of a column with y <= max_y
 *
 * @param const VoxelWorldQuery* world Terrain queries
 * @param int32                  vx    Voxel x
 * @param int32                  vz    Voxel z
 * @param int32                  max_y Max. y (default = the whole column)
 *
 * @return int32 -1 if there is no solid voxel
 */
static inline
int32 voxel_world_column_height(
    const VoxelWorldQuery* const world,
    int32 vx, int32 vz, int32 max_y = 0x7FFFFFFF
) NO_EXCEPT
{
    if (world->column) {
        return world->column(world->user, vx, vz, max_y);
    }

    // The generator terrain has no overhangs
    return voxel_world_height(vx, vz, VOXEL_WORLD_GENERATOR_MAX_HEIGHT);
}

/**
 * Checks if any voxel of a box is solid (generator: everything up to the height)
 *
 * @param const VoxelWorldQuery* world Terrain queries
 * @param v3_int32               lo    Min. voxel (inclusive)
 * @param v3_int32               hi    Max. voxel (inclusive)
 *
 * @return bool
 */
static inline
bool voxel_world_box_is_solid(const VoxelWorldQuery* const world, v3_int32 lo, v3_int32 hi) NO_EXCEPT
{
    if (world->solid) {
        return world->solid(world->user, lo, hi);
    }

    // No overhangs: a column is solid in the box if its height reaches the bottom of the box
    for (int32 vz = lo.z; vz <= hi.z; ++vz) {
        for (int32 vx = lo.x; vx <= hi.x; ++vx) {
            if (lo.y <= voxel_world_height(vx, vz, VOXEL_WORLD_GENERATOR_MAX_HEIGHT)) {
                return true;
            }
        }
    }

    return false;
}

/**
 * Returns the liquid surface of a column (generator: the sea up to the water level)
 *
 * @param const VoxelWorldQuery* world Terrain queries
 * @param int32                  vx    Voxel x
 * @param int32                  vz    Voxel z
 * @param int32*                 kind  VoxelLiquidKind (output)
 *
 * @return int32 y of the top face of the liquid, 0 = no liquid
 */
static inline
int32 voxel_world_liquid_level(const VoxelWorldQuery* const world, int32 vx, int32 vz, int32* const kind) NO_EXCEPT
{
    if (world->liquid) {
        return world->liquid(world->user, vx, vz, kind);
    }

    if (voxel_world_height(vx, vz, VOXEL_WORLD_GENERATOR_MAX_HEIGHT) < VOXEL_WORLD_WATER_LEVEL) {
        *kind = VOXEL_LIQUID_WATER;

        return VOXEL_WORLD_WATER_LEVEL + 1;
    }

    *kind = VOXEL_LIQUID_NONE;

    return 0;
}

/**
 * Returns the surface of the liquid a voxel is part of (caves below a lake are dry)
 *
 * @param const VoxelWorldQuery* world Terrain queries
 * @param v3_int32               voxel Voxel
 * @param int32*                 kind  VoxelLiquidKind (output)
 *
 * @return int32 y of the top face of the liquid, 0 = the voxel isn't inside of a liquid
 */
static inline
int32 voxel_world_liquid_at(const VoxelWorldQuery* const world, v3_int32 voxel, int32* const kind) NO_EXCEPT
{
    if (world->liquid_at) {
        return world->liquid_at(world->user, voxel, kind);
    }

    const int32 level = voxel_world_liquid_level(world, voxel.x, voxel.z, kind);
    if (voxel.y >= level || voxel.y <= voxel_world_column_height(world, voxel.x, voxel.z)) {
        *kind = VOXEL_LIQUID_NONE;

        return 0;
    }

    return level;
}

/**
 * Checks if a voxel is ice: a voxel or the surface of a frozen liquid
 *
 * @param const VoxelWorldQuery* world Terrain queries
 * @param v3_int32               voxel Voxel
 *
 * @return bool
 */
static inline
bool voxel_world_voxel_is_ice(const VoxelWorldQuery* const world, v3_int32 voxel) NO_EXCEPT
{
    if (world->type && world->type(world->user, voxel) == VOXEL_ICE) {
        return true;
    }

    int32 kind;
    const int32 level = voxel_world_liquid_level(world, voxel.x, voxel.z, &kind);

    return kind == VOXEL_LIQUID_ICE && level - 1 == voxel.y;
}

struct VoxelWorldHeightmap {
    // Voxel coordinate of heights[0]
    int32 min_x;
    int32 min_z;

    // Size in blocks
    int32 width;
    int32 depth;

    // Voxels per block and axis (1 << lod)
    int32 scale;

    // In voxels
    int32 max_height;

    // Terrain height (in voxels) per block, for LOD > 0 this is the max. height of the covered columns
    // The height below tree crowns, bridges, ... if the crowns are drawn separately (VoxelWorldCanopy)
    int16* heights;

    // Optional type of the highest voxel per block (for LOD > 0 the type of the highest covered column)
    // NULL = the type is derived from the height (generator rule)
    uint8* types;

    // LOD 0 heightmap (points to itself for LOD 0)
    // If NULL the LOD 0 heights are calculated with voxel_world_height() when needed
    const VoxelWorldHeightmap* fine;

    // Optional cache of the LOD 0 column tops next to the chunk borders (only used if fine is NULL)
    // These are the only LOD 0 columns needed by the face generation
    // border_x: 2 lines per chunk column (x % CHUNK_SIZE == 0 and x % CHUNK_SIZE == CHUNK_SIZE - 1), each line has depth * scale entries
    // border_z: 2 lines per chunk row (z % CHUNK_SIZE == 0 and z % CHUNK_SIZE == CHUNK_SIZE - 1), each line has width * scale entries
    const int16* border_x;
    const int16* border_z;
};

/**
 * Returns the border line index of a LOD 0 coordinate
 *
 * @param int32 f LOD 0 coordinate
 *
 * @return int32 Line index or -1 if the coordinate is not next to a chunk border
 */
FORCE_INLINE
int32 voxel_world_border_line(int32 f) NO_EXCEPT
{
    const int32 local = f % CHUNK_SIZE;

    if (local == 0) {
        return (f / CHUNK_SIZE) * 2;
    } else if (local == CHUNK_SIZE - 1) {
        return (f / CHUNK_SIZE) * 2 + 1;
    }

    return -1;
}

/**
 * Generates the terrain heightmap
 *
 * The map origin and size need to be multiples of VOXEL_WORLD_HEIGHT_GRID.
 *
 * @param VoxelWorldHeightmap* map Heightmap to fill
 *
 * @return void
 */
inline
void voxel_world_heightmap_generate(VoxelWorldHeightmap* const map) NO_EXCEPT
{
    CONSTEXPR int32 GRID = VOXEL_WORLD_HEIGHT_GRID;
    CONSTEXPR int32 MAX_SAMPLES = VOXEL_WORLD_VOXELS_MAX / GRID + 2;

    ASSERT_TRUE(map->min_x % GRID == 0 && map->min_z % GRID == 0);
    ASSERT_TRUE(map->width % GRID == 0 && map->depth % GRID == 0);

    const int32 gx0 = map->min_x / GRID;
    const int32 gz0 = map->min_z / GRID;
    const int32 cells_x = map->width / GRID;
    const int32 cells_z = map->depth / GRID;
    ASSERT_TRUE(cells_x + 1 <= MAX_SAMPLES);

    // Two rows of grid samples
    f32 samples[2][MAX_SAMPLES];
    f32* row0 = samples[0];
    f32* row1 = samples[1];

    for (int32 i = 0; i <= cells_x; ++i) {
        row1[i] = voxel_world_height_sample(gx0 + i, gz0);
    }

    for (int32 cz = 0; cz < cells_z; ++cz) {
        f32* const temp = row0;
        row0 = row1;
        row1 = temp;

        for (int32 i = 0; i <= cells_x; ++i) {
            row1[i] = voxel_world_height_sample(gx0 + i, gz0 + cz + 1);
        }

        for (int32 lz = 0; lz < GRID; ++lz) {
            int16* const dst = &map->heights[(cz * GRID + lz) * map->width];

            for (int32 cx = 0; cx < cells_x; ++cx) {
                for (int32 lx = 0; lx < GRID; ++lx) {
                    dst[cx * GRID + lx] = (int16) voxel_world_height_interpolate(
                        row0[cx], row0[cx + 1], row1[cx], row1[cx + 1],
                        lx, lz,
                        map->max_height
                    );
                }
            }
        }
    }
}

// Order of the columns of a block (bits 8 - 11 of the packed column, the first column has the largest value),
// index = [columns per block side >> 2][row][column % 4]
static const int32 VOXEL_WORLD_DOWNSAMPLE_ORDER[2][4][4] = {
    {
        { 3 << 8, 2 << 8, 3 << 8, 2 << 8 },
        { 1 << 8, 0, 1 << 8, 0 },
        { 0, 0, 0, 0 },
        { 0, 0, 0, 0 },
    },
    {
        { 15 << 8, 14 << 8, 13 << 8, 12 << 8 },
        { 11 << 8, 10 << 8, 9 << 8, 8 << 8 },
        { 7 << 8, 6 << 8, 5 << 8, 4 << 8 },
        { 3 << 8, 2 << 8, 1 << 8, 0 },
    },
};

/**
 * Highest column of every block of one block row (SIMD part of voxel_world_heightmap_downsample())
 *
 * Every column is packed into one int32: height (sorted first) | order within the block | type
 * -> the maximum is the highest column, the first one of columns with the same height, incl. its type.
 *
 * @param int16*        dst_heights Block heights
 * @param uint8*        dst_types   Block types
 * @param const int16*  heights     Heights of the first column row
 * @param const uint8*  types       Types of the first column row
 * @param int32         stride      Row stride of heights/types
 * @param int32         count       Number of blocks
 * @param int32         s           Columns per block side (2 or 4)
 * @param int32         steps       Runtime SIMD step size, >= 16 = AVX512, >= 8 = AVX2, >= 4 = SSE/NEON path
 *
 * @return int32 Number of finished blocks, the remaining ones have to be done by the caller
 */
inline
int32 voxel_world_downsample_row(
    MAYBE_UNUSED int16* const __restrict dst_heights,
    MAYBE_UNUSED uint8* const __restrict dst_types,
    MAYBE_UNUSED const int16* const __restrict heights,
    MAYBE_UNUSED const uint8* const __restrict types,
    MAYBE_UNUSED int32 stride, MAYBE_UNUSED int32 count, MAYBE_UNUSED int32 s,
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    int32 bx = 0;

    #if defined(__ARM_NEON)
        if (steps >= 4) {
            for (; bx + 4 <= count; bx += 4) {
                int32x4_t keys[4];
                for (int32 k = 0; k < s; ++k) {
                    int32x4_t best = vdupq_n_s32(INT32_MIN);
                    for (int32 z = 0; z < s; ++z) {
                        const size_t src = (size_t) z * stride + bx * s + k * 4;
                        int32 type4;
                        memcpy(&type4, types + src, sizeof(type4));

                        const int32x4_t h = vmaxq_s32(vmovl_s16(vld1_s16(heights + src)), vdupq_n_s32(-1));
                        const int32x4_t t = vreinterpretq_s32_u32(
                            vmovl_u16(vget_low_u16(vmovl_u8(vreinterpret_u8_s32(vdup_n_s32(type4)))))
                        );
                        const int32x4_t key = vorrq_s32(
                            vorrq_s32(vshlq_n_s32(h, 16), t),
                            vld1q_s32(VOXEL_WORLD_DOWNSAMPLE_ORDER[s >> 2][z])
                        );
                        best = vmaxq_s32(best, key);
                    }
                    keys[k] = best;
                }

                int32x4_t r = vpmaxq_s32(keys[0], keys[1]);
                if (s == 4) {
                    r = vpmaxq_s32(r, vpmaxq_s32(keys[2], keys[3]));
                }

                vst1_s16(dst_heights + bx, vmovn_s32(vshrq_n_s32(r, 16)));

                const uint16x4_t t16 = vmovn_u32(vandq_u32(vreinterpretq_u32_s32(r), vdupq_n_u32(0xFF)));
                const int32 type4 = vget_lane_s32(vreinterpret_s32_u8(vmovn_u16(vcombine_u16(t16, t16))), 0);
                memcpy(dst_types + bx, &type4, sizeof(type4));
            }
        }
    #endif

    #if defined(__AVX512F__)
        if (steps >= 16) {
            const __m512i even = _mm512_setr_epi32(0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30);
            const __m512i odd = _mm512_setr_epi32(1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21, 23, 25, 27, 29, 31);

            for (; bx + 16 <= count; bx += 16) {
                __m512i keys[4];
                for (int32 k = 0; k < s; ++k) {
                    __m512i best = _mm512_set1_epi32(INT32_MIN);
                    for (int32 z = 0; z < s; ++z) {
                        const size_t src = (size_t) z * stride + bx * s + k * 16;
                        const __m512i h = _mm512_max_epi32(
                            _mm512_cvtepi16_epi32(_mm256_loadu_si256((const __m256i *) (heights + src))),
                            _mm512_set1_epi32(-1)
                        );
                        const __m512i t = _mm512_cvtepu8_epi32(_mm_loadu_si128((const __m128i *) (types + src)));
                        const __m512i order = _mm512_broadcast_i32x4(
                            _mm_loadu_si128((const __m128i *) VOXEL_WORLD_DOWNSAMPLE_ORDER[s >> 2][z])
                        );
                        best = _mm512_max_epi32(
                            best,
                            _mm512_or_si512(_mm512_or_si512(_mm512_slli_epi32(h, 16), t), order)
                        );
                    }
                    keys[k] = best;
                }

                // Maximum of neighboring columns
                for (int32 n = s; n > 1; n >>= 1) {
                    for (int32 k = 0; k < n; k += 2) {
                        keys[k >> 1] = _mm512_max_epi32(
                            _mm512_permutex2var_epi32(keys[k], even, keys[k + 1]),
                            _mm512_permutex2var_epi32(keys[k], odd, keys[k + 1])
                        );
                    }
                }

                _mm256_storeu_si256(
                    (__m256i *) (dst_heights + bx),
                    _mm512_cvtepi32_epi16(_mm512_srai_epi32(keys[0], 16))
                );
                _mm_storeu_si128((__m128i *) (dst_types + bx), _mm512_cvtepi32_epi8(keys[0]));
            }
        }
    #endif

    #if defined(__AVX2__)
        if (steps >= 8) {
            for (; bx + 8 <= count; bx += 8) {
                __m256i keys[4];
                for (int32 k = 0; k < s; ++k) {
                    __m256i best = _mm256_set1_epi32(INT32_MIN);
                    for (int32 z = 0; z < s; ++z) {
                        const size_t src = (size_t) z * stride + bx * s + k * 8;
                        const __m256i h = _mm256_cvtepi16_epi32(
                            _mm_max_epi16(_mm_loadu_si128((const __m128i *) (heights + src)), _mm_set1_epi16(-1))
                        );
                        const __m256i t = _mm256_cvtepu8_epi32(_mm_loadl_epi64((const __m128i *) (types + src)));
                        const __m256i order = _mm256_broadcastsi128_si256(
                            _mm_loadu_si128((const __m128i *) VOXEL_WORLD_DOWNSAMPLE_ORDER[s >> 2][z])
                        );
                        best = _mm256_max_epi32(
                            best,
                            _mm256_or_si256(_mm256_or_si256(_mm256_slli_epi32(h, 16), t), order)
                        );
                    }
                    keys[k] = best;
                }

                // Maximum of neighboring columns
                for (int32 n = s; n > 1; n >>= 1) {
                    for (int32 k = 0; k < n; k += 2) {
                        const __m256 a = _mm256_castsi256_ps(keys[k]);
                        const __m256 b = _mm256_castsi256_ps(keys[k + 1]);
                        keys[k >> 1] = _mm256_permute4x64_epi64(
                            _mm256_max_epi32(
                                _mm256_castps_si256(_mm256_shuffle_ps(a, b, 0x88)),
                                _mm256_castps_si256(_mm256_shuffle_ps(a, b, 0xDD))
                            ),
                            0xD8
                        );
                    }
                }

                const __m256i h = _mm256_srai_epi32(keys[0], 16);
                const __m256i t = _mm256_and_si256(keys[0], _mm256_set1_epi32(0xFF));
                const __m128i t16 = _mm_packus_epi32(_mm256_castsi256_si128(t), _mm256_extracti128_si256(t, 1));

                _mm_storeu_si128(
                    (__m128i *) (dst_heights + bx),
                    _mm_packs_epi32(_mm256_castsi256_si128(h), _mm256_extracti128_si256(h, 1))
                );
                _mm_storel_epi64((__m128i *) (dst_types + bx), _mm_packus_epi16(t16, t16));
            }
        }
    #endif

    #if defined(__SSE4_2__)
        if (steps >= 4) {
            for (; bx + 4 <= count; bx += 4) {
                __m128i keys[4];
                for (int32 k = 0; k < s; ++k) {
                    __m128i best = _mm_set1_epi32(INT32_MIN);
                    for (int32 z = 0; z < s; ++z) {
                        const size_t src = (size_t) z * stride + bx * s + k * 4;
                        int32 type4;
                        memcpy(&type4, types + src, sizeof(type4));

                        const __m128i h = _mm_cvtepi16_epi32(
                            _mm_max_epi16(_mm_loadl_epi64((const __m128i *) (heights + src)), _mm_set1_epi16(-1))
                        );
                        const __m128i t = _mm_cvtepu8_epi32(_mm_cvtsi32_si128(type4));
                        const __m128i order = _mm_loadu_si128((const __m128i *) VOXEL_WORLD_DOWNSAMPLE_ORDER[s >> 2][z]);
                        best = _mm_max_epi32(best, _mm_or_si128(_mm_or_si128(_mm_slli_epi32(h, 16), t), order));
                    }
                    keys[k] = best;
                }

                // Maximum of neighboring columns
                for (int32 n = s; n > 1; n >>= 1) {
                    for (int32 k = 0; k < n; k += 2) {
                        const __m128 a = _mm_castsi128_ps(keys[k]);
                        const __m128 b = _mm_castsi128_ps(keys[k + 1]);
                        keys[k >> 1] = _mm_max_epi32(
                            _mm_castps_si128(_mm_shuffle_ps(a, b, 0x88)),
                            _mm_castps_si128(_mm_shuffle_ps(a, b, 0xDD))
                        );
                    }
                }

                const __m128i h = _mm_srai_epi32(keys[0], 16);
                const __m128i t16 = _mm_packus_epi32(_mm_and_si128(keys[0], _mm_set1_epi32(0xFF)), _mm_setzero_si128());
                const int32 type4 = _mm_cvtsi128_si32(_mm_packus_epi16(t16, t16));

                _mm_storel_epi64((__m128i *) (dst_heights + bx), _mm_packs_epi32(h, h));
                memcpy(dst_types + bx, &type4, sizeof(type4));
            }
        }
    #endif

    return bx;
}

/**
 * Downsamples a heightmap by its scale ratio
 *
 * dst needs scale and heights to be set, dst->scale must be a multiple of src->scale.
 *
 * @param VoxelWorldHeightmap*          dst     Destination heightmap
 * @param const VoxelWorldHeightmap*    src     Source heightmap
 * @param int32                         steps   Runtime SIMD step size, >= 16 = AVX512, >= 8 = AVX2, >= 4 = SSE/NEON path
 *
 * @return void
 */
inline
void voxel_world_heightmap_downsample(
    VoxelWorldHeightmap* const __restrict dst,
    const VoxelWorldHeightmap* const __restrict src,
    int32 steps
) NO_EXCEPT
{
    const int32 s = dst->scale / src->scale;

    dst->min_x = src->min_x;
    dst->min_z = src->min_z;
    dst->width = src->width / s;
    dst->depth = src->depth / s;
    dst->max_height = src->max_height;

    const bool types = dst->types && src->types;

    for (int32 bz = 0; bz < dst->depth; ++bz) {
        int32 bx = 0;
        if (types && (s == 2 || s == 4)) {
            bx = voxel_world_downsample_row(
                dst->heights + (size_t) bz * dst->width,
                dst->types + (size_t) bz * dst->width,
                src->heights + (size_t) (bz * s) * src->width,
                src->types + (size_t) (bz * s) * src->width,
                src->width, dst->width, s,
                steps
            );
        }

        for (; bx < dst->width; ++bx) {
            int16 h = -1;
            int32 h_index = (bz * s) * src->width + bx * s;

            for (int32 z = bz * s; z < (bz + 1) * s; ++z) {
                for (int32 x = bx * s; x < (bx + 1) * s; ++x) {
                    const int16 v = src->heights[z * src->width + x];
                    if (v > h) {
                        h = v;
                        h_index = z * src->width + x;
                    }
                }
            }

            dst->heights[bz * dst->width + bx] = h;
            if (types) {
                dst->types[bz * dst->width + bx] = src->types[h_index];
            }
        }
    }
}

/**
 * Returns the highest solid voxel of a block column
 *
 * The water is not part of the voxel faces, it is rendered by its own pass
 *, so the sea bed is visible through the water.
 *
 * @param const VoxelWorldHeightmap*    map Heightmap
 * @param int32                         x   Block x coordinate
 * @param int32                         z   Block z coordinate
 *
 * @return int32 Height in voxels or -1 outside of the map
 */
FORCE_INLINE
int32 voxel_world_column_top(const VoxelWorldHeightmap* const map, int32 x, int32 z) NO_EXCEPT
{
    if (x < 0 || x >= map->width || z < 0 || z >= map->depth) {
        return -1;
    }

    return (int32) map->heights[z * map->width + x];
}

/**
 * Converts terrain heights to surface heights
 *
 * @param uint16*       dst     Surface heights (highest solid voxel + 1)
 * @param const int16*  heights Terrain heights
 * @param int32         count   Number of columns
 * @param int32         steps   Runtime SIMD step size, >= 16 = AVX512, >= 8 = AVX2, >= 4 = SSE/NEON path
 *
 * @return int32 Highest surface
 */
static inline
int32 voxel_world_surface_copy(
    uint16* const __restrict dst,
    const int16* const __restrict heights,
    int32 count,
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    int32 max_surface = 0;
    int32 i = 0;

    // The maximum of the heights is used (surface = height + 1 doesn't fit into an int16 for the highest height)
    #if defined(__ARM_NEON)
        if (steps >= 4) {
            int16x8_t max_height = vdupq_n_s16(-1);
            for (; i + 8 <= count; i += 8) {
                const int16x8_t h = vld1q_s16(heights + i);
                max_height = vmaxq_s16(max_height, h);
                vst1q_u16(dst + i, vreinterpretq_u16_s16(vaddq_s16(h, vdupq_n_s16(1))));
            }

            max_surface = (int32) vmaxvq_s16(max_height) + 1;
        }
    #endif

    #if defined(__AVX512F__)
        if (steps >= 16) {
            __m512i max_height = _mm512_set1_epi16(-1);
            for (; i + 32 <= count; i += 32) {
                const __m512i h = _mm512_loadu_si512((const void *) (heights + i));
                max_height = _mm512_max_epi16(max_height, h);
                _mm512_storeu_si512((void *) (dst + i), _mm512_add_epi16(h, _mm512_set1_epi16(1)));
            }

            alignas(64) int16 lanes[32];
            _mm512_store_si512((void *) lanes, max_height);
            for (int32 l = 0; l < 32; ++l) {
                max_surface = oms_max(max_surface, (int32) lanes[l] + 1);
            }
        }
    #endif

    #if defined(__AVX2__)
        if (steps >= 8) {
            __m256i max_height = _mm256_set1_epi16(-1);
            for (; i + 16 <= count; i += 16) {
                const __m256i h = _mm256_loadu_si256((const __m256i *) (heights + i));
                max_height = _mm256_max_epi16(max_height, h);
                _mm256_storeu_si256((__m256i *) (dst + i), _mm256_add_epi16(h, _mm256_set1_epi16(1)));
            }

            alignas(32) int16 lanes[16];
            _mm256_store_si256((__m256i *) lanes, max_height);
            for (int32 l = 0; l < 16; ++l) {
                max_surface = oms_max(max_surface, (int32) lanes[l] + 1);
            }
        }
    #endif

    #if defined(__SSE4_2__)
        if (steps >= 4) {
            __m128i max_height = _mm_set1_epi16(-1);
            for (; i + 8 <= count; i += 8) {
                const __m128i h = _mm_loadu_si128((const __m128i *) (heights + i));
                max_height = _mm_max_epi16(max_height, h);
                _mm_storeu_si128((__m128i *) (dst + i), _mm_add_epi16(h, _mm_set1_epi16(1)));
            }

            alignas(16) int16 lanes[8];
            _mm_store_si128((__m128i *) lanes, max_height);
            for (int32 l = 0; l < 8; ++l) {
                max_surface = oms_max(max_surface, (int32) lanes[l] + 1);
            }
        }
    #endif

    for (; i < count; ++i) {
        const int32 surface = (int32) heights[i] + 1;
        dst[i] = (uint16) surface;
        max_surface = oms_max(max_surface, surface);
    }

    return max_surface;
}

/**
 * Returns the highest solid voxel of a LOD 0 column
 *
 * fx/fz are relative to the map origin.
 *
 * @param const VoxelWorldHeightmap*    map Heightmap
 * @param int32                         fx  LOD 0 x coordinate
 * @param int32                         fz  LOD 0 z coordinate
 *
 * @return int32 Height in voxels or -1 outside of the map
 */
static inline
int32 voxel_world_fine_top(const VoxelWorldHeightmap* const map, int32 fx, int32 fz) NO_EXCEPT
{
    if (map->fine) {
        return voxel_world_column_top(map->fine, fx, fz);
    }

    const int32 fine_width = map->width * map->scale;
    const int32 fine_depth = map->depth * map->scale;

    if (fx < 0 || fx >= fine_width || fz < 0 || fz >= fine_depth) {
        return -1;
    }

    if (map->border_x) {
        const int32 line = voxel_world_border_line(fx);
        if (line >= 0) {
            return map->border_x[line * fine_depth + fz];
        }
    }

    if (map->border_z) {
        const int32 line = voxel_world_border_line(fz);
        if (line >= 0) {
            return map->border_z[line * fine_width + fx];
        }
    }

    return voxel_world_height(map->min_x + fx, map->min_z + fz, map->max_height);
}

/**
 * Returns the lowest voxel of a column that is exposed towards a neighbor
 *
 * @param const VoxelWorldHeightmap*    map Heightmap
 * @param int32                         bx  Block x coordinate
 * @param int32                         bz  Block z coordinate
 * @param int32                         dx  Neighbor direction (x)
 * @param int32                         dz  Neighbor direction (z)
 *
 * @return int32 Lowest exposed voxel
 */
static inline
int32 voxel_world_neighbor_visible_min(
    const VoxelWorldHeightmap* const map,
    int32 bx, int32 bz,
    int32 dx, int32 dz
) NO_EXCEPT
{
    const int32 s = map->scale;
    const int32 per_chunk = CHUNK_SIZE / s;

    const bool chunk_border = (dx < 0 && bx % per_chunk == 0)
        || (dx > 0 && bx % per_chunk == per_chunk - 1)
        || (dz < 0 && bz % per_chunk == 0)
        || (dz > 0 && bz % per_chunk == per_chunk - 1);

    if (s == 1 || !chunk_border) {
        // Same LOD -> the same quantization as the column
        const int32 top = voxel_world_height_quantize(
            voxel_world_column_top(map, bx + dx, bz + dz),
            voxel_world_height_step(s)
        );

        return top < 0 ? 0 : top + 1;
    }

    // The neighboring chunk may be rendered with a finer LOD (lower terrain) or a coarser LOD (lower because of the
    // height quantization). We use the lowest LOD 0 column along the border, quantized with the coarsest step:
    // every LOD shows the neighbor at least that high (nested steps),
    // otherwise there would be holes between the LODs. The part of the wall below the neighbor is hidden.
    int32 strip_min = map->max_height;
    for (int32 i = 0; i < s; ++i) {
        const int32 fx = dx < 0
            ? bx * s - 1
            : (dx > 0
                ? bx * s + s
                : bx * s + i
            );
        const int32 fz = dz < 0
            ? bz * s - 1
            : (dz > 0
                ? bz * s + s
                : bz * s + i
            );

        strip_min = oms_min(strip_min, voxel_world_fine_top(map, fx, fz));
    }

    strip_min = voxel_world_height_quantize(strip_min, VOXEL_WORLD_HEIGHT_STEP_MAX);

    return strip_min < 0 ? 0 : strip_min + 1;
}

/**
 * Returns the voxel type for a height and a y coordinate
 *
 * @param int32 y       Voxel y coordinate (<= height)
 * @param int32 height  Terrain height
 *
 * @return uint16 VoxelType
 */
static inline
uint16 voxel_world_voxel_type(int32 y, int32 height) NO_EXCEPT
{
    const bool shore = height <= VOXEL_WORLD_WATER_LEVEL + 1;

    if (y == height) {
        if (shore) {
            return VOXEL_SAND;
        }

        return height >= VOXEL_WORLD_SNOW_LEVEL
            ? VOXEL_SNOW
            : VOXEL_GRASS;
    }

    if (y >= height - 3) {
        return shore ? VOXEL_SAND : VOXEL_DIRT;
    }

    return VOXEL_STONE;
}

// Per column data of a chunk that is required for the face generation
struct VoxelWorldColumn {
    // Highest solid voxel (terrain only, the water has its own pass), -1 = no terrain
    // Quantized to the vertical step of the LOD
    int16 top;

    // Lowest exposed voxel (y) towards +x, -x, +z, -z
    int16 face_min[4];

    // Type of the highest voxel, 0 = derived from the height (types)
    uint8 top_type;
    uint8 reserved;
};

/**
 * Returns the type of a face
 *
 * Side faces of the coarse LODs (scale > 1) use the material proportions of the LOD 0 terrain:
 *
 *      Why: A LOD n block is (1 << n) columns wide but the vertical resolution stays 1 voxel. A slope that
 *      rises h voxels over the width of a block is a staircase of small steps at LOD 0 (every step has a
 *      green grass top + a short side), but at LOD n it becomes one flat top + ONE wall that is h voxels high.
 *      With the LOD 0 rule (top voxel grass, the next 3 dirt, the rest stone) that wall is mostly dirt + stone,
 *      so distant green slopes got brown/grey horizontal stripes that don't exist up close.
 *
 *      What: The depth below the top is divided by the block width (= the depth the wall represents in a LOD 0
 *      step of the same slope): a wall of a gentle slope (<= 1 voxel per column) is grass/snow/sand like the
 *      LOD 0 staircase, a steep slope still shows dirt + stone in the same area proportions as at LOD 0
 *      (grass rows = scale, dirt rows = 3 * scale, rest stone). LOD 0 is unchanged, the LODs only differ in
 *      resolution -> no color jump when a chunk switches its LOD.
 *      Bonus: more uniform walls merge into fewer faces (greedy meshing)
 *
 * @param const VoxelWorldColumn*   col     Column
 * @param int32                     by      Block y coordinate
 * @param int32                     face    Face direction (VoxelFaceDirection)
 * @param int32                     scale   Columns per block (1 << lod)
 *
 * @return uint16 Voxel type or VOXEL_AIR if the face is not exposed
 */
static inline
uint16 voxel_world_face_type(const VoxelWorldColumn* const col, int32 by, int32 face, int32 scale = 1) NO_EXCEPT
{
    if (by > col->top) {
        return VOXEL_AIR;
    }

    switch (face) {
        case VOXEL_FACE_POS_Y: {
            if (by != col->top) {
                return VOXEL_AIR;
            }
        } break;
        case VOXEL_FACE_NEG_Y:
            return VOXEL_AIR;
        case VOXEL_FACE_POS_X: {
            if (by < col->face_min[0]) {
                return VOXEL_AIR;
            }
        } break;
        case VOXEL_FACE_NEG_X: {
            if (by < col->face_min[1]) {
                return VOXEL_AIR;
            }
        } break;
        case VOXEL_FACE_POS_Z: {
            if (by < col->face_min[2]) {
                return VOXEL_AIR;
            }
        } break;
        case VOXEL_FACE_NEG_Z: {
            if (by < col->face_min[3]) {
                return VOXEL_AIR;
            }
        } break;
        default:
            UNREACHABLE();
    }

    // Depth below the top in LOD 0 units, scale 1 = LOD 0 rule
    const int32 depth = (col->top - by) / oms_max(scale, 1);

    if (col->top_type > 0) {
        return voxel_world_surface_material(col->top_type, depth);
    }

    return voxel_world_voxel_type(col->top - depth, col->top);
}

// Cell of the greedy meshing: voxel type (8 bit) + shape normal (16 bit), 0 = no face
#define VOXEL_WORLD_FACE_CELL(type, normal) ((uint32) (type) | ((uint32) (normal) << 8))
#define VOXEL_WORLD_FACE_CELL_TYPE(cell) ((cell) & 0xFF)
#define VOXEL_WORLD_FACE_CELL_NORMAL(cell) ((cell) >> 8)

// Index of the normals of a heightmap column (top face + the side faces in the order of VoxelWorldColumn::face_min)
#define VOXEL_WORLD_COLUMN_NORMAL_TOP 4

/**
 * Shape normals of a heightmap column: the 4 side faces (+x, -x, +z, -z) + the top face
 *
 * The gradient uses the heights of the LOD (max. height of the covered columns), at least one block apart
 * Unknown neighbors (outside of the heightmap) -> face normals
 *
 * @param const VoxelWorldHeightmap*    map     Heightmap of the LOD
 * @param int32                         bx      Block x (relative to the heightmap)
 * @param int32                         bz      Block z (relative to the heightmap)
 * @param uint16*                       normals Output (5 entries, encoded by voxel_world_normal_encode())
 *
 * @return void
 */
static inline
void voxel_world_column_normals(
    const VoxelWorldHeightmap* const __restrict map,
    int32 bx,
    int32 bz,
    uint16* const __restrict normals
) NO_EXCEPT
{
    static const int32 SIDE_FACES[4] = { VOXEL_FACE_POS_X, VOXEL_FACE_NEG_X, VOXEL_FACE_POS_Z, VOXEL_FACE_NEG_Z };
    static const int32 SIDE_DIR[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

    const int32 s = map->scale;
    const int32 rb = oms_max(VOXEL_WORLD_SLOPE_RADIUS / s, 1);

    const int32 own = voxel_world_column_top(map, bx, bz);
    const int32 hl = voxel_world_column_top(map, bx - rb, bz);
    const int32 hr = voxel_world_column_top(map, bx + rb, bz);
    const int32 hd = voxel_world_column_top(map, bx, bz - rb);
    const int32 hu = voxel_world_column_top(map, bx, bz + rb);
    const bool known = own >= 0 && hl >= 0 && hr >= 0 && hd >= 0 && hu >= 0;

    // Direct neighbors (one block), unknown = no slope lighting (a huge step)
    f32 step[4];
    f32 top_jump = 0.0f;
    for (int32 i = 0; i < 4; ++i) {
        const int32 n = voxel_world_column_top(map, bx + SIDE_DIR[i][0], bz + SIDE_DIR[i][1]);
        step[i] = n >= 0 && own >= 0 ? (f32) (own - n) : 1.0e6f;
        top_jump = oms_max(top_jump, fabsf(step[i]));
    }

    const f32 r = (f32) (rb * s);

    for (int32 i = 0; i < 4; ++i) {
        normals[i] = (uint16) voxel_world_shape_normal(
            SIDE_FACES[i], known, (f32) hl, (f32) hr, (f32) hd, (f32) hu, r, step[i]
        );
    }

    normals[VOXEL_WORLD_COLUMN_NORMAL_TOP] = (uint16) voxel_world_shape_normal(
        VOXEL_FACE_POS_Y, known, (f32) hl, (f32) hr, (f32) hd, (f32) hu, r, top_jump
    );
}

// Largest block of the crowns: the ones of the most distant LODs are larger than a tree
#define VOXEL_WORLD_CANOPY_SHIFT_MAX 3

/**
 * Everything of a chunk column that hangs in the air (tree crowns, bridges, roofs) + the trunks of its trees
 *
 * The heightmap can only draw solid columns -> it contains the ground below the crowns and the crowns are drawn on
 * top of it. The trunks are always as thin as their voxels, no matter how large the blocks of the LOD are.
 */
struct VoxelWorldCanopy {
    // Blocks of the crowns: log2(voxels per block) + blocks per chunk side
    int32 shift;
    int32 dim;

    // Lowest + highest voxel, max_y < min_y = nothing to draw
    int32 min_y;
    int32 max_y;

    // Crown per block, top < bottom = none
    int16 tops[CHUNK_SIZE * CHUNK_SIZE];
    int16 bottoms[CHUNK_SIZE * CHUNK_SIZE];
    uint8 types[CHUNK_SIZE * CHUNK_SIZE];

    // Trunk per column, top < bottom = none
    bool has_trunks;
    int16 trunk_tops[CHUNK_SIZE * CHUNK_SIZE];
    int16 trunk_bottoms[CHUNK_SIZE * CHUNK_SIZE];
    uint8 trunk_types[CHUNK_SIZE * CHUNK_SIZE];

    // The trunk ends below a crown -> no top face
    bool trunk_covered[CHUNK_SIZE * CHUNK_SIZE];
};

/**
 * Collects the crowns + trunks of a chunk column
 *
 * @param VoxelWorldCanopy*             canopy  Crowns + trunks (output)
 * @param const VoxelWorldHeightmap*    fine    LOD 0 heightmap (ground)
 * @param const uint32*                 gaps    Gaps of the chunk column (VoxelSurfaceGap.h, NULL = no crowns)
 * @param int32                         cx      Chunk x coordinate (relative to the heightmap origin)
 * @param int32                         cz      Chunk z coordinate (relative to the heightmap origin)
 * @param int32                         scale   Columns per block of the LOD (1 << lod)
 *
 * @return bool false = the chunk column has no crowns + trunks (canopy isn't written)
 */
inline
bool voxel_world_canopy_find(
    VoxelWorldCanopy* const __restrict canopy,
    const VoxelWorldHeightmap* const __restrict fine,
    const uint32* const __restrict gaps,
    int32 cx, int32 cz, int32 scale
) NO_EXCEPT
{
    if (!gaps) {
        return false;
    }

    canopy->shift = 0;
    while (canopy->shift < VOXEL_WORLD_CANOPY_SHIFT_MAX && (1 << canopy->shift) < scale) {
        ++canopy->shift;
    }

    const int32 shift = canopy->shift;
    const int32 dim = CHUNK_SIZE >> shift;
    canopy->dim = dim;
    canopy->min_y = VOXEL_WORLD_MAX_HEIGHT;
    canopy->max_y = -1;
    canopy->has_trunks = false;

    int32 counts[CHUNK_SIZE * CHUNK_SIZE] = {};
    int32 bottoms[CHUNK_SIZE * CHUNK_SIZE] = {};
    memset(canopy->tops, 0xFF, sizeof(canopy->tops));

    const int16* const ground = fine->heights + (size_t) cz * CHUNK_SIZE * fine->width + (size_t) cx * CHUNK_SIZE;
    for (int32 c = 0; c < CHUNK_SIZE * CHUNK_SIZE; ++c) {
        const int32 crown = voxel_surface_gap_crown(gaps[c]);
        if (!crown) {
            continue;
        }

        const int32 top = ground[(size_t) (c / CHUNK_SIZE) * fine->width + c % CHUNK_SIZE]
            + voxel_surface_gap_height(gaps[c]);
        const int32 b = ((c / CHUNK_SIZE) >> shift) * dim + ((c % CHUNK_SIZE) >> shift);
        ++counts[b];
        bottoms[b] += top - crown + 1;
        if (top > canopy->tops[b]) {
            canopy->tops[b] = (int16) top;
            canopy->types[b] = voxel_surface_gap_top_type(gaps[c]);
        }
    }

    for (int32 b = 0; b < dim * dim; ++b) {
        // A block that is almost empty would make the crown much larger
        if (counts[b] * 8 < (1 << (2 * shift))) {
            canopy->tops[b] = -1;
            canopy->bottoms[b] = 0;
            continue;
        }

        // The average keeps the volume of the crown (the lowest voxel of a branch would thicken the whole block)
        canopy->bottoms[b] = (int16) oms_clamp(bottoms[b] / counts[b], 0, (int32) canopy->tops[b]);
        canopy->min_y = oms_min(canopy->min_y, (int32) canopy->bottoms[b]);
        canopy->max_y = oms_max(canopy->max_y, (int32) canopy->tops[b]);
    }

    for (int32 c = 0; c < CHUNK_SIZE * CHUNK_SIZE; ++c) {
        canopy->trunk_tops[c] = -1;
        canopy->trunk_bottoms[c] = 0;
        canopy->trunk_types[c] = voxel_surface_gap_trunk_type(gaps[c]);
        canopy->trunk_covered[c] = false;
        if (!canopy->trunk_types[c]) {
            continue;
        }

        const int32 bottom = ground[(size_t) (c / CHUNK_SIZE) * fine->width + c % CHUNK_SIZE] + 1;
        const int32 crown = voxel_surface_gap_crown(gaps[c]);
        int32 top = bottom - 1 + voxel_surface_gap_height(gaps[c]) - crown;

        // The trunk and the crown of a block must touch each other
        const int32 b = ((c / CHUNK_SIZE) >> shift) * dim + ((c % CHUNK_SIZE) >> shift);
        if (canopy->tops[b] >= 0 && (crown || top >= canopy->bottoms[b])) {
            top = canopy->bottoms[b] - 1;
            canopy->trunk_covered[c] = true;
        }

        if (top < bottom) {
            continue;
        }

        canopy->has_trunks = true;
        canopy->trunk_tops[c] = (int16) top;
        canopy->trunk_bottoms[c] = (int16) bottom;
        canopy->min_y = oms_min(canopy->min_y, bottom);
        canopy->max_y = oms_max(canopy->max_y, top);
    }

    return canopy->max_y >= canopy->min_y;
}

/**
 * Highest voxel of the crowns of a chunk column
 *
 * @param const VoxelWorldHeightmap*    fine    LOD 0 heightmap (ground)
 * @param const uint32*                 gaps    Gaps of the chunk column (NULL = no crowns)
 * @param int32                         cx      Chunk x coordinate (relative to the heightmap origin)
 * @param int32                         cz      Chunk z coordinate (relative to the heightmap origin)
 *
 * @return int32 -1 = none
 */
inline
int32 voxel_world_canopy_top(
    const VoxelWorldHeightmap* const __restrict fine,
    const uint32* const __restrict gaps,
    int32 cx,
    int32 cz
) NO_EXCEPT
{
    int32 top = -1;
    const int16* const ground = fine->heights + (size_t) cz * CHUNK_SIZE * fine->width + (size_t) cx * CHUNK_SIZE;
    for (int32 c = 0; gaps && c < CHUNK_SIZE * CHUNK_SIZE; ++c) {
        if (gaps[c]) {
            top = oms_max(
                top,
                ground[(size_t) (c / CHUNK_SIZE) * fine->width + c % CHUNK_SIZE] + voxel_surface_gap_height(gaps[c])
            );
        }
    }

    return top;
}

struct VoxelWorldGreedyEmit {
    uint32* out;
    uint32* count;

    // Faces beyond the capacity are only counted (the caller checks the count afterwards)
    uint32 capacity;

    int32 face;
    int32 scale;

    // Block size of the packed faces (voxel_world_face_pack()), 0 = scale is the scale of the LOD
    uint32 block;

    // Voxel coordinate of the chunk min. corner (x/z)
    int32 base_x;
    int32 base_z;

    // Block coordinate of the slice origin relative to the chunk (y is absolute and in voxels)
    v3_int32 slice;
};

/**
 * Merges equal cells of a 2D slice into rectangles (greedy meshing)
 *
 * mask is modified. a = width axis, b = height axis.
 * A cell is VOXEL_WORLD_FACE_CELL(type, normal), only cells with the same type + shape normal are merged.
 *
 * @param uint32*                       mask    Face cells of the slice (0 = no face)
 * @param int32                         dim_a   Slice size along axis A
 * @param int32                         dim_b   Slice size along axis B
 * @param const VoxelWorldGreedyEmit*   emit    Output settings
 *
 * @return void
 */
static inline
void voxel_world_greedy(
    uint32* const __restrict mask,
    int32 dim_a,
    int32 dim_b,
    const VoxelWorldGreedyEmit* const __restrict emit
) NO_EXCEPT
{
    const int32 axis_a = VOXEL_FACE_AXIS_A[emit->face];
    const int32 axis_b = VOXEL_FACE_AXIS_B[emit->face];

    for (int32 b = 0; b < dim_b; ++b) {
        for (int32 a = 0; a < dim_a; ++a) {
            const uint32 type = mask[b * dim_a + a];
            if (type == VOXEL_AIR) {
                continue;
            }

            int32 width = 1;
            while (a + width < dim_a && mask[b * dim_a + a + width] == type) {
                ++width;
            }

            int32 height = 1;
            while (b + height < dim_b) {
                const uint32* const row = &mask[(b + height) * dim_a + a];

                int32 k = 0;
                while (k < width && row[k] == type) {
                    ++k;
                }

                if (k < width) {
                    break;
                }

                ++height;
            }

            for (int32 h = 0; h < height; ++h) {
                for (int32 k = 0; k < width; ++k) {
                    mask[(b + h) * dim_a + a + k] = VOXEL_AIR;
                }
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
                    VOXEL_WORLD_FACE_CELL_NORMAL(type),
                    emit->block
                );
            }

            ++(*emit->count);
            a += width - 1;
        }
    }
}

/**
 * Creates the faces of one direction of boxes (crowns or trunks) in a chunk
 *
 * The sides at the border of the chunk are always complete: the neighbor can have another LOD
 *
 * @param const int16*                  tops    Highest voxel per block, top < bottom = none
 * @param const int16*                  bottoms Lowest voxel per block
 * @param const uint8*                  types   Voxel type per block
 * @param const bool*                   covered Blocks without top face (NULL = none)
 * @param int32                         dim     Blocks per chunk side
 * @param int32                         y0      Lowest voxel of the chunk
 * @param const VoxelWorldGreedyEmit*   chunk   Output settings of the chunk (face is set)
 *
 * @return void
 */
static
void voxel_world_boxes_build(
    const int16* const __restrict tops, const int16* const __restrict bottoms, const uint8* const __restrict types,
    const bool* const __restrict covered,
    int32 dim, int32 y0,
    const VoxelWorldGreedyEmit* const __restrict chunk
) NO_EXCEPT
{
    VoxelWorldGreedyEmit emit = *chunk;
    emit.scale = CHUNK_SIZE / dim;
    emit.block = 1;
    while ((1 << (emit.block - 1)) < emit.scale) {
        ++emit.block;
    }

    uint32 mask[CHUNK_SIZE * CHUNK_SIZE];
    const uint32 normal = voxel_world_face_normal_code(emit.face);

    if (emit.face == VOXEL_FACE_POS_Y || emit.face == VOXEL_FACE_NEG_Y) {
        const bool is_top = emit.face == VOXEL_FACE_POS_Y;
        const int16* const planes = is_top ? tops : bottoms;

        for (int32 y = y0; y < y0 + CHUNK_SIZE; ++y) {
            bool any = false;
            for (int32 b = 0; b < dim * dim; ++b) {
                const bool has_face = planes[b] == y && tops[b] >= bottoms[b] && !(is_top && covered && covered[b]);
                mask[b] = has_face ? VOXEL_WORLD_FACE_CELL(types[b], normal) : 0;
                any |= has_face;
            }

            if (any) {
                emit.slice = { 0, y, 0 };
                voxel_world_greedy(mask, dim, dim, &emit);
            }
        }

        return;
    }

    const bool x_face = emit.face == VOXEL_FACE_POS_X || emit.face == VOXEL_FACE_NEG_X;
    const int32 direction = emit.face == VOXEL_FACE_POS_X || emit.face == VOXEL_FACE_POS_Z ? 1 : -1;

    for (int32 line = 0; line < dim; ++line) {
        bool any = false;
        memset(mask, 0, sizeof(uint32) * dim * CHUNK_SIZE);

        for (int32 a = 0; a < dim; ++a) {
            const int32 b = x_face ? a * dim + line : line * dim + a;
            const int32 lo = oms_max((int32) bottoms[b], y0);
            const int32 hi = oms_min((int32) tops[b], y0 + CHUNK_SIZE - 1);

            // Block that hides a part of the side
            const bool has_neighbor = (uint32) (line + direction) < (uint32) dim;
            const int32 n = has_neighbor ? b + direction * (x_face ? 1 : dim) : b;
            const int32 hidden_lo = has_neighbor ? bottoms[n] : 0;
            const int32 hidden_hi = has_neighbor ? tops[n] : -1;

            for (int32 y = lo; y <= hi; ++y) {
                if (y < hidden_lo || y > hidden_hi) {
                    mask[(y - y0) * dim + a] = VOXEL_WORLD_FACE_CELL(types[b], normal);
                    any = true;
                }
            }
        }

        if (any) {
            emit.slice = x_face ? v3_int32{ line, y0, 0 } : v3_int32{ 0, y0, line };
            voxel_world_greedy(mask, dim, CHUNK_SIZE, &emit);
        }
    }
}

/**
 * Creates the faces of one direction of the crowns + trunks in a chunk
 *
 * @param const VoxelWorldCanopy*       canopy  Crowns + trunks of the chunk column (NULL = none)
 * @param int32                         y0      Lowest voxel of the chunk
 * @param const VoxelWorldGreedyEmit*   emit    Output settings of the chunk (face is set)
 *
 * @return void
 */
inline
void voxel_world_canopy_build(
    const VoxelWorldCanopy* const canopy,
    int32 y0,
    const VoxelWorldGreedyEmit* const emit
) NO_EXCEPT
{
    if (!canopy || canopy->max_y < y0 || canopy->min_y >= y0 + CHUNK_SIZE) {
        return;
    }

    voxel_world_boxes_build(canopy->tops, canopy->bottoms, canopy->types, NULL, canopy->dim, y0, emit);

    // The bottom of a trunk is the ground
    if (canopy->has_trunks && emit->face != VOXEL_FACE_NEG_Y) {
        voxel_world_boxes_build(
            canopy->trunk_tops, canopy->trunk_bottoms, canopy->trunk_types, canopy->trunk_covered, CHUNK_SIZE, y0, emit
        );
    }
}

/**
 * Prepares the columns of a chunk column for the face generation (the same for all chunks in y)
 *
 * @param const VoxelWorldHeightmap*    map     Heightmap
 * @param int32                         cx      Chunk x coordinate (relative to the heightmap origin)
 * @param int32                         cz      Chunk z coordinate (relative to the heightmap origin)
 * @param VoxelWorldColumn*             columns Output ((CHUNK_SIZE / scale)^2 entries)
 *
 * @return void
 */
static inline
void voxel_world_chunk_columns(
    const VoxelWorldHeightmap* const __restrict map,
    int32 cx, int32 cz,
    VoxelWorldColumn* const __restrict columns
) NO_EXCEPT
{
    const int32 per_chunk = CHUNK_SIZE / map->scale;
    const int32 bx0 = cx * per_chunk;
    const int32 bz0 = cz * per_chunk;
    const int32 step = voxel_world_height_step(map->scale);

    for (int32 j = 0; j < per_chunk; ++j) {
        for (int32 i = 0; i < per_chunk; ++i) {
            VoxelWorldColumn* const col = &columns[j * per_chunk + i];
            const int32 bx = bx0 + i;
            const int32 bz = bz0 + j;

            col->top = (int16) voxel_world_height_quantize(voxel_world_column_top(map, bx, bz), step);
            col->top_type = map->types ? map->types[bz * map->width + bx] : 0;
            col->reserved = 0;
            col->face_min[0] = (int16) voxel_world_neighbor_visible_min(map, bx, bz, 1, 0);
            col->face_min[1] = (int16) voxel_world_neighbor_visible_min(map, bx, bz, -1, 0);
            col->face_min[2] = (int16) voxel_world_neighbor_visible_min(map, bx, bz, 0, 1);
            col->face_min[3] = (int16) voxel_world_neighbor_visible_min(map, bx, bz, 0, -1);
        }
    }
}

/**
 * Creates all visible faces of a chunk from its prepared columns
 *
 * If out is NULL the faces are only counted. The faces are grouped by direction in the order
 * VOXEL_FACE_ORDER and face_counts (optional, VOXEL_FACE_COUNT entries) receives the faces per direction.
 * Faces beyond capacity are only counted (single pass: return value > capacity = out was too small,
 * its content is incomplete).
 *
 * @param const VoxelWorldHeightmap*    map         Heightmap
 * @param const VoxelWorldColumn*       columns     Columns of the chunk column
 * @param const VoxelWorldCanopy*       canopy      Crowns + trunks of the chunk column (NULL = none)
 * @param int32                         cx          Chunk x coordinate (relative to the heightmap origin)
 * @param int32                         cy          Chunk y coordinate (absolute)
 * @param int32                         cz          Chunk z coordinate (relative to the heightmap origin)
 * @param uint32*                       out         Output faces (NULL = count only)
 * @param uint16*                       face_counts Faces per direction (optional)
 * @param uint32                        capacity    Faces of out (default = out is large enough)
 *
 * @return uint32 Number of faces (also the ones beyond capacity)
 */
static inline
uint32 voxel_world_chunk_build_columns(
    const VoxelWorldHeightmap* const __restrict map,
    const VoxelWorldColumn* const __restrict columns,
    const VoxelWorldCanopy* const __restrict canopy,
    int32 cx, int32 cy, int32 cz,
    uint32* __restrict out,
    uint16* __restrict face_counts = NULL,
    uint32 capacity = 0xFFFFFFFF
) NO_EXCEPT
{
    if (face_counts) {
        memset(face_counts, 0, sizeof(uint16) * VOXEL_FACE_COUNT);
    }

    const int32 s = map->scale;
    const int32 per_chunk = CHUNK_SIZE / s;

    const int32 y0 = cy * CHUNK_SIZE;
    const int32 y1 = y0 + CHUNK_SIZE - 1;

    // Exposed voxel range of every column + the layers of the chunk that can contain faces
    int32 by_min = y1 + 1;
    int32 by_max = y0 - 1;
    for (int32 c = 0; c < per_chunk * per_chunk; ++c) {
        const VoxelWorldColumn* const col = &columns[c];
        if (col->top < y0) {
            continue;
        }

        int32 lo = col->top;
        for (int32 f = 0; f < 4; ++f) {
            lo = oms_min(lo, (int32) col->face_min[f]);
        }

        if (lo > y1) {
            continue;
        }

        by_min = oms_min(by_min, oms_max(lo, y0));
        by_max = oms_max(by_max, oms_min((int32) col->top, y1));
    }

    // The heightmap has no faces in the chunk
    const int32 layers = oms_max(by_max - by_min + 1, 0);
    if (!layers && (!canopy || canopy->max_y < y0 || canopy->min_y > y1)) {
        return 0;
    }

    uint32 count = 0;

    // 2D slice of face cells (type + shape normal), merged with voxel_world_greedy()
    uint32 mask[CHUNK_SIZE * CHUNK_SIZE];

    // Shape normals of the columns that have faces in this chunk
    uint16 normals[CHUNK_SIZE * CHUNK_SIZE][5];
    for (int32 c = 0; c < per_chunk * per_chunk; ++c) {
        const VoxelWorldColumn* const col = &columns[c];
        if (!layers || col->top < by_min) {
            continue;
        }

        voxel_world_column_normals(map, cx * per_chunk + c % per_chunk, cz * per_chunk + c / per_chunk, normals[c]);
    }

    VoxelWorldGreedyEmit emit;
    emit.out = out;
    emit.count = &count;
    emit.capacity = capacity;
    emit.scale = s;
    emit.block = 0;
    emit.base_x = map->min_x + cx * per_chunk * s;
    emit.base_z = map->min_z + cz * per_chunk * s;

    // +y faces, slice = one layer, a = x, b = z (only the layers with column tops)
    emit.face = VOXEL_FACE_POS_Y;
    uint32 face_start = count;
    for (int32 by = by_min; by <= by_max; ++by) {
        bool any = false;
        for (int32 c = 0; c < per_chunk * per_chunk; ++c) {
            const bool top = columns[c].top == by;
            const uint16 type = top ? voxel_world_face_type(&columns[c], by, VOXEL_FACE_POS_Y, s) : (uint16) VOXEL_AIR;
            mask[c] = type ? VOXEL_WORLD_FACE_CELL(type, normals[c][VOXEL_WORLD_COLUMN_NORMAL_TOP]) : 0;
            any |= top;
        }

        if (any) {
            emit.slice = { 0, by, 0 };
            voxel_world_greedy(mask, per_chunk, per_chunk, &emit);
        }
    }

    voxel_world_canopy_build(canopy, y0, &emit);

    if (face_counts) {
        face_counts[VOXEL_FACE_POS_Y] = (uint16) (count - face_start);
    }

    // Side faces: slice = one column line, a = the column along the line, b = y
    // Only the exposed interval [face_min, top] of a column is filled (most cells of tall walls are hidden)
    static const int32 SIDE_FACES[] = { VOXEL_FACE_POS_X, VOXEL_FACE_NEG_X, VOXEL_FACE_POS_Z, VOXEL_FACE_NEG_Z };
    static const int32 SIDE_INDEX[] = { 0, 1, 2, 3 };

    for (int32 f = 0; f < ARRAY_COUNT(SIDE_FACES); ++f) {
        emit.face = SIDE_FACES[f];
        face_start = count;
        const bool x_face = f < 2;

        for (int32 line = 0; line < per_chunk && layers; ++line) {
            bool any = false;
            memset(mask, 0, sizeof(uint32) * per_chunk * layers);

            for (int32 a = 0; a < per_chunk; ++a) {
                // x faces: line = x column, a = z; z faces: line = z row, a = x
                const int32 c = x_face ? a * per_chunk + line : line * per_chunk + a;
                const VoxelWorldColumn* const col = &columns[c];

                const int32 lo = oms_max((int32) col->face_min[SIDE_INDEX[f]], by_min);
                const int32 hi = oms_min((int32) col->top, by_max);

                for (int32 by = lo; by <= hi; ++by) {
                    const uint16 type = voxel_world_face_type(col, by, emit.face, s);
                    mask[(by - by_min) * per_chunk + a] = type
                        ? VOXEL_WORLD_FACE_CELL(type, normals[c][SIDE_INDEX[f]])
                        : 0;
                    any = true;
                }
            }

            if (any) {
                emit.slice = x_face ? v3_int32{ line, by_min, 0 } : v3_int32{ 0, by_min, line };
                voxel_world_greedy(mask, per_chunk, layers, &emit);
            }
        }

        voxel_world_canopy_build(canopy, y0, &emit);

        if (face_counts) {
            face_counts[emit.face] = (uint16) (count - face_start);
        }
    }

    emit.face = VOXEL_FACE_NEG_Y;
    face_start = count;
    voxel_world_canopy_build(canopy, y0, &emit);
    if (face_counts) {
        face_counts[VOXEL_FACE_NEG_Y] = (uint16) (count - face_start);
    }

    return count;
}

/**
 * Creates all visible faces of a chunk for the LOD of the heightmap
 *
 * cx/cz are chunk coordinates relative to the heightmap origin, cy is absolute. If out is NULL
 * the faces are only counted.
 *
 * @param const VoxelWorldHeightmap*    map         Heightmap
 * @param const uint32*                 gaps        Gaps of the chunk column (NULL = none, map->fine isn't needed then)
 * @param int32                         cx          Chunk x coordinate
 * @param int32                         cy          Chunk y coordinate
 * @param int32                         cz          Chunk z coordinate
 * @param uint32*                       out         Output faces (NULL = count only)
 * @param uint16*                       face_counts Faces per direction (optional)
 *
 * @return uint32 Number of faces
 */
static inline
uint32 voxel_world_chunk_build(
    const VoxelWorldHeightmap* const __restrict map,
    const uint32* const __restrict gaps,
    int32 cx, int32 cy, int32 cz,
    uint32* __restrict out,
    uint16* __restrict face_counts = NULL
) NO_EXCEPT
{
    VoxelWorldColumn columns[CHUNK_SIZE * CHUNK_SIZE];
    voxel_world_chunk_columns(map, cx, cz, columns);

    VoxelWorldCanopy canopy;
    const bool has_canopy = voxel_world_canopy_find(&canopy, map->fine, gaps, cx, cz, map->scale);

    return voxel_world_chunk_build_columns(map, columns, has_canopy ? &canopy : NULL, cx, cy, cz, out, face_counts);
}

// Near area (dynamic LODs around the camera)
////////////////////////////////////////

enum VoxelWorldNearState : uint32 {
    VOXEL_WORLD_NEAR_STATE_FREE,
    VOXEL_WORLD_NEAR_STATE_BUILDING,
    VOXEL_WORLD_NEAR_STATE_READY,
    VOXEL_WORLD_NEAR_STATE_ACTIVE,
};

struct VoxelWorldNearChunk {
    // VOXEL_WORLD_NEAR_NONE = not available (not enough memory), the static LOD is used
    uint32 instance_offset;
    uint32 instance_count;

    // Faces per direction (index = VoxelFaceDirection), stored in VOXEL_FACE_ORDER
    uint16 face_count[VOXEL_FACE_COUNT];

    // Mesh cache: faces of the build (voxel chunks: VoxelWorldVoxelKeyFunc, heightmap chunks:
    // voxel_world_near_heightmap_key(), 0 = not cacheable)
    // Only written by the build: the patches change instance_offset/count (appended faces), the faces of the build
    // stay untouched -> the next build of the other buffer copies them if the key is still the same
    uint32 cache_offset;
    uint32 cache_count;
    uint64 cache_key;

    // First face of the faces in the build that were copied from (VoxelWorldNearBuffer::reuse_source),
    // VOXEL_WORLD_NEAR_NONE = meshed by the build
    // The gpu renderers copy these faces between their gpu buffers instead of uploading them again
    uint32 reuse_offset;
};

// Chunks of one chunk column of the near area: chunks[first + i] = chunk y y0 + i
struct VoxelWorldNearColumn {
    int32 first;
    int16 y0;
    int16 count;
};

struct VoxelWorldNearBuffer {
    // @type VoxelWorldNearState
    atomic<uint32> state;

    // Chunk coordinate of the center, the LOD of a chunk is voxel_world_lod_get(chunk, center, lod_distance)
    // y = center of the voxel cache
    v3_int32 center;

    // Max. chunk distance per LOD of the build (set with the center, already validated),
    // the renderers select the static LODs with it
    byte lod_distance[VOXEL_WORLD_LOD_COUNT - 1];

    // Map window of the build (window_x)
    int32 window_x;
    int32 window_z;

    // Incremented by every build of this buffer (patches are only applied to the build they were made for)
    uint32 generation;

    // Faces of the build, patches are appended behind them
    uint32 instance_count;

    // Statistics of the build: meshed chunks + the ones copied from the previous build
    int32 mesh_meshed;
    int32 mesh_reused;

    // Buffer + its generation the build copied the unchanged chunks from (VoxelWorldNearChunk::reuse_offset)
    // NULL = nothing copied
    const VoxelWorldNearBuffer* reuse_source;
    uint32 reuse_generation;

    // VOXEL_WORLD_NEAR_COLUMNS entries, index = z * VOXEL_WORLD_NEAR_DIM + x (relative to center - radius)
    VoxelWorldNearColumn* columns;

    // chunk_count entries (max. VOXEL_WORLD_NEAR_CHUNK_MAX)
    VoxelWorldNearChunk* chunks;
    int32 chunk_count;

    uint32* instances;

    // LOD 0 surface heightmap of the near area for the terrain shadows (surface)
    // surface_width x surface_depth entries (max. VOXEL_WORLD_NEAR_SURFACE_DIM^2)
    uint16* surface;
    int32 surface_min_x;
    int32 surface_min_z;
    int32 surface_width;
    int32 surface_depth;

    // Incremented when patches change the surface (the shadows/grass upload it again)
    uint32 surface_version;

    // Liquids of the near area, same columns as surface: pairs (liquid surface y, VoxelLiquidKind), 0 = none
    uint16* liquid;

    // Columns with a fluid relative to surface_min_x/z: x0, z0, x1, z1 (exclusive, empty = x0 >= x1)
    // The renderer builds the liquid faces whenever the camera moves, most of the columns are dry
    int32 fluid_rect[4];

    // At least one column is ice
    bool has_ice;
};

// Mesh update of a single chunk after a voxel modification
// Created by a pool worker, applied by the render thread to the active near buffer
#define VOXEL_WORLD_NEAR_PATCH_COUNT 32

// Max. faces of a patch, larger chunks request a full rebuild of the near area
#define VOXEL_WORLD_NEAR_PATCH_CAPACITY (24 * 1024)

enum VoxelWorldNearPatchState : uint32 {
    VOXEL_WORLD_NEAR_PATCH_FREE,
    VOXEL_WORLD_NEAR_PATCH_WRITING,
    VOXEL_WORLD_NEAR_PATCH_READY,
};

struct VoxelWorldNearPatch {
    // @type VoxelWorldNearPatchState
    atomic<uint32> state;

    // Target: near buffer + its generation
    int32 buffer;
    uint32 generation;

    v3_int32 chunk;

    uint32 instance_count;
    uint16 face_count[VOXEL_FACE_COUNT];
    uint32* instances;

    // Surface of the chunk column (CHUNK_SIZE x CHUNK_SIZE, highest solid voxel + 1)
    uint16 surface[CHUNK_SIZE * CHUNK_SIZE];
};

// Visible faces of the liquid voxels (VoxelLiquidFaces.h)
#define VOXEL_LIQUID_FACE_RENDER_MAX (64 * 1024)

// Faces of the liquids outside of the voxel cache (VoxelLiquidFarFaces.h)
#define VOXEL_LIQUID_FAR_FACE_MAX (64 * 1024)

// Bits of VoxelLiquidFace::data, bits 0..2 = direction (0 = +x, 1 = -x, 2 = +y, 3 = -y, 4 = +z, 5 = -z)
// WARNING: Same values in water.vs
#define VOXEL_LIQUID_FACE_LENGTH_SHIFT 3
#define VOXEL_LIQUID_FACE_DEPTH_SHIFT 8
#define VOXEL_LIQUID_FACE_DEPTH_MAX 15

// Water falls down next to the face
#define VOXEL_LIQUID_FACE_FOAM (1 << 12)

// The upper edge is the surface of the water, a little below the top of its voxel
#define VOXEL_LIQUID_FACE_LOWERED (1 << 13)

// The lower edge continues down to the surface of the water next to it
#define VOXEL_LIQUID_FACE_EXTENDED (1 << 14)

// VoxelLiquidKind (4 bit)
#define VOXEL_LIQUID_FACE_KIND_SHIFT 15
#define VOXEL_LIQUID_FACE_KIND_MASK 15

// Size along the second axis - 1 (12 bit): z of a top, height of a side. Always 0 for the faces around the camera
#define VOXEL_LIQUID_FACE_SIZE_SHIFT 19
#define VOXEL_LIQUID_FACE_SIZE_MAX 4096

// The face is outside of the voxel cache, the terrain below it is drawn with a lower level of detail
#define VOXEL_LIQUID_FACE_FAR (1U << 31)

// Row of faces along z (faces towards x) or x (all others)
struct VoxelLiquidFace {
    // First voxel of the row
    v3_int32 voxel;

    // Direction, length of the row - 1 (5 bit), depth of the liquid below the face (4 bit), flags, kind, size - 1
    uint32 data;
};

// Lights of the glowing liquids (VoxelLiquidLights.h), the renderer uses the nearest ones
#define VOXEL_LIQUID_LIGHT_RENDER_MAX 1024

struct VoxelLiquidLight {
    // World units
    f32 position[3];

    // 0..1, depends on the size of the surface
    f32 strength;

    // dot(plane.xyz, position) + plane.w = brightness (0..1), dark behind the surface of the liquid
    f32 plane[4];

    // VoxelLiquidKind or VOXEL_LIQUID_KIND_COUNT + type of a glowing voxel (VoxelLights.h)
    uint32 kind;
};

// Voxels around the camera that block light (VoxelOccupancy.h) [chunks]
// WARNING: Powers of two, the light probe shaders use the same size (LIGHT_PROBE_*)
#define VOXEL_OCCUPANCY_CHUNKS_X 8
#define VOXEL_OCCUPANCY_CHUNKS_Y 4
#define VOXEL_OCCUPANCY_CHUNKS_Z 8
#define VOXEL_OCCUPANCY_CHUNK_COUNT (VOXEL_OCCUPANCY_CHUNKS_X * VOXEL_OCCUPANCY_CHUNKS_Y * VOXEL_OCCUPANCY_CHUNKS_Z)

// Stamp of a chunk without voxels, the stamps of the voxel store start at 1
#define VOXEL_OCCUPANCY_STAMP_EMPTY 0xFFFFFFFFFFFFFFFFULL

struct VoxelOccupancy {
    // false = never written
    bool is_valid;

    // First chunk of the box
    v3_int32 origin;

    // VoxelSlot::stamp of the chunk, changes with its content (index = voxel_occupancy_index)
    uint64 stamps[VOXEL_OCCUPANCY_CHUNK_COUNT];

    // 1 word per row along x (bit = x), index = z * CHUNK_SIZE + y (order of a 3D texture)
    uint32 bits[VOXEL_OCCUPANCY_CHUNK_COUNT][CHUNK_SIZE * CHUNK_SIZE];
};

/**
 * Index of a chunk in the occupancy box
 *
 * @param v3_int32 chunk Chunk coordinate
 *
 * @return int32
 */
FORCE_INLINE
int32 voxel_occupancy_index(v3_int32 chunk) NO_EXCEPT
{
    return ((chunk.y & (VOXEL_OCCUPANCY_CHUNKS_Y - 1)) * VOXEL_OCCUPANCY_CHUNKS_Z + (chunk.z & (VOXEL_OCCUPANCY_CHUNKS_Z - 1)))
        * VOXEL_OCCUPANCY_CHUNKS_X + (chunk.x & (VOXEL_OCCUPANCY_CHUNKS_X - 1));
}

// Lock free triple buffer: the writer owns one buffer, the reader one, the third one is exchanged
#define VOXEL_WORLD_TRIPLE_DIRTY 4

// Double buffered:
//      The update thread requests a new buffer for the current camera chunk (FREE -> BUILDING)
//      A pool worker generates the faces (BUILDING -> READY)
//      The render thread uploads it and uses it until the next buffer is ready (READY -> ACTIVE -> FREE)
struct VoxelWorldNear {
    VoxelWorldNearBuffer buffers[2];

    // Index of the buffer used by the render thread, -1 = none
    atomic<int32> active;

    // The render thread ran out of space for patches -> the update thread starts a new build
    atomic<uint32> rebuild_request;

    // Single chunk mesh updates
    VoxelWorldNearPatch patches[VOXEL_WORLD_NEAR_PATCH_COUNT];

    // Static LODs
    // The update thread publishes a new world, the render thread switches to it and releases the old one,
    // the update thread frees the released world
    atomic<VoxelWorldMesh*> static_world;
    atomic<uint32> static_version;
    atomic<VoxelWorldMesh*> static_released;

    // World the render thread currently uses (the next world is only published once the render thread uses the newest one)
    atomic<VoxelWorldMesh*> static_current;

    // Image of the whole map for the map view (owned by the map), set by the scene
    const struct VoxelWorldMapImage* map_image;

    // Far terrain of world maps (memory of the caller), NULL until the setup set it
    struct VoxelFarTerrain* far_terrain;

    // Ground columns of the foliage around the camera (memory of the caller), NULL until the setup set it
    struct VoxelFoliageMap* foliage_map;

    // Voxels that block light, only written if the light probes are used (triple buffer)
    VoxelOccupancy* occupancy[3];
    atomic<uint32> occupancy_exchange;
    uint32 occupancy_write;
    uint32 occupancy_read;
};

/**
 * Returns the memory required for the near area
 *
 * @return size_t
 */
FORCE_INLINE
size_t voxel_world_near_memory_size() NO_EXCEPT
{
    return ALIGN_UP(sizeof(VoxelWorldNear), 64)
        + 2 * ALIGN_UP(sizeof(VoxelWorldNearColumn) * VOXEL_WORLD_NEAR_COLUMNS, 64)
        + 2 * ALIGN_UP(sizeof(VoxelWorldNearChunk) * VOXEL_WORLD_NEAR_CHUNK_MAX, 64)
        + 2 * ALIGN_UP((size_t) VOXEL_WORLD_NEAR_CAPACITY * VOXEL_INSTANCE_SIZE, 64)
        + 2 * ALIGN_UP(sizeof(uint16) * VOXEL_WORLD_NEAR_SURFACE_DIM * VOXEL_WORLD_NEAR_SURFACE_DIM, 64)
        + 2 * ALIGN_UP(2 * sizeof(uint16) * VOXEL_WORLD_NEAR_SURFACE_DIM * VOXEL_WORLD_NEAR_SURFACE_DIM, 64)
        + VOXEL_WORLD_NEAR_PATCH_COUNT * ALIGN_UP((size_t) VOXEL_WORLD_NEAR_PATCH_CAPACITY * VOXEL_INSTANCE_SIZE, 64)
        + 3 * ALIGN_UP(sizeof(VoxelOccupancy), 64);
}

/**
 * Initializes the near area inside of a caller provided memory block
 *
 * The memory needs to be aligned to 64 bytes and of size voxel_world_near_memory_size().
 *
 * @param byte* memory Memory block
 *
 * @return VoxelWorldNear*
 */
inline
VoxelWorldNear* voxel_world_near_init(byte* memory) NO_EXCEPT
{
    VoxelWorldNear* const near_area = (VoxelWorldNear *) memory;
    memory += ALIGN_UP(sizeof(VoxelWorldNear), 64);

    for (int32 i = 0; i < 2; ++i) {
        VoxelWorldNearBuffer* const buf = &near_area->buffers[i];
        buf->state.store(VOXEL_WORLD_NEAR_STATE_FREE);
        buf->center = { 0, 0, 0 };
        buf->generation = 0;
        buf->instance_count = 0;
        buf->surface_version = 0;
        buf->mesh_meshed = 0;
        buf->mesh_reused = 0;
        buf->reuse_source = NULL;
        buf->reuse_generation = 0;

        buf->window_x = 0;
        buf->window_z = 0;

        buf->columns = (VoxelWorldNearColumn *) memory;
        memory += ALIGN_UP(sizeof(VoxelWorldNearColumn) * VOXEL_WORLD_NEAR_COLUMNS, 64);
        memset(buf->columns, 0, sizeof(VoxelWorldNearColumn) * VOXEL_WORLD_NEAR_COLUMNS);

        buf->chunks = (VoxelWorldNearChunk *) memory;
        buf->chunk_count = 0;
        memory += ALIGN_UP(sizeof(VoxelWorldNearChunk) * VOXEL_WORLD_NEAR_CHUNK_MAX, 64);

        buf->instances = (uint32 *) memory;
        memory += ALIGN_UP((size_t) VOXEL_WORLD_NEAR_CAPACITY * VOXEL_INSTANCE_SIZE, 64);

        buf->surface = (uint16 *) memory;
        buf->surface_min_x = 0;
        buf->surface_min_z = 0;
        buf->surface_width = 0;
        buf->surface_depth = 0;
        memory += ALIGN_UP(sizeof(uint16) * VOXEL_WORLD_NEAR_SURFACE_DIM * VOXEL_WORLD_NEAR_SURFACE_DIM, 64);

        buf->liquid = (uint16 *) memory;
        memset(buf->liquid, 0, 2 * sizeof(uint16) * VOXEL_WORLD_NEAR_SURFACE_DIM * VOXEL_WORLD_NEAR_SURFACE_DIM);
        memset(buf->fluid_rect, 0, sizeof(buf->fluid_rect));
        buf->has_ice = false;
        memory += ALIGN_UP(2 * sizeof(uint16) * VOXEL_WORLD_NEAR_SURFACE_DIM * VOXEL_WORLD_NEAR_SURFACE_DIM, 64);
    }

    near_area->active.store(-1);
    near_area->rebuild_request.store(0);

    for (int32 i = 0; i < VOXEL_WORLD_NEAR_PATCH_COUNT; ++i) {
        VoxelWorldNearPatch* const patch = &near_area->patches[i];
        patch->state.store(VOXEL_WORLD_NEAR_PATCH_FREE);
        patch->buffer = -1;
        patch->generation = 0;
        patch->instance_count = 0;
        patch->instances = (uint32 *) memory;
        memory += ALIGN_UP((size_t) VOXEL_WORLD_NEAR_PATCH_CAPACITY * VOXEL_INSTANCE_SIZE, 64);
    }

    near_area->static_world.store(NULL);
    near_area->static_version.store(0);
    near_area->static_released.store(NULL);
    near_area->static_current.store(NULL);

    for (int32 i = 0; i < 3; ++i) {
        near_area->occupancy[i] = (VoxelOccupancy *) memory;
        near_area->occupancy[i]->is_valid = false;
        memset(near_area->occupancy[i]->stamps, 0, sizeof(near_area->occupancy[i]->stamps));
        memory += ALIGN_UP(sizeof(VoxelOccupancy), 64);
    }

    near_area->occupancy_exchange.store(2);
    near_area->occupancy_write = 0;
    near_area->occupancy_read = 1;

    near_area->map_image = NULL;
    near_area->far_terrain = NULL;
    near_area->foliage_map = NULL;

    return near_area;
}

/**
 * Publishes the written occupancy (update thread)
 *
 * @param VoxelWorldNear* near_area Near area
 *
 * @return void
 */
inline
void voxel_occupancy_publish(VoxelWorldNear* const near_area) NO_EXCEPT
{
    near_area->occupancy_write = near_area->occupancy_exchange.exchange(near_area->occupancy_write | VOXEL_WORLD_TRIPLE_DIRTY) & 3;
}

/**
 * Returns the newest published occupancy (render thread)
 *
 * @param VoxelWorldNear* near_area Near area
 *
 * @return const VoxelOccupancy*
 */
inline
const VoxelOccupancy* voxel_occupancy_read(VoxelWorldNear* const near_area) NO_EXCEPT
{
    if (near_area->occupancy_exchange.load() & VOXEL_WORLD_TRIPLE_DIRTY) {
        near_area->occupancy_read = near_area->occupancy_exchange.exchange(near_area->occupancy_read) & 3;
    }

    return near_area->occupancy[near_area->occupancy_read];
}

/**
 * Returns the index of a chunk inside of a near buffer
 *
 * @param const VoxelWorldNearBuffer*   buf     Near buffer
 * @param v3_int32                      chunk   Chunk coordinate
 *
 * @return int32 Index into buf->chunks or -1 if the chunk is not part of the near buffer
 */
FORCE_INLINE
int32 voxel_world_near_chunk_find(const VoxelWorldNearBuffer* const buf, v3_int32 chunk) NO_EXCEPT
{
    const int32 x = chunk.x - buf->center.x + VOXEL_WORLD_NEAR_RADIUS;
    const int32 z = chunk.z - buf->center.z + VOXEL_WORLD_NEAR_RADIUS;

    if ((uint32) x >= VOXEL_WORLD_NEAR_DIM || (uint32) z >= VOXEL_WORLD_NEAR_DIM) {
        return -1;
    }

    const VoxelWorldNearColumn* const column = &buf->columns[z * VOXEL_WORLD_NEAR_DIM + x];
    const int32 i = chunk.y - column->y0;

    return (uint32) i < (uint32) column->count ? column->first + i : -1;
}

/**
 * Returns the scratch memory required by voxel_world_near_build()
 *
 * @return size_t
 */
FORCE_INLINE
size_t voxel_world_near_scratch_size() NO_EXCEPT
{
    // +2 chunks for the neighbors of the border chunks
    const size_t dim = (VOXEL_WORLD_NEAR_DIM + 2) * CHUNK_SIZE;
    size_t size = 0;

    for (int32 lod = 0; lod < VOXEL_WORLD_STATIC_LOD_MIN; ++lod) {
        size += ALIGN_UP(sizeof(int16) * (dim >> lod) * (dim >> lod), 64);
        size += ALIGN_UP(sizeof(uint8) * (dim >> lod) * (dim >> lod), 64);
    }

    // Scratch blocks of the parallel meshing
    size += ALIGN_UP(VOXEL_INSTANCE_SIZE * VOXEL_WORLD_NEAR_MESH_BLOCK_FACES * VOXEL_WORLD_NEAR_MESH_BLOCKS, 64);

    // Surface hash per chunk tile of the LOD 0 heightmap (mesh cache)
    size += ALIGN_UP(sizeof(uint64) * (VOXEL_WORLD_NEAR_DIM + 2) * (VOXEL_WORLD_NEAR_DIM + 2), 64);

    return size;
}

/**
 * Copies a part of the map surface into a LOD 0 heightmap
 *
 * @param VoxelWorldHeightmap*  map             Heightmap (min_x/min_z/width/depth/heights/types are set)
 * @param const int16*          heights         Surface heights of the whole map
 * @param const uint8*          types           Surface types of the whole map
 * @param int32                 surface_min_x   Voxel coordinate of heights[0]
 * @param int32                 surface_min_z   Voxel coordinate of heights[0]
 * @param int32                 surface_width   Row stride of the surface
 *
 * @return void
 */
inline
void voxel_world_heightmap_from_surface(
    VoxelWorldHeightmap* const __restrict map,
    const int16* const __restrict heights,
    const uint8* const __restrict types,
    int32 surface_min_x, int32 surface_min_z,
    int32 surface_width
) NO_EXCEPT
{
    for (int32 z = 0; z < map->depth; ++z) {
        const size_t src = (size_t) (map->min_z + z - surface_min_z) * surface_width + (map->min_x - surface_min_x);
        memcpy(map->heights + (size_t) z * map->width, heights + src, sizeof(int16) * map->width);
        memcpy(map->types + (size_t) z * map->width, types + src, sizeof(uint8) * map->width);
    }
}

// Callback that meshes a LOD 0 chunk from the voxel data
// Returns the faces (0xFFFFFFFF = the chunk is not available as voxels, use the heightmap)
typedef uint32 (*VoxelWorldVoxelMeshFunc)(void* user, v3_int32 chunk, uint32* out, uint32 capacity, uint16* face_counts);

// Callback that returns the cache key of the LOD 0 mesh of a chunk: changes with everything the mesh depends on
// (the chunk + its neighbors), 0 = not cacheable (e.g. the chunk is not available as voxels)
typedef uint64 (*VoxelWorldVoxelKeyFunc)(void* user, v3_int32 chunk);

/**
 * Voxel range (y) of a chunk column that can contain faces of the heightmap meshing
 *
 * lo = lowest column of the chunk + its 1 voxel ring (side faces reach down to the lowest neighbor),
 * hi = highest column of the chunk. Conservative for all LODs (coarse blocks = max. of the covered columns,
 * the height quantization only lowers land -> lo includes the coarsest step).
 *
 * @param const VoxelWorldHeightmap*    fine    LOD 0 heightmap
 * @param int32                         fx0     First LOD 0 column of the chunk (relative to the heightmap)
 * @param int32                         fz0     First LOD 0 column of the chunk
 * @param int32*                        lo      Lowest voxel (output)
 * @param int32*                        hi      Highest voxel (output, -1 = no terrain)
 * @param int32                         steps   Runtime SIMD step size, >= 16 = AVX512, >= 8 = AVX2, >= 4 = SSE/NEON path
 *
 * @return void
 */
inline
void voxel_world_column_range(
    const VoxelWorldHeightmap* const fine,
    int32 fx0, int32 fz0,
    int32* const lo, int32* const hi,
    MAYBE_UNUSED int32 steps
) NO_EXCEPT
{
    int32 min_h = 0x7FFFFFFF;
    int32 max_h = -1;

    #if defined(__ARM_NEON) || defined(__SSE4_2__) || defined(__AVX2__) || defined(__AVX512F__)
        // The columns of the chunk are complete vectors, the 1 voxel ring in x is done one by one
        if (steps >= 4
            && fx0 >= 0 && fx0 + CHUNK_SIZE <= fine->width
            && fz0 >= 0 && fz0 + CHUNK_SIZE <= fine->depth
        ) {
            static_assert(CHUNK_SIZE == 32, "The vectors cover 32 columns");

            const int32 z0 = oms_max(fz0 - 1, 0);
            const int32 z1 = oms_min(fz0 + CHUNK_SIZE, fine->depth - 1);

            // Rows in front of/behind the chunk are only part of the minimum
            int16 lanes[2][8];

            #if defined(__ARM_NEON)
                int16x8_t vmin = vdupq_n_s16(INT16_MAX);
                int16x8_t vmax = vdupq_n_s16(-1);
                for (int32 z = z0; z <= z1; ++z) {
                    const int16* const row = fine->heights + (size_t) z * fine->width + fx0;
                    const int16x8_t a = vld1q_s16(row);
                    const int16x8_t b = vld1q_s16(row + 8);
                    const int16x8_t c = vld1q_s16(row + 16);
                    const int16x8_t d = vld1q_s16(row + 24);
                    vmin = vminq_s16(vmin, vminq_s16(vminq_s16(a, b), vminq_s16(c, d)));
                    if (z >= fz0 && z < fz0 + CHUNK_SIZE) {
                        vmax = vmaxq_s16(vmax, vmaxq_s16(vmaxq_s16(a, b), vmaxq_s16(c, d)));
                    }
                }

                vst1q_s16(lanes[0], vmin);
                vst1q_s16(lanes[1], vmax);
            #else
                __m128i vmin = _mm_set1_epi16(INT16_MAX);
                __m128i vmax = _mm_set1_epi16(-1);
                int32 z = z0;

                #if defined(__AVX512F__)
                    if (steps >= 16) {
                        __m512i wmin = _mm512_set1_epi16(INT16_MAX);
                        __m512i wmax = _mm512_set1_epi16(-1);
                        for (; z <= z1; ++z) {
                            const __m512i a = _mm512_loadu_si512((const void *) (fine->heights + (size_t) z * fine->width + fx0));
                            wmin = _mm512_min_epi16(wmin, a);
                            if (z >= fz0 && z < fz0 + CHUNK_SIZE) {
                                wmax = _mm512_max_epi16(wmax, a);
                            }
                        }

                        const __m256i min8 = _mm256_min_epi16(
                            _mm512_castsi512_si256(wmin),
                            _mm512_extracti64x4_epi64(wmin, 1)
                        );
                        const __m256i max8 = _mm256_max_epi16(
                            _mm512_castsi512_si256(wmax),
                            _mm512_extracti64x4_epi64(wmax, 1)
                        );
                        vmin = _mm_min_epi16(_mm256_castsi256_si128(min8), _mm256_extracti128_si256(min8, 1));
                        vmax = _mm_max_epi16(_mm256_castsi256_si128(max8), _mm256_extracti128_si256(max8, 1));
                    }
                #endif

                #if defined(__AVX2__)
                    if (steps >= 8 && z <= z1) {
                        __m256i wmin = _mm256_set1_epi16(INT16_MAX);
                        __m256i wmax = _mm256_set1_epi16(-1);
                        for (; z <= z1; ++z) {
                            const int16* const row = fine->heights + (size_t) z * fine->width + fx0;
                            const __m256i a = _mm256_loadu_si256((const __m256i *) row);
                            const __m256i b = _mm256_loadu_si256((const __m256i *) (row + 16));
                            wmin = _mm256_min_epi16(wmin, _mm256_min_epi16(a, b));
                            if (z >= fz0 && z < fz0 + CHUNK_SIZE) {
                                wmax = _mm256_max_epi16(wmax, _mm256_max_epi16(a, b));
                            }
                        }

                        vmin = _mm_min_epi16(_mm256_castsi256_si128(wmin), _mm256_extracti128_si256(wmin, 1));
                        vmax = _mm_max_epi16(_mm256_castsi256_si128(wmax), _mm256_extracti128_si256(wmax, 1));
                    }
                #endif

                for (; z <= z1; ++z) {
                    const int16* const row = fine->heights + (size_t) z * fine->width + fx0;
                    const __m128i a = _mm_loadu_si128((const __m128i *) row);
                    const __m128i b = _mm_loadu_si128((const __m128i *) (row + 8));
                    const __m128i c = _mm_loadu_si128((const __m128i *) (row + 16));
                    const __m128i d = _mm_loadu_si128((const __m128i *) (row + 24));
                    vmin = _mm_min_epi16(vmin, _mm_min_epi16(_mm_min_epi16(a, b), _mm_min_epi16(c, d)));
                    if (z >= fz0 && z < fz0 + CHUNK_SIZE) {
                        vmax = _mm_max_epi16(vmax, _mm_max_epi16(_mm_max_epi16(a, b), _mm_max_epi16(c, d)));
                    }
                }

                _mm_storeu_si128((__m128i *) lanes[0], vmin);
                _mm_storeu_si128((__m128i *) lanes[1], vmax);
            #endif

            for (int32 l = 0; l < 8; ++l) {
                min_h = oms_min(min_h, (int32) lanes[0][l]);
                max_h = oms_max(max_h, (int32) lanes[1][l]);
            }

            for (int32 row_z = z0; row_z <= z1; ++row_z) {
                const int16* const row = fine->heights + (size_t) row_z * fine->width + fx0;
                if (fx0 > 0) {
                    min_h = oms_min(min_h, (int32) row[-1]);
                }

                if (fx0 + CHUNK_SIZE < fine->width) {
                    min_h = oms_min(min_h, (int32) row[CHUNK_SIZE]);
                }
            }

            *lo = oms_max(voxel_world_height_quantize(min_h, VOXEL_WORLD_HEIGHT_STEP_MAX), 0);
            *hi = max_h;

            return;
        }
    #endif

    for (int32 z = fz0 - 1; z <= fz0 + CHUNK_SIZE; ++z) {
        if ((uint32) z >= (uint32) fine->depth) {
            continue;
        }

        const bool inner_z = z >= fz0 && z < fz0 + CHUNK_SIZE;
        const int16* const row = fine->heights + (size_t) z * fine->width;

        for (int32 x = fx0 - 1; x <= fx0 + CHUNK_SIZE; ++x) {
            if ((uint32) x >= (uint32) fine->width) {
                continue;
            }

            const int32 h = row[x];
            min_h = oms_min(min_h, h);

            if (inner_z && x >= fx0 && x < fx0 + CHUNK_SIZE) {
                max_h = oms_max(max_h, h);
            }
        }
    }

    if (min_h != 0x7FFFFFFF) {
        min_h = voxel_world_height_quantize(min_h, VOXEL_WORLD_HEIGHT_STEP_MAX);
    }

    *lo = oms_max(min_h, 0);
    *hi = max_h;
}


struct VoxelWorldNearMeshBuild {
    VoxelWorldNearBuffer* buf;
    const VoxelWorldHeightmap* maps;
    v3_int32 center;
    int32 cx0;
    int32 cz0;

    // Gaps of the surface + first chunk column of the map window
    const VoxelSurfaceGaps* gaps;
    v3_int32 world_origin;

    VoxelWorldVoxelMeshFunc mesh;
    VoxelWorldVoxelKeyFunc mesh_key;
    void* mesh_user;

    // Previous build (the buffer the render thread uses, NULL = none): source of the cached faces
    const VoxelWorldNearBuffer* previous;

    // Surface hash per chunk tile of the LOD 0 heightmap (maps[0], tiles_x x tiles_z): heightmap cache keys
    const uint64* tile_hashes;
    int32 tiles_x;
    int32 tiles_z;

    // Statistics: meshed chunks + the ones copied from the previous build
    atomic<int32> meshed;
    atomic<int32> reused;

    int32 lod;
    int32 column_count;
    int32 columns[VOXEL_WORLD_NEAR_COLUMNS];

    // Next free face of the buffer
    atomic<uint32> offset;

    // Scratch blocks (VOXEL_WORLD_NEAR_MESH_BLOCKS x VOXEL_WORLD_NEAR_MESH_BLOCK_FACES faces) + claimed flags
    uint32* blocks;
    atomic<uint32> block_used[VOXEL_WORLD_NEAR_MESH_BLOCKS];

    // Chunks (index in buf->chunks + near column) that are meshed afterwards (more faces than a block)
    atomic<int32> retry_count;
    int32 retry[VOXEL_WORLD_NEAR_RETRY_MAX][2];
};

/**
 * Sets the mesh cache entry of a chunk of the build
 *
 * @param VoxelWorldNearChunk*  near_chunk  Chunk
 * @param uint64                key         Cache key (0 = not cacheable)
 * @param uint32                offset      First face in the buffer
 * @param uint32                count       Faces
 *
 * @return void
 */
FORCE_INLINE
void voxel_world_near_cache_set(
    VoxelWorldNearChunk* const near_chunk,
    uint64 key,
    uint32 offset,
    uint32 count
) NO_EXCEPT
{
    near_chunk->cache_key = key;
    near_chunk->cache_offset = offset;
    near_chunk->cache_count = count;
    near_chunk->reuse_offset = VOXEL_WORLD_NEAR_NONE;
}

/**
 * Cache key of a chunk that is meshed from the heightmap of the build LOD
 *
 * The faces of a heightmap chunk only depend on the surface of the chunk + its direct neighbor chunks
 * (neighbor columns, chunk border strips, slope normals: max. 2 voxels beyond the chunk), the LOD and the chunk y
 * (the positions are absolute). maps[0] always contains the neighbors of the near area
 * (only cut at the map borders, which are the same for every build).
 *
 * @param const VoxelWorldNearMeshBuild*    build   Build
 * @param v3_int32                          chunk   Chunk coordinate
 *
 * @return uint64 Cache key (!= 0)
 */
static inline
uint64 voxel_world_near_heightmap_key(const VoxelWorldNearMeshBuild* const build, v3_int32 chunk) NO_EXCEPT
{
    uint64 parts[10];
    int32 i = 0;

    for (int32 dz = -1; dz <= 1; ++dz) {
        for (int32 dx = -1; dx <= 1; ++dx) {
            const int32 tx = chunk.x - build->cx0 + dx;
            const int32 tz = chunk.z - build->cz0 + dz;

            parts[i++] = (uint32) tx < (uint32) build->tiles_x && (uint32) tz < (uint32) build->tiles_z
                ? build->tile_hashes[tz * build->tiles_x + tx]
                : 0;
        }
    }

    parts[i] = (uint64) build->lod | ((uint64) (uint32) chunk.y << 8);

    // Own seed: never equal to a voxel key by construction (both are hashes, the seed separates them further)
    const uint64 key = hash_murmur3_64(parts, sizeof(parts), 0x4845494748544D41ULL);

    return key ? key : 1;
}

/**
 * Copies the faces of a chunk from the previous build if they are unchanged (same cache key)
 *
 * The previous buffer is used by the render thread: only the faces of its build + the cache entries are read,
 * the render thread only appends patch faces behind them and changes the instance ranges of its chunks.
 *
 * @param VoxelWorldNearMeshBuild*  build           Build
 * @param VoxelWorldNearChunk*      near_chunk      Chunk of the build
 * @param v3_int32                  chunk           Chunk coordinate
 * @param uint64                    key             Cache key of the chunk (!= 0)
 * @param uint32                    direct_offset   Direct mode: next free face of the buffer, 0xFFFFFFFF = parallel mode
 *
 * @return bool false if the chunk has to be meshed
 */
static inline
bool voxel_world_near_reuse(
    VoxelWorldNearMeshBuild* const __restrict build,
    VoxelWorldNearChunk* const __restrict near_chunk,
    v3_int32 chunk,
    uint64 key,
    uint32 direct_offset
) NO_EXCEPT
{
    const VoxelWorldNearBuffer* const previous = build->previous;
    if (!previous) {
        return false;
    }

    const int32 index = voxel_world_near_chunk_find(previous, chunk);
    if (index < 0 || previous->chunks[index].cache_key != key) {
        return false;
    }

    const VoxelWorldNearChunk* const source = &previous->chunks[index];
    const uint32 count = source->cache_count;

    uint32 offset;
    if (direct_offset != 0xFFFFFFFF) {
        // Direct mode: doesn't fit -> meshed (the mesh path handles the fallback)
        offset = direct_offset;
        if (offset + count > VOXEL_WORLD_NEAR_CAPACITY) {
            return false;
        }

        build->offset.store(offset + count);
    } else {
        offset = build->offset.fetch_add(count);
        if (offset + count > VOXEL_WORLD_NEAR_CAPACITY) {
            // Not enough memory -> the static LOD is used for this chunk (same as a meshed chunk)
            return true;
        }
    }

    const uint32* const faces = previous->instances + (size_t) source->cache_offset * VOXEL_INSTANCE_UINT32;
    memcpy(build->buf->instances + (size_t) offset * VOXEL_INSTANCE_UINT32, faces, VOXEL_INSTANCE_SIZE * count);

    // The faces per direction (the patches may have changed the counts of the previous chunk)
    memset(near_chunk->face_count, 0, sizeof(near_chunk->face_count));
    for (uint32 i = 0; i < count; ++i) {
        ++near_chunk->face_count[voxel_world_instance_face(faces + (size_t) i * VOXEL_INSTANCE_UINT32)];
    }

    near_chunk->instance_offset = offset;
    near_chunk->instance_count = count;
    voxel_world_near_cache_set(near_chunk, key, offset, count);
    near_chunk->reuse_offset = source->cache_offset;
    build->reused.fetch_add(1, memory_order_relaxed);

    return true;
}

/**
 * Meshes one chunk of the near area: into out (scratch block) or, with out = NULL, directly into the buffer
 *
 * @param VoxelWorldNearMeshBuild*  build           Build
 * @param int32                     index           Chunk index in buf->chunks
 * @param int32                     column_index    Near column of the chunk
 * @param uint32*                   out             Scratch block (NULL = directly into the buffer, single threaded only)
 * @param uint32                    capacity        Faces of the scratch block
 *
 * @return bool false if the chunk has more faces than the scratch block
 */
static inline
bool voxel_world_near_mesh_chunk(
    VoxelWorldNearMeshBuild* const build,
    int32 index,
    int32 column_index,
    uint32* out,
    uint32 capacity
) NO_EXCEPT
{
    VoxelWorldNearBuffer* const buf = build->buf;
    VoxelWorldNearChunk* const near_chunk = &buf->chunks[index];

    // Chunk coordinate from the column of the chunk
    const VoxelWorldNearColumn* const column = &buf->columns[column_index];
    const v3_int32 chunk = {
        build->center.x - VOXEL_WORLD_NEAR_RADIUS + column_index % VOXEL_WORLD_NEAR_DIM,
        column->y0 + (index - column->first),
        build->center.z - VOXEL_WORLD_NEAR_RADIUS + column_index / VOXEL_WORLD_NEAR_DIM
    };

    // Direct mode: the remaining capacity of the buffer
    const bool direct = out == NULL;
    uint32 direct_offset = 0;
    if (direct) {
        direct_offset = build->offset.load();
        if (direct_offset >= VOXEL_WORLD_NEAR_CAPACITY) {
            return true;
        }

        out = buf->instances + (size_t) direct_offset * VOXEL_INSTANCE_UINT32;
        capacity = VOXEL_WORLD_NEAR_CAPACITY - direct_offset;
    }

    uint32 count = 0xFFFFFFFF;

    // Cache key of the faces (0 = not cacheable): unchanged since the previous build -> its faces are copied
    uint64 key = 0;
    const uint32 reuse_offset = direct ? direct_offset : 0xFFFFFFFF;

    // LOD 0: the voxel data itself
    if (build->lod == 0 && build->mesh) {
        key = build->mesh_key ? build->mesh_key(build->mesh_user, chunk) : 0;
        if (key && voxel_world_near_reuse(build, near_chunk, chunk, key, reuse_offset)) {
            return true;
        }

        count = build->mesh(build->mesh_user, chunk, out, capacity, near_chunk->face_count);

        // The voxels exist but the block is too small
        if (count == 0xFFFFFFFF && !direct) {
            const uint32 needed = build->mesh(build->mesh_user, chunk, NULL, 0, NULL);
            if (needed != 0xFFFFFFFF) {
                return false;
            }
        }
    }

    // Heightmap (LOD 1, chunks outside of the voxel cache)
    if (count == 0xFFFFFFFF) {
        key = voxel_world_near_heightmap_key(build, chunk);
        if (voxel_world_near_reuse(build, near_chunk, chunk, key, reuse_offset)) {
            return true;
        }

        const VoxelWorldHeightmap* const map = &build->maps[build->lod];
        const int32 lx = chunk.x - build->cx0;
        const int32 lz = chunk.z - build->cz0;

        VoxelWorldColumn columns[CHUNK_SIZE * CHUNK_SIZE];
        voxel_world_chunk_columns(map, lx, lz, columns);

        VoxelWorldCanopy canopy;
        const bool has_canopy = voxel_world_canopy_find(
            &canopy, map->fine,
            voxel_surface_gap_page(build->gaps, chunk.x - build->world_origin.x, chunk.z - build->world_origin.z),
            lx, lz, map->scale
        );

        // Single pass: written up to the capacity, larger chunks are only counted
        count = voxel_world_chunk_build_columns(
            map,
            columns,
            has_canopy ? &canopy : NULL,
            lx,
            chunk.y,
            lz,
            out,
            near_chunk->face_count,
            capacity
        );
        if (count > capacity) {
            // No faces for this chunk (yet)
            memset(near_chunk->face_count, 0, sizeof(near_chunk->face_count));

            // Direct: no memory left -> the static LOD is used for this chunk, otherwise meshed again directly
            return direct;
        }
    }

    build->meshed.fetch_add(1, memory_order_relaxed);

    if (direct) {
        near_chunk->instance_offset = direct_offset;
        near_chunk->instance_count = count;
        build->offset.store(direct_offset + count);
        voxel_world_near_cache_set(near_chunk, key, direct_offset, count);

        return true;
    }

    // Reserve the range in the buffer
    const uint32 offset = build->offset.fetch_add(count);
    if (offset + count > VOXEL_WORLD_NEAR_CAPACITY) {
        // Not enough memory -> the static LOD is used for this chunk
        return true;
    }

    memcpy(buf->instances + (size_t) offset * VOXEL_INSTANCE_UINT32, out, VOXEL_INSTANCE_SIZE * count);
    near_chunk->instance_offset = offset;
    near_chunk->instance_count = count;
    voxel_world_near_cache_set(near_chunk, key, offset, count);

    return true;
}

// Work item: all chunks of one near column (index into build->columns)
static
void voxel_world_near_mesh_work(void* arg, int32 index) NO_EXCEPT
{
    VoxelWorldNearMeshBuild* const build = (VoxelWorldNearMeshBuild *) arg;
    const int32 column_index = build->columns[index];
    const VoxelWorldNearColumn* const column = &build->buf->columns[column_index];

    // Claim a scratch block (at most one per running work item)
    int32 block = -1;
    while (block < 0) {
        for (int32 b = 0; b < VOXEL_WORLD_NEAR_MESH_BLOCKS; ++b) {
            uint32 expected = 0;
            if (build->block_used[b].compare_exchange_strong(expected, 1)) {
                block = b;
                break;
            }
        }
    }

    uint32* const out = build->blocks + (size_t) block * VOXEL_WORLD_NEAR_MESH_BLOCK_FACES * VOXEL_INSTANCE_UINT32;

    for (int32 i = 0; i < column->count; ++i) {
        const int32 chunk_index = column->first + i;

        if (!voxel_world_near_mesh_chunk(build, chunk_index, column_index, out, VOXEL_WORLD_NEAR_MESH_BLOCK_FACES)) {
            const int32 r = build->retry_count.fetch_add(1);
            if (r < VOXEL_WORLD_NEAR_RETRY_MAX) {
                build->retry[r][0] = chunk_index;
                build->retry[r][1] = column_index;
            }
        }
    }

    build->block_used[block].store(0, memory_order_release);
}

/**
 * Generates the dynamic LODs for all chunks around buf->center
 *
 * The LOD 0 chunks are meshed from the voxels (mesh callback, chunks outside of the voxel cache use the
 * heightmap), the LOD 1 chunks from the surface (a coarse LOD only needs the highest voxel per column).
 * Chunks whose cache key didn't change since the previous build copy their faces from it: voxel chunks
 * (VoxelWorldVoxelKeyFunc) + heightmap chunks (surface of the chunk + its neighbors, LOD, y). Moving the center
 * only meshes the chunks that entered the area or changed their LOD + the modified ones.
 * Only the chunks of a column that can contain faces are created (sparse in y).
 * scratch needs to be aligned to 64 bytes and of size voxel_world_near_scratch_size().
 *
 * @param VoxelWorldNearBuffer*    buf             Near buffer
 * @param v3_int32                  world_origin    World origin in chunks
 * @param const int16*              surface_heights Surface heights of the whole map
 * @param const uint8*              surface_types   Surface types of the whole map
 * @param const VoxelSurfaceGaps*  gaps            Gaps of the surface
 * @param int32                     surface_min_x   Voxel coordinate of surface_heights[0]
 * @param int32                     surface_min_z   Voxel coordinate of surface_heights[0]
 * @param int32                     surface_width   Row stride of the surface (= window width in voxels)
 * @param int32                     surface_depth   Rows of the surface (= window depth in voxels)
 * @param const int16*              base_heights    Base terrain heights of the whole map (same layout, NULL = no liquids)
 * @param const uint16*             base_liquids    Liquids of the whole map (same layout)
 * @param VoxelWorldVoxelMeshFunc  mesh            LOD 0 mesh callback (NULL = heightmap only)
 * @param VoxelWorldVoxelKeyFunc   mesh_key        LOD 0 mesh cache key callback (NULL = no reuse)
 * @param void*                     mesh_user       Callback data
 * @param int32                     mesh_radius_y   Vertical radius (chunks) of the voxel cache around buf->center.y
 * @param const VoxelWorldNearBuffer* previous     Previous build (the other buffer while the render thread uses it,
 *                                                  NULL = none): unchanged LOD 0 chunks copy their faces from it
 * @param byte*                     scratch         Scratch memory
 * @param VoxelWorldParallelFunc    parallel        Parallel loop (NULL = serial)
 * @param void*                     parallel_user   User data of the parallel loop
 * @param int32                     steps           Runtime SIMD step size (VoxelStore::simd_steps)
 *
 * @return void
 */
inline
void voxel_world_near_build(
    VoxelWorldNearBuffer* const __restrict buf,
    v3_int32 world_origin,
    const int16* const __restrict surface_heights,
    const uint8* const __restrict surface_types,
    const VoxelSurfaceGaps* const __restrict gaps,
    int32 surface_min_x, int32 surface_min_z,
    int32 surface_width, int32 surface_depth,
    const int16* const __restrict base_heights,
    const uint16* const __restrict base_liquids,
    VoxelWorldVoxelMeshFunc mesh,
    VoxelWorldVoxelKeyFunc mesh_key,
    void* mesh_user,
    int32 mesh_radius_y,
    const VoxelWorldNearBuffer* const __restrict previous,
    byte* __restrict scratch,
    VoxelWorldParallelFunc parallel = NULL,
    void* parallel_user = NULL,
    int32 steps = 16
) NO_EXCEPT
{
    const v3_int32 center = buf->center;

    // Chunk range of the heightmaps, includes the neighbors of the near area
    const int32 cx0 = oms_max(center.x - VOXEL_WORLD_NEAR_RADIUS - 1, world_origin.x);
    const int32 cz0 = oms_max(center.z - VOXEL_WORLD_NEAR_RADIUS - 1, world_origin.z);
    const int32 chunks_x = surface_width / CHUNK_SIZE;
    const int32 chunks_z = surface_depth / CHUNK_SIZE;
    const int32 cx1 = oms_min(center.x + VOXEL_WORLD_NEAR_RADIUS + 1, world_origin.x + chunks_x - 1);
    const int32 cz1 = oms_min(center.z + VOXEL_WORLD_NEAR_RADIUS + 1, world_origin.z + chunks_z - 1);

    VoxelWorldHeightmap maps[VOXEL_WORLD_STATIC_LOD_MIN];

    VoxelWorldHeightmap* const fine = &maps[0];
    fine->min_x = cx0 * CHUNK_SIZE;
    fine->min_z = cz0 * CHUNK_SIZE;
    fine->width = oms_max(cx1 - cx0 + 1, 0) * CHUNK_SIZE;
    fine->depth = oms_max(cz1 - cz0 + 1, 0) * CHUNK_SIZE;
    fine->scale = 1;
    fine->max_height = VOXEL_WORLD_MAX_HEIGHT;
    fine->heights = (int16 *) scratch;
    scratch += ALIGN_UP(sizeof(int16) * fine->width * fine->depth, 64);
    fine->types = (uint8 *) scratch;
    scratch += ALIGN_UP(sizeof(uint8) * fine->width * fine->depth, 64);
    fine->fine = fine;
    fine->border_x = NULL;
    fine->border_z = NULL;

    voxel_world_heightmap_from_surface(
        fine,
        surface_heights,
        surface_types,
        surface_min_x,
        surface_min_z,
        surface_width
    );

    // Surface heightmap for the terrain shadows
    ASSERT_TRUE(fine->width <= VOXEL_WORLD_NEAR_SURFACE_DIM && fine->depth <= VOXEL_WORLD_NEAR_SURFACE_DIM);
    buf->surface_min_x = fine->min_x;
    buf->surface_min_z = fine->min_z;
    buf->surface_width = fine->width;
    buf->surface_depth = fine->depth;
    voxel_world_surface_copy(buf->surface, fine->heights, fine->width * fine->depth, steps);
    ++buf->surface_version;

    // The crowns are part of the shadows, but the LODs draw them separately
    for (int32 cz = cz0; cz <= cz1; ++cz)
    for (int32 cx = cx0; cx <= cx1; ++cx) {
        const uint32* const page = voxel_surface_gap_page(gaps, cx - world_origin.x, cz - world_origin.z);
        if (page) {
            const size_t offset = (size_t) (cz - cz0) * CHUNK_SIZE * fine->width + (size_t) (cx - cx0) * CHUNK_SIZE;
            voxel_surface_gap_ground(page, fine->heights + offset, fine->types + offset, fine->width);
        }
    }

    // Liquids of the same columns (absolute surface + kind for the renderer)
    int32 fluid_rect[4] = { fine->width, fine->depth, 0, 0 };
    bool has_ice = false;
    for (int32 z = 0; z < fine->depth; ++z) {
        uint16* const out = &buf->liquid[(size_t) z * fine->width * 2];
        if (!base_liquids) {
            memset(out, 0, 2 * sizeof(uint16) * fine->width);

            continue;
        }

        const size_t src = (size_t) (fine->min_z + z - surface_min_z) * surface_width + (fine->min_x - surface_min_x);
        voxel_liquid_levels(out, base_heights + src, base_liquids + src, fine->width, steps);

        for (int32 x = 0; x < fine->width; ++x) {
            const int32 kind = out[x * 2 + 1];
            if (kind == VOXEL_LIQUID_NONE) {
                continue;
            }

            if (!voxel_liquid_is_fluid(kind)) {
                has_ice = true;

                continue;
            }

            fluid_rect[0] = oms_min(fluid_rect[0], x);
            fluid_rect[1] = oms_min(fluid_rect[1], z);
            fluid_rect[2] = oms_max(fluid_rect[2], x + 1);
            fluid_rect[3] = z + 1;
        }
    }
    memcpy(buf->fluid_rect, fluid_rect, sizeof(buf->fluid_rect));
    buf->has_ice = has_ice;

    for (int32 lod = 1; lod < VOXEL_WORLD_STATIC_LOD_MIN; ++lod) {
        VoxelWorldHeightmap* const map = &maps[lod];
        map->scale = 1 << lod;
        map->fine = fine;
        map->border_x = NULL;
        map->border_z = NULL;
        map->heights = (int16 *) scratch;
        scratch += ALIGN_UP(sizeof(int16) * (fine->width >> lod) * (fine->depth >> lod), 64);
        map->types = (uint8 *) scratch;
        scratch += ALIGN_UP(sizeof(uint8) * (fine->width >> lod) * (fine->depth >> lod), 64);
        voxel_world_heightmap_downsample(map, &maps[lod - 1], steps);
    }

    // Find the chunk range of every column
    buf->chunk_count = 0;
    for (int32 z = 0; z < VOXEL_WORLD_NEAR_DIM; ++z) {
        for (int32 x = 0; x < VOXEL_WORLD_NEAR_DIM; ++x) {
            VoxelWorldNearColumn* const column = &buf->columns[z * VOXEL_WORLD_NEAR_DIM + x];
            column->first = buf->chunk_count;
            column->y0 = 0;
            column->count = 0;

            const v3_int32 chunk = {
                center.x - VOXEL_WORLD_NEAR_RADIUS + x,
                0,
                center.z - VOXEL_WORLD_NEAR_RADIUS + z
            };

            // Outside of the map
            if (chunk.x < world_origin.x || chunk.x >= world_origin.x + chunks_x
                || chunk.z < world_origin.z || chunk.z >= world_origin.z + chunks_z
            ) {
                continue;
            }

            int32 lo, hi;
            voxel_world_column_range(fine, (chunk.x - cx0) * CHUNK_SIZE, (chunk.z - cz0) * CHUNK_SIZE, &lo, &hi, steps);
            hi = oms_max(hi, voxel_world_canopy_top(
                fine, voxel_surface_gap_page(gaps, chunk.x - world_origin.x, chunk.z - world_origin.z),
                chunk.x - cx0, chunk.z - cz0
            ));

            int32 y0 = hi < 0 ? 0x7FFFFFFF : lo / CHUNK_SIZE;
            int32 y1 = hi < 0 ? -1 : hi / CHUNK_SIZE;

            // The voxel meshed chunks can have faces outside of the surface range (caves, overhangs)
            if (mesh && voxel_world_lod_get(chunk, center, buf->lod_distance) == 0) {
                y0 = oms_min(y0, center.y - mesh_radius_y);
                y1 = oms_max(y1, center.y + mesh_radius_y);
            }

            y0 = oms_max(y0, world_origin.y);
            y1 = oms_min(y1, world_origin.y + VOXEL_WORLD_CHUNKS_Y - 1);

            const int32 count = y1 - y0 + 1;
            if (count <= 0 || count > 0x7FFF || buf->chunk_count + count > VOXEL_WORLD_NEAR_CHUNK_MAX) {
                // Not enough memory -> the static LOD is used for this column
                continue;
            }

            column->y0 = (int16) y0;
            column->count = (int16) count;
            buf->chunk_count += count;

            for (int32 i = 0; i < count; ++i) {
                buf->chunks[column->first + i].instance_offset = VOXEL_WORLD_NEAR_NONE;
                buf->chunks[column->first + i].instance_count = 0;
                memset(buf->chunks[column->first + i].face_count, 0, sizeof(buf->chunks[0].face_count));
                voxel_world_near_cache_set(&buf->chunks[column->first + i], 0, 0, 0);
            }
        }
    }

    // The faces are grouped by LOD (all LOD 0 columns first) and the columns of a LOD are meshed in parallel
    // (every column meshes into a scratch block, then reserves its range in the buffer)
    VoxelWorldNearMeshBuild build;
    build.buf = buf;
    build.maps = maps;
    build.center = center;
    build.cx0 = cx0;
    build.cz0 = cz0;
    build.gaps = gaps;
    build.world_origin = world_origin;
    build.mesh = mesh;
    build.mesh_key = mesh_key;
    build.mesh_user = mesh_user;
    // The faces are in window coordinates -> only reused within the same map window
    build.previous = previous
        && previous != buf
        && previous->window_x == buf->window_x
        && previous->window_z == buf->window_z
        ? previous
        : NULL;
    build.meshed.store(0);
    build.reused.store(0);
    build.blocks = (uint32 *) scratch;
    scratch += ALIGN_UP(VOXEL_INSTANCE_SIZE * VOXEL_WORLD_NEAR_MESH_BLOCK_FACES * VOXEL_WORLD_NEAR_MESH_BLOCKS, 64);

    // Surface hash per chunk tile (heights + types + gaps)
    uint64* const tile_hashes = (uint64 *) scratch;
    build.tile_hashes = tile_hashes;
    build.tiles_x = fine->width / CHUNK_SIZE;
    build.tiles_z = fine->depth / CHUNK_SIZE;
    ASSERT_TRUE(build.tiles_x <= VOXEL_WORLD_NEAR_DIM + 2 && build.tiles_z <= VOXEL_WORLD_NEAR_DIM + 2);

    for (int32 tz = 0; tz < build.tiles_z; ++tz) {
        for (int32 tx = 0; tx < build.tiles_x; ++tx) {
            uint64 hash = 0;
            for (int32 z = 0; z < CHUNK_SIZE; ++z) {
                const size_t row = (size_t) (tz * CHUNK_SIZE + z) * fine->width + tx * CHUNK_SIZE;
                hash = hash_murmur3_64(fine->heights + row, sizeof(int16) * CHUNK_SIZE, hash);
                hash = hash_murmur3_64(fine->types + row, sizeof(uint8) * CHUNK_SIZE, hash);
            }

            const uint32* const page = voxel_surface_gap_page(
                gaps,
                cx0 + tx - world_origin.x,
                cz0 + tz - world_origin.z
            );
            if (page) {
                hash = hash_murmur3_64(page, sizeof(uint32) * VOXEL_SURFACE_GAP_COLUMNS, hash);
            }

            tile_hashes[tz * build.tiles_x + tx] = hash;
        }
    }

    build.offset.store(0);
    build.retry_count.store(0);
    for (int32 i = 0; i < VOXEL_WORLD_NEAR_MESH_BLOCKS; ++i) {
        build.block_used[i].store(0);
    }

    for (int32 lod = 0; lod < VOXEL_WORLD_STATIC_LOD_MIN; ++lod) {
        // Columns of this LOD
        build.lod = lod;
        build.column_count = 0;
        for (int32 z = 0; z < VOXEL_WORLD_NEAR_DIM; ++z) {
            for (int32 x = 0; x < VOXEL_WORLD_NEAR_DIM; ++x) {
                if (!buf->columns[z * VOXEL_WORLD_NEAR_DIM + x].count
                    || voxel_world_lod_get(
                        {center.x - VOXEL_WORLD_NEAR_RADIUS + x, 0, center.z - VOXEL_WORLD_NEAR_RADIUS + z},
                        center,
                        buf->lod_distance
                    ) != lod
                ) {
                    continue;
                }

                build.columns[build.column_count++] = z * VOXEL_WORLD_NEAR_DIM + x;
            }
        }

        voxel_world_parallel(parallel, parallel_user, voxel_world_near_mesh_work, &build, build.column_count);

        // Chunks with more faces than a scratch block: meshed directly into the buffer (single threaded)
        const int32 retry_count = oms_min(build.retry_count.load(), (int32) VOXEL_WORLD_NEAR_RETRY_MAX);
        for (int32 r = 0; r < retry_count; ++r) {
            voxel_world_near_mesh_chunk(&build, build.retry[r][0], build.retry[r][1], NULL, 0);
        }

        build.retry_count.store(0);
    }

    uint32 offset = oms_min(build.offset.load(), (uint32) VOXEL_WORLD_NEAR_CAPACITY);
    buf->instance_count = offset;
    buf->mesh_meshed = build.meshed.load();
    buf->mesh_reused = build.reused.load();
    buf->reuse_source = build.previous;
    buf->reuse_generation = build.previous ? build.previous->generation : 0;
    ++buf->generation;
}

/**
 * Applies a patch to a near buffer (render thread): the faces are appended behind the existing faces
 *
 * @param VoxelWorldNearBuffer*         buf     Near buffer (must be the patch target)
 * @param const VoxelWorldNearPatch*    patch   Patch
 * @param uint32*                       first   First appended face (output, for the gpu upload)
 * @param int32*                        dirty   Changed surface cells (output, NULL = not needed): x0, z0, x1, z1
 *                                              (exclusive, surface coordinates), empty = x0 >= x1, the liquids don't change
 *
 * @return bool false if the buffer is full or the chunk is not part of the near area
 */
inline
bool voxel_world_near_patch_apply(
    VoxelWorldNearBuffer* const __restrict buf,
    const VoxelWorldNearPatch* const __restrict patch,
    uint32* const __restrict first,
    int32* const __restrict dirty = NULL
) NO_EXCEPT
{
    const int32 index = voxel_world_near_chunk_find(buf, patch->chunk);
    if (index < 0 || buf->instance_count + patch->instance_count > VOXEL_WORLD_NEAR_CAPACITY) {
        return false;
    }

    *first = buf->instance_count;
    memcpy(
        buf->instances + buf->instance_count * VOXEL_INSTANCE_UINT32,
        patch->instances,
        patch->instance_count * VOXEL_INSTANCE_SIZE
    );

    VoxelWorldNearChunk* const chunk = &buf->chunks[index];
    chunk->instance_offset = buf->instance_count;
    chunk->instance_count = patch->instance_count;
    memcpy(chunk->face_count, patch->face_count, sizeof(chunk->face_count));

    buf->instance_count += patch->instance_count;

    // Surface of the chunk column (shadows + grass)
    int32 x0 = CHUNK_SIZE;
    int32 z0 = CHUNK_SIZE;
    int32 x1 = 0;
    int32 z1 = 0;
    for (int32 z = 0; z < CHUNK_SIZE; ++z) {
        const int32 sz = patch->chunk.z * CHUNK_SIZE + z - buf->surface_min_z;
        if ((uint32) sz >= (uint32) buf->surface_depth) {
            continue;
        }

        for (int32 x = 0; x < CHUNK_SIZE; ++x) {
            const int32 sx = patch->chunk.x * CHUNK_SIZE + x - buf->surface_min_x;
            if ((uint32) sx >= (uint32) buf->surface_width) {
                continue;
            }

            uint16* const dst = &buf->surface[sz * buf->surface_width + sx];
            if (*dst != patch->surface[z * CHUNK_SIZE + x]) {
                *dst = patch->surface[z * CHUNK_SIZE + x];
                x0 = oms_min(x0, x);
                x1 = oms_max(x1, x + 1);
                z0 = oms_min(z0, z);
                z1 = z + 1;
            }
        }
    }

    if (x0 < x1) {
        ++buf->surface_version;
    }

    if (dirty) {
        const int32 ox = patch->chunk.x * CHUNK_SIZE - buf->surface_min_x;
        const int32 oz = patch->chunk.z * CHUNK_SIZE - buf->surface_min_z;
        dirty[0] = ox + x0;
        dirty[1] = oz + z0;
        dirty[2] = ox + x1;
        dirty[3] = oz + z1;
    }

    return true;
}

// Static LODs (whole map)
////////////////////////////////////////

// Max. chunks of the static LODs per chunk column of the window (sparse in y, 16 x 128 x 128 = 256 K for the max. window)
#define VOXEL_WORLD_STATIC_CHUNKS_PER_COLUMN 16

/**
 * Max. chunks of the static LODs of a window
 *
 * @param const VoxelWindowSize* size Map window
 *
 * @return int32
 */
FORCE_INLINE
int32 voxel_world_static_chunk_max(const VoxelWindowSize* const size) NO_EXCEPT
{
    return VOXEL_WORLD_STATIC_CHUNKS_PER_COLUMN * size->chunks_x * size->chunks_z;
}

/**
 * Returns the scratch memory of voxel_world_static_build()
 *
 * @param const VoxelWindowSize* size Map window
 *
 * @return size_t
 */
FORCE_INLINE
size_t voxel_world_static_scratch_size(const VoxelWindowSize* const size) NO_EXCEPT
{
    CONSTEXPR int32 STATIC_LOD_COUNT = VOXEL_WORLD_LOD_COUNT - VOXEL_WORLD_STATIC_LOD_MIN;
    const size_t chunk_count = voxel_world_static_chunk_max(size);

    size_t total = 0;
    for (int32 lod = VOXEL_WORLD_STATIC_LOD_MIN; lod < VOXEL_WORLD_LOD_COUNT; ++lod) {
        const size_t columns = (size_t) (size->voxels_x >> lod) * (size->voxels_z >> lod);
        total += ALIGN_UP(sizeof(int16) * columns, 64) + ALIGN_UP(sizeof(uint8) * columns, 64);
    }

    // Prepared columns of all chunk columns per LOD
    for (int32 lod = VOXEL_WORLD_STATIC_LOD_MIN; lod < VOXEL_WORLD_LOD_COUNT; ++lod) {
        total += ALIGN_UP(sizeof(VoxelWorldColumn) * (size->voxels_x >> lod) * (size->voxels_z >> lod), 64);
    }

    // Faces per chunk + LOD, chunk coordinates, y range per chunk column
    total += ALIGN_UP(sizeof(uint32) * chunk_count * STATIC_LOD_COUNT, 64);
    total += ALIGN_UP(sizeof(v3_int32) * chunk_count, 64);
    total += ALIGN_UP(sizeof(int32) * 2 * size->chunks_x * size->chunks_z, 64);

    // Candidate slot per chunk column
    total += ALIGN_UP(sizeof(int32) * size->chunks_x * size->chunks_z, 64);

    // Incremental build: rebuild flag per chunk column, candidate counts, source chunk per chunk,
    // chunks of the previous world per column
    total += ALIGN_UP(sizeof(bool) * size->chunks_x * size->chunks_z, 64);
    total += ALIGN_UP(sizeof(uint32) * chunk_count * STATIC_LOD_COUNT, 64);
    total += ALIGN_UP(sizeof(int32) * chunk_count, 64);
    total += ALIGN_UP(sizeof(int32) * (size->chunks_x * size->chunks_z + 1), 64);
    total += ALIGN_UP(sizeof(int32) * chunk_count, 64);

    // Temporary octree
    const int32 depth = chunk_octree_depth(oms_max(size->chunks_x, oms_max(VOXEL_WORLD_CHUNKS_Y, size->chunks_z)));
    total += ALIGN_UP(chunk_octree_memory_size(voxel_world_node_capacity((int32) chunk_count, depth)), 64);

    return total + 64;
}

// Regions of the incremental static build (= the map regions, VoxelWindowSize::regions_x/z)
#define VOXEL_WORLD_STATIC_REGION VOXEL_REGION_SIZE
#define VOXEL_WORLD_STATIC_REGION_COLUMNS (VOXEL_WORLD_STATIC_REGION * CHUNK_SIZE)

/**
 * State of the incremental static build
 *
 * A region is only built again if its surface or the surface of one of its 8 neighbors changed (side faces + LOD
 * borders read the neighbor columns) or it entered the window. All other regions copy their chunks + faces from the
 * previous world (positions moved to the new window). The previous world must stay alive during the build
 * (it is the published world, it is only released after a newer one was published).
 */
struct VoxelWorldStaticCache {
    // Previous result + its window (chunks), NULL = full build
    const VoxelWorldMesh* world;
    int32 window_x;
    int32 window_z;

    // Signature per region of the previous window (surface hash of the region + its neighbors)
    uint64 signatures[VOXEL_REGION_COUNT_MAX];

    // Build number of the last world (VoxelWorldMesh::serial)
    uint32 serial;

    // Statistics of the last build
    int32 regions_built;
    int32 regions_reused;
};

// Shared data of the parallel steps of voxel_world_static_build
struct VoxelWorldStaticBuild {
    // Map window of the surface
    VoxelWindowSize size;

    const VoxelWorldHeightmap* maps;
    const VoxelWorldHeightmap* fine;
    const VoxelSurfaceGaps* gaps;
    VoxelWorldColumn* const* lod_columns;
    int32* ranges;

    // Chunk columns that are built (NULL = all), the others are copied from the previous world
    const bool* rebuild;

    // Surface hash per region
    uint64* hashes;

    // Previous world: source chunk per new chunk (-1 = built) + chunk position shift [voxels]
    const VoxelWorldMesh* previous;
    const int32* sources;
    int32 shift_x;
    int32 shift_z;

    // Candidate chunks (every chunk in the y range of a chunk column): first slot per chunk column + face counts
    const int32* slots;
    uint32* counts;

    VoxelWorldMesh* world;
    int32 ordered_count;

    // Runtime SIMD step size
    int32 steps;
};

// Faces of this many chunks are built by one item of the parallel loop
#define VOXEL_WORLD_STATIC_BUILD_BLOCK 256

// Columns of one chunk row of one LOD (index = lod_index * CHUNKS_Z + cz)
static
void voxel_world_static_columns_work(void* arg, int32 index) NO_EXCEPT
{
    const VoxelWorldStaticBuild* const build = (const VoxelWorldStaticBuild *) arg;
    const int32 lod = VOXEL_WORLD_STATIC_LOD_MIN + index / build->size.chunks_z;
    const int32 cz = index % build->size.chunks_z;
    const int32 per_chunk = CHUNK_SIZE >> lod;

    for (int32 cx = 0; cx < build->size.chunks_x; ++cx) {
        if (build->rebuild && !build->rebuild[cz * build->size.chunks_x + cx]) {
            continue;
        }

        voxel_world_chunk_columns(
            &build->maps[lod], cx, cz,
            build->lod_columns[lod] + (size_t) (cz * build->size.chunks_x + cx) * per_chunk * per_chunk
        );
    }
}

// Chunk y range of one chunk row (index = cz)
static
void voxel_world_static_ranges_work(void* arg, int32 cz) NO_EXCEPT
{
    const VoxelWorldStaticBuild* const build = (const VoxelWorldStaticBuild *) arg;

    for (int32 cx = 0; cx < build->size.chunks_x; ++cx) {
        int32* const range = &build->ranges[(cz * build->size.chunks_x + cx) * 2];

        // Copied from the previous world: no candidates
        if (build->rebuild && !build->rebuild[cz * build->size.chunks_x + cx]) {
            range[0] = 0;
            range[1] = -1;

            continue;
        }

        int32 lo, hi;
        voxel_world_column_range(build->fine, cx * CHUNK_SIZE, cz * CHUNK_SIZE, &lo, &hi, build->steps);
        hi = oms_max(hi, voxel_world_canopy_top(build->fine, voxel_surface_gap_page(build->gaps, cx, cz), cx, cz));

        range[0] = hi < 0 ? 0 : lo / CHUNK_SIZE;
        range[1] = hi < 0 ? -1 : oms_min(hi / CHUNK_SIZE, VOXEL_WORLD_CHUNKS_Y - 1);
    }
}

// Face counts of the candidate chunks of one chunk row (index = cz)
static
void voxel_world_static_count_work(void* arg, int32 cz) NO_EXCEPT
{
    CONSTEXPR int32 LOD_MIN = VOXEL_WORLD_STATIC_LOD_MIN;
    CONSTEXPR int32 STATIC_LOD_COUNT = VOXEL_WORLD_LOD_COUNT - VOXEL_WORLD_STATIC_LOD_MIN;
    const VoxelWorldStaticBuild* const build = (const VoxelWorldStaticBuild *) arg;

    for (int32 cx = 0; cx < build->size.chunks_x; ++cx) {
        const int32 column = cz * build->size.chunks_x + cx;
        const int32* const range = &build->ranges[column * 2];
        const uint32* const gaps = range[0] <= range[1] ? voxel_surface_gap_page(build->gaps, cx, cz) : NULL;

        for (int32 i = 0; i < STATIC_LOD_COUNT; ++i) {
            const int32 per_chunk = CHUNK_SIZE >> (LOD_MIN + i);
            VoxelWorldCanopy canopy;
            const bool has_canopy = voxel_world_canopy_find(&canopy, build->fine, gaps, cx, cz, 1 << (LOD_MIN + i));

            for (int32 cy = range[0]; cy <= range[1]; ++cy) {
                build->counts[(size_t) (build->slots[column] + cy - range[0]) * STATIC_LOD_COUNT + i] = voxel_world_chunk_build_columns(
                    &build->maps[LOD_MIN + i],
                    build->lod_columns[LOD_MIN + i] + (size_t) column * per_chunk * per_chunk,
                    has_canopy ? &canopy : NULL,
                    cx,
                    cy,
                    cz,
                    NULL
                );
            }
        }
    }
}

// Faces of a block of chunks (in octree order) of one LOD (index = lod_index * blocks + block)
static
void voxel_world_static_faces_work(void* arg, int32 index) NO_EXCEPT
{
    const VoxelWorldStaticBuild* const build = (const VoxelWorldStaticBuild *) arg;
    VoxelWorldMesh* const world = build->world;

    const int32 blocks = (build->ordered_count + VOXEL_WORLD_STATIC_BUILD_BLOCK - 1) / VOXEL_WORLD_STATIC_BUILD_BLOCK;
    const int32 lod = VOXEL_WORLD_STATIC_LOD_MIN + index / blocks;
    const int32 start = (index % blocks) * VOXEL_WORLD_STATIC_BUILD_BLOCK;
    const int32 end = oms_min(start + VOXEL_WORLD_STATIC_BUILD_BLOCK, build->ordered_count);
    const int32 per_chunk = CHUNK_SIZE >> lod;

    for (int32 i = start; i < end; ++i) {
        const int32 chunk_index = world->query[i];
        VoxelWorldChunk* const chunk = &world->chunks[chunk_index];

        // Copied chunk: same faces, positions moved to the new window
        if (build->sources && build->sources[chunk_index] >= 0) {
            const VoxelWorldChunk* const source = &build->previous->chunks[build->sources[chunk_index]];
            const uint32* const in = build->previous->instances
                + (size_t) source->instance_offset[lod] * VOXEL_INSTANCE_UINT32;
            uint32* const out = world->instances + (size_t) chunk->instance_offset[lod] * VOXEL_INSTANCE_UINT32;
            const uint32 count = chunk->instance_count[lod];

            if (build->shift_x == 0 && build->shift_z == 0) {
                memcpy(out, in, VOXEL_INSTANCE_SIZE * count);
            } else {
                // Only the position changes (the shape normal + block size don't depend on the window)
                for (uint32 f = 0; f < count; ++f) {
                    const uint32* const face_in = in + f * VOXEL_INSTANCE_UINT32;
                    uint32* const face_out = out + f * VOXEL_INSTANCE_UINT32;

                    const uint32 v = face_in[0];
                    const int32 x = (((int32) (v << 19)) >> 19) + build->shift_x;
                    const int32 z = (((int32) (v << 6)) >> 19) + build->shift_z;
                    face_out[0] = (v & ~0x3FFFFFFU) | ((uint32) x & 0x1FFF) | (((uint32) z & 0x1FFF) << 13);
                    face_out[1] = face_in[1];
                    face_out[2] = face_in[2];
                }
            }

            memcpy(chunk->face_count[lod], source->face_count[lod], sizeof(chunk->face_count[lod]));

            continue;
        }

        const int32 cx = chunk->coord.x - build->size.origin_x;
        const int32 cz = chunk->coord.z - build->size.origin_z;

        VoxelWorldCanopy canopy;
        const bool has_canopy = voxel_world_canopy_find(
            &canopy, build->fine, voxel_surface_gap_page(build->gaps, cx, cz), cx, cz, 1 << lod
        );

        voxel_world_chunk_build_columns(
            &build->maps[lod],
            build->lod_columns[lod] + (size_t) (cz * build->size.chunks_x + cx) * per_chunk * per_chunk,
            has_canopy ? &canopy : NULL,
            cx, chunk->coord.y, cz,
            world->instances + (size_t) chunk->instance_offset[lod] * VOXEL_INSTANCE_UINT32,
            chunk->face_count[lod]
        );
    }
}

// Surface hash of one region (index = region of the window), 64 bit words, any change changes the hash
static
void voxel_world_static_hash_work(void* arg, int32 region) NO_EXCEPT
{
    const VoxelWorldStaticBuild* const build = (const VoxelWorldStaticBuild *) arg;
    const int32 x0 = (region % build->size.regions_x) * VOXEL_WORLD_STATIC_REGION_COLUMNS;
    const int32 z0 = (region / build->size.regions_x) * VOXEL_WORLD_STATIC_REGION_COLUMNS;
    const int16* const heights = build->fine->heights;
    const uint8* const types = build->fine->types;

    uint64 h = 0x9E3779B97F4A7C15ULL;
    for (int32 z = 0; z < VOXEL_WORLD_STATIC_REGION_COLUMNS; ++z) {
        const size_t row = (size_t) (z0 + z) * build->size.voxels_x + x0;

        // int16 heights: 4 per word, uint8 types: 8 per word (the row sizes are multiples of 8)
        for (int32 x = 0; x < VOXEL_WORLD_STATIC_REGION_COLUMNS; x += 4) {
            uint64 v;
            memcpy(&v, heights + row + x, sizeof(v));
            h = (h ^ v) * 0xFF51AFD7ED558CCDULL;
            h ^= h >> 32;
        }

        for (int32 x = 0; x < VOXEL_WORLD_STATIC_REGION_COLUMNS; x += 8) {
            uint64 v;
            memcpy(&v, types + row + x, sizeof(v));
            h = (h ^ v) * 0xC4CEB9FE1A85EC53ULL;
            h ^= h >> 29;
        }
    }

    for (int32 c = 0; c < VOXEL_WORLD_STATIC_REGION * VOXEL_WORLD_STATIC_REGION; ++c) {
        const uint32* const page = voxel_surface_gap_page(
            build->gaps,
            x0 / CHUNK_SIZE + c % VOXEL_WORLD_STATIC_REGION, z0 / CHUNK_SIZE + c / VOXEL_WORLD_STATIC_REGION
        );
        if (page) {
            h = hash_murmur3_64(page, sizeof(uint32) * VOXEL_SURFACE_GAP_COLUMNS, h + (uint64) c);
        }
    }

    build->hashes[region] = h;
}

/**
 * Memory of one static world of a budget (caller provided region of voxel_world_static_build())
 *
 * Upper bound of voxel_world_memory_size() for every map window up to VOXEL_WORLD_CHUNKS_MAX with at most
 * chunk_count chunks + instance_count faces.
 *
 * @param int32     chunk_count     Max. chunks (with faces)
 * @param uint32    instance_count  Max. faces of all static LODs
 *
 * @return size_t
 */
inline
size_t voxel_world_static_memory_size(int32 chunk_count, uint32 instance_count) NO_EXCEPT
{
    const VoxelWindowSize window_max = voxel_window_size(VOXEL_WORLD_CHUNKS_MAX);
    const int32 depth = chunk_octree_depth(oms_max(
        window_max.chunks_x,
        oms_max(VOXEL_WORLD_CHUNKS_Y, window_max.chunks_z)
    ));

    return voxel_world_memory_size(
        &window_max,
        chunk_count,
        instance_count,
        voxel_world_node_capacity(chunk_count, depth)
    );
}

/**
 * Builds the static LODs of the whole map window from the surface
 *
 * Only the chunks of a column that can contain faces are created (sparse in y).
 * The world is created in the caller provided memory (one block of voxel_world_memory_size()).
 *
 * @param const VoxelWindowSize*    size            Map window of the surface
 * @param const int16*              surface_heights Ground heights of the whole map (size->voxels_x x size->voxels_z,
 *                                                  the crowns are removed by voxel_surface_gap_ground())
 * @param const uint8*              surface_types   Ground types of the whole map
 * @param const VoxelSurfaceGaps*   gaps            Gaps of the surface
 * @param byte*                     memory          Memory of the world (64 byte aligned, must not be the memory of the cache world)
 * @param size_t                    capacity        Size of memory, e.g. from voxel_world_static_memory_size()
 * @param int32                     chunk_capacity  Max. chunks of the world (the renderers size their chunk arrays with it)
 * @param byte*                     scratch         Scratch memory (voxel_world_static_scratch_size(size), 64 byte aligned)
 * @param size_t*                   world_size      Used size of memory (output)
 * @param VoxelWorldParallelFunc    parallel        Parallel loop (NULL = serial), the result is the same
 * @param void*                     parallel_user   User data of the parallel loop
 * @param VoxelWorldStaticCache*    cache           Incremental build: previous result + region signatures (NULL = full build)
 * @param int32                     window_x        Map window of the surface (chunks, only used with a cache)
 * @param int32                     window_z        Map window of the surface (chunks, only used with a cache)
 * @param const uint16*             liquid          Liquids of the whole map per shadow cell (NULL = none)
 * @param int32                     steps           Runtime SIMD step size (VoxelStore::simd_steps)
 *
 * @return VoxelWorldMesh* NULL if the world doesn't fit into memory or has more than chunk_capacity chunks
 */
inline
VoxelWorldMesh* voxel_world_static_build(
    const VoxelWindowSize* const __restrict size,
    const int16* const __restrict surface_heights,
    const uint8* const __restrict surface_types,
    const VoxelSurfaceGaps* const __restrict gaps,
    byte* __restrict memory,
    size_t capacity,
    int32 chunk_capacity,
    byte* __restrict scratch,
    size_t* const __restrict world_size,
    VoxelWorldParallelFunc parallel = NULL,
    void* parallel_user = NULL,
    VoxelWorldStaticCache* cache = NULL,
    int32 window_x = 0,
    int32 window_z = 0,
    const uint16* const __restrict liquid = NULL,
    int32 steps = 16
) NO_EXCEPT
{
    CONSTEXPR int32 LOD_MIN = VOXEL_WORLD_STATIC_LOD_MIN;
    CONSTEXPR int32 STATIC_LOD_COUNT = VOXEL_WORLD_LOD_COUNT - VOXEL_WORLD_STATIC_LOD_MIN;
    const v3_int32 origin = { size->origin_x, VOXEL_WORLD_ORIGIN_Y, size->origin_z };
    const int32 chunk_max = voxel_world_static_chunk_max(size);

    // LOD 0 uses the surface itself as heightmap (no copy), the static LODs are downsampled
    VoxelWorldHeightmap fine;
    fine.min_x = origin.x * CHUNK_SIZE;
    fine.min_z = origin.z * CHUNK_SIZE;
    fine.width = size->voxels_x;
    fine.depth = size->voxels_z;
    fine.scale = 1;
    fine.max_height = VOXEL_WORLD_MAX_HEIGHT;
    fine.heights = (int16 *) surface_heights;
    fine.types = (uint8 *) surface_types;
    fine.fine = &fine;
    fine.border_x = NULL;
    fine.border_z = NULL;

    VoxelWorldHeightmap maps[VOXEL_WORLD_LOD_COUNT];
    for (int32 lod = LOD_MIN; lod < VOXEL_WORLD_LOD_COUNT; ++lod) {
        VoxelWorldHeightmap* const map = &maps[lod];
        const size_t columns = (size_t) (size->voxels_x >> lod) * (size->voxels_z >> lod);

        map->scale = 1 << lod;
        map->heights = (int16 *) scratch;
        scratch += ALIGN_UP(sizeof(int16) * columns, 64);
        map->types = (uint8 *) scratch;
        scratch += ALIGN_UP(sizeof(uint8) * columns, 64);
        map->border_x = NULL;
        map->border_z = NULL;

        voxel_world_heightmap_downsample(map, lod == LOD_MIN ? &fine : &maps[lod - 1], steps);

        // The LOD 0 columns along the chunk borders come from the surface
        map->fine = &fine;
    }

    VoxelWorldStaticBuild build = {};
    build.size = *size;
    build.steps = steps;
    build.maps = maps;
    build.fine = &fine;
    build.gaps = gaps;

    // Incremental build: which regions changed (incl. their neighbors) since the previous world?
    bool* const rebuild = (bool *) scratch;
    scratch += ALIGN_UP(sizeof(bool) * size->chunks_x * size->chunks_z, 64);

    bool reuse[VOXEL_REGION_COUNT_MAX] = {};
    uint64 signatures[VOXEL_REGION_COUNT_MAX];

    // A previous world of another window size can't be reused (other cells + regions)
    const VoxelWorldMesh* const previous = cache && cache->world && cache->world->window_size.chunks_x == size->chunks_x
        && cache->world->window_size.chunks_z == size->chunks_z
        ? cache->world
        : NULL;
    int32 reused_regions = 0;

    if (cache) {
        uint64 hashes[VOXEL_REGION_COUNT_MAX];
        build.hashes = hashes;
        voxel_world_parallel(parallel, parallel_user, voxel_world_static_hash_work, &build, size->region_count);
        build.hashes = NULL;

        for (int32 r = 0; r < size->region_count; ++r) {
            const int32 rx = r % size->regions_x;
            const int32 rz = r / size->regions_x;

            // Region + neighbors (outside of the window = constant, the border faces depend on it)
            uint64 s = hashes[r];
            for (int32 dz = -1; dz <= 1; ++dz) {
                for (int32 dx = -1; dx <= 1; ++dx) {
                    const int32 nx = rx + dx;
                    const int32 nz = rz + dz;
                    const uint64 n = (uint32) nx < (uint32) size->regions_x && (uint32) nz < (uint32) size->regions_z
                        ? hashes[nz * size->regions_x + nx]
                        : 0x5851F42D4C957F2DULL;

                    s = (s ^ (n + (uint64) ((dz + 1) * 3 + dx + 1))) * 0x9E3779B97F4A7C15ULL;
                    s ^= s >> 31;
                }
            }

            signatures[r] = s;

            // Same absolute region in the previous window with the same signature -> copy
            if (previous) {
                const int32 px = rx + (window_x - cache->window_x) / VOXEL_WORLD_STATIC_REGION;
                const int32 pz = rz + (window_z - cache->window_z) / VOXEL_WORLD_STATIC_REGION;
                const bool aligned = (window_x - cache->window_x) % VOXEL_WORLD_STATIC_REGION == 0
                    && (window_z - cache->window_z) % VOXEL_WORLD_STATIC_REGION == 0;

                if (aligned
                    && (uint32) px < (uint32) size->regions_x && (uint32) pz < (uint32) size->regions_z
                    && cache->signatures[pz * size->regions_x + px] == s
                ) {
                    reuse[r] = true;
                    ++reused_regions;
                }
            }
        }
    }

    for (int32 cz = 0; cz < size->chunks_z; ++cz) {
        for (int32 cx = 0; cx < size->chunks_x; ++cx) {
            rebuild[cz * size->chunks_x + cx] = !reuse[
                (cz / VOXEL_WORLD_STATIC_REGION) * size->regions_x + cx / VOXEL_WORLD_STATIC_REGION
            ];
        }
    }

    build.rebuild = reused_regions ? rebuild : NULL;

    // Columns of every chunk column per LOD: index = (cz * CHUNKS_X + cx) * per_chunk^2 + column
    VoxelWorldColumn* lod_columns[VOXEL_WORLD_LOD_COUNT] = {};
    for (int32 lod = LOD_MIN; lod < VOXEL_WORLD_LOD_COUNT; ++lod) {
        lod_columns[lod] = (VoxelWorldColumn *) scratch;
        scratch += ALIGN_UP(sizeof(VoxelWorldColumn) * (size->voxels_x >> lod) * (size->voxels_z >> lod), 64);
    }

    build.lod_columns = lod_columns;
    voxel_world_parallel(
        parallel,
        parallel_user,
        voxel_world_static_columns_work,
        &build,
        STATIC_LOD_COUNT * size->chunks_z
    );

    // Get the y range per chunk column to find the chunks that can contain faces
    uint32* const chunk_counts = (uint32 *) scratch;
    scratch += ALIGN_UP(sizeof(uint32) * chunk_max * STATIC_LOD_COUNT, 64);

    v3_int32* const coords = (v3_int32 *) scratch;
    scratch += ALIGN_UP(sizeof(v3_int32) * chunk_max, 64);

    int32* const ranges = (int32 *) scratch;
    scratch += ALIGN_UP(sizeof(int32) * 2 * size->chunks_x * size->chunks_z, 64);

    build.ranges = ranges;
    voxel_world_parallel(parallel, parallel_user, voxel_world_static_ranges_work, &build, size->chunks_z);

    // Candidate slots: first slot of every chunk column
    // Too many candidates: the ranges of the remaining chunk columns are emptied (not rendered)
    bool truncated = false;
    int32* const slots = (int32 *) scratch;
    scratch += ALIGN_UP(sizeof(int32) * size->chunks_x * size->chunks_z, 64);

    int32 candidate_count = 0;
    for (int32 column = 0; column < size->chunks_x * size->chunks_z; ++column) {
        int32* const range = &ranges[column * 2];
        const int32 count = range[1] - range[0] + 1;

        if (count > 0 && candidate_count + count > chunk_max) {
            range[1] = range[0] - 1;
            truncated = true;
        }

        slots[column] = candidate_count;
        candidate_count += oms_max(range[1] - range[0] + 1, 0);
    }

    // Count the visible faces per candidate chunk and LOD (own array, the compaction writes chunk_counts)
    uint32* const candidate_counts = (uint32 *) scratch;
    scratch += ALIGN_UP(sizeof(uint32) * chunk_max * STATIC_LOD_COUNT, 64);

    build.slots = slots;
    build.counts = candidate_counts;
    voxel_world_parallel(parallel, parallel_user, voxel_world_static_count_work, &build, size->chunks_z);

    // Chunks of the previous world per column of the new window (only reused columns, in y order)
    int32* const sources = (int32 *) scratch;
    scratch += ALIGN_UP(sizeof(int32) * chunk_max, 64);
    int32* const previous_first = (int32 *) scratch;
    scratch += ALIGN_UP(sizeof(int32) * (size->chunks_x * size->chunks_z + 1), 64);
    int32* const previous_list = (int32 *) scratch;
    scratch += ALIGN_UP(sizeof(int32) * chunk_max, 64);

    const int32 shift_cx = previous ? cache->window_x - window_x : 0;
    const int32 shift_cz = previous ? cache->window_z - window_z : 0;

    if (reused_regions) {
        memset(previous_first, 0, sizeof(int32) * (size->chunks_x * size->chunks_z + 1));

        // Count per new column (the chunks of the previous world are stored column by column, y ascending)
        for (int32 i = 0; i < previous->chunk_count && i < chunk_max; ++i) {
            const int32 cx = previous->chunks[i].coord.x - origin.x + shift_cx;
            const int32 cz = previous->chunks[i].coord.z - origin.z + shift_cz;
            if ((uint32) cx >= (uint32) size->chunks_x
                || (uint32) cz >= (uint32) size->chunks_z
                || rebuild[cz * size->chunks_x + cx]
            ) {
                continue;
            }

            ++previous_first[cz * size->chunks_x + cx + 1];
        }

        for (int32 c = 0; c < size->chunks_x * size->chunks_z; ++c) {
            previous_first[c + 1] += previous_first[c];
        }

        // Fill (previous_first[c] is advanced while filling and restored afterwards)
        for (int32 i = 0; i < previous->chunk_count && i < chunk_max; ++i) {
            const int32 cx = previous->chunks[i].coord.x - origin.x + shift_cx;
            const int32 cz = previous->chunks[i].coord.z - origin.z + shift_cz;
            if ((uint32) cx >= (uint32) size->chunks_x
                || (uint32) cz >= (uint32) size->chunks_z
                || rebuild[cz * size->chunks_x + cx]
            ) {
                continue;
            }

            previous_list[previous_first[cz * size->chunks_x + cx]++] = i;
        }

        for (int32 c = size->chunks_x * size->chunks_z; c > 0; --c) {
            previous_first[c] = previous_first[c - 1];
        }

        previous_first[0] = 0;
    }

    // Compaction: only chunks with faces are stored, reused columns take their chunks from the previous world
    int32 chunk_count = 0;
    uint32 instance_count = 0;

    for (int32 cz = 0; cz < size->chunks_z; ++cz) {
        for (int32 cx = 0; cx < size->chunks_x; ++cx) {
            const int32 column = cz * size->chunks_x + cx;

            if (reused_regions && !rebuild[column]) {
                for (int32 p = previous_first[column]; p < previous_first[column + 1]; ++p) {
                    if (chunk_count >= chunk_max) {
                        truncated = true;
                        break;
                    }

                    const VoxelWorldChunk* const source = &previous->chunks[previous_list[p]];
                    uint32* const counts = &chunk_counts[(size_t) chunk_count * STATIC_LOD_COUNT];

                    for (int32 i = 0; i < STATIC_LOD_COUNT; ++i) {
                        counts[i] = source->instance_count[LOD_MIN + i];
                        instance_count += counts[i];
                    }

                    sources[chunk_count] = previous_list[p];
                    coords[chunk_count++] = { source->coord.x + shift_cx, source->coord.y, source->coord.z + shift_cz };
                }

                continue;
            }

            const int32* const range = &ranges[column * 2];
            const int32 slot = slots[column];

            for (int32 cy = range[0]; cy <= range[1]; ++cy) {
                const uint32* const counts = &candidate_counts[(size_t) (slot + cy - range[0]) * STATIC_LOD_COUNT];

                uint32 total = 0;
                for (int32 i = 0; i < STATIC_LOD_COUNT; ++i) {
                    total += counts[i];
                }

                if (!total) {
                    continue;
                }

                if (chunk_count >= chunk_max) {
                    truncated = true;
                    break;
                }

                memcpy(
                    &chunk_counts[(size_t) chunk_count * STATIC_LOD_COUNT],
                    counts,
                    sizeof(uint32) * STATIC_LOD_COUNT
                );

                sources[chunk_count] = -1;
                coords[chunk_count++] = { origin.x + cx, cy, origin.z + cz };
                instance_count += total;
            }
        }
    }

    if (truncated) {
        LOG_1("[WARN] Static LODs: too many chunks, the rest of the window is not rendered");
    }

    // The final node count is unknown until all chunks are inserted, so build the octree in temporary memory
    const int32 depth = chunk_octree_depth(
        oms_max(size->chunks_x, oms_max(VOXEL_WORLD_CHUNKS_Y, size->chunks_z))
    );
    const int32 node_capacity_max = voxel_world_node_capacity(oms_max(chunk_count, 1), depth);

    ChunkOctree temp_octree;
    chunk_octree_init(&temp_octree, (ChunkOctreeNode *) scratch, node_capacity_max, origin, depth);

    for (int32 i = 0; i < chunk_count; ++i) {
        chunk_octree_insert(&temp_octree, coords[i].x, coords[i].y, coords[i].z, i);
    }

    // Now we know all counts and can reserve the world memory
    *world_size = voxel_world_memory_size(size, chunk_count, instance_count, temp_octree.node_count);
    if (*world_size > capacity || chunk_count > chunk_capacity) {
        return NULL;
    }

    VoxelWorldMesh* const world = voxel_world_init(
        memory,
        size,
        chunk_count,
        instance_count,
        origin,
        depth,
        temp_octree.node_count
    );
    memcpy(world->octree.nodes, temp_octree.nodes, sizeof(ChunkOctreeNode) * temp_octree.node_count);
    world->octree.node_count = temp_octree.node_count;

    // The octree doesn't change anymore -> queries can output whole nodes (e.g. completely visible ones)
    MAYBE_UNUSED const int32 leaf_count = chunk_octree_ranges_build(
        &world->octree,
        world->octree_ranges,
        world->octree_leaves
    );
    ASSERT_TRUE(leaf_count == chunk_count);

    // Surface heightmap of the whole map for the terrain shadows
    {
        const VoxelWorldHeightmap* const shadow_map = &maps[VOXEL_WORLD_SHADOW_LOD];
        static_assert(VOXEL_WORLD_SHADOW_LOD >= LOD_MIN);

        world->surface_max = voxel_world_surface_copy(
            world->surface,
            shadow_map->heights,
            voxel_world_shadow_width(size) * voxel_world_shadow_depth(size),
            steps
        );

        // The crowns are part of the shadows
        for (int32 c = 0; c < size->chunks_x * size->chunks_z; ++c) {
            const uint32* const page = voxel_surface_gap_page(gaps, c % size->chunks_x, c / size->chunks_x);
            if (!page) {
                continue;
            }

            const int32 x0 = c % size->chunks_x * CHUNK_SIZE;
            const int32 z0 = c / size->chunks_x * CHUNK_SIZE;
            for (int32 i = 0; i < VOXEL_SURFACE_GAP_COLUMNS; ++i) {
                if (!page[i]) {
                    continue;
                }

                const int32 x = x0 + i % CHUNK_SIZE;
                const int32 z = z0 + i / CHUNK_SIZE;
                const int32 top = surface_heights[(size_t) z * size->voxels_x + x]
                    + voxel_surface_gap_height(page[i]) + 1;
                uint16* const cell = &world->surface[
                    (size_t) (z >> VOXEL_WORLD_SHADOW_LOD) * voxel_world_shadow_width(size)
                        + (x >> VOXEL_WORLD_SHADOW_LOD)
                ];

                *cell = (uint16) oms_max((int32) *cell, top);
                world->surface_max = oms_max(world->surface_max, top);
            }
        }

        if (liquid) {
            const int32 cells = voxel_world_shadow_width(size) * voxel_world_shadow_depth(size);
            memcpy(world->liquid, liquid, 2 * sizeof(uint16) * cells);

            for (int32 i = 0; i < cells && !(world->has_fluid && world->has_ice); ++i) {
                const int32 kind = world->liquid[i * 2 + 1];
                world->has_fluid |= voxel_liquid_is_fluid(kind);
                world->has_ice |= kind == VOXEL_LIQUID_ICE;
            }
        }

        // Incremental uploads of the renderers: only the cells that differ from the previous world
        if (cache) {
            world->serial = ++cache->serial;
            if (!world->serial) {
                // Overflow, 0 = unknown
                world->serial = ++cache->serial;
            }
        }

        if (previous && previous->serial && world->serial) {
            world->surface_base_serial = previous->serial;
            voxel_world_surface_diff(world, previous, world->surface_dirty);
        }
    }

    // The chunk data has the same order as the octree insert
    for (int32 i = 0; i < chunk_count; ++i) {
        const uint32* const counts = &chunk_counts[i * STATIC_LOD_COUNT];

        VoxelWorldChunk* const chunk = &world->chunks[world->chunk_count++];
        chunk->coord = coords[i];

        for (int32 lod = 0; lod < VOXEL_WORLD_LOD_COUNT; ++lod) {
            chunk->instance_offset[lod] = 0;
            chunk->instance_count[lod] = lod < LOD_MIN ? 0 : counts[lod - LOD_MIN];
        }

        memset(chunk->face_count, 0, sizeof(chunk->face_count));
    }

    // The faces are grouped by LOD and in octree order inside of a LOD
    // This allows the renderer to merge neighboring chunks into one draw call
    const int32 ordered_count = chunk_octree_query(
        &world->octree,
        origin,
        {
            origin.x + size->chunks_x - 1,
            origin.y + VOXEL_WORLD_CHUNKS_Y - 1,
            origin.z + size->chunks_z - 1
        },
        world->query,
        world->chunk_count
    );
    ASSERT_TRUE(ordered_count == world->chunk_count);

    // Offsets first (prefix sum in octree order), then the faces in parallel
    uint32 offset = 0;
    for (int32 lod = LOD_MIN; lod < VOXEL_WORLD_LOD_COUNT; ++lod) {
        for (int32 i = 0; i < ordered_count; ++i) {
            VoxelWorldChunk* const chunk = &world->chunks[world->query[i]];
            chunk->instance_offset[lod] = offset;
            offset += chunk->instance_count[lod];
        }
    }

    build.world = world;
    build.ordered_count = ordered_count;
    build.previous = previous;
    build.sources = reused_regions ? sources : NULL;
    build.shift_x = shift_cx * CHUNK_SIZE;
    build.shift_z = shift_cz * CHUNK_SIZE;
    if (ordered_count) {
        const int32 blocks = (ordered_count + VOXEL_WORLD_STATIC_BUILD_BLOCK - 1) / VOXEL_WORLD_STATIC_BUILD_BLOCK;
        voxel_world_parallel(parallel, parallel_user, voxel_world_static_faces_work, &build, STATIC_LOD_COUNT * blocks);
    }

    // Spawn height at the map center (on top of crowns, the ground below them could be a trunk)
    const uint32* const center_gaps = voxel_surface_gap_page(gaps, size->chunks_x / 2, size->chunks_z / 2);
    const int32 center_top = surface_heights[(size->voxels_z / 2) * size->voxels_x + size->voxels_x / 2]
        + (center_gaps ? voxel_surface_gap_height(center_gaps[0]) : 0);
    world->spawn_height = oms_max(center_top, (int32) VOXEL_WORLD_WATER_LEVEL);

    // The next build can reuse this world
    if (cache) {
        cache->world = world;
        cache->window_x = window_x;
        cache->window_z = window_z;
        memcpy(cache->signatures, signatures, sizeof(signatures));
        cache->regions_reused = reused_regions;
        cache->regions_built = size->region_count - reused_regions;
    }

    return world;
}

/**
 * Surface of the liquid at a position (liquid map of the static world)
 *
 * @param const VoxelWorldMesh* world       World
 * @param v3_f32                location    Position (world units)
 * @param int32*                kind        VoxelLiquidKind (output)
 *
 * @return f32 y of the liquid surface in voxels, 0 = no liquid
 */
static inline
f32 voxel_world_mesh_liquid(const VoxelWorldMesh* const world, v3_f32 location, int32* const kind) NO_EXCEPT
{
    *kind = VOXEL_LIQUID_NONE;

    const int32 x = (voxel_coord(location.x) - world->surface_min_x) >> VOXEL_WORLD_SHADOW_LOD;
    const int32 z = (voxel_coord(location.z) - world->surface_min_z) >> VOXEL_WORLD_SHADOW_LOD;
    const int32 width = voxel_world_shadow_width(&world->window_size);
    if (x < 0 || z < 0 || x >= width || z >= voxel_world_shadow_depth(&world->window_size)) {
        return 0.0f;
    }

    const uint16* const liquid = &world->liquid[((size_t) z * width + x) * 2];
    *kind = liquid[1];

    return (f32) liquid[0];
}

/**
 * Faces of a chunk that can face the camera, all others are only visible from behind
 *
 * @param bool*     visible Output, index = VOXEL_FACE_*
 * @param v3_int32  chunk   Chunk coordinate
 * @param v3_f32    camera  Camera in voxel space
 *
 * @return void
 */
static inline
void voxel_chunk_faces_visible(bool* const visible, v3_int32 chunk, v3_f32 camera) NO_EXCEPT
{
    const f32 x0 = (f32) (chunk.x * CHUNK_SIZE);
    const f32 y0 = (f32) (chunk.y * CHUNK_SIZE);
    const f32 z0 = (f32) (chunk.z * CHUNK_SIZE);

    visible[VOXEL_FACE_POS_Y] = camera.y > y0;
    visible[VOXEL_FACE_NEG_Y] = camera.y < y0 + CHUNK_SIZE;
    visible[VOXEL_FACE_POS_X] = camera.x > x0;
    visible[VOXEL_FACE_NEG_X] = camera.x < x0 + CHUNK_SIZE;
    visible[VOXEL_FACE_POS_Z] = camera.z > z0;
    visible[VOXEL_FACE_NEG_Z] = camera.z < z0 + CHUNK_SIZE;
}

#endif
