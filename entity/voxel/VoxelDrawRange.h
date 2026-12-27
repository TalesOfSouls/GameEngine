/**
 * Face range of one terrain chunk (software, vulkan + directx renderers)
 *
 * Output of the terrain selection (scene2_voxel_select.h), own file: the render scene data (Scene2Render) holds
 * ranges too and scene2_voxel_select.h includes Scene2Render.h.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_DRAW_RANGE_H
#define COMS_ENTITY_VOXEL_VOXEL_DRAW_RANGE_H

#include "../../stdlib/Stdlib.h"

// Source of the faces of a range
enum VoxelDrawSource : int32 {
    // Active near buffer (VoxelWorldNearBuffer::instances)
    VOXEL_DRAW_SOURCE_NEAR,

    // Static world (VoxelWorldMesh::instances)
    VOXEL_DRAW_SOURCE_STATIC,

    VOXEL_DRAW_SOURCE_COUNT,
};

// Faces of one terrain chunk, drawn with the same block scale + offset
struct VoxelDrawRange {
    // VOXEL_INSTANCE_UINT32 per face
    const uint32* faces;

    // Faces per direction (index = VoxelFaceDirection, stored in VOXEL_FACE_ORDER)
    const uint16* face_count;

    // First face in the face buffer of the source + number of faces
    uint32 first;
    uint32 count;

    // @type VoxelDrawSource
    int32 source;
    int32 lod;

    // Chunk coordinate in the current map window
    v3_int32 chunk;

    // Block size in x/z of the LOD (1 << lod)
    f32 scale;

    // Offset of the face buffer [voxels] (map window of the buffer)
    f32 offset[3];
};

#endif
