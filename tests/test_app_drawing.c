// test_app_drawing.c - the drawing functions an application calls between its
// widgets: what the backend is handed for them.
// Included from test_main.c (single TU build).
//
// Thickness: an outline or a line below 1 px arrives 1 px thick and fainter to
// match, one of 0 or less not at all, and a circle's outline is never thicker
// than its radius. The mock backend checks the same for whatever else the runner
// draws (mock_check_stroke, mock_check_ring).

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
    static const struct { float asked, drawn; int alpha; } t[] = {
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

SUITE(app_drawing) {
    RUN_TEST(stroke_thickness_rule_for_every_outline_and_line);
    RUN_TEST(stroke_too_thick_for_its_box_stays_inside);
    RUN_TEST(stroke_of_a_widget_follows_the_rule);
}
