// test_glyph_widgets.c - the checkbox, toggle and radio share one frame
// (wlx_glyph_widget_begin / _end): the label wraps into the full content
// height, the glyph follows the content alignment and shrinks in a slot
// shorter than the font, and each returns whether it changed something.
// Included from test_main.c (single TU build).

typedef enum { GW_CHECKBOX, GW_TOGGLE, GW_RADIO, GW_KIND_COUNT } GW_Kind;

static const char *const gw_names[GW_KIND_COUNT] = { "checkbox", "toggle", "radio" };

// How a case draws its widget: alignment, label wrapping, content padding.
typedef struct { WLX_Align align; bool wrap; float pad; } GW_Look;

// One glyph widget, no border (so the glyph's first command is its rect),
// from one source line per kind across frames.
static bool gw_draw(WLX_Context *ctx, GW_Kind k, const char *label, GW_Look look,
                    bool *flag, int *active, int index) {
    switch (k) {
    case GW_CHECKBOX: return wlx_checkbox(ctx, label, flag, .content_align = look.align,
                          .wrap = look.wrap, .content_padding = look.pad, .border_width = 0);
    case GW_TOGGLE:   return wlx_toggle(ctx, label, flag, .content_align = look.align,
                          .wrap = look.wrap, .content_padding = look.pad, .border_width = 0);
    case GW_RADIO:    return wlx_radio(ctx, label, active, index, .content_align = look.align,
                          .wrap = look.wrap, .content_padding = look.pad);
    default:          return false;
    }
}

// Commands of type t in [from, to).
static int gw_count(WLX_Context *ctx, size_t from, size_t to, WLX_Cmd_Type t) {
    int n = 0;
    for (size_t i = from; i < to; i++) if (wlx_pool_commands(ctx)[i].type == t) n++;
    return n;
}

// The glyph's rect: the first fill, rounded fill, ring or rounded outline
// the widget records.
static WLX_Rect gw_glyph(WLX_Context *ctx, size_t from, size_t to) {
    for (size_t i = from; i < to; i++) {
        const WLX_Cmd *c = &wlx_pool_commands(ctx)[i];
        switch (c->type) {
        case WLX_CMD_RECT:               return c->data.rect.rect;
        case WLX_CMD_RECT_ROUNDED:       return c->data.rect_rounded.rect;
        case WLX_CMD_RECT_ROUNDED_LINES: return c->data.rect_rounded_lines.rect;
        case WLX_CMD_RING: {
            float r = c->data.ring.outer_r;
            return (WLX_Rect){ c->data.ring.cx - r, c->data.ring.cy - r, 2.0f * r, 2.0f * r };
        }
        default: break;
        }
    }
    return (WLX_Rect){ -1.0f, -1.0f, 0.0f, 0.0f };
}

// Draws one widget alone in a root of w x h; reports its command range.
static void gw_frame(WLX_Context *ctx, GW_Kind k, const char *label, GW_Look look,
                     float w, float h, size_t *from, size_t *to) {
    bool flag = false;
    int active = 0;
    ctx->rect = wlx_rect(0, 0, w, h);
    test_frame_begin(ctx, -100, -100, false, false);
    wlx_layout_begin(ctx, 1, WLX_VERT);
    *from = ctx->arena.commands.count;
    (void)gw_draw(ctx, k, label, look, &flag, &active, 1);
    *to = ctx->arena.commands.count;
    wlx_layout_end(ctx);
}

// A long wrapping label in a 150x120 slot wraps into the content height:
// the same number of lines in each widget (the toggle and the radio drew
// one, the height of their row).
TEST(glyph_widgets_wrap_a_long_label_into_the_content_height) {
    const char *label = "one two three four five six seven eight nine ten";
    for (int k = 0; k < GW_KIND_COUNT; k++) {
        WLX_Context ctx;
        test_ctx_init(&ctx, 150, 120);
        size_t from, to;
        gw_frame(&ctx, (GW_Kind)k, label, (GW_Look){ WLX_LEFT, true, 0.0f }, 150, 120, &from, &to);
        int lines = gw_count(&ctx, from, to, WLX_CMD_TEXT);
        test_frame_end(&ctx);
        if (lines != 4) printf("    %s drew %d lines\n", gw_names[k], lines);
        ASSERT_EQ_INT(4, lines);
        wlx_context_destroy(&ctx);
    }
}

// The glyph follows the content alignment: at the slot's left edge for
// LEFT, centred between LEFT and RIGHT for CENTER, further right for RIGHT.
TEST(glyph_widgets_place_the_glyph_by_alignment) {
    const WLX_Align aligns[3] = { WLX_LEFT, WLX_CENTER, WLX_RIGHT };
    for (int k = 0; k < GW_KIND_COUNT; k++) {
        float x[3];
        for (int a = 0; a < 3; a++) {
            WLX_Context ctx;
            test_ctx_init(&ctx, 300, 40);
            size_t from, to;
            gw_frame(&ctx, (GW_Kind)k, "Hi", (GW_Look){ aligns[a], false, 0.0f }, 300, 40, &from, &to);
            x[a] = gw_glyph(&ctx, from, to).x;
            test_frame_end(&ctx);
            wlx_context_destroy(&ctx);
        }
        if (!(x[0] == 0.0f && x[1] > x[0] && x[2] > x[1]))
            printf("    %s glyph x: %.1f %.1f %.1f\n", gw_names[k], x[0], x[1], x[2]);
        ASSERT_EQ_F(0.0f, x[0], 0.0f);
        ASSERT_TRUE(x[1] > x[0]);
        ASSERT_TRUE(x[2] > x[1]);
        ASSERT_EQ_F((x[0] + x[2]) * 0.5f, x[1], 0.5f);
    }
}

// In a content rect shorter than the font (a 40 px slot less 14 px of
// padding each side: 12 px, font 16), each glyph shrinks to
// WLX_GLYPH_SIZE_RATIO of the content height (the toggle and the radio
// kept the font size and overflowed the content).
TEST(glyph_widgets_shrink_the_glyph_in_a_short_slot) {
    for (int k = 0; k < GW_KIND_COUNT; k++) {
        WLX_Context ctx;
        test_ctx_init(&ctx, 300, 40);
        size_t from, to;
        gw_frame(&ctx, (GW_Kind)k, "Hi", (GW_Look){ WLX_LEFT, false, 14.0f }, 300, 40, &from, &to);
        WLX_Rect g = gw_glyph(&ctx, from, to);
        test_frame_end(&ctx);
        ASSERT_TRUE(ctx.theme->font_size > 12);
        if (g.h != 12.0f * WLX_GLYPH_SIZE_RATIO) printf("    %s glyph h %.1f\n", gw_names[k], g.h);
        ASSERT_EQ_F(12.0f * WLX_GLYPH_SIZE_RATIO, g.h, 0.01f);
        wlx_context_destroy(&ctx);
    }
}

// A radio returns whether it changed the selection: a click on the option
// already selected returns false and leaves it selected; a click on
// another selects it and returns true.
TEST(radio_returns_changed) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 300, 40);
    int active = 1;
    bool flag = false;
    bool results[2];
    int targets[2] = { 1, 2 };
    for (int t = 0; t < 2; t++) {
        for (int frame = 0; frame < 2; frame++) {   // press, then release
            test_frame_begin(&ctx, 20, 20, frame == 0, frame == 0);
            wlx_layout_begin(&ctx, 1, WLX_VERT);
            results[t] = gw_draw(&ctx, GW_RADIO, "opt", (GW_Look){ WLX_LEFT, false, 0.0f },
                                 &flag, &active, targets[t]);
            wlx_layout_end(&ctx);
            test_frame_end(&ctx);
        }
        ASSERT_EQ_INT(targets[t], active);
    }
    ASSERT_FALSE(results[0]);
    ASSERT_TRUE(results[1]);
    wlx_context_destroy(&ctx);
}

// The checkbox's hover tint follows its .hover_brightness option: the same
// hovered box drawn at two brightnesses fills in two colours.
static WLX_Color gw_hovered_box_fill(float brightness) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 300, 40);
    bool flag = false;
    WLX_Color fill = {0};
    for (int frame = 0; frame < 2; frame++) {        // hover settles on the second
        test_frame_begin(&ctx, 8, 20, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        size_t from = ctx.arena.commands.count;
        (void)wlx_checkbox(&ctx, "Hi", &flag, .border_width = 0, .hover_brightness = brightness);
        size_t to = ctx.arena.commands.count;
        for (size_t i = from; i < to; i++) {
            const WLX_Cmd *c = &wlx_pool_commands(&ctx)[i];
            if (c->type == WLX_CMD_RECT)         { fill = c->data.rect.color; break; }
            if (c->type == WLX_CMD_RECT_ROUNDED) { fill = c->data.rect_rounded.color; break; }
        }
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
    }
    wlx_context_destroy(&ctx);
    return fill;
}

TEST(checkbox_hover_brightness_tints_the_box) {
    WLX_Color a = gw_hovered_box_fill(0.05f);
    WLX_Color b = gw_hovered_box_fill(0.5f);
    ASSERT_TRUE(a.r != b.r || a.g != b.g || a.b != b.b);
}

// The toggle's roundness reaches its track and its thumb. Unset, it is a
// pill as it always was: a track at roundness 1.0 and a round thumb (a
// circle where the backend draws one). At 0 both are square.
TEST(toggle_roundness_reaches_track_and_thumb) {
    for (int square = 0; square < 2; square++) {
        WLX_Context ctx;
        test_ctx_init(&ctx, 300, 60);
        bool on = true;
        test_frame_begin(&ctx, -100, -100, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        size_t from = ctx.arena.commands.count;
        if (square) wlx_toggle(&ctx, "t", &on, .roundness = 0);
        else        wlx_toggle(&ctx, "t", &on);
        size_t to = ctx.arena.commands.count;
        int pills = 0, squares = 0, circles = 0;
        for (size_t i = from; i < to; i++) {
            const WLX_Cmd *c = &wlx_pool_commands(&ctx)[i];
            if (c->type == WLX_CMD_CIRCLE) circles++;
            if (c->type != WLX_CMD_RECT_ROUNDED) continue;
            if (c->data.rect_rounded.roundness == 1.0f) pills++;
            if (c->data.rect_rounded.roundness == 0.0f) squares++;
        }
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        if (square) {
            ASSERT_EQ_INT(2, squares);       // track and thumb
            ASSERT_EQ_INT(0, pills + circles);
        } else {
            ASSERT_EQ_INT(0, squares);
            ASSERT_EQ_INT(2, pills + circles);
        }
        wlx_context_destroy(&ctx);
    }
}

SUITE(glyph_widgets) {
    RUN_TEST(glyph_widgets_wrap_a_long_label_into_the_content_height);
    RUN_TEST(glyph_widgets_place_the_glyph_by_alignment);
    RUN_TEST(glyph_widgets_shrink_the_glyph_in_a_short_slot);
    RUN_TEST(radio_returns_changed);
    RUN_TEST(checkbox_hover_brightness_tints_the_box);
    RUN_TEST(toggle_roundness_reaches_track_and_thumb);
}
