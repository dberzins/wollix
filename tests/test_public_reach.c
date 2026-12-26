// test_public_reach.c - the main TU's half of the second-TU check: the
// public entries a custom widget uses (text, shapes and textures, effect
// recorders, the frame time) are reachable from a translation unit that includes wollix.h
// without the implementation (test_second_tu.c), and do there what they do
// here.
// Included from test_main.c (single TU build).
#include "test_second_tu.h"

TEST(public_reach_text_measures_from_a_second_tu) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_frame_begin(&ctx, 0, 0, false, false);
    WLX_Text_Style style = { .font_size = 20 };

    float cw = 0, ch = 0, sw = 0, sh = 0;
    second_tu_measure(&ctx, style, &cw, &ch, &sw, &sh);
    float w = 0, h = 0;
    wlx_measure_text(&ctx, "Hello", style, &w, &h);
    ASSERT_TRUE(w > 0.0f);
    ASSERT_EQ_F(w, cw, 0.0f);
    ASSERT_EQ_F(h, ch, 0.0f);
    ASSERT_EQ_F(w, sw, 0.0f);
    ASSERT_EQ_F(h, sh, 0.0f);

    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(public_reach_text_and_effect_recorders_from_a_second_tu) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_frame_begin(&ctx, 0, 0, false, false);
    WLX_Text_Style style = { .font_size = 20 };
    WLX_Rect r = { 10, 20, 100, 50 };

    size_t first = ctx.arena.commands.count;
    second_tu_record(&ctx, style, r);
    ASSERT_EQ_INT(5, (long)(ctx.arena.commands.count - first));
    const WLX_Cmd *c = &wlx_pool_commands(&ctx)[first];
    ASSERT_EQ_INT(WLX_CMD_TEXT, c[0].type);
    ASSERT_EQ_INT(5, (long)c[0].data.text.text_len);
    ASSERT_EQ_INT(WLX_CMD_TEXT, c[1].type);
    ASSERT_EQ_INT(2, (long)c[1].data.text.text_len);
    ASSERT_EQ_INT(WLX_CMD_SHADOW, c[2].type);
    ASSERT_EQ_F(4.0f, c[2].data.shadow.blur, 0.0f);
    ASSERT_EQ_INT(WLX_CMD_GLOW, c[3].type);
    ASSERT_EQ_F(7.0f, c[3].data.glow.spread, 0.0f);
    ASSERT_EQ_INT(WLX_CMD_GRADIENT_V, c[4].type);
    ASSERT_EQ_INT(40, c[4].data.gradient_v.bottom.r);

    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(public_reach_shapes_and_textures_from_a_second_tu) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_frame_begin(&ctx, 0, 0, false, false);
    WLX_Rect r = { 10, 20, 100, 50 };
    WLX_Texture texture = { .handle = 7, .width = 64, .height = 32 };

    size_t first = ctx.arena.commands.count;
    second_tu_draw(&ctx, texture, r);
    ASSERT_EQ_INT(7, (long)(ctx.arena.commands.count - first));
    const WLX_Cmd *c = &wlx_pool_commands(&ctx)[first];
    ASSERT_EQ_INT(WLX_CMD_RECT, c[0].type);
    ASSERT_EQ_F(100.0f, c[0].data.rect.rect.w, 0.0f);
    ASSERT_EQ_INT(20, c[0].data.rect.color.g);
    ASSERT_EQ_INT(WLX_CMD_RECT_LINES, c[1].type);
    ASSERT_EQ_F(2.0f, c[1].data.rect_lines.thick, 0.0f);
    ASSERT_EQ_INT(WLX_CMD_RECT_ROUNDED, c[2].type);
    ASSERT_EQ_F(0.5f, c[2].data.rect_rounded.roundness, 0.0f);
    ASSERT_EQ_INT(7, c[2].data.rect_rounded.segments);
    ASSERT_EQ_INT(WLX_CMD_RECT_ROUNDED_LINES, c[3].type);
    ASSERT_EQ_F(3.0f, c[3].data.rect_rounded_lines.thick, 0.0f);
    ASSERT_EQ_INT(WLX_CMD_LINE, c[4].type);
    ASSERT_EQ_F(110.0f, c[4].data.line.x2, 0.0f);
    ASSERT_EQ_F(70.0f, c[4].data.line.y2, 0.0f);
    ASSERT_EQ_F(4.0f, c[4].data.line.thick, 0.0f);
    ASSERT_EQ_INT(WLX_CMD_TEXTURE, c[5].type);
    ASSERT_EQ_F(64.0f, c[5].data.texture.src.w, 0.0f);
    ASSERT_EQ_F(50.0f, c[5].data.texture.dst.h, 0.0f);
    ASSERT_EQ_INT(WLX_CMD_TEXT, c[6].type);
    ASSERT_EQ_F(10.0f, c[6].data.text.x, 0.0f);

    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

static float pr_frame_time(void *user) { (void)user; return 0.025f; }

TEST(public_reach_frame_time_from_a_second_tu) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    ctx.backend.get_frame_time = pr_frame_time;
    test_frame_begin(&ctx, 0, 0, false, false);
    ASSERT_EQ_F(0.025f, second_tu_frame_time(&ctx), 0.0f);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

SUITE(public_reach) {
    RUN_TEST(public_reach_text_measures_from_a_second_tu);
    RUN_TEST(public_reach_text_and_effect_recorders_from_a_second_tu);
    RUN_TEST(public_reach_shapes_and_textures_from_a_second_tu);
    RUN_TEST(public_reach_frame_time_from_a_second_tu);
}
