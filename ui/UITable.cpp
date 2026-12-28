#pragma once
#ifndef COMS_UI_TABLE_C
#define COMS_UI_TABLE_C

#include "../stdlib/Stdlib.h"
#include "../gpuapi/RenderUtils.h"
#include "../camera/Camera.cpp"
#include "attribute/UIAttributeDimension.cpp"
#include "attribute/UIAttributeBorder.cpp"
#include "UIAlignment.h"
#include "UIStyleDefaults.h"
#include "UIScrollbar.h"
#include "UIClip.h"
#include "UICore.cpp"
#include "UILabel.cpp"
#include "UITable.h"

// Cell string of a row block (static: string list, dynamic: fixed size cells)
inline
const char* ui_table_row_string(const UILayout* const __restrict layout, const UITable* const __restrict table, int32 offset, int32 column) NO_EXCEPT
{
    if (table->cell_capacity) {
        return (const char *) (layout->ui_element_buffer.memory + offset + column * table->cell_capacity);
    }

    return ui_string_list_get(layout, offset, table->column_count, column).str;
}

/**
 * @param const SimpleString<const char>*   titles          Header titles (one per column)
 * @param int32                             row_capacity    Max amount of rows
 * @param UICore*                           parent          NULL = root
 * @param int32                             cell_capacity   > 0 = dynamic table with fixed size cells incl. \0
 *                                                          The memory for all rows (+ footer) is reserved immediately: row_capacity * column_count * cell_capacity
 */
inline
UITable* ui_table_create(
    UILayout* const layout,
    const SimpleString<const char>* titles, int32 column_count,
    int32 row_capacity,
    UICore* parent = NULL,
    int32 cell_capacity = 0
) NO_EXCEPT
{
    UITable* const table = UI_ELEMENT_RESERVE(layout, UI_ELEMENT_TYPE_TABLE, UITable, parent);
    table->core.flags = UI_ELEMENT_FLAG_INTERACTABLE | UI_ELEMENT_FLAG_HOVERABLE;
    table->core.dimension.align_anchor = UI_ANCHOR_ALIGN_TOP_LEFT;

    table->header_color = UI_DEFAULT_HEADER_BACKGROUND;
    table->row_color = UI_DEFAULT_CONTROL_BACKGROUND;
    table->row_color_alt = UI_DEFAULT_ROW_ALT_BACKGROUND;
    table->row_color_hover = 0x3A3A3AFF;
    table->row_color_selected = UI_DEFAULT_ROW_SELECTED;
    table->footer_color = UI_DEFAULT_HEADER_BACKGROUND;
    table->border_color = UI_DEFAULT_CONTROL_BORDER;
    table->font.size = UI_DEFAULT_FONT_SIZE;
    table->font.color = UI_DEFAULT_TEXT_COLOR;
    table->row_height = UI_DEFAULT_ROW_HEIGHT;
    table->selected = -1;
    table->hovered = -1;

    table->column_count = (int16) column_count;
    table->columns = ui_string_list_store(layout, titles, column_count);

    // Equal column widths by default
    table->column_widths = ui_buffer_reserve(layout, (int32) sizeof(f32) * oms_max(column_count, 1), alignof(f32));
    f32* const widths = (f32 *) (layout->ui_element_buffer.memory + table->column_widths);
    for (int32 i = 0; i < column_count; ++i) {
        widths[i] = 1.0f / (f32) column_count;
    }

    table->row_capacity = (int16) row_capacity;
    table->rows = ui_buffer_reserve(layout, (int32) sizeof(int32) * oms_max(row_capacity, 1), alignof(int32));

    // Optional per row text color, 0 = font.color
    const int32 row_colors_size = (int32) sizeof(uint32) * oms_max(row_capacity, 1);
    table->row_text_colors = ui_buffer_reserve(layout, row_colors_size, alignof(uint32));

    if (cell_capacity > 0) {
        table->cell_capacity = (int16) cell_capacity;

        // All rows + the footer as one block, every row points to its part of the block
        const int32 row_size = column_count * cell_capacity;
        const int32 cells = ui_buffer_reserve(layout, row_size * (row_capacity + 1), alignof(char));

        int32* const rows = (int32 *) (layout->ui_element_buffer.memory + table->rows);
        for (int32 i = 0; i < row_capacity; ++i) {
            rows[i] = cells + i * row_size;
        }

        // The footer block (after the rows) is reserved but only shown after ui_table_set_footer()
        table->footer = 0;

        // Owner values of the rows
        const int32 row_values_size = (int32) sizeof(int32) * row_capacity;
        table->row_values = ui_buffer_reserve(layout, row_values_size, alignof(int32));
    }

    return table;
}

/**
 * @param f32 fraction Fraction of the table width (all columns should sum up to 1.0)
 */
inline
void ui_table_set_column_width(UILayout* const layout, UITable* const table, int32 column, f32 fraction) NO_EXCEPT
{
    ASSERT_TRUE(column >= 0 && column < table->column_count);

    ((f32 *) (layout->ui_element_buffer.memory + table->column_widths))[column] = fraction;
    table->core.change_type |= UI_ELEMENT_CHANGE_CONTENT;
    layout->dirty |= UI_LAYOUT_DIRTY;
}

// Offset of a fixed size cell of a dynamic table
// The slot is the index in the cached rows (row - row_first, slot = row_capacity -> footer)
FORCE_INLINE
int32 ui_table_cell_offset(const UILayout* const __restrict layout, const UITable* const __restrict table, int32 slot, int32 column) NO_EXCEPT
{
    const int32* const rows = (const int32 *) (layout->ui_element_buffer.memory + table->rows);

    return rows[0] + (slot * table->column_count + column) * table->cell_capacity;
}

// Is the row cached (always true for rows < row_capacity of tables that aren't virtual)
CONSTEXPR FORCE_INLINE
bool ui_table_row_is_cached(const UITable* const table, int32 row) NO_EXCEPT
{
    return row >= table->row_first && row - table->row_first < table->row_capacity;
}

// Amount of cached rows starting at row_first (the rows the owner of a virtual table has to fill)
CONSTEXPR FORCE_INLINE
int32 ui_table_window_count(const UITable* const table) NO_EXCEPT
{
    return oms_clamp(table->row_count - table->row_first, 0, (int32) table->row_capacity);
}

// Copies the text into a fixed size cell (truncated), returns true if the content changed
// Same as below but with a known length
inline
bool ui_table_cell_copy(
    UILayout* const layout, const UITable* const table, int32 offset,
    const char* const text, int32 length
) NO_EXCEPT
{
    char* const cell = (char *) (layout->ui_element_buffer.memory + offset);
    length = oms_min(length, table->cell_capacity - 1);

    if (memcmp(cell, text, length) == 0 && cell[length] == '\0') {
        return false;
    }

    str_copy(cell, text, length);

    return true;
}

FORCE_INLINE
bool ui_table_cell_copy(UILayout* const layout, const UITable* const table, int32 offset, const char* const text) NO_EXCEPT
{
    return text
        ? ui_table_cell_copy(layout, table, offset, text, (int32) str_length(text))
        : ui_table_cell_copy(layout, table, offset, "", 0);
}

/**
 * Dynamic tables only: changes the text of a cell
 * The row must be cached (virtual tables: row_first .. row_first + row_capacity - 1)
 * Too long texts are truncated to cell_capacity - 1 bytes
 * Only marks the ui as dirty if the text changed
 *
 * @return bool true if the text changed
 */
inline
bool ui_table_set_cell(
    UILayout* const layout,
    UITable* const table,
    int32 row,
    int32 column,
    const char* const text
) NO_EXCEPT
{
    ASSERT_TRUE(
        table->cell_capacity
            && ui_table_row_is_cached(table, row)
            && column >= 0
            && column < table->column_count
    );

    if (!ui_table_cell_copy(layout, table, ui_table_cell_offset(layout, table, row - table->row_first, column), text)) {
        return false;
    }

    if (row < table->row_count) {
        table->core.change_type |= UI_ELEMENT_CHANGE_CONTENT;
        layout->dirty |= UI_LAYOUT_DIRTY;
    }

    return true;
}

/**
 * Same as above but with a known length (e.g. the return value of sprintf_fast)
 *
 * @param int32 length Length in characters excl. \0
 */
inline
bool ui_table_set_cell(
    UILayout* const layout, UITable* const table,
    int32 row, int32 column,
    const char* const text, int32 length
) NO_EXCEPT
{
    ASSERT_TRUE(
        table->cell_capacity
            && ui_table_row_is_cached(table, row)
            && column >= 0
            && column < table->column_count
    );

    if (!ui_table_cell_copy(layout, table, ui_table_cell_offset(layout, table, row - table->row_first, column), text, length)) {
        return false;
    }

    if (row < table->row_count) {
        table->core.change_type |= UI_ELEMENT_CHANGE_CONTENT;
        layout->dirty |= UI_LAYOUT_DIRTY;
    }

    return true;
}

/**
 * Dynamic tables only: text color of one row (0 = the table font color)
 * The color stays until it is changed again
 */
inline
void ui_table_set_row_color(UILayout* const layout, UITable* const table, int32 row, uint32 color) NO_EXCEPT
{
    ASSERT_TRUE(
        table->cell_capacity
            && ui_table_row_is_cached(table, row)
            && table->row_text_colors
    );

    uint32* const colors = (uint32 *) (layout->ui_element_buffer.memory + table->row_text_colors);
    const int32 slot = row - table->row_first;
    if (colors[slot] == color) {
        return;
    }

    colors[slot] = color;

    if (row >= table->row_count) {
        return;
    }

    table->core.change_type |= UI_ELEMENT_CHANGE_CONTENT;
    layout->dirty |= UI_LAYOUT_DIRTY;
}

/**
 * Dynamic tables only: value per row for the owner of the table (e.g. the id of the data shown in the row)
 * The values are not rendered -> changing them doesn't mark the table as changed
 * The values of hidden rows are kept (like the cell content)
 *
 * @return int32* int32[row_capacity] (index = row - row_first), NULL for static tables
 */
FORCE_INLINE
int32* ui_table_row_values(UILayout* const layout, const UITable* const table) NO_EXCEPT
{
    return table->row_values
        ? (int32 *) (layout->ui_element_buffer.memory + table->row_values)
        : NULL;
}

/**
 * Dynamic tables only: amount of visible rows (the cell content of hidden rows is kept)
 * count > row_capacity = virtual table (see UITable), the cached rows stay where they are if possible
 * -> the owner fills the cached rows after changing the count
 */
inline
void ui_table_set_row_count(UILayout* const layout, UITable* const table, int32 count) NO_EXCEPT
{
    ASSERT_TRUE(table->cell_capacity && count >= 0);

    const int32 row_first = oms_clamp(table->row_first, 0, oms_max(count - (int32) table->row_capacity, 0));
    if (count == table->row_count && row_first == table->row_first) {
        return;
    }

    table->row_first = row_first;

    table->row_count = count;
    if (table->selected >= count) {
        table->selected = -1;
    }

    if (table->hovered >= count) {
        table->hovered = -1;
    }

    table->core.change_type |= UI_ELEMENT_CHANGE_CONTENT;
    layout->dirty |= UI_LAYOUT_DIRTY;
}

/**
 * @param const SimpleString<const char>* cells One string per column
 *
 * @return int32 Row index or -1 if the table is full
 */
inline
int32 ui_table_add_row(UILayout* const layout, UITable* const table, const SimpleString<const char>* cells) NO_EXCEPT
{
    if (table->cell_capacity) {
        for (int32 i = 0; i < table->column_count; ++i) {
            ui_table_cell_copy(
                layout, table, ui_table_cell_offset(layout, table, table->row_count, i),
                cells[i].str, cells[i].length
            );
        }
    } else {
        // Every row has its own string block, the row array only stores the offsets
        const int32 cell_offset = ui_string_list_store(layout, cells, table->column_count);
        ((int32 *) (layout->ui_element_buffer.memory + table->rows))[table->row_count] = cell_offset;
    }

    table->core.change_type |= UI_ELEMENT_CHANGE_CONTENT;
    layout->dirty |= UI_LAYOUT_DIRTY;

    return table->row_count++;
}

/**
 * Footer row (one string per column, NULL = no footer)
 * Dynamic tables reuse their footer memory -> can be called every frame
 */
inline
void ui_table_set_footer(UILayout* const layout, UITable* const table, const SimpleString<const char>* cells) NO_EXCEPT
{
    if (table->cell_capacity && cells) {
        bool changed = !table->footer;
        table->footer = ui_table_cell_offset(layout, table, table->row_capacity, 0);
        for (int32 i = 0; i < table->column_count; ++i) {
            changed |= ui_table_cell_copy(
                layout, table, table->footer + i * table->cell_capacity,
                cells[i].str, cells[i].length
            );
        }

        if (!changed) {
            return;
        }
    } else {
        table->footer = cells ? ui_string_list_store(layout, cells, table->column_count) : 0;
    }

    table->core.change_type |= UI_ELEMENT_CHANGE_CONTENT;
    layout->dirty |= UI_LAYOUT_DIRTY;
}

inline
const char* ui_table_cell(const UILayout* const __restrict layout, const UITable* const __restrict table, int32 row, int32 column) NO_EXCEPT
{
    ASSERT_TRUE(
        row >= 0
            && row < table->row_count
            && ui_table_row_is_cached(table, row)
            && column >= 0
            && column < table->column_count
    );

    const int32* const rows = (const int32 *) (layout->ui_element_buffer.memory + table->rows);
    return ui_table_row_string(layout, table, rows[row - table->row_first], column);
}

// Scrollable body (between header and footer), x, y = top left
CONSTEXPR inline
v4_f32 ui_table_body_rect(const UITable* const table) NO_EXCEPT
{
    const UIAttributeDimension* const dim = &table->core.dimension;
    const f32 footer = table->footer ? table->row_height : 0.0f;

    return {
        dim->pos.x,
        dim->pos.y - table->row_height,
        dim->dim.x,
        oms_max(dim->dim.y - table->row_height - footer, 0.0f)
    };
}

inline
bool ui_table_scroll_info(const UITable* const __restrict table, UIScrollInfo* const __restrict info) NO_EXCEPT
{
    const v4_f32 body = ui_table_body_rect(table);
    const f32 content = table->row_height * (f32) table->row_count;
    if (content <= body.height) {
        return false;
    }

    info->track = {body.x + body.width - UI_SCROLLBAR_SIZE, body.y, UI_SCROLLBAR_SIZE, body.height};
    info->view = body.height;
    info->content = content;
    info->scroll = table->scroll;

    return true;
}

inline
bool ui_table_scroll_set(UILayout* const layout, UITable* const table, f32 scroll) NO_EXCEPT
{
    scroll = ui_scroll_clamp(scroll, table->row_height * (f32) table->row_count, ui_table_body_rect(table).height);
    if (scroll == table->scroll) {
        return false;
    }

    table->scroll = scroll;
    table->core.change_type |= UI_ELEMENT_CHANGE_CONTENT;
    layout->dirty |= UI_LAYOUT_DIRTY;

    return true;
}

/**
 * @return int32 Body row at the position or -1 (header/footer/empty area)
 */
CONSTEXPR inline
int32 ui_table_row_at(const UITable* const table, f32 x, f32 y) NO_EXCEPT
{
    const v4_f32 body = ui_table_body_rect(table);
    if (x < body.x || x >= body.x + body.width || y > body.y || y <= body.y - body.height) {
        return -1;
    }

    // Same scroll offset as the rendering, the stored one can be too large (e.g. set before the size was known)
    const f32 scroll = ui_scroll_clamp(table->scroll, table->row_height * (f32) table->row_count, body.height);
    const int32 row = (int32) ((body.y - y + scroll) / table->row_height);

    return row < table->row_count ? row : -1;
}

/**
 * Column at the x position (e.g. the clicked cell is ui_table_row_at() + ui_table_column_at())
 *
 * @return int32 Column or -1 if the position is outside of the columns (e.g. scrollbar)
 */
inline
int32 ui_table_column_at(const UILayout* const __restrict layout, const UITable* const __restrict table, f32 x) NO_EXCEPT
{
    const v4_f32 body = ui_table_body_rect(table);
    if (!table->column_widths || x < body.x) {
        return -1;
    }

    // Same width as the rendering (without the scrollbar)
    UIScrollInfo info;
    const f32 width = body.width - (ui_table_scroll_info(table, &info) ? UI_SCROLLBAR_SIZE : 0.0f);

    const f32* const widths = (const f32 *) (layout->ui_element_buffer.memory + table->column_widths);
    f32 right = body.x;
    for (int32 column = 0; column < table->column_count; ++column) {
        right += widths[column] * width;
        if (x < right) {
            return column;
        }
    }

    return -1;
}

inline
bool ui_table_hover(UILayout* const layout, UITable* const table, int32 row) NO_EXCEPT
{
    if (row == table->hovered) {
        return false;
    }

    table->hovered = row;
    table->core.change_type |= UI_ELEMENT_CHANGE_CONTENT;
    layout->dirty |= UI_LAYOUT_DIRTY;

    return true;
}

/**
 * @param int32 row Row to select, -1 = no selection (e.g. empty table)
 *
 * @return bool true if the selection changed
 */
inline
bool ui_table_select(UILayout* const layout, UITable* const table, int32 row) NO_EXCEPT
{
    ASSERT_TRUE(row >= -1 && row < table->row_count);

    if (row == table->selected) {
        return false;
    }

    table->selected = row;
    table->core.change_type |= UI_ELEMENT_CHANGE_CONTENT;
    layout->dirty |= UI_LAYOUT_DIRTY;

    return true;
}

/**
 * Virtual tables: moves the cached rows so that the visible rows are cached
 * (visible rows in the middle -> scrolling a few rows in either direction doesn't need new rows)
 * Called by the owner every frame after the input and before the ui is cached
 *
 * @return bool true if the cached rows moved -> the owner has to fill row_first .. row_first + ui_table_window_count() - 1
 */
inline
bool ui_table_window_update(UILayout* const layout, UITable* const table) NO_EXCEPT
{
    int32 first = 0;
    if (table->row_count > table->row_capacity) {
        const v4_f32 body = ui_table_body_rect(table);
        const f32 scroll = ui_scroll_clamp(table->scroll, table->row_height * (f32) table->row_count, body.height);
        const int32 visible_first = (int32) (scroll / table->row_height);
        const int32 visible_last = (int32) ((scroll + body.height) / table->row_height);

        first = table->row_first;
        if (visible_first < first || visible_last >= first + table->row_capacity) {
            first = visible_first - (table->row_capacity - (visible_last - visible_first + 1)) / 2;
        }

        first = oms_clamp(first, 0, table->row_count - (int32) table->row_capacity);
    }

    if (first == table->row_first) {
        return false;
    }

    table->row_first = first;
    table->core.change_type |= UI_ELEMENT_CHANGE_CONTENT;
    layout->dirty |= UI_LAYOUT_DIRTY;

    return true;
}

// Scrolls the body so that the row is visible
// Before the first ui_cache() the size of the table is unknown -> the row becomes the first visible row
inline
void ui_table_scroll_to_row(UILayout* const layout, UITable* const table, int32 row) NO_EXCEPT
{
    const f32 view = ui_table_body_rect(table).height;
    const f32 top = (f32) row * table->row_height;

    if (top < table->scroll || view <= 0.0f) {
        ui_table_scroll_set(layout, table, top);
    } else if (top + table->row_height > table->scroll + view) {
        ui_table_scroll_set(layout, table, top + table->row_height - view);
    }
}

// Renders the cells of one row, every cell is clipped to its column
inline
void ui_table_row_vertices(
    UILayout* const layout, const UITable* const table,
    int32 strings, bool fixed_cells, f32 row_y, f32 width,
    uint32 color,
    const UIClipRect& clip,
    f32 zindex,
    BufferMemory* const __restrict mem
) NO_EXCEPT
{
    ArrayVector<Vertex3DSamplerTextureColor>* const vertices = &layout->ui_vertex_cache;
    ArrayVector<int32>* const indices = &layout->ui_index_cache;

    const f32* const widths = (const f32 *) (layout->ui_element_buffer.memory + table->column_widths);
    const f32 line_height = font_line_height(&layout->font->base, table->font.size);

    f32 x = table->core.dimension.pos.x;
    for (int32 column = 0; column < table->column_count; ++column) {
        const f32 column_width = widths[column] * width;

        const int32 vertex_start = vertices->count;
        const int32 index_start = indices->count;

        vertex_text_create(
            &layout->ui_vertex_cache, &layout->ui_index_cache, zindex,
            {x + UI_DEFAULT_TEXT_PADDING, row_y - (table->row_height - line_height) * 0.5f, 0.0f, 0.0f}, UI_ALIGN_V_TOP,
            layout->font,
            fixed_cells
                ? (const char *) (layout->ui_element_buffer.memory + strings + column * table->cell_capacity)
                : ui_string_list_get(layout, strings, table->column_count, column).str,
            table->font.size, color, mem
        );

        // Long texts are cut at the column border
        const UIClipRect cell = ui_clip_intersect(
            clip,
            ui_clip_from_rect({x, row_y, oms_max(column_width - UI_DEFAULT_TEXT_PADDING, 0.0f), table->row_height})
        );
        ui_vertices_clip_or_remove(vertices, indices, vertex_start, index_start, cell);

        x += column_width;
    }
}

void ui_table_cache(
    UITable* const table,
    GpuApiType gpu_api_type,
    UILayout* const layout,
    f32* const zindex,
    BufferMemory* const __restrict mem
) NO_EXCEPT
{
    PROFILE_DEBUG(PROFILE_UI_CACHE_TABLE);

    ui_dimension_calculate(layout, &table->core);
    const UIAttributeDimension* const dim = &table->core.dimension;

    ArrayVector<Vertex3DSamplerTextureColor>* const vertices = &layout->ui_vertex_cache;
    ArrayVector<int32>* const indices = &layout->ui_index_cache;

    UIScrollInfo scroll_info;
    const bool has_scrollbar = ui_table_scroll_info(table, &scroll_info);
    const f32 width = dim->dim.x - (has_scrollbar ? UI_SCROLLBAR_SIZE : 0.0f);

    const v4_f32 body = ui_table_body_rect(table);
    const f32 scroll = ui_scroll_clamp(table->scroll, table->row_height * (f32) table->row_count, body.height);

    // WARNING: Overlapping geometry needs its own zindex (the depth test rejects equal depth values)
    //          layer 1: backgrounds, layer 2: row colors, layer 3: text + lines

    // Layer 1: backgrounds
    const v4_f32 header = {dim->pos.x, dim->pos.y, dim->dim.x, table->row_height};
    const v4_f32 footer = {dim->pos.x, dim->pos.y - dim->dim.y + table->row_height, dim->dim.x, table->row_height};

    ui_rect_vertices(body, table->row_color, vertices, indices, *zindex);
    ui_rect_vertices(header, table->header_color, vertices, indices, *zindex);
    if (table->footer) {
        ui_rect_vertices(footer, table->footer_color, vertices, indices, *zindex);
    }

    *zindex = camera_step_closer(gpu_api_type, *zindex);

    // Only the visible rows are rendered
    const UIClipRect body_clip = ui_clip_from_rect({body.x, body.y, width, body.height});
    const int32* const rows = (const int32 *) (layout->ui_element_buffer.memory + table->rows);
    const int32 first_row = (int32) (scroll / table->row_height);
    const int32 last_row = oms_min(table->row_count - 1, (int32) ((scroll + body.height) / table->row_height));

    // Layer 2: row colors (alternating, hover, selected)
    {
        const int32 vertex_start = vertices->count;
        const int32 index_start = indices->count;

        for (int32 row = first_row; row <= last_row; ++row) {
            const f32 row_y = body.y + scroll - table->row_height * (f32) row;

            const uint32 color = row == table->selected
                ? table->row_color_selected
                : (row == table->hovered ? table->row_color_hover : ((row & 1) ? table->row_color_alt : 0));

            if (color) {
                ui_rect_vertices({body.x, row_y, width, table->row_height}, color, vertices, indices, *zindex);
            }
        }

        ui_vertices_clip_or_remove(vertices, indices, vertex_start, index_start, body_clip);
        *zindex = camera_step_closer(gpu_api_type, *zindex);
    }

    // Layer 3: text, column separators, border
    {
        const int32 vertex_start = vertices->count;
        const int32 index_start = indices->count;

        const uint32* const text_colors = table->row_text_colors
            ? (const uint32 *) (layout->ui_element_buffer.memory + table->row_text_colors)
            : NULL;

        for (int32 row = first_row; row <= last_row; ++row) {
            // Virtual tables: rows that are not cached (yet) stay empty
            if (!ui_table_row_is_cached(table, row)) {
                continue;
            }

            const f32 row_y = body.y + scroll - table->row_height * (f32) row;
            const int32 slot = row - table->row_first;

            // Per row text color, e.g. log severity
            const uint32 color = (text_colors && text_colors[slot]) ? text_colors[slot] : table->font.color;
            ui_table_row_vertices(layout, table, rows[slot], table->cell_capacity != 0, row_y, width, color, body_clip, *zindex, mem);
        }

        ui_vertices_clip_or_remove(vertices, indices, vertex_start, index_start, body_clip);
    }

    ui_table_row_vertices(layout, table, table->columns, false, header.y, width, table->font.color, ui_clip_from_rect(header), *zindex, mem);
    if (table->footer) {
        ui_table_row_vertices(layout, table, table->footer, table->cell_capacity != 0, footer.y, width, table->font.color, ui_clip_from_rect(footer), *zindex, mem);
    }

    // Column separators
    {
        const f32* const widths = (const f32 *) (layout->ui_element_buffer.memory + table->column_widths);
        f32 x = dim->pos.x;
        for (int32 column = 0; column < table->column_count - 1; ++column) {
            x += widths[column] * width;
            ui_rect_vertices({x, dim->pos.y, 1.0f, dim->dim.y}, table->border_color, vertices, indices, *zindex);
        }
    }

    ui_border_solid_vertices(ui_dimension_rect(dim), table->border_color, 1, vertices, indices, *zindex);
    *zindex = camera_step_closer(gpu_api_type, *zindex);

    if (has_scrollbar) {
        scroll_info.scroll = scroll;
        ui_scrollbar_vertices(
            &scroll_info, UI_SCROLL_AXIS_Y,
            layout->interaction.scroll_dragged == ui_element_offset(layout, table),
            gpu_api_type, vertices, indices, zindex
        );
    }
}

#endif
