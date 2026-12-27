#include "../../stdlib/Stdlib.h"
#include "../TestFramework.h"
#include "../../ui/UILayout.h"
#include "../../ui/UI.cpp"
#include "../../gpuapi/RenderFrame.h"
#include "../../system/Allocator.h"

/**
 * Tests for the incremental caching of the ui
 *
 * Whatever changed, the visible output of an incremental ui_cache() must be the same as re-generating everything and
 * the reported ranges must cover every change (the application only copies those).
 */

#define UI_CACHE_TEST_VERTICES 60000
#define UI_CACHE_TEST_INDICES 90000

static Glyph ui_cache_test_glyphs[95];
static FontSystem ui_cache_test_font = {};
static BufferMemory ui_cache_test_mem;

static void ui_cache_test_buffers_alloc(UILayout* const layout) {
    array_vector_alloc(&layout->ui_vertex_cache, UI_CACHE_TEST_VERTICES, UI_CACHE_TEST_VERTICES, 64);
    array_vector_alloc(&layout->ui_vertex_total, UI_CACHE_TEST_VERTICES, UI_CACHE_TEST_VERTICES, 64);
    array_vector_alloc(&layout->ui_index_cache, UI_CACHE_TEST_INDICES, UI_CACHE_TEST_INDICES, 64);
    array_vector_alloc(&layout->ui_index_total, UI_CACHE_TEST_INDICES, UI_CACHE_TEST_INDICES, 64);
}

static void ui_cache_test_buffers_free(UILayout* const layout) {
    array_vector_free(&layout->ui_vertex_cache);
    array_vector_free(&layout->ui_vertex_total);
    array_vector_free(&layout->ui_index_cache);
    array_vector_free(&layout->ui_index_total);
}

static void ui_cache_test_alloc(UILayout* const layout) {
    memset((void *) layout, 0, sizeof(*layout));

    for (int32 i = 0; i < ARRAY_COUNT(ui_cache_test_glyphs); ++i) {
        ui_cache_test_glyphs[i] = {};
        ui_cache_test_glyphs[i].codepoint = 32 + i;
        ui_cache_test_glyphs[i].metrics = {20.0f, 30.0f, 1.0f, 5.0f, 2.0f};
        ui_cache_test_glyphs[i].uv_start = {(f32) i / 95.0f, 0.0f};
        ui_cache_test_glyphs[i].uv_end = {(f32) (i + 1) / 95.0f, 1.0f};
    }

    ui_cache_test_font.base.glyphs = ui_cache_test_glyphs;
    ui_cache_test_font.base.glyph_count = ARRAY_COUNT(ui_cache_test_glyphs);
    ui_cache_test_font.base.order_type = FONT_GLYPH_ORDER_TYPE_NORMAL;
    ui_cache_test_font.base.size = 48.0f;
    ui_cache_test_font.base.line_height = 58.0f;
    ui_cache_test_font.base.scale = 1.0f;
    ui_cache_test_font.newline_id = -1;
    layout->font = &ui_cache_test_font;

    if (!ui_cache_test_mem.memory) {
        buffer_alloc(&ui_cache_test_mem, 4 * MEGABYTE, 4 * MEGABYTE, 64);
    }

    buffer_alloc(&layout->ui_element_buffer, 4 * MEGABYTE, 4 * MEGABYTE, 64);
    layout->data_size = 1 * MEGABYTE;
    layout->data = (byte *) platform_alloc_aligned(layout->data_size, layout->data_size, 64);
    memset(layout->data, 0, layout->data_size);
    ui_cache_test_buffers_alloc(layout);
    ui_layout_reset(layout);
    ui_root_create(layout, 1200.0f, 800.0f);
}

static void ui_cache_test_free(UILayout* const layout) {
    buffer_free(&layout->ui_element_buffer);
    platform_aligned_free((void **) &layout->data);
    ui_cache_test_buffers_free(layout);
}

static void ui_cache_test_cache(UILayout* const layout) {
    ui_cache(NULL, GPU_API_TYPE_OPENGL, layout, &ui_cache_test_mem);
}

// Repeats ui_cache() until nothing changes anymore (e.g. scrollbars), returns the amount of calls
static int32 ui_cache_test_settle(UILayout* const layout) {
    int32 count = 0;
    layout->dirty |= UI_LAYOUT_DIRTY;
    while (layout->dirty && count < 20) {
        ui_cache_test_cache(layout);
        ++count;
    }

    return count;
}

static bool ui_cache_test_is_visible(const int32* const triangle) {
    return triangle[0] != triangle[1] && triangle[1] != triangle[2] && triangle[0] != triangle[2];
}

static bool ui_cache_test_vertex_equals(const Vertex3DSamplerTextureColor* a, const Vertex3DSamplerTextureColor* b) {
    return a->position.x == b->position.x && a->position.y == b->position.y
        && fabsf(a->position.z - b->position.z) < 0.001f
        && a->sampler == b->sampler
        && a->tex_coord.x == b->tex_coord.x && a->tex_coord.y == b->tex_coord.y
        && a->color == b->color;
}

// Compares the visible triangles, the unused reserved indices are skipped
static bool ui_cache_test_output_equals(const UILayout* const a, const UILayout* const b) {
    int32 i = 0;
    int32 j = 0;
    while (true) {
        while (i < a->ui_index_cache.count && !ui_cache_test_is_visible(a->ui_index_cache.elements + i)) {
            i += 3;
        }

        while (j < b->ui_index_cache.count && !ui_cache_test_is_visible(b->ui_index_cache.elements + j)) {
            j += 3;
        }

        if (i >= a->ui_index_cache.count || j >= b->ui_index_cache.count) {
            return i >= a->ui_index_cache.count && j >= b->ui_index_cache.count;
        }

        for (int32 k = 0; k < 3; ++k) {
            const int32 index_a = a->ui_index_cache.elements[i + k];
            const int32 index_b = b->ui_index_cache.elements[j + k];
            if (index_a < 0 || index_a >= a->ui_vertex_cache.count
                || !ui_cache_test_vertex_equals(&a->ui_vertex_cache.elements[index_a], &b->ui_vertex_cache.elements[index_b])
            ) {
                return false;
            }
        }

        i += 3;
        j += 3;
    }
}

// Copy of the layout that has to re-generate everything
static void ui_cache_test_reference(UILayout* const reference, const UILayout* const layout) {
    byte* const data = reference->data;
    byte* const memory = reference->ui_element_buffer.memory;
    const size_t used = (size_t) (layout->ui_element_buffer.head - layout->ui_element_buffer.memory);
    const ArrayVector<Vertex3DSamplerTextureColor> vertex_cache = reference->ui_vertex_cache;
    const ArrayVector<Vertex3DSamplerTextureColor> vertex_total = reference->ui_vertex_total;
    const ArrayVector<int32> index_cache = reference->ui_index_cache;
    const ArrayVector<int32> index_total = reference->ui_index_total;

    memcpy((void *) reference, (const void *) layout, sizeof(*reference));
    reference->data = data;
    reference->ui_element_buffer.memory = memory;
    reference->ui_element_buffer.head = memory + used;
    memcpy(memory, layout->ui_element_buffer.memory, used);
    reference->ui_root = (UICore *) memory;
    reference->ui_vertex_cache = vertex_cache;
    reference->ui_vertex_total = vertex_total;
    reference->ui_index_cache = index_cache;
    reference->ui_index_total = index_total;

    // Without an old output nothing can be re-used
    reference->ui_vertex_cache.count = 0;
    ui_cache_test_cache(reference);
}

// Same as render_frame_ui_snapshot: a copy that only receives the reported changes
struct UICacheTestMirror {
    Vertex3DSamplerTextureColor* vertices;
    int32* indices;
    uint16 version;
};

static UICacheTestMirror ui_cache_test_mirrors[2];
static RenderFrameUiPatch ui_cache_test_history[RENDER_FRAME_UI_PATCH_HISTORY];
static uint16 ui_cache_test_version;

static bool ui_cache_test_mirror_update(UICacheTestMirror* const mirror, const UILayout* const layout) {
    UICachePatch patch;
    if (!render_frame_ui_patch_combine(ui_cache_test_history, mirror->version, ui_cache_test_version, &patch)) {
        patch = {};
        ui_cache_range_add(patch.vertex_ranges, &patch.vertex_range_count, 0, layout->ui_vertex_cache.count);
        ui_cache_range_add(patch.index_ranges, &patch.index_range_count, 0, layout->ui_index_cache.count);
    }

    for (int32 i = 0; i < patch.vertex_range_count; ++i) {
        const UICacheRange range = patch.vertex_ranges[i];
        memcpy(
            mirror->vertices + range.start, layout->ui_vertex_cache.elements + range.start,
            (size_t) (range.end - range.start) * sizeof(*mirror->vertices)
        );
    }

    for (int32 i = 0; i < patch.index_range_count; ++i) {
        const UICacheRange range = patch.index_ranges[i];
        memcpy(
            mirror->indices + range.start, layout->ui_index_cache.elements + range.start,
            (size_t) (range.end - range.start) * sizeof(*mirror->indices)
        );
    }

    mirror->version = ui_cache_test_version;

    return memcmp(mirror->indices, layout->ui_index_cache.elements, (size_t) layout->ui_index_cache.count * sizeof(int32)) == 0
        && memcmp(
            mirror->vertices, layout->ui_vertex_cache.elements,
            (size_t) layout->ui_vertex_cache.count * sizeof(Vertex3DSamplerTextureColor)
        ) == 0;
}

static uint32 ui_cache_test_seed;
static int32 ui_cache_test_random(int32 max) {
    ui_cache_test_seed ^= ui_cache_test_seed << 13;
    ui_cache_test_seed ^= ui_cache_test_seed >> 17;
    ui_cache_test_seed ^= ui_cache_test_seed << 5;

    return (int32) (ui_cache_test_seed % (uint32) max);
}

static UILabel* ui_cache_test_label(UILayout* const layout, UICore* const parent, f32 x, f32 y, const char* const text) {
    UILabel* const label = ui_label_create(layout, CHAR_TYPE_CHAR, 0, 64, parent);
    label->core.dimension.pos_raw = {x, y};
    ui_label_set_text(layout, label, text, (int32) strlen(text));

    return label;
}

static UICursor* ui_cache_test_cursor(UILayout* const layout) {
    UICursor* const cursor = ui_cursor_create(layout);
    cursor->image.sampler = 2;
    cursor->image.width = 32;
    cursor->image.height = 32;

    return cursor;
}

static void test_ui_cache_ranges() {
    UICacheRange ranges[UI_CACHE_PATCH_RANGES] = {};
    int32 count = 0;

    ui_cache_range_add(ranges, &count, 10, 10);
    TEST_EQUALS(count, 0);

    ui_cache_range_add(ranges, &count, 100, 200);
    ui_cache_range_add(ranges, &count, 150, 250);
    ui_cache_range_add(ranges, &count, 250 + UI_CACHE_PATCH_MERGE_GAP, 400);
    TEST_EQUALS(count, 1);
    TEST_EQUALS(ranges[0].start, 100);
    TEST_EQUALS(ranges[0].end, 400);

    // Random ranges: everything that was added is covered, never more than the max. amount, no overlaps
    static bool added[20000];
    static bool covered[20000];
    ui_cache_test_seed = 12345;
    int32 wrong = 0;
    for (int32 round = 0; round < 200; ++round) {
        memset(added, 0, sizeof(added));
        memset(covered, 0, sizeof(covered));
        count = 0;

        for (int32 i = 0; i < 20; ++i) {
            const int32 start = ui_cache_test_random(19000);
            const int32 end = start + ui_cache_test_random(900);
            ui_cache_range_add(ranges, &count, start, end);
            for (int32 j = start; j < end; ++j) {
                added[j] = true;
            }

            wrong += count > UI_CACHE_PATCH_RANGES;
        }

        for (int32 i = 0; i < count; ++i) {
            for (int32 j = ranges[i].start; j < ranges[i].end; ++j) {
                wrong += covered[j];
                covered[j] = true;
            }
        }

        for (int32 i = 0; i < ARRAY_COUNT(added); ++i) {
            wrong += added[i] && !covered[i];
        }
    }
    TEST_EQUALS(wrong, 0);
}

// The links must be the same as rebuilding them from the expected order of the children
static void test_ui_element_links() {
    static UILayout layout;
    static int32 offsets[121];
    static int32 parents[121];
    static int32 order[121];

    ui_cache_test_alloc(&layout);
    ui_cache_test_seed = 1337;

    int32 wrong = 0;
    for (int32 round = 0; round < 50; ++round) {
        ui_layout_reset(&layout);
        ui_root_create(&layout, 1200.0f, 800.0f);

        // order = elements in the order they were linked/moved, the last one is in front of its siblings
        int32 count = 1;
        int32 order_count = 0;
        offsets[0] = 0;
        parents[0] = -1;

        while (count < ARRAY_COUNT(offsets)) {
            int32 index;
            if (count < 3 || ui_cache_test_random(3)) {
                index = count++;
                parents[index] = ui_cache_test_random(index);

                UICore* const element = ui_custom_create(&layout, 0, 0, ui_element_get(&layout, offsets[parents[index]]));
                offsets[index] = ui_element_offset(&layout, element);
                if (!ui_cache_test_random(8)) {
                    element->flags |= UI_ELEMENT_FLAG_ALWAYS_ON_TOP;
                    ui_element_move_to_front(&layout, element);
                }
            } else {
                index = 1 + ui_cache_test_random(count - 1);
                ui_element_move_to_front(&layout, ui_element_get(&layout, offsets[index]));

                int32 pos = 0;
                while (order[pos] != index) {
                    ++pos;
                }
                --order_count;
                memmove(order + pos, order + pos + 1, (size_t) (order_count - pos) * sizeof(*order));
            }
            order[order_count++] = index;

            for (int32 i = 0; i < count; ++i) {
                const UICore* const parent = ui_element_get(&layout, offsets[i]);

                // Normal children first, then the children that must stay on top
                int32 child = parent->next_offset;
                int32 last = 0;
                for (int32 on_top = 0; on_top < 2; ++on_top) {
                    for (int32 j = 0; j < order_count; ++j) {
                        const UICore* const expected = ui_element_get(&layout, offsets[order[j]]);
                        if (parents[order[j]] != i || (int32) ((expected->flags & UI_ELEMENT_FLAG_ALWAYS_ON_TOP) != 0) != on_top) {
                            continue;
                        }

                        wrong += child != offsets[order[j]] || expected->parent_offset != offsets[i];
                        last = offsets[order[j]];
                        child = expected->skip_offset;
                    }
                }

                wrong += child != parent->skip_offset || parent->last_child_offset != last;
            }
        }
    }
    TEST_EQUALS(wrong, 0);

    ui_cache_test_free(&layout);
}

// The cursor is the last element, no matter where it is in the layout file and how many files are loaded
static void test_ui_layout_cursor_last() {
    static UILayout layout;
    ui_cache_test_alloc(&layout);

    const char* const files[] = {
        "version 1\n\ncursor main_cursor\n\npanel a\n\npanel b\n",
        "version 1\n\npanel c\n\npanel d\n"
    };
    const UILayoutTxtContext ctx = {};

    int32 cursor = 0;
    for (int32 i = 0; i < ARRAY_COUNT(files); ++i) {
        ui_cache_test_mem.head = ui_cache_test_mem.memory;
        TEST_EQUALS(ui_layout_from_txt(&layout, files[i], (int32) strlen(files[i]), &ctx, &ui_cache_test_mem), 3 - i);

        // The offset doesn't change, it is referenced by the name + UILayout::cursor
        const int32 offset = ui_element_offset(&layout, &layout.cursor->core);
        TEST_TRUE(!cursor || cursor == offset);
        cursor = offset;

        TEST_EQUALS(layout.ui_root->last_child_offset, cursor);
        TEST_EQUALS(layout.cursor->core.next_offset, 0);
        TEST_TRUE(ui_element_get(&layout, C_STR_LEN("main_cursor")) == &layout.cursor->core);
    }

    int32 count = 0;
    UICore* child;
    ui_element_children_iterate_start(&layout, layout.ui_root, child) {
        ++count;
    } ui_element_children_iterate_end;
    TEST_EQUALS(count, 5);

    ui_cache_test_free(&layout);
}

// A window that is moved to the front must also be drawn in front
static void test_ui_cache_move_to_front() {
    static UILayout layout;
    ui_cache_test_alloc(&layout);

    const uint32 colors[2] = {0xFF0000FF, 0x00FF00FF};
    UIWindow* windows[2];
    for (int32 i = 0; i < 2; ++i) {
        windows[i] = ui_window_create(&layout);
        windows[i]->core.dimension.dim_raw = {300.0f, 200.0f};
        windows[i]->background_color = colors[i];
    }
    ui_cache_test_cursor(&layout);
    ui_cache_test_settle(&layout);

    ui_element_move_to_front(&layout, &windows[0]->core);
    ui_cache_test_cache(&layout);

    int32 last = -1;
    for (int32 i = 0; i < layout.ui_index_cache.count; ++i) {
        const uint32 color = layout.ui_vertex_cache.elements[layout.ui_index_cache.elements[i]].color;
        last = color == colors[0] ? 0 : (color == colors[1] ? 1 : last);
    }
    TEST_EQUALS(last, 0);

    ui_cache_test_free(&layout);
}

static void test_ui_txt_flags_16bit() {
    TEST_EQUALS(
        ui_txt_flags("+ignore_hit +update_tick", 0),
        UI_ELEMENT_FLAG_IGNORE_HIT | UI_ELEMENT_FLAG_UPDATE_TICK
    );
    TEST_EQUALS(ui_txt_flags("-update_tick", UI_ELEMENT_FLAG_HITBOX | UI_ELEMENT_FLAG_UPDATE_TICK), UI_ELEMENT_FLAG_HITBOX);
}

static void test_ui_select_empty() {
    static UILayout layout;
    ui_cache_test_alloc(&layout);

    UISelect* const select = ui_select_create(&layout, NULL, 0);
    TEST_EQUALS(select->selected, -1);

    char buffer[128];
    TEST_EQUALS(ui_select_display_text(&layout, select, buffer, (int32) sizeof(buffer)).length, 0);

    ui_cache_test_settle(&layout);
    ui_element_value_set(&layout, &select->core, 3.0f);
    ui_select_set(&layout, select, 0);
    ui_element_key(NULL, &layout, &select->core, UI_NAVIGATION_DOWN);
    TEST_EQUALS(select->selected, -1);

    ui_select_open(&layout, select, true);
    ui_cache_test_settle(&layout);
    TEST_TRUE(layout.interaction.popup == select->popup);

    ui_cache_test_free(&layout);
}

// Changes of the text length are only patched, two changes far apart don't cover everything in between
static void test_ui_cache_in_place() {
    static UILayout layout;
    ui_cache_test_alloc(&layout);

    UILabel* const fps = ui_cache_test_label(&layout, NULL, 5.0f, 5.0f, "FPS: 99");
    for (int32 i = 0; i < 200; ++i) {
        ui_cache_test_label(&layout, NULL, 5.0f, 20.0f + (f32) i, "Some label text");
    }
    UICursor* const cursor = ui_cache_test_cursor(&layout);
    ui_cache_test_settle(&layout);

    // The first change of the length reserves space
    ui_label_set_text(&layout, fps, "FPS: 100", 8);
    ui_cache_test_cache(&layout);
    TEST_TRUE(layout.cache_patch.full);

    const char* const texts[] = {"FPS: 99", "FPS: 1000", "FPS: 7", "", "FPS: 144"};
    for (int32 i = 0; i < ARRAY_COUNT(texts); ++i) {
        ui_label_set_text(&layout, fps, texts[i], (int32) strlen(texts[i]));
        cursor->core.dimension.pos_raw.x += 1.0f;
        cursor->core.change_type |= UI_ELEMENT_CHANGE_POS;
        ui_cache_test_cache(&layout);

        TEST_FALSE(layout.cache_patch.full);
        TEST_EQUALS(layout.cache_elements_generated, 2);

        int32 vertices = 0;
        for (int32 j = 0; j < layout.cache_patch.vertex_range_count; ++j) {
            vertices += layout.cache_patch.vertex_ranges[j].end - layout.cache_patch.vertex_ranges[j].start;
        }
        TEST_TRUE(vertices < 64);
    }

    ui_cache_test_free(&layout);
}

// A disabled element is dimmed incl. its children, can't be hit and loses the focus
static void test_ui_element_disabled() {
    static UILayout layout;
    ui_cache_test_alloc(&layout);

    UICheckbox* const checkbox = ui_checkbox_create(&layout, "Text");
    checkbox->core.dimension.pos_raw = {20.0f, 20.0f};
    UICheckbox* const other = ui_checkbox_create(&layout, "Other");
    other->core.dimension.pos_raw = {20.0f, 60.0f};
    const int32 offset = ui_element_offset(&layout, checkbox);
    ui_cache_test_settle(&layout);

    const f32 x = checkbox->core.dimension.pos.x + 2.0f;
    const f32 y = checkbox->core.dimension.pos.y - 2.0f;
    TEST_TRUE(ui_element_at_position(&layout, x, y) == &checkbox->core);
    TEST_TRUE(ui_element_is_focusable(&checkbox->core));

    int32 translucent = 0;
    for (int32 i = 0; i < layout.ui_vertex_cache.count; ++i) {
        translucent += (layout.ui_vertex_cache.elements[i].color & 0xFF) < 0xFF;
    }
    const int32 translucent_before = translucent;

    ui_focus_set(&layout, offset);
    TEST_TRUE(ui_element_disabled_set(&layout, offset, true));
    TEST_FALSE(ui_element_disabled_set(&layout, offset, true));
    TEST_FALSE(ui_element_disabled_set(&layout, 0, true));
    ui_cache_test_settle(&layout);

    TEST_EQUALS(layout.interaction.nav_focus, 0);
    TEST_TRUE(ui_element_at_position(&layout, x, y) == NULL);
    TEST_FALSE(ui_element_is_focusable(&checkbox->core));
    TEST_TRUE(ui_element_is_focusable(&other->core));

    // Box + label, but not the other checkbox
    translucent = 0;
    for (int32 i = 0; i < layout.ui_vertex_cache.count; ++i) {
        translucent += (layout.ui_vertex_cache.elements[i].color & 0xFF) < 0xFF;
    }
    TEST_TRUE(translucent > translucent_before);
    TEST_TRUE(translucent < layout.ui_vertex_cache.count);

    TEST_TRUE(ui_element_disabled_set(&layout, offset, false));
    ui_cache_test_settle(&layout);
    TEST_TRUE(ui_element_at_position(&layout, x, y) == &checkbox->core);

    ui_cache_test_free(&layout);
}

// Random input + changes on a layout with all element types
static void test_ui_cache_random() {
    static UILayout layout;
    static UILayout reference;
    ui_cache_test_alloc(&layout);
    ui_cache_test_alloc(&reference);

    for (int32 i = 0; i < ARRAY_COUNT(ui_cache_test_mirrors); ++i) {
        ui_cache_test_mirrors[i].vertices = (Vertex3DSamplerTextureColor *) calloc(UI_CACHE_TEST_VERTICES, sizeof(Vertex3DSamplerTextureColor));
        ui_cache_test_mirrors[i].indices = (int32 *) calloc(UI_CACHE_TEST_INDICES, sizeof(int32));
    }

    const SimpleString<const char> names[] = {
        simple_string_literal<const char>("Alpha"), simple_string_literal<const char>("Beta"),
        simple_string_literal<const char>("Gamma"), simple_string_literal<const char>("Delta"),
        simple_string_literal<const char>("Epsilon"), simple_string_literal<const char>("Zeta"),
        simple_string_literal<const char>("Eta"), simple_string_literal<const char>("Theta"),
        simple_string_literal<const char>("Iota")
    };

    UILabel* labels[8];
    int32 label_count = 0;
    UITable* tables[3];
    UISelect* selects[3];
    UICheckbox* checkboxes[3];
    UIInput* inputs[3];
    UIPanel* scrolls[3];
    UIWindow* windows[3];
    UIColorPicker* pickers[3];

    labels[label_count++] = ui_cache_test_label(&layout, NULL, 5.0f, 5.0f, "FPS: 60");
    labels[label_count++] = ui_cache_test_label(&layout, NULL, 5.0f, 25.0f, "Status");

    for (int32 i = 0; i < 3; ++i) {
        UIWindow* const window = ui_window_create(&layout);
        windows[i] = window;
        window->core.dimension.pos_raw = {40.0f + 330.0f * (f32) i, 40.0f + 20.0f * (f32) i};
        window->core.dimension.dim_raw = {420.0f, 560.0f};
        window->background_color = 0x202020FF + ((uint32) i << 12);
        ui_window_set_title(&layout, window, "Window");
        ui_window_set_resizable(&layout, window);
        UICore* const parent = &window->core;

        labels[label_count++] = ui_cache_test_label(&layout, parent, 10.0f, 35.0f, "Label");

        checkboxes[i] = ui_checkbox_create(&layout, "Check", parent);
        checkboxes[i]->core.dimension.pos_raw = {10.0f, 60.0f};
        UIRadio* const radio = ui_radio_create(&layout, "Radio", 1, parent);
        radio->core.dimension.pos_raw = {110.0f, 60.0f};
        ui_radio_create(&layout, "Other", 1, parent)->core.dimension.pos_raw = {210.0f, 60.0f};

        ui_slider_create(&layout, 0.3f, parent)->core.dimension.pos_raw = {10.0f, 90.0f};
        ui_button_create(&layout, "Button", parent)->core.dimension.pos_raw = {200.0f, 90.0f};

        inputs[i] = ui_input_create(&layout, 32, parent);
        inputs[i]->core.dimension.pos_raw = {10.0f, 120.0f};
        UIInput* const area = ui_textarea_create(&layout, 256, parent);
        area->core.dimension.pos_raw = {10.0f, 150.0f};
        ui_input_set_text(&layout, area, "a\nb\nc\nd\ne\nf\ng\nh\ni\nj", 19);

        selects[i] = ui_select_create(
            &layout, names, i == 2 ? 0 : (int32) ARRAY_COUNT(names), parent,
            (byte) (i == 1 ? (UI_SELECT_FLAG_SEARCH | UI_SELECT_FLAG_MULTI) : 0)
        );
        selects[i]->core.dimension.pos_raw = {220.0f, 120.0f};

        pickers[i] = ui_color_picker_create(
            &layout, i & 1 ? UI_COLOR_PICKER_TYPE_PALETTE : UI_COLOR_PICKER_TYPE_GRADIENT, parent
        );
        pickers[i]->core.dimension.pos_raw = {220.0f, 160.0f};

        UITab* const tab = ui_tab_create(&layout, names, 3, UI_TAB_ORIENTATION_HORIZONTAL, parent);
        tab->core.dimension.pos_raw = {10.0f, 260.0f};
        tab->core.dimension.dim_raw = {180.0f, 80.0f};

        tables[i] = ui_table_create(&layout, names, 3, 20, parent, 16);
        tables[i]->core.dimension.pos_raw = {10.0f, 350.0f};
        tables[i]->core.dimension.dim_raw = {180.0f, 150.0f};
        ui_table_set_row_count(&layout, tables[i], 12);

        // Content larger than the panel + a scroll panel inside of a scroll panel
        scrolls[i] = ui_scroll_panel_create(&layout, UI_PANEL_FLAG_SCROLL_Y | UI_PANEL_FLAG_SCROLL_X, parent, 0x303030FF);
        scrolls[i]->core.dimension.pos_raw = {200.0f, 260.0f};
        scrolls[i]->core.dimension.dim_raw = {200.0f, 200.0f};
        UICore* const content = ui_panel_content(&layout, scrolls[i]);
        for (int32 j = 0; j < 12; ++j) {
            ui_cache_test_label(&layout, content, 5.0f, 20.0f * (f32) j, "Row");
        }
        labels[label_count++] = ui_cache_test_label(&layout, content, 160.0f, 0.0f, "Row");

        // The horizontal scrollbar depends on the text above and cuts the label off
        UIPanel* const box = ui_panel_create(&layout, content, 0x505050FF);
        box->core.dimension.pos_raw = {30.0f, 170.0f};
        box->core.dimension.dim_raw = {25.0f, 30.0f};
        ui_cache_test_label(&layout, &box->core, 2.0f, 12.0f, "Box");

        UIPanel* const inner = ui_scroll_panel_create(&layout, UI_PANEL_FLAG_SCROLL_Y, content, 0x404040FF);
        inner->core.dimension.pos_raw = {60.0f, 40.0f};
        inner->core.dimension.dim_raw = {100.0f, 60.0f};
        for (int32 j = 0; j < 6; ++j) {
            ui_button_create(&layout, "Inner", ui_panel_content(&layout, inner))->core.dimension.pos_raw = {0.0f, 20.0f * (f32) j};
        }
    }

    UICursor* const cursor = ui_cache_test_cursor(&layout);

    int32 wrong_output = 0;
    int32 wrong_mirror = 0;
    int32 not_settled = 0;
    int32 patched = 0;
    int32 stale = 0;
    int32 first_wrong = -1;

    v2_f32 pointer = {300.0f, 300.0f};
    bool down = false;
    uint64 time = 1000000;
    char text[32];

    ui_cache_test_seed = 987654321;
    const int32 steps = 12000;
    for (int32 step = 0; step < steps; ++step) {
        const int32 i = ui_cache_test_random(3);
        const int32 operation = ui_cache_test_random(25);
        switch (operation) {
            case 0: {
                const int32 length = sprintf_fast(text, (int32) sizeof(text), "FPS: %d", ui_cache_test_random(20000) >> ui_cache_test_random(12));
                ui_label_set_text(&layout, labels[ui_cache_test_random(label_count)], text, length);
            } break;
            case 1: {
                ui_element_move_to_front(&layout, &windows[i]->core);
            } break;
            case 2: {
                ui_element_visibility_set(&layout, ui_element_offset(&layout, windows[i]), ui_cache_test_random(3) != 0);
            } break;
            case 3: {
                const int32 length = sprintf_fast(text, (int32) sizeof(text), "%d", ui_cache_test_random(100000));
                ui_table_set_cell(&layout, tables[i], ui_cache_test_random(12), ui_cache_test_random(3), text, length);
            } break;
            case 4: {
                ui_table_set_column_width(&layout, tables[i], ui_cache_test_random(3), 0.2f + 0.05f * (f32) ui_cache_test_random(6));
            } break;
            case 5: {
                if (!ui_cache_test_random(8)) {
                    ui_select_set_options(&layout, selects[i], names, ui_cache_test_random(ARRAY_COUNT(names) + 1));
                } else if (selects[i]->option_count) {
                    ui_select_set(&layout, selects[i], ui_cache_test_random(selects[i]->option_count));
                }
            } break;
            case 6: {
                // The checkbox size depends on its label
                UILabel* const label = (UILabel *) ui_element_get(&layout, checkboxes[i]->label);
                ui_label_set_text(&layout, label, "Check label", 1 + ui_cache_test_random(10));
            } break;
            case 7: {
                if (!ui_cache_test_random(4)) {
                    ui_root_resize(&layout, 1000.0f + 50.0f * (f32) ui_cache_test_random(6), 800.0f);
                }
            } break;
            case 8: {
                ui_panel_scroll_set(&layout, scrolls[i], UI_SCROLL_AXIS_Y, 10.0f * (f32) ui_cache_test_random(10));
            } break;
            case 9: {
                ui_color_picker_set(&layout, pickers[i], ((uint32) ui_cache_test_random(0xFFFFFF) << 8) | 0xAA);
            } break;
            case 10:
            case 11: {
                ui_input_navigate(NULL, &layout, (UINavigation) (1 + ui_cache_test_random(UI_NAVIGATION_CANCEL)));
            } break;
            case 12: {
                if (layout.interaction.editing) {
                    const uint32 codes[2] = {(uint32) ('a' + ui_cache_test_random(26)), (uint32) ('0' + ui_cache_test_random(10))};
                    ui_input_text(NULL, &layout, codes, 2);
                } else {
                    ui_input_set_placeholder(&layout, inputs[i], "Placeholder", 1 + ui_cache_test_random(10));
                }
            } break;
            case 13: {
                ui_popup_toggle(&layout, ui_cache_test_random(2) ? selects[i]->popup : pickers[i]->popup);
            } break;
            default: {
                pointer.x += (f32) (ui_cache_test_random(81) - 40);
                pointer.y += (f32) (ui_cache_test_random(81) - 40);
                if (!ui_cache_test_random(20)) {
                    pointer = {(f32) ui_cache_test_random(1200), (f32) ui_cache_test_random(800)};
                }

                const bool was_down = down;
                down = ui_cache_test_random(3) == 0;
                time += 100000;

                const UIPointerInput input = {
                    pointer.x, pointer.y,
                    down, was_down && !down, !ui_cache_test_random(30),
                    0.0f, (f32) (ui_cache_test_random(3) - 1) * (f32) !ui_cache_test_random(4),
                    time
                };
                ui_input_pointer(NULL, &layout, &input);

                cursor->core.dimension.pos_raw = {pointer.x, 800.0f - pointer.y};
                cursor->core.change_type |= UI_ELEMENT_CHANGE_POS;
                layout.dirty |= UI_LAYOUT_DIRTY;
            }
        }

        // The mirrors are also updated between the calls, one of them less often (= several versions behind)
        int32 calls = 0;
        while (layout.dirty && calls < 20) {
            ui_cache_test_cache(&layout);
            ++calls;

            patched += !layout.cache_patch.full;
            ++ui_cache_test_version;
            ui_cache_test_history[ui_cache_test_version % RENDER_FRAME_UI_PATCH_HISTORY] = {ui_cache_test_version, layout.cache_patch};

            wrong_mirror += !ui_cache_test_mirror_update(&ui_cache_test_mirrors[0], &layout);
            if (!ui_cache_test_random(4)) {
                wrong_mirror += !ui_cache_test_mirror_update(&ui_cache_test_mirrors[1], &layout);
            }
        }
        not_settled += calls >= 20;

        ui_cache_test_reference(&reference, &layout);
        if (!ui_cache_test_output_equals(&layout, &reference)) {
            ++wrong_output;
            if (first_wrong < 0) {
                first_wrong = step;
                printf("First wrong output: step %d, operation %d\n", step, operation);
            }
        }

        #if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
            int32 offset = layout.ui_root->next_offset;
            while (offset) {
                UICore* const element = ui_element_get(&layout, offset);
                stale += !ui_element_cache_is_valid(NULL, GPU_API_TYPE_OPENGL, &layout, element, &ui_cache_test_mem);
                offset = element->next_offset;
            }
        #endif
    }

    TEST_EQUALS(wrong_output, 0);
    TEST_EQUALS(wrong_mirror, 0);
    TEST_EQUALS(not_settled, 0);
    TEST_EQUALS(stale, 0);

    // The fast path must actually be used
    TEST_TRUE(patched > steps / 4);

    for (int32 i = 0; i < ARRAY_COUNT(ui_cache_test_mirrors); ++i) {
        free(ui_cache_test_mirrors[i].vertices);
        free(ui_cache_test_mirrors[i].indices);
    }
    ui_cache_test_free(&layout);
    ui_cache_test_free(&reference);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main UIUICacheTest
#endif

int main() {
    TEST_INIT(100);

    TEST_RUN(test_ui_cache_ranges);
    TEST_RUN(test_ui_element_links);
    TEST_RUN(test_ui_layout_cursor_last);
    TEST_RUN(test_ui_cache_move_to_front);
    TEST_RUN(test_ui_txt_flags_16bit);
    TEST_RUN(test_ui_select_empty);
    TEST_RUN(test_ui_cache_in_place);
    TEST_RUN(test_ui_element_disabled);
    TEST_RUN(test_ui_cache_random);

    TEST_FINALIZE();

    return 0;
}
