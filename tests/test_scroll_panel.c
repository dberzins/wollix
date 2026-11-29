// test_scroll_panel.c - scroll panel behavior tests (offset, clamping, wheel, auto-height)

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

// Helper: run a scroll panel frame. Creates a wrapping layout, and
// opens a scroll panel. Returns the persistent state pointer.
// The caller must call `wlx_scroll_panel_end()` + `wlx_layout_end()` + `test_frame_end()`.
//
// Because `wlx_scroll_panel_begin_impl()` uses file/line for state persistence,
// we use wrapper functions so each "panel" has its own stable source location.

static void open_scroll_panel_A(WLX_Context *ctx, float content_height) {
    wlx_layout_begin(ctx, 1, WLX_VERT);
    wlx_scroll_panel_begin_impl(ctx, content_height,
        wlx_default_scroll_panel_opt(.wheel_scroll_speed = 20.0f),
        __FILE__, __LINE__);
}

static void close_scroll_panel_A(WLX_Context *ctx) {
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
}

// Helper to get the scroll state for panel A by running a neutral frame
// and inspecting the state. Since wlx_get_state_impl uses file/line,
// we match the same file/line used in open_scroll_panel_A isn't reachable
// here - instead we just run full frame sequences and observe effects.

// ============================================================================
// Scroll offset tests
// ============================================================================

TEST(scroll_initial_zero) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    // Content taller than panel -> scrollbar appears, offset starts at 0
    // Frame 1: no input, just open/close
    test_frame_begin(&ctx, 0, 0, false, false);
    open_scroll_panel_A(&ctx, 600);  // 600px content in 300px panel
    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);

    // Frame 2: open the same panel again, check the created layout's y matches panel y
    // (if scroll_offset were non-zero, content_rect.y would differ from panel_rect.y)
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_scroll_panel_begin_impl(&ctx, 600,
        wlx_default_scroll_panel_opt(.wheel_scroll_speed = 20.0f),
        __FILE__, __LINE__);

    // The content layout is the topmost layout. Its rect.y should be
    // panel.y - scroll_offset. For zero scroll, the y should be very close to 0.
    ASSERT_TRUE(ctx.arena.layouts.count > 0);
    WLX_Layout *content_layout = &wlx_pool_layouts(&ctx)[ctx.arena.layouts.count - 1];
    // scroll_offset = 0, so content rect y should equal panel rect y (approximately 0)
    ASSERT_EQ_F(content_layout->rect.y, 0.0f, 1.0f);

    wlx_scroll_panel_end(&ctx);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(scroll_wheel_down) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    // Frame 1: initialize the panel
    test_frame_begin(&ctx, 200, 150, false, false);
    open_scroll_panel_A(&ctx, 600);
    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);

    // Frame 2: scroll wheel down (negative delta = scroll down in most UIs)
    // The implementation does: scroll_offset -= wheel_delta * speed
    // So negative wheel_delta -> scroll_offset increases (scrolls down)
    test_frame_begin_ex(&ctx, 200, 150, false, false, false,
                         -2.0f, NULL, NULL, NULL);
    open_scroll_panel_A(&ctx, 600);
    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);

    // Frame 3: check that content has shifted up (content layout y < panel y)
    test_frame_begin(&ctx, 200, 150, false, false);
    open_scroll_panel_A(&ctx, 600);

    ASSERT_TRUE(ctx.arena.layouts.count > 0);
    WLX_Layout *content = &wlx_pool_layouts(&ctx)[ctx.arena.layouts.count - 1];
    // scroll_offset > 0, so content rect y < panel rect y
    ASSERT_TRUE(content->rect.y < 0.0f);

    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(scroll_wheel_up) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    // Frame 1: init
    test_frame_begin(&ctx, 200, 150, false, false);
    open_scroll_panel_A(&ctx, 600);
    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);

    // Frame 2: scroll down first
    test_frame_begin_ex(&ctx, 200, 150, false, false, false,
                         -3.0f, NULL, NULL, NULL);
    open_scroll_panel_A(&ctx, 600);
    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);

    // Frame 3: now scroll up (positive wheel_delta)
    test_frame_begin_ex(&ctx, 200, 150, false, false, false,
                         1.0f, NULL, NULL, NULL);
    open_scroll_panel_A(&ctx, 600);
    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);

    // Frame 4: check content y - should have scrolled back up partially
    test_frame_begin(&ctx, 200, 150, false, false);
    open_scroll_panel_A(&ctx, 600);

    ASSERT_TRUE(ctx.arena.layouts.count > 0);
    WLX_Layout *content = &wlx_pool_layouts(&ctx)[ctx.arena.layouts.count - 1];
    // After -3*20=60 down then +1*20=20 up -> net 40 down, so y should be ~ -40
    ASSERT_EQ_F(content->rect.y, -40.0f, 1.0f);

    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(scroll_clamp_top) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    // Frame 1: init
    test_frame_begin(&ctx, 200, 150, false, false);
    open_scroll_panel_A(&ctx, 600);
    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);

    // Frame 2: try to scroll UP from zero (positive delta)
    test_frame_begin_ex(&ctx, 200, 150, false, false, false,
                         5.0f, NULL, NULL, NULL);
    open_scroll_panel_A(&ctx, 600);
    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);

    // Frame 3: check content hasn't moved above 0
    test_frame_begin(&ctx, 200, 150, false, false);
    open_scroll_panel_A(&ctx, 600);

    ASSERT_TRUE(ctx.arena.layouts.count > 0);
    WLX_Layout *content = &wlx_pool_layouts(&ctx)[ctx.arena.layouts.count - 1];
    // scroll_offset clamped to 0, so y stays at panel y (~0)
    ASSERT_EQ_F(content->rect.y, 0.0f, 1.0f);

    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(scroll_clamp_bottom) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    // Panel is 300px tall, content is 600px -> max_scroll = 300
    // Frame 1: init
    test_frame_begin(&ctx, 200, 150, false, false);
    open_scroll_panel_A(&ctx, 600);
    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);

    // Frame 2: scroll waaaaay down (delta=-100, speed=20 -> would be 2000px)
    test_frame_begin_ex(&ctx, 200, 150, false, false, false,
                         -100.0f, NULL, NULL, NULL);
    open_scroll_panel_A(&ctx, 600);
    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);

    // Frame 3: check content clamped to max_scroll = 300
    test_frame_begin(&ctx, 200, 150, false, false);
    open_scroll_panel_A(&ctx, 600);

    ASSERT_TRUE(ctx.arena.layouts.count > 0);
    WLX_Layout *content = &wlx_pool_layouts(&ctx)[ctx.arena.layouts.count - 1];
    // max_scroll = 600 - 300 = 300 -> content y = panel_y - 300
    ASSERT_EQ_F(content->rect.y, -300.0f, 1.0f);

    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(scroll_no_scroll_when_content_fits) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    // Content shorter than panel -> no scrolling possible
    // Frame 1: init
    test_frame_begin(&ctx, 200, 150, false, false);
    open_scroll_panel_A(&ctx, 200);  // 200 < 300 panel
    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);

    // Frame 2: try scrolling
    test_frame_begin_ex(&ctx, 200, 150, false, false, false,
                         -5.0f, NULL, NULL, NULL);
    open_scroll_panel_A(&ctx, 200);
    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);

    // Frame 3: scroll should be clamped at 0 (max_scroll = 0 because content fits)
    test_frame_begin(&ctx, 200, 150, false, false);
    open_scroll_panel_A(&ctx, 200);

    ASSERT_TRUE(ctx.arena.layouts.count > 0);
    WLX_Layout *content = &wlx_pool_layouts(&ctx)[ctx.arena.layouts.count - 1];
    ASSERT_EQ_F(content->rect.y, 0.0f, 1.0f);

    close_scroll_panel_A(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(scroll_auto_height) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    // Auto-height: content_height = -1, the panel measures content size from inner layouts.
    // Frame 1: open auto-height panel, place some inner layouts to accumulate content_height
    test_frame_begin(&ctx, 200, 150, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_scroll_panel_begin_impl(&ctx, -1,
        wlx_default_scroll_panel_opt(.wheel_scroll_speed = 20.0f),
        __FILE__, __LINE__);

    // Place inner content: 5 items at auto-sized (~60px each in 300px)
    wlx_layout_begin(&ctx, 5, WLX_VERT);
    wlx_layout_end(&ctx);

    wlx_scroll_panel_end(&ctx);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: the auto-height measurement from frame 1 is now stored.
    // Just verify the panel opens without crashing (auto-height is complex
    // and the key invariant is that it doesn't crash or produce garbage).
    test_frame_begin(&ctx, 200, 150, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_scroll_panel_begin_impl(&ctx, -1,
        wlx_default_scroll_panel_opt(.wheel_scroll_speed = 20.0f),
        __FILE__, __LINE__);

    ASSERT_TRUE(ctx.arena.layouts.count > 0);

    wlx_scroll_panel_end(&ctx);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Content height double-counting regression tests (5C fix)
// ============================================================================

// Helper: open/close an auto-height scroll panel at a fixed source location
// so that the persistent state ID is the same across frames within one test.
static void open_auto_scroll(WLX_Context *ctx) {
    wlx_layout_begin(ctx, 1, WLX_VERT);
    wlx_scroll_panel_begin_impl(ctx, -1,
        wlx_default_scroll_panel_opt(), __FILE__, __LINE__);
}

static void close_auto_scroll(WLX_Context *ctx) {
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
}

// T1: Nested VERT inside a grid - content height should reflect the grid's
// row total, not the sum of every inner layout's accumulated heights.
TEST(scroll_nested_grid_no_double_count) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    // Frame 1: measure
    test_frame_begin(&ctx, 0, 0, false, false);
    open_auto_scroll(&ctx);
        WLX_Slot_Size row_sizes[] = { WLX_SLOT_PX(40) };
        wlx_grid_begin(&ctx, 1, 2, .row_sizes = row_sizes);
            wlx_layout_begin(&ctx, 2, WLX_VERT);
                wlx_widget(&ctx, .height = 15);
                wlx_widget(&ctx, .height = 15);
            wlx_layout_end(&ctx);
            wlx_widget(&ctx, .height = 30);
        wlx_grid_end(&ctx);
    close_auto_scroll(&ctx);
    test_frame_end(&ctx);

    // Frame 2: check measured height
    test_frame_begin(&ctx, 0, 0, false, false);
    open_auto_scroll(&ctx);
        WLX_Scroll_Panel_State *sp =
            wlx_pool_scroll_panels(&ctx)[ctx.arena.scroll_panels.count - 1];
        // Should be ~40px (one grid row), not inflated by inner layouts.
        ASSERT_TRUE(sp->content_height <= 60.0f);
    close_auto_scroll(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// T2: Flat VERT - basic 3-widget measurement still correct.
TEST(scroll_flat_vert_height) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    test_frame_begin(&ctx, 0, 0, false, false);
    open_auto_scroll(&ctx);
        wlx_layout_begin(&ctx, 3, WLX_VERT);
            wlx_widget(&ctx, .height = 50);
            wlx_widget(&ctx, .height = 50);
            wlx_widget(&ctx, .height = 50);
        wlx_layout_end(&ctx);
    close_auto_scroll(&ctx);
    test_frame_end(&ctx);

    test_frame_begin(&ctx, 0, 0, false, false);
    open_auto_scroll(&ctx);
        WLX_Scroll_Panel_State *sp =
            wlx_pool_scroll_panels(&ctx)[ctx.arena.scroll_panels.count - 1];
        // 3 * 50 = 150px
        ASSERT_EQ_F(sp->content_height, 150.0f, 5.0f);
    close_auto_scroll(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// T3: Nested VERT-in-VERT - inner content propagates correctly.
TEST(scroll_nested_vert_propagation) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    test_frame_begin(&ctx, 0, 0, false, false);
    open_auto_scroll(&ctx);
        wlx_layout_begin(&ctx, 2, WLX_VERT);
            wlx_layout_begin(&ctx, 2, WLX_VERT);
                wlx_widget(&ctx, .height = 30);
                wlx_widget(&ctx, .height = 30);
            wlx_layout_end(&ctx);
            wlx_widget(&ctx, .height = 40);
        wlx_layout_end(&ctx);
    close_auto_scroll(&ctx);
    test_frame_end(&ctx);

    test_frame_begin(&ctx, 0, 0, false, false);
    open_auto_scroll(&ctx);
        WLX_Scroll_Panel_State *sp =
            wlx_pool_scroll_panels(&ctx)[ctx.arena.scroll_panels.count - 1];
        // Inner: 30+30=60, Outer: 60+40=100 (plus padding from inner layout)
        ASSERT_TRUE(sp->content_height >= 95.0f && sp->content_height <= 115.0f);
    close_auto_scroll(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// T4: HORZ layout - max semantics for height.
TEST(scroll_horz_layout_max_height) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    test_frame_begin(&ctx, 0, 0, false, false);
    open_auto_scroll(&ctx);
        wlx_layout_begin(&ctx, 2, WLX_HORZ);
            wlx_widget(&ctx, .height = 60);
            wlx_widget(&ctx, .height = 80);
        wlx_layout_end(&ctx);
    close_auto_scroll(&ctx);
    test_frame_end(&ctx);

    test_frame_begin(&ctx, 0, 0, false, false);
    open_auto_scroll(&ctx);
        WLX_Scroll_Panel_State *sp =
            wlx_pool_scroll_panels(&ctx)[ctx.arena.scroll_panels.count - 1];
        // HORZ: max(60, 80) = 80
        ASSERT_EQ_F(sp->content_height, 80.0f, 5.0f);
    close_auto_scroll(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Transparent background: the no-fill flag keeps a zero back_color so the
// container shows through; the default still resolves to the theme background.
// ============================================================================

TEST(scroll_transparent_background_keeps_zero_fill) {
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &wlx_theme_dark;

    test_frame_begin(&ctx, 0, 0, false, false);
    // Default: a zero back_color resolves to the theme background (opaque fill).
    WLX_Scroll_Panel_Opt opaque = wlx_default_scroll_panel_opt();
    wlx_resolve_opt_scroll_panel(&ctx, &opaque);
    ASSERT_FALSE(wlx_color_is_zero(opaque.back_color));

    // Transparent: the zero back_color is left zero, so wlx_draw_box draws no fill.
    WLX_Scroll_Panel_Opt clear = wlx_default_scroll_panel_opt(.transparent_background = true);
    wlx_resolve_opt_scroll_panel(&ctx, &clear);
    ASSERT_TRUE(wlx_color_is_zero(clear.back_color));
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Scrollbar thumb drag
// ============================================================================

// One frame: a scroll panel filling a 400x300 window over 900 px of content
// (one button), optionally under an overlay button. Its bar is 10 px at
// x 390..400; at offset 0 the thumb spans y 0..100, the track left over is
// 200 px and the scroll range 600.
static void sp_thumb_frame(WLX_Context *ctx, const WLX_Rect *overlay,
                           int mx, int my, bool down, bool clicked) {
    test_frame_begin(ctx, mx, my, down, clicked);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    wlx_scroll_panel_begin(ctx, 900, .padding = 0, .scrollbar_width = 10);
    wlx_button(ctx, "content");
    wlx_scroll_panel_end(ctx);
    if (overlay != NULL) {
        wlx_overlay_begin(ctx, 1, *overlay);
        wlx_button(ctx, "over");
        wlx_overlay_end(ctx);
    }
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

static WLX_Scroll_Panel_State *sp_thumb_state(WLX_Context *ctx) {
    for (size_t i = 0; i < ctx->states.capacity; i++) {
        WLX_State_Map_Slot *slot = &ctx->states.slots[i];
        if (slot->id != 0 && slot->data_size == sizeof(WLX_Scroll_Panel_State))
            return (WLX_Scroll_Panel_State *)slot->data;
    }
    return NULL;
}

// The panel's thumb drags through its interaction query: the drag holds the
// pointer (nothing else hovers while it is held), the pointer maps over the
// track left over onto the scroll range, the end of the track is the end of
// the content, a release returns the gesture to zero, and an overlay over
// the thumb owns the press.
TEST(scroll_thumb_drag_maps_holds_the_pointer_and_yields_to_an_overlay) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    sp_thumb_frame(&ctx, NULL, 200, 150, false, false);
    sp_thumb_frame(&ctx, NULL, 200, 150, false, false);
    WLX_Scroll_Panel_State *st = sp_thumb_state(&ctx);
    ASSERT_TRUE(st != NULL);

    // Press 50 px into the thumb, then move 100 px down and over the
    // content button: the thumb moves 100 of 200 px, half the range.
    sp_thumb_frame(&ctx, NULL, 395, 50, true, true);
    ASSERT_TRUE(st->vbar.active);
    ASSERT_EQ_F(50.0f, st->vbar.offset, 0.0f);
    sp_thumb_frame(&ctx, NULL, 200, 150, true, false);
    ASSERT_EQ_F(300.0f, st->scroll_offset, 0.001f);
    ASSERT_TRUE(ctx.interaction.active_id != 0);
    ASSERT_TRUE(ctx.interaction.hot_id == 0
                || ctx.interaction.hot_id == ctx.interaction.active_id);

    // Far past the track end: the end of the content.
    sp_thumb_frame(&ctx, NULL, 200, 1000, true, false);
    ASSERT_EQ_F(600.0f, st->scroll_offset, 0.001f);
    sp_thumb_frame(&ctx, NULL, 200, 1000, false, false);
    ASSERT_FALSE(st->vbar.active);
    ASSERT_EQ_F(0.0f, st->vbar.offset, 0.0f);
    ASSERT_EQ_F(600.0f, st->scroll_offset, 0.001f);
    wlx_context_destroy(&ctx);

    // An overlay button over the bar strip: the press is the overlay's.
    WLX_Rect strip = { 380, 0, 20, 300 };
    test_ctx_init(&ctx, 400, 300);
    sp_thumb_frame(&ctx, &strip, 200, 150, false, false);
    sp_thumb_frame(&ctx, &strip, 395, 50, true, true);
    st = sp_thumb_state(&ctx);
    ASSERT_TRUE(st != NULL);
    ASSERT_FALSE(st->vbar.active);
    sp_thumb_frame(&ctx, &strip, 395, 150, true, false);
    ASSERT_EQ_F(0.0f, st->scroll_offset, 0.0f);
    sp_thumb_frame(&ctx, &strip, 395, 150, false, false);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Suite
// ============================================================================

// The shared thumb rect helper: proportional over modest content, floored
// at WLX_SCROLLBAR_MIN_THUMB over long content, and in both cases the
// position maps the scroll range onto the leftover track so the track end
// means the content end (the exact inverse of the drag mapping).
TEST(scroll_thumb_rect_floors_and_maps_to_track_end) {
    WLX_Rect track = { 0, 0, 100, 300 };

    // Half the content shows: the thumb is half the track, at the
    // scroll's share of the leftover track.
    WLX_Rect mid = wlx_scrollbar_rect(track, 600.0f, 150.0f, 10.0f);
    ASSERT_EQ_F(mid.x, 90.0f, 0.001f);
    ASSERT_EQ_F(mid.y, 75.0f, 0.001f);
    ASSERT_EQ_F(mid.w, 10.0f, 0.001f);
    ASSERT_EQ_F(mid.h, 150.0f, 0.001f);

    // Long content: the proportional thumb (0.15px) floors, and at the
    // scroll limit it ends exactly at the track end.
    WLX_Rect top = wlx_scrollbar_rect(track, 600000.0f, 0.0f, 10.0f);
    ASSERT_EQ_F(top.y, 0.0f, 0.001f);
    ASSERT_EQ_F(top.h, WLX_SCROLLBAR_MIN_THUMB, 0.001f);
    WLX_Rect end = wlx_scrollbar_rect(track, 600000.0f, 600000.0f - 300.0f, 10.0f);
    ASSERT_EQ_F(end.h, WLX_SCROLLBAR_MIN_THUMB, 0.001f);
    ASSERT_EQ_F(end.y + end.h, 300.0f, 0.01f);

    // A track shorter than the floor: the thumb fills it.
    WLX_Rect tiny = wlx_scrollbar_rect((WLX_Rect){ 0, 0, 100, 12 }, 1000.0f, 0.0f, 10.0f);
    ASSERT_EQ_F(tiny.y, 0.0f, 0.001f);
    ASSERT_EQ_F(tiny.h, 12.0f, 0.001f);
}

#ifdef WLX_DEBUG
static int sp_warns;
static void sp_warn_cb(const char *file, int line, const char *msg, void *user) {
    (void)file; (void)line; (void)msg; (void)user;
    sp_warns++;
}
static void sp_quiet(const WLX_Error *e, void *user) { (void)e; (void)user; }

// A frame that leaves an auto-height scroll panel open (its wlx_end reports
// that) does not carry the panel into the next frame: the next frame's
// root layout is bounded, so its FLEX slots raise no auto-height warning.
TEST(scroll_unended_auto_height_is_not_tracked_next_frame) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    wlx_set_error_handler(&ctx, sp_quiet, NULL);
    wlx_dbg_init(&ctx);
    ctx.dbg->warn_cb = sp_warn_cb;
    ctx.dbg->warn_user_data = NULL;

    test_frame_begin(&ctx, 200, 150, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_scroll_panel_begin_impl(&ctx, -1,
        wlx_default_scroll_panel_opt(.wheel_scroll_speed = 20.0f),
        __FILE__, __LINE__);
    ASSERT_TRUE(ctx.auto_scroll.panel_id != 0);
    wlx_end(&ctx);                                    // the panel is left open

    sp_warns = 0;
    test_frame_begin(&ctx, 200, 150, false, false);
    ASSERT_EQ_ID(0, ctx.auto_scroll.panel_id);
    wlx_layout_begin(&ctx, 2, WLX_VERT,
        .sizes = (WLX_Slot_Size[]){ WLX_SLOT_FLEX(1), WLX_SLOT_FLEX(1) });
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    ASSERT_EQ_INT(0, sp_warns);
    wlx_context_destroy(&ctx);
}
#endif // WLX_DEBUG

SUITE(scroll_panel) {
    RUN_TEST(scroll_thumb_rect_floors_and_maps_to_track_end);
    RUN_TEST(scroll_thumb_drag_maps_holds_the_pointer_and_yields_to_an_overlay);
    RUN_TEST(scroll_transparent_background_keeps_zero_fill);
    RUN_TEST(scroll_initial_zero);
    RUN_TEST(scroll_wheel_down);
    RUN_TEST(scroll_wheel_up);
    RUN_TEST(scroll_clamp_top);
    RUN_TEST(scroll_clamp_bottom);
    RUN_TEST(scroll_no_scroll_when_content_fits);
    RUN_TEST(scroll_auto_height);
    RUN_TEST(scroll_nested_grid_no_double_count);
    RUN_TEST(scroll_flat_vert_height);
    RUN_TEST(scroll_nested_vert_propagation);
    RUN_TEST(scroll_horz_layout_max_height);
#ifdef WLX_DEBUG
    RUN_TEST(scroll_unended_auto_height_is_not_tracked_next_frame);
#endif
}
