/**
 * Voxel types of the terrain
 *
 * The type id is what the terrain storage persists (palette entries of a chunk)
 * and what the face buffer + voxel shader use (8 bit).
 * New types must be appended (the ids are stored in the map files) and need a color in voxel.fs, farterrain.fs
 * (+ the vulkan and directx version) and scene2_voxel_select.h.
 *
 * The ids from VOXEL_MODEL_FIRST on are objects that are baked into the terrain (VoxelModel.h):
 * the voxel is drawn as the model of the object, for everything else (meshes, collision, surface) it is empty.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_TYPES_H
#define COMS_ENTITY_VOXEL_VOXEL_TYPES_H

#include "../../stdlib/Stdlib.h"

enum VoxelType : uint16 {
    VOXEL_AIR,
    VOXEL_GRASS,
    VOXEL_DIRT,
    VOXEL_STONE,
    VOXEL_SAND,
    VOXEL_SNOW,

    // Placed water (lakes, rivers, waterfalls), not solid like all liquids. Drawn by the water pass (VoxelLiquidFaces.h).
    // The sea + the lakes of the generator aren't voxels, they are the liquid layer of the terrain (VoxelLiquid.h)
    VOXEL_WATER,

    VOXEL_GRAVEL,
    VOXEL_CLAY,
    VOXEL_COBBLESTONE,
    VOXEL_PLANKS,
    VOXEL_BRICK,
    VOXEL_ICE,
    VOXEL_BASALT,

    // Invisible in the game (collision only), the editor draws it dithered
    VOXEL_BARRIER,

    // Parts of the generated trees (VoxelTreeTypes.h), also available as single voxels
    // voxel.fs needs the range of the leaves (VOXEL_TYPE_LEAVES_FIRST/_LAST)
    VOXEL_OAK_WOOD,
    VOXEL_BIRCH_WOOD,
    VOXEL_PINE_WOOD,
    VOXEL_PALM_WOOD,
    VOXEL_DEAD_WOOD,
    VOXEL_OAK_LEAVES,
    VOXEL_BIRCH_LEAVES,
    VOXEL_PINE_LEAVES,
    VOXEL_WILLOW_LEAVES,
    VOXEL_AUTUMN_LEAVES,
    VOXEL_BLOSSOM_LEAVES,
    VOXEL_PALM_LEAVES,

    // Same rules as water, different liquids don't mix
    VOXEL_SWAMP,
    VOXEL_LAVA,
    VOXEL_POISON,

    // Surfaces with their own reflection, refraction, roughness, ... Same order as VoxelMaterialPreset (VoxelMaterial.h)
    // voxel.vs needs the first + last type (VOXEL_TYPE_MATERIAL_FIRST/_LAST), there can't be other types between them
    VOXEL_MIRROR,
    VOXEL_GOLD,
    VOXEL_COPPER,
    VOXEL_STEEL,
    VOXEL_IRON,
    VOXEL_GLASS,
    VOXEL_FROSTED_GLASS,
    VOXEL_RUBY,
    VOXEL_DIAMOND,
    VOXEL_MARBLE,
    VOXEL_GRANITE,
    VOXEL_PORCELAIN,
    VOXEL_CAR_PAINT,
    VOXEL_PEARL,
    VOXEL_RUBBER,
    VOXEL_VELVET,
    VOXEL_JADE,
    VOXEL_OBSIDIAN,
    VOXEL_NEON,
    VOXEL_GLOWING_STONE,
    VOXEL_EMERALD,
    VOXEL_AMBER,
    VOXEL_SILVER,

    // Buildings, ruins + roads
    VOXEL_STONE_BRICKS,
    VOXEL_MOSSY_STONE,
    VOXEL_SANDSTONE,
    VOXEL_PLASTER,
    VOXEL_ROOF_TILES,
    VOXEL_THATCH,
    VOXEL_MUD,
    VOXEL_DIRT_PATH,

    // More liquids, same order as VoxelLiquidKind (VoxelLiquid.h)
    VOXEL_TAR,
    VOXEL_SLIME,
    VOXEL_QUICKSAND,
    VOXEL_BOILING_MUD,
    VOXEL_BLOOD,
    VOXEL_OIL,
    VOXEL_MANA,
    VOXEL_QUICKSILVER,

    VOXEL_TYPE_COUNT,
};

// Voxel id of a baked object = first id + model * 4 + rotation around y in 90 degree steps
// The meshers rely on the high bit: a byte shuffle returns 0 for these ids
#define VOXEL_MODEL_FIRST 128
#define VOXEL_MODEL_ROTATIONS 4
#define VOXEL_MODEL_MAX ((256 - VOXEL_MODEL_FIRST) / VOXEL_MODEL_ROTATIONS)
static_assert(VOXEL_TYPE_COUNT <= VOXEL_MODEL_FIRST, "The voxel types overlap the baked objects");

// Number of objects that can be baked, set by the application
#ifndef VOXEL_MODEL_COUNT
    #define VOXEL_MODEL_COUNT VOXEL_MODEL_MAX
#endif
static_assert(VOXEL_MODEL_COUNT <= VOXEL_MODEL_MAX, "Too many baked objects for the 8 bit voxel id");

enum VoxelTypeFlag : uint32 {
    // Blocks movement and can be targeted by the editor
    VOXEL_FLAG_SOLID = 1 << 0,

    // Hides the faces of the neighbors (opaque)
    VOXEL_FLAG_OCCLUDES = 1 << 1,

    // Has faces
    VOXEL_FLAG_VISIBLE = 1 << 2,

    // Only visible in the editor (e.g. barrier)
    VOXEL_FLAG_EDITOR_ONLY = 1 << 3,

    // Part of a tree: the wood that stands on the ground is its trunk, everything else its crown (VoxelSurfaceGap.h).
    // There is no stone below it if the distant LODs draw the column as solid
    VOXEL_FLAG_TREE = 1 << 4,

    // The wood of a new tree replaces it
    VOXEL_FLAG_LEAVES = 1 << 5,

    // You can swim in it, everything that is placed replaces it
    VOXEL_FLAG_LIQUID = 1 << 6,

    // Drawn by the material pass of the renderer (VoxelMaterial.h)
    VOXEL_FLAG_MATERIAL = 1 << 7,
};

struct VoxelTypeInfo {
    // Localization key and fallback name
    const char* name;

    // sRGB 0xRRGGBB, used for the inventory icons (the shader has its own linear colors)
    uint32 color;

    uint32 flags;
};

// Size of the color tables per voxel type (shaders + GpuFrameUniforms), min(type, VOXEL_COLORS - 1) = unknown
#define VOXEL_COLORS 80
static_assert(VOXEL_TYPE_COUNT < VOXEL_COLORS, "The color tables of the shaders are too small");

// Entries of the flag tables of the SIMD paths (5 byte shuffles), all larger ids (baked objects) have no flags
#define VOXEL_TABLE_SIZE 80
static_assert(VOXEL_TYPE_COUNT <= VOXEL_TABLE_SIZE, "The flag tables of the SIMD paths are too small");

#define VOXEL_FLAGS_BLOCK (VOXEL_FLAG_SOLID | VOXEL_FLAG_OCCLUDES | VOXEL_FLAG_VISIBLE)

// Index = VoxelType
static CONSTEXPR VoxelTypeInfo VOXEL_TYPES[VOXEL_TYPE_COUNT] = {
    {"Air", 0x000000, 0},
    {"Grass", 0x5C9E3D, VOXEL_FLAGS_BLOCK},
    {"Dirt", 0x785436, VOXEL_FLAGS_BLOCK},
    {"Stone", 0x808085, VOXEL_FLAGS_BLOCK},
    {"Sand", 0xDBCC8C, VOXEL_FLAGS_BLOCK},
    {"Snow", 0xF2F5FA, VOXEL_FLAGS_BLOCK},
    {"Water", 0x336BC7, VOXEL_FLAG_LIQUID},
    {"Gravel", 0x8A8279, VOXEL_FLAGS_BLOCK},
    {"Clay", 0xA86F5A, VOXEL_FLAGS_BLOCK},
    {"Cobblestone", 0x6B6B6B, VOXEL_FLAGS_BLOCK},
    {"Planks", 0xA8804A, VOXEL_FLAGS_BLOCK},
    {"Brick", 0x9C4535, VOXEL_FLAGS_BLOCK},
    {"Ice", 0xA8D4F0, VOXEL_FLAGS_BLOCK},
    {"Basalt", 0x3A3A40, VOXEL_FLAGS_BLOCK},
    {"Barrier", 0xE05AE0, VOXEL_FLAG_SOLID | VOXEL_FLAG_VISIBLE | VOXEL_FLAG_EDITOR_ONLY},
    {"Oak Wood", 0x8C6642, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_TREE},
    {"Birch Wood", 0xD9D5C8, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_TREE},
    {"Pine Wood", 0x7A5538, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_TREE},
    {"Palm Wood", 0x94744C, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_TREE},
    {"Dead Wood", 0x857B70, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_TREE},
    {"Oak Leaves", 0x3F7A2A, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_TREE | VOXEL_FLAG_LEAVES},
    {"Birch Leaves", 0x7FAE3E, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_TREE | VOXEL_FLAG_LEAVES},
    {"Pine Leaves", 0x33704C, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_TREE | VOXEL_FLAG_LEAVES},
    {"Willow Leaves", 0x6E9A45, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_TREE | VOXEL_FLAG_LEAVES},
    {"Autumn Leaves", 0xC9682A, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_TREE | VOXEL_FLAG_LEAVES},
    {"Blossom Leaves", 0xE59BB8, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_TREE | VOXEL_FLAG_LEAVES},
    {"Palm Leaves", 0x4E9433, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_TREE | VOXEL_FLAG_LEAVES},
    {"Swamp Water", 0x4C5F2A, VOXEL_FLAG_LIQUID},
    {"Lava", 0xF0641E, VOXEL_FLAG_LIQUID},
    {"Poison", 0x39FF14, VOXEL_FLAG_LIQUID},
    {"Mirror", 0xF2F4F6, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Gold", 0xFFD05A, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Copper", 0xF0A07A, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Brushed Steel", 0xB4B8BE, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Wrought Iron", 0x55565A, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Glass", 0xE8F6F2, VOXEL_FLAG_SOLID | VOXEL_FLAG_VISIBLE | VOXEL_FLAG_MATERIAL},
    {"Frosted Glass", 0xDCEEF5, VOXEL_FLAG_SOLID | VOXEL_FLAG_VISIBLE | VOXEL_FLAG_MATERIAL},
    {"Ruby", 0xE0203C, VOXEL_FLAG_SOLID | VOXEL_FLAG_VISIBLE | VOXEL_FLAG_MATERIAL},
    {"Diamond", 0xF4F8FF, VOXEL_FLAG_SOLID | VOXEL_FLAG_VISIBLE | VOXEL_FLAG_MATERIAL},
    {"Marble", 0xECE8E0, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Polished Granite", 0x9A8580, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Porcelain", 0xF4F1EA, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Car Paint", 0x1C4FB8, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Pearl", 0xEDE4E6, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Rubber", 0x2A2A2C, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Velvet", 0x7A1230, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Jade", 0x4FA878, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Obsidian", 0x18161C, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Neon", 0x30F0E0, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Glowing Stone", 0x3A2A24, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Emerald", 0x20C870, VOXEL_FLAG_SOLID | VOXEL_FLAG_VISIBLE | VOXEL_FLAG_MATERIAL},
    {"Amber", 0xFFA020, VOXEL_FLAG_SOLID | VOXEL_FLAG_VISIBLE | VOXEL_FLAG_MATERIAL},
    {"Silver", 0xF4F3EE, VOXEL_FLAGS_BLOCK | VOXEL_FLAG_MATERIAL},
    {"Stone Bricks", 0x9C978C, VOXEL_FLAGS_BLOCK},
    {"Mossy Stone", 0x66754F, VOXEL_FLAGS_BLOCK},
    {"Sandstone", 0xC88F5C, VOXEL_FLAGS_BLOCK},
    {"Plaster", 0xE6DCC8, VOXEL_FLAGS_BLOCK},
    {"Roof Tiles", 0x46566B, VOXEL_FLAGS_BLOCK},
    {"Thatch", 0xC4A24E, VOXEL_FLAGS_BLOCK},
    {"Mud", 0x4A3526, VOXEL_FLAGS_BLOCK},
    {"Dirt Path", 0x9A8060, VOXEL_FLAGS_BLOCK},
    {"Tar", 0x1C1814, VOXEL_FLAG_LIQUID},
    {"Liquid Slime", 0x62D63C, VOXEL_FLAG_LIQUID},
    {"Quicksand", 0xBFA066, VOXEL_FLAG_LIQUID},
    {"Boiling Mud", 0x5C4430, VOXEL_FLAG_LIQUID},
    {"Blood", 0x7A0C0C, VOXEL_FLAG_LIQUID},
    {"Oil", 0x2E241A, VOXEL_FLAG_LIQUID},
    {"Mana", 0x36B4FF, VOXEL_FLAG_LIQUID},
    {"Quicksilver", 0xC8CCD2, VOXEL_FLAG_LIQUID},
};

/**
 * Checks if a voxel is a baked object
 *
 * @param uint32 type Voxel type
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_is_model(uint32 type) NO_EXCEPT
{
    return type >= VOXEL_MODEL_FIRST;
}

/**
 * Checks if this version knows a stored voxel type
 *
 * @param uint32 type Voxel type
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_type_is_valid(uint32 type) NO_EXCEPT
{
    return type < VOXEL_TYPE_COUNT
        || (type >= VOXEL_MODEL_FIRST
            && type < VOXEL_MODEL_FIRST + VOXEL_MODEL_COUNT * VOXEL_MODEL_ROTATIONS
        );
}

/**
 * Flags of a voxel type (baked objects have none, they behave like air)
 *
 * @param uint32 type Voxel type
 *
 * @return uint32 VoxelTypeFlag
 */
FORCE_INLINE
uint32 voxel_flags(uint32 type) NO_EXCEPT
{
    if (voxel_is_model(type)) {
        return 0;
    }

    ASSERT_TRUE(type < VOXEL_TYPE_COUNT);

    return VOXEL_TYPES[type].flags;
}

/**
 * Checks if a voxel blocks movement / can be targeted
 *
 * @param uint32 type Voxel type
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_type_is_solid(uint32 type) NO_EXCEPT
{
    return (voxel_flags(type) & VOXEL_FLAG_SOLID) != 0;
}

/**
 * Checks if a voxel is a liquid
 *
 * @param uint32 type Voxel type
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_is_liquid(uint32 type) NO_EXCEPT
{
    return (voxel_flags(type) & VOXEL_FLAG_LIQUID) != 0;
}

/**
 * Checks if something can be placed into a voxel (empty or a liquid)
 *
 * @param int32 type Voxel type, VOXEL_UNKNOWN is possible
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_is_replaceable(int32 type) NO_EXCEPT
{
    return type == VOXEL_AIR || (type > 0 && voxel_is_liquid((uint32) type));
}

/**
 * Checks if the face of a voxel towards a neighbor is visible
 *
 * A face is visible if the voxel has faces and the neighbor doesn't hide it. Non occluding voxels
 * (e.g. barrier) don't hide the faces of other types, but neighbors of the same type merge.
 *
 * @param uint32    type        Voxel type
 * @param uint32    neighbor    Neighbor type
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_face_is_visible(uint32 type, uint32 neighbor) NO_EXCEPT
{
    if (!(voxel_flags(type) & VOXEL_FLAG_VISIBLE)) {
        return false;
    }

    return !(voxel_flags(neighbor) & VOXEL_FLAG_OCCLUDES)
        && neighbor != type;
}

/**
 * Returns the material of a column at a depth below its highest voxel (stored surfaces)
 *
 * The coarse LODs only know the highest voxel + its type, the layers below follow the generator rules
 * (grass/snow -> 3 dirt, sand -> 3 sand, then stone, all other types continue down 3 voxels).
 * Trees continue down to the ground (only if the gaps below their crowns are unknown, see VoxelSurfaceGap.h).
 *
 * @param int32 top_type    Type of the highest voxel
 * @param int32 depth       Depth below the highest voxel (0 = highest voxel)
 *
 * @return uint16 VoxelType
 */
FORCE_INLINE
uint16 voxel_world_surface_material(int32 top_type, int32 depth) NO_EXCEPT
{
    ASSERT_TRUE(top_type >= 0 && top_type < VOXEL_TYPE_COUNT);

    if (depth <= 0 || (VOXEL_TYPES[top_type].flags & VOXEL_FLAG_TREE)) {
        return (uint16) top_type;
    } else if (depth > 3) {
        return VOXEL_STONE;
    } else if (top_type == VOXEL_GRASS || top_type == VOXEL_SNOW) {
        return VOXEL_DIRT;
    }

    return (uint16) top_type;
}

#endif
