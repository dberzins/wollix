// test_content_fit.c - a CONTENT track holds its content. A measure with a
// fraction rounds up to the device grid, so the solver's snapped boundaries
// never cut into it; a widget offers its slot padding and its minimum to a
// CONTENT track; and in a grid with a flexible row, a pixel row counts its
// own height whether its content is taller or shorter, so the grid settles
// and the flexible row gets its content. A widget in a pixel slot of a
// vertical layout counts its slot the same way.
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
static char _cf_last_grid_warn[512];
static void _cf_warn_sink(const char *file, int line, const char *msg, void *user) {
    (void)file; (void)line; (void)user;
    _cf_warns++;
    if (strstr(msg, "grid row") != NULL) {
        _cf_grid_row_warns++;
        snprintf(_cf_last_grid_warn, sizeof _cf_last_grid_warn, "%s", msg);
    }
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
    _cf_last_grid_warn[0] = '\0';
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

// ============================================================================
// A grid sized from its own report
// ============================================================================

// Where the grid sits. Each place but the fixed slot gives the grid the
// height it reported the frame before.
enum {
    _CF_IN_CONTENT_SLOT,   // slot 0 of a VERT { CONTENT, PX(10) }
    _CF_IN_PANEL_SLOT,     // the same, inside an auto-height scroll panel
    _CF_ONE_LEVEL_DOWN,    // the FLEX slot of a VERT { PX(10), FLEX } in that CONTENT slot
    _CF_AS_PANEL_BODY,     // the body of an auto-height scroll panel
    _CF_IN_FIXED_SLOT      // a PX(300) slot
};

// A grid of rows `r0, r1` (or `r1` alone when `one_row`), holding labels of
// `a` px and `b` px; `b` becomes `b_after` from frame `drop_at` on. By
// frame: the CONTENT or fixed slot's height, the outer CONTENT slot's height
// one level down, or the panel's content height for a panel body.
static void _cf_report_grid(WLX_Context *ctx, int where, bool one_row,
                            WLX_Slot_Size r0, WLX_Slot_Size r1, float a, float b,
                            float b_after, int drop_at, float heights[], int frames) {
    WLX_Slot_Size rows[2];
    rows[0] = r0;
    rows[1] = r1;
    for (int f = 0; f < frames; f++) {
        test_frame_begin(ctx, 0, 0, false, false);
        bool panel = (where == _CF_IN_PANEL_SLOT || where == _CF_AS_PANEL_BODY);
        if (panel) {
            wlx_layout_begin(ctx, 1, WLX_VERT);
            wlx_scroll_panel_begin(ctx, WLX_SCROLL_AUTO_HEIGHT);
        }
        if (where == _CF_AS_PANEL_BODY) {
            heights[f] = wlx_pool_scroll_panels(ctx)[ctx->arena.scroll_panels.count - 1]->content_height;
        } else {
            WLX_Slot_Size outer[2];
            outer[0] = (where == _CF_IN_FIXED_SLOT) ? WLX_SLOT_PX(300) : WLX_SLOT_CONTENT;
            outer[1] = WLX_SLOT_PX(10);
            wlx_layout_begin(ctx, 2, WLX_VERT, .sizes = outer);
            heights[f] = _cf_slot_w(ctx, _cf_top(ctx), 0);
        }
        if (where == _CF_ONE_LEVEL_DOWN) {
            WLX_Slot_Size mid[] = { WLX_SLOT_PX(10), WLX_SLOT_FLEX(1) };
            wlx_layout_begin(ctx, 2, WLX_VERT, .sizes = mid);
            wlx_label(ctx, "m", .height = 10);
        }
        wlx_grid_begin(ctx, one_row ? 1 : 2, 1, .row_sizes = one_row ? &rows[1] : rows);
        if (!one_row) wlx_label(ctx, "a", .height = a);
        wlx_label(ctx, "b", .height = (f < drop_at) ? b : b_after);
        wlx_grid_end(ctx);
        if (where == _CF_ONE_LEVEL_DOWN) wlx_layout_end(ctx);
        if (where != _CF_AS_PANEL_BODY) {
            wlx_label(ctx, "tail");
            wlx_layout_end(ctx);
        }
        if (panel) {
            wlx_scroll_panel_end(ctx);
            wlx_layout_end(ctx);
        }
        test_frame_end(ctx);
    }
}

static void _cf_expect_from(const float h[], int from, int frames, float want) {
    for (int f = from; f < frames; f++) ASSERT_EQ_F(want, h[f], 0.0f);
}

// Rows that add up to more than the grid, each resolved from the grid's own
// height, grew a grid sized from its own report on every frame: its row
// total was always taller than the height it was given. It now reports its
// rows' content, and settles from the second frame. The rows that do not fit
// draw past the grid.
TEST(content_fit_overcommitted_rows_settle) {
    struct { WLX_Slot_Size r0, r1; float want; } shapes[] = {
        { WLX_SLOT_PX(25),  WLX_SLOT_FILL,     125.0f },  // +25 px a frame before
        { WLX_SLOT_PCT(50), WLX_SLOT_FILL,     120.0f },  // x1.5 a frame
        { WLX_SLOT_PCT(60), WLX_SLOT_PCT(60),  120.0f },  // x1.2 a frame
        { WLX_SLOT_PX(25),  WLX_SLOT_PCT(100), 125.0f },  // +25 px a frame
    };
    for (size_t i = 0; i < sizeof shapes / sizeof shapes[0]; i++) {
        WLX_Context ctx;
        _cf_init(&ctx, 400, 2000);
        float h[10];
        _cf_report_grid(&ctx, _CF_IN_CONTENT_SLOT, false, shapes[i].r0, shapes[i].r1,
                        20.0f, 100.0f, 100.0f, 10, h, 10);
        _cf_expect_from(h, 1, 10, shapes[i].want);
        wlx_context_destroy(&ctx);
    }
    WLX_Context ctx;
    _cf_init(&ctx, 400, 2000);
    float h[10];
    _cf_report_grid(&ctx, _CF_IN_PANEL_SLOT, false, WLX_SLOT_PX(25), WLX_SLOT_FILL,
                    20.0f, 100.0f, 100.0f, 10, h, 10);
    _cf_expect_from(h, 1, 10, 125.0f);
    wlx_context_destroy(&ctx);
}

// A flexible row takes whatever the grid is given, so the row total was
// exactly last frame's height, and the grid never shrank: content going
// from 200 px to 50 px left it at 225. It now follows its content, here,
// one layout further down, and as an auto-height panel's body.
TEST(content_fit_flexible_rows_release_their_height) {
    struct { int where; WLX_Slot_Size r0; float before, after; } cases[] = {
        { _CF_IN_CONTENT_SLOT, WLX_SLOT_PX(25),  225.0f,  75.0f },
        { _CF_IN_CONTENT_SLOT, WLX_SLOT_FLEX(1), 220.0f,  70.0f },
        { _CF_ONE_LEVEL_DOWN,  WLX_SLOT_PX(25),  235.0f,  85.0f },
        { _CF_AS_PANEL_BODY,   WLX_SLOT_PX(25),  225.0f,  75.0f },
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        WLX_Context ctx;
        _cf_init(&ctx, 400, 2000);
        float h[10];
        _cf_report_grid(&ctx, cases[i].where, false, cases[i].r0, WLX_SLOT_FLEX(1),
                        20.0f, 200.0f, 50.0f, 5, h, 10);
        for (int f = 1; f < 6; f++) ASSERT_EQ_F(cases[i].before, h[f], 0.0f);
        _cf_expect_from(h, 6, 10, cases[i].after);
        wlx_context_destroy(&ctx);
    }
}

// Guards. A grid whose height does not come from its own report still
// reports its rows: five grids in 300 px slots of an auto layout keep an
// auto-height panel at 1500 px. Grids whose rows add up to the grid, and an
// all-pixel grid whose cell is taller than its rows, report as before.
TEST(content_fit_grids_that_report_as_before) {
    WLX_Context ctx;
    _cf_init(&ctx, 400, 2000);
    float measured = 0.0f;
    for (int f = 0; f < 6; f++) {
        test_frame_begin(&ctx, 0, 0, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
        wlx_scroll_panel_begin(&ctx, WLX_SCROLL_AUTO_HEIGHT);
        measured = wlx_pool_scroll_panels(&ctx)[ctx.arena.scroll_panels.count - 1]->content_height;
        wlx_layout_begin_auto(&ctx, WLX_VERT, 0, .padding = 0, .gap = 0);
        for (int i = 0; i < 5; i++) {
            WLX_Slot_Size rows[] = { WLX_SLOT_PX(25), WLX_SLOT_FLEX(1) };
            wlx_push_id(&ctx, (WLX_Id)(i + 1));
            wlx_layout_auto_slot_px(&ctx, 300);
            wlx_grid_begin(&ctx, 2, 1, .row_sizes = rows);
            wlx_label(&ctx, "a", .height = 20);
            wlx_label(&ctx, "b", .height = 50);
            wlx_grid_end(&ctx);
            wlx_pop_id(&ctx);
        }
        wlx_layout_end(&ctx);
        wlx_scroll_panel_end(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
    }
    ASSERT_EQ_F(1500.0f, measured, 0.0f);
    wlx_context_destroy(&ctx);

    struct { bool one_row; WLX_Slot_Size r0, r1; float a, b, want; } shapes[] = {
        { false, WLX_SLOT_FILL_PCT(50), WLX_SLOT_FILL_PCT(50), 20.0f, 100.0f, 120.0f },
        { true,  WLX_SLOT_PX(0),        WLX_SLOT_FILL,         20.0f, 100.0f, 100.0f },
        { false, WLX_SLOT_PX(25),       WLX_SLOT_FLEX(1),      20.0f, 100.0f, 125.0f },
        { false, WLX_SLOT_PX(25),       WLX_SLOT_FILL_PCT(80), 20.0f, 100.0f, 125.0f },
        { false, WLX_SLOT_PX(25),       WLX_SLOT_PX(25),      100.0f,  20.0f, 120.0f },
    };
    for (size_t i = 0; i < sizeof shapes / sizeof shapes[0]; i++) {
        _cf_init(&ctx, 400, 2000);
        float h[10];
        _cf_report_grid(&ctx, _CF_IN_CONTENT_SLOT, shapes[i].one_row, shapes[i].r0, shapes[i].r1,
                        shapes[i].a, shapes[i].b, shapes[i].b, 10, h, 10);
        _cf_expect_from(h, 1, 10, shapes[i].want);
        wlx_context_destroy(&ctx);
    }

    // A FILL row is the whole grid, so a FLEX row beside it gets nothing.
    // It still settles.
    _cf_init(&ctx, 400, 2000);
    float h[10];
    _cf_report_grid(&ctx, _CF_IN_CONTENT_SLOT, false, WLX_SLOT_FLEX(1), WLX_SLOT_FILL,
                    20.0f, 100.0f, 100.0f, 10, h, 10);
    _cf_expect_from(h, 8, 10, 120.0f);
    wlx_context_destroy(&ctx);
}

// WLX_DEBUG reports rows that overflow the grid, once per grid. Rows whose
// sizes alone take the whole grid beside another row are reported when the
// grid begins; rows that resolve past the grid's height, when it closes on a
// frame it holds its content. A grid's first frame, when its slot has not
// yet taken its height, reports nothing.
TEST(content_fit_overflowing_rows_are_reported) {
    WLX_Context ctx;
    float h[10];
    _cf_init(&ctx, 400, 2000);
    _cf_report_grid(&ctx, _CF_IN_FIXED_SLOT, false, WLX_SLOT_PX(25), WLX_SLOT_FILL,
                    20.0f, 100.0f, 100.0f, 10, h, 10);
    ASSERT_EQ_INT(1, _cf_grid_row_warns);
    ASSERT_TRUE(strstr(_cf_last_grid_warn, "percentage and FILL rows") != NULL);
    wlx_context_destroy(&ctx);

    _cf_init(&ctx, 400, 2000);
    _cf_report_grid(&ctx, _CF_IN_FIXED_SLOT, false, WLX_SLOT_PX(200), WLX_SLOT_PX(200),
                    20.0f, 100.0f, 100.0f, 10, h, 10);
    ASSERT_EQ_INT(1, _cf_grid_row_warns);
    ASSERT_TRUE(strstr(_cf_last_grid_warn, "resolve to 400 px in a grid 300 px tall") != NULL);
    wlx_context_destroy(&ctx);

    _cf_init(&ctx, 400, 2000);
    _cf_report_grid(&ctx, _CF_IN_CONTENT_SLOT, false, WLX_SLOT_FLEX(1), WLX_SLOT_FILL,
                    20.0f, 100.0f, 100.0f, 10, h, 10);
    ASSERT_EQ_INT(1, _cf_grid_row_warns);
    ASSERT_TRUE(strstr(_cf_last_grid_warn, "percentage and FILL rows") != NULL);
    wlx_context_destroy(&ctx);

    _cf_init(&ctx, 400, 2000);
    _cf_report_grid(&ctx, _CF_IN_CONTENT_SLOT, false, WLX_SLOT_PX(25), WLX_SLOT_FLEX(1),
                    20.0f, 100.0f, 100.0f, 10, h, 10);
    ASSERT_EQ_INT(0, _cf_warns);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// A widget in a fixed slot of a vertical layout
// ============================================================================

// What the first slot holds.
enum {
    _CF_FIRST_LABEL,     // a label of `h0` px
    _CF_FIRST_PADDED,    // the same, with .padding = 4
    _CF_FIRST_DEFAULT,   // a label of its default height
    _CF_FIRST_WIDGET,    // a plain widget, which reports its cell
    _CF_FIRST_NESTED,    // a nested layout holding a label of `h0` px
    _CF_FIRST_PANEL,     // a scroll panel with .height = `h0`
    _CF_FIRST_SPANNING   // a label of `h0` px over two `s0` slots
};

// A VERT layout { s0, FLEX } (or { s0, s0, FLEX } for a spanning label),
// its first slot holding `first` and its last a label of `fill` px, or a
// plain widget when `fill` is 0. The layout sits in slot 0 of a VERT
// { CONTENT, PX(10) } (panel = false) or is an auto-height scroll panel's
// body (panel = true). By frame: the CONTENT slot's height, or the panel's
// content height; and the FLEX slot's height.
static void _cf_linear_beside(WLX_Context *ctx, bool panel, WLX_Slot_Size s0, int first,
                              float h0, float fill, float heights[], float flex_h[], int frames) {
    WLX_Slot_Size outer[] = { WLX_SLOT_CONTENT, WLX_SLOT_PX(10) };
    WLX_Slot_Size slots[3];
    size_t n = (first == _CF_FIRST_SPANNING) ? 3 : 2;
    for (size_t i = 0; i + 1 < n; i++) slots[i] = s0;
    slots[n - 1] = WLX_SLOT_FLEX(1);
    for (int f = 0; f < frames; f++) {
        test_frame_begin(ctx, 0, 0, false, false);
        if (!panel) {
            wlx_layout_begin(ctx, 2, WLX_VERT, .sizes = outer, .padding = 0, .gap = 0);
            heights[f] = _cf_slot_w(ctx, _cf_top(ctx), 0);
        } else {
            wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
            wlx_scroll_panel_begin(ctx, WLX_SCROLL_AUTO_HEIGHT);
            heights[f] = wlx_pool_scroll_panels(ctx)[ctx->arena.scroll_panels.count - 1]->content_height;
        }
        wlx_layout_begin(ctx, n, WLX_VERT, .sizes = slots, .padding = 0, .gap = 0);
        if (flex_h != NULL) flex_h[f] = _cf_slot_w(ctx, _cf_top(ctx), n - 1);
        switch (first) {
        case _CF_FIRST_LABEL:   wlx_label(ctx, "a", .height = h0); break;
        case _CF_FIRST_PADDED:  wlx_label(ctx, "a", .height = h0, .padding = 4); break;
        case _CF_FIRST_DEFAULT: wlx_label(ctx, "a"); break;
        case _CF_FIRST_WIDGET:  wlx_widget(ctx); break;
        case _CF_FIRST_NESTED:
            wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
            wlx_label(ctx, "a", .height = h0);
            wlx_layout_end(ctx);
            break;
        case _CF_FIRST_PANEL:
            wlx_scroll_panel_begin(ctx, 100, .height = h0);
            wlx_label(ctx, "a");
            wlx_scroll_panel_end(ctx);
            break;
        case _CF_FIRST_SPANNING: wlx_label(ctx, "a", .height = h0, .span = 2); break;
        }
        if (fill > 0.0f) wlx_label(ctx, "b", .height = fill);
        else             wlx_widget(ctx);
        wlx_layout_end(ctx);
        if (!panel) { wlx_label(ctx, "tail"); wlx_layout_end(ctx); }
        else        { wlx_scroll_panel_end(ctx); wlx_layout_end(ctx); }
        test_frame_end(ctx);
    }
}

// A 20 px label in a 25 px slot left the rest of the slot out of the
// layout's height, so the FLEX slot beside it got 195 px of its 200 px
// label. The slot now counts its 25 px: the layout is 225 px and the FLEX
// slot holds its label, padded or not, in a CONTENT slot or an auto-height
// panel.
TEST(content_fit_short_widget_leaves_the_flex_slot_whole) {
    struct { bool panel; int first; } cases[] = {
        { false, _CF_FIRST_LABEL }, { false, _CF_FIRST_PADDED }, { true, _CF_FIRST_LABEL },
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        WLX_Context ctx;
        _cf_init(&ctx, 400, 2000);
        float h[8], flex[8];
        _cf_linear_beside(&ctx, cases[i].panel, WLX_SLOT_PX(25), cases[i].first, 20.0f, 200.0f,
                          h, flex, 8);
        for (int f = 1; f < 8; f++) {
            ASSERT_EQ_F(225.0f, h[f], 0.0f);
            if (!cases[i].panel) ASSERT_EQ_F(200.0f, flex[f], 0.0f);
        }
        wlx_context_destroy(&ctx);
    }
}

// A 30 px label in a 25 px slot, beside a plain widget that reports its
// FLEX slot, grew the layout by the label's 5 px of overflow on every
// frame, in a CONTENT slot and in an auto-height panel. The slot counts
// its 25 px, so the layout holds: 25 px with an empty FLEX slot, and the
// panel at its viewport. Beside a 200 px label the layout is 225 px, not
// 230: the overflow draws past the slot and adds nothing.
TEST(content_fit_tall_widget_in_a_px_slot_settles) {
    WLX_Context ctx;
    _cf_init(&ctx, 400, 2000);
    float h[8], flex[8];
    _cf_linear_beside(&ctx, false, WLX_SLOT_PX(25), _CF_FIRST_LABEL, 30.0f, 0.0f, h, flex, 8);
    for (int f = 1; f < 8; f++) {
        ASSERT_EQ_F(25.0f, h[f], 0.0f);
        ASSERT_EQ_F(0.0f, flex[f], 0.0f);
    }
    wlx_context_destroy(&ctx);

    _cf_init(&ctx, 400, 2000);
    _cf_linear_beside(&ctx, true, WLX_SLOT_PX(25), _CF_FIRST_LABEL, 30.0f, 0.0f, h, NULL, 8);
    for (int f = 2; f < 8; f++) ASSERT_EQ_F(h[1], h[f], 0.0f);
    wlx_context_destroy(&ctx);

    _cf_init(&ctx, 400, 2000);
    _cf_linear_beside(&ctx, false, WLX_SLOT_PX(25), _CF_FIRST_LABEL, 30.0f, 200.0f, h, flex, 8);
    for (int f = 1; f < 8; f++) {
        ASSERT_EQ_F(225.0f, h[f], 0.0f);
        ASSERT_EQ_F(200.0f, flex[f], 0.0f);
    }
    wlx_context_destroy(&ctx);
}

// A 20 px label in a 25 px slot beside a plain widget sized the layout to
// 20 px, so the slot drew 5 px past it. The layout is now its 25 px slot.
TEST(content_fit_px_slot_keeps_its_height_in_a_content_slot) {
    WLX_Context ctx;
    _cf_init(&ctx, 400, 2000);
    float h[8], flex[8];
    _cf_linear_beside(&ctx, false, WLX_SLOT_PX(25), _CF_FIRST_LABEL, 20.0f, 0.0f, h, flex, 8);
    for (int f = 1; f < 8; f++) {
        ASSERT_EQ_F(25.0f, h[f], 0.0f);
        ASSERT_EQ_F(0.0f, flex[f], 0.0f);
    }
    wlx_context_destroy(&ctx);
}

// A scroll panel 20 px tall in a 25 px slot counts the slot, as a widget
// does.
TEST(content_fit_panel_in_a_px_slot_counts_the_slot) {
    WLX_Context ctx;
    _cf_init(&ctx, 400, 2000);
    float h[8], flex[8];
    _cf_linear_beside(&ctx, false, WLX_SLOT_PX(25), _CF_FIRST_PANEL, 20.0f, 200.0f, h, flex, 8);
    for (int f = 1; f < 8; f++) {
        ASSERT_EQ_F(225.0f, h[f], 0.0f);
        ASSERT_EQ_F(200.0f, flex[f], 0.0f);
    }
    wlx_context_destroy(&ctx);
}

// What the rule leaves alone. A child that reports its slot already (a
// default-height label, a plain widget, a nested layout) reads as before.
// A percentage slot is a share of the layout's own height, so its label
// counts its own 20 px and the FLEX slot comes up short, as in a grid. A
// label over two slots counts its own 40 px: 140 px beside a 100 px label,
// not the slots' 150.
TEST(content_fit_vertical_slots_that_report_as_before) {
    int same[] = { _CF_FIRST_DEFAULT, _CF_FIRST_WIDGET, _CF_FIRST_NESTED };
    for (size_t i = 0; i < sizeof same / sizeof same[0]; i++) {
        WLX_Context ctx;
        _cf_init(&ctx, 400, 2000);
        float h[8], flex[8];
        _cf_linear_beside(&ctx, false, WLX_SLOT_PX(25), same[i], 20.0f, 200.0f, h, flex, 8);
        for (int f = 1; f < 8; f++) {
            ASSERT_EQ_F(225.0f, h[f], 0.0f);
            ASSERT_EQ_F(200.0f, flex[f], 0.0f);
        }
        wlx_context_destroy(&ctx);
    }

    WLX_Context ctx;
    _cf_init(&ctx, 400, 2000);
    float h[8], flex[8];
    _cf_linear_beside(&ctx, false, WLX_SLOT_PCT(25), _CF_FIRST_LABEL, 20.0f, 200.0f, h, flex, 8);
    for (int f = 2; f < 8; f++) {
        ASSERT_EQ_F(220.0f, h[f], 0.0f);
        ASSERT_EQ_F(165.0f, flex[f], 0.0f);
    }
    wlx_context_destroy(&ctx);

    _cf_init(&ctx, 400, 2000);
    _cf_linear_beside(&ctx, false, WLX_SLOT_PX(25), _CF_FIRST_SPANNING, 40.0f, 100.0f, h, NULL, 8);
    for (int f = 1; f < 8; f++) ASSERT_EQ_F(140.0f, h[f], 0.0f);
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
    RUN_TEST(content_fit_overcommitted_rows_settle);
    RUN_TEST(content_fit_flexible_rows_release_their_height);
    RUN_TEST(content_fit_grids_that_report_as_before);
    RUN_TEST(content_fit_overflowing_rows_are_reported);
    RUN_TEST(content_fit_short_widget_leaves_the_flex_slot_whole);
    RUN_TEST(content_fit_tall_widget_in_a_px_slot_settles);
    RUN_TEST(content_fit_px_slot_keeps_its_height_in_a_content_slot);
    RUN_TEST(content_fit_panel_in_a_px_slot_counts_the_slot);
    RUN_TEST(content_fit_vertical_slots_that_report_as_before);
}
