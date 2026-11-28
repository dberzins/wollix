// test_child_report.c - what a child reports to its parent. Each slot fetch
// records the slot it served, the span, the children placed so far, and a
// class saying what sizes that slot; the report path reads them. The
// shapes at the end pin the reports of six layouts, each with a non-zero
// gap or padding where the rule touches it.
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

static const WLX_Layout *cr_top(const WLX_Context *ctx) {
    return &wlx_pool_layouts(ctx)[ctx->arena.layouts.count - 1];
}

static float cr_slot_h(const WLX_Context *ctx, const WLX_Layout *l, size_t i) {
    const float *off = wlx_layout_offsets(ctx, l);
    return off[i + 1] - off[i] - ((i + 1 < l->count) ? l->gap : 0.0f);
}

static float cr_panel_content(const WLX_Context *ctx) {
    return wlx_pool_scroll_panels(ctx)[ctx->arena.scroll_panels.count - 1]->content_height;
}

static int cr_errors;
static void cr_count_error(const WLX_Error *e, void *user) {
    (void)e; (void)user;
    cr_errors++;
}

// The frame-1 bootstrap of a CONTENT slot (1 px) and a FILL slot beside
// others over-allocate on purpose here; their debug warnings are counted,
// not printed.
static int cr_warns;
static void cr_warn_sink(const char *file, int line, const char *msg, void *user) {
    (void)file; (void)line; (void)msg; (void)user;
    cr_warns++;
}

static void cr_init(WLX_Context *ctx, float w, float h) {
    test_ctx_init(ctx, w, h);
    wlx_dbg_init(ctx);
    ctx->dbg->warn_cb = cr_warn_sink;
}

// ============================================================================
// The class each fetch records
// ============================================================================

// One widget in each slot of a VERT layout with one slot of every kind.
// Pixels and FILL are fixed, CONTENT is the child's measure, PERCENT, FLEX
// and AUTO follow the layout; each fetch counts one more child.
TEST(child_report_linear_slot_kinds_classify) {
    WLX_Context ctx;
    cr_init(&ctx, 400, 600);
    WLX_Slot_Size sizes[] = {
        WLX_SLOT_PX(20), WLX_SLOT_FILL, WLX_SLOT_CONTENT,
        WLX_SLOT_PCT(10), WLX_SLOT_FLEX(1), WLX_SLOT_AUTO,
    };
    WLX_Slot_Class want[] = {
        WLX_SLOT_CLASS_FIXED, WLX_SLOT_CLASS_FIXED, WLX_SLOT_CLASS_CONTENT,
        WLX_SLOT_CLASS_FOLLOWS, WLX_SLOT_CLASS_FOLLOWS, WLX_SLOT_CLASS_FOLLOWS,
    };
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 6, WLX_VERT, .sizes = sizes, .gap = 4);
    ASSERT_EQ_INT(WLX_SLOT_CLASS_NONE, (int)cr_top(&ctx)->fetch_class);
    ASSERT_EQ_INT(0, (int)cr_top(&ctx)->placed);
    for (int i = 0; i < 6; i++) {
        wlx_push_id(&ctx, (WLX_Id)(i + 1));
        wlx_widget(&ctx);
        wlx_pop_id(&ctx);
        ASSERT_EQ_INT((int)want[i], (int)cr_top(&ctx)->fetch_class);
        ASSERT_EQ_INT(i, (int)cr_top(&ctx)->fetch_first);
        ASSERT_EQ_INT(1, (int)cr_top(&ctx)->fetch_span);
        ASSERT_EQ_INT(i + 1, (int)cr_top(&ctx)->placed);
    }
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// Slots with no sizes divide the layout: they follow it. A child over two
// slots is a span, one placement of two slots; an overrun fetch changes
// none of the four fields.
TEST(child_report_equal_slots_spans_and_overruns_classify) {
    WLX_Context ctx;
    cr_init(&ctx, 400, 300);
    wlx_set_error_handler(&ctx, cr_count_error, NULL);
    cr_errors = 0;
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 3, WLX_VERT, .gap = 10);
    wlx_widget(&ctx);
    ASSERT_EQ_INT(WLX_SLOT_CLASS_FOLLOWS, (int)cr_top(&ctx)->fetch_class);
    wlx_widget(&ctx, .span = 2);
    ASSERT_EQ_INT(WLX_SLOT_CLASS_SPAN, (int)cr_top(&ctx)->fetch_class);
    ASSERT_EQ_INT(1, (int)cr_top(&ctx)->fetch_first);
    ASSERT_EQ_INT(2, (int)cr_top(&ctx)->fetch_span);
    ASSERT_EQ_INT(2, (int)cr_top(&ctx)->placed);
    wlx_widget(&ctx);                                   // a fourth child: overrun
    ASSERT_EQ_INT(1, cr_errors);
    ASSERT_TRUE(cr_top(&ctx)->slot_clamped);
    ASSERT_EQ_INT(WLX_SLOT_CLASS_SPAN, (int)cr_top(&ctx)->fetch_class);
    ASSERT_EQ_INT(1, (int)cr_top(&ctx)->fetch_first);
    ASSERT_EQ_INT(2, (int)cr_top(&ctx)->fetch_span);
    ASSERT_EQ_INT(2, (int)cr_top(&ctx)->placed);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// An auto layout's slot takes the class of the size it took: the layout's
// slot size, a pixel, CONTENT or FILL auto slot are fixed; a PERCENT, FLEX
// or AUTO auto slot follows the layout.
TEST(child_report_auto_slots_classify) {
    WLX_Context ctx;
    cr_init(&ctx, 400, 600);
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin_auto(&ctx, WLX_VERT, 30, .gap = 4);
    struct { bool set; WLX_Slot_Size size; WLX_Slot_Class want; } cases[] = {
        { false, WLX_SLOT_PX(0), WLX_SLOT_CLASS_FIXED },
        { true, WLX_SLOT_PX(25), WLX_SLOT_CLASS_FIXED },
        { true, WLX_SLOT_LIT(WLX_SIZE_CONTENT, 40, 0, 0), WLX_SLOT_CLASS_FIXED },
        { true, WLX_SLOT_FILL_PCT(10), WLX_SLOT_CLASS_FIXED },
        { true, WLX_SLOT_PCT(10), WLX_SLOT_CLASS_FOLLOWS },
        { true, WLX_SLOT_FLEX(1), WLX_SLOT_CLASS_FOLLOWS },
        { false, WLX_SLOT_PX(0), WLX_SLOT_CLASS_FIXED },  // the pending kind was used up
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        if (cases[i].set) wlx_layout_auto_slot(&ctx, cases[i].size);
        wlx_push_id(&ctx, (WLX_Id)(i + 1));
        wlx_widget(&ctx);
        wlx_pop_id(&ctx);
        ASSERT_EQ_INT((int)cases[i].want, (int)cr_top(&ctx)->fetch_class);
        ASSERT_EQ_INT((int)i + 1, (int)cr_top(&ctx)->placed);
    }
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// A grid classifies by the cell's row: pixel rows and the rows of an auto
// grid are fixed, a CONTENT row is the measure, share and flexible rows and
// rows with no sizes follow the grid. A cell over two rows is a span; a
// cell over two columns only takes its row's class, with the columns as
// its span.
TEST(child_report_grid_rows_classify) {
    WLX_Context ctx;
    cr_init(&ctx, 400, 600);
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 3, WLX_VERT);

    WLX_Slot_Size rows[] = { WLX_SLOT_PX(30), WLX_SLOT_CONTENT, WLX_SLOT_PCT(20), WLX_SLOT_FLEX(1) };
    WLX_Slot_Class want[] = {
        WLX_SLOT_CLASS_FIXED, WLX_SLOT_CLASS_CONTENT, WLX_SLOT_CLASS_FOLLOWS, WLX_SLOT_CLASS_FOLLOWS,
    };
    wlx_grid_begin(&ctx, 4, 2, .row_sizes = rows);
    for (int r = 0; r < 4; r++) {
        wlx_push_id(&ctx, (WLX_Id)(r + 1));
        wlx_widget(&ctx);
        ASSERT_EQ_INT((int)want[r], (int)cr_top(&ctx)->fetch_class);
        ASSERT_EQ_INT(r * 2, (int)cr_top(&ctx)->fetch_first);
        wlx_widget(&ctx);
        wlx_pop_id(&ctx);
    }
    ASSERT_EQ_INT(8, (int)cr_top(&ctx)->placed);
    wlx_grid_end(&ctx);

    wlx_grid_begin(&ctx, 2, 2);                       // no row sizes
    wlx_grid_cell(&ctx, 0, 0, .col_span = 2);
    wlx_widget(&ctx);
    ASSERT_EQ_INT(WLX_SLOT_CLASS_FOLLOWS, (int)cr_top(&ctx)->fetch_class);
    ASSERT_EQ_INT(2, (int)cr_top(&ctx)->fetch_span);
    wlx_widget(&ctx);
    ASSERT_EQ_INT(WLX_SLOT_CLASS_FOLLOWS, (int)cr_top(&ctx)->fetch_class);
    ASSERT_EQ_INT(1, (int)cr_top(&ctx)->fetch_span);
    wlx_grid_end(&ctx);

    wlx_grid_begin_auto(&ctx, 2, 30);
    wlx_widget(&ctx);
    ASSERT_EQ_INT(WLX_SLOT_CLASS_FIXED, (int)cr_top(&ctx)->fetch_class);
    wlx_grid_cell(&ctx, 1, 0, .row_span = 2);
    wlx_widget(&ctx);
    ASSERT_EQ_INT(WLX_SLOT_CLASS_SPAN, (int)cr_top(&ctx)->fetch_class);
    ASSERT_EQ_INT(1, (int)cr_top(&ctx)->fetch_span);
    wlx_grid_end(&ctx);

    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// A CONTENT slot with a 100 px minimum, in an auto-height panel, holding
// 60 px of content: a nested layout of three 20 px slots counts the slot
// (100 px), a 60 px label its own height (60 px). Both go through the one
// contribution path; the nested layout's report says it counts a CONTENT
// slot whole.
TEST(child_report_nested_layout_counts_its_content_slot) {
    for (int nested = 1; nested >= 0; nested--) {
        WLX_Context ctx;
        cr_init(&ctx, 400, 300);
        WLX_Slot_Size slot[] = { WLX_SLOT_CONTENT_MIN(100) };
        WLX_Slot_Size px20[] = { WLX_SLOT_PX(20), WLX_SLOT_PX(20), WLX_SLOT_PX(20) };
        float h[6];
        for (int f = 0; f < 6; f++) {
            test_frame_begin(&ctx, 0, 0, false, false);
            wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
            wlx_scroll_panel_begin(&ctx, WLX_SCROLL_AUTO_HEIGHT);
            h[f] = cr_panel_content(&ctx);
            wlx_layout_begin(&ctx, 1, WLX_VERT, .sizes = slot, .padding = 0, .gap = 0);
            if (nested) {
                wlx_layout_begin(&ctx, 3, WLX_VERT, .sizes = px20, .padding = 0, .gap = 0);
                wlx_widget(&ctx);
                wlx_widget(&ctx);
                wlx_widget(&ctx);
                wlx_layout_end(&ctx);
            } else {
                wlx_label(&ctx, "a", .height = 60);
            }
            wlx_layout_end(&ctx);
            wlx_scroll_panel_end(&ctx);
            wlx_layout_end(&ctx);
            test_frame_end(&ctx);
        }
        for (int f = 2; f < 6; f++) ASSERT_EQ_F(nested ? 100.0f : 60.0f, h[f], 0.0f);
        wlx_context_destroy(&ctx);
    }
}

// ============================================================================
// The walkers read the class
// ============================================================================

// Whether a layout takes its height from its own report, asked of a
// nested VERT layout in each kind of parent slot inside an auto-height
// panel. CONTENT is its own report; a fixed slot (pixels, linear FILL, a
// pixel auto slot) is not; a share (FLEX, a FLEX auto slot, an equal grid
// row) asks its parent, here the panel, which is. A span sizes none of its
// slots. A grid cell over two columns of a CONTENT row is that row's.
// Linear FILL answered "follows", and equal grid rows and FLEX auto slots
// "fixed", before the walker read the class.
typedef enum { CRW_PX, CRW_FILL, CRW_CONTENT, CRW_FLEX, CRW_EQUAL_GRID, CRW_AUTO_FLEX,
               CRW_AUTO_PX, CRW_SPAN_FROM_CONTENT, CRW_GRID_COLUMN_SPAN, CRW_COUNT } CR_Where;

static bool cr_sized_by_own_report(CR_Where where) {
    WLX_Context ctx;
    cr_init(&ctx, 400, 300);
    bool answer = false;
    WLX_Slot_Size kinds[] = { WLX_SLOT_PX(40), WLX_SLOT_FILL, WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1) };
    WLX_Slot_Size content_rows[] = { WLX_SLOT_CONTENT, WLX_SLOT_PX(20) };
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    wlx_scroll_panel_begin(&ctx, WLX_SCROLL_AUTO_HEIGHT);
    switch (where) {
    case CRW_PX: case CRW_FILL: case CRW_CONTENT: case CRW_FLEX:
        wlx_layout_begin(&ctx, 4, WLX_VERT, .sizes = kinds, .padding = 0, .gap = 0);
        wlx_layout_begin(&ctx, 1, WLX_VERT, .pos = (int)where);
        break;
    case CRW_EQUAL_GRID:
        wlx_grid_begin(&ctx, 2, 2);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        break;
    case CRW_AUTO_FLEX: case CRW_AUTO_PX:
        wlx_layout_begin_auto(&ctx, WLX_VERT, 0, .padding = 0, .gap = 0);
        if (where == CRW_AUTO_FLEX) wlx_layout_auto_slot(&ctx, WLX_SLOT_FLEX(1));
        else                        wlx_layout_auto_slot_px(&ctx, 40);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        break;
    case CRW_SPAN_FROM_CONTENT:
        wlx_layout_begin(&ctx, 4, WLX_VERT, .sizes = kinds, .padding = 0, .gap = 0);
        wlx_layout_begin(&ctx, 1, WLX_VERT, .pos = 2, .span = 2);
        break;
    case CRW_GRID_COLUMN_SPAN:
        wlx_grid_begin(&ctx, 2, 2, .row_sizes = content_rows);
        wlx_grid_cell(&ctx, 0, 0, .col_span = 2);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        break;
    default: break;
    }
    answer = wlx_layout_sized_by_own_report(&ctx, ctx.arena.layouts.count - 1);
    wlx_widget(&ctx);
    wlx_layout_end(&ctx);
    if (where == CRW_EQUAL_GRID || where == CRW_GRID_COLUMN_SPAN) wlx_grid_end(&ctx);
    else wlx_layout_end(&ctx);
    wlx_scroll_panel_end(&ctx);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
    return answer;
}

TEST(child_report_own_report_walker_reads_the_class) {
    bool want[CRW_COUNT] = {
        [CRW_PX] = false, [CRW_FILL] = false, [CRW_CONTENT] = true, [CRW_FLEX] = true,
        [CRW_EQUAL_GRID] = true, [CRW_AUTO_FLEX] = true, [CRW_AUTO_PX] = false,
        [CRW_SPAN_FROM_CONTENT] = false, [CRW_GRID_COLUMN_SPAN] = true,
    };
    int wrong = 0;
    for (int w = 0; w < CRW_COUNT; w++) {
        if (cr_sized_by_own_report((CR_Where)w) != want[w]) {
            printf("    where %d: want %d\n", w, (int)want[w]);
            wrong++;
        }
    }
    ASSERT_EQ_INT(0, wrong);
}

// The WLX_DEBUG bounded-height walk reads the same class: a nested layout
// in a pixel auto slot inside an auto-height panel is bounded, so its FLEX
// slot draws no "FLEX in an auto-height panel" warning. Before, an auto
// layout's slots were never read and the warning fired. In a FLEX auto
// slot the layout still follows the panel and the warning stands.
TEST(child_report_debug_bounded_walk_reads_the_class) {
    for (int px = 1; px >= 0; px--) {
        WLX_Context ctx;
        cr_init(&ctx, 400, 300);
        cr_warns = 0;
        WLX_Slot_Size flex_slot[] = { WLX_SLOT_FLEX(1) };
        bool bounded = false;
        test_frame_begin(&ctx, 0, 0, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
        wlx_scroll_panel_begin(&ctx, WLX_SCROLL_AUTO_HEIGHT);
        wlx_layout_begin_auto(&ctx, WLX_VERT, 0, .padding = 0, .gap = 0);
        if (px) wlx_layout_auto_slot_px(&ctx, 40);
        else    wlx_layout_auto_slot(&ctx, WLX_SLOT_FLEX(1));
        wlx_layout_begin(&ctx, 1, WLX_VERT, .sizes = flex_slot);
        bounded = ctx.dbg->layout_shadow[ctx.arena.layouts.count - 1].vert_bounded;
        wlx_widget(&ctx);
        wlx_layout_end(&ctx);
        wlx_layout_end(&ctx);
        wlx_scroll_panel_end(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        ASSERT_EQ_INT(px, (int)bounded);
        ASSERT_EQ_INT(px ? 0 : 1, cr_warns);
        wlx_context_destroy(&ctx);
    }
}

// ============================================================================
// Six shapes and what they report
// ============================================================================

// An auto-height panel holding a VERT layout of three equal slots with a
// 10 px gap: a widget over two slots, then one more, each reporting its
// slot. The layout adds one gap between each two placed children; the gap
// inside the span is in the spanning widget's slot already. So the content
// is 300 px and rests from frame 2, as three one-slot widgets do, with or
// without the layout's 10 px padding. Counting one gap per slot consumed
// grew it by 10 px every frame.
TEST(child_report_shape_span_in_an_auto_height_panel) {
    for (int c = 0; c < 4; c++) {
        int span = (c & 1) ? 1 : 2;
        float pad = (c & 2) ? 10.0f : 0.0f;
        WLX_Context ctx;
        cr_init(&ctx, 400, 300);
        float h[8], delay[8];
        for (int f = 0; f < 8; f++) {
            test_frame_begin(&ctx, 0, 0, false, false);
            wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
            wlx_scroll_panel_begin(&ctx, WLX_SCROLL_AUTO_HEIGHT);
            h[f] = cr_panel_content(&ctx);
            wlx_layout_begin(&ctx, 3, WLX_VERT, .padding = pad, .gap = 10);
            wlx_widget(&ctx, .span = (size_t)span);
            wlx_widget(&ctx);
            if (span == 1) wlx_widget(&ctx);
            wlx_layout_end(&ctx);
            wlx_scroll_panel_end(&ctx);
            wlx_layout_end(&ctx);
            test_frame_end(&ctx);
            delay[f] = ctx.frame_delay;
        }
        for (int f = 0; f < 8; f++) {
            ASSERT_EQ_F(300.0f, h[f], 0.0f);
            if (f >= 1) ASSERT_TRUE(delay[f] < 0.0f);
        }
        wlx_context_destroy(&ctx);
    }
}

// An auto-height panel holding an auto layout: a 30 px label in a 25 px
// auto slot, then a FLEX auto slot holding a widget. The pixel auto slot
// counts as its 25 px, as a pixel slot of a fixed layout does, so the 5 px
// the label draws past it add nothing: the panel holds 300 px and rests
// from frame 2, also with a 10 px gap and padding. Counting the label's
// own 30 px grew the content by 5 px every frame.
TEST(child_report_shape_auto_px_slot_in_an_auto_height_panel) {
    for (int c = 0; c < 2; c++) {
    float sp = c ? 10.0f : 0.0f;
    WLX_Context ctx;
    cr_init(&ctx, 400, 300);
    float h[8], delay[8];
    for (int f = 0; f < 8; f++) {
        test_frame_begin(&ctx, 0, 0, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
        wlx_scroll_panel_begin(&ctx, WLX_SCROLL_AUTO_HEIGHT);
        h[f] = cr_panel_content(&ctx);
        wlx_layout_begin_auto(&ctx, WLX_VERT, 0, .padding = sp, .gap = sp);
        wlx_layout_auto_slot_px(&ctx, 25);
        wlx_label(&ctx, "a", .height = 30);
        wlx_layout_auto_slot(&ctx, WLX_SLOT_FLEX(1));
        wlx_widget(&ctx);
        wlx_layout_end(&ctx);
        wlx_scroll_panel_end(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        delay[f] = ctx.frame_delay;
    }
    for (int f = 0; f < 8; f++) {
        ASSERT_EQ_F(300.0f, h[f], 0.0f);
        if (f >= 1) ASSERT_TRUE(delay[f] < 0.0f);
    }
    wlx_context_destroy(&ctx);
    }
}

// A VERT { CONTENT, FLEX } whose CONTENT slot holds a nested VERT layout of
// three 20 px slots with a 10 px gap. The nested layout adds its own gaps
// before it reports, so the slot is the content's 80 px, or 100 px with
// the nested layout's 10 px padding. Reporting before the gaps left the
// slot at 60 px, and the sibling overlapped the last row.
TEST(child_report_shape_nested_layout_gaps_in_a_content_slot) {
    for (int c = 0; c < 2; c++) {
    float pad = c ? 10.0f : 0.0f;
    WLX_Context ctx;
    cr_init(&ctx, 400, 300);
    WLX_Slot_Size outer[] = { WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1) };
    WLX_Slot_Size px20[] = { WLX_SLOT_PX(20), WLX_SLOT_PX(20), WLX_SLOT_PX(20) };
    float h[6];
    for (int f = 0; f < 6; f++) {
        test_frame_begin(&ctx, 0, 0, false, false);
        wlx_layout_begin(&ctx, 2, WLX_VERT, .sizes = outer, .padding = 0, .gap = 0);
        h[f] = cr_slot_h(&ctx, cr_top(&ctx), 0);
        wlx_layout_begin(&ctx, 3, WLX_VERT, .sizes = px20, .padding = pad, .gap = 10);
        wlx_label(&ctx, "a");
        wlx_label(&ctx, "b");
        wlx_label(&ctx, "c");
        wlx_layout_end(&ctx);
        wlx_label(&ctx, "tail");
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
    }
    for (int f = 1; f < 6; f++) ASSERT_EQ_F(80.0f + 2.0f * pad, h[f], 0.0f);
    wlx_context_destroy(&ctx);
    }
}

// A VERT { CONTENT, FLEX } whose CONTENT slot holds a VERT layout of three
// 30 px slots: a nested layout over the first two, then a widget. The
// nested layout reports its own height over the span, as a spanning widget
// does, so the CONTENT slot reads 90 px either way, and with the nested
// layout's 10 px padding. Crediting the last slot of the span read 60 px.
TEST(child_report_shape_spanning_nested_layout) {
    for (int c = 0; c < 3; c++) {
        int nested = c < 2;
        float pad = (c == 1) ? 10.0f : 0.0f;
        WLX_Context ctx;
        cr_init(&ctx, 400, 300);
        WLX_Slot_Size outer[] = { WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1) };
        WLX_Slot_Size px30[] = { WLX_SLOT_PX(30), WLX_SLOT_PX(30), WLX_SLOT_PX(30) };
        float h[6];
        for (int f = 0; f < 6; f++) {
            test_frame_begin(&ctx, 0, 0, false, false);
            wlx_layout_begin(&ctx, 2, WLX_VERT, .sizes = outer, .padding = 0, .gap = 0);
            h[f] = cr_slot_h(&ctx, cr_top(&ctx), 0);
            wlx_layout_begin(&ctx, 3, WLX_VERT, .sizes = px30, .padding = 0, .gap = 0);
            if (nested) {
                wlx_layout_begin(&ctx, 1, WLX_VERT, .span = 2, .padding = pad, .gap = 0);
                wlx_widget(&ctx);
                wlx_layout_end(&ctx);
            } else {
                wlx_widget(&ctx, .span = 2);
            }
            wlx_widget(&ctx);
            wlx_layout_end(&ctx);
            wlx_label(&ctx, "tail");
            wlx_layout_end(&ctx);
            test_frame_end(&ctx);
        }
        for (int f = 1; f < 6; f++) ASSERT_EQ_F(90.0f, h[f], 0.0f);
        wlx_context_destroy(&ctx);
    }
}

// A VERT { CONTENT, FLEX } whose CONTENT slot holds a 100 px child with
// 10 px of slot padding: the next sibling starts at 120 px, after a label
// and after a scroll panel alike, since the panel reports as a widget
// does. Across a HORZ { CONTENT, FLEX } the same holds for a 100 px wide
// child. The panel reported its height without the padding, so its
// sibling started at 100 px and the 100 px viewport was cut to 80.
TEST(child_report_shape_scroll_panel_padding_in_a_content_slot) {
    for (int c = 0; c < 4; c++) {
        int panel = c & 1;
        bool horz = (c & 2) != 0;
        WLX_Context ctx;
        cr_init(&ctx, 400, 400);
        WLX_Slot_Size outer[] = { WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1) };
        float at[6];
        for (int f = 0; f < 6; f++) {
            test_frame_begin(&ctx, 0, 0, false, false);
            wlx_layout_begin(&ctx, 2, horz ? WLX_HORZ : WLX_VERT, .sizes = outer,
                             .padding = 0, .gap = 0);
            if (panel) {
                if (horz) wlx_scroll_panel_begin(&ctx, 50, .width = 100, .padding = 10);
                else      wlx_scroll_panel_begin(&ctx, 50, .height = 100, .padding = 10);
                wlx_label(&ctx, "x");
                wlx_scroll_panel_end(&ctx);
            } else if (horz) {
                wlx_label(&ctx, "x", .width = 100, .padding = 10);
            } else {
                wlx_label(&ctx, "x", .height = 100, .padding = 10);
            }
            wlx_widget(&ctx);
            at[f] = horz ? wlx_last_rect(&ctx).x : wlx_last_rect(&ctx).y;
            wlx_layout_end(&ctx);
            test_frame_end(&ctx);
        }
        for (int f = 1; f < 6; f++) ASSERT_EQ_F(120.0f, at[f], 0.0f);
        wlx_context_destroy(&ctx);
    }
}

// A 300 px auto-height panel holding ten 20 px labels in an auto layout of
// 40 px slots, or a VERT { FILL, PX(40) } with a 20 px label in the FILL
// slot. Both slot kinds are fixed, so each counts its slot: the auto layout
// is 400 px (510 px with a 10 px gap and padding) and the FILL layout
// 340 px, and the panel scrolls to the rows past its viewport. Counting the
// labels kept the content at 200 px and 60 px, under the viewport, and the
// rows past it (the pixel row at 300 px) could not be reached.
TEST(child_report_shape_auto_and_fill_rows_in_a_panel) {
    for (int c = 0; c < 2; c++) {
    float sp = c ? 10.0f : 0.0f;
    WLX_Context ctx;
    cr_init(&ctx, 400, 300);
    float h[6];
    for (int f = 0; f < 6; f++) {
        test_frame_begin(&ctx, 0, 0, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
        wlx_scroll_panel_begin(&ctx, WLX_SCROLL_AUTO_HEIGHT);
        h[f] = cr_panel_content(&ctx);
        wlx_layout_begin_auto(&ctx, WLX_VERT, 40, .padding = sp, .gap = sp);
        for (int i = 0; i < 10; i++) {
            wlx_push_id(&ctx, (WLX_Id)(i + 1));
            wlx_label(&ctx, "r", .height = 20);
            wlx_pop_id(&ctx);
        }
        wlx_layout_end(&ctx);
        wlx_scroll_panel_end(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
    }
    for (int f = 1; f < 6; f++) ASSERT_EQ_F(400.0f + 11.0f * sp, h[f], 0.0f);
    wlx_context_destroy(&ctx);
    }

    WLX_Context ctx;
    cr_init(&ctx, 400, 300);
    WLX_Slot_Size fill_px[] = { WLX_SLOT_FILL, WLX_SLOT_PX(40) };
    float h[6], px_y[6];
    for (int f = 0; f < 6; f++) {
        test_frame_begin(&ctx, 0, 0, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
        wlx_scroll_panel_begin(&ctx, WLX_SCROLL_AUTO_HEIGHT);
        h[f] = cr_panel_content(&ctx);
        wlx_layout_begin(&ctx, 2, WLX_VERT, .sizes = fill_px, .padding = 0, .gap = 0);
        wlx_label(&ctx, "a", .height = 20);
        wlx_widget(&ctx);
        px_y[f] = wlx_last_rect(&ctx).y;
        wlx_layout_end(&ctx);
        wlx_scroll_panel_end(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
    }
    for (int f = 1; f < 6; f++) {
        ASSERT_EQ_F(340.0f, h[f], 0.0f);
        ASSERT_EQ_F(300.0f, px_y[f], 0.0f);
    }
    wlx_context_destroy(&ctx);
}

SUITE(child_report) {
    RUN_TEST(child_report_linear_slot_kinds_classify);
    RUN_TEST(child_report_equal_slots_spans_and_overruns_classify);
    RUN_TEST(child_report_auto_slots_classify);
    RUN_TEST(child_report_grid_rows_classify);
    RUN_TEST(child_report_nested_layout_counts_its_content_slot);
    RUN_TEST(child_report_own_report_walker_reads_the_class);
    RUN_TEST(child_report_debug_bounded_walk_reads_the_class);
    RUN_TEST(child_report_shape_span_in_an_auto_height_panel);
    RUN_TEST(child_report_shape_auto_px_slot_in_an_auto_height_panel);
    RUN_TEST(child_report_shape_nested_layout_gaps_in_a_content_slot);
    RUN_TEST(child_report_shape_spanning_nested_layout);
    RUN_TEST(child_report_shape_scroll_panel_padding_in_a_content_slot);
    RUN_TEST(child_report_shape_auto_and_fill_rows_in_a_panel);
}
