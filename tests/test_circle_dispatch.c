// test_circle_dispatch.c - tests for core circle/ring dispatch routing.
// Included from test_main.c (single TU build).

// ============================================================================
// Local recording stubs for dispatch verification
// ============================================================================

static int _cd_circle_count;
static int _cd_last_segments;       // of the latest call to any of the stubs
static float _cd_last_roundness;    // of the latest rounded rect or outline
static float _cd_last_circle_cx;
static float _cd_last_circle_cy;
static float _cd_last_circle_radius;

static void cd_rec_draw_circle(float cx, float cy, float radius, int segments, WLX_Color c, void *user) {
    (void)user;
    _cd_circle_count++;
    _cd_last_circle_cx = cx;
    _cd_last_circle_cy = cy;
    _cd_last_circle_radius = radius;
    _cd_last_segments = segments;
    (void)c;
}

static int _cd_ring_count;
static float _cd_last_ring_inner_r;
static float _cd_last_ring_outer_r;

static void cd_rec_draw_ring(float cx, float cy, float inner_r, float outer_r, int segments, WLX_Color c, void *user) {
    (void)user;
    _cd_ring_count++;
    _cd_last_segments = segments;
    (void)cx; (void)cy; (void)c;
    _cd_last_ring_inner_r = inner_r;
    _cd_last_ring_outer_r = outer_r;
}

static int _cd_rounded_count;

static void cd_rec_draw_rect_rounded(WLX_Rect r, float roundness, int segments, WLX_Color c, void *user) {
    (void)user;
    _cd_rounded_count++;
    _cd_last_segments = segments;
    _cd_last_roundness = roundness;
    (void)r; (void)c;
}

static int _cd_rounded_lines_count;

static void cd_rec_draw_rect_rounded_lines(WLX_Rect r, float roundness, int segments, float thick, WLX_Color c, void *user) {
    (void)user;
    _cd_rounded_lines_count++;
    _cd_last_segments = segments;
    _cd_last_roundness = roundness;
    (void)r; (void)thick; (void)c;
}

static void cd_reset(void) {
    _cd_circle_count = 0;
    _cd_last_segments = 0;
    _cd_last_roundness = 0;
    _cd_ring_count = 0;
    _cd_rounded_count = 0;
    _cd_rounded_lines_count = 0;
    _cd_last_circle_cx = 0;
    _cd_last_circle_cy = 0;
    _cd_last_circle_radius = 0;
    _cd_last_ring_inner_r = 0;
    _cd_last_ring_outer_r = 0;
}

// ============================================================================
// Tests
// ============================================================================

TEST(circle_routing_calls_draw_circle) {
    cd_reset();
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    ctx.backend.draw_circle = cd_rec_draw_circle;
    ctx.backend.draw_rect_rounded = cd_rec_draw_rect_rounded;

    WLX_Rect sq = {10, 20, 30, 30};
    WLX_Color white = {255, 255, 255, 255};
    test_frame_begin(&ctx, -5, -5, false, false);
    wlx_draw_rect_rounded(&ctx, sq, 1.0f, 16, white);
    test_frame_end(&ctx);   // the replay reaches the backend
    ASSERT_EQ_INT(1, _cd_circle_count);
    ASSERT_EQ_INT(0, _cd_rounded_count);
    ASSERT_EQ_F(25.0f, _cd_last_circle_cx, 0.01f);
    ASSERT_EQ_F(35.0f, _cd_last_circle_cy, 0.01f);
    ASSERT_EQ_F(15.0f, _cd_last_circle_radius, 0.01f);
    wlx_context_destroy(&ctx);
}

TEST(ring_routing_calls_draw_ring) {
    cd_reset();
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    ctx.backend.draw_ring = cd_rec_draw_ring;
    ctx.backend.draw_rect_rounded_lines = cd_rec_draw_rect_rounded_lines;

    WLX_Rect sq = {10, 20, 40, 40};
    WLX_Color white = {255, 255, 255, 255};
    test_frame_begin(&ctx, -5, -5, false, false);
    wlx_draw_rect_rounded_lines(&ctx, sq, 1.0f, 16, 2.0f, white);
    test_frame_end(&ctx);   // the replay reaches the backend
    ASSERT_EQ_INT(1, _cd_ring_count);
    ASSERT_EQ_INT(0, _cd_rounded_lines_count);
    ASSERT_EQ_F(18.0f, _cd_last_ring_inner_r, 0.01f);
    ASSERT_EQ_F(20.0f, _cd_last_ring_outer_r, 0.01f);
    wlx_context_destroy(&ctx);
}

TEST(null_fallback_circle_uses_rect_rounded) {
    cd_reset();
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    ctx.backend.draw_circle = NULL;
    ctx.backend.draw_rect_rounded = cd_rec_draw_rect_rounded;

    WLX_Rect sq = {0, 0, 20, 20};
    WLX_Color white = {255, 255, 255, 255};
    test_frame_begin(&ctx, -5, -5, false, false);
    wlx_draw_rect_rounded(&ctx, sq, 1.0f, 16, white);
    test_frame_end(&ctx);   // the replay reaches the backend
    ASSERT_EQ_INT(0, _cd_circle_count);
    ASSERT_EQ_INT(1, _cd_rounded_count);
    wlx_context_destroy(&ctx);
}

TEST(null_fallback_ring_uses_rect_rounded_lines) {
    cd_reset();
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    ctx.backend.draw_ring = NULL;
    ctx.backend.draw_rect_rounded_lines = cd_rec_draw_rect_rounded_lines;

    WLX_Rect sq = {0, 0, 20, 20};
    WLX_Color white = {255, 255, 255, 255};
    test_frame_begin(&ctx, -5, -5, false, false);
    wlx_draw_rect_rounded_lines(&ctx, sq, 1.0f, 16, 1.0f, white);
    test_frame_end(&ctx);   // the replay reaches the backend
    ASSERT_EQ_INT(0, _cd_ring_count);
    ASSERT_EQ_INT(1, _cd_rounded_lines_count);
    wlx_context_destroy(&ctx);
}

TEST(nonsquare_rect_bypasses_circle) {
    cd_reset();
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    ctx.backend.draw_circle = cd_rec_draw_circle;
    ctx.backend.draw_rect_rounded = cd_rec_draw_rect_rounded;

    WLX_Rect wide = {0, 0, 40, 20};
    WLX_Color white = {255, 255, 255, 255};
    test_frame_begin(&ctx, -5, -5, false, false);
    wlx_draw_rect_rounded(&ctx, wide, 1.0f, 16, white);
    test_frame_end(&ctx);   // the replay reaches the backend
    ASSERT_EQ_INT(0, _cd_circle_count);
    ASSERT_EQ_INT(1, _cd_rounded_count);
    wlx_context_destroy(&ctx);
}

TEST(low_roundness_bypasses_circle) {
    cd_reset();
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    ctx.backend.draw_circle = cd_rec_draw_circle;
    ctx.backend.draw_rect_rounded = cd_rec_draw_rect_rounded;

    WLX_Rect sq = {0, 0, 20, 20};
    WLX_Color white = {255, 255, 255, 255};
    test_frame_begin(&ctx, -5, -5, false, false);
    wlx_draw_rect_rounded(&ctx, sq, 0.5f, 16, white);
    test_frame_end(&ctx);   // the replay reaches the backend
    ASSERT_EQ_INT(0, _cd_circle_count);
    ASSERT_EQ_INT(1, _cd_rounded_count);
    wlx_context_destroy(&ctx);
}

// One shape, filled or outlined, by the stubs above.
static void cd_draw(WLX_Context *ctx, bool outline, WLX_Rect r, float roundness, int segments) {
    cd_reset();
    test_frame_begin(ctx, -5, -5, false, false);
    if (outline) wlx_draw_rect_rounded_lines(ctx, r, roundness, segments, 2.0f, (WLX_Color){ 255, 255, 255, 255 });
    else         wlx_draw_rect_rounded(ctx, r, roundness, segments, (WLX_Color){ 255, 255, 255, 255 });
    test_frame_end(ctx);
}

static void cd_init(WLX_Context *ctx) {
    test_ctx_init(ctx, 400, 300);
    ctx->backend.draw_circle = cd_rec_draw_circle;
    ctx->backend.draw_ring = cd_rec_draw_ring;
    ctx->backend.draw_rect_rounded = cd_rec_draw_rect_rounded;
    ctx->backend.draw_rect_rounded_lines = cd_rec_draw_rect_rounded_lines;
}

// A caller names the segments of a corner. As those of a whole circle, few of
// them would draw a polygon, so it gets 16; 0 is the backend's own choice. A
// corner keeps the number.
TEST(circle_has_at_least_16_segments) {
    static const struct { int asked, circle; } t[] = {
        { 1, 16 }, { 8, 16 }, { 15, 16 }, { 16, 16 }, { 36, 36 }, { 0, 0 },
    };
    WLX_Context ctx;
    cd_init(&ctx);
    for (int outline = 0; outline < 2; outline++) {
        for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) {
            cd_draw(&ctx, outline, (WLX_Rect){ 0, 0, 20, 20 }, 1.0f, t[i].asked);
            ASSERT_EQ_INT(1, outline ? _cd_ring_count : _cd_circle_count);
            ASSERT_EQ_INT(t[i].circle, _cd_last_segments);
            cd_draw(&ctx, outline, (WLX_Rect){ 0, 0, 40, 20 }, 1.0f, t[i].asked);
            ASSERT_EQ_INT(1, outline ? _cd_rounded_lines_count : _cd_rounded_count);
            ASSERT_EQ_INT(t[i].asked, _cd_last_segments);
        }
    }
    wlx_context_destroy(&ctx);
}

// No backend is handed a roundness outside 0 to 1: a browser's canvas stops at
// a negative radius.
TEST(roundness_stays_from_0_to_1) {
    const struct { float asked, drawn; } t[] = {   // not static: MSVC's NAN is no constant
        { -0.5f, 0.0f }, { -3.0f, 0.0f }, { NAN, 0.0f }, { 0.0f, 0.0f },
        { 0.3f, 0.3f }, { 1.0f, 1.0f }, { 2.5f, 1.0f },
    };
    WLX_Context ctx;
    cd_init(&ctx);
    for (int outline = 0; outline < 2; outline++) {
        for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) {
            cd_draw(&ctx, outline, (WLX_Rect){ 0, 0, 40, 20 }, t[i].asked, 8);
            ASSERT_EQ_INT(1, outline ? _cd_rounded_lines_count : _cd_rounded_count);
            ASSERT_TRUE(_cd_last_roundness == t[i].drawn);
            // A square one past 1 is still a circle.
            cd_draw(&ctx, outline, (WLX_Rect){ 0, 0, 20, 20 }, t[i].asked, 8);
            ASSERT_EQ_INT(t[i].drawn == 1.0f ? 1 : 0, outline ? _cd_ring_count : _cd_circle_count);
        }
    }
    wlx_context_destroy(&ctx);
}

// A box without a size is no circle: Raylib lights a pixel for a radius of 0.
TEST(empty_box_is_not_a_circle) {
    WLX_Context ctx;
    cd_init(&ctx);
    cd_draw(&ctx, false, (WLX_Rect){ 10, 10, 0, 0 }, 1.0f, 16);
    ASSERT_EQ_INT(0, _cd_circle_count);
    cd_draw(&ctx, false, (WLX_Rect){ 10, 10, 0, 0.4f }, 1.0f, 16);
    ASSERT_EQ_INT(0, _cd_circle_count);
    cd_draw(&ctx, false, (WLX_Rect){ 10, 10, 0.4f, 0.4f }, 1.0f, 16);
    ASSERT_EQ_INT(1, _cd_circle_count);
    wlx_context_destroy(&ctx);
}

TEST(toggle_routes_thumb_through_draw_circle) {
    cd_reset();
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.backend.draw_circle = cd_rec_draw_circle;
    ctx.backend.draw_rect_rounded = cd_rec_draw_rect_rounded;
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    bool val = true;

    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_toggle(&ctx, "Test", &val);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_TRUE(_cd_circle_count >= 1);
    wlx_context_destroy(&ctx);
}

TEST(radio_routes_ring_through_draw_ring) {
    cd_reset();
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.backend.draw_ring = cd_rec_draw_ring;
    ctx.backend.draw_rect_rounded_lines = cd_rec_draw_rect_rounded_lines;
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    int active = 0;

    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_radio(&ctx, "A", &active, 0);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_TRUE(_cd_ring_count >= 1);
    wlx_context_destroy(&ctx);
}

TEST(toggle_fallback_without_circle) {
    cd_reset();
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.backend.draw_circle = NULL;
    ctx.backend.draw_rect_rounded = cd_rec_draw_rect_rounded;
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    bool val = true;

    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_toggle(&ctx, "Test", &val);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(0, _cd_circle_count);
    ASSERT_TRUE(_cd_rounded_count >= 1);
    wlx_context_destroy(&ctx);
}

TEST(radio_fallback_without_ring) {
    cd_reset();
    WLX_Context ctx = {0};
    ctx.backend = mock_backend();
    ctx.backend.draw_ring = NULL;
    ctx.backend.draw_rect_rounded_lines = cd_rec_draw_rect_rounded_lines;
    ctx.theme = &wlx_theme_dark;
    ctx.rect = wlx_rect(0, 0, 400, 300);
    int active = 0;

    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_radio(&ctx, "A", &active, 0);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(0, _cd_ring_count);
    ASSERT_TRUE(_cd_rounded_lines_count >= 1);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Suite
// ============================================================================

SUITE(circle_dispatch) {
    RUN_TEST(circle_routing_calls_draw_circle);
    RUN_TEST(ring_routing_calls_draw_ring);
    RUN_TEST(null_fallback_circle_uses_rect_rounded);
    RUN_TEST(null_fallback_ring_uses_rect_rounded_lines);
    RUN_TEST(nonsquare_rect_bypasses_circle);
    RUN_TEST(low_roundness_bypasses_circle);
    RUN_TEST(circle_has_at_least_16_segments);
    RUN_TEST(roundness_stays_from_0_to_1);
    RUN_TEST(empty_box_is_not_a_circle);
    RUN_TEST(toggle_routes_thumb_through_draw_circle);
    RUN_TEST(radio_routes_ring_through_draw_ring);
    RUN_TEST(toggle_fallback_without_circle);
    RUN_TEST(radio_fallback_without_ring);
}
