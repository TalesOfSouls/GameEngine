/**
 * Video in the UI (e.g. intro, cutscene, animated background)
 *
 * The element is only the rectangle: it has a background and a quad with UI_SAMPLER_VIDEO, the renderer puts the current
 * frame of the VideoPlayer into the textures of this sampler. The vertices don't change while the video plays.
 * Only one video can play at the same time, several elements would show the same video.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_UI_VIDEO_H
#define COMS_UI_VIDEO_H

#include "../stdlib/Stdlib.h"
#include "UICore.h"

struct UIVideo {
    UICore core;

    // Visible around the video if it has another aspect ratio than the element and until the video starts
    uint32 background_color;

    // Resolution of the video, 0 = only the background is visible (ui_video_size_set())
    int32 width;
    int32 height;
};

#endif
