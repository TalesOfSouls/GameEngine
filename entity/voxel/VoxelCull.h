/**
 * View cone culling of chunks (cubes of chunks), shared by all renderers of scene2
 *
 * The cubes are tested with their bounding sphere, the batch version tests 8 cubes at once (SIMD, same result).
 * Used by the terrain selection (near area batches, octree query) of OpenGL (scene2_voxel_opengl.h)
 * and of the other renderers (scene2_voxel_select.h).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_CULL_H
#define COMS_ENTITY_VOXEL_VOXEL_CULL_H

#include "../../stdlib/Stdlib.h"
#include "../../camera/ViewCone.h"
#include "SparseChunk.h"
#include "VoxelWorldConfig.h"
#include "VoxelWorld.h"

// Context of the octree query: view cone test of the chunks of a face buffer with a chunk offset
// (the octree is in the coordinates of the world's window)
struct VoxelConeOffset {
    const ViewCone* cone;
    v3_int32 offset;

    // SIMD step size
    int32 steps;
};

// Chunks of the near area that are tested together, structure of arrays
#define VOXEL_NEAR_BATCH_SIZE 16

struct VoxelNearBatch {
    alignas(64) int32 x[VOXEL_NEAR_BATCH_SIZE];
    alignas(64) int32 y[VOXEL_NEAR_BATCH_SIZE];
    alignas(64) int32 z[VOXEL_NEAR_BATCH_SIZE];
    const VoxelWorldNearChunk* chunks[VOXEL_NEAR_BATCH_SIZE];
    int32 count;
};

/**
 * Bounding sphere of a cube of chunks
 *
 * @param v3_int32  pos     Min. chunk coordinate
 * @param int32     dim     Size in chunks
 * @param f32*      radius  Sphere radius
 *
 * @return v3_f32 Sphere center (world units)
 */
FORCE_INLINE
v3_f32 voxel_chunk_cube_sphere(v3_int32 pos, int32 dim, f32* const radius) NO_EXCEPT
{
    const f32 size = (f32) dim * CHUNK_SIZE * VOXEL_WORLD_SIZE;
    const f32 chunk_size = CHUNK_SIZE * VOXEL_WORLD_SIZE;
    // The voxel v covers [v - 0.5, v + 0.5] * VOXEL_WORLD_SIZE, the sphere has room for it
    *radius = size * 0.8660254f + VOXEL_WORLD_SIZE;

    return {
        (f32) pos.x * chunk_size + size * 0.5f,
        (f32) pos.y * chunk_size + size * 0.5f,
        (f32) pos.z * chunk_size + size * 0.5f
    };
}

/**
 * Sphere vs. cone test for a cube of chunks
 *
 * @param const void*   ctx ViewCone
 * @param v3_int32      pos Min. chunk coordinate
 * @param int32         dim Size in chunks
 *
 * @return bool
 */
static
bool voxel_view_cone_is_visible(const void* ctx, v3_int32 pos, int32 dim) NO_EXCEPT
{
    f32 radius;
    const v3_f32 center = voxel_chunk_cube_sphere(pos, dim, &radius);

    return view_cone_sphere_is_visible((const ViewCone *) ctx, center, radius);
}

/**
 * Checks if a cube of chunks is completely inside of the view cone (its bounding sphere is inside)
 *
 * Everything inside of such a cube passes voxel_view_cone_is_visible() (e.g. all chunks of an octree node)
 *
 * @param const ViewCone*         cone    View cone
 * @param v3_int32              pos     Min. chunk coordinate
 * @param int32                 dim     Size in chunks
 *
 * @return bool
 */
static inline
bool voxel_view_cone_is_inside(const ViewCone* const cone, v3_int32 pos, int32 dim) NO_EXCEPT
{
    f32 radius;
    const v3_f32 center = voxel_chunk_cube_sphere(pos, dim, &radius);

    return view_cone_sphere_is_inside(cone, center, radius);
}

/**
 * Batch version of voxel_view_cone_is_visible for up to 8 cubes (structure of arrays)
 *
 * @param const ViewCone*         cone    View cone
 * @param const int32*          x       Min. chunk x coordinates (8 entries, also the ones not in mask must be valid numbers)
 * @param const int32*          y       Min. chunk y coordinates (8 entries)
 * @param const int32*          z       Min. chunk z coordinates (8 entries)
 * @param int32                 dim     Size in chunks (same for all)
 * @param uint32                mask    Bit i = test cube i
 * @param int32                 steps   SIMD step size
 * @param uint32*               inside  Optional output: bits of the cubes that are completely inside of the cone
 *                                      (subset of the result, same test as voxel_view_cone_is_inside)
 *
 * @return uint32 Bits of the visible cubes (subset of mask)
 */
static
uint32 voxel_view_cone_visible_mask(
    const ViewCone* const __restrict cone,
    const int32* const __restrict x, const int32* const __restrict y, const int32* const __restrict z,
    int32 dim, uint32 mask, MAYBE_UNUSED int32 steps,
    uint32* const __restrict inside = NULL
) NO_EXCEPT
{
    const f32 size = (f32) dim * CHUNK_SIZE * VOXEL_WORLD_SIZE;
    const f32 chunk_size = CHUNK_SIZE * VOXEL_WORLD_SIZE;
    const f32 radius = size * 0.8660254f + VOXEL_WORLD_SIZE;
    const f32 half_size = size * 0.5f;

    // Same operation order as voxel_view_cone_is_visible (same result)
    #if defined(__ARM_NEON)
        if (steps >= 4) {
            const float32x4_t chunk4 = vdupq_n_f32(chunk_size);
            const float32x4_t half4 = vdupq_n_f32(half_size);
            const float32x4_t radius4 = vdupq_n_f32(radius);
            const float32x4_t radius2 = vdupq_n_f32(radius * radius);

            const int32 bits_init[4] = { 1, 2, 4, 8 };
            const uint32x4_t bits = vreinterpretq_u32_s32(vld1q_s32(bits_init));

            uint32 visible = 0;
            uint32 inside_bits = 0;
            for (int32 i = 0; i < 2; ++i) {
                const float32x4_t vx = vsubq_f32(
                    vaddq_f32(vmulq_f32(vcvtq_f32_s32(vld1q_s32(x + i * 4)), chunk4), half4),
                    vdupq_n_f32(cone->position.x)
                );
                const float32x4_t vy = vsubq_f32(
                    vaddq_f32(vmulq_f32(vcvtq_f32_s32(vld1q_s32(y + i * 4)), chunk4), half4),
                    vdupq_n_f32(cone->position.y)
                );
                const float32x4_t vz = vsubq_f32(
                    vaddq_f32(vmulq_f32(vcvtq_f32_s32(vld1q_s32(z + i * 4)), chunk4), half4),
                    vdupq_n_f32(cone->position.z)
                );

                const float32x4_t len2 = vaddq_f32(vaddq_f32(vmulq_f32(vx, vx), vmulq_f32(vy, vy)), vmulq_f32(vz, vz));
                const float32x4_t d = vaddq_f32(
                    vaddq_f32(vmulq_n_f32(vx, cone->direction.x), vmulq_n_f32(vy, cone->direction.y)),
                    vmulq_n_f32(vz, cone->direction.z)
                );
                const float32x4_t perp = vsqrtq_f32(vmaxq_f32(vsubq_f32(len2, vmulq_f32(d, d)), vdupq_n_f32(0.0f)));
                const float32x4_t dist = vsubq_f32(vmulq_n_f32(perp, cone->cos_angle), vmulq_n_f32(d, cone->sin_angle));

                const uint32x4_t ok = vorrq_u32(vcleq_f32(len2, radius2), vcleq_f32(dist, radius4));
                visible |= vaddvq_u32(vandq_u32(ok, bits)) << (i * 4);

                const uint32x4_t in = vcleq_f32(dist, vdupq_n_f32(-radius));
                inside_bits |= vaddvq_u32(vandq_u32(in, bits)) << (i * 4);
            }

            if (inside) {
                *inside = inside_bits & visible & mask;
            }

            return visible & mask;
        }
    #else
        #if defined(__AVX2__)
            if (steps >= 8) {
                const __m256 chunk8 = _mm256_set1_ps(chunk_size);
                const __m256 half8 = _mm256_set1_ps(half_size);

                const __m256 vx = _mm256_sub_ps(
                    _mm256_add_ps(
                        _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_loadu_si256((const __m256i *) x)), chunk8),
                        half8
                    ),
                    _mm256_set1_ps(cone->position.x)
                );
                const __m256 vy = _mm256_sub_ps(
                    _mm256_add_ps(
                        _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_loadu_si256((const __m256i *) y)), chunk8),
                        half8
                    ),
                    _mm256_set1_ps(cone->position.y)
                );
                const __m256 vz = _mm256_sub_ps(
                    _mm256_add_ps(
                        _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_loadu_si256((const __m256i *) z)), chunk8),
                        half8
                    ),
                    _mm256_set1_ps(cone->position.z)
                );

                const __m256 len2 = _mm256_add_ps(
                    _mm256_add_ps(_mm256_mul_ps(vx, vx), _mm256_mul_ps(vy, vy)),
                    _mm256_mul_ps(vz, vz)
                );
                const __m256 d = _mm256_add_ps(
                    _mm256_add_ps(
                        _mm256_mul_ps(vx, _mm256_set1_ps(cone->direction.x)),
                        _mm256_mul_ps(vy, _mm256_set1_ps(cone->direction.y))
                    ),
                    _mm256_mul_ps(vz, _mm256_set1_ps(cone->direction.z))
                );
                const __m256 perp = _mm256_sqrt_ps(_mm256_max_ps(
                    _mm256_sub_ps(len2, _mm256_mul_ps(d, d)),
                    _mm256_setzero_ps()
                ));
                const __m256 dist = _mm256_sub_ps(
                    _mm256_mul_ps(perp, _mm256_set1_ps(cone->cos_angle)),
                    _mm256_mul_ps(d, _mm256_set1_ps(cone->sin_angle))
                );

                const __m256 ok = _mm256_or_ps(
                    _mm256_cmp_ps(len2, _mm256_set1_ps(radius * radius), _CMP_LE_OQ),
                    _mm256_cmp_ps(dist, _mm256_set1_ps(radius), _CMP_LE_OQ)
                );

                const uint32 visible = (uint32) _mm256_movemask_ps(ok) & mask;

                if (inside) {
                    *inside = (uint32) _mm256_movemask_ps(_mm256_cmp_ps(
                        dist,
                        _mm256_set1_ps(-radius),
                        _CMP_LE_OQ
                    )) & visible;
                }

                return visible;
            }
        #endif

        #if defined(__SSE4_2__)
            if (steps >= 4) {
                const __m128 chunk4 = _mm_set1_ps(chunk_size);
                const __m128 half4 = _mm_set1_ps(half_size);

                uint32 visible = 0;
                uint32 inside_bits = 0;
                for (int32 i = 0; i < 2; ++i) {
                    const __m128 vx = _mm_sub_ps(
                        _mm_add_ps(
                            _mm_mul_ps(_mm_cvtepi32_ps(_mm_loadu_si128((const __m128i *) (x + i * 4))), chunk4),
                            half4
                        ),
                        _mm_set1_ps(cone->position.x)
                    );
                    const __m128 vy = _mm_sub_ps(
                        _mm_add_ps(
                            _mm_mul_ps(_mm_cvtepi32_ps(_mm_loadu_si128((const __m128i *) (y + i * 4))), chunk4),
                            half4
                        ),
                        _mm_set1_ps(cone->position.y)
                    );
                    const __m128 vz = _mm_sub_ps(
                        _mm_add_ps(
                            _mm_mul_ps(_mm_cvtepi32_ps(_mm_loadu_si128((const __m128i *) (z + i * 4))), chunk4),
                            half4
                        ),
                        _mm_set1_ps(cone->position.z)
                    );

                    const __m128 len2 = _mm_add_ps(
                        _mm_add_ps(_mm_mul_ps(vx, vx), _mm_mul_ps(vy, vy)),
                        _mm_mul_ps(vz, vz)
                    );
                    const __m128 d = _mm_add_ps(
                        _mm_add_ps(
                            _mm_mul_ps(vx, _mm_set1_ps(cone->direction.x)),
                            _mm_mul_ps(vy, _mm_set1_ps(cone->direction.y))
                        ),
                        _mm_mul_ps(vz, _mm_set1_ps(cone->direction.z))
                    );
                    const __m128 perp = _mm_sqrt_ps(_mm_max_ps(_mm_sub_ps(len2, _mm_mul_ps(d, d)), _mm_setzero_ps()));
                    const __m128 dist = _mm_sub_ps(
                        _mm_mul_ps(perp, _mm_set1_ps(cone->cos_angle)),
                        _mm_mul_ps(d, _mm_set1_ps(cone->sin_angle))
                    );

                    const __m128 ok = _mm_or_ps(
                        _mm_cmple_ps(len2, _mm_set1_ps(radius * radius)),
                        _mm_cmple_ps(dist, _mm_set1_ps(radius))
                    );

                    visible |= ((uint32) _mm_movemask_ps(ok)) << (i * 4);
                    inside_bits |= ((uint32) _mm_movemask_ps(_mm_cmple_ps(dist, _mm_set1_ps(-radius)))) << (i * 4);
                }

                if (inside) {
                    *inside = inside_bits & visible & mask;
                }

                return visible & mask;
            }
        #endif
    #endif

    uint32 visible = 0;
    uint32 inside_bits = 0;
    for (int32 i = 0; i < 8; ++i) {
        if ((mask & (1U << i)) && voxel_view_cone_is_visible(cone, { x[i], y[i], z[i] }, dim)) {
            visible |= 1U << i;

            if (inside && voxel_view_cone_is_inside(cone, { x[i], y[i], z[i] }, dim)) {
                inside_bits |= 1U << i;
            }
        }
    }

    if (inside) {
        *inside = inside_bits;
    }

    return visible;
}

#if defined(__AVX512F__)
/**
 * voxel_view_cone_visible_mask() for 16 cubes (AVX512)
 *
 * @param const ViewCone*   cone    View cone
 * @param const int32*      x       Min. chunk x coordinates (16 entries, also the ones not in mask must be valid numbers)
 * @param const int32*      y       Min. chunk y coordinates (16 entries)
 * @param const int32*      z       Min. chunk z coordinates (16 entries)
 * @param int32             dim     Size in chunks (same for all)
 * @param uint32            mask    Bit i = test cube i
 *
 * @return uint32 Bits of the visible cubes (subset of mask)
 */
static inline
uint32 voxel_view_cone_visible_mask_16(
    const ViewCone* const __restrict cone,
    const int32* const __restrict x, const int32* const __restrict y, const int32* const __restrict z,
    int32 dim, uint32 mask
) NO_EXCEPT
{
    const f32 size = (f32) dim * CHUNK_SIZE * VOXEL_WORLD_SIZE;
    const f32 radius = size * 0.8660254f + VOXEL_WORLD_SIZE;

    // Same operation order as voxel_view_cone_is_visible (same result)
    const __m512 chunk16 = _mm512_set1_ps(CHUNK_SIZE * VOXEL_WORLD_SIZE);
    const __m512 half16 = _mm512_set1_ps(size * 0.5f);

    const __m512 vx = _mm512_sub_ps(
        _mm512_add_ps(_mm512_mul_ps(_mm512_cvtepi32_ps(_mm512_loadu_si512((const void *) x)), chunk16), half16),
        _mm512_set1_ps(cone->position.x)
    );
    const __m512 vy = _mm512_sub_ps(
        _mm512_add_ps(_mm512_mul_ps(_mm512_cvtepi32_ps(_mm512_loadu_si512((const void *) y)), chunk16), half16),
        _mm512_set1_ps(cone->position.y)
    );
    const __m512 vz = _mm512_sub_ps(
        _mm512_add_ps(_mm512_mul_ps(_mm512_cvtepi32_ps(_mm512_loadu_si512((const void *) z)), chunk16), half16),
        _mm512_set1_ps(cone->position.z)
    );

    const __m512 len2 = _mm512_add_ps(
        _mm512_add_ps(_mm512_mul_ps(vx, vx), _mm512_mul_ps(vy, vy)),
        _mm512_mul_ps(vz, vz)
    );
    const __m512 d = _mm512_add_ps(
        _mm512_add_ps(
            _mm512_mul_ps(vx, _mm512_set1_ps(cone->direction.x)),
            _mm512_mul_ps(vy, _mm512_set1_ps(cone->direction.y))
        ),
        _mm512_mul_ps(vz, _mm512_set1_ps(cone->direction.z))
    );
    const __m512 perp = _mm512_sqrt_ps(_mm512_max_ps(_mm512_sub_ps(len2, _mm512_mul_ps(d, d)), _mm512_setzero_ps()));
    const __m512 dist = _mm512_sub_ps(
        _mm512_mul_ps(perp, _mm512_set1_ps(cone->cos_angle)),
        _mm512_mul_ps(d, _mm512_set1_ps(cone->sin_angle))
    );

    const uint32 near_bits = (uint32) _mm512_cmp_ps_mask(len2, _mm512_set1_ps(radius * radius), _CMP_LE_OQ);
    const uint32 cone_bits = (uint32) _mm512_cmp_ps_mask(dist, _mm512_set1_ps(radius), _CMP_LE_OQ);

    return (near_bits | cone_bits) & mask;
}
#endif

#if defined(__ARM_FEATURE_SVE)
/**
 * voxel_view_cone_visible_mask() for up to 32 cubes (SVE)
 *
 * @param const ViewCone*   cone    View cone
 * @param const int32*      x       Min. chunk x coordinates (count entries)
 * @param const int32*      y       Min. chunk y coordinates (count entries)
 * @param const int32*      z       Min. chunk z coordinates (count entries)
 * @param int32             dim     Size in chunks (same for all)
 * @param int32             count   Number of cubes (<= 32)
 *
 * @return uint32 Bits of the visible cubes
 */
static inline
uint32 voxel_view_cone_visible_mask_sve(
    const ViewCone* const __restrict cone,
    const int32* const __restrict x, const int32* const __restrict y, const int32* const __restrict z,
    int32 dim, int32 count
) NO_EXCEPT
{
    const f32 size = (f32) dim * CHUNK_SIZE * VOXEL_WORLD_SIZE;
    const f32 chunk_size = CHUNK_SIZE * VOXEL_WORLD_SIZE;
    const f32 radius = size * 0.8660254f + VOXEL_WORLD_SIZE;
    const f32 half_size = size * 0.5f;

    uint32 visible = 0;
    for (int32 i = 0; i < count; i += (int32) svcntw()) {
        const svbool_t pg = svwhilelt_b32_s32(i, count);

        // Same operation order as voxel_view_cone_is_visible (same result)
        const svfloat32_t vx = svsub_n_f32_x(
            pg,
            svadd_n_f32_x(pg, svmul_n_f32_x(pg, svcvt_f32_s32_x(pg, svld1_s32(pg, x + i)), chunk_size), half_size),
            cone->position.x
        );
        const svfloat32_t vy = svsub_n_f32_x(
            pg,
            svadd_n_f32_x(pg, svmul_n_f32_x(pg, svcvt_f32_s32_x(pg, svld1_s32(pg, y + i)), chunk_size), half_size),
            cone->position.y
        );
        const svfloat32_t vz = svsub_n_f32_x(
            pg,
            svadd_n_f32_x(pg, svmul_n_f32_x(pg, svcvt_f32_s32_x(pg, svld1_s32(pg, z + i)), chunk_size), half_size),
            cone->position.z
        );

        const svfloat32_t len2 = svadd_f32_x(
            pg,
            svadd_f32_x(pg, svmul_f32_x(pg, vx, vx), svmul_f32_x(pg, vy, vy)),
            svmul_f32_x(pg, vz, vz)
        );
        const svfloat32_t d = svadd_f32_x(
            pg,
            svadd_f32_x(pg, svmul_n_f32_x(pg, vx, cone->direction.x), svmul_n_f32_x(pg, vy, cone->direction.y)),
            svmul_n_f32_x(pg, vz, cone->direction.z)
        );
        const svfloat32_t perp = svsqrt_f32_x(
            pg,
            svmax_n_f32_x(pg, svsub_f32_x(pg, len2, svmul_f32_x(pg, d, d)), 0.0f)
        );
        const svfloat32_t dist = svsub_f32_x(
            pg,
            svmul_n_f32_x(pg, perp, cone->cos_angle),
            svmul_n_f32_x(pg, d, cone->sin_angle)
        );

        const svbool_t ok = svorr_b_z(pg, svcmple_n_f32(pg, len2, radius * radius), svcmple_n_f32(pg, dist, radius));

        // Sum of one bit value per visible lane (lane k = bit i + k)
        const svuint32_t bits = svlsl_u32_x(pg, svdup_n_u32(1), svindex_u32((uint32) i, 1));
        visible |= (uint32) svaddv_u32(ok, bits);
    }

    return visible;
}
#endif

/**
 * Visible chunks of a near area batch (bit i = chunks[i] is visible)
 *
 * Fills the unused entries (they must be valid numbers for the SIMD test), the batch keeps its chunks.
 *
 * @param VoxelNearBatch*   batch   Batch
 * @param const ViewCone*   cone    View cone
 * @param int32             steps   SIMD step size
 *
 * @return uint32
 */
static inline
uint32 voxel_near_batch_visible(
    VoxelNearBatch* const __restrict batch,
    const ViewCone* const __restrict cone,
    int32 steps
) NO_EXCEPT
{
    if (!batch->count) {
        return 0;
    }

    for (int32 b = batch->count; b < VOXEL_NEAR_BATCH_SIZE; ++b) {
        batch->x[b] = batch->x[0];
        batch->y[b] = batch->y[0];
        batch->z[b] = batch->z[0];
    }

    #if defined(__ARM_FEATURE_SVE)
        if (steps >= 4) {
            return voxel_view_cone_visible_mask_sve(cone, batch->x, batch->y, batch->z, 1, batch->count);
        }
    #endif

    const uint32 mask = (1U << batch->count) - 1;

    #if defined(__AVX512F__)
        if (steps >= 16) {
            return voxel_view_cone_visible_mask_16(cone, batch->x, batch->y, batch->z, 1, mask);
        }
    #endif

    // 8 chunks at once
    uint32 visible = 0;
    for (int32 b = 0; b < batch->count; b += 8) {
        visible |= voxel_view_cone_visible_mask(
            cone,
            batch->x + b,
            batch->y + b,
            batch->z + b,
            1,
            (mask >> b) & 0xFF,
            steps
        ) << b;
    }

    return visible;
}

/**
 * Octree filter: one cube of chunks with the offset of VoxelConeOffset (ChunkOctreeNodeFilter)
 */
static
bool voxel_cone_offset_is_visible(const void* ctx, v3_int32 pos, int32 dim) NO_EXCEPT
{
    const VoxelConeOffset* const c = (const VoxelConeOffset *) ctx;

    return voxel_view_cone_is_visible(c->cone, { pos.x + c->offset.x, pos.y + c->offset.y, pos.z + c->offset.z }, dim);
}

/**
 * Octree filter: the 8 children of a node with the offset of VoxelConeOffset (ChunkOctreeNodeFilterMask)
 *
 * inside: nodes completely inside of the cone -> the octree query outputs all of their chunks without more tests
 */
static
uint32 voxel_cone_offset_visible_mask(
    const void* ctx, const int32* x, const int32* y, const int32* z, int32 dim, uint32 mask, uint32* inside
) NO_EXCEPT
{
    const VoxelConeOffset* const c = (const VoxelConeOffset *) ctx;

    alignas(32) int32 ox[8];
    alignas(32) int32 oy[8];
    alignas(32) int32 oz[8];
    for (int32 i = 0; i < 8; ++i) {
        ox[i] = x[i] + c->offset.x;
        oy[i] = y[i] + c->offset.y;
        oz[i] = z[i] + c->offset.z;
    }

    return voxel_view_cone_visible_mask(c->cone, ox, oy, oz, dim, mask, c->steps, inside);
}

#endif
