// test_fill_under_border.c - a fill under an opaque border stops at the
// border's centre line. Included from test_main.c (single TU build).
//
// Outlines lie inside their rect, so a fill as large as the rect would end
// on the border's outer edge, and an anti-aliased renderer blends the fill
// through that shared edge. The core draws the fill inset by half the
// border width, its corner radius reduced by as much; under a translucent
// or sub-pixel border the fill stays whole. Covered: the box (rounded,
// square, gradient, circle), the toggle track and the slider track.

#ifndef WOLLIX_H_
#define WOLLIX_IMPLEMENTATION
#include "wollix.h"
#endif
#ifndef TESTS_H_
#include "tests.h"
#endif

static int fb_find(WLX_Context *ctx, WLX_Cmd_Type t, int from) {
    for (size_t i = (size_t)from; i < ctx->arena.commands.count; i++)
        if (wlx_pool_commands(ctx)[i].type == t) return (int)i;
    return -1;
}

// The nearest command of type t before index `before`.
static int fb_find_back(WLX_Context *ctx, WLX_Cmd_Type t, int before) {
    for (int i = before - 1; i >= 0; i--)
        if (wlx_pool_commands(ctx)[i].type == t) return i;
    return -1;
}

static void fb_open(WLX_Context *ctx) {
    *ctx = (WLX_Context){0};
    ctx->backend = mock_backend();
    ctx->theme = &wlx_theme_dark;
    ctx->rect = wlx_rect(0, 0, 400, 300);
    test_frame_begin(ctx, 0, 0, false, false);
}

static void fb_close(WLX_Context *ctx) {
    test_frame_end(ctx);
    wlx_context_destroy(ctx);
}

static float fb_radius(WLX_Rect r, float roundness) {
    return roundness * (r.w < r.h ? r.w : r.h) * 0.5f;
}

static const WLX_Color FB_FILL   = { 20, 30, 40, 255 };
static const WLX_Color FB_BORDER = { 200, 210, 220, 255 };

TEST(fill_under_opaque_border_stops_at_its_centre_line) {
    WLX_Context ctx;
    fb_open(&ctx);
    // 100x40, roundness 0.5: corner radius 10. A 2 unit border: the fill
    // is the rect inset by 1, corner radius 9.
    WLX_Rect rect = { 10, 20, 100, 40 };
    wlx_draw_box(&ctx, rect, (WLX_Box_Style){
        .fill = FB_FILL, .border = FB_BORDER, .border_width = 2, .roundness = 0.5f });
    int fi = fb_find(&ctx, WLX_CMD_RECT_ROUNDED, 0);
    int li = fb_find(&ctx, WLX_CMD_RECT_ROUNDED_LINES, 0);
    ASSERT_TRUE(fi >= 0 && li > fi);
    WLX_Cmd *fill = &wlx_pool_commands(&ctx)[fi];
    WLX_Cmd *line = &wlx_pool_commands(&ctx)[li];
    ASSERT_EQ_F(11.0f, fill->data.rect_rounded.rect.x, 1e-5f);
    ASSERT_EQ_F(21.0f, fill->data.rect_rounded.rect.y, 1e-5f);
    ASSERT_EQ_F(98.0f, fill->data.rect_rounded.rect.w, 1e-5f);
    ASSERT_EQ_F(38.0f, fill->data.rect_rounded.rect.h, 1e-5f);
    ASSERT_EQ_F(9.0f, fb_radius(fill->data.rect_rounded.rect, fill->data.rect_rounded.roundness), 1e-4f);
    // The border keeps the whole rect and its radius.
    ASSERT_EQ_F(10.0f, line->data.rect_rounded_lines.rect.x, 0.0f);
    ASSERT_EQ_F(100.0f, line->data.rect_rounded_lines.rect.w, 0.0f);
    ASSERT_EQ_F(0.5f, line->data.rect_rounded_lines.roundness, 0.0f);
    fb_close(&ctx);
}

TEST(fill_under_square_border_stops_at_its_centre_line) {
    WLX_Context ctx;
    fb_open(&ctx);
    wlx_draw_box(&ctx, (WLX_Rect){ 10, 20, 100, 40 }, (WLX_Box_Style){
        .fill = FB_FILL, .border = FB_BORDER, .border_width = 1 });
    int fi = fb_find(&ctx, WLX_CMD_RECT, 0);
    ASSERT_TRUE(fi >= 0);
    WLX_Rect r = wlx_pool_commands(&ctx)[fi].data.rect.rect;
    ASSERT_EQ_F(10.5f, r.x, 1e-5f);
    ASSERT_EQ_F(20.5f, r.y, 1e-5f);
    ASSERT_EQ_F(99.0f, r.w, 1e-5f);
    ASSERT_EQ_F(39.0f, r.h, 1e-5f);
    fb_close(&ctx);
}

// A translucent border shows what is beneath it, and a border under 1 unit
// is drawn faded: under either, the fill stays whole. So it does under a
// border too thick for its rect, which fills the rect.
TEST(fill_stays_whole_under_a_translucent_thin_or_too_thick_border) {
    WLX_Context ctx;
    WLX_Rect rect = { 10, 20, 100, 40 };
    struct { WLX_Color border; float width; WLX_Rect rect; } cases[] = {
        { { 200, 210, 220, 128 }, 2.0f, rect },
        { FB_BORDER, 0.5f, rect },
        { FB_BORDER, 6.0f, { 10, 20, 100, 12 } },
    };
    for (size_t k = 0; k < sizeof cases / sizeof cases[0]; k++) {
        fb_open(&ctx);
        wlx_draw_box(&ctx, cases[k].rect, (WLX_Box_Style){
            .fill = FB_FILL, .border = cases[k].border,
            .border_width = cases[k].width, .roundness = 0.5f });
        int fi = fb_find(&ctx, WLX_CMD_RECT_ROUNDED, 0);
        ASSERT_TRUE(fi >= 0);
        WLX_Cmd *fill = &wlx_pool_commands(&ctx)[fi];
        ASSERT_EQ_F(cases[k].rect.x, fill->data.rect_rounded.rect.x, 0.0f);
        ASSERT_EQ_F(cases[k].rect.w, fill->data.rect_rounded.rect.w, 0.0f);
        ASSERT_EQ_F(cases[k].rect.h, fill->data.rect_rounded.rect.h, 0.0f);
        ASSERT_EQ_F(0.5f, fill->data.rect_rounded.roundness, 0.0f);
        fb_close(&ctx);
    }
}

// A gradient fill moves in with its stops: each row inside keeps the colour
// the whole-rect gradient gave it.
TEST(gradient_under_opaque_border_keeps_its_rows) {
    WLX_Context ctx;
    fb_open(&ctx);
    // 40 tall, a 4 unit border: the fill starts 2 in, 2/40 of the way down.
    wlx_draw_box(&ctx, (WLX_Rect){ 10, 20, 100, 40 }, (WLX_Box_Style){
        .gradient_top = { 0, 0, 0, 255 }, .gradient_bottom = { 200, 0, 0, 255 },
        .border = FB_BORDER, .border_width = 4, .roundness = 0.5f });
    int gi = fb_find(&ctx, WLX_CMD_GRADIENT_V, 0);
    ASSERT_TRUE(gi >= 0);
    WLX_Cmd *g = &wlx_pool_commands(&ctx)[gi];
    ASSERT_EQ_F(22.0f, g->data.gradient_v.rect.y, 1e-5f);
    ASSERT_EQ_F(36.0f, g->data.gradient_v.rect.h, 1e-5f);
    ASSERT_EQ_INT(10, g->data.gradient_v.top.r);
    ASSERT_EQ_INT(190, g->data.gradient_v.bottom.r);
    fb_close(&ctx);
}

// A full circle stays a circle: the inset square keeps roundness 1 exactly,
// so it still takes the circle path, at the radius less half the border.
TEST(circle_under_opaque_border_stays_a_circle) {
    WLX_Context ctx;
    fb_open(&ctx);
    wlx_draw_box(&ctx, (WLX_Rect){ 10, 20, 40, 40 }, (WLX_Box_Style){
        .fill = FB_FILL, .border = FB_BORDER, .border_width = 2, .roundness = 1.0f });
    int ci = fb_find(&ctx, WLX_CMD_CIRCLE, 0);
    ASSERT_TRUE(ci >= 0);
    ASSERT_EQ_F(19.0f, wlx_pool_commands(&ctx)[ci].data.circle.radius, 1e-5f);
    ASSERT_EQ_F(30.0f, wlx_pool_commands(&ctx)[ci].data.circle.cx, 1e-5f);
    ASSERT_EQ_INT(-1, fb_find(&ctx, WLX_CMD_RECT_ROUNDED, 0));
    fb_close(&ctx);
}

// The toggle and slider tracks: the fill just before the track's border
// is the border's rect inset by half the border.
static void fb_check_track(WLX_Context *ctx, float border_width) {
    int li = fb_find(ctx, WLX_CMD_RECT_ROUNDED_LINES, 0);
    ASSERT_TRUE(li >= 0);
    int fi = fb_find_back(ctx, WLX_CMD_RECT_ROUNDED, li);
    ASSERT_TRUE(fi >= 0);
    WLX_Cmd *line = &wlx_pool_commands(ctx)[li];
    WLX_Cmd *fill = &wlx_pool_commands(ctx)[fi];
    WLX_Rect t = line->data.rect_rounded_lines.rect;
    WLX_Rect f = fill->data.rect_rounded.rect;
    float half = border_width * 0.5f;
    ASSERT_EQ_F(t.x + half, f.x, 1e-4f);
    ASSERT_EQ_F(t.y + half, f.y, 1e-4f);
    ASSERT_EQ_F(t.w - border_width, f.w, 1e-4f);
    ASSERT_EQ_F(t.h - border_width, f.h, 1e-4f);
    ASSERT_EQ_F(fb_radius(t, line->data.rect_rounded_lines.roundness) - half,
                fb_radius(f, fill->data.rect_rounded.roundness), 1e-4f);
}

TEST(toggle_track_fill_stops_under_its_border) {
    WLX_Context ctx;
    fb_open(&ctx);
    bool on = true;
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_toggle(&ctx, "Toggle", &on, .border_width = 2, .border_color = FB_BORDER);
    wlx_layout_end(&ctx);
    fb_check_track(&ctx, 2.0f);
    fb_close(&ctx);
}

TEST(slider_track_fill_stops_under_its_border) {
    WLX_Context ctx;
    fb_open(&ctx);
    float v = 0.5f;
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_slider(&ctx, "Slider", &v, .track_height = 12, .roundness = 0.5f,
               .border_width = 2, .border_color = FB_BORDER);
    wlx_layout_end(&ctx);
    fb_check_track(&ctx, 2.0f);
    fb_close(&ctx);
}

SUITE(fill_under_border) {
    RUN_TEST(fill_under_opaque_border_stops_at_its_centre_line);
    RUN_TEST(fill_under_square_border_stops_at_its_centre_line);
    RUN_TEST(fill_stays_whole_under_a_translucent_thin_or_too_thick_border);
    RUN_TEST(gradient_under_opaque_border_keeps_its_rows);
    RUN_TEST(circle_under_opaque_border_stays_a_circle);
    RUN_TEST(toggle_track_fill_stops_under_its_border);
    RUN_TEST(slider_track_fill_stops_under_its_border);
}
