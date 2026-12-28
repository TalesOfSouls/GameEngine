/**
 * Video in the UI (e.g. intro, cutscene, animated background)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_UI_VIDEO_C
#define COMS_UI_VIDEO_C

#include "../stdlib/Stdlib.h"
#include "../gpuapi/RenderUtils.h"
#include "attribute/UIAttributeDimension.cpp"
#include "attribute/UIAttributeImage.h"
#include "UIAlignment.h"
#include "UICore.cpp"
#include "UILayout.h"
#include "UIVideo.h"

/**
 * Creates a video element with a black background
 *
 * @param UILayout* layout  UI layout
 * @param UICore*   parent  Parent, NULL = root
 *
 * @return UIVideo*
 */
inline
UIVideo* ui_video_create(UILayout* const layout, UICore* parent = NULL) NO_EXCEPT
{
    UIVideo* const video = UI_ELEMENT_RESERVE(layout, UI_ELEMENT_TYPE_VIDEO, UIVideo, parent);
    video->core.dimension.align_anchor = UI_ANCHOR_ALIGN_TOP_LEFT;
    video->background_color = 0x000000FF;

    return video;
}

/**
 * Shows the video of the player or only the background
 *
 * @param UILayout* layout  UI layout
 * @param UIVideo*  video   Video element
 * @param int32     width   Width of the video, 0 = only the background
 * @param int32     height  Height of the video, 0 = only the background
 *
 * @return void
 */
inline
void ui_video_size_set(UILayout* const __restrict layout, UIVideo* const __restrict video, int32 width, int32 height) NO_EXCEPT
{
    if (video->width == width && video->height == height) {
        return;
    }

    video->width = width;
    video->height = height;
    video->core.change_type |= UI_ELEMENT_CHANGE_CONTENT;
    layout->dirty |= UI_LAYOUT_DIRTY;
}

/**
 * Biggest centered rectangle with the aspect ratio of the video
 *
 * @param v4_f32    rect    Element (x, y = top left corner, width, height)
 * @param int32     width   Width of the video
 * @param int32     height  Height of the video
 *
 * @return v4_f32
 */
CONSTEXPR inline
v4_f32 ui_video_rect(v4_f32 rect, int32 width, int32 height) NO_EXCEPT
{
    const f32 scale_x = rect.width / (f32) width;
    const f32 scale_y = rect.height / (f32) height;
    const f32 scale = scale_x < scale_y ? scale_x : scale_y;

    const f32 fit_width = (f32) width * scale;
    const f32 fit_height = (f32) height * scale;

    return {
        rect.x + (rect.width - fit_width) * 0.5f,
        rect.y - (rect.height - fit_height) * 0.5f,
        fit_width,
        fit_height
    };
}

/**
 * Creates the vertices
 *
 * @param UIVideo*  video   Video element
 * @param UILayout* layout  UI layout
 * @param f32       zindex  Z-index
 *
 * @return void
 */
inline
void ui_video_cache(UIVideo* const __restrict video, UILayout* const __restrict layout, f32 zindex) NO_EXCEPT
{
    ui_dimension_calculate(layout, &video->core, {(f32) video->width, (f32) video->height});

    const v4_f32 rect = ui_dimension_rect(&video->core.dimension);

    if (video->background_color) {
        vertex_rect_create(
            &layout->ui_vertex_cache, &layout->ui_index_cache,
            zindex, UI_SAMPLER_NONE,
            rect,
            UI_ALIGN_V_TOP | UI_ALIGN_H_LEFT,
            video->background_color
        );
    }

    if (video->width && video->height) {
        // The first row of a frame is the top of the picture
        vertex_rect_create(
            &layout->ui_vertex_cache, &layout->ui_index_cache,
            zindex, UI_SAMPLER_VIDEO,
            ui_video_rect(rect, video->width, video->height),
            UI_ALIGN_V_TOP | UI_ALIGN_H_LEFT,
            0,
            {0.0f, 1.0f},
            {1.0f, 0.0f}
        );
    }
}

#endif
