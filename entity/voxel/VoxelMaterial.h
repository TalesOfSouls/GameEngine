/**
 * Surface materials: reflection, refraction, roughness, ... of the material voxels + the material objects
 *
 * The presets up to VOXEL_MATERIAL_SILVER are available as voxel types (VOXEL_MIRROR, ...) with fixed values. The material object
 * (EDITOR_OBJECT_TYPE_MATERIAL) starts with the values of a preset, all of them can be changed in its properties window.
 *
 * Only the OpenGL renderer draws the materials (scene2_material_opengl.h), the other ones use the color of the voxel type.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_MATERIAL_H
#define COMS_ENTITY_VOXEL_VOXEL_MATERIAL_H

#include "../../stdlib/Stdlib.h"
#include "VoxelTypes.h"

// Materials with a higher transmission are see-through: they are drawn after everything else + don't throw a shadow
// WARNING: Same value as MATERIAL_TRANSMISSION_MIN in Scene2MaterialOpengl.h
#define VOXEL_MATERIAL_TRANSMISSION_MIN 0.01f

// Stored in the map files (material objects) -> only append
enum VoxelMaterialPreset : byte {
    // The values were changed by the user
    VOXEL_MATERIAL_CUSTOM,

    // Same order as the voxel types from VOXEL_MIRROR on
    VOXEL_MATERIAL_MIRROR,
    VOXEL_MATERIAL_GOLD,
    VOXEL_MATERIAL_COPPER,
    VOXEL_MATERIAL_STEEL,
    VOXEL_MATERIAL_IRON,
    VOXEL_MATERIAL_GLASS,
    VOXEL_MATERIAL_FROSTED_GLASS,
    VOXEL_MATERIAL_RUBY,
    VOXEL_MATERIAL_DIAMOND,
    VOXEL_MATERIAL_MARBLE,
    VOXEL_MATERIAL_GRANITE,
    VOXEL_MATERIAL_PORCELAIN,
    VOXEL_MATERIAL_CAR_PAINT,
    VOXEL_MATERIAL_PEARL,
    VOXEL_MATERIAL_RUBBER,
    VOXEL_MATERIAL_VELVET,
    VOXEL_MATERIAL_JADE,
    VOXEL_MATERIAL_OBSIDIAN,
    VOXEL_MATERIAL_NEON,
    VOXEL_MATERIAL_GLOWING_STONE,
    VOXEL_MATERIAL_EMERALD,
    VOXEL_MATERIAL_AMBER,
    VOXEL_MATERIAL_SILVER,

    // Only for material objects, there is no voxel type
    VOXEL_MATERIAL_AGED_BRONZE,
    VOXEL_MATERIAL_OPAL,
    VOXEL_MATERIAL_WAX,
    VOXEL_MATERIAL_SILK,

    VOXEL_MATERIAL_PRESET_COUNT,
};

// Structure of the surface, stored in the map files -> only append
// WARNING: Same order as MATERIAL_PATTERN_* in Scene2MaterialOpengl.h
enum VoxelMaterialPattern : byte {
    VOXEL_MATERIAL_PATTERN_NONE,

    // Veins in the pattern color (marble)
    VOXEL_MATERIAL_PATTERN_VEINS,

    // Fine scratches in one direction (brushed metal)
    VOXEL_MATERIAL_PATTERN_BRUSHED,

    // Small glittering plates (car paint)
    VOXEL_MATERIAL_PATTERN_FLAKES,

    // Round dents (hammered metal)
    VOXEL_MATERIAL_PATTERN_HAMMERED,

    // Soft waves (old glass)
    VOXEL_MATERIAL_PATTERN_WAVES,

    // Grains in the pattern color (granite)
    VOXEL_MATERIAL_PATTERN_SPECKLES,

    // Threads (fabric)
    VOXEL_MATERIAL_PATTERN_WEAVE,

    // Growth rings + fibers along x (polished wood)
    VOXEL_MATERIAL_PATTERN_WOOD,

    // Plates with gaps in the pattern color between them (dry mud, old ice)
    VOXEL_MATERIAL_PATTERN_CRACKS,

    // Square tiles, the joints have the pattern color (floors, mosaics)
    VOXEL_MATERIAL_PATTERN_TILES,

    VOXEL_MATERIAL_PATTERN_COUNT,
};

// Shape of a material object, stored in the map files -> only append
// Every shape has a size of 1 m, the scale of the object changes it
enum VoxelMaterialShape : byte {
    VOXEL_MATERIAL_SHAPE_SPHERE,
    VOXEL_MATERIAL_SHAPE_BOX,
    VOXEL_MATERIAL_SHAPE_CYLINDER,
    VOXEL_MATERIAL_SHAPE_TORUS,
    VOXEL_MATERIAL_SHAPE_GEM,

    VOXEL_MATERIAL_SHAPE_COUNT,
};

// Part of the state of the material objects (saved with the map) -> only append
struct VoxelMaterial {
    // sRGB 0xRRGGBB: color of the surface, reflection of metals, tint of the light that passes a see-through material
    uint32 color;

    // 0 = plastic, stone, glass, ... (white reflections), 1 = metal (reflections in its color)
    f32 metallic;

    // 0 = sharp reflections, 1 = matt
    f32 roughness;

    // Strength of the reflections of non-metals, 0.5 = common materials
    f32 specular;

    // Part of the light that passes the material, 1 = glass
    f32 transmission;

    // Index of refraction: how much the light is bent, 1 = air, 1.33 = water, 1.5 = glass, 2.4 = diamond
    f32 ior;

    // Splits the light into its colors
    f32 dispersion;

    // Strength of the tint per meter
    f32 density;

    // Second, transparent layer on top (lacquer)
    f32 clear_coat;
    f32 clear_coat_roughness;

    // Rainbow colors that depend on the view angle + the thickness of the film that causes them
    f32 iridescence;
    f32 film;

    // Soft glow at the edges (fabric)
    f32 sheen;

    // The light spreads below the surface (wax, jade, skin)
    f32 subsurface;

    // Stretches the highlights along the surface (brushed metal)
    f32 anisotropy;

    // Brightness of the glow, the material also lights up its surroundings
    f32 glow;

    // sRGB 0xRRGGBB
    uint32 glow_color;
    uint32 pattern_color;

    // Details per meter
    f32 pattern_scale;
    f32 pattern_strength;

    // @type VoxelMaterialPattern
    byte pattern;
    byte reserved[3];
};

// Index = VoxelMaterialPreset, a custom material starts as plain gray plastic
// color, metallic, roughness, specular, transmission, ior, dispersion, density, clear coat, clear coat roughness,
// iridescence, film, sheen, subsurface, anisotropy, glow, glow color, pattern color, pattern scale, pattern strength, pattern
static CONSTEXPR VoxelMaterial VOXEL_MATERIALS[VOXEL_MATERIAL_PRESET_COUNT] = {
    // Custom
    {0xB0B0B0, 0.0f, 0.4f, 0.5f, 0.0f, 1.5f, 0.0f, 1.0f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x404040, 4.0f, 0.5f, VOXEL_MATERIAL_PATTERN_NONE},
    // Mirror
    {0xF2F4F6, 1.0f, 0.0f, 0.5f, 0.0f, 1.5f, 0.0f, 1.0f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x404040, 4.0f, 0.5f, VOXEL_MATERIAL_PATTERN_NONE},
    // Gold
    {0xFFD05A, 1.0f, 0.16f, 0.5f, 0.0f, 1.5f, 0.0f, 1.0f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x404040, 4.0f, 0.5f, VOXEL_MATERIAL_PATTERN_NONE},
    // Copper
    {0xF0A07A, 1.0f, 0.24f, 0.5f, 0.0f, 1.5f, 0.0f, 1.0f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x404040, 9.0f, 0.5f, VOXEL_MATERIAL_PATTERN_HAMMERED},
    // Brushed steel
    {0xB4B8BE, 1.0f, 0.34f, 0.5f, 0.0f, 1.5f, 0.0f, 1.0f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.0f, 0.85f, 0.0f, 0xFFFFFF, 0x404040, 60.0f, 0.6f, VOXEL_MATERIAL_PATTERN_BRUSHED},
    // Wrought iron
    {0x55565A, 0.9f, 0.55f, 0.5f, 0.0f, 1.5f, 0.0f, 1.0f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x6A3A20, 6.0f, 0.7f, VOXEL_MATERIAL_PATTERN_HAMMERED},
    // Glass
    {0xE8F6F2, 0.0f, 0.0f, 0.5f, 1.0f, 1.5f, 0.0f, 0.4f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x404040, 4.0f, 0.5f, VOXEL_MATERIAL_PATTERN_NONE},
    // Frosted glass
    {0xDCEEF5, 0.0f, 0.5f, 0.5f, 0.92f, 1.45f, 0.0f, 0.6f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x404040, 4.0f, 0.5f, VOXEL_MATERIAL_PATTERN_NONE},
    // Ruby
    {0xE0203C, 0.0f, 0.02f, 0.9f, 0.95f, 1.77f, 0.1f, 2.0f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x404040, 4.0f, 0.5f, VOXEL_MATERIAL_PATTERN_NONE},
    // Diamond
    {0xF4F8FF, 0.0f, 0.0f, 1.0f, 1.0f, 2.42f, 0.8f, 0.2f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x404040, 4.0f, 0.5f, VOXEL_MATERIAL_PATTERN_NONE},
    // Marble
    {0xECE8E0, 0.0f, 0.18f, 0.5f, 0.0f, 1.5f, 0.0f, 1.0f, 0.5f, 0.05f, 0.0f, 0.5f, 0.0f, 0.15f, 0.0f, 0.0f, 0xFFFFFF, 0x4A4E58, 1.1f, 0.8f, VOXEL_MATERIAL_PATTERN_VEINS},
    // Polished granite
    {0x9A8580, 0.0f, 0.25f, 0.5f, 0.0f, 1.5f, 0.0f, 1.0f, 0.6f, 0.05f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x2A2628, 22.0f, 0.9f, VOXEL_MATERIAL_PATTERN_SPECKLES},
    // Porcelain
    {0xF4F1EA, 0.0f, 0.35f, 0.5f, 0.0f, 1.5f, 0.0f, 1.0f, 1.0f, 0.02f, 0.0f, 0.5f, 0.0f, 0.25f, 0.0f, 0.0f, 0xFFFFFF, 0x404040, 4.0f, 0.5f, VOXEL_MATERIAL_PATTERN_NONE},
    // Car paint
    {0x1C4FB8, 0.6f, 0.4f, 0.5f, 0.0f, 1.5f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x8AB4FF, 60.0f, 0.6f, VOXEL_MATERIAL_PATTERN_FLAKES},
    // Pearl
    {0xEDE4E6, 0.0f, 0.3f, 0.7f, 0.0f, 1.5f, 0.0f, 1.0f, 0.6f, 0.08f, 0.8f, 0.45f, 0.0f, 0.3f, 0.0f, 0.0f, 0xFFFFFF, 0x404040, 4.0f, 0.5f, VOXEL_MATERIAL_PATTERN_NONE},
    // Rubber
    {0x2A2A2C, 0.0f, 0.9f, 0.3f, 0.0f, 1.5f, 0.0f, 1.0f, 0.0f, 0.05f, 0.0f, 0.5f, 0.1f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x404040, 4.0f, 0.5f, VOXEL_MATERIAL_PATTERN_NONE},
    // Velvet
    {0x7A1230, 0.0f, 1.0f, 0.1f, 0.0f, 1.5f, 0.0f, 1.0f, 0.0f, 0.05f, 0.0f, 0.5f, 1.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x3A0616, 40.0f, 0.4f, VOXEL_MATERIAL_PATTERN_WEAVE},
    // Jade
    {0x4FA878, 0.0f, 0.22f, 0.6f, 0.0f, 1.6f, 0.0f, 1.0f, 0.3f, 0.05f, 0.0f, 0.5f, 0.0f, 1.0f, 0.0f, 0.0f, 0xFFFFFF, 0xB8E0C0, 1.4f, 0.45f, VOXEL_MATERIAL_PATTERN_VEINS},
    // Obsidian
    {0x18161C, 0.0f, 0.03f, 0.8f, 0.0f, 1.5f, 0.0f, 1.0f, 0.0f, 0.05f, 0.15f, 0.6f, 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x404040, 2.0f, 0.3f, VOXEL_MATERIAL_PATTERN_WAVES},
    // Neon
    {0x30F0E0, 0.0f, 0.3f, 0.5f, 0.0f, 1.5f, 0.0f, 1.0f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 1.5f, 0x30F0E0, 0x404040, 4.0f, 0.5f, VOXEL_MATERIAL_PATTERN_NONE},
    // Glowing stone
    {0x3A2A24, 0.0f, 0.7f, 0.5f, 0.0f, 1.5f, 0.0f, 1.0f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.25f, 0xFF6010, 0xFF9030, 3.0f, 1.0f, VOXEL_MATERIAL_PATTERN_VEINS},
    // Emerald
    {0x20C870, 0.0f, 0.01f, 0.9f, 0.95f, 1.6f, 0.2f, 2.0f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x404040, 4.0f, 0.5f, VOXEL_MATERIAL_PATTERN_NONE},
    // Amber
    {0xFFA020, 0.0f, 0.05f, 0.6f, 0.9f, 1.55f, 0.0f, 2.5f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.5f, 0.0f, 0.0f, 0xFFFFFF, 0x7A3A08, 3.0f, 0.4f, VOXEL_MATERIAL_PATTERN_VEINS},
    // Silver
    {0xF4F3EE, 1.0f, 0.12f, 0.5f, 0.0f, 1.5f, 0.0f, 1.0f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x404040, 4.0f, 0.5f, VOXEL_MATERIAL_PATTERN_NONE},
    // Aged bronze
    {0x8C6A3A, 0.8f, 0.45f, 0.5f, 0.0f, 1.5f, 0.0f, 1.0f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0xFFFFFF, 0x4FA08A, 2.2f, 1.0f, VOXEL_MATERIAL_PATTERN_VEINS},
    // Opal
    {0xF0F2F4, 0.0f, 0.2f, 0.7f, 0.0f, 1.45f, 0.0f, 1.0f, 0.8f, 0.03f, 1.0f, 0.6f, 0.0f, 0.8f, 0.0f, 0.0f, 0xFFFFFF, 0x80FFD0, 14.0f, 0.5f, VOXEL_MATERIAL_PATTERN_FLAKES},
    // Wax
    {0xF2D9A0, 0.0f, 0.45f, 0.4f, 0.0f, 1.44f, 0.0f, 1.0f, 0.0f, 0.05f, 0.0f, 0.5f, 0.0f, 1.0f, 0.0f, 0.0f, 0xFFFFFF, 0x404040, 4.0f, 0.5f, VOXEL_MATERIAL_PATTERN_NONE},
    // Silk
    {0x2E5FA8, 0.0f, 0.35f, 0.6f, 0.0f, 1.5f, 0.0f, 1.0f, 0.0f, 0.05f, 0.0f, 0.5f, 0.8f, 0.0f, 0.7f, 0.0f, 0xFFFFFF, 0x1C3C70, 90.0f, 0.2f, VOXEL_MATERIAL_PATTERN_WEAVE},
};

static_assert(
    VOXEL_SILVER - VOXEL_MIRROR == VOXEL_MATERIAL_SILVER - VOXEL_MATERIAL_MIRROR,
    "The material voxel types need the same order as the presets"
);

// Voxel types with a material
#define VOXEL_MATERIAL_VOXEL_COUNT (VOXEL_MATERIAL_SILVER - VOXEL_MATERIAL_MIRROR + 1)

/**
 * Checks if a voxel type is drawn by the material pass
 *
 * @param uint32 type Voxel type
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_is_material(uint32 type) NO_EXCEPT
{
    return (voxel_flags(type) & VOXEL_FLAG_MATERIAL) != 0;
}

/**
 * Material of a voxel type
 *
 * @param uint32 type Voxel type (voxel_is_material)
 *
 * @return const VoxelMaterial*
 */
FORCE_INLINE
const VoxelMaterial* voxel_material(uint32 type) NO_EXCEPT
{
    ASSERT_TRUE(voxel_is_material(type));

    return &VOXEL_MATERIALS[type - VOXEL_MIRROR + VOXEL_MATERIAL_MIRROR];
}

/**
 * Checks if the background is visible through a material
 *
 * @param const VoxelMaterial* material Material
 *
 * @return bool
 */
FORCE_INLINE
bool voxel_material_is_transparent(const VoxelMaterial* const material) NO_EXCEPT
{
    return material->transmission > VOXEL_MATERIAL_TRANSMISSION_MIN;
}

#endif
