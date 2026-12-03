// test_input.c - inputbox text editing tests (focus, typing, backspace, cursor, buffer limits)

// Helper: call `wlx_inputbox_impl()` from a stable source location.
// Returns true if focused, reported through the v0.6 `.out_focused`
// out-param (the impl's return value is now "text changed this frame").
// The caller must have an active layout.
static bool do_inputbox_A(WLX_Context *ctx, char *buf, size_t buf_size) {
    bool focused = false;
    (void)wlx_inputbox_impl(ctx, "Label:", buf, buf_size,
        wlx_default_inputbox_opt(.height = 40, .content_padding = 4, .font_size = 10,
            .out_focused = &focused),
        __FILE__, __LINE__);
    return focused;
}

static bool do_inputbox_B(WLX_Context *ctx, char *buf, size_t buf_size) {
    bool focused = false;
    (void)wlx_inputbox_impl(ctx, "Other:", buf, buf_size,
        wlx_default_inputbox_opt(.height = 40, .content_padding = 4, .font_size = 10,
            .out_focused = &focused),
        __FILE__, __LINE__);
    return focused;
}

static int _input_cursor_draw_count = 0;
static float _input_cursor_x1 = 0.0f;
static float _input_cursor_y1 = 0.0f;
static float _input_cursor_x2 = 0.0f;
static float _input_cursor_y2 = 0.0f;
static int _input_text_draw_count = 0;
static char _input_text_draw_text[64];

static void input_capture_draw_line(float x1, float y1, float x2, float y2, float thick, WLX_Color c, void *user) {
    (void)user;
    (void)thick;
    (void)c;
    _input_cursor_draw_count++;
    _input_cursor_x1 = x1;
    _input_cursor_y1 = y1;
    _input_cursor_x2 = x2;
    _input_cursor_y2 = y2;
}

static inline void input_reset_cursor_capture(void) {
    _input_cursor_draw_count = 0;
    _input_cursor_x1 = 0.0f;
    _input_cursor_y1 = 0.0f;
    _input_cursor_x2 = 0.0f;
    _input_cursor_y2 = 0.0f;
}

static void input_capture_draw_text(const char *text, size_t text_len, float x, float y, WLX_Text_Style style, void *user) {
    (void)user;
    (void)x;
    (void)y;
    (void)style;
    _input_text_draw_count++;
    const char *source = text ? text : "";
    size_t len = text_len;
    if (len >= sizeof(_input_text_draw_text)) len = sizeof(_input_text_draw_text) - 1;
    memcpy(_input_text_draw_text, source, len);
    _input_text_draw_text[len] = '\0';
}

static inline void input_reset_text_capture(void) {
    _input_text_draw_count = 0;
    _input_text_draw_text[0] = '\0';
}

static void input_measure_tall_text(const char *text, size_t text_len, WLX_Text_Style style, float *out_w, float *out_h, void *user) {
    (void)text;
    (void)user;
    int font_size = style.font_size > 0 ? style.font_size : 10;
    size_t len = text_len;
    if (out_w) *out_w = (float)len * (float)font_size * 0.5f;
    if (out_h) *out_h = (float)font_size + 4.0f;
}

static inline void test_ctx_init_cursor_capture(WLX_Context *ctx, float w, float h) {
    test_ctx_init(ctx, w, h);
    ctx->backend.draw_line = input_capture_draw_line;
}

static inline void test_ctx_init_tall_text_input_capture(WLX_Context *ctx, float w, float h) {
    test_ctx_init_cursor_capture(ctx, w, h);
    ctx->backend.draw_text = input_capture_draw_text;
    ctx->backend.measure_text = input_measure_tall_text;
}

#define INPUT_CLIP_LOG_CAP 16

typedef struct {
    int kind;
    WLX_Rect rect;
} Input_Clip_Log_Entry;

static Input_Clip_Log_Entry _input_clip_log[INPUT_CLIP_LOG_CAP];
static size_t _input_clip_count = 0;

static void input_reset_clip_capture(void) {
    _input_clip_count = 0;
    memset(_input_clip_log, 0, sizeof(_input_clip_log));
}

static void input_capture_begin_scissor(WLX_Rect rect, void *user) {
    (void)user;
    if (_input_clip_count < INPUT_CLIP_LOG_CAP) {
        _input_clip_log[_input_clip_count++] = (Input_Clip_Log_Entry){1, rect};
    }
}

static void input_capture_end_scissor(void *user) {
    (void)user;
    if (_input_clip_count < INPUT_CLIP_LOG_CAP) {
        _input_clip_log[_input_clip_count++] = (Input_Clip_Log_Entry){2, {0, 0, 0, 0}};
    }
}

static inline void test_ctx_init_clip_capture(WLX_Context *ctx, float w, float h) {
    test_ctx_init(ctx, w, h);
    ctx->backend.begin_scissor = input_capture_begin_scissor;
    ctx->backend.end_scissor = input_capture_end_scissor;
}

static inline void test_ctx_init_clip_line_capture(WLX_Context *ctx, float w, float h) {
    test_ctx_init_clip_capture(ctx, w, h);
    ctx->backend.draw_line = input_capture_draw_line;
}

static bool do_inputbox_long_cursor(WLX_Context *ctx, char *buf, size_t buf_size) {
    bool focused = false;
    (void)wlx_inputbox_impl(ctx, NULL, buf, buf_size,
        wlx_default_inputbox_opt(.height = 500, .content_padding = 4, .font_size = 10, .wrap = true, .border_width = 0,
            .multiline = true, .out_focused = &focused),
        __FILE__, __LINE__);
    return focused;
}

// ============================================================================
// Focus tests
// ============================================================================

TEST(input_focus_on_click) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "";

    // Frame 1: click inside the widget area.
    // The widget occupies the full ctx rect when it's the only one in a 1-slot layout.
    // Click roughly in the center.
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    bool focused = do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    ASSERT_TRUE(focused);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(input_unfocus_enter) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "";

    // Frame 1: click to focus
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: press Enter -> should lose focus
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[WLX_KEY_ENTER] = true;
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_pressed, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    bool focused = do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    ASSERT_FALSE(focused);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(input_unfocus_click_away) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "";

    // Frame 1: click inside to focus
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: click at (0,0) - for a 400x300 widget, (0,0) is on the edge
    // but still inside. We need to click truly outside the widget rect.
    // However the widget fills the full area. Let's use two inputboxes instead.
    // Actually, let's just verify focus is cleared by Enter, which we tested above.
    // For click-away, we need the click to miss the widget. Since the inputbox
    // uses wlx_get_interaction on the resolved widget rect (which may be smaller
    // than full cell due to label+padding), clicking far outside should work.
    // The widget_begin resolves rect within the cell, so a click at (0,0) should
    // be outside the actual input rect even though it's inside the layout cell.
    //
    // Actually inputbox interaction is on the whole widget rect (wr), not just
    // the input box part. So with a single full-screen input, click-away is
    // impossible. Use two inputboxes in separate layout slots instead.

    // Reset and use two widgets
    wlx_context_destroy(&ctx);
    test_ctx_init(&ctx, 400, 300);
    buf[0] = '\0';
    char buf2[64] = "";

    // Frame 1: click inside widget A (top half, y=75)
    test_frame_begin(&ctx, 200, 75, true, true);
    wlx_layout_begin(&ctx, 2, WLX_VERT);
    bool fA1 = do_inputbox_A(&ctx, buf, sizeof(buf));
    do_inputbox_B(&ctx, buf2, sizeof(buf2));
    wlx_layout_end(&ctx);
    ASSERT_TRUE(fA1);
    test_frame_end(&ctx);

    // Frame 2: click inside widget B (bottom half, y=225)
    test_frame_begin(&ctx, 200, 225, true, true);
    wlx_layout_begin(&ctx, 2, WLX_VERT);
    bool fA2 = do_inputbox_A(&ctx, buf, sizeof(buf));
    bool fB2 = do_inputbox_B(&ctx, buf2, sizeof(buf2));
    wlx_layout_end(&ctx);
    ASSERT_FALSE(fA2);   // A lost focus
    ASSERT_TRUE(fB2);    // B gained focus
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// Same two-field fixture, Tab instead of the second click: typing focus
// moves from A to B and A's Tab does not insert anything (the inputbox
// leaves Tab to traversal).
TEST(input_tab_transfers_focus) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "";
    char buf2[64] = "";

    test_frame_begin(&ctx, 200, 75, true, true);
    wlx_layout_begin(&ctx, 2, WLX_VERT);
    bool fA1 = do_inputbox_A(&ctx, buf, sizeof(buf));
    do_inputbox_B(&ctx, buf2, sizeof(buf2));
    wlx_layout_end(&ctx);
    ASSERT_TRUE(fA1);
    test_frame_end(&ctx);

    bool tab[WLX_KEY_COUNT] = {0};
    tab[WLX_KEY_TAB] = true;
    test_frame_begin_ex(&ctx, 200, 75, false, false, false, 0.0f, NULL, tab, NULL);
    wlx_layout_begin(&ctx, 2, WLX_VERT);
    bool fA2 = do_inputbox_A(&ctx, buf, sizeof(buf));
    bool fB2 = do_inputbox_B(&ctx, buf2, sizeof(buf2));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    ASSERT_FALSE(fA2);
    ASSERT_TRUE(fB2);
    ASSERT_EQ_INT(0, (int)strlen(buf));
    ASSERT_EQ_INT(0, (int)strlen(buf2));

    // Typing now lands in B.
    test_frame_begin_ex(&ctx, 200, 75, false, false, false, 0.0f, NULL, NULL, "x");
    wlx_layout_begin(&ctx, 2, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    do_inputbox_B(&ctx, buf2, sizeof(buf2));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    ASSERT_EQ_STR("", buf);
    ASSERT_EQ_STR("x", buf2);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Typing tests
// ============================================================================

// v0.6 return contract: the impl returns "text changed this frame" (typing,
// backspace), not focus. Focus is reported through `.out_focused`.
// Stable call site so every frame addresses the same widget id.
static bool do_inputbox_changed(WLX_Context *ctx, char *buf, size_t buf_size,
                                bool *focused) {
    return wlx_inputbox_impl(ctx, "L:", buf, buf_size,
        wlx_default_inputbox_opt(.height = 40, .font_size = 10,
            .out_focused = focused),
        __FILE__, __LINE__);
}

TEST(input_return_reports_text_changed_not_focus) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "";
    bool focused = false;

    // Frame 1: click to focus. No text typed -> changed must be false even
    // though the box gains focus.
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    bool changed = do_inputbox_changed(&ctx, buf, sizeof(buf), &focused);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    ASSERT_FALSE(changed);
    ASSERT_TRUE(focused);

    // Frame 2: type 'A' -> changed true, still focused.
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "A");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    changed = do_inputbox_changed(&ctx, buf, sizeof(buf), &focused);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    ASSERT_TRUE(changed);
    ASSERT_TRUE(focused);
    ASSERT_EQ_STR(buf, "A");

    // Frame 3: focused, idle (no input) -> changed false.
    test_frame_begin(&ctx, 200, 150, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    changed = do_inputbox_changed(&ctx, buf, sizeof(buf), &focused);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    ASSERT_FALSE(changed);
    ASSERT_TRUE(focused);

    // Frame 4: backspace -> changed true.
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[WLX_KEY_BACKSPACE] = true;
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_pressed, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    changed = do_inputbox_changed(&ctx, buf, sizeof(buf), &focused);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    ASSERT_TRUE(changed);
    ASSERT_EQ_STR(buf, "");

    wlx_context_destroy(&ctx);
}

TEST(input_type_char) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "";

    // Frame 1: click to focus
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: type 'A'
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "A");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "A");
    wlx_context_destroy(&ctx);
}

TEST(input_type_multiple_chars) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "";

    // Frame 1: click to focus
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: type "Hi"
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "Hi");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "Hi");
    wlx_context_destroy(&ctx);
}

TEST(input_type_across_frames) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "";

    // Frame 1: click to focus
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: type 'A'
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "A");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 3: type 'B'
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "B");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "AB");
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Backspace tests
// ============================================================================

TEST(input_backspace) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "ABC";

    // Frame 1: click to focus (cursor starts at end, pos=3)
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: press backspace
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[WLX_KEY_BACKSPACE] = true;
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_pressed, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "AB");
    wlx_context_destroy(&ctx);
}

TEST(input_backspace_empty) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "";

    // Frame 1: focus
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: backspace on empty - should be no-op
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[WLX_KEY_BACKSPACE] = true;
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_pressed, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "");
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Held-repeat + forward delete tests
// ============================================================================

// Helper: run one frame with a single key flagged as an OS auto-repeat tick
// (keys_repeated, not keys_pressed).
static void frame_key_repeated(WLX_Context *ctx, char *buf, size_t buf_size, WLX_Key_Code key) {
    bool keys_repeated[WLX_KEY_COUNT] = {0};
    keys_repeated[key] = true;
    test_frame_begin_full(ctx, 200, 150, false, false, false, 0.0f,
                          NULL, NULL, keys_repeated, 0, NULL);
    wlx_layout_begin(ctx, 1, WLX_VERT);
    do_inputbox_A(ctx, buf, buf_size);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

// Helper: run one frame with a single key freshly pressed.
static void frame_key_pressed(WLX_Context *ctx, char *buf, size_t buf_size, WLX_Key_Code key) {
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[key] = true;
    test_frame_begin_ex(ctx, 200, 150, false, false, false, 0.0f,
                        NULL, keys_pressed, NULL);
    wlx_layout_begin(ctx, 1, WLX_VERT);
    do_inputbox_A(ctx, buf, buf_size);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

// Helper: focus the (single, full-rect) inputbox with a click frame.
static void frame_focus_click(WLX_Context *ctx, char *buf, size_t buf_size) {
    test_frame_begin(ctx, 200, 150, true, true);
    wlx_layout_begin(ctx, 1, WLX_VERT);
    do_inputbox_A(ctx, buf, buf_size);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

TEST(input_backspace_held_repeat) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "ABCDE";

    frame_focus_click(&ctx, buf, sizeof(buf));

    // Initial press deletes one, then two auto-repeat ticks delete two more.
    frame_key_pressed(&ctx, buf, sizeof(buf), WLX_KEY_BACKSPACE);
    frame_key_repeated(&ctx, buf, sizeof(buf), WLX_KEY_BACKSPACE);
    frame_key_repeated(&ctx, buf, sizeof(buf), WLX_KEY_BACKSPACE);

    ASSERT_EQ_STR(buf, "AB");
    wlx_context_destroy(&ctx);
}

TEST(input_delete_forward) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "ABC";

    frame_focus_click(&ctx, buf, sizeof(buf));

    // Move cursor to start, then forward-delete removes 'A'.
    frame_key_pressed(&ctx, buf, sizeof(buf), WLX_KEY_LEFT);
    frame_key_pressed(&ctx, buf, sizeof(buf), WLX_KEY_LEFT);
    frame_key_pressed(&ctx, buf, sizeof(buf), WLX_KEY_LEFT);
    frame_key_pressed(&ctx, buf, sizeof(buf), WLX_KEY_DELETE);

    ASSERT_EQ_STR(buf, "BC");

    // Cursor stays at 0: typing lands before 'B'.
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                        NULL, NULL, "X");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "XBC");
    wlx_context_destroy(&ctx);
}

TEST(input_delete_at_end_noop) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "AB";

    // Focus puts the cursor at the end; forward delete must be a no-op there.
    frame_focus_click(&ctx, buf, sizeof(buf));
    frame_key_pressed(&ctx, buf, sizeof(buf), WLX_KEY_DELETE);

    ASSERT_EQ_STR(buf, "AB");
    wlx_context_destroy(&ctx);
}

TEST(input_delete_utf8_forward) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    // "oB" with o-umlaut: 2 + 1 = 3 bytes
    char buf[64] = "\xC3\xB6\x42";

    frame_focus_click(&ctx, buf, sizeof(buf));

    // Cursor to byte 0, forward delete removes the whole 2-byte codepoint.
    frame_key_pressed(&ctx, buf, sizeof(buf), WLX_KEY_LEFT);
    frame_key_pressed(&ctx, buf, sizeof(buf), WLX_KEY_LEFT);
    frame_key_pressed(&ctx, buf, sizeof(buf), WLX_KEY_DELETE);

    ASSERT_EQ_STR(buf, "B");
    wlx_context_destroy(&ctx);
}

TEST(input_delete_held_repeat) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "ABCD";

    frame_focus_click(&ctx, buf, sizeof(buf));

    // Cursor to start, then press + one repeat tick delete two codepoints.
    for (int i = 0; i < 4; i++) frame_key_pressed(&ctx, buf, sizeof(buf), WLX_KEY_LEFT);
    frame_key_pressed(&ctx, buf, sizeof(buf), WLX_KEY_DELETE);
    frame_key_repeated(&ctx, buf, sizeof(buf), WLX_KEY_DELETE);

    ASSERT_EQ_STR(buf, "CD");
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Cursor movement tests
// ============================================================================

TEST(input_cursor_move_left_right) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "AB";

    // Frame 1: focus (cursor at end, pos=2)
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: press LEFT (cursor moves to pos=1)
    bool keys_left[WLX_KEY_COUNT] = {0};
    keys_left[WLX_KEY_LEFT] = true;
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_left, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 3: type 'X' at cursor pos=1 -> "AXB"
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "X");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "AXB");
    wlx_context_destroy(&ctx);
}

TEST(input_cursor_move_left_insert) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "CD";

    // Frame 1: focus (cursor at end, pos=2)
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: press LEFT twice -> cursor at pos=0
    bool keys_left[WLX_KEY_COUNT] = {0};
    keys_left[WLX_KEY_LEFT] = true;
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_left, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // second LEFT press
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_left, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 4: type 'Z' at pos=0 -> "ZCD"
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "Z");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "ZCD");
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Navigation: arrow repeat, word motion, HOME/END
// ============================================================================

// Helper: run one frame with a single key pressed while modifier bits are held.
static void frame_key_with_mods(WLX_Context *ctx, char *buf, size_t buf_size,
                                WLX_Key_Code key, uint32_t mods) {
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[key] = true;
    test_frame_begin_full(ctx, 200, 150, false, false, false, 0.0f,
                          NULL, keys_pressed, NULL, mods, NULL);
    wlx_layout_begin(ctx, 1, WLX_VERT);
    do_inputbox_A(ctx, buf, buf_size);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

// Helper: run one frame typing the given text.
static void frame_type_text(WLX_Context *ctx, char *buf, size_t buf_size, const char *text) {
    test_frame_begin_ex(ctx, 200, 150, false, false, false, 0.0f,
                        NULL, NULL, text);
    wlx_layout_begin(ctx, 1, WLX_VERT);
    do_inputbox_A(ctx, buf, buf_size);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

TEST(input_arrow_held_repeat) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "ABC";

    frame_focus_click(&ctx, buf, sizeof(buf));

    // Two auto-repeat ticks (no fresh press) move the cursor from 3 to 1.
    frame_key_repeated(&ctx, buf, sizeof(buf), WLX_KEY_LEFT);
    frame_key_repeated(&ctx, buf, sizeof(buf), WLX_KEY_LEFT);
    frame_type_text(&ctx, buf, sizeof(buf), "X");

    ASSERT_EQ_STR(buf, "AXBC");
    wlx_context_destroy(&ctx);
}

TEST(input_word_motion_left_right) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "foo bar baz";

    frame_focus_click(&ctx, buf, sizeof(buf));

    // Ctrl+LEFT jumps to the start of "baz" (byte 8).
    frame_key_with_mods(&ctx, buf, sizeof(buf), WLX_KEY_LEFT, WLX_MOD_CTRL);
    frame_type_text(&ctx, buf, sizeof(buf), "X");
    ASSERT_EQ_STR(buf, "foo bar Xbaz");

    // Two more Ctrl+LEFT land at buffer start (through "X..." and "bar"),
    // one more at "foo"; then Ctrl+RIGHT stops at the end of "foo" (byte 3).
    frame_key_with_mods(&ctx, buf, sizeof(buf), WLX_KEY_LEFT, WLX_MOD_CTRL);
    frame_key_with_mods(&ctx, buf, sizeof(buf), WLX_KEY_LEFT, WLX_MOD_CTRL);
    frame_key_with_mods(&ctx, buf, sizeof(buf), WLX_KEY_LEFT, WLX_MOD_CTRL);
    frame_key_with_mods(&ctx, buf, sizeof(buf), WLX_KEY_RIGHT, WLX_MOD_CTRL);
    frame_type_text(&ctx, buf, sizeof(buf), "Y");
    ASSERT_EQ_STR(buf, "fooY bar Xbaz");
    wlx_context_destroy(&ctx);
}

TEST(input_word_motion_alt_modifier) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "ab cd";

    frame_focus_click(&ctx, buf, sizeof(buf));

    // Alt+LEFT must also trigger word motion (Apple convention).
    frame_key_with_mods(&ctx, buf, sizeof(buf), WLX_KEY_LEFT, WLX_MOD_ALT);
    frame_type_text(&ctx, buf, sizeof(buf), "X");
    ASSERT_EQ_STR(buf, "ab Xcd");
    wlx_context_destroy(&ctx);
}

TEST(input_home_end_single_line) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "ABC";

    frame_focus_click(&ctx, buf, sizeof(buf));

    frame_key_pressed(&ctx, buf, sizeof(buf), WLX_KEY_HOME);
    frame_type_text(&ctx, buf, sizeof(buf), "X");
    ASSERT_EQ_STR(buf, "XABC");

    frame_key_pressed(&ctx, buf, sizeof(buf), WLX_KEY_END);
    frame_type_text(&ctx, buf, sizeof(buf), "Y");
    ASSERT_EQ_STR(buf, "XABCY");
    wlx_context_destroy(&ctx);
}

TEST(input_home_end_visual_line_with_newline) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "AB\nCD";

    // Focus: cursor at end (byte 5), on the "CD" line.
    frame_focus_click(&ctx, buf, sizeof(buf));

    // HOME jumps to the start of the second visual line (byte 3), not byte 0.
    frame_key_pressed(&ctx, buf, sizeof(buf), WLX_KEY_HOME);
    frame_type_text(&ctx, buf, sizeof(buf), "X");
    ASSERT_EQ_STR(buf, "AB\nXCD");

    // END jumps to the end of that same line.
    frame_key_pressed(&ctx, buf, sizeof(buf), WLX_KEY_END);
    frame_type_text(&ctx, buf, sizeof(buf), "Y");
    ASSERT_EQ_STR(buf, "AB\nXCDY");
    wlx_context_destroy(&ctx);
}

TEST(input_command_home_end_whole_buffer) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "AB\nCD";

    frame_focus_click(&ctx, buf, sizeof(buf));

    // Command+HOME jumps to the buffer start even from another visual line.
    frame_key_with_mods(&ctx, buf, sizeof(buf), WLX_KEY_HOME, test_command_mod());
    frame_type_text(&ctx, buf, sizeof(buf), "X");
    ASSERT_EQ_STR(buf, "XAB\nCD");

    // Command+END jumps to the buffer end.
    frame_key_with_mods(&ctx, buf, sizeof(buf), WLX_KEY_END, test_command_mod());
    frame_type_text(&ctx, buf, sizeof(buf), "Y");
    ASSERT_EQ_STR(buf, "XAB\nCDY");
    wlx_context_destroy(&ctx);
}

TEST(input_visual_line_bounds_wrapped) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    // Mock measure: 5px per char at font_size 10. A 26px rect holds 5 chars,
    // so "AAAA BBBB" wraps into "AAAA " / "BBBB" (character-level wrap keeps
    // the space on the first line).
    WLX_Rect rect = {0, 0, 26, 100};
    WLX_Text_Style ts = { .font_size = 10 };
    const char *text = "AAAA BBBB";
    size_t start = 99, end = 99;

    test_frame_begin(&ctx, 0, 0, false, false);

    // Offset inside the second wrapped line.
    ASSERT_TRUE(wlx_inputbox_visual_line_bounds(&ctx, rect, text, strlen(text), ts,
        WLX_LEFT, true, 7, &start, &end));
    ASSERT_EQ_INT(5, (int)start);
    ASSERT_EQ_INT(9, (int)end);

    // Offset inside the first wrapped line. Its end is the last caret
    // position on the row, 4, before the kept space: the break offset 5
    // belongs to the row it starts.
    ASSERT_TRUE(wlx_inputbox_visual_line_bounds(&ctx, rect, text, strlen(text), ts,
        WLX_LEFT, true, 2, &start, &end));
    ASSERT_EQ_INT(0, (int)start);
    ASSERT_EQ_INT(4, (int)end);

    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Buffer overflow protection
// ============================================================================

TEST(input_buffer_overflow) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    // Tiny buffer: only 4 chars + null
    char buf[5] = "";

    // Frame 1: focus
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: type "ABCDE" - should only fit 4 chars
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "ABCDE");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_INT((int)strlen(buf), 4);
    ASSERT_EQ_STR(buf, "ABCD");
    wlx_context_destroy(&ctx);
}

TEST(input_no_type_when_unfocused) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "";

    // Frame 1: no click -> not focused, send text input
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "X");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    bool focused = do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    ASSERT_FALSE(focused);
    test_frame_end(&ctx);

    // Buffer should still be empty
    ASSERT_EQ_STR(buf, "");
    wlx_context_destroy(&ctx);
}

// Size of the truncated prefix the pre-slice cursor path measured; kept
// as this test's own constant since the core no longer defines it.
#define TEST_INPUT_CURSOR_TEMP_SIZE 512

TEST(input_cursor_position_uses_full_buffer_layout) {
    WLX_Context ctx;
    test_ctx_init_cursor_capture(&ctx, 74, 500);
    char buf[700];
    WLX_Text_Style ts = { .font_size = 10 };
    WLX_Rect wr = {0, 0, 74, 500};
    WLX_Rect input_rect = { wr.x + 4, wr.y + 4, wr.w - 8, wr.h - 8 };
    WLX_Rect text_rect = {
        .x = input_rect.x + WLX_TEXT_FIELD_INSET,
        .y = input_rect.y,
        .w = input_rect.w - WLX_TEXT_FIELD_INSET - WLX_TEXT_CARET_WIDTH - WLX_TEXT_CARET_PADDING,
        .h = input_rect.h,
    };
    float expected_x = text_rect.x;
    float expected_y = text_rect.y;
    float legacy_x = text_rect.x;
    float legacy_y = text_rect.y;

    memset(buf, 'A', 520);
    buf[520] = '\0';

    // Frame 1: click to focus. The click also places the caret at the text
    // boundary under the pointer, so a second frame moves it to the buffer
    // end (byte 520, past the legacy temp capacity) with command+END.
    test_frame_begin(&ctx, 20, 250, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    bool focused = do_inputbox_long_cursor(&ctx, buf, sizeof(buf));
    ASSERT_TRUE(focused);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    input_reset_cursor_capture();

    bool keys_end[WLX_KEY_COUNT] = {0};
    keys_end[WLX_KEY_END] = true;
#if defined(__APPLE__)
    uint32_t cmd_mod = WLX_MOD_SUPER;
#else
    uint32_t cmd_mod = WLX_MOD_CTRL;
#endif
    test_frame_begin_full(&ctx, 20, 250, false, false, false, 0.0f,
                          NULL, keys_end, NULL, cmd_mod, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    focused = do_inputbox_long_cursor(&ctx, buf, sizeof(buf));
    ASSERT_TRUE(focused);

    // The inputbox draws its text vertically centered (WLX_LEFT), so the
    // reference cursor layout must use the same alignment to match the draw.
    // The field is multiline (wrap is a multiline option), so the reference
    // is prepared at the multiline unit budget: the 520-byte buffer crosses
    // the global per-run cap a label's preparation applies.
    {
        static WLX_Text_Line_Record ref_lines[WLX_INPUTBOX_MULTILINE_MAX_LINES];
        WLX_Text_Line_Array_Result ref = {0};
        ASSERT_TRUE(wlx_text_prepare_lines_slice(&ctx, text_rect, buf, 520, ts,
            (WLX_Text_Prepare_Opt){ .align = WLX_LEFT, .wrap = true, .wrap_strict_ws = true,
                                    .text_unit_cap = WLX_INPUTBOX_MULTILINE_MAX_UNITS },
            ref_lines, WLX_INPUTBOX_MULTILINE_MAX_LINES, &ref));
        ASSERT_TRUE(wlx_text_resolve_cursor_from_lines(&ctx, text_rect, buf, 520, ts,
            ref_lines, ref.line_count, 520, &expected_x, &expected_y));
    }

    // The caret at the end of a temp-sized prefix, laid out as a label
    // would: where a truncating copy would have put it.
    {
        static WLX_Text_Line_Record legacy_lines[WLX_TEXT_RUN_MAX_LINES];
        WLX_Text_Line_Array_Result legacy = {0};
        size_t prefix_len = TEST_INPUT_CURSOR_TEMP_SIZE - 1;
        ASSERT_TRUE(wlx_text_prepare_lines_slice(&ctx, text_rect, buf, prefix_len, ts,
            (WLX_Text_Prepare_Opt){ .align = WLX_LEFT, .wrap = true },
            legacy_lines, WLX_TEXT_RUN_MAX_LINES, &legacy));
        ASSERT_TRUE(wlx_text_resolve_cursor_from_lines(&ctx, text_rect, buf, legacy.text_length, ts,
            legacy_lines, legacy.line_count, legacy.text_length, &legacy_x, &legacy_y));
    }

    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(1, _input_cursor_draw_count);
    ASSERT_EQ_F(_input_cursor_x1, expected_x, 0.1f);
    ASSERT_EQ_F(_input_cursor_y1, expected_y, 0.1f);
    ASSERT_TRUE(fabsf(expected_x - legacy_x) > 0.1f || fabsf(expected_y - legacy_y) > 0.1f);
    ASSERT_EQ_F(_input_cursor_x2, expected_x, 0.1f);
    ASSERT_EQ_F(_input_cursor_y2, expected_y + 10.0f, 0.1f);
    wlx_context_destroy(&ctx);
}

TEST(input_text_clip_restores_scroll_panel_clip) {
    WLX_Context ctx;
    test_ctx_init_clip_capture(&ctx, 200, 120);
    char buf[128] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

    input_reset_clip_capture();

    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    wlx_scroll_panel_begin(&ctx, 80, .height = 80, .show_scrollbar = false);
    wlx_inputbox(&ctx, NULL, buf, sizeof(buf),
        .height = 30, .content_padding = 4, .font_size = 10,
        .multiline = true, .wrap = true, .border_width = 0);
    wlx_scroll_panel_end(&ctx);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_TRUE(_input_clip_count >= 5);
    ASSERT_EQ_INT(_input_clip_log[0].kind, 1);
    ASSERT_EQ_INT(_input_clip_log[1].kind, 1);
    ASSERT_EQ_INT(_input_clip_log[2].kind, 2);
    ASSERT_EQ_INT(_input_clip_log[3].kind, 1);
    ASSERT_EQ_INT(_input_clip_log[4].kind, 2);
    ASSERT_EQ_RECT(_input_clip_log[3].rect, _input_clip_log[0].rect, 0.1f);
    ASSERT_TRUE(_input_clip_log[1].rect.w < _input_clip_log[0].rect.w);
    ASSERT_TRUE(_input_clip_log[1].rect.h < _input_clip_log[0].rect.h);
    wlx_context_destroy(&ctx);
}

TEST(inputbox_draws_when_line_height_exceeds_text_rect) {
    WLX_Context ctx;
    test_ctx_init_tall_text_input_capture(&ctx, 80, 40);
    char buf[64] = "abc";

    input_reset_cursor_capture();
    input_reset_text_capture();

    test_frame_begin(&ctx, 40, 20, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    bool focused = false;
    (void)wlx_inputbox_impl(&ctx, NULL, buf, sizeof(buf),
        wlx_default_inputbox_opt(.height = 40, .content_padding = 10,
            .font_size = 16, .wrap = false, .border_width = 1,
            .out_focused = &focused),
        __FILE__, __LINE__);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_TRUE(focused);
    ASSERT_EQ_INT(1, _input_text_draw_count);
    ASSERT_EQ_STR(_input_text_draw_text, "abc");
    ASSERT_EQ_INT(1, _input_cursor_draw_count);
    ASSERT_EQ_F(_input_cursor_x1, 39.0f, 0.1f);   // the cell boundary after "abc"
    // The 20px reported line height exceeds the 16px (border-inset) interior,
    // so a 16px caret centered on the line would span the whole box and sit on
    // both borders. The caret is clamped to the interior with a 1px breathing
    // margin: input_rect.y=10, border_inset=2, so the interior runs y=12..28
    // and the caret is pinned to 13..27 -- clear of the box borders (y=10/30)
    // while still matching the text extent rather than shrinking below it.
    ASSERT_EQ_F(_input_cursor_y1, 13.0f, 0.1f);
    ASSERT_EQ_F(_input_cursor_y2, 27.0f, 0.1f);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// UTF-8 typing tests
// ============================================================================

TEST(input_type_utf8_2byte) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "";

    // Frame 1: click to focus
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: type "ö" (0xC3 0xB6 = 2 bytes)
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "\xC3\xB6");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "\xC3\xB6");
    ASSERT_EQ_INT(2, strlen(buf));
    wlx_context_destroy(&ctx);
}

TEST(input_type_utf8_mixed) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64] = "";

    // Frame 1: click to focus
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: type "A"
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "A");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 3: type "ö"
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "\xC3\xB6");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "A\xC3\xB6");
    wlx_context_destroy(&ctx);
}

// ============================================================================
// UTF-8 cursor movement tests
// ============================================================================

TEST(input_cursor_utf8_left) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    // "Aö" = 1 + 2 = 3 bytes
    char buf[64] = "A\xC3\xB6";

    // Frame 1: click to focus (cursor at end = byte 3)
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: press LEFT -> cursor should jump to byte 1 (before ö, skipping 2 bytes)
    bool keys_left[WLX_KEY_COUNT] = {0};
    keys_left[WLX_KEY_LEFT] = true;
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_left, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 3: press LEFT again -> cursor at byte 0
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_left, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 4: type "X" at position 0 -> "XAö"
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "X");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "XA\xC3\xB6");
    wlx_context_destroy(&ctx);
}

TEST(input_cursor_utf8_right) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    // "öB" = 2 + 1 = 3 bytes
    char buf[64] = "\xC3\xB6\x42";

    // Frame 1: click to focus (cursor at end = byte 3)
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: press LEFT twice -> cursor at byte 0
    bool keys_left[WLX_KEY_COUNT] = {0};
    keys_left[WLX_KEY_LEFT] = true;
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_left, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_left, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 4: press RIGHT -> cursor should jump to byte 2 (after ö)
    bool keys_right[WLX_KEY_COUNT] = {0};
    keys_right[WLX_KEY_RIGHT] = true;
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_right, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 5: type "X" at byte 2 -> "öXB"
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "X");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "\xC3\xB6XB");
    wlx_context_destroy(&ctx);
}

// ============================================================================
// UTF-8 backspace tests
// ============================================================================

TEST(input_backspace_utf8) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    // "AöB" = 1 + 2 + 1 = 4 bytes
    char buf[64] = "A\xC3\xB6\x42";

    // Frame 1: click to focus (cursor at end = byte 4)
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: press LEFT -> cursor at byte 3 (after ö, before B)
    bool keys_left[WLX_KEY_COUNT] = {0};
    keys_left[WLX_KEY_LEFT] = true;
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_left, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 3: press Backspace -> should delete ö (2 bytes), leaving "AB"
    bool keys_bs[WLX_KEY_COUNT] = {0};
    keys_bs[WLX_KEY_BACKSPACE] = true;
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_bs, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "AB");
    wlx_context_destroy(&ctx);
}

TEST(input_backspace_utf8_at_start) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    // "öB" = 2 + 1 = 3 bytes
    char buf[64] = "\xC3\xB6\x42";

    // Frame 1: click to focus (cursor at end = byte 3)
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2-3: press LEFT twice -> cursor at byte 0
    bool keys_left[WLX_KEY_COUNT] = {0};
    keys_left[WLX_KEY_LEFT] = true;
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_left, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_left, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 4: press Backspace at position 0 -> no-op
    bool keys_bs[WLX_KEY_COUNT] = {0};
    keys_bs[WLX_KEY_BACKSPACE] = true;
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, keys_bs, NULL);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "\xC3\xB6\x42");
    wlx_context_destroy(&ctx);
}

// ============================================================================
// UTF-8 buffer overflow test
// ============================================================================

TEST(input_utf8_buffer_full) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    // Buffer of 4: can hold "ö" (2 bytes) + NUL, but not "ö" + "€" (2+3=5 > 3 usable)
    char buf[4] = "";

    // Frame 1: click to focus
    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // Frame 2: type "ö" (2 bytes) - should fit (2 + NUL = 3 <= 4)
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "\xC3\xB6");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "\xC3\xB6");

    // Frame 3: type "€" (3 bytes) - doesn't fit (2 + 3 = 5 > 3 usable), buffer unchanged
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "\xE2\x82\xAC");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "\xC3\xB6");
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Inputbox cursor scissor coverage
// ============================================================================

// Fitted text clips only when a drawn run would overflow. The inputbox cursor
// is a line primitive, so it keeps its own narrow scope whenever it is visible.
TEST(inputbox_cursor_uses_scissor_scope) {
    WLX_Context ctx;
    test_ctx_init_clip_line_capture(&ctx, 400, 60);
    char buf[64] = "abc";

    input_reset_clip_capture();
    input_reset_cursor_capture();

    // Frame 1: click to focus so the cursor is drawn on this frame.
    test_frame_begin(&ctx, 200, 30, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_inputbox_impl(&ctx, NULL, buf, sizeof(buf),
        wlx_default_inputbox_opt(.height = 60, .content_padding = 4,
            .font_size = 10, .wrap = false, .border_width = 0),
        __FILE__, __LINE__);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    // The cursor blink_time starts at 0 and frame_time is 0 in tests,
    // so 0 < 0.5 * 1.0: cursor is visible.
    ASSERT_EQ_INT(_input_cursor_draw_count, 1);

    ASSERT_TRUE(_input_clip_count >= 2);

    int cursor_begin = -1;
    for (size_t i = 0; i < _input_clip_count; i++) {
        if (_input_clip_log[i].kind == 1) { cursor_begin = (int)i; break; }
    }
    ASSERT_TRUE(cursor_begin >= 0);

    int cursor_end = -1;
    for (size_t i = (size_t)(cursor_begin + 1); i < _input_clip_count; i++) {
        if (_input_clip_log[i].kind == 2) { cursor_end = (int)i; break; }
    }
    ASSERT_TRUE(cursor_end > cursor_begin);
    wlx_context_destroy(&ctx);
}

TEST(inputbox_typing_resets_cursor_blink) {
    WLX_Context ctx;
    test_ctx_init_cursor_capture(&ctx, 400, 300);
    char buf[64] = "";

    test_frame_begin(&ctx, 200, 150, true, true);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    for (int frame_index = 0; frame_index < 40; frame_index++) {
        test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                             NULL, NULL, NULL);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        do_inputbox_A(&ctx, buf, sizeof(buf));
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
    }

    input_reset_cursor_capture();
    test_frame_begin_ex(&ctx, 200, 150, false, false, false, 0.0f,
                         NULL, NULL, "X");
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    do_inputbox_A(&ctx, buf, sizeof(buf));
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_STR(buf, "X");
    ASSERT_EQ_INT(1, _input_cursor_draw_count);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Suite
// ============================================================================

// ============================================================================
// Text field label: settled before it draws
// ============================================================================

// The field frame (inputbox and editor) settles the label's width before it
// draws the label: in a field too narrow for the label and the minimum input
// width, the label is drawn into the width left to it, so it stops at the
// field box instead of running under it. Geometry (mock font: 5 px a byte,
// font 10, content padding 10): the label "Label text: " is 60 px; a 90 px
// widget leaves it x 10..50 and puts the box at x 50; a 400 px one fits it.

#define TFL_CAP 16
static struct { bool text; float x, end, y; size_t len; } tfl_ev[TFL_CAP];
static int tfl_n;
static void tfl_text(const char *t, size_t t_len, float x, float y, WLX_Text_Style st, void *u) {
    (void)t;
    (void)u;
    if (tfl_n >= TFL_CAP) return;
    size_t n = t_len;
    tfl_ev[tfl_n].text = true; tfl_ev[tfl_n].x = x; tfl_ev[tfl_n].y = y; tfl_ev[tfl_n].len = n;
    tfl_ev[tfl_n].end = x + (float)n * (float)st.font_size * 0.5f;
    tfl_n++;
}
static void tfl_rect(WLX_Rect r, WLX_Color c, void *u) {
    (void)c; (void)u;
    if (tfl_n >= TFL_CAP) return;
    tfl_ev[tfl_n].text = false; tfl_ev[tfl_n].x = r.x; tfl_ev[tfl_n].end = r.x + r.w;
    tfl_ev[tfl_n].y = r.y; tfl_ev[tfl_n].len = 0;
    tfl_n++;
}

// One frame of a labelled field `w` px wide: an inputbox (multiline when
// asked, with `label_wrap` and the body's `wrap` as given) or an editor.
// Leaves the draws in tfl_ev. The top and bottom content padding are
// tfl_pad_top / tfl_pad_bottom (unset: 10).
static float tfl_pad_top = WLX_UNSET, tfl_pad_bottom = WLX_UNSET;
static bool tfl_body_wrap = false;
static void tfl_frame(int w, bool editor, bool multiline, bool label_wrap) {
    WLX_Context ctx;
    test_ctx_init(&ctx, w, 120);
    ctx.backend.draw_text = tfl_text;
    ctx.backend.draw_rect = tfl_rect;
    static char buf[32];
    strcpy(buf, "body");
    tfl_n = 0;
    test_frame_begin(&ctx, -5, -5, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    if (editor) {
        size_t len = strlen(buf);
        wlx_editor(&ctx, "Label text: ", buf, sizeof buf, &len, .height = 60, .font_size = 10, .border_width = 0);
    } else {
        wlx_inputbox(&ctx, "Label text: ", buf, sizeof buf, .height = 60, .font_size = 10, .border_width = 0,
                     .multiline = multiline, .wrap = tfl_body_wrap, .label_wrap = label_wrap,
                     .content_padding_top = tfl_pad_top, .content_padding_bottom = tfl_pad_bottom);
    }
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// The label's draws come before the first rect, the field box.
static int tfl_box(void) {
    for (int i = 0; i < tfl_n; i++) if (!tfl_ev[i].text) return i;
    return -1;
}

TEST(text_field_label_stops_at_the_box) {
    for (int editor = 0; editor < 2; editor++) {
        tfl_frame(90, editor, false, false);
        int box = tfl_box();
        ASSERT_EQ_INT(1, box);                          // one label draw, then the box
        ASSERT_EQ_F(50.0f, tfl_ev[box].x, 0.01f);
        ASSERT_EQ_F(10.0f, tfl_ev[0].x, 0.01f);
        ASSERT_TRUE(tfl_ev[0].end <= tfl_ev[box].x + 0.01f);

        tfl_frame(400, editor, false, false);           // a field that fits: the whole label
        box = tfl_box();
        ASSERT_EQ_INT(1, box);
        ASSERT_EQ_INT(12, (int)tfl_ev[0].len);
        ASSERT_EQ_F(70.0f, tfl_ev[0].end, 0.01f);
    }
}

// A narrowed label wraps into rows under .label_wrap, each row inside the
// settled width, in a single-line field as in a multiline one; with it off
// the label draws one clipped row, whatever the body's .wrap says. A label
// that fits draws one row either way.
TEST(text_field_narrowed_label_wraps_under_wrap) {
    for (int multiline = 0; multiline < 2; multiline++) {
        tfl_frame(90, false, multiline, true);
        int box = tfl_box();
        ASSERT_EQ_INT(2, box);                          // "Label " / "text: "
        ASSERT_TRUE(tfl_ev[1].y > tfl_ev[0].y);
        for (int i = 0; i < box; i++) ASSERT_TRUE(tfl_ev[i].end <= tfl_ev[box].x + 0.01f);
    }

    tfl_body_wrap = true;                               // the body's wrap is not the label's
    tfl_frame(90, false, true, false);
    tfl_body_wrap = false;
    ASSERT_EQ_INT(1, tfl_box());

    tfl_frame(400, false, true, true);
    ASSERT_EQ_INT(1, tfl_box());
    ASSERT_EQ_INT(12, (int)tfl_ev[0].len);

    // A label that fits keeps its one-line rect with the wrap on: under
    // unequal top and bottom padding it sits where the wrap-off label does,
    // not centred in the content band.
    tfl_pad_top = 2.0f; tfl_pad_bottom = 18.0f;
    tfl_frame(400, false, true, false);
    float y_off = tfl_ev[0].y;
    tfl_frame(400, false, true, true);
    tfl_pad_top = WLX_UNSET; tfl_pad_bottom = WLX_UNSET;
    ASSERT_EQ_F(y_off, tfl_ev[0].y, 0.0f);
}

// wlx_textarea presets the body and the label wrap: a narrowed label wraps,
// and a long line wraps into rows (both presets overridable per call).
TEST(textarea_presets_wrap_and_label_wrap) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 90, 120);
    ctx.backend.draw_text = tfl_text;
    ctx.backend.draw_rect = tfl_rect;
    static char buf[64];
    strcpy(buf, "aaa bbb ccc");
    tfl_n = 0;
    test_frame_begin(&ctx, -5, -5, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
    wlx_textarea(&ctx, "Label text: ", buf, sizeof buf, .height = 60, .font_size = 10, .border_width = 0);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
    int box = tfl_box();
    ASSERT_EQ_INT(2, box);                              // the label in two rows
    ASSERT_TRUE(tfl_n - box - 1 >= 2);                  // the body in two or more rows
}

SUITE(input) {
    RUN_TEST(input_return_reports_text_changed_not_focus);
    // Focus
    RUN_TEST(input_focus_on_click);
    RUN_TEST(input_unfocus_enter);
    RUN_TEST(input_unfocus_click_away);
    RUN_TEST(input_tab_transfers_focus);

    // Typing
    RUN_TEST(input_type_char);
    RUN_TEST(input_type_multiple_chars);
    RUN_TEST(input_type_across_frames);

    // Backspace
    RUN_TEST(input_backspace);
    RUN_TEST(input_backspace_empty);

    // Held-repeat + forward delete
    RUN_TEST(input_backspace_held_repeat);
    RUN_TEST(input_delete_forward);
    RUN_TEST(input_delete_at_end_noop);
    RUN_TEST(input_delete_utf8_forward);
    RUN_TEST(input_delete_held_repeat);

    // Cursor movement
    RUN_TEST(input_cursor_move_left_right);
    RUN_TEST(input_cursor_move_left_insert);

    // Navigation: repeat, word motion, HOME/END
    RUN_TEST(input_arrow_held_repeat);
    RUN_TEST(input_word_motion_left_right);
    RUN_TEST(input_word_motion_alt_modifier);
    RUN_TEST(input_home_end_single_line);
    RUN_TEST(input_home_end_visual_line_with_newline);
    RUN_TEST(input_command_home_end_whole_buffer);
    RUN_TEST(input_visual_line_bounds_wrapped);

    // Buffer limits
    RUN_TEST(input_buffer_overflow);
    RUN_TEST(input_no_type_when_unfocused);
    RUN_TEST(input_cursor_position_uses_full_buffer_layout);
    RUN_TEST(input_text_clip_restores_scroll_panel_clip);
    RUN_TEST(inputbox_draws_when_line_height_exceeds_text_rect);

    // Scissor scope structure
    RUN_TEST(inputbox_cursor_uses_scissor_scope);
    RUN_TEST(inputbox_typing_resets_cursor_blink);

    // UTF-8 typing
    RUN_TEST(input_type_utf8_2byte);
    RUN_TEST(input_type_utf8_mixed);

    // UTF-8 cursor movement
    RUN_TEST(input_cursor_utf8_left);
    RUN_TEST(input_cursor_utf8_right);

    // UTF-8 backspace
    RUN_TEST(input_backspace_utf8);
    RUN_TEST(input_backspace_utf8_at_start);

    // UTF-8 buffer overflow
    RUN_TEST(input_utf8_buffer_full);

    // Text field label: settled before it draws
    RUN_TEST(text_field_label_stops_at_the_box);
    RUN_TEST(text_field_narrowed_label_wraps_under_wrap);
    RUN_TEST(textarea_presets_wrap_and_label_wrap);
}
