/**
 * Loads the theme + layout of an ui in the thread pool (request data)
 *
 * The request is owned by the caller and must stay valid while the load is running.
 *
 * Plain data (no std::atomic) -> the request can be part of structs that are zeroed with memset
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_COMMAND_UI_H
#define COMS_COMMAND_UI_H

#include "../stdlib/Stdlib.h"
#include "../asset/AssetArchive.h"
#include "../asset/AssetManagementSystem.h"
#include "../font/FontSystem.h"
#include "../gpuapi/GpuApiType.h"
#include "../memory/ThrdChunkMemory.h"
#include "../ui/UILayout.h"
#include "../ui/UITheme.h"

/**
 * Helper struct for loading the theme
 */
struct CmdThemeAssets {
    const AssetArchive* archives;
    AssetManagementSystem* ams;
    ThrdChunkMemory* mem;
    GpuApiType gpu_api_type;

    // A theme may reference another theme (e.g. general theme), but it is optional
    const UITheme* shared;

    // FontSystem of the theme
    FontSystem* font_storage;
};

struct UILoadInfo;

// Runs on the worker after the load, even if a file couldn't be loaded
// It may only change data that no other thread uses yet and has to publish its result (e.g. atomic setup state)
typedef void (*UILoadCallback)(const UILoadInfo* info);

struct UILoadInfo {
    UILoadCallback callback;

    // Application data for the callback
    void* app;

    // Where the assets of the theme are loaded from, assets.shared is the general theme
    CmdThemeAssets assets;

    UILayout* layout;
    UITheme* theme;

    // Relative paths, layout_path: empty = only the theme is loaded
    char layout_path[64];
    char theme_path[64];

    // empty = default language
    char language[6];
};

// UILoadRequest::state
enum UILoadState : uint32 {
    UI_LOAD_NONE,

    // The job is queued or running
    UI_LOAD_RUNNING,
};

struct UILoadRequest {
    // @type UILoadState
    uint32 state;

    // Copy of the info of thrd_cmd_ui_load(), only used by the job
    UILoadInfo info;
};

#endif
