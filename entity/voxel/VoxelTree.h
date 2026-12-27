/**
 * Procedural voxel trees
 *
 * Generates one random tree of a species (VoxelTreeParams) as a grid of parts (wood, leaves). The same seed + the same
 * parameters always create the same tree -> a caller can preview a tree and create it again later from the seed.
 *
 *      broadleaf: trunk that slightly changes its direction, branches in the golden angle around it (like the leaves of
 *                 real plants, no two branches grow above each other), every branch ends in a cluster of leaves.
 *                 No leaf radius = dead tree, hanging leaves = willow
 *      conifer:   straight trunk with tiers of leaves that get smaller towards the top
 *      palm:      bent trunk without branches, arched leaves at the top
 *
 * The generator only knows the parts, the caller maps them to its voxel types.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_TREE_H
#define COMS_ENTITY_VOXEL_TREE_H

#include "../../stdlib/Stdlib.h"
#include "../../utils/RandomUtils.h"
#include "../../utils/MathUtils.h"

// Size of the grid around the first trunk voxel (0, 0, 0), everything outside of it is cut off
#define VOXEL_TREE_RADIUS 24
#define VOXEL_TREE_WIDTH (2 * VOXEL_TREE_RADIUS + 1)
#define VOXEL_TREE_HEIGHT 60

// Voxels below the first trunk voxel, they close the gap between a thick trunk and sloped ground
#define VOXEL_TREE_ROOT 4

#define VOXEL_TREE_SIZE (VOXEL_TREE_WIDTH * VOXEL_TREE_WIDTH * (VOXEL_TREE_HEIGHT + VOXEL_TREE_ROOT))

#define VOXEL_TREE_TRUNK_NODES 5

// 180 degrees * (3 - sqrt(5))
#define VOXEL_TREE_GOLDEN_ANGLE 2.39996323f

enum VoxelTreePart : byte {
    VOXEL_TREE_PART_NONE,
    VOXEL_TREE_PART_WOOD,
    VOXEL_TREE_PART_LEAVES,
};

enum VoxelTreeShape : byte {
    VOXEL_TREE_SHAPE_BROADLEAF,
    VOXEL_TREE_SHAPE_CONIFER,
    VOXEL_TREE_SHAPE_PALM,
};

// Species, all sizes in voxels
struct VoxelTreeParams {
    // @type VoxelTreeShape
    byte shape;

    // Height of the trunk
    uint8 height_min;
    uint8 height_max;

    // Branches (broadleaf) or leaves (palm)
    uint8 branches_min;
    uint8 branches_max;

    // Max. length of the hanging leaves below the crown, 0 = none
    uint8 hang;

    // Radius at the ground
    f32 trunk_radius;

    // Part of the trunk without branches/leaves (0 - 1)
    f32 clear;

    // Horizontal movement of the trunk relative to its height
    f32 lean;

    // Length relative to the height of the trunk + slope (0 = horizontal, 1 = 45 degrees)
    f32 branch_length;
    f32 branch_slope;

    // Radius of a leaf cluster (broadleaf) or of the lowest tier (conifer), 0 = no leaves
    f32 leaf_radius;

    // Height of a leaf cluster relative to its width
    f32 leaf_flatness;
};

struct VoxelTree {
    // Bounds of all parts relative to the first trunk voxel (inclusive) + number of voxels
    v3_int32 min;
    v3_int32 max;
    int32 count;

    // @type VoxelTreePart
    byte parts[VOXEL_TREE_SIZE];
};

FORCE_INLINE
bool voxel_tree_is_inside(int32 x, int32 y, int32 z) NO_EXCEPT
{
    return x >= -VOXEL_TREE_RADIUS && x <= VOXEL_TREE_RADIUS
        && z >= -VOXEL_TREE_RADIUS && z <= VOXEL_TREE_RADIUS
        && y >= -VOXEL_TREE_ROOT && y < VOXEL_TREE_HEIGHT;
}

FORCE_INLINE
int32 voxel_tree_index(int32 x, int32 y, int32 z) NO_EXCEPT
{
    ASSERT_TRUE(voxel_tree_is_inside(x, y, z));

    return ((y + VOXEL_TREE_ROOT) * VOXEL_TREE_WIDTH + z + VOXEL_TREE_RADIUS) * VOXEL_TREE_WIDTH + x + VOXEL_TREE_RADIUS;
}

/**
 * Part at a position relative to the first trunk voxel
 *
 * @param const VoxelTree*  tree    Tree
 * @param int32             x       Position
 * @param int32             y       Position
 * @param int32             z       Position
 *
 * @return byte VoxelTreePart, outside of the grid = none
 */
FORCE_INLINE
byte voxel_tree_get(const VoxelTree* const tree, int32 x, int32 y, int32 z) NO_EXCEPT
{
    return voxel_tree_is_inside(x, y, z)
        ? tree->parts[voxel_tree_index(x, y, z)]
        : (byte) VOXEL_TREE_PART_NONE;
}

// Wood replaces leaves but not the other way around
FORCE_INLINE
void voxel_tree_set(VoxelTree* const tree, int32 x, int32 y, int32 z, byte part) NO_EXCEPT
{
    if (!voxel_tree_is_inside(x, y, z)) {
        return;
    }

    byte* const current = &tree->parts[voxel_tree_index(x, y, z)];
    if (*current != VOXEL_TREE_PART_WOOD) {
        *current = part;
    }
}

FORCE_INLINE
int32 voxel_tree_round(f32 value) NO_EXCEPT
{
    return (int32) floorf(value + 0.5f);
}

// Random value [min, max)
FORCE_INLINE
f32 voxel_tree_random(uint32* const state, f32 min, f32 max) NO_EXCEPT
{
    return min + (max - min) * rand_hash_percent(rand_fast(state));
}

// Random value [min, max]
FORCE_INLINE
int32 voxel_tree_random_int(uint32* const state, int32 min, int32 max) NO_EXCEPT
{
    return min + (int32) rand_fast(state, max - min + 1);
}

/**
 * Trunk segment or branch
 *
 * @param VoxelTree*    tree    Tree
 * @param v3_f32        from    Start
 * @param v3_f32        to      End
 * @param f32           r0      Radius at the start
 * @param f32           r1      Radius at the end
 *
 * @return void
 */
inline
void voxel_tree_limb(VoxelTree* const tree, v3_f32 from, v3_f32 to, f32 r0, f32 r1) NO_EXCEPT
{
    const v3_f32 d = { to.x - from.x, to.y - from.y, to.z - from.z };
    const int32 steps = (int32) (sqrtf(d.x * d.x + d.y * d.y + d.z * d.z) * 2.0f) + 1;

    for (int32 i = 0; i <= steps; ++i) {
        const f32 t = (f32) i / (f32) steps;
        const v3_f32 p = { from.x + d.x * t, from.y + d.y * t, from.z + d.z * t };
        const f32 radius = r0 + (r1 - r0) * t;

        // Thin parts are always at least one voxel
        voxel_tree_set(tree, voxel_tree_round(p.x), voxel_tree_round(p.y), voxel_tree_round(p.z), VOXEL_TREE_PART_WOOD);

        for (int32 y = (int32) ceilf(p.y - radius); (f32) y <= p.y + radius; ++y)
        for (int32 z = (int32) ceilf(p.z - radius); (f32) z <= p.z + radius; ++z)
        for (int32 x = (int32) ceilf(p.x - radius); (f32) x <= p.x + radius; ++x) {
            const f32 dx = (f32) x - p.x;
            const f32 dy = (f32) y - p.y;
            const f32 dz = (f32) z - p.z;
            if (dx * dx + dy * dy + dz * dz <= radius * radius) {
                voxel_tree_set(tree, x, y, z, VOXEL_TREE_PART_WOOD);
            }
        }
    }
}

/**
 * Cluster of leaves: ellipsoid with an irregular surface, the lower half is flatter
 *
 * @param VoxelTree*    tree        Tree
 * @param v3_f32        center      Center
 * @param f32           radius      Horizontal radius
 * @param f32           flatness    Height relative to the width
 * @param uint32*       state       Random state
 *
 * @return void
 */
inline
void voxel_tree_leaves(VoxelTree* const tree, v3_f32 center, f32 radius, f32 flatness, uint32* const state) NO_EXCEPT
{
    const f32 height = radius * flatness;

    for (int32 y = (int32) ceilf(center.y - height); (f32) y <= center.y + height; ++y)
    for (int32 z = (int32) ceilf(center.z - radius); (f32) z <= center.z + radius; ++z)
    for (int32 x = (int32) ceilf(center.x - radius); (f32) x <= center.x + radius; ++x) {
        const f32 dx = ((f32) x - center.x) / radius;
        const f32 dz = ((f32) z - center.z) / radius;
        f32 dy = ((f32) y - center.y) / height;
        dy *= dy < 0.0f ? 1.4f : 1.0f;

        // Only the surface is irregular, the inside has no holes
        const f32 limit = voxel_tree_random(state, 0.7f, 1.05f);
        if (dx * dx + dy * dy + dz * dz <= limit * limit) {
            voxel_tree_set(tree, x, y, z, VOXEL_TREE_PART_LEAVES);
        }
    }
}

/**
 * Leaves that hang down from the bottom of the crown
 *
 * @param VoxelTree*    tree    Tree
 * @param int32         length  Max. length
 * @param uint32*       state   Random state
 *
 * @return void
 */
inline
void voxel_tree_leaves_hang(VoxelTree* const tree, int32 length, uint32* const state) NO_EXCEPT
{
    // From the bottom to the top -> the added leaves are not visited again
    for (int32 y = 2; y < VOXEL_TREE_HEIGHT; ++y)
    for (int32 z = -VOXEL_TREE_RADIUS; z <= VOXEL_TREE_RADIUS; ++z)
    for (int32 x = -VOXEL_TREE_RADIUS; x <= VOXEL_TREE_RADIUS; ++x) {
        if (voxel_tree_get(tree, x, y, z) != VOXEL_TREE_PART_LEAVES
            || voxel_tree_get(tree, x, y - 1, z) != VOXEL_TREE_PART_NONE
            || voxel_tree_random(state, 0.0f, 1.0f) > 0.4f
        ) {
            continue;
        }

        const int32 end = oms_max(y - voxel_tree_random_int(state, 1, length), (int32) 1);
        for (int32 i = y - 1; i >= end && voxel_tree_get(tree, x, i, z) == VOXEL_TREE_PART_NONE; --i) {
            voxel_tree_set(tree, x, i, z, VOXEL_TREE_PART_LEAVES);
        }
    }
}

inline
void voxel_tree_broadleaf(
    VoxelTree* const __restrict tree,
    const VoxelTreeParams* const __restrict params,
    uint32* const __restrict state
) NO_EXCEPT
{
    const f32 height = (f32) voxel_tree_random_int(state, params->height_min, params->height_max);
    const f32 radius_top = oms_max(params->trunk_radius * 0.35f, 0.5f);

    v3_f32 nodes[VOXEL_TREE_TRUNK_NODES] = {};
    for (int32 i = 1; i < VOXEL_TREE_TRUNK_NODES; ++i) {
        const f32 bend = params->lean * height / (f32) (VOXEL_TREE_TRUNK_NODES - 1);
        nodes[i].x = nodes[i - 1].x + voxel_tree_random(state, -bend, bend);
        nodes[i].y = height * (f32) i / (f32) (VOXEL_TREE_TRUNK_NODES - 1);
        nodes[i].z = nodes[i - 1].z + voxel_tree_random(state, -bend, bend);

        const f32 t0 = (f32) (i - 1) / (f32) (VOXEL_TREE_TRUNK_NODES - 1);
        const f32 t1 = (f32) i / (f32) (VOXEL_TREE_TRUNK_NODES - 1);
        voxel_tree_limb(
            tree, nodes[i - 1], nodes[i],
            params->trunk_radius + (radius_top - params->trunk_radius) * t0,
            params->trunk_radius + (radius_top - params->trunk_radius) * t1
        );
    }

    const int32 branches = voxel_tree_random_int(state, params->branches_min, params->branches_max);
    const f32 angle_start = voxel_tree_random(state, 0.0f, OMS_TWO_PI_F32);

    for (int32 i = 0; i < branches; ++i) {
        // Position in the crown, 0 = lowest branch
        const f32 crown = ((f32) i + 0.5f) / (f32) branches;
        const f32 t = params->clear + (0.95f - params->clear) * crown;

        const f32 node = t * (f32) (VOXEL_TREE_TRUNK_NODES - 1);
        const int32 n = oms_min((int32) node, VOXEL_TREE_TRUNK_NODES - 2);
        const f32 f = node - (f32) n;
        const v3_f32 start = {
            nodes[n].x + (nodes[n + 1].x - nodes[n].x) * f,
            nodes[n].y + (nodes[n + 1].y - nodes[n].y) * f,
            nodes[n].z + (nodes[n + 1].z - nodes[n].z) * f
        };

        // The upper branches are younger -> shorter
        const f32 length = height * params->branch_length * (1.0f - 0.6f * crown)
            * voxel_tree_random(state, 0.75f, 1.15f);
        const f32 slope = params->branch_slope * voxel_tree_random(state, 0.7f, 1.3f);
        const f32 radius = oms_max((params->trunk_radius + (radius_top - params->trunk_radius) * t) * 0.55f, 0.5f);

        f32 angle = angle_start + (f32) i * VOXEL_TREE_GOLDEN_ANGLE + voxel_tree_random(state, -0.35f, 0.35f);
        const v3_f32 middle = {
            start.x + cosf(angle) * length * 0.5f,
            start.y + slope * length * 0.5f,
            start.z + sinf(angle) * length * 0.5f
        };
        voxel_tree_limb(tree, start, middle, radius, oms_max(radius * 0.7f, 0.5f));

        // Every branch splits into two twigs
        for (int32 j = 0; j < 2; ++j) {
            angle += j ? voxel_tree_random(state, 0.8f, 1.2f) : voxel_tree_random(state, -0.6f, -0.3f);

            const f32 twig = length * (j ? 0.35f : 0.5f);
            const v3_f32 end = {
                middle.x + cosf(angle) * twig,
                middle.y + slope * twig * voxel_tree_random(state, 0.4f, 1.2f),
                middle.z + sinf(angle) * twig
            };
            voxel_tree_limb(tree, middle, end, oms_max(radius * 0.6f, 0.5f), 0.5f);

            if (params->leaf_radius > 0.0f) {
                voxel_tree_leaves(
                    tree, end,
                    params->leaf_radius * (j ? 0.75f : 1.0f) * voxel_tree_random(state, 0.85f, 1.15f),
                    params->leaf_flatness, state
                );
            }
        }
    }

    if (params->leaf_radius > 0.0f) {
        voxel_tree_leaves(
            tree,
            nodes[VOXEL_TREE_TRUNK_NODES - 1],
            params->leaf_radius * 1.1f,
            params->leaf_flatness,
            state
        );
    }
}

inline
void voxel_tree_conifer(
    VoxelTree* const __restrict tree,
    const VoxelTreeParams* const __restrict params,
    uint32* const __restrict state
) NO_EXCEPT
{
    const int32 height = voxel_tree_random_int(state, params->height_min, params->height_max);
    const v3_f32 bottom = {};
    const v3_f32 top = {
        voxel_tree_random(state, -params->lean, params->lean) * (f32) height,
        (f32) height,
        voxel_tree_random(state, -params->lean, params->lean) * (f32) height
    };
    voxel_tree_limb(tree, bottom, top, params->trunk_radius, 0.5f);

    const int32 start = (int32) ((f32) height * params->clear);
    const f32 crown_radius = params->leaf_radius * voxel_tree_random(state, 0.85f, 1.15f);

    // Two voxels above the trunk = tip
    int32 tier = 0;
    int32 tier_height = 4;
    for (int32 y = start; y <= height + 2; ++y) {
        const f32 crown = (f32) (y - start) / (f32) (height + 3 - start);
        const f32 radius = crown_radius * (1.0f - crown) * (1.0f - 0.5f * (f32) tier / (f32) tier_height);
        const f32 cx = top.x * (f32) y / (f32) height;
        const f32 cz = top.z * (f32) y / (f32) height;

        for (int32 z = (int32) ceilf(cz - radius); (f32) z <= cz + radius; ++z)
        for (int32 x = (int32) ceilf(cx - radius); (f32) x <= cx + radius; ++x) {
            const f32 dx = (f32) x - cx;
            const f32 dz = (f32) z - cz;
            const f32 limit = oms_max(radius - voxel_tree_random(state, 0.0f, 0.9f), 0.0f);
            if (dx * dx + dz * dz <= limit * limit) {
                voxel_tree_set(tree, x, y, z, VOXEL_TREE_PART_LEAVES);
            }
        }

        voxel_tree_set(tree, voxel_tree_round(cx), y, voxel_tree_round(cz), VOXEL_TREE_PART_LEAVES);

        if (++tier == tier_height) {
            tier = 0;
            tier_height = voxel_tree_random_int(state, 3, 4);
        }
    }
}

inline
void voxel_tree_palm(
    VoxelTree* const __restrict tree,
    const VoxelTreeParams* const __restrict params,
    uint32* const __restrict state
) NO_EXCEPT
{
    const f32 height = (f32) voxel_tree_random_int(state, params->height_min, params->height_max);
    const f32 lean = height * params->lean * voxel_tree_random(state, 0.3f, 1.0f);
    const f32 lean_angle = voxel_tree_random(state, 0.0f, OMS_TWO_PI_F32);

    v3_f32 top = {};
    for (int32 i = 1; i <= 8; ++i) {
        const f32 t = (f32) i / 8.0f;
        const v3_f32 next = { cosf(lean_angle) * lean * t * t, height * t, sinf(lean_angle) * lean * t * t };
        voxel_tree_limb(tree, top, next, params->trunk_radius, params->trunk_radius);
        top = next;
    }

    const int32 leaves = voxel_tree_random_int(state, params->branches_min, params->branches_max);
    const f32 angle_start = voxel_tree_random(state, 0.0f, OMS_TWO_PI_F32);

    for (int32 i = 0; i < leaves; ++i) {
        const f32 angle = angle_start + OMS_TWO_PI_F32 * (f32) i / (f32) leaves + voxel_tree_random(state, -0.2f, 0.2f);
        const f32 length = height * params->branch_length * voxel_tree_random(state, 0.85f, 1.15f);
        const f32 slope = params->branch_slope * voxel_tree_random(state, 0.7f, 1.3f);
        const f32 x = cosf(angle);
        const f32 z = sinf(angle);

        const int32 steps = (int32) (length * 3.0f) + 1;
        for (int32 s = 0; s <= steps; ++s) {
            const f32 t = (f32) s / (f32) steps;

            // Rises at the trunk, the end hangs down
            const f32 px = top.x + x * length * t;
            const f32 py = top.y + 1.0f + length * (slope * t - (slope + 0.45f) * t * t);
            const f32 pz = top.z + z * length * t;

            voxel_tree_set(
                tree,
                voxel_tree_round(px),
                voxel_tree_round(py),
                voxel_tree_round(pz),
                VOXEL_TREE_PART_LEAVES
            );
            if (t > 0.2f && t < 0.75f) {
                voxel_tree_set(
                    tree,
                    voxel_tree_round(px - z),
                    voxel_tree_round(py),
                    voxel_tree_round(pz + x),
                    VOXEL_TREE_PART_LEAVES
                );
                voxel_tree_set(
                    tree,
                    voxel_tree_round(px + z),
                    voxel_tree_round(py),
                    voxel_tree_round(pz - x),
                    VOXEL_TREE_PART_LEAVES
                );
            }
        }
    }
}

/**
 * Generates a tree
 *
 * @param VoxelTree*                tree    Output
 * @param const VoxelTreeParams*    params  Species
 * @param uint32                    seed    The same seed creates the same tree
 *
 * @return void
 */
inline
void voxel_tree_generate(
    VoxelTree* const __restrict tree,
    const VoxelTreeParams* const __restrict params,
    uint32 seed
) NO_EXCEPT
{
    memset(tree->parts, VOXEL_TREE_PART_NONE, sizeof(tree->parts));

    // The random generator can't leave the state 0
    uint32 state = rand_hash(seed) | 1;

    switch (params->shape) {
        case VOXEL_TREE_SHAPE_CONIFER: {
            voxel_tree_conifer(tree, params, &state);
        } break;
        case VOXEL_TREE_SHAPE_PALM: {
            voxel_tree_palm(tree, params, &state);
        } break;
        default: {
            voxel_tree_broadleaf(tree, params, &state);
        }
    }

    if (params->hang) {
        voxel_tree_leaves_hang(tree, params->hang, &state);
    }

    // A single voxel stands on the ground anyway, a thick trunk can reach over the edge of a slope
    if (params->trunk_radius >= 1.0f) {
        const v3_f32 root = { 0.0f, (f32) -VOXEL_TREE_ROOT, 0.0f };
        const v3_f32 ground = {};
        voxel_tree_limb(tree, root, ground, params->trunk_radius, params->trunk_radius * 1.25f);
    }

    tree->count = 0;
    tree->min = { VOXEL_TREE_RADIUS, VOXEL_TREE_HEIGHT, VOXEL_TREE_RADIUS };
    tree->max = { -VOXEL_TREE_RADIUS, -VOXEL_TREE_ROOT, -VOXEL_TREE_RADIUS };

    for (int32 y = -VOXEL_TREE_ROOT; y < VOXEL_TREE_HEIGHT; ++y)
    for (int32 z = -VOXEL_TREE_RADIUS; z <= VOXEL_TREE_RADIUS; ++z)
    for (int32 x = -VOXEL_TREE_RADIUS; x <= VOXEL_TREE_RADIUS; ++x) {
        if (tree->parts[voxel_tree_index(x, y, z)] == VOXEL_TREE_PART_NONE) {
            continue;
        }

        tree->min = { oms_min(tree->min.x, x), oms_min(tree->min.y, y), oms_min(tree->min.z, z) };
        tree->max = { oms_max(tree->max.x, x), oms_max(tree->max.y, y), oms_max(tree->max.z, z) };
        ++tree->count;
    }
}

#endif
