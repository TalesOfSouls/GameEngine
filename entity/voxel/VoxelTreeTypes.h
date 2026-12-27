/**
 * Tree types of the voxel worlds
 *
 * A tree is one entry of the inventory, placing it generates a random tree (cOMS/entity/voxel/VoxelTree.h) and writes it
 * as normal voxels into the map. The map doesn't know the tree afterwards, its voxels are saved, changed and removed
 * like all other voxels.
 *
 * The tree types are not stored in the map, only their catalog ids are persisted (hotbar).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_TREE_TYPES_H
#define COMS_ENTITY_VOXEL_VOXEL_TREE_TYPES_H

#include "../../stdlib/Stdlib.h"
#include "VoxelTree.h"
#include "VoxelTypes.h"

enum VoxelTreeType : uint16 {
    VOXEL_TREE_OAK,
    VOXEL_TREE_GIANT_OAK,
    VOXEL_TREE_BIRCH,
    VOXEL_TREE_MAPLE,
    VOXEL_TREE_CHERRY,
    VOXEL_TREE_WILLOW,
    VOXEL_TREE_PINE,
    VOXEL_TREE_SPRUCE,
    VOXEL_TREE_PALM,
    VOXEL_TREE_DEAD,

    VOXEL_TREE_TYPE_COUNT,
};

struct VoxelTreeTypeInfo {
    const char* name;

    // @type VoxelType
    uint8 wood;
    uint8 leaves;

    // Sizes in voxels (0.5 m)
    VoxelTreeParams params;
};

// Index = VoxelTreeType
// Parameters: shape, height, branches, hang, trunk radius, clear, lean, branch length + slope, leaf radius + flatness
static const VoxelTreeTypeInfo VOXEL_TREE_TYPES[VOXEL_TREE_TYPE_COUNT] = {
    {"Oak Tree", VOXEL_OAK_WOOD, VOXEL_OAK_LEAVES,
        {VOXEL_TREE_SHAPE_BROADLEAF, 13, 19, 6, 9, 0, 1.1f, 0.4f, 0.12f, 0.45f, 0.45f, 3.6f, 0.75f}},
    {"Giant Oak Tree", VOXEL_OAK_WOOD, VOXEL_OAK_LEAVES,
        {VOXEL_TREE_SHAPE_BROADLEAF, 28, 38, 10, 14, 0, 2.6f, 0.35f, 0.1f, 0.42f, 0.4f, 5.0f, 0.7f}},
    {"Birch Tree", VOXEL_BIRCH_WOOD, VOXEL_BIRCH_LEAVES,
        {VOXEL_TREE_SHAPE_BROADLEAF, 16, 24, 7, 10, 0, 0.6f, 0.4f, 0.08f, 0.2f, 0.7f, 2.4f, 1.0f}},
    {"Maple Tree", VOXEL_OAK_WOOD, VOXEL_AUTUMN_LEAVES,
        {VOXEL_TREE_SHAPE_BROADLEAF, 13, 20, 7, 10, 0, 0.9f, 0.35f, 0.08f, 0.36f, 0.6f, 3.3f, 0.9f}},
    {"Cherry Tree", VOXEL_PINE_WOOD, VOXEL_BLOSSOM_LEAVES,
        {VOXEL_TREE_SHAPE_BROADLEAF, 9, 13, 5, 7, 2, 0.8f, 0.4f, 0.2f, 0.55f, 0.4f, 3.0f, 0.65f}},
    {"Willow Tree", VOXEL_OAK_WOOD, VOXEL_WILLOW_LEAVES,
        {VOXEL_TREE_SHAPE_BROADLEAF, 13, 17, 7, 9, 9, 1.3f, 0.5f, 0.1f, 0.5f, 0.5f, 3.2f, 0.6f}},
    {"Pine Tree", VOXEL_PINE_WOOD, VOXEL_PINE_LEAVES,
        {VOXEL_TREE_SHAPE_CONIFER, 22, 34, 0, 0, 0, 0.9f, 0.35f, 0.02f, 0.0f, 0.0f, 5.0f, 1.0f}},
    {"Spruce Tree", VOXEL_PINE_WOOD, VOXEL_PINE_LEAVES,
        {VOXEL_TREE_SHAPE_CONIFER, 16, 26, 0, 0, 0, 0.8f, 0.1f, 0.01f, 0.0f, 0.0f, 6.5f, 1.0f}},
    {"Palm Tree", VOXEL_PALM_WOOD, VOXEL_PALM_LEAVES,
        {VOXEL_TREE_SHAPE_PALM, 13, 20, 7, 10, 0, 0.6f, 0.0f, 0.3f, 0.45f, 0.5f, 0.0f, 0.0f}},
    {"Dead Tree", VOXEL_DEAD_WOOD, VOXEL_DEAD_WOOD,
        {VOXEL_TREE_SHAPE_BROADLEAF, 11, 18, 5, 8, 0, 0.9f, 0.35f, 0.2f, 0.4f, 0.8f, 0.0f, 0.0f}},
};

/**
 * Voxel type of a tree part
 *
 * @param const VoxelTreeTypeInfo*  info    Tree type
 * @param byte                      part    VoxelTreePart (not none)
 *
 * @return uint8 VoxelType
 */
FORCE_INLINE
uint8 voxel_tree_voxel_type(const VoxelTreeTypeInfo* const info, byte part) NO_EXCEPT
{
    return part == VOXEL_TREE_PART_WOOD ? info->wood : info->leaves;
}

#endif
