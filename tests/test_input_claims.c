// test_input_claims.c - what the core tells a platform that shares its page
// (WLX_Input_Claims through set_input_claims), and what it does when told the
// keyboard is away (WLX_Input_State.keyboard_away).
//
// The Tab claims follow the ring's own walk: a Tab stays inside unless it
// would wrap past the last stop (Shift+Tab: the first) or there is no stop;
// an editor holding Tab, a composition, a popup's ring and a request for the
// focus keep it inside, and so does a Tab a held press keeps off a field; no
// Tab is claimed while the keyboard is away. The wheel claims follow the
// consume rule: the first scrollable a wheel would reach on an axis decides
// it, open each way it is at least half a unit short of its end. The claims
// are pushed only when they change, and nothing is computed without the
// callback. While the keyboard is away no widget holds the keyboard focus, a
// request waits, and a held press goes on.
//
// Included from test_main.c (single TU build).

// ============================================================================
// Fixture: raw queries in a column, staged through a whole input record
// ============================================================================

#define IC_N 4

typedef struct {
    WLX_Context ctx;
    WLX_Input_State in;
    int n;                      // stops declared each frame
    uint32_t flags[IC_N];
    bool ask[IC_N];             // ask for the focus this frame (TAKE_FOCUS)
    bool gone[IC_N];            // not declared this frame
    WLX_Interaction r[IC_N];
    int got[IC_N], lost[IC_N];
} IC;

#define IC_BUTTON (WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD)
#define IC_FIELD  (WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS)
#define IC_DRAG   (WLX_INTERACT_HOVER | WLX_INTERACT_DRAG)

static void ic_init(IC *t, int n, uint32_t f0, uint32_t f1, uint32_t f2, uint32_t f3) {
    memset(t, 0, sizeof(*t));
    test_ctx_init(&t->ctx, 400, 300);
    test_reset_mock_claims();
    t->n = n;
    t->flags[0] = f0; t->flags[1] = f1; t->flags[2] = f2; t->flags[3] = f3;
    t->in.mouse_x = 300;
    t->in.mouse_y = 290;
    t->in.preedit_cursor = -1;
    t->in.preedit_sel_len = -1;
}

static void ic_frame(IC *t) {
    static const char *names[IC_N] = { "ic_0", "ic_1", "ic_2", "ic_3" };
    test_frame_begin_input(&t->ctx, &t->in);
    for (int i = 0; i < t->n; i++) {
        if (t->gone[i]) continue;
        WLX_Rect rect = { 0, (float)(i * 60), 100, 40 };
        uint32_t ask = t->ask[i] ? (uint32_t)WLX_INTERACT_TAKE_FOCUS : 0u;
        t->r[i] = wlx_get_interaction_impl(&t->ctx, rect, t->flags[i] | ask, names[i], 1);
        t->got[i] += t->r[i].just_focused;
        t->lost[i] += t->r[i].just_unfocused;
    }
    test_frame_end(&t->ctx);
    memset(t->ask, 0, sizeof t->ask);
    memset(t->in.keys_pressed, 0, sizeof t->in.keys_pressed);
    t->in.mouse_clicked = false;
    t->in.modifiers = 0;
}

static void ic_frames(IC *t, int n) { while (n-- > 0) ic_frame(t); }

static void ic_tab(IC *t) { t->in.keys_pressed[WLX_KEY_TAB] = true; ic_frame(t); }
static void ic_shift_tab(IC *t) {
    t->in.keys_pressed[WLX_KEY_TAB] = true;
    t->in.modifiers = WLX_MOD_SHIFT;
    ic_frame(t);
}

// A click on stop i: the press, the release, one quiet frame.
static void ic_click(IC *t, int i) {
    t->in.mouse_x = 50; t->in.mouse_y = i * 60 + 20;
    t->in.mouse_down = t->in.mouse_clicked = true;
    ic_frame(t);
    t->in.mouse_down = false;
    ic_frames(t, 2);
}

// The stop holding the ring; -1 for none.
static int ic_ring(IC *t) {
    WLX_Id id = wlx_focused_id(&t->ctx);
    for (int i = 0; id != 0 && i < t->n; i++) if (t->r[i].id == id) return i;
    return id == 0 ? -1 : IC_N;
}

static bool ic_tab_claimed(void)       { return mock_claims_last().tab; }
static bool ic_shift_tab_claimed(void) { return mock_claims_last().shift_tab; }

// ============================================================================
// Tab claims
// ============================================================================

TEST(claims_tab_ring_of_three_leaves_past_its_ends) {
    IC t;
    ic_init(&t, 3, IC_BUTTON, IC_BUTTON, IC_BUTTON, 0);
    ic_frames(&t, 2);
    ASSERT_EQ_INT(-1, ic_ring(&t));
    ASSERT_TRUE(ic_tab_claimed());              // from no focus: lands on the first
    ASSERT_TRUE(ic_shift_tab_claimed());        // ... or the last
    ic_tab(&t);
    ASSERT_EQ_INT(0, ic_ring(&t));
    ASSERT_TRUE(ic_tab_claimed());
    ASSERT_FALSE(ic_shift_tab_claimed());       // before the first: leaves
    ic_tab(&t);
    ASSERT_EQ_INT(1, ic_ring(&t));
    ASSERT_TRUE(ic_tab_claimed());
    ASSERT_TRUE(ic_shift_tab_claimed());
    ic_tab(&t);
    ASSERT_EQ_INT(2, ic_ring(&t));
    ASSERT_FALSE(ic_tab_claimed());             // past the last: leaves
    ASSERT_TRUE(ic_shift_tab_claimed());
    // The walk itself still wraps: a Tab delivered anyway lands on the first.
    ic_tab(&t);
    ASSERT_EQ_INT(0, ic_ring(&t));
    ic_shift_tab(&t);
    ASSERT_EQ_INT(2, ic_ring(&t));
    ASSERT_FALSE(ic_tab_claimed());
    wlx_context_destroy(&t.ctx);
}

TEST(claims_tab_ring_of_one_leaves_both_ways) {
    IC t;
    ic_init(&t, 1, IC_BUTTON, 0, 0, 0);
    ic_frames(&t, 2);
    ASSERT_TRUE(ic_tab_claimed());
    ASSERT_TRUE(ic_shift_tab_claimed());
    ic_tab(&t);
    ASSERT_EQ_INT(0, ic_ring(&t));
    ASSERT_FALSE(ic_tab_claimed());
    ASSERT_FALSE(ic_shift_tab_claimed());
    wlx_context_destroy(&t.ctx);
}

TEST(claims_tab_no_stop_leaves) {
    IC t;
    ic_init(&t, 1, IC_DRAG, 0, 0, 0);           // a drag-only query is no stop
    ic_frames(&t, 3);
    // The claims are the zero claims a platform starts from: never pushed.
    ASSERT_EQ_INT(0, mock_claims_calls());
    ASSERT_FALSE(ic_tab_claimed());
    ASSERT_FALSE(ic_shift_tab_claimed());
    wlx_context_destroy(&t.ctx);
}

TEST(claims_tab_from_a_mouse_focused_field) {
    IC t;
    ic_init(&t, 3, IC_BUTTON, IC_FIELD, IC_BUTTON, 0);
    ic_click(&t, 1);
    ASSERT_TRUE(t.r[1].focused);
    ASSERT_EQ_INT(-1, ic_ring(&t));             // a click shows no ring
    ASSERT_TRUE(ic_tab_claimed());              // the walk starts from the field
    ASSERT_TRUE(ic_shift_tab_claimed());
    wlx_context_destroy(&t.ctx);

    ic_init(&t, 2, IC_BUTTON, IC_FIELD, 0, 0);  // the field is the last stop
    ic_click(&t, 1);
    ASSERT_TRUE(t.r[1].focused);
    ASSERT_FALSE(ic_tab_claimed());
    ASSERT_TRUE(ic_shift_tab_claimed());
    wlx_context_destroy(&t.ctx);
}

TEST(claims_tab_dropped_stop_starts_over) {
    IC t;
    ic_init(&t, 3, IC_BUTTON, IC_BUTTON, IC_BUTTON, 0);
    ic_frame(&t);
    ic_tab(&t); ic_tab(&t); ic_tab(&t);
    ASSERT_EQ_INT(2, ic_ring(&t));
    ASSERT_FALSE(ic_tab_claimed());
    t.gone[2] = true;                           // the focused stop is gone: GC'd at wlx_end
    ic_frame(&t);
    ASSERT_EQ_INT(-1, ic_ring(&t));
    ASSERT_TRUE(ic_tab_claimed());              // from no focus again
    ASSERT_TRUE(ic_shift_tab_claimed());
    wlx_context_destroy(&t.ctx);
}

TEST(claims_tab_request_keeps_the_tab) {
    IC t;
    ic_init(&t, 2, IC_BUTTON, IC_BUTTON, 0, 0);
    ic_frame(&t);
    ic_tab(&t); ic_tab(&t);
    ASSERT_EQ_INT(1, ic_ring(&t));
    ASSERT_FALSE(ic_tab_claimed());
    t.ask[0] = true;                            // lands in the next frame, in the walk's place
    ic_frame(&t);
    ASSERT_EQ_INT(1, ic_ring(&t));
    ASSERT_TRUE(ic_tab_claimed());
    ic_frame(&t);
    ASSERT_EQ_INT(0, ic_ring(&t));
    ASSERT_TRUE(ic_tab_claimed());
    ASSERT_FALSE(ic_shift_tab_claimed());
    wlx_context_destroy(&t.ctx);

    // A request that waits for a held press leaves the Tab to the walk.
    ic_init(&t, 3, IC_BUTTON, IC_BUTTON, IC_DRAG, 0);
    ic_frame(&t);
    ic_tab(&t); ic_tab(&t);
    ASSERT_EQ_INT(1, ic_ring(&t));
    t.in.mouse_x = 50; t.in.mouse_y = 2 * 60 + 20;
    t.in.mouse_down = t.in.mouse_clicked = true;   // a drag on the third query
    ic_frame(&t);
    ASSERT_EQ_INT(-1, ic_ring(&t));                // the press dropped the ring
    ic_tab(&t);                                    // the walk goes on beside the press
    ic_tab(&t);
    ASSERT_EQ_INT(1, ic_ring(&t));
    t.ask[0] = true;
    ic_frame(&t);
    ASSERT_EQ_INT(1, ic_ring(&t));
    ASSERT_FALSE(ic_tab_claimed());                // the request waits: the Tab would leave
    t.in.mouse_down = false;
    ic_frames(&t, 2);
    ASSERT_EQ_INT(0, ic_ring(&t));                 // and lands after the release
    wlx_context_destroy(&t.ctx);
}

TEST(claims_tab_popup_ring_keeps_the_tab) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_reset_mock_claims();
    for (int frame = 0; frame < 4; frame++) {
        bool keys_pressed[WLX_KEY_COUNT] = {0};
        keys_pressed[WLX_KEY_TAB] = frame >= 1;
        test_frame_begin_ex(&ctx, 300, 290, false, false, 0.0f, NULL, keys_pressed, NULL);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        (void)wlx_get_interaction_impl(&ctx, ((WLX_Rect){ 0, 0, 100, 40 }), IC_BUTTON, "icp_base", 1);
        wlx_overlay_begin(&ctx, 1, ((WLX_Rect){ 150, 0, 100, 100 }));
        WLX_Interaction a = wlx_get_interaction_impl(&ctx, ((WLX_Rect){ 150, 0, 100, 40 }), IC_BUTTON, "icp_a", 1);
        WLX_Interaction b = wlx_get_interaction_impl(&ctx, ((WLX_Rect){ 150, 50, 100, 40 }), IC_BUTTON, "icp_b", 1);
        wlx_overlay_end(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        if (frame == 2) ASSERT_EQ_ID(b.id, wlx_focused_id(&ctx));
        if (frame == 3) ASSERT_EQ_ID(a.id, wlx_focused_id(&ctx));
        // On the popup's last stop and its first, the Tab stays in the popup.
        ASSERT_TRUE(mock_claims_last().tab);
        ASSERT_TRUE(mock_claims_last().shift_tab);
    }
    wlx_context_destroy(&ctx);
}

// A button and an editor below it, as the editor's tests have them; one
// call site each, so the ids hold across frames.
static bool ic_editor_frame_away(WLX_Context *ctx, char *buf, size_t cap, size_t *len,
                                 int mx, int my, bool clicked, WLX_Key_Code key, bool away) {
    WLX_Input_State in;
    memset(&in, 0, sizeof in);
    in.mouse_x = mx; in.mouse_y = my;
    in.mouse_down = in.mouse_clicked = clicked;
    if (key != WLX_KEY_NONE) in.keys_pressed[key] = true;
    in.keyboard_away = away;
    in.preedit_cursor = in.preedit_sel_len = -1;
    test_frame_begin_input(ctx, &in);
    (void)wlx_get_interaction_impl(ctx, ((WLX_Rect){ 0, 0, 100, 40 }), IC_BUTTON, "ic_ed_btn", 1);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 40, .gap = 0);
    bool focused = false;
    (void)wlx_editor_impl(ctx, NULL, buf, cap, len,
        wlx_default_editor_opt(.content_padding = 4, .font_size = 10,
            .border_width = 0, .out_focused = &focused),
        __FILE__, __LINE__);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    return focused;
}

static bool ic_editor_frame(WLX_Context *ctx, char *buf, size_t cap, size_t *len,
                            int mx, int my, bool clicked, WLX_Key_Code key) {
    return ic_editor_frame_away(ctx, buf, cap, len, mx, my, clicked, key, false);
}

// A list whose end is scrolled out of view: its hidden rows are stops, so Tab
// stays inside until the last of them. In a list that does not follow the
// focus it leaves after the last row in view.
TEST(claims_tab_goes_through_the_hidden_rows_of_a_list) {
    for (int still = 0; still < 2; still++) {
        WLX_Context ctx;
        test_ctx_init(&ctx, 200, 90);
        test_reset_mock_claims();
        for (int f = 0; f < 12; f++) {
            bool keys[WLX_KEY_COUNT] = {0};
            keys[WLX_KEY_TAB] = f >= 2;
            test_frame_begin_ex(&ctx, -50, -50, false, false, 0.0f, NULL, keys, NULL);
            wlx_layout_begin(&ctx, 1, WLX_VERT);
            wlx_scroll_panel_begin(&ctx, -1, .follow_focus = !still);
            wlx_layout_begin_auto(&ctx, WLX_VERT, 30);
            for (int i = 0; i < 10; i++) {
                wlx_push_id(&ctx, (size_t)i);
                wlx_button(&ctx, "row", .height = 30);
                wlx_pop_id(&ctx);
            }
            wlx_layout_end(&ctx);
            wlx_scroll_panel_end(&ctx);
            wlx_layout_end(&ctx);
            test_frame_end(&ctx);
            if (f < 2) continue;
            int row = (f - 2) % (still ? 3 : 10);           // the walk itself wraps
            ASSERT_EQ_INT(row != (still ? 2 : 9), ic_tab_claimed());
            ASSERT_EQ_INT(row != 0, ic_shift_tab_claimed());
        }
        wlx_context_destroy(&ctx);
    }
}

TEST(claims_tab_editor_keeps_it_until_escape) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_reset_mock_claims();
    char buf[64];
    memcpy(buf, "ab", 3);
    size_t len = 2;
    ic_editor_frame(&ctx, buf, sizeof(buf), &len, 300, 290, false, WLX_KEY_NONE);
    // Tab to the button, then to the editor, the last stop.
    ic_editor_frame(&ctx, buf, sizeof(buf), &len, 300, 290, false, WLX_KEY_TAB);
    bool focused = ic_editor_frame(&ctx, buf, sizeof(buf), &len, 300, 290, false, WLX_KEY_TAB);
    ASSERT_TRUE(focused);
    ASSERT_TRUE(mock_claims_last().tab);        // the editor inserts it
    ASSERT_TRUE(mock_claims_last().shift_tab);
    // Escape blurs it and keeps the ring on it: Tab now leaves past it.
    focused = ic_editor_frame(&ctx, buf, sizeof(buf), &len, 300, 290, false, WLX_KEY_ESCAPE);
    ASSERT_FALSE(focused);
    ASSERT_FALSE(mock_claims_last().tab);
    ASSERT_TRUE(mock_claims_last().shift_tab);
    wlx_context_destroy(&ctx);
}

// A single-line field, the only stop.
static void ic_field_frame(WLX_Context *ctx, WLX_Input_State *in, char *buf, size_t cap) {
    test_frame_begin_input(ctx, in);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0);
    (void)wlx_inputbox(ctx, NULL, buf, cap, .content_padding = 4, .font_size = 10,
        .wrap = false, .border_width = 0);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    in->mouse_clicked = false;
    memset(in->keys_pressed, 0, sizeof in->keys_pressed);
}

TEST(claims_tab_composition_keeps_it) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_reset_mock_claims();
    char buf[64] = "ab";
    WLX_Input_State in;
    memset(&in, 0, sizeof in);
    in.preedit_cursor = in.preedit_sel_len = -1;
    in.mouse_x = 50; in.mouse_y = 20;
    ic_field_frame(&ctx, &in, buf, sizeof buf);
    in.mouse_down = in.mouse_clicked = true;
    ic_field_frame(&ctx, &in, buf, sizeof buf);
    in.mouse_down = false;
    ic_field_frame(&ctx, &in, buf, sizeof buf);
    ASSERT_FALSE(mock_claims_last().tab);       // the only stop, focused: Tab leaves
    in.preedit[0] = 'k';                        // a composition in flight
    ic_field_frame(&ctx, &in, buf, sizeof buf);
    ASSERT_TRUE(wlx_text_composing(&ctx));
    ASSERT_TRUE(mock_claims_last().tab);        // its Tab is the input method's
    ASSERT_TRUE(mock_claims_last().shift_tab);
    in.preedit[0] = '\0';
    ic_field_frame(&ctx, &in, buf, sizeof buf);
    ASSERT_FALSE(mock_claims_last().tab);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// The push
// ============================================================================

// While the keyboard is away a frame drops every Tab, so none is claimed:
// a platform that still had the canvas focused hands Tab to the page.
TEST(claims_tab_none_while_the_keyboard_is_away) {
    IC t;
    ic_init(&t, 3, IC_BUTTON, IC_BUTTON, IC_BUTTON, 0);
    ic_frame(&t);
    ASSERT_TRUE(ic_tab_claimed());              // from no focus, onto the first
    ASSERT_TRUE(ic_shift_tab_claimed());
    t.in.keyboard_away = true;
    ic_frame(&t);
    ASSERT_FALSE(ic_tab_claimed());
    ASSERT_FALSE(ic_shift_tab_claimed());
    ic_tab(&t);                                 // and the frame indeed drops it
    ASSERT_EQ_INT(-1, ic_ring(&t));
    t.in.keyboard_away = false;
    ic_frame(&t);
    ASSERT_TRUE(ic_tab_claimed());
    ASSERT_TRUE(ic_shift_tab_claimed());
    wlx_context_destroy(&t.ctx);
}

// A press held on a widget keeps a Tab off a text field: the Tab goes
// nowhere, as on a whole page, so the press can finish. It stays inside, so
// it is claimed: handed to the page, it would move the browser's focus away
// in the middle of the press.
TEST(claims_tab_held_press_keeps_a_tab_off_a_field) {
    IC t;
    ic_init(&t, 3, IC_BUTTON, IC_FIELD, IC_DRAG, 0);
    ic_frame(&t);
    t.in.mouse_x = 50; t.in.mouse_y = 2 * 60 + 20;
    t.in.mouse_down = t.in.mouse_clicked = true;
    ic_frame(&t);
    ASSERT_EQ_ID(t.r[2].id, t.ctx.interaction.active_id);
    ic_tab(&t);                                 // the ring alone moves, onto the button
    ASSERT_EQ_INT(0, ic_ring(&t));
    ASSERT_TRUE(ic_tab_claimed());
    ic_tab(&t);                                 // the field is next: the Tab goes nowhere
    ASSERT_EQ_INT(0, ic_ring(&t));
    ASSERT_FALSE(t.r[1].focused);
    ASSERT_EQ_ID(t.r[2].id, t.ctx.interaction.active_id);
    ASSERT_TRUE(ic_tab_claimed());
    t.in.mouse_down = false;
    ic_frames(&t, 2);
    ic_tab(&t);                                 // released, the Tab reaches the field
    ASSERT_EQ_INT(1, ic_ring(&t));
    ASSERT_TRUE(t.r[1].focused);
    wlx_context_destroy(&t.ctx);
}

TEST(claims_pushed_only_on_change) {
    IC t;
    ic_init(&t, 4, IC_BUTTON, IC_BUTTON, IC_BUTTON, IC_BUTTON);
    ic_frame(&t);
    ASSERT_EQ_INT(1, mock_claims_calls());      // both Tabs claimed, from the zero claims
    ic_frames(&t, 3);
    ASSERT_EQ_INT(1, mock_claims_calls());      // unchanged frames push nothing
    ic_tab(&t);                                 // on the first: Shift+Tab now leaves
    ASSERT_EQ_INT(2, mock_claims_calls());
    ic_tab(&t);                                 // the second: both claimed again
    ASSERT_EQ_INT(3, mock_claims_calls());
    ic_tab(&t);                                 // the third: unchanged
    ASSERT_EQ_INT(3, mock_claims_calls());
    // A binding that clears the last pushed value pushes again.
    wlx_zero_struct(t.ctx.input_claims.applied);
    ic_frame(&t);
    ASSERT_EQ_INT(4, mock_claims_calls());
    ASSERT_TRUE(ic_tab_claimed());
    ASSERT_TRUE(ic_shift_tab_claimed());
    wlx_context_destroy(&t.ctx);
}

// A scroll panel filling the root, 600 px of content in 300.
static void ic_panel_frame(WLX_Context *ctx, WLX_Input_State *in) {
    test_frame_begin_input(ctx, in);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0);
    wlx_scroll_panel_begin(ctx, 600);
    wlx_label(ctx, "rows");
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    in->wheel_delta = 0.0f;
    in->wheel_delta_x = 0.0f;
}

TEST(claims_nothing_computed_without_the_callback) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_reset_mock_claims();
    ctx.backend.set_input_claims = NULL;
    WLX_Input_State in;
    memset(&in, 0, sizeof in);
    in.mouse_x = 100; in.mouse_y = 100;
    for (int i = 0; i < 3; i++) ic_panel_frame(&ctx, &in);
    in.wheel_delta = -2.0f;
    ic_panel_frame(&ctx, &in);
    ASSERT_EQ_INT(0, mock_claims_calls());
    ASSERT_FALSE(ctx.input_claims.wheel_y_decided);
    ASSERT_FALSE(ctx.input_claims.frame.wheel_down);
    ASSERT_FALSE(ctx.input_claims.applied.tab);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// Wheel claims
// ============================================================================

TEST(claims_wheel_scroll_panel_top_middle_end) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_reset_mock_claims();
    WLX_Input_State in;
    memset(&in, 0, sizeof in);
    in.mouse_x = 100; in.mouse_y = 100;
    ic_panel_frame(&ctx, &in);
    ic_panel_frame(&ctx, &in);
    ASSERT_FALSE(mock_claims_last().wheel_up);  // at the top
    ASSERT_TRUE(mock_claims_last().wheel_down);
    ASSERT_FALSE(mock_claims_last().wheel_left);
    ASSERT_FALSE(mock_claims_last().wheel_right);
    in.wheel_delta = -5.0f;                     // 100 px down
    ic_panel_frame(&ctx, &in);
    ASSERT_TRUE(mock_claims_last().wheel_up);   // the frame that moved it says where it is now
    ASSERT_TRUE(mock_claims_last().wheel_down);
    ic_panel_frame(&ctx, &in);
    ASSERT_TRUE(mock_claims_last().wheel_up);
    ASSERT_TRUE(mock_claims_last().wheel_down);
    in.wheel_delta = -100.0f;                   // to the end
    ic_panel_frame(&ctx, &in);
    ic_panel_frame(&ctx, &in);
    ASSERT_TRUE(mock_claims_last().wheel_up);
    ASSERT_FALSE(mock_claims_last().wheel_down);
    in.mouse_x = 500;                           // off the panel: nothing would move
    ic_panel_frame(&ctx, &in);
    ASSERT_FALSE(mock_claims_last().wheel_up);
    ASSERT_FALSE(mock_claims_last().wheel_down);
    wlx_context_destroy(&ctx);
}

// An outer panel of 600 px holding, in its first 150 px, an inner panel of
// 900 px; the pointer on the inner one.
static void ic_nested_frame(WLX_Context *ctx, WLX_Input_State *in) {
    const WLX_Slot_Size rows[] = { WLX_SLOT_PX(150), WLX_SLOT_FLEX(1) };
    test_frame_begin_input(ctx, in);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0);
    wlx_scroll_panel_begin(ctx, 600);
    wlx_layout_begin(ctx, 2, WLX_VERT, .sizes = rows, .padding = 0, .gap = 0);
    wlx_scroll_panel_begin(ctx, 900);
    wlx_label(ctx, "inner");
    wlx_scroll_panel_end(ctx);
    wlx_label(ctx, "outer");
    wlx_layout_end(ctx);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    in->wheel_delta = 0.0f;
}

TEST(claims_wheel_innermost_scrollable_decides) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_reset_mock_claims();
    WLX_Input_State in;
    memset(&in, 0, sizeof in);
    in.mouse_x = 50; in.mouse_y = 50;
    ic_nested_frame(&ctx, &in);
    ic_nested_frame(&ctx, &in);
    ASSERT_FALSE(mock_claims_last().wheel_up);
    ASSERT_TRUE(mock_claims_last().wheel_down);
    in.wheel_delta = -200.0f;                   // the inner panel to its end
    ic_nested_frame(&ctx, &in);
    ic_nested_frame(&ctx, &in);
    ASSERT_TRUE(mock_claims_last().wheel_up);
    // The outer panel could still move down, but the inner one keeps the
    // wheel at its end: the platform hands that wheel to the page.
    ASSERT_FALSE(mock_claims_last().wheel_down);
    wlx_context_destroy(&ctx);
}

// A textarea of 40 lines in the first 150 px of a 600 px panel.
static char _ic_textarea[1024];
static void ic_textarea_frame(WLX_Context *ctx, WLX_Input_State *in) {
    const WLX_Slot_Size rows[] = { WLX_SLOT_PX(150), WLX_SLOT_FLEX(1) };
    test_frame_begin_input(ctx, in);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0);
    wlx_scroll_panel_begin(ctx, 600);
    wlx_layout_begin(ctx, 2, WLX_VERT, .sizes = rows, .padding = 0, .gap = 0);
    (void)wlx_textarea(ctx, NULL, _ic_textarea, sizeof _ic_textarea, .font_size = 10);
    wlx_label(ctx, "below");
    wlx_layout_end(ctx);
    wlx_scroll_panel_end(ctx);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    in->wheel_delta = 0.0f;
}

TEST(claims_wheel_textarea_inside_a_panel_decides) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_reset_mock_claims();
    _ic_textarea[0] = '\0';
    for (int i = 0; i < 40; i++) strcat(_ic_textarea, "line\n");
    WLX_Input_State in;
    memset(&in, 0, sizeof in);
    in.mouse_x = 50; in.mouse_y = 50;
    ic_textarea_frame(&ctx, &in);
    ic_textarea_frame(&ctx, &in);
    ASSERT_FALSE(mock_claims_last().wheel_up);
    ASSERT_TRUE(mock_claims_last().wheel_down);
    in.wheel_delta = -200.0f;
    ic_textarea_frame(&ctx, &in);
    ic_textarea_frame(&ctx, &in);
    ASSERT_TRUE(mock_claims_last().wheel_up);
    ASSERT_FALSE(mock_claims_last().wheel_down);
    wlx_context_destroy(&ctx);
}

static char _ic_doc[8192];
static size_t _ic_doc_len;

// An editor filling the root, a modifier held.
static void ic_doc_frame_sized(WLX_Context *ctx, WLX_Input_State *in, bool wrap, int font_size) {
    test_frame_begin_input(ctx, in);
    wlx_layout_begin(ctx, 1, WLX_VERT, .padding = 0);
    (void)wlx_editor(ctx, NULL, _ic_doc, sizeof _ic_doc, &_ic_doc_len,
        .font_size = font_size, .wrap = wrap);
    wlx_layout_end(ctx);
    test_frame_end(ctx);
    in->wheel_delta = 0.0f;
    in->wheel_delta_x = 0.0f;
}

static void ic_doc_frame(WLX_Context *ctx, WLX_Input_State *in, bool wrap) {
    ic_doc_frame_sized(ctx, in, wrap, 10);
}

static void ic_doc_lines(int lines, int width) {
    size_t at = 0;
    for (int i = 0; i < lines; i++) {
        for (int k = 0; k < width; k++) _ic_doc[at++] = (char)('a' + k % 26);
        _ic_doc[at++] = '\n';
    }
    _ic_doc[at] = '\0';
    _ic_doc_len = at;
}

TEST(claims_wheel_editor_linear_and_shift) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_reset_mock_claims();
    ic_doc_lines(100, 8);                       // tall, narrow
    WLX_Input_State in;
    memset(&in, 0, sizeof in);
    in.mouse_x = 200; in.mouse_y = 150;
    ic_doc_frame(&ctx, &in, false);
    ic_doc_frame(&ctx, &in, false);
    ASSERT_FALSE(mock_claims_last().wheel_up);
    ASSERT_TRUE(mock_claims_last().wheel_down);
    in.wheel_delta = -1000.0f;
    ic_doc_frame(&ctx, &in, false);
    ic_doc_frame(&ctx, &in, false);
    ASSERT_TRUE(mock_claims_last().wheel_up);
    ASSERT_FALSE(mock_claims_last().wheel_down);
    // Shift turns the vertical wheel sideways; a narrow document has
    // nowhere to go, so the editor claims no vertical wheel then.
    in.modifiers = WLX_MOD_SHIFT;
    ic_doc_frame(&ctx, &in, false);
    ASSERT_FALSE(mock_claims_last().wheel_up);
    ASSERT_FALSE(mock_claims_last().wheel_down);
    wlx_context_destroy(&ctx);

    test_ctx_init(&ctx, 400, 300);
    test_reset_mock_claims();
    ic_doc_lines(3, 200);                       // short, wide
    memset(&in, 0, sizeof in);
    in.mouse_x = 200; in.mouse_y = 150;
    in.modifiers = WLX_MOD_SHIFT;
    ic_doc_frame(&ctx, &in, false);
    ic_doc_frame(&ctx, &in, false);
    ASSERT_FALSE(mock_claims_last().wheel_up);  // the wheel would move the line sideways
    ASSERT_TRUE(mock_claims_last().wheel_down);
    ASSERT_FALSE(mock_claims_last().wheel_left);
    ASSERT_TRUE(mock_claims_last().wheel_right);   // and so would a sideways wheel
    in.modifiers = 0;
    ic_doc_frame(&ctx, &in, false);
    ASSERT_FALSE(mock_claims_last().wheel_up);  // nothing to move vertically
    ASSERT_FALSE(mock_claims_last().wheel_down);
    ASSERT_TRUE(mock_claims_last().wheel_right);
    // The editor measures a long line a band ahead of the view, so its range
    // grows while the wheel moves on: the claim stays open until the line's
    // real end.
    for (int i = 0; i < 8; i++) {
        in.wheel_delta_x = -1000.0f;
        ic_doc_frame(&ctx, &in, false);
    }
    ic_doc_frame(&ctx, &in, false);
    ic_doc_frame(&ctx, &in, false);
    ASSERT_TRUE(mock_claims_last().wheel_left);
    ASSERT_FALSE(mock_claims_last().wheel_right);
    wlx_context_destroy(&ctx);
}

// A linear editor wheeled to its end rebuilds its offset from a line and a
// fraction, which can land a float step under the range's end. The claim
// still reads the end: a wheel down there moves nothing, so it is the page's.
// One geometry known to land under it (400x150, 13 px, 74 lines), then a
// small sweep around it.
TEST(claims_wheel_editor_linear_end_stays_closed) {
    int open_at_end = 0, runs = 0;
    for (int h = 150; h <= 192; h += 7)
    for (int fs = 12; fs <= 14; fs++)
    for (int lines = 57; lines <= 91; lines += 17) {
        WLX_Context ctx;
        test_ctx_init(&ctx, 400, (float)h);
        test_reset_mock_claims();
        ic_doc_lines(lines, 8);
        WLX_Input_State in;
        memset(&in, 0, sizeof in);
        in.mouse_x = 200; in.mouse_y = (int)(h / 2);
        ic_doc_frame_sized(&ctx, &in, false, fs);
        ic_doc_frame_sized(&ctx, &in, false, fs);
        in.wheel_delta = -1000.0f;
        ic_doc_frame_sized(&ctx, &in, false, fs);
        for (int i = 0; i < 3; i++) ic_doc_frame_sized(&ctx, &in, false, fs);
        runs++;
        if (mock_claims_last().wheel_down || !mock_claims_last().wheel_up) open_at_end++;
        wlx_context_destroy(&ctx);
    }
    ASSERT_EQ_INT(63, runs);
    ASSERT_EQ_INT(0, open_at_end);

    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 150);
    test_reset_mock_claims();
    ic_doc_lines(74, 8);
    WLX_Input_State in;
    memset(&in, 0, sizeof in);
    in.mouse_x = 200; in.mouse_y = 75;
    ic_doc_frame_sized(&ctx, &in, false, 13);
    ic_doc_frame_sized(&ctx, &in, false, 13);
    in.wheel_delta = -1000.0f;
    ic_doc_frame_sized(&ctx, &in, false, 13);
    ASSERT_FALSE(mock_claims_last().wheel_down);
    ic_doc_frame_sized(&ctx, &in, false, 13);   // the idle frame after it
    ic_doc_frame_sized(&ctx, &in, false, 13);
    ASSERT_FALSE(mock_claims_last().wheel_down);
    ASSERT_TRUE(mock_claims_last().wheel_up);
    wlx_context_destroy(&ctx);
}

TEST(claims_wheel_editor_wrapped_rows) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_reset_mock_claims();
    ic_doc_lines(60, 90);                       // every line wraps
    WLX_Input_State in;
    memset(&in, 0, sizeof in);
    in.mouse_x = 200; in.mouse_y = 150;
    ic_doc_frame(&ctx, &in, true);
    ic_doc_frame(&ctx, &in, true);
    ASSERT_FALSE(mock_claims_last().wheel_up);
    ASSERT_TRUE(mock_claims_last().wheel_down);
    in.wheel_delta = -3.0f;
    ic_doc_frame(&ctx, &in, true);
    ic_doc_frame(&ctx, &in, true);
    ASSERT_TRUE(mock_claims_last().wheel_up);
    ASSERT_TRUE(mock_claims_last().wheel_down);
    for (int i = 0; i < 6; i++) {               // to the document end, row by row
        in.wheel_delta = -200.0f;
        ic_doc_frame(&ctx, &in, true);
    }
    ic_doc_frame(&ctx, &in, true);
    ic_doc_frame(&ctx, &in, true);
    ASSERT_TRUE(mock_claims_last().wheel_up);
    ASSERT_FALSE(mock_claims_last().wheel_down);
    wlx_context_destroy(&ctx);
}

TEST(claims_wheel_single_line_field_sideways) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_reset_mock_claims();
    char buf[512];
    memset(buf, 'w', 300);
    buf[300] = '\0';
    WLX_Input_State in;
    memset(&in, 0, sizeof in);
    in.preedit_cursor = in.preedit_sel_len = -1;
    in.mouse_x = 50; in.mouse_y = 20;
    ic_field_frame(&ctx, &in, buf, sizeof buf);
    ASSERT_FALSE(mock_claims_last().wheel_right);  // unfocused: pinned at its start
    in.mouse_down = in.mouse_clicked = true;
    in.keys_pressed[WLX_KEY_HOME] = true;       // caret at the start: no scroll yet
    ic_field_frame(&ctx, &in, buf, sizeof buf);
    in.mouse_down = false;
    in.keys_pressed[WLX_KEY_HOME] = true;
    ic_field_frame(&ctx, &in, buf, sizeof buf);
    ic_field_frame(&ctx, &in, buf, sizeof buf);
    ASSERT_FALSE(mock_claims_last().wheel_left);
    ASSERT_TRUE(mock_claims_last().wheel_right);
    ASSERT_FALSE(mock_claims_last().wheel_up);
    ASSERT_FALSE(mock_claims_last().wheel_down);
    wlx_context_destroy(&ctx);
}

TEST(claims_wheel_layer_above_the_pointer_takes_nothing) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    test_reset_mock_claims();
    WLX_Input_State in;
    memset(&in, 0, sizeof in);
    in.mouse_x = 100; in.mouse_y = 100;
    for (int frame = 0; frame < 3; frame++) {
        test_frame_begin_input(&ctx, &in);
        wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0);
        wlx_scroll_panel_begin(&ctx, 600);
        wlx_label(&ctx, "rows");
        wlx_scroll_panel_end(&ctx);
        wlx_overlay_begin(&ctx, 1, ((WLX_Rect){ 50, 50, 150, 150 }));
        wlx_label(&ctx, "popup");
        wlx_overlay_end(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
    }
    ASSERT_FALSE(mock_claims_last().wheel_up);  // the popup is under the pointer
    ASSERT_FALSE(mock_claims_last().wheel_down);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// The keyboard away
// ============================================================================

TEST(keyboard_away_drops_the_ring_and_releases_the_field) {
    IC t;
    ic_init(&t, 3, IC_BUTTON, IC_FIELD, IC_BUTTON, 0);
    ic_frame(&t);
    ic_tab(&t); ic_tab(&t);
    ASSERT_EQ_INT(1, ic_ring(&t));
    ASSERT_TRUE(t.r[1].focused);
    t.in.keyboard_away = true;
    ic_frame(&t);
    ASSERT_EQ_INT(-1, ic_ring(&t));
    ASSERT_FALSE(t.r[1].focused);
    ASSERT_EQ_INT(1, t.lost[1]);
    ic_frames(&t, 3);
    ASSERT_EQ_INT(1, t.lost[1]);                // the loss is reported once
    ASSERT_EQ_INT(-1, ic_ring(&t));
    t.in.keyboard_away = false;
    ic_frames(&t, 2);
    ASSERT_EQ_INT(-1, ic_ring(&t));             // nothing comes back by itself
    ASSERT_FALSE(t.r[1].focused);
    ic_tab(&t);                                 // a Tab enters at the first stop
    ASSERT_EQ_INT(0, ic_ring(&t));
    wlx_context_destroy(&t.ctx);
}

TEST(keyboard_away_releases_the_editor) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    char buf[64];
    memcpy(buf, "ab", 3);
    size_t len = 2;
    ic_editor_frame(&ctx, buf, sizeof(buf), &len, 300, 290, false, WLX_KEY_NONE);
    bool focused = ic_editor_frame(&ctx, buf, sizeof(buf), &len, 200, 150, true, WLX_KEY_NONE);
    focused = ic_editor_frame(&ctx, buf, sizeof(buf), &len, 200, 150, false, WLX_KEY_NONE);
    ASSERT_TRUE(focused);
    WLX_Id editor = ctx.interaction.active_id;
    ASSERT_TRUE(editor != 0);
    focused = ic_editor_frame_away(&ctx, buf, sizeof(buf), &len, 200, 150, false, WLX_KEY_NONE, true);
    ASSERT_FALSE(focused);
    ASSERT_EQ_ID(0, ctx.interaction.active_id);
    // Typing while away reaches nothing (a platform sends none, but the core
    // holds no field to take it either).
    focused = ic_editor_frame_away(&ctx, buf, sizeof(buf), &len, 200, 150, false, WLX_KEY_TAB, true);
    ASSERT_FALSE(focused);
    ASSERT_EQ_INT(2, (long)len);
    wlx_context_destroy(&ctx);
}

TEST(keyboard_away_leaves_a_held_press_alone) {
    IC t;
    ic_init(&t, 2, IC_BUTTON, IC_DRAG, 0, 0);
    ic_frame(&t);
    t.in.mouse_x = 50; t.in.mouse_y = 60 + 20;
    t.in.mouse_down = t.in.mouse_clicked = true;
    ic_frame(&t);
    WLX_Id drag = t.r[1].id;
    ASSERT_EQ_ID(drag, t.ctx.interaction.active_id);
    t.in.keyboard_away = true;
    ic_frames(&t, 2);
    ASSERT_EQ_ID(drag, t.ctx.interaction.active_id);   // the press is the pointer's
    t.in.mouse_down = false;
    ic_frames(&t, 2);
    ASSERT_EQ_ID(0, t.ctx.interaction.active_id);
    wlx_context_destroy(&t.ctx);
}

TEST(keyboard_away_request_waits_for_the_keyboard) {
    IC t;
    ic_init(&t, 2, IC_BUTTON, IC_FIELD, 0, 0);
    ic_frame(&t);
    t.in.keyboard_away = true;
    t.ask[1] = true;
    ic_frames(&t, 4);
    ASSERT_FALSE(t.r[1].focused);
    ASSERT_EQ_INT(0, t.got[1]);
    ASSERT_TRUE(t.ctx.interaction.focus_request_id != 0);
    ASSERT_TRUE(wlx_frame_delay(&t.ctx) < 0.0f);   // the wait asks for no frames
    t.in.keyboard_away = false;
    ic_frame(&t);
    ASSERT_TRUE(t.r[1].focused);
    ASSERT_EQ_INT(1, t.got[1]);
    wlx_context_destroy(&t.ctx);

    // The keyboard coming back with a press: the press decides, and the
    // waiting request is dropped.
    ic_init(&t, 2, IC_BUTTON, IC_FIELD, 0, 0);
    ic_frame(&t);
    t.in.keyboard_away = true;
    t.ask[1] = true;
    ic_frames(&t, 2);
    t.in.keyboard_away = false;
    t.in.mouse_x = 300; t.in.mouse_y = 290;     // a press on empty ground
    t.in.mouse_down = t.in.mouse_clicked = true;
    ic_frame(&t);
    t.in.mouse_down = false;
    ic_frames(&t, 2);
    ASSERT_FALSE(t.r[1].focused);
    ASSERT_EQ_INT(0, t.got[1]);
    ASSERT_TRUE(t.ctx.interaction.focus_request_id == 0);
    wlx_context_destroy(&t.ctx);
}

TEST(keyboard_away_change_is_a_changed_frame) {
    IC t;
    ic_init(&t, 1, IC_BUTTON, 0, 0, 0);
    ic_frames(&t, 4);
    ASSERT_TRUE(wlx_frame_delay(&t.ctx) < 0.0f);   // at rest
    t.in.keyboard_away = true;
    ic_frame(&t);
    ASSERT_TRUE(wlx_frame_delay(&t.ctx) == 0.0f);  // the change asks for the next frame
    ic_frames(&t, 2);
    ASSERT_TRUE(wlx_frame_delay(&t.ctx) < 0.0f);   // held, it settles
    wlx_context_destroy(&t.ctx);
}

// ============================================================================
// Runner
// ============================================================================

SUITE(input_claims) {
    RUN_TEST(claims_tab_ring_of_three_leaves_past_its_ends);
    RUN_TEST(claims_tab_ring_of_one_leaves_both_ways);
    RUN_TEST(claims_tab_no_stop_leaves);
    RUN_TEST(claims_tab_from_a_mouse_focused_field);
    RUN_TEST(claims_tab_dropped_stop_starts_over);
    RUN_TEST(claims_tab_request_keeps_the_tab);
    RUN_TEST(claims_tab_popup_ring_keeps_the_tab);
    RUN_TEST(claims_tab_goes_through_the_hidden_rows_of_a_list);
    RUN_TEST(claims_tab_editor_keeps_it_until_escape);
    RUN_TEST(claims_tab_composition_keeps_it);
    RUN_TEST(claims_tab_none_while_the_keyboard_is_away);
    RUN_TEST(claims_tab_held_press_keeps_a_tab_off_a_field);
    RUN_TEST(claims_pushed_only_on_change);
    RUN_TEST(claims_nothing_computed_without_the_callback);
    RUN_TEST(claims_wheel_scroll_panel_top_middle_end);
    RUN_TEST(claims_wheel_innermost_scrollable_decides);
    RUN_TEST(claims_wheel_textarea_inside_a_panel_decides);
    RUN_TEST(claims_wheel_editor_linear_and_shift);
    RUN_TEST(claims_wheel_editor_linear_end_stays_closed);
    RUN_TEST(claims_wheel_editor_wrapped_rows);
    RUN_TEST(claims_wheel_single_line_field_sideways);
    RUN_TEST(claims_wheel_layer_above_the_pointer_takes_nothing);
    RUN_TEST(keyboard_away_drops_the_ring_and_releases_the_field);
    RUN_TEST(keyboard_away_releases_the_editor);
    RUN_TEST(keyboard_away_leaves_a_held_press_alone);
    RUN_TEST(keyboard_away_request_waits_for_the_keyboard);
    RUN_TEST(keyboard_away_change_is_a_changed_frame);
}
