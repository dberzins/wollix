// test_focus_request.c - focus asked for from code (WLX_INTERACT_TAKE_FOCUS):
// the focus moves at the start of the frame after the one that asks, so the
// key that made the application ask is not read by the new holder; a flag left
// on asks once; the user comes first (a press drops the request, a press held
// on a widget makes it wait, its release frame included); both sides report the
// move once; a field gets its caret without the ring, anything else the ring.
// Ends with a random run against a small model of those rules.
// Included from test_main.c (single TU build).
//
// Raw wlx_get_interaction queries with fixed rects and stable string ids, one
// below the other, in the test_tab_traversal.c style.

#define FRQ_FIELD  (WLX_INTERACT_HOVER | WLX_INTERACT_FOCUS)
#define FRQ_BUTTON (WLX_INTERACT_HOVER | WLX_INTERACT_CLICK | WLX_INTERACT_KEYBOARD)
#define FRQ_SLIDER (WLX_INTERACT_HOVER | WLX_INTERACT_DRAG | WLX_INTERACT_KEYBOARD)
#define FRQ_N 4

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
    static const char *const names[FRQ_N] = { "frq_a", "frq_b", "frq_c", "frq_d" };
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

// A drag that began in a context's first frame, when no press owner can be told
// yet, is waited for like any other.
TEST(focus_request_waits_for_a_drag_from_the_first_frame) {
    FRQ t;
    frq_init(&t, FRQ_SLIDER, FRQ_FIELD, 0, 0);
    frq_press(&t, 0);
    frq_frame(&t);
    t.ask[1] = true;
    frq_frames(&t, 3);
    ASSERT_TRUE(t.r[0].active);
    ASSERT_FALSE(t.r[1].focused);
    frq_release(&t);
    frq_frames(&t, 2);
    ASSERT_EQ_INT(1, frq_typing(&t));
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

// Random presses, drags, keys, Tabs and requests over two fields, a button and
// a slider; all but the first come, go and are disabled (a frame that queries
// nothing would leave the next one nobody to give a press to). The model is the request alone: who
// asked last, and whether a press is held on a widget. From it follows in which
// frame the focus has to move, and that in any other frame without a press or a
// Tab no widget may gain it.
TEST(focus_request_random_run) {
    int moves = 0, waits = 0, presses = 0;
    for (uint32_t seed = 1; seed <= 12; seed++) {
        FRQ t;
        frq_init(&t, FRQ_FIELD, FRQ_SLIDER, FRQ_BUTTON, FRQ_FIELD);
        uint32_t s = seed * 7919u;
        frq_frames(&t, 2);
        int asked = -1;                          // the model: the request, and the press
        bool held = false, was_asking[FRQ_N] = {0}, was_here[FRQ_N], was_typing[FRQ_N] = {0};
        for (int i = 0; i < FRQ_N; i++) was_here[i] = true;
        for (int f = 0; f < 4000; f++) {
            bool press = !t.in.mouse_down && frq_rand(&s) % 12 == 0;
            int target = (int)(frq_rand(&s) % 5);  // 4: below them all
            if (press) frq_press(&t, target);
            else if (t.in.mouse_down && frq_rand(&s) % 5 == 0) frq_release(&t);
            uint32_t key = frq_rand(&s) % 40;
            bool tab = key == 0, blur = key == 1 || key == 2;
            if (tab) frq_key(&t, WLX_KEY_TAB);
            if (key == 1) frq_key(&t, WLX_KEY_ESCAPE);
            if (key == 2) frq_key(&t, WLX_KEY_ENTER);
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

            int got[FRQ_N], lost[FRQ_N];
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
    RUN_TEST(focus_request_waits_for_a_drag_from_the_first_frame);
    RUN_TEST(focus_request_waiting_is_replaced_by_a_later_one);
    RUN_TEST(focus_request_waiting_is_dropped_with_its_widget);
    RUN_TEST(focus_request_waiting_leaves_tab_alone);
    RUN_TEST(focus_request_keys_in_the_frame_of_the_move);
    RUN_TEST(focus_request_widget_missing_in_the_frame_of_the_move);
    RUN_TEST(focus_request_ring);
    RUN_TEST(focus_request_reaches_a_widget_out_of_view);
    RUN_TEST(focus_request_reaches_below_an_overlay);
    RUN_TEST(focus_request_random_run);
}
