// test_app_drawing.c - the drawing functions an application calls between its
// widgets: what the backend is handed for them.
// Included from test_main.c (single TU build).
//
// Thickness: an outline or a line below 1 px arrives 1 px thick and fainter to
// match, one of 0 or less not at all, and a circle's outline is never thicker
// than its radius. The mock backend checks the same for whatever else the runner
// draws (mock_check_stroke, mock_check_ring).
//
// Boxes: one with a side below 0, an outline round an empty one and a texture
// without a size reach no backend. Order and clip: what is drawn takes its place
// among the widgets.

typedef enum { AD_NONE, AD_LINES, AD_ROUNDED_LINES, AD_RING, AD_LINE } AD_Kind;

typedef struct {
    AD_Kind   kind;
    int       calls;
    float     thick, inner, outer;
    WLX_Color color;
} AD_Got;
static AD_Got ad_got;

static void ad_take(AD_Kind kind, float thick, WLX_Color c) {
    ad_got.kind = kind;
    ad_got.calls++;
    ad_got.thick = thick;
    ad_got.color = c;
}
static void ad_lines(WLX_Rect r, float thick, WLX_Color c, void *user) {
    (void)r; (void)user;
    ad_take(AD_LINES, thick, c);
}
static void ad_rounded_lines(WLX_Rect r, float roundness, int segments, float thick, WLX_Color c, void *user) {
    (void)r; (void)roundness; (void)segments; (void)user;
    ad_take(AD_ROUNDED_LINES, thick, c);
}
static void ad_ring(float cx, float cy, float inner_r, float outer_r, int segments, WLX_Color c, void *user) {
    (void)cx; (void)cy; (void)segments; (void)user;
    ad_take(AD_RING, outer_r - inner_r, c);
    ad_got.inner = inner_r;
    ad_got.outer = outer_r;
}
static void ad_line(float x1, float y1, float x2, float y2, float thick, WLX_Color c, void *user) {
    (void)x1; (void)y1; (void)x2; (void)y2; (void)user;
    ad_take(AD_LINE, thick, c);
}

static void ad_init(WLX_Context *ctx) {
    test_ctx_init(ctx, 200, 200);
    ctx->backend.draw_rect_lines = ad_lines;
    ctx->backend.draw_rect_rounded_lines = ad_rounded_lines;
    ctx->backend.draw_ring = ad_ring;
    ctx->backend.draw_line = ad_line;
}

#define AD_COLOR ((WLX_Color){ 10, 20, 30, 200 })

// What one frame hands the backend for one stroke in a 40 px box.
static AD_Got ad_stroke(WLX_Context *ctx, AD_Kind kind, float thick) {
    WLX_Rect box = { 10, 10, 40, 40 };
    memset(&ad_got, 0, sizeof ad_got);
    test_frame_begin(ctx, 0, 0, false, false);
    if (kind == AD_LINES)         wlx_draw_rect_lines(ctx, box, thick, AD_COLOR);
    if (kind == AD_ROUNDED_LINES) wlx_draw_rect_rounded_lines(ctx, box, 0.5f, 8, thick, AD_COLOR);
    if (kind == AD_RING)          wlx_draw_rect_rounded_lines(ctx, box, 1.0f, 8, thick, AD_COLOR);
    if (kind == AD_LINE)          wlx_draw_line(ctx, 10, 10, 50, 30, thick, AD_COLOR);
    test_frame_end(ctx);
    return ad_got;
}

TEST(stroke_thickness_rule_for_every_outline_and_line) {
    const struct { float asked, drawn; int alpha; } t[] = {   // not static: MSVC's NAN is no constant
        { 2.0f,  2.0f, 200 }, { 1.5f, 1.5f, 200 }, { 1.0f, 1.0f, 200 },
        { 0.5f,  1.0f, 100 }, { 0.1f, 1.0f, 20 },
        { 0.0f,  0.0f, 0 },   { -1.0f, 0.0f, 0 },  { NAN, 0.0f, 0 },
    };
    WLX_Context ctx;
    ad_init(&ctx);
    for (AD_Kind kind = AD_LINES; kind <= AD_LINE; kind++) {
        for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) {
            AD_Got g = ad_stroke(&ctx, kind, t[i].asked);
            ASSERT_EQ_INT(t[i].drawn > 0.0f ? 1 : 0, g.calls);
            if (g.calls == 0) continue;
            ASSERT_EQ_INT(kind, g.kind);
            ASSERT_EQ_F(t[i].drawn, g.thick, 0.0001f);
            ASSERT_EQ_INT(t[i].alpha, g.color.a);
            ASSERT_EQ_INT(10, g.color.r);
            ASSERT_EQ_INT(30, g.color.b);
        }
    }
    wlx_context_destroy(&ctx);
}

// Half as thick as its box or more: a circle becomes a disc of the same
// size. The other outlines are filled by the backend, which has to be handed the
// thickness as it is.
TEST(stroke_too_thick_for_its_box_stays_inside) {
    WLX_Context ctx;
    ad_init(&ctx);
    static const float thick[] = { 19.0f, 20.0f, 30.0f, 50.0f };
    for (int i = 0; i < 4; i++) {
        AD_Got g = ad_stroke(&ctx, AD_RING, thick[i]);
        ASSERT_EQ_INT(1, g.calls);
        ASSERT_EQ_F(20.0f, g.outer, 0.0001f);
        ASSERT_EQ_F(i == 0 ? 1.0f : 0.0f, g.inner, 0.0001f);
        ASSERT_EQ_F(thick[i], ad_stroke(&ctx, AD_LINES, thick[i]).thick, 0.0001f);
        ASSERT_EQ_F(thick[i], ad_stroke(&ctx, AD_ROUNDED_LINES, thick[i]).thick, 0.0001f);
    }
    wlx_context_destroy(&ctx);
}

// A widget whose border is thinner than 1 px, a circle's included: the
// same rule, and the fill under it stays whole.
TEST(stroke_of_a_widget_follows_the_rule) {
    WLX_Context ctx;
    ad_init(&ctx);
    for (int round = 0; round < 2; round++) {
        memset(&ad_got, 0, sizeof ad_got);
        test_frame_begin(&ctx, 0, 0, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0);
        wlx_widget(&ctx, .width = 40, .height = 40, .border_width = 0.5f, .roundness = round ? 1.0f : 0.0f,
            .border_color = AD_COLOR, .back_color = (WLX_Color){ 1, 2, 3, 255 });
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        ASSERT_EQ_INT(1, ad_got.calls);
        ASSERT_EQ_INT(round ? AD_RING : AD_LINES, ad_got.kind);
        ASSERT_EQ_F(1.0f, ad_got.thick, 0.0001f);
        ASSERT_EQ_INT(100, ad_got.color.a);
    }
    wlx_context_destroy(&ctx);
}

// What one call hands a recording backend: how many draws of any kind.
static size_t ad_draws(WLX_Context *ctx, int call, WLX_Rect box, WLX_Texture texture, WLX_Rect src) {
    rec_reset();
    rec_frame_begin(ctx, 0, 0, false, false);
    switch (call) {
        case 0: wlx_draw_rect(ctx, box, AD_COLOR); break;
        case 1: wlx_draw_rect_rounded(ctx, box, 0.5f, 8, AD_COLOR); break;
        case 2: wlx_draw_rect_rounded(ctx, box, 1.0f, 8, AD_COLOR); break;
        case 3: wlx_draw_texture(ctx, texture, src, box, WLX_WHITE); break;
        case 4: wlx_draw_rect_lines(ctx, box, 2, AD_COLOR); break;
        case 5: wlx_draw_rect_rounded_lines(ctx, box, 0.5f, 8, 2, AD_COLOR); break;
        case 6: wlx_draw_rect_rounded_lines(ctx, box, 1.0f, 8, 2, AD_COLOR); break;
    }
    rec_frame_end(ctx);
    return rec_len;
}

TEST(draw_a_box_with_nothing_in_it) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 200, 200);
    WLX_Texture texture = { .handle = 7, .width = 8, .height = 8 };
    WLX_Rect all = { 0, 0, 8, 8 };
    const WLX_Rect inverted[] = {
        { 50, 50, -10, 20 }, { 50, 50, 20, -10 }, { 50, 50, -10, -10 }, { 50, 50, NAN, 20 }, { 50, 50, 20, NAN },
    };
    static const WLX_Rect empty[] = { { 50, 50, 0, 20 }, { 50, 50, 20, 0 }, { 50, 50, 0, 0 } };
    for (int call = 0; call < 7; call++) {
        ASSERT_EQ_INT(1, (long)ad_draws(&ctx, call, (WLX_Rect){ 50, 50, 20, 20 }, texture, all));
        for (int i = 0; i < 5; i++) ASSERT_EQ_INT(0, (long)ad_draws(&ctx, call, inverted[i], texture, all));
        // An outline's stroke would show beside an empty box; a fill shows nothing.
        if (call < 4) continue;
        for (int i = 0; i < 3; i++) ASSERT_EQ_INT(0, (long)ad_draws(&ctx, call, empty[i], texture, all));
    }
    wlx_context_destroy(&ctx);
}

TEST(draw_a_texture_that_is_not_there) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 200, 200);
    WLX_Rect box = { 50, 50, 20, 20 }, all = { 0, 0, 8, 8 };
    static const WLX_Texture not_loaded[] = {
        { 0 }, { .handle = 7, .width = 0, .height = 8 }, { .handle = 7, .width = 8, .height = 0 },
        { .handle = 7, .width = -1, .height = -1 },
    };
    for (int i = 0; i < 4; i++) ASSERT_EQ_INT(0, (long)ad_draws(&ctx, 3, box, not_loaded[i], all));
    WLX_Texture texture = { .handle = 7, .width = 8, .height = 8 };
    ASSERT_EQ_INT(0, (long)ad_draws(&ctx, 3, box, texture, (WLX_Rect){ 0, 0, 0, 8 }));
    ASSERT_EQ_INT(0, (long)ad_draws(&ctx, 3, box, texture, (WLX_Rect){ 0, 0, 8, 0 }));
    ASSERT_EQ_INT(0, (long)ad_draws(&ctx, 3, box, texture, (WLX_Rect){ 0, 0, -8, 8 }));
    ASSERT_EQ_INT(0, (long)ad_draws(&ctx, 3, box, texture, (WLX_Rect){ 0, 0, 8, NAN }));
    ASSERT_EQ_INT(1, (long)ad_draws(&ctx, 3, box, texture, all));
    // A negative source height is a flip, and reaches the backend as it is.
    ASSERT_EQ_INT(1, (long)ad_draws(&ctx, 3, box, texture, (WLX_Rect){ 0, 2, 8, -4 }));
    ASSERT_EQ_RECT(rec_last(WLX_CMD_TEXTURE)->src, ((WLX_Rect){ 0, 2, 8, -4 }), 0.0f);
    wlx_context_destroy(&ctx);
}

// The order is the calls' order, widgets included; a scroll panel clips and
// scrolls what is drawn in it; an overlay's comes after everything below it.
TEST(draw_takes_its_place_among_the_widgets) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 200, 200);
    WLX_Color widget = { 1, 0, 0, 255 }, under = { 2, 0, 0, 255 }, over = { 3, 0, 0, 255 };
    WLX_Color panel = { 4, 0, 0, 255 }, popup = { 5, 0, 0, 255 }, last = { 6, 0, 0, 255 };
    WLX_Rect box = { 10, 10, 20, 20 };
    rec_reset();
    rec_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 2, WLX_VERT);
        wlx_draw_rect(&ctx, box, under);
        wlx_widget(&ctx, .height = 40, .back_color = widget);
        wlx_draw_line(&ctx, 10, 10, 30, 30, 2, over);
        wlx_overlay_begin(&ctx, 1, ((WLX_Rect){ 20, 20, 60, 60 }));
            wlx_draw_rect(&ctx, box, popup);
            wlx_widget(&ctx, .height = 10);
        wlx_overlay_end(&ctx);
        wlx_scroll_panel_begin(&ctx, 400.0f);
            wlx_draw_rect(&ctx, box, panel);
        wlx_scroll_panel_end(&ctx);
    wlx_layout_end(&ctx);
    wlx_draw_rect(&ctx, box, last);
    rec_frame_end(&ctx);

    int at[6];
    WLX_Color order[6] = { under, widget, over, panel, last, popup };
    for (int i = 0; i < 6; i++) {
        at[i] = -1;
        for (int k = 0; k < (int)rec_len; k++) if (wlx_color_eq(rec_log[k].color, order[i])) at[i] = k;
        ASSERT_TRUE(at[i] >= 0);
        if (i > 0) ASSERT_TRUE(at[i] > at[i - 1]);
    }
    int open = 0, clipped[6] = { 0 };
    for (int i = 0; i < (int)rec_len; i++) {
        if (rec_log[i].type == WLX_CMD_SCISSOR_BEGIN) open++;
        if (rec_log[i].type == WLX_CMD_SCISSOR_END) open--;
        for (int k = 0; k < 6; k++) if (i == at[k]) clipped[k] = open;
    }
    static const int wanted[6] = { 0, 0, 0, 1, 0, 1 };
    for (int k = 0; k < 6; k++) ASSERT_EQ_INT(wanted[k], clipped[k]);
    wlx_context_destroy(&ctx);
}

#include "fixtures/example_draw_shapes.h"

// The example of the docs: a level below 0 shows no charge, and the opacity
// around it reaches all it draws.
TEST(draw_shapes_example_of_the_docs) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 200, 200);
    for (int i = 0; i < 4; i++) {
        static const float level[] = { 1.0f, 0.5f, -0.2f, 0.5f };
        rec_reset();
        rec_frame_begin(&ctx, 0, 0, false, false);
        if (i == 3) wlx_push_opacity(&ctx, 0.5f);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        battery(&ctx, level[i]);
        wlx_layout_end(&ctx);
        if (i == 3) wlx_pop_opacity(&ctx);
        rec_frame_end(&ctx);
        ASSERT_EQ_INT(1, (long)rec_count(WLX_CMD_RECT_ROUNDED_LINES));
        ASSERT_EQ_INT(i == 2 ? 1 : 2, (long)rec_count(WLX_CMD_RECT));
        if (i != 2) ASSERT_EQ_F(36.0f * level[i], rec_last(WLX_CMD_RECT)->rect.w, 0.001f);
        ASSERT_EQ_INT(i == 3 ? 127 : 255, rec_nth(WLX_CMD_RECT_ROUNDED_LINES, 0)->color.a);
        ASSERT_EQ_INT(i == 3 ? 127 : 255, rec_nth(WLX_CMD_RECT, 0)->color.a);
    }
    wlx_context_destroy(&ctx);
}

SUITE(app_drawing) {
    RUN_TEST(stroke_thickness_rule_for_every_outline_and_line);
    RUN_TEST(stroke_too_thick_for_its_box_stays_inside);
    RUN_TEST(stroke_of_a_widget_follows_the_rule);
    RUN_TEST(draw_a_box_with_nothing_in_it);
    RUN_TEST(draw_a_texture_that_is_not_there);
    RUN_TEST(draw_takes_its_place_among_the_widgets);
    RUN_TEST(draw_shapes_example_of_the_docs);
}
