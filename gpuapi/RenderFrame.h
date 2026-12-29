/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_RENDER_FRAME_H
#define COMS_GPUAPI_RENDER_FRAME_H

#include "../stdlib/Types.h"
#include "../stdlib/Defines.h"
#include "../camera/Camera.h"
#include "../gpuapi/anti_aliasing/AntiAliasingType.h"
#include "LightSimulationType.h"
#include "SkillLighting.h"
#include "ShadowType.h"
#include "ObjectPhysicsType.h"
#include "../ui/UICachePatch.h"

struct RenderSettings {
    uint32 fps_limit;
    uint32 ui_visibility_flags;
    AntiAliasingType anti_aliasing;
    int8 anti_aliasing_detail;
    byte color_deficiency;

    // Percent, 0/100 = unchanged
    // render_settings_has_color_pass()
    byte brightness;
    byte atlas_caching;

    // 3D scene resolution in percent of the window resolution (0/100 = native)
    // render_scale_viewport()
    byte render_scale;

    // Swap interval (0 = off, 1 = on, -1 = adaptive if supported)
    int8 vsync;

    // Max. 1 frame ahead of the gpu: the render loop waits for the frame before the last one before it takes the next
    // render frame -> short driver queue, the render frame (camera, input) is newer when it reaches the screen
    byte low_latency;

    // How the light of lamps, fire, ... is calculated
    // @type LightSimulationType
    byte light_simulation;

    // @type ShadowType
    byte shadow_type;

    // The clouds throw shadows, only if shadow_type isn't SHADOW_TYPE_NONE
    bool cloud_shadows;

    // Depth maps of the objects that throw shadows: texels per side + half size of the area around the camera [world units]
    uint16 object_shadow_size;
    f32 object_shadow_distance;

    // Only the nearest lights within the distance are used [world units]
    uint16 lights_max;
    f32 light_distance;

    // Factor of the number of particles (1.0 = amount of the effect), skills are always complete
    f32 particle_density;

    // Emitters (particles, light emitters) light up their surroundings
    bool emitter_lights;

    // Light of the skills, doesn't depend on emitter_lights
    // @type SkillLighting
    byte skill_lighting;

    // Reflections of the scene in the materials, 0 = only the sky + terrain (otherwise the renderer needs a copy of the scene)
    byte reflection_quality;

    // The scene is drawn again from the view of the reflecting materials
    bool real_reflections;

    // Simulated liquids with refraction + reflections instead of the simple ones
    bool advanced_water;

    // Moving parts of placed objects, e.g. the pendulum of a clock
    bool object_animation;

    // Hanging parts of objects, e.g. a lantern on a chain
    // @type ObjectPhysicsType
    byte object_physics;

    // Particles + animated liquids replace the voxels of the flames + liquids of the objects
    bool object_effects;

    // Visible rays of the sun (god rays)
    bool light_shafts;

    // 0 = no clouds, the higher levels draw more + farther clouds
    byte cloud_quality;

    // Volumetric clouds instead of the voxel clouds
    bool realistic_clouds;

    // SIMD step size of the cpu (runtime check)
    uint8 simd_step_size;

    #if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
        uint32 debug_visibility_flags;
    #endif
};

// Changed vertex/index ranges of one ui version
// The render frames + gpu buffers can be several versions behind -> the last versions are kept
// and a copy only covers the ranges that changed since its version
#define RENDER_FRAME_UI_PATCH_HISTORY 8

struct RenderFrameUiPatch {
    // The ui version this patch created (index in the history = version % RENDER_FRAME_UI_PATCH_HISTORY)
    uint16 version;

    // full = everything changed (e.g. full ui re-build, other layout) -> full copy
    UICachePatch patch;
};

struct RenderFrameUi {
    void* vertices;
    uint32* indices;

    uint32 vertex_capacity;
    uint32 index_capacity;
    uint32 vertex_count;
    uint32 index_count;

    // Patch history at the time of the copy, the render thread uses it for the gpu buffers
    RenderFrameUiPatch patches[RENDER_FRAME_UI_PATCH_HISTORY];
};

/**
 * Combines the patches of the versions (from, to]
 *
 * @param const RenderFrameUiPatch* patches Patch history (RENDER_FRAME_UI_PATCH_HISTORY entries)
 * @param uint16                    from    Version of the data that is updated
 * @param uint16                    to      Version to update to
 * @param UICachePatch*             out     Changed ranges (at most UI_CACHE_PATCH_RANGES)
 *
 * @return bool false = a full copy is needed (too old, unknown version or a full change in between)
 */
inline
bool render_frame_ui_patch_combine(
    const RenderFrameUiPatch patches[RENDER_FRAME_UI_PATCH_HISTORY],
    uint16 from, uint16 to,
    UICachePatch* const __restrict out
) NO_EXCEPT
{
    *out = {};

    const uint16 count = (uint16) (to - from);
    if (count > RENDER_FRAME_UI_PATCH_HISTORY) {
        return false;
    }

    for (uint16 i = 1; i <= count; ++i) {
        const uint16 version = (uint16) (from + i);
        const RenderFrameUiPatch* const entry = &patches[version % RENDER_FRAME_UI_PATCH_HISTORY];
        if (entry->version != version || entry->patch.full) {
            return false;
        }

        for (int32 j = 0; j < entry->patch.vertex_range_count; ++j) {
            const UICacheRange* const range = &entry->patch.vertex_ranges[j];
            ui_cache_range_add(out->vertex_ranges, &out->vertex_range_count, range->start, range->end);
        }

        for (int32 j = 0; j < entry->patch.index_range_count; ++j) {
            const UICacheRange* const range = &entry->patch.index_ranges[j];
            ui_cache_range_add(out->index_ranges, &out->index_range_count, range->start, range->end);
        }
    }

    return true;
}

/**
 * Created by the update loop and read by the render loop
 */
struct RenderFrame {
    // When did we start to create this render frame
    uint64 started_at;

    // When did we finish creating this render frame and hand it off to the rendering loop
    DEBUG_VAR_DEF(uint64, handoff_at);

    byte scene_id;

    // Tells the render loop to setup a new scene
    byte scene_id_new;

    uint16 settings_version;
    uint16 camera_version;
    uint16 ui_version;
    RenderSettings settings;
    Camera camera;
    RenderFrameUi ui;

    // Scene specific data to be passed from update thread to render thread
    // @todo consider to change to a queue or similar
    byte data[3904];
};

/**
 * Do the settings change the colors of the final image?
 *
 * @param const RenderSettings* settings Render settings
 *
 * @return bool
 */
FORCE_INLINE
bool render_settings_has_color_pass(const RenderSettings* const settings) NO_EXCEPT
{
    return settings->color_deficiency || (settings->brightness && settings->brightness != 100);
}

CONSTEXPR FORCE_INLINE
v2_f32 render_scale_viewport(v2_f32 viewport, byte render_scale) NO_EXCEPT
{
    if (!render_scale) {
        return viewport;
    }

    const f32 scale = (f32) (render_scale < 25 ? 25 : render_scale) / 100.0f;
    const int32 width = (int32) (viewport.width * scale);
    const int32 height = (int32) (viewport.height * scale);

    return {
        (f32) (width > 0 ? width : 1),
        (f32) (height > 0 ? height : 1)
    };
}

#endif