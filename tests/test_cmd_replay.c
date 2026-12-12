// test_cmd_replay.c - deferred draw command replay tests
// Included from test_main.c (single TU build).

// ============================================================================
// 6.2 Frame-1 correctness: PX slots have correct positions from frame 1
// ============================================================================

TEST(replay_frame1_positions) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 400, 300);

    rec_frame_begin(&ctx, 0, 0, false, false);

    wlx_layout_begin_s(&ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(40), WLX_SLOT_PX(60), WLX_SLOT_PX(40)));

        rec_marker(&ctx, MARK_A, 40);
        rec_marker(&ctx, MARK_B, 60);
        rec_marker(&ctx, MARK_C, 40);

    wlx_layout_end(&ctx);
    wlx_end(&ctx);

    int ai = rec_find_color(MARK_A, 0);
    int bi = rec_find_color(MARK_B, 0);
    int ci = rec_find_color(MARK_C, 0);
    ASSERT_TRUE(ai >= 0);
    ASSERT_TRUE(bi >= 0);
    ASSERT_TRUE(ci >= 0);

    ASSERT_EQ_F(rec_log[ai].rect.y, 0.0f, 0.5f);
    ASSERT_EQ_F(rec_log[bi].rect.y, 40.0f, 0.5f);
    ASSERT_EQ_F(rec_log[ci].rect.y, 100.0f, 0.5f);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// 6.3 CONTENT convergence: after seeding, positions are correct on frame 2
// ============================================================================

TEST(replay_content_convergence) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 400, 300);

    // Frame 1: seed CONTENT slot
    rec_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin_s(&ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(40), WLX_SLOT_CONTENT, WLX_SLOT_PX(40)));
        rec_marker(&ctx, MARK_A, 40);
        rec_marker(&ctx, MARK_B, 30);
        rec_marker(&ctx, MARK_C, 40);
    rec_frame_end(&ctx);

    // Frame 2: CONTENT now has measured height 30
    rec_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin_s(&ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(40), WLX_SLOT_CONTENT, WLX_SLOT_PX(40)));
        rec_marker(&ctx, MARK_A, 40);
        rec_marker(&ctx, MARK_B, 30);
        rec_marker(&ctx, MARK_C, 40);
    rec_frame_end(&ctx);

    int ai = rec_find_color(MARK_A, 0);
    int bi = rec_find_color(MARK_B, 0);
    int ci = rec_find_color(MARK_C, 0);
    ASSERT_TRUE(ai >= 0);
    ASSERT_TRUE(bi >= 0);
    ASSERT_TRUE(ci >= 0);

    ASSERT_EQ_F(rec_log[ai].rect.y, 0.0f, 0.5f);
    ASSERT_EQ_F(rec_log[bi].rect.y, 40.0f, 0.5f);
    ASSERT_EQ_F(rec_log[ci].rect.y, 70.0f, 0.5f);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// 6.3b Section-switch test
// ============================================================================

TEST(replay_section_switch) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 400, 300);

    // Frames 1-2: panel A (body=100)
    for (int f = 0; f < 2; f++) {
        rec_frame_begin(&ctx, 0, 0, false, false);
        wlx_layout_begin_s(&ctx, WLX_VERT,
            WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_CONTENT, WLX_SLOT_PX(30)));
            rec_marker(&ctx, MARK_A, 30);
            rec_marker(&ctx, MARK_B, 100);
            rec_marker(&ctx, MARK_C, 30);
        rec_frame_end(&ctx);
    }

    // Frame 3: switch to panel B (body=50)
    rec_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin_s(&ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_CONTENT, WLX_SLOT_PX(30)));
        rec_marker(&ctx, MARK_A, 30);
        rec_marker(&ctx, MARK_B, 50);
        rec_marker(&ctx, MARK_C, 30);
    rec_frame_end(&ctx);

    int ci = rec_find_color(MARK_C, 0);
    ASSERT_TRUE(ci >= 0);
    // After switch: top(30) + body(50) = 80
    ASSERT_EQ_F(rec_log[ci].rect.y, 80.0f, 1.0f);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// 6.4 Interaction parity: button in CONTENT slot is clickable after seeding
// ============================================================================

static bool _replay_interaction_frame(WLX_Context *ctx) {
    wlx_layout_begin_s(ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(40), WLX_SLOT_CONTENT));
        wlx_label(ctx, ".", .height = 40);
        bool c = wlx_button(ctx, "X", .height = 30);
    rec_frame_end(ctx);
    return c;
}

TEST(replay_interaction_frame1) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 400, 300);

    // Frame 1: seed CONTENT
    rec_frame_begin(&ctx, 0, 0, false, false);
    _replay_interaction_frame(&ctx);

    // Frame 2: hover
    rec_frame_begin(&ctx, 200, 55, false, false);
    _replay_interaction_frame(&ctx);

    // Frame 3: press
    rec_frame_begin(&ctx, 200, 55, true, true);
    _replay_interaction_frame(&ctx);

    // Frame 4: release -> click fires
    rec_frame_begin(&ctx, 200, 55, false, false);
    bool clicked = _replay_interaction_frame(&ctx);

    ASSERT_TRUE(clicked);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// 6.5 Z-order / scissor ordering
// ============================================================================

TEST(replay_scissor_ordering) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 400, 300);

    rec_frame_begin(&ctx, 0, 0, false, false);

    wlx_begin_scissor(&ctx, (WLX_Rect){0, 0, 400, 300});
    wlx_begin_scissor(&ctx, (WLX_Rect){10, 10, 200, 200});
    wlx_draw_rect(&ctx, (WLX_Rect){20, 20, 50, 50}, (WLX_Color){255, 0, 0, 255});
    wlx_end_scissor(&ctx);
    wlx_draw_rect(&ctx, (WLX_Rect){300, 0, 50, 50}, (WLX_Color){0, 255, 0, 255});
    wlx_end_scissor(&ctx);

    wlx_end(&ctx);

    ASSERT_TRUE(rec_len >= 6);

    ASSERT_EQ_INT(rec_log[0].type, WLX_CMD_SCISSOR_BEGIN);
    ASSERT_EQ_F(rec_log[0].rect.w, 400.0f, 0.1f);

    ASSERT_EQ_INT(rec_log[1].type, WLX_CMD_SCISSOR_BEGIN);
    ASSERT_EQ_F(rec_log[1].rect.w, 200.0f, 0.1f);

    ASSERT_EQ_INT(rec_log[2].type, WLX_CMD_RECT);
    ASSERT_EQ_INT(rec_log[2].color.r, 255);

    ASSERT_EQ_INT(rec_log[3].type, WLX_CMD_SCISSOR_END);

    ASSERT_EQ_INT(rec_log[4].type, WLX_CMD_RECT);
    ASSERT_EQ_INT(rec_log[4].color.g, 255);

    ASSERT_EQ_INT(rec_log[5].type, WLX_CMD_SCISSOR_END);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// 6.6 Cascade: nested CONTENT layouts converge positions
// ============================================================================

TEST(replay_cascade_nested_content) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 400, 600);

    // Frame 1: seed nested CONTENT
    rec_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin_s(&ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(50), WLX_SLOT_CONTENT));
        rec_marker(&ctx, MARK_A, 50);
        wlx_layout_begin_s(&ctx, WLX_VERT,
            WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_CONTENT));
            rec_marker(&ctx, MARK_B, 30);
            wlx_layout_begin_s(&ctx, WLX_VERT,
                WLX_SIZES(WLX_SLOT_PX(20), WLX_SLOT_CONTENT));
                rec_marker(&ctx, MARK_C, 20);
                rec_marker(&ctx, MARK_D, 25);
            wlx_layout_end(&ctx);
        wlx_layout_end(&ctx);
    wlx_layout_end(&ctx);
    wlx_end(&ctx);

    // Frame 2: converged
    rec_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin_s(&ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(50), WLX_SLOT_CONTENT));
        rec_marker(&ctx, MARK_A, 50);
        wlx_layout_begin_s(&ctx, WLX_VERT,
            WLX_SIZES(WLX_SLOT_PX(30), WLX_SLOT_CONTENT));
            rec_marker(&ctx, MARK_B, 30);
            wlx_layout_begin_s(&ctx, WLX_VERT,
                WLX_SIZES(WLX_SLOT_PX(20), WLX_SLOT_CONTENT));
                rec_marker(&ctx, MARK_C, 20);
                rec_marker(&ctx, MARK_D, 25);
            wlx_layout_end(&ctx);
        wlx_layout_end(&ctx);
    wlx_layout_end(&ctx);
    wlx_end(&ctx);

    int ai = rec_find_color(MARK_A, 0);
    int bi = rec_find_color(MARK_B, 0);
    int ci = rec_find_color(MARK_C, 0);
    int di = rec_find_color(MARK_D, 0);

    ASSERT_TRUE(ai >= 0);
    ASSERT_TRUE(bi >= 0);
    ASSERT_TRUE(ci >= 0);
    ASSERT_TRUE(di >= 0);

    // A at y=0, B at y=50, C at y=80, D at y=100
    ASSERT_EQ_F(rec_log[ai].rect.y, 0.0f, 1.0f);
    ASSERT_EQ_F(rec_log[bi].rect.y, 50.0f, 1.0f);
    ASSERT_EQ_F(rec_log[ci].rect.y, 80.0f, 1.0f);
    ASSERT_EQ_F(rec_log[di].rect.y, 100.0f, 1.0f);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// 6.7 String lifetime: arena copy preserves text across replay
// ============================================================================

TEST(replay_string_lifetime) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 400, 300);

    rec_frame_begin(&ctx, 0, 0, false, false);
    {
        char buf[64];
        snprintf(buf, sizeof(buf), "Dynamic_%d", 42);
        WLX_Text_Style ts = { .font_size = 16, .color = {255,255,255,255} };
        wlx_draw_text(&ctx, buf, 10.0f, 10.0f, ts);
        memset(buf, 'X', sizeof(buf));
    }
    wlx_end(&ctx);

    int idx = rec_find_text("Dynamic_42", 0);
    ASSERT_TRUE(idx >= 0);
    ASSERT_TRUE(strcmp(rec_log[idx].text, "Dynamic_42") == 0);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// 6.8 Stress: 10k widgets, no crash or overflow
// ============================================================================

TEST(replay_stress_10k_widgets) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 400, 10000);

    rec_frame_begin(&ctx, 0, 0, false, false);

    wlx_layout_begin_auto(&ctx, WLX_VERT, 20);
    for (int i = 0; i < 10000; i++) {
        wlx_label(&ctx, "W", .height = 20);
    }
    rec_frame_end(&ctx);

    int text_count = 0;
    for (size_t i = 0; i < rec_len; i++) {
        if (rec_log[i].type == WLX_CMD_TEXT) text_count++;
    }
    ASSERT_TRUE(text_count >= 10000);
    ASSERT_TRUE(rec_len <= REC_CAP);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// 6.10 WLX_NO_RANGE sentinel: root range has WLX_NO_RANGE parent; child
//      ranges have a valid parent index.
// ============================================================================

TEST(replay_no_range_sentinel) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 400, 300);

    rec_frame_begin(&ctx, 0, 0, false, false);

    wlx_layout_begin_s(&ctx, WLX_VERT,
        WLX_SIZES(WLX_SLOT_PX(50), WLX_SLOT_PX(50)));
        rec_marker(&ctx, MARK_A, 50);
        rec_marker(&ctx, MARK_B, 50);
    wlx_layout_end(&ctx);

    wlx_end(&ctx);

    ASSERT_TRUE(ctx.arena.cmd_ranges.count >= 1);
    WLX_Cmd_Range *ranges = wlx_pool_cmd_ranges(&ctx);

    ASSERT_EQ_INT((int)(ranges[0].parent_range_idx == WLX_NO_RANGE), 1);

    for (size_t i = 1; i < ctx.arena.cmd_ranges.count; i++) {
        ASSERT_TRUE(ranges[i].parent_range_idx == WLX_NO_RANGE ||
                    (size_t)ranges[i].parent_range_idx < ctx.arena.cmd_ranges.count);
    }
    wlx_context_destroy(&ctx);
}

// ============================================================================
// 6.11 Nested layout parentage: all five layout-begin entry points produce
//      valid cmd_range parent links after begin/end.
// ============================================================================

TEST(replay_nested_layout_parentage) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 400, 600);

    rec_frame_begin(&ctx, 0, 0, false, false);

    // Root: fixed linear with five slots, one per entry point under test
    wlx_layout_begin_s(&ctx, WLX_VERT, WLX_SIZES(
        WLX_SLOT_PX(80), WLX_SLOT_PX(50), WLX_SLOT_PX(80),
        WLX_SLOT_PX(80), WLX_SLOT_PX(80)));

        // 1. wlx_layout_begin (fixed linear)
        wlx_layout_begin_s(&ctx, WLX_HORZ, WLX_SIZES(WLX_SLOT_PX(100), WLX_SLOT_PX(100)));
            rec_marker(&ctx, MARK_A, 40);
            rec_marker(&ctx, MARK_B, 40);
        wlx_layout_end(&ctx);

        // 2. wlx_layout_begin_auto
        wlx_layout_begin_auto(&ctx, WLX_HORZ, 50);
            rec_marker(&ctx, MARK_C, 40);
        wlx_layout_end(&ctx);

        // 3. wlx_grid_begin
        wlx_grid_begin(&ctx, 1, 2);
            rec_marker(&ctx, MARK_A, 40);
            rec_marker(&ctx, MARK_B, 40);
        wlx_layout_end(&ctx);

        // 4. wlx_grid_begin_auto
        wlx_grid_begin_auto(&ctx, 2, 40);
            rec_marker(&ctx, MARK_C, 40);
            rec_marker(&ctx, MARK_D, 40);
        wlx_layout_end(&ctx);

        // 5. wlx_grid_begin_auto_tile
        wlx_grid_begin_auto_tile(&ctx, 80.0f, 40.0f);
            rec_marker(&ctx, MARK_A, 40);
        wlx_layout_end(&ctx);

    wlx_layout_end(&ctx);
    wlx_end(&ctx);

    // Every cmd_range with a non-root parent must point to a valid index
    WLX_Cmd_Range *ranges = wlx_pool_cmd_ranges(&ctx);
    size_t n = ctx.arena.cmd_ranges.count;
    ASSERT_TRUE(n >= 6); // root + 5 child layouts + widget ranges

    size_t root_count = 0;
    for (size_t i = 0; i < n; i++) {
        if (ranges[i].parent_range_idx == WLX_NO_RANGE) {
            root_count++;
        } else {
            ASSERT_TRUE((size_t)ranges[i].parent_range_idx < n);
        }
    }
    ASSERT_EQ_INT((int)root_count, 1);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Suite
// ============================================================================

// Replay with the stored length: recorded text commands keep their byte
// length, and the replay passes it to draw_text.
// ============================================================================

// A second text recorder, keeping the length the replay passed, so a test
// can tell its calls from the shared recorder's.
static size_t _len_rec_len = 0;
static char   _len_rec_text[128];
static int    _len_rec_calls = 0;

static void len_rec_draw_text(const char *text, size_t len, float x, float y, WLX_Text_Style style, void *user) {
    (void)user;
    (void)x; (void)y; (void)style;
    _len_rec_len = len;
    size_t copy = len < 127 ? len : 127;
    memcpy(_len_rec_text, text, copy);
    _len_rec_text[copy] = '\0';
    _len_rec_calls++;
}

static void len_rec_reset(void) {
    _len_rec_len = 0;
    _len_rec_text[0] = '\0';
    _len_rec_calls = 0;
}

// replay_text_cmd_stores_byte_length: deferred text recording stores the exact
// byte length in the command payload, retrievable from the command buffer.
TEST(replay_text_cmd_stores_byte_length) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 400, 300);

    rec_frame_begin(&ctx, 0, 0, false, false);
    WLX_Text_Style ts = { .font_size = 10 };
    wlx_draw_text(&ctx, "Hello", 0.0f, 0.0f, ts);
    wlx_end(&ctx);

    // Inspect the raw command buffer recorded during this frame.
    // After wlx_end, commands have been replayed and the arena is intact.
    // Re-run a frame to record fresh commands, then inspect before replay.
    rec_frame_begin(&ctx, 0, 0, false, false);
    wlx_draw_text(&ctx, "Hello", 0.0f, 0.0f, ts);

    // Inspect commands before calling wlx_end
    WLX_Cmd *cmds = wlx_pool_commands(&ctx);
    size_t count = ctx.arena.commands.count;
    int found = 0;
    for (size_t i = 0; i < count; i++) {
        if (cmds[i].type == WLX_CMD_TEXT) {
            ASSERT_EQ_INT((int)cmds[i].data.text.text_len, 5);
            found++;
        }
    }
    wlx_end(&ctx);

    ASSERT_TRUE(found >= 1);
    wlx_context_destroy(&ctx);
}

// record_text_span_drops_trailing_nul: wlx_cmd_record_text_span consumes
// exactly `len` scratch bytes (no trailing NUL), the stored text_len matches
// the input length, and the recorded bytes are byte-equal to the input.
TEST(record_text_span_drops_trailing_nul) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 400, 300);

    rec_frame_begin(&ctx, 0, 0, false, false);
    WLX_Text_Style ts = { .font_size = 10 };

    size_t scratch_before = ctx.arena.scratch.count;
    wlx_draw_text(&ctx, "Hello", 0.0f, 0.0f, ts);
    size_t scratch_after = ctx.arena.scratch.count;

    // 5 bytes for "Hello", no trailing NUL written into scratch.
    ASSERT_EQ_INT((int)(scratch_after - scratch_before), 5);

    WLX_Cmd *cmds = wlx_pool_commands(&ctx);
    size_t count = ctx.arena.commands.count;
    int found_idx = -1;
    for (size_t i = 0; i < count; i++) {
        if (cmds[i].type == WLX_CMD_TEXT) { found_idx = (int)i; break; }
    }
    ASSERT_TRUE(found_idx >= 0);

    size_t text_off = cmds[found_idx].data.text.text_off;
    size_t text_len = cmds[found_idx].data.text.text_len;
    ASSERT_EQ_INT((int)text_len, 5);

    const char *bytes = (const char *)&wlx_pool_scratch(&ctx)[text_off];
    ASSERT_EQ_INT(memcmp(bytes, "Hello", 5), 0);

    wlx_end(&ctx);
    wlx_context_destroy(&ctx);
}

// record_text_span_empty_text_no_scratch: empty text records a command with
// text_len=0 and consumes zero scratch bytes (no NUL byte allocated either).
TEST(record_text_span_empty_text_no_scratch) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 400, 300);

    rec_frame_begin(&ctx, 0, 0, false, false);
    WLX_Text_Style ts = { .font_size = 10 };

    size_t scratch_before = ctx.arena.scratch.count;
    wlx_draw_text(&ctx, "", 0.0f, 0.0f, ts);
    size_t scratch_after = ctx.arena.scratch.count;

    ASSERT_EQ_INT((int)(scratch_after - scratch_before), 0);

    WLX_Cmd *cmds = wlx_pool_commands(&ctx);
    size_t count = ctx.arena.commands.count;
    int found_idx = -1;
    for (size_t i = 0; i < count; i++) {
        if (cmds[i].type == WLX_CMD_TEXT) { found_idx = (int)i; break; }
    }
    ASSERT_TRUE(found_idx >= 0);
    ASSERT_EQ_INT((int)cmds[found_idx].data.text.text_len, 0);

    wlx_end(&ctx);
    wlx_context_destroy(&ctx);
}

// replay_text_cmd_passes_the_stored_length: replaying a recorded text
// command calls draw_text with the stored byte length (here a recorder
// installed before the replay, in place of the suite's own).
TEST(replay_text_cmd_passes_the_stored_length) {
    WLX_Context ctx;
    rec_ctx_init(&ctx, 400, 300);
    len_rec_reset();
    rec_reset();

    rec_frame_begin(&ctx, 0, 0, false, false);
    WLX_Text_Style ts = { .font_size = 10 };
    wlx_draw_text(&ctx, "World", 0.0f, 0.0f, ts);

    // Install the length recorder before the replay (wlx_end replays)
    ctx.backend.draw_text = len_rec_draw_text;
    wlx_end(&ctx);

    // It received the stored length, 5
    ASSERT_EQ_INT(1, _len_rec_calls);
    ASSERT_EQ_INT((int)_len_rec_len, 5);
    ASSERT_EQ_STR(_len_rec_text, "World");
    // The suite's own recorder was not called for the text
    int text_idx = rec_find_text("World", 0);
    ASSERT_EQ_INT(text_idx, -1);
    wlx_context_destroy(&ctx);
}

SUITE(cmd_replay) {
    RUN_TEST(replay_frame1_positions);
    RUN_TEST(replay_content_convergence);
    RUN_TEST(replay_section_switch);
    RUN_TEST(replay_interaction_frame1);
    RUN_TEST(replay_scissor_ordering);
    RUN_TEST(replay_cascade_nested_content);
    RUN_TEST(replay_string_lifetime);
    RUN_TEST(replay_stress_10k_widgets);
    RUN_TEST(replay_no_range_sentinel);
    RUN_TEST(replay_nested_layout_parentage);
    RUN_TEST(replay_text_cmd_stores_byte_length);
    RUN_TEST(record_text_span_drops_trailing_nul);
    RUN_TEST(record_text_span_empty_text_no_scratch);
    RUN_TEST(replay_text_cmd_passes_the_stored_length);
}
