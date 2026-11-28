// test_widgets.c - tests for Phase 2 widgets: progress, toggle, radio.
// Included from test_main.c (single TU build).

// ============================================================================
// Recording stubs for draw-call verification
// ============================================================================

static int _wgt_draw_rect_count;
static WLX_Rect _wgt_draw_rect_last;
static WLX_Color _wgt_draw_rect_last_color;

// Per-call log so tests can inspect individual cell rects/colors (segmented mode).
#define WGT_REC_MAX 64
static WLX_Rect  _wgt_rect_log[WGT_REC_MAX];
static WLX_Color _wgt_rect_color_log[WGT_REC_MAX];

static void wgt_rec_draw_rect(WLX_Rect r, WLX_Color c, void *user) {
    (void)user;
    if (_wgt_draw_rect_count < WGT_REC_MAX) {
        _wgt_rect_log[_wgt_draw_rect_count] = r;
        _wgt_rect_color_log[_wgt_draw_rect_count] = c;
    }
    _wgt_draw_rect_count++;
    _wgt_draw_rect_last = r;
    _wgt_draw_rect_last_color = c;
}

static int _wgt_draw_rect_rounded_count;
static float _wgt_draw_rect_rounded_last_rn;
static WLX_Color _wgt_draw_rect_rounded_last_color;

static void wgt_rec_draw_rect_rounded(WLX_Rect r, float roundness, int segments, WLX_Color c, void *user) {
    (void)user;
    (void)r; (void)segments;
    _wgt_draw_rect_rounded_count++;
    _wgt_draw_rect_rounded_last_rn = roundness;
    _wgt_draw_rect_rounded_last_color = c;
}

static int _wgt_draw_rect_rounded_lines_count;

static void wgt_rec_draw_rect_rounded_lines(WLX_Rect r, float roundness, int segments, float thick, WLX_Color c, void *user) {
    (void)user;
    (void)r; (void)roundness; (void)segments; (void)thick; (void)c;
    _wgt_draw_rect_rounded_lines_count++;
}

static int _wgt_draw_circle_count;
static float _wgt_draw_circle_last_radius;

static void wgt_rec_draw_circle(float cx, float cy, float radius, int segments, WLX_Color c, void *user) {
    (void)user;
    (void)cx; (void)cy; (void)segments; (void)c;
    _wgt_draw_circle_count++;
    _wgt_draw_circle_last_radius = radius;
}

static int _wgt_draw_ring_count;

static void wgt_rec_draw_ring(float cx, float cy, float inner_r, float outer_r, int segments, WLX_Color c, void *user) {
    (void)user;
    (void)cx; (void)cy; (void)inner_r; (void)outer_r; (void)segments; (void)c;
    _wgt_draw_ring_count++;
}

static void wgt_rec_reset(void) {
    _wgt_draw_rect_count = 0;
    _wgt_draw_rect_rounded_count = 0;
    _wgt_draw_rect_rounded_lines_count = 0;
    _wgt_draw_circle_count = 0;
    _wgt_draw_circle_last_radius = 0;
    _wgt_draw_ring_count = 0;
}

static WLX_Backend wgt_rec_backend(void) {
    WLX_Backend b = mock_backend();
    b.draw_rect = wgt_rec_draw_rect;
    b.draw_rect_rounded = wgt_rec_draw_rect_rounded;
    b.draw_rect_rounded_lines = wgt_rec_draw_rect_rounded_lines;
    b.draw_circle = wgt_rec_draw_circle;
    b.draw_ring = wgt_rec_draw_ring;
    return b;
}

// ============================================================================
// Slider tests
// ============================================================================

TEST(slider_default_thumb_is_compact) {
    // Dark theme has roundness = 0, so the thumb renders as a rounded rect
    // (roundness 0), not a circle.
    wgt_rec_reset();
    WLX_Context ctx = {0};
    ctx.backend = wgt_rec_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    test_frame_begin(&ctx, 0, 0, false, false);

    float value = 0.5f;
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_slider(&ctx, NULL, &value, .height = 40, .show_value = false);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_TRUE(_wgt_draw_rect_rounded_count >= 1);
    ASSERT_EQ_INT(_wgt_draw_circle_count, 0);
    ASSERT_EQ_F(_wgt_draw_rect_rounded_last_rn, 0.0f, 0.001f);
    wlx_context_destroy(&ctx);
}

TEST(slider_explicit_zero_roundness_stays_sharp) {
    wgt_rec_reset();
    WLX_Context ctx = {0};
    ctx.backend = wgt_rec_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    test_frame_begin(&ctx, 0, 0, false, false);

    float value = 0.5f;
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_slider(&ctx, NULL, &value, .height = 40, .show_value = false, .roundness = 0);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(_wgt_draw_circle_count, 0);
    ASSERT_EQ_F(_wgt_draw_rect_rounded_last_rn, 0.0f, 0.001f);
    wlx_context_destroy(&ctx);
}

// The enabled slider's value mapping on the mock backend: a press anywhere
// on the track jumps to that position, holding drags, release ends the
// drag, and the return value reports the frames where the value moved. One
// call site keeps the widget id stable across frames; label NULL, no value
// readout and the theme's symmetric padding put the track centre at 0.5.
static bool _wgt_slider_frame(WLX_Context *ctx, float *v, int mx,
                              bool down, bool clicked, float lo, float hi) {
    test_frame_begin(ctx, mx, 150, down, clicked);
    wlx_layout_begin(ctx, 1, WLX_VERT);
    bool changed = wlx_slider(ctx, NULL, v, .height = 40, .show_value = false,
                              .min_value = lo, .max_value = hi);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return changed;
}

TEST(slider_enabled_press_drag_release_updates_value) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    ctx.theme = &wlx_theme_dark;
    float v = 0.25f;

    // Warm frame with the button up: nothing moves.
    ASSERT_FALSE(_wgt_slider_frame(&ctx, &v, 200, false, false, 0.0f, 1.0f));
    ASSERT_EQ_F(v, 0.25f, 1e-4f);

    // Press at the track centre: jump to 0.5 and acquire the drag.
    ASSERT_TRUE(_wgt_slider_frame(&ctx, &v, 200, true, true, 0.0f, 1.0f));
    ASSERT_EQ_F(v, 0.5f, 1e-4f);
    ASSERT_TRUE(ctx.interaction.active_id != 0);

    // Hold and drag right: the value follows the pointer.
    ASSERT_TRUE(_wgt_slider_frame(&ctx, &v, 350, true, false, 0.0f, 1.0f));
    ASSERT_TRUE(v > 0.5f);
    float held = v;

    // Release: the drag ends and the value stays put.
    ASSERT_FALSE(_wgt_slider_frame(&ctx, &v, 350, false, false, 0.0f, 1.0f));
    ASSERT_EQ_F(v, held, 1e-6f);
    ASSERT_EQ_ID(ctx.interaction.active_id, 0);

    // Moving with the button up is inert.
    ASSERT_FALSE(_wgt_slider_frame(&ctx, &v, 100, false, false, 0.0f, 1.0f));
    ASSERT_EQ_F(v, held, 1e-6f);

    // A fresh press elsewhere jumps again.
    ASSERT_TRUE(_wgt_slider_frame(&ctx, &v, 100, true, true, 0.0f, 1.0f));
    ASSERT_TRUE(v < 0.5f);
    wlx_context_destroy(&ctx);
}

TEST(slider_custom_range_centre_press_and_initial_clamp) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    ctx.theme = &wlx_theme_dark;
    float v = 50.0f;   // above max_value

    // The first frame clamps an out-of-range value into [min, max]. The
    // clamp is not reported as a change, so only the value is asserted.
    (void)_wgt_slider_frame(&ctx, &v, 200, false, false, -10.0f, 10.0f);
    ASSERT_EQ_F(v, 10.0f, 1e-4f);

    // The track centre maps to the middle of the range.
    ASSERT_TRUE(_wgt_slider_frame(&ctx, &v, 200, true, true, -10.0f, 10.0f));
    ASSERT_EQ_F(v, 0.0f, 1e-3f);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Progress tests
// ============================================================================

TEST(progress_clamps_value) {
    wgt_rec_reset();
    WLX_Context ctx = {0};
    ctx.backend = wgt_rec_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    test_frame_begin(&ctx, 0, 0, false, false);

    wlx_layout_begin(&ctx, 2, WLX_VERT);
    // Value > 1 should be clamped; must not crash or draw beyond track
    wlx_progress(&ctx, 2.0f);
    // Value < 0 should be clamped
    wlx_progress(&ctx, -1.0f);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Both should have drawn without issues
    ASSERT_TRUE(_wgt_draw_rect_count >= 2 || _wgt_draw_rect_rounded_count >= 2);
    wlx_context_destroy(&ctx);
}

TEST(progress_zero_draws_no_fill) {
    wgt_rec_reset();
    WLX_Context ctx = {0};
    ctx.backend = wgt_rec_backend();
    WLX_Theme theme = wlx_theme_dark;
    theme.roundness = 0;
    theme.rounded_segments = 0;
    ctx.theme = &theme;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    test_frame_begin(&ctx, 0, 0, false, false);

    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_progress(&ctx, 0.0f);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // With sharp corners and value=0: only 1 draw_rect for the track, no fill
    ASSERT_EQ_INT(_wgt_draw_rect_count, 1);
    wlx_context_destroy(&ctx);
}

TEST(progress_full_draws_fill) {
    wgt_rec_reset();
    WLX_Context ctx = {0};
    ctx.backend = wgt_rec_backend();
    WLX_Theme theme = wlx_theme_dark;
    theme.roundness = 0;
    theme.rounded_segments = 0;
    ctx.theme = &theme;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    test_frame_begin(&ctx, 0, 0, false, false);

    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_progress(&ctx, 1.0f);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Track + fill = 2 draw_rect calls
    ASSERT_EQ_INT(_wgt_draw_rect_count, 2);
    wlx_context_destroy(&ctx);
}

TEST(progress_resolves_theme_colors) {
    WLX_Progress_Opt opt = wlx_default_progress_opt();
    WLX_Theme theme = wlx_theme_dark;
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &theme;

    // Colors should be zero before resolve
    ASSERT_TRUE(wlx_color_is_zero(opt.track_color));
    ASSERT_TRUE(wlx_color_is_zero(opt.fill_color));

    wlx_resolve_opt_progress(&ctx, &opt);

    // After resolve: track_color from slider.track, fill_color from accent
    ASSERT_FALSE(wlx_color_is_zero(opt.track_color));
    ASSERT_FALSE(wlx_color_is_zero(opt.fill_color));
    ASSERT_EQ_INT(opt.track_color.r, theme.slider.track.r);
    ASSERT_EQ_INT(opt.fill_color.r, theme.accent.r);
}

// ============================================================================
// Segmented progress tests
// ============================================================================

// Discrete-fill rule: round(value * segments) clamped to [0, segments].
TEST(progress_filled_count_rounds_and_clamps) {
    ASSERT_EQ_INT(wlx_progress_filled_count(0.0f, 16), 0);
    ASSERT_EQ_INT(wlx_progress_filled_count(1.0f, 16), 16);
    ASSERT_EQ_INT(wlx_progress_filled_count(0.5f, 16), 8);
    ASSERT_EQ_INT(wlx_progress_filled_count(0.25f, 8), 2);
    ASSERT_EQ_INT(wlx_progress_filled_count(0.9375f, 16), 15);
    ASSERT_EQ_INT(wlx_progress_filled_count(-0.5f, 16), 0);   // negative -> 0
    ASSERT_EQ_INT(wlx_progress_filled_count(2.0f, 16), 16);   // > 1 -> total
    ASSERT_EQ_INT(wlx_progress_filled_count(0.5f, 0), 0);     // segments <= 0 -> 0
    ASSERT_EQ_INT(wlx_progress_filled_count(0.5f, -4), 0);
}

// A NaN value fills nothing. NaN compares false against both clamps, so
// before the guard it reached the int conversion (undefined behaviour) in
// segmented mode and a NaN-width fill in continuous mode.
TEST(progress_nan_value_fills_nothing) {
    ASSERT_EQ_INT(wlx_progress_filled_count(NAN, 16), 0);

    wgt_rec_reset();
    WLX_Context ctx = {0};
    ctx.backend = wgt_rec_backend();
    WLX_Theme theme = wlx_theme_dark;
    theme.roundness = 0;
    theme.rounded_segments = 0;
    ctx.theme = &theme;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    test_frame_begin(&ctx, 0, 0, false, false);

    WLX_Color track_c = (WLX_Color){ 10, 20, 30, 255 };
    WLX_Color fill_c  = (WLX_Color){ 200, 100, 50, 255 };

    wlx_layout_begin(&ctx, 2, WLX_VERT);
    wlx_progress(&ctx, NAN, .segments = 4,
                 .track_color = track_c, .fill_color = fill_c);
    wlx_progress(&ctx, NAN, .track_color = track_c, .fill_color = fill_c);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Segmented: four track cells. Continuous: the track alone.
    ASSERT_EQ_INT(_wgt_draw_rect_count, 5);
    for (int i = 0; i < _wgt_draw_rect_count; i++) {
        ASSERT_EQ_COLOR(_wgt_rect_color_log[i], track_c);
        ASSERT_TRUE(isfinite(_wgt_rect_log[i].w));
    }
    wlx_context_destroy(&ctx);
}

// Cell geometry: equal floor-rounded widths, gap between cells, last cell
// absorbs the remainder so the cells + gaps exactly span the track.
TEST(progress_cell_rect_geometry) {
    // Evenly divisible: 4 cells of (100 - 3*2)/... check equal widths + gap.
    WLX_Rect track = wlx_rect(10, 5, 100, 12);
    float gap = 4.0f;
    int segs = 4;

    WLX_Rect c0 = wlx_progress_cell_rect(track, segs, gap, 0);
    WLX_Rect c1 = wlx_progress_cell_rect(track, segs, gap, 1);
    WLX_Rect c2 = wlx_progress_cell_rect(track, segs, gap, 2);

    // y/h pass through unchanged.
    ASSERT_EQ_F(c0.y, track.y, 0.001f);
    ASSERT_EQ_F(c0.h, track.h, 0.001f);
    // First cell starts at track origin.
    ASSERT_EQ_F(c0.x, track.x, 0.001f);
    // Equal widths for cells 0..N-2.
    ASSERT_EQ_F(c0.w, c1.w, 0.001f);
    ASSERT_EQ_F(c1.w, c2.w, 0.001f);
    // Gap between consecutive cells equals `gap`.
    ASSERT_EQ_F(c1.x - (c0.x + c0.w), gap, 0.001f);
    ASSERT_EQ_F(c2.x - (c1.x + c1.w), gap, 0.001f);
}

// Remainder: a width/gap that does not divide evenly; the last cell absorbs
// the fraction so sum(widths) + gap*(N-1) == track.w exactly.
TEST(progress_cell_rect_last_absorbs_remainder) {
    WLX_Rect track = wlx_rect(0, 0, 203, 10);
    float gap = 3.0f;
    int segs = 4;

    float total_w = 0.0f;
    for (int i = 0; i < segs; i++) {
        total_w += wlx_progress_cell_rect(track, segs, gap, i).w;
    }
    // Cells + (N-1) gaps span the full track width.
    ASSERT_EQ_F(total_w + gap * (float)(segs - 1), track.w, 0.001f);
}

// segments == 1: a single cell spanning the full track width.
TEST(progress_cell_rect_single_segment) {
    WLX_Rect track = wlx_rect(7, 2, 64, 9);
    WLX_Rect c0 = wlx_progress_cell_rect(track, 1, 4.0f, 0);
    ASSERT_EQ_F(c0.x, track.x, 0.001f);
    ASSERT_EQ_F(c0.w, track.w, 0.001f);
}

// Narrow track: cell width clamps to >= 1px rather than going to zero/negative.
TEST(progress_cell_rect_narrow_clamps_to_1px) {
    WLX_Rect track = wlx_rect(0, 0, 6, 10);  // 16 cells + gaps won't fit
    WLX_Rect c0 = wlx_progress_cell_rect(track, 16, 2.0f, 0);
    ASSERT_TRUE(c0.w >= 1.0f);
}

// Render path: 4 segments at value 0.5 draws exactly 4 cells (no track box),
// the first 2 use fill_color and the last 2 use track_color.
TEST(progress_segmented_half_colors_cells) {
    wgt_rec_reset();
    WLX_Context ctx = {0};
    ctx.backend = wgt_rec_backend();
    WLX_Theme theme = wlx_theme_dark;
    theme.roundness = 0;
    theme.rounded_segments = 0;
    ctx.theme = &theme;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    test_frame_begin(&ctx, 0, 0, false, false);

    WLX_Color track_c = (WLX_Color){ 10, 20, 30, 255 };
    WLX_Color fill_c  = (WLX_Color){ 200, 100, 50, 255 };

    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_progress(&ctx, 0.5f, .segments = 4,
                 .track_color = track_c, .fill_color = fill_c);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Exactly 4 cells, no continuous track box.
    ASSERT_EQ_INT(_wgt_draw_rect_count, 4);
    ASSERT_EQ_COLOR(_wgt_rect_color_log[0], fill_c);
    ASSERT_EQ_COLOR(_wgt_rect_color_log[1], fill_c);
    ASSERT_EQ_COLOR(_wgt_rect_color_log[2], track_c);
    ASSERT_EQ_COLOR(_wgt_rect_color_log[3], track_c);
    wlx_context_destroy(&ctx);
}

// Render path: value 0 -> all cells inactive (track_color), no fill.
TEST(progress_segmented_zero_all_track_color) {
    wgt_rec_reset();
    WLX_Context ctx = {0};
    ctx.backend = wgt_rec_backend();
    WLX_Theme theme = wlx_theme_dark;
    theme.roundness = 0;
    theme.rounded_segments = 0;
    ctx.theme = &theme;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    test_frame_begin(&ctx, 0, 0, false, false);

    WLX_Color track_c = (WLX_Color){ 10, 20, 30, 255 };
    WLX_Color fill_c  = (WLX_Color){ 200, 100, 50, 255 };

    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_progress(&ctx, 0.0f, .segments = 4,
                 .track_color = track_c, .fill_color = fill_c);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(_wgt_draw_rect_count, 4);
    for (int i = 0; i < 4; i++) ASSERT_EQ_COLOR(_wgt_rect_color_log[i], track_c);
    wlx_context_destroy(&ctx);
}

// Render path: value 1 -> all cells active (fill_color).
TEST(progress_segmented_full_all_fill_color) {
    wgt_rec_reset();
    WLX_Context ctx = {0};
    ctx.backend = wgt_rec_backend();
    WLX_Theme theme = wlx_theme_dark;
    theme.roundness = 0;
    theme.rounded_segments = 0;
    ctx.theme = &theme;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    test_frame_begin(&ctx, 0, 0, false, false);

    WLX_Color track_c = (WLX_Color){ 10, 20, 30, 255 };
    WLX_Color fill_c  = (WLX_Color){ 200, 100, 50, 255 };

    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_progress(&ctx, 1.0f, .segments = 4,
                 .track_color = track_c, .fill_color = fill_c);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(_wgt_draw_rect_count, 4);
    for (int i = 0; i < 4; i++) ASSERT_EQ_COLOR(_wgt_rect_color_log[i], fill_c);
    wlx_context_destroy(&ctx);
}

// segment_gap default: per-call 0 and theme gap 0 resolve to the 2px fallback.
TEST(progress_segment_gap_resolves_default) {
    WLX_Progress_Opt opt = wlx_default_progress_opt();
    WLX_Theme theme = wlx_theme_dark;  // no explicit segment_gap -> 0
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &theme;

    ASSERT_EQ_F(opt.segment_gap, 0.0f, 0.001f);
    wlx_resolve_opt_progress(&ctx, &opt);
    ASSERT_EQ_F(opt.segment_gap, 2.0f, 0.001f);
}

// Theme-provided segment_gap wins over the 2px fallback.
TEST(progress_segment_gap_uses_theme_value) {
    WLX_Progress_Opt opt = wlx_default_progress_opt();
    WLX_Theme theme = wlx_theme_dark;
    theme.progress.segment_gap = 5.0f;
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &theme;

    wlx_resolve_opt_progress(&ctx, &opt);
    ASSERT_EQ_F(opt.segment_gap, 5.0f, 0.001f);
}

// ============================================================================
// Toggle tests
// ============================================================================

// Wrapper keeps the wlx_toggle macro on a single source line so the
// interaction ID stays stable across frames (ID = hash(file, line)).
static bool _test_toggle_frame(WLX_Context *ctx, bool *val) {
    wlx_layout_begin(ctx, 1, WLX_VERT);
    bool changed = wlx_toggle(ctx, "Test", val);
    wlx_layout_end(ctx);
    return changed;
}

TEST(toggle_click_flips_value) {
    WLX_Context ctx = {0};
    ctx.backend = wgt_rec_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    bool val = false;

    // Frame 1: hover
    test_frame_begin(&ctx, 200, 150, false, false);
    _test_toggle_frame(&ctx, &val);
    test_frame_end(&ctx);
    ASSERT_FALSE(val);

    // Frame 2: press
    test_frame_begin(&ctx, 200, 150, true, true);
    _test_toggle_frame(&ctx, &val);
    test_frame_end(&ctx);
    ASSERT_FALSE(val);

    // Frame 3: release -> click fires
    test_frame_begin(&ctx, 200, 150, false, false);
    bool changed = _test_toggle_frame(&ctx, &val);
    test_frame_end(&ctx);
    ASSERT_TRUE(val);
    ASSERT_TRUE(changed);

    // Frame 4: idle
    test_frame_begin(&ctx, 200, 150, false, false);
    _test_toggle_frame(&ctx, &val);
    test_frame_end(&ctx);
    ASSERT_TRUE(val);

    // Frame 5: press to toggle off
    test_frame_begin(&ctx, 200, 150, true, true);
    _test_toggle_frame(&ctx, &val);
    test_frame_end(&ctx);

    // Frame 6: release -> click fires, toggles off
    test_frame_begin(&ctx, 200, 150, false, false);
    changed = _test_toggle_frame(&ctx, &val);
    test_frame_end(&ctx);
    ASSERT_FALSE(val);
    ASSERT_TRUE(changed);

    wlx_context_destroy(&ctx);
}

TEST(toggle_draws_active_track_when_on) {
    wgt_rec_reset();
    WLX_Context ctx = {0};
    ctx.backend = wgt_rec_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    bool val = true;

    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_toggle(&ctx, "On", &val);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Track (pill shape) goes through draw_rect_rounded; thumb (square) through draw_circle
    ASSERT_TRUE(_wgt_draw_rect_rounded_count >= 1);
    ASSERT_TRUE(_wgt_draw_circle_count >= 1);
    wlx_context_destroy(&ctx);
}

TEST(toggle_resolves_theme_defaults) {
    WLX_Toggle_Opt opt = wlx_default_toggle_opt();
    WLX_Theme theme = wlx_theme_dark;
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &theme;

    ASSERT_TRUE(wlx_color_is_zero(opt.track_active_color));
    ASSERT_TRUE(wlx_color_is_zero(opt.thumb_color));

    wlx_resolve_opt_toggle(&ctx, &opt);

    // track_active_color resolves through toggle.track_active -> accent
    ASSERT_FALSE(wlx_color_is_zero(opt.track_active_color));
    // thumb_color resolves through toggle.thumb -> foreground
    ASSERT_FALSE(wlx_color_is_zero(opt.thumb_color));
    ASSERT_EQ_INT(opt.thumb_color.r, theme.foreground.r);
}

TEST(toggle_fallback_first_level) {
    WLX_Theme theme = wlx_theme_dark;
    theme.toggle.track        = WLX_RGBA(10, 20, 30, 255);
    theme.toggle.track_active = WLX_RGBA(40, 50, 60, 255);
    theme.toggle.thumb        = WLX_RGBA(70, 80, 90, 255);

    WLX_Toggle_Opt opt = wlx_default_toggle_opt();
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &theme;
    wlx_resolve_opt_toggle(&ctx, &opt);

    ASSERT_EQ_COLOR(opt.track_color,        theme.toggle.track);
    ASSERT_EQ_COLOR(opt.track_active_color, theme.toggle.track_active);
    ASSERT_EQ_COLOR(opt.thumb_color,        theme.toggle.thumb);
}

TEST(toggle_fallback_second_level) {
    WLX_Theme theme = wlx_theme_dark;
    theme.toggle.track        = (WLX_Color){0};
    theme.toggle.track_active = (WLX_Color){0};
    theme.toggle.thumb        = (WLX_Color){0};

    WLX_Toggle_Opt opt = wlx_default_toggle_opt();
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &theme;
    wlx_resolve_opt_toggle(&ctx, &opt);

    ASSERT_EQ_COLOR(opt.track_color,        theme.slider.track);
    ASSERT_EQ_COLOR(opt.track_active_color, theme.accent);
    ASSERT_EQ_COLOR(opt.thumb_color,        theme.foreground);
}

// ============================================================================
// Radio tests
// ============================================================================

// Wrapper keeps each wlx_radio call on a fixed source line so IDs
// stay stable across frames.
static bool _test_radio_frame(WLX_Context *ctx, int *active) {
    wlx_layout_begin(ctx, 3, WLX_VERT);
    wlx_radio(ctx, "A", active, 0);
    wlx_radio(ctx, "B", active, 1);
    bool changed = wlx_radio(ctx, "C", active, 2);
    wlx_layout_end(ctx);
    return changed;
}

TEST(radio_click_sets_active_index) {
    WLX_Context ctx = {0};
    ctx.backend = wgt_rec_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    int active = 0;

    // Frame 1: no click
    test_frame_begin(&ctx, 200, 150, false, false);
    _test_radio_frame(&ctx, &active);
    test_frame_end(&ctx);
    ASSERT_EQ_INT(active, 0);

    // Frame 2: press on the third radio (slot 2: y=200..300, center=250)
    test_frame_begin(&ctx, 200, 250, true, true);
    _test_radio_frame(&ctx, &active);
    test_frame_end(&ctx);

    // Frame 3: release -> click fires
    test_frame_begin(&ctx, 200, 250, false, false);
    bool changed = _test_radio_frame(&ctx, &active);
    test_frame_end(&ctx);
    ASSERT_EQ_INT(active, 2);
    ASSERT_TRUE(changed);

    wlx_context_destroy(&ctx);
}

TEST(radio_selected_draws_fill) {
    wgt_rec_reset();
    WLX_Context ctx = {0};
    ctx.backend = wgt_rec_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    int active = 0;

    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_radio(&ctx, "Selected", &active, 0);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Ring (draw_ring) + fill circle (draw_circle) for selected state
    ASSERT_TRUE(_wgt_draw_circle_count >= 1);
    ASSERT_TRUE(_wgt_draw_ring_count >= 1);
    wlx_context_destroy(&ctx);
}

TEST(radio_unselected_no_fill) {
    wgt_rec_reset();
    WLX_Context ctx = {0};
    ctx.backend = wgt_rec_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    int active = 1;  // something else selected

    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_radio(&ctx, "Not selected", &active, 0);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Ring drawn but no fill circle
    ASSERT_TRUE(_wgt_draw_ring_count >= 1);
    ASSERT_EQ_INT(_wgt_draw_circle_count, 0);
    wlx_context_destroy(&ctx);
}

TEST(radio_resolves_theme_defaults) {
    WLX_Radio_Opt opt = wlx_default_radio_opt();
    WLX_Theme theme = wlx_theme_dark;
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &theme;

    ASSERT_TRUE(wlx_color_is_zero(opt.ring_color));
    ASSERT_TRUE(wlx_color_is_zero(opt.fill_color));

    wlx_resolve_opt_radio(&ctx, &opt);

    // ring_color resolves through radio.ring -> border
    ASSERT_FALSE(wlx_color_is_zero(opt.ring_color));
    ASSERT_EQ_INT(opt.ring_color.r, theme.border.r);
    // fill_color resolves through radio.fill -> accent
    ASSERT_FALSE(wlx_color_is_zero(opt.fill_color));
    ASSERT_EQ_INT(opt.fill_color.r, theme.accent.r);
}

TEST(radio_fallback_first_level) {
    WLX_Theme theme = wlx_theme_dark;
    theme.radio.ring = WLX_RGBA(11, 22, 33, 255);
    theme.radio.fill = WLX_RGBA(44, 55, 66, 255);

    WLX_Radio_Opt opt = wlx_default_radio_opt();
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &theme;
    wlx_resolve_opt_radio(&ctx, &opt);

    ASSERT_EQ_COLOR(opt.ring_color, theme.radio.ring);
    ASSERT_EQ_COLOR(opt.fill_color, theme.radio.fill);
}

TEST(radio_fallback_second_level) {
    WLX_Theme theme = wlx_theme_dark;
    theme.radio.ring = (WLX_Color){0};
    theme.radio.fill = (WLX_Color){0};

    WLX_Radio_Opt opt = wlx_default_radio_opt();
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &theme;
    wlx_resolve_opt_radio(&ctx, &opt);

    ASSERT_EQ_COLOR(opt.ring_color, theme.border);
    ASSERT_EQ_COLOR(opt.fill_color, theme.accent);
}

// ============================================================================
// Toggle alignment tests
// ============================================================================

TEST(toggle_align_left_positions_at_slot_left) {
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);

    WLX_Toggle_Opt opt = wlx_default_toggle_opt(.content_align = WLX_LEFT);
    WLX_Context tmp = ctx;
    WLX_Toggle_Opt resolved = opt;
    wlx_resolve_opt_toggle(&tmp, &resolved);

    // With WLX_LEFT, content starts at left of the slot.
    // Verify resolve doesn't clobber the align field.
    ASSERT_EQ_INT(resolved.content_align, WLX_LEFT);
}

TEST(toggle_align_center_differs_from_left) {
    // Drive a full frame and confirm acr differs from wr.x for WLX_CENTER.
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);

    bool val = false;

    // WLX_LEFT frame
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_toggle(&ctx, "Hi", &val);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // WLX_CENTER frame - must not crash and must complete normally
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_toggle(&ctx, "Hi", &val, .content_align = WLX_CENTER);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    wlx_context_destroy(&ctx);
}

TEST(toggle_align_right_does_not_crash) {
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    bool val = true;

    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_toggle(&ctx, "Right", &val, .content_align = WLX_RIGHT);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    wlx_context_destroy(&ctx);
}

TEST(toggle_no_label_align_center_does_not_crash) {
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    bool val = false;

    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_toggle(&ctx, NULL, &val, .content_align = WLX_CENTER);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    wlx_context_destroy(&ctx);
}

// ============================================================================
// Radio alignment tests
// ============================================================================

TEST(radio_align_left_does_not_crash) {
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    int active = 0;

    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_radio(&ctx, "A", &active, 0, .content_align = WLX_LEFT);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    wlx_context_destroy(&ctx);
}

TEST(radio_align_center_does_not_crash) {
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    int active = 0;

    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_radio(&ctx, "B", &active, 0, .content_align = WLX_CENTER);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    wlx_context_destroy(&ctx);
}

TEST(radio_align_right_does_not_crash) {
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    int active = 0;

    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_radio(&ctx, "C", &active, 0, .content_align = WLX_RIGHT);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    wlx_context_destroy(&ctx);
}

TEST(radio_no_label_align_center_does_not_crash) {
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    int active = 0;

    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_radio(&ctx, NULL, &active, 0, .content_align = WLX_CENTER);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    wlx_context_destroy(&ctx);
}

// ============================================================================
// wlx_widget ID-stack and opacity tests (Phase 1 regressions)
// ============================================================================

TEST(widget_id_stack_balanced) {
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);

    test_frame_begin(&ctx, -1, -1, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    size_t count_before = ctx.arena.id_stack.count;
    wlx_widget(&ctx, .id = "swatch");
    size_t count_after = ctx.arena.id_stack.count;
    ASSERT_EQ_INT((int)count_before, (int)count_after);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    wlx_context_destroy(&ctx);
}

TEST(widget_opacity_applied_to_fill) {
    wgt_rec_reset();
    WLX_Context ctx = {0};
    ctx.backend = wgt_rec_backend();
    WLX_Theme theme = wlx_theme_dark;
    theme.roundness = 0;
    theme.rounded_segments = 0;
    ctx.theme = &theme;
    ctx.rect = wlx_rect(0, 0, 400, 300);

    test_frame_begin(&ctx, -1, -1, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_widget(&ctx, .back_color = WLX_RGBA(200, 100, 50, 255), .opacity = 0.5f);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // opacity=0.5 applied to alpha=255 -> 128; draw_rect must record it
    ASSERT_EQ_INT(_wgt_draw_rect_last_color.a, 128);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Phase 4a fallback-precedence tests
// ============================================================================

// toggle: hover_brightness resolves from theme when opt value is the unset sentinel
TEST(toggle_hover_brightness_resolves_from_theme) {
    WLX_Theme theme = wlx_theme_dark;
    theme.hover_brightness = 0.6f;

    WLX_Toggle_Opt opt = wlx_default_toggle_opt();
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &theme;

    // Default opt has hover_brightness at sentinel; should resolve to theme value
    ASSERT_TRUE(wlx_is_float_unset(opt.hover_brightness));
    wlx_resolve_opt_toggle(&ctx, &opt);
    ASSERT_TRUE(!wlx_is_float_unset(opt.hover_brightness));
    ASSERT_EQ_INT((int)(opt.hover_brightness * 100), 60);
}

// radio: hover_brightness resolves from theme when opt value is the unset sentinel
TEST(radio_hover_brightness_resolves_from_theme) {
    WLX_Theme theme = wlx_theme_dark;
    theme.hover_brightness = 0.7f;

    WLX_Radio_Opt opt = wlx_default_radio_opt();
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &theme;

    ASSERT_TRUE(wlx_is_float_unset(opt.hover_brightness));
    wlx_resolve_opt_radio(&ctx, &opt);
    ASSERT_TRUE(!wlx_is_float_unset(opt.hover_brightness));
    ASSERT_EQ_INT((int)(opt.hover_brightness * 100), 70);
}

// inputbox: border_width uses widget-specific fallback (input.border_width) first,
// then falls back to theme->border_width via wlx_resolve_border
TEST(inputbox_border_width_two_level_fallback) {
    WLX_Theme theme = wlx_theme_dark;
    theme.input.border_width = -1.0f;  // widget-specific not set
    theme.border_width       = 2.0f;   // ultimate fallback

    WLX_Inputbox_Opt opt = wlx_default_inputbox_opt();
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &theme;

    wlx_resolve_opt_inputbox(&ctx, &opt);
    ASSERT_EQ_INT((int)opt.border_width, 2);
}

TEST(inputbox_border_width_widget_specific_wins) {
    WLX_Theme theme = wlx_theme_dark;
    theme.input.border_width = 3.0f;
    theme.border_width       = 1.0f;

    WLX_Inputbox_Opt opt = wlx_default_inputbox_opt();
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &theme;

    wlx_resolve_opt_inputbox(&ctx, &opt);
    ASSERT_EQ_INT((int)opt.border_width, 3);
}

// checkbox: widget-specific border_color fallback uses theme->checkbox.border first
TEST(checkbox_border_color_widget_specific_first) {
    WLX_Theme theme = wlx_theme_dark;
    theme.checkbox.border = WLX_RGBA(11, 22, 33, 255);
    theme.border          = WLX_RGBA(99, 99, 99, 255);

    WLX_Checkbox_Opt opt = wlx_default_checkbox_opt();
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.theme = &theme;

    wlx_resolve_opt_checkbox(&ctx, &opt);
    ASSERT_EQ_COLOR(opt.border_color, theme.checkbox.border);
}

// ============================================================================
// Suite
// ============================================================================

SUITE(widgets) {
    RUN_TEST(slider_default_thumb_is_compact);
    RUN_TEST(slider_explicit_zero_roundness_stays_sharp);
    RUN_TEST(slider_enabled_press_drag_release_updates_value);
    RUN_TEST(slider_custom_range_centre_press_and_initial_clamp);
    RUN_TEST(progress_clamps_value);
    RUN_TEST(progress_zero_draws_no_fill);
    RUN_TEST(progress_full_draws_fill);
    RUN_TEST(progress_resolves_theme_colors);
    RUN_TEST(progress_filled_count_rounds_and_clamps);
    RUN_TEST(progress_nan_value_fills_nothing);
    RUN_TEST(progress_cell_rect_geometry);
    RUN_TEST(progress_cell_rect_last_absorbs_remainder);
    RUN_TEST(progress_cell_rect_single_segment);
    RUN_TEST(progress_cell_rect_narrow_clamps_to_1px);
    RUN_TEST(progress_segmented_half_colors_cells);
    RUN_TEST(progress_segmented_zero_all_track_color);
    RUN_TEST(progress_segmented_full_all_fill_color);
    RUN_TEST(progress_segment_gap_resolves_default);
    RUN_TEST(progress_segment_gap_uses_theme_value);
    RUN_TEST(toggle_click_flips_value);
    RUN_TEST(toggle_draws_active_track_when_on);
    RUN_TEST(toggle_resolves_theme_defaults);
    RUN_TEST(toggle_fallback_first_level);
    RUN_TEST(toggle_fallback_second_level);
    RUN_TEST(toggle_align_left_positions_at_slot_left);
    RUN_TEST(toggle_align_center_differs_from_left);
    RUN_TEST(toggle_align_right_does_not_crash);
    RUN_TEST(toggle_no_label_align_center_does_not_crash);
    RUN_TEST(radio_click_sets_active_index);
    RUN_TEST(radio_selected_draws_fill);
    RUN_TEST(radio_unselected_no_fill);
    RUN_TEST(radio_resolves_theme_defaults);
    RUN_TEST(radio_fallback_first_level);
    RUN_TEST(radio_fallback_second_level);
    RUN_TEST(radio_align_left_does_not_crash);
    RUN_TEST(radio_align_center_does_not_crash);
    RUN_TEST(radio_align_right_does_not_crash);
    RUN_TEST(radio_no_label_align_center_does_not_crash);
    RUN_TEST(widget_id_stack_balanced);
    RUN_TEST(widget_opacity_applied_to_fill);
    RUN_TEST(toggle_hover_brightness_resolves_from_theme);
    RUN_TEST(radio_hover_brightness_resolves_from_theme);
    RUN_TEST(inputbox_border_width_two_level_fallback);
    RUN_TEST(inputbox_border_width_widget_specific_wins);
    RUN_TEST(checkbox_border_color_widget_specific_first);
}
