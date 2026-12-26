// test_content_scale.c - the content scale: the optional backend callback,
// the once-per-frame sample and its contract, the device-grid slot snap, the
// gap in whole device pixels and the content slots it keeps still,
// the geometry-generation bump on a change, and the accessor.
//
// The runner defines WLX_DEBUG, so a contract error with no handler installed
// aborts; the cases that provoke one install the capturing handler first.

static WLX_Error cs_last;
static int       cs_count;

static void cs_capture(const WLX_Error *e, void *user) {
    (void)user;
    cs_last = *e;
    cs_count++;
}

static float cs_scale_value = 1.0f;
static int   cs_scale_calls = 0;

static float cs_get_scale(void *user) {
    (void)user;
    cs_scale_calls++;
    return cs_scale_value;
}

static void cs_init(WLX_Context *ctx, bool with_callback) {
    test_ctx_init(ctx, 100, 50);
    if (with_callback) ctx->backend.get_content_scale = cs_get_scale;
    wlx_set_error_handler(ctx, cs_capture, NULL);
    memset(&cs_last, 0, sizeof cs_last);
    cs_count = 0;
    cs_scale_calls = 0;
    cs_scale_value = 1.0f;
}

// Three equal slots across the 100-unit root row, read back as the x of
// each slot through a nested layout.
static void cs_three_slots(WLX_Context *ctx, float out_x[3]) {
    wlx_layout_begin(ctx, 3, WLX_HORZ);
    for (int i = 0; i < 3; i++) {
        wlx_layout_begin(ctx, 1, WLX_VERT);
        out_x[i] = wlx_parent_rect(ctx).x;
        wlx_layout_end(ctx);
    }
    wlx_layout_end(ctx);
}

TEST(content_scale_null_callback_is_one) {
    WLX_Context ctx;
    cs_init(&ctx, false);
    test_frame_begin(&ctx, 0, 0, false, false);
    ASSERT_EQ_F(wlx_content_scale(&ctx), 1.0f, 0.0f);
    test_frame_end(&ctx);
    ASSERT_EQ_INT(0, wlx_error_count(&ctx));
    ASSERT_EQ_INT(0, (int)ctx.text_env_generation);   // a first frame at 1.0 is not a change
    wlx_context_destroy(&ctx);
}

TEST(content_scale_before_first_frame_is_one) {
    WLX_Context ctx;
    memset(&ctx, 0, sizeof ctx);
    ASSERT_EQ_F(wlx_content_scale(&ctx), 1.0f, 0.0f);
}

TEST(content_scale_is_sampled_once_per_frame) {
    WLX_Context ctx;
    cs_init(&ctx, true);
    cs_scale_value = 2.0f;
    test_frame_begin(&ctx, 0, 0, false, false);
    cs_three_slots(&ctx, (float[3]){0});
    test_frame_end(&ctx);
    test_frame_begin(&ctx, 0, 0, false, false);
    test_frame_end(&ctx);
    ASSERT_EQ_INT(2, cs_scale_calls);
    ASSERT_EQ_F(wlx_content_scale(&ctx), 2.0f, 0.0f);
    wlx_context_destroy(&ctx);
}

// 100 / 3 = 33.33.. per slot. On the unit grid the boundaries land on 33
// and 67; on the 2x device grid on 33.5 and 66.5 (67 and 133 device
// pixels). Exact comparisons: the snap is arithmetic, not approximation.
TEST(content_scale_snaps_to_device_grid_2x) {
    WLX_Context ctx;
    float at_1x[3], at_2x[3];
    cs_init(&ctx, true);

    cs_scale_value = 1.0f;
    test_frame_begin(&ctx, 0, 0, false, false);
    cs_three_slots(&ctx, at_1x);
    test_frame_end(&ctx);
    ASSERT_EQ_F(at_1x[0], 0.0f, 0.0f);
    ASSERT_EQ_F(at_1x[1], 33.0f, 0.0f);
    ASSERT_EQ_F(at_1x[2], 67.0f, 0.0f);

    cs_scale_value = 2.0f;
    test_frame_begin(&ctx, 0, 0, false, false);
    cs_three_slots(&ctx, at_2x);
    test_frame_end(&ctx);
    ASSERT_EQ_F(at_2x[0], 0.0f, 0.0f);
    ASSERT_EQ_F(at_2x[1], 33.5f, 0.0f);
    ASSERT_EQ_F(at_2x[2], 66.5f, 0.0f);
    ASSERT_EQ_INT(0, wlx_error_count(&ctx));
    wlx_context_destroy(&ctx);
}

// At 1.5x every boundary times 1.5 is a whole device pixel (50, 100, 150),
// which no unit-grid snap (33 or 34) could give.
TEST(content_scale_snaps_to_device_grid_1_5x) {
    WLX_Context ctx;
    float off[4];
    cs_init(&ctx, true);
    cs_scale_value = 1.5f;
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_compute_offsets_ctx(&ctx, off, 3, 100.0f, 100.0f, NULL, 0.0f);
    test_frame_end(&ctx);
    for (int i = 0; i <= 3; i++) {
        float px = off[i] * 1.5f;
        ASSERT_EQ_F(px, floorf(px + 0.5f), 1e-4f);
    }
    ASSERT_EQ_F(off[0], 0.0f, 0.0f);
    ASSERT_EQ_F(off[1] * 1.5f, 50.0f, 1e-4f);
    ASSERT_EQ_F(off[2] * 1.5f, 100.0f, 1e-4f);
    ASSERT_EQ_F(off[3], 100.0f, 0.0f);
    wlx_context_destroy(&ctx);
}

// Where each of three children ends, in units: an auto VERT layout
// (grid = false) or a one-column auto grid (grid = true), slot or row size
// `size`, no gap, at content scale `scale`.
static void cs_auto_ends(bool grid, float scale, float size, float out_end[3]) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 200, 400);
    ctx.backend.get_content_scale = cs_get_scale;
    cs_scale_value = scale;
    test_frame_begin(&ctx, 0, 0, false, false);
    if (grid) wlx_grid_begin_auto(&ctx, 1, size);
    else      wlx_layout_begin_auto(&ctx, WLX_VERT, size);
    for (int i = 0; i < 3; i++) {
        wlx_push_id(&ctx, (size_t)i);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        WLX_Rect r = wlx_parent_rect(&ctx);
        out_end[i] = r.y + r.h;
        wlx_layout_end(&ctx);
        wlx_pop_id(&ctx);
    }
    if (grid) wlx_grid_end(&ctx);
    else      wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
    cs_scale_value = 1.0f;
}

// Auto-grid rows snap to the device grid as every other slot boundary
// does: at 1.5x a 31-unit row (46.5 device px) ends on whole pixels, where
// the auto VERT layout's slots end.
TEST(content_scale_auto_grid_rows_snap) {
    float grid[3], vert[3];
    cs_auto_ends(true, 1.5f, 31.0f, grid);
    cs_auto_ends(false, 1.5f, 31.0f, vert);
    ASSERT_EQ_F(grid[0] * 1.5f, 47.0f, 1e-3f);
    ASSERT_EQ_F(grid[1] * 1.5f, 94.0f, 1e-3f);
    ASSERT_EQ_F(grid[2] * 1.5f, 141.0f, 1e-3f);
    for (int i = 0; i < 3; i++) ASSERT_EQ_F(grid[i], vert[i], 0.0f);
}

// At 1.0 the device grid is the unit grid: a fractional row size lands on
// whole units, as in an auto VERT layout.
TEST(content_scale_auto_grid_fractional_rows_at_one) {
    float grid[3], vert[3];
    cs_auto_ends(true, 1.0f, 10.4f, grid);
    cs_auto_ends(false, 1.0f, 10.4f, vert);
    ASSERT_EQ_F(grid[0], 10.0f, 0.0f);
    ASSERT_EQ_F(grid[1], 20.0f, 0.0f);
    ASSERT_EQ_F(grid[2], 30.0f, 0.0f);
    for (int i = 0; i < 3; i++) ASSERT_EQ_F(grid[i], vert[i], 0.0f);
}

// The standalone offsets entry has no context and snaps on the unit grid.
TEST(content_scale_standalone_offsets_snap_on_unit_grid) {
    float off[4];
    wlx_compute_offsets(off, 3, 100.0f, 100.0f, NULL, 0.0f);
    ASSERT_EQ_F(off[1], 33.0f, 0.0f);
    ASSERT_EQ_F(off[2], 67.0f, 0.0f);
    ASSERT_EQ_F(off[3], 100.0f, 0.0f);
}

TEST(content_scale_bad_value_reports_and_runs_at_one) {
    WLX_Context ctx;
    const float bad[3] = { nanf(""), 0.0f, 100.0f };
    cs_init(&ctx, true);
    for (int i = 0; i < 3; i++) {
        cs_scale_value = bad[i];
        cs_count = 0;
        test_frame_begin(&ctx, 0, 0, false, false);
        ASSERT_EQ_F(wlx_content_scale(&ctx), 1.0f, 0.0f);
        ASSERT_EQ_INT(1, cs_count);
        ASSERT_EQ_INT(WLX_ERR_BACKEND_ANSWER, (int)cs_last.code);
        test_frame_end(&ctx);
    }
    ASSERT_EQ_INT(3, wlx_error_count(&ctx));
    wlx_context_destroy(&ctx);
}

TEST(content_scale_change_bumps_generation) {
    WLX_Context ctx;
    cs_init(&ctx, true);
    cs_scale_value = 1.0f;
    test_frame_begin(&ctx, 0, 0, false, false);
    test_frame_end(&ctx);
    uint32_t g0 = ctx.text_env_generation;

    test_frame_begin(&ctx, 0, 0, false, false);   // same scale: no bump
    test_frame_end(&ctx);
    ASSERT_EQ_INT((int)g0, (int)ctx.text_env_generation);

    cs_scale_value = 2.0f;                         // change: one bump
    test_frame_begin(&ctx, 0, 0, false, false);
    test_frame_end(&ctx);
    ASSERT_EQ_INT((int)g0 + 1, (int)ctx.text_env_generation);

    test_frame_begin(&ctx, 0, 0, false, false);   // held: no bump
    test_frame_end(&ctx);
    ASSERT_EQ_INT((int)g0 + 1, (int)ctx.text_env_generation);
    wlx_context_destroy(&ctx);
}

// ----------------------------------------------------------------------------
// The gap between slots is a whole number of device pixels
// ----------------------------------------------------------------------------

static const float cs_scales[] = { 1.0f, 1.25f, 1.5f, 1.75f, 2.0f };
#define CS_SCALES 5

static void cs_open(WLX_Context *ctx, float w, float h, float scale) {
    test_ctx_init(ctx, w, h);
    ctx->backend.get_content_scale = cs_get_scale;
    cs_scale_value = scale;
}

static bool cs_whole(float px) { return fabsf(px - floorf(px + 0.5f)) < 0.01f; }

// An edge half a device pixel off the grid goes up, also where the sum it comes
// from falls a hair short; at 1.0 the rounding is the plain one, bit for bit.
TEST(content_scale_half_a_pixel_rounds_up) {
    for (int s = 1; s < CS_SCALES; s++) for (int k = 0; k < 4000; k++) {
        float v = ((float)k + 0.5f) / cs_scales[s];
        float want = (float)(k + 1) / cs_scales[s];
        ASSERT_EQ_F(wlx_snap_unit(v, cs_scales[s]), want, 0.0f);
        ASSERT_EQ_F(wlx_snap_unit(nextafterf(v, 0.0f), cs_scales[s]), want, 0.0f);
        ASSERT_EQ_F(wlx_snap_unit(((float)k + 0.49f) / cs_scales[s], cs_scales[s]), (float)k / cs_scales[s], 0.0f);
    }
    for (int k = 0; k < 4000; k++) {
        float v = (float)k + 0.5f, below = nextafterf(v, 0.0f);
        ASSERT_EQ_F(wlx_snap_unit(v, 1.0f), floorf(v + 0.5f), 0.0f);
        ASSERT_EQ_F(wlx_snap_unit(below, 1.0f), floorf(below + 0.5f), 0.0f);
    }
}

typedef enum { CS_FIXED, CS_EQUAL, CS_AUTO, CS_GRID, CS_GRID_AUTO, CS_TILE, CS_KINDS } CS_Kind;

// Five slots of one kind side by side, or below each other where the kind grows
// that way: where each starts and how long it is, in units.
static void cs_five_slots(CS_Kind kind, float scale, float gap, float start[5], float len[5]) {
    const WLX_Slot_Size sizes[5] = {
        WLX_SLOT_PX(20), WLX_SLOT_PX(31), WLX_SLOT_FLEX(1), WLX_SLOT_PX(17), WLX_SLOT_FLEX(2) };
    WLX_Context ctx;
    cs_open(&ctx, 400, 400, scale);
    test_frame_begin(&ctx, -5, -5, false, false);
    bool vert = kind == CS_AUTO || kind == CS_GRID_AUTO;
    switch (kind) {
        case CS_FIXED:     wlx_layout_begin(&ctx, 5, WLX_HORZ, .sizes = sizes, .gap = gap); break;
        case CS_EQUAL:     wlx_layout_begin(&ctx, 5, WLX_HORZ, .gap = gap); break;
        case CS_AUTO:      wlx_layout_begin_auto(&ctx, WLX_VERT, 21, .gap = gap); break;
        case CS_GRID:      wlx_grid_begin(&ctx, 1, 5, .gap = gap); break;
        case CS_GRID_AUTO: wlx_grid_begin_auto(&ctx, 1, 21, .gap = gap); break;
        default:           wlx_grid_begin_auto_tile(&ctx, 60, 20, .gap = gap); break;
    }
    for (int i = 0; i < 5; i++) {
        WLX_Rect r = wlx_slot_rect(&ctx);
        start[i] = vert ? r.y : r.x;
        len[i]   = vert ? r.h : r.w;
    }
    if (kind == CS_FIXED || kind == CS_EQUAL || kind == CS_AUTO) wlx_layout_end(&ctx);
    else wlx_grid_end(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
    cs_scale_value = 1.0f;
}

TEST(content_scale_gaps_are_whole_device_pixels) {
    static const float gaps[] = { 1, 2, 3, 5, 6, 7, 10, 0.5f, 2.4f };
    for (int k = 0; k < CS_KINDS; k++) for (int s = 0; s < CS_SCALES; s++) for (size_t g = 0; g < 9; g++) {
        float start[5], len[5], scale = cs_scales[s];
        float want = floorf(gaps[g] * scale + 0.5f);
        cs_five_slots((CS_Kind)k, scale, gaps[g], start, len);
        for (int i = 0; i < 5; i++) {
            ASSERT_TRUE(cs_whole(start[i] * scale));
            ASSERT_TRUE(cs_whole(len[i] * scale));
            if (i > 0) ASSERT_EQ_F((start[i] - start[i - 1] - len[i - 1]) * scale, want, 0.01f);
        }
    }
}

// A tile grid counts its columns with the gap it draws: at 1.25 a gap of 2 is 3
// device pixels, 2.4 units, and a fifth tile of 60 does not fit in 309.
TEST(content_scale_tile_columns_follow_the_rounded_gap) {
    for (int fits = 0; fits < 2; fits++) {
        WLX_Context ctx;
        cs_open(&ctx, fits ? 310 : 309, 200, 1.25f);
        test_frame_begin(&ctx, -5, -5, false, false);
        wlx_grid_begin_auto_tile(&ctx, 60, 20, .gap = 2);
        WLX_Rect r = { 0 };
        for (int i = 0; i < 5; i++) r = wlx_slot_rect(&ctx);
        wlx_grid_end(&ctx);
        test_frame_end(&ctx);
        ASSERT_TRUE(fits ? r.y == 0.0f : r.y > 0.0f);
        wlx_context_destroy(&ctx);
    }
    cs_scale_value = 1.0f;
}

// ----------------------------------------------------------------------------
// Content slots keep still
// ----------------------------------------------------------------------------

typedef enum { CS_LABELS, CS_CHECKBOX, CS_ROWS, CS_NESTED, CS_GRID_ROWS, CS_GRID_SCROLL, CS_ODD_FIRST, CS_SHAPES } CS_Shape;

static void cs_cells(WLX_Context *ctx, int n) {
    for (int i = 0; i < n; i++) {
        wlx_push_id(ctx, (WLX_Id)i);
        wlx_button(ctx, "cell", .font_size = 16);
        wlx_pop_id(ctx);
    }
}

// Two content-sized slots or rows, and where the slot behind them starts: the
// end of what their content took.
static float cs_shape(WLX_Context *ctx, CS_Shape shape, float gap) {
    static bool on;
    const WLX_Slot_Size rows[3] = { WLX_SLOT_CONTENT, WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1) };
    const WLX_Slot_Size odd[4] = { WLX_SLOT_PX(13), WLX_SLOT_CONTENT, WLX_SLOT_CONTENT, WLX_SLOT_FLEX(1) };
    float end = 0.0f;
    if (shape == CS_GRID_ROWS || shape == CS_GRID_SCROLL) {
        if (shape == CS_GRID_SCROLL) wlx_scroll_panel_begin(ctx, -1);
        wlx_grid_begin(ctx, 3, 2, .row_sizes = rows, .gap = gap);
        cs_cells(ctx, 4);
        end = wlx_slot_rect(ctx).y;
        wlx_slot_rect(ctx);
        wlx_grid_end(ctx);
        if (shape == CS_GRID_SCROLL) wlx_scroll_panel_end(ctx);
        return end;
    }
    if (shape == CS_ODD_FIRST) {
        wlx_layout_begin(ctx, 4, WLX_VERT, .sizes = odd, .gap = gap);
        wlx_slot_rect(ctx);
    } else {
        wlx_layout_begin(ctx, 3, WLX_VERT, .sizes = rows, .gap = gap);
    }
    if (shape == CS_LABELS || shape == CS_ODD_FIRST) {
        wlx_label(ctx, "one", .font_size = 16);
        wlx_label(ctx, "two", .font_size = 16);
    } else if (shape == CS_CHECKBOX) {
        wlx_checkbox(ctx, "one", &on, .font_size = 16);
        wlx_button(ctx, "two", .font_size = 16);
    } else {
        for (int i = 0; i < 2; i++) {
            wlx_push_id(ctx, (WLX_Id)(100 + i));
            wlx_layout_begin(ctx, 2, shape == CS_ROWS ? WLX_HORZ : WLX_VERT, .sizes = shape == CS_ROWS ? NULL : rows, .gap = gap,
                .clip = true);   // the first frame has no measure yet
            cs_cells(ctx, 2);
            wlx_layout_end(ctx);
            wlx_pop_id(ctx);
        }
    }
    end = wlx_slot_rect(ctx).y;
    wlx_layout_end(ctx);
    return end;
}

// A fraction of a pixel left in a slot came back as the height its content
// reports, was rounded up, and the slot grew by a pixel on every frame.
TEST(content_scale_content_slots_do_not_grow) {
    int moving = 0;
    for (int k = 0; k < CS_SHAPES; k++) for (int s = 0; s < CS_SCALES; s++) for (int gap = 0; gap <= 10; gap++) {
        WLX_Context ctx;
        cs_open(&ctx, 600, 600, cs_scales[s]);
        float early = 0.0f, late = 0.0f;
        for (int frame = 0; frame < 60; frame++) {
            test_frame_begin(&ctx, -5, -5, false, false);
            wlx_layout_begin(&ctx, 1, WLX_VERT);
            late = cs_shape(&ctx, (CS_Shape)k, (float)gap);
            wlx_layout_end(&ctx);
            test_frame_end(&ctx);
            if (frame == 5) early = late;
        }
        ASSERT_TRUE(early > 0.0f);
        if (late != early) {
            moving++;
            printf("    shape %d at %g, gap %d: from %g to %g\n", k, (double)cs_scales[s], gap, (double)early, (double)late);
        }
        wlx_context_destroy(&ctx);
    }
    cs_scale_value = 1.0f;
    ASSERT_EQ_INT(0, moving);
}

SUITE(content_scale) {
    RUN_TEST(content_scale_null_callback_is_one);
    RUN_TEST(content_scale_before_first_frame_is_one);
    RUN_TEST(content_scale_is_sampled_once_per_frame);
    RUN_TEST(content_scale_snaps_to_device_grid_2x);
    RUN_TEST(content_scale_snaps_to_device_grid_1_5x);
    RUN_TEST(content_scale_auto_grid_rows_snap);
    RUN_TEST(content_scale_auto_grid_fractional_rows_at_one);
    RUN_TEST(content_scale_standalone_offsets_snap_on_unit_grid);
    RUN_TEST(content_scale_bad_value_reports_and_runs_at_one);
    RUN_TEST(content_scale_change_bumps_generation);
    RUN_TEST(content_scale_half_a_pixel_rounds_up);
    RUN_TEST(content_scale_gaps_are_whole_device_pixels);
    RUN_TEST(content_scale_tile_columns_follow_the_rounded_gap);
    RUN_TEST(content_scale_content_slots_do_not_grow);
}
