/**
 * Image of the whole map for the map view (hotkey M)
 *
 * Created with the map by voxel_map_create_tiles and stored in the map directory:
 *      world source input: from a mip level of the world source (level 3 = 128 m per pixel = 1040 x 679 pixels),
 *      colored with the same surface rules as the terrain + hill shading, water, cities and the tower
 *      generator input: painted from the regions (4 voxels per pixel for a 512 m map)
 * The map open job loads it and paints the map window on top (modifications), the render thread uploads it
 * once its version changed.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENTITY_VOXEL_VOXEL_WORLD_MAP_IMAGE_H
#define COMS_ENTITY_VOXEL_VOXEL_WORLD_MAP_IMAGE_H

#include "../../stdlib/Stdlib.h"
#include "../../thread/Atomic.h"
#include "VoxelWorldConfig.h"
#include "VoxelTypes.h"
#include "VoxelTerrainSurface.h"
#include "WorldTileCache.h"

// Max. size of the image (the texture of the render thread has this size, the image uses the top left part)
#define VOXEL_WORLD_MAP_IMAGE_DIM 2048

// Part of the screen the map view can use
#define VOXEL_WORLD_MAP_SCREEN_FILL 0.9f

struct VoxelWorldMapImage {
    // RGBA8 (sRGB), row 0 = min. z, VOXEL_WORLD_MAP_IMAGE_DIM^2 capacity, width x height used
    uint32* pixels;
    int32 width;
    int32 height;

    // Absolute voxel coordinate of the min. corner of pixel (0, 0) + voxels per pixel
    int32 origin_x;
    int32 origin_z;
    int32 voxels_per_pixel;

    // Incremented by every build (0 = no image)
    atomic<uint32> version;
};

FORCE_INLINE
size_t voxel_world_map_image_memory_size() NO_EXCEPT
{
    return sizeof(uint32) * VOXEL_WORLD_MAP_IMAGE_DIM * VOXEL_WORLD_MAP_IMAGE_DIM;
}

inline
void voxel_world_map_image_init(VoxelWorldMapImage* const __restrict image, byte* const __restrict memory) NO_EXCEPT
{
    image->pixels = (uint32 *) memory;
    image->width = 0;
    image->height = 0;
    image->origin_x = 0;
    image->origin_z = 0;
    image->voxels_per_pixel = 1;
    image->version.store(0);
}

/**
 * Screen rectangle of the map view: as large as possible with the aspect ratio of the image, centered
 * Used by the renderer and the click handling (teleport) -> both see the same map
 *
 * @param f32   screen_width    Screen size [pixels]
 * @param f32   screen_height   Screen size [pixels]
 * @param f32   image_width     Image size [pixels]
 * @param f32   image_height    Image size [pixels]
 * @param f32*  x0              Min. x of the map on the screen (from the left)
 * @param f32*  y0              Min. y of the map on the screen (from the bottom, the image row 0 is at the top)
 * @param f32*  scale           Screen pixels per image pixel
 *
 * @return void
 */
FORCE_INLINE
void voxel_world_map_rect(
    f32 screen_width, f32 screen_height,
    f32 image_width, f32 image_height,
    f32* const __restrict x0, f32* const __restrict y0, f32* const __restrict scale
) NO_EXCEPT
{
    *scale = oms_min(
        screen_width * VOXEL_WORLD_MAP_SCREEN_FILL / image_width,
        screen_height * VOXEL_WORLD_MAP_SCREEN_FILL / image_height
    );

    *x0 = (screen_width - image_width * *scale) * 0.5f;
    *y0 = (screen_height - image_height * *scale) * 0.5f;
}

// sRGB 0xRRGGBB * factor -> RGBA8 (little endian: R in the lowest byte)
FORCE_INLINE
uint32 voxel_world_map_pixel(uint32 rgb, f32 factor) NO_EXCEPT
{
    const int32 r = oms_clamp((int32) ((f32) ((rgb >> 16) & 0xFF) * factor), 0, 255);
    const int32 g = oms_clamp((int32) ((f32) ((rgb >> 8) & 0xFF) * factor), 0, 255);
    const int32 b = oms_clamp((int32) ((f32) (rgb & 0xFF) * factor), 0, 255);

    return (uint32) r | ((uint32) g << 8) | ((uint32) b << 16) | 0xFF000000U;
}

// Water color by depth [voxels] (shallow -> deep)
FORCE_INLINE
uint32 voxel_world_map_water(int32 depth) NO_EXCEPT
{
    const f32 t = oms_min((f32) depth / (40.0f * WORLD_VOXELS_PER_METER), 1.0f);
    const f32 r = 70.0f + (18.0f - 70.0f) * t;
    const f32 g = 140.0f + (52.0f - 140.0f) * t;
    const f32 b = 190.0f + (110.0f - 190.0f) * t;

    return (uint32) r | ((uint32) g << 8) | ((uint32) b << 16) | 0xFF000000U;
}

// Hill shading from the height difference to the north west neighbor [voxels], 1 pixel = spacing voxels
FORCE_INLINE
f32 voxel_world_map_shade(int32 height, int32 neighbor, int32 spacing) NO_EXCEPT
{
    const f32 slope = (f32) (height - neighbor) / (f32) oms_max(spacing, 1);

    return oms_clamp(1.0f + slope * 2.5f, 0.55f, 1.35f);
}

/**
 * Draws a filled circle (map markers: cities, tower)
 *
 * @return void
 */
static inline
void voxel_world_map_dot(VoxelWorldMapImage* const image, f32 cx, f32 cz, f32 radius, uint32 color) NO_EXCEPT
{
    const int32 x0 = oms_max((int32) floorf(cx - radius), 0);
    const int32 x1 = oms_min((int32) ceilf(cx + radius), image->width - 1);
    const int32 z0 = oms_max((int32) floorf(cz - radius), 0);
    const int32 z1 = oms_min((int32) ceilf(cz + radius), image->height - 1);

    for (int32 z = z0; z <= z1; ++z) {
        for (int32 x = x0; x <= x1; ++x) {
            const f32 dx = (f32) x + 0.5f - cx;
            const f32 dz = (f32) z + 0.5f - cz;
            const f32 d2 = dx * dx + dz * dz;

            if (d2 <= radius * radius) {
                // 1 pixel dark outline
                image->pixels[z * image->width + x] = d2 >= (radius - 1.0f) * (radius - 1.0f) ? 0xFF202020U : color;
            }
        }
    }
}

/**
 * Builds the image of a world map from the world source
 *
 * @param VoxelWorldMapImage*   image   Image
 * @param WorldTileCache*       cache   Opened world source
 *
 * @return bool
 */
inline
bool voxel_world_map_image_world(
    VoxelWorldMapImage* const __restrict image,
    WorldTileCache* const __restrict cache
) NO_EXCEPT
{
    const WorldSourceHeader* const header = &cache->header;

    // Smallest level that fits into the image
    int32 level = 0;
    while (level < header->levels - 1
        && (world_source_level_size(header->width, level) > VOXEL_WORLD_MAP_IMAGE_DIM
            || world_source_level_size(header->depth, level) > VOXEL_WORLD_MAP_IMAGE_DIM)
    ) {
        ++level;
    }

    const int32 width = world_source_level_size(header->width, level);
    const int32 height = world_source_level_size(header->depth, level);
    if (width > VOXEL_WORLD_MAP_IMAGE_DIM || height > VOXEL_WORLD_MAP_IMAGE_DIM) {
        return false;
    }

    const int32 spacing = WORLD_SAMPLE_SPACING << level;

    image->width = width;
    image->height = height;
    image->origin_x = header->origin_x;
    image->origin_z = header->origin_z;
    image->voxels_per_pixel = spacing;

    // Heights of the previous + current row (hill shading needs the north west neighbor)
    int32 rows[2][VOXEL_WORLD_MAP_IMAGE_DIM];
    int32* previous_row = rows[0];
    int32* current_row = rows[1];

    for (int32 z = 0; z < height; ++z) {
        for (int32 x = 0; x < width; ++x) {
            const byte* const raw = world_tile_cache_tile(cache, level, x / WORLD_TILE_SIZE, z / WORLD_TILE_SIZE);
            if (!raw) {
                return false;
            }

            const int32 i = (z % WORLD_TILE_SIZE) * WORLD_TILE_SIZE + x % WORLD_TILE_SIZE;
            const int32 h = ((const int32 *) raw)[i];
            const int32 water = ((const int32 *) (raw + (size_t) WORLD_TILE_SAMPLES * 4))[i];
            const uint8 biome = raw[(size_t) WORLD_TILE_SAMPLES * 8 + i];
            const uint8 flags = raw[(size_t) WORLD_TILE_SAMPLES * 9 + i];

            current_row[x] = h;
            const int32 neighbor = z > 0 && x > 0 ? previous_row[x - 1] : h;

            uint32 pixel;
            if (water != WORLD_NO_WATER && water > h) {
                pixel = voxel_world_map_water(water - h);
            } else {
                const f32 slope = (f32) (h > neighbor ? h - neighbor : neighbor - h) / (f32) spacing;
                const uint16 type = world_column_type(biome, flags, h, water, slope, 0.0f);
                const uint32 rgb = type < VOXEL_TYPE_COUNT ? VOXEL_TYPES[type].color : 0x808080;
                pixel = voxel_world_map_pixel(rgb, voxel_world_map_shade(h, neighbor, spacing));
            }

            image->pixels[z * width + x] = pixel;
        }

        int32* const temp = previous_row;
        previous_row = current_row;
        current_row = temp;
    }

    // Features: cities (white), tower (red)
    for (int32 f = 0; f < header->feature_count; ++f) {
        const WorldFeature* const feature = &cache->features[f];
        const f32 px = (f32) (feature->x - image->origin_x) / (f32) spacing;
        const f32 pz = (f32) (feature->z - image->origin_z) / (f32) spacing;

        if (feature->type == WORLD_FEATURE_CITY) {
            voxel_world_map_dot(image, px, pz, 4.0f, 0xFFF0F0F0U);
        } else if (feature->type == WORLD_FEATURE_TOWER) {
            voxel_world_map_dot(image, px, pz, 5.0f, 0xFF3030D0U);
        }
    }

    image->version.fetch_add(1, memory_order_release);

    return true;
}

// Color of columns without known terrain
#define VOXEL_WORLD_MAP_EMPTY 0xFF181410U

/**
 * Sets the layout of an image that covers an area (pixels per voxel from the size) + clears it
 *
 * @param VoxelWorldMapImage*   image   Image
 * @param int32                 min_x   Absolute voxel x of the area min. corner
 * @param int32                 min_z   Absolute voxel z of the area min. corner
 * @param int32                 width   Area width (voxels)
 * @param int32                 depth   Area depth (voxels)
 *
 * @return void
 */
inline
void voxel_world_map_image_layout(
    VoxelWorldMapImage* const image,
    int32 min_x,
    int32 min_z,
    int32 width,
    int32 depth
) NO_EXCEPT
{
    const int32 step = oms_max((oms_max(width, depth) + VOXEL_WORLD_MAP_IMAGE_DIM - 1) / VOXEL_WORLD_MAP_IMAGE_DIM, 4);

    image->width = oms_min(width / step, (int32) VOXEL_WORLD_MAP_IMAGE_DIM);
    image->height = oms_min(depth / step, (int32) VOXEL_WORLD_MAP_IMAGE_DIM);
    image->origin_x = min_x;
    image->origin_z = min_z;
    image->voxels_per_pixel = step;

    for (int32 i = 0; i < image->width * image->height; ++i) {
        image->pixels[i] = VOXEL_WORLD_MAP_EMPTY;
    }

    image->version.fetch_add(1, memory_order_release);
}

/**
 * Paints terrain columns into the image (every pixel whose voxel lies inside of the area), the other pixels keep
 * their color. Used for the regions of a new map and for the map window (shows the modifications).
 *
 * @param VoxelWorldMapImage*   image           Image (layout set)
 * @param const int16*          heights         Highest solid voxel per column (-1 = none), row stride = stride
 * @param const uint8*          types           Type of the highest voxel
 * @param const int16*          base_heights    Base terrain heights (the liquids are relative to them)
 * @param const uint16*         base_liquids    Liquids of the base terrain
 * @param int32                 stride          Row stride
 * @param int32                 width           Area width (columns)
 * @param int32                 depth           Area depth (columns)
 * @param int32                 min_x           Absolute voxel x of column (0, 0)
 * @param int32                 min_z           Absolute voxel z of column (0, 0)
 *
 * @return void
 */
inline
void voxel_world_map_image_paint(
    VoxelWorldMapImage* const __restrict image,
    const int16* const __restrict heights,
    const uint8* const __restrict types,
    const int16* const __restrict base_heights,
    const uint16* const __restrict base_liquids,
    int32 stride, int32 width, int32 depth,
    int32 min_x, int32 min_z
) NO_EXCEPT
{
    const int32 step = image->voxels_per_pixel;
    if (step <= 0 || !image->width || !image->height) {
        return;
    }

    // Pixels whose voxel (min. corner) lies inside of the area
    const int32 px0 = oms_max((min_x - image->origin_x + step - 1) / step, 0);
    const int32 pz0 = oms_max((min_z - image->origin_z + step - 1) / step, 0);
    const int32 px1 = oms_min(voxel_floor_div(min_x + width - 1 - image->origin_x, step) + 1, image->width);
    const int32 pz1 = oms_min(voxel_floor_div(min_z + depth - 1 - image->origin_z, step) + 1, image->height);

    for (int32 pz = pz0; pz < pz1; ++pz) {
        const int32 z = image->origin_z + pz * step - min_z;

        for (int32 px = px0; px < px1; ++px) {
            const int32 x = image->origin_x + px * step - min_x;
            const size_t index = (size_t) z * stride + x;

            const int32 h = heights[index];
            const int32 neighbor = z >= step && x >= step ? heights[index - (size_t) step * stride - step] : h;

            // Water above the column: the liquid of the base terrain reaches above the current height
            const int32 level = voxel_liquid_level(base_heights[index], base_liquids[index]);

            uint32 pixel;
            if (h < 0) {
                pixel = VOXEL_WORLD_MAP_EMPTY;
            } else if (level > h + 1) {
                pixel = voxel_world_map_water(level - 1 - h);
            } else {
                const uint8 type = types[index];
                const uint32 rgb = type > 0 && type < VOXEL_TYPE_COUNT ? VOXEL_TYPES[type].color : 0x808080;
                pixel = voxel_world_map_pixel(rgb, voxel_world_map_shade(h, neighbor, step));
            }

            image->pixels[pz * image->width + px] = pixel;
        }
    }

    image->version.fetch_add(1, memory_order_release);
}

// File: 5 x int32 (width, height, origin x, origin z, voxels per pixel) + width x height RGBA8 pixels
#define VOXEL_WORLD_MAP_IMAGE_HEADER_SIZE (5 * sizeof(int32))

/**
 * Writes the image (created with the map, the map view loads it)
 *
 * @param const VoxelWorldMapImage* image   Image
 * @param const char*               path    File path
 *
 * @return bool
 */
inline
bool voxel_world_map_image_write(
    const VoxelWorldMapImage* const __restrict image,
    const char* const __restrict path
) NO_EXCEPT
{
    const int32 values[5] = { image->width, image->height, image->origin_x, image->origin_z, image->voxels_per_pixel };
    const uint32 pixel_bytes = (uint32) (sizeof(uint32) * image->width * image->height);

    FileHandle fh = file_read_write_handle(path, FILE_OPEN_MODE_ALWAYS);
    if (!fh) {
        return false;
    }

    const bool ok = file_write_at(fh, 0, values, sizeof(values))
        && file_write_at(fh, sizeof(values), image->pixels, pixel_bytes);
    file_close_handle(fh);

    return ok;
}

/**
 * Reads the image of a map
 *
 * @param VoxelWorldMapImage*   image   Image
 * @param const char*           path    File path
 *
 * @return bool false if the file is missing or invalid (the image is empty then)
 */
inline
bool voxel_world_map_image_read(VoxelWorldMapImage* const __restrict image, const char* const __restrict path) NO_EXCEPT
{
    image->width = 0;
    image->height = 0;

    FileHandle fh = file_read_handle_shared(path);
    if (!fh) {
        return false;
    }

    int32 values[5];
    bool ok = file_read_at(fh, 0, values, sizeof(values)) == sizeof(values)
        && values[0] > 0 && values[0] <= VOXEL_WORLD_MAP_IMAGE_DIM
        && values[1] > 0 && values[1] <= VOXEL_WORLD_MAP_IMAGE_DIM
        && values[4] > 0;

    if (ok) {
        const uint32 pixel_bytes = (uint32) (sizeof(uint32) * values[0] * values[1]);
        ok = file_read_at(fh, sizeof(values), image->pixels, pixel_bytes) == pixel_bytes;
    }

    file_close_handle(fh);

    if (ok) {
        image->width = values[0];
        image->height = values[1];
        image->origin_x = values[2];
        image->origin_z = values[3];
        image->voxels_per_pixel = values[4];
    }

    image->version.fetch_add(1, memory_order_release);

    return ok;
}

#endif
