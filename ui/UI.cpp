/**
 * How does UI rendering work?
 *
 * 1. Load UI components from layout file or create programmatically
 * 2. Style elements by loading theme from file
 *
 * 3. Update state of UI components
 * 4. (Re-)Create vertices cache of changed UI components
 *
 * 5. (Re-)Create and add cache for *some* components to CPU cache (GpuAtlasCache)
 * 6. Render *some* UI components and elements to a on gpu texture cache
 * 7. Copy vertices to compact/continuous vertex array on CPU
 *
 * 8. Draw vertices/send cache to GPU
 *
 * Data layout
 * ============================
 * All elements are stored in pre-order (depth-first) in UILayout::ui_element_buffer
 * Elements only contain resolved (inline) data, e.g. border/image uv coordinates are copied from the atlas once
 * -> Caching is a single linear walk through the element buffer without any lookups
 */
#pragma once
#ifndef COMS_UI_C
#define COMS_UI_C

#include "UILayout.cpp"
#include "../camera/Camera.cpp"
#include "UICore.cpp"
#include "UIPanel.cpp"
#include "UILabel.cpp"
#include "UIButton.cpp"
#include "UIWindow.cpp"
#include "UICursor.cpp"
#include "UIImage.cpp"
#include "UIVideo.cpp"
#include "UICheckbox.cpp"
#include "UISlider.cpp"
#include "UINavigation.h"
#include "UIInput.cpp"
#include "UISelect.cpp"
#include "UISetting.cpp"
#include "UITab.cpp"
#include "UITable.cpp"
#include "UIColorPicker.cpp"
#include "UITooltip.cpp"
#include "UIClip.h"
#include "UIScrollbar.h"
#include "../input/Input.cpp"

// The switches over the element type have no default on purpose: a new UIElementType doesn't compile until
// it is handled in all of them (or is added to the types that do nothing there)
#if _MSC_VER
    #pragma warning(push)
    #pragma warning(error: 4062)
#else
    #pragma GCC diagnostic push
    #pragma GCC diagnostic error "-Wswitch"
#endif

// Starting z index of the UI, every element moves a step closer to the camera
#define UI_ZINDEX_START 10.0f

// Max nesting of clipping panels (e.g. scroll panel in a scroll panel)
#define UI_CLIP_STACK_SIZE 4

// Is the element and all of its parents visible?
CONSTEXPR static inline
bool ui_element_is_visible(const UILayout* const __restrict layout, const UICore* __restrict element) NO_EXCEPT
{
    while (element) {
        if (element->state & UI_STATE_HIDDEN) {
            return false;
        }

        element = ui_element_parent(layout, element);
    }

    return true;
}

/**
 * Runs the update functions (UICore::update_func) of all visible elements
 *
 * The update functions are responsible for flagging their changes (UICore::change_type + UILayout::dirty)
 * and only if something actually changed (e.g. the fps label only if the fps changed).
 * The ui functions that change elements (e.g. ui_label_set_text, ui_table_set_cell) flag the element themselves,
 * so an update function just has to avoid calling them if nothing changed.
 *
 * MUST be called before ui_cache(), ui_cache() itself never changes the element state
 *
 * @param bool content_tick false = only the update functions of elements with UI_ELEMENT_FLAG_UPDATE_TICK run
 *                          (e.g. the cursor), true = all of them (e.g. labels/tables with statistics)
 *
 * @return bool true if the layout needs to be re-cached
 */
bool ui_update(void* app, UILayout* const layout, bool content_tick = true) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_UI_UPDATE);
    if (!layout->update) {
        return (layout->dirty & UI_LAYOUT_DIRTY) != 0;
    }

    int32 offset = layout->ui_root->next_offset;
    while (offset) {
        UICore* const element = ui_element_get(layout, offset);

        if (element->state & UI_STATE_HIDDEN) {
            offset = element->skip_offset;
            continue;
        }

        if (element->update_func
            && (content_tick || (element->flags & UI_ELEMENT_FLAG_UPDATE_TICK))
        ) {
            layout->update[element->update_func - 1](app, layout, element);
        }

        offset = element->next_offset;
    }

    return (layout->dirty & UI_LAYOUT_DIRTY) != 0;
}

////////////////////////////////////////////////////////////////
// Scrolling (generic for all scrollable elements)
////////////////////////////////////////////////////////////////

/**
 * Scroll info of an element for one axis
 * Uses the dimensions of the last ui_cache()
 *
 * @return bool false if the element can't scroll in this axis (or the content fits)
 */
inline
bool ui_element_scroll_info(
    const UILayout* const layout,
    const UICore* const element,
    UIScrollAxis axis,
    UIScrollInfo* const info
) NO_EXCEPT
{
    switch (element->type) {
        case UI_ELEMENT_TYPE_VIEW_PANEL:
            return ui_panel_scroll_info((const UIPanel *) element, axis, info);
        case UI_ELEMENT_TYPE_TEXTAREA:
            return axis == UI_SCROLL_AXIS_Y
                && ui_input_scroll_info(layout, (const UIInput *) element, info);
        case UI_ELEMENT_TYPE_OPTION_LIST:
            return axis == UI_SCROLL_AXIS_Y
                && ui_option_list_scroll_info(layout, (const UIOptionList *) element, info);
        case UI_ELEMENT_TYPE_TABLE:
            return axis == UI_SCROLL_AXIS_Y
                && ui_table_scroll_info((const UITable *) element, info);

        // Can't be scrolled
        case UI_ELEMENT_TYPE_BUTTON:
        case UI_ELEMENT_TYPE_SELECT:
        case UI_ELEMENT_TYPE_INPUT:
        case UI_ELEMENT_TYPE_LABEL:
        case UI_ELEMENT_TYPE_IMAGE:
        case UI_ELEMENT_TYPE_TEXT:
        case UI_ELEMENT_TYPE_LINK:
        case UI_ELEMENT_TYPE_VIEW_WINDOW:
        case UI_ELEMENT_TYPE_VIEW_TAB:
        case UI_ELEMENT_TYPE_CURSOR:
        case UI_ELEMENT_TYPE_CUSTOM:
        case UI_ELEMENT_TYPE_MANUAL:
        case UI_ELEMENT_TYPE_CHECKBOX:
        case UI_ELEMENT_TYPE_RADIO:
        case UI_ELEMENT_TYPE_SLIDER:
        case UI_ELEMENT_TYPE_COLOR_PICKER:
        case UI_ELEMENT_TYPE_COLOR_PANEL:
        case UI_ELEMENT_TYPE_DATA:
        case UI_ELEMENT_TYPE_VIDEO:
            return false;

        case UI_ELEMENT_TYPE_SIZE:
            break;
    }

    UNREACHABLE();
}

/**
 * @return bool true if the scroll offset changed
 */
inline
bool ui_element_scroll_set(UILayout* const layout, UICore* const element, UIScrollAxis axis, f32 scroll) NO_EXCEPT
{
    switch (element->type) {
        case UI_ELEMENT_TYPE_VIEW_PANEL:
            return ui_panel_scroll_set(layout, (UIPanel *) element, axis, scroll);
        case UI_ELEMENT_TYPE_TEXTAREA:
            return ui_input_scroll_set(layout, (UIInput *) element, axis, scroll);
        case UI_ELEMENT_TYPE_OPTION_LIST:
            return axis == UI_SCROLL_AXIS_Y
                && ui_option_list_scroll_set(layout, (UIOptionList *) element, scroll);
        case UI_ELEMENT_TYPE_TABLE:
            return axis == UI_SCROLL_AXIS_Y
                && ui_table_scroll_set(layout, (UITable *) element, scroll);

        // Can't be scrolled
        case UI_ELEMENT_TYPE_BUTTON:
        case UI_ELEMENT_TYPE_SELECT:
        case UI_ELEMENT_TYPE_INPUT:
        case UI_ELEMENT_TYPE_LABEL:
        case UI_ELEMENT_TYPE_IMAGE:
        case UI_ELEMENT_TYPE_TEXT:
        case UI_ELEMENT_TYPE_LINK:
        case UI_ELEMENT_TYPE_VIEW_WINDOW:
        case UI_ELEMENT_TYPE_VIEW_TAB:
        case UI_ELEMENT_TYPE_CURSOR:
        case UI_ELEMENT_TYPE_CUSTOM:
        case UI_ELEMENT_TYPE_MANUAL:
        case UI_ELEMENT_TYPE_CHECKBOX:
        case UI_ELEMENT_TYPE_RADIO:
        case UI_ELEMENT_TYPE_SLIDER:
        case UI_ELEMENT_TYPE_COLOR_PICKER:
        case UI_ELEMENT_TYPE_COLOR_PANEL:
        case UI_ELEMENT_TYPE_DATA:
        case UI_ELEMENT_TYPE_VIDEO:
            return false;

        case UI_ELEMENT_TYPE_SIZE:
            break;
    }

    UNREACHABLE();
}

////////////////////////////////////////////////////////////////
// Caching
////////////////////////////////////////////////////////////////

/**
 * Places an open popup
 * Called by ui_cache() right before the popup is cached -> the owner is already calculated for this frame
 */
inline
void ui_popup_layout(UILayout* const layout, UIPanel* const popup) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_UI_CACHE_POPUP_LAYOUT);

    v2_f32 size = popup->core.dimension.dim_raw;

    if (popup->popup_owner) {
        const UICore* const owner = ui_element_get(layout, popup->popup_owner);
        if (owner->type == UI_ELEMENT_TYPE_SELECT) {
            // The size depends on the amount of (filtered) options
            size = ui_select_popup_size(layout, (const UISelect *) owner);
        }
    }

    ui_popup_place(layout, popup, size);
}

// Clipping panel whose subtree is currently cached
// A clipping panel is a panel that is potentially only partially shown inside a scrollable panel
struct UICacheClip {
    // Offset of the element after the subtree (= end of the clipped area)
    int32 end;

    // Offset of the clipping panel
    int32 element;

    UIClipRect clip;

    // The clip rect is different from the last ui_cache() -> the whole subtree has to be re-generated
    bool moved;
};

////////////////////////////////////////////////////////////////
// Incremental caching
////////////////////////////////////////////////////////////////
// Generating the vertices (especially text) is the expensive part of ui_cache().
// Most of the time only a few elements change (e.g. a label of the hud, a hovered button)
// -> the vertices of unchanged elements are re-used from the output of the last ui_cache()
//
//      ui_vertex_cache/ui_index_cache  = output of the last ui_cache()
//      ui_vertex_total/ui_index_total  = back buffer, swapped with the output at the start of every ui_cache()
//      UICore::cache_*                 = vertex/index range + zindex of the element in the output
//
// An element is re-generated if
//      - it is marked as changed (UICore::change_type).
//        Everyone who changes an element has to mark it, there is no other change detection.
//      - the position/size of its parent changed
//      - the visible area of a clipping panel it is in changed (UICacheClip::moved)
//      - the interaction state that isn't stored in the element changed
//      - it wasn't visible in the last ui_cache() (no cached vertices)
// There are two ways to re-use the unchanged elements:
//      - ui_cache_in_place() only replaces the changed elements in the last output (most changes)
//      - otherwise the output is re-built. Unchanged elements are copied, their indices are rebased and their zindex is
//        shifted (if the zindex steps of previous elements changed).
//
// The visible output is the same as re-generating everything
// Debug + internal builds check if a change wasn't marked and log it

// Changes that affect the position/size of an element
#define UI_ELEMENT_CHANGE_GEOMETRY (UI_ELEMENT_CHANGE_DIM_OTHER | UI_ELEMENT_CHANGE_POS)

// Reserved vertices/indices for elements with a changing vertex count grow in these steps (8 glyphs)
#define UI_CACHE_RESERVE_VERTICES 32
#define UI_CACHE_RESERVE_INDICES 48

// Elements that are always re-generated since they depend on other elements (e.g. the option list on its select)
// They only exist in popups, so this is rare
static inline
bool ui_element_is_volatile(const UICore* const element) NO_EXCEPT
{
    switch (element->type) {
        case UI_ELEMENT_TYPE_OPTION_LIST:
        case UI_ELEMENT_TYPE_COLOR_PANEL:
            return true;
        case UI_ELEMENT_TYPE_CURSOR:
            // Doesn't use the zindex (always on top) + moves all the time anyway
            return true;
        case UI_ELEMENT_TYPE_VIEW_PANEL:
            // Popups are placed relative to their owner
            return ((const UIPanel *) element)->panel_flags & UI_PANEL_FLAG_POPUP;

        // Only depend on their own state
        case UI_ELEMENT_TYPE_BUTTON:
        case UI_ELEMENT_TYPE_SELECT:
        case UI_ELEMENT_TYPE_INPUT:
        case UI_ELEMENT_TYPE_LABEL:
        case UI_ELEMENT_TYPE_TEXTAREA:
        case UI_ELEMENT_TYPE_IMAGE:
        case UI_ELEMENT_TYPE_TEXT:
        case UI_ELEMENT_TYPE_LINK:
        case UI_ELEMENT_TYPE_TABLE:
        case UI_ELEMENT_TYPE_VIEW_WINDOW:
        case UI_ELEMENT_TYPE_VIEW_TAB:
        case UI_ELEMENT_TYPE_CUSTOM:
        case UI_ELEMENT_TYPE_MANUAL:
        case UI_ELEMENT_TYPE_CHECKBOX:
        case UI_ELEMENT_TYPE_RADIO:
        case UI_ELEMENT_TYPE_SLIDER:
        case UI_ELEMENT_TYPE_COLOR_PICKER:
        case UI_ELEMENT_TYPE_DATA:
        case UI_ELEMENT_TYPE_VIDEO:
            return false;

        case UI_ELEMENT_TYPE_SIZE:
            break;
    }

    UNREACHABLE();
}

/**
 * Marks the direct children of an element whose position, size or scroll offset changed
 * The deeper levels follow while the children are cached, but only if a child really moved
 * (CONTENT instead of POS, e.g. most elements don't move if their window is resized)
 */
static inline
void ui_element_children_mark(UILayout* const layout, const UICore* const element) NO_EXCEPT
{
    UICore* child;
    ui_element_children_iterate_start(layout, element, child) {
        child->change_type |= UI_ELEMENT_CHANGE_CONTENT;
    } ui_element_children_iterate_end;
}

/**
 * Marks the elements that look different because of a changed interaction state (UIInteraction)
 *
 * This is done here instead of the functions that change the state, so nobody can forget it
 *
 * @return bool true if the scrollbar of a scroll panel has to be re-generated (only possible by re-building the output)
 */
static inline
bool ui_cache_interaction_mark(UILayout* const layout) NO_EXCEPT
{
    const UIInteraction* const interaction = &layout->interaction;

    // Focus frame
    if (interaction->nav_focus != layout->cache_nav_focus) {
        const int32 elements[] = {layout->cache_nav_focus, interaction->nav_focus};
        for (int32 i = 0; i < ARRAY_COUNT(elements); ++i) {
            if (elements[i]) {
                ui_element_get(layout, elements[i])->change_type |= UI_ELEMENT_CHANGE_CONTENT;
            }
        }

        layout->cache_nav_focus = interaction->nav_focus;
    }

    // The owner of an open popup is highlighted (select, color picker)
    if (interaction->popup != layout->cache_popup) {
        const int32 elements[] = {layout->cache_popup, interaction->popup};
        for (int32 i = 0; i < ARRAY_COUNT(elements); ++i) {
            const int32 owner = elements[i]
                ? ((const UIPanel *) ui_element_get(layout, elements[i]))->popup_owner
                : 0;

            if (owner) {
                ui_element_get(layout, owner)->change_type |= UI_ELEMENT_CHANGE_CONTENT;
            }
        }

        layout->cache_popup = interaction->popup;
    }

    // Dragged scrollbar
    bool scroll_panel = false;
    if (interaction->scroll_dragged != layout->cache_scroll_dragged
        || interaction->scroll_drag_axis != layout->cache_scroll_drag_axis
    ) {
        const int32 elements[] = {layout->cache_scroll_dragged, interaction->scroll_dragged};
        for (int32 i = 0; i < ARRAY_COUNT(elements); ++i) {
            if (!elements[i]) {
                continue;
            }

            UICore* const element = ui_element_get(layout, elements[i]);
            if (element->type == UI_ELEMENT_TYPE_VIEW_PANEL) {
                scroll_panel = true;
            } else {
                element->change_type |= UI_ELEMENT_CHANGE_CONTENT;
            }
        }

        layout->cache_scroll_dragged = interaction->scroll_dragged;
        layout->cache_scroll_drag_axis = interaction->scroll_drag_axis;
    }

    return scroll_panel;
}

// Swaps the output of the last ui_cache() with the back buffer
static inline
void ui_cache_buffers_swap(UILayout* const layout) NO_EXCEPT
{
    const ArrayVector<Vertex3DSamplerTextureColor> vertices = layout->ui_vertex_cache;
    layout->ui_vertex_cache = layout->ui_vertex_total;
    layout->ui_vertex_total = vertices;

    const ArrayVector<int32> indices = layout->ui_index_cache;
    layout->ui_index_cache = layout->ui_index_total;
    layout->ui_index_total = indices;
}

/**
 * Amount of vertices/indices an element reserves in the output
 *
 * Elements whose amount changes (e.g. a label "99" -> "100") reserve more than they need,
 * otherwise every change of the text length would move all following elements (= re-build of the output).
 * Elements that never change don't reserve anything extra.
 *
 * @param int32 count       Used amount
 * @param int32 reserved    Reserved amount in the last output
 * @param int32 step        The reserved amount grows in these steps
 */
CONSTEXPR static inline
int32 ui_cache_reserve_size(int32 count, int32 reserved, int32 step) NO_EXCEPT
{
    const bool is_too_large = reserved > 8 * step && count < reserved / 4;
    if (count <= reserved && !is_too_large) {
        return reserved;
    }

    // Large elements reserve more (e.g. a table), at least 1 to avoid that the next small change doesn't fit
    const int32 size = count + oms_max(count / 8, 1);

    return (size + step - 1) / step * step;
}

/**
 * Fills reserved but unused indices with invisible triangles (all 3 indices are the same vertex)
 * The vertices don't need to be initialized since no index uses them
 */
static inline
void ui_cache_indices_fill(int32* const indices, int32 start, int32 end, int32 vertex) NO_EXCEPT
{
    for (int32 i = start; i < end; ++i) {
        indices[i] = vertex;
    }
}

/**
 * Copies the vertices of an unchanged element from the last ui_cache() output
 *
 * @param f32 zindex_delta Difference between the new and the old zindex
 */
static inline
void ui_element_cache_copy(UILayout* const layout, UICore* const element, f32 zindex_delta) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_UI_CACHE_ELEMENT_COPY);

    ArrayVector<Vertex3DSamplerTextureColor>* const vertices = &layout->ui_vertex_cache;
    ArrayVector<int32>* const indices = &layout->ui_index_cache;

    const int32 vertex_start = vertices->count;
    const int32 index_start = indices->count;

    ASSERT_TRUE(vertex_start + element->cache_vertex_count <= vertices->capacity);
    ASSERT_TRUE(index_start + element->cache_index_count <= indices->capacity);

    Vertex3DSamplerTextureColor* const vertex_dst = vertices->elements + vertex_start;
    memcpy(
        vertex_dst,
        layout->ui_vertex_total.elements + element->cache_vertex_start,
        element->cache_vertex_count * sizeof(Vertex3DSamplerTextureColor)
    );

    if (zindex_delta != 0.0f) {
        for (int32 i = 0; i < element->cache_vertex_count; ++i) {
            vertex_dst[i].position.z += zindex_delta;
        }
    }

    int32* const index_dst = indices->elements + index_start;
    const int32* const index_src = layout->ui_index_total.elements + element->cache_index_start;
    const int32 index_shift = vertex_start - element->cache_vertex_start;

    // The indices may need shifting in the new cache array
    // since there could be other vertices in between the total cache
    for (int32 i = 0; i < element->cache_index_count; ++i) {
        index_dst[i] = index_src[i] + index_shift;
    }

    vertices->count += element->cache_vertex_count;
    indices->count += element->cache_index_count;

    element->cache_vertex_start = vertex_start;
    element->cache_index_start = index_start;
    element->cache_zindex_start += zindex_delta;
    element->cache_zindex_end += zindex_delta;
}

// A disabled element also dims its children (e.g. label of a checkbox)
static
bool ui_element_is_dimmed(const UILayout* const __restrict layout, const UICore* __restrict element) NO_EXCEPT
{
    while (element && element != layout->ui_root) {
        if (element->state & UI_STATE_DISABLED) {
            return true;
        }

        element = ui_element_parent(layout, element);
    }

    return false;
}

/**
 * Generates the vertices of one element (incl. the focus frame)
 * The vertices are not clipped yet
 */
static
void ui_element_cache_element(
    void* app,
    GpuApiType gpu_api_type,
    UILayout* const layout,
    UICore* const element,
    int32 offset,
    f32* const zindex,
    BufferMemory* const __restrict mem
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_UI_CACHE_ELEMENT_GENERATE);

    ArrayVector<Vertex3DSamplerTextureColor>* const vertices = &layout->ui_vertex_cache;
    ArrayVector<int32>* const indices = &layout->ui_index_cache;

    const int32 vertex_start = vertices->count;

    switch (element->type) {
        case UI_ELEMENT_TYPE_BUTTON: {
            ui_button_cache((UIButton *) element, gpu_api_type, layout, zindex);
        } break;
        case UI_ELEMENT_TYPE_LABEL: {
            ui_label_cache((UILabel *) element, layout, *zindex, mem);
        } break;
        case UI_ELEMENT_TYPE_IMAGE: {
            ui_image_cache((UIImage *) element, layout, *zindex);
        } break;
        case UI_ELEMENT_TYPE_VIDEO: {
            ui_video_cache((UIVideo *) element, layout, *zindex);
        } break;
        case UI_ELEMENT_TYPE_VIEW_WINDOW: {
            ui_window_cache((UIWindow *) element, gpu_api_type, layout, zindex);
        } break;
        case UI_ELEMENT_TYPE_VIEW_PANEL: {
            UIPanel* const panel = (UIPanel *) element;
            if (panel->panel_flags & UI_PANEL_FLAG_POPUP) {
                ui_popup_layout(layout, panel);
            }

            ui_panel_cache(panel, gpu_api_type, layout, zindex);
        } break;
        case UI_ELEMENT_TYPE_CURSOR: {
            ui_cursor_cache((UICursor *) element, layout);
        } break;
        case UI_ELEMENT_TYPE_CUSTOM: {
            ui_dimension_calculate(layout, element);

            if (element->render_func) {
                // Own name, otherwise it looks like ui_element_cache_element in the profiler
                PROFILE_SCOPE_DEBUG(PROFILE_UI_CACHE_CUSTOM, "ui_custom_render_func");

                layout->render[element->render_func - 1](
                    app,
                    element,
                    gpu_api_type,
                    layout,
                    *zindex,
                    mem
                );

                // Custom render functions manage their own zindex
                // -> continue after the last vertex they created
                if (vertices->count > vertex_start) {
                    *zindex = oms_min(*zindex, vertices->elements[vertices->count - 1].position.z);
                }
            }
        } break;
        case UI_ELEMENT_TYPE_CHECKBOX:
        case UI_ELEMENT_TYPE_RADIO: {
            ui_checkbox_cache((UICheckbox *) element, gpu_api_type, layout, zindex);
        } break;
        case UI_ELEMENT_TYPE_SLIDER: {
            ui_slider_cache((UISlider *) element, gpu_api_type, layout, zindex);
        } break;
        case UI_ELEMENT_TYPE_INPUT:
        case UI_ELEMENT_TYPE_TEXTAREA: {
            ui_input_cache((UIInput *) element, gpu_api_type, layout, zindex, mem);
        } break;
        case UI_ELEMENT_TYPE_SELECT: {
            ui_select_cache((UISelect *) element, gpu_api_type, layout, zindex, mem);
        } break;
        case UI_ELEMENT_TYPE_OPTION_LIST: {
            ui_option_list_cache((UIOptionList *) element, gpu_api_type, layout, zindex, mem);
        } break;
        case UI_ELEMENT_TYPE_VIEW_TAB: {
            ui_tab_cache((UITab *) element, gpu_api_type, layout, zindex, mem);
        } break;
        case UI_ELEMENT_TYPE_TABLE: {
            ui_table_cache((UITable *) element, gpu_api_type, layout, zindex, mem);
        } break;
        case UI_ELEMENT_TYPE_COLOR_PICKER: {
            ui_color_picker_cache((UIColorPicker *) element, gpu_api_type, layout, zindex);
        } break;
        case UI_ELEMENT_TYPE_COLOR_PANEL: {
            ui_color_panel_cache((UIColorPanel *) element, gpu_api_type, layout, zindex);
        } break;
        case UI_ELEMENT_TYPE_DATA: {
            // Never drawn (always hidden)
        } break;
        case UI_ELEMENT_TYPE_TEXT:
        case UI_ELEMENT_TYPE_LINK:
        case UI_ELEMENT_TYPE_MANUAL: {
            // @todo Not implemented yet, we still need the dimension for the children and hit testing
            ui_dimension_calculate(layout, element);
        } break;

        case UI_ELEMENT_TYPE_SIZE: {
            UNREACHABLE();
        }
    }

    // Keyboard focus (e.g. tab navigation) is shown as a frame around the element
    if (offset == layout->interaction.nav_focus) {
        *zindex = camera_step_closer(gpu_api_type, *zindex);

        const UIAttributeDimension* const dim = &element->dimension;
        ui_border_solid_vertices(
            {dim->pos.x - 2.0f, dim->pos.y + 2.0f, dim->dim.x + 4.0f, dim->dim.y + 4.0f},
            UI_DEFAULT_CONTROL_BORDER_FOCUS, 2,
            vertices, indices, *zindex
        );
    }

    if (ui_element_is_dimmed(layout, element)) {
        for (int32 i = vertex_start; i < vertices->count; ++i) {
            const uint32 color = vertices->elements[i].color;
            vertices->elements[i].color = (color & 0xFFFFFF00) | (((color & 0xFF) * UI_DISABLED_ALPHA) >> 8);
        }
    }
}

/**
 * Generates the vertices of an element and clips them to the panel it is in
 *
 * Passes a changed position/size on to the elements that depend on it (children, checkbox of a label)
 *
 * @param bool* needs_recache Set to true if an already cached element depends on this one -> another ui_cache() is needed
 *
 * @return bool true if the position, size or scroll offset of the element changed
 */
static
bool ui_element_cache_generate(
    void* app,
    GpuApiType gpu_api_type,
    UILayout* const layout,
    UICore* const element,
    int32 offset,
    const UICacheClip* const clip,
    f32* const zindex,
    bool* const needs_recache,
    BufferMemory* const __restrict mem
) NO_EXCEPT
{
    ArrayVector<Vertex3DSamplerTextureColor>* const vertices = &layout->ui_vertex_cache;
    ArrayVector<int32>* const indices = &layout->ui_index_cache;

    const int32 vertex_start = vertices->count;
    const int32 index_start = indices->count;

    const v2_f32 old_pos = element->dimension.pos;
    const v2_f32 old_dim = element->dimension.dim;

    ui_element_cache_element(app, gpu_api_type, layout, element, offset, zindex, mem);

    if (clip) {
        ui_vertices_clip_or_remove(vertices, indices, vertex_start, index_start, clip->clip);
    }

    const bool resized = old_dim.x != element->dimension.dim.x || old_dim.y != element->dimension.dim.y;

    // The content of a scroll panel also depends on its scroll offset -> every change of the panel counts
    const bool moved = resized
        || old_pos.x != element->dimension.pos.x || old_pos.y != element->dimension.pos.y
        || (element->change_type & UI_ELEMENT_CHANGE_GEOMETRY)
        || (element->change_type
            && element->type == UI_ELEMENT_TYPE_VIEW_PANEL
            && (((const UIPanel *) element)->panel_flags & UI_PANEL_FLAG_SCROLL)
        );

    if (moved) {
        ui_element_children_mark(layout, element);
    }

    // The size of a checkbox includes its label but the checkbox is cached before its label
    if (resized && element->type == UI_ELEMENT_TYPE_LABEL) {
        UICore* const parent = ui_element_get(layout, element->parent_offset);
        if (parent->type == UI_ELEMENT_TYPE_CHECKBOX || parent->type == UI_ELEMENT_TYPE_RADIO) {
            parent->change_type |= UI_ELEMENT_CHANGE_CONTENT;
            *needs_recache = true;
        }
    }

    return moved;
}

/**
 * Clip area of the subtree of a clipping panel
 *
 * @param const UICacheClip*    outer   Clip area the panel is in (NULL = none)
 * @param bool                  moved   The position, size or scroll offset of the panel changed
 */
static inline
UICacheClip ui_cache_clip_create(const UICore* const element, int32 offset, const UICacheClip* const outer, bool moved) NO_EXCEPT
{
    const UIPanel* const panel = (const UIPanel *) element;
    UICacheClip clip = {
        element->skip_offset,
        offset,
        ui_clip_from_rect(
            (panel->panel_flags & UI_PANEL_FLAG_SCROLL)
                ? ui_panel_viewport(panel)
                : ui_dimension_rect(&element->dimension)
        ),
        moved
    };

    if (outer) {
        clip.clip = ui_clip_intersect(clip.clip, outer->clip);
        clip.moved |= outer->moved;
    }

    return clip;
}

#if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
    /**
     * Compares the cached vertices of an unchanged element with newly generated vertices
     *
     * A difference means that somebody changed the element (or something it depends on) without marking it as changed.
     * The user would see the old state until something else changes the element -> it is only reported, not fixed.
     *
     * @return bool false if the cached vertices are outdated
     */
    static
    bool ui_element_cache_is_valid(
        void* app,
        GpuApiType gpu_api_type,
        UILayout* const layout,
        UICore* const element,
        BufferMemory* const __restrict mem
    ) NO_EXCEPT
    {
        // Custom elements decide when they are re-generated (e.g. a chart always has new data)
        if (element->cache_frame != layout->cache_frame
            || element->change_type
            || element->type == UI_ELEMENT_TYPE_CUSTOM
            || ui_element_is_volatile(element)
        ) {
            return true;
        }

        // Clip area of all parents
        UICacheClip clip = {};
        bool has_clip = false;
        for (const UICore* parent = ui_element_parent(layout, element); parent; parent = ui_element_parent(layout, parent)) {
            // Hidden or another ui_cache() is already needed (e.g. the visible area of a scroll panel changed)
            if ((parent->cache_frame != layout->cache_frame && parent != layout->ui_root) || parent->change_type) {
                return true;
            }

            if (ui_panel_is_clipping(parent)) {
                clip = ui_cache_clip_create(parent, 0, has_clip ? &clip : NULL, false);
                has_clip = true;
            }
        }

        // The back buffer isn't used between two ui_cache() calls
        ui_cache_buffers_swap(layout);

        ArrayVector<Vertex3DSamplerTextureColor>* const vertices = &layout->ui_vertex_cache;
        ArrayVector<int32>* const indices = &layout->ui_index_cache;
        vertices->count = 0;
        indices->count = 0;

        const UIAttributeDimension dimension = element->dimension;
        f32 zindex = element->cache_zindex_start;
        ui_element_cache_element(app, gpu_api_type, layout, element, ui_element_offset(layout, element), &zindex, mem);
        element->dimension = dimension;

        if (has_clip) {
            ui_vertices_clip_or_remove(vertices, indices, 0, 0, clip.clip);
        }

        bool is_valid = vertices->count <= element->cache_vertex_count && indices->count <= element->cache_index_count;
        for (int32 i = 0; i < element->cache_index_count && is_valid; ++i) {
            const int32 index = layout->ui_index_total.elements[element->cache_index_start + i] - element->cache_vertex_start;
            is_valid = index == (i < indices->count ? indices->elements[i] : 0);
        }

        // Without the zindex, a shifted zindex can have a different rounding
        const Vertex3DSamplerTextureColor* const cached = layout->ui_vertex_total.elements + element->cache_vertex_start;
        for (int32 i = 0; i < vertices->count && is_valid; ++i) {
            const Vertex3DSamplerTextureColor* const vertex = &vertices->elements[i];
            is_valid = vertex->position.x == cached[i].position.x
                && vertex->position.y == cached[i].position.y
                && vertex->sampler == cached[i].sampler
                && vertex->tex_coord.x == cached[i].tex_coord.x
                && vertex->tex_coord.y == cached[i].tex_coord.y
                && vertex->color == cached[i].color;
        }

        ui_cache_buffers_swap(layout);

        return is_valid;
    }

    /**
     * Checks one element per ui_cache() (round robin), too slow to check all of them every time
     */
    static
    void ui_cache_verify(
        void* app,
        GpuApiType gpu_api_type,
        UILayout* const layout,
        BufferMemory* const __restrict mem
    ) NO_EXCEPT
    {
        const int32 offset = layout->cache_verify ? layout->cache_verify : layout->ui_root->next_offset;
        if (!offset) {
            return;
        }

        UICore* const element = ui_element_get(layout, offset);
        layout->cache_verify = element->next_offset;

        if (!ui_element_cache_is_valid(app, gpu_api_type, layout, element, mem)) {
            LOG_1("[ERROR] UI element at offset %d (type %d) changed without setting change_type", offset, (int32) element->type);
        }
    }
#endif

// Max. elements a patch re-generates, more changes = the normal ui_cache()
#define UI_CACHE_PATCH_MAX_ELEMENTS 64

// Clipping panel of ui_cache_in_place() + did something change inside of it
struct UICachePatchClip {
    UICacheClip clip;
    bool scroll;
    bool changed;
};

/**
 * Fast path of ui_cache(): patches the output of the last ui_cache()
 *
 * Most changes don't change the structure of the output (e.g. the cursor moved, a hovered button changed its color,
 * a label got a text that fits into its reserved range). The changed elements are re-generated with their old zindex and
 * written over their old vertex/index range -> the unchanged elements are neither copied nor re-generated and the
 * application only has to copy/upload the changed ranges.
 *
 * The buffers are already swapped: the last output is in ui_vertex_total/ui_index_total and patched there,
 * ui_vertex_cache/ui_index_cache is the scratch memory of the re-generated elements.
 *
 * A rejected patch isn't lost, the normal ui_cache() copies the already patched elements like every other
 * unchanged element. Only the element that didn't fit is generated a second time.
 *
 * The cache_frame of the layout stays the same: the output is still the output of the last normal ui_cache()
 *
 * @return bool false = not or only partially patched (the normal ui_cache() re-builds the output)
 */
static
bool ui_cache_in_place(
    void* app,
    GpuApiType gpu_api_type,
    UILayout* const layout,
    BufferMemory* const __restrict mem
) NO_EXCEPT
{
    ArrayVector<Vertex3DSamplerTextureColor>* const vertices = &layout->ui_vertex_cache;
    ArrayVector<int32>* const indices = &layout->ui_index_cache;

    Vertex3DSamplerTextureColor* const output_vertices = layout->ui_vertex_total.elements;
    int32* const output_indices = layout->ui_index_total.elements;

    const uint32 frame = layout->cache_frame;

    // Clipping panels of the current subtree (same as ui_cache) + did something change inside of them
    UICachePatchClip clips[UI_CLIP_STACK_SIZE];
    int32 clip_count = 0;

    int32 regenerated = 0;
    int32 visited = 0;
    bool needs_recache = false;

    UICachePatch patch = {};

    bool ok = true;
    int32 offset = layout->ui_root->next_offset;
    while (true) {
        // Leaving clipped subtrees
        while (clip_count > 0 && clips[clip_count - 1].clip.end == offset) {
            const UICachePatchClip* const left = &clips[--clip_count];
            if (!left->changed) {
                continue;
            }

            // The content size + scrollbars of a scroll panel depend on its children
            if (left->scroll) {
                ok = false;
                break;
            }

            if (clip_count) {
                clips[clip_count - 1].changed = true;
            }
        }

        if (!ok || !offset) {
            break;
        }

        UICore* const element = ui_element_get(layout, offset);
        const bool is_cached = element->cache_frame == frame;
        if (element->state & UI_STATE_HIDDEN) {
            // Was visible in the output -> its vertices would have to be removed
            if (is_cached) {
                ok = false;
                break;
            }

            offset = element->skip_offset;
            continue;
        }

        // Not part of the output (newly visible) or drawn at a different position in the output (e.g. moved to the front)
        if (!is_cached || (element->change_type & UI_ELEMENT_CHANGE_ORDER)) {
            ok = false;
            break;
        }

        ++visited;

        const UICacheClip* const clip = clip_count ? &clips[clip_count - 1].clip : NULL;
        bool moved = false;

        if (element->change_type || (clip && clip->moved) || ui_element_is_volatile(element)) {
            const bool scroll_panel = element->type == UI_ELEMENT_TYPE_VIEW_PANEL
                && (((const UIPanel *) element)->panel_flags & UI_PANEL_FLAG_SCROLL);

            if (scroll_panel || regenerated >= UI_CACHE_PATCH_MAX_ELEMENTS) {
                ok = false;
                break;
            }

            ++regenerated;

            // Generated in the empty scratch memory with the old zindex
            vertices->count = 0;
            indices->count = 0;
            f32 zindex = element->cache_zindex_start;

            moved = ui_element_cache_generate(
                app, gpu_api_type, layout, element, offset, clip, &zindex, &needs_recache, mem
            );

            // The structure must stay the same (fits into its range in the output, same zindex steps for the following elements)
            if (vertices->count > element->cache_vertex_count
                || indices->count > element->cache_index_count
                || zindex != element->cache_zindex_end
            ) {
                // The new position/size is already calculated -> remember that it changed
                element->change_type |= moved ? UI_ELEMENT_CHANGE_GEOMETRY : UI_ELEMENT_CHANGE_CONTENT;
                ok = false;
                break;
            }

            memcpy(
                output_vertices + element->cache_vertex_start,
                vertices->elements,
                vertices->count * sizeof(Vertex3DSamplerTextureColor)
            );

            // The indices are rebased from the scratch memory to the range of the element
            int32* const index_dst = output_indices + element->cache_index_start;
            for (int32 i = 0; i < indices->count; ++i) {
                index_dst[i] = indices->elements[i] + element->cache_vertex_start;
            }

            // The element may have used more of its range before
            ui_cache_indices_fill(index_dst, indices->count, element->cache_index_count, element->cache_vertex_start);

            ui_cache_range_add(
                patch.vertex_ranges, &patch.vertex_range_count,
                element->cache_vertex_start, element->cache_vertex_start + vertices->count
            );
            ui_cache_range_add(
                patch.index_ranges, &patch.index_range_count,
                element->cache_index_start, element->cache_index_start + element->cache_index_count
            );

            element->change_type = UI_ELEMENT_CHANGE_NONE;

            if (clip_count) {
                clips[clip_count - 1].changed = true;
            }
        }

        // Entering the subtree of a clipping panel (same as ui_cache)
        if (ui_panel_is_clipping(element)
            && element->next_offset != element->skip_offset
            && clip_count < UI_CLIP_STACK_SIZE
        ) {
            UICachePatchClip* const entry = &clips[clip_count++];
            entry->clip = ui_cache_clip_create(element, offset, clip, moved);
            entry->scroll = (((const UIPanel *) element)->panel_flags & UI_PANEL_FLAG_SCROLL) != 0;
            entry->changed = false;
        }

        offset = element->next_offset;
    }

    if (!ok) {
        // The remaining elements of these subtrees still have the old clipping
        for (int32 i = 0; i < clip_count; ++i) {
            if (clips[i].clip.moved) {
                ui_element_get(layout, clips[i].clip.element)->change_type |= UI_ELEMENT_CHANGE_GEOMETRY;
            }
        }

        return false;
    }

    layout->cache_patch = patch;
    layout->cache_elements_generated = regenerated;
    layout->cache_elements_reused = visited - regenerated;
    layout->dirty = needs_recache ? UI_LAYOUT_DIRTY : UI_LAYOUT_DIRTY_NONE;
    ++layout->hit_epoch;

    return true;
}

/**
 * Creates the vertices for all visible elements
 *
 * The tree is traversed in pre-order, so a parent is always calculated before its children (the dimension calculation
 * only needs the parent) and later elements are drawn on top of earlier elements (zindex moves closer with every element).
 *
 * Children of clipping panels (e.g. scroll panels) are clipped on the cpu.
 * The clip rects are a stack, a subtree ends when the traversal reaches the skip_offset of the panel.
 *
 * Unchanged elements are re-used from the last output (see "Incremental caching")
 *
 * ui_cache() only renders the current state, the ui_input_* functions change it
 * Exception: calculated values like dimensions or the content size of scroll panels.
 * If such a value changed in a way that affects other elements (e.g. scrollbars appear) the layout stays dirty.
 */
void ui_cache(
    void* app,
    GpuApiType gpu_api_type,
    UILayout* const layout,
    BufferMemory* const __restrict mem
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_UI_CACHE);

    ASSERT_TRUE(
        layout->ui_root
        && layout->ui_vertex_total.elements
        && layout->ui_index_total.elements
    );

    // The buffers are swapped, the output must fit into both
    ASSERT_TRUE(layout->ui_vertex_total.capacity == layout->ui_vertex_cache.capacity);
    ASSERT_TRUE(layout->ui_index_total.capacity == layout->ui_index_cache.capacity);

    // Values that affect every element, if one of them changed nothing can be re-used
    // (no need to hash them, the font pointer, font scale + gpu api fit into one value)
    // The values of a layout only change one at a time -> a xor of them always results in a different value
    const uint32 font_scale_bits = BITCAST(layout->font->base.scale, uint32);

    const uint64 cache_global_hash = (uint64) (uintptr_t) layout->font
        ^ ((uint64) font_scale_bits << 16)
        ^ ((uint64) gpu_api_type << 56);

    // Is there an output of the last ui_cache() that is valid for the current global values?
    // 0 = never cached, a reset layout has no output
    const bool has_output = layout->cache_frame
        && layout->ui_vertex_cache.count
        && layout->cache_global_hash == cache_global_hash;

    const bool scrollbars_changed = ui_cache_interaction_mark(layout);

    // The size of the screen changed
    UICore* const root = layout->ui_root;
    const bool root_changed = root->change_type != UI_ELEMENT_CHANGE_NONE;
    if (root_changed) {
        ui_element_children_mark(layout, root);
        root->change_type = UI_ELEMENT_CHANGE_NONE;
    }

    // The last output is the source of the unchanged elements from here on
    ui_cache_buffers_swap(layout);

    if (has_output
        && !scrollbars_changed
        && !root_changed
        && ui_cache_in_place(app, gpu_api_type, layout, mem)
    ) {
        // The patched last output is the new output
        ui_cache_buffers_swap(layout);

        #if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
            ui_cache_verify(app, gpu_api_type, layout, mem);
        #endif

        return;
    }

    ArrayVector<Vertex3DSamplerTextureColor>* const vertices = &layout->ui_vertex_cache;
    ArrayVector<int32>* const indices = &layout->ui_index_cache;

    vertices->count = 0;
    indices->count = 0;

    layout->cache_elements_generated = 0;
    layout->cache_elements_reused = 0;

    // Degenerate starting point
    array_vector_insert(vertices, {{0.0f, 0.0f, UI_ZINDEX_START}, 0, {0}});

    // The element cache data is only valid for the last ui_cache() call
    const uint32 previous_frame = layout->cache_frame;
    const uint32 frame = ++layout->cache_frame;

    // Overflow of the frame counter -> old cache data might look valid
    const bool incremental = has_output && frame > previous_frame;

    layout->cache_global_hash = cache_global_hash;

    const UIInteraction* const interaction = &layout->interaction;

    f32 zindex = UI_ZINDEX_START;
    // Is another ui_cache() needed right after this one?
    // A scroll panel only knows its content size after all of its children were laid out.
    // If the content size changed in a way that makes a scrollbar appear/disappear, the viewport of the panel changes
    // -> its children were laid out for the old viewport and must be laid out again.
    // -> In that case the layout stays dirty.
    bool needs_recache = false;
    bool needs_element_recache = false;

    UICacheClip clips[UI_CLIP_STACK_SIZE];
    int32 clip_count = 0;

    // Reserved but unused space of all elements
    int32 unused_vertices = 0;
    int32 unused_indices = 0;

    int32 offset = root->next_offset;
    while (true) {
        // Leaving clipped subtrees
        while (clip_count > 0 && clips[clip_count - 1].end == offset) {
            const int32 panel_offset = clips[--clip_count].element;
            UIPanel* const panel = (UIPanel *) ui_element_get(layout, panel_offset);

            if (panel->panel_flags & UI_PANEL_FLAG_SCROLL) {
                // The children are calculated now -> content size + scrollbars on top of the content
                // The scrollbars are always re-generated (they are not part of the cached element vertices)
                zindex = camera_step_closer(gpu_api_type, zindex);

                const int32 vertex_start = vertices->count;
                const int32 index_start = indices->count;

                const bool dragged = interaction->scroll_dragged == panel_offset;
                needs_recache |= ui_panel_scroll_finish(
                    panel, gpu_api_type, layout, &zindex,
                    dragged && interaction->scroll_drag_axis == UI_SCROLL_AXIS_X,
                    dragged && interaction->scroll_drag_axis == UI_SCROLL_AXIS_Y
                );

                if (clip_count) {
                    ui_vertices_clip_or_remove(
                        vertices, indices,
                        vertex_start, index_start,
                        clips[clip_count - 1].clip
                    );
                }
            }
        }

        if (!offset) {
            break;
        }

        UICore* const element = ui_element_get(layout, offset);

        if (element->state & UI_STATE_HIDDEN) {
            // Skip the entire subtree
            offset = element->skip_offset;
            continue;
        }

        zindex = camera_step_closer(gpu_api_type, zindex);

        const UICacheClip* const clip = clip_count ? &clips[clip_count - 1] : NULL;
        const bool is_cached = incremental && element->cache_frame == previous_frame;
        bool moved = false;

        // A different order only changes the zindex + the position in the output
        const bool reuse = is_cached
            && !(element->change_type & ~UI_ELEMENT_CHANGE_ORDER)
            && !(clip && clip->moved)
            && !ui_element_is_volatile(element);

        if (reuse) {
            ui_element_cache_copy(layout, element, zindex - element->cache_zindex_start);
            zindex = element->cache_zindex_end;

            ++layout->cache_elements_reused;
        } else {
            const int32 vertex_start = vertices->count;
            const int32 index_start = indices->count;
            const f32 zindex_start = zindex;

            moved = ui_element_cache_generate(
                app, gpu_api_type, layout, element, offset, clip, &zindex, &needs_element_recache, mem
            );

            ASSERT_TRUE(vertices->count <= vertices->capacity);
            ASSERT_TRUE(indices->count <= indices->capacity);

            // The amount changed since the last ui_cache() -> it probably changes again
            // Clipped elements don't need it, a change inside of a scroll panel always re-builds the output
            if (is_cached && !clip && element->cache_vertex_count) {
                const int32 vertex_end = vertex_start + ui_cache_reserve_size(
                    vertices->count - vertex_start, element->cache_vertex_count, UI_CACHE_RESERVE_VERTICES
                );
                const int32 index_end = index_start + ui_cache_reserve_size(
                    indices->count - index_start, element->cache_index_count, UI_CACHE_RESERVE_INDICES
                );

                // The extra space must never take the space of elements that really need it
                unused_vertices += vertex_end - vertices->count;
                unused_indices += index_end - indices->count;
                if (unused_vertices <= vertices->capacity / 8
                    && unused_indices <= indices->capacity / 8
                    && vertex_end <= vertices->capacity
                    && index_end <= indices->capacity
                ) {
                    ui_cache_indices_fill(indices->elements, indices->count, index_end, vertex_start);
                    vertices->count = vertex_end;
                    indices->count = index_end;
                }
            }

            element->cache_vertex_start = vertex_start;
            element->cache_vertex_count = vertices->count - vertex_start;
            element->cache_index_start = index_start;
            element->cache_index_count = indices->count - index_start;
            element->cache_zindex_start = zindex_start;
            element->cache_zindex_end = zindex;

            ++layout->cache_elements_generated;
        }

        element->cache_frame = frame;

        // Entering the subtree of a clipping panel
        if (ui_panel_is_clipping(element)
            && element->next_offset != element->skip_offset
            && clip_count < UI_CLIP_STACK_SIZE
        ) {
            clips[clip_count++] = ui_cache_clip_create(element, offset, clip, moved);
        }

        element->change_type = UI_ELEMENT_CHANGE_NONE;
        offset = element->next_offset;
    }

    // The whole output changed
    layout->cache_patch = {};
    layout->cache_patch.full = true;

    // A needed re-cache (e.g. scrollbars appeared) should converge immediately
    layout->dirty = UI_LAYOUT_DIRTY_NONE;
    if (needs_recache) {
        layout->dirty = UI_LAYOUT_DIRTY | UI_LAYOUT_DIRTY_INTERACTION;
    } else if (needs_element_recache) {
        layout->dirty = UI_LAYOUT_DIRTY;
    }
    ++layout->hit_epoch;

    #if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
        ui_cache_verify(app, gpu_api_type, layout, mem);
    #endif
}

////////////////////////////////////////////////////////////////
// Hit testing
////////////////////////////////////////////////////////////////

FORCE_INLINE
bool ui_element_has_action(const UICore* const element) NO_EXCEPT
{
    if (element->state & UI_STATE_DISABLED) {
        return false;
    } else if (element->flags & UI_ELEMENT_FLAG_ACTION_MASK) {
        return true;
    }

    return element->type == UI_ELEMENT_TYPE_BUTTON
        && ((const UIButton *) element)->on_click;
}

/**
 * Finds the UI element at a given position
 *
 * Coordinates are in the same space as UICore::dimension (y-up, origin bottom left).
 * If your mouse coordinates are y-down you need to convert them first (y = screen_height - mouse_y)
 * The dimensions are only valid after ui_cache() calculated them.
 *
 * Since the tree is stored in pre-order, which is also the render order,
 * the LAST element in pre-order that contains the position is the top most (and deepest) element.
 * -> One linear walk through the element buffer, no recursion needed
 * Children of clipping panels (e.g. scroll panels) can only be hit inside of the visible area,
 * if the position is outside of it the whole subtree is skipped.
 *
 * Action bubbling:
 *      If the top most element has no action bound, the action "bubbles" up to the closest parent that has one.
 *      e.g. click on the window title label (no action) -> window title (movable) is returned
 *           click on a button label (no action) -> button (on_click) is returned
 *
 * @param UICore** hit_element (optional) Top most element at (x, y) regardless of actions.
 *                             If it is NULL the UI wasn't hit at all (e.g. forward the input to the game world)
 *
 * @return UICore* Element with an action bound or NULL
 */
UICore* ui_element_at_position(
    const UILayout* const layout,
    f32 x, f32 y,
    UICore** hit_element = NULL
) NO_EXCEPT
{
    ASSERT_TRUE(layout->ui_root);

    UICore* hit = NULL;
    int32 offset = layout->ui_root->next_offset;
    while (offset) {
        UICore* const element = ui_element_get(layout, offset);

        if (element->state & UI_STATE_HIDDEN) {
            offset = element->skip_offset;
            continue;
        }

        if (!(element->flags & UI_ELEMENT_FLAG_IGNORE_HIT)
            && ui_dimension_contains(&element->dimension, x, y)
        ) {
            hit = element;
        }

        // Children of a clipping panel are only visible inside of it
        if (ui_panel_is_clipping(element)) {
            const UIPanel* const panel = (const UIPanel *) element;
            const UIClipRect clip = ui_clip_from_rect(
                (panel->panel_flags & UI_PANEL_FLAG_SCROLL)
                    ? ui_panel_viewport(panel)
                    : ui_dimension_rect(&element->dimension)
            );

            if (!ui_clip_contains(clip, x, y)) {
                offset = element->skip_offset;
                continue;
            }
        }

        offset = element->next_offset;
    }

    if (hit_element) {
        *hit_element = hit;
    }

    // Bubble up to the closest element with an action
    UICore* found = hit;
    while (found && !ui_element_has_action(found)) {
        found = ui_element_parent(layout, found);
    }

    // The root is never a valid result
    return found == layout->ui_root ? NULL : found;
}

/**
 * Is position x/y a scrollbar and if yes return that element that contains that scrollbar
 *
 * @param UICore*       element Element under the pointer
 * @param UIScrollAxis* axis    Output: axis of the scrollbar at the position
 * @param UIScrollInfo* info    Output: scroll info of that axis
 *
 * @return UICore* Owner of the scrollbar or NULL (no scrollbar at the position, e.g. a click into the content)
 */
inline
UICore* ui_scrollbar_owner_at(
    const UILayout* const layout, UICore* element, f32 x, f32 y,
    UIScrollAxis* const axis, UIScrollInfo* const info
) NO_EXCEPT
{
    while (element && element != layout->ui_root) {
        if (ui_element_scroll_info(layout, element, UI_SCROLL_AXIS_Y, info)
            && ui_scrollbar_contains(info, x, y)
        ) {
            *axis = UI_SCROLL_AXIS_Y;
            return element;
        } else if (ui_element_scroll_info(layout, element, UI_SCROLL_AXIS_X, info)
            && ui_scrollbar_contains(info, x, y)
        ) {
            *axis = UI_SCROLL_AXIS_X;
            return element;
        }

        element = ui_element_parent(layout, element);
    }

    return NULL;
}

////////////////////////////////////////////////////////////////
// Input handling
////////////////////////////////////////////////////////////////
//
// Every update tick polls the input first and then updates the ui state with the ui_input_* functions.
// This uses the rects of the last ui_cache(). The game logic runs afterwards and may also change the ui state,
// that's why the vertices are only rebuilt at the end by ui_cache().
//
// ui_cache() only reads the state, it never changes it.
// This keeps ui_cache independent from the input and allows to throttle it (e.g. gpu_ui_fps)
// while the state is still updated every tick.
// The hit test uses the rects of the previous ui_cache() call -> 1 frame latency in accuracy

/**
 * Physical pixels per ui unit of a layout (UILayout::scale, 0 = 1)
 */
CONSTEXPR FORCE_INLINE
f32 ui_layout_scale(const UILayout* const layout) NO_EXCEPT
{
    return layout->scale > 0.0f ? layout->scale : 1.0f;
}

/**
 * Converts window coordinates (pixels, y-down, origin top left) to ui coordinates (ui units, y-up, origin bottom left)
 */
CONSTEXPR FORCE_INLINE
v2_f32 ui_window_to_ui_position(const UILayout* const layout, f32 x, f32 y) NO_EXCEPT
{
    const f32 scale = ui_layout_scale(layout);

    return {
        x / scale,
        layout->ui_root
            ? layout->ui_root->dimension.dim.y - y / scale
            : y / scale
    };
}

// Pointer (mouse) state for one tick
// @question Should I move this to Input.h?
struct UIPointerInput {
    // Pointer position in ui coordinates
    f32 x;
    f32 y;

    // Primary button is currently down
    bool down;

    // Primary button was released this tick
    // Required to detect a press + release within the same tick (key state PRESSED | RELEASED -> down = false, released = true)
    bool released;

    // Secondary button (e.g. right mouse button) was pressed this tick (context_target)
    bool secondary_pressed;

    // Mouse wheel movement this tick in notches (y: positive = away from the user, x: positive = right)
    f32 wheel_x;
    f32 wheel_y;

    // Current time in microseconds, used for double/triple clicks (0 = no multi click detection)
    uint64 time;
};

// Max time between clicks of a double/triple click
// @question shouldn't this be part of the Input.h?
#define UI_MULTI_CLICK_TIME 500000

enum UIInputResult : byte {
    UI_INPUT_RESULT_NONE = 0,

    // Some element state/position/order changed -> ui needs to be re-cached
    UI_INPUT_RESULT_CHANGED = 1 << 0,

    // The pointer is used by the UI -> the game should ignore the pointer input
    UI_INPUT_RESULT_CAPTURED = 1 << 1,

    // An element got clicked
    UI_INPUT_RESULT_CLICKED = 1 << 2,

    // An element got right clicked (context_target), e.g. open a context menu
    UI_INPUT_RESULT_CONTEXT = 1 << 3,
};

/**
 * Sets/removes a state flag of an element and marks it as changed
 *
 * @param bool enable Defines wether the state value should be added(set) or removed(unset)
 *
 * @return bool true if the state changed
 */
inline
bool ui_element_state_set(UILayout* const layout, int32 offset, byte state, bool enable) NO_EXCEPT
{
    ASSERT_TRUE(offset);

    UICore* const element = ui_element_get(layout, offset);
    const byte new_state = enable
        ? (byte) (element->state | state)
        : (byte) (element->state & ~state);

    if (new_state == element->state) {
        return false;
    }

    element->state = new_state;
    element->change_type |= UI_ELEMENT_CHANGE_CONTENT;

    return true;
}

// Closest element (self or parent) with any of the flags that is not disabled
inline
UICore* ui_element_closest_with_flag(const UILayout* const layout, UICore* element, uint16 flags) NO_EXCEPT
{
    while (element
        && element != layout->ui_root
        && (!(element->flags & flags) || (element->state & UI_STATE_DISABLED))
    ) {
        element = ui_element_parent(layout, element);
    }

    return element == layout->ui_root ? NULL : element;
}

/**
 * Element that gets moved/resized when dragging a movable/resizable element
 * A movable element inside of a window moves the window (e.g. window title), otherwise the element moves itself
 */
inline
UICore* ui_element_drag_target(const UILayout* const layout, UICore* const movable) NO_EXCEPT
{
    if (movable->type == UI_ELEMENT_TYPE_VIEW_WINDOW) {
        return movable;
    }

    UICore* const window = ui_parent_element_by_type(layout, movable, UI_ELEMENT_TYPE_VIEW_WINDOW);

    return window ? window : movable;
}

/**
 * Moves the dragged element by the pointer movement since the drag start
 *
 * @return bool true if the position changed
 */
inline
bool ui_drag_update(UILayout* const layout, f32 x, f32 y) NO_EXCEPT
{
    UIInteraction* const interaction = &layout->interaction;
    UICore* const element = ui_element_get(layout, interaction->dragged);
    const UICore* const parent = ui_element_get(layout, element->parent_offset);
    UIAttributeDimension* const dim = &element->dimension;

    // Pointer movement in ui coordinates (y-up)
    f32 dx = x - interaction->drag_start_pointer.x;
    f32 dy = y - interaction->drag_start_pointer.y;

    // Relative positions are fractions of the parent size
    if (dim->flag & UI_DIMENSION_POS_X_RELATIVE) {
        dx = parent->dimension.dim.x > 0.0f ? dx / parent->dimension.dim.x : 0.0f;
    }

    if (dim->flag & UI_DIMENSION_POS_Y_RELATIVE) {
        dy = parent->dimension.dim.y > 0.0f ? dy / parent->dimension.dim.y : 0.0f;
    }

    // pos_raw is an offset from the anchor where positive values point towards the inside of the parent
    // -> the sign depends on the anchor
    const v2_f32 new_pos = {
        interaction->drag_start_pos.x + ((dim->align_anchor & UI_ANCHOR_H_RIGHT) ? -dx : dx),
        interaction->drag_start_pos.y + ((dim->align_anchor & UI_ANCHOR_V_TOP) ? -dy : dy)
    };

    if ((new_pos.x == dim->pos_raw.x) & (new_pos.y == dim->pos_raw.y)) {
        return false;
    }

    // @todo Consider to clamp the position so the element can't be moved off screen
    dim->pos_raw = new_pos;
    element->change_type |= UI_ELEMENT_CHANGE_POS;

    return true;
}

/**
 * Resizes the resized element (e.g. window) by the pointer movement since the resize start
 * The top left corner stays where it is (the position is corrected for other alignments)
 * Only pixel sizes can be resized (relative/fill sizes are kept)
 *
 * @return bool true if the size changed
 */
inline
bool ui_resize_update(UILayout* const layout, f32 x, f32 y) NO_EXCEPT
{
    UIInteraction* const interaction = &layout->interaction;
    UICore* const element = ui_element_get(layout, interaction->resized);
    UIAttributeDimension* const dim = &element->dimension;

    v2_f32 min_dim = {40.0f, 20.0f};
    if (element->type == UI_ELEMENT_TYPE_VIEW_WINDOW
        && ((const UIWindow *) element)->min_dim.x > 0.0f
    ) {
        min_dim = ((const UIWindow *) element)->min_dim;
    }

    // Pointer movement: right and down make the element larger
    const f32 dx = x - interaction->drag_start_pointer.x;
    const f32 dy = interaction->drag_start_pointer.y - y;

    const v2_f32 old_dim = dim->dim_raw;
    const v2_f32 old_pos = dim->pos_raw;

    if (!(dim->flag & UI_DIMENSION_DIM_X_RELATIVE) && interaction->drag_start_dim.x > 0.0f) {
        const f32 width = oms_max(interaction->drag_start_dim.x + dx, min_dim.x);
        const f32 delta = width - interaction->drag_start_dim.x;
        dim->dim_raw.x = width;

        // pos.x = base_x - width * align -> move the base to keep the left side in place
        const f32 align = (dim->align_anchor & UI_ALIGN_H_RIGHT)
            ? 1.0f
            : ((dim->align_anchor & UI_ALIGN_H_CENTER)
                ? 0.5f
                : 0.0f
            );

        if (align > 0.0f && !(dim->flag & UI_DIMENSION_POS_X_RELATIVE)) {
            dim->pos_raw.x = interaction->drag_start_pos.x
                + ((dim->align_anchor & UI_ANCHOR_H_RIGHT) ? -1.0f : 1.0f) * align * delta;
        }
    }

    if (!(dim->flag & UI_DIMENSION_DIM_Y_RELATIVE) && interaction->drag_start_dim.y > 0.0f) {
        const f32 height = oms_max(interaction->drag_start_dim.y + dy, min_dim.y);
        const f32 delta = height - interaction->drag_start_dim.y;
        dim->dim_raw.y = height;

        // pos.y (top) = base_y + height * align -> move the base to keep the top in place
        const f32 align = (dim->align_anchor & UI_ALIGN_V_TOP)
            ? 0.0f
            : ((dim->align_anchor & UI_ALIGN_V_CENTER)
                ? 0.5f
                : 1.0f
            );

        if (align > 0.0f && !(dim->flag & UI_DIMENSION_POS_Y_RELATIVE)) {
            dim->pos_raw.y = interaction->drag_start_pos.y
                + ((dim->align_anchor & UI_ANCHOR_V_TOP) ? 1.0f : -1.0f) * align * delta;
        }
    }

    if (old_dim.x == dim->dim_raw.x && old_dim.y == dim->dim_raw.y
        && old_pos.x == dim->pos_raw.x && old_pos.y == dim->pos_raw.y
    ) {
        return false;
    }

    element->change_type |= UI_ELEMENT_CHANGE_DIM_OTHER;

    return true;
}

/**
 * Moves the content of the element whose scrollbar thumb is dragged
 *
 * @return bool true if the scroll offset changed
 */
inline
bool ui_scroll_drag_update(UILayout* const layout, f32 x, f32 y) NO_EXCEPT
{
    UIInteraction* const interaction = &layout->interaction;
    UICore* const element = ui_element_get(layout, interaction->scroll_dragged);
    const UIScrollAxis axis = (UIScrollAxis) interaction->scroll_drag_axis;

    UIScrollInfo info;
    if (!ui_element_scroll_info(layout, element, axis, &info)) {
        return false;
    }

    // Movement towards the end of the track (down/right)
    const f32 delta = axis == UI_SCROLL_AXIS_Y
        ? interaction->drag_start_pointer.y - y
        : x - interaction->drag_start_pointer.x;

    return ui_element_scroll_set(
        layout, element, axis,
        interaction->scroll_drag_start + ui_scrollbar_pointer_to_scroll(&info, axis, delta)
    );
}

// Calls a 1-indexed action (layout->on_actions, 0 = none)
static FORCE_INLINE
void ui_element_action(void* app, UILayout* const layout, UICore* const element, int32 action) NO_EXCEPT
{
    if (action && layout->on_actions) {
        layout->on_actions[action - 1](app, layout, element);
    }
}

/**
 * The input scrolled the element: elements with cached content (virtual tables) move their cached range once the
 * visible part leaves it and call their on_range action, which loads the content of the new range
 *
 * @return void
 */
static inline
void ui_element_scrolled(void* app, UILayout* const layout, UICore* const element) NO_EXCEPT
{
    if (element->type == UI_ELEMENT_TYPE_TABLE) {
        UITable* const table = (UITable *) element;
        if (table->on_range && ui_table_window_update(layout, table)) {
            ui_element_action(app, layout, element, table->on_range);
        }
    }
}

CONSTEXPR static FORCE_INLINE
bool ui_element_is_text_input(const UICore* const element) NO_EXCEPT
{
    return (element->type == UI_ELEMENT_TYPE_INPUT) | (element->type == UI_ELEMENT_TYPE_TEXTAREA);
}

/**
 * Changes which text element receives the keyboard input (0 = none)
 * The caret is placed at the end of the text
 *
 * @return bool true if it changed
 */
inline
bool ui_input_set_editing(UILayout* const layout, int32 offset) NO_EXCEPT
{
    UIInteraction* const interaction = &layout->interaction;
    if (interaction->editing == offset) {
        return false;
    }

    if (interaction->editing) {
        ui_element_state_set(layout, interaction->editing, UI_STATE_FOCUS, false);
    }

    interaction->editing = offset;

    if (offset) {
        ui_element_state_set(layout, offset, UI_STATE_FOCUS, true);
        UIInput* const input = (UIInput *) ui_element_get(layout, offset);
        input->caret = ui_string_length(layout, input->content);
        input->selection_anchor = input->caret;
        ui_input_scroll_to_caret(layout, input);
    }

    layout->dirty |= UI_LAYOUT_DIRTY;

    return true;
}

CONSTEXPR static FORCE_INLINE
bool ui_select_is_open(const UILayout* const __restrict layout, const UISelect* const __restrict select) NO_EXCEPT
{
    return select->popup && layout->interaction.popup == select->popup;
}

/**
 * Opens/closes the popup (option list) of a select
 * A search field is cleared and receives the keyboard input
 */
inline
void ui_select_open(UILayout* const layout, UISelect* const select, bool open) NO_EXCEPT
{
    ASSERT_TRUE(select->popup);

    if (!open) {
        if (ui_select_is_open(layout, select)) {
            ui_popup_close(layout);
        }

        return;
    }

    UIOptionList* const list = (UIOptionList *) ui_element_get(layout, select->list);
    list->scroll = 0.0f;
    list->hovered = -1;

    ui_popup_open(layout, (UIPanel *) ui_element_get(layout, select->popup));

    if (select->search) {
        ui_input_set_text(layout, (UIInput *) ui_element_get(layout, select->search), "", 0);
        ui_input_set_editing(layout, select->search);
    }

    // Show the selected option
    // Clamped like the rendering: an option near the end can't be centered,
    // an unclamped scroll offset the hovered row against the cursor
    // The list dimension isn't calculated yet (next ui_cache)
    // -> the view height is calculated from the row count
    if (select->selected > 0) {
        const f32 row_height = ui_select_row_height(select);
        const int32 count = ui_select_filtered_count(layout, select);
        const f32 view = row_height * (f32) oms_clamp(count, 1, UI_SELECT_MAX_VISIBLE_OPTIONS);

        list->scroll = ui_scroll_clamp(
            row_height * (f32) (select->selected - UI_SELECT_MAX_VISIBLE_OPTIONS / 2),
            row_height * (f32) count,
            view
        );

        list->scroll = ui_scroll_clamp(
            row_height * (f32) (select->selected - UI_SELECT_MAX_VISIBLE_OPTIONS / 2),
            row_height * (f32) count,
            view
        );
    }
}

/**
 * Uses a stored list of options, e.g. a select that switches between different lists at runtime
 * The lists are only stored once (ui_string_list_store) -> a single selection can be switched as often as necessary
 *
 * @param UILayout* layout          UI layout
 * @param UISelect* select          Select
 * @param int32     options         Offset of the list
 * @param int32     option_count    Number of options
 * @param int32     selected        Selected option (single selection, -1 = none), multi selection: nothing is checked
 *
 * @return void
 */
inline
void ui_select_use_options(
    UILayout* const layout, UISelect* const select,
    int32 options, int32 option_count,
    int32 selected = 0
) NO_EXCEPT
{
    ui_select_open(layout, select, false);

    select->options = options;
    select->option_count = (int16) option_count;

    if (select->select_flags & UI_SELECT_FLAG_MULTI) {
        select->multi_selected = option_count > 0
            ? ui_buffer_reserve(layout, (option_count + 7) / 8, 1) // @performance fix division
            : 0;
        select->selected = -1;
    } else {
        select->selected = (int16) ((selected >= 0 && selected < option_count)
            ? selected
            : (option_count > 0 ? 0 : -1)
        );
    }

    select->core.change_type |= UI_ELEMENT_CHANGE_CONTENT;
    layout->dirty |= UI_LAYOUT_DIRTY;
}

/**
 * Replaces the options (e.g. options that are only known at runtime like the connected monitors)
 * The old option texts stay in the element buffer (unused) -> don't call this every frame
 *
 * @param int32 selected Selected option (single selection, -1 = none), multi selection: nothing is checked
 */
inline
void ui_select_set_options(
    UILayout* const layout, UISelect* const select,
    const SimpleString<const char>* options, int32 option_count,
    int32 selected = 0
) NO_EXCEPT
{
    ui_select_use_options(layout, select, ui_string_list_store(layout, options, option_count), option_count, selected);
}

// Opens/closes the popup of a popup owner (select, color picker)
inline
void ui_popup_toggle(UILayout* const layout, int32 popup) NO_EXCEPT
{
    ASSERT_TRUE(popup);

    if (layout->interaction.popup == popup) {
        ui_popup_close(layout);
    } else {
        ui_popup_open(layout, (UIPanel *) ui_element_get(layout, popup));
    }
}

/**
 * Executes the click behaviour of an element
 *      - button:       on_click action
 *      - checkbox:     toggles the value
 *      - radio:        checks the radio (unchecks the other radios of the group)
 *      - select:       opens/closes the option list
 *      - option list:  selects (single) or toggles (multi) the option at the position
 *      - tab:          activates the tab at the position
 *      - table:        selects the row at the position
 *      - color picker: opens/closes the color popup
 *      - color panel:  palette -> picks the color at the position
 */
inline
void ui_element_click(void* app, UILayout* const layout, UICore* const element, f32 x, f32 y) NO_EXCEPT
{
    switch (element->type) {
        case UI_ELEMENT_TYPE_BUTTON: {
            ui_element_action(app, layout, element, ((const UIButton *) element)->on_click);
        } break;
        case UI_ELEMENT_TYPE_CHECKBOX: {
            UICheckbox* const checkbox = (UICheckbox *) element;
            if (ui_checkbox_set(layout, checkbox, !checkbox->checked)) {
                ui_element_action(app, layout, element, checkbox->on_change);
            }
        } break;
        case UI_ELEMENT_TYPE_RADIO: {
            UIRadio* const radio = (UIRadio *) element;
            if (ui_checkbox_set(layout, radio, true)) {
                ui_element_action(app, layout, element, radio->on_change);
            }
        } break;
        case UI_ELEMENT_TYPE_SELECT: {
            UISelect* const select = (UISelect *) element;
            ui_select_open(layout, select, !ui_select_is_open(layout, select));
        } break;
        case UI_ELEMENT_TYPE_OPTION_LIST: {
            UIOptionList* const list = (UIOptionList *) element;
            UISelect* const select = (UISelect *) ui_element_get(layout, list->select);

            const int32 option = ui_select_filtered_option(layout, select, ui_option_list_row_at(layout, list, x, y));
            if (option < 0) {
                break;
            }

            if (select->select_flags & UI_SELECT_FLAG_MULTI) {
                // The popup stays open to select more options
                if (ui_select_set(layout, select, option, !ui_select_is_checked(layout, select, option))) {
                    ui_element_action(app, layout, &select->core, select->on_change);
                }
            } else {
                if (ui_select_set(layout, select, option)) {
                    ui_element_action(app, layout, &select->core, select->on_change);
                }

                ui_select_open(layout, select, false);
            }
        } break;
        case UI_ELEMENT_TYPE_VIEW_TAB: {
            UITab* const tab = (UITab *) element;
            if (ui_tab_set_active(layout, tab, ui_tab_at(tab, x, y))) {
                ui_element_action(app, layout, element, tab->on_change);
            }
        } break;
        case UI_ELEMENT_TYPE_TABLE: {
            UITable* const table = (UITable *) element;
            const int32 row = ui_table_row_at(table, x, y);
            if (row >= 0 && ui_table_select(layout, table, row)) {
                ui_element_action(app, layout, element, table->on_change);
            }
        } break;
        case UI_ELEMENT_TYPE_COLOR_PICKER: {
            ui_popup_toggle(layout, ((const UIColorPicker *) element)->popup);
        } break;
        case UI_ELEMENT_TYPE_COLOR_PANEL: {
            UIColorPanel* const panel = (UIColorPanel *) element;
            UIColorPicker* const picker = (UIColorPicker *) ui_element_get(layout, panel->picker);

            if (picker->picker_type == UI_COLOR_PICKER_TYPE_PALETTE && ui_color_panel_cell_at(layout, panel, x, y) >= 0) {
                if (ui_color_panel_pick(layout, panel, x, y)) {
                    ui_element_action(app, layout, &picker->core, picker->on_change);
                }

                ui_popup_close(layout);
            }
        } break;

        // No click behavior
        case UI_ELEMENT_TYPE_INPUT:
        case UI_ELEMENT_TYPE_LABEL:
        case UI_ELEMENT_TYPE_TEXTAREA:
        case UI_ELEMENT_TYPE_IMAGE:
        case UI_ELEMENT_TYPE_TEXT:
        case UI_ELEMENT_TYPE_LINK:
        case UI_ELEMENT_TYPE_VIEW_WINDOW:
        case UI_ELEMENT_TYPE_VIEW_PANEL:
        case UI_ELEMENT_TYPE_CURSOR:
        case UI_ELEMENT_TYPE_CUSTOM:
        case UI_ELEMENT_TYPE_MANUAL:
        case UI_ELEMENT_TYPE_SLIDER:
        case UI_ELEMENT_TYPE_DATA:
        case UI_ELEMENT_TYPE_VIDEO:
            break;

        case UI_ELEMENT_TYPE_SIZE: {
            UNREACHABLE();
        }
    }
}

/**
 * Value of a control as number (e.g. data driven settings, console)
 *      - slider:     0..1
 *      - checkbox:   0 / 1
 *      - select:     selected option (-1 = none)
 *      - tab:        active tab
 *
 * @param const UICore* element Control
 *
 * @return f32 0 for elements without a value
 */
inline
f32 ui_element_value_get(const UICore* const element) NO_EXCEPT
{
    switch (element->type) {
        case UI_ELEMENT_TYPE_SLIDER: return ((const UISlider *) element)->value;
        case UI_ELEMENT_TYPE_CHECKBOX: return ((const UICheckbox *) element)->checked ? 1.0f : 0.0f;
        case UI_ELEMENT_TYPE_SELECT: return (f32) ((const UISelect *) element)->selected;
        case UI_ELEMENT_TYPE_VIEW_TAB: return (f32) ((const UITab *) element)->active;

        // No value
        case UI_ELEMENT_TYPE_BUTTON:
        case UI_ELEMENT_TYPE_INPUT:
        case UI_ELEMENT_TYPE_LABEL:
        case UI_ELEMENT_TYPE_TEXTAREA:
        case UI_ELEMENT_TYPE_IMAGE:
        case UI_ELEMENT_TYPE_TEXT:
        case UI_ELEMENT_TYPE_LINK:
        case UI_ELEMENT_TYPE_TABLE:
        case UI_ELEMENT_TYPE_VIEW_WINDOW:
        case UI_ELEMENT_TYPE_VIEW_PANEL:
        case UI_ELEMENT_TYPE_CURSOR:
        case UI_ELEMENT_TYPE_CUSTOM:
        case UI_ELEMENT_TYPE_MANUAL:
        case UI_ELEMENT_TYPE_RADIO:
        case UI_ELEMENT_TYPE_OPTION_LIST:
        case UI_ELEMENT_TYPE_COLOR_PICKER:
        case UI_ELEMENT_TYPE_COLOR_PANEL:
        case UI_ELEMENT_TYPE_DATA:
        case UI_ELEMENT_TYPE_VIDEO:
            return 0.0f;

        case UI_ELEMENT_TYPE_SIZE:
            break;
    }

    UNREACHABLE();
}

/**
 * Sets the value of a control (same meaning as ui_element_value_get), doesn't call the on_change action
 * Select + tab: the value is rounded and clamped to the available options
 *
 * @param UILayout* layout  UI layout
 * @param UICore*   element Control
 * @param f32       value   New value
 *
 * @return bool false if the element has no value
 */
inline
bool ui_element_value_set(UILayout* const layout, UICore* const element, f32 value) NO_EXCEPT
{
    switch (element->type) {
        case UI_ELEMENT_TYPE_SLIDER: {
            ui_slider_set(layout, (UISlider *) element, value);
        } break;
        case UI_ELEMENT_TYPE_CHECKBOX: {
            ui_checkbox_set(layout, (UICheckbox *) element, value > 0.5f);
        } break;
        case UI_ELEMENT_TYPE_SELECT: {
            UISelect* const select = (UISelect *) element;
            const int32 index = oms_clamp((int32) (value + 0.5f), 0, oms_max(select->option_count - 1, 0));
            ui_select_set(layout, select, select->option_count ? index : -1);
        } break;
        case UI_ELEMENT_TYPE_VIEW_TAB: {
            UITab* const tab = (UITab *) element;
            if (tab->tab_count) {
                ui_tab_set_active(layout, tab, oms_clamp((int32) (value + 0.5f), 0, tab->tab_count - 1));
            }
        } break;

        // No value
        case UI_ELEMENT_TYPE_BUTTON:
        case UI_ELEMENT_TYPE_INPUT:
        case UI_ELEMENT_TYPE_LABEL:
        case UI_ELEMENT_TYPE_TEXTAREA:
        case UI_ELEMENT_TYPE_IMAGE:
        case UI_ELEMENT_TYPE_TEXT:
        case UI_ELEMENT_TYPE_LINK:
        case UI_ELEMENT_TYPE_TABLE:
        case UI_ELEMENT_TYPE_VIEW_WINDOW:
        case UI_ELEMENT_TYPE_VIEW_PANEL:
        case UI_ELEMENT_TYPE_CURSOR:
        case UI_ELEMENT_TYPE_CUSTOM:
        case UI_ELEMENT_TYPE_MANUAL:
        case UI_ELEMENT_TYPE_RADIO:
        case UI_ELEMENT_TYPE_OPTION_LIST:
        case UI_ELEMENT_TYPE_COLOR_PICKER:
        case UI_ELEMENT_TYPE_COLOR_PANEL:
        case UI_ELEMENT_TYPE_DATA:
        case UI_ELEMENT_TYPE_VIDEO:
            return false;

        case UI_ELEMENT_TYPE_SIZE: {
            UNREACHABLE();
        }
    }

    return true;
}

/**
 * Value elements follow the pointer while they are pressed (slider, color gradient)
 *
 * @param bool start true = the element was just pressed
 *
 * @return bool true if the value changed
 */
inline
bool ui_element_drag_value(void* app, UILayout* const layout, UICore* const element, f32 x, f32 y, bool start) NO_EXCEPT
{
    switch (element->type) {
        case UI_ELEMENT_TYPE_SLIDER: {
            UISlider* const slider = (UISlider *) element;
            if (ui_slider_set_from_position(layout, slider, x)) {
                ui_element_action(app, layout, element, slider->on_change);

                return true;
            }
        } break;
        case UI_ELEMENT_TYPE_INPUT:
        case UI_ELEMENT_TYPE_TEXTAREA: {
            // Text selection with the pointer (click = caret, drag = select, double click = word, triple click = all)
            if (layout->interaction.editing == ui_element_offset(layout, element)) {
                return ui_input_select_at(layout, (UIInput *) element, x, y, start, layout->interaction.click_count);
            }
        } break;
        case UI_ELEMENT_TYPE_COLOR_PANEL: {
            UIColorPanel* const panel = (UIColorPanel *) element;
            if (ui_color_panel_set_from_position(layout, panel, x, y, start)) {
                UIColorPicker* const picker = (UIColorPicker *) ui_element_get(layout, panel->picker);
                ui_element_action(app, layout, &picker->core, picker->on_change);

                return true;
            }
        } break;

        // Don't follow the pointer
        case UI_ELEMENT_TYPE_BUTTON:
        case UI_ELEMENT_TYPE_SELECT:
        case UI_ELEMENT_TYPE_LABEL:
        case UI_ELEMENT_TYPE_IMAGE:
        case UI_ELEMENT_TYPE_TEXT:
        case UI_ELEMENT_TYPE_LINK:
        case UI_ELEMENT_TYPE_TABLE:
        case UI_ELEMENT_TYPE_VIEW_WINDOW:
        case UI_ELEMENT_TYPE_VIEW_PANEL:
        case UI_ELEMENT_TYPE_VIEW_TAB:
        case UI_ELEMENT_TYPE_CURSOR:
        case UI_ELEMENT_TYPE_CUSTOM:
        case UI_ELEMENT_TYPE_MANUAL:
        case UI_ELEMENT_TYPE_CHECKBOX:
        case UI_ELEMENT_TYPE_RADIO:
        case UI_ELEMENT_TYPE_OPTION_LIST:
        case UI_ELEMENT_TYPE_COLOR_PICKER:
        case UI_ELEMENT_TYPE_DATA:
        case UI_ELEMENT_TYPE_VIDEO:
            break;

        case UI_ELEMENT_TYPE_SIZE: {
            UNREACHABLE();
        }
    }

    return false;
}

/**
 * Updates the "sub element" under the pointer of elements that render multiple items (option rows, tabs, ...)
 *
 * @param f32   x, y    Pointer position
 * @param bool  reset   true = the element is not hovered anymore
 *
 * @return bool true if it changed
 */
inline
bool ui_element_hover_item(UILayout* const layout, UICore* const element, f32 x, f32 y, bool reset) NO_EXCEPT
{
    switch (element->type) {
        case UI_ELEMENT_TYPE_OPTION_LIST: {
            UIOptionList* const list = (UIOptionList *) element;
            return ui_option_list_hover(layout, list, reset ? -1 : ui_option_list_row_at(layout, list, x, y));
        }
        case UI_ELEMENT_TYPE_VIEW_TAB: {
            UITab* const tab = (UITab *) element;
            return ui_tab_hover(layout, tab, reset ? -1 : ui_tab_at(tab, x, y));
        }
        case UI_ELEMENT_TYPE_TABLE: {
            UITable* const table = (UITable *) element;
            return ui_table_hover(layout, table, reset ? -1 : ui_table_row_at(table, x, y));
        }
        case UI_ELEMENT_TYPE_COLOR_PANEL: {
            UIColorPanel* const panel = (UIColorPanel *) element;
            return ui_color_panel_hover(layout, panel, reset ? -1 : ui_color_panel_cell_at(layout, panel, x, y));
        }

        // Only one item
        case UI_ELEMENT_TYPE_BUTTON:
        case UI_ELEMENT_TYPE_SELECT:
        case UI_ELEMENT_TYPE_INPUT:
        case UI_ELEMENT_TYPE_LABEL:
        case UI_ELEMENT_TYPE_TEXTAREA:
        case UI_ELEMENT_TYPE_IMAGE:
        case UI_ELEMENT_TYPE_TEXT:
        case UI_ELEMENT_TYPE_LINK:
        case UI_ELEMENT_TYPE_VIEW_WINDOW:
        case UI_ELEMENT_TYPE_VIEW_PANEL:
        case UI_ELEMENT_TYPE_CURSOR:
        case UI_ELEMENT_TYPE_CUSTOM:
        case UI_ELEMENT_TYPE_MANUAL:
        case UI_ELEMENT_TYPE_CHECKBOX:
        case UI_ELEMENT_TYPE_RADIO:
        case UI_ELEMENT_TYPE_SLIDER:
        case UI_ELEMENT_TYPE_COLOR_PICKER:
        case UI_ELEMENT_TYPE_DATA:
        case UI_ELEMENT_TYPE_VIDEO:
            return false;

        case UI_ELEMENT_TYPE_SIZE:
            break;
    }

    UNREACHABLE();
}

/**
 * Marks every change made during the scope as caused by user interaction (UI_LAYOUT_DIRTY_INTERACTION)
 *
 * Everything that marks the layout dirty while the input is processed
 * (e.g. hover, press, focus, typing, scrolling, the actions of clicked elements, ...) is interaction.
 * Changes outside of them (e.g. update functions) only set UI_LAYOUT_DIRTY -> the application can throttle them.
 */
struct UIInteractionDirtyScope {
    UILayout* layout;
    byte was_dirty;

    explicit UIInteractionDirtyScope(UILayout* const l) NO_EXCEPT
        : layout(l), was_dirty(l->dirty)
    {
        layout->dirty = UI_LAYOUT_DIRTY_NONE;
    }

    ~UIInteractionDirtyScope() NO_EXCEPT
    {
        if (layout->dirty & UI_LAYOUT_DIRTY) {
            layout->dirty |= UI_LAYOUT_DIRTY_INTERACTION;
        }

        layout->dirty |= was_dirty;
    }
};

/**
 * Updates the hover, press (active), focus, drag, resize, scroll and click state from the pointer input
 *
 *      - hover:      closest UI_ELEMENT_FLAG_HOVERABLE element under the pointer (unchanged while dragging)
 *      - press:      closest element with an action under the pointer gets UI_STATE_ACTIVE
 *                    closest UI_ELEMENT_FLAG_HITBOX element gets UI_STATE_FOCUS and is moved to the front (e.g. window)
 *                    pressing an UI_ELEMENT_FLAG_MOVABLE element starts dragging
 *                    pressing an UI_ELEMENT_FLAG_RESIZABLE element starts resizing (e.g. window resize grip)
 *                    pressing a scrollbar starts dragging its thumb (pressing the track jumps to the position)
 *      - drag:       the dragged element follows the pointer until the button is released
 *      - click:      button released over the pressed element (and it wasn't dragged) ->
 *      - value:      sliders/color gradients follow the pointer while pressed
 *      - wheel:      scrolls the closest scrollable element under the pointer
 *      - right:      the hit element is reported as context target (UI_INPUT_RESULT_CONTEXT)
 *      - text:       pressing an input/textarea starts editing it, pressing anything else stops it
 *      - popup:      the open popup is on top -> it gets the pointer input first, pressing outside of it closes it
 *
 * MUST be called after the input was polled and before ui_cache()
 *
 * @return byte UIInputResult flags
 */
byte ui_input_pointer(void* app, UILayout* const layout, const UIPointerInput* const input) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_UI_INPUT_POINTER);
    UIInteractionDirtyScope interaction_scope(layout);

    UIInteraction* const interaction = &layout->interaction;
    interaction->clicked = 0;
    interaction->context_target = 0;

    byte result = UI_INPUT_RESULT_NONE;
    const f32 x = input->x;
    const f32 y = input->y;

    // Edge detection
    // A press + release within one tick is only reported as released -> handle it as press AND release
    const bool was_down = interaction->pointer_down;
    const bool quick_click = input->released && !was_down;
    const bool pressed = (input->down && !was_down) || quick_click;
    const bool released = (!input->down && was_down) || quick_click;
    interaction->pointer_down = input->down;
    interaction->pointer = {input->x, input->y};

    // Ongoing drags
    // They only depend on the pointer movement since the drag started
    ////////////////////////////////////////////////////////
    if (interaction->scroll_dragged && ui_scroll_drag_update(layout, x, y)) {
        ui_element_scrolled(app, layout, ui_element_get(layout, interaction->scroll_dragged));
        result |= UI_INPUT_RESULT_CHANGED;
    }

    if (interaction->resized && ui_resize_update(layout, x, y)) {
        result |= UI_INPUT_RESULT_CHANGED;
    }

    if (interaction->dragged && ui_drag_update(layout, x, y)) {
        result |= UI_INPUT_RESULT_CHANGED;
    }

    // Values follow the pointer while pressed (e.g. slider)
    if (interaction->active && input->down
        && ui_element_drag_value(app, layout, ui_element_get(layout, interaction->active), x, y, false)
    ) {
        result |= UI_INPUT_RESULT_CHANGED;
    }

    // The hit test walks the whole layout -> reused while the pointer + layout are unchanged
    // Every layout change marks it dirty (before this call: was_dirty, during this call: drag/resize/scroll/values),
    // ui_cache() clears the flag and increments hit_epoch
    UICore* hit;
    UICore* action;
    if (interaction->hit_valid
        && !interaction_scope.was_dirty
        && !layout->dirty
        && interaction->hit_epoch == layout->hit_epoch
        && interaction->hit_pointer.x == x && interaction->hit_pointer.y == y
    ) {
        hit = interaction->hit_element ? ui_element_get(layout, interaction->hit_element) : NULL;
        action = interaction->hit_action ? ui_element_get(layout, interaction->hit_action) : NULL;
    } else {
        action = ui_element_at_position(layout, x, y, &hit);

        interaction->hit_valid = true;
        interaction->hit_epoch = layout->hit_epoch;
        interaction->hit_pointer = {x, y};
        interaction->hit_element = hit ? ui_element_offset(layout, hit) : 0;
        interaction->hit_action = action ? ui_element_offset(layout, action) : 0;
    }

    // Popup
    // It is on top of everything -> the hit test already prefers it
    // Pressing outside of it closes it (pressing the owner toggles it through the click)
    ////////////////////////////////////////////////////////
    if (interaction->popup) {
        UIPanel* const popup = (UIPanel *) ui_element_get(layout, layout->interaction.popup);
        const UICore* const owner = popup->popup_owner ? ui_element_get(layout, popup->popup_owner) : NULL;

        if (!ui_element_is_visible(layout, &popup->core)
            || (owner && !ui_element_is_visible(layout, owner))
        ) {
            ui_popup_close(layout);
            result |= UI_INPUT_RESULT_CHANGED;
        } else if ((pressed || input->secondary_pressed)
            && !(hit && ui_element_is_self_or_child_of(layout, hit, &popup->core))
            && !(hit && owner && ui_element_is_self_or_child_of(layout, hit, owner))
        ) {
            ui_popup_close(layout);
            result |= UI_INPUT_RESULT_CHANGED;
        }
    }

    // Hover
    ////////////////////////////////////////////////////////
    if (!(interaction->dragged | interaction->resized | interaction->scroll_dragged)) {
        UICore* const hovered = ui_element_closest_with_flag(layout, hit, UI_ELEMENT_FLAG_HOVERABLE);
        const int32 hovered_offset = hovered ? ui_element_offset(layout, hovered) : 0;

        if (hovered_offset != interaction->hovered) {
            if (interaction->hovered) {
                ui_element_hover_item(layout, ui_element_get(layout, interaction->hovered), x, y, true);
                ui_element_state_set(layout, interaction->hovered, UI_STATE_HOVER, false);
            }

            if (hovered_offset) {
                ui_element_state_set(layout, hovered_offset, UI_STATE_HOVER, true);
            }

            interaction->hovered = hovered_offset;
            result |= UI_INPUT_RESULT_CHANGED;
        }

        // e.g. option row, tab header, table row under the pointer
        if (hovered && ui_element_hover_item(layout, hovered, x, y, false)) {
            result |= UI_INPUT_RESULT_CHANGED;
        }
    }

    // Mouse wheel
    // Scrolls the closest element under the pointer that can still scroll in that direction
    ////////////////////////////////////////////////////////
    if ((input->wheel_x != 0.0f) | (input->wheel_y != 0.0f)) {
        for (UICore* element = hit;
            element && element != layout->ui_root;
            element = ui_element_parent(layout, element)
        ) {
            UIScrollInfo info;

            if (input->wheel_y != 0.0f
                && ui_element_scroll_info(layout, element, UI_SCROLL_AXIS_Y, &info)
                && ui_element_scroll_set(layout, element, UI_SCROLL_AXIS_Y, info.scroll - input->wheel_y * UI_SCROLL_WHEEL_STEP)
            ) {
                ui_element_scrolled(app, layout, element);
                result |= UI_INPUT_RESULT_CHANGED;
                break;
            }

            if (input->wheel_x != 0.0f
                && ui_element_scroll_info(layout, element, UI_SCROLL_AXIS_X, &info)
                && ui_element_scroll_set(layout, element, UI_SCROLL_AXIS_X, info.scroll + input->wheel_x * UI_SCROLL_WHEEL_STEP)
            ) {
                ui_element_scrolled(app, layout, element);
                result |= UI_INPUT_RESULT_CHANGED;
                break;
            }
        }
    }

    // Secondary button (e.g. context menu)
    ////////////////////////////////////////////////////////
    if (input->secondary_pressed && hit) {
        interaction->context_target = ui_element_offset(layout, hit);
        result |= UI_INPUT_RESULT_CONTEXT;
    }

    // Press
    ////////////////////////////////////////////////////////
    if (pressed) {
        // The pointer takes over -> no navigation focus anymore (text elements use editing below)
        if (interaction->nav_focus) {
            interaction->nav_focus = 0;
            result |= UI_INPUT_RESULT_CHANGED;
        }

        // Double/triple click = pressed again on the same element shortly after at (almost) the same position
        const int32 action_offset = action ? ui_element_offset(layout, action) : 0;
        const bool repeated = input->time
            && action_offset
            && action_offset == interaction->last_click_element
            && input->time - interaction->last_click_time < UI_MULTI_CLICK_TIME
            && x - interaction->last_click_pointer.x < 4.0f && interaction->last_click_pointer.x - x < 4.0f
            && y - interaction->last_click_pointer.y < 4.0f && interaction->last_click_pointer.y - y < 4.0f;

        interaction->click_count = repeated ? (byte) oms_min(interaction->click_count + 1, 3) : 1;
        interaction->last_click_element = action_offset;
        interaction->last_click_time = input->time;
        interaction->last_click_pointer = {x, y};

        // Focus (e.g. the window), clicking outside of the UI removes the focus
        UICore* const focused = ui_element_closest_with_flag(layout, hit, UI_ELEMENT_FLAG_HITBOX);
        const int32 focused_offset = focused ? ui_element_offset(layout, focused) : 0;

        if (focused_offset != interaction->focused) {
            if (interaction->focused) {
                ui_element_state_set(layout, interaction->focused, UI_STATE_FOCUS, false);
            }

            if (focused_offset) {
                ui_element_state_set(layout, focused_offset, UI_STATE_FOCUS, true);
            }

            interaction->focused = focused_offset;

            result |= UI_INPUT_RESULT_CHANGED;
        }

        // The focused element is drawn on top of its siblings (e.g. overlapping windows)
        // The open popup always stays on top
        if (focused && ui_element_move_to_front(layout, focused)) {
            if (interaction->popup) {
                ui_element_move_to_front(layout, ui_element_get(layout, interaction->popup));
            }

            result |= UI_INPUT_RESULT_CHANGED;
        }

        UIScrollAxis scroll_axis;
        UIScrollInfo scroll_info;
        UICore* const scroll_owner = ui_scrollbar_owner_at(layout, hit, x, y, &scroll_axis, &scroll_info);

        if (scroll_owner) {
            // Pressing the track (not the thumb) jumps to the position, then the thumb is dragged
            const v4_f32 thumb = ui_scrollbar_thumb(&scroll_info, scroll_axis);
            if (!((x >= thumb.x) & (x < thumb.x + thumb.width) & (y <= thumb.y) & (y > thumb.y - thumb.height))) {
                if (ui_element_scroll_set(layout, scroll_owner, scroll_axis, ui_scrollbar_scroll_at(&scroll_info, scroll_axis, x, y))) {
                    ui_element_scrolled(app, layout, scroll_owner);
                }

                ui_element_scroll_info(layout, scroll_owner, scroll_axis, &scroll_info);
            }

            interaction->scroll_dragged = ui_element_offset(layout, scroll_owner);
            interaction->scroll_drag_axis = scroll_axis;
            interaction->scroll_drag_start = scroll_info.scroll;
            interaction->drag_start_pointer = {x, y};

            result |= UI_INPUT_RESULT_CHANGED;
        } else {
            // Keyboard input goes to the pressed text element (pressing anything else stops editing)
            // Exception: pressing something in the popup of the edited element (e.g. option list below a search field)
            const bool keep_editing = interaction->editing
                && interaction->popup
                && hit
                && !(action && ui_element_is_text_input(action))
                && ui_element_is_self_or_child_of(layout, hit, ui_element_get(layout, interaction->popup))
                && ui_element_is_self_or_child_of(layout, ui_element_get(layout, interaction->editing), ui_element_get(layout, interaction->popup));

            if (!keep_editing
                && ui_input_set_editing(layout, action && ui_element_is_text_input(action) ? ui_element_offset(layout, action) : 0)
            ) {
                result |= UI_INPUT_RESULT_CHANGED;
            }

            if (action) {
                interaction->active = ui_element_offset(layout, action);
                ui_element_state_set(layout, interaction->active, UI_STATE_ACTIVE, true);

                ui_element_drag_value(app, layout, action, x, y, true);

                if (action->flags & UI_ELEMENT_FLAG_RESIZABLE) {
                    UICore* const target = ui_element_drag_target(layout, action);

                    interaction->resized = ui_element_offset(layout, target);
                    interaction->drag_start_pointer = {x, y};
                    interaction->drag_start_pos = target->dimension.pos_raw;
                    interaction->drag_start_dim = target->dimension.dim_raw;
                } else if (action->flags & UI_ELEMENT_FLAG_MOVABLE) {
                    UICore* const target = ui_element_drag_target(layout, action);

                    interaction->dragged = ui_element_offset(layout, target);
                    interaction->drag_start_pointer = {x, y};
                    interaction->drag_start_pos = target->dimension.pos_raw;
                }

                result |= UI_INPUT_RESULT_CHANGED;
            }
        }
    }

    // Release
    ////////////////////////////////////////////////////////
    if (released) {
        if (interaction->active) {
            UICore* const active = ui_element_get(layout, interaction->active);

            // Click = released over the element it was pressed on
            // Elements that were dragged/resized don't get a click (e.g. window title)
            if (!interaction->dragged
                && !interaction->resized
                && hit
                && ui_element_is_self_or_child_of(layout, hit, active)
                && !(active->state & UI_STATE_DISABLED)
            ) {
                interaction->clicked = interaction->active;
                ui_element_click(app, layout, active, x, y);

                // e.g. context menu: clicking an entry closes the menu
                const UIPanel* const popup = layout->interaction.popup
                    ? (UIPanel *) ui_element_get(layout, layout->interaction.popup)
                    : NULL;

                if (popup
                    && (popup->panel_flags & UI_PANEL_FLAG_CLOSE_ON_CLICK)
                    && active != &popup->core
                    && ui_element_is_self_or_child_of(layout, active, &popup->core)
                ) {
                    ui_popup_close(layout);
                }

                result |= UI_INPUT_RESULT_CLICKED;
            }

            ui_element_state_set(layout, interaction->active, UI_STATE_ACTIVE, false);
            interaction->active = 0;

            result |= UI_INPUT_RESULT_CHANGED;
        }

        if (interaction->scroll_dragged) {
            interaction->scroll_dragged = 0;
            result |= UI_INPUT_RESULT_CHANGED;
        }

        interaction->dragged = 0;
        interaction->resized = 0;
    }

    interaction->pointer_captured = hit != NULL
        || interaction->active != 0
        || interaction->dragged != 0
        || interaction->resized != 0
        || interaction->scroll_dragged != 0;

    if (interaction->pointer_captured) {
        result |= UI_INPUT_RESULT_CAPTURED;
    }

    if (result & UI_INPUT_RESULT_CHANGED) {
        layout->dirty |= UI_LAYOUT_DIRTY;
    }

    return result;
}

////////////////////////////////////////////////////////////////
// Input focus (navigation)
////////////////////////////////////////////////////////////////
//
// Text elements receive the keyboard input through interaction.editing.
// Other elements can only get the focus through navigation (interaction.nav_focus),
// regardless of the device (e.g. tab on the keyboard, d-pad on a controller),
// clicking them with the pointer doesn't focus them (otherwise every button click would block the game hotkeys).
// The application should enable its typing context while interaction.editing is set
// and its ui navigation context while ui_input_wants_navigation() is true.

// Does a ui element have the input focus? (text element being edited or element focused by navigation)
CONSTEXPR FORCE_INLINE
bool ui_input_has_focus(const UILayout* const layout) NO_EXCEPT
{
    return (layout->interaction.editing | layout->interaction.nav_focus) != 0;
}

// Can the element be reached with tab?
FORCE_INLINE
bool ui_element_is_focusable(const UICore* const element) NO_EXCEPT
{
    // Pointer transparent elements are display only (e.g. debug overlay tables)
    if ((element->state & UI_STATE_DISABLED)
        || (element->flags & UI_ELEMENT_FLAG_IGNORE_HIT)
    ) {
        return false;
    }

    switch (element->type) {
        case UI_ELEMENT_TYPE_BUTTON:
            return ((const UIButton *) element)->on_click != 0;
        case UI_ELEMENT_TYPE_CHECKBOX:
        case UI_ELEMENT_TYPE_RADIO:
        case UI_ELEMENT_TYPE_INPUT:
        case UI_ELEMENT_TYPE_TEXTAREA:
        case UI_ELEMENT_TYPE_SELECT:
        case UI_ELEMENT_TYPE_SLIDER:
        case UI_ELEMENT_TYPE_COLOR_PICKER:
        case UI_ELEMENT_TYPE_VIEW_TAB:
        case UI_ELEMENT_TYPE_TABLE:
            return true;

        // No focus
        case UI_ELEMENT_TYPE_LABEL:
        case UI_ELEMENT_TYPE_IMAGE:
        case UI_ELEMENT_TYPE_TEXT:
        case UI_ELEMENT_TYPE_LINK:
        case UI_ELEMENT_TYPE_VIEW_WINDOW:
        case UI_ELEMENT_TYPE_VIEW_PANEL:
        case UI_ELEMENT_TYPE_CURSOR:
        case UI_ELEMENT_TYPE_CUSTOM:
        case UI_ELEMENT_TYPE_MANUAL:
        case UI_ELEMENT_TYPE_OPTION_LIST:
        case UI_ELEMENT_TYPE_COLOR_PANEL:
        case UI_ELEMENT_TYPE_DATA:
        case UI_ELEMENT_TYPE_VIDEO:
            return false;

        case UI_ELEMENT_TYPE_SIZE:
            break;
    }

    UNREACHABLE();
}

/**
 * Scrolls all scroll panels the element is in so that the element is visible
 * Uses the dimensions of the last ui_cache()
 */
inline
void ui_element_scroll_into_view(UILayout* const layout, const UICore* const element) NO_EXCEPT
{
    const UIAttributeDimension* const dim = &element->dimension;

    for (UICore* parent = ui_element_parent(layout, element);
        parent && parent != layout->ui_root;
        parent = ui_element_parent(layout, parent)
    ) {
        UIPanel* const panel = (UIPanel *) parent;

        if (parent->type != UI_ELEMENT_TYPE_VIEW_PANEL
            || !(panel->panel_flags & UI_PANEL_FLAG_SCROLL)
        ) {
            continue;
        }

        const v4_f32 viewport = ui_panel_viewport(panel);

        // Content moves up when scroll.y increases, left when scroll.x increases
        if (dim->pos.y > viewport.y) {
            ui_panel_scroll_set(
                layout,
                panel,
                UI_SCROLL_AXIS_Y,
                panel->scroll.y - (dim->pos.y - viewport.y)
            );
        } else if (dim->pos.y - dim->dim.y < viewport.y - viewport.height) {
            ui_panel_scroll_set(
                layout,
                panel,
                UI_SCROLL_AXIS_Y,
                panel->scroll.y + ((viewport.y - viewport.height) - (dim->pos.y - dim->dim.y))
            );
        }

        if (dim->pos.x < viewport.x) {
            ui_panel_scroll_set(
                layout,
                panel,
                UI_SCROLL_AXIS_X,
                panel->scroll.x - (viewport.x - dim->pos.x)
            );
        } else if (dim->pos.x + dim->dim.x > viewport.x + viewport.width) {
            ui_panel_scroll_set(
                layout,
                panel,
                UI_SCROLL_AXIS_X,
                panel->scroll.x + (dim->pos.x + dim->dim.x - (viewport.x + viewport.width))
            );
        }
    }
}

/**
 * Enables/disables an element
 *
 * A disabled element is dimmed (incl. its children) and ignores the pointer + the keyboard, its value can still be
 * changed by the program. The children keep their own state, e.g. the inputs of a disabled panel are not disabled.
 *
 * @param UILayout* layout      UI layout
 * @param int32     offset      Element offset (0 = no element, nothing happens)
 * @param bool      disabled    Disabled
 *
 * @return bool true if the state changed
 */
inline
bool ui_element_disabled_set(UILayout* const layout, int32 offset, bool disabled) NO_EXCEPT
{
    if (!offset || !ui_element_state_set(layout, offset, UI_STATE_DISABLED, disabled)) {
        return false;
    }

    const UICore* const element = ui_element_get(layout, offset);
    layout->dirty |= UI_LAYOUT_DIRTY;

    // Everything inside of the element is dimmed as well
    for (int32 child = element->next_offset; child && child != element->skip_offset;) {
        UICore* const child_element = ui_element_get(layout, child);
        child_element->change_type |= UI_ELEMENT_CHANGE_CONTENT;
        child = child_element->next_offset;
    }

    if (!disabled) {
        return true;
    }

    // The user may be interacting with the element
    UIInteraction* const interaction = &layout->interaction;
    if (interaction->editing == offset) {
        ui_input_set_editing(layout, 0);
    }

    if (interaction->nav_focus == offset) {
        interaction->nav_focus = 0;
    }

    if (interaction->active == offset) {
        ui_element_state_set(layout, offset, UI_STATE_ACTIVE, false);
        interaction->active = 0;
    }

    if (interaction->popup
        && ((const UIPanel *) ui_element_get(layout, interaction->popup))->popup_owner == offset
    ) {
        ui_popup_close(layout);
    }

    return true;
}

/**
 * Gives the element the focus
 * Text elements start editing with the whole text selected (typing replaces it)
 */
inline
void ui_focus_set(UILayout* const layout, int32 offset) NO_EXCEPT
{
    UIInteraction* const interaction = &layout->interaction;
    if (!offset) {
        return;
    }

    UICore* const element = ui_element_get(layout, offset);

    if (ui_element_is_text_input(element)) {
        interaction->nav_focus = 0;
        ui_input_set_editing(layout, offset);

        UIInput* const input = (UIInput *) element;
        ui_input_select_all(layout, input);
        ui_input_scroll_to_caret(layout, input);
    } else {
        ui_input_set_editing(layout, 0);
        interaction->nav_focus = offset;
    }

    element->change_type |= UI_ELEMENT_CHANGE_CONTENT;
    ui_element_scroll_into_view(layout, element);
    layout->dirty |= UI_LAYOUT_DIRTY;
}

/**
 * Moves the focus to the next/previous focusable element (e.g. tab / shift + tab, controller d-pad)
 * The focus cycles within the window/popup of the current focus
 *
 * @param int32 direction 1 = next, -1 = previous
 */
inline
void ui_focus_move(UILayout* const layout, int32 direction) NO_EXCEPT
{
    UIInteraction* const interaction = &layout->interaction;
    const int32 current = interaction->editing ? interaction->editing : interaction->nav_focus;

    // Container = window/popup of the current focus (closest UI_ELEMENT_FLAG_HITBOX element)
    UICore* container = NULL;
    if (current) {
        container = ui_element_closest_with_flag(
            layout,
            ui_element_parent(layout,
                ui_element_get(layout, current)
            ),
            UI_ELEMENT_FLAG_HITBOX
        );
    } else if (interaction->popup) {
        container = ui_element_get(layout, interaction->popup);
    } else if (interaction->focused) {
        container = ui_element_get(layout, interaction->focused);
    }

    if (!container) {
        container = layout->ui_root;
    }

    const int32 end = container == layout->ui_root ? 0 : container->skip_offset;

    int32 first = 0;
    int32 last = 0;
    int32 previous = 0;
    int32 next = 0;
    bool found = false;

    int32 offset = container->next_offset;
    while (offset != end) {
        const UICore* const element = ui_element_get(layout, offset);

        if (element->state & UI_STATE_HIDDEN) {
            offset = element->skip_offset;
            continue;
        }

        if (ui_element_is_focusable(element)) {
            first = first ? first : offset;
            last = offset;

            if (offset == current) {
                found = true;
            } else if (!found) {
                previous = offset;
            } else if (!next) {
                next = offset;
            }
        }

        offset = element->next_offset;
    }

    int32 target;
    if (!found) {
        target = direction > 0 ? first : last;
    } else if (direction > 0) {
        target = next ? next : first;
    } else {
        target = previous ? previous : last;
    }

    ui_focus_set(layout, target);
}

/**
 * Enter/space on the focused element = the same as a mouse click on its center
 * (interaction.clicked is set like for a pointer click, e.g. actions that only react to clicks)
 */
inline
void ui_element_click_keyboard(void* app, UILayout* const layout, UICore* const element) NO_EXCEPT
{
    UIInteraction* const interaction = &layout->interaction;
    interaction->clicked = ui_element_offset(layout, element);

    // pos = top left corner (y-up)
    ui_element_click(
        app, layout, element,
        element->dimension.pos.x + element->dimension.dim.x * 0.5f,
        element->dimension.pos.y - element->dimension.dim.y * 0.5f
    );

    // e.g. context menu: clicking an entry closes the menu
    const UIPanel* const popup = layout->interaction.popup
        ? (UIPanel *) ui_element_get(layout, layout->interaction.popup)
        : NULL;

    if (popup
        && (popup->panel_flags & UI_PANEL_FLAG_CLOSE_ON_CLICK)
        && element != &popup->core
        && ui_element_is_self_or_child_of(layout, element, &popup->core)
    ) {
        ui_popup_close(layout);
    }
}

/**
 * Action (keyboard, controller, ...) for the focused (non text) element
 *      button:       confirm = click
 *      checkbox:     confirm = toggle
 *      radio:        confirm = check, directions = previous/next radio of the group
 *      slider:       directions = -/+ step, first/last = min/max
 *      select:       confirm = open/pick, up/down = previous/next option (or row while open)
 *      color picker: confirm = open/close
 *      tab:          directions = previous/next tab
 *      table:        up/down/first/last = select row, confirm = click on the selected row (the first row if none is selected)
 *
 * Confirm = mouse click
 *
 * @return bool true if something changed
 */
inline
bool ui_element_key(void* app, UILayout* const layout, UICore* const element, UINavigation action) NO_EXCEPT
{
    const bool activate = action == UI_NAVIGATION_CONFIRM;
    const bool vertical = action == UI_NAVIGATION_UP || action == UI_NAVIGATION_DOWN;
    const int32 delta = (action == UI_NAVIGATION_LEFT || action == UI_NAVIGATION_UP)
        ? -1
        : ((action == UI_NAVIGATION_RIGHT || action == UI_NAVIGATION_DOWN) ? 1 : 0);

    switch (element->type) {
        case UI_ELEMENT_TYPE_BUTTON:
        case UI_ELEMENT_TYPE_CHECKBOX:
        case UI_ELEMENT_TYPE_COLOR_PICKER: {
            if (!activate) {
                return false;
            }

            ui_element_click_keyboard(app, layout, element);

            return true;
        }
        case UI_ELEMENT_TYPE_RADIO: {
            UIRadio* const radio = (UIRadio *) element;

            if (activate) {
                if (ui_checkbox_set(layout, radio, true)) {
                    ui_element_action(app, layout, element, radio->on_change);
                }

                return true;
            }

            if (!delta) {
                return false;
            }

            // Previous/next radio of the same group
            UIRadio* previous = NULL;
            UIRadio* next = NULL;
            bool found = false;

            UICore* sibling;
            ui_element_children_iterate_start(layout, ui_element_parent(layout, element), sibling) {
                if (sibling->type != UI_ELEMENT_TYPE_RADIO || ((UIRadio *) sibling)->group != radio->group) {
                    continue;
                }

                if (sibling == element) {
                    found = true;
                } else if (!found) {
                    previous = (UIRadio *) sibling;
                } else if (!next) {
                    next = (UIRadio *) sibling;
                }
            } ui_element_children_iterate_end;

            UIRadio* const target = delta < 0 ? previous : next;
            if (!target) {
                return false;
            }

            if (ui_checkbox_set(layout, target, true)) {
                ui_element_action(app, layout, &target->core, target->on_change);
            }

            ui_focus_set(layout, ui_element_offset(layout, target));

            return true;
        }
        case UI_ELEMENT_TYPE_SLIDER: {
            UISlider* const slider = (UISlider *) element;
            const f32 step = oms_max(slider->step, 0.05f);

            f32 value = slider->value;
            if (delta) {
                value += step * (f32) delta;
            } else if (action == UI_NAVIGATION_FIRST) {
                value = 0.0f;
            } else if (action == UI_NAVIGATION_LAST) {
                value = 1.0f;
            } else {
                return false;
            }

            if (ui_slider_set(layout, slider, value)) {
                ui_element_action(app, layout, element, slider->on_change);
            }

            return true;
        }
        case UI_ELEMENT_TYPE_SELECT: {
            UISelect* const select = (UISelect *) element;

            if (ui_select_is_open(layout, select)) {
                UIOptionList* const list = (UIOptionList *) ui_element_get(layout, select->list);

                if (vertical) {
                    return ui_option_list_move_hover(layout, list, delta);
                }

                if (!activate) {
                    return false;
                }

                const int32 option = ui_select_filtered_option(layout, select, list->hovered);
                if (option >= 0 && (select->select_flags & UI_SELECT_FLAG_MULTI)) {
                    if (ui_select_set(layout, select, option, !ui_select_is_checked(layout, select, option))) {
                        ui_element_action(app, layout, element, select->on_change);
                    }
                } else {
                    if (option >= 0 && ui_select_set(layout, select, option)) {
                        ui_element_action(app, layout, element, select->on_change);
                    }

                    ui_select_open(layout, select, false);
                }

                return true;
            } else if (activate) {
                ui_select_open(layout, select, true);

                return true;
            } else if (vertical
                && !(select->select_flags & UI_SELECT_FLAG_MULTI)
            ) {
                // Closed single select: up/down changes the selection directly
                const int32 index = oms_clamp(select->selected + delta, 0, oms_max(select->option_count - 1, 0));
                if (ui_select_set(layout, select, index)) {
                    ui_element_action(app, layout, element, select->on_change);
                }

                return true;
            }

            return false;
        }
        case UI_ELEMENT_TYPE_VIEW_TAB: {
            UITab* const tab = (UITab *) element;
            if (!delta) {
                return false;
            }

            if (ui_tab_set_active(layout, tab, oms_clamp(tab->active + delta, 0, tab->tab_count - 1))) {
                ui_element_action(app, layout, element, tab->on_change);
            }

            return true;
        }
        case UI_ELEMENT_TYPE_TABLE: {
            UITable* const table = (UITable *) element;
            if (!table->row_count) {
                return false;
            }

            // Click on the selected row (also if it is already selected, like a mouse click on it)
            if (activate) {
                const int32 row = table->selected < 0 ? 0 : table->selected;
                ui_table_select(layout, table, row);
                ui_table_scroll_to_row(layout, table, row);
                ui_element_scrolled(app, layout, element);

                layout->interaction.clicked = ui_element_offset(layout, element);
                ui_element_action(app, layout, element, table->on_change);

                return true;
            }

            int32 row;
            if (vertical) {
                row = table->selected < 0
                    ? 0
                    : oms_clamp(table->selected + delta, 0, table->row_count - 1);
            } else if (action == UI_NAVIGATION_FIRST) {
                row = 0;
            } else if (action == UI_NAVIGATION_LAST) {
                row = table->row_count - 1;
            } else {
                return false;
            }

            // Scrolled first: on_change can read the selected row (it is cached)
            ui_table_scroll_to_row(layout, table, row);
            ui_element_scrolled(app, layout, element);

            if (ui_table_select(layout, table, row)) {
                ui_element_action(app, layout, element, table->on_change);
            }

            return true;
        }

        // No keyboard control
        case UI_ELEMENT_TYPE_INPUT:
        case UI_ELEMENT_TYPE_LABEL:
        case UI_ELEMENT_TYPE_TEXTAREA:
        case UI_ELEMENT_TYPE_IMAGE:
        case UI_ELEMENT_TYPE_TEXT:
        case UI_ELEMENT_TYPE_LINK:
        case UI_ELEMENT_TYPE_VIEW_WINDOW:
        case UI_ELEMENT_TYPE_VIEW_PANEL:
        case UI_ELEMENT_TYPE_CURSOR:
        case UI_ELEMENT_TYPE_CUSTOM:
        case UI_ELEMENT_TYPE_MANUAL:
        case UI_ELEMENT_TYPE_OPTION_LIST:
        case UI_ELEMENT_TYPE_COLOR_PANEL:
        case UI_ELEMENT_TYPE_DATA:
        case UI_ELEMENT_TYPE_VIDEO:
            return false;

        case UI_ELEMENT_TYPE_SIZE:
            break;
    }

    UNREACHABLE();
}

/**
 * Notifies the owner of an input that its text changed (e.g. search field of a select, rgba field of a color picker)
 */
inline
void ui_input_owner_changed(void* app, UILayout* const layout, UIInput* const input) NO_EXCEPT
{
    UICore* const owner = ui_element_get(layout, input->owner);

    switch (owner->type) {
        case UI_ELEMENT_TYPE_SELECT: {
            // The filtered list changed -> start at the top
            UISelect* const select = (UISelect *) owner;
            UIOptionList* const list = (UIOptionList *) ui_element_get(layout, select->list);
            list->scroll = 0.0f;
            list->hovered = -1;
            list->core.change_type |= UI_ELEMENT_CHANGE_CONTENT;
            layout->dirty |= UI_LAYOUT_DIRTY;
        } break;
        case UI_ELEMENT_TYPE_COLOR_PICKER: {
            UIColorPicker* const picker = (UIColorPicker *) owner;
            if (ui_color_picker_inputs_changed(layout, picker)) {
                ui_element_action(app, layout, owner, picker->on_change);
            }
        } break;

        // Don't depend on the text of an input
        case UI_ELEMENT_TYPE_BUTTON:
        case UI_ELEMENT_TYPE_INPUT:
        case UI_ELEMENT_TYPE_LABEL:
        case UI_ELEMENT_TYPE_TEXTAREA:
        case UI_ELEMENT_TYPE_IMAGE:
        case UI_ELEMENT_TYPE_TEXT:
        case UI_ELEMENT_TYPE_LINK:
        case UI_ELEMENT_TYPE_TABLE:
        case UI_ELEMENT_TYPE_VIEW_WINDOW:
        case UI_ELEMENT_TYPE_VIEW_PANEL:
        case UI_ELEMENT_TYPE_VIEW_TAB:
        case UI_ELEMENT_TYPE_CURSOR:
        case UI_ELEMENT_TYPE_CUSTOM:
        case UI_ELEMENT_TYPE_MANUAL:
        case UI_ELEMENT_TYPE_CHECKBOX:
        case UI_ELEMENT_TYPE_RADIO:
        case UI_ELEMENT_TYPE_SLIDER:
        case UI_ELEMENT_TYPE_OPTION_LIST:
        case UI_ELEMENT_TYPE_COLOR_PANEL:
        case UI_ELEMENT_TYPE_DATA:
        case UI_ELEMENT_TYPE_VIDEO:
            break;

        case UI_ELEMENT_TYPE_SIZE: {
            UNREACHABLE();
        }
    }
}

/**
 * Keyboard code -> ui action
 * (tab = next, shift + tab = previous, enter/space = confirm, escape = cancel, arrows, home/end = first/last)
 */
CONSTEXPR static inline
UINavigation ui_navigation_from_code(uint32 code) NO_EXCEPT
{
    switch (code & ~((uint32) INPUT_TEXT_MOD_MASK)) {
        case INPUT_TEXT_TAB: return (code & INPUT_TEXT_MOD_SHIFT) ? UI_NAVIGATION_PREV : UI_NAVIGATION_NEXT;
        case INPUT_TEXT_ENTER:
        case ' ': return UI_NAVIGATION_CONFIRM;
        case INPUT_TEXT_ESCAPE: return UI_NAVIGATION_CANCEL;
        case INPUT_TEXT_UP: return UI_NAVIGATION_UP;
        case INPUT_TEXT_DOWN: return UI_NAVIGATION_DOWN;
        case INPUT_TEXT_LEFT: return UI_NAVIGATION_LEFT;
        case INPUT_TEXT_RIGHT: return UI_NAVIGATION_RIGHT;
        case INPUT_TEXT_HOME: return UI_NAVIGATION_FIRST;
        case INPUT_TEXT_END: return UI_NAVIGATION_LAST;
        default: return UI_NAVIGATION_NONE;
    }
}

/**
 * Applies an action to the element with the focus (not a text element that is edited)
 *
 *      cancel: closes the open popup or removes the focus
 *      the other actions are handled by the element in ui_element_key()
 *
 * @return byte UIInputResult flags
 */
static inline
byte ui_input_focus_action(void* app, UILayout* const layout, UINavigation action) NO_EXCEPT
{
    UIInteraction* const interaction = &layout->interaction;
    if (!interaction->nav_focus) {
        return UI_INPUT_RESULT_NONE;
    }

    byte result = UI_INPUT_RESULT_CAPTURED;

    UICore* const element = ui_element_get(layout, interaction->nav_focus);
    if (!ui_element_is_visible(layout, element)) {
        interaction->nav_focus = 0;
        result |= UI_INPUT_RESULT_CHANGED;

        return result;
    }

    if (action == UI_NAVIGATION_CANCEL) {
        if (interaction->popup) {
            ui_popup_close(layout);
        } else {
            interaction->nav_focus = 0;
        }

        layout->dirty |= UI_LAYOUT_DIRTY;
        result |= UI_INPUT_RESULT_CHANGED;

        return result;
    }

    if (ui_element_key(app, layout, element, action)) {
        result |= UI_INPUT_RESULT_CHANGED;
    }

    return result;
}

/**
 * Applies an action to the text element that is edited
 *
 *      cancel:     stops editing (and closes the popup the element is in, e.g. search field of a select)
 *      confirm:    submits the input, search field of a select = picks the hovered row or the first match
 *      up/down:    search field of a select = row in the option list
 *      directions, first/last: caret movement (shift = selection, ctrl = word wise/whole text)
 *
 * @return byte UIInputResult flags
 */
static inline
byte ui_input_editing_action(void* app, UILayout* const layout, UINavigation action, bool shift, bool ctrl) NO_EXCEPT
{
    UIInteraction* const interaction = &layout->interaction;
    byte result = UI_INPUT_RESULT_CAPTURED;

    UIInput* const input = (UIInput *) ui_element_get(layout, interaction->editing);
    if (!ui_element_is_visible(layout, &input->core)) {
        ui_input_set_editing(layout, 0);
        result |= UI_INPUT_RESULT_CHANGED;

        return result;
    }

    if (action == UI_NAVIGATION_CANCEL) {
        UIPanel* const popup = layout->interaction.popup
            ? (UIPanel *) ui_element_get(layout, layout->interaction.popup)
            : NULL;

        if (popup && ui_element_is_self_or_child_of(layout, &input->core, &popup->core)) {
            ui_popup_close(layout);
        }

        ui_input_set_editing(layout, 0);
        result |= UI_INPUT_RESULT_CHANGED;

        return result;
    }

    UICore* const owner = input->owner ? ui_element_get(layout, input->owner) : NULL;

    // Search field of a select: navigate/pick in the option list
    if (owner && owner->type == UI_ELEMENT_TYPE_SELECT) {
        UISelect* const select = (UISelect *) owner;
        UIOptionList* const list = (UIOptionList *) ui_element_get(layout, select->list);

        if (action == UI_NAVIGATION_UP || action == UI_NAVIGATION_DOWN) {
            if (ui_option_list_move_hover(layout, list, action == UI_NAVIGATION_UP ? -1 : 1)) {
                result |= UI_INPUT_RESULT_CHANGED;
            }

            return result;
        }

        if (action == UI_NAVIGATION_CONFIRM) {
            const int32 option = ui_select_filtered_option(layout, select, list->hovered >= 0 ? list->hovered : 0);

            if (option >= 0) {
                if (!(select->select_flags & UI_SELECT_FLAG_MULTI)) {
                    if (ui_select_set(layout, select, option)) {
                        ui_element_action(app, layout, owner, select->on_change);
                    }

                    ui_select_open(layout, select, false);
                } else if (ui_select_set(layout, select, option, !ui_select_is_checked(layout, select, option))) {
                    ui_element_action(app, layout, owner, select->on_change);
                }
            }

            result |= UI_INPUT_RESULT_CHANGED;

            return result;
        }
    }

    // Confirm in a textarea is a new line (only the keyboard creates it, as text)
    if (action == UI_NAVIGATION_CONFIRM) {
        if (input->core.type != UI_ELEMENT_TYPE_TEXTAREA && input->on_submit && layout->on_actions) {
            layout->on_actions[input->on_submit - 1](app, layout, &input->core);
            result |= UI_INPUT_RESULT_CHANGED;
        }

        return result;
    }

    if (ui_input_caret_move(layout, input, action, shift, ctrl)) {
        result |= UI_INPUT_RESULT_CHANGED;
    }

    return result;
}

/**
 * Applies a ui action, regardless of the device it comes from (keyboard, controller, ...)
 *
 *      next/previous: next/previous focusable element
 *      a text element is edited: ui_input_editing_action()
 *      an element has the focus: ui_input_focus_action()
 *      cancel without focus: closes the open popup (e.g. opened with the pointer)
 *
 * @param bool  shift   Keyboard only: extend the selection of a text element
 * @param bool  ctrl    Keyboard only: word wise/whole text caret movement of a text element
 *
 * @return byte UIInputResult flags (CAPTURED = the ui used the action)
 */
static inline
byte ui_navigation_apply(void* app, UILayout* const layout, UINavigation action, bool shift, bool ctrl) NO_EXCEPT
{
    switch (action) {
        case UI_NAVIGATION_NEXT:
        case UI_NAVIGATION_PREV: {
            ui_focus_move(layout, action == UI_NAVIGATION_NEXT ? 1 : -1);

            return (byte) (UI_INPUT_RESULT_CAPTURED | UI_INPUT_RESULT_CHANGED);
        }
        case UI_NAVIGATION_UP:
        case UI_NAVIGATION_DOWN:
        case UI_NAVIGATION_LEFT:
        case UI_NAVIGATION_RIGHT:
        case UI_NAVIGATION_FIRST:
        case UI_NAVIGATION_LAST:
        case UI_NAVIGATION_CONFIRM:
        case UI_NAVIGATION_CANCEL: {
            if (layout->interaction.editing) {
                return ui_input_editing_action(app, layout, action, shift, ctrl);
            }

            if (layout->interaction.nav_focus) {
                return ui_input_focus_action(app, layout, action);
            }

            if (action == UI_NAVIGATION_CANCEL && layout->interaction.popup) {
                ui_popup_close(layout);

                return (byte) (UI_INPUT_RESULT_CAPTURED | UI_INPUT_RESULT_CHANGED);
            }

            return UI_INPUT_RESULT_NONE;
        }
        default:
            return UI_INPUT_RESULT_NONE;
    }
}

/**
 * Applies one keyboard code to the element with the focus
 *
 * Keys with a ui meaning (tab, enter, escape, arrows, home/end) are converted to the ui action, ui_navigation_apply().
 * While a text element is edited everything else is text (characters, backspace, clipboard, ...),
 * also space and enter in a textarea.
 *
 * @param uint32 code Unicode codepoint or InputTextControl value (text)
 *
 * @return byte UIInputResult flags
 */
inline
byte ui_input_code(void* app, UILayout* const layout, uint32 code) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_UI_INPUT_CODE);

    UIInteraction* const interaction = &layout->interaction;
    if (!ui_input_has_focus(layout)) {
        return UI_INPUT_RESULT_NONE;
    }

    const uint32 base = code & ~((uint32) INPUT_TEXT_MOD_MASK);
    const UINavigation action = ui_navigation_from_code(code);

    // Not edited as text: only the ui actions matter (other keys are captured but do nothing)
    if (!interaction->editing) {
        return action ? ui_navigation_apply(app, layout, action, false, false) : (byte) UI_INPUT_RESULT_CAPTURED;
    }

    UIInput* const input = (UIInput *) ui_element_get(layout, interaction->editing);
    const bool is_text = !action
        || base == ' '
        || (base == INPUT_TEXT_ENTER && input->core.type == UI_ELEMENT_TYPE_TEXTAREA);

    if (!is_text) {
        return ui_navigation_apply(
            app, layout, action,
            (code & INPUT_TEXT_MOD_SHIFT) != 0,
            (code & INPUT_TEXT_MOD_CTRL) != 0
        );
    }

    byte result = UI_INPUT_RESULT_CAPTURED;
    if (!ui_element_is_visible(layout, &input->core)) {
        ui_input_set_editing(layout, 0);
        result |= UI_INPUT_RESULT_CHANGED;

        return result;
    }

    // Only the owner needs to know about text changes (e.g. search field of a select)
    UICore* const owner = input->owner ? ui_element_get(layout, input->owner) : NULL;

    char before[128];
    const char* const text = ui_input_get_text(layout, input);
    const int32 before_length = ui_string_length(layout, input->content);
    const bool track_text = owner && before_length < (int32) sizeof(before);
    if (track_text) {
        memcpy(before, text, before_length + 1);
    }

    if (ui_input_handle_code(app, layout, input, code)) {
        result |= UI_INPUT_RESULT_CHANGED;

        if (track_text && str_compare(before, text) != 0) {
            ui_input_owner_changed(app, layout, input);
        }
    }

    return result;
}

/**
 * Applies the keyboard text input (typed this tick) to the element with the focus
 *
 * @param const uint32* codes Unicode codepoints or InputTextControl values (text)
 *
 * @return byte UIInputResult flags
 */
byte ui_input_text(void* app, UILayout* const layout, const uint32* const codes, int32 count) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_UI_INPUT_TEXT);
    UIInteractionDirtyScope interaction_scope(layout);

    // Usually nothing was typed or nothing has the focus
    // The focus check is still repeated per code since a code can change it (e.g. tab, escape, enter)
    if (!count || !ui_input_has_focus(layout)) {
        return UI_INPUT_RESULT_NONE;
    }

    byte result = UI_INPUT_RESULT_NONE;
    for (int32 i = 0; i < count; ++i) {
        result |= ui_input_code(app, layout, codes[i]);
    }

    return result;
}

////////////////////////////////////////////////////////////////
// Navigation input (device independent, e.g. hotkeys of a controller or keyboard)
////////////////////////////////////////////////////////////////

/**
 * Device independent ui action (e.g. controller: shoulder buttons, d-pad, cross/circle)
 *
 * The application maps its (user defined) hotkeys to ui actions.
 * Text (typing, clipboard, ...) still comes from ui_input_text():
 * while a text element is edited the keyboard keys create text codes and don't trigger hotkeys (HOTKEY_CONTEXT_TYPING)
 *
 * @return byte UIInputResult flags (CAPTURED = the ui used the action)
 */
inline
byte ui_input_navigate(void* app, UILayout* const layout, UINavigation navigation) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_UI_INPUT_NAVIGATE);
    UIInteractionDirtyScope interaction_scope(layout);

    return ui_navigation_apply(app, layout, navigation, false, false);
}

/**
 * The ui wants the navigation input (the application should enable HOTKEY_CONTEXT_UI)
 * e.g. an element has the focus or a popup is open
 */
CONSTEXPR FORCE_INLINE
bool ui_input_wants_navigation(const UILayout* const layout) NO_EXCEPT
{
    return ui_input_has_focus(layout) || layout->interaction.popup != 0;
}

/**
 * Passes the input of all input devices to the ui
 * The application converts its input (e.g. hotkeys) into one UIInputFrame per input state every tick
 *      pointer:    position of the input that moved last (mouse or virtual cursor, UIInputFrame::cursor_movement)
 *                  buttons + scroll of that input (UIInputFrame::primary/secondary/scroll)
 *      navigation: see ui_input_navigation()
 *
 * @param const UIInputFrame* frames            Ui input per input state (same order as states)
 * @param v2_f32*             pointer_position  Output: pointer position in ui coordinates (e.g. to open a context menu there)
 *
 * @return byte UIInputResult flags of the pointer input (e.g. UI_INPUT_RESULT_CONTEXT = right click on an element)
 */
byte ui_input(
    Input* const states, int32 state_count,
    const UIInputFrame* const frames,
    uint64 timestamp,
    void* const app,
    UILayout* const ui_layout,
    v2_f32* const pointer_position
) NO_EXCEPT
{
    *pointer_position = {0.0f, 0.0f};
    if (!state_count) {
        return UI_INPUT_RESULT_NONE;
    }

    // Pointer owner
    for (int32 i = 0; i < state_count; ++i) {
        const Input* const input_state = &states[i];
        if ((input_state->state.dx[0] || input_state->state.dy[0])
            && (input_state->mouse.handle[0] || frames[i].cursor_movement)
        ) {
            ui_layout->pointer_input = i;
            break;
        }
    }

    if (ui_layout->pointer_input < 0 || ui_layout->pointer_input >= state_count) {
        Input* const kbm = input_kbm_find(states, state_count);
        ui_layout->pointer_input = kbm ? (int32) (kbm - states) : 0;
    }

    const Input* const pointer_input = &states[ui_layout->pointer_input];
    const UIInputFrame* const frame = &frames[ui_layout->pointer_input];
    const v2_f32 position = ui_window_to_ui_position(
        ui_layout,
        (f32) pointer_input->state.x[0],
        (f32) pointer_input->state.y[0]
    );

    // Released keys stay visible until the next tick / input_frame_begin() is called
    // -> a press + release within one tick (fast click) is PRESSED | RELEASED
    const UIPointerInput pointer = {
        position.x, position.y,
        ui_input_frame_is_down(frame->primary),
        (frame->primary & KEY_PRESS_TYPE_RELEASED) != 0,
        (frame->secondary & KEY_PRESS_TYPE_PRESSED) != 0,
        0.0f,
        frame->scroll,
        timestamp
    };

    // Marks the layout as dirty if something changed
    const byte ui_input_result = ui_input_pointer(app, ui_layout, &pointer);
    *pointer_position = position;

    return ui_input_result;
}

/**
 * Handles text + focus actions of all inputs (keyboard, controller, ...)
 *
 * The text is only filled while a text element is edited (the keyboard keys don't trigger hotkeys then).
 * The focus actions are the navigation bits of the frames (UI_NAVIGATION_NEXT ... UI_NAVIGATION_CANCEL).
 *
 * @param const UIInputFrame* frames Ui input per input state (same order as states)
 *
 * @return void
 */
void ui_input_navigation(
    Input* const states, int32 state_count,
    const UIInputFrame* const frames,
    void* const app,
    UILayout* const ui_layout
) NO_EXCEPT
{
    for (int32 i = 0; i < state_count; ++i) {
        const Input* const input_state = &states[i];

        ui_input_text(app, ui_layout, input_state->state.text, input_state->state.text_count);

        // Lowest bit first = the order of UINavigation
        uint32 navigation = frames[i].navigation;
        while (navigation) {
            const int32 action = compiler_find_first_bit_r2l(navigation);
            navigation &= navigation - 1;

            ui_input_navigate(app, ui_layout, (UINavigation) action);
        }
    }
}

#if _MSC_VER
    #pragma warning(pop)
#else
    #pragma GCC diagnostic pop
#endif

#endif
