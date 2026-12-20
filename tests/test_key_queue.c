// test_key_queue.c - the key queue every adapter feeds (WLX_Key_Queue): the
// order rule tested once, on the queue itself and through real widgets.
//
// The case table pushes presses and text as a platform delivers them (a
// key's press before its text; a key with no WLX_Key_Code, such as the
// comma, or an input method's commit, brings text with no press) and lists
// the frames the queue hands out. The widget table types edits into an
// inputbox, an editor and two buttons, a frame per press and all inside one
// frame, and both must read the same.

typedef struct { WLX_Key_Code key; uint32_t mods; const char *text; } KQ_Ev;

static const char *kq_key_name(int k) {
    switch (k) {
        case WLX_KEY_A: return "A";
        case WLX_KEY_B: return "B";
        case WLX_KEY_C: return "C";
        case WLX_KEY_F: return "F";
        case WLX_KEY_G: return "G";
        case WLX_KEY_X: return "X";
        case WLX_KEY_SPACE: return "SPACE";
        case WLX_KEY_TAB: return "TAB";
        case WLX_KEY_ENTER: return "ENTER";
        case WLX_KEY_LEFT: return "LEFT";
        case WLX_KEY_BACKSPACE: return "BACKSPACE";
        default: return "?";
    }
}

static void kq_push(WLX_Key_Queue *q, const KQ_Ev *ev, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (ev[i].key != WLX_KEY_NONE) wlx_key_queue_press(q, ev[i].key, ev[i].mods);
        if (ev[i].text != NULL) wlx_key_queue_text(q, ev[i].text, strlen(ev[i].text));
    }
}

// The frames until the queue is empty, as "KEYS:mods:text" joined by " | ".
static const char *kq_frames(WLX_Key_Queue *q, uint32_t held) {
    static char out[512];
    out[0] = '\0';
    for (int frame = 0; frame < 16 && wlx_key_queue_waiting(q); frame++) {
        WLX_Input_State in;
        memset(&in, 0, sizeof in);
        wlx_key_queue_take(q, &in, held);
        char keys[96] = "";
        for (int k = 1; k < WLX_KEY_COUNT; k++) {
            if (!in.keys_pressed[k]) continue;
            if (keys[0]) strncat(keys, " ", sizeof keys - strlen(keys) - 1);
            strncat(keys, kq_key_name(k), sizeof keys - strlen(keys) - 1);
        }
        char one[256];
        snprintf(one, sizeof one, "%s%s:%u:%s", out[0] ? " | " : "", keys,
                 (unsigned)in.modifiers, in.text_input);
        strncat(out, one, sizeof out - strlen(out) - 1);
    }
    return out;
}

#define KQ_N(a) (sizeof(a) / sizeof((a)[0]))
#define KQ_CTRL WLX_MOD_CTRL

TEST(key_queue_batches_keep_presses_and_text_in_order) {
    static const struct { const char *name; KQ_Ev ev[5]; size_t n; uint32_t held; const char *want; } rows[] = {
        { "a, b, Left, c",
          { { WLX_KEY_A, 0, "a" }, { WLX_KEY_B, 0, "b" }, { WLX_KEY_LEFT, 0, NULL }, { WLX_KEY_C, 0, "c" } }, 4, 0,
          "A B:0:ab | LEFT:0: | C:0:c" },
        { "Backspace, comma, x",
          { { WLX_KEY_BACKSPACE, 0, NULL }, { WLX_KEY_NONE, 0, "," }, { WLX_KEY_X, 0, "x" } }, 3, 0,
          "BACKSPACE:0: | X:0:,x" },
        { "comma, Ctrl+A, x",
          { { WLX_KEY_NONE, 0, "," }, { WLX_KEY_A, KQ_CTRL, NULL }, { WLX_KEY_X, 0, "x" } }, 3, 0,
          ":0:, | A:2: | X:0:x" },
        { "Ctrl+A, Ctrl+X",
          { { WLX_KEY_A, KQ_CTRL, NULL }, { WLX_KEY_X, KQ_CTRL, NULL } }, 2, 0,
          "A:2: | X:2:" },
        { "a, a, b",
          { { WLX_KEY_A, 0, "a" }, { WLX_KEY_A, 0, "a" }, { WLX_KEY_B, 0, "b" } }, 3, 0,
          "A:0:a | A B:0:ab" },
        { "Shift+a, b",
          { { WLX_KEY_A, WLX_MOD_SHIFT, "A" }, { WLX_KEY_B, 0, "b" } }, 2, 0,
          "A:1:A | B:0:b" },
        { "Alt+f, Alt+g",
          { { WLX_KEY_F, WLX_MOD_ALT, NULL }, { WLX_KEY_G, WLX_MOD_ALT, NULL } }, 2, 0,
          "F G:4:" },
        { "Space, Tab, Space",
          { { WLX_KEY_SPACE, 0, NULL }, { WLX_KEY_TAB, 0, NULL }, { WLX_KEY_SPACE, 0, NULL } }, 3, 0,
          "SPACE:0: | TAB:0: | SPACE:0:" },
        { "text with no press, Alt held",
          { { WLX_KEY_NONE, 0, "nihao" } }, 1, WLX_MOD_ALT,
          ":4:nihao" },
        { "Enter, hyphen",
          { { WLX_KEY_ENTER, 0, NULL }, { WLX_KEY_NONE, 0, "-" } }, 2, 0,
          "ENTER:0: | :0:-" },
        { "text, then Backspace",
          { { WLX_KEY_NONE, 0, "ab" }, { WLX_KEY_BACKSPACE, 0, NULL } }, 2, 0,
          ":0:ab | BACKSPACE:0:" },
        { "a, comma, Left, b",
          { { WLX_KEY_A, 0, "a" }, { WLX_KEY_NONE, 0, "," }, { WLX_KEY_LEFT, 0, NULL }, { WLX_KEY_B, 0, "b" } }, 4, 0,
          "A:0:a, | LEFT:0: | B:0:b" },
        { "a wide character, Left, b",
          { { WLX_KEY_A, 0, "\xc3\xa9" }, { WLX_KEY_LEFT, 0, NULL }, { WLX_KEY_B, 0, "b" } }, 3, 0,
          "A:0:\xc3\xa9 | LEFT:0: | B:0:b" },
    };
    for (size_t i = 0; i < KQ_N(rows); i++) {
        WLX_Key_Queue q;
        wlx_key_queue_clear(&q);
        kq_push(&q, rows[i].ev, rows[i].n);
        char got[600], want[600];
        snprintf(got, sizeof got, "%s: %s", rows[i].name, kq_frames(&q, rows[i].held));
        snprintf(want, sizeof want, "%s: %s", rows[i].name, rows[i].want);
        ASSERT_EQ_STR(got, want);
        ASSERT_FALSE(wlx_key_queue_waiting(&q));
    }
}

TEST(key_queue_types_text_is_a_letter_digit_or_space_without_ctrl_or_super) {
    ASSERT_TRUE(wlx_key_types_text(WLX_KEY_A, 0));
    ASSERT_TRUE(wlx_key_types_text(WLX_KEY_Z, WLX_MOD_SHIFT));
    ASSERT_TRUE(wlx_key_types_text(WLX_KEY_0, WLX_MOD_ALT));
    ASSERT_TRUE(wlx_key_types_text(WLX_KEY_SPACE, 0));
    ASSERT_FALSE(wlx_key_types_text(WLX_KEY_A, WLX_MOD_CTRL));
    ASSERT_FALSE(wlx_key_types_text(WLX_KEY_A, WLX_MOD_SUPER));
    ASSERT_FALSE(wlx_key_types_text(WLX_KEY_BACKSPACE, 0));
    ASSERT_FALSE(wlx_key_types_text(WLX_KEY_TAB, 0));
    ASSERT_FALSE(wlx_key_types_text(WLX_KEY_F1, 0));
}

// A press that finds the queue full is reported by the adapter's polled
// edge; the frame that reads an edge for the queue's first press skips it.
TEST(key_queue_full_reports_overflow_and_an_edge_stands_for_the_first_press) {
    WLX_Key_Queue q;
    wlx_key_queue_clear(&q);
    for (int i = 0; i < WLX_KEY_QUEUE_PRESSES + 6; i++)
        wlx_key_queue_press(&q, (i & 1) ? WLX_KEY_G : WLX_KEY_F, 0);
    ASSERT_EQ_INT(WLX_KEY_QUEUE_PRESSES, q.press_count);
    ASSERT_TRUE(q.press_overflow);

    WLX_Input_State in;
    memset(&in, 0, sizeof in);
    in.keys_pressed[WLX_KEY_F] = true;    // the adapter's edge
    wlx_key_queue_take(&q, &in, 0);
    ASSERT_TRUE(in.keys_pressed[WLX_KEY_F]);
    ASSERT_FALSE(in.keys_pressed[WLX_KEY_G]);
    ASSERT_EQ_INT(WLX_KEY_QUEUE_PRESSES - 1, q.press_count);
}

// Text past the cap is dropped, and later text with it, until the queue's
// text drains; it is taken in whole codepoints.
TEST(key_queue_text_past_the_cap_drops_until_it_drains) {
    WLX_Key_Queue q;
    wlx_key_queue_clear(&q);
    for (int i = 0; i < 100; i++) wlx_key_queue_text(&q, "ab", 2);
    ASSERT_EQ_INT(WLX_INPUT_TEXT_BYTES - 1, (long)q.text_len);
    ASSERT_TRUE(q.text_overflowed);
    wlx_key_queue_text(&q, "z", 1);
    ASSERT_EQ_INT(WLX_INPUT_TEXT_BYTES - 1, (long)q.text_len);

    WLX_Input_State in;
    memset(&in, 0, sizeof in);
    wlx_key_queue_take(&q, &in, 0);
    ASSERT_EQ_INT(WLX_INPUT_TEXT_BYTES - 1, (long)strlen(in.text_input));
    ASSERT_FALSE(q.text_overflowed);
    wlx_key_queue_text(&q, "z", 1);
    ASSERT_EQ_INT(1, (long)q.text_len);

    // A codepoint that does not fit whole is not split.
    wlx_key_queue_clear(&q);
    for (int i = 0; i < WLX_INPUT_TEXT_BYTES - 2; i++) wlx_key_queue_text(&q, "x", 1);
    wlx_key_queue_text(&q, "\xc3\xa9", 2);
    ASSERT_EQ_INT(WLX_INPUT_TEXT_BYTES - 2, (long)q.text_len);
    ASSERT_TRUE(q.text_overflowed);
}

// The wait helpers ask whether anything waits: a press, or text held back
// after a press that types no text.
TEST(key_queue_waits_while_a_press_or_text_waits) {
    WLX_Key_Queue q;
    wlx_key_queue_clear(&q);
    ASSERT_FALSE(wlx_key_queue_waiting(&q));
    wlx_key_queue_press(&q, WLX_KEY_BACKSPACE, 0);
    wlx_key_queue_text(&q, ",", 1);
    ASSERT_TRUE(wlx_key_queue_waiting(&q));
    WLX_Input_State in;
    memset(&in, 0, sizeof in);
    wlx_key_queue_take(&q, &in, 0);
    ASSERT_TRUE(in.keys_pressed[WLX_KEY_BACKSPACE]);
    ASSERT_EQ_STR(in.text_input, "");
    ASSERT_TRUE(wlx_key_queue_waiting(&q));     // the comma, for the next frame
    memset(&in, 0, sizeof in);
    wlx_key_queue_take(&q, &in, 0);
    ASSERT_EQ_STR(in.text_input, ",");
    ASSERT_FALSE(wlx_key_queue_waiting(&q));

    wlx_key_queue_press(&q, WLX_KEY_A, 0);
    wlx_key_queue_clear(&q);
    ASSERT_FALSE(wlx_key_queue_waiting(&q));
}

// ----------------------------------------------------------------------------
// Through real widgets: an inputbox holding "hello world", an editor holding
// "hello\nworld" (the caret at the end), and two buttons, the first focused.
// ----------------------------------------------------------------------------

enum { KQ_FIELD, KQ_EDITOR, KQ_BUTTONS };
static WLX_Key_Queue kq_q;
static int    kq_click = -1;
static int    kq_mode;
static int    kq_clicks[2];
static size_t kq_len;

static void kq_input(WLX_Context *ctx) {
    memset(&ctx->input, 0, sizeof ctx->input);
    ctx->input.mouse_x = kq_click >= 0 ? 100 : -100;
    ctx->input.mouse_y = kq_click >= 0 ? 30 : -100;
    ctx->input.mouse_down = ctx->input.mouse_clicked = kq_click > 0;
    wlx_key_queue_take(&kq_q, &ctx->input, 0);
}

static void kq_frame(WLX_Context *ctx, char *buf, size_t cap) {
    wlx_begin(ctx, ctx->rect, kq_input);
    if (kq_mode == KQ_BUTTONS) {
        wlx_layout_begin(ctx, 2, WLX_VERT, .padding = 0, .gap = 0);
        if (wlx_button(ctx, "one", .height = 40)) kq_clicks[0]++;
        if (wlx_button(ctx, "two", .height = 40)) kq_clicks[1]++;
    } else if (kq_mode == KQ_EDITOR) {
        wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
        wlx_editor(ctx, NULL, buf, cap, &kq_len, .height = 90);
    } else {
        wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
        wlx_inputbox(ctx, NULL, buf, cap, .height = 60);
    }
    wlx_layout_end(ctx);
    wlx_end(ctx);
}

static void kq_press(WLX_Key_Code key, uint32_t mods) { wlx_key_queue_press(&kq_q, key, mods); }

static void kq_run(int mode, const KQ_Ev *ev, bool each, char *out, size_t out_cap) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 300, 100);
    wlx_key_queue_clear(&kq_q);
    char buf[64];
    snprintf(buf, sizeof buf, "%s", mode == KQ_EDITOR ? "hello\nworld" : "hello world");
    kq_mode = mode;
    kq_len = strlen(buf);
    kq_clicks[0] = kq_clicks[1] = 0;
    if (mode == KQ_BUTTONS) {
        kq_frame(&ctx, buf, sizeof buf);
        kq_press(WLX_KEY_TAB, 0);
        kq_frame(&ctx, buf, sizeof buf);
        kq_frame(&ctx, buf, sizeof buf);
    } else {
        kq_click = 0; kq_frame(&ctx, buf, sizeof buf);
        kq_click = 1; kq_frame(&ctx, buf, sizeof buf);
        kq_click = 0; kq_frame(&ctx, buf, sizeof buf);
        kq_click = -1;
        kq_press(WLX_KEY_END, test_command_mod());
        kq_frame(&ctx, buf, sizeof buf);
        kq_press(WLX_KEY_END, 0);
        kq_frame(&ctx, buf, sizeof buf);
        kq_frame(&ctx, buf, sizeof buf);
    }
    for (; ev->key != WLX_KEY_NONE || ev->text != NULL; ev++) {
        kq_push(&kq_q, ev, 1);
        if (each) kq_frame(&ctx, buf, sizeof buf);
    }
    for (int i = 0; i < 16 && wlx_key_queue_waiting(&kq_q); i++) kq_frame(&ctx, buf, sizeof buf);
    for (int i = 0; i < 3; i++) kq_frame(&ctx, buf, sizeof buf);
    if (mode == KQ_BUTTONS) {
        snprintf(out, out_cap, "%d,%d", kq_clicks[0], kq_clicks[1]);
    } else {
        buf[mode == KQ_EDITOR ? kq_len : strlen(buf)] = 0;
        snprintf(out, out_cap, "%s", buf);
    }
    wlx_context_destroy(&ctx);
}

TEST(key_queue_edits_read_the_same_a_press_per_frame_and_inside_one_frame) {
    uint32_t cmd = test_command_mod();
    // Up to four events; a zero entry ends them. A key of WLX_KEY_NONE with
    // text is text that came with no press.
    const struct { const char *name; int mode; KQ_Ev ev[5]; const char *want; } rows[] = {
        { "Shift+Left, Backspace, x", KQ_FIELD,
          { { WLX_KEY_LEFT, WLX_MOD_SHIFT, NULL }, { WLX_KEY_BACKSPACE, 0, NULL }, { WLX_KEY_X, 0, "x" } },
          "hello worlx" },
        { "a, b, Left, c", KQ_FIELD,
          { { WLX_KEY_A, 0, "a" }, { WLX_KEY_B, 0, "b" }, { WLX_KEY_LEFT, 0, NULL }, { WLX_KEY_C, 0, "c" } },
          "hello worldacb" },
        { "Backspace, x, y", KQ_FIELD,
          { { WLX_KEY_BACKSPACE, 0, NULL }, { WLX_KEY_X, 0, "x" }, { WLX_KEY_Y, 0, "y" } },
          "hello worlxy" },
        { "Command+A, Command+X", KQ_FIELD,
          { { WLX_KEY_A, cmd, NULL }, { WLX_KEY_X, cmd, NULL } },
          "" },
        { "x, Backspace", KQ_FIELD,
          { { WLX_KEY_X, 0, "x" }, { WLX_KEY_BACKSPACE, 0, NULL } },
          "hello world" },
        { "a, Home, b", KQ_FIELD,
          { { WLX_KEY_A, 0, "a" }, { WLX_KEY_HOME, 0, NULL }, { WLX_KEY_B, 0, "b" } },
          "bhello worlda" },
        { "Backspace, comma", KQ_FIELD,
          { { WLX_KEY_BACKSPACE, 0, NULL }, { WLX_KEY_NONE, 0, "," } },
          "hello worl," },
        { "Left, period", KQ_FIELD,
          { { WLX_KEY_LEFT, 0, NULL }, { WLX_KEY_NONE, 0, "." } },
          "hello worl.d" },
        { "Backspace, comma, x", KQ_FIELD,
          { { WLX_KEY_BACKSPACE, 0, NULL }, { WLX_KEY_NONE, 0, "," }, { WLX_KEY_X, 0, "x" } },
          "hello worl,x" },
        { "Home, a keypad digit", KQ_FIELD,
          { { WLX_KEY_HOME, 0, NULL }, { WLX_KEY_NONE, 0, "1" } },
          "1hello world" },
        { "comma, Command+A, x", KQ_FIELD,
          { { WLX_KEY_NONE, 0, "," }, { WLX_KEY_A, cmd, NULL }, { WLX_KEY_X, 0, "x" } },
          "x" },
        { "editor: a, Home, b", KQ_EDITOR,
          { { WLX_KEY_A, 0, "a" }, { WLX_KEY_HOME, 0, NULL }, { WLX_KEY_B, 0, "b" } },
          "hello\nbworlda" },
        { "editor: a, Up, b", KQ_EDITOR,
          { { WLX_KEY_A, 0, "a" }, { WLX_KEY_UP, 0, NULL }, { WLX_KEY_B, 0, "b" } },
          "hellob\nworlda" },
        { "editor: Enter, hyphen", KQ_EDITOR,
          { { WLX_KEY_ENTER, 0, NULL }, { WLX_KEY_NONE, 0, "-" } },
          "hello\nworld\n-" },
        { "buttons: Space, Tab, Space", KQ_BUTTONS,
          { { WLX_KEY_SPACE, 0, NULL }, { WLX_KEY_TAB, 0, NULL }, { WLX_KEY_SPACE, 0, NULL } },
          "1,1" },
        { "buttons: Tab, Enter", KQ_BUTTONS,
          { { WLX_KEY_TAB, 0, NULL }, { WLX_KEY_ENTER, 0, NULL } },
          "0,1" },
    };
    for (size_t i = 0; i < KQ_N(rows); i++) {
        char each[64], one[64], got[200], want[200];
        kq_run(rows[i].mode, rows[i].ev, true, each, sizeof each);
        kq_run(rows[i].mode, rows[i].ev, false, one, sizeof one);
        snprintf(got, sizeof got, "%s: %s | %s", rows[i].name, each, one);
        snprintf(want, sizeof want, "%s: %s | %s", rows[i].name, rows[i].want, rows[i].want);
        ASSERT_EQ_STR(got, want);
    }
}

SUITE(key_queue) {
    RUN_TEST(key_queue_batches_keep_presses_and_text_in_order);
    RUN_TEST(key_queue_types_text_is_a_letter_digit_or_space_without_ctrl_or_super);
    RUN_TEST(key_queue_full_reports_overflow_and_an_edge_stands_for_the_first_press);
    RUN_TEST(key_queue_text_past_the_cap_drops_until_it_drains);
    RUN_TEST(key_queue_waits_while_a_press_or_text_waits);
    RUN_TEST(key_queue_edits_read_the_same_a_press_per_frame_and_inside_one_frame);
}
