// test_interaction.c - interaction system tests (hover, click, focus, drag, keyboard, ID stack)

// Helper: call wlx_get_interaction inside a frame. Because IDs are derived from
// hash(file, line) ^ id_stack_hash, we use wrapper functions so that
// each "widget" has its own stable source location.

static WLX_Interaction interact_widget_A(WLX_Context *ctx, WLX_Rect r, uint32_t flags) {
    return wlx_get_interaction(ctx, r, flags);
}

static WLX_Interaction interact_widget_B(WLX_Context *ctx, WLX_Rect r, uint32_t flags) {
    return wlx_get_interaction(ctx, r, flags);
}

static WLX_Interaction interact_widget_C(WLX_Context *ctx, WLX_Rect r, uint32_t flags) {
    return wlx_get_interaction(ctx, r, flags);
}

// ============================================================================
// HOVER tests
// ============================================================================

TEST(hover_sets_hot) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Mouse inside the widget rect
    test_frame_begin(&ctx, 150, 120, false, false);
    WLX_Interaction s = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    ASSERT_TRUE(s.hover);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(hover_clears_on_leave) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Frame 1: mouse inside -> hover true
    test_frame_begin(&ctx, 150, 120, false, false);
    WLX_Interaction s1 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    ASSERT_TRUE(s1.hover);
    test_frame_end(&ctx);

    // Frame 2: mouse outside -> hover false
    test_frame_begin(&ctx, 0, 0, false, false);
    WLX_Interaction s2 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    ASSERT_FALSE(s2.hover);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(hover_edge_cases) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Exactly on top-left corner -> inside (>=)
    test_frame_begin(&ctx, 100, 100, false, false);
    WLX_Interaction s1 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    ASSERT_TRUE(s1.hover);
    test_frame_end(&ctx);

    // Exactly on bottom-right edge (x+w, y+h) -> outside (<)
    test_frame_begin(&ctx, 300, 150, false, false);
    WLX_Interaction s2 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    ASSERT_FALSE(s2.hover);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// CLICK tests
// ============================================================================

TEST(click_basic) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Frame 1: mouse click (press) inside widget
    test_frame_begin(&ctx, 150, 120, true, true);
    WLX_Interaction s1 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_CLICK);
    ASSERT_TRUE(s1.hover);
    ASSERT_TRUE(s1.pressed);
    ASSERT_TRUE(s1.active);
    ASSERT_FALSE(s1.clicked);  // clicked fires on release
    test_frame_end(&ctx);

    // Frame 2: release while still hovering -> clicked
    test_frame_begin(&ctx, 150, 120, false, false);
    WLX_Interaction s2 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_CLICK);
    ASSERT_TRUE(s2.clicked);
    ASSERT_FALSE(s2.pressed);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(click_release_outside) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Frame 1: press inside
    test_frame_begin(&ctx, 150, 120, true, true);
    WLX_Interaction s1 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_CLICK);
    ASSERT_TRUE(s1.active);
    test_frame_end(&ctx);

    // Frame 2: release outside -> no clicked
    test_frame_begin(&ctx, 0, 0, false, false);
    WLX_Interaction s2 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_CLICK);
    ASSERT_FALSE(s2.clicked);
    ASSERT_FALSE(s2.active);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(click_pressed_state) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Frame 1: click
    test_frame_begin(&ctx, 150, 120, true, true);
    WLX_Interaction s1 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_CLICK);
    ASSERT_TRUE(s1.pressed);
    ASSERT_FALSE(s1.clicked);
    test_frame_end(&ctx);

    // Frame 2: still held (mouse_down, no new click)
    test_frame_begin(&ctx, 150, 120, true, false);
    WLX_Interaction s2 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_CLICK);
    ASSERT_TRUE(s2.pressed);
    ASSERT_TRUE(s2.active);
    ASSERT_FALSE(s2.clicked);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(click_no_double_active) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect rA = wlx_rect(100, 100, 100, 50);
    WLX_Rect rB = wlx_rect(300, 100, 100, 50);

    // Frame 1: click on widget A -> A becomes active
    test_frame_begin(&ctx, 150, 120, true, true);
    WLX_Interaction sA1 = interact_widget_A(&ctx, rA, WLX_INTERACT_HOVER | WLX_INTERACT_CLICK);
    WLX_Interaction sB1 = interact_widget_B(&ctx, rB, WLX_INTERACT_HOVER | WLX_INTERACT_CLICK);
    ASSERT_TRUE(sA1.active);
    ASSERT_FALSE(sB1.active);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(click_outside_no_activate) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Click outside the widget rect
    test_frame_begin(&ctx, 0, 0, true, true);
    WLX_Interaction s = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_CLICK);
    ASSERT_FALSE(s.active);
    ASSERT_FALSE(s.hover);
    ASSERT_FALSE(s.pressed);
    ASSERT_FALSE(s.clicked);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// FOCUS tests
// ============================================================================

TEST(focus_click_to_focus) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Click on widget -> focused + just_focused
    test_frame_begin(&ctx, 150, 120, true, true);
    WLX_Interaction s = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    ASSERT_TRUE(s.focused);
    ASSERT_TRUE(s.just_focused);
    ASSERT_TRUE(s.active);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(focus_persists) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Frame 1: click to focus
    test_frame_begin(&ctx, 150, 120, true, true);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    test_frame_end(&ctx);

    // Frame 2: no input -> focus persists, just_focused is false
    test_frame_begin(&ctx, 150, 120, false, false);
    WLX_Interaction s = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    ASSERT_TRUE(s.focused);
    ASSERT_FALSE(s.just_focused);
    ASSERT_TRUE(s.active);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(focus_click_away) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Frame 1: click to focus
    test_frame_begin(&ctx, 150, 120, true, true);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    test_frame_end(&ctx);

    // Frame 2: click outside -> unfocused
    test_frame_begin(&ctx, 0, 0, true, true);
    WLX_Interaction s = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    ASSERT_FALSE(s.focused);
    ASSERT_TRUE(s.just_unfocused);
    ASSERT_FALSE(s.active);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(focus_enter_unfocus) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Frame 1: click to focus
    test_frame_begin(&ctx, 150, 120, true, true);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    test_frame_end(&ctx);

    // Frame 2: press Enter -> unfocused
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[WLX_KEY_ENTER] = true;
    test_frame_begin_ex(&ctx, 150, 120, false, false, 0.0f,
                         NULL, keys_pressed, NULL);
    WLX_Interaction s = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    ASSERT_FALSE(s.focused);
    ASSERT_TRUE(s.just_unfocused);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(focus_transfer) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect rA = wlx_rect(100, 100, 100, 50);
    WLX_Rect rB = wlx_rect(300, 100, 100, 50);

    // Frame 1: click on A -> A focused
    test_frame_begin(&ctx, 150, 120, true, true);
    WLX_Interaction sA1 = interact_widget_A(&ctx, rA, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    interact_widget_B(&ctx, rB, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    ASSERT_TRUE(sA1.focused);
    test_frame_end(&ctx);

    // Frame 2: click on B -> A loses focus, B gains focus
    test_frame_begin(&ctx, 350, 120, true, true);
    WLX_Interaction sA2 = interact_widget_A(&ctx, rA, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    WLX_Interaction sB2 = interact_widget_B(&ctx, rB, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    ASSERT_FALSE(sA2.focused);
    ASSERT_TRUE(sA2.just_unfocused);
    ASSERT_TRUE(sB2.focused);
    ASSERT_TRUE(sB2.just_focused);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// FOCUS contract extensions: Escape-blur, FOCUS_HOLD_ENTER,
// same-frame Enter consumption, hover gate while focused
// ============================================================================

TEST(focus_escape_unfocus) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Frame 1: click to focus
    test_frame_begin(&ctx, 150, 120, true, true);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    test_frame_end(&ctx);

    // Frame 2: press Escape -> unfocused
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[WLX_KEY_ESCAPE] = true;
    test_frame_begin_ex(&ctx, 150, 120, false, false, 0.0f,
                         NULL, keys_pressed, NULL);
    WLX_Interaction s = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    ASSERT_FALSE(s.focused);
    ASSERT_TRUE(s.just_unfocused);
    ASSERT_FALSE(s.active);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(focus_hold_enter_keeps_focus) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);
    uint32_t flags = WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS | WLX_INTERACT_FOCUS_HOLD_ENTER;

    // Frame 1: click to focus
    test_frame_begin(&ctx, 150, 120, true, true);
    interact_widget_A(&ctx, r, flags);
    test_frame_end(&ctx);

    // Frame 2: press Enter -> stays focused
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[WLX_KEY_ENTER] = true;
    test_frame_begin_ex(&ctx, 150, 120, false, false, 0.0f,
                         NULL, keys_pressed, NULL);
    WLX_Interaction s = interact_widget_A(&ctx, r, flags);
    ASSERT_TRUE(s.focused);
    ASSERT_FALSE(s.just_unfocused);
    ASSERT_TRUE(s.active);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(focus_hold_enter_escape_blurs) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);
    uint32_t flags = WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS | WLX_INTERACT_FOCUS_HOLD_ENTER;

    // Frame 1: click to focus
    test_frame_begin(&ctx, 150, 120, true, true);
    interact_widget_A(&ctx, r, flags);
    test_frame_end(&ctx);

    // Frame 2: Escape blurs even with HOLD_ENTER
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[WLX_KEY_ESCAPE] = true;
    test_frame_begin_ex(&ctx, 150, 120, false, false, 0.0f,
                         NULL, keys_pressed, NULL);
    WLX_Interaction s = interact_widget_A(&ctx, r, flags);
    ASSERT_FALSE(s.focused);
    ASSERT_TRUE(s.just_unfocused);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(focus_hold_enter_click_away_blurs) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);
    uint32_t flags = WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS | WLX_INTERACT_FOCUS_HOLD_ENTER;

    // Frame 1: click to focus
    test_frame_begin(&ctx, 150, 120, true, true);
    interact_widget_A(&ctx, r, flags);
    test_frame_end(&ctx);

    // Frame 2: click outside -> unfocused (HOLD_ENTER only affects Enter)
    test_frame_begin(&ctx, 0, 0, true, true);
    WLX_Interaction s = interact_widget_A(&ctx, r, flags);
    ASSERT_FALSE(s.focused);
    ASSERT_TRUE(s.just_unfocused);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(enter_blur_no_same_frame_activation) {
    // The Enter press that blurs a focused field must not
    // keyboard-activate another hot widget in the same frame, regardless of
    // declaration order. B is processed before the field, C after; B and C
    // overlap under the mouse so either could become hot.
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r_field = wlx_rect(100, 100, 200, 50);
    WLX_Rect r_btn   = wlx_rect(400, 100, 200, 50);

    // Frame 1: click the field to focus it
    test_frame_begin(&ctx, 150, 120, true, true);
    interact_widget_A(&ctx, r_field, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    test_frame_end(&ctx);

    // Frame 2: mouse hovers the buttons, Enter pressed.
    // B (before the field): hover gate blocks hot while the field holds active_id.
    // C (after the field): becomes hot once the blur clears active_id, but the
    // consumed Enter must not click it.
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[WLX_KEY_ENTER] = true;
    test_frame_begin_ex(&ctx, 450, 120, false, false, 0.0f,
                         NULL, keys_pressed, NULL);
    WLX_Interaction sB = interact_widget_B(&ctx, r_btn, WLX_INTERACT_HOVER | WLX_INTERACT_KEYBOARD);
    WLX_Interaction sA = interact_widget_A(&ctx, r_field, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    WLX_Interaction sC = interact_widget_C(&ctx, r_btn, WLX_INTERACT_HOVER | WLX_INTERACT_KEYBOARD);
    ASSERT_FALSE(sB.hover);    // hover gate: field still held active_id
    ASSERT_FALSE(sB.clicked);
    ASSERT_TRUE(sA.just_unfocused);
    // Hover ownership is resolved once at frame begin, while the field
    // still held active_id - the mid-frame blur re-enables hover on the
    // NEXT frame (frame 3 below proves activation resumes).
    ASSERT_FALSE(sC.hover);
    ASSERT_FALSE(sC.clicked);  // Enter was consumed by the blur
    test_frame_end(&ctx);

    // Frame 3: fresh Enter press with nothing focused -> C activates normally
    test_frame_begin_ex(&ctx, 450, 120, false, false, 0.0f,
                         NULL, keys_pressed, NULL);
    interact_widget_B(&ctx, r_btn, WLX_INTERACT_HOVER | WLX_INTERACT_KEYBOARD);
    interact_widget_A(&ctx, r_field, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    WLX_Interaction sC3 = interact_widget_C(&ctx, r_btn, WLX_INTERACT_HOVER | WLX_INTERACT_KEYBOARD);
    ASSERT_TRUE(sC3.clicked);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(hover_gate_unchanged_while_focused) {
    // While a field holds focus (active_id), a hovered widget cannot become
    // hot; keyboard activation on it stays impossible.
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r_field = wlx_rect(100, 100, 200, 50);
    WLX_Rect r_btn   = wlx_rect(400, 100, 200, 50);

    // Frame 1: click the field to focus it
    test_frame_begin(&ctx, 150, 120, true, true);
    interact_widget_A(&ctx, r_field, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    test_frame_end(&ctx);

    // Frame 2: hover the button with Space pressed -> not hot, no click
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[WLX_KEY_SPACE] = true;
    test_frame_begin_ex(&ctx, 450, 120, false, false, 0.0f,
                         NULL, keys_pressed, NULL);
    WLX_Interaction sA = interact_widget_A(&ctx, r_field, WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS);
    WLX_Interaction sB = interact_widget_B(&ctx, r_btn, WLX_INTERACT_HOVER | WLX_INTERACT_KEYBOARD);
    ASSERT_TRUE(sA.focused);
    ASSERT_FALSE(sB.hover);
    ASSERT_FALSE(sB.clicked);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// DRAG tests
// ============================================================================

TEST(drag_while_held) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Frame 1: mouse down inside (not a "click" - drag uses mouse_down)
    test_frame_begin(&ctx, 150, 120, true, false);
    WLX_Interaction s1 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_DRAG);
    ASSERT_TRUE(s1.active);
    ASSERT_TRUE(s1.pressed);
    test_frame_end(&ctx);

    // Frame 2: still held, mouse moves outside the rect -> stays active
    test_frame_begin(&ctx, 0, 0, true, false);
    WLX_Interaction s2 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_DRAG);
    ASSERT_TRUE(s2.active);
    ASSERT_TRUE(s2.pressed);
    ASSERT_FALSE(s2.hover);   // mouse is outside
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// A drag holds across frames while the button is down, with the pointer
// moved off the widget.
TEST(drag_holds_while_mouse_down_with_pointer_away) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    WLX_Input_State in = {0};
    in.mouse_x = 150; in.mouse_y = 120;
    in.mouse_down = true;                           // acquire frame

    test_frame_begin_input(&ctx, &in);
    WLX_Interaction s1 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_DRAG);
    ASSERT_TRUE(s1.active);
    test_frame_end(&ctx);

    in.mouse_x = 0; in.mouse_y = 0;                 // hold frame, pointer away
    test_frame_begin_input(&ctx, &in);
    WLX_Interaction s2 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_DRAG);
    ASSERT_TRUE(s2.active);
    ASSERT_TRUE(s2.pressed);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(drag_release) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Frame 1: mouse down inside
    test_frame_begin(&ctx, 150, 120, true, false);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_DRAG);
    test_frame_end(&ctx);

    // Frame 2: release -> no longer active
    test_frame_begin(&ctx, 150, 120, false, false);
    WLX_Interaction s = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_DRAG);
    ASSERT_FALSE(s.active);
    ASSERT_FALSE(s.pressed);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(drag_no_activate_outside) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Mouse down outside the rect -> should not activate
    test_frame_begin(&ctx, 0, 0, true, false);
    WLX_Interaction s = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_DRAG);
    ASSERT_FALSE(s.active);
    ASSERT_FALSE(s.pressed);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// KEYBOARD tests
// ============================================================================

TEST(keyboard_space) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Mouse hovers (so widget becomes hot), then press space
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[WLX_KEY_SPACE] = true;
    test_frame_begin_ex(&ctx, 150, 120, false, false, 0.0f,
                         NULL, keys_pressed, NULL);
    WLX_Interaction s = interact_widget_A(&ctx, r,
                                          WLX_INTERACT_HOVER | WLX_INTERACT_KEYBOARD);
    ASSERT_TRUE(s.hover);
    ASSERT_TRUE(s.clicked);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(keyboard_enter) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[WLX_KEY_ENTER] = true;
    test_frame_begin_ex(&ctx, 150, 120, false, false, 0.0f,
                         NULL, keys_pressed, NULL);
    WLX_Interaction s = interact_widget_A(&ctx, r,
                                          WLX_INTERACT_HOVER | WLX_INTERACT_KEYBOARD);
    ASSERT_TRUE(s.clicked);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// How a click on a button-like widget came about. Frames: the pointer rests on
// it; then the press under test, a mouse press that a second frame completes.
static WLX_Interaction by_key_click(WLX_Key_Code key, uint32_t mods, bool mouse, bool disabled) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);
    uint32_t flags = WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD;
    WLX_Interaction s = {0};
    for (int f = 0; f < 3; f++) {
        WLX_Input_State in = { .mouse_x = 150, .mouse_y = 120 };
        in.mouse_clicked = in.mouse_down = mouse && f == 1;
        if (f == 2 && key != WLX_KEY_NONE) {
            in.modifiers = mods;
            in.keys_down[key] = in.keys_pressed[key] = true;
        }
        test_frame_begin_input(&ctx, &in);
        s = wlx_get_interaction_for(&ctx, r, flags, disabled, "by_key", 1);
        test_frame_end(&ctx);
    }
    wlx_context_destroy(&ctx);
    return s;
}

TEST(clicked_says_whether_a_key_made_it) {
    const struct { WLX_Key_Code key; uint32_t mods; bool mouse, disabled, clicked, by_key; } t[] = {
        { WLX_KEY_ENTER, 0,             false, false, true,  true  },
        { WLX_KEY_SPACE, 0,             false, false, true,  true  },
        { WLX_KEY_ENTER, WLX_MOD_SHIFT, false, false, true,  true  },
        { WLX_KEY_NONE,  0,             true,  false, true,  false },
        { WLX_KEY_ENTER, 0,             true,  false, true,  false },   // both in one frame
        { WLX_KEY_SPACE, 0,             true,  false, true,  false },
        { WLX_KEY_ENTER, WLX_MOD_ALT,   false, false, false, false },   // refused
        { WLX_KEY_ENTER, WLX_MOD_ALT,   true,  false, true,  false },
        { WLX_KEY_ENTER, 0,             false, true,  false, false },   // disabled
        { WLX_KEY_NONE,  0,             false, false, false, false },
        { WLX_KEY_TAB,   0,             false, false, false, false },
    };
    for (size_t i = 0; i < sizeof(t) / sizeof(t[0]); i++) {
        WLX_Interaction s = by_key_click(t[i].key, t[i].mods, t[i].mouse, t[i].disabled);
        if (s.clicked != t[i].clicked || s.by_key != t[i].by_key) fprintf(stderr, "  case %zu\n", i);
        ASSERT_EQ_INT(t[i].clicked, s.clicked);
        ASSERT_EQ_INT(t[i].by_key, s.by_key);
    }
}

TEST(keyboard_not_hot) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Mouse is NOT over the widget -> not hot -> keyboard should have no effect
    bool keys_pressed[WLX_KEY_COUNT] = {0};
    keys_pressed[WLX_KEY_SPACE] = true;
    test_frame_begin_ex(&ctx, 0, 0, false, false, 0.0f,
                         NULL, keys_pressed, NULL);
    WLX_Interaction s = interact_widget_A(&ctx, r,
                                          WLX_INTERACT_HOVER | WLX_INTERACT_KEYBOARD);
    ASSERT_FALSE(s.hover);
    ASSERT_FALSE(s.clicked);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// The keyboard gate admits either identity: not hovered but holding the
// keyboard (Tab) focus activates on Space/Enter.
TEST(keyboard_focused_not_hot) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Frame 1 records the candidate; frame 2's Tab lands the ring on it;
    // frame 3's Space activates it with the pointer far away.
    test_frame_begin(&ctx, 0, 0, false, false);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD);
    test_frame_end(&ctx);

    bool tab[WLX_KEY_COUNT] = {0};
    tab[WLX_KEY_TAB] = true;
    test_frame_begin_ex(&ctx, 0, 0, false, false, 0.0f, NULL, tab, NULL);
    WLX_Interaction f = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD);
    test_frame_end(&ctx);
    ASSERT_EQ_ID(f.id, wlx_focused_id(&ctx));

    bool space[WLX_KEY_COUNT] = {0};
    space[WLX_KEY_SPACE] = true;
    test_frame_begin_ex(&ctx, 0, 0, false, false, 0.0f, NULL, space, NULL);
    WLX_Interaction s = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD);
    ASSERT_FALSE(s.hover);
    ASSERT_TRUE(s.clicked);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// ID stack tests
// ============================================================================

TEST(id_push_pop_unique) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Two interactions from the SAME wrapper function, but with different push_id
    // -> they should get different IDs
    test_frame_begin(&ctx, 150, 120, false, false);

    wlx_push_id(&ctx, 0);
    WLX_Interaction s1 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    wlx_pop_id(&ctx);

    wlx_push_id(&ctx, 1);
    WLX_Interaction s2 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    wlx_pop_id(&ctx);

    ASSERT_NEQ_ID(s1.id, s2.id);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(id_same_stack_same_id_across_frames) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Frame 1: get ID
    test_frame_begin(&ctx, 150, 120, false, false);
    wlx_push_id(&ctx, 42);
    WLX_Interaction s1 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    wlx_pop_id(&ctx);
    test_frame_end(&ctx);

    // Frame 2: same push_id + same wrapper -> same ID
    test_frame_begin(&ctx, 150, 120, false, false);
    wlx_push_id(&ctx, 42);
    WLX_Interaction s2 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    wlx_pop_id(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_ID(s1.id, s2.id);
    wlx_context_destroy(&ctx);
}

TEST(id_different_without_stack) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Two different wrapper functions (different __LINE__) -> different IDs
    test_frame_begin(&ctx, 150, 120, false, false);
    WLX_Interaction sA = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    WLX_Interaction sB = interact_widget_B(&ctx, r, WLX_INTERACT_HOVER);
    ASSERT_NEQ_ID(sA.id, sB.id);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(id_same_site_same_id_without_push) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Same call-site (widget_A) called twice without push_id -> same ID
    // This documents the contract: no counter, so duplicates are identical.
    test_frame_begin(&ctx, 0, 0, false, false);
    WLX_Interaction s1 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    WLX_Interaction s2 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    ASSERT_EQ_ID(s1.id, s2.id);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(id_same_site_different_push_id) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Same call-site with push_id(0) vs push_id(1) -> different IDs
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_push_id(&ctx, 0);
    WLX_Interaction s1 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    wlx_pop_id(&ctx);

    wlx_push_id(&ctx, 1);
    WLX_Interaction s2 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    wlx_pop_id(&ctx);
    ASSERT_NEQ_ID(s1.id, s2.id);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// String ID tests (opt.id)
// ============================================================================

TEST(string_id_different_strings_different_ids) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Same call-site, but different string IDs pushed -> different interaction IDs
    test_frame_begin(&ctx, 0, 0, false, false);

    wlx_push_id(&ctx, wlx_hash_string("alpha"));
    WLX_Interaction s1 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    wlx_pop_id(&ctx);

    wlx_push_id(&ctx, wlx_hash_string("beta"));
    WLX_Interaction s2 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    wlx_pop_id(&ctx);

    ASSERT_NEQ_ID(s1.id, s2.id);
    test_frame_end(&ctx);
    wlx_context_destroy(&ctx);
}

TEST(string_id_stable_across_frames) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Same string ID across two frames -> same interaction ID
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_push_id(&ctx, wlx_hash_string("persistent"));
    WLX_Interaction s1 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    wlx_pop_id(&ctx);
    test_frame_end(&ctx);

    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_push_id(&ctx, wlx_hash_string("persistent"));
    WLX_Interaction s2 = interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    wlx_pop_id(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_ID(s1.id, s2.id);
    wlx_context_destroy(&ctx);
}

TEST(string_id_hash_deterministic) {
    // wlx_hash_string must return the same value for the same input
    size_t h1 = wlx_hash_string("hello");
    size_t h2 = wlx_hash_string("hello");
    ASSERT_EQ_INT((int)h1, (int)h2);

    // Different strings should (almost certainly) differ
    size_t h3 = wlx_hash_string("world");
    ASSERT_NEQ_INT((int)h1, (int)h3);

    // NULL returns 0
    size_t h4 = wlx_hash_string(NULL);
    ASSERT_EQ_INT((int)h4, 0);
}

// ============================================================================
// Debug warning tests (WLX_DEBUG)
// ============================================================================

#ifdef WLX_DEBUG

// Callback state for capturing debug warnings in tests
static int _debug_warn_count = 0;
static const char *_debug_warn_last_file = NULL;
static int _debug_warn_last_line = 0;
static const char *_debug_warn_last_msg = NULL;

static void _test_debug_warn_cb(const char *file, int line, const char *msg, void *user_data) {
    (void)user_data;
    _debug_warn_count++;
    _debug_warn_last_file = file;
    _debug_warn_last_line = line;
    _debug_warn_last_msg = msg;
}

static void _test_debug_warn_reset(WLX_Context *ctx) {
    _debug_warn_count = 0;
    _debug_warn_last_file = NULL;
    _debug_warn_last_line = 0;
    _debug_warn_last_msg = NULL;
    // Ensure debug context is allocated, then install test callback
    wlx_dbg_init(ctx);
    ctx->dbg->warn_cb = _test_debug_warn_cb;
    ctx->dbg->warn_user_data = NULL;
}

TEST(debug_warn_same_site_no_push_id) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    _test_debug_warn_reset(&ctx);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Two calls from widget_A (same file+line) without push_id -> should warn
    test_frame_begin(&ctx, 0, 0, false, false);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(1, _debug_warn_count);
    wlx_context_destroy(&ctx);
}

TEST(debug_warn_different_sites_no_warning) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    _test_debug_warn_reset(&ctx);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // widget_A then widget_B (different __LINE__) -> no warning
    test_frame_begin(&ctx, 0, 0, false, false);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    interact_widget_B(&ctx, r, WLX_INTERACT_HOVER);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(0, _debug_warn_count);
    wlx_context_destroy(&ctx);
}

TEST(debug_warn_push_id_suppresses) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    _test_debug_warn_reset(&ctx);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Same call-site but with push_id -> different id_stack -> no warning
    test_frame_begin(&ctx, 0, 0, false, false);
    wlx_push_id(&ctx, 0);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    wlx_pop_id(&ctx);

    wlx_push_id(&ctx, 1);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    wlx_pop_id(&ctx);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(0, _debug_warn_count);
    wlx_context_destroy(&ctx);
}

TEST(debug_warn_resets_each_frame) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    _test_debug_warn_reset(&ctx);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Frame 1: duplicate -> warn
    test_frame_begin(&ctx, 0, 0, false, false);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    test_frame_end(&ctx);
    ASSERT_EQ_INT(1, _debug_warn_count);

    // Frame 2: single hit -> no additional warning
    _debug_warn_count = 0;
    test_frame_begin(&ctx, 0, 0, false, false);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    test_frame_end(&ctx);
    ASSERT_EQ_INT(0, _debug_warn_count);
    wlx_context_destroy(&ctx);
}

TEST(debug_warn_only_once_per_site_per_frame) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 800, 600);
    _test_debug_warn_reset(&ctx);
    WLX_Rect r = wlx_rect(100, 100, 200, 50);

    // Three calls from same site -> should still only warn once (per site per frame)
    test_frame_begin(&ctx, 0, 0, false, false);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    interact_widget_A(&ctx, r, WLX_INTERACT_HOVER);
    test_frame_end(&ctx);

    ASSERT_EQ_INT(1, _debug_warn_count);
    wlx_context_destroy(&ctx);
}

TEST(debug_warn_once_same_file_text_different_pointer) {
    WLX_Context ctx;
    char file_a[] = "same_site.c";
    char file_b[] = "same_site.c";

    test_ctx_init(&ctx, 800, 600);
    _test_debug_warn_reset(&ctx);

    wlx_dbg_warn_once(&ctx, file_a, 123, "first warning");
    wlx_dbg_warn_once(&ctx, file_b, 123, "second warning");

    ASSERT_EQ_INT(1, _debug_warn_count);
    wlx_context_destroy(&ctx);
}

#endif // WLX_DEBUG

// ============================================================================
// Suite
// ============================================================================

SUITE(interaction) {
    // Hover
    RUN_TEST(hover_sets_hot);
    RUN_TEST(hover_clears_on_leave);
    RUN_TEST(hover_edge_cases);

    // Click
    RUN_TEST(click_basic);
    RUN_TEST(click_release_outside);
    RUN_TEST(click_pressed_state);
    RUN_TEST(click_no_double_active);
    RUN_TEST(click_outside_no_activate);

    // Focus
    RUN_TEST(focus_click_to_focus);
    RUN_TEST(focus_persists);
    RUN_TEST(focus_click_away);
    RUN_TEST(focus_enter_unfocus);
    RUN_TEST(focus_transfer);

    // Focus contract extensions
    RUN_TEST(focus_escape_unfocus);
    RUN_TEST(focus_hold_enter_keeps_focus);
    RUN_TEST(focus_hold_enter_escape_blurs);
    RUN_TEST(focus_hold_enter_click_away_blurs);
    RUN_TEST(enter_blur_no_same_frame_activation);
    RUN_TEST(hover_gate_unchanged_while_focused);

    // Drag
    RUN_TEST(drag_while_held);
    RUN_TEST(drag_release);
    RUN_TEST(drag_holds_while_mouse_down_with_pointer_away);
    RUN_TEST(drag_no_activate_outside);

    // Keyboard
    RUN_TEST(keyboard_space);
    RUN_TEST(keyboard_enter);
    RUN_TEST(clicked_says_whether_a_key_made_it);
    RUN_TEST(keyboard_not_hot);
    RUN_TEST(keyboard_focused_not_hot);

    // ID stack
    RUN_TEST(id_push_pop_unique);
    RUN_TEST(id_same_stack_same_id_across_frames);
    RUN_TEST(id_different_without_stack);
    RUN_TEST(id_same_site_same_id_without_push);
    RUN_TEST(id_same_site_different_push_id);

    // String IDs
    RUN_TEST(string_id_different_strings_different_ids);
    RUN_TEST(string_id_stable_across_frames);
    RUN_TEST(string_id_hash_deterministic);

#ifdef WLX_DEBUG
    // Debug warnings
    RUN_TEST(debug_warn_same_site_no_push_id);
    RUN_TEST(debug_warn_different_sites_no_warning);
    RUN_TEST(debug_warn_push_id_suppresses);
    RUN_TEST(debug_warn_resets_each_frame);
    RUN_TEST(debug_warn_only_once_per_site_per_frame);
    RUN_TEST(debug_warn_once_same_file_text_different_pointer);
#endif
}
