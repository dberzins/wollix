// test_public_reach.c - the main TU's half of the second-TU check: the
// public entries a custom widget uses (text, effect recorders, the frame
// time) are reachable from a translation unit that includes wollix.h
// without the implementation (test_second_tu.c), and do there what they do
// here.
// Included from test_main.c (single TU build).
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
    RUN_TEST(public_reach_frame_time_from_a_second_tu);
}
