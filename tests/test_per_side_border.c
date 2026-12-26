// test_per_side_border.c - per-side border colors and widths.
// Covers the shared resolver (sentinel rules + all_equal), the per-side hover/
// disabled tint on the widget path, and deferred command-replay on both the
// widget path and the container path (including uniform no-regression).
// Included from test_main.c (single TU build).

// ============================================================================
// Fixtures
// ============================================================================

static void psb_ctx_init(WLX_Context *ctx, float w, float h) {
    memset(ctx, 0, sizeof(*ctx));
    ctx->backend = rec_backend();
    ctx->theme   = &wlx_theme_dark;
    ctx->rect    = wlx_rect(0, 0, w, h);
}

// Find a RECT of color c whose geometry matches (x,y,w,h) within eps.
static bool psb_has_rect(WLX_Color c, float x, float y, float w, float h, float eps) {
    return rec_has(WLX_CMD_RECT, c, (WLX_Rect){ x, y, w, h }, eps);
}

// Marker colors (distinct from theme-dark roles).
static const WLX_Color PSB_FILL   = {12, 14, 16, 255};
static const WLX_Color PSB_LIGHT  = {200, 210, 220, 255};
static const WLX_Color PSB_DARK   = {30, 34, 40, 255};
static const WLX_Color PSB_ACCENT = {255, 120, 0, 255};
static const WLX_Color PSB_BORD   = {44, 99, 188, 255};

// ============================================================================
// Resolution unit tests (pure - no backend)
// ============================================================================

TEST(psb_resolve_uniform_stays_all_equal) {
    WLX_Border_Sides s = wlx_resolve_border_sides(
        PSB_BORD, 2.0f,
        (WLX_Color){0}, (WLX_Color){0}, (WLX_Color){0}, (WLX_Color){0},
        -1.0f, -1.0f, -1.0f, -1.0f);
    ASSERT_TRUE(s.all_equal);
    ASSERT_TRUE(wlx_color_eq(s.top.color, PSB_BORD));
    ASSERT_TRUE(wlx_color_eq(s.left.color, PSB_BORD));
    ASSERT_EQ_F(s.top.width, 2.0f, 0.01f);
    ASSERT_EQ_F(s.right.width, 2.0f, 0.01f);
}

TEST(psb_resolve_side_color_flips_all_equal) {
    WLX_Border_Sides s = wlx_resolve_border_sides(
        PSB_BORD, 2.0f,
        (WLX_Color){0}, (WLX_Color){0}, (WLX_Color){0}, PSB_ACCENT,  // left explicit
        -1.0f, -1.0f, -1.0f, -1.0f);
    ASSERT_TRUE(!s.all_equal);
    ASSERT_TRUE(wlx_color_eq(s.left.color, PSB_ACCENT));
    ASSERT_TRUE(wlx_color_eq(s.top.color, PSB_BORD));   // unset side inherits uniform
}

TEST(psb_resolve_width_negative_falls_back) {
    WLX_Border_Sides s = wlx_resolve_border_sides(
        PSB_BORD, 3.0f,
        (WLX_Color){0}, (WLX_Color){0}, (WLX_Color){0}, (WLX_Color){0},
        -1.0f, -1.0f, -1.0f, -1.0f);
    ASSERT_EQ_F(s.left.width, 3.0f, 0.01f);   // -1 -> uniform width
    ASSERT_TRUE(s.all_equal);
}

TEST(psb_resolve_width_zero_switches_side_off) {
    WLX_Border_Sides s = wlx_resolve_border_sides(
        PSB_BORD, 2.0f,
        (WLX_Color){0}, (WLX_Color){0}, (WLX_Color){0}, (WLX_Color){0},
        0.0f, -1.0f, -1.0f, -1.0f);   // top off
    ASSERT_EQ_F(s.top.width, 0.0f, 0.01f);
    ASSERT_EQ_F(s.right.width, 2.0f, 0.01f);
    ASSERT_TRUE(!s.all_equal);        // 0 != 2 -> not equal
}

TEST(psb_resolve_width_explicit_wins) {
    WLX_Border_Sides s = wlx_resolve_border_sides(
        PSB_BORD, 2.0f,
        (WLX_Color){0}, (WLX_Color){0}, (WLX_Color){0}, (WLX_Color){0},
        -1.0f, -1.0f, -1.0f, 5.0f);   // left explicit
    ASSERT_EQ_F(s.left.width, 5.0f, 0.01f);
    ASSERT_TRUE(!s.all_equal);
}

// Per-side tint: hover lightens, disabled darkens, unset side inherits uniform.
TEST(psb_widget_tint_hover_and_disabled) {
    const WLX_Color base = {100, 100, 100, 255};
    // No hover, not disabled, full opacity -> explicit color unchanged.
    WLX_Border_Sides plain = wlx_border_sides_for_widget(
        &wlx_theme_dark, false, false, 1.0f,
        PSB_BORD, 2.0f,
        (WLX_Color){0}, (WLX_Color){0}, (WLX_Color){0}, base,
        -1.0f, -1.0f, -1.0f, 2.0f);
    ASSERT_TRUE(wlx_color_eq(plain.left.color, base));
    ASSERT_TRUE(wlx_color_eq(plain.top.color, PSB_BORD));  // unset inherits uniform

    // Hover -> lightened (dark theme hover_brightness = +0.08).
    WLX_Border_Sides hov = wlx_border_sides_for_widget(
        &wlx_theme_dark, true, false, 1.0f,
        PSB_BORD, 2.0f,
        (WLX_Color){0}, (WLX_Color){0}, (WLX_Color){0}, base,
        -1.0f, -1.0f, -1.0f, 2.0f);
    ASSERT_TRUE(hov.left.color.r > base.r);
    ASSERT_TRUE(hov.left.color.g > base.g);

    // Disabled -> darkened (dark theme disabled_brightness = -0.35).
    WLX_Border_Sides dis = wlx_border_sides_for_widget(
        &wlx_theme_dark, false, true, 1.0f,
        PSB_BORD, 2.0f,
        (WLX_Color){0}, (WLX_Color){0}, (WLX_Color){0}, base,
        -1.0f, -1.0f, -1.0f, 2.0f);
    ASSERT_TRUE(dis.left.color.r < base.r);
    ASSERT_TRUE(dis.left.color.b < base.b);
}

// ============================================================================
// Command-replay tests - widget path
// ============================================================================

// Button with a left-only accent bar records exactly one sharp left span and
// no uniform border line.
TEST(psb_widget_left_bar_records_one_span) {
    rec_reset();
    WLX_Context ctx;
    psb_ctx_init(&ctx, 200, 200);
    test_frame_begin(&ctx, 1000, 1000, false, false);   // mouse away -> no hover
    wlx_layout_begin(&ctx, 1, WLX_VERT);
        wlx_button(&ctx, "x",
            .back_color = PSB_FILL, .roundness = 0,
            .border_color_left = PSB_ACCENT, .border_width_left = 2,
            .border_width_top = 0, .border_width_right = 0, .border_width_bottom = 0);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(rec_count_color(WLX_CMD_RECT, PSB_ACCENT), 1);          // one left span
    ASSERT_EQ_INT(rec_count(WLX_CMD_RECT_LINES), 0);           // no uniform border
    ASSERT_EQ_INT(rec_count(WLX_CMD_RECT_ROUNDED_LINES), 0);
    wlx_context_destroy(&ctx);
}

// Uniform-border button records the legacy single sharp border line (no spans).
TEST(psb_widget_uniform_no_regression) {
    rec_reset();
    WLX_Context ctx;
    psb_ctx_init(&ctx, 200, 200);
    test_frame_begin(&ctx, 1000, 1000, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
        wlx_button(&ctx, "x",
            .back_color = PSB_FILL, .roundness = 0,
            .border_color = PSB_BORD, .border_width = 2);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(rec_count_color(WLX_CMD_RECT_LINES, PSB_BORD), 1);      // single legacy border
    ASSERT_EQ_INT(rec_count_color(WLX_CMD_RECT, PSB_ACCENT), 0);         // no per-side spans
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Command-replay tests - container path
// ============================================================================

// Glass bevel layout records four sharp spans (2 light, 2 dark) with the
// expected geometry and no uniform border line.
TEST(psb_container_glass_bevel_records_four_spans) {
    rec_reset();
    WLX_Context ctx;
    psb_ctx_init(&ctx, 200, 200);
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT,
        .back_color = PSB_FILL,
        .border_color_top = PSB_LIGHT, .border_color_left = PSB_LIGHT,
        .border_color_bottom = PSB_DARK, .border_color_right = PSB_DARK,
        .border_width_top = 1, .border_width_left = 1,
        .border_width_bottom = 1, .border_width_right = 1);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(rec_count_color(WLX_CMD_RECT, PSB_LIGHT), 2);
    ASSERT_EQ_INT(rec_count_color(WLX_CMD_RECT, PSB_DARK), 2);
    ASSERT_EQ_INT(rec_count(WLX_CMD_RECT_LINES), 0);
    // Geometry: top + left light, bottom + right dark.
    ASSERT_TRUE(psb_has_rect(PSB_LIGHT, 0, 0, 200, 1, 0.5f));    // top
    ASSERT_TRUE(psb_has_rect(PSB_LIGHT, 0, 0, 1, 200, 0.5f));    // left
    ASSERT_TRUE(psb_has_rect(PSB_DARK, 0, 199, 200, 1, 0.5f));   // bottom
    ASSERT_TRUE(psb_has_rect(PSB_DARK, 199, 0, 1, 200, 0.5f));   // right
    wlx_context_destroy(&ctx);
}

// Layout with only border_width_left = 2 records exactly one left span.
TEST(psb_container_left_only_records_one_span) {
    rec_reset();
    WLX_Context ctx;
    psb_ctx_init(&ctx, 200, 200);
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT,
        .back_color = PSB_FILL,
        .border_color_left = PSB_ACCENT, .border_width_left = 2,
        .border_width_top = 0, .border_width_right = 0, .border_width_bottom = 0);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(rec_count_color(WLX_CMD_RECT, PSB_ACCENT), 1);
    ASSERT_EQ_INT(rec_count(WLX_CMD_RECT_LINES), 0);
    ASSERT_TRUE(psb_has_rect(PSB_ACCENT, 0, 0, 2, 200, 0.5f));
    wlx_context_destroy(&ctx);
}

// A border below 1 px with one side switched off: the other three are 1 px wide
// and fainter to match, inside the box, as the whole border would be.
TEST(psb_thin_sides_follow_the_rule_of_thin_outlines) {
    static const struct { float asked, drawn; uint8_t alpha; } t[] = {
        { 2.0f, 2.0f, 200 }, { 1.0f, 1.0f, 200 }, { 0.5f, 1.0f, 100 }, { 0.1f, 1.0f, 20 }, { 0.0f, 0.0f, 0 },
    };
    WLX_Context ctx;
    psb_ctx_init(&ctx, 200, 200);
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) {
        float d = t[i].drawn;
        const WLX_Rect side[4] = {
            { 0, 0, 200, d }, { 200 - d, 0, d, 200 }, { 0, 200 - d, 200, d }, { 0, 0, d, 200 },
        };
        for (int off = 0; off < 4; off++) {
            float w[4];
            for (int k = 0; k < 4; k++) w[k] = k == off ? 0.0f : t[i].asked;
            rec_reset();
            test_frame_begin(&ctx, 0, 0, false, false);
            wlx_layout_begin(&ctx, 1, WLX_VERT, .border_color = (WLX_Color){ 255, 120, 0, 200 },
                .border_width_top = w[0], .border_width_right = w[1],
                .border_width_bottom = w[2], .border_width_left = w[3]);
            wlx_layout_end(&ctx);
            test_frame_end(&ctx);
            WLX_Color drawn = { 255, 120, 0, t[i].alpha };
            ASSERT_EQ_INT(d > 0.0f ? 3 : 0, rec_count(WLX_CMD_RECT));
            for (int k = 0; k < 4 && d > 0.0f; k++) {
                ASSERT_EQ_INT(k != off, psb_has_rect(drawn, side[k].x, side[k].y, side[k].w, side[k].h, 0.001f));
            }
        }
    }
    wlx_context_destroy(&ctx);
}

// A side without a colour is not drawn, however wide it is.
TEST(psb_side_without_a_colour_is_not_drawn) {
    WLX_Context ctx;
    psb_ctx_init(&ctx, 200, 200);
    WLX_Border_Sides s = {
        .top = { PSB_ACCENT, 2.0f }, .right = { (WLX_Color){0}, 2.0f },
        .bottom = { (WLX_Color){0}, 0.5f }, .left = { PSB_ACCENT, 0.0f },
    };
    rec_reset();
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_draw_box_edges(&ctx, (WLX_Rect){ 10, 10, 40, 40 }, s);
    test_frame_end(&ctx);
    ASSERT_EQ_INT(1, rec_count(WLX_CMD_RECT));
    ASSERT_TRUE(psb_has_rect(PSB_ACCENT, 10, 10, 40, 2, 0.001f));
    wlx_context_destroy(&ctx);
}

// Uniform-border layout records the legacy single sharp border line.
TEST(psb_container_uniform_no_regression) {
    rec_reset();
    WLX_Context ctx;
    psb_ctx_init(&ctx, 200, 200);
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT,
        .back_color = PSB_FILL, .border_color = PSB_BORD,
        .border_width = 3, .roundness = 0);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(rec_count_color(WLX_CMD_RECT_LINES, PSB_BORD), 1);
    ASSERT_EQ_INT(rec_count_color(WLX_CMD_RECT, PSB_ACCENT), 0);
    ASSERT_EQ_INT(rec_count_color(WLX_CMD_RECT, PSB_LIGHT), 0);
    wlx_context_destroy(&ctx);
}

// Uniform rounded border still routes through the legacy rounded-line path.
TEST(psb_container_uniform_rounded_no_regression) {
    rec_reset();
    WLX_Context ctx;
    psb_ctx_init(&ctx, 200, 200);
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT,
        .back_color = PSB_FILL, .border_color = PSB_BORD,
        .border_width = 3, .roundness = 0.2f, .rounded_segments = 8);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(rec_count_color(WLX_CMD_RECT_ROUNDED_LINES, PSB_BORD), 1);
    ASSERT_EQ_INT(rec_count(WLX_CMD_RECT_LINES), 0);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Suite
// ============================================================================

// A filled container that asks for a border without a colour draws the
// theme's border.
TEST(psb_container_fill_takes_the_theme_border) {
    rec_reset();
    WLX_Context ctx;
    psb_ctx_init(&ctx, 200, 200);
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT, .back_color = PSB_FILL, .border_width = 2);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(rec_count_color(WLX_CMD_RECT_LINES, ctx.theme->border), 1);
    wlx_context_destroy(&ctx);
}

// With one side coloured, the other sides of that border take the theme's
// colour too: the sides are resolved after the fallback, not before.
TEST(psb_container_unset_sides_take_the_theme_border) {
    rec_reset();
    WLX_Context ctx;
    psb_ctx_init(&ctx, 200, 200);
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT, .back_color = PSB_FILL, .border_width = 1,
                     .border_color_top = PSB_ACCENT);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_TRUE(psb_has_rect(PSB_ACCENT, 0, 0, 200, 1, 0.5f));                    // top
    ASSERT_TRUE(psb_has_rect(ctx.theme->border, 0, 0, 1, 200, 0.5f));             // left
    ASSERT_TRUE(psb_has_rect(ctx.theme->border, 0, 199, 200, 1, 0.5f));           // bottom
    ASSERT_TRUE(psb_has_rect(ctx.theme->border, 199, 0, 1, 200, 0.5f));           // right
    wlx_context_destroy(&ctx);
}

// A slot's decor follows the same rule: a filled slot with a border width
// and no colour draws the theme's border, and a one-shot slot style's own
// border replaces the layout's for its slot.
TEST(psb_slot_decor_border_rules) {
    rec_reset();
    WLX_Context ctx;
    psb_ctx_init(&ctx, 200, 200);
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 2, WLX_VERT, .slot_back_color = PSB_FILL, .slot_border_width = 1);
    wlx_widget(&ctx);
    wlx_slot_style(&ctx, .back_color = PSB_FILL, .border_color = PSB_ACCENT, .border_width = 2);
    wlx_widget(&ctx);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(rec_count_color(WLX_CMD_RECT_LINES, ctx.theme->border), 1);   // the first slot
    ASSERT_EQ_INT(rec_count_color(WLX_CMD_RECT_LINES, PSB_ACCENT), 1);          // the styled one
    wlx_context_destroy(&ctx);
}

SUITE(per_side_border) {
    RUN_TEST(psb_resolve_uniform_stays_all_equal);
    RUN_TEST(psb_resolve_side_color_flips_all_equal);
    RUN_TEST(psb_resolve_width_negative_falls_back);
    RUN_TEST(psb_resolve_width_zero_switches_side_off);
    RUN_TEST(psb_resolve_width_explicit_wins);
    RUN_TEST(psb_widget_tint_hover_and_disabled);
    RUN_TEST(psb_widget_left_bar_records_one_span);
    RUN_TEST(psb_widget_uniform_no_regression);
    RUN_TEST(psb_container_glass_bevel_records_four_spans);
    RUN_TEST(psb_container_left_only_records_one_span);
    RUN_TEST(psb_thin_sides_follow_the_rule_of_thin_outlines);
    RUN_TEST(psb_side_without_a_colour_is_not_drawn);
    RUN_TEST(psb_container_uniform_no_regression);
    RUN_TEST(psb_container_uniform_rounded_no_regression);
    RUN_TEST(psb_container_fill_takes_the_theme_border);
    RUN_TEST(psb_container_unset_sides_take_the_theme_border);
    RUN_TEST(psb_slot_decor_border_rules);
}
