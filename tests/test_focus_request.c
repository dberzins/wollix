// test_focus_request.c - focus asked for from code (WLX_INTERACT_TAKE_FOCUS):
// the focus moves at the start of the frame after the one that asks, so the
// key that made the application ask is not read by the new holder; a flag left
// on asks once; the user comes first (a press drops the request, a press held
// on a widget makes it wait, its release frame included); both sides report the
// move once; a field gets its caret without the ring, anything else the ring.
// A random run checks the rules against a small model of them.
// Included from test_main.c (single TU build).
//
// The rules are tested on raw wlx_get_interaction queries with fixed rects and
// stable string ids, one below the other, in the test_tab_traversal.c style. The
// second half is the .take_focus and .out_focused options: that every widget
// passes them on, and a search bar over an editor, where what counts is which
// field the text reaches.

#define FRQ_FIELD  (WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS)
#define FRQ_BUTTON (WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD)
#define FRQ_SLIDER (WLX_INTERACT_HOVER | WLX_INTERACT_DRAG | WLX_INTERACT_KEYBOARD)
#define FRQ_N 5

typedef struct {
    WLX_Context ctx;
    uint32_t flags[FRQ_N];       // 0: no such widget
    bool off[FRQ_N], gone[FRQ_N]; // disabled, not queried
    bool ask[FRQ_N];             // for one frame
    bool hold[FRQ_N];            // the flag left on
    bool empty[FRQ_N];           // an empty hit zone
    WLX_Interaction r[FRQ_N];
    int got[FRQ_N], lost[FRQ_N], clicks[FRQ_N];
    WLX_Input_State in;         // the next frame's; keys and the press last one frame
} FRQ;

// Counts the debug build's warnings and keeps the last one.
typedef struct {
    int  calls;
    char file[16], msg[256];
} FRQ_Log;

static void frq_warned(const char *file, int line, const char *msg, void *user) {
    (void)line;
    FRQ_Log *log = (FRQ_Log *)user;
    log->calls++;
    snprintf(log->file, sizeof log->file, "%s", file != NULL ? file : "");
    snprintf(log->msg, sizeof log->msg, "%s", msg);
}

static void frq_init(FRQ *t, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    memset(t, 0, sizeof *t);
    test_ctx_init(&t->ctx, 400, 300);
    t->flags[0] = a; t->flags[1] = b; t->flags[2] = c; t->flags[3] = d;
    t->in.mouse_x = 390;
    t->in.mouse_y = 290;
    t->in.preedit_cursor = t->in.preedit_sel_len = -1;
}

static void frq_frame(FRQ *t) {
    static const char *const names[FRQ_N] = { "frq_a", "frq_b", "frq_c", "frq_d", "frq_e" };
    test_frame_begin_input(&t->ctx, &t->in);
    for (int i = 0; i < FRQ_N; i++) {
        t->r[i] = (WLX_Interaction){0};
        if (t->flags[i] == 0 || t->gone[i]) continue;
        WLX_Rect rect = { 0, (float)(i * 60), t->empty[i] ? 0.0f : 100.0f, 40 };
        uint32_t ask = (t->ask[i] || t->hold[i]) ? (uint32_t)WLX_INTERACT_TAKE_FOCUS : 0u;
        t->r[i] = wlx_get_interaction_for(&t->ctx, rect, t->flags[i] | ask, t->off[i], names[i], 1);
        t->got[i] += t->r[i].just_focused;
        t->lost[i] += t->r[i].just_unfocused;
        t->clicks[i] += t->r[i].clicked;
    }
    test_frame_end(&t->ctx);
    memset(t->ask, 0, sizeof t->ask);
    memset(t->in.keys_pressed, 0, sizeof t->in.keys_pressed);
    t->in.mouse_clicked = false;
}

static void frq_frames(FRQ *t, int n) { while (n-- > 0) frq_frame(t); }

static void frq_point(FRQ *t, int i) { t->in.mouse_x = 50; t->in.mouse_y = i * 60 + 20; }
static void frq_press(FRQ *t, int i) { frq_point(t, i); t->in.mouse_down = t->in.mouse_clicked = true; }
static void frq_release(FRQ *t) { t->in.mouse_down = false; }
static void frq_key(FRQ *t, WLX_Key_Code key) { t->in.keys_pressed[key] = true; }

// The widget that can be typed in, and the one with the ring; -1 for none.
static int frq_typing(const FRQ *t) {
    int at = -1;
    for (int i = 0; i < FRQ_N; i++) if (t->r[i].focused) at = at < 0 ? i : FRQ_N;
    return at;
}
static int frq_ring(FRQ *t) {
    WLX_Id id = wlx_focused_id(&t->ctx);
    for (int i = 0; id != 0 && i < FRQ_N; i++) if (t->r[i].id == id) return i;
    return id == 0 ? -1 : FRQ_N;
}

// A click on widget i: the press, the release, and one quiet frame.
static void frq_click(FRQ *t, int i) {
    frq_press(t, i);
    frq_frame(t);
    frq_release(t);
    frq_frames(t, 2);
}

// ============================================================================
// When the focus moves
// ============================================================================

TEST(focus_request_moves_in_the_next_frame) {
    FRQ t;
    frq_init(&t, FRQ_FIELD, FRQ_FIELD, 0, 0);
    frq_click(&t, 0);
    ASSERT_EQ_INT(0, frq_typing(&t));
    t.ask[1] = true;
    frq_frame(&t);
    ASSERT_EQ_INT(0, frq_typing(&t));            // the asking frame is still the old holder's
    ASSERT_TRUE(wlx_frame_delay(&t.ctx) == 0.0f);
    frq_frame(&t);
    ASSERT_EQ_INT(1, frq_typing(&t));
    ASSERT_TRUE(t.r[1].just_focused);
    ASSERT_TRUE(t.r[0].just_unfocused);
    frq_frames(&t, 3);
    ASSERT_EQ_INT(1, frq_typing(&t));
    ASSERT_TRUE(wlx_frame_delay(&t.ctx) < 0.0f); // and nothing keeps the loop awake
    wlx_context_destroy(&t.ctx);
}

// The old holder reports the loss once, whether its query runs before the new
// holder's or after it, and the two are never focused together.
TEST(focus_request_old_holder_reports_the_loss_once) {
    for (int from = 0; from < 2; from++) {
        FRQ t;
        frq_init(&t, FRQ_FIELD, FRQ_FIELD, 0, 0);
        frq_click(&t, from);
        int got = t.got[1 - from];
        t.ask[1 - from] = true;
        for (int f = 0; f < 4; f++) {
            frq_frame(&t);
            ASSERT_TRUE(frq_typing(&t) < FRQ_N);
        }
        ASSERT_EQ_INT(1 - from, frq_typing(&t));
        ASSERT_EQ_INT(1, t.lost[from]);
        ASSERT_EQ_INT(got + 1, t.got[1 - from]);
        wlx_context_destroy(&t.ctx);
    }
}

// The key that made the application ask belongs to that frame: a field does not
// lose the focus to it, a button is not pressed by it, held down and repeating
// after that or not.
TEST(focus_request_does_not_hand_on_the_key_that_asked) {
    static const WLX_Key_Code keys[] = { WLX_KEY_ESCAPE, WLX_KEY_ENTER, WLX_KEY_SPACE, WLX_KEY_TAB };
    static const uint32_t kinds[] = { FRQ_FIELD, FRQ_BUTTON };
    for (int k = 0; k < 4; k++) {
        for (int kind = 0; kind < 2; kind++) {
            FRQ t;
            frq_init(&t, FRQ_FIELD, kinds[kind], 0, 0);
            frq_click(&t, 0);
            t.in.keys_down[keys[k]] = true;
            frq_key(&t, keys[k]);
            t.ask[1] = true;
            frq_frame(&t);
            frq_frames(&t, 3);
            ASSERT_EQ_INT(kind == 0 ? 1 : -1, frq_typing(&t));
            if (kind == 1) ASSERT_EQ_INT(1, frq_ring(&t));
            ASSERT_EQ_INT(0, t.clicks[1]);
            if (keys[k] != WLX_KEY_TAB) {          // a held Tab walks the ring, as ever
                t.in.keys_repeated[keys[k]] = true;
                frq_frames(&t, 3);
                ASSERT_EQ_INT(kind == 0 ? 1 : -1, frq_typing(&t));
                ASSERT_EQ_INT(0, t.clicks[1]);
            }
            wlx_context_destroy(&t.ctx);
        }
    }
}

// ============================================================================
// Who can ask, and how often
// ============================================================================

TEST(focus_request_needs_a_widget_that_can_hold_the_focus) {
    static const uint32_t kinds[] = {
        WLX_INTERACT_HOVER,
        WLX_INTERACT_HOVER | WLX_INTERACT_CLICK,
        WLX_INTERACT_HOVER | WLX_INTERACT_DRAG,
        WLX_INTERACT_HOVER | WLX_INTERACT_KEYBOARD,
        FRQ_BUTTON | WLX_INTERACT_TAB_SKIP,
        FRQ_FIELD | WLX_INTERACT_TAB_SKIP,
    };
    for (size_t k = 0; k < sizeof kinds / sizeof kinds[0]; k++) {
        FRQ t;
        frq_init(&t, FRQ_FIELD, kinds[k], 0, 0);
#ifdef WLX_DEBUG
        FRQ_Log log = {0};
        wlx_set_debug_warn_handler(&t.ctx, frq_warned, &log);
#endif
        frq_click(&t, 0);
        t.hold[1] = true;
        frq_frames(&t, 4);
        ASSERT_EQ_INT(0, frq_typing(&t));
        ASSERT_EQ_INT(-1, frq_ring(&t));
        ASSERT_EQ_INT(0, t.lost[0]);
#ifdef WLX_DEBUG
        ASSERT_EQ_INT(1, log.calls);              // said once, at the asking site
        ASSERT_TRUE(strstr(log.msg, "WLX_INTERACT_TAKE_FOCUS is ignored") != NULL);
        ASSERT_EQ_STR("frq_b", log.file);
#endif
        wlx_context_destroy(&t.ctx);
    }
}

// A field, a button and a slider each take the focus, and no warning is said.
TEST(focus_request_reaches_every_kind_of_holder) {
    static const uint32_t kinds[] = { FRQ_FIELD, FRQ_BUTTON, FRQ_SLIDER };
    for (int k = 0; k < 3; k++) {
        FRQ t;
        frq_init(&t, FRQ_FIELD, kinds[k], 0, 0);
#ifdef WLX_DEBUG
        FRQ_Log log = {0};
        wlx_set_debug_warn_handler(&t.ctx, frq_warned, &log);
#endif
        frq_click(&t, 0);
        t.ask[1] = true;
        frq_frames(&t, 2);
        ASSERT_EQ_INT(k == 0 ? 1 : -1, frq_typing(&t));
        ASSERT_EQ_INT(k == 0 ? -1 : 1, frq_ring(&t));
        ASSERT_EQ_INT(1, t.lost[0]);
#ifdef WLX_DEBUG
        ASSERT_EQ_INT(0, log.calls);
#endif
        wlx_context_destroy(&t.ctx);
    }
}

TEST(focus_request_flag_left_on_asks_once) {
    FRQ t;
    frq_init(&t, FRQ_FIELD, FRQ_FIELD, 0, 0);
    frq_frame(&t);
    t.hold[1] = true;
    frq_frames(&t, 4);
    ASSERT_EQ_INT(1, frq_typing(&t));
    frq_click(&t, 0);                             // the user leaves and stays away
    frq_frames(&t, 4);
    ASSERT_EQ_INT(0, frq_typing(&t));
    ASSERT_EQ_INT(1, t.got[1]);
    t.hold[1] = false;                           // off for one frame, on again: a new request
    frq_frame(&t);
    t.hold[1] = true;
    frq_frames(&t, 2);
    ASSERT_EQ_INT(1, frq_typing(&t));
    wlx_context_destroy(&t.ctx);
}

// The flag always on means "focus this when it appears": in a context's first
// frame, when it comes back, and when it is enabled.
TEST(focus_request_flag_always_on_follows_the_widget) {
    FRQ t;
    frq_init(&t, FRQ_FIELD, FRQ_FIELD, 0, 0);
    t.hold[1] = true;
    frq_frames(&t, 2);
    ASSERT_EQ_INT(1, frq_typing(&t));
    t.gone[1] = true;
    frq_frames(&t, 2);
    frq_click(&t, 0);
    t.gone[1] = false;
    frq_frames(&t, 2);
    ASSERT_EQ_INT(1, frq_typing(&t));
    t.off[1] = true;
    frq_frames(&t, 2);
    frq_click(&t, 0);
    ASSERT_EQ_INT(0, frq_typing(&t));             // a disabled widget does not ask
    t.off[1] = false;
    frq_frames(&t, 2);
    ASSERT_EQ_INT(1, frq_typing(&t));
    wlx_context_destroy(&t.ctx);
}

// The widget is its id: the same call with another id on the stack is another
// widget, and the flag left on is that one's own request.
TEST(focus_request_follows_the_id) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    WLX_Interaction r = {0};
    WLX_Id first = 0;
    for (int f = 0; f < 6; f++) {
        test_frame_begin(&ctx, 390, 290, false, false);
        wlx_push_id(&ctx, f < 3 ? 1 : 2);
        r = wlx_get_interaction_for(&ctx, (WLX_Rect){ 0, 0, 100, 40 },
            FRQ_FIELD | WLX_INTERACT_TAKE_FOCUS, false, "frq_row", 1);
        wlx_pop_id(&ctx);
        test_frame_end(&ctx);
        if (f == 2) { ASSERT_TRUE(r.focused); first = r.id; }
        if (f == 3) ASSERT_FALSE(r.focused);
    }
    ASSERT_TRUE(r.id != first);
    ASSERT_TRUE(r.focused);
    wlx_context_destroy(&ctx);
}

// Asking for what it has leaves a widget alone: no edges, no ring where none
// was, and the ring stays where one was.
TEST(focus_request_by_the_holder_changes_nothing) {
    FRQ t;
    frq_init(&t, FRQ_FIELD, FRQ_BUTTON, 0, 0);
    frq_click(&t, 0);
    int got = t.got[0];
    t.ask[0] = true;
    for (int f = 0; f < 3; f++) {
        frq_frame(&t);
        ASSERT_EQ_INT(0, frq_typing(&t));
        ASSERT_EQ_INT(-1, frq_ring(&t));
    }
    ASSERT_EQ_INT(got, t.got[0]);
    ASSERT_EQ_INT(0, t.lost[0]);
    t.ask[1] = true;
    frq_frames(&t, 2);
    t.ask[1] = true;
    for (int f = 0; f < 3; f++) {
        frq_frame(&t);
        ASSERT_EQ_INT(1, frq_ring(&t));
    }
    wlx_context_destroy(&t.ctx);
}

// ============================================================================
// The user comes first
// ============================================================================

TEST(focus_request_latest_wins) {
    FRQ t;
    frq_init(&t, FRQ_FIELD, FRQ_FIELD, FRQ_FIELD, 0);
    frq_frame(&t);
    t.ask[0] = t.ask[1] = true;
    frq_frames(&t, 3);
    ASSERT_EQ_INT(1, frq_typing(&t));
    ASSERT_EQ_INT(0, t.got[0]);
    wlx_context_destroy(&t.ctx);
}

// A press in the frame where the focus would move decides the focus, on a
// widget and on nothing, and the request does not come back later.
TEST(focus_request_is_dropped_by_a_press) {
    for (int on_widget = 0; on_widget < 2; on_widget++) {
        FRQ t;
        frq_init(&t, FRQ_FIELD, FRQ_FIELD, FRQ_FIELD, 0);
        frq_click(&t, 0);
        t.ask[1] = true;
        frq_frame(&t);
        frq_press(&t, on_widget ? 2 : 3);         // nothing is drawn at 3
        frq_frame(&t);
        ASSERT_EQ_INT(on_widget ? 2 : -1, frq_typing(&t));
        frq_release(&t);
        frq_frames(&t, 4);
        ASSERT_EQ_INT(on_widget ? 2 : -1, frq_typing(&t));
        ASSERT_EQ_INT(0, t.got[1]);
        ASSERT_EQ_INT(1, t.lost[0]);
        wlx_context_destroy(&t.ctx);
    }
}

// A press held on a widget finishes first: a slider's drag, a button going
// down, a selection in a field. The focus moves in the frame after the release,
// the flag long off by then, and no frame is asked for while it waits.
TEST(focus_request_waits_for_a_held_press) {
    static const uint32_t kinds[] = { FRQ_SLIDER, FRQ_BUTTON, FRQ_FIELD };
    for (int k = 0; k < 3; k++) {
        FRQ t;
        frq_init(&t, kinds[k], FRQ_FIELD, 0, 0);
        frq_frame(&t);
        frq_press(&t, 0);
        frq_frame(&t);
        t.ask[1] = true;
        frq_frame(&t);
        for (int f = 0; f < 4; f++) {
            frq_frame(&t);
            ASSERT_TRUE(t.r[0].active);
            ASSERT_FALSE(t.r[1].focused);
            ASSERT_TRUE(wlx_frame_delay(&t.ctx) < 0.0f);
        }
        frq_release(&t);
        frq_frame(&t);                            // the release is still the widget's
        ASSERT_FALSE(t.r[1].focused);
        ASSERT_EQ_INT(k == 1 ? 1 : 0, t.clicks[0]);
        ASSERT_EQ_INT(0, t.lost[0]);
        ASSERT_TRUE(wlx_frame_delay(&t.ctx) == 0.0f);
        frq_frame(&t);
        ASSERT_EQ_INT(1, frq_typing(&t));
        ASSERT_EQ_INT(k == 2 ? 1 : 0, t.lost[0]);
        wlx_context_destroy(&t.ctx);
    }
}

// A press that began in a context's first frame, when no press owner can be told
// yet, is waited for like any other: a drag, a button, a selection. So is one in
// the frame after a frame that queried nothing.
TEST(focus_request_waits_for_a_press_from_the_first_frame) {
    static const uint32_t kinds[] = { FRQ_SLIDER, FRQ_BUTTON, FRQ_FIELD };
    for (int later = 0; later < 2; later++) {
        for (int k = 0; k < 3; k++) {
            FRQ t;
            frq_init(&t, kinds[k], FRQ_FIELD, 0, 0);
            if (later) {
                frq_frame(&t);
                t.gone[0] = t.gone[1] = true;
                frq_frame(&t);
                t.gone[0] = t.gone[1] = false;
            }
            frq_press(&t, 0);
            frq_frame(&t);
            t.ask[1] = true;
            frq_frames(&t, 3);
            ASSERT_TRUE(t.r[0].active);
            ASSERT_FALSE(t.r[1].focused);
            frq_release(&t);
            frq_frame(&t);
            ASSERT_FALSE(t.r[1].focused);
            frq_frame(&t);
            ASSERT_EQ_INT(1, frq_typing(&t));
            wlx_context_destroy(&t.ctx);
        }
    }
}

// An input handler may report a press and its release in one frame: clicked, not
// down. The button is pressed and asks, and the next frame still counts the press
// as held. The loop must not rest with the request left behind.
TEST(focus_request_after_a_click_within_one_frame) {
    for (int by_button = 0; by_button < 2; by_button++) {
        FRQ t;
        frq_init(&t, FRQ_BUTTON, FRQ_FIELD, 0, 0);
        frq_frames(&t, 3);
        frq_press(&t, 0);
        frq_release(&t);
        t.ask[1] = !by_button;
        frq_frame(&t);
        ASSERT_EQ_INT(1, t.clicks[0]);
        if (by_button) {                         // the application sets its flag after the field's call
            t.ask[1] = true;
            frq_frame(&t);
        }
        int frames = 0;
        while (wlx_frame_delay(&t.ctx) == 0.0f && frames++ < 10) frq_frame(&t);
        ASSERT_EQ_INT(1, frq_typing(&t));
        ASSERT_TRUE(frames < 10);
        wlx_context_destroy(&t.ctx);
    }
}

// The right button does not take part in the focus: pressed in the frame of the
// move, or held, it leaves the request alone.
TEST(focus_request_ignores_the_right_button) {
    FRQ t;
    frq_init(&t, FRQ_FIELD, FRQ_FIELD, 0, 0);
    frq_click(&t, 0);
    t.ask[1] = true;
    frq_frame(&t);
    t.in.mouse_right_down = t.in.mouse_right_clicked = true;
    frq_frame(&t);
    ASSERT_EQ_INT(1, frq_typing(&t));
    t.in.mouse_right_clicked = false;
    t.ask[0] = true;
    frq_frames(&t, 2);
    ASSERT_EQ_INT(0, frq_typing(&t));
    wlx_context_destroy(&t.ctx);
}

// While one waits, a later one takes its place.
TEST(focus_request_waiting_is_replaced_by_a_later_one) {
    FRQ t;
    frq_init(&t, FRQ_FIELD, FRQ_FIELD, FRQ_SLIDER, 0);
    frq_frame(&t);
    frq_press(&t, 2);
    frq_frame(&t);
    t.ask[1] = true;
    frq_frame(&t);
    t.ask[0] = true;
    frq_frames(&t, 2);
    frq_release(&t);
    frq_frames(&t, 3);
    ASSERT_EQ_INT(0, frq_typing(&t));
    ASSERT_EQ_INT(0, t.got[1]);
    wlx_context_destroy(&t.ctx);
}

// A widget that leaves or is disabled while its request waits has lost it, also
// when it is back before the release.
TEST(focus_request_waiting_is_dropped_with_its_widget) {
    for (int disabled = 0; disabled < 2; disabled++) {
        FRQ t;
        frq_init(&t, FRQ_SLIDER, FRQ_FIELD, 0, 0);
        frq_frame(&t);
        frq_press(&t, 0);
        frq_frame(&t);
        t.ask[1] = true;
        frq_frame(&t);
        (disabled ? t.off : t.gone)[1] = true;
        frq_frame(&t);
        (disabled ? t.off : t.gone)[1] = false;
        frq_frames(&t, 2);
        frq_release(&t);
        frq_frames(&t, 3);
        ASSERT_EQ_INT(-1, frq_typing(&t));
        wlx_context_destroy(&t.ctx);
    }
}

// A waiting request does not hold Tab back: the ring moves during the drag, and
// the focus still goes to the asker after it.
TEST(focus_request_waiting_leaves_tab_alone) {
    FRQ t;
    frq_init(&t, FRQ_SLIDER, FRQ_BUTTON, FRQ_FIELD, 0);
    frq_frame(&t);
    frq_press(&t, 0);
    frq_frame(&t);
    t.ask[2] = true;
    frq_frames(&t, 2);
    frq_key(&t, WLX_KEY_TAB);
    frq_frame(&t);
    ASSERT_EQ_INT(1, frq_ring(&t));
    ASSERT_TRUE(t.r[0].active);
    frq_release(&t);
    frq_frames(&t, 2);
    ASSERT_EQ_INT(2, frq_typing(&t));
    ASSERT_EQ_INT(2, frq_ring(&t));
    wlx_context_destroy(&t.ctx);
}

// Keys pressed in the frame where the focus moves are the new holder's, as with
// Tab; a Tab is dropped: it neither walks on nor is left for the holder to type.
TEST(focus_request_keys_in_the_frame_of_the_move) {
    for (int kind = 0; kind < 2; kind++) {
        for (int k = 0; k < 3; k++) {
            static const WLX_Key_Code keys[] = { WLX_KEY_ESCAPE, WLX_KEY_ENTER, WLX_KEY_TAB };
            FRQ t;
            frq_init(&t, FRQ_FIELD, kind == 0 ? FRQ_FIELD : FRQ_BUTTON, FRQ_FIELD, 0);
            frq_click(&t, 0);
            t.ask[1] = true;
            frq_frame(&t);
            frq_key(&t, keys[k]);
            frq_frame(&t);
            if (kind == 0) {
                ASSERT_EQ_INT(keys[k] == WLX_KEY_TAB ? 1 : -1, frq_typing(&t));
                ASSERT_EQ_INT(1, t.got[1]);
            } else {
                ASSERT_EQ_INT(1, frq_ring(&t));
                ASSERT_EQ_INT(keys[k] == WLX_KEY_ENTER ? 1 : 0, t.clicks[1]);
            }
            ASSERT_EQ_INT(1, t.lost[0]);
            ASSERT_EQ_INT(0, t.got[2]);
            if (keys[k] == WLX_KEY_TAB) ASSERT_TRUE(t.ctx.interaction.tab_consumed);
            wlx_context_destroy(&t.ctx);
        }
    }
}

// The core cannot know before the widgets run that the asker is missing or
// disabled in the frame of the move: the old holder has let go, and nobody has
// the focus, as when Tab meets such a widget.
TEST(focus_request_widget_missing_in_the_frame_of_the_move) {
    for (int disabled = 0; disabled < 2; disabled++) {
        FRQ t;
        frq_init(&t, FRQ_FIELD, FRQ_FIELD, 0, 0);
        frq_click(&t, 0);
        t.ask[1] = true;
        frq_frame(&t);
        (disabled ? t.off : t.gone)[1] = true;
        frq_frame(&t);
        (disabled ? t.off : t.gone)[1] = false;
        frq_frames(&t, 3);
        ASSERT_EQ_INT(-1, frq_typing(&t));
        ASSERT_EQ_INT(-1, frq_ring(&t));
        ASSERT_EQ_INT(1, t.lost[0]);
        wlx_context_destroy(&t.ctx);
    }
}

// One press of Enter or Space presses one widget: the one the focus moved to in
// this frame, else the one with the ring, else the one under the pointer. The
// pointer rests on a button above or below, where the user clicked to get here.
TEST(focus_request_enter_presses_one_widget) {
    static const WLX_Key_Code keys[] = { WLX_KEY_ENTER, WLX_KEY_SPACE };
    for (int k = 0; k < 2; k++) {
        for (int under = 0; under < 3; under += 2) {
            for (int wait = 1; wait < 4; wait += 2) {      // 1: in the frame of the move
                FRQ t;
                frq_init(&t, FRQ_BUTTON, FRQ_BUTTON, FRQ_BUTTON, 0);
                frq_click(&t, under);
                ASSERT_EQ_INT(1, t.clicks[under]);
                t.ask[1] = true;
                frq_frames(&t, wait);
                frq_key(&t, keys[k]);
                frq_frame(&t);
                ASSERT_EQ_INT(1, t.clicks[1]);
                ASSERT_EQ_INT(1, t.clicks[under]);
                frq_press(&t, under);                     // a press drops the ring:
                frq_frame(&t);
                frq_release(&t);
                frq_frame(&t);
                ASSERT_EQ_INT(2, t.clicks[under]);
                frq_key(&t, keys[k]);                     // the pointer's button has the keys again
                frq_frame(&t);
                ASSERT_EQ_INT(3, t.clicks[under]);
                ASSERT_EQ_INT(1, t.clicks[1]);
                wlx_context_destroy(&t.ctx);
            }
        }
    }
}

// A field that gets the focus has no ring, and the key of the frame of the move
// is still its own: the button under the pointer is not pressed by it.
TEST(focus_request_key_of_the_move_is_the_fields) {
    static const WLX_Key_Code keys[] = { WLX_KEY_ENTER, WLX_KEY_SPACE };
    for (int k = 0; k < 2; k++) {
        for (int under = 0; under < 3; under += 2) {
            FRQ t;
            frq_init(&t, FRQ_BUTTON, FRQ_FIELD, FRQ_BUTTON, 0);
            frq_click(&t, under);
            t.ask[1] = true;
            frq_frame(&t);
            frq_key(&t, keys[k]);
            frq_frame(&t);
            ASSERT_EQ_INT(1, t.got[1]);
            ASSERT_EQ_INT(1, t.clicks[under]);
            wlx_context_destroy(&t.ctx);
        }
    }
}

// ============================================================================
// What shows, and from where a widget can ask
// ============================================================================

// A field takes the ring along only when it is showing; a button always has it.
TEST(focus_request_ring) {
    FRQ t;
    frq_init(&t, FRQ_BUTTON, FRQ_FIELD, FRQ_BUTTON, 0);
    frq_frame(&t);
    t.ask[1] = true;
    frq_frames(&t, 2);
    ASSERT_EQ_INT(1, frq_typing(&t));
    ASSERT_EQ_INT(-1, frq_ring(&t));
    t.ask[2] = true;                             // from the field to a button
    frq_frames(&t, 2);
    ASSERT_EQ_INT(-1, frq_typing(&t));
    ASSERT_EQ_INT(2, frq_ring(&t));
    t.ask[1] = true;                             // the ring shows, so it moves along
    frq_frames(&t, 2);
    ASSERT_EQ_INT(1, frq_typing(&t));
    ASSERT_EQ_INT(1, frq_ring(&t));
    frq_key(&t, WLX_KEY_TAB);                     // and Tab goes on from there
    frq_frame(&t);
    ASSERT_EQ_INT(2, frq_ring(&t));
    wlx_context_destroy(&t.ctx);
}

// The ring's holder may leave in the frame that asks: Escape closes the search
// field and asks for the editor. A ring that was showing then shows there again;
// after a press it does not.
TEST(focus_request_ring_survives_its_holder) {
    for (int mouse = 0; mouse < 2; mouse++) {
        FRQ t;
        frq_init(&t, FRQ_BUTTON, FRQ_FIELD, FRQ_FIELD, 0);
        frq_frame(&t);
        if (mouse) {
            frq_click(&t, 1);
        } else {
            frq_key(&t, WLX_KEY_TAB);
            frq_frame(&t);
            t.ask[1] = true;
            frq_frames(&t, 2);
            ASSERT_EQ_INT(1, frq_ring(&t));
        }
        t.gone[1] = true;
        t.ask[2] = true;
        frq_frames(&t, 3);
        ASSERT_EQ_INT(2, frq_typing(&t));
        ASSERT_EQ_INT(mouse ? -1 : 2, frq_ring(&t));
        wlx_context_destroy(&t.ctx);
    }
}

// Tab skips a widget with an empty hit zone; a request reaches it.
TEST(focus_request_reaches_a_widget_out_of_view) {
    FRQ t;
    frq_init(&t, FRQ_FIELD, FRQ_FIELD, 0, 0);
    t.empty[1] = true;
    frq_click(&t, 0);
    t.ask[1] = true;
    frq_frames(&t, 2);
    ASSERT_EQ_INT(1, frq_typing(&t));
    wlx_context_destroy(&t.ctx);
}

// With an overlay open Tab stays inside it; a request goes to the base layer.
TEST(focus_request_reaches_below_an_overlay) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    WLX_Interaction base = {0}, over = {0};
    for (int f = 0; f < 4; f++) {
        test_frame_begin(&ctx, 390, 290, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        base = wlx_get_interaction_impl(&ctx, ((WLX_Rect){ 0, 0, 100, 40 }),
            FRQ_FIELD | (f == 1 ? (uint32_t)WLX_INTERACT_TAKE_FOCUS : 0u), "frq_base", 1);
        wlx_overlay_begin(&ctx, 1, ((WLX_Rect){ 150, 0, 100, 100 }));
        over = wlx_get_interaction_impl(&ctx, ((WLX_Rect){ 150, 0, 100, 40 }), FRQ_FIELD, "frq_over", 1);
        wlx_overlay_end(&ctx);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
    }
    ASSERT_TRUE(base.focused);
    ASSERT_FALSE(over.focused);
    wlx_context_destroy(&ctx);
}

// ============================================================================
// A random run against a model
// ============================================================================

static uint32_t frq_rand(uint32_t *s) {
    *s = *s * 1664525u + 1013904223u;
    return *s >> 8;
}

// Random presses, drags, keys, Tabs and requests over two fields, two buttons and
// a slider; all but the first come, go and are disabled (a frame that queries
// nothing would leave the next one nobody to give a press to). The model is the request alone: who
// asked last, and whether a press is held on a widget. From it follows in which
// frame the focus has to move, and that in any other frame without a press or a
// Tab no widget may gain it. Enter and Space press one widget at most: the one
// with the ring when it shows, and none when the focus moves to a field.
TEST(focus_request_random_run) {
    int moves = 0, waits = 0, presses = 0, keyed = 0;
    for (uint32_t seed = 1; seed <= 12; seed++) {
        FRQ t;
        frq_init(&t, FRQ_FIELD, FRQ_SLIDER, FRQ_BUTTON, FRQ_FIELD);
        t.flags[4] = FRQ_BUTTON;
        uint32_t s = seed * 7919u;
        frq_frames(&t, 2);
        int asked = -1;                          // the model: the request, and the press
        bool held = false, was_asking[FRQ_N] = {0}, was_here[FRQ_N], was_typing[FRQ_N] = {0};
        for (int i = 0; i < FRQ_N; i++) was_here[i] = true;
        for (int f = 0; f < 4000; f++) {
            bool was_down = t.in.mouse_down;
            bool press = !was_down && frq_rand(&s) % 12 == 0;
            int target = (int)(frq_rand(&s) % 6);  // 5: below them all
            if (press) frq_press(&t, target);
            else if (t.in.mouse_down && frq_rand(&s) % 5 == 0) frq_release(&t);
            bool let_go = was_down && !t.in.mouse_down;   // a click in this frame is the pointer's
            uint32_t key = frq_rand(&s) % 40;
            bool tab = key == 0, blur = key == 1 || key == 2, pushes = key == 2 || key == 3;
            if (tab) frq_key(&t, WLX_KEY_TAB);
            if (key == 1) frq_key(&t, WLX_KEY_ESCAPE);
            if (key == 2) frq_key(&t, WLX_KEY_ENTER);
            if (key == 3) frq_key(&t, WLX_KEY_SPACE);
            for (int i = 0; i < FRQ_N; i++) {
                if (i > 0 && frq_rand(&s) % 60 == 0) t.off[i] = !t.off[i];
                if (i > 0 && frq_rand(&s) % 60 == 0) t.gone[i] = !t.gone[i];
                if (frq_rand(&s) % 40 == 0) t.hold[i] = !t.hold[i];
            }

            // What this frame has to do.
            bool was_held = held;
            if (press) held = target < FRQ_N && was_here[target];
            else if (!t.in.mouse_down) held = false;
            if (asked >= 0 && (press || !was_here[asked])) asked = -1;
            int move = asked >= 0 && !was_held ? asked : -1;
            if (asked >= 0 && was_held) waits++;
            if (move >= 0) asked = -1;

            int got[FRQ_N], lost[FRQ_N], clicks[FRQ_N];
            memcpy(clicks, t.clicks, sizeof clicks);
            memcpy(got, t.got, sizeof got);
            memcpy(lost, t.lost, sizeof lost);
            WLX_Id ring_before = wlx_focused_id(&t.ctx);
            frq_frame(&t);
            moves += move >= 0;
            presses += press;

            ASSERT_TRUE(frq_typing(&t) < FRQ_N);
            for (int i = 0; i < FRQ_N; i++) {
                bool here = !t.off[i] && !t.gone[i];
                int up = t.got[i] - got[i], down = t.lost[i] - lost[i];
                ASSERT_TRUE(up <= 1 && down <= 1);
                if (here) ASSERT_EQ_INT((int)was_typing[i] + up - down, (int)t.r[i].focused);
                if (up > 0) ASSERT_TRUE(move == i || tab || (press && target == i));
                if (here && move == i) {
                    bool field = (t.flags[i] & WLX_INTERACT_FOCUS) != 0;
                    if (!field) ASSERT_EQ_INT(i, frq_ring(&t));
                    else if (blur) ASSERT_FALSE(t.r[i].focused);
                    else ASSERT_TRUE(t.r[i].focused);
                }
                was_typing[i] = t.r[i].focused;
            }
            WLX_Id ring = wlx_focused_id(&t.ctx);
            int clicked = 0;
            for (int i = 0; i < FRQ_N; i++) {
                if (t.clicks[i] == clicks[i]) continue;
                clicked += t.clicks[i] - clicks[i];
                if (pushes && !let_go && ring != 0) ASSERT_EQ_ID(ring, t.r[i].id);
            }
            if (!let_go) {
                ASSERT_TRUE(clicked <= (pushes ? 1 : 0));
                if (move >= 0 && (t.flags[move] & WLX_INTERACT_FOCUS) != 0) ASSERT_EQ_INT(0, clicked);
                keyed += clicked;
            }
            if (move < 0 && !tab) ASSERT_TRUE(ring == 0 || ring == ring_before);
            if (press) ASSERT_EQ_ID(0, ring);

            for (int i = 0; i < FRQ_N; i++) {
                bool here = !t.off[i] && !t.gone[i];
                if (here && t.hold[i] && !was_asking[i]) asked = i;
                was_asking[i] = here && t.hold[i];
                was_here[i] = here;
            }
        }
        wlx_context_destroy(&t.ctx);
    }
    ASSERT_TRUE(moves > 500);
    ASSERT_TRUE(waits > 500);
    ASSERT_TRUE(presses > 500);
    ASSERT_TRUE(keyed > 100);
}

// ============================================================================
// The option on the widgets
// ============================================================================

#include "option_structs.h"

typedef struct {
    bool on, open, focused;
    int radio, sel, hits;
    float v;
    char buf[64];
    size_t len;
} FRQ_Widget;

// Draw one widget of the named option struct, with .take_focus set or not; its
// .out_focused goes to w->focused.
// False when there is no case for it.
static bool frq_widget(WLX_Context *ctx, const char *kind, bool take, FRQ_Widget *w) {
    static const char *rows[] = { "x", "y" };
    if (strcmp(kind, "button") == 0)
        w->hits += wlx_button(ctx, "w", .take_focus = take,
            .out_focused = &w->focused);
    else if (strcmp(kind, "checkbox") == 0)
        wlx_checkbox(ctx, "w", &w->on, .take_focus = take,
            .out_focused = &w->focused);
    else if (strcmp(kind, "toggle") == 0)
        wlx_toggle(ctx, "w", &w->on, .take_focus = take,
            .out_focused = &w->focused);
    else if (strcmp(kind, "radio") == 0)
        wlx_radio(ctx, "w", &w->radio, 1, .take_focus = take,
            .out_focused = &w->focused);
    else if (strcmp(kind, "slider") == 0)
        wlx_slider(ctx, "w", &w->v, .take_focus = take,
            .out_focused = &w->focused);
    else if (strcmp(kind, "inputbox") == 0)
        wlx_inputbox(ctx, NULL, w->buf, sizeof w->buf, .font_size = 10, .take_focus = take,
            .out_focused = &w->focused);
    else if (strcmp(kind, "textarea") == 0)
        wlx_textarea(ctx, NULL, w->buf, sizeof w->buf, .font_size = 10, .take_focus = take,
            .out_focused = &w->focused);
    else if (strcmp(kind, "editor") == 0)
        wlx_editor(ctx, NULL, w->buf, sizeof w->buf, &w->len, .font_size = 10, .take_focus = take,
            .out_focused = &w->focused);
    else if (strcmp(kind, "dropdown") == 0)
        wlx_dropdown(ctx, "w", &w->sel, rows, 2, .take_focus = take,
            .out_focused = &w->focused);
    else if (strcmp(kind, "stepper") == 0)
        w->hits += wlx_stepper(ctx, "w", &w->sel, rows, 2, .take_focus = take,
            .out_focused = &w->focused);
    else if (strcmp(kind, "stepper_int") == 0)
        w->hits += wlx_stepper_int(ctx, "w", &w->sel, .take_focus = take,
            .out_focused = &w->focused);
    else if (strcmp(kind, "menu_button") == 0) {
        if (wlx_menu_button_begin(ctx, "w", &w->open, .take_focus = take,
            .out_focused = &w->focused)) wlx_menu_end(ctx);
    } else if (strcmp(kind, "menu_item") == 0) {
        bool open = true;
        if (wlx_menu_begin(ctx, &open, 200, 100, .width = 100)) {
            wlx_menu_item(ctx, "first");
            w->hits += wlx_menu_item(ctx, "w", .take_focus = take,
            .out_focused = &w->focused);
            wlx_menu_end(ctx);
        }
    } else if (strcmp(kind, "container") == 0) {
        WLX_Interaction it = {0};
        wlx_layout_begin(ctx, 1, WLX_VERT,
            .interact = WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD
                | (take ? (uint32_t)WLX_INTERACT_TAKE_FOCUS : 0u),
            .interact_out = &it);
        wlx_layout_end(ctx);
        w->focused = it.id == wlx_focused_id(ctx);
        w->hits += it.clicked;
    } else {
        return false;
    }
    return true;
}

// Whether the widget reacted to a key only its holder gets: text in a field,
// Space on a button-like one (a list or a menu opens on a layer of its own),
// Right on a slider. `known` is false when there is no case for the widget.
static bool frq_widget_reacts(const char *kind, bool take, bool *known) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    FRQ_Widget w = {0};
    char other[32] = "";
    bool opened = false;
    int base_layer = strcmp(kind, "menu_item") == 0 ? 1 : 0;
    for (int f = 0; f < 8; f++) {
        WLX_Input_State in = {0};
        in.preedit_cursor = in.preedit_sel_len = -1;
        in.mouse_x = 50;
        in.mouse_y = f < 2 ? 15 : 290;
        if (f == 1) in.mouse_down = in.mouse_clicked = true;   // the other field has it first
        if (f == 5) {
            if (strcmp(kind, "slider") == 0) in.keys_pressed[WLX_KEY_RIGHT] = true;
            else in.keys_pressed[WLX_KEY_SPACE] = true;
            strcpy(in.text_input, "k");
        }
        test_frame_begin_input(&ctx, &in);
        wlx_layout_begin(&ctx, 2, WLX_VERT, .padding = 0, .gap = 0,
            .sizes = (WLX_Slot_Size[]){ WLX_SLOT_PX(30), WLX_SLOT_PX(100) });
        wlx_inputbox(&ctx, NULL, other, sizeof other, .font_size = 10);
        *known = frq_widget(&ctx, kind, take && f == 3, &w);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        const WLX_Candidate_List *c = &ctx.cands[ctx.cand_frame & 1];
        for (size_t i = 0; i < c->count; i++) opened = opened || c->items[i].layer > base_layer;
    }
    wlx_context_destroy(&ctx);
    bool field = strcmp(other, "k") == 0;        // the key went to one place
    bool reacted = w.hits > 0 || w.on || w.open || w.radio == 1 || w.v > 0.0f || w.buf[0] != '\0' || opened;
    return reacted && !field;
}

// Every option struct with the shared state fields has the option, and it has to
// do something on each: the registry names them, so a new widget without a case
// here fails. The textarea shares the inputbox's struct; a container asks with
// the flag.
TEST(take_focus_works_on_every_widget_that_has_it) {
#define G(group) #group " "
#define X(name, type, groups) { #name, "" groups },
    static const struct { const char *name, *groups; } all[] = {
        OPTION_STRUCTS(X)
        { "textarea", "WIDGET_STATE " }, { "container", "WIDGET_STATE " },
    };
#undef X
#undef G
    int widgets = 0;
    for (size_t i = 0; i < sizeof all / sizeof all[0]; i++) {
        if (strstr(all[i].groups, "WIDGET_STATE ") == NULL) continue;
        widgets++;
        bool known = false;
        bool reacts = frq_widget_reacts(all[i].name, true, &known);
        if (!known || !reacts) printf("    %s: %s\n", all[i].name, known ? "did not take the focus" : "no case");
        ASSERT_TRUE(known);
        ASSERT_TRUE(reacts);
        ASSERT_FALSE(frq_widget_reacts(all[i].name, false, &known));   // the key alone does nothing
    }
    ASSERT_EQ_INT(14, widgets);
}

// ============================================================================
// .out_focused
// ============================================================================

#define G(group) #group " "
#define X(name, type, groups) { #name, "" groups },
static const struct { const char *name, *groups; } ofc_all[] = {
    OPTION_STRUCTS(X)
    { "textarea", "WIDGET_STATE " },
};
#undef X
#undef G
#define OFC_ALL ((int)(sizeof ofc_all / sizeof ofc_all[0]))

typedef struct {
    WLX_Context ctx;
    WLX_Input_State in;             // the next frame's; keys and the press last one frame
    FRQ_Widget w[OFC_ALL];
} OFC;

// Every widget with the shared state fields, one below the other, but the menu
// item, which lives in a menu.
static bool ofc_has(int i) {
    return strstr(ofc_all[i].groups, "WIDGET_STATE ") != NULL && strcmp(ofc_all[i].name, "menu_item") != 0;
}

static void ofc_frame(OFC *t) {
    test_frame_begin_input(&t->ctx, &t->in);
    wlx_layout_begin(&t->ctx, OFC_ALL, WLX_VERT, .padding = 0, .gap = 0);
    for (int i = 0; i < OFC_ALL; i++) {
        if (ofc_has(i)) ASSERT_TRUE(frq_widget(&t->ctx, ofc_all[i].name, false, &t->w[i]));
        else (void)wlx_slot_rect(&t->ctx);
    }
    wlx_layout_end(&t->ctx);
    test_frame_end(&t->ctx);
    memset(t->in.keys_pressed, 0, sizeof t->in.keys_pressed);
    t->in.mouse_clicked = false;
}

static void ofc_key(OFC *t, WLX_Key_Code key) {
    t->in.keys_pressed[key] = true;
    ofc_frame(t);
}

static void ofc_init(OFC *t) {
    memset(t, 0, sizeof *t);
    test_ctx_init(&t->ctx, 400, 1200);
    t->in.mouse_x = t->in.mouse_y = -50;
    t->in.preedit_cursor = t->in.preedit_sel_len = -1;
    ofc_frame(t);
}

// The one widget that reports the focus, -1 for none, -2 for several.
static int ofc_holder(const OFC *t) {
    int found = -1;
    for (int i = 0; i < OFC_ALL; i++) {
        if (t->w[i].focused) found = found == -1 ? i : -2;
    }
    return found;
}

// Tab through every widget that has the option: one at a time reports it, in
// the order they are declared, in the frame of the Tab already.
TEST(out_focused_names_the_one_widget_tab_reached) {
    OFC t;
    ofc_init(&t);
    ASSERT_EQ_INT(-1, ofc_holder(&t));
    int seen = 0;
    for (int i = 0; i < OFC_ALL; i++) {
        if (!ofc_has(i)) continue;
        ofc_key(&t, WLX_KEY_TAB);
        if (ofc_holder(&t) != i) printf("    %s: %d reports\n", ofc_all[i].name, ofc_holder(&t));
        ASSERT_EQ_INT(i, ofc_holder(&t));
        ofc_frame(&t);
        ASSERT_EQ_INT(i, ofc_holder(&t));
        if (strcmp(ofc_all[i].name, "editor") == 0) ofc_key(&t, WLX_KEY_ESCAPE);   // it keeps Tab
        seen++;
    }
    ASSERT_EQ_INT(12, seen);
    wlx_context_destroy(&t.ctx);
}

// The pointer takes the ring away, and so does a keyboard that goes elsewhere.
TEST(out_focused_ends_with_a_press_and_with_the_keyboard_away) {
    for (int away = 0; away < 2; away++) {
        OFC t;
        ofc_init(&t);
        for (int i = 0; i < 3; i++) {
            ofc_key(&t, WLX_KEY_TAB);
            ASSERT_TRUE(ofc_holder(&t) >= 0);
            if (away) t.in.keyboard_away = true;
            else t.in.mouse_clicked = t.in.mouse_down = true;     // beside them all
            ofc_frame(&t);
            ASSERT_EQ_INT(-1, ofc_holder(&t));
            t.in.keyboard_away = t.in.mouse_down = false;
            ofc_frame(&t);
        }
        wlx_context_destroy(&t.ctx);
    }
}

TEST(out_focused_of_a_disabled_widget_is_false) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    bool focused[4] = { true, true, true, true }, on = false;
    float v = 0.0f;
    char buf[8] = "";
    test_frame_begin(&ctx, -50, -50, false, false);
    wlx_layout_begin(&ctx, 4, WLX_VERT);
    wlx_button(&ctx, "b", .disabled = true, .take_focus = true, .out_focused = &focused[0]);
    wlx_checkbox(&ctx, "c", &on, .disabled = true, .take_focus = true, .out_focused = &focused[1]);
    wlx_slider(&ctx, "s", &v, .disabled = true, .take_focus = true, .out_focused = &focused[2]);
    wlx_inputbox(&ctx, NULL, buf, sizeof buf, .disabled = true, .take_focus = true, .out_focused = &focused[3]);
    wlx_layout_end(&ctx);
    test_frame_end(&ctx);
    for (int i = 0; i < 4; i++) ASSERT_FALSE(focused[i]);
    wlx_context_destroy(&ctx);

    // One that is disabled while it has the focus.
    bool off = false, f = false;
    test_ctx_init(&ctx, 400, 300);
    for (int i = 0; i < 4; i++) {
        off = i == 3;
        test_frame_begin(&ctx, -50, -50, false, false);
        wlx_layout_begin(&ctx, 1, WLX_VERT);
        wlx_button(&ctx, "b", .disabled = off, .take_focus = true, .out_focused = &f);
        wlx_layout_end(&ctx);
        test_frame_end(&ctx);
        if (i == 2) ASSERT_TRUE(f);
    }
    ASSERT_FALSE(f);
    wlx_context_destroy(&ctx);
}

// A field that a key has left keeps the ring, and no longer reports the focus:
// an application that saves the text at that moment saves it, once.
TEST(out_focused_of_a_field_ends_with_its_typing) {
    static const char *const kinds[] = { "inputbox", "textarea", "editor" };
    for (int k = 0; k < 3; k++) {
        for (int enter = 0; enter < (k == 0 ? 2 : 1); enter++) {
            WLX_Context ctx;
            test_ctx_init(&ctx, 400, 300);
            FRQ_Widget w;
            memset(&w, 0, sizeof w);
            bool was = false;
            int saves = 0;
            for (int f = 0; f < 12; f++) {
                bool keys[WLX_KEY_COUNT] = {0};
                if (f == 5) keys[enter ? WLX_KEY_ENTER : WLX_KEY_ESCAPE] = true;
                test_frame_begin_ex(&ctx, -50, -50, false, false, 0.0f, NULL, keys, f == 3 ? "k" : NULL);
                wlx_layout_begin(&ctx, 2, WLX_VERT);
                wlx_button(&ctx, "first", .take_focus = f == 0);        // so that the ring shows
                ASSERT_TRUE(frq_widget(&ctx, kinds[k], f == 2, &w));
                wlx_layout_end(&ctx);
                test_frame_end(&ctx);
                if (was && !w.focused) saves++;
                was = w.focused;
                ASSERT_EQ_INT(f >= 3 && f < 5, w.focused);
                ASSERT_TRUE(f == 0 || wlx_focused_id(&ctx) != 0);       // never without the ring
            }
            ASSERT_EQ_INT(1, saves);
            ASSERT_EQ_STR("k", w.buf);
            wlx_context_destroy(&ctx);
        }
    }
}

// The face of a dropdown or a menu button reports until its list takes the
// ring, the frame after the key that opened it. A menu's item reports for
// itself.
TEST(out_focused_in_an_open_list_and_menu) {
    static const char *rows[] = { "x", "y" };
    for (int menu = 0; menu < 2; menu++) {
        WLX_Context ctx;
        test_ctx_init(&ctx, 400, 300);
        bool face = false, item = false, open = false;
        int sel = 0;
        for (int f = 0; f < 8; f++) {
            bool keys[WLX_KEY_COUNT] = {0};
            if (f == 1 || f == 5) keys[WLX_KEY_TAB] = true;
            if (f == 3) keys[WLX_KEY_ENTER] = true;
            test_frame_begin_ex(&ctx, -50, -50, false, false, 0.0f, NULL, keys, NULL);
            wlx_layout_begin(&ctx, 1, WLX_VERT, .sizes = (WLX_Slot_Size[]){ WLX_SLOT_PX(30) });
            if (!menu) {
                wlx_dropdown(&ctx, "d", &sel, rows, 2, .out_focused = &face);
            } else if (wlx_menu_button_begin(&ctx, "m", &open, .out_focused = &face)) {
                wlx_menu_item(&ctx, "first");
                wlx_menu_item(&ctx, "second", .out_focused = &item);
                wlx_menu_end(&ctx);
            }
            wlx_layout_end(&ctx);
            test_frame_end(&ctx);
            ASSERT_EQ_INT(f >= 1 && f < 4, face);
            ASSERT_EQ_INT(menu && f >= 5, item);
            if (f >= 1) ASSERT_TRUE(wlx_focused_id(&ctx) != 0);
        }
        wlx_context_destroy(&ctx);
    }
}

// The documentation's example, as it stands there, in a loop that draws on
// demand: the button Tab is on has the accent colour by the time the loop
// rests, and the other one lost it.
#include "fixtures/example_out_focused.h"

static WLX_Color ofc_fill[2];       // of the two buttons, from the last frame's drawing
static void ofc_draw_rect(WLX_Rect r, WLX_Color c, void *user) {
    (void)user;
    if (r.w > 100.0f && r.h > 20.0f) ofc_fill[r.y >= 100.0f] = c;
}
static void ofc_draw_rounded(WLX_Rect r, float roundness, int segments, WLX_Color c, void *user) {
    (void)roundness; (void)segments;
    ofc_draw_rect(r, c, user);
}

TEST(out_focused_example_of_the_docs) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 200);
    ctx.backend.draw_rect = ofc_draw_rect;
    ctx.backend.draw_rect_rounded = ofc_draw_rounded;
    Start_Menu m = {0};
    WLX_Color accent = wlx_theme_dark.accent;
    for (int step = 0; step < 5; step++) {
        bool keys[WLX_KEY_COUNT] = {0};
        if (step > 0) keys[WLX_KEY_TAB] = true;
        int frames = 0;
        do {
            test_frame_begin_ex(&ctx, -50, -50, false, false, 0.0f, NULL, keys, NULL);
            ASSERT_EQ_INT(0, start_menu(&ctx, &m));
            test_frame_end(&ctx);
            keys[WLX_KEY_TAB] = false;
        } while (wlx_frame_delay(&ctx) == 0.0f && ++frames < 10);
        ASSERT_TRUE(frames < 10);
        ASSERT_TRUE(wlx_frame_delay(&ctx) < 0.0f);
        int on = step == 0 ? 0 : 1 + (step - 1) % 2;
        ASSERT_EQ_INT(on, m.last);
        ASSERT_EQ_INT(on == 1, wlx_color_eq(ofc_fill[0], accent));
        ASSERT_EQ_INT(on == 2, wlx_color_eq(ofc_fill[1], accent));
    }
    wlx_context_destroy(&ctx);
}

// ============================================================================
// A search bar over an editor
// ============================================================================

// Ctrl+F (Cmd+F on macOS), a Find button, a menu's Find item and "/" ask for the
// search field; Escape in it closes the bar and gives the editor the focus.
// What counts is where the text goes.
typedef struct {
    WLX_Context ctx;
    char query[64], doc[128];
    size_t len;
    bool bar, menu, slash;                       // what is shown; "/" is a shortcut
    bool want_search, want_editor;
    bool search_on, editor_on;
    WLX_Editor_View view;
    WLX_Input_State in;
} FRQ_App;

static void frq_app_init(FRQ_App *a) {
    memset(a, 0, sizeof *a);
    test_ctx_init(&a->ctx, 400, 300);
    strcpy(a->doc, "abcdefghijklmnopqrstuvwxyz");
    a->len = strlen(a->doc);
    a->in.mouse_x = 390;
    a->in.mouse_y = 15;
    a->in.preedit_cursor = a->in.preedit_sel_len = -1;
}

static void frq_app_frame(FRQ_App *a) {
    WLX_Context *c = &a->ctx;
    test_frame_begin_input(c, &a->in);
    bool find = wlx_mod_command_down(c) && wlx_is_key_pressed(c, WLX_KEY_F);
    if (a->slash && !a->search_on && a->in.text_input[0] == '/') find = true;
    if (a->search_on && wlx_is_key_pressed(c, WLX_KEY_ESCAPE)) {
        a->bar = false;
        a->want_editor = true;
    }
    wlx_layout_begin(c, 3, WLX_VERT, .padding = 0, .gap = 0,
        .sizes = (WLX_Slot_Size[]){ WLX_SLOT_PX(30), WLX_SLOT_PX(30), WLX_SLOT_FLEX(1) });
    if (wlx_button(c, "Find", .width = 100)) find = true;
    if (find) a->bar = a->want_search = true;
    if (a->bar) {
        wlx_inputbox(c, NULL, a->query, sizeof a->query, .font_size = 10,
            .take_focus = a->want_search, .out_focused = &a->search_on);
        a->want_search = false;
    } else {
        a->search_on = false;
        wlx_label(c, "");
    }
    wlx_editor(c, NULL, a->doc, sizeof a->doc, &a->len, .font_size = 10, .read_only = a->slash,
        .take_focus = a->want_editor, .out_focused = &a->editor_on, .out_view = &a->view);
    a->want_editor = false;
    if (a->menu && wlx_menu_begin(c, &a->menu, 200, 100, .width = 100)) {
        if (wlx_menu_item(c, "Find")) a->bar = a->want_search = true;
        wlx_menu_end(c);
    }
    wlx_layout_end(c);
    test_frame_end(c);
    memset(a->in.keys_pressed, 0, sizeof a->in.keys_pressed);
    memset(a->in.text_input, 0, sizeof a->in.text_input);
    a->in.modifiers = 0;
    a->in.mouse_clicked = false;
}

static void frq_app_frames(FRQ_App *a, int n) { while (n-- > 0) frq_app_frame(a); }

static void frq_app_type(FRQ_App *a, const char *text) {
    for (; *text != '\0'; text++) {
        a->in.text_input[0] = *text;
        frq_app_frame(a);
    }
}

static void frq_app_click(FRQ_App *a, int x, int y) {
    a->in.mouse_x = x;
    a->in.mouse_y = y;
    a->in.mouse_down = a->in.mouse_clicked = true;
    frq_app_frame(a);
    a->in.mouse_down = false;
    frq_app_frame(a);
}

static void frq_app_ctrl_f(FRQ_App *a) {
    a->in.modifiers = test_command_mod();
    a->in.keys_pressed[WLX_KEY_F] = true;
    frq_app_frame(a);
}

// A button opens a menu, or a dialog in an overlay, whose first button takes the
// focus; the pointer stays where the user clicked. Enter presses the focused one,
// and the one under the pointer is not pressed again.
TEST(take_focus_enter_in_a_menu_and_a_dialog) {
    for (int dialog = 0; dialog < 2; dialog++) {
        WLX_Context ctx;
        test_ctx_init(&ctx, 400, 300);
        bool open = false, fresh = false;
        int opened = 0, done = 0;
        for (int f = 0; f < 8; f++) {
            bool keys[WLX_KEY_COUNT] = {0};
            keys[WLX_KEY_ENTER] = f == 6;
            test_frame_begin_ex(&ctx, 50, 15, f == 1, f == 1, 0.0f, NULL, keys, NULL);
            wlx_layout_begin(&ctx, 2, WLX_VERT, .padding = 0,
                .sizes = (WLX_Slot_Size[]){ WLX_SLOT_PX(30), WLX_SLOT_FLEX(1) });
            if (!dialog) {
                bool was = open;
                if (wlx_menu_button_begin(&ctx, "File", &open, .width = 100)) {
                    done += wlx_menu_item(&ctx, "New", .take_focus = true);
                    wlx_menu_item(&ctx, "Open");
                    wlx_menu_end(&ctx);
                }
                opened += open && !was;
            } else if (wlx_button(&ctx, "Delete...", .width = 100)) {
                opened++;
                open = fresh = true;
            }
            wlx_label(&ctx, "");
            wlx_layout_end(&ctx);
            if (dialog && open) {
                wlx_overlay_begin(&ctx, 1, ((WLX_Rect){ 150, 100, 200, 60 }));
                done += wlx_button(&ctx, "OK", .take_focus = fresh);
                fresh = false;
                wlx_overlay_end(&ctx);
            }
            test_frame_end(&ctx);
        }
        ASSERT_EQ_INT(1, done);
        ASSERT_EQ_INT(1, opened);
        wlx_context_destroy(&ctx);
    }
}

// Ctrl+F, type, Escape, type: each text arrives whole, and only where the focus
// is. Escape is pressed once and does not take the editor's focus again.
TEST(take_focus_search_and_back) {
    FRQ_App a;
    frq_app_init(&a);
    frq_app_frame(&a);
    frq_app_click(&a, 2, 70);
    ASSERT_TRUE(a.editor_on);
    for (int round = 0; round < 2; round++) {
        frq_app_ctrl_f(&a);
        frq_app_frame(&a);
        ASSERT_TRUE(a.search_on);
        ASSERT_FALSE(a.editor_on);
        frq_app_type(&a, round == 0 ? "one" : "two");
        ASSERT_EQ_STR(round == 0 ? "one" : "onetwo", a.query);
        ASSERT_EQ_STR(round == 0 ? "abcdefghijklmnopqrstuvwxyz" : "123abcdefghijklmnopqrstuvwxyz", a.doc);
        a.in.keys_pressed[WLX_KEY_ESCAPE] = true;
        frq_app_frames(&a, 2);
        ASSERT_TRUE(a.editor_on);
        frq_app_type(&a, round == 0 ? "123" : "45");
    }
    ASSERT_EQ_STR("onetwo", a.query);
    ASSERT_EQ_STR("12345abcdefghijklmnopqrstuvwxyz", a.doc);
    ASSERT_EQ_ID(0, wlx_focused_id(&a.ctx));     // a mouse and keyboard session, no ring
    wlx_context_destroy(&a.ctx);
}

// The documentation's example, as it stands there: a note, a search, more of the
// note, twice. Each text arrives whole, and only where the focus is.
#include "fixtures/example_take_focus.h"

static void frq_viewer_frame(WLX_Context *ctx, Viewer *v, WLX_Key_Code key, uint32_t mods,
                             char text, bool press) {
    bool keys[WLX_KEY_COUNT] = {0};
    char typed[2] = { text, '\0' };
    if (key != WLX_KEY_NONE) keys[key] = true;
    test_frame_begin_full(ctx, 200, 150, press, press, 0.0f, NULL, keys, NULL, mods, typed);
    viewer(ctx, v);
    test_frame_end(ctx);
}

TEST(take_focus_example_of_the_docs) {
    WLX_Context ctx;
    test_ctx_init(&ctx, 400, 300);
    Viewer v;
    memset(&v, 0, sizeof v);
    frq_viewer_frame(&ctx, &v, WLX_KEY_NONE, 0, '\0', false);
    frq_viewer_frame(&ctx, &v, WLX_KEY_NONE, 0, '\0', true);
    for (const char *t = "note"; *t != '\0'; t++) frq_viewer_frame(&ctx, &v, WLX_KEY_NONE, 0, *t, false);
    for (int round = 0; round < 2; round++) {
        frq_viewer_frame(&ctx, &v, WLX_KEY_F, test_command_mod(), '\0', false);
        ASSERT_TRUE(v.searching);
        frq_viewer_frame(&ctx, &v, WLX_KEY_NONE, 0, '\0', false);
        for (const char *t = "find"; *t != '\0'; t++) frq_viewer_frame(&ctx, &v, WLX_KEY_NONE, 0, *t, false);
        frq_viewer_frame(&ctx, &v, WLX_KEY_ESCAPE, 0, '\0', false);
        ASSERT_FALSE(v.searching);
        frq_viewer_frame(&ctx, &v, WLX_KEY_NONE, 0, '\0', false);
        for (const char *t = "more"; *t != '\0'; t++) frq_viewer_frame(&ctx, &v, WLX_KEY_NONE, 0, *t, false);
    }
    ASSERT_EQ_STR("findfind", v.query);
    ASSERT_EQ_STR("notemoremore", v.text);
    wlx_context_destroy(&ctx);
}

// The same by Enter on the button the ring is on, by a click on it, and by a
// menu's item, whose menu closes over the field.
TEST(take_focus_from_a_button_and_a_menu) {
    for (int how = 0; how < 3; how++) {
        FRQ_App a;
        frq_app_init(&a);
        a.menu = how == 2;
        frq_app_frames(&a, 2);
        if (how == 0) {
            a.in.keys_pressed[WLX_KEY_TAB] = true;
            frq_app_frame(&a);
            a.in.keys_pressed[WLX_KEY_ENTER] = true;
            frq_app_frame(&a);
        } else if (how == 1) {
            frq_app_click(&a, 50, 15);
        } else {
            frq_app_click(&a, 250, 110);
            ASSERT_FALSE(a.menu);
        }
        frq_app_frames(&a, 2);                   // a menu is drawn after the field, so it asks a frame later
        ASSERT_TRUE(a.search_on);
        ASSERT_EQ_INT(how == 0, wlx_focused_id(&a.ctx) != 0);
        frq_app_type(&a, "hit");
        ASSERT_EQ_STR("hit", a.query);
        ASSERT_EQ_STR("abcdefghijklmnopqrstuvwxyz", a.doc);
        wlx_context_destroy(&a.ctx);
    }
}

// A shortcut that is text itself is not typed into the field it opens, and the
// text of the asking frame is the old holder's.
TEST(take_focus_text_of_the_asking_frame) {
    FRQ_App a;
    frq_app_init(&a);
    a.slash = true;
    frq_app_frame(&a);
    frq_app_click(&a, 2, 70);
    frq_app_type(&a, "/");
    frq_app_frame(&a);
    ASSERT_TRUE(a.search_on);
    ASSERT_EQ_STR("", a.query);
    frq_app_type(&a, "a/b");                     // in the field it is text
    ASSERT_EQ_STR("a/b", a.query);
    wlx_context_destroy(&a.ctx);

    frq_app_init(&a);
    frq_app_frame(&a);
    frq_app_click(&a, 2, 70);
    a.bar = a.want_search = true;
    frq_app_type(&a, "123");                     // the first in the asking frame
    ASSERT_EQ_STR("1abcdefghijklmnopqrstuvwxyz", a.doc);
    ASSERT_EQ_STR("23", a.query);
    wlx_context_destroy(&a.ctx);
}

// A composition ends in the old field as it does when the user clicks elsewhere:
// its text stays there. The field that composes and asks for itself goes on.
TEST(take_focus_and_a_composition) {
    FRQ_App a;
    frq_app_init(&a);
    frq_app_frame(&a);
    frq_app_click(&a, 2, 70);
    strcpy(a.in.preedit, "ka");
    frq_app_frame(&a);
    ASSERT_TRUE(wlx_text_composing(&a.ctx));
    a.bar = a.want_search = true;
    frq_app_frame(&a);                           // asks
    frq_app_frame(&a);                           // the move; the platform still holds the string
    a.in.preedit[0] = '\0';
    frq_app_frames(&a, 2);
    ASSERT_TRUE(a.search_on);
    ASSERT_FALSE(wlx_text_composing(&a.ctx));
    ASSERT_EQ_STR("kaabcdefghijklmnopqrstuvwxyz", a.doc);
    ASSERT_EQ_STR("", a.query);

    strcpy(a.in.preedit, "ni");
    frq_app_frame(&a);
    a.want_search = true;
    for (int f = 0; f < 3; f++) {
        frq_app_frame(&a);
        ASSERT_TRUE(a.search_on);
        ASSERT_TRUE(wlx_text_composing(&a.ctx));
    }
    a.in.preedit[0] = '\0';
    frq_app_type(&a, "N");
    ASSERT_EQ_STR("N", a.query);
    wlx_context_destroy(&a.ctx);
}

// Text being selected with the mouse: the selection grows to where the button is
// let go, and then the focus moves.
TEST(take_focus_waits_for_a_text_selection) {
    FRQ_App a;
    frq_app_init(&a);
    frq_app_frame(&a);
    a.in.mouse_x = 20;
    a.in.mouse_y = 70;
    a.in.mouse_down = a.in.mouse_clicked = true;
    frq_app_frame(&a);
    size_t half = 0;
    for (int f = 1; f <= 6; f++) {
        a.in.mouse_x = 20 + f * 15;
        if (f == 3) a.bar = a.want_search = true;
        frq_app_frame(&a);
        if (f == 3) half = a.view.cursor;
        ASSERT_TRUE(a.editor_on);
    }
    size_t whole = a.view.cursor;
    ASSERT_TRUE(whole > half);
    a.in.mouse_down = false;
    frq_app_frame(&a);
    ASSERT_TRUE(a.editor_on);
    frq_app_frame(&a);
    ASSERT_TRUE(a.search_on);
    ASSERT_TRUE(a.view.cursor == whole && a.view.anchor < half);
    wlx_context_destroy(&a.ctx);
}

// A field scrolled out of its panel takes the focus and the text, and so does one
// that asks in its very first frame.
TEST(take_focus_out_of_view_and_in_the_first_frame) {
    for (int first = 0; first < 2; first++) {
        WLX_Context ctx;
        test_ctx_init(&ctx, 400, 300);
        char buf[16] = "";
        bool focused = false;
        for (int f = 0; f < 6; f++) {
            bool ask = f == (first ? 0 : 2);
            test_frame_begin_ex(&ctx, 390, 290, false, false, 0.0f, NULL, NULL, f == 4 ? "k" : NULL);
            wlx_layout_begin(&ctx, 1, WLX_VERT, .padding = 0);
            wlx_scroll_panel_begin(&ctx, 1000.0f);
            wlx_layout_begin(&ctx, 2, WLX_VERT, .padding = 0,
                .sizes = (WLX_Slot_Size[]){ WLX_SLOT_PX(600), WLX_SLOT_PX(40) });
            wlx_label(&ctx, "above");
            wlx_inputbox(&ctx, NULL, buf, sizeof buf, .font_size = 10, .take_focus = ask,
                .out_focused = &focused);
            wlx_layout_end(&ctx);
            wlx_scroll_panel_end(&ctx);
            wlx_layout_end(&ctx);
            test_frame_end(&ctx);
        }
        ASSERT_TRUE(focused);
        ASSERT_EQ_STR("k", buf);
        wlx_context_destroy(&ctx);
    }
}

SUITE(focus_request) {
    RUN_TEST(focus_request_moves_in_the_next_frame);
    RUN_TEST(focus_request_old_holder_reports_the_loss_once);
    RUN_TEST(focus_request_does_not_hand_on_the_key_that_asked);
    RUN_TEST(focus_request_needs_a_widget_that_can_hold_the_focus);
    RUN_TEST(focus_request_reaches_every_kind_of_holder);
    RUN_TEST(focus_request_flag_left_on_asks_once);
    RUN_TEST(focus_request_flag_always_on_follows_the_widget);
    RUN_TEST(focus_request_follows_the_id);
    RUN_TEST(focus_request_by_the_holder_changes_nothing);
    RUN_TEST(focus_request_latest_wins);
    RUN_TEST(focus_request_is_dropped_by_a_press);
    RUN_TEST(focus_request_waits_for_a_held_press);
    RUN_TEST(focus_request_waits_for_a_press_from_the_first_frame);
    RUN_TEST(focus_request_after_a_click_within_one_frame);
    RUN_TEST(focus_request_ignores_the_right_button);
    RUN_TEST(focus_request_waiting_is_replaced_by_a_later_one);
    RUN_TEST(focus_request_waiting_is_dropped_with_its_widget);
    RUN_TEST(focus_request_waiting_leaves_tab_alone);
    RUN_TEST(focus_request_keys_in_the_frame_of_the_move);
    RUN_TEST(focus_request_widget_missing_in_the_frame_of_the_move);
    RUN_TEST(focus_request_enter_presses_one_widget);
    RUN_TEST(focus_request_key_of_the_move_is_the_fields);
    RUN_TEST(focus_request_ring);
    RUN_TEST(focus_request_ring_survives_its_holder);
    RUN_TEST(focus_request_reaches_a_widget_out_of_view);
    RUN_TEST(focus_request_reaches_below_an_overlay);
    RUN_TEST(focus_request_random_run);
    RUN_TEST(take_focus_works_on_every_widget_that_has_it);
    RUN_TEST(out_focused_names_the_one_widget_tab_reached);
    RUN_TEST(out_focused_ends_with_a_press_and_with_the_keyboard_away);
    RUN_TEST(out_focused_of_a_disabled_widget_is_false);
    RUN_TEST(out_focused_of_a_field_ends_with_its_typing);
    RUN_TEST(out_focused_in_an_open_list_and_menu);
    RUN_TEST(out_focused_example_of_the_docs);
    RUN_TEST(take_focus_enter_in_a_menu_and_a_dialog);
    RUN_TEST(take_focus_search_and_back);
    RUN_TEST(take_focus_example_of_the_docs);
    RUN_TEST(take_focus_from_a_button_and_a_menu);
    RUN_TEST(take_focus_text_of_the_asking_frame);
    RUN_TEST(take_focus_and_a_composition);
    RUN_TEST(take_focus_waits_for_a_text_selection);
    RUN_TEST(take_focus_out_of_view_and_in_the_first_frame);
}
