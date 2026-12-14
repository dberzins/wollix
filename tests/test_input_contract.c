// test_input_contract.c - unit tests for the core keyboard/pointer/clipboard
// input contract: modifier bits, key auto-repeat actuation, command-modifier
// resolution, right/middle mouse buttons, the float wheel axes, whole-struct
// input staging, and the clipboard get/set wrappers (including UTF-8-safe
// copy-out).

// ============================================================================
// Key auto-repeat actuation
// ============================================================================

TEST(actuated_on_pressed_only) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 100, 100);
    ctx.input.keys_pressed[WLX_KEY_BACKSPACE] = true;
    ASSERT_TRUE(wlx_is_key_actuated(&ctx, WLX_KEY_BACKSPACE));
    ASSERT_FALSE(wlx_is_key_actuated(&ctx, WLX_KEY_DELETE));
    wlx_context_destroy(&ctx);
}

TEST(actuated_on_repeat_only) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 100, 100);
    ctx.input.keys_repeated[WLX_KEY_DELETE] = true;
    ASSERT_TRUE(wlx_is_key_actuated(&ctx, WLX_KEY_DELETE));
    ASSERT_FALSE(wlx_is_key_pressed(&ctx, WLX_KEY_DELETE));
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Modifier bitfield
// ============================================================================

TEST(mod_down_single_and_combo) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 100, 100);
    ctx.input.modifiers = WLX_MOD_SHIFT | WLX_MOD_CTRL;
    ASSERT_TRUE(wlx_mod_down(&ctx, WLX_MOD_SHIFT));
    ASSERT_TRUE(wlx_mod_down(&ctx, WLX_MOD_CTRL));
    ASSERT_TRUE(wlx_mod_down(&ctx, WLX_MOD_SHIFT | WLX_MOD_CTRL));
    ASSERT_FALSE(wlx_mod_down(&ctx, WLX_MOD_ALT));
    ASSERT_FALSE(wlx_mod_down(&ctx, WLX_MOD_SHIFT | WLX_MOD_ALT));
    wlx_context_destroy(&ctx);
}

TEST(mod_command_resolves_per_platform) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 100, 100);
#if defined(__APPLE__)
    ctx.input.modifiers = WLX_MOD_SUPER;
    ASSERT_TRUE(wlx_mod_command_down(&ctx));
    ctx.input.modifiers = WLX_MOD_CTRL;
    ASSERT_FALSE(wlx_mod_command_down(&ctx));
#else
    ctx.input.modifiers = WLX_MOD_CTRL;
    ASSERT_TRUE(wlx_mod_command_down(&ctx));
    ctx.input.modifiers = WLX_MOD_SUPER;
    ASSERT_FALSE(wlx_mod_command_down(&ctx));
#endif
    wlx_context_destroy(&ctx);
}

// A backend that learns the platform only at run time says that Cmd is the
// command key. An Apple build needs no word from the backend and takes none.
TEST(mod_command_follows_the_backend_at_run_time) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 100, 100);
    for (int super = 0; super <= 1; super++) {
        ctx.input.command_is_super = super != 0;
        bool cmd = super != 0;
#if defined(__APPLE__)
        cmd = true;
#endif
        ASSERT_TRUE(wlx_command_is_super(&ctx) == cmd);
        for (uint32_t mods = 0; mods < 16; mods++) {
            ctx.input.modifiers = mods;
            // Ctrl with Alt is AltGr, which types; Cmd with any other is Cmd.
            bool down = cmd ? (mods & WLX_MOD_SUPER) != 0
                            : (mods & WLX_MOD_CTRL) != 0 && (mods & WLX_MOD_ALT) == 0;
            ASSERT_TRUE(wlx_mod_command_down(&ctx) == down);
        }
    }
    wlx_context_destroy(&ctx);
}

#if !defined(__APPLE__)
// A frame with one text field, from one call site: the same widget every time.
static void mc_frame(WLX_Context *ctx, const WLX_Input_State *in, char *text, size_t size) {
    test_frame_begin_input(ctx, in);
    wlx_layout_begin(ctx, 1, WLX_VERT);
        wlx_inputbox(ctx, NULL, text, size, .take_focus = true);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
}

// The whole way through a text field: select all and cut with the platform's
// key empties it, and with the other platform's key nothing happens.
TEST(mod_command_at_run_time_reaches_a_text_field) {
    for (int super = 0; super <= 1; super++) {
        WLX_Context ctx;
        test_ctx_init(&ctx, 200, 40);
        char text[16] = "abc";
        uint32_t chords[2] = { super ? WLX_MOD_CTRL : WLX_MOD_SUPER,
                               super ? WLX_MOD_SUPER : WLX_MOD_CTRL };
        const char *after[2] = { "abc", "" };
        for (int i = 0; i < 3; i++) {       // settle the focus
            WLX_Input_State in = { .command_is_super = super != 0 };
            mc_frame(&ctx, &in, text, sizeof text);
        }
        for (int c = 0; c < 2; c++) {
            WLX_Key_Code keys[2] = { WLX_KEY_A, WLX_KEY_X };
            for (int k = 0; k < 2; k++) {
                WLX_Input_State in = { .command_is_super = super != 0, .modifiers = chords[c] };
                in.keys_pressed[keys[k]] = in.keys_down[keys[k]] = true;
                mc_frame(&ctx, &in, text, sizeof text);
            }
            ASSERT_EQ_STR(after[c], text);
        }
        wlx_context_destroy(&ctx);
    }
}
#endif

// ============================================================================
// Key enum growth (F-keys, Insert)
// ============================================================================

TEST(key_enum_growth_appended) {
    // Appended codes and the grown count are part of the WASM input ABI;
    // pin the numeric values so a reorder cannot land silently.
    ASSERT_EQ_INT(51, WLX_KEY_F1);
    ASSERT_EQ_INT(62, WLX_KEY_F12);
    ASSERT_EQ_INT(63, WLX_KEY_INSERT);
    ASSERT_EQ_INT(64, WLX_KEY_COUNT);
}

TEST(fkeys_and_insert_roundtrip) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 100, 100);
    ctx.input.keys_pressed[WLX_KEY_F5] = true;
    ASSERT_TRUE(wlx_is_key_pressed(&ctx, WLX_KEY_F5));
    ASSERT_FALSE(wlx_is_key_pressed(&ctx, WLX_KEY_F6));
    ctx.input.keys_repeated[WLX_KEY_INSERT] = true;
    ASSERT_TRUE(wlx_is_key_actuated(&ctx, WLX_KEY_INSERT));
    ASSERT_FALSE(wlx_is_key_pressed(&ctx, WLX_KEY_INSERT));
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Mouse buttons
// ============================================================================

TEST(mouse_button_helpers_read_contract_fields) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 100, 100);
    ASSERT_FALSE(wlx_is_mouse_down(&ctx, WLX_MOUSE_RIGHT));
    ASSERT_FALSE(wlx_is_mouse_pressed(&ctx, WLX_MOUSE_RIGHT));
    ASSERT_FALSE(wlx_is_mouse_down(&ctx, WLX_MOUSE_MIDDLE));
    ASSERT_FALSE(wlx_is_mouse_pressed(&ctx, WLX_MOUSE_MIDDLE));

    ctx.input.mouse_right_down = true;
    ctx.input.mouse_right_clicked = true;
    ASSERT_TRUE(wlx_is_mouse_down(&ctx, WLX_MOUSE_RIGHT));
    ASSERT_TRUE(wlx_is_mouse_pressed(&ctx, WLX_MOUSE_RIGHT));
    ASSERT_FALSE(wlx_is_mouse_down(&ctx, WLX_MOUSE_MIDDLE));

    ctx.input.mouse_right_clicked = false;   // held past the press edge
    ctx.input.mouse_middle_down = true;
    ctx.input.mouse_middle_clicked = true;
    ASSERT_TRUE(wlx_is_mouse_down(&ctx, WLX_MOUSE_RIGHT));
    ASSERT_FALSE(wlx_is_mouse_pressed(&ctx, WLX_MOUSE_RIGHT));
    ASSERT_TRUE(wlx_is_mouse_down(&ctx, WLX_MOUSE_MIDDLE));
    ASSERT_TRUE(wlx_is_mouse_pressed(&ctx, WLX_MOUSE_MIDDLE));
    wlx_context_destroy(&ctx);
}

// The left button reads its own pair of fields (mouse_down, and the press
// edge mouse_clicked); a value outside WLX_Mouse_Button reads false.
TEST(mouse_left_button_and_unknown_button) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 100, 100);
    ctx.input.mouse_down = true;
    ASSERT_TRUE(wlx_is_mouse_down(&ctx, WLX_MOUSE_LEFT));
    ASSERT_FALSE(wlx_is_mouse_pressed(&ctx, WLX_MOUSE_LEFT));
    ctx.input.mouse_clicked = true;
    ASSERT_TRUE(wlx_is_mouse_pressed(&ctx, WLX_MOUSE_LEFT));
    ASSERT_FALSE(wlx_is_mouse_down(&ctx, WLX_MOUSE_RIGHT));
    ctx.input.mouse_right_down = ctx.input.mouse_middle_down = true;
    ASSERT_FALSE(wlx_is_mouse_down(&ctx, (WLX_Mouse_Button)7));
    ASSERT_FALSE(wlx_is_mouse_pressed(&ctx, (WLX_Mouse_Button)7));
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Context setup and the interaction query
// ============================================================================

static int ic_allocs, ic_reports;
static void *ic_alloc(size_t size, void *user) { (void)user; ic_allocs++; return malloc(size); }
static void *ic_realloc(void *p, size_t old_size, size_t new_size, void *user) {
    (void)old_size; (void)user; ic_allocs++; return realloc(p, new_size);
}
static void ic_free(void *p, size_t size, void *user) { (void)size; (void)user; free(p); }
static void ic_report(const WLX_Error *e, void *user) { (void)e; (void)user; ic_reports++; }

// wlx_context_set_allocators does not zero the context: set after a backend
// was installed, the backend stays and the frame runs on the allocator. Once
// the arenas hold memory, another call is reported and ignored.
TEST(context_set_allocators_keeps_the_context_and_refuses_late) {
    WLX_Allocator counting = { .alloc = ic_alloc, .realloc = ic_realloc, .free = ic_free };
    WLX_Arena_Pool_Config cfg = { .contiguous = &counting, .general = &counting };
    WLX_Context ctx;
    test_ctx_init(&ctx, 200, 100);                 // the backend first
    wlx_set_error_handler(&ctx, ic_report, NULL);
    ic_allocs = ic_reports = 0;
    wlx_context_set_allocators(&ctx, &cfg);
    ASSERT_TRUE(wlx_backend_is_ready(&ctx));
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_layout_begin(&ctx, 1, WLX_VERT);
    wlx_label(&ctx, "on the allocator");
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    ASSERT_TRUE(ic_allocs > 0);
    ASSERT_EQ_INT(0, ic_reports);

    WLX_Arena_Pool_Config none = { NULL, NULL };
    wlx_context_set_allocators(&ctx, &none);       // after the first frame
    ASSERT_EQ_INT(1, ic_reports);
    ASSERT_TRUE(ctx.arena.layouts.allocator == &counting);
    wlx_context_destroy(&ctx);
}

// The macro supplies the call site: two calls on different lines are two
// widgets, and each equals the _impl form given that line.
TEST(get_interaction_macro_takes_the_call_site) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 200, 100);
    test_frame_begin(&ctx, 0, 0, false, false);
    WLX_Rect r = wlx_rect(0, 0, 50, 20);
    int l1 = __LINE__ + 1;
    WLX_Interaction a = wlx_get_interaction(&ctx, r, WLX_INTERACT_HOVER);
    int l2 = __LINE__ + 1;
    WLX_Interaction b = wlx_get_interaction(&ctx, r, WLX_INTERACT_HOVER);
    test_frame_end(&ctx);
    test_frame_begin(&ctx, 0, 0, false, false);       // the _impl forms, a frame later
    WLX_Interaction a2 = wlx_get_interaction_impl(&ctx, r, WLX_INTERACT_HOVER, __FILE__, l1);
    WLX_Interaction b2 = wlx_get_interaction_impl(&ctx, r, WLX_INTERACT_HOVER, __FILE__, l2);
    test_frame_end(&ctx);
    ASSERT_TRUE(a.id != b.id);
    ASSERT_EQ_ID(a.id, a2.id);
    ASSERT_EQ_ID(b.id, b2.id);
    wlx_context_destroy(&ctx);
}

TEST(whole_struct_staging_reaches_every_field) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 100, 100);

    WLX_Input_State in = {0};
    in.mouse_x = 42;
    in.mouse_y = 24;
    in.wheel_delta = 0.25f;
    in.wheel_delta_x = -1.5f;
    in.mouse_right_down = true;
    in.mouse_right_clicked = true;
    in.mouse_middle_down = true;
    in.keys_pressed[WLX_KEY_F12] = true;
    in.modifiers = WLX_MOD_ALT;
    memcpy(in.text_input, "typed", 5);
    memcpy(in.preedit, "composing", 9);
    in.preedit_cursor = 3;
    in.preedit_sel_len = 2;
    test_frame_begin_input(&ctx, &in);

    ASSERT_EQ_INT(42, ctx.input.mouse_x);
    ASSERT_EQ_INT(24, ctx.input.mouse_y);
    ASSERT_EQ_F(ctx.input.wheel_delta, 0.25f, 0.0001f);
    ASSERT_EQ_F(ctx.input.wheel_delta_x, -1.5f, 0.0001f);
    ASSERT_TRUE(wlx_is_mouse_down(&ctx, WLX_MOUSE_RIGHT));
    ASSERT_TRUE(wlx_is_mouse_pressed(&ctx, WLX_MOUSE_RIGHT));
    ASSERT_TRUE(wlx_is_mouse_down(&ctx, WLX_MOUSE_MIDDLE));
    ASSERT_FALSE(wlx_is_mouse_pressed(&ctx, WLX_MOUSE_MIDDLE));
    ASSERT_TRUE(wlx_is_key_pressed(&ctx, WLX_KEY_F12));
    ASSERT_TRUE(wlx_mod_down(&ctx, WLX_MOD_ALT));
    ASSERT_EQ_STR(ctx.input.text_input, "typed");
    ASSERT_EQ_STR(ctx.input.preedit, "composing");
    ASSERT_EQ_INT(3, ctx.input.preedit_cursor);
    ASSERT_EQ_INT(2, ctx.input.preedit_sel_len);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// The two text channels are sized by the public constants, a 127-byte
// commit stages whole, and the composition helper reaches every field.
TEST(input_text_and_preedit_caps_are_the_constants) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 100, 100);
    WLX_Input_State probe;
    ASSERT_EQ_INT(WLX_INPUT_TEXT_BYTES, (int)sizeof(probe.text_input));
    ASSERT_EQ_INT(WLX_INPUT_PREEDIT_BYTES, (int)sizeof(probe.preedit));
    ASSERT_EQ_INT(128, WLX_INPUT_TEXT_BYTES);
    ASSERT_EQ_INT(128, WLX_INPUT_PREEDIT_BYTES);

    char commit[WLX_INPUT_TEXT_BYTES];
    memset(commit, 'k', sizeof(commit) - 1);
    commit[sizeof(commit) - 1] = '\0';
    test_frame_begin_ime(&ctx, commit, "ab", 1, -1);
    ASSERT_EQ_INT(WLX_INPUT_TEXT_BYTES - 1, (int)strlen(ctx.input.text_input));
    ASSERT_EQ_STR(ctx.input.preedit, "ab");
    ASSERT_EQ_INT(1, ctx.input.preedit_cursor);
    ASSERT_EQ_INT(-1, ctx.input.preedit_sel_len);
    test_frame_end(&ctx);

    // An empty channel stages as NUL at offset 0 with the rest zeroed.
    test_frame_begin_ime(&ctx, NULL, NULL, -1, -1);
    ASSERT_EQ_INT(0, (int)ctx.input.text_input[0]);
    ASSERT_EQ_INT(0, (int)ctx.input.preedit[0]);
    ASSERT_EQ_INT(-1, ctx.input.preedit_cursor);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Right-press interaction (topmost-wins press-frame edge)
// ============================================================================

TEST(right_click_bootstrap_uses_containment) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    // First frame of a context: no candidate list yet, containment decides.
    WLX_Input_State in = {0};
    in.mouse_x = 50;
    in.mouse_y = 20;
    in.mouse_right_down = true;
    in.mouse_right_clicked = true;
    test_frame_begin_input(&ctx, &in);
    WLX_Interaction hit = wlx_get_interaction_impl(&ctx, ((WLX_Rect){0, 0, 100, 40}),
        WLX_INTERACT_HOVER | WLX_INTERACT_CLICK, "rc_hit", 1);
    WLX_Interaction miss = wlx_get_interaction_impl(&ctx, ((WLX_Rect){0, 60, 100, 40}),
        WLX_INTERACT_HOVER | WLX_INTERACT_CLICK, "rc_miss", 1);
    test_frame_end(&ctx);

    ASSERT_TRUE(hit.right_clicked);
    ASSERT_FALSE(miss.right_clicked);
    ASSERT_FALSE(hit.clicked);   // right press is not a left click
    wlx_context_destroy(&ctx);
}

TEST(right_click_topmost_wins_under_overlap) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    bool base_rc = false, over_rc = false, base_left = false;
    for (int frame = 0; frame < 2; frame++) {
        WLX_Input_State in = {0};
        in.mouse_x = 60;
        in.mouse_y = 20;
        if (frame == 1) {
            in.mouse_right_down = true;
            in.mouse_right_clicked = true;
        }
        test_frame_begin_input(&ctx, &in);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        WLX_Interaction base = wlx_get_interaction_impl(&ctx, ((WLX_Rect){0, 0, 200, 100}),
            WLX_INTERACT_HOVER | WLX_INTERACT_CLICK, "rc_base", 1);
        wlx_overlay_begin(&ctx, 1, ((WLX_Rect){20, 0, 100, 40}));
        WLX_Interaction over = wlx_get_interaction_impl(&ctx, ((WLX_Rect){20, 0, 100, 40}),
            WLX_INTERACT_HOVER | WLX_INTERACT_CLICK, "rc_over", 1);
        wlx_overlay_end(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        base_rc |= base.right_clicked;
        over_rc |= over.right_clicked;
        base_left |= base.clicked;
    }

    ASSERT_TRUE(over_rc);     // popup content wins the right press
    ASSERT_FALSE(base_rc);    // covered base widget never sees it
    ASSERT_FALSE(base_left);
    wlx_context_destroy(&ctx);
}

TEST(right_press_does_not_blur_focus) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    WLX_Rect field_rect = {0, 0, 100, 40};
    WLX_Rect below_rect = {0, 60, 100, 40};

    WLX_Interaction field = {0}, below = {0};
    for (int frame = 0; frame < 4; frame++) {
        WLX_Input_State in = {0};
        if (frame == 1) {
            // Left click inside the field: acquires focus.
            in.mouse_x = 50; in.mouse_y = 20;
            in.mouse_down = true; in.mouse_clicked = true;
        } else if (frame == 3) {
            // Right press over the other widget: must not release focus.
            in.mouse_x = 50; in.mouse_y = 80;
            in.mouse_right_down = true; in.mouse_right_clicked = true;
        } else {
            in.mouse_x = 50; in.mouse_y = (frame < 2) ? 20 : 80;
        }
        test_frame_begin_input(&ctx, &in);
        field = wlx_get_interaction_impl(&ctx, field_rect,
            WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS, "rc_field", 1);
        below = wlx_get_interaction_impl(&ctx, below_rect,
            WLX_INTERACT_HOVER | WLX_INTERACT_CLICK, "rc_below", 1);
        test_frame_end(&ctx);
    }

    ASSERT_TRUE(field.focused);        // unlike a left press, no frame-begin release
    ASSERT_FALSE(field.just_unfocused);
    ASSERT_TRUE(below.right_clicked);  // the widget under the pointer got the edge
    wlx_context_destroy(&ctx);
}

TEST(disabled_widget_never_right_clicks) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    WLX_Interaction d = {0};
    for (int frame = 0; frame < 2; frame++) {
        WLX_Input_State in = {0};
        in.mouse_x = 50;
        in.mouse_y = 20;
        if (frame == 1) {
            in.mouse_right_down = true;
            in.mouse_right_clicked = true;
        }
        test_frame_begin_input(&ctx, &in);
        d = wlx_get_interaction_for(&ctx, ((WLX_Rect){0, 0, 100, 40}),
            WLX_INTERACT_HOVER | WLX_INTERACT_CLICK, true, "rc_disabled", 1);
        test_frame_end(&ctx);
    }

    ASSERT_TRUE(d.disabled);
    ASSERT_FALSE(d.right_clicked);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Float wheel detents
// ============================================================================

// Single scroll panel state in the context (fixture mirrors ev_state).
static WLX_Scroll_Panel_State *ic_panel_state(WLX_Context *ctx) {
    for (size_t i = 0; i < ctx->states.capacity; i++) {
        WLX_State_Map_Slot *slot = &ctx->states.slots[i];
        if (slot->id != 0 && slot->data_size == sizeof(WLX_Scroll_Panel_State))
            return (WLX_Scroll_Panel_State *)slot->data;
    }
    return NULL;
}

TEST(fractional_wheel_reaches_scroll_panel) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    for (int f = 0; f < 2; f++) {
        float wheel = (f == 1) ? -0.4f : 0.0f;   // fractional trackpad detent
        test_frame_begin_ex(&ctx, 200, 150, false, false, wheel,
                            NULL, NULL, NULL);
        wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
        wlx_scroll_panel_begin_impl(&ctx, 600.0f,
            wlx_default_scroll_panel_opt(), "ic_panel", 1);
        wlx_scroll_panel_end(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
    }

    WLX_Scroll_Panel_State *panel = ic_panel_state(&ctx);
    ASSERT_TRUE(panel != NULL);
    // 0.4 detents at the default speed 20 px/detent: no quantization loss.
    ASSERT_EQ_F(panel->scroll_offset, 8.0f, 0.001f);
    ASSERT_EQ_F(ctx.input.wheel_delta, 0.0f, 0.001f);
    wlx_context_destroy(&ctx);
}

TEST(wheel_x_left_alone_by_scroll_panel) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);

    for (int f = 0; f < 2; f++) {
        WLX_Input_State in = {0};
        in.mouse_x = 200;
        in.mouse_y = 150;
        in.wheel_delta_x = (f == 1) ? -2.0f : 0.0f;
        test_frame_begin_input(&ctx, &in);
        wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0, .gap = 0);
        wlx_scroll_panel_begin_impl(&ctx, 600.0f,
            wlx_default_scroll_panel_opt(), "ic_panel_x", 1);
        wlx_scroll_panel_end(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
    }

    // Scroll panels are vertical-only: the horizontal delta stays for a
    // horizontal-capable consumer and the panel does not move.
    WLX_Scroll_Panel_State *panel = ic_panel_state(&ctx);
    ASSERT_TRUE(panel != NULL);
    ASSERT_EQ_F(panel->scroll_offset, 0.0f, 0.001f);
    ASSERT_EQ_F(ctx.input.wheel_delta_x, -2.0f, 0.001f);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Clipboard transport wrappers (backed by the mock stub)
// ============================================================================

TEST(clipboard_set_get_roundtrip) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 100, 100);
    const char *msg = "hello wollix";
    wlx_clipboard_set_text(&ctx, msg, strlen(msg));
    ASSERT_EQ_STR(msg, test_get_clipboard());

    char out[64];
    size_t n = wlx_clipboard_get_copy(&ctx, out, sizeof(out));
    ASSERT_EQ_INT((int)strlen(msg), (int)n);
    ASSERT_EQ_STR(msg, out);
    wlx_context_destroy(&ctx);
}

TEST(clipboard_get_truncates_on_utf8_boundary) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 100, 100);
    // Three 2-byte codepoints (U+00E9 'e-acute' = 0xC3 0xA9), 6 bytes total.
    test_set_clipboard("\xC3\xA9\xC3\xA9\xC3\xA9");

    // out_size 5 -> max 4 payload bytes; must back off to 2 whole codepoints.
    char out[5];
    size_t n = wlx_clipboard_get_copy(&ctx, out, sizeof(out));
    ASSERT_EQ_INT(4, (int)n);
    ASSERT_EQ_INT('\0', out[4]);

    // out_size 4 -> max 3 payload bytes; must back off to 1 whole codepoint (2 bytes).
    char out2[4];
    size_t n2 = wlx_clipboard_get_copy(&ctx, out2, sizeof(out2));
    ASSERT_EQ_INT(2, (int)n2);
    ASSERT_EQ_INT('\0', out2[2]);
    wlx_context_destroy(&ctx);
}

TEST(clipboard_noop_without_hooks) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 100, 100);
    ctx.backend.clipboard_get = NULL;
    ctx.backend.clipboard_set = NULL;
    // Must be safe no-ops, not crash.
    wlx_clipboard_set_text(&ctx, "x", 1);
    char out[8];
    size_t n = wlx_clipboard_get_copy(&ctx, out, sizeof(out));
    ASSERT_EQ_INT(0, (int)n);
    ASSERT_EQ_INT('\0', out[0]);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Suite
// ============================================================================

SUITE(input_contract) {
    RUN_TEST(actuated_on_pressed_only);
    RUN_TEST(actuated_on_repeat_only);
    RUN_TEST(mod_down_single_and_combo);
    RUN_TEST(mod_command_resolves_per_platform);
    RUN_TEST(mod_command_follows_the_backend_at_run_time);
#if !defined(__APPLE__)
    RUN_TEST(mod_command_at_run_time_reaches_a_text_field);
#endif
    RUN_TEST(key_enum_growth_appended);
    RUN_TEST(fkeys_and_insert_roundtrip);
    RUN_TEST(mouse_button_helpers_read_contract_fields);
    RUN_TEST(mouse_left_button_and_unknown_button);
    RUN_TEST(context_set_allocators_keeps_the_context_and_refuses_late);
    RUN_TEST(get_interaction_macro_takes_the_call_site);
    RUN_TEST(whole_struct_staging_reaches_every_field);
    RUN_TEST(input_text_and_preedit_caps_are_the_constants);
    RUN_TEST(right_click_bootstrap_uses_containment);
    RUN_TEST(right_click_topmost_wins_under_overlap);
    RUN_TEST(right_press_does_not_blur_focus);
    RUN_TEST(disabled_widget_never_right_clicks);
    RUN_TEST(fractional_wheel_reaches_scroll_panel);
    RUN_TEST(wheel_x_left_alone_by_scroll_panel);
    RUN_TEST(clipboard_set_get_roundtrip);
    RUN_TEST(clipboard_get_truncates_on_utf8_boundary);
    RUN_TEST(clipboard_noop_without_hooks);
}
