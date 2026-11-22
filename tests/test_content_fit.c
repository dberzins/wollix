// test_content_fit.c - a CONTENT track holds its content. A measure with a
// fraction rounds up to the device grid, so the solver's snapped boundaries
// never cut into it; a widget offers its slot padding and its minimum to a
// CONTENT track; and in a grid with a flexible row, a pixel row counts its
// own height whether its content is taller or shorter, so the grid settles
// and the flexible row gets its content.
// Included from test_main.c (single TU build).
#ifndef WOLLIX_H_
#define WOLLIX_IMPLEMENTATION
#include "wollix.h"
#endif
#ifndef TESTS_H_
#include "tests.h"
#endif
#ifndef TEST_MOCK_BACKEND_H_
#include "test_mock_backend.h"
#endif

// ============================================================================
// Fixture
// ============================================================================

// A measurer with a fractional advance: 7.25 px a character, 16 px tall,
// as a web or Raylib font reports. "Total" is 36.25 px.
static float _cf_char_w = 7.25f;
static void _cf_measure(const char *text, WLX_Text_Style style, float *out_w, float *out_h, void *user) {
    (void)user; (void)style;
    size_t len = text ? strlen(text) : 0;
    if (out_w) *out_w = (float)len * _cf_char_w;
    if (out_h) *out_h = 16.0f;
}

// The text draws of the frame, in order.
static int  _cf_draws;
static char _cf_text[6][32];
static void _cf_draw_text(const char *text, float x, float y, WLX_Text_Style st, void *user) {
    (void)x; (void)y; (void)st; (void)user;
    if (_cf_draws < 6) snprintf(_cf_text[_cf_draws], sizeof _cf_text[0], "%s", text);
    _cf_draws++;
}

static float _cf_scale = 2.0f;
static float _cf_get_scale(void *user) { (void)user; return _cf_scale; }

static int  _cf_warns;
static int  _cf_grid_row_warns;
static void _cf_warn_sink(const char *file, int line, const char *msg, void *user) {
    (void)file; (void)line; (void)user;
    _cf_warns++;
    if (strstr(msg, "grid row") != NULL) _cf_grid_row_warns++;
}

// The mock measurer (font_size / 2 a character), the text draws recorded,
// warnings counted.
static void _cf_init(WLX_Context *ctx, float w, float h) {
    test_ctx_init(ctx, w, h);
    ctx->backend.draw_text = _cf_draw_text;
    wlx_dbg_init(ctx);
    ctx->dbg->warn_cb = _cf_warn_sink;
    _cf_warns = 0;
    _cf_grid_row_warns = 0;
    _cf_char_w = 7.25f;
}

static WLX_Layout *_cf_top(WLX_Context *ctx) {
    return &wlx_pool_layouts(ctx)[ctx->arena.layouts.count - 1];
}

static float _cf_col_w(const WLX_Context *ctx, const WLX_Layout *l, size_t c) {
    const float *off = wlx_grid_col_offsets(ctx, l);
    return off[c + 1] - off[c] - ((c + 1 < l->grid.cols) ? l->gap : 0.0f);
}

static float _cf_slot_w(const WLX_Context *ctx, const WLX_Layout *l, size_t i) {
    const float *off = wlx_layout_offsets(ctx, l);
    return off[i + 1] - off[i] - ((i + 1 < l->count) ? l->gap : 0.0f);
}

// ============================================================================
// Rounding up to the device grid
// ============================================================================

// "Total" (36.25 px) in a CONTENT column: the column is 37 px and the label
// draws the word whole, on one line.
TEST(content_fit_fractional_column_draws_whole) {
    WLX_Context ctx;
    _cf_init(&ctx, 400, 24);
    ctx.backend.measure_text = _cf_measure;
    WLX_Slot_Size cs[] = { WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1) };
    WLX_Slot_Size rs[] = { WLX_SLOT_PX(24) };
    float col = 0.0f;
    for (int f = 0; f < 4; f++) {
        _cf_draws = 0;
        test_frame_begin(&ctx, 0, 0, false, false);
        wlx_grid_begin(&ctx, 1, 2, .col_sizes = cs, .row_sizes = rs);
        col = _cf_col_w(&ctx, _cf_top(&ctx), 0);
        wlx_label(&ctx, "Total", .font_size = 16);
        wlx_label(&ctx, "v", .font_size = 16);
        wlx_grid_end(&ctx);
        test_frame_end(&ctx);
    }
    ASSERT_EQ_F(37.0f, col, 0.0f);
    ASSERT_EQ_INT(2, _cf_draws);
    ASSERT_EQ_STR("Total", _cf_text[0]);
    wlx_context_destroy(&ctx);
}

// The same word in a HORZ CONTENT slot.
TEST(content_fit_fractional_horz_slot_draws_whole) {
    WLX_Context ctx;
    _cf_init(&ctx, 400, 24);
    ctx.backend.measure_text = _cf_measure;
    float slot = 0.0f;
    for (int f = 0; f < 4; f++) {
        _cf_draws = 0;
        test_frame_begin(&ctx, 0, 0, false, false);
        wlx_layout_begin(&ctx, 2, WLX_HORZ, .padding = 0, .gap = 0,
            .sizes = (WLX_Slot_Size[]){ WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1) });
        slot = _cf_slot_w(&ctx, _cf_top(&ctx), 0);
        wlx_label(&ctx, "Total", .font_size = 16);
        wlx_label(&ctx, "v", .font_size = 16);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
    }
    ASSERT_EQ_F(37.0f, slot, 0.0f);
    ASSERT_EQ_INT(2, _cf_draws);
    ASSERT_EQ_STR("Total", _cf_text[0]);
    wlx_context_destroy(&ctx);
}

// At content scale 2 the grid is half a unit: 36.1 rounds up to 36.5 (the
// nearest grid point, 36.0, would cut into it), a whole number of device
// pixels and not under the measure. A measure on the grid (36.5) is kept.
TEST(content_fit_rounds_to_the_device_grid_at_scale_two) {
    const float char_w[2] = { 7.22f, 7.3f };
    const float expect[2] = { 36.5f, 36.5f };
    for (int k = 0; k < 2; k++) {
        WLX_Context ctx;
        _cf_init(&ctx, 400, 24);
        ctx.backend.measure_text = _cf_measure;
        ctx.backend.get_content_scale = _cf_get_scale;
        _cf_scale = 2.0f;
        _cf_char_w = char_w[k];
        WLX_Slot_Size cs[] = { WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1) };
        float col = 0.0f;
        for (int f = 0; f < 4; f++) {
            test_frame_begin(&ctx, 0, 0, false, false);
            wlx_grid_begin(&ctx, 1, 2, .col_sizes = cs);
            col = _cf_col_w(&ctx, _cf_top(&ctx), 0);
            wlx_label(&ctx, "Total", .font_size = 16);
            wlx_label(&ctx, "v", .font_size = 16);
            wlx_grid_end(&ctx);
            test_frame_end(&ctx);
        }
        ASSERT_EQ_F(expect[k], col, 0.0f);
        ASSERT_TRUE(col >= 5.0f * char_w[k]);
        ASSERT_EQ_F(col * 2.0f, floorf(col * 2.0f), 0.0f);
        wlx_context_destroy(&ctx);
    }
}

// ============================================================================
// The offer: slot padding and the minimum
// ============================================================================

// The reviewer's two width cases, on the mock measurer (10 px a character
// at font size 20): a label with .padding = 8 and 110 px of text gets a
// 126 px column and draws unwrapped; a button with .min_width = 90 and
// 20 px of text gets a 90 px column, and its neighbour starts after it.
TEST(content_fit_column_holds_padding_and_min_width) {
    WLX_Context ctx;
    _cf_init(&ctx, 400, 300);
    WLX_Slot_Size cs[] = { WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1) };
    float col = 0.0f;
    for (int f = 0; f < 4; f++) {
        _cf_draws = 0;
        test_frame_begin(&ctx, 0, 0, false, false);
        wlx_grid_begin(&ctx, 1, 2, .col_sizes = cs);
        col = _cf_col_w(&ctx, _cf_top(&ctx), 0);
        wlx_label(&ctx, "Hello world", .font_size = 20, .padding = 8);
        wlx_label(&ctx, "value", .font_size = 20);
        wlx_grid_end(&ctx);
        test_frame_end(&ctx);
    }
    ASSERT_EQ_F(126.0f, col, 0.0f);
    ASSERT_EQ_INT(2, _cf_draws);
    ASSERT_EQ_STR("Hello world", _cf_text[0]);

    WLX_Rect value = {0};
    for (int f = 0; f < 4; f++) {
        test_frame_begin(&ctx, 0, 0, false, false);
        wlx_push_id(&ctx, 2);
        wlx_grid_begin(&ctx, 1, 2, .col_sizes = cs);
        col = _cf_col_w(&ctx, _cf_top(&ctx), 0);
        (void)wlx_button(&ctx, "OK", .font_size = 20, .min_width = 90);
        wlx_label(&ctx, "value", .font_size = 20);
        value = wlx_last_rect(&ctx);
        wlx_grid_end(&ctx);
        wlx_pop_id(&ctx);
        test_frame_end(&ctx);
    }
    ASSERT_EQ_F(90.0f, col, 0.0f);
    ASSERT_TRUE(value.x >= 90.0f);
    wlx_context_destroy(&ctx);
}

// The height axis, in a VERT CONTENT slot (grid = false) and in a grid
// CONTENT row (grid = true): the first widget's rect after the slot has
// settled, and where the next slot starts.
static void _cf_padded_first(WLX_Context *ctx, bool grid, float height, float pad,
                             WLX_Rect *first, float *next_y) {
    for (int f = 0; f < 8; f++) {
        test_frame_begin(ctx, 0, 0, false, false);
        if (grid) {
            WLX_Slot_Size rows[] = { WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1) };
            wlx_grid_begin(ctx, 2, 1, .row_sizes = rows);
        } else {
            wlx_layout_begin(ctx, 2, WLX_VERT, .padding = 0, .gap = 0,
                .sizes = (WLX_Slot_Size[]){ WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1) });
        }
        if (height > 0.0f) wlx_widget(ctx, .height = height, .padding = pad);
        else wlx_label(ctx, "Hello", .font_size = 20, .padding = pad);
        *first = wlx_last_rect(ctx);
        wlx_widget(ctx);
        *next_y = wlx_last_rect(ctx).y;
        if (grid) wlx_grid_end(ctx); else wlx_layout_end(ctx);
        test_frame_end(ctx);
    }
}

// A widget with .height = 30 and .padding = 8 keeps its 30 px, inside a
// 46 px slot; a label with no height (its minimum is its 20 px line) sits
// inside a 36 px slot. Neither overlaps the next slot.
TEST(content_fit_slot_holds_padded_height) {
    for (int grid = 0; grid < 2; grid++) {
        WLX_Context ctx;
        _cf_init(&ctx, 400, 300);
        WLX_Rect first;
        float next_y = 0.0f;
        _cf_padded_first(&ctx, grid != 0, 30.0f, 8.0f, &first, &next_y);
        ASSERT_EQ_F(30.0f, first.h, 0.0f);
        ASSERT_EQ_F(8.0f, first.y, 0.0f);
        ASSERT_EQ_F(46.0f, next_y, 0.0f);
        wlx_context_destroy(&ctx);

        _cf_init(&ctx, 400, 300);
        _cf_padded_first(&ctx, grid != 0, 0.0f, 8.0f, &first, &next_y);
        ASSERT_EQ_F(20.0f, first.h, 0.0f);
        ASSERT_EQ_F(8.0f, first.y, 0.0f);
        ASSERT_EQ_F(36.0f, next_y, 0.0f);
        wlx_context_destroy(&ctx);
    }
}

// The offered height is never the slot offered back: a padded label whose
// .height = 100 is removed shrinks to its padded minimum (36 px), and does
// not hold 116 px. A padded plain widget with no height settles at its
// padding.
TEST(content_fit_padded_slot_shrinks_and_does_not_hold) {
    WLX_Context ctx;
    _cf_init(&ctx, 400, 300);
    float slot = 0.0f;
    for (int f = 0; f < 20; f++) {
        test_frame_begin(&ctx, 0, 0, false, false);
        wlx_layout_begin(&ctx, 2, WLX_VERT, .padding = 0, .gap = 0,
            .sizes = (WLX_Slot_Size[]){ WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1) });
        slot = _cf_slot_w(&ctx, _cf_top(&ctx), 0);   // VERT: the slot's height
        if (f < 6) wlx_label(&ctx, "Hello", .font_size = 20, .padding = 8, .height = 100);
        else       wlx_label(&ctx, "Hello", .font_size = 20, .padding = 8);
        wlx_widget(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        if (f == 5) ASSERT_EQ_F(116.0f, slot, 0.0f);
    }
    ASSERT_EQ_F(36.0f, slot, 0.0f);
    wlx_context_destroy(&ctx);

    _cf_init(&ctx, 400, 300);
    for (int f = 0; f < 8; f++) {
        test_frame_begin(&ctx, 0, 0, false, false);
        wlx_layout_begin(&ctx, 2, WLX_VERT, .padding = 0, .gap = 0,
            .sizes = (WLX_Slot_Size[]){ WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1) });
        slot = _cf_slot_w(&ctx, _cf_top(&ctx), 0);
        wlx_widget(&ctx, .padding = 6);
        wlx_widget(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
    }
    ASSERT_EQ_F(12.0f, slot, 0.0f);
    wlx_context_destroy(&ctx);
}

// Padding is offered to CONTENT tracks only. In a scroll panel's list of
// 30 px slots, padded widgets with .height = 30 (alone, and two to a HORZ
// row) count 30 px a row, as the slots do: the panel scrolls to the end of
// its list and no further.
TEST(content_fit_fixed_slots_keep_the_panel_height) {
    WLX_Context ctx;
    _cf_init(&ctx, 400, 100);
    float measured = 0.0f;
    for (int f = 0; f < 6; f++) {
        test_frame_begin(&ctx, 0, 0, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
        wlx_scroll_panel_begin(&ctx, WLX_SCROLL_AUTO_HEIGHT);
        measured = wlx_pool_scroll_panels(&ctx)[ctx.arena.scroll_panels.count - 1]->content_height;
        wlx_layout_begin_auto(&ctx, WLX_VERT, 0, .padding = 0, .gap = 0);
        for (int i = 0; i < 10; i++) {
            wlx_push_id(&ctx, (WLX_Id)(i + 1));
            wlx_layout_auto_slot_px(&ctx, 30);
            if (i % 2 == 0) {
                wlx_label(&ctx, "row", .height = 30, .padding = 8);
            } else {
                wlx_layout_begin(&ctx, 2, WLX_HORZ, .padding = 0, .gap = 0);
                wlx_label(&ctx, "a", .height = 30, .padding = 8);
                wlx_label(&ctx, "b", .height = 30, .padding = 8);
                wlx_layout_end(&ctx);
            }
            wlx_pop_id(&ctx);
        }
        wlx_layout_end(&ctx);
        wlx_scroll_panel_end(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
    }
    ASSERT_EQ_F(300.0f, measured, 0.0f);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// A grid with a flexible row
// ============================================================================

// The reviewer's grid: rows `r0` and a flexible row `flex`, a label of
// `tall` px in row 0 and one of `fill` px (or a default 16 px label) in
// row 1. In a CONTENT slot (panel = false) the slot's height by frame; in
// an auto-height scroll panel (panel = true) the grid's row total. The
// flexible row's track by frame goes to `flex_rows` when it is not NULL.
static void _cf_grid_beside(WLX_Context *ctx, bool panel, WLX_Slot_Size r0, WLX_Slot_Size flex,
                            float tall, float fill, float heights[], float flex_rows[], int frames) {
    WLX_Slot_Size outer[] = { WLX_SLOT_CONTENT, WLX_SLOT_PX(10) };
    WLX_Slot_Size rows[2];
    rows[0] = r0;
    rows[1] = flex;
    for (int f = 0; f < frames; f++) {
        test_frame_begin(ctx, 0, 0, false, false);
        if (!panel) {
            wlx_layout_begin(ctx, 2, WLX_VERT, .sizes = outer);
            heights[f] = _cf_slot_w(ctx, _cf_top(ctx), 0);
        } else {
            wlx_layout_begin(ctx, 1, WLX_VERT);
            wlx_scroll_panel_begin(ctx, WLX_SCROLL_AUTO_HEIGHT);
        }
        wlx_grid_begin(ctx, 2, 1, .row_sizes = rows);
        const float *ro = wlx_grid_row_offsets(ctx, _cf_top(ctx));
        if (panel) heights[f] = ro[2];
        if (flex_rows != NULL) flex_rows[f] = ro[2] - ro[1];
        wlx_label(ctx, "tall", .height = tall);
        if (fill > 0.0f) wlx_label(ctx, "fill", .height = fill);
        else             wlx_label(ctx, "fill");
        wlx_grid_end(ctx);
        if (!panel) { wlx_label(ctx, "tail"); wlx_layout_end(ctx); }
        else        { wlx_scroll_panel_end(ctx); wlx_layout_end(ctx); }
        test_frame_end(ctx);
    }
}

// Rows PX(25) and FLEX(1).
static void _cf_flex_grid(WLX_Context *ctx, bool panel, float tall, float fill,
                          float heights[], float flex_rows[], int frames) {
    _cf_grid_beside(ctx, panel, WLX_SLOT_PX(25), WLX_SLOT_FLEX(1), tall, fill,
                    heights, flex_rows, frames);
}

// A 30 px label in the 25 px row grew the grid by 5 px on every frame (the
// FLEX row took the growth). The fixed row now offers its track: the
// height holds from the second frame on, and WLX_DEBUG names the row once.
TEST(content_fit_flex_row_grid_settles) {
    for (int panel = 0; panel < 2; panel++) {
        WLX_Context ctx;
        _cf_init(&ctx, 400, 2000);
        float h[10];
        _cf_flex_grid(&ctx, panel != 0, 30.0f, 0.0f, h, NULL, 10);
        for (int f = 2; f < 10; f++) ASSERT_EQ_F(h[1], h[f], 0.0f);
        ASSERT_EQ_INT(1, _cf_grid_row_warns);
        wlx_context_destroy(&ctx);
    }
}

// A label shorter than its 25 px row still leaves the row its full 25 px,
// so the grid counts the row, not the label: 41 px, and the FLEX row gets
// its 16 px label (it got 11 of them when the grid counted 20 + 16). A
// FLEX row with taller content (200 px) gets all of it: 225 px, not 220.
// Both settle from the second frame, with no report.
TEST(content_fit_flex_row_grid_fitting_and_flex_content) {
    WLX_Context ctx;
    _cf_init(&ctx, 400, 2000);
    float h[10], flex[10];
    _cf_flex_grid(&ctx, false, 20.0f, 0.0f, h, flex, 10);
    for (int f = 1; f < 10; f++) {
        ASSERT_EQ_F(41.0f, h[f], 0.0f);
        ASSERT_EQ_F(16.0f, flex[f], 0.0f);
    }
    ASSERT_EQ_INT(0, _cf_grid_row_warns);
    wlx_context_destroy(&ctx);

    _cf_init(&ctx, 400, 2000);
    _cf_flex_grid(&ctx, false, 20.0f, 200.0f, h, flex, 10);
    for (int f = 1; f < 10; f++) {
        ASSERT_EQ_F(25.0f + 200.0f, h[f], 0.0f);
        ASSERT_EQ_F(200.0f, flex[f], 0.0f);
    }
    ASSERT_EQ_INT(0, _cf_grid_row_warns);
    wlx_context_destroy(&ctx);
}

// An AUTO row takes a share of what the grid is given, as FLEX does, so
// the fixed row beside it counts its track the same way.
TEST(content_fit_auto_row_beside_a_px_row) {
    WLX_Context ctx;
    _cf_init(&ctx, 400, 2000);
    float h[10], flex[10];
    _cf_grid_beside(&ctx, false, WLX_SLOT_PX(25), WLX_SLOT_AUTO, 20.0f, 200.0f, h, flex, 10);
    for (int f = 1; f < 10; f++) {
        ASSERT_EQ_F(25.0f + 200.0f, h[f], 0.0f);
        ASSERT_EQ_F(200.0f, flex[f], 0.0f);
    }
    ASSERT_EQ_INT(0, _cf_grid_row_warns);
    wlx_context_destroy(&ctx);
}

// A percentage row's track is a share of the grid's own height, so it
// keeps the cap alone: counted at its track, it would feed the grid's
// height back into itself. A row that fits settles (the FLEX row short by
// the row's spare height) and is not reported, though on the grid's first
// frame its track is a share of the 1 px the slot starts with. A row whose
// content stays taller than its track once the grid has settled is
// reported once.
TEST(content_fit_percent_row_keeps_the_cap) {
    WLX_Context ctx;
    _cf_init(&ctx, 400, 2000);
    float h[10];
    _cf_grid_beside(&ctx, false, WLX_SLOT_PCT(25), WLX_SLOT_FLEX(1), 20.0f, 200.0f, h, NULL, 10);
    for (int f = 2; f < 10; f++) ASSERT_EQ_F(220.0f, h[f], 0.0f);
    ASSERT_EQ_INT(0, _cf_grid_row_warns);
    wlx_context_destroy(&ctx);

    _cf_init(&ctx, 400, 2000);
    _cf_grid_beside(&ctx, false, WLX_SLOT_PCT(10), WLX_SLOT_FLEX(1), 30.0f, 200.0f, h, NULL, 10);
    for (int f = 3; f < 10; f++) ASSERT_EQ_F(h[9], h[f], 0.0f);
    ASSERT_EQ_F(222.0f, h[9], 0.0f);
    ASSERT_EQ_INT(1, _cf_grid_row_warns);
    wlx_context_destroy(&ctx);
}

SUITE(content_fit) {
    RUN_TEST(content_fit_fractional_column_draws_whole);
    RUN_TEST(content_fit_fractional_horz_slot_draws_whole);
    RUN_TEST(content_fit_rounds_to_the_device_grid_at_scale_two);
    RUN_TEST(content_fit_column_holds_padding_and_min_width);
    RUN_TEST(content_fit_slot_holds_padded_height);
    RUN_TEST(content_fit_padded_slot_shrinks_and_does_not_hold);
    RUN_TEST(content_fit_fixed_slots_keep_the_panel_height);
    RUN_TEST(content_fit_flex_row_grid_settles);
    RUN_TEST(content_fit_flex_row_grid_fitting_and_flex_content);
    RUN_TEST(content_fit_auto_row_beside_a_px_row);
    RUN_TEST(content_fit_percent_row_keeps_the_cap);
}
