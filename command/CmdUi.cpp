/**
 * Loads themes + layouts incl. the assets they reference
 *
 *      cmd_*_sync():       blocking, on the calling thread
 *      thrd_cmd_ui_load(): in the thread pool
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_COMMAND_UI_C
#define COMS_COMMAND_UI_C

#include "../stdlib/Stdlib.h"
#include "../log/Log.h"
#include "../log/PerformanceProfiler.h"
#include "../memory/BufferMemory.cpp"
#include "../asset/AssetArchive.cpp"
#include "../asset/AssetManagementSystem.cpp"
#include "CmdFont.cpp"
#include "CmdTexture.cpp"
#include "../system/FileUtils.cpp"
#include "../thread/ThreadPool.cpp"
#include "../font/FontSystem.cpp"
#include "../ui/UILayout.cpp"
#include "../ui/UITheme.cpp"
#include "CmdUi.h"

// Plain integer atomics (UILoadRequest::state)
#if _WIN32
    #include "../platform/win32/threading/Atomic.h"
#elif __linux__
    #include "../platform/linux/threading/Atomic.h"
#endif

// Format of the theme files (compile time): 1 = text (.themetxt + language file), 0 = binary (incl. the language)
// The application can define it before including cOMS (e.g. in its config file)
// A different value after this default is a macro redefinition -> compile error (warnings as errors)
#ifndef FILE_FORMAT_THEME_TXT
    #define FILE_FORMAT_THEME_TXT 1
#endif

// Temporary memory of a load (file contents)
#define UI_LOAD_MEM_SIZE (16 * MEGABYTE)

/**
 * Loads a layout snapshot (layout_to_data: the created elements incl. styles + strings, replaces the whole layout)
 * NOT a .layoutbin file (that is the parsed layout document, the application creates its
 * elements with ui_layout_from_document)
 */
inline
UILayout* cmd_layout_load_sync(
    BufferMemory* const __restrict mem,
    UILayout* const __restrict layout, const char* const __restrict layout_path
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_CMD_LAYOUT_LOAD_SYNC, (char *) NULL, PROFILE_FLAG_SHOULD_LOG);
    LOG_1("[INFO] Load layout");

    FileBody layout_file = {};
    BUFFER_STACK_MEMORY_START(mem);
    file_read(layout_path, &layout_file, mem);

    if (!layout_file.content) {
        LOG_1("[WARNING] Failed loading layout");
        return NULL;
    }

    if (layout_from_data(layout_file.content, layout) < 0) {
        // e.g. layout file was created with an older layout version -> needs to be rebuilt
        LOG_1("[WARNING] Incompatible layout file");
        return NULL;
    }

    return layout;
}

/**
 * Texture asset of a loaded font/atlas: its first dependency, loaded together with the font/atlas
 * (.fonttxt/.atlastxt "texture: ..." -> ArchiveBuilder)
 *
 * @param AssetManagementSystem*    ams     Asset management system
 * @param const Asset*              asset   Font/atlas asset
 *
 * @return Asset* Texture asset, NULL if not loaded
 */
static inline
Asset* cmd_theme_texture_get(AssetManagementSystem* const __restrict ams, const Asset* const __restrict asset) NO_EXCEPT
{
    if (!asset->reference_count) {
        return NULL;
    }

    char id_str[9];
    int_to_hex(asset->references[0], id_str);

    Asset* const texture = ams_asset_get_wait(ams, id_str);
    if (texture) {
        texture->state &= ~(ASSET_MEMORY_STATE_RAM_GC | ASSET_MEMORY_STATE_VRAM_GC);
    }

    return texture;
}

/**
 * Loads the assets of a theme ("@theme" block: font, atlas) or re-uses them
 *
 * If the asset id is the same as in the shared theme (e.g. general theme) the font system/atlas of the shared theme is
 * used. An asset that is already loaded (asset management system) is used as is, everything else is loaded from its
 * archive (incl. the texture).
 * An asset that is not defined by the theme stays NULL (-> the ui uses the font/atlas of another theme)
 *
 * The assets incl. their textures are pinned (no GC). The textures are uploaded by the render thread
 * (theme->font_texture, theme->atlas_texture), nobody else loads the font/ui atlas.
 *
 * @return bool false if a defined asset couldn't be loaded
 */
inline
bool cmd_theme_assets_load_sync(
    const CmdThemeAssets* const __restrict assets,
    UITheme* const __restrict theme
) NO_EXCEPT
{
    bool success = true;

    theme->font = NULL;
    theme->atlas = NULL;
    theme->font_texture = NULL;
    theme->atlas_texture = NULL;

    // Font
    if (theme->font_asset_id != UI_THEME_ASSET_NONE) {
        if (assets->shared && assets->shared->font
            && assets->shared->font_asset_id == theme->font_asset_id
        ) {
            theme->font = assets->shared->font;
            theme->font_texture = assets->shared->font_texture;
        } else if (theme->font_asset_id) {
            Asset* const font_asset = cmd_font_load_sync(
                assets->archives, assets->ams, assets->mem, assets->gpu_api_type,
                theme->font_asset_id
            );

            // A theme without font storage (e.g. a scene theme) can only re-use the font of the shared theme
            Asset* const font_texture = font_asset ? cmd_theme_texture_get(assets->ams, font_asset) : NULL;
            if (font_texture && assets->font_storage) {
                font_asset->state &= ~(ASSET_MEMORY_STATE_RAM_GC | ASSET_MEMORY_STATE_VRAM_GC);

                // The font system is a copy of the font + caches
                FontSystem* const font_system = assets->font_storage;
                ZERO_PTR(font_system);
                memcpy(&font_system->base, (const Font *) font_asset->self, sizeof(Font));
                font_system_newline_cache(font_system);

                theme->font = font_system;
                theme->font_texture = font_texture;
            } else {
                success = false;
            }
        } else {
            success = false;
        }
    }

    // Texture atlas for the images of the layouts
    if (theme->atlas_asset_id != UI_THEME_ASSET_NONE) {
        if (assets->shared && assets->shared->atlas
            && assets->shared->atlas_asset_id == theme->atlas_asset_id
        ) {
            theme->atlas = assets->shared->atlas;
            theme->atlas_texture = assets->shared->atlas_texture;
        } else if (theme->atlas_asset_id) {
            Asset* const atlas_asset = cmd_texture_atlas_load(
                assets->archives, assets->ams, assets->mem, assets->gpu_api_type,
                theme->atlas_asset_id
            );

            Asset* const atlas_texture = atlas_asset ? cmd_theme_texture_get(assets->ams, atlas_asset) : NULL;
            if (atlas_texture) {
                atlas_asset->state &= ~(ASSET_MEMORY_STATE_RAM_GC | ASSET_MEMORY_STATE_VRAM_GC);

                theme->atlas = (const TextureAtlas *) atlas_asset->self;
                theme->atlas_texture = atlas_texture;
            } else {
                success = false;
            }
        } else {
            success = false;
        }
    }

    return success;
}

/**
 * Loads a theme incl. everything the theme references:
 *      language: a theme loads its language file
 *      assets:   font + atlas of the "@theme" block, only if assets != NULL
 *
 * WARNING: theme->data and theme->data_size need to be set
 *
 * @param const char*        language_code   e.g. "en_US", NULL = LANGUAGE_DEFAULT_CODE
 * @param const CmdThemeAssets* assets          Where the assets are loaded from, NULL = the assets are not loaded (e.g. tools)
 */
inline
UITheme* cmd_theme_load_sync(
    BufferMemory* const __restrict mem,
    UITheme* const __restrict theme, const char* const __restrict theme_path,
    const char* const __restrict language_code = NULL,
    const CmdThemeAssets* const __restrict assets = NULL
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_CMD_THEME_LOAD_SYNC, (char *) NULL, PROFILE_FLAG_SHOULD_LOG);
    LOG_1("[INFO] Load theme");

    FileBody theme_file = {};
    BUFFER_STACK_MEMORY_START(mem);
    file_read(theme_path, &theme_file, mem);

    if (!theme_file.content) {
        LOG_1("[WARNING] Failed loading theme");

        return NULL;
    }

    // The format is a compile time switch
    #if FILE_FORMAT_THEME_TXT
        if (!ui_theme_from_txt(theme, (const char *) theme_file.content, (int32) theme_file.size)) {
            return NULL;
        }

        // Optional, the theme works without strings
        ui_theme_language_load(theme, theme_path, language_code, mem);
    #else
        // The binary theme contains its language
        PSEUDO_USE(language_code);

        if (theme_from_data(theme_file.content, theme) < 0) {
            return NULL;
        }
    #endif

    if (assets && !cmd_theme_assets_load_sync(assets, theme)) {
        LOG_1("[ERROR] Couldn't load all assets of the theme");
    }

    return theme;
}

inline
UILayout* cmd_ui_load_sync(
    BufferMemory* const __restrict mem,
    UILayout* const __restrict layout, const char* const __restrict layout_path,
    const UITheme* const __restrict general_theme,
    UITheme* const __restrict theme, const char* const __restrict theme_path,
    const char* const __restrict language_code = NULL,
    const CmdThemeAssets* const __restrict assets = NULL
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_CMD_UI_LOAD_SYNC, (char *) NULL, PROFILE_FLAG_SHOULD_LOG);
    LOG_1("[INFO] Load ui");

    // We have to make sure that at least the font is set
    if (general_theme->font) {
        layout->font = general_theme->font;
    }

    // The styles are applied when the elements are created in ui_layout_from_txt()
    // That means the theme has to be loaded first
    // The assets of the general theme are re-used
    CmdThemeAssets theme_assets = {};
    if (assets) {
        theme_assets = *assets;
        theme_assets.shared = general_theme;
        theme_assets.font_storage = NULL;
    }

    cmd_theme_load_sync(mem, theme, theme_path, language_code, assets ? &theme_assets : NULL);

    if (theme->font) {
        layout->font = theme->font;
    }

    // Only the theme (the application creates the elements of its layout files itself)
    if (!layout_path || !layout_path[0]) {
        return layout;
    }

    return cmd_layout_load_sync(mem, layout, layout_path);
}

/**
 * Loads the ui of a request (thread pool job)
 *
 * @param void* arg ThreadPoolJob (arg = UILoadRequest*, mem = UI_LOAD_MEM_SIZE bytes)
 *
 * @return void
 */
static
void cmd_ui_load_work(void* arg) NO_EXCEPT
{
    const ThreadPoolJob* const job = (const ThreadPoolJob *) arg;
    UILoadRequest* const request = (UILoadRequest *) job->arg;
    const UILoadInfo* const info = &request->info;

    // The memory of the pool may contain the data of a previous job
    memset(job->mem, 0, UI_LOAD_MEM_SIZE);

    BufferMemory buf;
    buffer_init(&buf, (byte *) job->mem, UI_LOAD_MEM_SIZE, sizeof(size_t));

    // Empty = only the theme is loaded
    char layout_path[PATH_MAX_LENGTH];
    layout_path[0] = '\0';
    if (info->layout_path[0]) {
        relative_to_absolute(info->layout_path, layout_path);
    }

    char theme_path[PATH_MAX_LENGTH];
    relative_to_absolute(info->theme_path, theme_path);

    cmd_ui_load_sync(
        &buf,
        info->layout, layout_path,
        info->assets.shared,
        info->theme, theme_path,
        info->language[0] ? info->language : NULL,
        &info->assets
    );

    if (info->callback) {
        info->callback(info);
    }

    // Last access, afterwards the owner may start the next load with this request
    atomic_set_release(&request->state, (uint32) UI_LOAD_NONE);
}

/**
 * Loads a theme + layout in the thread pool (any thread, never blocks)
 *
 * @param ThreadPool*       pool    Thread pool
 * @param UILoadRequest*    request Request (owned by the caller, valid until the load ended)
 * @param const UILoadInfo* info    What to load, copied
 *
 * @return bool false = the queue of the pool is full or the request is still running, nothing was started (try again)
 */
inline
bool thrd_cmd_ui_load(
    ThreadPool* const __restrict pool,
    UILoadRequest* const __restrict request,
    const UILoadInfo* const __restrict info
) NO_EXCEPT
{
    if (atomic_compare_exchange_strong_acquire_release(
            &request->state, (uint32) UI_LOAD_NONE, (uint32) UI_LOAD_RUNNING
        ) != UI_LOAD_NONE
    ) {
        return false;
    }

    ThreadPoolJob* const job = thread_pool_add_work_start(pool);
    if (!job) {
        atomic_set_release(&request->state, (uint32) UI_LOAD_NONE);

        return false;
    }

    request->info = *info;

    job->func = cmd_ui_load_work;
    job->arg = request;
    job->mem_size = UI_LOAD_MEM_SIZE;
    thread_pool_add_work_end(pool, job);

    return true;
}

#endif
