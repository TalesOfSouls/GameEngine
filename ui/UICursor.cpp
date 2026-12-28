#pragma once
#ifndef COMS_UI_CURSOR_C
#define COMS_UI_CURSOR_C

#include "../stdlib/Stdlib.h"
#include "attribute/UIAttributeDimension.cpp"
#include "attribute/UIAttributeImage.cpp"
#include "UIAlignment.h"
#include "UICore.cpp"
#include "UILayout.h"
#include "UICursor.h"

// The cursor is always rendered in front of everything else
#define UI_CURSOR_ZINDEX 1.0f

/**
 * The position is the mouse position (pos_raw = window coordinates, y-down) relative to the top left of the root
 * The size is the image size unless set otherwise
 *
 * @param UICore* parent NULL = root
 */
static
UICursor* ui_cursor_create(UILayout* const layout, UICore* parent = NULL) NO_EXCEPT
{
    UICursor* const cursor = UI_ELEMENT_RESERVE(layout, UI_ELEMENT_TYPE_CURSOR, UICursor, parent);
    cursor->core.dimension.align_anchor = UI_ANCHOR_ALIGN_TOP_LEFT;

    // The cursor is always at the mouse position -> it would always be the hit element
    // It follows the pointer -> its update function (if any) runs every tick
    cursor->core.flags = UI_ELEMENT_FLAG_IGNORE_HIT | UI_ELEMENT_FLAG_ALWAYS_ON_TOP | UI_ELEMENT_FLAG_UPDATE_TICK;

    cursor->color = 0xFFFFFFFF;

    layout->cursor = cursor;

    return cursor;
}

/**
 * Sets the color of the cursor (rgba), layouts without a cursor are ignored
 */
inline
void ui_cursor_color_set(UILayout* const layout, uint32 color) NO_EXCEPT
{
    UICursor* const cursor = layout->cursor;
    if (!cursor || cursor->color == color) {
        return;
    }

    cursor->color = color;
    cursor->core.change_type |= UI_ELEMENT_CHANGE_CONTENT;
    layout->dirty |= UI_LAYOUT_DIRTY;
}

void ui_cursor_cache(UICursor* const cursor, UILayout* const layout) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_UI_CACHE_CURSOR);

    ui_dimension_calculate(layout, &cursor->core, {(f32) cursor->image.width, (f32) cursor->image.height});

    if (cursor->image.sampler) {
        ui_image_vertices(
            &cursor->image, ui_dimension_rect(&cursor->core.dimension),
            &layout->ui_vertex_cache, &layout->ui_index_cache,
            UI_CURSOR_ZINDEX,
            cursor->color
        );
    }
}

#endif
