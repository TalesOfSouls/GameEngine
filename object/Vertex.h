/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_OBJECT_VERTEX_H
#define COMS_OBJECT_VERTEX_H

#include "../stdlib/Stdlib.h"

struct Vertex4DSamplerTextureColor {
    v4_f32 position;
    // <= 0 = solid color, 1 = font atlas, 2 = ui atlas
    int32 sampler;

    // Texture coordinates, only used if sampler > 0
    v2_f32 tex_coord;
    uint32 color;
};

struct Vertex3D {
    v3_f32 position;
    v3_f32 normal;
    v2_f32 tex_coord;
    v4_f32 color;
};

struct Vertex3DNormal {
    v3_f32 position;
    v3_f32 normal;
};

// Same layout as an interleaved mesh with position + normal (Mesh.cpp)
static_assert(sizeof(Vertex3DNormal) == 6 * sizeof(f32), "Vertex3DNormal must be tightly packed");

struct Vertex3DSamplerTextureColor {
    v3_f32 position;
    // <= 0 = solid color, 1 = font atlas, 2 = ui atlas
    int32 sampler;

    // Texture coordinates, only used if sampler > 0
    v2_f32 tex_coord;

    uint32 color;
};

struct Vertex3DTextureColor {
    v3_f32 position;

    // Texture coordinates, only used if color == 0
    v2_f32 tex_coord;

    // 0 = use the texture instead
    uint32 color;
};

struct Vertex3DColor {
    v3_f32 position;
    v4_f32 color;
};

struct Vertex2DTexture {
    v2_f32 position;
    v2_f32 tex_coord;
};

struct Vertex2DSamplerTextureColor {
    v2_f32 position;
    // <= 0 = solid color, 1 = font atlas, 2 = ui atlas
    int32 sampler;

    // Texture coordinates, only used if sampler > 0
    v2_f32 tex_coord;
    uint32 color;
};

enum VertexType {
    VERTEX_TYPE_POSITION = 1,
    VERTEX_TYPE_NORMAL = 2,
    VERTEX_TYPE_TEXTURE_COORD = 4,
    VERTEX_TYPE_COLOR = 8,
    VERTEX_TYPE_ALL = 15,
};

const CONSTEXPR int32 _GPUAPI_ATTRIBUTE_STRIDE[] = {
    sizeof(Vertex3D), // GPU_ATTRIBUTE_TYPE_VERTEX_3D
    sizeof(Vertex3DNormal), // GPU_ATTRIBUTE_TYPE_VERTEX_3D_NORMAL
    sizeof(Vertex3DColor), // GPU_ATTRIBUTE_TYPE_VERTEX_3D_COLOR
    sizeof(Vertex3DTextureColor), // GPU_ATTRIBUTE_TYPE_VERTEX_3D_TEXTURE_COLOR
    sizeof(Vertex3DSamplerTextureColor), // GPU_ATTRIBUTE_TYPE_VERTEX_3D_SAMPLER_TEXTURE_COLOR
    sizeof(Vertex2DTexture), // GPU_ATTRIBUTE_TYPE_VERTEX_2D_TEXTURE
    sizeof(Vertex2DSamplerTextureColor), // GPU_ATTRIBUTE_TYPE_VERTEX_2D_SAMPLER_TEXTURE_COLOR
};

#endif